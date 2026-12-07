/* === L U L L A B Y ======================================================= */
/*!	\file onion_shift_trace.cpp
**	\brief Advanced Onion Skin configuration, fast pixel filters, and in-memory
**	       Shift & Trace transform table.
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

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "onion_shift_trace.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#endif

using namespace synfig;

namespace synfigapp {

namespace {

template<typename T>
inline T clamp_v(T v, T lo, T hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

inline uint32_t color_channel_to_u8(ColorReal c)
{
	const float clamped = clamp_v(static_cast<float>(c), 0.0f, 1.0f);
	return static_cast<uint32_t>(clamped * 255.0f + 0.5f);
}

inline int abs_diff_u32(uint32_t a, uint32_t b)
{
	return a >= b ? static_cast<int>(a - b) : static_cast<int>(b - a);
}

} // anonymous namespace

/* === OnionSkinConfig ===================================================== */

OnionSkinConfig::OnionSkinConfig():
	tint_enabled(true),
	past_color(0.90f, 0.22f, 0.22f, 1.0f),
	future_color(0.18f, 0.78f, 0.35f, 1.0f),
	base_opacity(0.55f),
	falloff_curve(1.5f),
	outline_only(false),
	draw_on_top(false)
{
}

float
OnionSkinConfig::compute_opacity(int distance, int total_count) const
{
	if (distance <= 0)
		return 1.0f;

	const float base = clamp_v(base_opacity, 0.05f, 1.0f);
	const float curve = clamp_v(falloff_curve, 0.25f, 4.0f);
	const int denom = std::max(1, total_count);
	const int clamped_dist = clamp_v(distance, 1, denom);

	// Proximity t in (0, 1]: 1.0 for closest frame, 1/denom for farthest.
	const double t = 1.0 - static_cast<double>(clamped_dist - 1) / static_cast<double>(denom);
	const float alpha = static_cast<float>(static_cast<double>(base) * std::pow(t, static_cast<double>(curve)));
	return clamp_v(alpha, 0.04f, 1.0f);
}

Color
OnionSkinConfig::color_for_direction(int direction) const
{
	if (direction < 0)
		return past_color;
	if (direction > 0)
		return future_color;
	return Color::white();
}

bool
OnionSkinConfig::needs_pixel_filter(int direction) const
{
	if (direction == 0)
		return false;
	return tint_enabled || outline_only;
}

uint64_t
OnionSkinConfig::style_hash(int direction) const
{
	if (!needs_pixel_filter(direction))
		return 0;

	const Color c = color_for_direction(direction);
	const uint64_t r = color_channel_to_u8(c.get_r());
	const uint64_t g = color_channel_to_u8(c.get_g());
	const uint64_t b = color_channel_to_u8(c.get_b());
	const uint64_t flags =
		(tint_enabled ? 1ull : 0ull) |
		(outline_only ? 2ull : 0ull) |
		(direction < 0 ? 4ull : 8ull);

	// Non-zero deterministic hash mixing flags and 8-bit RGB
	uint64_t h = (flags << 32) | (r << 16) | (g << 8) | b;
	return h == 0 ? 1ull : h;
}

bool
OnionSkinConfig::operator==(const OnionSkinConfig& rhs) const
{
	return tint_enabled == rhs.tint_enabled
		&& outline_only == rhs.outline_only
		&& draw_on_top == rhs.draw_on_top
		&& std::fabs(base_opacity - rhs.base_opacity) < 1e-4f
		&& std::fabs(falloff_curve - rhs.falloff_curve) < 1e-4f
		&& color_channel_to_u8(past_color.get_r()) == color_channel_to_u8(rhs.past_color.get_r())
		&& color_channel_to_u8(past_color.get_g()) == color_channel_to_u8(rhs.past_color.get_g())
		&& color_channel_to_u8(past_color.get_b()) == color_channel_to_u8(rhs.past_color.get_b())
		&& color_channel_to_u8(future_color.get_r()) == color_channel_to_u8(rhs.future_color.get_r())
		&& color_channel_to_u8(future_color.get_g()) == color_channel_to_u8(rhs.future_color.get_g())
		&& color_channel_to_u8(future_color.get_b()) == color_channel_to_u8(rhs.future_color.get_b());
}

/* === ShiftTraceTransform ================================================= */

ShiftTraceTransform::ShiftTraceTransform():
	offset(0, 0),
	angle(Angle::zero()),
	pivot(0, 0),
	has_pivot(false)
{
}

bool
ShiftTraceTransform::is_identity() const
{
	const double rad = static_cast<double>(Angle::rad(angle).get());
	return offset.mag_squared() < 1e-10 && std::fabs(rad) < 1e-7;
}

Point
ShiftTraceTransform::apply_comp(const Point& p) const
{
	if (is_identity())
		return p;

	const double rad = static_cast<double>(Angle::rad(angle).get());
	const double c = std::cos(rad);
	const double s = std::sin(rad);
	const double dx = p[0] - pivot[0];
	const double dy = p[1] - pivot[1];
	return Point(
		pivot[0] + offset[0] + dx * c - dy * s,
		pivot[1] + offset[1] + dx * s + dy * c
	);
}

void
ShiftTraceTransform::to_pixel_matrix(
	const Vector& rend_tl,
	Real pw,
	Real ph,
	double& xx, double& yx,
	double& xy, double& yy,
	double& x0, double& y0 ) const
{
	if (is_identity() || std::fabs(pw) < 1e-12 || std::fabs(ph) < 1e-12) {
		xx = 1.0; yx = 0.0;
		xy = 0.0; yy = 1.0;
		x0 = 0.0; y0 = 0.0;
		return;
	}

	const double rad = static_cast<double>(Angle::rad(angle).get());
	const double c = std::cos(rad);
	const double s = std::sin(rad);

	const double pivot_px_x = (pivot[0] - rend_tl[0]) / pw;
	const double pivot_px_y = (pivot[1] - rend_tl[1]) / ph;
	const double offset_px_x = offset[0] / pw;
	const double offset_px_y = offset[1] / ph;

	xx = c;
	xy = -(ph / pw) * s;
	yx = (pw / ph) * s;
	yy = c;

	// x' = pivot_px_x + offset_px_x + xx*(x - pivot_px_x) + xy*(y - pivot_px_y)
	// y' = pivot_px_y + offset_px_y + yx*(x - pivot_px_x) + yy*(y - pivot_px_y)
	x0 = pivot_px_x + offset_px_x - (xx * pivot_px_x + xy * pivot_px_y);
	y0 = pivot_px_y + offset_px_y - (yx * pivot_px_x + yy * pivot_px_y);
}

/* === ShiftTraceTable ===================================================== */

ShiftTraceTable::ShiftTraceTable():
	enabled_(true)
{
}

int
ShiftTraceTable::frame_key(const Time& time, float fps)
{
	const double rate = (fps > 1e-4f) ? static_cast<double>(fps) : 24.0;
	return static_cast<int>(std::llround(static_cast<double>(time) * rate));
}

bool
ShiftTraceTable::has_transform(int frame) const
{
	TransformMap::const_iterator it = transforms_.find(frame);
	return it != transforms_.end() && !it->second.is_identity();
}

ShiftTraceTransform
ShiftTraceTable::get(int frame) const
{
	TransformMap::const_iterator it = transforms_.find(frame);
	if (it != transforms_.end())
		return it->second;
	return ShiftTraceTransform();
}

ShiftTraceTransform
ShiftTraceTable::get_effective(int frame) const
{
	if (!enabled_)
		return ShiftTraceTransform();
	return get(frame);
}

void
ShiftTraceTable::set(int frame, const ShiftTraceTransform& xform)
{
	if (xform.is_identity() && !xform.has_pivot)
		transforms_.erase(frame);
	else
		transforms_[frame] = xform;
}

void
ShiftTraceTable::set_offset(int frame, const Vector& offset)
{
	ShiftTraceTransform xform = get(frame);
	xform.offset = offset;
	set(frame, xform);
}

void
ShiftTraceTable::translate(int frame, const Vector& delta)
{
	ShiftTraceTransform xform = get(frame);
	xform.offset += delta;
	set(frame, xform);
}

void
ShiftTraceTable::set_angle(int frame, const Angle& angle)
{
	ShiftTraceTransform xform = get(frame);
	xform.angle = angle;
	set(frame, xform);
}

void
ShiftTraceTable::rotate(int frame, const Angle& delta)
{
	ShiftTraceTransform xform = get(frame);
	xform.angle += delta;
	set(frame, xform);
}

void
ShiftTraceTable::set_pivot(int frame, const Point& pivot)
{
	ShiftTraceTransform xform = get(frame);
	xform.pivot = pivot;
	xform.has_pivot = true;
	transforms_[frame] = xform;
}

void
ShiftTraceTable::reset_frame(int frame)
{
	transforms_.erase(frame);
}

void
ShiftTraceTable::reset_all()
{
	transforms_.clear();
}

std::vector<int>
ShiftTraceTable::modified_frames() const
{
	std::vector<int> result;
	result.reserve(transforms_.size());
	for (TransformMap::const_iterator it = transforms_.begin(); it != transforms_.end(); ++it) {
		if (!it->second.is_identity())
			result.push_back(it->first);
	}
	return result;
}

/* === Fast Premultiplied ARGB32 Pixel Filters ============================= */

void
apply_onion_tint_argb32(
	uint32_t* dst,
	const uint32_t* src,
	int width,
	int height,
	int dst_stride_px,
	int src_stride_px,
	const Color& tint )
{
	if (!dst || !src || width <= 0 || height <= 0)
		return;

	const uint32_t tr = color_channel_to_u8(tint.get_r());
	const uint32_t tg = color_channel_to_u8(tint.get_g());
	const uint32_t tb = color_channel_to_u8(tint.get_b());
	const uint32_t inv_tr = 255u - tr;
	const uint32_t inv_tg = 255u - tg;
	const uint32_t inv_tb = 255u - tb;

	for (int y = 0; y < height; ++y) {
		const uint32_t* srow = src + y * src_stride_px;
		uint32_t* drow = dst + y * dst_stride_px;
		for (int x = 0; x < width; ++x) {
			const uint32_t px = srow[x];
			const uint32_t a = px >> 24;
			if (a == 0u) {
				drow[x] = 0u;
				continue;
			}
			const uint32_t r = (px >> 16) & 0xffu;
			const uint32_t g = (px >> 8) & 0xffu;
			const uint32_t b = px & 0xffu;

			// Premultiplied luminance in [0, a]
			const uint32_t luma = (77u * r + 150u * g + 29u * b) >> 8;
			// Soft highlight lift (~0.55) for bright/white fills so dark strokes
			// take vivid tint while white fills turn into clean pastel tint.
			const uint32_t lift = (luma * 140u) >> 8;

			uint32_t out_r = (tr * a + inv_tr * lift + 127u) / 255u;
			uint32_t out_g = (tg * a + inv_tg * lift + 127u) / 255u;
			uint32_t out_b = (tb * a + inv_tb * lift + 127u) / 255u;
			if (out_r > a) out_r = a;
			if (out_g > a) out_g = a;
			if (out_b > a) out_b = a;

			drow[x] = (a << 24) | (out_r << 16) | (out_g << 8) | out_b;
		}
	}
}

void
apply_onion_outline_argb32(
	uint32_t* dst,
	const uint32_t* src,
	int width,
	int height,
	int dst_stride_px,
	int src_stride_px,
	const Color& tint,
	bool use_tint )
{
	if (!dst || !src || width <= 0 || height <= 0)
		return;

	const uint32_t tr = color_channel_to_u8(tint.get_r());
	const uint32_t tg = color_channel_to_u8(tint.get_g());
	const uint32_t tb = color_channel_to_u8(tint.get_b());

	for (int y = 0; y < height; ++y) {
		const int ym = (y > 0) ? (y - 1) : 0;
		const int yp = (y + 1 < height) ? (y + 1) : (height - 1);
		const uint32_t* row_c = src + y * src_stride_px;
		const uint32_t* row_u = src + ym * src_stride_px;
		const uint32_t* row_d = src + yp * src_stride_px;
		uint32_t* drow = dst + y * dst_stride_px;

		for (int x = 0; x < width; ++x) {
			const uint32_t pc = row_c[x];
			const uint32_t ac = pc >> 24;
			const int xm = (x > 0) ? (x - 1) : 0;
			const int xp = (x + 1 < width) ? (x + 1) : (width - 1);

			const uint32_t pl = row_c[xm];
			const uint32_t pr = row_c[xp];
			const uint32_t pu = row_u[x];
			const uint32_t pd = row_d[x];

			// Fast-skip empty transparent regions
			if ((ac | (pl >> 24) | (pr >> 24) | (pu >> 24) | (pd >> 24)) == 0u) {
				drow[x] = 0u;
				continue;
			}

			// Fast-skip flat interior pixels (exact match with all 4 neighbors)
			if (pc == pl && pc == pr && pc == pu && pc == pd) {
				drow[x] = 0u;
				continue;
			}

			const uint32_t rc = (pc >> 16) & 0xffu;
			const uint32_t gc = (pc >> 8) & 0xffu;
			const uint32_t bc = pc & 0xffu;

			const uint32_t neighbors[4] = { pl, pr, pu, pd };
			int max_edge = 0;
			for (int k = 0; k < 4; ++k) {
				const uint32_t pn = neighbors[k];
				const uint32_t an = pn >> 24;
				const int da = abs_diff_u32(ac, an);
				const int dr = abs_diff_u32(rc, (pn >> 16) & 0xffu);
				const int dg = abs_diff_u32(gc, (pn >> 8) & 0xffu);
				const int db = abs_diff_u32(bc, pn & 0xffu);
				const int dc = (dr + dg + db) >> 1;
				const int e = da > dc ? da : dc;
				if (e > max_edge)
					max_edge = e;
			}

			// Keep silhouette on the opaque side of alpha boundaries so lines
			// stay crisp and 1px wide rather than doubled across transparent air.
			if (ac == 0u && max_edge < 48) {
				drow[x] = 0u;
				continue;
			}

			if (max_edge < 18) {
				drow[x] = 0u;
				continue;
			}

			const uint32_t out_a = static_cast<uint32_t>(max_edge > 255 ? 255 : max_edge);
			uint32_t out_r, out_g, out_b;
			if (use_tint) {
				out_r = (tr * out_a + 127u) / 255u;
				out_g = (tg * out_a + 127u) / 255u;
				out_b = (tb * out_a + 127u) / 255u;
			} else if (ac > 0u) {
				out_r = (rc * out_a) / ac;
				out_g = (gc * out_a) / ac;
				out_b = (bc * out_a) / ac;
				if (out_r > out_a) out_r = out_a;
				if (out_g > out_a) out_g = out_a;
				if (out_b > out_a) out_b = out_a;
			} else {
				out_r = out_g = out_b = (out_a * 48u) / 255u;
			}

			drow[x] = (out_a << 24) | (out_r << 16) | (out_g << 8) | out_b;
		}
	}
}

} // namespace synfigapp
