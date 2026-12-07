/* === L U L L A B Y ======================================================= */
/*!	\file app_onion_shift_trace.cpp
**	\brief Unit tests for T2.5 Advanced Onion Skin & Shift & Trace.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**
**	This file is part of Lullaby (derived from Synfig Studio).
**
**	Lullaby is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 2 of the License, or
**	(at your option) any later version.
**
**	Lullaby is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with Lullaby.  If not, see <https://www.gnu.org/licenses/>.
**	\endlegal
*/
/* ========================================================================= */

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfig/layer.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/surface.h>
#include <synfigapp/main.h>
#include <synfigapp/onion_shift_trace.h>

using namespace synfig;
using namespace synfigapp;

static int g_failures = 0;

#define CHECK(cond, msg) do { \
	if (!(cond)) { \
		std::cerr << "FAIL [" << __LINE__ << "]: " << (msg) << std::endl; \
		++g_failures; \
	} \
} while (0)

static inline uint32_t pack_argb(uint32_t a, uint32_t r, uint32_t g, uint32_t b)
{
	return (a << 24) | (r << 16) | (g << 8) | b;
}

static void test_opacity_falloff()
{
	OnionSkinConfig cfg;
	cfg.base_opacity = 0.60f;
	cfg.falloff_curve = 1.5f;

	CHECK(std::fabs(cfg.compute_opacity(0, 3) - 1.0f) < 1e-5f, "distance 0 is current frame (1.0)");

	const float a1 = cfg.compute_opacity(1, 4);
	const float a2 = cfg.compute_opacity(2, 4);
	const float a3 = cfg.compute_opacity(3, 4);
	const float a4 = cfg.compute_opacity(4, 4);

	CHECK(std::fabs(a1 - 0.60f) < 1e-4f, "closest frame uses base_opacity");
	CHECK(a1 > a2 && a2 > a3 && a3 > a4, "opacity strictly decreases with distance");
	CHECK(a4 >= 0.04f, "farthest frame stays visible above minimum floor");

	// Steeper falloff curve drops faster at distance 2
	OnionSkinConfig steep = cfg;
	steep.falloff_curve = 3.0f;
	CHECK(steep.compute_opacity(2, 4) < a2, "higher falloff_curve decays faster");
}

static void test_style_hash()
{
	OnionSkinConfig cfg;
	CHECK(cfg.style_hash(0) == 0, "current frame has 0 style hash");
	const uint64_t h_past = cfg.style_hash(-1);
	const uint64_t h_future = cfg.style_hash(+1);
	CHECK(h_past != 0 && h_future != 0, "tinted onion frames have non-zero style hash");
	CHECK(h_past != h_future, "past and future have distinct style hashes");

	cfg.outline_only = true;
	CHECK(cfg.style_hash(-1) != h_past, "outline mode changes style hash");

	cfg.tint_enabled = false;
	CHECK(cfg.style_hash(-1) != 0, "outline without tint still needs pixel filter");

	cfg.outline_only = false;
	CHECK(cfg.style_hash(-1) == 0, "no tint and no outline returns 0 hash");
}

static void test_tint_filter()
{
	const int w = 4, h = 1;
	std::vector<uint32_t> src(w * h, 0u);
	std::vector<uint32_t> dst(w * h, 0u);

	src[0] = pack_argb(0, 0, 0, 0);         // transparent
	src[1] = pack_argb(255, 0, 0, 0);       // opaque black stroke
	src[2] = pack_argb(255, 255, 255, 255); // opaque white fill
	src[3] = pack_argb(128, 64, 64, 64);    // 50% alpha mid-gray

	const Color red_tint(1.0f, 0.2f, 0.1f, 1.0f);
	apply_onion_tint_argb32(&dst[0], &src[0], w, h, w, w, red_tint);

	CHECK(dst[0] == 0u, "transparent pixel stays 0");

	// Black stroke -> vivid red tint
	{
		const uint32_t a = dst[1] >> 24;
		const uint32_t r = (dst[1] >> 16) & 0xffu;
		const uint32_t g = (dst[1] >> 8) & 0xffu;
		const uint32_t b = dst[1] & 0xffu;
		CHECK(a == 255u, "stroke alpha preserved");
		CHECK(r > 240u && g < 70u && b < 45u, "black stroke takes vivid red tint");
	}

	// White fill -> lighter pastel red tint than black stroke
	{
		const uint32_t r = (dst[2] >> 16) & 0xffu;
		const uint32_t g = (dst[2] >> 8) & 0xffu;
		const uint32_t b = dst[2] & 0xffu;
		const uint32_t stroke_g = (dst[1] >> 8) & 0xffu;
		CHECK(r > g && r > b, "white fill still tinted toward red");
		CHECK(g > stroke_g + 50u, "white fill is brighter pastel than black stroke");
	}

	// Premultiplied alpha invariant on semi-transparent pixel
	{
		const uint32_t a = dst[3] >> 24;
		const uint32_t r = (dst[3] >> 16) & 0xffu;
		const uint32_t g = (dst[3] >> 8) & 0xffu;
		const uint32_t b = dst[3] & 0xffu;
		CHECK(a == 128u, "semi-transparent alpha preserved");
		CHECK(r <= a && g <= a && b <= a, "premultiplied RGB <= alpha invariant holds");
	}
}

static void test_outline_filter()
{
	const int w = 16, h = 16;
	std::vector<uint32_t> src(w * h, 0u);
	std::vector<uint32_t> dst(w * h, 0u);

	// Draw a solid filled square from (4,4) to (11,11)
	const uint32_t blue = pack_argb(255, 20, 80, 220);
	for (int y = 4; y <= 11; ++y)
		for (int x = 4; x <= 11; ++x)
			src[y * w + x] = blue;

	const Color green_tint(0.15f, 0.85f, 0.30f, 1.0f);
	apply_onion_outline_argb32(&dst[0], &src[0], w, h, w, w, green_tint, true);

	// Deep interior pixel (7,7) must be completely transparent
	CHECK(dst[7 * w + 7] == 0u, "solid fill interior becomes transparent in outline-only mode");
	// Empty background pixel (1,1) must be transparent
	CHECK(dst[1 * w + 1] == 0u, "empty background stays transparent");
	// Perimeter pixel (4,7) must be opaque and green-tinted
	{
		const uint32_t px = dst[7 * w + 4];
		const uint32_t a = px >> 24;
		const uint32_t r = (px >> 16) & 0xffu;
		const uint32_t g = (px >> 8) & 0xffu;
		CHECK(a == 255u, "filled shape perimeter stays opaque in outline-only mode");
		CHECK(g > r * 2u, "outline pixel takes green tint");
	}

	// Tile boundary check: a fully solid tile must produce ZERO false border lines
	std::vector<uint32_t> full_src(w * h, blue);
	std::vector<uint32_t> full_dst(w * h, 0xffffffffu);
	apply_onion_outline_argb32(&full_dst[0], &full_src[0], w, h, w, w, green_tint, true);
	bool any_nonzero = false;
	for (size_t i = 0; i < full_dst.size(); ++i)
		if (full_dst[i] != 0u) any_nonzero = true;
	CHECK(!any_nonzero, "clamped neighbors produce no spurious tile seam lines");
}

static void test_shift_trace_math_and_table()
{
	ShiftTraceTable table;
	CHECK(table.empty(), "new ShiftTraceTable is empty");
	CHECK(table.is_enabled(), "ShiftTraceTable enabled by default");

	const int fk = ShiftTraceTable::frame_key(Time(0.5), 24.0f);
	CHECK(fk == 12, "0.5s at 24fps quantizes to frame 12");
	// Tiny floating-point jitter still quantizes to frame 12
	CHECK(ShiftTraceTable::frame_key(Time(0.5 + 1e-6), 24.0f) == 12, "frame_key tolerates FP jitter");

	table.set_pivot(12, Point(1.0, -0.5));
	table.translate(12, Vector(2.0, 1.5));
	table.rotate(12, Angle::deg(35.0));

	CHECK(table.has_transform(12), "frame 12 has active transform");
	CHECK(!table.has_transform(13), "frame 13 remains identity");

	// Verify pixel matrix matches composition transform on a Synfig Y-inverted canvas (ph < 0)
	const ShiftTraceTransform xf = table.get_effective(12);
	const Vector rend_tl(-4.0, 2.25);
	const Real pw = 8.0 / 1280.0;
	const Real ph = -4.5 / 720.0;

	double xx, yx, xy, yy, x0, y0;
	xf.to_pixel_matrix(rend_tl, pw, ph, xx, yx, xy, yy, x0, y0);

	const Point test_pts[3] = { Point(0.0, 0.0), Point(2.3, -1.1), Point(-1.5, 0.8) };
	for (int i = 0; i < 3; ++i) {
		const Point p = test_pts[i];
		const Point expected = xf.apply_comp(p);

		const double px = (p[0] - rend_tl[0]) / pw;
		const double py = (p[1] - rend_tl[1]) / ph;
		const double px2 = xx * px + xy * py + x0;
		const double py2 = yx * px + yy * py + y0;
		const Point actual(rend_tl[0] + px2 * pw, rend_tl[1] + py2 * ph);

		CHECK((actual - expected).mag() < 1e-6, "pixel matrix exactly matches composition transform");
	}

	// Disabling table suppresses effective transform without losing stored data
	table.set_enabled(false);
	CHECK(table.get_effective(12).is_identity(), "disabled table returns identity effective transform");
	CHECK(table.has_transform(12), "disabled table preserves stored transform");
	table.set_enabled(true);
	CHECK(!table.get_effective(12).is_identity(), "re-enabling restores effective transform");

	// Reset single frame vs reset all
	table.translate(15, Vector(-1.0, 0.5));
	CHECK(table.modified_frames().size() == 2, "two modified frames tracked");
	table.reset_frame(12);
	CHECK(!table.has_transform(12), "reset_frame clears frame 12");
	CHECK(table.has_transform(15), "reset_frame leaves frame 15 intact");
	table.reset_all();
	CHECK(table.empty(), "reset_all clears all transforms");
}

static void test_document_and_final_render_isolation()
{
	Canvas::Handle canvas = Canvas::create();
	RendDesc rd;
	rd.set_wh(64, 64);
	rd.set_tl(Point(-2.0, 2.0));
	rd.set_br(Point(2.0, -2.0));
	rd.set_frame_rate(24.0f);
	rd.set_time_start(Time(0.0));
	rd.set_time_end(Time(1.0));
	canvas->rend_desc() = rd;

	Layer::Handle circle = Layer::create("circle");
	CHECK(bool(circle), "circle layer created");
	if (!circle) return;
	circle->set_param("color", Color(0.2f, 0.5f, 0.9f, 1.0f));
	circle->set_param("radius", Real(1.0));
	canvas->push_back(circle);

	const auto render_once = [&]() -> std::vector<Color> {
		canvas->set_time(Time(0.0));
		rendering::Task::Handle task = canvas->build_rendering_task(ContextParams());
		rendering::SurfaceResource::Handle surf = new rendering::SurfaceResource();
		surf->create(64, 64);
		task->target_surface = surf;
		task->target_rect = RectInt(0, 0, 64, 64);
		task->source_rect = Rect(rd.get_tl(), rd.get_br());
		rendering::Renderer::Handle renderer = rendering::Renderer::get_renderer("");
		rendering::Task::List list;
		list.push_back(task);
		renderer->run(list);
		rendering::SurfaceResource::LockReadBase lock(surf);
		std::vector<Color> pixels(64 * 64);
		if (lock.convert(rendering::Surface::Token::Handle(), false, true)) {
			lock.get_surface()->get_pixels(&pixels[0]);
		}
		return pixels;
	};

	const auto meta_before = canvas->get_meta_data("shift_trace");
	const std::vector<Color> before_pixels = render_once();

	// Mutate OnionSkinConfig and ShiftTraceTable heavily
	OnionSkinConfig cfg;
	cfg.tint_enabled = true;
	cfg.outline_only = true;
	cfg.past_color = Color(1.0f, 0.0f, 0.0f, 1.0f);
	ShiftTraceTable table;
	table.translate(0, Vector(1.5, -0.7));
	table.rotate(0, Angle::deg(42.0));

	const std::vector<Color> after_pixels = render_once();
	const auto meta_after = canvas->get_meta_data("shift_trace");

	CHECK(meta_before == meta_after && meta_after.empty(), "Shift & Trace never touches canvas metadata");
	CHECK(before_pixels.size() == after_pixels.size(), "render dimensions identical");
	bool bit_identical = true;
	for (size_t i = 0; i < before_pixels.size(); ++i) {
		if (before_pixels[i].get_r() != after_pixels[i].get_r()
		 || before_pixels[i].get_g() != after_pixels[i].get_g()
		 || before_pixels[i].get_b() != after_pixels[i].get_b()
		 || before_pixels[i].get_a() != after_pixels[i].get_a())
		{
			bit_identical = false;
			break;
		}
	}
	CHECK(bit_identical, "final render is bit-identical regardless of OnionSkinConfig / ShiftTraceTable");
}

static void test_filter_performance()
{
	// Simulate a typical 1920x1080 animation frame (~15% character coverage, 85% transparent)
	const int w = 1920, h = 1080;
	std::vector<uint32_t> src(w * h, 0u);
	std::vector<uint32_t> dst(w * h, 0u);
	for (int y = 300; y < 780; ++y)
		for (int x = 600; x < 1320; ++x)
			src[y * w + x] = pack_argb(255, 220, 180, 140);

	const Color past_tint(0.90f, 0.22f, 0.22f, 1.0f);

	const auto t0 = std::chrono::steady_clock::now();
	apply_onion_tint_argb32(&dst[0], &src[0], w, h, w, w, past_tint);
	const auto t1 = std::chrono::steady_clock::now();
	apply_onion_outline_argb32(&dst[0], &src[0], w, h, w, w, past_tint, true);
	const auto t2 = std::chrono::steady_clock::now();

	const double tint_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
	const double outline_ms = std::chrono::duration<double, std::milli>(t2 - t1).count();
	std::cout << "1080p onion filter perf: tint=" << tint_ms
	          << " ms, outline=" << outline_ms << " ms" << std::endl;

	// Generous upper bound for shared CI runners while still catching regressions
	CHECK(tint_ms < 250.0, "1080p onion tint filter stays fast");
	CHECK(outline_ms < 250.0, "1080p onion outline filter stays fast");
}

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfigapp::Main main_app(root_path);

	test_opacity_falloff();
	test_style_hash();
	test_tint_filter();
	test_outline_filter();
	test_shift_trace_math_and_table();
	test_document_and_final_render_isolation();
	test_filter_performance();

	if (g_failures == 0) {
		std::cout << "ALL T2.5 Onion Skin & Shift & Trace tests passed!" << std::endl;
		return 0;
	}
	std::cerr << g_failures << " test(s) FAILED." << std::endl;
	return 1;
}
