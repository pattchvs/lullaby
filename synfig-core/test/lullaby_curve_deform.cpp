/* === L U L L A B Y ======================================================= */
/*!	\file test/lullaby_curve_deform.cpp
**	\brief Tests for T3.3 Curve Deformer (lullaby_curve_deform):
**	       identity pose, bent vector arm, bent bitmap arm, determinism,
**	       and speed comparison vs legacy CurveWarp on the same scene.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#include <chrono>
#include <cmath>
#include <iostream>
#include <vector>

#include <synfig/blinepoint.h>
#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfig/filesystem_path.h>
#include <synfig/layer.h>
#include <synfig/layers/layer_bitmap.h>
#include <synfig/main.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/software/surfacesw.h>
#include <synfig/rendering/surface.h>
#include <synfig/transform.h>

using namespace synfig;

static int g_failures = 0;

#define CHECK(cond, msg) do { \
	if (!(cond)) { \
		std::cerr << "FAIL [" << __LINE__ << "]: " << (msg) << std::endl; \
		++g_failures; \
	} \
} while (0)

static std::vector<BLinePoint> make_straight_arm()
{
	std::vector<BLinePoint> pts(2);
	pts[0].set_vertex(Point(-2.0, 0.0));
	pts[0].set_tangent(Vector(1.5, 0.0));
	pts[0].set_width(1.0f);
	pts[1].set_vertex(Point(2.0, 0.0));
	pts[1].set_tangent(Vector(1.5, 0.0));
	pts[1].set_width(1.0f);
	return pts;
}

static std::vector<BLinePoint> make_bent_arc_arm()
{
	// Smooth upward-curving rubber-hose arm: (-2, 0) -> (0, 1.3) -> (2, 0)
	std::vector<BLinePoint> pts(3);
	pts[0].set_vertex(Point(-2.0, 0.0));
	pts[0].set_tangent(Vector(1.2, 1.2));
	pts[0].set_width(1.0f);
	pts[1].set_vertex(Point(0.0, 1.3));
	pts[1].set_tangent(Vector(1.6, 0.0));
	pts[1].set_width(1.0f);
	pts[2].set_vertex(Point(2.0, 0.0));
	pts[2].set_tangent(Vector(1.2, -1.2));
	pts[2].set_width(1.0f);
	return pts;
}

static std::vector<Color> render_canvas(const Canvas::Handle& canvas, int w, int h)
{
	RendDesc rd = canvas->rend_desc();
	rd.set_wh(w, h);
	canvas->set_time(Time(0.0));

	rendering::Task::Handle task = canvas->build_rendering_task(ContextParams());
	std::vector<Color> pixels(static_cast<size_t>(w) * h, Color(0, 0, 0, 0));
	if (!task) return pixels;

	Vector p0 = rd.get_tl();
	Vector p1 = rd.get_br();
	if (p0[0] > p1[0] || p0[1] > p1[1]) {
		Matrix m;
		if (p0[0] > p1[0]) { m.m00 = -1.0; m.m20 = p0[0] + p1[0]; std::swap(p0[0], p1[0]); }
		if (p0[1] > p1[1]) { m.m11 = -1.0; m.m21 = p0[1] + p1[1]; std::swap(p0[1], p1[1]); }
		rendering::TaskTransformationAffine::Handle t(new rendering::TaskTransformationAffine());
		t->transformation->matrix = m;
		t->sub_task() = task;
		task = t;
	}

	rendering::SurfaceResource::Handle surf = new rendering::SurfaceResource();
	surf->create(w, h);
	task->target_surface = surf;
	task->target_rect = RectInt(0, 0, w, h);
	task->source_rect = Rect(p0, p1);

	rendering::Renderer::Handle renderer = rendering::Renderer::get_renderer("software");
	rendering::Task::List list;
	list.push_back(task);
	renderer->run(list);

	rendering::SurfaceResource::LockReadBase lock(surf);
	if (lock.convert(rendering::Surface::Token::Handle(), false, true)) {
		lock.get_surface()->get_pixels(&pixels[0]);
	}
	return pixels;
}

static Color sample_world(const std::vector<Color>& img, int w, int h, const RendDesc& rd, const Point& p)
{
	const Real tlx = rd.get_tl()[0], tly = rd.get_tl()[1];
	const Real brx = rd.get_br()[0], bry = rd.get_br()[1];
	const int ix = std::max(0, std::min(w - 1, static_cast<int>((p[0] - tlx) / (brx - tlx) * w)));
	const int iy = std::max(0, std::min(h - 1, static_cast<int>((p[1] - tly) / (bry - tly) * h)));
	return img[static_cast<size_t>(iy) * w + ix];
}

static Canvas::Handle make_base_canvas(int w, int h)
{
	Canvas::Handle c = Canvas::create();
	RendDesc rd;
	rd.set_wh(w, h);
	rd.set_tl(Point(-3.0, 2.25));
	rd.set_br(Point(3.0, -2.25));
	rd.set_frame_rate(24.0f);
	c->rend_desc() = rd;
	return c;
}

static Layer::Handle make_vector_arm_layer()
{
	Layer::Handle rect = Layer::create("rectangle");
	if (rect) {
		rect->set_param("point1", Point(-1.8, -0.35));
		rect->set_param("point2", Point(1.8, 0.35));
		rect->set_param("color", Color(0.9f, 0.3f, 0.2f, 1.0f));
	}
	return rect;
}

static Layer::Handle make_bitmap_arm_layer()
{
	Layer::Handle raw = Layer::create("lullaby_raster_anim");
	Layer_Bitmap::Handle bmp = Layer_Bitmap::Handle::cast_dynamic(raw);
	if (!bmp) return Layer::Handle();
	bmp->set_param("tl", Point(-2.5, 1.5));
	bmp->set_param("br", Point(2.5, -1.5));
	bmp->ensure_cel_surface("0001", 128, 80);
	{
		rendering::SurfaceResource::LockWrite<rendering::SurfaceSW> lock(bmp->rendering_surface);
		Surface& s = lock->get_surface();
		// Draw horizontal blue arm bar across center of bitmap
		for (int y = 30; y < 50; ++y)
			for (int x = 16; x < 112; ++x)
				s[y][x] = Color(0.15f, 0.45f, 0.95f, 1.0f);
	}
	return raw;
}

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfig::Main synfig_main(root_path);

	const int W = 256, H = 192;

	// 1. Vector arm: identity vs smooth bent arc
	{
		Canvas::Handle canvas = make_base_canvas(W, H);
		Layer::Handle deform = Layer::create("lullaby_curve_deform");
		Layer::Handle arm = make_vector_arm_layer();
		CHECK(bool(deform) && bool(arm), "lullaby_curve_deform and vector rectangle created");
		if (!deform || !arm) return 1;

		ValueBase rest_vb, deform_vb;
		rest_vb.set_list_of(make_straight_arm());
		deform_vb.set_list_of(make_straight_arm());
		deform->set_param("rest_bline", rest_vb);
		deform->set_param("deform_bline", deform_vb);
		deform->set_param("width", Real(1.2));

		canvas->push_back(deform);
		canvas->push_back(arm);

		// Identity: center (0, 0) is red, apex (0, 1.3) is transparent
		const std::vector<Color> img_rest = render_canvas(canvas, W, H);
		const Color c_mid_rest = sample_world(img_rest, W, H, canvas->rend_desc(), Point(0.0, 0.0));
		const Color c_top_rest = sample_world(img_rest, W, H, canvas->rend_desc(), Point(0.0, 1.3));
		CHECK(c_mid_rest.get_a() > 0.8f && c_mid_rest.get_r() > 0.7f, "identity pose keeps straight arm at (0,0)");
		CHECK(c_top_rest.get_a() < 0.05f, "identity pose leaves (0,1.3) transparent");

		// Bent arc: arm bends smoothly UP to (0, 1.3), leaving (0, 0) empty!
		deform_vb.set_list_of(make_bent_arc_arm());
		deform->set_param("deform_bline", deform_vb);

		const std::vector<Color> img_bent = render_canvas(canvas, W, H);
		const Color c_mid_bent = sample_world(img_bent, W, H, canvas->rend_desc(), Point(0.0, 0.0));
		const Color c_top_bent = sample_world(img_bent, W, H, canvas->rend_desc(), Point(0.0, 1.3));
		CHECK(c_top_bent.get_a() > 0.8f && c_top_bent.get_r() > 0.7f, "bent vector arm reaches arc apex (0,1.3)");
		CHECK(c_mid_bent.get_a() < 0.05f, "bent vector arm vacated straight center (0,0)");

		// Transform check: rest (0, 0) maps to ~(0, 1.3)
		etl::handle<Transform> tr = deform->get_transform();
		CHECK(bool(tr), "lullaby_curve_deform provides Transform for duck editing");
		if (tr) {
			const Point mapped = tr->perform(Point(0.0, 0.0));
			CHECK((mapped - Point(0.0, 1.3)).mag() < 0.08, "Transform::perform maps rest center to arc apex");
		}

		// Determinism: second render is 100% bit-identical
		const std::vector<Color> img_bent2 = render_canvas(canvas, W, H);
		bool identical = (img_bent.size() == img_bent2.size());
		for (size_t i = 0; identical && i < img_bent.size(); ++i) {
			if (img_bent[i].get_r() != img_bent2[i].get_r()
			 || img_bent[i].get_g() != img_bent2[i].get_g()
			 || img_bent[i].get_b() != img_bent2[i].get_b()
			 || img_bent[i].get_a() != img_bent2[i].get_a())
				identical = false;
		}
		CHECK(identical, "bent vector render is 100% deterministic (bit-identical)");
	}

	// 2. Bitmap arm: smoothly bends bitmap artwork along the same curve
	{
		Canvas::Handle canvas = make_base_canvas(W, H);
		Layer::Handle deform = Layer::create("lullaby_curve_deform");
		Layer::Handle bmp = make_bitmap_arm_layer();
		CHECK(bool(deform) && bool(bmp), "bitmap arm layer created");
		if (deform && bmp) {
			ValueBase rest_vb, deform_vb;
			rest_vb.set_list_of(make_straight_arm());
			deform_vb.set_list_of(make_bent_arc_arm());
			deform->set_param("rest_bline", rest_vb);
			deform->set_param("deform_bline", deform_vb);
			deform->set_param("width", Real(1.2));
			canvas->push_back(deform);
			canvas->push_back(bmp);

			const std::vector<Color> img = render_canvas(canvas, W, H);
			const Color c_top = sample_world(img, W, H, canvas->rend_desc(), Point(0.0, 1.3));
			const Color c_mid = sample_world(img, W, H, canvas->rend_desc(), Point(0.0, 0.0));
			CHECK(c_top.get_a() > 0.8f && c_top.get_b() > 0.7f, "bent bitmap arm reaches arc apex (0,1.3)");
			CHECK(c_mid.get_a() < 0.05f, "bent bitmap arm vacated straight center (0,0)");
		}
	}

	// 3. Speed comparison vs legacy CurveWarp on the exact same 480x360 scene!
	{
		const int BW = 480, BH = 360;
		const int ITERS = 5;

		Canvas::Handle c_new = make_base_canvas(BW, BH);
		Layer::Handle deform = Layer::create("lullaby_curve_deform");
		ValueBase rest_vb, bent_vb;
		rest_vb.set_list_of(make_straight_arm());
		bent_vb.set_list_of(make_bent_arc_arm());
		deform->set_param("rest_bline", rest_vb);
		deform->set_param("deform_bline", bent_vb);
		deform->set_param("width", Real(1.2));
		c_new->push_back(deform);
		c_new->push_back(make_vector_arm_layer());

		Canvas::Handle c_old = make_base_canvas(BW, BH);
		Layer::Handle cw = Layer::create("curve_warp");
		if (cw) {
			cw->set_param("start_point", Point(-2.0, 0.0));
			cw->set_param("end_point", Point(2.0, 0.0));
			cw->set_param("bline", bent_vb);
			cw->set_param("perp_width", Real(1.2));
			cw->set_param("fast", true);
			c_old->push_back(cw);
			c_old->push_back(make_vector_arm_layer());

			// Warmup
			render_canvas(c_new, BW, BH);
			render_canvas(c_old, BW, BH);

			const auto t0 = std::chrono::steady_clock::now();
			for (int i = 0; i < ITERS; ++i) render_canvas(c_new, BW, BH);
			const auto t1 = std::chrono::steady_clock::now();
			for (int i = 0; i < ITERS; ++i) render_canvas(c_old, BW, BH);
			const auto t2 = std::chrono::steady_clock::now();

			const double new_ms = std::chrono::duration<double, std::milli>(t1 - t0).count() / ITERS;
			const double old_ms = std::chrono::duration<double, std::milli>(t2 - t1).count() / ITERS;
			std::cout << "Speed @ " << BW << "x" << BH << ": lullaby_curve_deform=" << new_ms
			          << " ms vs curve_warp=" << old_ms << " ms (" << (old_ms / std::max(0.01, new_ms))
			          << "x faster)" << std::endl;
			CHECK(new_ms < old_ms, "lullaby_curve_deform is faster than legacy curve_warp");
		}
	}

	if (g_failures == 0) {
		std::cout << "ALL T3.3 Curve Deformer tests passed!" << std::endl;
		return 0;
	}
	std::cerr << g_failures << " test(s) FAILED." << std::endl;
	return 1;
}
