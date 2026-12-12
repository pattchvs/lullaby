/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/retime.cpp
**	\brief Change the timing of whole layers with one curve (T8.2)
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

#include "retime.h"

#include <synfig/canvas.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/renddesc.h>
#include <synfig/valuenodes/valuenode_animated.h>

#include "action.h"
#include "action_system.h"
#include "canvasinterface.h"
#include "instance.h"
#include "localization.h"
#include "nodeviewmodel.h"
#include "value_desc.h"

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

Action::Handle
make(etl::handle<CanvasInterface> ci, const char* name, Canvas::Handle canvas)
{
	Action::Handle action = Action::create(name);
	action->set_param("canvas", canvas);
	action->set_param("canvas_interface", ci);
	return action;
}

bool
perform(etl::handle<CanvasInterface> ci, Action::Handle action)
{
	return action->is_ready() && ci->get_instance()->perform_action(action);
}

//! Are these the parameters of a Retime node?
bool
is_retime_node(const Layer::Handle& layer)
{
	if (!layer || layer->get_name() != "lullaby_node_params")
		return false;
	const String effect = layer->get_param("effect").get(String());
	return effect == "retime" || effect == "retime_transform";
}

//! Values of the group itself follow the scene time, so a group with its own animation needs another one around it.
bool
can_hold_curve(const Layer::Handle& layer)
{
	if (Retime::is_retimed(layer) || is_retime_node(layer))
		return true;
	if (!Layer_PasteCanvas::Handle::cast_dynamic(layer))
		return false;
	for (const auto& param : layer->dynamic_param_list())
		if (!param.second->get_times().empty())
			return false;
	return !layer->dynamic_param_list().count("time_offset") && !layer->dynamic_param_list().count("time_dilation");
}

} // END of anonymous namespace

bool
Retime::is_retimed(const Layer::Handle& layer)
{
	if (is_retime_node(layer)) {
		const Layer::DynamicParamList::const_iterator curve = layer->dynamic_param_list().find("source_time");
		return curve != layer->dynamic_param_list().end() && ValueNode_Animated::Handle::cast_dynamic(ValueNode::Handle(curve->second));
	}
	if (!Layer_PasteCanvas::Handle::cast_dynamic(layer))
		return false;
	const Layer::DynamicParamList& params = layer->dynamic_param_list();
	const Layer::DynamicParamList::const_iterator offset = params.find("time_offset");
	return offset != params.end() && ValueNode_Animated::Handle::cast_dynamic(ValueNode::Handle(offset->second))
		&& !params.count("time_dilation") && approximate_zero(layer->get_param("time_dilation").get(Real()));
}

String
Retime::get_curve_param(const Layer::Handle& layer)
{
	return is_retime_node(layer) ? "source_time" : "time_offset";
}

Layer::Handle
Retime::apply(etl::handle<CanvasInterface> ci, const LayerList& layers, int from, int to, int source_from, int source_to)
{
	if (!ci || layers.empty() || !layers.front() || to <= from)
		return nullptr;
	const Canvas::Handle canvas = layers.front()->get_canvas();
	const float fps = ci->get_canvas()->rend_desc().get_frame_rate();
	if (!canvas || fps <= 0)
		return nullptr;
	for (const Layer::Handle& layer : layers)
		if (!layer || layer->get_canvas() != canvas) {
			ci->get_ui_interface()->error(_("Select layers of the same group to retime them together."));
			return nullptr;
		}

	Action::PassiveGrouper group(ci->get_instance().get(), _("Retime"));

	Layer::Handle target = layers.front();
	if (layers.size() == 1 && !can_hold_curve(target)) {
		// In a graph the node does it, so its wires stay as they are
		NodeViewModel model(ci);
		if (const Layer::Handle node = model.insert_retime(target))
			target = node;
	}
	if (layers.size() > 1 || !can_hold_curve(target)) {
		// A new group would leave the nodes of a graph without their layers
		const Layer::LooseHandle parent = target->get_parent_paste_canvas_layer();
		if (parent && parent->get_name() == "lullaby_node_graph") {
			ci->get_ui_interface()->error(_("To retime several nodes, put a Retime node after them in the Node View, or retime the whole node graph."));
			return nullptr;
		}
		Action::Handle action = make(ci, "LayerEncapsulate", canvas);
		for (const Layer::Handle& layer : layers)
			action->set_param("layer", layer);
		action->set_param("description", strprintf(_("Retime %s"), target->get_non_empty_description().c_str()));
		if (!perform(ci, action)) {
			group.cancel();
			return nullptr;
		}
		// The new group
		target = target->get_parent_paste_canvas_layer();
		if (!target) {
			group.cancel();
			return nullptr;
		}
	}

	ValueNode_Animated::Handle curve = ValueNode_Animated::create(type_time);
	const std::pair<int, int> keys[] = { { from, source_from }, { to, source_to } };
	for (const auto& key : keys) {
		ValueNode_Animated::WaypointList::iterator waypoint = curve->new_waypoint(Time(key.first) / fps, ValueBase(Time(key.second) / fps));
		waypoint->set_before(INTERPOLATION_LINEAR);
		waypoint->set_after(INTERPOLATION_LINEAR);
	}
	curve->changed();

	Action::Handle connect = make(ci, "ValueDescConnect", canvas);
	connect->set_param("dest", ValueDesc(target, get_curve_param(target)));
	connect->set_param("src", ValueNode::Handle(curve));
	if (is_retime_node(target)) {
		if (perform(ci, connect))
			return target;
		group.cancel();
		return nullptr;
	}
	Action::Handle stop = make(ci, "LayerParamSet", canvas);
	stop->set_param("layer", target);
	stop->set_param("param", String("time_dilation"));
	stop->set_param("new_value", ValueBase(Real(0)));
	if (!perform(ci, connect) || !perform(ci, stop)) {
		group.cancel();
		return nullptr;
	}
	return target;
}
