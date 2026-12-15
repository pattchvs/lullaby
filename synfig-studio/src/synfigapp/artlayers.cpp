/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/artlayers.cpp
**	\brief Harmony art layers (Underlay, Color, Line, Overlay), Art Layer Manager,
**	       and display-only Light Table / Art Layer Preview for vector drawings.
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

#include <algorithm>
#include <cmath>
#include <set>

#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/layers/layer_switch.h>
#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/localization.h>

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

ArtLayers::Art current_art = ArtLayers::AUTO;
ArtLayers::PreviewMode current_preview_mode = ArtLayers::PREVIEW_ALL;
ArtLayers::LightTableConfig current_light_table;

sigc::signal<void>& display_changed_signal()
{
	static sigc::signal<void> sig;
	return sig;
}

// Front to back, the order of layers in a canvas.
const char* const art_names[] = { "Overlay", "LineArt", "ColorArt", "Underlay" };

int art_index(const String& name)
{
	for (int i = 0; i < 4; ++i)
		if (name == art_names[i])
			return i;
	return -1;
}

int art_enum_to_index(ArtLayers::Art art)
{
	switch (art) {
	case ArtLayers::OVERLAY:   return 0;
	case ArtLayers::LINE_ART:  return 1;
	case ArtLayers::COLOR_ART: return 2;
	case ArtLayers::UNDERLAY:  return 3;
	case ArtLayers::AUTO:      break;
	}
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
	const int explicit_idx = art_enum_to_index(current_art);
	if (explicit_idx >= 0)
		return explicit_idx;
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

//! Collect target exposure canvases for a drawing (either current exposure or all switch exposures).
std::vector<Canvas::Handle> collect_exposures(const Layer::Handle& drawing, bool all_exposures)
{
	std::vector<Canvas::Handle> out;
	if (!drawing)
		return out;

	if (all_exposures) {
		if (etl::handle<Layer_Switch> sw = etl::handle<Layer_Switch>::cast_dynamic(drawing)) {
			if (Canvas::Handle sc = sw->get_sub_canvas()) {
				for (Canvas::const_iterator it = sc->begin(); it != sc->end(); ++it) {
					Canvas::Handle exp = sub_canvas(*it);
					if (exp && ArtLayers::is_exposure(exp))
						out.push_back(exp);
				}
			}
			if (!out.empty())
				return out;
		}
	}

	const std::vector<Layer::Handle> path = ArtLayers::path_to_exposure(drawing);
	if (!path.empty()) {
		if (Canvas::Handle exp = sub_canvas(path.back()))
			out.push_back(exp);
		return out;
	}

	// If `drawing` is already inside an exposure (e.g. an art group or artwork layer), walk up
	for (Layer::Handle p = drawing; p; p = Layer::Handle(p->get_parent_paste_canvas_layer())) {
		if (is_art_group(p)) {
			if (p->get_canvas())
				out.push_back(p->get_canvas());
			return out;
		}
		if (Canvas::Handle sc = sub_canvas(p)) {
			if (ArtLayers::is_exposure(sc)) {
				out.push_back(sc);
				return out;
			}
		}
	}
	return out;
}

Layer::Handle ensure_art_group_in_exposure(
	CanvasInterface& ci,
	const Canvas::Handle& exposure,
	int index)
{
	if (!exposure || index < 0 || index >= 4)
		return Layer::Handle();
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
		if (!ci.layer_add_action(group))
			return Layer::Handle();
		if (group_depth)
			ci.layer_move_action(group, group_depth);
	}
	return group;
}

Layer::Handle find_art_group_in_exposure(const Canvas::Handle& exposure, int index)
{
	if (!exposure || index < 0 || index >= 4)
		return Layer::Handle();
	for (Canvas::const_iterator it = exposure->begin(); it != exposure->end(); ++it) {
		if (is_art_group(*it) && art_index((*it)->get_description()) == index)
			return *it;
	}
	return Layer::Handle();
}

bool remove_layer_undoable(CanvasInterface& ci, const Layer::Handle& layer)
{
	if (!layer || !layer->get_canvas() || !ci.get_instance())
		return false;
	Action::Handle act = Action::create("LayerRemove");
	if (!act)
		return false;
	act->set_param("canvas", layer->get_canvas());
	act->set_param("canvas_interface", etl::handle<CanvasInterface>(&ci));
	act->set_param("layer", layer);
	return act->is_ready() && ci.get_instance()->perform_action(act);
}

bool is_helper_infrastructure_layer(const Layer::Handle& layer)
{
	if (!layer)
		return true;
	const String name = layer->get_name();
	return name == "lullaby_peg"
		|| name == "lullaby_composite"
		|| name == "lullaby_master_controller"
		|| name == "lullaby_ik2";
}

//! Walk containers containing `selected_layer` and dim sibling layers not on the selected lineage.
void apply_light_table_dimming(
	const Canvas::Handle& canvas,
	const std::set<const Layer*>& keep_lineage,
	float dim_opacity,
	std::vector<std::pair<Layer::Handle, Real> >& saved_amounts)
{
	if (!canvas)
		return;
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		const Layer::Handle& l = *it;
		if (!l || !l->active())
			continue;
		if (keep_lineage.count(l.get())) {
			// Ancestor of selection: if it's a container (group / node_graph / switch) that isn't the leaf selection,
			// recurse into its sub-canvas so sibling drawings inside a Node Graph also get dimmed!
			if (Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(l)) {
				// Stop recursing once we reach an exposure (art layer dimming is handled separately)
				if (pc->get_sub_canvas() && !ArtLayers::is_exposure(pc->get_sub_canvas()) && !is_art_group(l)) {
					// Check if any child in sub_canvas is on keep_lineage; only recurse if so
					bool child_on_lineage = false;
					for (Canvas::const_iterator cit = pc->get_sub_canvas()->begin(); cit != pc->get_sub_canvas()->end(); ++cit) {
						if (*cit && keep_lineage.count((*cit).get())) {
							child_on_lineage = true;
							break;
						}
					}
					if (child_on_lineage)
						apply_light_table_dimming(pc->get_sub_canvas(), keep_lineage, dim_opacity, saved_amounts);
				}
			}
			continue;
		}
		if (is_helper_infrastructure_layer(l))
			continue;
		ValueBase amt_vb = l->get_param("amount");
		if (amt_vb.get_type() == type_real) {
			const Real orig = amt_vb.get(Real());
			saved_amounts.push_back(std::make_pair(l, orig));
			l->set_param("amount", ValueBase(orig * Real(dim_opacity)));
		}
	}
}

} // anonymous namespace

bool
ArtLayers::LightTableConfig::operator==(const LightTableConfig& rhs) const
{
	return enabled == rhs.enabled
		&& std::fabs(other_layers_opacity - rhs.other_layers_opacity) < 1e-4f
		&& std::fabs(art_layer_opacity - rhs.art_layer_opacity) < 1e-4f
		&& dim_non_selected_layers == rhs.dim_non_selected_layers
		&& dim_other_art_layers == rhs.dim_other_art_layers
		&& breakdown_trace_mode == rhs.breakdown_trace_mode;
}

ArtLayers::Art
ArtLayers::get_current()
{
	return current_art;
}

void
ArtLayers::set_current(Art art)
{
	if (current_art == art)
		return;
	current_art = art;
	if (current_preview_mode != PREVIEW_ALL)
		display_changed_signal()();
}

void
ArtLayers::switch_to(Art art)
{
	current_art = art;
	display_changed_signal()();
}

ArtLayers::PreviewMode
ArtLayers::get_preview_mode()
{
	return current_preview_mode;
}

void
ArtLayers::set_preview_mode(PreviewMode mode)
{
	if (current_preview_mode == mode)
		return;
	current_preview_mode = mode;
	display_changed_signal()();
}

const ArtLayers::LightTableConfig&
ArtLayers::get_light_table_config()
{
	return current_light_table;
}

void
ArtLayers::set_light_table_config(const LightTableConfig& cfg)
{
	LightTableConfig clamped = cfg;
	clamped.other_layers_opacity = std::max(0.05f, std::min(1.0f, clamped.other_layers_opacity));
	clamped.art_layer_opacity = std::max(0.05f, std::min(1.0f, clamped.art_layer_opacity));
	if (current_light_table == clamped)
		return;
	current_light_table = clamped;
	display_changed_signal()();
}

sigc::signal<void>&
ArtLayers::signal_display_changed()
{
	return display_changed_signal();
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

	Layer::Handle group = ensure_art_group_in_exposure(canvas_interface, exposure, index);
	if (!group)
		return;
	canvas = sub_canvas(group);
	depth = 0;
}

Layer::Handle
ArtLayers::find_art_group(const Layer::Handle& drawing, Art art)
{
	const int idx = art_enum_to_index(art);
	if (idx < 0)
		return Layer::Handle();
	const std::vector<Canvas::Handle> exps = collect_exposures(drawing, false);
	if (exps.empty())
		return Layer::Handle();
	return find_art_group_in_exposure(exps.front(), idx);
}

ArtLayers::ArtLayerStats
ArtLayers::get_stats(const Layer::Handle& drawing)
{
	ArtLayerStats stats;
	const std::vector<Canvas::Handle> exps = collect_exposures(drawing, false);
	if (exps.empty())
		return stats;
	const Canvas::Handle& exp = exps.front();
	for (Canvas::const_iterator it = exp->begin(); it != exp->end(); ++it) {
		if (!is_art_group(*it))
			continue;
		const int idx = art_index((*it)->get_description());
		const Canvas::Handle sc = sub_canvas(*it);
		const int n = sc ? static_cast<int>(sc->size()) : 0;
		const bool en = (*it)->active();
		if (idx == 0) { stats.overlay_count = n;  stats.overlay_enabled = en; }
		if (idx == 1) { stats.line_count = n;     stats.line_enabled = en; }
		if (idx == 2) { stats.color_count = n;    stats.color_enabled = en; }
		if (idx == 3) { stats.underlay_count = n; stats.underlay_enabled = en; }
	}
	return stats;
}

bool
ArtLayers::set_art_layer_enabled(
	CanvasInterface& canvas_interface,
	const Layer::Handle& drawing,
	Art art,
	bool enabled,
	bool all_exposures)
{
	const int idx = art_enum_to_index(art);
	if (idx < 0 || !canvas_interface.get_instance())
		return false;
	const std::vector<Canvas::Handle> exps = collect_exposures(drawing, all_exposures);
	if (exps.empty())
		return false;
	Action::PassiveGrouper group(canvas_interface.get_instance().get(), _("Toggle Art Layer"));
	bool changed_any = false;
	for (size_t i = 0; i < exps.size(); ++i) {
		Layer::Handle ag = find_art_group_in_exposure(exps[i], idx);
		if (!ag || ag->active() == enabled)
			continue;
		Action::Handle act = Action::create("LayerActivate");
		if (!act) continue;
		act->set_param("canvas", exps[i]);
		act->set_param("canvas_interface", etl::handle<CanvasInterface>(&canvas_interface));
		act->set_param("layer", ag);
		act->set_param("new_status", enabled);
		if (act->is_ready() && canvas_interface.get_instance()->perform_action(act))
			changed_any = true;
	}
	return changed_any;
}

int
ArtLayers::clear_art_layer(
	CanvasInterface& canvas_interface,
	const Layer::Handle& drawing,
	Art art,
	bool all_exposures)
{
	const int idx = art_enum_to_index(art);
	if (idx < 0 || !canvas_interface.get_instance())
		return 0;
	const std::vector<Canvas::Handle> exps = collect_exposures(drawing, all_exposures);
	if (exps.empty())
		return 0;
	Action::PassiveGrouper group(canvas_interface.get_instance().get(), _("Clear Art Layer"));
	int removed = 0;
	for (size_t i = 0; i < exps.size(); ++i) {
		Layer::Handle ag = find_art_group_in_exposure(exps[i], idx);
		Canvas::Handle sc = sub_canvas(ag);
		if (!sc || sc->empty())
			continue;
		std::vector<Layer::Handle> children(sc->begin(), sc->end());
		for (size_t k = 0; k < children.size(); ++k) {
			if (remove_layer_undoable(canvas_interface, children[k]))
				++removed;
		}
	}
	return removed;
}

int
ArtLayers::clone_art_layer(
	CanvasInterface& canvas_interface,
	const Layer::Handle& drawing,
	Art src,
	Art dst,
	bool all_exposures)
{
	const int src_idx = art_enum_to_index(src);
	const int dst_idx = art_enum_to_index(dst);
	if (src_idx < 0 || dst_idx < 0 || src_idx == dst_idx || !canvas_interface.get_instance())
		return 0;
	const std::vector<Canvas::Handle> exps = collect_exposures(drawing, all_exposures);
	if (exps.empty())
		return 0;
	Action::PassiveGrouper group(canvas_interface.get_instance().get(), _("Clone Art Layer"));
	int cloned = 0;
	for (size_t i = 0; i < exps.size(); ++i) {
		Layer::Handle src_g = find_art_group_in_exposure(exps[i], src_idx);
		Canvas::Handle src_c = sub_canvas(src_g);
		if (!src_c || src_c->empty())
			continue;
		Layer::Handle dst_g = ensure_art_group_in_exposure(canvas_interface, exps[i], dst_idx);
		Canvas::Handle dst_c = sub_canvas(dst_g);
		if (!dst_c)
			continue;
		std::vector<Layer::Handle> src_layers(src_c->begin(), src_c->end());
		// Insert back-to-front so top-to-bottom stacking order is preserved
		for (size_t k = src_layers.size(); k > 0; --k) {
			const Layer::Handle& orig = src_layers[k - 1];
			if (!orig) continue;
			Layer::Handle dup = orig->clone(dst_c, GUID());
			if (!dup) continue;
			dup->set_canvas(dst_c);
			if (canvas_interface.layer_add_action(dup))
				++cloned;
		}
	}
	return cloned;
}

int
ArtLayers::merge_art_layers(
	CanvasInterface& canvas_interface,
	const Layer::Handle& drawing,
	Art src,
	Art dst,
	bool keep_source,
	bool all_exposures)
{
	const int src_idx = art_enum_to_index(src);
	const int dst_idx = art_enum_to_index(dst);
	if (src_idx < 0 || dst_idx < 0 || src_idx == dst_idx || !canvas_interface.get_instance())
		return 0;
	Action::PassiveGrouper group(canvas_interface.get_instance().get(), _("Merge Art Layers"));
	const int moved = clone_art_layer(canvas_interface, drawing, src, dst, all_exposures);
	if (moved > 0 && !keep_source)
		clear_art_layer(canvas_interface, drawing, src, all_exposures);
	return moved;
}

ArtLayers::ScopedPreviewGuard::ScopedPreviewGuard(
	const Canvas::Handle& root_canvas,
	const Layer::Handle& selected_layer)
{
	if (!root_canvas)
		return;

	const LightTableConfig& lt = current_light_table;
	const PreviewMode pm = current_preview_mode;
	const bool want_light_table = (lt.enabled || lt.breakdown_trace_mode) && lt.dim_non_selected_layers && selected_layer;

	// 1. Light Table dimming of non-selected layers / reference drawings (display-only!)
	if (want_light_table) {
		std::set<const Layer*> keep_lineage;
		for (Layer::Handle p = selected_layer; p; p = Layer::Handle(p->get_parent_paste_canvas_layer()))
			keep_lineage.insert(p.get());
		// Also include exposure path if selected_layer is a drawing switch
		const std::vector<Layer::Handle> exp_path = path_to_exposure(selected_layer);
		for (size_t i = 0; i < exp_path.size(); ++i)
			keep_lineage.insert(exp_path[i].get());

		apply_light_table_dimming(root_canvas, keep_lineage, lt.other_layers_opacity, saved_amounts_);
	}

	// 2. Art Layer Preview Mode on the selected drawing's active exposure (display-only!)
	if (pm != PREVIEW_ALL && selected_layer) {
		const std::vector<Canvas::Handle> exps = collect_exposures(selected_layer, false);
		if (!exps.empty()) {
			const Canvas::Handle& exp = exps.front();
			const int active_idx = art_enum_to_index(current_art);
			for (Canvas::const_iterator it = exp->begin(); it != exp->end(); ++it) {
				const Layer::Handle& ag = *it;
				if (!is_art_group(ag))
					continue;
				const int idx = art_index(ag->get_description());
				if (pm == PREVIEW_ACTIVE_ONLY) {
					const bool keep = (active_idx >= 0) ? (idx == active_idx) : (idx == 1 || idx == 2);
					if (!keep && ag->active()) {
						saved_actives_.push_back(std::make_pair(ag, true));
						ag->set_active(false);
					}
				} else if (pm == PREVIEW_LINE_AND_COLOR) {
					const bool keep = (idx == 1 || idx == 2);
					if (!keep && ag->active()) {
						saved_actives_.push_back(std::make_pair(ag, true));
						ag->set_active(false);
					}
				} else if (pm == PREVIEW_ACTIVE_WITH_LIGHT_TABLE && lt.dim_other_art_layers) {
					const bool keep = (active_idx >= 0) ? (idx == active_idx) : (idx == 1 || idx == 2);
					if (!keep && ag->active()) {
						ValueBase amt_vb = ag->get_param("amount");
						if (amt_vb.get_type() == type_real) {
							const Real orig = amt_vb.get(Real());
							saved_amounts_.push_back(std::make_pair(ag, orig));
							ag->set_param("amount", ValueBase(orig * Real(lt.art_layer_opacity)));
						}
					}
				}
			}
		}
	}
}

ArtLayers::ScopedPreviewGuard::~ScopedPreviewGuard()
{
	// Restore in reverse order in case a layer appeared more than once
	for (size_t i = saved_amounts_.size(); i > 0; --i)
		saved_amounts_[i - 1].first->set_param("amount", ValueBase(saved_amounts_[i - 1].second));
	for (size_t i = saved_actives_.size(); i > 0; --i)
		saved_actives_[i - 1].first->set_active(saved_actives_[i - 1].second);
}
