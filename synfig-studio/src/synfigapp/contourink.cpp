/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/contourink.cpp
**	\brief Contour ink: a pencil stroke drawn as an outline with a fill inside it
**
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

#include <synfigapp/contourink.h>

#include <algorithm>

#include <synfig/layers/layer_pastecanvas.h>
#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/localization.h>

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

const char* const kLines = "contour:lines";
const char* const kFills = "contour:fills";

Canvas::Handle inner(const Layer::Handle& l)
{
	if (!l) return Canvas::Handle();
	const ValueBase v = l->get_param("canvas");
	return v.is_valid() && v.get_type() == type_canvas ? v.get(Canvas::Handle()) : Canvas::Handle();
}

Layer::Handle child_in_set(const Canvas::Handle& c, const char* set)
{
	if (!c) return Layer::Handle();
	for (Canvas::const_iterator it = c->begin(); it != c->end(); ++it)
		if ((*it)->get_group() == set) return *it;
	return Layer::Handle();
}

bool is_container(const Layer::Handle& l)
{
	const Canvas::Handle c = inner(l);
	return c && child_in_set(c, kLines) && child_in_set(c, kFills);
}

bool put_in_set(etl::handle<CanvasInterface> ci, const Layer::Handle& l, const char* set)
{
	Action::Handle a = Action::create("GroupAddLayers");
	if (!a) return false;
	a->set_param("canvas", l->get_canvas());
	a->set_param("canvas_interface", ci);
	a->set_param("layer", l);
	a->set_param("group", String(set));
	return a->is_ready() && ci->get_instance()->perform_action(a);
}

bool connect(etl::handle<CanvasInterface> ci, const Layer::Handle& l, const String& param, const ValueNode::Handle& node)
{
	Action::Handle a = Action::create("LayerParamConnect");
	if (!a) return false;
	a->set_param("canvas", l->get_canvas());
	a->set_param("canvas_interface", ci);
	a->set_param("layer", l);
	a->set_param("param", param);
	a->set_param("value_node", node);
	return a->is_ready() && ci->get_instance()->perform_action(a);
}

} // namespace

Layer::Handle
ContourInk::group_of(const Layer::Handle& layer)
{
	for (Layer::Handle l = layer; l; l = Layer::Handle(l->get_parent_paste_canvas_layer()))
		if (is_container(l)) return l;
	return Layer::Handle();
}

bool
ContourInk::target(etl::handle<CanvasInterface> ci, const Canvas::Handle& canvas, int depth,
	const Layer::Handle& near, bool connected, Target& out)
{
	if (!ci || !canvas) return false;
	if (!connected) {
		out.lines = out.fills = canvas;
		out.lines_depth = out.fills_depth = depth;
		return true;
	}
	Layer::Handle group = group_of(near);
	if (!group) {
		group = ci->add_layer_to("group", canvas, depth);
		if (!group) return false;
		group->set_description(_("Contour Ink"));
		ci->signal_layer_new_description()(group, group->get_description());
		const Canvas::Handle c = inner(group);
		Layer::Handle lines = ci->add_layer_to("group", c, 0);
		if (!lines) return false;
		lines->set_description(_("Outlines"));
		ci->signal_layer_new_description()(lines, lines->get_description());
		Layer::Handle fills = ci->add_layer_to("group", c, 0);
		if (!fills) return false;
		fills->set_description(_("Fills"));
		ci->signal_layer_new_description()(fills, fills->get_description());
		if (!put_in_set(ci, lines, kLines) || !put_in_set(ci, fills, kFills)) return false;
	}
	const Canvas::Handle c = inner(group);
	out.lines = inner(child_in_set(c, kLines));
	out.fills = inner(child_in_set(c, kFills));
	out.lines_depth = out.fills_depth = 0;
	return out.lines && out.fills;
}

Layer::Handle
ContourInk::add_fill(etl::handle<CanvasInterface> ci, const Layer::Handle& outline,
	const Target& target, const Color& color, Real thickness)
{
	if (!ci || !outline || !target.fills) return Layer::Handle();
	// Unconnected pairs: the fill goes where its outline is, just above it
	int depth = target.fills_depth;
	if (target.fills == outline->get_canvas()) depth = std::max(0, outline->get_depth());
	Layer::Handle fill = ci->add_layer_to(outline->get_name(), target.fills, depth);
	if (!fill) return Layer::Handle();
	fill->set_description(outline->get_description() + " " + _("Inner Fill"));
	ci->signal_layer_new_description()(fill, fill->get_description());

	for (const char* p : { "bline", "wplist", "blend_method", "amount", "start_tip", "end_tip", "origin", "feather", "antialias",
	                       "smoothness", "homogeneous", "cusp_type", "dash_enabled" }) {
		const ValueBase v = outline->get_param(p);
		if (v.is_valid()) { fill->set_param(p, v); ci->signal_layer_param_changed()(fill, p); }
	}
	const Real width = outline->get_param("width").get(Real());
	fill->set_param("width", std::max(width - 2 * std::max<Real>(0, thickness), width * 0.05));
	ci->signal_layer_param_changed()(fill, "width");
	fill->set_param("color", color);
	ci->signal_layer_param_changed()(fill, "color");

	// Same spline and widths: editing the stroke edits its fill
	for (const char* p : { "bline", "wplist", "origin" }) {
		auto found = outline->dynamic_param_list().find(p);
		if (found != outline->dynamic_param_list().end())
			if (!connect(ci, fill, p, ValueNode::Handle(found->second))) return Layer::Handle();
	}
	return fill;
}
