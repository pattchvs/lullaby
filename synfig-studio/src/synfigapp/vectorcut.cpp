/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/vectorcut.cpp
**	\brief Erase, cut and trim vector artwork. What is left stays vector.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "vectorcut.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>

#include <synfig/canvas.h>
#include <synfig/general.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/layers/layer_switch.h>
#include <synfig/localization.h>
#include <synfig/valuenodes/valuenode_bline.h>
#include <synfig/valuenodes/valuenode_wplist.h>

#include "action.h"
#include "canvasinterface.h"
#include "instance.h"
#include "paintbucket.h"
#include "value_desc.h"

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

typedef VectorCut::Points Points;
typedef VectorCut::Shape Shape;
typedef std::vector<BLinePoint> Spline;

const int MAX_MASK = 3000; // longest side of the picture of a brush or lasso, in pixels

Real cross(const Vector& a, const Vector& b) { return a[0]*b[1] - a[1]*b[0]; }
//! Positive when `p` is on the left of the line from `a` to `b`.
Real side(const Point& a, const Point& b, const Point& p) { return cross(b - a, p - a); }

Real signed_area(const Points& p)
{
	Real area = 0.0;
	for (size_t i = 0; i < p.size(); ++i)
		area += cross(p[i], p[(i + 1)%p.size()]);
	return area*0.5;
}

int winding(const Points& loop, const Point& p)
{
	int count = 0;
	for (size_t i = 0; i < loop.size(); ++i) {
		const Point& a = loop[i];
		const Point& b = loop[(i + 1)%loop.size()];
		if (a[1] <= p[1] && b[1] > p[1] && side(a, b, p) > 0.0)
			++count;
		else if (a[1] > p[1] && b[1] <= p[1] && side(a, b, p) < 0.0)
			--count;
	}
	return count;
}

Rect bounds_of(const Points& points)
{
	Rect rect(points.front());
	for (const Point& p : points)
		rect.expand(p);
	return rect;
}

// --- Curves -----------------------------------------------------------------

struct Bezier3 {
	Point a, b, c, d;

	Point at(Real t) const
	{
		const Real s = 1.0 - t;
		return a*(s*s*s) + b*(3.0*s*s*t) + c*(3.0*s*t*t) + d*(t*t*t);
	}
	bool is_line() const
	{
		const Real limit = 1e-9*((d - a).mag_squared() + (b - a).mag_squared() + (c - d).mag_squared());
		return std::fabs(cross(d - a, b - a)) <= limit && std::fabs(cross(d - a, c - a)) <= limit
		    && (b - a)*(d - a) >= 0.0 && (c - d)*(a - d) >= 0.0;
	}
	Bezier3 part(Real t0, Real t1) const
	{
		Bezier3 r = *this;
		if (t1 < 1.0) {
			const Point ab = a + (b - a)*t1, bc = b + (c - b)*t1, cd = c + (d - c)*t1;
			const Point abc = ab + (bc - ab)*t1, bcd = bc + (cd - bc)*t1;
			r.b = ab; r.c = abc; r.d = abc + (bcd - abc)*t1;
		}
		if (t0 > 0.0) {
			const Real t = t1 > 0.0 ? t0/t1 : 0.0;
			const Point ab = r.a + (r.b - r.a)*t, bc = r.b + (r.c - r.b)*t, cd = r.c + (r.d - r.c)*t;
			const Point abc = ab + (bc - ab)*t, bcd = bc + (cd - bc)*t;
			r.a = abc + (bcd - abc)*t; r.b = bcd; r.c = cd;
		}
		return r;
	}
	Bezier3 reversed() const { Bezier3 r; r.a = d; r.b = c; r.c = b; r.d = a; return r; }
};
typedef std::vector<Bezier3> Curve;

Bezier3 straight(const Point& a, const Point& d)
{
	Bezier3 r;
	r.a = a; r.b = a + (d - a)/3.0; r.c = a + (d - a)*(2.0/3.0); r.d = d;
	return r;
}

Curve curve_of(const Spline& spline, bool loop)
{
	Curve curve;
	const size_t n = spline.size();
	for (size_t i = 0; i + (loop ? 0 : 1) < n; ++i) {
		const BLinePoint& p = spline[i];
		const BLinePoint& q = spline[(i + 1)%n];
		Bezier3 r;
		r.a = p.get_vertex();
		r.b = r.a + p.get_tangent2()/3.0;
		r.d = q.get_vertex();
		r.c = r.d - q.get_tangent1()/3.0;
		curve.push_back(r);
	}
	return curve;
}

Spline spline_of(const Curve& curve, bool loop)
{
	Spline spline;
	for (size_t i = 0; i <= curve.size(); ++i) {
		if (loop && i == curve.size())
			break;
		BLinePoint p;
		p.set_width(1.0);
		p.set_split_tangent_both(true);
		Vector t1, t2;
		if (i < curve.size())
			t2 = (curve[i].b - curve[i].a)*3.0;
		if (i > 0 || loop)
			{ const Bezier3& r = curve[(i + curve.size() - 1)%curve.size()]; t1 = (r.d - r.c)*3.0; }
		if (!loop && i == 0)
			t1 = t2;
		if (!loop && i == curve.size())
			t2 = t1;
		p.set_vertex(i < curve.size() ? curve[i].a : curve.back().d);
		p.set_tangents(t1, t2);
		if ((t1 - t2).mag() <= 1e-9*(t1.mag() + t2.mag()))
			p.set_split_tangent_both(false);
		spline.push_back(p);
	}
	return spline;
}

//! Straight edges along a curve. `t` counts curves: 2.5 is the middle of the third one.
struct Flat {
	Points points;
	std::vector<Real> t;

	explicit Flat(const Curve& curve, int steps = 24)
	{
		for (size_t i = 0; i < curve.size(); ++i) {
			const int n = curve[i].is_line() && (curve[i].b - straight(curve[i].a, curve[i].d).b).mag() < 1e-12 ? 1 : steps;
			for (int k = 0; k < n; ++k) {
				points.push_back(curve[i].at(Real(k)/n));
				t.push_back(i + Real(k)/n);
			}
		}
		if (!curve.empty()) {
			points.push_back(curve.back().d);
			t.push_back(Real(curve.size()));
		}
	}
};

//! Part of a curve. `to` can be past the end when the curve is closed.
Curve part_of(const Curve& curve, Real from, Real to)
{
	Curve part;
	const size_t n = curve.size();
	for (size_t i = size_t(from); i < to; ++i) {
		const Real t0 = std::max(Real(0.0), from - i), t1 = std::min(Real(1.0), to - i);
		if (t1 - t0 > 1e-9)
			part.push_back(curve[i%n].part(t0, t1));
	}
	return part;
}

// --- Crossings --------------------------------------------------------------

struct Crossing {
	Real t;         //!< along the curve
	size_t loop;    //!< of the shape
	Real u;         //!< along the loop: edge and fraction
	bool enters;    //!< the curve goes into the shape
	int turn;       //!< change of the winding number of the curve, walking along the loop
	Point point;
};

//! Edges of a loop in blocks, to skip most of them.
struct Blocks {
	enum { SIZE = 32 };
	std::vector<Rect> rects;
	explicit Blocks(const Points& loop)
	{
		for (size_t i = 0; i < loop.size(); i += SIZE) {
			Rect rect(loop[i]);
			for (size_t k = i + 1; k <= std::min(i + SIZE, loop.size()); ++k)
				rect.expand(loop[k%loop.size()]);
			rects.push_back(rect);
		}
	}
};

bool touch(const Rect& a, const Rect& b)
{
	return a.minx <= b.maxx && b.minx <= a.maxx && a.miny <= b.maxy && b.miny <= a.maxy;
}

//! Sorted along the curve.
std::vector<Crossing> find_crossings(const Curve& curve, const Flat& flat, const Shape& shape)
{
	std::vector<Crossing> crossings;
	for (size_t l = 0; l < shape.loops.size(); ++l) {
		const Points& loop = shape.loops[l];
		const Blocks blocks(loop);
		for (size_t i = 0; i + 1 < flat.points.size(); ++i) {
			const Point &a = flat.points[i], &b = flat.points[i + 1];
			Rect rect(a);
			rect.expand(b);
			for (size_t block = 0; block < blocks.rects.size(); ++block) {
				if (!touch(rect, blocks.rects[block]))
					continue;
				const size_t end = std::min(loop.size(), (block + 1)*Blocks::SIZE);
				for (size_t k = block*Blocks::SIZE; k < end; ++k) {
					const Point &c = loop[k], &d = loop[(k + 1)%loop.size()];
					const Real sa = side(c, d, a), sb = side(c, d, b), sc = side(a, b, c), sd = side(a, b, d);
					if ((sa > 0.0) == (sb > 0.0) || (sc > 0.0) == (sd > 0.0))
						continue;
					Crossing x;
					x.loop = l;
					x.u = k + sc/(sc - sd);
					x.enters = sb > 0.0;
					x.turn = sd > 0.0 ? 1 : -1;
					// The edge is close to the curve. Find the place on the curve itself.
					const size_t index = std::min(curve.size() - 1, size_t(flat.t[i]));
					Real t0 = flat.t[i] - index, t1 = flat.t[i + 1] - index;
					for (int step = 0; step < 40; ++step) {
						const Real t = (t0 + t1)*0.5;
						((side(c, d, curve[index].at(t)) > 0.0) == (sa > 0.0) ? t0 : t1) = t;
					}
					x.t = index + (t0 + t1)*0.5;
					x.point = curve[index].at(x.t - index);
					crossings.push_back(x);
				}
			}
		}
	}
	std::sort(crossings.begin(), crossings.end(), [](const Crossing& a, const Crossing& b) { return a.t < b.t; });
	return crossings;
}

int inside_shape(const Shape& shape, const Point& p)
{
	int count = 0;
	for (const Points& loop : shape.loops)
		count += winding(loop, p);
	return count;
}

// --- Painted areas ----------------------------------------------------------

struct Edge {
	int from, to; //!< crossings, or -1 for a closed loop
	bool of_shape;
	bool used;
	Curve curve;
};

//! Curves along a piece of the shape, with its corners.
Curve fit_piece(const Points& points, Real pixel)
{
	Curve curve;
	size_t first = 0;
	for (size_t i = 1; i < points.size(); ++i) {
		bool corner = i + 1 == points.size();
		if (!corner) {
			const Vector a = points[i] - points[i - 1], b = points[i + 1] - points[i];
			corner = a*b < 0.8*a.mag()*b.mag();
		}
		if (!corner)
			continue;
		// Points one pixel apart, as the fit expects.
		Points dense(1, points[first]/pixel);
		for (size_t k = first + 1; k <= i; ++k) {
			const Vector a = points[k - 1]/pixel, b = points[k]/pixel;
			const int n = std::max(1, std::min(64, int((b - a).mag())));
			if (first + 1 == i)
				{ dense.push_back(b); break; }
			for (int s = 1; s <= n; ++s)
				dense.push_back(a + (b - a)*(Real(s)/n));
		}
		if (dense.size() == 2) {
			if ((points[i] - points[first]).mag() > 1e-12)
				curve.push_back(straight(points[first], points[i]));
		} else {
			for (Bezier3 r : curve_of(PaintBucket::fit_open(dense), false)) {
				r.a *= pixel; r.b *= pixel; r.c *= pixel; r.d *= pixel;
				curve.push_back(r);
			}
		}
		first = i;
	}
	return curve;
}

//! Walk along the edges until each one is used. They always meet in closed loops.
bool link_edges(std::vector<Edge>& edges, std::vector<Curve>& loops)
{
	std::multimap<int, size_t> starts;
	for (size_t i = 0; i < edges.size(); ++i)
		starts.insert(std::make_pair(edges[i].from, i));
	for (size_t i = 0; i < edges.size(); ++i) {
		if (edges[i].used)
			continue;
		Curve loop;
		size_t at = i;
		while (true) {
			Edge& edge = edges[at];
			edge.used = true;
			loop.insert(loop.end(), edge.curve.begin(), edge.curve.end());
			if (edge.from < 0 || edge.to == edges[i].from)
				break;
			size_t next = edges.size();
			const auto range = starts.equal_range(edge.to);
			for (auto it = range.first; it != range.second; ++it)
				if (!edges[it->second].used && (next == edges.size() || edges[it->second].of_shape != edge.of_shape))
					next = it->second;
			if (next == edges.size())
				return false;
			at = next;
		}
		if (!loop.empty())
			loops.push_back(loop);
	}
	return true;
}

//! One closed spline for each separate area. Holes are joined to the area around them.
std::vector<Spline> areas_of(const std::vector<Curve>& loops, Real direction, Real pixel)
{
	struct Loop { Spline spline; Points points; Real area; int parent; };
	std::vector<Loop> all;
	for (const Curve& curve : loops) {
		Loop loop;
		loop.points = Flat(curve).points;
		loop.area = signed_area(loop.points)*direction;
		if (std::fabs(loop.area) < pixel*pixel*2.0)
			continue;
		loop.spline = spline_of(curve, true);
		loop.parent = -1;
		all.push_back(loop);
	}
	std::stable_sort(all.begin(), all.end(), [](const Loop& a, const Loop& b) { return std::fabs(a.area) > std::fabs(b.area); });
	std::vector<std::vector<Spline> > children(all.size());
	std::vector<Spline> areas;
	for (size_t i = 0; i < all.size(); ++i) {
		// A vertex can touch the loop around it, so ask in the middle of an edge too.
		const Points& p = all[i].points;
		for (size_t k = 0; k < i; ++k)
			if (winding(all[k].points, p[p.size()/3]) && winding(all[k].points, (p[0] + p[1])*0.5))
				{ all[i].parent = all[k].parent < 0 ? int(k) : all[k].parent; break; }
		if (all[i].parent < 0 && all[i].area < 0.0 && i > 0)
			all[i].parent = all[0].parent < 0 ? 0 : all[0].parent;
		if (all[i].parent >= 0)
			children[all[i].parent].push_back(all[i].spline);
	}
	for (size_t i = 0; i < all.size(); ++i)
		if (all[i].parent < 0) {
			areas.push_back(all[i].spline);
			PaintBucket::join_loops(areas.back(), children[i]);
		}
	return areas;
}

/*!	The edge of the part of an area inside (or outside) the shape has the edge of the area there,
**	plus the edge of the shape as many times as the area winds around it. This works for any area,
**	even when it crosses itself.
**	\return false when the numbers do not match, which should not happen
*/
bool cut_area(const Curve& curve, const Shape& shape, std::vector<Spline>& inside, std::vector<Spline>& outside, bool& touched)
{
	const Flat flat(curve);
	const std::vector<Crossing> crossings = find_crossings(curve, flat, shape);
	std::vector<Edge> in, out;
	auto add = [](std::vector<Edge>& list, int from, int to, const Curve& c, bool of_shape) {
		Edge edge;
		edge.from = from; edge.to = to; edge.curve = c; edge.of_shape = of_shape; edge.used = false;
		list.push_back(edge);
	};

	// The area.
	int state = inside_shape(shape, flat.points.front());
	if (crossings.empty()) {
		add(state > 0 ? in : out, -1, -1, curve, false);
	} else {
		const int first = state;
		for (size_t i = 0; i < crossings.size(); ++i) {
			state += crossings[i].enters ? 1 : -1;
			const bool last = i + 1 == crossings.size();
			const Real to = last ? crossings[0].t + curve.size() : crossings[i + 1].t;
			add(state > 0 ? in : out, int(i), last ? 0 : int(i + 1), part_of(curve, crossings[i].t, to), false);
		}
		if (state != first)
			return false;
	}

	// The shape.
	for (size_t l = 0; l < shape.loops.size(); ++l) {
		const Points& loop = shape.loops[l];
		std::vector<int> order;
		for (size_t i = 0; i < crossings.size(); ++i)
			if (crossings[i].loop == l)
				order.push_back(int(i));
		std::sort(order.begin(), order.end(), [&](int a, int b) { return crossings[a].u < crossings[b].u; });
		int count = winding(flat.points, loop.front());
		const int first = count;
		for (size_t k = 0; k < std::max(size_t(1), order.size()); ++k) {
			int from = -1, to = -1;
			Points points;
			if (order.empty()) {
				points = loop;
				points.push_back(loop.front());
			} else {
				from = order[k];
				to = order[(k + 1)%order.size()];
				count += crossings[from].turn;
				const Real u1 = crossings[to].u + (k + 1 == order.size() ? Real(loop.size()) : 0.0);
				points.push_back(crossings[from].point);
				for (size_t i = size_t(crossings[from].u) + 1; i <= u1; ++i)
					points.push_back(loop[i%loop.size()]);
				points.push_back(crossings[to].point);
			}
			if (!count)
				continue;
			const Curve forward = fit_piece(points, shape.pixel);
			Curve backward;
			for (size_t i = forward.size(); i-- > 0;)
				backward.push_back(forward[i].reversed());
			for (int n = std::abs(count); n > 0; --n) {
				add(in,  count > 0 ? from : to, count > 0 ? to : from, count > 0 ? forward : backward, true);
				add(out, count > 0 ? to : from, count > 0 ? from : to, count > 0 ? backward : forward, true);
			}
		}
		if (!order.empty() && count != first)
			return false;
	}

	touched = !in.empty();
	if (!touched)
		return true;
	std::vector<Curve> in_loops, out_loops;
	if (!link_edges(in, in_loops) || !link_edges(out, out_loops))
		return false;
	const Real direction = signed_area(flat.points) < 0.0 ? -1.0 : 1.0;
	inside = areas_of(in_loops, direction, shape.pixel);
	outside = areas_of(out_loops, direction, shape.pixel);
	touched = !inside.empty();
	return true;
}

// --- Lines ------------------------------------------------------------------

struct Width {
	Real t; //!< along the line, counting curves
	Real width;
	int before, after;
};

//! A line and its width, to take parts of it.
struct Line {
	Spline spline;
	bool loop;
	bool by_length;     //!< the width of the points changes with the length, not with `t`
	bool has_widths;
	std::vector<Width> widths;
	Real smoothness;
	Curve curve;
	std::vector<Real> lengths; //!< up to each of 64 steps of each curve

	Line(): loop(false), by_length(false), has_widths(false), smoothness(1.0) { }

	void prepare()
	{
		curve = curve_of(spline, loop);
		lengths.assign(1, 0.0);
		for (const Bezier3& r : curve) {
			Point last = r.a;
			for (int k = 1; k <= 64; ++k) {
				const Point p = r.at(k/64.0);
				lengths.push_back(lengths.back() + (p - last).mag());
				last = p;
			}
		}
	}
	Real total() const { return lengths.back(); }

	//! Also works before the start and after the end of a closed line.
	Real length_at(Real t) const
	{
		const Real n = Real(curve.size());
		const Real turns = loop ? std::floor(t/n) : 0.0;
		const Real x = std::max(Real(0.0), std::min(n, t - turns*n))*64.0;
		const size_t i = std::min(lengths.size() - 2, size_t(x));
		return turns*total() + lengths[i] + (lengths[i + 1] - lengths[i])*(x - i);
	}
	Real t_at(Real length) const
	{
		const size_t i = std::max(std::ptrdiff_t(1), std::upper_bound(lengths.begin(), lengths.end() - 1, length) - lengths.begin());
		const Real step = lengths[i] - lengths[i - 1];
		return (i - 1 + (step > 1e-12 ? (length - lengths[i - 1])/step : 0.0))/64.0;
	}

	Real point_width(Real t) const
	{
		const size_t n = spline.size();
		const size_t i = std::min(size_t(std::floor(t)), loop ? size_t(2*n) : n - 1);
		Real f = t - i;
		if (by_length && f > 0.0) {
			const Real a = length_at(Real(i)), b = length_at(Real(i + 1));
			f = b - a > 1e-12 ? (length_at(t) - a)/(b - a) : f;
		}
		const Real w0 = spline[i%n].get_width(), w1 = spline[loop ? (i + 1)%n : std::min(i + 1, n - 1)].get_width();
		return w0 + (w1 - w0)*f;
	}

	//! Width points along the length, repeated beyond both ends. Like Advanced Outline does.
	std::vector<Width> long_widths() const
	{
		std::vector<Width> all = widths;
		for (Width& w : all)
			w.t = length_at(w.t);
		std::vector<Width> result;
		if (loop) {
			for (int turn = -1; turn <= 2; ++turn)
				for (Width w : all)
					{ w.t += turn*total(); result.push_back(w); }
		} else {
			const Width first = { -1.0, all.front().width, 0, 0 }, last = { total() + 1.0, all.back().width, 0, 0 };
			if (all.front().before == WidthPoint::TYPE_INTERPOLATE)
				result.push_back(first);
			result.insert(result.end(), all.begin(), all.end());
			if (all.back().after == WidthPoint::TYPE_INTERPOLATE)
				result.push_back(last);
		}
		return result;
	}

	//! Width from the width points, with the curves of Advanced Outline between them.
	Real width_at(const std::vector<Width>& all, Real t) const
	{
		const Real x = length_at(t);
		size_t i = 0;
		while (i < all.size() && all[i].t <= x)
			++i;
		if (i == 0)
			return all.front().before == WidthPoint::TYPE_INTERPOLATE ? all.front().width : 0.0;
		if (i == all.size())
			return all.back().after == WidthPoint::TYPE_INTERPOLATE ? all.back().width : 0.0;
		const Width &a = all[i - 1], &b = all[i];
		const Real ya = a.after == WidthPoint::TYPE_INTERPOLATE ? a.width : 0.0;
		const Real yb = b.before == WidthPoint::TYPE_INTERPOLATE ? b.width : 0.0;
		const Real dx = b.t - a.t, s0 = std::max(Real(0.0), std::min(Real(1.0), smoothness));
		if (dx < 1e-12)
			return yb;
		const Real k = (yb - ya)/dx;
		auto slope = [&](Real other) {
			Real m = (k + other)*0.5;
			m = k > 0.0 && other > 0.0 ? std::min(m, std::min(k, other)*3.0)
			  : k < 0.0 && other < 0.0 ? std::max(m, std::max(k, other)*3.0) : 0.0;
			return m;
		};
		Real ma = 0.0, mb = 0.0;
		if (i > 1 && a.before == WidthPoint::TYPE_INTERPOLATE && a.after == a.before) {
			const Width& p = all[i - 2];
			const Real yp = p.after == WidthPoint::TYPE_INTERPOLATE ? p.width : 0.0;
			if (a.t - p.t > 1e-12)
				ma = slope((ya - yp)/(a.t - p.t));
		}
		if (i + 1 < all.size() && b.before == WidthPoint::TYPE_INTERPOLATE && b.after == b.before) {
			const Width& q = all[i + 1];
			const Real yq = q.before == WidthPoint::TYPE_INTERPOLATE ? q.width : 0.0;
			if (q.t - b.t > 1e-12)
				mb = slope((yq - yb)/(q.t - b.t));
		}
		const Real y1 = ya + (ma*s0 + k*(1.0 - s0))*dx/3.0, y2 = yb - (mb*s0 + k*(1.0 - s0))*dx/3.0;
		const Real u = (x - a.t)/dx, v = 1.0 - u;
		return ya*v*v*v + y1*3.0*v*v*u + y2*3.0*v*u*u + yb*u*u*u;
	}

	//! The line from `from` to `to`. Its widths are the same as before.
	Line part(Real from, Real to) const
	{
		Line r;
		r.by_length = by_length;
		r.has_widths = has_widths;
		r.smoothness = smoothness;

		std::vector<Real> knots(1, from);
		for (Real k = std::floor(from) + 1.0; k < to - 1e-9; k += 1.0)
			if (k > from + 1e-9)
				knots.push_back(k);
		knots.push_back(to);
		Curve pieces;
		for (size_t i = 0; i + 1 < knots.size(); ++i) {
			const size_t index = size_t(std::floor((knots[i] + knots[i + 1])*0.5));
			pieces.push_back(curve[index%curve.size()].part(
				std::max(Real(0.0), knots[i] - index), std::min(Real(1.0), knots[i + 1] - index) ));
		}
		r.spline = spline_of(pieces, false);
		for (size_t i = 0; i < knots.size(); ++i) {
			BLinePoint& p = r.spline[i];
			p.set_width(point_width(knots[i]));
			// Points that were there keep their handles as they were.
			const Real whole = std::round(knots[i]);
			if (std::fabs(knots[i] - whole) < 1e-9 && (loop || (whole > 0.0 && whole + 1.0 < spline.size()))) {
				const BLinePoint& q = spline[size_t(whole)%spline.size()];
				p.set_split_tangent_radius(q.get_split_tangent_radius());
				p.set_split_tangent_angle(q.get_split_tangent_angle());
			}
		}
		r.prepare();

		if (has_widths) {
			const std::vector<Width> all = long_widths();
			auto place = [&](Real t) {
				size_t i = 0;
				while (i + 2 < knots.size() && knots[i + 1] <= t)
					++i;
				return i + (t - knots[i])/(knots[i + 1] - knots[i]);
			};
			auto add = [&](Real t, Real width, int before, int after) {
				const Width w = { place(t), width, before, after };
				r.widths.push_back(w);
			};
			std::vector<Width> kept;
			for (int turn = 0; turn <= (loop ? 2 : 0); ++turn)
				for (Width w : widths) {
					w.t += turn*Real(curve.size());
					if (w.t > from + 1e-6 && w.t < to - 1e-6)
						kept.push_back(w);
				}
			// More points close to each cut, so that the width changes there as it did.
			const Real fractions[] = { 0.03, 0.15, 0.4, 0.7, 0.92 };
			auto add_between = [&](Real a, Real b) {
				const Real wa = width_at(all, a), wb = width_at(all, b);
				bool flat = std::fabs(wa - wb) < 1e-4;
				for (Real f : fractions)
					flat = flat && std::fabs(width_at(all, a + (b - a)*f) - wa) < 1e-4;
				if (!flat)
					for (Real f : fractions)
						add(a + (b - a)*f, width_at(all, a + (b - a)*f), 0, 0);
			};
			add(from, width_at(all, from + 1e-9), 0, 0);
			add_between(from, kept.empty() ? to : kept.front().t);
			for (const Width& w : kept)
				add(w.t, w.width, w.before, w.after);
			if (!kept.empty())
				add_between(kept.back().t, to);
			add(to, width_at(all, to - 1e-9), 0, 0);
		}
		return r;
	}
};

// --- Layers -----------------------------------------------------------------

Canvas::Handle sub_canvas(const Layer::Handle& layer)
{
	Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(layer);
	return pc ? pc->get_sub_canvas() : Canvas::Handle();
}

bool is_line_layer(const Layer::Handle& layer)
{
	const String name = layer->get_name();
	return name == "outline" || name == "advanced_outline" || name == "lullaby_textured_outline";
}

bool is_area_layer(const Layer::Handle& layer)
{
	const String name = layer->get_name();
	return name == "region" || name == "polygon" || name == "circle" || name == "rectangle";
}

bool is_animated(const Layer::Handle& layer, const char* param)
{
	const Layer::DynamicParamList& list = layer->dynamic_param_list();
	const Layer::DynamicParamList::const_iterator it = list.find(param);
	if (it == list.end())
		return false;
	Node::time_set times = it->second->get_times();
	return !times.empty();
}

Real real_param(const Layer::Handle& layer, const char* name)
{
	const ValueBase value = layer->get_param(name);
	return value.get_type() == type_real ? value.get(Real()) : 0.0;
}

bool bool_param(const Layer::Handle& layer, const char* name)
{
	const ValueBase value = layer->get_param(name);
	return value.get_type() == type_bool && value.get(bool());
}

Vector vector_param(const Layer::Handle& layer, const char* name)
{
	const ValueBase value = layer->get_param(name);
	return value.get_type() == type_vector ? value.get(Vector()) : Vector(0.0, 0.0);
}

Spline read_spline(const Layer::Handle& layer, bool& loop)
{
	Spline spline;
	const ValueBase value = layer->get_param("bline");
	loop = false;
	if (value.get_type() != type_list || value.get_contained_type() != type_bline_point)
		return spline;
	loop = value.get_loop();
	for (const ValueBase& item : value.get_list())
		spline.push_back(item.get(BLinePoint()));
	return spline;
}

Line read_line(const Layer::Handle& layer)
{
	Line line;
	line.spline = read_spline(layer, line.loop);
	if (line.spline.size() < 2)
		{ line.spline.clear(); return line; }
	line.prepare();
	line.by_length = layer->get_name() == "outline" && bool_param(layer, "homogeneous_width");
	if (layer->get_name() != "advanced_outline")
		return line;

	line.has_widths = true;
	line.smoothness = real_param(layer, "smoothness");
	const bool homogeneous = bool_param(layer, "homogeneous");
	const ValueBase value = layer->get_param("wplist");
	if (value.get_type() == type_list)
		for (const ValueBase& item : value.get_list()) {
			if (item.get_type() != type_width_point)
				continue;
			const WidthPoint p = item.get(WidthPoint());
			const Real position = std::max(Real(0.0), std::min(Real(1.0), p.get_position()));
			const Width w = {
				homogeneous ? line.t_at(position*line.total()) : position*line.curve.size(),
				p.get_width(), p.get_side_type_before(), p.get_side_type_after() };
			line.widths.push_back(w);
		}
	std::stable_sort(line.widths.begin(), line.widths.end(), [](const Width& a, const Width& b) { return a.t < b.t; });
	if (line.widths.empty())
		for (size_t i = 0; i < line.spline.size() + (line.loop ? 1 : 0); ++i) {
			const Width w = { Real(i), line.spline[i%line.spline.size()].get_width(), 0, 0 };
			line.widths.push_back(w);
		}
	return line;
}

//! Closed curve of a painted area, with its origin. Empty when it cannot be cut.
Curve read_area(const Layer::Handle& layer)
{
	const String name = layer->get_name();
	Curve curve;
	if (bool_param(layer, "invert"))
		return curve;
	if (name == "region") {
		bool loop;
		const Spline spline = read_spline(layer, loop);
		if (spline.size() < 2)
			return curve;
		curve = curve_of(spline, loop);
		if (!loop)
			curve.push_back(straight(curve.back().d, curve.front().a));
	} else if (name == "polygon") {
		const ValueBase value = layer->get_param("vector_list");
		Points points;
		if (value.get_type() == type_list)
			for (const ValueBase& item : value.get_list())
				points.push_back(item.get(Vector()));
		for (size_t i = 0; i < points.size() && points.size() > 2; ++i)
			curve.push_back(straight(points[i], points[(i + 1)%points.size()]));
	} else if (name == "circle") {
		const Real r = std::fabs(real_param(layer, "radius")), k = r*0.5522847498;
		for (int i = 0; i < 4; ++i) {
			static const int x[] = { 1, 0, -1, 0 }, y[] = { 0, 1, 0, -1 };
			const Vector u(x[i], y[i]), v(x[(i + 1)%4], y[(i + 1)%4]);
			Bezier3 b;
			b.a = u*r; b.b = u*r + v*k; b.c = v*r + u*k; b.d = v*r;
			curve.push_back(b);
		}
	} else if (name == "rectangle") {
		const Point a = vector_param(layer, "point1"), b = vector_param(layer, "point2");
		const Real e = real_param(layer, "expand");
		if (std::fabs(real_param(layer, "bevel")) > 1e-9)
			return curve;
		const Real x0 = std::min(a[0], b[0]) - e, x1 = std::max(a[0], b[0]) + e;
		const Real y0 = std::min(a[1], b[1]) - e, y1 = std::max(a[1], b[1]) + e;
		const Point corners[] = { Point(x0, y0), Point(x1, y0), Point(x1, y1), Point(x0, y1) };
		for (int i = 0; i < 4; ++i)
			curve.push_back(straight(corners[i], corners[(i + 1)%4]));
	}
	// A curve without length has no direction.
	Curve clean;
	for (const Bezier3& r : curve)
		if ((r.d - r.a).mag() + (r.b - r.a).mag() + (r.c - r.d).mag() > 1e-10)
			clean.push_back(r);
	return clean;
}

class Editor {
	CanvasInterface& ci;

	bool connect(const Layer::Handle& layer, const char* param, const ValueNode::Handle& node)
	{
		Action::Handle action(Action::create("LayerParamConnect"));
		action->set_param("canvas", layer->get_canvas());
		action->set_param("canvas_interface", etl::loose_handle<CanvasInterface>(&ci));
		action->set_param("layer", layer);
		action->set_param("param", String(param));
		action->set_param("value_node", node);
		if (!action->is_ready() || !ci.get_instance()->perform_action(action))
			return false;
		// The next step of the same action may read it before the layer gets a new time.
		layer->set_param(param, (*node)(Time(0)));
		return true;
	}

	//! Same as the method above, for a layer that is not in the scene yet.
	void connect_new(const Layer::Handle& layer, const char* param, const ValueNode::Handle& node)
	{
		layer->disconnect_dynamic_param(param);
		layer->connect_dynamic_param(param, ValueNode::LooseHandle(node));
		layer->set_param(param, (*node)(Time(0)));
	}

	static void set_static(const Layer::Handle& layer, const char* param, const ValueBase& value)
	{
		layer->disconnect_dynamic_param(param);
		layer->set_param(param, value);
	}

public:
	explicit Editor(CanvasInterface& ci): ci(ci) { }

	typedef std::vector<std::pair<const char*, ValueNode::Handle> > Nodes;
	typedef std::vector<std::pair<const char*, ValueBase> > Values;

	static ValueNode::Handle spline_node(const Spline& spline, bool loop, const Canvas::Handle& canvas)
	{
		ValueBase value;
		value.set_list_of(spline);
		value.set_loop(loop);
		ValueNode_BLine::Handle node(ValueNode_BLine::create(value, canvas));
		node->set_loop(loop);
		return node;
	}

	static ValueNode::Handle widths_node(const Line& line, bool homogeneous, const Canvas::Handle& canvas)
	{
		std::vector<WidthPoint> points;
		for (const Width& w : line.widths)
			points.push_back(WidthPoint(
				homogeneous ? line.length_at(w.t)/std::max(line.total(), Real(1e-12)) : w.t/line.curve.size(),
				w.width, w.before, w.after ));
		ValueBase value;
		value.set_list_of(points);
		value.set_loop(line.loop);
		return ValueNode_WPList::create(value, canvas);
	}

	//! Change a layer of the scene.
	bool change(const Layer::Handle& layer, const Nodes& nodes, const Values& values)
	{
		bool ok = true;
		for (const auto& node : nodes)
			ok = connect(layer, node.first, node.second) && ok;
		for (const auto& value : values)
			ok = ci.change_value(ValueDesc(layer, value.first), value.second) && ok;
		return ok;
	}

	//! Copy a layer with other values, right above the original. Exported colors stay linked.
	Layer::Handle copy(const Layer::Handle& layer, const Nodes& nodes, const Values& values)
	{
		Layer::Handle copy = layer->clone(layer->get_canvas(), GUID());
		for (const auto& node : nodes)
			connect_new(copy, node.first, node.second);
		for (const auto& value : values)
			set_static(copy, value.first, value.second);
		return add(copy, layer->get_canvas(), layer->get_depth()) ? copy : Layer::Handle();
	}

	bool add(const Layer::Handle& layer, const Canvas::Handle& canvas, int depth)
	{
		layer->set_canvas(canvas);
		return ci.layer_add_action(layer) && (depth <= 0 || ci.layer_move_action(layer, depth));
	}

	bool remove(const Layer::Handle& layer)
	{
		Action::Handle action(Action::create("LayerRemove"));
		action->set_param("canvas", layer->get_canvas());
		action->set_param("canvas_interface", etl::loose_handle<CanvasInterface>(&ci));
		action->set_param("layer", layer);
		return action->is_ready() && ci.get_instance()->perform_action(action);
	}

	/*!	Leave these parts of a line. The first one stays in the layer.
	**	\return layers of the parts, in order
	*/
	std::vector<Layer::Handle> set_parts(const Layer::Handle& layer, const Line& line, const std::vector<std::pair<Real, Real> >& parts)
	{
		const bool homogeneous = bool_param(layer, "homogeneous");
		std::vector<Layer::Handle> layers(parts.size());
		// Copies first, while the layer still is as it was.
		for (size_t i = parts.size(); i-- > 0;) {
			const Line part = line.part(parts[i].first, parts[i].second);
			const bool cut_start = line.loop || parts[i].first > 1e-9;
			const bool cut_end = line.loop || parts[i].second < line.curve.size() - 1e-9;
			Nodes nodes(1, std::make_pair("bline", spline_node(part.spline, false, layer->get_canvas())));
			Values values;
			if (line.has_widths)
				nodes.push_back(std::make_pair("wplist", widths_node(part, homogeneous, layer->get_canvas())));
			if (layer->get_name() == "advanced_outline") {
				if (cut_start) values.push_back(std::make_pair("start_tip", ValueBase(int(WidthPoint::TYPE_FLAT))));
				if (cut_end)   values.push_back(std::make_pair("end_tip", ValueBase(int(WidthPoint::TYPE_FLAT))));
			} else if (layer->get_name() == "outline") {
				if (cut_start) values.push_back(std::make_pair("round_tip[0]", ValueBase(false)));
				if (cut_end)   values.push_back(std::make_pair("round_tip[1]", ValueBase(false)));
			}
			if (i > 0) {
				layers[i] = copy(layer, nodes, values);
			} else {
				change(layer, nodes, values);
				layers[0] = layer;
			}
		}
		return layers;
	}

	std::vector<Layer::Handle> set_areas(const Layer::Handle& layer, const std::vector<Spline>& areas, bool keep_layer)
	{
		std::vector<Layer::Handle> layers;
		for (size_t i = areas.size(); i-- > 0;) {
			const Nodes nodes(1, std::make_pair("bline", spline_node(areas[i], true, layer->get_canvas())));
			if (layer->get_name() == "region") {
				if (i > 0 || !keep_layer) {
					layers.push_back(copy(layer, nodes, Values()));
				} else {
					change(layer, nodes, Values());
					layers.push_back(layer);
				}
				continue;
			}
			// Polygons, circles and rectangles become regions with the same look.
			Layer::Handle region = Layer::create("region");
			region->set_description(layer->get_description());
			static const char* same[] = { "z_depth", "amount", "blend_method", "color", "origin", "antialias", "feather", "blurtype", "winding_style" };
			for (const char* name : same) {
				const Layer::DynamicParamList::const_iterator it = layer->dynamic_param_list().find(name);
				const ValueBase value = layer->get_param(name);
				if (it != layer->dynamic_param_list().end())
					region->connect_dynamic_param(name, it->second);
				else if (value.is_valid())
					region->set_param(name, value);
			}
			connect_new(region, "bline", nodes[0].second);
			if (add(region, layer->get_canvas(), layer->get_depth()))
				layers.push_back(region);
		}
		return layers;
	}
};

bool add_targets(const Layer::Handle& layer, const Matrix& matrix, VectorCut::TargetList& targets)
{
	if (!layer->active())
		return false;
	if (is_line_layer(layer) || is_area_layer(layer)) {
		const VectorCut::Target target = { layer, matrix };
		targets.push_back(target);
		return true;
	}
	Layer_PasteCanvas::Handle group = Layer_PasteCanvas::Handle::cast_dynamic(layer);
	if (!group || !group->get_sub_canvas() || !group->get_sub_canvas()->is_inline())
		return false;
	const Matrix inner = matrix*group->get_summary_transformation().get_matrix();
	if (etl::handle<Layer_Switch> layer_switch = etl::handle<Layer_Switch>::cast_dynamic(layer)) {
		Layer::Handle current = layer_switch->get_current_layer();
		return current && add_targets(current, inner, targets);
	}
	for (Canvas::const_iterator it = group->get_sub_canvas()->begin(); it != group->get_sub_canvas()->end(); ++it)
		add_targets(*it, inner, targets);
	return true;
}

//! The shape in the space of the points of a layer.
Shape shape_for(const Shape& shape, const VectorCut::Target& target)
{
	const Matrix inverse = Matrix(target.matrix).get_inverted();
	const Vector origin = vector_param(target.layer, "origin");
	Shape result;
	result.pixel = shape.pixel/std::sqrt(std::max(Real(1e-12), std::fabs(target.matrix.det())));
	Real area = 0.0;
	for (const Points& loop : shape.loops) {
		Points points;
		for (const Point& p : loop)
			// The offset keeps the edges apart from points placed on round numbers.
			points.push_back(inverse.get_transformed(p) - origin + Vector(0.00137, 0.00071)*result.pixel);
		area += signed_area(points);
		result.loops.push_back(points);
	}
	if (area < 0.0)
		for (Points& points : result.loops)
			std::reverse(points.begin(), points.end());
	return result;
}

Shape shape_from_mask(const std::vector<unsigned char>& mask, int w, int h, const Rect& rect, Real pixel)
{
	Shape shape;
	shape.pixel = pixel;
	for (const PaintBucket::Points& outline : PaintBucket::trace_mask(mask, w, h)) {
		if (outline.size() < 8)
			continue;
		const Curve curve = curve_of(PaintBucket::fit_closed(outline), true);
		Points points;
		for (const Bezier3& r : curve) {
			const Real length = (r.b - r.a).mag() + (r.c - r.b).mag() + (r.d - r.c).mag();
			const int n = std::max(2, std::min(64, int(length/4.0)));
			for (int i = 0; i < n; ++i) {
				const Point p = r.at(Real(i)/n);
				points.push_back(Point(rect.minx + p[0]*pixel, rect.maxy - p[1]*pixel));
			}
		}
		if (points.size() > 2)
			shape.loops.push_back(points);
	}
	return shape;
}

//! Window around the points and its size in pixels. Makes the pixels bigger when there are too many.
void make_window(Rect& rect, Real margin, Real& pixel, int& w, int& h)
{
	const Real longest = std::max(rect.maxx - rect.minx, rect.maxy - rect.miny) + 2.0*margin;
	pixel = std::max(pixel, longest/(MAX_MASK - 8));
	margin += 3.0*pixel;
	rect.minx -= margin; rect.miny -= margin;
	rect.maxx += margin; rect.maxy += margin;
	w = int(std::ceil((rect.maxx - rect.minx)/pixel));
	h = int(std::ceil((rect.maxy - rect.miny)/pixel));
}

} // anonymous namespace

// --- Shapes -----------------------------------------------------------------

Shape
VectorCut::rectangle(const Point& a, const Point& b, Real pixel)
{
	Shape shape;
	shape.pixel = pixel;
	const Real x0 = std::min(a[0], b[0]), x1 = std::max(a[0], b[0]), y0 = std::min(a[1], b[1]), y1 = std::max(a[1], b[1]);
	if (x1 - x0 < pixel || y1 - y0 < pixel)
		return shape;
	// More points on the sides let them bend with a deformer.
	const Point corners[] = { Point(x0, y0), Point(x1, y0), Point(x1, y1), Point(x0, y1) };
	Points points;
	for (int i = 0; i < 4; ++i)
		for (int k = 0; k < 16; ++k)
			points.push_back(corners[i] + (corners[(i + 1)%4] - corners[i])*(k/16.0));
	shape.loops.push_back(points);
	return shape;
}

Shape
VectorCut::lasso(const Points& points, Real pixel)
{
	if (points.size() < 3)
		return Shape();
	Rect rect = bounds_of(points);
	int w, h;
	make_window(rect, 0.0, pixel, w, h);
	std::vector<unsigned char> mask(size_t(w)*h, 0);
	for (int y = 0; y < h; ++y) {
		const Real py = rect.maxy - (y + 0.5)*pixel;
		std::vector<std::pair<Real, int> > hits;
		for (size_t i = 0; i < points.size(); ++i) {
			const Point &a = points[i], &b = points[(i + 1)%points.size()];
			if ((a[1] <= py) != (b[1] <= py))
				hits.push_back(std::make_pair(a[0] + (b[0] - a[0])*(py - a[1])/(b[1] - a[1]), a[1] <= py ? 1 : -1));
		}
		std::sort(hits.begin(), hits.end());
		int count = 0;
		for (size_t i = 0; i + 1 < hits.size(); ++i) {
			count += hits[i].second;
			if (!count)
				continue;
			const int x1 = std::min(w - 1, int(std::floor((hits[i + 1].first - rect.minx)/pixel - 0.5)));
			for (int x = std::max(0, int(std::ceil((hits[i].first - rect.minx)/pixel - 0.5))); x <= x1; ++x)
				mask[size_t(y)*w + x] = 1;
		}
	}
	return shape_from_mask(mask, w, h, rect, pixel);
}

Shape
VectorCut::brush(const Points& points, const std::vector<Real>& radii, Real pixel)
{
	if (points.empty() || radii.size() != points.size())
		return Shape();
	const Real largest = *std::max_element(radii.begin(), radii.end());
	Rect rect = bounds_of(points);
	int w, h;
	make_window(rect, largest, pixel, w, h);
	std::vector<unsigned char> mask(size_t(w)*h, 0);
	for (size_t i = 0; i < points.size(); ++i) {
		const size_t j = std::min(i + 1, points.size() - 1);
		const Vector a((points[i][0] - rect.minx)/pixel - 0.5, (rect.maxy - points[i][1])/pixel - 0.5);
		const Vector b((points[j][0] - rect.minx)/pixel - 0.5, (rect.maxy - points[j][1])/pixel - 0.5);
		const Real ra = radii[i]/pixel, rb = radii[j]/pixel, r = std::max(ra, rb);
		const Vector d = b - a;
		const Real dd = d.mag_squared();
		const int y1 = std::min(h - 1, int(std::max(a[1], b[1]) + r)), x1 = std::min(w - 1, int(std::max(a[0], b[0]) + r));
		for (int y = std::max(0, int(std::min(a[1], b[1]) - r)); y <= y1; ++y)
			for (int x = std::max(0, int(std::min(a[0], b[0]) - r)); x <= x1; ++x) {
				const Vector p(x, y);
				const Real t = dd > 1e-9 ? std::max(Real(0.0), std::min(Real(1.0), ((p - a)*d)/dd)) : 0.0;
				const Real reach = ra + (rb - ra)*t;
				if ((p - a - d*t).mag_squared() <= reach*reach)
					mask[size_t(y)*w + x] = 1;
			}
	}
	return shape_from_mask(mask, w, h, rect, pixel);
}

Shape
VectorCut::transform(const Shape& shape, const std::function<Point(const Point&)>& convert)
{
	Shape result = shape;
	Real before = 0.0, after = 0.0;
	for (Points& loop : result.loops) {
		before += signed_area(loop);
		for (Point& p : loop)
			p = convert(p);
		after += signed_area(loop);
	}
	if (std::fabs(before) > 1e-12)
		result.pixel *= std::sqrt(std::fabs(after/before));
	return result;
}

// --- Targets ----------------------------------------------------------------

VectorCut::TargetList
VectorCut::targets_of_drawing(const Layer::Handle& drawing, ArtLayers::Art art, bool all_drawings)
{
	TargetList targets;
	const std::vector<Layer::Handle> path = ArtLayers::path_to_exposure(drawing);
	if (path.empty())
		return targets;
	const Layer_PasteCanvas::Handle current = Layer_PasteCanvas::Handle::cast_dynamic(path.back());
	std::vector<Layer_PasteCanvas::Handle> exposures(1, current);
	if (all_drawings && path.size() > 1) {
		const Canvas::Handle canvas = path.back()->get_canvas();
		for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it)
			if (*it != path.back() && ArtLayers::is_exposure(sub_canvas(*it)))
				exposures.push_back(Layer_PasteCanvas::Handle::cast_dynamic(*it));
	}
	static const char* names[] = { "", "Underlay", "ColorArt", "LineArt", "Overlay" };
	const Matrix from_current = current->get_summary_transformation().get_matrix();
	for (const Layer_PasteCanvas::Handle& exposure : exposures) {
		if (!from_current.is_invertible())
			break;
		const Matrix matrix = exposure == current ? Matrix()
			: from_current.get_inverted()*exposure->get_summary_transformation().get_matrix();
		const Canvas::Handle canvas = exposure->get_sub_canvas();
		for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it)
			if (art == ArtLayers::AUTO || (*it)->get_description() == names[art])
				add_targets(*it, matrix, targets);
	}
	return targets;
}

VectorCut::TargetList
VectorCut::targets_of_layers(const std::list<Layer::Handle>& layers, const Canvas::Handle& canvas)
{
	TargetList targets;
	for (const Layer::Handle& layer : layers) {
		Matrix matrix;
		bool selected_above = false;
		Layer::Handle at = layer;
		while (at && at->get_canvas() != canvas) {
			at = Layer::Handle(at->get_parent_paste_canvas_layer());
			if (Layer_PasteCanvas::Handle group = Layer_PasteCanvas::Handle::cast_dynamic(at))
				matrix = group->get_summary_transformation().get_matrix()*matrix;
			selected_above = selected_above || std::find(layers.begin(), layers.end(), at) != layers.end();
		}
		if (at && !selected_above)
			add_targets(layer, matrix, targets);
	}
	return targets;
}

VectorCut::TargetList
VectorCut::duplicate(CanvasInterface& canvas_interface, const TargetList& targets)
{
	TargetList copies;
	Action::PassiveGrouper group(canvas_interface.get_instance().get(), _("Duplicate Artwork"));
	Editor editor(canvas_interface);
	for (const Target& target : targets) {
		const Target copy = { editor.copy(target.layer, Editor::Nodes(), Editor::Values()), target.matrix };
		if (copy.layer)
			copies.push_back(copy);
	}
	return copies;
}

// --- Commands ---------------------------------------------------------------

VectorCut::Result
VectorCut::cut(CanvasInterface& canvas_interface, const TargetList& targets, const Shape& shape, Mode mode)
{
	Result result;
	if (shape.empty())
		return result;
	Action::PassiveGrouper group(canvas_interface.get_instance().get(), mode == SPLIT ? _("Cut Artwork") : _("Erase Artwork"));
	Editor editor(canvas_interface);
	auto keep = [&](const Layer::Handle& layer, const Matrix& matrix) {
		const Target target = { layer, matrix };
		if (layer)
			result.inside.push_back(target);
	};

	for (const Target& target : targets) {
		const Layer::Handle& layer = target.layer;
		if (!target.matrix.is_invertible())
			continue;
		// A layer that makes holes in others would fill them again.
		const ValueBase blend = layer->get_param("blend_method");
		if (mode != SPLIT && blend.get_type() == type_integer && blend.get(int()) == Color::BLEND_ALPHA_OVER)
			continue;
		const Shape local = shape_for(shape, target);

		if (is_line_layer(layer)) {
			const Line line = read_line(layer);
			if (line.curve.empty() || line.total() < 1e-9)
				continue;
			const Flat flat(line.curve);
			const std::vector<Crossing> crossings = find_crossings(line.curve, flat, local);
			std::vector<std::pair<Real, Real> > in, out;
			int state = inside_shape(local, flat.points.front());
			const Real end = Real(line.curve.size());
			auto add = [&](Real from, Real to) {
				if (line.length_at(to) - line.length_at(from) > local.pixel)
					(state > 0 ? in : out).push_back(std::make_pair(from, to));
			};
			if (crossings.empty()) {
				add(0.0, end);
			} else {
				if (!line.loop)
					add(0.0, crossings.front().t);
				for (size_t i = 0; i < crossings.size(); ++i) {
					state += crossings[i].enters ? 1 : -1;
					add(crossings[i].t, i + 1 < crossings.size() ? crossings[i + 1].t : line.loop ? crossings[0].t + end : end);
				}
			}
			std::vector<std::pair<Real, Real> > &lost = mode == ERASE_OUTSIDE ? out : in, &left = mode == ERASE_OUTSIDE ? in : out;
			if (lost.empty()) {
				if (mode == ERASE_OUTSIDE)
					keep(layer, target.matrix);
				continue;
			}
			if (is_animated(layer, "bline") || is_animated(layer, "wplist"))
				{ ++result.animated; continue; }
			++result.changed;
			if (left.empty()) {
				if (mode == SPLIT)
					keep(layer, target.matrix);
				else
					editor.remove(layer);
				continue;
			}
			std::vector<std::pair<Real, Real> > parts = left;
			if (mode == SPLIT)
				parts.insert(parts.end(), lost.begin(), lost.end());
			const std::vector<Layer::Handle> layers = editor.set_parts(layer, line, parts);
			for (size_t i = mode == ERASE_OUTSIDE ? 0 : left.size(); i < layers.size(); ++i)
				keep(layers[i], target.matrix);
			continue;
		}

		const Curve curve = read_area(layer);
		if (curve.empty())
			continue;
		std::vector<Spline> in, out;
		bool touched = false;
		if (!cut_area(curve, local, in, out, touched)) {
			synfig::warning("VectorCut: unable to cut \"%s\"", layer->get_non_empty_description().c_str());
			continue;
		}
		const std::vector<Spline> &lost = mode == ERASE_OUTSIDE ? out : in, &left = mode == ERASE_OUTSIDE ? in : out;
		if (!touched && mode == ERASE_OUTSIDE)
			; // nothing inside: all of it goes
		else if (!touched || lost.empty()) {
			if (mode == ERASE_OUTSIDE)
				keep(layer, target.matrix);
			continue;
		}
		if (is_animated(layer, "bline") || is_animated(layer, "vector_list") || is_animated(layer, "radius")
		 || is_animated(layer, "point1") || is_animated(layer, "point2") || is_animated(layer, "origin"))
			{ ++result.animated; continue; }
		++result.changed;
		if (mode == SPLIT && left.empty()) {
			keep(layer, target.matrix);
			continue;
		}
		if (mode == SPLIT)
			for (const Layer::Handle& piece : editor.set_areas(layer, lost, false))
				keep(piece, target.matrix);
		if (!left.empty())
			for (const Layer::Handle& piece : editor.set_areas(layer, left, true))
				if (mode == ERASE_OUTSIDE)
					keep(piece, target.matrix);
		if (left.empty() || layer->get_name() != "region")
			editor.remove(layer);
	}
	return result;
}

VectorCut::Result
VectorCut::trim(CanvasInterface& canvas_interface, const TargetList& targets, const Points& gesture)
{
	Result result;
	struct Item { Target target; Line line; Flat flat; };
	std::vector<Item> items;
	auto to_shape = [](const Target& target, Curve curve) {
		const Vector origin = vector_param(target.layer, "origin");
		for (Bezier3& r : curve)
			for (Point* p : { &r.a, &r.b, &r.c, &r.d })
				*p = target.matrix.get_transformed(*p + origin);
		return curve;
	};
	for (const Target& target : targets) {
		if (!is_line_layer(target.layer))
			continue;
		const Line line = read_line(target.layer);
		if (!line.curve.empty() && line.total() > 1e-9) {
			const Item item = { target, line, Flat(to_shape(target, line.curve), 48) };
			items.push_back(item);
		}
	}

	// Where the edges of two lines cross, along the first one.
	auto meet = [](const Flat& a, const Points& b, bool same, std::vector<Real>& found) {
		const Rect box = bounds_of(b);
		for (size_t i = 0; i + 1 < a.points.size(); ++i) {
			Rect rect(a.points[i]);
			rect.expand(a.points[i + 1]);
			if (!touch(rect, box))
				continue;
			for (size_t k = 0; k + 1 < b.size(); ++k) {
				if (same && std::abs(int(i) - int(k)) < 2)
					continue;
				const Point &p = a.points[i], &q = a.points[i + 1];
				const Real sa = side(b[k], b[k + 1], p), sb = side(b[k], b[k + 1], q);
				if ((sa > 0.0) != (sb > 0.0) && (side(p, q, b[k]) > 0.0) != (side(p, q, b[k + 1]) > 0.0))
					found.push_back(a.t[i] + (a.t[i + 1] - a.t[i])*sa/(sa - sb));
			}
		}
	};

	Action::PassiveGrouper group(canvas_interface.get_instance().get(), _("Trim Lines"));
	Editor editor(canvas_interface);
	for (const Item& item : items) {
		std::vector<Real> hits, limits;
		if (gesture.size() > 1)
			meet(item.flat, gesture, false, hits);
		if (hits.empty())
			continue;
		for (const Item& other : items)
			meet(item.flat, other.flat.points, &other == &item, limits);
		std::sort(limits.begin(), limits.end());
		const Real end = Real(item.line.curve.size());
		// The start and the end of a closed line touch each other.
		limits.erase(std::remove_if(limits.begin(), limits.end(),
			[&](Real t) { return t < 1e-6 || t > end - 1e-6; }), limits.end());
		if (limits.empty())
			continue;
		if (is_animated(item.target.layer, "bline") || is_animated(item.target.layer, "wplist"))
			{ ++result.animated; continue; }

		std::vector<std::pair<Real, Real> > parts;
		if (item.line.loop) {
			if (limits.size() < 2)
				continue;
			for (size_t i = 0; i < limits.size(); ++i)
				parts.push_back(std::make_pair(limits[i], i + 1 < limits.size() ? limits[i + 1] : limits[0] + end));
		} else {
			limits.insert(limits.begin(), 0.0);
			limits.push_back(end);
			for (size_t i = 0; i + 1 < limits.size(); ++i)
				parts.push_back(std::make_pair(limits[i], limits[i + 1]));
		}
		std::vector<std::pair<Real, Real> > left;
		for (const auto& part : parts) {
			bool hit = false;
			for (Real t : hits)
				hit = hit || (t >= part.first && t <= part.second) || (t + end >= part.first && t + end <= part.second);
			if (hit || part.second - part.first < 1e-9)
				continue;
			if (!left.empty() && std::fabs(left.back().second - part.first) < 1e-9)
				left.back().second = part.second;
			else
				left.push_back(part);
		}
		if (item.line.loop && left.size() > 1 && std::fabs(left.back().second - end - left.front().first) < 1e-9) {
			left.front().first = left.back().first;
			left.front().second += end;
			left.pop_back();
		}
		++result.changed;
		if (left.empty())
			editor.remove(item.target.layer);
		else
			editor.set_parts(item.target.layer, item.line, left);
	}
	return result;
}

VectorCut::TargetList
VectorCut::move(CanvasInterface& canvas_interface, const TargetList& targets, const Matrix& matrix)
{
	Action::PassiveGrouper group(canvas_interface.get_instance().get(), _("Move Artwork"));
	Editor editor(canvas_interface);
	TargetList moved;
	for (const Target& target : targets) {
		const Layer::Handle& layer = target.layer;
		if (!target.matrix.is_invertible())
			continue;
		const Matrix local = target.matrix.get_inverted()*matrix*target.matrix;
		const Vector origin = vector_param(layer, "origin");
		auto convert = [&](const Point& p) { return local.get_transformed(p + origin) - origin; };
		if (is_area_layer(layer) && layer->get_name() != "region") {
			Curve curve = read_area(layer);
			for (Bezier3& r : curve)
				for (Point* p : { &r.a, &r.b, &r.c, &r.d })
					*p = convert(*p);
			if (!curve.empty()) {
				for (const Layer::Handle& region : editor.set_areas(layer, std::vector<Spline>(1, spline_of(curve, true)), false)) {
					const Target target_moved = { region, target.matrix };
					moved.push_back(target_moved);
				}
				editor.remove(layer);
			}
			continue;
		}
		bool loop;
		Spline spline = read_spline(layer, loop);
		if (spline.empty() || is_animated(layer, "bline"))
			continue;
		for (BLinePoint& p : spline) {
			const Vector t1 = local.get_transformed(p.get_tangent1(), false), t2 = local.get_transformed(p.get_tangent2(), false);
			p.set_vertex(convert(p.get_vertex()));
			p.set_tangents(t1, t2);
		}
		Editor::Nodes nodes(1, std::make_pair("bline", Editor::spline_node(spline, loop, layer->get_canvas())));
		Editor::Values values;
		const Real scale = std::sqrt(std::fabs(local.det()));
		if (is_line_layer(layer) && std::fabs(scale - 1.0) > 1e-6)
			values.push_back(std::make_pair("width", ValueBase(real_param(layer, "width")*scale)));
		editor.change(layer, nodes, values);
		moved.push_back(target);
	}
	return moved;
}

void
VectorCut::remove(CanvasInterface& canvas_interface, const TargetList& targets)
{
	Action::PassiveGrouper group(canvas_interface.get_instance().get(), _("Erase Artwork"));
	Editor editor(canvas_interface);
	for (const Target& target : targets)
		editor.remove(target.layer);
}

bool
VectorCut::trim_loop(Spline& points, std::vector<WidthPoint>& widths, bool align)
{
	if (points.size() < 3)
		return false;
	Line line;
	line.spline = points;
	line.prepare();
	line.has_widths = !widths.empty();
	for (const WidthPoint& p : widths) {
		const Width w = { p.get_position()*line.curve.size(), p.get_width(), p.get_side_type_before(), p.get_side_type_after() };
		line.widths.push_back(w);
	}

	// The biggest loop: the first crossing from the start, at its last place along the line.
	const Flat flat(line.curve, 48);
	const Points& p = flat.points;
	Real from = -1.0, to = -1.0;
	for (size_t i = 0; i + 1 < p.size() && from < 0.0; ++i)
		for (size_t k = p.size() - 2; k > i + 1; --k) {
			const Real sa = side(p[k], p[k + 1], p[i]), sb = side(p[k], p[k + 1], p[i + 1]);
			const Real sc = side(p[i], p[i + 1], p[k]), sd = side(p[i], p[i + 1], p[k + 1]);
			if ((sa > 0.0) != (sb > 0.0) && (sc > 0.0) != (sd > 0.0)) {
				from = flat.t[i] + (flat.t[i + 1] - flat.t[i])*sa/(sa - sb);
				to = flat.t[k] + (flat.t[k + 1] - flat.t[k])*sc/(sc - sd);
				break;
			}
		}
	// Only leftovers: a small curl in a long line is part of the drawing.
	if (from < 0.0 || line.length_at(to) - line.length_at(from) < line.total()*0.5)
		return false;

	const Line part = line.part(from, to);
	if (part.spline.size() < 3)
		return false;
	points = part.spline;
	const BLinePoint last = points.back();
	points.pop_back();
	BLinePoint& first = points.front();
	const Vector t1 = last.get_tangent1(), t2 = first.get_tangent2();
	if (align) {
		Vector direction = t1*(1.0/std::max(t1.mag(), Real(1e-9))) + t2*(1.0/std::max(t2.mag(), Real(1e-9)));
		direction = direction.mag() > 1e-6 ? direction/direction.mag() : t2/std::max(t2.mag(), Real(1e-9));
		first.set_split_tangent_both(true);
		first.set_tangents(direction*t1.mag(), direction*t2.mag());
		first.set_split_tangent_angle(false);
	} else {
		first.set_split_tangent_both(true);
		first.set_tangents(t1, t2);
	}
	first.set_width((first.get_width() + last.get_width())*0.5);
	widths.clear();
	for (const Width& w : part.widths)
		widths.push_back(WidthPoint(w.t/part.curve.size(), w.width, w.before, w.after));
	if (widths.size() > 1) {
		widths.front().set_width((widths.front().get_width() + widths.back().get_width())*0.5);
		widths.pop_back();
	}
	return true;
}
