/* === L U L L A B Y ======================================================= */
/*!	\file curve_deformation.h
**	\brief Vector curve deformation for Node Graph drawings (Harmony Curve deformers)
**
**	\legal
**	Copyright (c) 2026 Lullaby contributors
**
**	This file is part of Lullaby, a fork of Synfig Studio.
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
/* ========================================================================= */

#ifndef __LULLABY_CURVE_DEFORMATION_H
#define __LULLABY_CURVE_DEFORMATION_H

#include <cstdint>
#include <vector>

#include <synfig/blinepoint.h>
#include <synfig/matrix.h>
#include <synfig/rendering/primitive/contour.h>
#include <synfig/rendering/task.h>

namespace synfig {

//! Moves points with a curve: each point keeps its place along the rest curve and
//! its distance from it, measured on the deformed curve. Both have the same segments.
class CurveDeformation
{
public:
	CurveDeformation(const std::vector<BLinePoint>& rest, const std::vector<BLinePoint>& deformed);

	//! False when the curves cannot deform anything or are equal.
	bool is_active() const { return active; }

	//! Mix the curves into a cache key.
	void mix_hash(uint64_t& hash) const;

	Vector map(const Vector& p) const;

	//! End of a curve and the unit direction in which it leaves.
	static bool find_tip(const std::vector<BLinePoint>& points, Vector& tip, Vector& direction);
	//! Carry a point and a unit direction along with the curve.
	void carry(Vector& p, Vector& direction) const;

	//! Deform `src`, after placing it with `matrix`.
	rendering::Contour::Handle map(const rendering::Contour& src, const Matrix& matrix) const;

	//! Rebuild a drawing's task tree with deformed contours. `matrix` places the drawing in
	//! the space of the curves. Content that is not vector is only placed, not deformed.
	rendering::Task::Handle map(const rendering::Task::Handle& task, const Matrix& matrix) const;

private:
	struct Segment {
		Vector p[4]; // cubic Bezier
		Vector point(Real t) const;
		Vector tangent(Real t) const; // unit length
	};

	std::vector<Segment> rest;
	std::vector<Segment> deformed;
	std::vector<Vector> samples;
	Real length;
	bool active;

	static std::vector<Segment> make_segments(const std::vector<BLinePoint>& points);
	Vector map_direction(const Vector& p, const Vector& direction) const;
	void add_cubic(rendering::Contour& dst, const Vector& p0, const Vector& c0, const Vector& c1, const Vector& p1) const;
};

} // namespace synfig

#endif
