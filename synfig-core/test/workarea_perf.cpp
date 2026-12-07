/*!	\file workarea_perf.cpp
**	\brief Unit tests for T2.1 work-area performance optimizations and proxies
**
**	\legal
**	Copyright (c) 2026 Lullaby contributors
**
**	This file is part of Lullaby, based on Synfig.
**
**	Synfig is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 2 of the License, or
**	(at your option) any later version.
**
**	Synfig is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with Synfig.  If not, see <https://www.gnu.org/licenses/>.
**	\endlegal
*/

#include <cmath>
#include <deque>
#include <vector>

#include <synfig/color.h>
#include <synfig/surface.h>
#include <synfig/rendering/surface.h>
#include <synfig/rendering/common/optimizer/optimizerproxysurface.h>
#include <synfig/rendering/software/surfacesw.h>
#include <synfig/rendering/software/function/blurtemplates.h>
#include <synfig/rendering/software/function/packedsurface.h>

#include "test_base.h"

using namespace synfig;
using namespace synfig::rendering;

static bool color_near(const Color &a, const Color &b, float eps = 1e-6f)
{
	return fabsf(a.get_r() - b.get_r()) <= eps
		&& fabsf(a.get_g() - b.get_g()) <= eps
		&& fabsf(a.get_b() - b.get_b()) <= eps
		&& fabsf(a.get_a() - b.get_a()) <= eps;
}

void test_blit_to_matches_color_blend()
{
	const int w = 16, h = 12;
	synfig::Surface src(w, h);
	synfig::Surface dst_fast(w, h);
	synfig::Surface dst_ref(w, h);

	for (int y = 0; y < h; ++y) {
		for (int x = 0; x < w; ++x) {
			float sa = (x % 4 == 0) ? 0.0f : (x % 4 == 1) ? 1.0f : 0.35f;
			float da = (y % 3 == 0) ? 0.0f : (y % 3 == 1) ? 1.0f : 0.6f;
			src[y][x] = Color(0.2f + 0.04f * x, 0.1f + 0.05f * y, 0.7f, sa);
			Color bg(0.8f - 0.03f * x, 0.3f, 0.2f + 0.05f * y, da);
			dst_fast[y][x] = bg;
			dst_ref[y][x] = bg;
		}
	}

	const Color::BlendMethod methods[] = { Color::BLEND_COMPOSITE, Color::BLEND_ADD_COMPOSITE };
	const float amounts[] = { 1.0f, 0.5f, 0.0f };

	for (Color::BlendMethod method : methods) {
		for (float amount : amounts) {
			synfig::Surface a = dst_fast;
			synfig::Surface b = dst_ref;
			synfig::Surface::alpha_pen pen(a.begin(), amount, method);
			src.blit_to(pen, 0, 0, w, h);

			for (int y = 0; y < h; ++y) {
				for (int x = 0; x < w; ++x) {
					Color expected = Color::blend(src[y][x], b[y][x], amount, method);
					ASSERT(color_near(a[y][x], expected, 1e-6f))
				}
			}
		}
	}
}

void test_packed_surface_roundtrip_discrete_and_float()
{
	// 8-bit discrete image
	synfig::Surface img(32, 24);
	for (int y = 0; y < 24; ++y)
		for (int x = 0; x < 32; ++x)
			img[y][x] = Color(((x * 7 + y) % 256) / 255.0f, ((y * 11) % 256) / 255.0f, 0.5f, 1.0f);

	software::PackedSurface packed;
	packed.set_pixels(&img[0][0], 32, 24);
	synfig::Surface out(32, 24);
	packed.get_pixels(&out[0][0]);
	for (int y = 0; y < 24; ++y)
		for (int x = 0; x < 32; ++x)
			ASSERT(color_near(img[y][x], out[y][x], 1e-4f))

	// Continuous >260 distinct float values
	synfig::Surface hdr(20, 20);
	for (int y = 0; y < 20; ++y)
		for (int x = 0; x < 20; ++x)
			hdr[y][x] = Color((y * 20 + x) / 400.0f, 0.25f, 0.75f, 1.0f);

	packed.set_pixels(&hdr[0][0], 20, 20);
	synfig::Surface hdr_out(20, 20);
	packed.get_pixels(&hdr_out[0][0]);
	for (int y = 0; y < 20; ++y)
		for (int x = 0; x < 20; ++x)
			ASSERT(color_near(hdr[y][x], hdr_out[y][x], 1e-6f))
}

void test_blur_box_ring_matches_deque()
{
	const int n = 128;
	std::vector<ColorReal> a(n), b(n);
	for (int i = 0; i < n; ++i)
		a[i] = b[i] = static_cast<ColorReal>(sin(i * 0.17) + 1.0);

	software::Array<ColorReal, 1> arr_a(a.data());
	arr_a.set_dim(n, 1);
	software::Array<ColorReal, 1> arr_b(b.data());
	arr_b.set_dim(n, 1);

	std::vector<ColorReal> ring;
	std::deque<ColorReal> dq;
	software::BlurTemplates::blur_box_discrete(arr_a, ring, 7);
	software::BlurTemplates::blur_box_discrete(arr_b, dq, 7);

	for (int i = 0; i < n; ++i)
		ASSERT(fabsf(a[i] - b[i]) == 0.0f)
}

void test_proxy_surface_cache_and_invalidation()
{
	OptimizerProxySurface::clear_cache();

	SurfaceSW::Handle big(new SurfaceSW());
	big->create(2048, 1024);
	big->get_surface().fill(Color(0.25f, 0.5f, 0.75f, 1.0f));
	big->touch();
	SurfaceResource::Handle src(new SurfaceResource(big));

	// Large surface gets downscaled proxy <= 512px preserving 2:1 aspect ratio.
	SurfaceResource::Handle p1 = OptimizerProxySurface::get_or_create_proxy(src, 512);
	ASSERT(p1 && p1 != src)
	ASSERT_EQUAL(512, p1->get_width())
	ASSERT_EQUAL(256, p1->get_height())

	// Second call hits cache and returns the exact same SurfaceResource handle.
	SurfaceResource::Handle p2 = OptimizerProxySurface::get_or_create_proxy(src, 512);
	ASSERT(p2 == p1)

	// Modifying the source bumps its version and invalidates the cached proxy.
	{
		SurfaceResource::LockWrite<SurfaceSW> wlock(src);
		wlock->get_surface().fill(Color(0.9f, 0.1f, 0.2f, 1.0f));
	}
	SurfaceResource::Handle p3 = OptimizerProxySurface::get_or_create_proxy(src, 512);
	ASSERT(p3 && p3 != p1)
	{
		SurfaceResource::LockRead<SurfaceSW> rlock(p3);
		ASSERT(color_near(rlock->get_surface()[10][10], Color(0.9f, 0.1f, 0.2f, 1.0f), 1e-4f))
	}

	// Small surface below max_dim is returned untouched.
	SurfaceResource::Handle same = OptimizerProxySurface::get_or_create_proxy(p3, 512);
	ASSERT(same == p3)

	OptimizerProxySurface::clear_cache();
}

int main()
{
	TEST_SUITE_BEGIN()
	TEST_FUNCTION(test_blit_to_matches_color_blend)
	TEST_FUNCTION(test_packed_surface_roundtrip_discrete_and_float)
	TEST_FUNCTION(test_blur_box_ring_matches_deque)
	TEST_FUNCTION(test_proxy_surface_cache_and_invalidation)
	TEST_SUITE_END()
	return tst_exit_status;
}
