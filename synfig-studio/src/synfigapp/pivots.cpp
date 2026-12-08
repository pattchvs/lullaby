/* === L U L L A B Y ======================================================= */
/*!	\file pivots.cpp
**	\brief Pivots of layers, Pegs and drawings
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

#include "pivots.h"

#include <cmath>
#include <functional>
#include <limits>
#include <locale>
#include <set>
#include <sstream>

#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/layers/layer_switch.h>
#include <synfig/transformation.h>
#include <synfig/valuenode_registry.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_composite.h>
#include <synfig/valuenodes/valuenode_const.h>

#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/localization.h>
#include <synfigapp/nodeviewmodel.h>

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

const char* const kPivotNode = "lullaby_drawing_pivot";

typedef std::function<ValueBase(const Time&)> Function;

ValueNode::Handle dynamic_param(const Layer::Handle& layer, const char* param)
{
	const Layer::DynamicParamList& list = layer->dynamic_param_list();
	const Layer::DynamicParamList::const_iterator it = list.find(param);
	return it == list.end() ? ValueNode::Handle() : ValueNode::Handle(it->second);
}

LinkableValueNode::Handle as_pivot_node(const ValueNode::Handle& node)
{
	return node && node->get_name() == kPivotNode ? LinkableValueNode::Handle::cast_dynamic(node) : LinkableValueNode::Handle();
}

ValueBase value_at(const Layer::Handle& layer, const char* param, const Time& time)
{
	const ValueNode::Handle node = dynamic_param(layer, param);
	return node ? (*node)(time) : layer->get_param(param);
}

bool connect(CanvasInterface& ci, const Layer::Handle& layer, const char* param, const ValueNode::Handle& node)
{
	Action::Handle action(Action::create("LayerParamConnect"));
	action->set_param("canvas", layer->get_canvas());
	action->set_param("canvas_interface", etl::loose_handle<CanvasInterface>(&ci));
	action->set_param("layer", layer);
	action->set_param("param", String(param));
	action->set_param("value_node", node);
	if (!action->is_ready() || !ci.get_instance()->perform_action(action))
		return false;
	// Layers get the values again only when the time changes.
	layer->set_param(param, (*node)(ci.get_time()));
	return true;
}

bool set_static(CanvasInterface& ci, const Layer::Handle& layer, const char* param, const ValueBase& value)
{
	Action::Handle action(Action::create("LayerParamSet"));
	action->set_param("canvas", layer->get_canvas());
	action->set_param("canvas_interface", etl::loose_handle<CanvasInterface>(&ci));
	action->set_param("layer", layer);
	action->set_param("param", String(param));
	action->set_param("new_value", value);
	return action->is_ready() && ci.get_instance()->perform_action(action);
}

void refresh(CanvasInterface& ci, const Layer::Handle& layer)
{
	ci.get_canvas()->set_time(ci.get_time());
	layer->changed();
	ci.signal_layer_param_changed()(layer, "transformation");
	ci.signal_dirty_preview()();
}

//! Waypoints at any depth, by time.
void collect_waypoints(const ValueNode::Handle& node, std::map<Time, Waypoint>& waypoints)
{
	if (!node)
		return;
	if (ValueNode_Animated::Handle animated = ValueNode_Animated::Handle::cast_dynamic(node))
		for (const Waypoint& waypoint : animated->waypoint_list())
			waypoints.insert(std::make_pair(waypoint.get_time(), waypoint));
	else if (LinkableValueNode::Handle linkable = LinkableValueNode::Handle::cast_dynamic(node))
		for (int i = 0; i < linkable->link_count(); ++i)
			collect_waypoints(linkable->get_link(i), waypoints);
}

//! Keys at these times. A key that the old node had keeps its curves.
ValueNode::Handle make_keys(const ValueNode::Handle& old, const std::map<Time, Waypoint>& keys, const Function& function)
{
	if (keys.empty())
		return ValueNode_Const::create(function(Time(0)));
	std::map<Time, Waypoint> own;
	if (ValueNode_Animated::Handle::cast_dynamic(old))
		collect_waypoints(old, own);
	const ValueBase first = function(keys.begin()->first);
	ValueNode_Animated::Handle animated = ValueNode_Animated::create(first.get_type());
	for (const auto& key : keys) {
		const std::map<Time, Waypoint>::const_iterator it = own.find(key.first);
		Waypoint waypoint(it != own.end() ? it->second : key.second);
		waypoint.make_unique();
		waypoint.set_time(key.first);
		waypoint.set_value(function(key.first));
		animated->add(waypoint);
	}
	return animated;
}

/*!	The same kind of node with other values.
**	`function` gives the new value, `pivot` is what a drawing pivot adds to it.
*/
ValueNode::Handle rebuild_vector(const ValueNode::Handle& old, const std::map<Time, Waypoint>& keys, const Function& function)
{
	if (LinkableValueNode::Handle pivot = as_pivot_node(old)) {
		LinkableValueNode::Handle node = ValueNodeRegistry::create(kPivotNode, ValueBase(Vector(0.0, 0.0)));
		node->set_link("base", rebuild_vector(pivot->get_link("base"), keys, [pivot, function](const Time& t) {
			return pivot->get_inverse(t, function(t)); }));
		node->set_link("drawing", pivot->get_link("drawing"));
		node->set_link("pivots", pivot->get_link("pivots"));
		return node;
	}
	ValueNode_Composite::Handle composite = ValueNode_Composite::Handle::cast_dynamic(old);
	if (composite && composite->get_type() == type_vector) {
		// X and Y have their own curves.
		ValueNode_Composite::Handle node = ValueNode_Composite::create(Vector(0.0, 0.0));
		for (int i = 0; i < 2; ++i)
			node->set_link(i, make_keys(composite->get_link(i), keys, [function, i](const Time& t) {
				return ValueBase(function(t).get(Vector())[i]); }));
		return node;
	}
	return make_keys(old, keys, function);
}

//! Offset, angle, skew and scale in separate nodes. Null when the node cannot be divided.
ValueNode_Composite::Handle split_transformation(const ValueNode::Handle& node, const ValueBase& value)
{
	const ValueNode_Composite::Handle old = ValueNode_Composite::Handle::cast_dynamic(node);
	if (node && !old && !ValueNode_Const::Handle::cast_dynamic(node) && !ValueNode_Animated::Handle::cast_dynamic(node))
		return ValueNode_Composite::Handle();
	ValueNode_Composite::Handle composite = ValueNode_Composite::create(node ? (*node)(Time(0)) : value);
	if (old)
		for (int i = 0; i < old->link_count(); ++i)
			composite->set_link(i, old->get_link(i));
	else if (ValueNode_Animated::Handle::cast_dynamic(node)) {
		std::map<Time, Waypoint> keys;
		collect_waypoints(node, keys);
		auto part = [&](const char* name, const std::function<ValueBase(const Transformation&)>& get) {
			composite->set_link(name, make_keys(ValueNode::Handle(), keys, [&](const Time& t) {
				return get((*node)(t).get(Transformation())); }));
		};
		part("offset", [](const Transformation& t) { return ValueBase(t.offset); });
		part("angle", [](const Transformation& t) { return ValueBase(t.angle); });
		part("skew_angle", [](const Transformation& t) { return ValueBase(t.skew_angle); });
		part("scale", [](const Transformation& t) { return ValueBase(t.scale); });
	}
	return composite;
}

//! The "pivots" node used by a layer for the drawings of a Switch. Null if it does not use them.
ValueNode::Handle find_pivots(const Layer::Handle& layer, const Layer::Handle& drawing_layer)
{
	const LinkableValueNode::Handle node = layer ? as_pivot_node(dynamic_param(layer, "origin")) : LinkableValueNode::Handle();
	return node && ValueNode::Handle(node->get_link("drawing")) == dynamic_param(drawing_layer, "layer_name")
		? ValueNode::Handle(node->get_link("pivots")) : ValueNode::Handle();
}

//! Make the origin and the offset of a layer follow the pivots, or go back to ordinary values when they are null.
bool follow_pivots(CanvasInterface& ci, const Layer::Handle& layer, const ValueNode::Handle& drawing, const ValueNode::Handle& pivots)
{
	auto wrap = [&](ValueNode::Handle node) {
		if (LinkableValueNode::Handle old = as_pivot_node(node))
			node = old->get_link("base");
		if (!pivots)
			return node;
		LinkableValueNode::Handle wrapped = ValueNodeRegistry::create(kPivotNode, ValueBase(Vector(0.0, 0.0)));
		wrapped->set_link("base", node);
		wrapped->set_link("drawing", drawing);
		wrapped->set_link("pivots", pivots);
		return ValueNode::Handle(wrapped);
	};
	ValueNode::Handle origin = dynamic_param(layer, "origin");
	if (!origin)
		origin = ValueNode_Const::create(layer->get_param("origin"));
	ValueNode_Composite::Handle transformation = split_transformation(dynamic_param(layer, "transformation"), layer->get_param("transformation"));
	if (!transformation)
		return false;
	transformation->set_link("offset", wrap(transformation->get_link("offset")));
	return connect(ci, layer, "origin", wrap(origin)) && connect(ci, layer, "transformation", transformation);
}

//! The node of Active Layer Name. A static name gets one, because the pivots must share it.
ValueNode::Handle drawing_name_node(CanvasInterface& ci, const Layer::Handle& drawing_layer)
{
	const ValueNode::Handle node = dynamic_param(drawing_layer, "layer_name");
	if (node && !ValueNode_Const::Handle::cast_dynamic(node))
		return node;
	Waypoint waypoint(value_at(drawing_layer, "layer_name", Time(0)), ci.get_canvas()->rend_desc().get_time_start());
	waypoint.set_before(INTERPOLATION_CONSTANT);
	waypoint.set_after(INTERPOLATION_CONSTANT);
	ValueNode_Animated::Handle animated = ValueNode_Animated::create(type_string);
	animated->add(waypoint);
	return connect(ci, drawing_layer, "layer_name", animated) ? ValueNode::Handle(animated) : ValueNode::Handle();
}

String write_pivots(const Pivots::Map& pivots)
{
	std::ostringstream text;
	text.imbue(std::locale::classic());
	text.precision(12);
	for (const auto& item : pivots)
		text << (text.tellp() > 0 ? "\n" : "") << item.second[0] << ' ' << item.second[1] << ' ' << item.first;
	return text.str();
}

Pivots::Map read_pivots(const String& text)
{
	Pivots::Map pivots;
	std::istringstream lines(text);
	for (String line; std::getline(lines, line);) {
		const size_t space = line.find(' ');
		const size_t name = space == String::npos ? space : line.find(' ', space + 1);
		if (name == String::npos)
			continue;
		std::istringstream numbers(line.substr(0, name));
		numbers.imbue(std::locale::classic());
		Point p;
		if (numbers >> p[0] >> p[1])
			pivots[line.substr(name + 1)] = p;
	}
	return pivots;
}

} // anonymous namespace

bool
Pivots::has_pivot(const Layer::Handle& layer)
{
	Layer_PasteCanvas::Handle group = Layer_PasteCanvas::Handle::cast_dynamic(layer);
	return group && (group->get_name() == "group" || etl::handle<Layer_Switch>::cast_dynamic(layer));
}

Point
Pivots::get_on_stage(const Layer::Handle& layer)
{
	// The origin goes to the offset, whatever the angle and the scale are.
	return NodeViewModel::get_parent_matrix(layer).get_transformed(
		Layer_PasteCanvas::Handle::cast_dynamic(layer)->get_transformation().offset );
}

Point
Pivots::from_stage(const Layer::Handle& layer, const Point& point)
{
	const Matrix matrix = NodeViewModel::get_parent_matrix(layer)
		*Layer_PasteCanvas::Handle::cast_dynamic(layer)->get_summary_transformation().get_matrix();
	return matrix.is_invertible() ? Matrix(matrix).get_inverted().get_transformed(point) : point;
}

bool
Pivots::set_layer_pivot(CanvasInterface& ci, const Layer::Handle& layer, const Point& pivot, bool keep_poses)
{
	if (!has_pivot(layer))
		return false;
	const Time now = ci.get_time();
	const Vector delta = pivot - value_at(layer, "origin", now).get(Vector());
	if (delta.mag() < 1e-9)
		return true;

	const ValueNode::Handle old_origin = dynamic_param(layer, "origin");
	std::map<Time, Waypoint> origin_keys;
	const LinkableValueNode::Handle drawing_pivot = as_pivot_node(old_origin);
	collect_waypoints(drawing_pivot ? ValueNode::Handle(drawing_pivot->get_link("base")) : old_origin, origin_keys);
	const ValueNode::Handle old = dynamic_param(layer, "transformation");
	const ValueBase old_value = layer->get_param("transformation");

	auto changed = [=](const Time& t) {
		Transformation transformation = (old ? (*old)(t) : old_value).get(Transformation());
		transformation.offset += keep_poses ? transformation.get_matrix().get_transformed(delta, false) : delta;
		return transformation;
	};

	Action::PassiveGrouper group(ci.get_instance().get(), _("Move Pivot"));
	bool ok;
	if (old_origin)
		ok = connect(ci, layer, "origin", rebuild_vector(old_origin, origin_keys, [=](const Time& t) {
			return ValueBase((*old_origin)(t).get(Vector()) + delta); }));
	else
		ok = set_static(ci, layer, "origin", ValueBase(pivot));
	if (!old) {
		ok = ok && set_static(ci, layer, "transformation", ValueBase(changed(now)));
	} else {
		ValueNode_Composite::Handle transformation = split_transformation(old, old_value);
		if (ok && transformation) {
			// The swaps of drawings are keys of the pivot, not of the pose.
			const ValueNode::Handle offset = transformation->get_link("offset");
			const LinkableValueNode::Handle offset_pivot = as_pivot_node(offset);
			std::map<Time, Waypoint> keys;
			collect_waypoints(offset_pivot ? ValueNode::Handle(offset_pivot->get_link("base")) : offset, keys);
			if (keep_poses)
				for (const char* part : { "angle", "skew_angle", "scale" })
					collect_waypoints(transformation->get_link(part), keys);
			transformation->set_link("offset", rebuild_vector(offset, keys, [=](const Time& t) { return ValueBase(changed(t).offset); }));
			ok = connect(ci, layer, "transformation", transformation);
		} else {
			ok = false;
		}
	}
	if (!ok)
		group.cancel();
	refresh(ci, layer);
	return ok;
}

Layer::Handle
Pivots::get_peg(const Layer::Handle& drawing_layer)
{
	const Layer::Handle parent(drawing_layer ? drawing_layer->get_parent_paste_canvas_layer() : Layer::LooseHandle());
	return parent && parent->get_name() == "group" ? parent : Layer::Handle();
}

Pivots::Map
Pivots::get_drawing_pivots(const Layer::Handle& drawing_layer)
{
	for (const Layer::Handle& layer : { drawing_layer, get_peg(drawing_layer) })
		if (const ValueNode::Handle pivots = find_pivots(layer, drawing_layer))
			return read_pivots((*pivots)(Time(0)).get(String()));
	return Map();
}

Pivots::Use
Pivots::get_use(const Layer::Handle& drawing_layer)
{
	return find_pivots(get_peg(drawing_layer), drawing_layer) ? ON_PEG : ON_DRAWING;
}

bool
Pivots::set_drawing_pivots(CanvasInterface& ci, const Layer::Handle& drawing_layer, const Map& pivots, Use use)
{
	if (!etl::handle<Layer_Switch>::cast_dynamic(drawing_layer))
		return false;
	const Layer::Handle peg = get_peg(drawing_layer);
	const Layer::Handle target = use == ON_PEG ? peg : drawing_layer;
	if (!target)
		return false;
	const Layer::Handle other = use == ON_PEG ? drawing_layer : peg;

	Action::PassiveGrouper group(ci.get_instance().get(), _("Set Drawing Pivot"));
	bool ok = true;
	if (find_pivots(other, drawing_layer))
		ok = follow_pivots(ci, other, ValueNode::Handle(), ValueNode::Handle());
	if (ok && pivots.empty()) {
		if (find_pivots(target, drawing_layer))
			ok = follow_pivots(ci, target, ValueNode::Handle(), ValueNode::Handle());
	} else if (ok) {
		ValueBase text(write_pivots(pivots));
		text.set_static(true);
		const ValueNode::Handle name = drawing_name_node(ci, drawing_layer);
		ok = name && follow_pivots(ci, target, name, ValueNode_Const::create(text));
	}
	if (!ok)
		group.cancel();
	refresh(ci, target);
	return ok;
}
