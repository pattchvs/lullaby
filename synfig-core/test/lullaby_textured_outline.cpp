/* === L U L L A B Y ======================================================= */
/*!	\file test/lullaby_textured_outline.cpp
**	\brief Tests for T3.5 Textured Outline Layer (lullaby_textured_outline):
**	       all built-in brush presets (Pencil, Chalk, Dry Brush, Charcoal,
**	       Soft Round), zero frame-to-frame flicker on static curves,
**	       variable BLinePoint width, looped splines, seed determinism,
**	       and performance check.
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
#include <synfig/main.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/surface.h>

using namespace synfig;

static int g_failures = 0;

#define CHECK(cond, msg) do { \
	if (!(cond)) { \
		std::cerr << "FAIL [" << __LINE__ << "]: " << (msg) << std::endl; \
		++g_failures; \
	} \
} while (0)

static std::vector<Color> render_at_time(const Canvas::Handle& canvas, Time t, int w, int h)
{
	RendDesc rd = canvas->rend_desc();
	rd.set_wh(w, h);
	canvas->set_time(t);

	rendering::Task::Handle task = canvas->build_rendering_task(ContextParams());
	std::vector<Color> pixels(static_cast<size_t>(w) * h, Color(0, 0, 0, 0));
	if (!task)
		return pixels;

	Vector p0 = rd.get_tl();
	Vector p1 = rd.get_br();
	if (p0[0] > p1[0] || p0[1] > p1[1]) {
		Matrix m;
		if (p0[0] > p1[0]) { m.m00 = -1.0; m.m20 = p0[0] + p1[0]; std::swap(p0[0], p1[0]); }
		if (p0[1] > p1[1]) { m.m11 = -1.0; m.m21 = p0[1] + p1[1]; std::swap(p0[1], p1[1]); }
		rendering::TaskTransformationAffine::Handle tr(new rendering::TaskTransformationAffine());
		tr->transformation->matrix = m;
		tr->sub_task() = task;
		task = tr;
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

static ValueBase make_curved_stroke(bool loop)
{
	std::vector<BLinePoint> pts(3);
	pts[0].set_vertex(Point(-2.0, -0.5));
	pts[0].set_tangent(Vector(1.2, 1.4));
	pts[0].set_width(0.4f);

	pts[1].set_vertex(Point(0.0, 0.9));
	pts[1].set_tangent(Vector(1.5, 0.0));
	pts[1].set_width(1.6f);

	pts[2].set_vertex(Point(2.0, -0.5));
	pts[2].set_tangent(Vector(1.2, -1.4));
	pts[2].set_width(0.4f);

	ValueBase vb;
	vb.set_list_of(pts);
	vb.set_loop(loop);
	return vb;
}

static bool pixels_bit_identical(const std::vector<Color>& a, const std::vector<Color>& b)
{
	if (a.size() != b.size())
		return false;
	for (size_t i = 0; i < a.size(); ++i) {
		if (a[i].get_r() != b[i].get_r()
		 || a[i].get_g() != b[i].get_g()
		 || a[i].get_b() != b[i].get_b()
		 || a[i].get_a() != b[i].get_a())
			return false;
	}
	return true;
}

static size_t count_visible_pixels(const std::vector<Color>& img)
{
	size_t n = 0;
	for (size_t i = 0; i < img.size(); ++i) {
		if (img[i].get_a() > 0.05f)
			++n;
	}
	return n;
}

static Canvas::Handle make_canvas(int w, int h)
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

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfig::Main synfig_main(root_path);

	const int W = 256, H = 192;

	// 1. All 5 built-in presets render visibly & produce distinct textures
	{
		Canvas::Handle canvas = make_canvas(W, H);
		Layer::Handle stroke = Layer::create("lullaby_textured_outline");
		CHECK(bool(stroke), "lullaby_textured_outline layer created");
		if (!stroke)
			return 1;

		stroke->set_param("bline", make_curved_stroke(false));
		stroke->set_param("color", Color(0.15f, 0.1f, 0.08f, 1.0f));
		stroke->set_param("width", Real(0.28));
		stroke->set_param("grain", Real(0.7));
		stroke->set_param("seed", int(2026));
		canvas->push_back(stroke);

		std::vector< std::vector<Color> > preset_imgs(5);
		for (int p = 0; p < 5; ++p) {
			stroke->set_param("brush_preset", p);
			preset_imgs[p] = render_at_time(canvas, Time(0.0), W, H);
			CHECK(count_visible_pixels(preset_imgs[p]) > 400, "preset renders visible textured stroke");
		}
		// Distinct presets must actually differ visually (not identical flat discs!)
		CHECK(!pixels_bit_identical(preset_imgs[0], preset_imgs[1]), "Pencil differs from Chalk");
		CHECK(!pixels_bit_identical(preset_imgs[0], preset_imgs[2]), "Pencil differs from Dry Brush");
		CHECK(!pixels_bit_identical(preset_imgs[1], preset_imgs[3]), "Chalk differs from Charcoal");
		CHECK(!pixels_bit_identical(preset_imgs[2], preset_imgs[4]), "Dry Brush differs from Soft Round");

		// 2. Zero frame-to-frame flicker when curve does not change!
		stroke->set_param("brush_preset", int(0)); // Pencil
		const std::vector<Color> f0 = render_at_time(canvas, Time(0.0), W, H);
		const int frames[] = { 1, 2, 12, 24, 48, 100 };
		bool all_identical = true;
		for (size_t i = 0; i < sizeof(frames) / sizeof(frames[0]); ++i) {
			const std::vector<Color> fi = render_at_time(canvas, Time(static_cast<double>(frames[i]) / 24.0), W, H);
			if (!pixels_bit_identical(f0, fi)) {
				all_identical = false;
				break;
			}
		}
		CHECK(all_identical, "static textured outline has ZERO flicker across frames 0..100");

		// 3. Seed sensitivity
		stroke->set_param("seed", int(9999));
		const std::vector<Color> f_seed2 = render_at_time(canvas, Time(0.0), W, H);
		CHECK(!pixels_bit_identical(f0, f_seed2), "changing seed produces a distinct texture pattern");

		// 4. Looped spline closes cleanly and covers significantly more pixels than open arc
		const size_t open_px = count_visible_pixels(f_seed2);
		stroke->set_param("bline", make_curved_stroke(true));
		const std::vector<Color> f_loop = render_at_time(canvas, Time(0.0), W, H);
		CHECK(count_visible_pixels(f_loop) > open_px + 200, "looped spline closes with bottom return segment");
	}

	// 5. Speed benchmark @ 480x360
	{
		const int BW = 480, BH = 360;
		Canvas::Handle canvas = make_canvas(BW, BH);
		Layer::Handle stroke = Layer::create("lullaby_textured_outline");
		stroke->set_param("bline", make_curved_stroke(false));
		stroke->set_param("width", Real(0.24));
		stroke->set_param("brush_preset", int(2)); // Dry Brush
		canvas->push_back(stroke);

		render_at_time(canvas, Time(0.0), BW, BH); // warmup
		const int ITERS = 10;
		const auto t0 = std::chrono::steady_clock::now();
		for (int i = 0; i < ITERS; ++i)
			render_at_time(canvas, Time(0.0), BW, BH);
		const auto t1 = std::chrono::steady_clock::now();
		const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count() / ITERS;
		std::cout << "Speed @ 480x360 (textured outline): " << ms << " ms/frame" << std::endl;
		CHECK(ms < 50.0, "textured outline renders fast (<50ms/frame @ 480x360)");
	}

	if (g_failures > 0) {
		std::cerr << g_failures << " test(s) FAILED." << std::endl;
		return 1;
	}
	std::cout << "ALL T3.5 Textured Outline tests passed!" << std::endl;
	return 0;
}
