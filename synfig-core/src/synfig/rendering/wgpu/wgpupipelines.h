/* === L U L L A B Y ======================================================= */
/*!	\file synfig/rendering/wgpu/wgpupipelines.h
**	\brief Shared WGSL Shader Sources & Uniform Buffer Layouts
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

#ifndef __SYNFIG_RENDERING_WGPU_PIPELINES_H
#define __SYNFIG_RENDERING_WGPU_PIPELINES_H

#include <cstdint>
#include <string>

namespace synfig
{
namespace rendering
{
namespace wgpu
{

// All uniform structs use strict 16-byte std140 / WGSL uniform alignment.
// SurfaceWGPU stores PREMULTIPLIED RGBA16Float (r*a, g*a, b*a, a).

struct alignas(16) BlendUniforms {
	int32_t dst_origin_x, dst_origin_y, offset_a_x, offset_a_y;
	int32_t offset_b_x, offset_b_y, has_a, has_b;
	int32_t rect_a_minx, rect_a_miny, rect_a_maxx, rect_a_maxy;
	int32_t rect_b_minx, rect_b_miny, rect_b_maxx, rect_b_maxy;
	int32_t blend_method, is_straight, _pad0, _pad1;
	float amount, _fpad0, _fpad1, _fpad2;
};

struct alignas(16) AffineUniforms {
	float inv_m00, inv_m10, inv_m20, _p0;
	float inv_m01, inv_m11, inv_m21, _p1;
	int32_t src_minx, src_miny, src_maxx, src_maxy;
	int32_t dst_origin_x, dst_origin_y, interpolation, do_blend;
	int32_t blend_method, _ip0, _ip1, _ip2;
	float amount, _fp0, _fp1, _fp2;
};

constexpr int MAX_BLUR_TAPS = 128;

struct alignas(16) BlurUniforms {
	int32_t offset_x, offset_y, radius, do_blend;
	int32_t dst_origin_x, dst_origin_y, blend_method, is_cross_second;
	int32_t src_minx, src_miny, src_maxx, src_maxy;
	float amount, weight_scale, _fp0, _fp1;
	float weights[MAX_BLUR_TAPS];
};

struct alignas(16) ColorMatrixUniforms {
	float axis_r[4];
	float axis_g[4];
	float axis_b[4];
	float axis_a[4];
	float offset[4];
	int32_t src_offset_x, src_offset_y, has_src, is_constant;
	int32_t src_minx, src_miny, src_maxx, src_maxy;
};

struct alignas(16) GammaUniforms {
	float gamma_r, gamma_g, gamma_b, _fp0;
	int32_t src_offset_x, src_offset_y, src_minx, src_miny;
	int32_t src_maxx, src_maxy, _ip0, _ip1;
};

struct alignas(16) ContourUniforms {
	// Maps target pixel (px, py) -> NDC [-1, 1] AND carries tight cover quad + premultiplied color
	float origin_x, origin_y, inv_width, inv_height;
	float quad_minx, quad_miny, quad_maxx, quad_maxy;
	float premul_r, premul_g, premul_b, premul_a;
};

struct alignas(16) ContourCompositeUniforms {
	float color_r, color_g, color_b, color_a;
	float amount, _fp0, _fp1, _fp2;
	int32_t dst_origin_x, dst_origin_y, do_blend, blend_method;
};

std::string build_wgsl_blend();
std::string build_wgsl_affine();
std::string build_wgsl_blur(bool vertical);
std::string build_wgsl_colormatrix();
std::string build_wgsl_gamma();
std::string build_wgsl_contour_geom();
std::string build_wgsl_contour_composite();
std::string build_wgsl_blit();

} /* end namespace wgpu */
} /* end namespace rendering */
} /* end namespace synfig */

#endif /* __SYNFIG_RENDERING_WGPU_PIPELINES_H */
