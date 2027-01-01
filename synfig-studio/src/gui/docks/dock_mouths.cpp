/* === S Y N F I G ========================================================= */
/*!	\file docks/dock_mouths.cpp
**	\brief Mouths: the Pérola Sound screen's chart of the lip sync mouths
**
**	\legal
**	Copyright (c) 2026 Lullaby contributors
**
**	This file is part of Lullaby, a fork of Synfig Studio.
**
**	Lullaby is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**	\endlegal
*/

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include <gui/docks/dock_mouths.h>

#include <algorithm>
#include <cmath>

#include <gdkmm/general.h>
#include <glibmm/main.h>
#include <glibmm/markup.h>
#include <gtkmm/button.h>
#include <gtkmm/drawingarea.h>

#include <gui/canvasview.h>
#include <gui/localization.h>
#include <gui/lullaby_render.h>
#include <gui/lullaby_icons.h>
#include <synfig/canvas.h>
#include <cctype>
#include <gtkmm/flowbox.h>
#include <gtkmm/scrolledwindow.h>
#include <synfig/context.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/rigparts.h>
#include <synfigapp/selectionmanager.h>
#include <synfigapp/value_desc.h>

#endif

using namespace synfig;
using namespace studio;

namespace {

void add_class(Gtk::Widget& w, const char* c) { w.get_style_context()->add_class(c); }

ValueNode_Animated::Handle animated_name(const Layer::Handle& sw)
{
	auto found = sw->dynamic_param_list().find("layer_name");
	if (found == sw->dynamic_param_list().end()) return ValueNode_Animated::Handle();
	return ValueNode_Animated::Handle::cast_dynamic(ValueNode::Handle(found->second));
}

Layer::Handle find_switch(const Canvas::Handle& canvas, bool animated_only, int depth = 0)
{
	if (!canvas || depth > 12) return Layer::Handle();
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		const Layer::Handle& l = *it;
		if (l->get_name() == "switch" && (!animated_only || animated_name(l))) return l;
		if (l->get_param("canvas").is_valid())
			if (Layer::Handle in = find_switch(l->get_param("canvas").get(Canvas::Handle()), animated_only, depth + 1))
				return in;
	}
	return Layer::Handle();
}

//! A switch marked as the mouth, or named like one: "Mouth", "boca_1", "Lips", "mth"
bool looks_like_mouth(const Layer::Handle& l)
{
	return synfigapp::RigParts::of(l) == "mouth";
}

int drawings_in(const Layer::Handle& sw)
{
	Canvas::Handle inner = sw->get_param("canvas").get(Canvas::Handle());
	return inner ? (int)inner->size() : 0;
}

//! The mouth chart of a rig: the mouth-named switch with the most drawings, the animated one on a tie
void find_mouth(const Canvas::Handle& canvas, Layer::Handle& best, int& best_score, int depth = 0)
{
	if (!canvas || depth > 12) return;
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		const Layer::Handle& l = *it;
		if (l->get_name() == "switch" && looks_like_mouth(l)) {
			// A mouth marked by hand wins over one only named like a mouth
			const int score = (synfigapp::RigParts::marked(l) == "mouth" ? 100000 : 0)
				+ drawings_in(l) * 2 + (animated_name(l) ? 1 : 0);
			if (score > best_score) { best = l; best_score = score; }
		}
		if (l->get_param("canvas").is_valid())
			find_mouth(l->get_param("canvas").get(Canvas::Handle()), best, best_score, depth + 1);
	}
}

} // namespace

Time
Dock_Mouths::local_time(const Layer::Handle& layer, Time t)
{
	// Groups shift and stretch the time of what is inside them: outermost first
	std::vector<Layer::Handle> chain;
	for (Layer::Handle up = layer ? Layer::Handle(layer->get_parent_paste_canvas_layer()) : Layer::Handle(); up;
	     up = up->get_parent_paste_canvas_layer())
		chain.push_back(up);
	for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
		const ValueBase d = (*it)->get_param("time_dilation"), o = (*it)->get_param("time_offset");
		const Real dilation = d.get_type() == type_real ? d.get(Real()) : Real(1);
		const Time offset = o.get_type() == type_time ? o.get(Time()) : Time(0);
		t = t * (dilation == 0 ? 1.0 : dilation) + offset;
	}
	return t;
}

Layer::Handle
Dock_Mouths::lip_sync_switch(etl::loose_handle<CanvasView> cv)
{
	if (!cv) return Layer::Handle();
	if (Layer::Handle sel = cv->get_selection_manager()->get_selected_layer()) {
		// A switch picked by hand is the chart unless it is another part (a hand being posed);
		// a drawing picked on the stage counts only when it is inside a mouth
		if (sel->get_name() == "switch" && (synfigapp::RigParts::of(sel).empty() || looks_like_mouth(sel))) return sel;
		for (Layer::Handle up = sel->get_parent_paste_canvas_layer(); up; up = up->get_parent_paste_canvas_layer())
			if (up->get_name() == "switch" && looks_like_mouth(up)) return up;
	}
	Layer::Handle mouth;
	int score = -1;
	find_mouth(cv->get_canvas(), mouth, score);
	if (mouth) return mouth;
	if (Layer::Handle l = find_switch(cv->get_canvas(), true)) return l;
	return Layer::Handle();
}

std::vector<Layer::Handle>
Dock_Mouths::mouths(const Layer::Handle& sw)
{
	std::vector<Layer::Handle> out;
	if (!sw) return out;
	Canvas::Handle inner = sw->get_param("canvas").get(Canvas::Handle());
	if (!inner) return out;
	for (Canvas::const_iterator it = inner->begin(); it != inner->end(); ++it) out.push_back(*it);
	// The switch keeps the first mouth at the bottom of its list: show them in the order they were made
	std::reverse(out.begin(), out.end());
	return out;
}

String
Dock_Mouths::mouth_at(const Layer::Handle& sw, Time t)
{
	if (!sw) return String();
	if (ValueNode_Animated::Handle anim = animated_name(sw)) return (*anim)(t).get(String());
	return sw->get_param("layer_name").get(String());
}

Dock_Mouths::Dock_Mouths():
	Dock_CanvasSpecific("mouths", _("Mouths"), "layer_other_switch_icon"),
	box_(Gtk::ORIENTATION_VERTICAL, 14)
{
	add_class(box_, "lb-bocas");
	auto head = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
	auto title = Gtk::manage(new Gtk::Label(_("Mouths")));
	add_class(*title, "lb-painel-titulo");
	title->set_halign(Gtk::ALIGN_START);
	head->pack_start(*title, true, true, 0);
	frame_label_ = Gtk::manage(new Gtk::Label());
	add_class(*frame_label_, "lb-bocas-quadro");
	head->pack_end(*frame_label_, false, false, 0);
	box_.pack_start(*head, false, false, 0);

	// Four mouths a row as in the design, fewer on a narrow window; a long chart scrolls
	grid_ = Gtk::manage(new Gtk::FlowBox());
	grid_->set_row_spacing(8);
	grid_->set_column_spacing(8);
	grid_->set_homogeneous(true);
	grid_->set_min_children_per_line(2);
	grid_->set_max_children_per_line(4);
	grid_->set_selection_mode(Gtk::SELECTION_NONE);
	grid_->set_valign(Gtk::ALIGN_START);
	scroll_ = Gtk::manage(new Gtk::ScrolledWindow());
	scroll_->set_policy(Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
	scroll_->add(*grid_);
	box_.pack_start(*scroll_, true, true, 0);
	empty_ = Gtk::manage(new Gtk::Label(_("No lip sync in this scene yet. Import a speech line, then Detect Mouths.")));
	add_class(*empty_, "lb-efeitos-vazio");
	empty_->set_line_wrap(true);
	empty_->set_max_width_chars(36);
	empty_->set_xalign(0);
	empty_->set_valign(Gtk::ALIGN_START);
	empty_->set_no_show_all(true);
	box_.pack_start(*empty_, true, true, 0);
	hint_ = Gtk::manage(new Gtk::Label(_("Click a mouth to put it on the current stretch.")));
	add_class(*hint_, "lb-bocas-dica");
	hint_->set_halign(Gtk::ALIGN_START);
	hint_->set_ellipsize(Pango::ELLIPSIZE_END);
	box_.pack_start(*hint_, false, false, 0);
	add(box_);
	box_.show_all();
}

Dock_Mouths::~Dock_Mouths()
{
	for (sigc::connection& c : connections_) c.disconnect();
}

void
Dock_Mouths::changed_canvas_view_vfunc(etl::loose_handle<CanvasView> cv)
{
	for (sigc::connection& c : connections_) c.disconnect();
	connections_.clear();
	thumbs_.clear();
	if (cv) {
		etl::loose_handle<synfigapp::CanvasInterface> ci = cv->canvas_interface();
		auto again = [this]() { queue_rebuild(); };
		connections_.push_back(ci->signal_layer_inserted().connect(sigc::hide(sigc::hide(again))));
		connections_.push_back(ci->signal_layer_removed().connect(sigc::hide(again)));
		connections_.push_back(ci->signal_layer_new_description().connect(sigc::hide(sigc::hide(again))));
		connections_.push_back(ci->signal_layer_param_changed().connect([this](Layer::Handle l, String p) {
			if (p == "layer_name") sync_current(); else { if (l) thumbs_.erase(l.get()); queue_rebuild(); } }));
		connections_.push_back(ci->signal_value_node_changed().connect(sigc::hide([this]() { sync_current(); })));
		connections_.push_back(cv->signal_layer_selection_changed().connect(again));
		// Marking a layer as the mouth puts it in a set
		connections_.push_back(cv->get_canvas()->signal_group_pair_added().connect(sigc::hide(sigc::hide(again))));
		connections_.push_back(cv->get_canvas()->signal_group_pair_removed().connect(sigc::hide(sigc::hide(again))));
		connections_.push_back(cv->time_model()->signal_time_changed().connect([this]() { sync_current(); }));
	}
	queue_rebuild();
}

void
Dock_Mouths::queue_rebuild()
{
	if (queued_) return;
	queued_ = true;
	Glib::signal_idle().connect_once([this]() { queued_ = false; rebuild(); });
}

void
Dock_Mouths::rebuild()
{
	for (Gtk::Widget* w : grid_->get_children()) { grid_->remove(*w); delete w; }
	cards_.clear();
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	Layer::Handle sw = lip_sync_switch(cv);
	switch_ = sw;
	const std::vector<Layer::Handle> list = mouths(sw);
	empty_->set_visible(list.empty());
	hint_->set_visible(!list.empty());
	scroll_->set_visible(!list.empty());
	Canvas::Handle canvas = cv ? cv->get_canvas() : Canvas::Handle();
	for (const Layer::Handle& m : list) {
		const String name = m->get_description().empty() ? m->get_local_name() : m->get_description();
		auto card = Gtk::manage(new Gtk::Button());
		card->set_relief(Gtk::RELIEF_NONE);
		card->set_focus_on_click(false);
		add_class(*card, "lb-boca");
		auto col = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 10));
		col->set_valign(Gtk::ALIGN_CENTER);
		auto picture = Gtk::manage(new Gtk::DrawingArea());
		picture->set_size_request(100, 100);
		picture->set_halign(Gtk::ALIGN_CENTER);
		// The mouth itself, in its own bounds, on a soft round tile
		if (!thumbs_.count(m.get()) && canvas && thumbs_.size() < 64) {
			CanvasBase single;
			single.push_back(m);
			single.push_back(Layer::Handle());
			ContextParams params;
			Rect b = Context(single.begin(), params).get_full_bounding_rect();
			const RendDesc& rd = canvas->rend_desc();
			Rect frame(rd.get_tl(), rd.get_br());
			if (!b.is_valid() || b.area() > 1e12) b = frame;
			b &= frame;
			if (b.is_valid() && b.area() > 1e-9) {
				const double s = std::max(b.maxx - b.minx, b.maxy - b.miny) * 1.15;
				const Point c((b.minx + b.maxx) / 2, (b.miny + b.maxy) / 2);
				thumbs_[m.get()] = ::lullaby::render_layers(canvas, { m }, cv->get_time(),
					Rect(c[0] - s/2, c[1] - s/2, c[0] + s/2, c[1] + s/2), 100, 100);
			}
		}
		Layer* key = m.get();
		picture->signal_draw().connect([this, key, picture](const Cairo::RefPtr<Cairo::Context>& cr) {
			cr->begin_new_sub_path();
			cr->arc(67, 33, 33, -M_PI/2, 0); cr->arc(67, 67, 33, 0, M_PI/2);
			cr->arc(33, 67, 33, M_PI/2, M_PI); cr->arc(33, 33, 33, M_PI, 3*M_PI/2);
			cr->close_path();
			cr->set_source_rgb(0xE6/255.0, 0xEA/255.0, 0xE8/255.0);
			cr->fill_preserve();
			cr->clip();
			auto it = thumbs_.find(key);
			if (it != thumbs_.end() && it->second) { cr->set_source(it->second, 0, 0); cr->paint(); }
			return true;
		});
		col->pack_start(*picture, false, false, 0);
		auto label = Gtk::manage(new Gtk::Label(name));
		label->set_ellipsize(Pango::ELLIPSIZE_END);
		label->set_max_width_chars(10);
		add_class(*label, "lb-boca-nome");
		col->pack_start(*label, false, false, 0);
		card->add(*col);
		card->signal_clicked().connect([this, name]() { pick(name); });
		card->set_tooltip_text(name);
		grid_->add(*card);
		cards_.push_back({ name, card });
	}
	scroll_->show_all();
	sync_current();
}

void
Dock_Mouths::sync_current()
{
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	Layer::Handle sw(switch_);
	if (!cv || !sw) { frame_label_->set_text(""); return; }
	const String now = mouth_at(sw, local_time(sw, cv->get_time()));
	const int frame = int(std::round(cv->get_time() * cv->get_canvas()->rend_desc().get_frame_rate()));
	frame_label_->set_markup(Glib::ustring::compose(_("Frame %1: <b>%2</b>"), frame,
		Glib::Markup::escape_text(now.empty() ? String("–") : now)));
	for (auto& c : cards_) {
		auto ctx = c.second->get_style_context();
		if (c.first == now) ctx->add_class("ativo"); else ctx->remove_class("ativo");
	}
}

void
Dock_Mouths::pick(const String& name)
{
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	Layer::Handle sw(switch_);
	if (!cv || !sw) return;
	etl::loose_handle<synfigapp::CanvasInterface> ci = cv->canvas_interface();
	const synfigapp::ValueDesc desc(sw, "layer_name");
	const Time at = local_time(sw, cv->get_time());
	synfigapp::Action::Handle action;
	if (ValueNode_Animated::Handle anim = animated_name(sw)) {
		// The stretch is the mouth's own waypoint: the last one up to now, or the first
		const WaypointList& list = anim->waypoint_list();
		if (list.empty()) return;
		WaypointList::const_iterator best = list.end();
		for (WaypointList::const_iterator w = list.begin(); w != list.end(); ++w)
			if (w->get_time() <= at + 1e-6 && (best == list.end() || w->get_time() > best->get_time())) best = w;
		if (best == list.end())
			best = std::min_element(list.begin(), list.end(),
				[](const Waypoint& a, const Waypoint& b) { return a.get_time() < b.get_time(); });
		Waypoint changed = *best;
		changed.set_value(ValueBase(name));
		action = synfigapp::Action::create("WaypointSetSmart");
		if (!action) return;
		action->set_param("canvas", sw->get_canvas());
		action->set_param("canvas_interface", ci);
		action->set_param("value_node", ValueNode::Handle(anim));
		action->set_param("waypoint", changed);
	} else {
		action = synfigapp::Action::create("ValueDescSet");
		if (!action) return;
		action->set_param("canvas", sw->get_canvas());
		action->set_param("canvas_interface", ci);
		action->set_param("value_desc", desc);
		action->set_param("new_value", ValueBase(name));
		action->set_param("time", at);
	}
	ci->get_instance()->perform_action(action);
	sync_current();
}
