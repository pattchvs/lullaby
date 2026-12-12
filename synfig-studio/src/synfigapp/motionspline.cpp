/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/motionspline.cpp
**	\brief Motion along a spline: control points shape the path, keys only time it (T8.2)
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**
**	This file is part of Lullaby (a fork of Synfig).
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

#include "motionspline.h"

#include <algorithm>
#include <cmath>
#include <functional>

#include <synfig/blinepoint.h>
#include <synfig/canvas.h>
#include <synfig/valuenodes/valuenode_bline.h>
#include <synfig/valuenodes/valuenode_blinecalcvertex.h>
#include <synfig/valuenodes/valuenode_const.h>

#include "action.h"
#include "action_system.h"
#include "canvasinterface.h"
#include "instance.h"
#include "localization.h"

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

//! Closer than this, in segments, a key sits on the vertex
const Real vertex_tolerance = 0.01;
//! Samples of the old motion between two keys
const int samples = 64;

typedef std::vector<BLinePoint> Points;

struct Spline
{
	Points points;
	std::vector<Waypoint> keys; //!< of the amount
	std::vector<Real> places;   //!< where each key is: 1.5 is half way from vertex 1 to vertex 2
};

Action::Handle
make(etl::handle<CanvasInterface> ci, const char* name)
{
	Action::Handle action = Action::create(name);
	action->set_param("canvas", ci->get_canvas());
	action->set_param("canvas_interface", ci);
	return action;
}

bool
perform(etl::handle<CanvasInterface> ci, Action::Handle action)
{
	return action->is_ready() && ci->get_instance()->perform_action(action);
}

ValueNode::Handle
link(const ValueNode::Handle& node, const char* name)
{
	const ValueNode_BLineCalcVertex::Handle spline = ValueNode_BLineCalcVertex::Handle::cast_dynamic(node);
	return spline ? ValueNode::Handle(spline->get_link(name)) : ValueNode::Handle();
}

ValueBase
to_bline(const Points& points)
{
	return ValueBase(ValueBase::List(points.begin(), points.end()));
}

Real
to_amount(const ValueBase& bline, Real place, int segments)
{
	if (place <= 0)
		return 0;
	return place >= segments ? 1 : std_to_hom(bline, place / segments, false, false);
}

Spline
read(const ValueNode::Handle& node)
{
	Spline out;
	const ValueBase bline = (*link(node, "bline"))(Time(0));
	for (const ValueBase& point : bline.get_list())
		out.points.push_back(point.get(BLinePoint()));
	const int segments = (int)out.points.size() - 1;
	for (const Waypoint& key : MotionSpline::amount(node)->waypoint_list()) {
		const Real value = std::max(Real(0), std::min(Real(1), key.get_value(key.get_time()).get(Real())));
		Real place = hom_to_std(bline, value, false, false) * segments;
		if (std::fabs(place - std::round(place)) < vertex_tolerance)
			place = std::round(place);
		out.keys.push_back(key);
		out.places.push_back(place);
	}
	return out;
}

//! Write the new shape, and the amounts that keep each key in its place on it
bool
write(etl::handle<CanvasInterface> ci, const ValueDesc& value, const Spline& spline)
{
	const ValueNode_BLineCalcVertex::Handle node = ValueNode_BLineCalcVertex::Handle::cast_dynamic(value.get_value_node());
	const ValueBase bline = to_bline(spline.points);
	Action::Handle action = make(ci, "ValueDescConnect");
	action->set_param("dest", ValueDesc(LinkableValueNode::Handle(node), node->get_link_index_from_name("bline")));
	action->set_param("src", ValueNode::Handle(ValueNode_BLine::create(bline)));
	if (!perform(ci, action))
		return false;

	const ValueNode_Animated::Handle amount = MotionSpline::amount(node);
	for (size_t i = 0; i < spline.keys.size(); ++i) {
		const Real place = to_amount(bline, spline.places[i], (int)spline.points.size() - 1);
		if (approximate_equal(place, spline.keys[i].get_value(spline.keys[i].get_time()).get(Real())))
			continue;
		Waypoint waypoint = spline.keys[i];
		waypoint.set_value(ValueBase(place));
		action = make(ci, "WaypointSet");
		action->set_param("value_node", ValueNode::Handle(amount));
		action->set_param("waypoint", waypoint);
		if (!perform(ci, action))
			return false;
	}
	return true;
}

//! Split the segment at \a place; the shape stays. Returns the index of the new vertex.
int
split(Spline& spline, Real place)
{
	const int i = std::max(0, std::min((int)spline.points.size() - 2, (int)std::floor(place)));
	const Real u = place - i;
	BLinePoint &a = spline.points[i], &b = spline.points[i + 1];
	const Vector p0 = a.get_vertex(), p1 = b.get_vertex(), t0 = a.get_tangent2(), t1 = b.get_tangent1();
	const Real u2 = u*u, u3 = u2*u;
	const Vector position = p0*(2*u3 - 3*u2 + 1) + t0*(u3 - 2*u2 + u) + p1*(3*u2 - 2*u3) + t1*(u3 - u2);
	const Vector slope = p0*(6*u2 - 6*u) + t0*(3*u2 - 4*u + 1) + p1*(6*u - 6*u2) + t1*(3*u2 - 2*u);

	BLinePoint middle;
	middle.set_split_tangent_both(true);
	middle.set_vertex(position);
	middle.set_tangents(slope*u, slope*(1 - u));
	a.set_tangents(a.get_tangent1(), t0*u);
	b.set_tangents(t1*(1 - u), b.get_tangent2());
	spline.points.insert(spline.points.begin() + i + 1, middle);

	for (Real& key : spline.places) {
		if (key <= i)
			continue;
		if (key >= i + 1)
			key += 1;
		else
			key = key - i <= u ? i + (key - i)/u : i + 1 + (key - i - u)/(1 - u);
	}
	return i + 1;
}

void
shape(Points& points, int index, WaypointEase::HandleMode mode)
{
	const Vector here = points[index].get_vertex();
	const Vector before = index > 0 ? here - points[index - 1].get_vertex() : Vector();
	const Vector after = index + 1 < (int)points.size() ? points[index + 1].get_vertex() - here : Vector();
	if (mode == WaypointEase::HANDLE_SMOOTH && index > 0 && index + 1 < (int)points.size())
		points[index].set_tangents((before + after)*0.5, (before + after)*0.5);
	else
		points[index].set_tangents(before, after);
}

//! A change of the spline of \a value in one undo step
bool
edit(etl::handle<CanvasInterface> ci, const ValueDesc& value, const char* name, const std::function<bool(Spline&)>& change)
{
	if (!ci || !value.is_valid() || !MotionSpline::is_spline(value.get_value_node()))
		return false;
	Spline spline = read(value.get_value_node());
	if (!change(spline))
		return false;
	Action::PassiveGrouper group(ci->get_instance().get(), name);
	if (write(ci, value, spline))
		return true;
	group.cancel();
	return false;
}

bool
has_key(const Spline& spline, int index)
{
	for (Real place : spline.places)
		if (place == index)
			return true;
	return false;
}

int
find_key(const Spline& spline, const Time& time)
{
	for (size_t i = 0; i < spline.keys.size(); ++i)
		if (spline.keys[i].get_time().is_equal(time))
			return (int)i;
	return -1;
}

} // END of anonymous namespace

ValueNode_Animated::Handle
MotionSpline::amount(const ValueNode::Handle& node)
{
	return ValueNode_Animated::Handle::cast_dynamic(link(node, "amount"));
}

bool
MotionSpline::is_spline(const ValueNode::Handle& node)
{
	const ValueNode_Animated::Handle moving = amount(node);
	if (!moving || moving->is_exported() || moving->waypoint_list().empty())
		return false;
	const ValueNode::Handle bline = link(node, "bline");
	// Shared with a drawing, or animated: not ours to change
	if (!bline || bline->is_exported() || bline->parent_count() > 1 || !bline->get_times().empty())
		return false;
	const ValueBase points = (*bline)(Time(0));
	return !points.get_loop() && points.get_list().size() > 1
		&& !(*link(node, "loop"))(Time(0)).get(bool())
		&& (*link(node, "homogeneous"))(Time(0)).get(bool());
}

bool
MotionSpline::convert(etl::handle<CanvasInterface> ci, const ValueDesc& value)
{
	if (!ci || !value.is_valid() || !value.is_value_node())
		return false;
	const ValueNode_Animated::Handle old = ValueNode_Animated::Handle::cast_dynamic(value.get_value_node());
	if (!old || old->is_exported() || old->get_type() != type_vector || old->waypoint_list().size() < 2)
		return false;

	Spline spline;
	const auto position = [&old](const Time& time) { return (*old)(time).get(Vector()); };
	for (const Waypoint& key : old->waypoint_list()) {
		BLinePoint point;
		point.set_split_tangent_both(true);
		point.set_vertex(position(key.get_time()));
		if (!spline.points.empty()) {
			const Time from = spline.keys.back().get_time(), length = key.get_time() - from;
			const Vector start = spline.points.back().get_vertex(), end = point.get_vertex();
			std::vector<Vector> path;
			std::vector<Real> distance(1, 0);
			for (int i = 0; i <= samples; ++i) {
				path.push_back(i == 0 ? start : i == samples ? end : position(from + length*i/samples));
				if (i)
					distance.push_back(distance.back() + (path[i] - path[i - 1]).mag());
			}
			const Real total = distance.back();
			if (total < 1e-6 || spline.keys.back().get_after() == INTERPOLATION_CONSTANT || key.get_before() == INTERPOLATION_CONSTANT) {
				// A hold, or a jump: the path goes straight
				if ((end - start).mag() < 1e-6) {
					spline.keys.push_back(key);
					spline.places.push_back(spline.points.size() - 1);
					continue;
				}
				spline.points.back().set_tangents(spline.points.back().get_tangent1(), end - start);
				point.set_tangents(end - start, end - start);
			} else {
				// The directions of the old path at both ends, and the length that passes through its middle
				int first = 1, last = samples - 1, middle = 1;
				while (first < samples && distance[first] < total*1e-3)
					++first;
				while (last > 0 && total - distance[last] < total*1e-3)
					--last;
				while (middle < samples && distance[middle] < total/2)
					++middle;
				const Vector out = (path[first] - start).norm(), in = (end - path[last]).norm();
				const Real step = distance[middle] - distance[middle - 1];
				const Vector half = path[middle - 1] + (path[middle] - path[middle - 1])*(step > 0 ? (total/2 - distance[middle - 1])/step : 0);
				const Vector turn = out - in;
				Real size = total;
				if (turn.mag_squared() > 1e-4)
					size = std::max(total*0.3, std::min(total*3, (half - (start + end)*0.5)*turn*8/turn.mag_squared()));
				spline.points.back().set_tangents(spline.points.back().get_tangent1(), out*size);
				point.set_tangents(in*size, in*size);
			}
		}
		spline.points.push_back(point);
		spline.keys.push_back(key);
		spline.places.push_back(spline.points.size() - 1);
	}
	if (spline.points.size() < 2)
		return false;

	const ValueBase bline = to_bline(spline.points);
	ValueNode_Animated::Handle moving = ValueNode_Animated::create(type_real);
	for (size_t i = 0; i < spline.keys.size(); ++i) {
		const Waypoint& key = spline.keys[i];
		moving->new_waypoint(key.get_time(), ValueBase(to_amount(bline, spline.places[i], (int)spline.points.size() - 1)));
		Waypoint& copy = *moving->find(key.get_time());
		copy.set_before(key.get_before());
		copy.set_after(key.get_after());
		copy.set_tension(key.get_tension());
		copy.set_continuity(key.get_continuity());
		copy.set_bias(key.get_bias());
		copy.set_temporal_tension_out(key.get_temporal_tension());
		copy.set_temporal_tension_in(key.get_temporal_tension_in());
	}
	moving->changed();

	LinkableValueNode::Handle node = ValueNode_BLineCalcVertex::create(ValueBase(Vector()));
	node->set_link("bline", ValueNode::Handle(ValueNode_BLine::create(bline)));
	node->set_link("loop", ValueNode::Handle(ValueNode_Const::create(ValueBase(false))));
	node->set_link("homogeneous", ValueNode::Handle(ValueNode_Const::create(ValueBase(true))));
	node->set_link("amount", ValueNode::Handle(moving));
	Action::Handle action = make(ci, "ValueDescConnect");
	action->set_param("dest", value);
	action->set_param("src", ValueNode::Handle(node));
	return perform(ci, action);
}

std::vector<std::pair<int, Vector>>
MotionSpline::control_points(const ValueNode::Handle& node)
{
	std::vector<std::pair<int, Vector>> out;
	if (!is_spline(node))
		return out;
	const Spline spline = read(node);
	for (int i = 0; i < (int)spline.points.size(); ++i)
		if (!has_key(spline, i))
			out.push_back(std::make_pair(i, spline.points[i].get_vertex()));
	return out;
}

int
MotionSpline::key_vertex(const ValueNode::Handle& node, const Time& time)
{
	if (!is_spline(node))
		return -1;
	const Spline spline = read(node);
	const int key = find_key(spline, time);
	return key < 0 || spline.places[key] != std::floor(spline.places[key]) ? -1 : (int)spline.places[key];
}

int
MotionSpline::add_point(etl::handle<CanvasInterface> ci, const ValueDesc& value, const Vector& position)
{
	int index = -1;
	const bool done = edit(ci, value, _("Add Control Point"), [&](Spline& spline) {
		const int segments = (int)spline.points.size() - 1;
		const Real place = find_closest_point(to_bline(spline.points), position, 0, false) * segments;
		if (std::fabs(place - std::round(place)) < vertex_tolerance)
			return false; // there is one already
		index = split(spline, place);
		return true;
	});
	return done ? index : -1;
}

bool
MotionSpline::move_point(etl::handle<CanvasInterface> ci, const ValueDesc& value, int index, const Vector& position)
{
	return edit(ci, value, _("Move Control Point"), [&](Spline& spline) {
		if (index < 0 || index >= (int)spline.points.size())
			return false;
		spline.points[index].set_vertex(position);
		return true;
	});
}

bool
MotionSpline::set_point_mode(etl::handle<CanvasInterface> ci, const ValueDesc& value, int index, WaypointEase::HandleMode mode)
{
	return edit(ci, value, _("Set Control Point"), [&](Spline& spline) {
		if (index < 0 || index >= (int)spline.points.size())
			return false;
		shape(spline.points, index, mode);
		return true;
	});
}

bool
MotionSpline::remove_point(etl::handle<CanvasInterface> ci, const ValueDesc& value, int index)
{
	return edit(ci, value, _("Remove Control Point"), [&](Spline& spline) {
		const int size = (int)spline.points.size();
		if (index < 0 || index >= size || size < 3 || has_key(spline, index))
			return false;
		// The neighbours reach as far as the two segments did
		if (index > 0 && index + 1 < size) {
			BLinePoint &a = spline.points[index - 1], &b = spline.points[index + 1];
			a.set_tangents(a.get_tangent1(), a.get_tangent2()*2);
			b.set_tangents(b.get_tangent1()*2, b.get_tangent2());
		}
		spline.points.erase(spline.points.begin() + index);
		for (Real& place : spline.places) {
			if (place >= index + 1)
				place -= 1;
			else if (place > index - 1)
				place = std::max(Real(0), index - 1 + (place - index + 1)/2);
			place = std::min(place, Real(size - 2));
		}
		return true;
	});
}

bool
MotionSpline::move_key(etl::handle<CanvasInterface> ci, const ValueDesc& value, const Time& time, const Vector& position)
{
	return edit(ci, value, _("Move Keyframe"), [&](Spline& spline) {
		const int key = find_key(spline, time);
		if (key < 0)
			return false;
		if (spline.places[key] != std::floor(spline.places[key]))
			split(spline, spline.places[key]);
		spline.points[(int)std::round(spline.places[key])].set_vertex(position);
		return true;
	});
}

bool
MotionSpline::set_key_mode(etl::handle<CanvasInterface> ci, const ValueDesc& value, const Time& time, WaypointEase::HandleMode mode)
{
	return edit(ci, value, _("Set Control Point"), [&](Spline& spline) {
		const int key = find_key(spline, time);
		if (key < 0)
			return false;
		if (spline.places[key] != std::floor(spline.places[key]))
			split(spline, spline.places[key]);
		shape(spline.points, (int)std::round(spline.places[key]), mode);
		return true;
	});
}
