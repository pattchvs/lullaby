/* === S Y N F I G ========================================================= */
/*!	\file docks/dock_poses.cpp
**	\brief Poses: every drawing swap of the scene, grouped by the part of the body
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

#include <gui/docks/dock_poses.h>

#include <algorithm>
#include <cmath>

#include <glibmm/main.h>
#include <gtkmm/accelgroup.h>
#include <gtkmm/accelmap.h>
#include <gtkmm/flowbox.h>

#include <gui/canvasview.h>
#include <gui/layerthumbnail.h>
#include <gui/localization.h>
#include <synfig/canvas.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/main.h>
#include <synfigapp/rigparts.h>
#include <synfigapp/selectionmanager.h>

#endif

using namespace synfig;
using namespace studio;

namespace {

//! Text to compare in a search: no case and no accents, so "mao" finds "Mão"
Glib::ustring search_key(const Glib::ustring& text)
{
	const Glib::ustring decomposed = text.casefold().normalize(Glib::NORMALIZE_NFD);
	Glib::ustring key;
	for (gunichar c : decomposed)
		if (c < 0x300 || c > 0x36f)
			key += c;
	return key;
}

const char* const kCreateKey = "substitutions.create_key"; // shared with Drawing Substitutions
const int kThumb = 52;
const size_t kMaxThumbs = 400;

void add_class(Gtk::Widget& w, const char* c) { w.get_style_context()->add_class(c); }
void set_class(Gtk::Widget& w, const char* c, bool on)
{
	if (on) w.get_style_context()->add_class(c); else w.get_style_context()->remove_class(c);
}

Glib::ustring key_of(const char* accel_path)
{
	Gtk::AccelKey key;
	if (!Gtk::AccelMap::lookup_entry(accel_path, key) || key.get_key() == 0)
		return Glib::ustring();
	return Gtk::AccelGroup::get_label(key.get_key(), key.get_mod());
}

} // namespace

Dock_Poses::Dock_Poses():
	Dock_CanvasSpecific("poses", _("Poses"), "layer_other_switch_icon"),
	box_(Gtk::ORIENTATION_VERTICAL, 10),
	list_(Gtk::ORIENTATION_VERTICAL, 6)
{
	add_class(box_, "lb-poses");
	search_.set_placeholder_text(_("Find a piece"));
	search_.set_width_chars(6);
	search_.signal_search_changed().connect([this]() { filter(); });
	box_.pack_start(search_, false, false, 0);

	scroll_.set_policy(Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
	scroll_.add(list_);
	scroll_.get_vadjustment()->signal_value_changed().connect([this]() { queue_thumbs(); });
	box_.pack_start(scroll_, true, true, 0);

	empty_.set_text(_("This scene has no drawing swaps yet. Import a rig or add drawings to a piece in the timeline."));
	empty_.set_line_wrap(true);
	empty_.set_max_width_chars(20);
	empty_.set_xalign(0);
	empty_.set_valign(Gtk::ALIGN_START);
	add_class(empty_, "lb-poses-vazio");
	empty_.set_no_show_all(true);
	box_.pack_start(empty_, true, true, 0);

	key_check_.set_label(_("Create Key Exposure"));
	if (auto l = dynamic_cast<Gtk::Label*>(key_check_.get_child())) { l->set_line_wrap(true); l->set_max_width_chars(16); }
	key_check_.set_tooltip_text(_("The swap starts a new exposure on this frame, as in the Xsheet"));
	key_check_.set_active(synfigapp::Main::settings().get_value(kCreateKey, true));
	key_check_.signal_toggled().connect([this]() {
		synfigapp::Main::settings().set_value(kCreateKey, key_check_.get_active());
	});
	box_.pack_start(key_check_, false, false, 0);

	hint_.set_line_wrap(true);
	hint_.set_max_width_chars(20);
	hint_.set_xalign(0);
	add_class(hint_, "lb-poses-dica");
	box_.pack_start(hint_, false, false, 0);

	add(box_);
	box_.show_all();
	signal_map().connect([this]() {
		key_check_.set_active(synfigapp::Main::settings().get_value(kCreateKey, true));
		const Glib::ustring prev = key_of("<Actions>/canvasview/swap-prev-drawing");
		const Glib::ustring next = key_of("<Actions>/canvasview/swap-next-drawing");
		if (prev.empty() || next.empty())
			hint_.set_text(_("Click a drawing to put it on the current frame."));
		else
			hint_.set_text(Glib::ustring::compose(_("Click a drawing to put it on the current frame. %1 and %2 step the selected piece."), prev, next));
		queue_thumbs();
	});
}

Dock_Poses::~Dock_Poses()
{
	for (sigc::connection& c : connections_) c.disconnect();
	conn_thumbs_.disconnect();
}

void
Dock_Poses::changed_canvas_view_vfunc(etl::loose_handle<CanvasView> cv)
{
	for (sigc::connection& c : connections_) c.disconnect();
	connections_.clear();
	thumbs_.clear();
	model_ = cv ? synfigapp::XsheetModel(cv->canvas_interface()) : synfigapp::XsheetModel();
	if (cv) {
		etl::loose_handle<synfigapp::CanvasInterface> ci = cv->canvas_interface();
		auto again = [this]() { queue_rebuild(); };
		connections_.push_back(ci->signal_layer_inserted().connect(sigc::hide(sigc::hide(again))));
		connections_.push_back(ci->signal_layer_removed().connect(sigc::hide(again)));
		connections_.push_back(ci->signal_layer_new_description().connect(sigc::hide(sigc::hide(again))));
		connections_.push_back(ci->signal_layer_param_changed().connect([this](Layer::Handle layer, String param) {
			if (param == "layer_name" || param == "drawing") { queue_sync(); return; }
			// A drawing changed: draw again the tiles of the piece that holds it
			for (Layer::Handle l = layer; l; l = Layer::Handle(l->get_parent_paste_canvas_layer())) {
				const int found = piece_of(l);
				if (found < 0) continue;
				for (auto it = thumbs_.begin(); it != thumbs_.end();)
					it = it->first.first == pieces_[found].layer.get() ? thumbs_.erase(it) : std::next(it);
				queue_thumbs();
				break;
			}
		}));
		connections_.push_back(ci->signal_value_node_changed().connect(sigc::hide([this]() { queue_sync(); })));
		connections_.push_back(cv->signal_layer_selection_changed().connect([this]() { queue_sync(); }));
		// Marking a piece puts it in a set, and moves it to another group
		connections_.push_back(cv->get_canvas()->signal_group_pair_added().connect(sigc::hide(sigc::hide(again))));
		connections_.push_back(cv->get_canvas()->signal_group_pair_removed().connect(sigc::hide(sigc::hide(again))));
		connections_.push_back(cv->time_model()->signal_time_changed().connect([this]() { queue_sync(); }));
	}
	queue_rebuild();
}

void
Dock_Poses::queue_rebuild()
{
	if (rebuild_queued_) return;
	rebuild_queued_ = true;
	Glib::signal_idle().connect_once([this]() { rebuild_queued_ = false; rebuild(); });
}

void
Dock_Poses::queue_sync()
{
	if (sync_queued_ || rebuild_queued_) return;
	sync_queued_ = true;
	Glib::signal_idle().connect_once([this]() { sync_queued_ = false; model_.refresh(); sync(); });
}

void
Dock_Poses::rebuild()
{
	for (Gtk::Widget* w : list_.get_children()) { list_.remove(*w); delete w; }
	pieces_.clear();
	groups_.clear();
	model_.refresh();

	// The pieces that swap drawings, one for each set of synced columns
	std::vector<int> columns;
	for (int i = 0; i < int(model_.columns().size()); ++i) {
		const synfigapp::XsheetColumn& c = model_.columns()[i];
		if (c.kind == synfigapp::XsheetColumn::DRAWING && c.layer && c.available_drawings.size() > 1)
			columns.push_back(i);
	}
	columns = model_.skip_synced(columns);

	std::map<std::string, std::vector<int>> by_part;
	for (int column : columns) {
		const synfigapp::XsheetColumn& c = model_.columns()[column];
		Piece piece;
		piece.column = column;
		piece.layer = c.layer;
		piece.name = synfigapp::RigParts::readable(c.name);
		std::string part = synfigapp::RigParts::of(c.layer);
		if (part.empty()) part = "other";
		by_part[part].push_back(int(pieces_.size()));
		pieces_.push_back(piece);
	}

	empty_.set_visible(pieces_.empty());
	scroll_.set_visible(!pieces_.empty());

	for (const synfigapp::RigParts::Part& part : synfigapp::RigParts::parts()) {
		auto found = by_part.find(part.key);
		if (found == by_part.end()) continue;
		std::vector<int>& list = found->second;
		std::stable_sort(list.begin(), list.end(), [this](int a, int b) { return pieces_[a].name < pieces_[b].name; });

		Group group;
		group.part = part.key;
		group.pieces = list;
		group.box = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 4));
		add_class(*group.box, "lb-poses-grupo");

		// The part's name opens and closes its pieces
		auto head = Gtk::manage(new Gtk::Button());
		head->set_relief(Gtk::RELIEF_NONE);
		head->set_focus_on_click(false);
		add_class(*head, "lb-poses-parte");
		auto head_box = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 6));
		auto arrow = Gtk::manage(new Gtk::Label());
		auto name = Gtk::manage(new Gtk::Label(_(part.label)));
		name->set_xalign(0);
		auto count = Gtk::manage(new Gtk::Label(std::to_string(list.size())));
		add_class(*count, "lb-poses-conta");
		head_box->pack_start(*arrow, false, false, 0);
		head_box->pack_start(*name, true, true, 0);
		head_box->pack_start(*count, false, false, 0);
		head->add(*head_box);
		group.box->pack_start(*head, false, false, 0);

		group.revealer = Gtk::manage(new Gtk::Revealer());
		group.revealer->set_transition_type(Gtk::REVEALER_TRANSITION_TYPE_SLIDE_DOWN);
		group.revealer->set_transition_duration(120);
		const bool open = !collapsed_.count(part.key);
		group.revealer->set_reveal_child(open);
		arrow->set_text(open ? "\u25BE" : "\u25B8");
		auto rows = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 8));
		group.revealer->add(*rows);
		group.box->pack_start(*group.revealer, false, false, 0);

		Gtk::Revealer* revealer = group.revealer;
		const std::string key = part.key;
		head->signal_clicked().connect([this, revealer, arrow, key]() {
			const bool now = !revealer->get_reveal_child();
			revealer->set_reveal_child(now);
			arrow->set_text(now ? "\u25BE" : "\u25B8");
			if (now) collapsed_.erase(key); else collapsed_.insert(key);
			Glib::signal_timeout().connect_once([this]() { queue_thumbs(); }, 160);
		});

		for (int index : list) {
			Piece& piece = pieces_[index];
			piece.row = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 4));
			add_class(*piece.row, "lb-poses-peca");
			piece.title = Gtk::manage(new Gtk::Button());
			piece.title->set_relief(Gtk::RELIEF_NONE);
			piece.title->set_focus_on_click(false);
			add_class(*piece.title, "lb-poses-nome");
			auto title = Gtk::manage(new Gtk::Label(piece.name));
			title->set_xalign(0);
			title->set_ellipsize(Pango::ELLIPSIZE_END);
			piece.title->add(*title);
			piece.title->set_tooltip_text(_("Select this piece"));
			piece.title->signal_clicked().connect([this, index]() { select(index); });
			piece.row->pack_start(*piece.title, false, false, 0);

			auto flow = Gtk::manage(new Gtk::FlowBox());
			flow->set_selection_mode(Gtk::SELECTION_NONE);
			flow->set_homogeneous(true);
			flow->set_min_children_per_line(2);
			flow->set_max_children_per_line(12);
			flow->set_column_spacing(6);
			flow->set_row_spacing(6);
			for (const String& drawing : model_.sorted_drawings(piece.column)) {
				Tile tile;
				tile.drawing = drawing;
				tile.button = Gtk::manage(new Gtk::Button());
				tile.button->set_relief(Gtk::RELIEF_NONE);
				tile.button->set_focus_on_click(false);
				add_class(*tile.button, "lb-pose");
				auto col = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 2));
				tile.picture = Gtk::manage(new Gtk::DrawingArea());
				tile.picture->set_size_request(kThumb, kThumb);
				tile.picture->set_halign(Gtk::ALIGN_CENTER);
				Layer* layer = piece.layer.get();
				tile.picture->signal_draw().connect([this, layer, drawing](const Cairo::RefPtr<Cairo::Context>& cr) {
					const double r = 14;
					cr->begin_new_sub_path();
					cr->arc(kThumb - r, r, r, -M_PI/2, 0); cr->arc(kThumb - r, kThumb - r, r, 0, M_PI/2);
					cr->arc(r, kThumb - r, r, M_PI/2, M_PI); cr->arc(r, r, r, M_PI, 3*M_PI/2);
					cr->close_path();
					cr->set_source_rgb(0xFF/255.0, 0xF7/255.0, 0xEE/255.0);
					cr->fill_preserve();
					cr->clip();
					auto it = thumbs_.find(std::make_pair(layer, drawing));
					if (it != thumbs_.end() && it->second) { cr->set_source(it->second, 0, 0); cr->paint(); }
					return true;
				});
				col->pack_start(*tile.picture, false, false, 0);
				auto label = Gtk::manage(new Gtk::Label(drawing));
				label->set_ellipsize(Pango::ELLIPSIZE_END);
				label->set_max_width_chars(7);
				add_class(*label, "lb-pose-nome");
				col->pack_start(*label, false, false, 0);
				tile.button->add(*col);
				tile.button->set_tooltip_text(drawing);
				tile.button->signal_clicked().connect([this, index, drawing]() { pick(index, drawing); });
				flow->add(*tile.button);
				piece.tiles.push_back(tile);
			}
			piece.row->pack_start(*flow, false, false, 0);
			rows->pack_start(*piece.row, false, false, 0);
		}
		list_.pack_start(*group.box, false, false, 0);
		groups_.push_back(group);
	}
	list_.show_all();
	filter();
	sync();
	queue_thumbs();
}

int
Dock_Poses::piece_of(const Layer::Handle& layer) const
{
	for (int i = 0; i < int(pieces_.size()); ++i)
		if (pieces_[i].layer.get() == layer.get())
			return i;
	return -1;
}

void
Dock_Poses::sync()
{
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	if (!cv) return;
	const int frame = model_.frame_of_time(cv->get_time());

	// The selected pieces: the layers themselves, the pieces inside a selected group, or the piece
	// that holds a selected drawing
	std::set<int> selected;
	for (const Layer::Handle& layer : cv->get_selection_manager()->get_selected_layers()) {
		bool found = false;
		for (Layer::Handle l = layer; l && !found; l = Layer::Handle(l->get_parent_paste_canvas_layer())) {
			const int i = piece_of(l);
			if (i >= 0) { selected.insert(i); found = true; }
		}
		if (found) continue;
		for (int column : model_.find_columns_inside(layer))
			for (int i = 0; i < int(pieces_.size()); ++i)
				if (pieces_[i].column == column) selected.insert(i);
	}

	Gtk::Widget* first = nullptr;
	for (int i = 0; i < int(pieces_.size()); ++i) {
		Piece& piece = pieces_[i];
		const String now = model_.cell_at(piece.column, frame).drawing;
		for (Tile& tile : piece.tiles)
			set_class(*tile.button, "ativo", tile.drawing == now);
		const bool on = selected.count(i) > 0;
		set_class(*piece.row, "selecionada", on);
		if (on && !first) first = piece.row;
	}

	// Bring the selected piece into view, opening its group
	if (first && selected.size() <= 4) {
		for (Group& group : groups_)
			for (int i : group.pieces)
				if (pieces_[i].row == first && !group.revealer->get_reveal_child()) {
					group.revealer->set_reveal_child(true);
					collapsed_.erase(group.part);
				}
		Gtk::Widget* target = first;
		Glib::signal_timeout().connect_once([this, target]() {
			int x = 0, y = 0;
			if (!target->get_mapped() || !target->translate_coordinates(list_, 0, 0, x, y)) return;
			Glib::RefPtr<Gtk::Adjustment> adj = scroll_.get_vadjustment();
			const double h = target->get_allocated_height();
			if (y < adj->get_value() || y + h > adj->get_value() + adj->get_page_size())
				adj->set_value(std::max(0.0, y - 12.0));
		}, 140);
	}
}

void
Dock_Poses::filter()
{
	const Glib::ustring text = search_key(search_.get_text());
	for (Group& group : groups_) {
		int shown = 0;
		for (int i : group.pieces) {
			const bool show = text.empty() || search_key(pieces_[i].name).find(text) != Glib::ustring::npos;
			pieces_[i].row->set_visible(show);
			if (show) ++shown;
		}
		group.box->set_visible(shown > 0);
		if (!text.empty() && shown > 0) group.revealer->set_reveal_child(true);
	}
	queue_thumbs();
}

void
Dock_Poses::queue_thumbs()
{
	if (get_mapped() && !conn_thumbs_.connected())
		conn_thumbs_ = Glib::signal_timeout().connect([this]() { return draw_next_thumb(); }, 15, Glib::PRIORITY_LOW);
}

bool
Dock_Poses::draw_next_thumb()
{
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	if (!cv || !get_mapped()) return false;
	Glib::RefPtr<Gtk::Adjustment> adj = scroll_.get_vadjustment();
	const double top = adj->get_value() - kThumb, bottom = adj->get_value() + adj->get_page_size() + kThumb;
	// One tile for each tick, only the ones that can be seen
	for (Piece& piece : pieces_) {
		if (!piece.row->get_mapped()) continue;
		for (Tile& tile : piece.tiles) {
			const auto key = std::make_pair(piece.layer.get(), tile.drawing);
			if (thumbs_.count(key) || !tile.picture->get_mapped()) continue;
			int x = 0, y = 0;
			if (!tile.picture->translate_coordinates(list_, 0, 0, x, y) || y < top || y > bottom) continue;
			if (thumbs_.size() >= kMaxThumbs) thumbs_.clear();
			thumbs_[key] = render_drawing_thumbnail(Layer::Handle(piece.layer), tile.drawing, cv->get_time(), kThumb, kThumb);
			tile.picture->queue_draw();
			return true;
		}
	}
	return false;
}

void
Dock_Poses::pick(int index, const String& drawing)
{
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	if (!cv || index < 0 || index >= int(pieces_.size())) return;
	model_.refresh();
	// The columns may have moved since the panel was built
	const int column = model_.find_column(Layer::Handle(pieces_[index].layer));
	if (column < 0) { queue_rebuild(); return; }
	pieces_[index].column = column;
	model_.swap_drawing(column, model_.frame_of_time(cv->get_time()), drawing, key_check_.get_active());
	queue_sync();
}

void
Dock_Poses::select(int index)
{
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	if (!cv || index < 0 || index >= int(pieces_.size()) || !pieces_[index].layer) return;
	cv->get_selection_manager()->clear_selected_layers();
	cv->get_selection_manager()->set_selected_layer(Layer::Handle(pieces_[index].layer));
}
