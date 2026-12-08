/* === L U L L A B Y ======================================================= */
/*!	\file test/lullaby_particles.cpp
**	\brief Tests for T3.4 Deterministic Particles Layer (lullaby_particles):
**	       2,000 raindrops with custom child-canvas artwork, bit-identical
**	       frame-100 direct vs sequential 1..100 render, fallback sprite +
**	       prewarm, seed variation, and performance benchmark.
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

#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfig/filesystem_path.h>
#include <synfig/layer.h>
#include <synfig/layers/layer_pastecanvas.h>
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

static Canvas::Handle make_rain_scene(int w, int h, int seed, bool with_child_drop)
{
	Canvas::Handle root = Canvas::create();
	RendDesc rd;
	rd.set_wh(w, h);
	rd.set_tl(Point(-3.0, 2.25));
	rd.set_br(Point(3.0, -2.25));
	rd.set_frame_rate(24.0f);
	root->rend_desc() = rd;

	Layer::Handle raw = Layer::create("lullaby_particles");
	if (!raw)
		return Canvas::Handle();

	// 1000 particles/sec * 2.0s lifetime = 2000 simultaneous live raindrops at frame 100
	raw->set_param("rate", Real(1000.0));
	raw->set_param("lifetime", Real(2.0));
	raw->set_param("lifetime_variation", Real(0.1));
	raw->set_param("seed", int(seed));
	raw->set_param("emitter_origin", Point(0.0, 2.2));
	raw->set_param("emitter_size", Vector(6.0, 0.25));
	raw->set_param("velocity", Vector(0.15, -2.2));
	raw->set_param("velocity_spread", Vector(0.2, 0.3));
	raw->set_param("gravity", Vector(0.0, -1.6));
	raw->set_param("wind", Vector(0.35, 0.0));
	raw->set_param("scale", Real(1.0));
	raw->set_param("scale_variation", Real(0.25));
	raw->set_param("orient_to_velocity", bool(true));
	raw->set_param("fade_in", Real(0.05));
	raw->set_param("fade_out", Real(0.15));
	raw->set_param("max_particles", int(2000));

	if (with_child_drop) {
		Canvas::Handle sub = Canvas::create_inline(root);
		Layer::Handle drop = Layer::create("rectangle");
		if (drop) {
			// Elongated raindrop streak along local X axis (aligned to velocity)
			drop->set_param("point1", Point(-0.08, -0.018));
			drop->set_param("point2", Point(0.08, 0.018));
			drop->set_param("color", Color(0.25f, 0.65f, 1.0f, 0.85f));
			sub->push_back(drop);
		}
		Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(raw);
		if (pc)
			pc->set_sub_canvas(sub);
	}

	root->push_back(raw);
	return root;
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

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfig::Main synfig_main(root_path);

	const int W = 256, H = 192;
	const double FPS = 24.0;

	// 1. 2,000 raindrops: sequential frames 1..100 vs direct frame 100 render
	{
		Canvas::Handle seq_scene = make_rain_scene(W, H, 4242, true);
		Canvas::Handle direct_scene = make_rain_scene(W, H, 4242, true);
		CHECK(bool(seq_scene) && bool(direct_scene), "lullaby_particles rain scenes created");
		if (!seq_scene || !direct_scene)
			return 1;

		std::vector<Color> img_seq_100;
		for (int f = 1; f <= 100; ++f) {
			std::vector<Color> frame = render_at_time(seq_scene, Time(static_cast<double>(f) / FPS), W, H);
			if (f == 100)
				img_seq_100 = frame;
		}

		// Render ONLY frame 100 on a fresh scene without visiting frames 1..99
		const std::vector<Color> img_direct_100 = render_at_time(direct_scene, Time(100.0 / FPS), W, H);

		const size_t vis = count_visible_pixels(img_direct_100);
		CHECK(vis > (static_cast<size_t>(W) * H) / 20, "2000 raindrops visibly cover >5% of frame 100");
		CHECK(pixels_bit_identical(img_seq_100, img_direct_100),
		      "frame 100 direct render is 100% bit-identical to sequential frames 1..100");

		// Different seed produces distinct particle layout
		Canvas::Handle seed2_scene = make_rain_scene(W, H, 9999, true);
		const std::vector<Color> img_seed2 = render_at_time(seed2_scene, Time(100.0 / FPS), W, H);
		CHECK(!pixels_bit_identical(img_direct_100, img_seed2), "different seed produces distinct raindrops");
	}

	// 2. Fallback soft disc sprite (no child canvas) + prewarm on frame 0
	{
		Canvas::Handle fallback_scene = make_rain_scene(W, H, 1337, false);
		CHECK(bool(fallback_scene), "fallback particle scene created");
		if (fallback_scene) {
			Layer::Handle layer = fallback_scene->front();
			layer->set_param("prewarm", bool(true));
			const std::vector<Color> img0 = render_at_time(fallback_scene, Time(0.0), W, H);
			CHECK(count_visible_pixels(img0) > 200, "prewarm=true emits fallback particles at frame 0");

			layer->set_param("rate", Real(0.0));
			const std::vector<Color> img_empty = render_at_time(fallback_scene, Time(2.0), W, H);
			CHECK(count_visible_pixels(img_empty) == 0, "rate=0 produces completely transparent frame");
		}
	}

	// 3. Speed check: 2,000 raindrops @ 480x360
	{
		const int BW = 480, BH = 360;
		Canvas::Handle perf_scene = make_rain_scene(BW, BH, 4242, true);
		// Warmup
		render_at_time(perf_scene, Time(100.0 / FPS), BW, BH);

		const int ITERS = 5;
		const auto t0 = std::chrono::steady_clock::now();
		for (int i = 0; i < ITERS; ++i)
			render_at_time(perf_scene, Time((100.0 + i) / FPS), BW, BH);
		const auto t1 = std::chrono::steady_clock::now();
		const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count() / ITERS;
		std::cout << "Speed @ 480x360 (2000 raindrops): " << ms << " ms/frame" << std::endl;
		CHECK(ms < 150.0, "2000 raindrops render fast (<150ms/frame @ 480x360)");
	}

	if (g_failures > 0) {
		std::cerr << g_failures << " test(s) FAILED." << std::endl;
		return 1;
	}
	std::cout << "ALL T3.4 Particles Layer tests passed!" << std::endl;
	return 0;
}
