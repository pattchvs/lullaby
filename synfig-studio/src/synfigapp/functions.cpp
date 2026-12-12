/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/functions.cpp
**	\brief Functions: exported curves that several values can share (T8.2)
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

#include "functions.h"

#include <synfig/general.h>
#include <synfig/valuenodes/valuenode_animated.h>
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

bool
is_number(Type& type)
{
	return type == type_real || type == type_angle || type == type_time || type == type_integer;
}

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

//! Put \a function in the place of the value and export it with the first free name
bool
connect_and_export(etl::handle<CanvasInterface> ci, const ValueDesc& value_desc, ValueNode::Handle function, const String& base)
{
	String name;
	for (int i = 1; name.empty() || ci->get_canvas()->value_node_list().count(name); ++i)
		name = strprintf("%s_%d", base.c_str(), i);

	Action::Handle action = make(ci, "ValueDescConnect");
	action->set_param("dest", value_desc);
	action->set_param("src", function);
	if (!perform(ci, action))
		return false;
	action = make(ci, "ValueDescExport");
	action->set_param("value_desc", value_desc);
	action->set_param("name", name);
	return perform(ci, action);
}

} // END of anonymous namespace

Functions::Kind
Functions::kind(ValueNode::ConstHandle node)
{
	if (!node || ValueNode_Const::ConstHandle::cast_dynamic(node))
		return OTHER;
	if (ValueNode_LullabyExpression::ConstHandle::cast_dynamic(node))
		return EXPRESSION;
	const ValueNode_Animated::ConstHandle animated = ValueNode_Animated::ConstHandle::cast_dynamic(node);
	if (!animated)
		return CONVERTED;
	if (animated->get_type() == type_vector)
		return PATH;
	if (!is_number(animated->get_type()))
		return OTHER;
	if (animated->get_interpolation() == INTERPOLATION_HALT)
		return EASE;
	for (const Waypoint& w : animated->waypoint_list())
		if (w.get_before() != INTERPOLATION_HALT || w.get_after() != INTERPOLATION_HALT)
			return BEZIER;
	return animated->waypoint_list().empty() ? BEZIER : EASE;
}

bool
Functions::is_connected(ValueNode::ConstHandle node)
{
	bool connected = false;
	if (node)
		node->foreach_parent([&connected](const Node* parent) -> bool {
			connected = dynamic_cast<const Layer*>(parent) || dynamic_cast<const ValueNode*>(parent);
			return connected;
		});
	return connected;
}

std::vector<ValueNode::Handle>
Functions::candidates(Canvas::Handle canvas, const ValueDesc& value_desc)
{
	std::vector<ValueNode::Handle> found;
	if (!canvas || !value_desc.is_valid())
		return found;
	const ValueNode::Handle current = value_desc.is_value_node() ? value_desc.get_value_node() : ValueNode::Handle();
	for (const ValueNode::Handle& node : canvas->value_node_list()) {
		if (!node || node == current || node->get_type() != value_desc.get_value_type())
			continue;
		// A value cannot follow something that depends on it
		if (value_desc.parent_is_value_node()) {
			const ValueNode::Handle parent = value_desc.get_parent_value_node();
			if (parent == node || node->is_ancestor_of(parent))
				continue;
		}
		found.push_back(node);
	}
	return found;
}

bool
Functions::can_create(const ValueDesc& value_desc, Kind kind)
{
	if (!value_desc.is_valid() || value_desc.parent_is_canvas() || value_desc.get_static())
		return false;
	if (value_desc.is_value_node()) {
		const ValueNode::Handle node = value_desc.get_value_node();
		if (node->is_exported())
			return false;
		if (!ValueNode_Animated::Handle::cast_dynamic(node) && !ValueNode_Const::Handle::cast_dynamic(node))
			return false;
	}
	Type& type = value_desc.get_value_type();
	switch (kind) {
	case PATH:   return type == type_vector;
	case BEZIER:
	case EASE:   return is_number(type);
	default:     return false;
	}
}

ValueNode::Handle
Functions::create(etl::handle<CanvasInterface> ci, const ValueDesc& value_desc, const Time& time, Kind kind)
{
	if (!ci || !can_create(value_desc, kind))
		return nullptr;

	const Interpolation interpolation = kind == EASE ? INTERPOLATION_HALT : INTERPOLATION_TCB;
	const ValueNode_Animated::Handle old = value_desc.is_value_node()
		? ValueNode_Animated::Handle::cast_dynamic(value_desc.get_value_node()) : ValueNode_Animated::Handle();
	ValueNode_Animated::Handle function = ValueNode_Animated::create(value_desc.get_value_type());
	if (old) {
		for (const Waypoint& w : old->waypoint_list()) {
			Waypoint copy(w);
			copy.make_unique();
			function->add(copy);
		}
	} else {
		function->new_waypoint(time, value_desc.get_value(time));
	}
	for (Waypoint& w : function->editable_waypoint_list()) {
		// Holds stay: they are the timing of the drawing
		if (w.get_before() != INTERPOLATION_CONSTANT || !old)
			w.set_before(interpolation);
		if (w.get_after() != INTERPOLATION_CONSTANT || !old)
			w.set_after(interpolation);
	}
	// The next keys follow the kind of the function
	function->set_interpolation(interpolation);
	function->changed();

	Action::PassiveGrouper group(ci->get_instance().get(), _("Create Function"));
	if (connect_and_export(ci, value_desc, function, kind == PATH ? "path" : kind == EASE ? "ease" : "bezier"))
		return function;
	group.cancel();
	return nullptr;
}

ValueNode_LullabyExpression::Handle
Functions::get_expression(const ValueDesc& value_desc)
{
	if (!value_desc.is_valid())
		return nullptr;
	if (value_desc.is_value_node())
		if (const ValueNode_LullabyExpression::Handle node = ValueNode_LullabyExpression::Handle::cast_dynamic(value_desc.get_value_node()))
			return node;
	// The row with the text of the formula
	if (value_desc.parent_is_value_node() && value_desc.get_value_type() == type_string)
		return ValueNode_LullabyExpression::Handle::cast_dynamic(value_desc.get_parent_value_node());
	return nullptr;
}

bool
Functions::can_have_expression(const ValueDesc& value_desc)
{
	if (get_expression(value_desc))
		return true;
	if (!value_desc.is_valid() || value_desc.parent_is_canvas() || value_desc.get_static())
		return false;
	if (value_desc.is_value_node() && value_desc.get_value_node()->is_exported())
		return false;
	return ValueNode_LullabyExpression::check_type(value_desc.get_value_type());
}

ValueNode::Handle
Functions::set_expression(etl::handle<CanvasInterface> ci, const ValueDesc& value_desc, const String& text)
{
	if (!ci || !can_have_expression(value_desc))
		return nullptr;

	if (const ValueNode_LullabyExpression::Handle node = get_expression(value_desc)) {
		const ValueNode_Const::Handle old = ValueNode_Const::Handle::cast_dynamic(ValueNode::Handle(node->get_link("expression")));
		Action::Handle action;
		if (old) {
			if (old->get_value().get(String()) == text)
				return node;
			action = make(ci, "ValueNodeConstSet");
			action->set_param("value_node", ValueNode::Handle(old));
			action->set_param("new_value", ValueBase(text));
		} else {
			action = make(ci, "ValueDescConnect");
			action->set_param("dest", ValueDesc(LinkableValueNode::Handle(node), node->get_link_index_from_name("expression")));
			action->set_param("src", ValueNode::Handle(ValueNode_Const::create(text)));
		}
		return perform(ci, action) ? ValueNode::Handle(node) : ValueNode::Handle();
	}

	const ValueNode_LullabyExpression::Handle node = ValueNode_LullabyExpression::create(value_desc.get_value(ci->get_time()));
	node->set_link("expression", ValueNode_Const::create(text));
	if (value_desc.is_value_node())
		node->set_link("base", value_desc.get_value_node());

	Action::PassiveGrouper group(ci->get_instance().get(), _("Create Expression"));
	if (connect_and_export(ci, value_desc, node, "expression"))
		return node;
	group.cancel();
	return nullptr;
}

bool
Functions::connect(etl::handle<CanvasInterface> ci, const ValueDesc& value_desc, ValueNode::Handle function)
{
	if (!ci || !function || !value_desc.is_valid())
		return false;
	Action::Handle action = make(ci, "ValueDescConnect");
	action->set_param("dest", value_desc);
	action->set_param("src", function);
	return perform(ci, action);
}
