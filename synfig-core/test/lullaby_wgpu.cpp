/* === L U L L A B Y ======================================================= */
/*!	\file test/lullaby_wgpu.cpp
**	\brief Automated verification of the WebGPU Cobra rendering backend
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**
**	This file is part of Lullaby (derived from Synfig Studio).
**
**	Lullaby is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**	\endlegal
*/
/* ========================================================================= */

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <vector>

#include <synfig/main.h>
#include <synfig/surface.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/surface.h>
#include <synfig/rendering/software/surfacesw.h>
#include <synfig/rendering/common/task/taskblend.h>
#include <synfig/rendering/common/task/taskblur.h>
#include <synfig/rendering/common/task/taskcontour.h>
#include <synfig/rendering/common/task/taskpixelprocessor.h>
#include <synfig/rendering/common/task/tasktransformation.h>

#ifdef WITH_WGPU
#include <synfig/rendering/wgpu/rendererwgpu.h>
#include <synfig/rendering/wgpu/surfacewgpu.h>
#include <synfig/rendering/wgpu/wgpucontext.h>
#endif

#include "test_base.h"

using namespace synfig;
using namespace rendering;

#ifdef WITH_WGPU

namespace {

SurfaceResource::Handle make_sw_resource(int w, int h, const std::vector<Color>& pixels)
{
	SurfaceSW::Handle sw = new SurfaceSW();
	sw->assign(pixels.data(), w, h);
	return new SurfaceResource(sw);
}

std::vector<Color> read_resource(const SurfaceResource::Handle& res, int w, int h)
{
	std::vector<Color> out(static_cast<size_t>(w) * h, Color::alpha());
	SurfaceResource::LockReadBase lock(res);
	if (lock.convert(rendering::Surface::Token::Handle(), false, true)) {
		const rendering::Surface* s = lock.get_surface();
		if (s) {
			if (const Color* p = s->get_pixels_pointer()) {
				out.assign(p, p + out.size());
			} else {
				s->get_pixels(out.data());
			}
		}
	}
	return out;
}

double mean_abs_diff(const std::vector<Color>& a, const std::vector<Color>& b)
{
	if (a.size() != b.size() || a.empty()) return 1e9;
	double sum = 0.0;
	for (size_t i = 0; i < a.size(); ++i) {
		sum += std::fabs(a[i].get_r() - b[i].get_r());
		sum += std::fabs(a[i].get_g() - b[i].get_g());
		sum += std::fabs(a[i].get_b() - b[i].get_b());
		sum += std::fabs(a[i].get_a() - b[i].get_a());
	}
	return sum / static_cast<double>(a.size() * 4);
}

double max_abs_diff(const std::vector<Color>& a, const std::vector<Color>& b)
{
	if (a.size() != b.size() || a.empty()) return 1e9;
	double m = 0.0;
	for (size_t i = 0; i < a.size(); ++i) {
		m = std::max<double>(m, std::fabs(a[i].get_r() - b[i].get_r()));
		m = std::max<double>(m, std::fabs(a[i].get_g() - b[i].get_g()));
		m = std::max<double>(m, std::fabs(a[i].get_b() - b[i].get_b()));
		m = std::max<double>(m, std::fabs(a[i].get_a() - b[i].get_a()));
	}
	return m;
}

void set_task_rect(const Task::Handle& t, int w, int h)
{
	t->target_rect = RectInt(0, 0, w, h);
	t->source_rect = Rect(0, 0, w, h);
}

TaskSurface::Handle wrap_surface(const SurfaceResource::Handle& res, int w, int h)
{
	TaskSurface::Handle ts = new TaskSurface();
	ts->target_surface = res;
	set_task_rect(ts, w, h);
	return ts;
}

void test_half_float_codec()
{
	const float cases[] = { 0.0f, -0.0f, 1.0f, -1.0f, 0.5f, 0.25f, 0.125f, 2.75f, 100.0f, -42.5f, 0.0001f };
	for (float v : cases) {
		const uint16_t h = wgpu::float_to_half(v);
		const float back = wgpu::half_to_float(h);
		const float tol = std::max(1e-3f, std::fabs(v) * 2e-3f);
		ASSERT(std::fabs(back - v) <= tol);
	}
}

void test_surface_roundtrip()
{
	const int w = 64, h = 48;
	std::vector<Color> pixels(w * h);
	for (int y = 0; y < h; ++y)
		for (int x = 0; x < w; ++x)
			pixels[y * w + x] = Color(x / 63.0f, y / 47.0f, 0.5f, 0.25f + 0.75f * (x / 63.0f));

	SurfaceSW::Handle sw = new SurfaceSW();
	ASSERT(sw->assign(pixels.data(), w, h));

	SurfaceWGPU::Handle gpu = new SurfaceWGPU();
	ASSERT(gpu->assign(*sw));

	SurfaceWGPU::Handle gpu_copy = new SurfaceWGPU();
	ASSERT(gpu_copy->assign(*gpu));

	std::vector<Color> back(w * h);
	ASSERT(gpu_copy->get_pixels(back.data()));

	const double mad = max_abs_diff(pixels, back);
	std::cout << "  SurfaceWGPU roundtrip max_diff=" << mad << std::endl;
	ASSERT(mad < 0.002);
}

void test_blend_modes(const Renderer::Handle& sw_r, const Renderer::Handle& gpu_r)
{
	const int w = 64, h = 64;
	std::vector<Color> pix_a(w * h), pix_b(w * h);
	for (int y = 0; y < h; ++y) {
		for (int x = 0; x < w; ++x) {
			pix_a[y * w + x] = Color(0.8f * x / 63.0f, 0.3f, 0.6f * y / 63.0f, 0.75f);
			pix_b[y * w + x] = Color(0.2f, 0.9f * y / 63.0f, 0.4f * x / 63.0f, 0.6f);
		}
	}

	const Color::BlendMethod methods[] = {
		Color::BLEND_COMPOSITE,
		Color::BLEND_STRAIGHT,
		Color::BLEND_ONTO,
		Color::BLEND_BEHIND,
		Color::BLEND_MULTIPLY,
		Color::BLEND_SCREEN,
		Color::BLEND_OVERLAY,
		Color::BLEND_HARD_LIGHT,
		Color::BLEND_ADD,
		Color::BLEND_ADD_COMPOSITE,
		Color::BLEND_SUBTRACT,
		Color::BLEND_DIFFERENCE,
		Color::BLEND_BRIGHTEN,
		Color::BLEND_DARKEN,
		Color::BLEND_COLOR,
		Color::BLEND_LUMINANCE,
		Color::BLEND_ALPHA_OVER,
		Color::BLEND_ALPHA
	};

	for (Color::BlendMethod m : methods) {
		auto run_one = [&](const Renderer::Handle& r) {
			SurfaceResource::Handle ra = make_sw_resource(w, h, pix_a);
			SurfaceResource::Handle rb = make_sw_resource(w, h, pix_b);
			SurfaceResource::Handle rc = new SurfaceResource(new SurfaceSW());
			rc->create(w, h);

			TaskBlend::Handle tb = new TaskBlend();
			tb->blend_method = m;
			tb->amount = 0.8f;
			tb->sub_task_a() = wrap_surface(ra, w, h);
			tb->sub_task_b() = wrap_surface(rb, w, h);
			tb->target_surface = rc;
			set_task_rect(tb, w, h);

			ASSERT(r->run(tb, true));
			return read_resource(rc, w, h);
		};

		const auto sw_out = run_one(sw_r);
		const auto gpu_out = run_one(gpu_r);
		const double mad = mean_abs_diff(sw_out, gpu_out);
		if (mad >= 0.005) {
			std::cerr << "Blend mismatch for method " << static_cast<int>(m) << ": mean_diff=" << mad << std::endl;
		}
		ASSERT(mad < 0.005);
	}
	std::cout << "  TaskBlendWGPU (18 blend modes) passed!" << std::endl;
}

void test_colormatrix_and_gamma(const Renderer::Handle& sw_r, const Renderer::Handle& gpu_r)
{
	const int w = 64, h = 48;
	std::vector<Color> pix(w * h);
	for (int y = 0; y < h; ++y)
		for (int x = 0; x < w; ++x)
			pix[y * w + x] = Color(0.1f + 0.8f * x / 63.0f, 0.2f + 0.7f * y / 47.0f, 0.5f, 0.9f);

	// ColorMatrix
	{
		ColorMatrix cm;
		cm.set_scale(0.8f, 1.1f, 0.6f, 0.9f);
		cm.set_translate(0.05f, -0.02f, 0.1f, 0.0f);

		auto run_one = [&](const Renderer::Handle& r) {
			SurfaceResource::Handle src = make_sw_resource(w, h, pix);
			SurfaceResource::Handle dst = new SurfaceResource(new SurfaceSW());
			dst->create(w, h);
			TaskPixelColorMatrix::Handle t = new TaskPixelColorMatrix();
			t->matrix = cm;
			t->sub_task() = wrap_surface(src, w, h);
			t->target_surface = dst;
			set_task_rect(t, w, h);
			ASSERT(r->run(t, true));
			return read_resource(dst, w, h);
		};
		const double mad = max_abs_diff(run_one(sw_r), run_one(gpu_r));
		std::cout << "  TaskPixelColorMatrixWGPU max_diff=" << mad << std::endl;
		ASSERT(mad < 0.004);
	}

	// Gamma
	{
		auto run_one = [&](const Renderer::Handle& r) {
			SurfaceResource::Handle src = make_sw_resource(w, h, pix);
			SurfaceResource::Handle dst = new SurfaceResource(new SurfaceSW());
			dst->create(w, h);
			TaskPixelGamma::Handle t = new TaskPixelGamma();
			t->gamma.set_r(2.2f);
			t->gamma.set_g(1.8f);
			t->gamma.set_b(0.5f);
			t->sub_task() = wrap_surface(src, w, h);
			t->target_surface = dst;
			set_task_rect(t, w, h);
			ASSERT(r->run(t, true));
			return read_resource(dst, w, h);
		};
		const double mad = max_abs_diff(run_one(sw_r), run_one(gpu_r));
		std::cout << "  TaskPixelGammaWGPU max_diff=" << mad << std::endl;
		ASSERT(mad < 0.004);
	}
}

void test_affine_and_blur(const Renderer::Handle& sw_r, const Renderer::Handle& gpu_r)
{
	const int w = 96, h = 96;
	std::vector<Color> pix(w * h, Color::alpha());
	for (int y = 20; y < 76; ++y)
		for (int x = 20; x < 76; ++x)
			pix[y * w + x] = Color(0.9f, 0.3f + 0.5f * ((x - 20) / 56.0f), 0.2f, 1.0f);

	// Affine rotation + scale
	{
		Matrix m;
		m.set_translate(-48.0, -48.0);
		Matrix rot; rot.set_rotate(Angle::deg(25.0));
		Matrix sc;  sc.set_scale(0.85, 0.85);
		Matrix tr;  tr.set_translate(50.0, 46.0);
		const Matrix xf = tr * sc * rot * m;

		auto run_one = [&](const Renderer::Handle& r) {
			SurfaceResource::Handle src = make_sw_resource(w, h, pix);
			SurfaceResource::Handle dst = new SurfaceResource(new SurfaceSW());
			dst->create(w, h);
			TaskTransformationAffine::Handle t = new TaskTransformationAffine();
			t->transformation->matrix = xf;
			t->interpolation = Color::INTERPOLATION_LINEAR;
			t->sub_task() = wrap_surface(src, w, h);
			t->target_surface = dst;
			set_task_rect(t, w, h);
			ASSERT(r->run(t, true));
			return read_resource(dst, w, h);
		};
		const double mad = mean_abs_diff(run_one(sw_r), run_one(gpu_r));
		std::cout << "  TaskTransformationAffineWGPU mean_diff=" << mad << std::endl;
		ASSERT(mad < 0.015);
	}

	// Separable Gaussian blur (inner rect with extra_size margin matching Cobra set_coords_sub_tasks)
	{
		auto run_one = [&](const Renderer::Handle& r) {
			SurfaceResource::Handle src = make_sw_resource(w, h, pix);
			SurfaceResource::Handle dst = new SurfaceResource(new SurfaceSW());
			dst->create(w, h);
			TaskBlur::Handle t = new TaskBlur();
			t->blur = Blur(Blur::FASTGAUSSIAN, Vector(8.0, 8.0));
			t->sub_task() = wrap_surface(src, w, h);
			t->target_surface = dst;
			t->target_rect = RectInt(16, 16, w - 16, h - 16);
			t->source_rect = Rect(16, 16, w - 16, h - 16);
			ASSERT(r->run(t, true));
			return read_resource(dst, w, h);
		};
		const double mad = mean_abs_diff(run_one(sw_r), run_one(gpu_r));
		std::cout << "  TaskBlurWGPU (FastGaussian) mean_diff=" << mad << std::endl;
		ASSERT(mad < 0.01);
	}
}

void test_contour_star(const Renderer::Handle& sw_r, const Renderer::Handle& gpu_r)
{
	const int w = 128, h = 128;
	auto make_star = [](Contour::WindingStyle style, bool invert) {
		std::shared_ptr<Contour> c = std::make_shared<Contour>();
		c->winding_style = style;
		c->invert = invert;
		c->antialias = true;
		c->color = Color(0.95f, 0.45f, 0.2f, 0.85f);
		// Self-intersecting 5-point pentagram star (exercises both NON_ZERO and EVEN_ODD!)
		for (int i = 0; i < 5; ++i) {
			const double ang = (i * 2) * (2.0 * 3.14159265358979323846 / 5.0) - 1.57079632679;
			const Vector pt(64.0 + 48.0 * std::cos(ang), 64.0 + 48.0 * std::sin(ang));
			if (i == 0) c->move_to(pt);
			else c->line_to(pt);
		}
		c->close();
		return c;
	};

	for (Contour::WindingStyle style : { Contour::WINDING_NON_ZERO, Contour::WINDING_EVEN_ODD }) {
		for (bool invert : { false, true }) {
			auto run_one = [&](const Renderer::Handle& r) {
				SurfaceResource::Handle dst = new SurfaceResource(new SurfaceSW());
				dst->create(w, h);
				TaskContour::Handle t = new TaskContour();
				t->contour = make_star(style, invert);
				t->target_surface = dst;
				set_task_rect(t, w, h);
				ASSERT(r->run(t, true));
				return read_resource(dst, w, h);
			};
			const double mad = mean_abs_diff(run_one(sw_r), run_one(gpu_r));
			std::cout << "  TaskContourWGPU (style=" << style << ", invert=" << invert
			          << ") mean_diff=" << mad << std::endl;
			ASSERT(mad < 0.015);
		}
	}
}

} // anonymous namespace

#endif // WITH_WGPU

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfig::Main synfig_main(root_path);

#ifndef WITH_WGPU
	std::cout << "Built without WITH_WGPU; skipping WebGPU tests." << std::endl;
	return 0;
#else
	test_half_float_codec();

	if (!RendererWGPU::is_available()) {
		std::cout << "No WebGPU adapter available on this host; skipping GPU execution tests." << std::endl;
		return 0;
	}

	std::cout << "WebGPU adapter: " << RendererWGPU::get_adapter_summary()
	          << " (hardware=" << (RendererWGPU::is_hardware_available() ? "yes" : "no") << ")" << std::endl;

	Renderer::Handle sw_r = Renderer::get_renderer("software");
	Renderer::Handle gpu_r = Renderer::get_renderer("gpu");
	ASSERT(sw_r && gpu_r);

	test_surface_roundtrip();
	test_blend_modes(sw_r, gpu_r);
	test_colormatrix_and_gamma(sw_r, gpu_r);
	test_affine_and_blur(sw_r, gpu_r);
	test_contour_star(sw_r, gpu_r);

	std::cout << "All WebGPU Cobra backend tests passed!" << std::endl;
	return 0;
#endif
}
