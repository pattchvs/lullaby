/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/breakdown.cpp
**	\brief Live Breakdown Assistant engine: pose blending, overshoot, selection modes (T8.3).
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

#include "breakdown.h"

#include <algorithm>
#include <cmath>
#include <set>

#include <synfig/angle.h>
#include <synfig/blinepoint.h>
#include <synfig/bone.h>
#include <synfig/canvas.h>
#include <synfig/color.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/transformation.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/vector.h>

#include "action.h"
#include "action_system.h"
#include "instance.h"
#include "layerkeys.h"
#include "localization.h"
#include "selectionmanager.h"
#include "value_desc.h"

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

static double clamp01(double v)
{
	return std::max(0.0, std::min(1.0, v));
}

static Angle blend_angle(const Angle& a, const Angle& b, double t)
{
	// Shortest-arc angular blend with smooth overshoot extrapolation.
	double da = Angle::deg(a).get();
	double db = Angle::deg(b).get();
	double diff = std::fmod(db - da + 180.0, 360.0);
	if (diff < 0.0)
		diff += 360.0;
	diff -= 180.0;
	return Angle::deg(da + diff * t);
}

static void expand_node_graph_layers(
	const Layer::Handle& layer,
	std::vector<Layer::Handle>& out,
	std::set<Layer*>& seen )
{
	if (!layer)
		return;
	if (seen.insert(layer.get()).second)
		out.push_back(layer);

	// If a Node Graph container itself is selected in Timeline mode, include its inner layers.
	if (layer->get_name() == "lullaby_node_graph") {
		if (Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(layer)) {
			if (Canvas::Handle sub = pc->get_sub_canvas()) {
				for (Canvas::const_iterator it = sub->begin(); it != sub->end(); ++it) {
					if (*it && seen.insert(it->get()).second)
						out.push_back(*it);
				}
			}
		}
	}
}

static bool has_waypoint_at(const ValueNode_Animated::Handle& node, const Time& time, Waypoint* out = nullptr)
{
	for (const Waypoint& w : node->waypoint_list()) {
		if (w.get_time().is_equal(time)) {
			if (out)
				*out = w;
			return true;
		}
	}
	return false;
}

} // anonymous namespace

bool
Breakdown::blend_value(const ValueBase& prev, const ValueBase& next, double percent, ValueBase& out)
{
	if (prev.get_type() != next.get_type())
		return false;

	const double t = percent / 100.0;
	const Type& type = prev.get_type();

	if (type == type_real) {
		const Real a = prev.get(Real());
		const Real b = next.get(Real());
		out = ValueBase(Real(a + (b - a) * t));
		return true;
	}
	if (type == type_integer) {
		const int a = prev.get(int());
		const int b = next.get(int());
		out = ValueBase(int(std::lround(double(a) + double(b - a) * t)));
		return true;
	}
	if (type == type_angle) {
		out = ValueBase(blend_angle(prev.get(Angle()), next.get(Angle()), t));
		return true;
	}
	if (type == type_vector) {
		const Vector a = prev.get(Vector());
		const Vector b = next.get(Vector());
		out = ValueBase(Vector(a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t));
		return true;
	}
	if (type == type_color) {
		const Color a = prev.get(Color());
		const Color b = next.get(Color());
		out = ValueBase(Color(
			ColorReal(clamp01(a.get_r() + (b.get_r() - a.get_r()) * t)),
			ColorReal(clamp01(a.get_g() + (b.get_g() - a.get_g()) * t)),
			ColorReal(clamp01(a.get_b() + (b.get_b() - a.get_b()) * t)),
			ColorReal(clamp01(a.get_a() + (b.get_a() - a.get_a()) * t)) ));
		return true;
	}
	if (type == type_transformation) {
		const Transformation a = prev.get(Transformation());
		const Transformation b = next.get(Transformation());
		Transformation r;
		r.offset = Vector(
			a.offset[0] + (b.offset[0] - a.offset[0]) * t,
			a.offset[1] + (b.offset[1] - a.offset[1]) * t );
		r.angle = blend_angle(a.angle, b.angle, t);
		r.skew_angle = blend_angle(a.skew_angle, b.skew_angle, t);
		r.scale = Vector(
			a.scale[0] + (b.scale[0] - a.scale[0]) * t,
			a.scale[1] + (b.scale[1] - a.scale[1]) * t );
		out = ValueBase(r);
		return true;
	}
	if (type == type_time) {
		const Time a = prev.get(Time());
		const Time b = next.get(Time());
		out = ValueBase(Time(double(a) + (double(b) - double(a)) * t));
		return true;
	}
	if (type == type_bline_point) {
		const BLinePoint a = prev.get(BLinePoint());
		const BLinePoint b = next.get(BLinePoint());
		BLinePoint r = a;
		r.set_vertex(Vector(
			a.get_vertex()[0] + (b.get_vertex()[0] - a.get_vertex()[0]) * t,
			a.get_vertex()[1] + (b.get_vertex()[1] - a.get_vertex()[1]) * t ));
		r.set_width(Real(std::max(0.0, double(a.get_width()) + double(b.get_width() - a.get_width()) * t)));
		r.set_origin(Real(a.get_origin() + (b.get_origin() - a.get_origin()) * t));
		r.set_tangent1(Vector(
			a.get_tangent1()[0] + (b.get_tangent1()[0] - a.get_tangent1()[0]) * t,
			a.get_tangent1()[1] + (b.get_tangent1()[1] - a.get_tangent1()[1]) * t ));
		r.set_tangent2(Vector(
			a.get_tangent2()[0] + (b.get_tangent2()[0] - a.get_tangent2()[0]) * t,
			a.get_tangent2()[1] + (b.get_tangent2()[1] - a.get_tangent2()[1]) * t ));
		out = ValueBase(r);
		return true;
	}
	if (type == type_bone_object) {
		const Bone a = prev.get(Bone());
		const Bone b = next.get(Bone());
		Bone r = a;
		r.set_origin(Point(
			a.get_origin()[0] + (b.get_origin()[0] - a.get_origin()[0]) * t,
			a.get_origin()[1] + (b.get_origin()[1] - a.get_origin()[1]) * t ));
		r.set_angle(blend_angle(a.get_angle(), b.get_angle(), t));
		r.set_scalelx(Real(a.get_scalelx() + (b.get_scalelx() - a.get_scalelx()) * t));
		r.set_scalex(Real(a.get_scalex() + (b.get_scalex() - a.get_scalex()) * t));
		r.set_width(Real(a.get_width() + (b.get_width() - a.get_width()) * t));
		r.set_tipwidth(Real(a.get_tipwidth() + (b.get_tipwidth() - a.get_tipwidth()) * t));
		out = ValueBase(r);
		return true;
	}
	return false;
}

bool
Breakdown::bracketing_waypoints(
	const ValueNode_Animated::Handle& node,
	const Time& time,
	Waypoint* out_prev,
	Waypoint* out_next )
{
	if (!node)
		return false;

	bool has_prev = false;
	bool has_next = false;
	Waypoint best_prev(ValueBase(), Time(0));
	Waypoint best_next(ValueBase(), Time(0));

	for (const Waypoint& w : node->waypoint_list()) {
		const Time wt = w.get_time();
		if (wt.is_equal(time))
			continue;
		if (wt < time) {
			if (!has_prev || wt > best_prev.get_time()) {
				best_prev = w;
				has_prev = true;
			}
		} else {
			if (!has_next || wt < best_next.get_time()) {
				best_next = w;
				has_next = true;
			}
		}
	}

	if (!has_prev || !has_next)
		return false;
	if (out_prev)
		*out_prev = best_prev;
	if (out_next)
		*out_next = best_next;
	return true;
}

std::vector<Layer::Handle>
Breakdown::resolve_layers(
	etl::handle<CanvasInterface> ci,
	BreakdownSelectionMode mode,
	const std::vector<Layer::Handle>& node_layers )
{
	std::vector<Layer::Handle> out;
	std::set<Layer*> seen;

	auto add_node_layers = [&]() {
		for (const Layer::Handle& layer : node_layers)
			if (layer && seen.insert(layer.get()).second)
				out.push_back(layer);
	};

	auto add_timeline_layers = [&]() {
		if (!ci || !ci->get_selection_manager())
			return;
		const SelectionManager::LayerList selected = ci->get_selection_manager()->get_selected_layers();
		for (const Layer::Handle& layer : selected)
			expand_node_graph_layers(layer, out, seen);
	};

	if (mode == BREAKDOWN_NODE) {
		add_node_layers();
	} else if (mode == BREAKDOWN_TIMELINE) {
		add_timeline_layers();
	} else {
		// BREAKDOWN_AUTO: use Node View selection when available, otherwise Timeline/Layer selection.
		if (!node_layers.empty())
			add_node_layers();
		else
			add_timeline_layers();
	}

	return out;
}

int
Breakdown::count_ready_params(const std::vector<Layer::Handle>& layers, const Time& time)
{
	std::set<ValueNode*> seen_nodes;
	int ready = 0;
	for (const Layer::Handle& layer : layers) {
		if (!layer)
			continue;
		for (const ValueDesc& vd : LayerKeys::animated_values(layer)) {
			ValueNode_Animated::Handle anim = ValueNode_Animated::Handle::cast_dynamic(vd.get_value_node());
			if (!anim || !seen_nodes.insert(anim.get()).second)
				continue;
			Waypoint prev(ValueBase(), Time(0)), next(ValueBase(), Time(0));
			if (!bracketing_waypoints(anim, time, &prev, &next))
				continue;
			ValueBase probe;
			if (blend_value(prev.get_value(prev.get_time()), next.get_value(next.get_time()), 50.0, probe))
				++ready;
		}
	}
	return ready;
}

BreakdownResult
Breakdown::apply(
	etl::handle<CanvasInterface> ci,
	const std::vector<Layer::Handle>& layers,
	const Time& time,
	double percent,
	const String& action_label )
{
	BreakdownResult result;
	if (!ci || !ci->get_canvas() || !ci->get_instance()) {
		result.message = _("No active scene");
		return result;
	}
	if (layers.empty()) {
		result.message = _("Select a layer or node first");
		return result;
	}

	const String label = action_label.empty()
		? strprintf(_("Breakdown %.0f%%"), percent)
		: action_label;

	Action::PassiveGrouper group(ci->get_instance().get(), label);
	std::set<ValueNode*> seen_nodes;

	for (const Layer::Handle& layer : layers) {
		if (!layer)
			continue;
		bool layer_touched = false;
		for (const ValueDesc& vd : LayerKeys::animated_values(layer)) {
			ValueNode_Animated::Handle anim = ValueNode_Animated::Handle::cast_dynamic(vd.get_value_node());
			if (!anim || !seen_nodes.insert(anim.get()).second)
				continue;

			Waypoint prev(ValueBase(), Time(0));
			Waypoint next(ValueBase(), Time(0));
			if (!bracketing_waypoints(anim, time, &prev, &next))
				continue;

			ValueBase blended;
			if (!blend_value(prev.get_value(prev.get_time()), next.get_value(next.get_time()), percent, blended))
				continue;

			Waypoint existing(ValueBase(), Time(0));
			if (has_waypoint_at(anim, time, &existing)) {
				existing.set_value(blended);
				Action::Handle action = Action::create("WaypointSet");
				action->set_param("canvas", ci->get_canvas());
				action->set_param("canvas_interface", ci);
				action->set_param("value_node", ValueNode::Handle(anim));
				action->set_param("waypoint", existing);
				if (action->is_ready() && ci->get_instance()->perform_action(action)) {
					++result.updated_params;
					layer_touched = true;
				}
			} else {
				Waypoint wp(blended, time);
				wp.set_before(prev.get_after());
				wp.set_after(next.get_before());
				Action::Handle action = Action::create("WaypointAdd");
				action->set_param("canvas", ci->get_canvas());
				action->set_param("canvas_interface", ci);
				action->set_param("value_node", ValueNode::Handle(anim));
				action->set_param("waypoint", wp);
				if (action->is_ready() && ci->get_instance()->perform_action(action)) {
					++result.updated_params;
					layer_touched = true;
				}
			}
		}
		if (layer_touched)
			++result.affected_layers;
	}

	if (result.updated_params == 0) {
		group.cancel();
		result.message = _("Move between two keyframes to create a breakdown");
	} else {
		result.message = strprintf(_("Breakdown %.0f%%: %d parameter(s) updated"), percent, result.updated_params);
	}
	return result;
}
