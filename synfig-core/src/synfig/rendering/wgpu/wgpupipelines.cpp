/* === L U L L A B Y ======================================================= */
/*!	\file synfig/rendering/wgpu/wgpupipelines.cpp
**	\brief Production WGSL Shaders (Premultiplied RGBA16Float + Single-Pass MSAA Contours)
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

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif
#include "wgpupipelines.h"
#endif

namespace synfig
{
namespace rendering
{
namespace wgpu
{

namespace {

const char* WGSL_FULLSCREEN_VS = R"(
@vertex
fn vs_fullscreen(@builtin(vertex_index) vid: u32) -> @builtin(position) vec4<f32> {
    let x = f32((vid & 1u) << 2u) - 1.0;
    let y = f32((vid & 2u) << 1u) - 1.0;
    return vec4<f32>(x, y, 0.0, 1.0);
}
)";

// Complete 1:1 port of synfig::Color::blend plus premultiplied<->straight conversion helpers.
// SurfaceWGPU textures store PREMULTIPLIED RGBA16Float (r*a, g*a, b*a, a).
const char* WGSL_SYNFIG_BLEND = R"(
const COLOR_EPSILON: f32 = 0.000001;

fn cook(c: vec4<f32>) -> vec4<f32> {
    return vec4<f32>(c.rgb * c.a, c.a);
}

fn uncook(c: vec4<f32>) -> vec4<f32> {
    if (abs(c.a) > COLOR_EPSILON) {
        return vec4<f32>(c.rgb / c.a, c.a);
    }
    return vec4<f32>(0.0, 0.0, 0.0, 0.0);
}

fn rgb_to_yuv(rgb: vec3<f32>) -> vec3<f32> {
    let y = rgb.r * 0.299 + rgb.g * 0.587 + rgb.b * 0.114;
    let u = rgb.r * -0.168736 + rgb.g * -0.331264 + rgb.b * 0.5;
    let v = rgb.r * 0.5 + rgb.g * -0.418688 + rgb.b * -0.081312;
    return vec3<f32>(y, u, v);
}

fn yuv_to_rgb(yuv: vec3<f32>) -> vec3<f32> {
    let r = yuv.x + yuv.z * 1.402;
    let g = yuv.x + yuv.y * -0.344136 + yuv.z * -0.714136;
    let b = yuv.x + yuv.y * 1.772;
    return vec3<f32>(r, g, b);
}

fn blend_composite_straight(src: vec4<f32>, dst: vec4<f32>, amount: f32) -> vec4<f32> {
    let a_src = src.a * amount;
    let a_dst = dst.a;
    let inv_a_src = 1.0 - a_src;
    let a_out = a_src + a_dst * inv_a_src;
    if (abs(a_out) > COLOR_EPSILON) {
        let rgb = (src.rgb * a_src + dst.rgb * (a_dst * inv_a_src)) / a_out;
        return vec4<f32>(rgb, a_out);
    }
    return vec4<f32>(0.0, 0.0, 0.0, 0.0);
}

fn blend_straight_straight(src: vec4<f32>, bg: vec4<f32>, amount: f32) -> vec4<f32> {
    let a_out = (src.a - bg.a) * amount + bg.a;
    if (abs(a_out) > COLOR_EPSILON) {
        let rgb = ((src.rgb * src.a - bg.rgb * bg.a) * amount + bg.rgb * bg.a) / a_out;
        return vec4<f32>(rgb, a_out);
    }
    return vec4<f32>(0.0, 0.0, 0.0, 0.0);
}

fn blend_onto_straight(a: vec4<f32>, b: vec4<f32>, amount: f32) -> vec4<f32> {
    let res = blend_composite_straight(a, vec4<f32>(b.rgb, 1.0), amount);
    return vec4<f32>(res.rgb, b.a);
}

// Blends two STRAIGHT colors and returns a STRAIGHT color.
fn blend_color_synfig_straight(src_in: vec4<f32>, dst: vec4<f32>, amount_in: f32, method: i32) -> vec4<f32> {
    if (abs(amount_in) <= COLOR_EPSILON) {
        return dst;
    }
    var a = src_in;
    var b = dst;
    var amount = amount_in;

    switch (method) {
        case 0: { return blend_composite_straight(a, b, amount); }
        case 1: { return blend_straight_straight(a, b, amount); }
        case 2: {
            let alpha = a.a * amount;
            return vec4<f32>(max(b.rgb, a.rgb * alpha), b.a);
        }
        case 3: {
            let alpha = a.a * amount;
            return vec4<f32>(min(b.rgb, (a.rgb - vec3<f32>(1.0)) * alpha + vec3<f32>(1.0)), b.a);
        }
        case 4: {
            let ba = b.a;
            let aa = a.a * amount;
            return vec4<f32>(b.rgb * ba + a.rgb * aa, ba);
        }
        case 5: {
            let ba = b.a;
            let aa = a.a * amount;
            return vec4<f32>(b.rgb * ba - a.rgb * aa, ba);
        }
        case 6: {
            if (amount < 0.0) { a = vec4<f32>(vec3<f32>(1.0) - a.rgb, a.a); amount = -amount; }
            let amt = amount * a.a;
            return vec4<f32>(((b.rgb * a.rgb) - b.rgb) * amt + b.rgb, b.a);
        }
        case 7: {
            let amt = amount * a.a;
            let div = b.rgb / (a.rgb + vec3<f32>(COLOR_EPSILON));
            return vec4<f32>((div - b.rgb) * amt + b.rgb, b.a);
        }
        case 8: {
            let ya = rgb_to_yuv(a.rgb);
            let yb = rgb_to_yuv(b.rgb);
            let temp = vec4<f32>(yuv_to_rgb(vec3<f32>(yb.x, ya.y, ya.z)), b.a);
            return (temp - b) * (amount * a.a) + b;
        }
        case 9: {
            let ya = rgb_to_yuv(a.rgb);
            let yb = rgb_to_yuv(b.rgb);
            let sb = length(yb.yz);
            let theta = atan2(ya.y, ya.z);
            let temp = vec4<f32>(yuv_to_rgb(vec3<f32>(yb.x, sb * sin(theta), sb * cos(theta))), b.a);
            return (temp - b) * (amount * a.a) + b;
        }
        case 10: {
            let ya = rgb_to_yuv(a.rgb);
            let yb = rgb_to_yuv(b.rgb);
            let sa = length(ya.yz);
            let sb = length(yb.yz);
            var uv = yb.yz;
            if (sb > 0.0) { uv = (uv / sb) * sa; }
            let temp = vec4<f32>(yuv_to_rgb(vec3<f32>(yb.x, uv.x, uv.y)), b.a);
            return (temp - b) * (amount * a.a) + b;
        }
        case 11: {
            let ya = rgb_to_yuv(a.rgb);
            let yb = rgb_to_yuv(b.rgb);
            let temp = vec4<f32>(yuv_to_rgb(vec3<f32>(ya.x, yb.y, yb.z)), b.a);
            return (temp - b) * (amount * a.a) + b;
        }
        case 12: {
            if (a.a == 0.0) { a.a = COLOR_EPSILON * amount; }
            else { a.a = a.a * amount; }
            return blend_composite_straight(b, a, 1.0);
        }
        case 13: { return blend_onto_straight(a, b, amount); }
        case 14: {
            if (a.a < b.a * amount) { return vec4<f32>(a.rgb, a.a * amount); }
            return b;
        }
        case 15: {
            if (a.a * amount > b.a) { return vec4<f32>(a.rgb, a.a * amount); }
            return b;
        }
        case 16: {
            if (amount < 0.0) { a = vec4<f32>(vec3<f32>(1.0) - a.rgb, a.a); amount = -amount; }
            let sc = vec3<f32>(1.0) - (vec3<f32>(1.0) - a.rgb) * (vec3<f32>(1.0) - b.rgb);
            return blend_onto_straight(vec4<f32>(sc, a.a), b, amount);
        }
        case 17: {
            if (amount < 0.0) { a = vec4<f32>(vec3<f32>(1.0) - a.rgb, a.a); amount = -amount; }
            let lo = b.rgb * (a.rgb * 2.0);
            let hi = vec3<f32>(1.0) - (vec3<f32>(1.0) - (a.rgb * 2.0 - vec3<f32>(1.0))) * (vec3<f32>(1.0) - b.rgb);
            let hl = select(lo, hi, a.rgb > vec3<f32>(0.5));
            return blend_onto_straight(vec4<f32>(hl, a.a), b, amount);
        }
        case 18: {
            let ba = b.a;
            let aa = a.a * amount;
            return vec4<f32>(abs(b.rgb * ba - a.rgb * aa), ba);
        }
        case 19: {
            let rm = vec4<f32>(b.rgb, (1.0 - a.a) * b.a);
            return blend_straight_straight(rm, b, amount);
        }
        case 20: {
            if (amount < 0.0) { a = vec4<f32>(vec3<f32>(1.0) - a.rgb, a.a); amount = -amount; }
            let rm = b.rgb * a.rgb;
            let rs = vec3<f32>(1.0) - (vec3<f32>(1.0) - a.rgb) * (vec3<f32>(1.0) - b.rgb);
            let ov = a.rgb * rs + (vec3<f32>(1.0) - a.rgb) * rm;
            return blend_onto_straight(vec4<f32>(ov, a.a), b, amount);
        }
        case 21: { return blend_straight_straight(vec4<f32>(a.rgb, a.a * b.a), b, amount); }
        case 22: {
            var ba = b.a;
            var aa = a.a * amount;
            let alpha = clamp(ba + aa, 0.0, 1.0);
            let k = select(0.0, 1.0 / alpha, abs(alpha) > 1e-8);
            aa = aa * k;
            ba = ba * k;
            return vec4<f32>(b.rgb * ba + a.rgb * aa, alpha);
        }
        case 23: {
            let rm = vec4<f32>(b.rgb, a.a * b.a);
            return blend_straight_straight(rm, b, amount);
        }
        case 24: {
            if (abs(a.a) <= 1e-5 || abs(b.a) <= 1e-5) {
                return blend_composite_straight(a, b, amount);
            }
            return vec4<f32>(b.rgb, (1.0 - amount) * b.a);
        }
        default: { return blend_composite_straight(a, b, amount); }
    }
}

// Blends two PREMULTIPLIED colors and returns a PREMULTIPLIED color.
fn blend_premul(src_pm: vec4<f32>, dst_pm: vec4<f32>, amount: f32, method: i32) -> vec4<f32> {
    if (method == 0) {
        // Fast exact premultiplied Porter-Duff SrcOver: src*amount + dst*(1 - src.a*amount)
        let s = src_pm * amount;
        return s + dst_pm * (1.0 - s.a);
    }
    return cook(blend_color_synfig_straight(uncook(src_pm), uncook(dst_pm), amount, method));
}
)";

} // anonymous namespace

std::string build_wgsl_blend()
{
	std::string s;
	s += WGSL_FULLSCREEN_VS;
	s += WGSL_SYNFIG_BLEND;
	s += R"(
struct BlendUniforms {
    dst_origin_x: i32, dst_origin_y: i32, offset_a_x: i32, offset_a_y: i32,
    offset_b_x: i32, offset_b_y: i32, has_a: i32, has_b: i32,
    rect_a_minx: i32, rect_a_miny: i32, rect_a_maxx: i32, rect_a_maxy: i32,
    rect_b_minx: i32, rect_b_miny: i32, rect_b_maxx: i32, rect_b_maxy: i32,
    blend_method: i32, is_straight: i32, _pad0: i32, _pad1: i32,
    amount: f32, _fpad0: f32, _fpad1: f32, _fpad2: f32,
};

@group(0) @binding(0) var<uniform> u: BlendUniforms;
@group(0) @binding(1) var tex_a: texture_2d<f32>;
@group(0) @binding(2) var tex_b: texture_2d<f32>;

@fragment
fn fs_main(@builtin(position) pos: vec4<f32>) -> @location(0) vec4<f32> {
    let p = vec2<i32>(i32(pos.x), i32(pos.y));

    var col_a = vec4<f32>(0.0);
    let in_a = (u.has_a != 0)
        && p.x >= u.rect_a_minx && p.x < u.rect_a_maxx
        && p.y >= u.rect_a_miny && p.y < u.rect_a_maxy;
    if (in_a) {
        let dims_a = vec2<i32>(textureDimensions(tex_a, 0));
        let pa = clamp(p + vec2<i32>(u.offset_a_x, u.offset_a_y), vec2<i32>(0), dims_a - vec2<i32>(1));
        col_a = textureLoad(tex_a, pa, 0);
    }

    let in_b = (u.has_b != 0)
        && p.x >= u.rect_b_minx && p.x < u.rect_b_maxx
        && p.y >= u.rect_b_miny && p.y < u.rect_b_maxy;

    if (in_b) {
        let dims_b = vec2<i32>(textureDimensions(tex_b, 0));
        let pb = clamp(p + vec2<i32>(u.offset_b_x, u.offset_b_y), vec2<i32>(0), dims_b - vec2<i32>(1));
        let col_b = textureLoad(tex_b, pb, 0);
        return blend_premul(col_b, col_a, u.amount, u.blend_method);
    }

    if (u.is_straight != 0 && in_a) {
        return blend_premul(vec4<f32>(0.0), col_a, u.amount, u.blend_method);
    }

    return col_a;
}
)";
	return s;
}

std::string build_wgsl_affine()
{
	std::string s;
	s += WGSL_FULLSCREEN_VS;
	s += WGSL_SYNFIG_BLEND;
	s += R"(
struct AffineUniforms {
    inv_m00: f32, inv_m10: f32, inv_m20: f32, _p0: f32,
    inv_m01: f32, inv_m11: f32, inv_m21: f32, _p1: f32,
    src_minx: i32, src_miny: i32, src_maxx: i32, src_maxy: i32,
    dst_origin_x: i32, dst_origin_y: i32, interpolation: i32, do_blend: i32,
    blend_method: i32, _ip0: i32, _ip1: i32, _ip2: i32,
    amount: f32, _fp0: f32, _fp1: f32, _fp2: f32,
};

@group(0) @binding(0) var<uniform> u: AffineUniforms;
@group(0) @binding(1) var tex_src: texture_2d<f32>;
@group(0) @binding(2) var tex_dst: texture_2d<f32>;

fn load_pm(coord: vec2<i32>, smin: vec2<i32>, smax: vec2<i32>) -> vec4<f32> {
    let c = clamp(coord, smin, smax - vec2<i32>(1));
    return textureLoad(tex_src, c, 0);
}

fn cubic_weight(t: f32) -> vec4<f32> {
    let t2 = t * t;
    let t3 = t2 * t;
    return vec4<f32>(
        -0.5 * t3 + t2 - 0.5 * t,
         1.5 * t3 - 2.5 * t2 + 1.0,
        -1.5 * t3 + 2.0 * t2 + 0.5 * t,
         0.5 * t3 - 0.5 * t2
    );
}

@fragment
fn fs_main(@builtin(position) pos: vec4<f32>) -> @location(0) vec4<f32> {
    let dp = vec2<i32>(i32(pos.x), i32(pos.y));
    var bg = vec4<f32>(0.0);
    if (u.do_blend != 0) {
        let dims_dst = vec2<i32>(textureDimensions(tex_dst, 0));
        let lp = clamp(dp - vec2<i32>(u.dst_origin_x, u.dst_origin_y), vec2<i32>(0), dims_dst - vec2<i32>(1));
        bg = textureLoad(tex_dst, lp, 0);
    }

    let sx = u.inv_m00 * pos.x + u.inv_m10 * pos.y + u.inv_m20;
    let sy = u.inv_m01 * pos.x + u.inv_m11 * pos.y + u.inv_m21;

    let fmin = vec2<f32>(f32(u.src_minx), f32(u.src_miny));
    let fmax = vec2<f32>(f32(u.src_maxx), f32(u.src_maxy));

    let edge_a = clamp(sx - fmin.x + 0.5, 0.0, 1.0)
               * clamp(fmax.x - sx + 0.5, 0.0, 1.0)
               * clamp(sy - fmin.y + 0.5, 0.0, 1.0)
               * clamp(fmax.y - sy + 0.5, 0.0, 1.0);
    if (edge_a <= 0.0) {
        return bg;
    }

    let smin = vec2<i32>(u.src_minx, u.src_miny);
    let smax = vec2<i32>(u.src_maxx, u.src_maxy);
    let sp = vec2<f32>(sx - 0.5, sy - 0.5);
    var sampled_pm = vec4<f32>(0.0);

    if (u.interpolation == 0) {
        let ip = vec2<i32>(i32(floor(sx)), i32(floor(sy)));
        sampled_pm = load_pm(ip, smin, smax);
    } else if (u.interpolation == 3) {
        let i0 = vec2<i32>(i32(floor(sp.x)), i32(floor(sp.y)));
        let f = sp - vec2<f32>(f32(i0.x), f32(i0.y));
        let wx = cubic_weight(f.x);
        let wy = cubic_weight(f.y);
        var acc = vec4<f32>(0.0);
        for (var ry: i32 = -1; ry <= 2; ry = ry + 1) {
            let cy = wy[ry + 1];
            var row = vec4<f32>(0.0);
            for (var rx: i32 = -1; rx <= 2; rx = rx + 1) {
                row = row + load_pm(i0 + vec2<i32>(rx, ry), smin, smax) * wx[rx + 1];
            }
            acc = acc + row * cy;
        }
        sampled_pm = acc;
    } else {
        let i0 = vec2<i32>(i32(floor(sp.x)), i32(floor(sp.y)));
        var f = sp - vec2<f32>(f32(i0.x), f32(i0.y));
        if (u.interpolation == 2) {
            f = 0.5 - 0.5 * cos(f * 3.14159265359);
        }
        let c00 = load_pm(i0, smin, smax);
        let c10 = load_pm(i0 + vec2<i32>(1, 0), smin, smax);
        let c01 = load_pm(i0 + vec2<i32>(0, 1), smin, smax);
        let c11 = load_pm(i0 + vec2<i32>(1, 1), smin, smax);
        sampled_pm = mix(mix(c00, c10, f.x), mix(c01, c11, f.x), f.y);
    }

    sampled_pm = sampled_pm * edge_a;

    if (u.do_blend != 0) {
        return blend_premul(sampled_pm, bg, u.amount, u.blend_method);
    }
    return sampled_pm;
}
)";
	return s;
}

std::string build_wgsl_blur(bool vertical)
{
	std::string s;
	s += WGSL_FULLSCREEN_VS;
	s += WGSL_SYNFIG_BLEND;
	s += R"(
struct BlurUniforms {
    offset_x: i32, offset_y: i32, radius: i32, do_blend: i32,
    dst_origin_x: i32, dst_origin_y: i32, blend_method: i32, is_cross_second: i32,
    src_minx: i32, src_miny: i32, src_maxx: i32, src_maxy: i32,
    amount: f32, weight_scale: f32, _fp0: f32, _fp1: f32,
    weights: array<vec4<f32>, 32>,
};

@group(0) @binding(0) var<uniform> u: BlurUniforms;
@group(0) @binding(1) var tex_src: texture_2d<f32>;
@group(0) @binding(2) var tex_dst: texture_2d<f32>;

fn get_weight(idx: i32) -> f32 {
    let v = u.weights[idx >> 2];
    let lane = idx & 3;
    if (lane == 0) { return v.x; }
    if (lane == 1) { return v.y; }
    if (lane == 2) { return v.z; }
    return v.w;
}

fn sample_pm(coord: vec2<i32>) -> vec4<f32> {
    if (coord.x < u.src_minx || coord.x >= u.src_maxx || coord.y < u.src_miny || coord.y >= u.src_maxy) {
        return vec4<f32>(0.0);
    }
    return textureLoad(tex_src, coord, 0);
}
)";
	if (!vertical) {
		s += R"(
@fragment
fn fs_main(@builtin(position) pos: vec4<f32>) -> @location(0) vec4<f32> {
    let p = vec2<i32>(i32(pos.x), i32(pos.y));
    let sc = p + vec2<i32>(u.offset_x, u.offset_y);
    var acc = sample_pm(sc) * get_weight(0);
    for (var i: i32 = 1; i <= u.radius; i = i + 1) {
        let w = get_weight(i);
        acc = acc + (sample_pm(sc - vec2<i32>(i, 0)) + sample_pm(sc + vec2<i32>(i, 0))) * w;
    }
    return acc * u.weight_scale;
}
)";
	} else {
		s += R"(
@fragment
fn fs_main(@builtin(position) pos: vec4<f32>) -> @location(0) vec4<f32> {
    let p = vec2<i32>(i32(pos.x), i32(pos.y));
    let sc = p + vec2<i32>(u.offset_x, u.offset_y);
    var acc = sample_pm(sc) * get_weight(0);
    for (var i: i32 = 1; i <= u.radius; i = i + 1) {
        let w = get_weight(i);
        acc = acc + (sample_pm(sc - vec2<i32>(0, i)) + sample_pm(sc + vec2<i32>(0, i))) * w;
    }
    acc = acc * u.weight_scale;

    if (u.do_blend != 0) {
        let dims_dst = vec2<i32>(textureDimensions(tex_dst, 0));
        let lp = clamp(p - vec2<i32>(u.dst_origin_x, u.dst_origin_y), vec2<i32>(0), dims_dst - vec2<i32>(1));
        let bg = textureLoad(tex_dst, lp, 0);
        return blend_premul(acc, bg, u.amount, u.blend_method);
    }
    return acc;
}
)";
	}
	return s;
}

std::string build_wgsl_colormatrix()
{
	std::string s;
	s += WGSL_FULLSCREEN_VS;
	s += WGSL_SYNFIG_BLEND;
	s += R"(
struct ColorMatrixUniforms {
    axis_r: vec4<f32>,
    axis_g: vec4<f32>,
    axis_b: vec4<f32>,
    axis_a: vec4<f32>,
    offset: vec4<f32>,
    src_offset_x: i32, src_offset_y: i32, has_src: i32, is_constant: i32,
    src_minx: i32, src_miny: i32, src_maxx: i32, src_maxy: i32,
};

@group(0) @binding(0) var<uniform> u: ColorMatrixUniforms;
@group(0) @binding(1) var tex_src: texture_2d<f32>;

@fragment
fn fs_main(@builtin(position) pos: vec4<f32>) -> @location(0) vec4<f32> {
    if (u.is_constant != 0 || u.has_src == 0) {
        return cook(u.offset);
    }
    let p = vec2<i32>(i32(pos.x), i32(pos.y));
    let sp = p - vec2<i32>(u.src_offset_x, u.src_offset_y);
    if (sp.x < u.src_minx || sp.x >= u.src_maxx || sp.y < u.src_miny || sp.y >= u.src_maxy) {
        return cook(u.offset);
    }
    let c = uncook(textureLoad(tex_src, sp, 0));
    let res = u.axis_r * c.r + u.axis_g * c.g + u.axis_b * c.b + u.axis_a * c.a + u.offset;
    return cook(res);
}
)";
	return s;
}

std::string build_wgsl_gamma()
{
	std::string s;
	s += WGSL_FULLSCREEN_VS;
	s += WGSL_SYNFIG_BLEND;
	s += R"(
struct GammaUniforms {
    gamma_r: f32, gamma_g: f32, gamma_b: f32, _fp0: f32,
    src_offset_x: i32, src_offset_y: i32, src_minx: i32, src_miny: i32,
    src_maxx: i32, src_maxy: i32, _ip0: i32, _ip1: i32,
};

@group(0) @binding(0) var<uniform> u: GammaUniforms;
@group(0) @binding(1) var tex_src: texture_2d<f32>;

fn apply_gamma(v: f32, g: f32) -> f32 {
    if (abs(g) <= 1e-6) { return 1.0; }
    if (abs(g - 1.0) <= 1e-6) { return v; }
    let mag = pow(max(abs(v), 0.0), g);
    let res = select(mag, -mag, v < 0.0);
    return clamp(res, -65000.0, 65000.0);
}

@fragment
fn fs_main(@builtin(position) pos: vec4<f32>) -> @location(0) vec4<f32> {
    let p = vec2<i32>(i32(pos.x), i32(pos.y));
    let sp = p - vec2<i32>(u.src_offset_x, u.src_offset_y);
    if (sp.x < u.src_minx || sp.x >= u.src_maxx || sp.y < u.src_miny || sp.y >= u.src_maxy) {
        return vec4<f32>(0.0);
    }
    let c = uncook(textureLoad(tex_src, sp, 0));
    let res = vec4<f32>(
        apply_gamma(c.r, u.gamma_r),
        apply_gamma(c.g, u.gamma_g),
        apply_gamma(c.b, u.gamma_b),
        c.a
    );
    return cook(res);
}
)";
	return s;
}

std::string build_wgsl_contour_geom()
{
	return R"(
struct ContourUniforms {
    origin_x: f32, origin_y: f32, inv_width: f32, inv_height: f32,
    quad_minx: f32, quad_miny: f32, quad_maxx: f32, quad_maxy: f32,
    premul_r: f32, premul_g: f32, premul_b: f32, premul_a: f32,
};

@group(0) @binding(0) var<uniform> u: ContourUniforms;

@vertex
fn vs_contour(@location(0) px: vec2<f32>) -> @builtin(position) vec4<f32> {
    let lx = (px.x - u.origin_x) * u.inv_width;
    let ly = (px.y - u.origin_y) * u.inv_height;
    return vec4<f32>(lx * 2.0 - 1.0, 1.0 - ly * 2.0, 0.0, 1.0);
}

@vertex
fn vs_cover(@builtin(vertex_index) vid: u32) -> @builtin(position) vec4<f32> {
    let x = f32((vid & 1u) << 2u) - 1.0;
    let y = f32((vid & 2u) << 1u) - 1.0;
    return vec4<f32>(x, y, 0.0, 1.0);
}

// Tight bounding-box quad for single-pass batched contours (avoids touching pixels outside target_rect!)
@vertex
fn vs_cover_quad(@builtin(vertex_index) vid: u32) -> @builtin(position) vec4<f32> {
    var px = u.quad_minx;
    var py = u.quad_miny;
    if (vid == 1u || vid == 3u || vid == 4u) { px = u.quad_maxx; }
    if (vid == 2u || vid == 4u || vid == 5u) { py = u.quad_maxy; }
    let lx = (px - u.origin_x) * u.inv_width;
    let ly = (py - u.origin_y) * u.inv_height;
    return vec4<f32>(lx * 2.0 - 1.0, 1.0 - ly * 2.0, 0.0, 1.0);
}

@fragment
fn fs_stencil() -> @location(0) vec4<f32> {
    return vec4<f32>(0.0);
}

@fragment
fn fs_cover() -> @location(0) vec4<f32> {
    return vec4<f32>(1.0, 1.0, 1.0, 1.0);
}

@fragment
fn fs_cover_direct() -> @location(0) vec4<f32> {
    return vec4<f32>(u.premul_r, u.premul_g, u.premul_b, u.premul_a);
}
)";
}

std::string build_wgsl_contour_composite()
{
	std::string s;
	s += WGSL_FULLSCREEN_VS;
	s += WGSL_SYNFIG_BLEND;
	s += R"(
struct ContourCompositeUniforms {
    color_r: f32, color_g: f32, color_b: f32, color_a: f32,
    amount: f32, _fp0: f32, _fp1: f32, _fp2: f32,
    dst_origin_x: i32, dst_origin_y: i32, do_blend: i32, blend_method: i32,
};

@group(0) @binding(0) var<uniform> u: ContourCompositeUniforms;
@group(0) @binding(1) var tex_cov: texture_2d<f32>;
@group(0) @binding(2) var tex_dst: texture_2d<f32>;

@fragment
fn fs_main(@builtin(position) pos: vec4<f32>) -> @location(0) vec4<f32> {
    let p = vec2<i32>(i32(pos.x), i32(pos.y));
    let lp = p - vec2<i32>(u.dst_origin_x, u.dst_origin_y);
    let dims_cov = vec2<i32>(textureDimensions(tex_cov, 0));
    let cov = textureLoad(tex_cov, clamp(lp, vec2<i32>(0), dims_cov - vec2<i32>(1)), 0).r;

    var bg_pm = vec4<f32>(0.0);
    if (u.do_blend != 0) {
        let dims_dst = vec2<i32>(textureDimensions(tex_dst, 0));
        bg_pm = textureLoad(tex_dst, clamp(lp, vec2<i32>(0), dims_dst - vec2<i32>(1)), 0);
    }

    if (cov <= COLOR_EPSILON) {
        return bg_pm;
    }

    let src_straight = vec4<f32>(u.color_r, u.color_g, u.color_b, u.color_a);
    if (u.do_blend != 0) {
        let out_s = blend_color_synfig_straight(src_straight, uncook(bg_pm), u.amount * cov, u.blend_method);
        return cook(out_s);
    }
    return cook(vec4<f32>(src_straight.rgb, src_straight.a * cov));
}
)";
	return s;
}

std::string build_wgsl_blit()
{
	std::string s;
	s += WGSL_FULLSCREEN_VS;
	s += R"(
@group(0) @binding(0) var tex_src: texture_2d<f32>;

@fragment
fn fs_main(@builtin(position) pos: vec4<f32>) -> @location(0) vec4<f32> {
    let p = vec2<i32>(i32(pos.x), i32(pos.y));
    let dims = vec2<i32>(textureDimensions(tex_src, 0));
    return textureLoad(tex_src, clamp(p, vec2<i32>(0), dims - vec2<i32>(1)), 0);
}
)";
	return s;
}

} /* end namespace wgpu */
} /* end namespace rendering */
} /* end namespace synfig */
