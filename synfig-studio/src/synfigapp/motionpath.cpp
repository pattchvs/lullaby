/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/motionpath.cpp
**	\brief The path that the position of a layer follows (T8.2)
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

#include "motionpath.h"
#include "motionspline.h"

#include <set>

#include <synfig/canvas.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_composite.h>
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

//! An animated vector, a spline, or X and Y in a composite with at least one of them animated
bool
is_path(const ValueNode::Handle& node)
{
	if (ValueNode_Animated::Handle::cast_dynamic(node))
		return node->get_type() == type_vector;
	if (MotionSpline::is_spline(node))
		return true;
	const ValueNode_Composite::Handle composite = ValueNode_Composite::Handle::cast_dynamic(node);
	if (!composite || composite->get_type() != type_vector)
		return false;
	bool animated = false;
	for (int axis = 0; axis < 2; ++axis) {
		const ValueNode::Handle link = composite->get_link(axis);
		if (ValueNode_Animated::Handle::cast_dynamic(link))
			animated = true;
		else if (!ValueNode_Const::Handle::cast_dynamic(link))
			return false;
	}
	return animated;
}

//! The animated nodes of the path: itself, the amount of a spline, or X and Y
std::vector<ValueNode_Animated::Handle>
channels(const ValueDesc& value)
{
	std::vector<ValueNode_Animated::Handle> out;
	const ValueNode::Handle node = value.get_value_node();
	if (ValueNode_Animated::Handle animated = ValueNode_Animated::Handle::cast_dynamic(node))
		out.push_back(animated);
	else if (ValueNode_Animated::Handle amount = MotionSpline::amount(node))
		out.push_back(amount);
	else if (const ValueNode_Composite::Handle composite = ValueNode_Composite::Handle::cast_dynamic(node))
		for (int axis = 0; axis < 2; ++axis)
			if (ValueNode_Animated::Handle link = ValueNode_Animated::Handle::cast_dynamic(composite->get_link(axis)))
				out.push_back(link);
	return out;
}

const Waypoint*
find_key(const ValueNode_Animated::Handle& node, const Time& time)
{
	for (const Waypoint& w : node->waypoint_list())
		if (w.get_time().is_equal(time))
			return &w;
	return nullptr;
}

bool
set_key(etl::handle<CanvasInterface> ci, const ValueNode_Animated::Handle& node, const Time& time, const ValueBase& value)
{
	const Waypoint* key = find_key(node, time);
	Waypoint waypoint = key ? *key : node->new_waypoint_at_time(time);
	waypoint.set_value(value);
	Action::Handle action = make(ci, key ? "WaypointSet" : "WaypointAdd");
	action->set_param("value_node", ValueNode::Handle(node));
	action->set_param("waypoint", waypoint);
	return perform(ci, action);
}

} // END of anonymous namespace

ValueDesc
MotionPath::position_value(const Layer::Handle& layer)
{
	if (!layer)
		return ValueDesc();
	for (const char* name : { "transformation", "origin" }) {
		const Layer::DynamicParamList::const_iterator param = layer->dynamic_param_list().find(name);
		if (param == layer->dynamic_param_list().end())
			continue;
		const ValueDesc value(layer, name);
		const ValueNode::Handle node(param->second);
		if (is_path(node))
			return value;
		const ValueNode_Composite::Handle composite = ValueNode_Composite::Handle::cast_dynamic(node);
		if (composite && composite->get_type() == type_transformation) {
			const int offset = composite->get_link_index_from_name("offset");
			if (is_path(composite->get_link(offset)))
				return ValueDesc(LinkableValueNode::Handle(composite), offset, value);
		}
	}
	return ValueDesc();
}

Vector
MotionPath::position(const ValueDesc& value, const Time& time)
{
	return (*value.get_value_node())(time).get(Vector());
}

std::vector<Time>
MotionPath::keys(const ValueDesc& value)
{
	std::set<Time> times;
	if (value.is_valid())
		for (const ValueNode_Animated::Handle& node : channels(value))
			for (const Waypoint& w : node->waypoint_list())
				times.insert(w.get_time());
	std::vector<Time> out;
	for (const Time& time : times)
		if (out.empty() || !out.back().is_equal(time))
			out.push_back(time);
	return out;
}

bool
MotionPath::move_key(etl::handle<CanvasInterface> ci, const ValueDesc& value, const Time& time, const Vector& position)
{
	if (!ci || !value.is_valid() || !is_path(value.get_value_node()))
		return false;
	if (MotionSpline::is_spline(value.get_value_node()))
		return MotionSpline::move_key(ci, value, time, position);
	Action::PassiveGrouper group(ci->get_instance().get(), _("Move Keyframe"));
	bool done = true;
	if (ValueNode_Animated::Handle node = ValueNode_Animated::Handle::cast_dynamic(value.get_value_node())) {
		done = set_key(ci, node, time, ValueBase(position));
	} else {
		const ValueNode_Composite::Handle composite = ValueNode_Composite::Handle::cast_dynamic(value.get_value_node());
		for (int axis = 0; axis < 2 && done; ++axis) {
			const ValueNode::Handle link = composite->get_link(axis);
			if (approximate_equal((*link)(time).get(Real()), position[axis]))
				continue;
			if (ValueNode_Animated::Handle animated = ValueNode_Animated::Handle::cast_dynamic(link)) {
				done = set_key(ci, animated, time, ValueBase(position[axis]));
			} else {
				Action::Handle action = make(ci, "ValueNodeConstSet");
				action->set_param("value_node", link);
				action->set_param("new_value", ValueBase(position[axis]));
				done = perform(ci, action);
			}
		}
	}
	if (!done)
		group.cancel();
	return done;
}

bool
MotionPath::set_handle_mode(etl::handle<CanvasInterface> ci, const ValueDesc& value, const Time& time, WaypointEase::HandleMode mode)
{
	if (!ci || !value.is_valid())
		return false;
	if (MotionSpline::is_spline(value.get_value_node()))
		return MotionSpline::set_key_mode(ci, value, time, mode);
	std::vector<WaypointEase::Key> picked;
	for (const ValueNode_Animated::Handle& node : channels(value))
		if (const Waypoint* key = find_key(node, time))
			picked.push_back(WaypointEase::Key(node, key->get_time()));
	return WaypointEase::set_handle_mode(ci, picked, mode) > 0;
}

bool
MotionPath::remove_key(etl::handle<CanvasInterface> ci, const ValueDesc& value, const Time& time)
{
	if (!ci || !value.is_valid())
		return false;
	Action::PassiveGrouper group(ci->get_instance().get(), _("Remove Keyframe"));
	bool done = false;
	for (const ValueNode_Animated::Handle& node : channels(value)) {
		const Waypoint* key = find_key(node, time);
		// An animated value without waypoints has no value
		if (!key || node->waypoint_list().size() < 2)
			continue;
		const Waypoint waypoint = *key;
		Action::Handle action = make(ci, "WaypointRemove");
		action->set_param("value_node", ValueNode::Handle(node));
		action->set_param("waypoint", waypoint);
		if (!perform(ci, action)) {
			group.cancel();
			return false;
		}
		done = true;
	}
	if (!done)
		group.cancel();
	return done;
}
