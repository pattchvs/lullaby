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

#include <functional>
#include <map>
#include <set>

#include <synfig/canvas.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/transformation.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_composite.h>
#include <synfig/valuenodes/valuenode_const.h>
#include <synfig/valuenodes/valuenode_scale.h>

#include "action.h"
#include "action_system.h"
#include "canvasinterface.h"
#include "instance.h"
#include "localization.h"
#include "motionspline.h"
#include "nodeviewmodel.h"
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
		if (!layer || is_effectively_locked(layer) || !has_param(layer, "transformation"))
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

namespace {

//! The waypoints of both axes of \a node, one per time, as they are in X first. False when something else drives it.
bool
pair_keys(ValueNode::Handle node, std::map<Time, Waypoint>& keys)
{
	std::vector<ValueNode::Handle> channels;
	if (ValueNode_Composite::Handle composite = ValueNode_Composite::Handle::cast_dynamic(node))
		channels = { ValueNode::Handle(composite->get_link(0)), ValueNode::Handle(composite->get_link(1)) };
	else if (ValueNode_Scale::Handle scale = ValueNode_Scale::Handle::cast_dynamic(node)) {
		if (!ValueNode_Const::Handle::cast_dynamic(ValueNode::Handle(scale->get_link("link"))))
			return false;
		channels = { ValueNode::Handle(scale->get_link("scalar")) };
	} else if (MotionSpline::is_spline(node)) {
		channels = { ValueNode::Handle(MotionSpline::amount(node)) };
	} else if (node) {
		channels = { node };
	}
	for (const ValueNode::Handle& channel : channels) {
		if (ValueNode_Const::Handle::cast_dynamic(channel))
			continue;
		ValueNode_Animated::Handle animated = ValueNode_Animated::Handle::cast_dynamic(channel);
		if (!animated)
			return false;
		for (const Waypoint& w : animated->waypoint_list()) {
			bool known = false;
			for (const auto& key : keys)
				known = known || key.first.is_equal(w.get_time());
			if (!known)
				keys.insert(std::make_pair(w.get_time(), w));
		}
	}
	return true;
}

//! A curve with the times, interpolation and ease of \a keys; a constant when there are none.
ValueNode::Handle
make_channel(Type& type, const std::map<Time, Waypoint>& keys, const Time& time, const std::function<ValueBase(const Time&)>& value)
{
	if (keys.empty())
		return ValueNode::Handle(ValueNode_Const::create(value(time)));
	ValueNode_Animated::Handle channel = ValueNode_Animated::create(type);
	for (const auto& key : keys) {
		const Waypoint& w = key.second;
		channel->new_waypoint(key.first, value(key.first));
		Waypoint& copy = *channel->find(key.first);
		copy.set_before(w.get_before());
		copy.set_after(w.get_after());
		copy.set_tension(w.get_tension());
		copy.set_continuity(w.get_continuity());
		copy.set_bias(w.get_bias());
		copy.set_temporal_tension_out(w.get_temporal_tension());
		copy.set_temporal_tension_in(w.get_temporal_tension_in());
	}
	channel->changed();
	return ValueNode::Handle(channel);
}

//! A LayerKeys::PairType, or -1 for a converter that is none of them
int
pair_type(ValueNode::Handle node)
{
	if (ValueNode_Composite::Handle::cast_dynamic(node))
		return LayerKeys::PAIR_SEPARATE;
	if (ValueNode_Scale::Handle::cast_dynamic(node))
		return LayerKeys::PAIR_LOCKED;
	if (LinkableValueNode::Handle::cast_dynamic(node))
		return -1;
	return LayerKeys::PAIR_TOGETHER;
}

//! \a part is the name of the value inside a transformation; \a param the parameter of layers without one, if any.
bool
set_pair_type(etl::handle<CanvasInterface> ci, const LayerKeys::LayerList& layers, const Time& time, LayerKeys::PairType type, const char* part, const char* param, const char* name)
{
	if (!ci || layers.empty())
		return false;
	Action::PassiveGrouper group(ci->get_instance().get(), name);
	bool done = false;
	for (const Layer::Handle& layer : layers) {
		if (!layer)
			continue;
		ValueDesc target;
		if (has_param(layer, "transformation")) {
			// A static transformation is split into its parts first
			if (!ValueDesc(layer, "transformation").is_value_node()) {
				if (type == LayerKeys::PAIR_TOGETHER)
					continue; // already so
				Action::Handle action = make(ci, "ValueDescConvert");
				action->set_param("value_desc", ValueDesc(layer, "transformation"));
				action->set_param("type", String("composite"));
				action->set_param("time", time);
				if (!perform(ci, action)) {
					group.cancel();
					return false;
				}
			}
			auto composite = ValueNode_Composite::Handle::cast_dynamic(ValueDesc(layer, "transformation").get_value_node());
			if (!composite)
				continue;
			target = ValueDesc(LinkableValueNode::Handle(composite), composite->get_link_index_from_name(part), ValueDesc(layer, "transformation"));
		} else if (param && has_param(layer, param)) {
			target = ValueDesc(layer, param);
		} else {
			continue;
		}
		if (target.get_value_type() != type_vector)
			continue;

		const ValueNode::Handle node = target.is_value_node() ? target.get_value_node() : ValueNode::Handle();
		std::map<Time, Waypoint> keys;
		// Some other conversion drives it: leave it alone
		if (pair_type(node) == type || !pair_keys(node, keys))
			continue;

		const auto value = [&target](const Time& t) { return target.get_value(t).get(Vector()); };
		ValueNode::Handle result;
		if (type == LayerKeys::PAIR_TOGETHER) {
			result = make_channel(type_vector, keys, time, [&value](const Time& t) { return ValueBase(value(t)); });
		} else if (type == LayerKeys::PAIR_SEPARATE) {
			LinkableValueNode::Handle split = ValueNode_Composite::create(target.get_value(time));
			for (int axis = 0; axis < 2; ++axis)
				split->set_link(axis, make_channel(type_real, keys, time, [&value, axis](const Time& t) { return ValueBase(value(t)[axis]); }));
			result = split;
		} else {
			const Vector now = value(time);
			const bool flat = approximate_zero(now[0]) || approximate_zero(now[1]);
			LinkableValueNode::Handle locked = ValueNode_Scale::create(ValueBase(Vector(1.0, flat ? 1.0 : now[1]/now[0])));
			locked->set_link("scalar", make_channel(type_real, keys, time, [&value](const Time& t) { return ValueBase(value(t)[0]); }));
			result = locked;
		}

		Action::Handle action = make(ci, "ValueDescConnect");
		action->set_param("dest", target);
		action->set_param("src", result);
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

} // END of anonymous namespace

bool
LayerKeys::set_position_type(etl::handle<CanvasInterface> ci, const LayerList& layers, const Time& time, PairType type)
{
	return type != PAIR_LOCKED && set_pair_type(ci, layers, time, type, "offset", "origin", _("Set Position Type"));
}

bool
LayerKeys::set_scale_type(etl::handle<CanvasInterface> ci, const LayerList& layers, const Time& time, PairType type)
{
	return set_pair_type(ci, layers, time, type, "scale", nullptr, _("Set Scale Type"));
}

namespace {

void collect_all_canvas_layers(const Canvas::Handle& canvas, std::vector<Layer::Handle>& out, std::set<Layer*>& seen)
{
	if (!canvas)
		return;
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		Layer::Handle layer = *it;
		if (!layer || !seen.insert(layer.get()).second)
			continue;
		out.push_back(layer);
		if (Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(layer))
			collect_all_canvas_layers(pc->get_sub_canvas(), out, seen);
	}
}

} // anonymous namespace

bool
LayerKeys::is_effectively_locked(const Layer::Handle& layer)
{
	for (Layer::Handle cur = layer; cur; cur = Layer::Handle(cur->get_parent_paste_canvas_layer())) {
		if (cur->is_hit_locked())
			return true;
	}
	return false;
}

int
LayerKeys::set_layers_locked(etl::handle<CanvasInterface> ci, const LayerList& layers, bool locked, const String& label)
{
	if (!ci || !ci->get_canvas() || !ci->get_instance() || layers.empty())
		return 0;

	const String title = label.empty()
		? (locked ? _("Lock Layers") : _("Unlock Layers"))
		: label;
	Action::PassiveGrouper group(ci->get_instance().get(), title);

	int changed = 0;
	std::set<Layer*> seen;
	for (const Layer::Handle& layer : layers) {
		if (!layer || !seen.insert(layer.get()).second)
			continue;
		if (layer->is_hit_locked() == locked)
			continue;
		Action::Handle action = Action::create(locked ? "LayerSetHitLockedOn" : "LayerSetHitLockedOff");
		if (!action)
			continue;
		action->set_param("canvas", Canvas::Handle(layer->get_canvas()));
		action->set_param("canvas_interface", ci);
		action->set_param("layer", layer);
		action->set_param("new_state", locked);
		if (perform(ci, action))
			++changed;
	}
	if (changed == 0)
		group.cancel();
	return changed;
}

int
LayerKeys::set_all_layers_locked(etl::handle<CanvasInterface> ci, bool locked, const LayerList& except)
{
	if (!ci || !ci->get_canvas())
		return 0;

	std::vector<Layer::Handle> all;
	std::set<Layer*> seen;
	collect_all_canvas_layers(ci->get_canvas(), all, seen);

	std::set<Layer*> skip;
	for (const Layer::Handle& l : except) {
		if (!l)
			continue;
		skip.insert(l.get());
		// Do not lock ancestor groups of kept layers, or those kept layers become effectively locked.
		for (Layer::Handle p(l->get_parent_paste_canvas_layer()); p; p = Layer::Handle(p->get_parent_paste_canvas_layer()))
			skip.insert(p.get());
	}

	LayerList targets;
	for (const Layer::Handle& l : all) {
		if (skip.count(l.get()) == 0)
			targets.push_back(l);
	}

	const String title = !except.empty()
		? _("Lock All Other Layers")
		: (locked ? _("Lock All Layers") : _("Unlock All Layers"));
	return set_layers_locked(ci, targets, locked, title);
}

int
LayerKeys::set_all_layers_enabled(etl::handle<CanvasInterface> ci, bool enabled)
{
	if (!ci || !ci->get_canvas() || !ci->get_instance())
		return 0;

	std::vector<Layer::Handle> all;
	std::set<Layer*> seen;
	collect_all_canvas_layers(ci->get_canvas(), all, seen);

	Action::PassiveGrouper group(ci->get_instance().get(), enabled ? _("Enable All Layers") : _("Disable All Layers"));
	int changed = 0;
	for (const Layer::Handle& layer : all) {
		if (!layer || layer->active() == enabled)
			continue;
		Action::Handle action = Action::create("LayerActivate");
		if (!action)
			continue;
		action->set_param("canvas", Canvas::Handle(layer->get_canvas()));
		action->set_param("canvas_interface", ci);
		action->set_param("layer", layer);
		action->set_param("new_status", enabled);
		if (perform(ci, action))
			++changed;
	}
	if (changed == 0)
		group.cancel();
	return changed;
}

LayerKeys::LayerList
LayerKeys::invert_layer_selection(etl::handle<CanvasInterface> ci)
{
	LayerList inverted;
	if (!ci || !ci->get_canvas() || !ci->get_selection_manager())
		return inverted;

	std::vector<Layer::Handle> all;
	std::set<Layer*> seen;
	collect_all_canvas_layers(ci->get_canvas(), all, seen);

	std::set<Layer*> cur;
	for (const Layer::Handle& l : ci->get_selection_manager()->get_selected_layers()) {
		if (l)
			cur.insert(l.get());
	}

	for (const Layer::Handle& l : all) {
		if (cur.count(l.get()) == 0)
			inverted.push_back(l);
	}
	return inverted;
}

bool
LayerKeys::nudge_xy(etl::handle<CanvasInterface> ci, const LayerList& layers, const Time& time, const Vector& delta)
{
	if (!ci || layers.empty() || delta.mag_squared() <= 1e-18)
		return false;
	Action::PassiveGrouper group(ci->get_instance().get(), _("Nudge"));
	bool done = false;
	for (const Layer::Handle& layer : layers) {
		if (!layer || is_effectively_locked(layer))
			continue;
		if (has_param(layer, "transformation")) {
			const ValueDesc value_desc(layer, "transformation");
			Transformation t = value_desc.get_value(time).get(Transformation());
			t.offset += delta;
			if (!set_value(ci, value_desc, t, time)) {
				group.cancel();
				return false;
			}
			done = true;
		} else if (has_param(layer, "origin")) {
			const ValueDesc value_desc(layer, "origin");
			if (value_desc.get_value_type() != type_vector)
				continue;
			Vector origin = value_desc.get_value(time).get(Vector());
			origin += delta;
			if (!set_value(ci, value_desc, origin, time)) {
				group.cancel();
				return false;
			}
			done = true;
		}
	}
	if (!done)
		group.cancel();
	return done;
}

bool
LayerKeys::nudge_z(etl::handle<CanvasInterface> ci, const LayerList& layers, const Time& time, Real delta_z, bool maintain_size)
{
	if (!ci || layers.empty() || std::fabs(delta_z) <= 1e-12)
		return false;
	Action::PassiveGrouper group(ci->get_instance().get(), maintain_size ? _("Maintain Size (Z)") : _("Nudge Z"));
	const Real scale_factor = maintain_size ? std::exp(delta_z * 0.1) : 1.0;
	bool done = false;
	for (const Layer::Handle& layer : layers) {
		if (!layer || is_effectively_locked(layer) || !has_param(layer, "z_depth"))
			continue;
		const ValueDesc z_desc(layer, "z_depth");
		Real z = z_desc.get_value(time).get(Real());
		z += delta_z;
		if (!set_value(ci, z_desc, z, time)) {
			group.cancel();
			return false;
		}
		if (maintain_size && has_param(layer, "transformation")) {
			const ValueDesc t_desc(layer, "transformation");
			Transformation t = t_desc.get_value(time).get(Transformation());
			t.scale[0] *= scale_factor;
			t.scale[1] *= scale_factor;
			if (!set_value(ci, t_desc, t, time)) {
				group.cancel();
				return false;
			}
		}
		done = true;
	}
	if (!done)
		group.cancel();
	return done;
}

bool
LayerKeys::skew(etl::handle<CanvasInterface> ci, const LayerList& layers, const Time& time, const Angle& delta_angle)
{
	if (!ci || layers.empty() || std::fabs(Angle::rad(delta_angle).get()) <= 1e-12)
		return false;
	Action::PassiveGrouper group(ci->get_instance().get(), _("Skew"));
	bool done = false;
	for (const Layer::Handle& layer : layers) {
		if (!layer || is_effectively_locked(layer) || !has_param(layer, "transformation"))
			continue;
		const ValueDesc value_desc(layer, "transformation");
		Transformation t = value_desc.get_value(time).get(Transformation());
		t.skew_angle += delta_angle;
		if (!set_value(ci, value_desc, t, time)) {
			group.cancel();
			return false;
		}
		done = true;
	}
	if (!done)
		group.cancel();
	return done;
}

bool
LayerKeys::rotate(etl::handle<CanvasInterface> ci, const LayerList& layers, const Time& time, const Angle& delta_angle)
{
	if (!ci || layers.empty() || std::fabs(Angle::rad(delta_angle).get()) <= 1e-12)
		return false;
	Action::PassiveGrouper group(ci->get_instance().get(), _("Rotate"));
	bool done = false;
	for (const Layer::Handle& layer : layers) {
		if (!layer || is_effectively_locked(layer) || !has_param(layer, "transformation"))
			continue;
		const ValueDesc value_desc(layer, "transformation");
		Transformation t = value_desc.get_value(time).get(Transformation());
		t.angle += delta_angle;
		if (!set_value(ci, value_desc, t, time)) {
			group.cancel();
			return false;
		}
		done = true;
	}
	if (!done)
		group.cancel();
	return done;
}

bool
LayerKeys::scale(etl::handle<CanvasInterface> ci, const LayerList& layers, const Time& time, const Vector& factor)
{
	if (!ci || layers.empty())
		return false;
	Action::PassiveGrouper group(ci->get_instance().get(), _("Scale"));
	bool done = false;
	for (const Layer::Handle& layer : layers) {
		if (!layer || is_effectively_locked(layer) || !has_param(layer, "transformation"))
			continue;
		const ValueDesc value_desc(layer, "transformation");
		Transformation t = value_desc.get_value(time).get(Transformation());
		t.scale[0] *= factor[0];
		t.scale[1] *= factor[1];
		if (!set_value(ci, value_desc, t, time)) {
			group.cancel();
			return false;
		}
		done = true;
	}
	if (!done)
		group.cancel();
	return done;
}

Layer::Handle
LayerKeys::resolve_peg_target(const Layer::Handle& layer)
{
	if (!layer)
		return Layer::Handle();
	const NodeViewModel::LayerList parents = NodeViewModel::find_related(
		NodeViewModel::LayerList{ layer }, NodeViewModel::RELATION_PARENT, true );
	if (!parents.empty() && parents.front())
		return parents.front();
	Layer::Handle enclosing(layer->get_parent_paste_canvas_layer());
	if (enclosing)
		return enclosing;
	return layer;
}
