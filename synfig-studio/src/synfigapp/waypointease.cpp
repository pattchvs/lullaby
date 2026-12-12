/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/waypointease.cpp
**	\brief Ease presets for the waypoints of the selected layers.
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

#include "waypointease.h"

#include <cmath>

#include <synfig/valuenodes/valuenode_animated.h>

#include "action.h"
#include "action_system.h"
#include "canvasinterface.h"
#include "instance.h"
#include "layerkeys.h"
#include "localization.h"
#include "main.h"

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

bool
in_range(const Time& t, const Time& from, const Time& to)
{
	return !((t < from && !t.is_equal(from)) || (t > to && !t.is_equal(to)));
}

bool
has_key_at(ValueNode_Animated::Handle node, const Time& time)
{
	for (const Waypoint& w : node->waypoint_list())
		if (w.get_time().is_equal(time))
			return true;
	return false;
}

bool
perform_waypoint(etl::handle<CanvasInterface> ci, const char* name, ValueNode_Animated::Handle node, const Waypoint* waypoint, const Time* time)
{
	Action::Handle action = Action::create(name);
	action->set_param("canvas", ci->get_canvas());
	action->set_param("canvas_interface", ci);
	action->set_param("value_node", ValueNode::Handle(node));
	if (waypoint)
		action->set_param("waypoint", *waypoint);
	if (time)
		action->set_param("time", *time);
	return action->is_ready() && ci->get_instance()->perform_action(action);
}

//! Make the waypoints of \a node in range hold their value; counts them in \a changed.
bool
hold(etl::handle<CanvasInterface> ci, ValueNode_Animated::Handle node, const Time& from, const Time& to, int& changed)
{
	for (Waypoint waypoint : node->waypoint_list()) {
		if (!in_range(waypoint.get_time(), from, to))
			continue;
		if (waypoint.get_before() == INTERPOLATION_CONSTANT && waypoint.get_after() == INTERPOLATION_CONSTANT)
			continue;
		waypoint.set_before(INTERPOLATION_CONSTANT);
		waypoint.set_after(INTERPOLATION_CONSTANT);
		if (!perform_waypoint(ci, "WaypointSet", node, &waypoint, nullptr))
			return false;
		++changed;
	}
	return true;
}

} // END of anonymous namespace

Real
WaypointEase::tension_of(Preset preset)
{
	switch (preset) {
	case FAST:   return 0.3;
	case MEDIUM: return 0.6;
	case SLOW:   return 1.0;
	default:     return 0.0;
	}
}

int
WaypointEase::apply(etl::handle<CanvasInterface> ci, const std::vector<Layer::Handle>& layers, Preset preset, const Time& from, const Time& to, Side side)
{
	const Real tension = tension_of(preset);
	return apply_strength(ci, layers, tension, tension, from, to, side);
}

int
WaypointEase::apply_strength(etl::handle<CanvasInterface> ci, const std::vector<Layer::Handle>& layers, Real ease_in, Real ease_out, const Time& from, const Time& to, Side side)
{
	if (!ci)
		return 0;
	Action::PassiveGrouper group(ci->get_instance().get(), _("Set Ease"));
	int changed = 0;
	for (const Layer::Handle& layer : layers) {
		if (!layer)
			continue;
		for (const ValueDesc& value_desc : LayerKeys::animated_values(layer)) {
			ValueNode_Animated::Handle node = ValueNode_Animated::Handle::cast_dynamic(value_desc.get_value_node());
			for (Waypoint waypoint : node->waypoint_list()) {
				const Time& t = waypoint.get_time();
				if ((t < from && !t.is_equal(from)) || (t > to && !t.is_equal(to)))
					continue;
				const Real new_in = side == EASE_OUT ? waypoint.get_temporal_tension_in() : ease_in;
				const Real new_out = side == EASE_IN ? waypoint.get_temporal_tension() : ease_out;
				if (std::fabs(waypoint.get_temporal_tension_in() - new_in) < 1e-9 && std::fabs(waypoint.get_temporal_tension() - new_out) < 1e-9)
					continue;
				waypoint.set_temporal_tension_in(new_in);
				waypoint.set_temporal_tension_out(new_out);
				Action::Handle action = Action::create("WaypointSet");
				action->set_param("canvas", ci->get_canvas());
				action->set_param("canvas_interface", ci);
				action->set_param("value_node", ValueNode::Handle(node));
				action->set_param("waypoint", waypoint);
				if (!action->is_ready() || !ci->get_instance()->perform_action(action)) {
					group.cancel();
					return 0;
				}
				++changed;
			}
		}
	}
	if (!changed)
		group.cancel();
	return changed;
}

int
WaypointEase::apply(etl::handle<CanvasInterface> ci, const std::vector<Layer::Handle>& layers, Preset preset)
{
	return apply(ci, layers, preset, Time::begin(), Time::end());
}

bool
WaypointEase::first_strength(const std::vector<Layer::Handle>& layers, const Time& from, const Time& to, Real& ease_in, Real& ease_out)
{
	for (const Layer::Handle& layer : layers) {
		if (!layer)
			continue;
		for (const ValueDesc& value_desc : LayerKeys::animated_values(layer)) {
			ValueNode_Animated::Handle node = ValueNode_Animated::Handle::cast_dynamic(value_desc.get_value_node());
			for (const Waypoint& waypoint : node->waypoint_list())
				if (in_range(waypoint.get_time(), from, to)) {
					ease_in = waypoint.get_temporal_tension_in();
					ease_out = waypoint.get_temporal_tension();
					return true;
				}
		}
	}
	return false;
}

int
WaypointEase::stop_motion(etl::handle<CanvasInterface> ci, const std::vector<Layer::Handle>& layers, const Time& from, const Time& to)
{
	if (!ci)
		return 0;
	Action::PassiveGrouper group(ci->get_instance().get(), _("Stop Motion Keyframes"));
	int changed = 0;
	for (const Layer::Handle& layer : layers)
		if (layer)
			for (const ValueDesc& value_desc : LayerKeys::animated_values(layer))
				if (!hold(ci, ValueNode_Animated::Handle::cast_dynamic(value_desc.get_value_node()), from, to, changed)) {
					group.cancel();
					return 0;
				}
	if (!changed)
		group.cancel();
	return changed;
}

int
WaypointEase::steps_on(etl::handle<CanvasInterface> ci, const std::vector<Layer::Handle>& layers, int step_frames, const Time& from, const Time& to)
{
	if (!ci || step_frames < 1)
		return 0;
	const Real fps = ci->get_canvas()->rend_desc().get_frame_rate();
	const Time step = Time(step_frames) / fps;
	Action::PassiveGrouper group(ci->get_instance().get(), _("Steps On"));
	int changed = 0;
	for (const Layer::Handle& layer : layers) {
		if (!layer)
			continue;
		for (const ValueDesc& value_desc : LayerKeys::animated_values(layer)) {
			ValueNode_Animated::Handle node = ValueNode_Animated::Handle::cast_dynamic(value_desc.get_value_node());
			// Key the span while the curve is still smooth, then hold every key
			std::vector<Time> times;
			for (const Waypoint& w : node->waypoint_list())
				if (in_range(w.get_time(), from, to))
					times.push_back(w.get_time());
			for (size_t i = 0; i + 1 < times.size(); ++i)
				for (Time t = times[i] + step; t < times[i + 1] && !t.is_equal(times[i + 1]); t += step)
					if (!has_key_at(node, t)) {
						if (!perform_waypoint(ci, "WaypointAdd", node, nullptr, &t)) {
							group.cancel();
							return 0;
						}
						++changed;
					}
			if (!hold(ci, node, from, to, changed)) {
				group.cancel();
				return 0;
			}
		}
	}
	if (!changed)
		group.cancel();
	return changed;
}

int
WaypointEase::motion(etl::handle<CanvasInterface> ci, const std::vector<Layer::Handle>& layers, const Time& from, const Time& to)
{
	if (!ci)
		return 0;
	// A constant default would keep the keys held
	const Interpolation interpolation = synfigapp::Main::get_interpolation() == INTERPOLATION_CONSTANT
		? INTERPOLATION_CLAMPED : synfigapp::Main::get_interpolation();
	Action::PassiveGrouper group(ci->get_instance().get(), _("Motion Keyframes"));
	int changed = 0;
	for (const Layer::Handle& layer : layers) {
		if (!layer)
			continue;
		for (const ValueDesc& value_desc : LayerKeys::animated_values(layer)) {
			ValueNode_Animated::Handle node = ValueNode_Animated::Handle::cast_dynamic(value_desc.get_value_node());
			for (Waypoint waypoint : node->waypoint_list()) {
				if (!in_range(waypoint.get_time(), from, to))
					continue;
				if (waypoint.get_before() != INTERPOLATION_CONSTANT && waypoint.get_after() != INTERPOLATION_CONSTANT)
					continue;
				waypoint.set_before(interpolation);
				waypoint.set_after(interpolation);
				if (!perform_waypoint(ci, "WaypointSet", node, &waypoint, nullptr)) {
					group.cancel();
					return 0;
				}
				++changed;
			}
		}
	}
	if (!changed)
		group.cancel();
	return changed;
}
