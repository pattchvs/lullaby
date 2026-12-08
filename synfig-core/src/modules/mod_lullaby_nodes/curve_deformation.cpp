/* === L U L L A B Y ======================================================= */
/*!	\file curve_deformation.cpp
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

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "curve_deformation.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <synfig/rendering/common/task/taskcontour.h>
#include <synfig/rendering/common/task/tasktransformation.h>

using namespace synfig;

namespace {

const int SAMPLES = 24; // per segment, to find the closest one before refining

inline Vector normal_of(const Vector& t) { return Vector(-t[1], t[0]); }

inline Vector lerp(const Vector& a, const Vector& b, Real t) { return a + (b - a)*t; }

} // anonymous namespace

Vector
CurveDeformation::Segment::point(Real t) const
{
	const Real s = 1.0 - t;
	return p[0]*(s*s*s) + p[1]*(3.0*s*s*t) + p[2]*(3.0*s*t*t) + p[3]*(t*t*t);
}

Vector
CurveDeformation::Segment::tangent(Real t) const
{
	const Real s = 1.0 - t;
	Vector d = (p[1] - p[0])*(s*s) + (p[2] - p[1])*(2.0*s*t) + (p[3] - p[2])*(t*t);
	// A handle of zero length leaves no direction at that end.
	if (d.mag_squared() < 1e-16)
		d = t < 0.5 ? p[2] - p[0] : p[3] - p[1];
	if (d.mag_squared() < 1e-16)
		d = p[3] - p[0];
	const Real mag = d.mag();
	return mag > 1e-8 ? d/mag : Vector(1.0, 0.0);
}

std::vector<CurveDeformation::Segment>
CurveDeformation::make_segments(const std::vector<BLinePoint>& points)
{
	std::vector<Segment> result;
	for (size_t i = 1; i < points.size(); ++i) {
		Segment s;
		s.p[0] = points[i - 1].get_vertex();
		s.p[1] = s.p[0] + points[i - 1].get_tangent2()/3.0;
		s.p[3] = points[i].get_vertex();
		s.p[2] = s.p[3] - points[i].get_tangent1()/3.0;
		result.push_back(s);
	}
	return result;
}

CurveDeformation::CurveDeformation(const std::vector<BLinePoint>& rest_points, const std::vector<BLinePoint>& deformed_points):
	rest(make_segments(rest_points)),
	deformed(make_segments(deformed_points)),
	length(0.0),
	active(false)
{
	if (rest.empty() || rest.size() != deformed.size())
		return;
	for (const Segment& s : rest)
		for (int i = 0; i <= SAMPLES; ++i) {
			samples.push_back(s.point(Real(i)/SAMPLES));
			if (i)
				length += (samples.back() - samples[samples.size() - 2]).mag();
		}
	if (length < 1e-6)
		return;
	for (size_t i = 0; i < rest.size() && !active; ++i)
		for (int j = 0; j < 4; ++j)
			if ((rest[i].p[j] - deformed[i].p[j]).mag() > 1e-6)
				active = true;
}

void
CurveDeformation::mix_hash(uint64_t& hash) const
{
	for (const std::vector<Segment>* list : { &rest, &deformed })
		for (const Segment& s : *list)
			for (const Vector& v : s.p)
				for (int i = 0; i < 2; ++i) {
					const double value = v[i];
					uint64_t bits;
					std::memcpy(&bits, &value, sizeof(bits));
					hash = (hash ^ bits)*1099511628211ULL;
				}
}

Vector
CurveDeformation::map(const Vector& p) const
{
	size_t best = 0;
	Real best_distance = (p - samples[0]).mag_squared();
	for (size_t i = 1; i < samples.size(); ++i) {
		const Real d = (p - samples[i]).mag_squared();
		if (d < best_distance)
			{ best_distance = d; best = i; }
	}

	const size_t index = best/(SAMPLES + 1);
	const Segment& from = rest[index];
	const Segment& to = deformed[index];

	// Golden section search around the closest sample
	const Real ratio = 0.6180339887498949;
	const Real center = Real(best%(SAMPLES + 1))/SAMPLES;
	Real a = std::max(Real(0.0), center - 1.0/SAMPLES);
	Real b = std::min(Real(1.0), center + 1.0/SAMPLES);
	for (int i = 0; i < 32; ++i) {
		const Real t0 = b - (b - a)*ratio;
		const Real t1 = a + (b - a)*ratio;
		if ((p - from.point(t0)).mag_squared() < (p - from.point(t1)).mag_squared())
			b = t1;
		else
			a = t0;
	}
	Real t = 0.5*(a + b);
	if (t < 1e-6) t = 0.0;
	if (t > 1.0 - 1e-6) t = 1.0;

	// Past the ends of the curve the offset also has a part along the tangent,
	// which carries the point in a straight line.
	const Vector offset = p - from.point(t);
	const Vector t_from = from.tangent(t);
	const Vector t_to = to.tangent(t);
	return to.point(t) + t_to*(offset*t_from) + normal_of(t_to)*(offset*normal_of(t_from));
}

bool
CurveDeformation::find_tip(const std::vector<BLinePoint>& points, Vector& tip, Vector& direction)
{
	const std::vector<Segment> segments = make_segments(points);
	if (segments.empty())
		return false;
	tip = segments.back().p[3];
	direction = segments.back().tangent(1.0);
	return true;
}

void
CurveDeformation::carry(Vector& p, Vector& direction) const
{
	const Vector moved = map(p);
	const Vector along = map(p + direction*(length*1e-3)) - moved;
	p = moved;
	if (along.mag() > 1e-12)
		direction = along/along.mag();
}

Vector
CurveDeformation::map_direction(const Vector& p, const Vector& direction) const
{
	const Real mag = direction.mag();
	if (mag < 1e-9)
		return Vector(0.0, 0.0);
	const Real step = std::min(Real(1.0), length*1e-3/mag);
	return (map(p + direction*step) - map(p))/step;
}

void
CurveDeformation::add_cubic(rendering::Contour& dst, const Vector& p0, const Vector& c0, const Vector& c1, const Vector& p1) const
{
	const Real size = (c0 - p0).mag() + (c1 - c0).mag() + (p1 - c1).mag();
	if (size < length*0.01) {
		dst.line_to(map(p1));
		return;
	}
	const int count = std::max(1, std::min(32, (int)std::ceil(size/length*16.0)));
	const Real step = 1.0/count;
	Segment s;
	s.p[0] = p0; s.p[1] = c0; s.p[2] = c1; s.p[3] = p1;
	auto derivative = [&s](Real t) {
		const Real u = 1.0 - t;
		return ((s.p[1] - s.p[0])*(u*u) + (s.p[2] - s.p[1])*(2.0*u*t) + (s.p[3] - s.p[2])*(t*t))*3.0;
	};

	Vector prev = map(p0);
	for (int i = 0; i < count; ++i) {
		const Real t0 = i*step, t1 = (i + 1)*step;
		const Vector a = s.point(t0), b = s.point(t1);
		const Vector next = map(b);
		// Tangents are measured inside the piece, so corners of the map stay out of it.
		const Vector da = map_direction(a, derivative(t0)*(step/3.0));
		const Vector db = map_direction(b, derivative(t1)*(-step/3.0));
		// Far from the curve the closest point can jump; a straight piece is safe there.
		const Real limit = 3.0*(next - prev).mag() + 1e-6;
		if (da.mag() > limit || db.mag() > limit)
			dst.line_to(next);
		else
			dst.cubic_to(next, prev + da, next + db);
		prev = next;
	}
}

rendering::Contour::Handle
CurveDeformation::map(const rendering::Contour& src, const Matrix& matrix) const
{
	rendering::Contour::Handle dst = std::make_shared<rendering::Contour>();
	dst->invert = src.invert;
	dst->antialias = src.antialias;
	dst->winding_style = src.winding_style;
	dst->color = src.color;

	Vector start, p0;
	for (const rendering::Contour::Chunk& chunk : src.get_chunks()) {
		const Vector p1 = matrix.get_transformed(chunk.p1);
		const Vector pp0 = matrix.get_transformed(chunk.pp0);
		const Vector pp1 = matrix.get_transformed(chunk.pp1);
		switch (chunk.type) {
		case rendering::Contour::MOVE:
			dst->move_to(map(p1));
			start = p1;
			break;
		case rendering::Contour::CLOSE:
			if ((start - p0).mag() > 1e-9)
				add_cubic(*dst, p0, lerp(p0, start, 1.0/3.0), lerp(p0, start, 2.0/3.0), start);
			dst->close();
			p0 = start;
			continue;
		case rendering::Contour::LINE:
			add_cubic(*dst, p0, lerp(p0, p1, 1.0/3.0), lerp(p0, p1, 2.0/3.0), p1);
			break;
		case rendering::Contour::CONIC:
			add_cubic(*dst, p0, lerp(p0, pp0, 2.0/3.0), lerp(p1, pp0, 2.0/3.0), p1);
			break;
		case rendering::Contour::CUBIC:
			add_cubic(*dst, p0, pp0, pp1, p1);
			break;
		}
		p0 = p1;
	}
	return dst;
}

rendering::Task::Handle
CurveDeformation::map(const rendering::Task::Handle& task, const Matrix& matrix) const
{
	if (!task)
		return task;

	if (auto contour = rendering::TaskContour::Handle::cast_dynamic(task)) {
		rendering::TaskContour::Handle result(new rendering::TaskContour());
		result->detail = contour->detail;
		result->allow_antialias = contour->allow_antialias;
		if (contour->contour)
			result->contour = map(*contour->contour, matrix*contour->transformation->matrix);
		return result;
	}

	if (auto affine = rendering::TaskTransformationAffine::Handle::cast_dynamic(task))
		return map(affine->sub_task(), matrix*affine->transformation->matrix);

	if (task->sub_tasks.empty()) {
		if (matrix.is_identity())
			return task;
		rendering::TaskTransformationAffine::Handle result(new rendering::TaskTransformationAffine());
		result->transformation->matrix = matrix;
		result->sub_task() = task;
		return result;
	}

	rendering::Task::Handle result = task->clone();
	for (rendering::Task::Handle& sub_task : result->sub_tasks)
		sub_task = map(sub_task, matrix);
	return result;
}
