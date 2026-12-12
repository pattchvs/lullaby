/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/layerkeys.cpp
**	\brief Animation menu commands on the selected layers: keys, reset, flip.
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

#include "layerkeys.h"

#include <set>

#include <synfig/canvas.h>
#include <synfig/transformation.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_composite.h>

#include "action.h"
#include "action_system.h"
#include "canvasinterface.h"
#include "instance.h"
#include "localization.h"
#include "value_desc.h"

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

bool
has_param(Layer::Handle layer, const String& name)
{
	for (const auto& p : layer->get_param_vocab())
		if (p.get_name() == name)
			return true;
	return false;
}

//! Animated values under \a value_desc, through converted values; each node once.
void
collect_animated(const ValueDesc& value_desc, std::vector<ValueDesc>& out, std::set<ValueNode*>& seen)
{
	if (!value_desc.is_value_node())
		return;
	ValueNode::Handle node = value_desc.get_value_node();
	if (!node || !seen.insert(node.get()).second)
		return;
	if (ValueNode_Animated::Handle::cast_dynamic(node)) {
		out.push_back(value_desc);
		return;
	}
	if (LinkableValueNode::Handle linkable = LinkableValueNode::Handle::cast_dynamic(node))
		for (int i = 0; i < linkable->link_count(); ++i)
			collect_animated(ValueDesc(linkable, i, value_desc), out, seen);
}

std::vector<ValueDesc>
animated_values(Layer::Handle layer)
{
	std::vector<ValueDesc> out;
	std::set<ValueNode*> seen;
	for (const auto& p : layer->get_param_vocab())
		collect_animated(ValueDesc(layer, p.get_name()), out, seen);
	return out;
}

//! The values that make the position of a layer: its transformation (or its parts when converted), else its origin.
std::vector<ValueDesc>
position_values(Layer::Handle layer)
{
	std::vector<ValueDesc> out;
	const String name = has_param(layer, "transformation") ? "transformation" : has_param(layer, "origin") ? "origin" : "";
	if (name.empty())
		return out;
	ValueDesc value_desc(layer, name);
	if (!value_desc.is_value_node()) {
		out.push_back(value_desc);
		return out;
	}
	if (ValueNode_Composite::Handle composite = ValueNode_Composite::Handle::cast_dynamic(value_desc.get_value_node()))
		for (int i = 0; i < composite->link_count(); ++i) {
			ValueDesc part(LinkableValueNode::Handle(composite), i, value_desc);
			if (part.is_const())
				out.push_back(part);
		}
	return out;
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
set_value(etl::handle<CanvasInterface> ci, const ValueDesc& value_desc, const ValueBase& value, const Time& time)
{
	Action::Handle action = make(ci, "ValueDescSet");
	action->set_param("value_desc", value_desc);
	action->set_param("new_value", value);
	action->set_param("time", time);
	return perform(ci, action);
}

} // END of anonymous namespace

std::vector<ValueDesc>
LayerKeys::animated_values(Layer::Handle layer)
{
	return ::animated_values(layer);
}

Time
LayerKeys::neighbour_key(const LayerList& layers, const Time& time, bool next)
{
	Time best = time;
	bool found = false;
	for (const Layer::Handle& layer : layers) {
		if (!layer)
			continue;
		for (const TimePoint& point : layer->get_times()) {
			const Time& t = point.get_time();
			if (next ? t > time && !t.is_equal(time) && (!found || t < best)
			         : t < time && !t.is_equal(time) && (!found || t > best)) {
				best = t;
				found = true;
			}
		}
	}
	return best;
}

bool
LayerKeys::key_all(etl::handle<CanvasInterface> ci, const LayerList& layers, const Time& time)
{
	if (!ci || layers.empty())
		return false;
	Action::PassiveGrouper group(ci->get_instance().get(), _("Add Keyframe"));
	bool done = false;
	for (const Layer::Handle& layer : layers) {
		for (const ValueDesc& value_desc : animated_values(layer)) {
			ValueNode_Animated::Handle node = ValueNode_Animated::Handle::cast_dynamic(value_desc.get_value_node());
			if (has_key_at(node, time))
				continue;
			Action::Handle action = make(ci, "WaypointAdd");
			action->set_param("value_node", ValueNode::Handle(node));
			action->set_param("time", time);
			if (!perform(ci, action)) {
				group.cancel();
				return false;
			}
			done = true;
		}
		// A static transformation cannot be animated as a whole: split it into position, angle, skew and scale
		if (has_param(layer, "transformation") && !ValueDesc(layer, "transformation").is_value_node()) {
			Action::Handle action = make(ci, "ValueDescConvert");
			action->set_param("value_desc", ValueDesc(layer, "transformation"));
			action->set_param("type", String("composite"));
			action->set_param("time", time);
			if (!perform(ci, action)) {
				group.cancel();
				return false;
			}
		}
		// A static position starts its animation here
		for (const ValueDesc& value_desc : position_values(layer)) {
			Action::Handle action = make(ci, "ValueDescConnect");
			action->set_param("dest", value_desc);
			action->set_param("src", ValueNode::Handle(ValueNode_Animated::create(value_desc.get_value(time), time)));
			if (!perform(ci, action)) {
				group.cancel();
				return false;
			}
			done = true;
		}
	}
	return done;
}

bool
LayerKeys::reset(etl::handle<CanvasInterface> ci, const LayerList& layers, const Time& time, ResetMode mode)
{
	if (!ci || layers.empty())
		return false;
	static const char* names[] = { "transformation", "origin", "z_depth" };
	Action::PassiveGrouper group(ci->get_instance().get(), _("Reset"));
	bool done = false;
	for (const Layer::Handle& layer : layers) {
		Layer::Handle fresh = Layer::create(layer->get_name());
		if (!fresh)
			continue;
		const bool has_transformation = has_param(layer, "transformation");
		for (const char* name : names) {
			const String param(name);
			if (!has_param(layer, param))
				continue;
			if (mode == RESET_TRANSFORM && param != (has_transformation ? "transformation" : "origin"))
				continue;
			if (mode == RESET_ALL_EXCEPT_Z && param == "z_depth")
				continue;
			const ValueDesc value_desc(layer, param);
			const ValueBase value = fresh->get_param(param);
			if (value_desc.get_value(time) == value)
				continue;
			if (!set_value(ci, value_desc, value, time)) {
				group.cancel();
				return false;
			}
			done = true;
		}
	}
	return done;
}

bool
LayerKeys::clear_values(etl::handle<CanvasInterface> ci, const LayerList& layers, const Time& time)
{
	if (!ci || layers.empty())
		return false;
	Action::PassiveGrouper group(ci->get_instance().get(), _("Clear All Values"));
	bool done = false;
	for (const Layer::Handle& layer : layers)
		for (const ValueDesc& value_desc : animated_values(layer)) {
			Action::Handle action = make(ci, "ValueDescDisconnect");
			action->set_param("value_desc", value_desc);
			action->set_param("time", time);
			if (!perform(ci, action)) {
				group.cancel();
				return false;
			}
			done = true;
		}
	return done;
}

bool
LayerKeys::flip(etl::handle<CanvasInterface> ci, const LayerList& layers, const Time& time, bool horizontal)
{
	if (!ci || layers.empty())
		return false;
	Action::PassiveGrouper group(ci->get_instance().get(), horizontal ? _("Flip Horizontal") : _("Flip Vertical"));
	bool done = false;
	for (const Layer::Handle& layer : layers) {
		if (!has_param(layer, "transformation"))
			continue;
		const ValueDesc value_desc(layer, "transformation");
		Transformation transformation = value_desc.get_value(time).get(Transformation());
		transformation.scale[horizontal ? 0 : 1] *= -1;
		if (!set_value(ci, value_desc, transformation, time)) {
			group.cancel();
			return false;
		}
		done = true;
	}
	return done;
}

bool
LayerKeys::separate_position(etl::handle<CanvasInterface> ci, const LayerList& layers, const Time& time)
{
	if (!ci || layers.empty())
		return false;
	Action::PassiveGrouper group(ci->get_instance().get(), _("Separate Position"));
	bool done = false;
	for (const Layer::Handle& layer : layers) {
		if (!layer)
			continue;
		// A static transformation is split into its parts first
		if (has_param(layer, "transformation") && !ValueDesc(layer, "transformation").is_value_node()) {
			Action::Handle action = make(ci, "ValueDescConvert");
			action->set_param("value_desc", ValueDesc(layer, "transformation"));
			action->set_param("type", String("composite"));
			action->set_param("time", time);
			if (!perform(ci, action)) {
				group.cancel();
				return false;
			}
		}
		ValueDesc position;
		if (has_param(layer, "transformation")) {
			auto composite = ValueNode_Composite::Handle::cast_dynamic(ValueDesc(layer, "transformation").get_value_node());
			if (!composite)
				continue;
			position = ValueDesc(LinkableValueNode::Handle(composite), composite->get_link_index_from_name("offset"), ValueDesc(layer, "transformation"));
		} else if (has_param(layer, "origin")) {
			position = ValueDesc(layer, "origin");
		} else {
			continue;
		}
		if (position.get_value_type() != type_vector)
			continue;

		ValueNode::Handle node = position.is_value_node() ? position.get_value_node() : ValueNode::Handle();
		if (ValueNode_Composite::Handle::cast_dynamic(node))
			continue; // already separate
		ValueNode_Animated::Handle animated = ValueNode_Animated::Handle::cast_dynamic(node);
		if (node && !animated && !position.is_const())
			continue; // some other conversion drives it: leave it alone

		LinkableValueNode::Handle split = ValueNode_Composite::create(position.get_value(time));
		if (animated) {
			for (int axis = 0; axis < 2; ++axis) {
				ValueNode_Animated::Handle channel = ValueNode_Animated::create(type_real);
				for (const Waypoint& w : animated->waypoint_list()) {
					Waypoint copy = *channel->new_waypoint(w.get_time(), ValueBase(w.get_value(w.get_time()).get(Vector())[axis]));
					copy.set_before(w.get_before());
					copy.set_after(w.get_after());
					copy.set_tension(w.get_tension());
					copy.set_continuity(w.get_continuity());
					copy.set_bias(w.get_bias());
					copy.set_temporal_tension_out(w.get_temporal_tension());
					copy.set_temporal_tension_in(w.get_temporal_tension_in());
					*channel->find(w.get_time()) = copy;
				}
				channel->changed();
				split->set_link(axis, channel);
			}
		}
		Action::Handle action = make(ci, "ValueDescConnect");
		action->set_param("dest", position);
		action->set_param("src", ValueNode::Handle(split));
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
