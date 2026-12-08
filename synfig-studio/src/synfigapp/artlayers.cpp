/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/artlayers.cpp
**	\brief Harmony art layers (Underlay, Color, Line, Overlay) of vector drawings.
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

#include "artlayers.h"

#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/layers/layer_switch.h>
#include <synfigapp/canvasinterface.h>

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

ArtLayers::Art current_art = ArtLayers::AUTO;

// Front to back, the order of layers in a canvas.
const char* const art_names[] = { "Overlay", "LineArt", "ColorArt", "Underlay" };

int art_index(const String& name)
{
	for (int i = 0; i < 4; ++i)
		if (name == art_names[i])
			return i;
	return -1;
}

Canvas::Handle sub_canvas(const Layer::Handle& layer)
{
	Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(layer);
	return pc ? pc->get_sub_canvas() : Canvas::Handle();
}

bool is_art_group(const Layer::Handle& layer)
{
	return layer && art_index(layer->get_description()) >= 0 && sub_canvas(layer);
}

//! Groups called "Overlay" are common in plain scenes, so art layers only count in a Node Graph.
bool in_node_graph(const Layer::Handle& layer)
{
	for (Layer::Handle parent = layer; parent; parent = Layer::Handle(parent->get_parent_paste_canvas_layer()))
		if (parent->get_name() == "lullaby_node_graph")
			return true;
	return false;
}

int wanted_index(const String& type)
{
	switch (current_art) {
	case ArtLayers::OVERLAY:   return 0;
	case ArtLayers::LINE_ART:  return 1;
	case ArtLayers::COLOR_ART: return 2;
	case ArtLayers::UNDERLAY:  return 3;
	case ArtLayers::AUTO:      break;
	}
	return type == "outline" || type == "advanced_outline" || type == "lullaby_textured_outline" ? 1 : 2;
}

Layer::Handle add_art_group(const Canvas::Handle& canvas, int index)
{
	Layer::Handle group = Layer::create("group");
	group->set_description(art_names[index]);
	group->set_canvas(canvas);
	group->set_param("canvas", ValueBase(Canvas::create_inline(canvas)));
	return group;
}

} // anonymous namespace

ArtLayers::Art
ArtLayers::get_current()
{
	return current_art;
}

void
ArtLayers::set_current(Art art)
{
	current_art = art;
}

void
ArtLayers::fill_exposure(const Layer::Handle& exposure)
{
	if (Canvas::Handle canvas = sub_canvas(exposure))
		for (int i = 0; i < 4; ++i)
			canvas->push_back(add_art_group(canvas, i));
}

bool
ArtLayers::is_exposure(const Canvas::Handle& canvas)
{
	if (canvas)
		for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it)
			if (is_art_group(*it))
				return true;
	return false;
}

std::vector<Layer::Handle>
ArtLayers::path_to_exposure(const Layer::Handle& layer)
{
	std::vector<Layer::Handle> path;
	if (!in_node_graph(layer))
		return path;
	if (is_exposure(sub_canvas(layer))) {
		path.push_back(layer);
	} else if (etl::handle<Layer_Switch> layer_switch = etl::handle<Layer_Switch>::cast_dynamic(layer)) {
		Layer::Handle exposure = layer_switch->get_current_layer();
		if (exposure && is_exposure(sub_canvas(exposure))) {
			path.push_back(layer);
			path.push_back(exposure);
		}
	}
	return path;
}

void
ArtLayers::get_target(CanvasInterface& canvas_interface, const String& type, Canvas::Handle& canvas, int& depth)
{
	// Tools may have cleared the selection already, but they pass the place of the selected layer.
	if (!canvas || depth < 0 || depth >= canvas->size())
		return;
	Layer::Handle selected = *canvas->byindex(depth);

	Canvas::Handle exposure;
	Layer::Handle inside; // art group that already has the selected layer
	const std::vector<Layer::Handle> path = path_to_exposure(selected);
	if (!path.empty()) {
		exposure = sub_canvas(path.back());
	} else {
		for (Layer::Handle layer = selected; layer; layer = Layer::Handle(layer->get_parent_paste_canvas_layer()))
			if (is_art_group(layer)) {
				exposure = layer->get_canvas();
				inside = layer;
				break;
			}
	}
	if (!exposure || !in_node_graph(selected))
		return;

	const int index = wanted_index(type);
	if (inside && inside != selected && inside->get_description() == art_names[index])
		return;

	Layer::Handle group;
	int group_depth = 0;
	for (Canvas::const_iterator it = exposure->begin(); it != exposure->end(); ++it) {
		const int other = is_art_group(*it) ? art_index((*it)->get_description()) : -1;
		if (other == index && !group)
			group = *it;
		if (other >= 0 && other < index)
			group_depth = (*it)->get_depth() + 1;
	}
	if (!group) {
		group = add_art_group(exposure, index);
		if (!canvas_interface.layer_add_action(group))
			return;
		if (group_depth)
			canvas_interface.layer_move_action(group, group_depth);
	}
	canvas = sub_canvas(group);
	depth = 0;
}
