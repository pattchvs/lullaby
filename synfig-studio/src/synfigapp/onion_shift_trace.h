/* === L U L L A B Y ======================================================= */
/*!	\file onion_shift_trace.h
**	\brief Advanced Onion Skin configuration, fast pixel filters, and in-memory
**	       Shift & Trace transform table (never saved to document or final render).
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

#ifndef __SYNFIG_APP_ONION_SHIFT_TRACE_H
#define __SYNFIG_APP_ONION_SHIFT_TRACE_H

#include <cstdint>
#include <map>
#include <vector>

#include <synfig/angle.h>
#include <synfig/color.h>
#include <synfig/time.h>
#include <synfig/vector.h>

namespace synfigapp {

/*!	\struct OnionSkinConfig
**	\brief Display-only configuration for WorkArea onion skinning.
**
**	All settings affect only the WorkArea preview renderer and never modify
**	the saved canvas or final render output.
*/
struct OnionSkinConfig
{
	bool tint_enabled;
	synfig::Color past_color;
	synfig::Color future_color;
	float base_opacity;
	float falloff_curve;
	bool outline_only;
	bool draw_on_top;

	OnionSkinConfig();

	//! Computes opacity for an onion frame at distance 1..total_count
	//! (1 = closest frame, total_count = farthest frame).
	float compute_opacity(int distance, int total_count) const;

	//! Returns the tint color for direction (<0 past, >0 future).
	synfig::Color color_for_direction(int direction) const;

	//! Returns true when pixel-level filtering (tint or outline) is required
	//! for an onion frame with the given direction (<0 past, >0 future).
	bool needs_pixel_filter(int direction) const;

	//! Deterministic hash for caching filtered tile surfaces.
	//! Returns 0 when no pixel filter is active (direction == 0 or unfiltered).
	uint64_t style_hash(int direction) const;

	bool operator==(const OnionSkinConfig& rhs) const;
	bool operator!=(const OnionSkinConfig& rhs) const { return !(*this == rhs); }
};

/*!	\struct ShiftTraceTransform
**	\brief Temporary per-frame translation + rotation around a pivot in
**	       composition coordinates, held strictly in memory.
*/
struct ShiftTraceTransform
{
	synfig::Vector offset;
	synfig::Angle angle;
	synfig::Point pivot;
	bool has_pivot;

	ShiftTraceTransform();

	bool is_identity() const;

	//! Transforms a point in composition coordinates.
	synfig::Point apply_comp(const synfig::Point& p) const;

	//! Computes the 2D affine matrix in canvas pixel coordinates matching
	//! Cairo's matrix layout:
	//!   x' = xx * x + xy * y + x0
	//!   y' = yx * x + yy * y + y0
	void to_pixel_matrix(
		const synfig::Vector& rend_tl,
		synfig::Real pw,
		synfig::Real ph,
		double& xx, double& yx,
		double& xy, double& yy,
		double& x0, double& y0 ) const;
};

/*!	\class ShiftTraceTable
**	\brief Purely in-memory store mapping frame indices to temporary
**	       Shift & Trace transforms. Never serialized into .sif documents.
*/
class ShiftTraceTable
{
public:
	typedef std::map<int, ShiftTraceTransform> TransformMap;

private:
	bool enabled_;
	TransformMap transforms_;

public:
	ShiftTraceTable();

	//! Quantizes a Time into a stable integer frame key at the given FPS.
	static int frame_key(const synfig::Time& time, float fps);

	void set_enabled(bool enabled) { enabled_ = enabled; }
	bool is_enabled() const { return enabled_; }

	bool has_transform(int frame) const;
	ShiftTraceTransform get(int frame) const;
	//! Returns the active transform (identity if disabled or not present).
	ShiftTraceTransform get_effective(int frame) const;

	void set(int frame, const ShiftTraceTransform& xform);
	void set_offset(int frame, const synfig::Vector& offset);
	void translate(int frame, const synfig::Vector& delta);
	void set_angle(int frame, const synfig::Angle& angle);
	void rotate(int frame, const synfig::Angle& delta);
	void set_pivot(int frame, const synfig::Point& pivot);

	void reset_frame(int frame);
	void reset_all();

	bool empty() const { return transforms_.empty(); }
	size_t size() const { return transforms_.size(); }
	std::vector<int> modified_frames() const;
};

/*!	Fast premultiplied ARGB32 (Cairo FORMAT_ARGB32 native-endian 0xAARRGGBB)
**	tint filter for onion skin tiles.
**	- Transparent pixels (alpha == 0) remain 0.
**	- Dark ink strokes take the full tint color; lighter fills tint to a soft
**	  pastel so linework stays legible over filled regions.
*/
void apply_onion_tint_argb32(
	uint32_t* dst,
	const uint32_t* src,
	int width,
	int height,
	int dst_stride_px,
	int src_stride_px,
	const synfig::Color& tint );

/*!	Fast premultiplied ARGB32 outline-only filter for onion skin tiles.
**	Extracts shape contours and internal color boundaries using a clamped
**	4-neighbor alpha+color gradient so flat interiors become transparent
**	while strokes and silhouettes stay crisp and tile edges do not produce
**	spurious seams.
*/
void apply_onion_outline_argb32(
	uint32_t* dst,
	const uint32_t* src,
	int width,
	int height,
	int dst_stride_px,
	int src_stride_px,
	const synfig::Color& tint,
	bool use_tint );

} // namespace synfigapp

#endif // __SYNFIG_APP_ONION_SHIFT_TRACE_H
