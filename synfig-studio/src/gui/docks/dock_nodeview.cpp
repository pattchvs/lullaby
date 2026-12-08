/* === L U L L A B Y ======================================================= */
/*!	\file docks/dock_nodeview.cpp
**	\brief Interactive Harmony-style Node View dock panel (T4.3).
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

#include "dock_nodeview.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <set>
#include <vector>

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/comboboxtext.h>
#include <gtkmm/dialog.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/entry.h>
#include <gtkmm/label.h>
#include <gtkmm/listbox.h>
#include <gtkmm/menu.h>
#include <gtkmm/menuitem.h>
#include <gtkmm/popover.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/separatormenuitem.h>
#include <gdk/gdkkeysyms.h>

#include <gui/canvasview.h>
#include <gui/localization.h>
#include <synfigapp/nodeviewmodel.h>

#endif

using namespace synfig;
using namespace synfigapp;
using namespace studio;

namespace {

static const double kPortRadius = 6.0;
static const double kPortHitRadius = 11.0;

struct PortHit {
	String item_id;
	int port_index;
	String kind;   // "transform" or "image"
	bool is_output;
	double wx;
	double wy;

	PortHit(): port_index(0), is_output(false), wx(0.0), wy(0.0) {}
};

static void rounded_rect(const Cairo::RefPtr<Cairo::Context>& cr, double x, double y, double w, double h, double r)
{
	const double pi = 3.14159265358979323846;
	cr->begin_new_sub_path();
	cr->arc(x + w - r, y + r,     r, -0.5 * pi, 0.0);
	cr->arc(x + w - r, y + h - r, r,  0.0,      0.5 * pi);
	cr->arc(x + r,     y + h - r, r,  0.5 * pi, pi);
	cr->arc(x + r,     y + r,     r,  pi,       1.5 * pi);
	cr->close_path();
}

static void composite_trapezoid(const Cairo::RefPtr<Cairo::Context>& cr, double x, double y, double w, double h)
{
	const double inset = 12.0;
	cr->begin_new_sub_path();
	cr->move_to(x, y);
	cr->line_to(x + w, y);
	cr->line_to(x + w - inset, y + h);
	cr->line_to(x + inset, y + h);
	cr->close_path();
}

static void item_accent_color(const String& type, double& r, double& g, double& b)
{
	if (type == "peg")            { r = 0.32; g = 0.72; b = 0.53; } // Harmony green
	else if (type == "apply_peg") { r = 0.25; g = 0.68; b = 0.62; } // Peg-apply teal
	else if (type == "drawing")   { r = 0.45; g = 0.65; b = 0.70; } // Lullaby blue #73A7B3
	else if (type == "composite") { r = 0.29; g = 0.52; b = 0.68; } // Deep blue
	else if (type == "cutter")    { r = 0.90; g = 0.59; b = 0.77; } // Lullaby pink #E596C4
	else if (type == "effect")    { r = 0.85; g = 0.61; b = 0.32; } // Amber
	else if (type == "art_layer") { r = 0.55; g = 0.76; b = 0.68; } // Mint
	else if (type == "auto_patch"){ r = 0.68; g = 0.58; b = 0.82; } // Lavender
	else if (type == "group")     { r = 0.56; g = 0.49; b = 0.76; } // Violet
	else if (type == "display")   { r = 0.82; g = 0.36; b = 0.38; } // Display crimson
	else if (type == "multi_in" || type == "multi_out") { r = 0.48; g = 0.54; b = 0.62; }
	else                          { r = 0.55; g = 0.60; b = 0.68; }
}

static void get_item_ports(const NodeViewItem& item, std::vector<PortHit>& out)
{
	out.clear();
	const double left = item.x - item.width * 0.5;
	const double top = item.y - item.height * 0.5;
	const double bot = item.y + item.height * 0.5;

	// Top inputs
	if (item.has_transform_in) {
		PortHit p;
		p.item_id = item.id;
		p.port_index = 0;
		p.kind = "transform";
		p.is_output = false;
		p.wx = (item.image_in_count > 0) ? (left + 20.0) : item.x;
		p.wy = top;
		out.push_back(p);
	}

	if (item.image_in_count > 0) {
		const double x_start = item.has_transform_in ? (left + 48.0) : (left + 20.0);
		const double x_end = left + item.width - 20.0;
		if (item.type == "cutter" || (item.type == "effect" && item.image_in_count == 2)) {
			// Harmony Matte convention: Matte (port 1) on left, Image (port 0) on right
			PortHit p_matte;
			p_matte.item_id = item.id;
			p_matte.port_index = 1;
			p_matte.kind = "image";
			p_matte.is_output = false;
			p_matte.wx = left + item.width * 0.32;
			p_matte.wy = top;
			out.push_back(p_matte);

			PortHit p_img;
			p_img.item_id = item.id;
			p_img.port_index = 0;
			p_img.kind = "image";
			p_img.is_output = false;
			p_img.wx = left + item.width * 0.68;
			p_img.wy = top;
			out.push_back(p_img);
		} else if (item.image_in_count == 1) {
			PortHit p;
			p.item_id = item.id;
			p.port_index = 0;
			p.kind = "image";
			p.is_output = false;
			p.wx = item.has_transform_in ? (0.5 * (x_start + x_end)) : item.x;
			p.wy = top;
			out.push_back(p);
		} else {
			for (int k = 0; k < item.image_in_count; ++k) {
				const double frac = static_cast<double>(k) / static_cast<double>(item.image_in_count - 1);
				PortHit p;
				p.item_id = item.id;
				p.port_index = k;
				p.kind = "image";
				p.is_output = false;
				p.wx = x_start + frac * (x_end - x_start);
				p.wy = top;
				out.push_back(p);
			}
		}
	}

	// Bottom outputs
	if (item.has_transform_out && item.has_image_out) {
		PortHit pt;
		pt.item_id = item.id;
		pt.port_index = 0;
		pt.kind = "transform";
		pt.is_output = true;
		pt.wx = left + item.width * 0.32;
		pt.wy = bot;
		out.push_back(pt);

		PortHit pi;
		pi.item_id = item.id;
		pi.port_index = 0;
		pi.kind = "image";
		pi.is_output = true;
		pi.wx = left + item.width * 0.68;
		pi.wy = bot;
		out.push_back(pi);
	} else if (item.has_transform_out) {
		PortHit pt;
		pt.item_id = item.id;
		pt.port_index = 0;
		pt.kind = "transform";
		pt.is_output = true;
		pt.wx = item.x;
		pt.wy = bot;
		out.push_back(pt);
	} else if (item.has_image_out) {
		PortHit pi;
		pi.item_id = item.id;
		pi.port_index = 0;
		pi.kind = "image";
		pi.is_output = true;
		pi.wx = item.x;
		pi.wy = bot;
		out.push_back(pi);
	}
}

static bool find_port_pos(
	const NodeViewItem& item,
	bool is_output,
	const String& kind,
	int port_index,
	double& out_x,
	double& out_y )
{
	std::vector<PortHit> ports;
	get_item_ports(item, ports);
	const PortHit* fallback = nullptr;
	for (size_t i = 0; i < ports.size(); ++i) {
		if (ports[i].is_output == is_output && ports[i].kind == kind) {
			if (ports[i].port_index == port_index) {
				out_x = ports[i].wx;
				out_y = ports[i].wy;
				return true;
			}
			if (!fallback)
				fallback = &ports[i];
		}
	}
	if (fallback) {
		out_x = fallback->wx;
		out_y = fallback->wy;
		return true;
	}
	out_x = item.x;
	out_y = is_output ? (item.y + item.height * 0.5) : (item.y - item.height * 0.5);
	return false;
}

static double dist_to_cubic_bezier(
	double px, double py,
	double x0, double y0,
	double x1, double y1,
	double x2, double y2,
	double x3, double y3 )
{
	double best = 1e9;
	const int steps = 20;
	for (int i = 0; i <= steps; ++i) {
		const double t = static_cast<double>(i) / static_cast<double>(steps);
		const double mt = 1.0 - t;
		const double bx = mt*mt*mt*x0 + 3.0*mt*mt*t*x1 + 3.0*mt*t*t*x2 + t*t*t*x3;
		const double by = mt*mt*mt*y0 + 3.0*mt*mt*t*y1 + 3.0*mt*t*t*y2 + t*t*t*y3;
		const double d = std::hypot(px - bx, py - by);
		if (d < best)
			best = d;
	}
	return best;
}

static String to_lower_ascii(const String& s)
{
	String out = s;
	for (size_t i = 0; i < out.size(); ++i)
		out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[i])));
	return out;
}

} // anonymous namespace

namespace studio {

class NodeViewPanelWidget : public Gtk::Box
{
private:
	etl::loose_handle<CanvasView> canvas_view_;
	NodeViewModel model_;
	NodeViewScene scene_;
	std::vector<Layer::Handle> graph_layers_;
	bool updating_layer_combo_;

	// Toolbar & Breadcrumbs
	Gtk::Box toolbar_;
	Gtk::ComboBoxText layer_combo_;
	Gtk::Button btn_new_graph_;
	Gtk::Button btn_from_stack_;
	Gtk::Button btn_to_stack_;
	Gtk::Button btn_add_node_;
	Gtk::Button btn_group_;
	Gtk::Button btn_ungroup_;
	Gtk::Button btn_auto_layout_;
	Gtk::Button btn_fit_;

	Gtk::Box crumb_bar_;
	Gtk::Button btn_up_;
	Gtk::Box crumb_buttons_box_;
	Gtk::Label status_label_;

	// Quick-Insert Popover
	Gtk::Popover insert_popover_;
	Gtk::Box insert_box_;
	Gtk::Entry insert_search_;
	Gtk::ScrolledWindow insert_scroll_;
	Gtk::ListBox insert_list_;
	std::vector<NodeCatalogEntry> filtered_catalog_;
	double pending_insert_wx_;
	double pending_insert_wy_;

	// Interactive Cairo Canvas
	Gtk::DrawingArea area_;
	double pan_x_;
	double pan_y_;
	double zoom_;
	bool first_fit_done_;

	// Selection & Interaction State
	std::set<String> selected_items_;
	int selected_wire_idx_;

	enum DragMode {
		DRAG_NONE,
		DRAG_PAN,
		DRAG_NODES,
		DRAG_WIRE,
		DRAG_MARQUEE
	};
	DragMode drag_mode_;
	double drag_start_sx_;
	double drag_start_sy_;
	double drag_cur_sx_;
	double drag_cur_sy_;
	double pan_start_x_;
	double pan_start_y_;
	std::map<String, Point> drag_node_origins_;
	PortHit drag_port_;
	bool space_pressed_;

	// Signal connections
	sigc::connection conn_param_changed_;
	sigc::connection conn_layer_inserted_;
	sigc::connection conn_layer_removed_;
	sigc::connection conn_layer_desc_;

	Gtk::Menu* active_menu_;

	// Coordinate transforms
	void world_to_screen(double wx, double wy, double& sx, double& sy) const
	{
		const double cx = area_.get_allocated_width() * 0.5;
		const double cy = area_.get_allocated_height() * 0.5;
		sx = cx + (wx + pan_x_) * zoom_;
		sy = cy + (wy + pan_y_) * zoom_;
	}

	void screen_to_world(double sx, double sy, double& wx, double& wy) const
	{
		const double cx = area_.get_allocated_width() * 0.5;
		const double cy = area_.get_allocated_height() * 0.5;
		wx = (sx - cx) / zoom_ - pan_x_;
		wy = (sy - cy) / zoom_ - pan_y_;
	}

	bool hit_port(double wx, double wy, PortHit& out) const
	{
		const double hit_r = kPortHitRadius / std::max(0.35, zoom_);
		for (int i = static_cast<int>(scene_.items.size()) - 1; i >= 0; --i) {
			std::vector<PortHit> ports;
			get_item_ports(scene_.items[i], ports);
			for (size_t k = 0; k < ports.size(); ++k) {
				if (std::hypot(wx - ports[k].wx, wy - ports[k].wy) <= hit_r) {
					out = ports[k];
					return true;
				}
			}
		}
		return false;
	}

	const NodeViewItem* hit_item(double wx, double wy) const
	{
		for (int i = static_cast<int>(scene_.items.size()) - 1; i >= 0; --i) {
			const NodeViewItem& it = scene_.items[i];
			if (wx >= it.x - it.width * 0.5 && wx <= it.x + it.width * 0.5
			 && wy >= it.y - it.height * 0.5 && wy <= it.y + it.height * 0.5)
				return &it;
		}
		return nullptr;
	}

	int hit_wire(double wx, double wy) const
	{
		const double tol = 8.0 / std::max(0.35, zoom_);
		double best_d = tol;
		int best_idx = -1;
		for (size_t i = 0; i < scene_.wires.size(); ++i) {
			const NodeViewWire& w = scene_.wires[i];
			const NodeViewItem* src = scene_.find_item(w.src_item_id);
			const NodeViewItem* dst = scene_.find_item(w.dst_item_id);
			if (!src || !dst)
				continue;
			double x0, y0, x3, y3;
			find_port_pos(*src, true, w.kind, w.src_port, x0, y0);
			find_port_pos(*dst, false, w.kind, w.dst_port, x3, y3);
			const double dy = std::max(35.0, std::fabs(y3 - y0) * 0.5);
			const double d = dist_to_cubic_bezier(wx, wy, x0, y0, x0, y0 + dy, x3, y3 - dy, x3, y3);
			if (d < best_d) {
				best_d = d;
				best_idx = static_cast<int>(i);
			}
		}
		return best_idx;
	}

	void refresh_layer_combo()
	{
		updating_layer_combo_ = true;
		layer_combo_.remove_all();
		graph_layers_ = model_.find_node_graph_layers();

		int active_idx = -1;
		Layer::Handle cur = model_.get_active_layer();
		for (size_t i = 0; i < graph_layers_.size(); ++i) {
			String label = graph_layers_[i]->get_description();
			if (label.empty())
				label = _("Node Graph");
			layer_combo_.append(label);
			if (graph_layers_[i] == cur)
				active_idx = static_cast<int>(i);
		}
		if (active_idx < 0 && !graph_layers_.empty()) {
			active_idx = 0;
			model_.set_active_layer(graph_layers_[0]);
		} else if (graph_layers_.empty()) {
			model_.set_active_layer(Layer::Handle());
		}
		if (active_idx >= 0)
			layer_combo_.set_active(active_idx);
		updating_layer_combo_ = false;
	}

	void rebuild_breadcrumbs()
	{
		std::vector<Gtk::Widget*> children = crumb_buttons_box_.get_children();
		for (size_t i = 0; i < children.size(); ++i) {
			crumb_buttons_box_.remove(*children[i]);
			delete children[i];
		}

		const std::vector<String> crumbs = model_.breadcrumbs();
		btn_up_.set_sensitive(crumbs.size() > 1);

		for (size_t i = 0; i < crumbs.size(); ++i) {
			if (i > 0) {
				Gtk::Label* sep = Gtk::manage(new Gtk::Label(" › "));
				crumb_buttons_box_.pack_start(*sep, false, false, 0);
			}
			const String path = crumbs[i];
			String label = _("Root");
			if (!path.empty()) {
				const size_t slash = path.rfind('/');
				label = (slash == String::npos) ? path : path.substr(slash + 1);
			}
			Gtk::Button* btn = Gtk::manage(new Gtk::Button(label));
			btn->set_relief(Gtk::RELIEF_NONE);
			btn->signal_clicked().connect([this, path]() {
				model_.set_current_group(path);
				selected_items_.clear();
				selected_wire_idx_ = -1;
				refresh_scene();
				fit_view();
			});
			crumb_buttons_box_.pack_start(*btn, false, false, 0);
		}
		crumb_buttons_box_.show_all();
	}

	void refresh_scene()
	{
		model_.reload();
		scene_ = model_.build_scene();
		rebuild_breadcrumbs();

		// Drop stale selections
		for (auto it = selected_items_.begin(); it != selected_items_.end(); ) {
			if (!scene_.find_item(*it))
				it = selected_items_.erase(it);
			else
				++it;
		}
		if (selected_wire_idx_ >= static_cast<int>(scene_.wires.size()))
			selected_wire_idx_ = -1;

		const bool has_layer = bool(model_.get_active_layer());
		btn_add_node_.set_sensitive(has_layer);
		btn_to_stack_.set_sensitive(has_layer);
		btn_auto_layout_.set_sensitive(has_layer && !scene_.items.empty());
		btn_fit_.set_sensitive(has_layer && !scene_.items.empty());
		update_selection_buttons();

		if (!has_layer) {
			status_label_.set_text(_("No Node Graph layer — click '+ New Graph' to start"));
		} else {
			status_label_.set_text(
				strprintf(_("%d nodes  •  %d wires"),
					static_cast<int>(model_.graph().nodes.size()),
					static_cast<int>(model_.graph().links.size())) );
		}

		if (!first_fit_done_ && !scene_.items.empty() && area_.get_allocated_width() > 20) {
			fit_view();
			first_fit_done_ = true;
		}
		area_.queue_draw();
	}

	void update_selection_buttons()
	{
		bool has_real_node = false;
		bool has_group_box = false;
		for (auto it = selected_items_.begin(); it != selected_items_.end(); ++it) {
			const NodeViewItem* item = scene_.find_item(*it);
			if (!item)
				continue;
			if (item->is_group_box)
				has_group_box = true;
			else if (!item->is_port_bar)
				has_real_node = true;
		}
		btn_group_.set_sensitive(has_real_node);
		btn_ungroup_.set_sensitive(has_group_box || !model_.current_group().empty());
	}

	void fit_view()
	{
		if (scene_.items.empty()) {
			pan_x_ = 0.0;
			pan_y_ = 0.0;
			zoom_ = 1.0;
			area_.queue_draw();
			return;
		}
		double minx =  1e9, miny =  1e9;
		double maxx = -1e9, maxy = -1e9;
		for (size_t i = 0; i < scene_.items.size(); ++i) {
			const NodeViewItem& it = scene_.items[i];
			minx = std::min(minx, it.x - it.width * 0.5);
			maxx = std::max(maxx, it.x + it.width * 0.5);
			miny = std::min(miny, it.y - it.height * 0.5);
			maxy = std::max(maxy, it.y + it.height * 0.5);
		}
		const double w = std::max(100.0, maxx - minx + 90.0);
		const double h = std::max(100.0, maxy - miny + 90.0);
		const double vw = std::max(200.0, static_cast<double>(area_.get_allocated_width()));
		const double vh = std::max(150.0, static_cast<double>(area_.get_allocated_height()));
		zoom_ = std::max(0.25, std::min(1.5, std::min(vw / w, vh / h)));
		pan_x_ = -0.5 * (minx + maxx);
		pan_y_ = -0.5 * (miny + maxy);
		area_.queue_draw();
	}

	void populate_insert_list(const String& query)
	{
		std::vector<Gtk::Widget*> children = insert_list_.get_children();
		for (size_t i = 0; i < children.size(); ++i) {
			insert_list_.remove(*children[i]);
			delete children[i];
		}
		filtered_catalog_.clear();

		const String q = to_lower_ascii(query);
		const std::vector<NodeCatalogEntry> all = NodeViewModel::node_catalog();
		for (size_t i = 0; i < all.size(); ++i) {
			const String hay = to_lower_ascii(all[i].label + " " + all[i].category + " " + all[i].type + " " + all[i].effect_type);
			if (!q.empty() && hay.find(q) == String::npos)
				continue;
			filtered_catalog_.push_back(all[i]);
			Gtk::Box* row_box = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
			row_box->set_margin_start(6);
			row_box->set_margin_end(6);
			row_box->set_margin_top(3);
			row_box->set_margin_bottom(3);
			Gtk::Label* lbl = Gtk::manage(new Gtk::Label(all[i].label));
			lbl->set_halign(Gtk::ALIGN_START);
			Gtk::Label* cat = Gtk::manage(new Gtk::Label(all[i].category));
			cat->set_opacity(0.6);
			row_box->pack_start(*lbl, true, true, 0);
			row_box->pack_end(*cat, false, false, 0);
			insert_list_.append(*row_box);
		}
		insert_list_.show_all();
		if (Gtk::ListBoxRow* first = insert_list_.get_row_at_index(0))
			insert_list_.select_row(*first);
	}

	void open_quick_insert(double wx, double wy, Gtk::Widget& anchor)
	{
		if (!model_.get_active_layer())
			return;
		pending_insert_wx_ = wx;
		pending_insert_wy_ = wy;
		insert_popover_.set_relative_to(anchor);
		insert_search_.set_text("");
		populate_insert_list("");
		insert_popover_.popup();
		insert_search_.grab_focus();
	}

	void commit_quick_insert(int index)
	{
		if (index < 0 || index >= static_cast<int>(filtered_catalog_.size()))
			return;
		const NodeCatalogEntry& e = filtered_catalog_[index];
		const String new_id = model_.add_node(
			e.type, e.default_name, pending_insert_wx_, pending_insert_wy_, e.effect_type );
		insert_popover_.popdown();
		if (!new_id.empty()) {
			selected_items_.clear();
			selected_items_.insert(new_id);
			selected_wire_idx_ = -1;
			refresh_scene();
		}
	}

	void action_group_selected()
	{
		std::vector<String> ids;
		for (auto it = selected_items_.begin(); it != selected_items_.end(); ++it) {
			const NodeViewItem* item = scene_.find_item(*it);
			if (item && !item->is_group_box && !item->is_port_bar)
				ids.push_back(item->id);
		}
		if (ids.empty())
			return;

		// Pick a clean unique group name
		const std::vector<String> existing = model_.graph().list_groups();
		String gname = "Group-G";
		for (int i = 1; i < 1000; ++i) {
			const String cand = (i == 1) ? "Group-G" : ("Group_" + std::to_string(i) + "-G");
			const String full = model_.current_group().empty() ? cand : (model_.current_group() + "/" + cand);
			if (std::find(existing.begin(), existing.end(), full) == existing.end()) {
				gname = cand;
				break;
			}
		}

		if (model_.group_selection(ids, gname)) {
			selected_items_.clear();
			refresh_scene();
		}
	}

	void action_ungroup_selected()
	{
		for (auto it = selected_items_.begin(); it != selected_items_.end(); ++it) {
			const NodeViewItem* item = scene_.find_item(*it);
			if (item && item->is_group_box) {
				if (model_.ungroup(item->group_path)) {
					selected_items_.clear();
					refresh_scene();
				}
				return;
			}
		}
		if (!model_.current_group().empty()) {
			if (model_.ungroup(model_.current_group())) {
				selected_items_.clear();
				refresh_scene();
			}
		}
	}

	void action_delete_selected()
	{
		if (selected_wire_idx_ >= 0 && selected_wire_idx_ < static_cast<int>(scene_.wires.size())) {
			const LullabyGraphLink link = scene_.wires[selected_wire_idx_].orig_link;
			selected_wire_idx_ = -1;
			if (model_.disconnect_link(link))
				refresh_scene();
			return;
		}
		std::vector<String> ids;
		for (auto it = selected_items_.begin(); it != selected_items_.end(); ++it) {
			const NodeViewItem* item = scene_.find_item(*it);
			if (item && !item->is_group_box && !item->is_port_bar)
				ids.push_back(item->id);
		}
		if (!ids.empty() && model_.remove_nodes(ids)) {
			selected_items_.clear();
			refresh_scene();
		}
	}

	void sync_studio_layer_selection(const String& node_id)
	{
		if (!canvas_view_)
			return;
		Layer::Handle layer = model_.find_layer_for_node(node_id);
		if (layer && canvas_view_->get_selection_manager())
			canvas_view_->get_selection_manager()->set_selected_layer(layer);
	}

	void show_context_menu(GdkEventButton* ev, double wx, double wy)
	{
		if (active_menu_) {
			delete active_menu_;
			active_menu_ = nullptr;
		}
		active_menu_ = new Gtk::Menu();

		const NodeViewItem* item = hit_item(wx, wy);
		if (item && item->is_group_box) {
			const String gpath = item->group_path;
			Gtk::MenuItem* mi_enter = Gtk::manage(new Gtk::MenuItem(_("Enter Group")));
			mi_enter->signal_activate().connect([this, gpath]() {
				if (model_.enter_group(gpath)) {
					selected_items_.clear();
					refresh_scene();
					fit_view();
				}
			});
			active_menu_->append(*mi_enter);

			Gtk::MenuItem* mi_ungroup = Gtk::manage(new Gtk::MenuItem(_("Ungroup")));
			mi_ungroup->signal_activate().connect([this, gpath]() {
				if (model_.ungroup(gpath)) {
					selected_items_.clear();
					refresh_scene();
				}
			});
			active_menu_->append(*mi_ungroup);
		} else if (item && !item->is_port_bar) {
			const String nid = item->id;
			const String ntype = item->type;

			Gtk::MenuItem* mi_en = Gtk::manage(new Gtk::MenuItem(
				item->enabled ? _("Disable Node (D)") : _("Enable Node (D)") ));
			mi_en->signal_activate().connect([this, nid]() {
				if (model_.toggle_node_enabled(nid))
					refresh_scene();
			});
			active_menu_->append(*mi_en);

			if (ntype == "composite") {
				Gtk::MenuItem* mi_mode = Gtk::manage(new Gtk::MenuItem(_("Toggle Pass-Through / Bitmap")));
				mi_mode->signal_activate().connect([this, nid]() {
					if (model_.toggle_composite_mode(nid))
						refresh_scene();
				});
				active_menu_->append(*mi_mode);
			}
			if (ntype == "cutter") {
				Gtk::MenuItem* mi_inv = Gtk::manage(new Gtk::MenuItem(_("Toggle Inverted Matte")));
				mi_inv->signal_activate().connect([this, nid]() {
					if (model_.toggle_cutter_inverted(nid))
						refresh_scene();
				});
				active_menu_->append(*mi_inv);
			}
			if (ntype == "drawing" || ntype == "peg") {
				const std::vector<String> child_layers = model_.available_child_layers();
				if (!child_layers.empty()) {
					Gtk::MenuItem* mi_bind = Gtk::manage(new Gtk::MenuItem(_("Bind to Child Layer")));
					Gtk::Menu* sub = Gtk::manage(new Gtk::Menu());
					for (size_t i = 0; i < child_layers.size(); ++i) {
						const String ldesc = child_layers[i];
						Gtk::MenuItem* li = Gtk::manage(new Gtk::MenuItem(ldesc));
						li->signal_activate().connect([this, nid, ldesc]() {
							if (model_.bind_node_layer(nid, ldesc))
								refresh_scene();
						});
						sub->append(*li);
					}
					mi_bind->set_submenu(*sub);
					active_menu_->append(*mi_bind);
				}
			}

			Gtk::MenuItem* mi_out = Gtk::manage(new Gtk::MenuItem(_("Set as Display Output")));
			mi_out->signal_activate().connect([this, nid]() {
				if (model_.set_output_node(nid))
					refresh_scene();
			});
			active_menu_->append(*mi_out);

			active_menu_->append(*Gtk::manage(new Gtk::SeparatorMenuItem()));

			Gtk::MenuItem* mi_grp = Gtk::manage(new Gtk::MenuItem(_("Group Selected (Ctrl+G)")));
			mi_grp->signal_activate().connect([this]() { action_group_selected(); });
			active_menu_->append(*mi_grp);

			Gtk::MenuItem* mi_del = Gtk::manage(new Gtk::MenuItem(_("Delete Node (Del)")));
			mi_del->signal_activate().connect([this, nid]() {
				std::vector<String> ids(1, nid);
				if (model_.remove_nodes(ids)) {
					selected_items_.erase(nid);
					refresh_scene();
				}
			});
			active_menu_->append(*mi_del);
		} else {
			const int widx = hit_wire(wx, wy);
			if (widx >= 0) {
				const NodeViewWire wire = scene_.wires[widx];
				const LullabyGraphNode* dst_node = model_.graph().find_node(wire.orig_link.to);
				if (dst_node && dst_node->type == "composite" && wire.orig_link.kind == "image") {
					const int port = wire.orig_link.to_port;
					const String cid = dst_node->id;
					Gtk::MenuItem* mi_left = Gtk::manage(new Gtk::MenuItem(_("Move Port Left (Back)")));
					mi_left->set_sensitive(port > 0);
					mi_left->signal_activate().connect([this, cid, port]() {
						if (model_.reorder_composite_input(cid, port, port - 1))
							refresh_scene();
					});
					active_menu_->append(*mi_left);

					Gtk::MenuItem* mi_right = Gtk::manage(new Gtk::MenuItem(_("Move Port Right (Front)")));
					mi_right->signal_activate().connect([this, cid, port]() {
						if (model_.reorder_composite_input(cid, port, port + 1))
							refresh_scene();
					});
					active_menu_->append(*mi_right);
					active_menu_->append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
				}
				Gtk::MenuItem* mi_disc = Gtk::manage(new Gtk::MenuItem(_("Disconnect Wire")));
				mi_disc->signal_activate().connect([this, wire]() {
					if (model_.disconnect_link(wire.orig_link)) {
						selected_wire_idx_ = -1;
						refresh_scene();
					}
				});
				active_menu_->append(*mi_disc);
			} else if (model_.get_active_layer()) {
				const std::vector<NodeCatalogEntry> cat = NodeViewModel::node_catalog();
				for (size_t i = 0; i < cat.size(); ++i) {
					const NodeCatalogEntry entry = cat[i];
					Gtk::MenuItem* mi = Gtk::manage(new Gtk::MenuItem(_("Add ") + entry.label));
					mi->signal_activate().connect([this, entry, wx, wy]() {
						const String nid = model_.add_node(entry.type, entry.default_name, wx, wy, entry.effect_type);
						if (!nid.empty()) {
							selected_items_.clear();
							selected_items_.insert(nid);
							refresh_scene();
						}
					});
					active_menu_->append(*mi);
				}
				active_menu_->append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
				Gtk::MenuItem* mi_layout = Gtk::manage(new Gtk::MenuItem(_("Auto Layout")));
				mi_layout->signal_activate().connect([this]() {
					if (model_.auto_layout_current_group()) {
						refresh_scene();
						fit_view();
					}
				});
				active_menu_->append(*mi_layout);
			}
		}

		active_menu_->show_all();
		active_menu_->popup_at_pointer(reinterpret_cast<const GdkEvent*>(ev));
	}

	// Drawing
	bool on_draw_canvas(const Cairo::RefPtr<Cairo::Context>& cr)
	{
		const int w = area_.get_allocated_width();
		const int h = area_.get_allocated_height();

		// Background
		cr->set_source_rgb(0.106, 0.122, 0.149);
		cr->rectangle(0, 0, w, h);
		cr->fill();

		// Adaptive dot grid
		const double step_w = 40.0;
		const double step_s = step_w * zoom_;
		if (step_s >= 10.0) {
			double wx0, wy0, wx1, wy1;
			screen_to_world(0, 0, wx0, wy0);
			screen_to_world(w, h, wx1, wy1);
			const double gx0 = std::floor(wx0 / step_w) * step_w;
			const double gy0 = std::floor(wy0 / step_w) * step_w;
			cr->set_source_rgba(1.0, 1.0, 1.0, 0.08);
			for (double gy = gy0; gy <= wy1; gy += step_w) {
				for (double gx = gx0; gx <= wx1; gx += step_w) {
					double sx, sy;
					world_to_screen(gx, gy, sx, sy);
					cr->rectangle(sx - 1.0, sy - 1.0, 2.0, 2.0);
				}
			}
			cr->fill();
		}

		if (!model_.get_active_layer()) {
			cr->set_source_rgba(0.85, 0.89, 0.93, 0.65);
			cr->select_font_face("Sans", Cairo::FONT_SLANT_NORMAL, Cairo::FONT_WEIGHT_NORMAL);
			cr->set_font_size(14.0);
			const String msg = _("Click '+ New Graph' to create a Harmony-style Node View network");
			Cairo::TextExtents ext;
			cr->get_text_extents(msg, ext);
			cr->move_to((w - ext.width) * 0.5, h * 0.5);
			cr->show_text(msg);
			return true;
		}

		cr->save();
		cr->translate(w * 0.5, h * 0.5);
		cr->scale(zoom_, zoom_);
		cr->translate(pan_x_, pan_y_);

		// 1. Draw wires
		for (size_t i = 0; i < scene_.wires.size(); ++i) {
			const NodeViewWire& wire = scene_.wires[i];
			const NodeViewItem* src = scene_.find_item(wire.src_item_id);
			const NodeViewItem* dst = scene_.find_item(wire.dst_item_id);
			if (!src || !dst)
				continue;

			double x0, y0, x3, y3;
			find_port_pos(*src, true, wire.kind, wire.src_port, x0, y0);
			find_port_pos(*dst, false, wire.kind, wire.dst_port, x3, y3);
			const double dy = std::max(38.0, std::fabs(y3 - y0) * 0.48);

			const bool is_sel = (static_cast<int>(i) == selected_wire_idx_);
			if (is_sel)
				cr->set_source_rgb(0.98, 0.78, 0.30);
			else if (wire.kind == "transform")
				cr->set_source_rgba(0.36, 0.80, 0.58, 0.92);
			else
				cr->set_source_rgba(0.45, 0.72, 0.92, 0.92);

			cr->set_line_width(is_sel ? 3.2 : 2.2);
			if (wire.crosses_group_boundary) {
				std::vector<double> dash;
				dash.push_back(7.0);
				dash.push_back(4.0);
				cr->set_dash(dash, 0.0);
			} else {
				cr->unset_dash();
			}
			cr->move_to(x0, y0);
			cr->curve_to(x0, y0 + dy, x3, y3 - dy, x3, y3);
			cr->stroke();
		}
		cr->unset_dash();

		// Live rubber-band wire while dragging
		if (drag_mode_ == DRAG_WIRE) {
			double cur_wx, cur_wy;
			screen_to_world(drag_cur_sx_, drag_cur_sy_, cur_wx, cur_wy);
			const double x0 = drag_port_.is_output ? drag_port_.wx : cur_wx;
			const double y0 = drag_port_.is_output ? drag_port_.wy : cur_wy;
			const double x3 = drag_port_.is_output ? cur_wx : drag_port_.wx;
			const double y3 = drag_port_.is_output ? cur_wy : drag_port_.wy;
			const double dy = std::max(35.0, std::fabs(y3 - y0) * 0.5);
			if (drag_port_.kind == "transform")
				cr->set_source_rgba(0.40, 0.90, 0.62, 0.95);
			else
				cr->set_source_rgba(0.50, 0.80, 1.0, 0.95);
			cr->set_line_width(2.6);
			cr->move_to(x0, y0);
			cr->curve_to(x0, y0 + dy, x3, y3 - dy, x3, y3);
			cr->stroke();
		}

		// 2. Draw nodes, group boxes & multi-port bars
		cr->select_font_face("Sans", Cairo::FONT_SLANT_NORMAL, Cairo::FONT_WEIGHT_BOLD);
		for (size_t i = 0; i < scene_.items.size(); ++i) {
			const NodeViewItem& it = scene_.items[i];
			const double x = it.x - it.width * 0.5;
			const double y = it.y - it.height * 0.5;
			const bool is_sel = (selected_items_.find(it.id) != selected_items_.end());

			double ar, ag, ab;
			item_accent_color(it.type, ar, ag, ab);

			// Drop shadow
			cr->set_source_rgba(0.0, 0.0, 0.0, 0.35);
			if (it.type == "composite")
				composite_trapezoid(cr, x + 3, y + 4, it.width, it.height);
			else
				rounded_rect(cr, x + 3, y + 4, it.width, it.height, 7.0);
			cr->fill();

			// Body fill
			const double alpha_body = it.enabled ? 0.96 : 0.45;
			cr->set_source_rgba(0.16, 0.19, 0.23, alpha_body);
			if (it.type == "composite")
				composite_trapezoid(cr, x, y, it.width, it.height);
			else
				rounded_rect(cr, x, y, it.width, it.height, 7.0);
			cr->fill_preserve();

			// Border
			if (is_sel) {
				cr->set_source_rgb(0.95, 0.78, 0.32);
				cr->set_line_width(2.4);
			} else if (it.is_output) {
				cr->set_source_rgb(0.92, 0.42, 0.44);
				cr->set_line_width(2.0);
			} else {
				cr->set_source_rgba(ar, ag, ab, it.enabled ? 0.85 : 0.35);
				cr->set_line_width(1.5);
			}
			cr->stroke();

			// Left accent stripe (for non-composite cards)
			if (it.type != "composite") {
				cr->set_source_rgba(ar, ag, ab, it.enabled ? 0.95 : 0.35);
				rounded_rect(cr, x + 2, y + 4, 6.0, it.height - 8.0, 3.0);
				cr->fill();
			}

			// Title & sublabel
			cr->set_source_rgba(0.95, 0.96, 0.98, it.enabled ? 1.0 : 0.5);
			cr->select_font_face("Sans", Cairo::FONT_SLANT_NORMAL, Cairo::FONT_WEIGHT_BOLD);
			cr->set_font_size(12.0);
			Cairo::TextExtents te;
			cr->get_text_extents(it.label, te);
			const double text_x = (it.type == "composite" || it.is_port_bar)
				? (it.x - te.width * 0.5)
				: (x + 15.0);
			cr->move_to(text_x, y + (it.sublabel.empty() ? (it.height * 0.5 + 4.0) : 20.0));
			cr->show_text(it.label);

			if (!it.sublabel.empty()) {
				cr->set_source_rgba(0.75, 0.80, 0.86, it.enabled ? 0.82 : 0.40);
				cr->select_font_face("Sans", Cairo::FONT_SLANT_NORMAL, Cairo::FONT_WEIGHT_NORMAL);
				cr->set_font_size(9.5);
				Cairo::TextExtents se;
				cr->get_text_extents(it.sublabel, se);
				const double sub_x = (it.type == "composite" || it.is_port_bar)
					? (it.x - se.width * 0.5)
					: (x + 15.0);
				cr->move_to(sub_x, y + it.height - 10.0);
				cr->show_text(it.sublabel);
			}

			// Ports
			std::vector<PortHit> ports;
			get_item_ports(it, ports);
			for (size_t k = 0; k < ports.size(); ++k) {
				const PortHit& p = ports[k];
				if (p.kind == "transform")
					cr->set_source_rgb(0.32, 0.80, 0.55);
				else if ((it.type == "cutter" || (it.type == "effect" && it.image_in_count == 2))
				      && !p.is_output && p.port_index == 1)
					cr->set_source_rgb(0.90, 0.59, 0.77); // Matte port in Lullaby pink
				else
					cr->set_source_rgb(0.45, 0.74, 0.95);

				cr->begin_new_sub_path();
				cr->arc(p.wx, p.wy, kPortRadius, 0.0, 2.0 * 3.14159265358979323846);
				cr->fill_preserve();
				cr->set_source_rgb(0.08, 0.10, 0.12);
				cr->set_line_width(1.4);
				cr->stroke();
			}
		}

		cr->restore();

		// Marquee selection box (screen coordinates)
		if (drag_mode_ == DRAG_MARQUEE) {
			const double mx0 = std::min(drag_start_sx_, drag_cur_sx_);
			const double my0 = std::min(drag_start_sy_, drag_cur_sy_);
			const double mw = std::fabs(drag_cur_sx_ - drag_start_sx_);
			const double mh = std::fabs(drag_cur_sy_ - drag_start_sy_);
			cr->set_source_rgba(0.45, 0.65, 0.70, 0.22);
			cr->rectangle(mx0, my0, mw, mh);
			cr->fill_preserve();
			cr->set_source_rgba(0.45, 0.65, 0.70, 0.85);
			cr->set_line_width(1.2);
			cr->stroke();
		}

		return true;
	}

	bool on_button_press(GdkEventButton* ev)
	{
		area_.grab_focus();
		double wx, wy;
		screen_to_world(ev->x, ev->y, wx, wy);

		if (ev->button == 3) {
			show_context_menu(ev, wx, wy);
			return true;
		}

		if (ev->button == 2 || (ev->button == 1 && space_pressed_)) {
			drag_mode_ = DRAG_PAN;
			drag_start_sx_ = ev->x;
			drag_start_sy_ = ev->y;
			pan_start_x_ = pan_x_;
			pan_start_y_ = pan_y_;
			return true;
		}

		if (ev->button != 1)
			return false;

		// Double-click a Group box to enter it
		if (ev->type == GDK_2BUTTON_PRESS) {
			if (const NodeViewItem* it = hit_item(wx, wy)) {
				if (it->is_group_box && model_.enter_group(it->group_path)) {
					selected_items_.clear();
					selected_wire_idx_ = -1;
					refresh_scene();
					fit_view();
					return true;
				}
			}
		}

		// 1. Port hit -> start wire drag
		PortHit ph;
		if (hit_port(wx, wy, ph)) {
			const NodeViewItem* owner = scene_.find_item(ph.item_id);
			if (owner && !owner->is_group_box && !owner->is_port_bar) {
				drag_mode_ = DRAG_WIRE;
				drag_port_ = ph;
				drag_cur_sx_ = ev->x;
				drag_cur_sy_ = ev->y;
				area_.queue_draw();
				return true;
			}
		}

		// 2. Item hit -> select & begin node drag
		if (const NodeViewItem* it = hit_item(wx, wy)) {
			const bool shift = (ev->state & GDK_SHIFT_MASK) != 0;
			selected_wire_idx_ = -1;
			if (shift) {
				if (selected_items_.count(it->id))
					selected_items_.erase(it->id);
				else
					selected_items_.insert(it->id);
			} else if (!selected_items_.count(it->id)) {
				selected_items_.clear();
				selected_items_.insert(it->id);
			}

			if (!it->is_group_box && !it->is_port_bar) {
				sync_studio_layer_selection(it->id);
				drag_mode_ = DRAG_NODES;
				drag_start_sx_ = ev->x;
				drag_start_sy_ = ev->y;
				drag_node_origins_.clear();
				for (auto s = selected_items_.begin(); s != selected_items_.end(); ++s) {
					if (const NodeViewItem* si = scene_.find_item(*s)) {
						if (!si->is_group_box && !si->is_port_bar)
							drag_node_origins_[si->id] = Point(si->x, si->y);
					}
				}
			}
			update_selection_buttons();
			area_.queue_draw();
			return true;
		}

		// 3. Wire hit -> select wire
		const int widx = hit_wire(wx, wy);
		if (widx >= 0) {
			selected_items_.clear();
			selected_wire_idx_ = widx;
			update_selection_buttons();
			area_.queue_draw();
			return true;
		}

		// 4. Empty space -> marquee select
		selected_wire_idx_ = -1;
		if (!(ev->state & GDK_SHIFT_MASK))
			selected_items_.clear();
		drag_mode_ = DRAG_MARQUEE;
		drag_start_sx_ = ev->x;
		drag_start_sy_ = ev->y;
		drag_cur_sx_ = ev->x;
		drag_cur_sy_ = ev->y;
		update_selection_buttons();
		area_.queue_draw();
		return true;
	}

	bool on_motion(GdkEventMotion* ev)
	{
		drag_cur_sx_ = ev->x;
		drag_cur_sy_ = ev->y;

		if (drag_mode_ == DRAG_PAN) {
			pan_x_ = pan_start_x_ + (ev->x - drag_start_sx_) / zoom_;
			pan_y_ = pan_start_y_ + (ev->y - drag_start_sy_) / zoom_;
			area_.queue_draw();
			return true;
		}
		if (drag_mode_ == DRAG_NODES) {
			const double dx = (ev->x - drag_start_sx_) / zoom_;
			const double dy = (ev->y - drag_start_sy_) / zoom_;
			for (size_t i = 0; i < scene_.items.size(); ++i) {
				auto it = drag_node_origins_.find(scene_.items[i].id);
				if (it != drag_node_origins_.end()) {
					scene_.items[i].x = it->second[0] + dx;
					scene_.items[i].y = it->second[1] + dy;
				}
			}
			area_.queue_draw();
			return true;
		}
		if (drag_mode_ == DRAG_WIRE || drag_mode_ == DRAG_MARQUEE) {
			area_.queue_draw();
			return true;
		}
		return false;
	}

	bool on_button_release(GdkEventButton* ev)
	{
		if (drag_mode_ == DRAG_NODES) {
			std::map<String, Point> moved;
			for (size_t i = 0; i < scene_.items.size(); ++i) {
				if (drag_node_origins_.count(scene_.items[i].id))
					moved[scene_.items[i].id] = Point(scene_.items[i].x, scene_.items[i].y);
			}
			drag_mode_ = DRAG_NONE;
			drag_node_origins_.clear();
			if (model_.move_nodes(moved))
				refresh_scene();
			return true;
		}

		if (drag_mode_ == DRAG_WIRE) {
			double wx, wy;
			screen_to_world(ev->x, ev->y, wx, wy);
			PortHit target;
			if (hit_port(wx, wy, target) && target.is_output != drag_port_.is_output && target.kind == drag_port_.kind) {
				const PortHit& src_p = drag_port_.is_output ? drag_port_ : target;
				const PortHit& dst_p = drag_port_.is_output ? target : drag_port_;
				if (model_.connect_ports(src_p.item_id, src_p.port_index, dst_p.item_id, dst_p.port_index, src_p.kind))
					refresh_scene();
			}
			drag_mode_ = DRAG_NONE;
			area_.queue_draw();
			return true;
		}

		if (drag_mode_ == DRAG_MARQUEE) {
			double wx0, wy0, wx1, wy1;
			screen_to_world(std::min(drag_start_sx_, ev->x), std::min(drag_start_sy_, ev->y), wx0, wy0);
			screen_to_world(std::max(drag_start_sx_, ev->x), std::max(drag_start_sy_, ev->y), wx1, wy1);
			for (size_t i = 0; i < scene_.items.size(); ++i) {
				const NodeViewItem& it = scene_.items[i];
				if (it.is_port_bar)
					continue;
				if (it.x >= wx0 && it.x <= wx1 && it.y >= wy0 && it.y <= wy1)
					selected_items_.insert(it.id);
			}
			drag_mode_ = DRAG_NONE;
			update_selection_buttons();
			area_.queue_draw();
			return true;
		}

		drag_mode_ = DRAG_NONE;
		return false;
	}

	bool on_scroll(GdkEventScroll* ev)
	{
		double wx_before, wy_before;
		screen_to_world(ev->x, ev->y, wx_before, wy_before);

		double factor = 1.0;
		if (ev->direction == GDK_SCROLL_UP)
			factor = 1.12;
		else if (ev->direction == GDK_SCROLL_DOWN)
			factor = 1.0 / 1.12;
		else if (ev->direction == GDK_SCROLL_SMOOTH && ev->delta_y != 0.0)
			factor = std::pow(1.10, -ev->delta_y);

		zoom_ = std::max(0.2, std::min(3.0, zoom_ * factor));

		double wx_after, wy_after;
		screen_to_world(ev->x, ev->y, wx_after, wy_after);
		pan_x_ += (wx_after - wx_before);
		pan_y_ += (wy_after - wy_before);
		area_.queue_draw();
		return true;
	}

	bool on_key_press(GdkEventKey* ev)
	{
		if (ev->keyval == GDK_KEY_space) {
			space_pressed_ = true;
			return true;
		}
		const bool accel = (ev->state & (GDK_CONTROL_MASK | GDK_META_MASK)) != 0;
		const bool shift = (ev->state & GDK_SHIFT_MASK) != 0;

		if (ev->keyval == GDK_KEY_f || ev->keyval == GDK_KEY_F) {
			fit_view();
			return true;
		}
		if (ev->keyval == GDK_KEY_Return || ev->keyval == GDK_KEY_KP_Enter) {
			double wx, wy;
			screen_to_world(area_.get_allocated_width() * 0.5, area_.get_allocated_height() * 0.5, wx, wy);
			open_quick_insert(wx, wy, btn_add_node_);
			return true;
		}
		if (accel && (ev->keyval == GDK_KEY_g || ev->keyval == GDK_KEY_G)) {
			if (shift)
				action_ungroup_selected();
			else
				action_group_selected();
			return true;
		}
		if (ev->keyval == GDK_KEY_d || ev->keyval == GDK_KEY_D) {
			bool changed = false;
			for (auto it = selected_items_.begin(); it != selected_items_.end(); ++it) {
				if (model_.toggle_node_enabled(*it))
					changed = true;
			}
			if (changed)
				refresh_scene();
			return true;
		}
		if (ev->keyval == GDK_KEY_Delete) {
			action_delete_selected();
			return true;
		}
		if (ev->keyval == GDK_KEY_BackSpace) {
			if (!selected_items_.empty() || selected_wire_idx_ >= 0) {
				action_delete_selected();
			} else if (model_.exit_group()) {
				refresh_scene();
				fit_view();
			}
			return true;
		}
		return false;
	}

	bool on_key_release(GdkEventKey* ev)
	{
		if (ev->keyval == GDK_KEY_space) {
			space_pressed_ = false;
			return true;
		}
		return false;
	}

public:
	explicit NodeViewPanelWidget(etl::loose_handle<CanvasView> cv):
		Gtk::Box(Gtk::ORIENTATION_VERTICAL, 0),
		canvas_view_(cv),
		model_(cv ? etl::loose_handle<CanvasInterface>(cv->canvas_interface()) : etl::loose_handle<CanvasInterface>()),
		updating_layer_combo_(false),
		toolbar_(Gtk::ORIENTATION_HORIZONTAL, 4),
		btn_new_graph_(_("+ New Graph")),
		btn_from_stack_(_("Stack → Nodes")),
		btn_to_stack_(_("Nodes → Stack")),
		btn_add_node_(_("+ Add Node")),
		btn_group_(_("Group")),
		btn_ungroup_(_("Ungroup")),
		btn_auto_layout_(_("Auto Layout")),
		btn_fit_(_("Fit")),
		crumb_bar_(Gtk::ORIENTATION_HORIZONTAL, 4),
		btn_up_("↑"),
		crumb_buttons_box_(Gtk::ORIENTATION_HORIZONTAL, 2),
		insert_box_(Gtk::ORIENTATION_VERTICAL, 4),
		pending_insert_wx_(0.0),
		pending_insert_wy_(0.0),
		pan_x_(0.0),
		pan_y_(0.0),
		zoom_(1.0),
		first_fit_done_(false),
		selected_wire_idx_(-1),
		drag_mode_(DRAG_NONE),
		drag_start_sx_(0.0),
		drag_start_sy_(0.0),
		drag_cur_sx_(0.0),
		drag_cur_sy_(0.0),
		pan_start_x_(0.0),
		pan_start_y_(0.0),
		space_pressed_(false),
		active_menu_(nullptr)
	{
		// Toolbar
		toolbar_.set_margin_start(4);
		toolbar_.set_margin_end(4);
		toolbar_.set_margin_top(4);
		toolbar_.set_margin_bottom(2);

		layer_combo_.set_tooltip_text(_("Select Node Graph layer in this canvas"));
		btn_new_graph_.set_tooltip_text(_("Create a new Harmony-style Node Graph layer"));
		btn_from_stack_.set_tooltip_text(_("Convert the current layer stack into a Node View graph (Ctrl+Z undoable)"));
		btn_to_stack_.set_tooltip_text(_("Flatten the active Node Graph back into classic stack layers (Ctrl+Z undoable)"));
		btn_add_node_.set_tooltip_text(_("Insert a node (Enter)"));
		btn_group_.set_tooltip_text(_("Group selected nodes (Ctrl+G)"));
		btn_ungroup_.set_tooltip_text(_("Ungroup selected or current group (Ctrl+Shift+G)"));
		btn_auto_layout_.set_tooltip_text(_("Automatically arrange nodes top-to-bottom"));
		btn_fit_.set_tooltip_text(_("Fit all nodes in view (F)"));

		toolbar_.pack_start(layer_combo_, false, false, 0);
		toolbar_.pack_start(btn_new_graph_, false, false, 0);
		toolbar_.pack_start(btn_from_stack_, false, false, 0);
		toolbar_.pack_start(btn_to_stack_, false, false, 0);
		toolbar_.pack_start(btn_add_node_, false, false, 0);
		toolbar_.pack_start(btn_group_, false, false, 0);
		toolbar_.pack_start(btn_ungroup_, false, false, 0);
		toolbar_.pack_end(btn_fit_, false, false, 0);
		toolbar_.pack_end(btn_auto_layout_, false, false, 0);
		pack_start(toolbar_, false, false, 0);

		// Breadcrumb bar
		crumb_bar_.set_margin_start(4);
		crumb_bar_.set_margin_end(6);
		crumb_bar_.set_margin_bottom(2);
		btn_up_.set_relief(Gtk::RELIEF_NONE);
		btn_up_.set_tooltip_text(_("Exit current group (Backspace)"));
		status_label_.set_opacity(0.75);
		crumb_bar_.pack_start(btn_up_, false, false, 0);
		crumb_bar_.pack_start(crumb_buttons_box_, false, false, 0);
		crumb_bar_.pack_end(status_label_, false, false, 0);
		pack_start(crumb_bar_, false, false, 0);

		// Quick-Insert Popover
		insert_box_.set_margin_start(6);
		insert_box_.set_margin_end(6);
		insert_box_.set_margin_top(6);
		insert_box_.set_margin_bottom(6);
		insert_search_.set_placeholder_text(_("Search node (Peg, Drawing, Cutter, Blur...)"));
		insert_scroll_.set_min_content_width(240);
		insert_scroll_.set_min_content_height(220);
		insert_scroll_.set_policy(Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
		insert_scroll_.add(insert_list_);
		insert_box_.pack_start(insert_search_, false, false, 0);
		insert_box_.pack_start(insert_scroll_, true, true, 0);
		insert_popover_.add(insert_box_);
		insert_box_.show_all();

		insert_search_.signal_changed().connect([this]() {
			populate_insert_list(insert_search_.get_text());
		});
		insert_search_.signal_activate().connect([this]() {
			if (Gtk::ListBoxRow* row = insert_list_.get_selected_row())
				commit_quick_insert(row->get_index());
		});
		insert_list_.signal_row_activated().connect([this](Gtk::ListBoxRow* row) {
			if (row)
				commit_quick_insert(row->get_index());
		});

		// DrawingArea
		area_.set_can_focus(true);
		area_.add_events(
			Gdk::BUTTON_PRESS_MASK | Gdk::BUTTON_RELEASE_MASK |
			Gdk::POINTER_MOTION_MASK | Gdk::SCROLL_MASK | Gdk::SMOOTH_SCROLL_MASK |
			Gdk::KEY_PRESS_MASK | Gdk::KEY_RELEASE_MASK );
		area_.signal_draw().connect(sigc::mem_fun(*this, &NodeViewPanelWidget::on_draw_canvas));
		area_.signal_button_press_event().connect(sigc::mem_fun(*this, &NodeViewPanelWidget::on_button_press));
		area_.signal_button_release_event().connect(sigc::mem_fun(*this, &NodeViewPanelWidget::on_button_release));
		area_.signal_motion_notify_event().connect(sigc::mem_fun(*this, &NodeViewPanelWidget::on_motion));
		area_.signal_scroll_event().connect(sigc::mem_fun(*this, &NodeViewPanelWidget::on_scroll));
		area_.signal_key_press_event().connect(sigc::mem_fun(*this, &NodeViewPanelWidget::on_key_press));
		area_.signal_key_release_event().connect(sigc::mem_fun(*this, &NodeViewPanelWidget::on_key_release));
		pack_start(area_, true, true, 0);

		// Button signals
		layer_combo_.signal_changed().connect([this]() {
			if (updating_layer_combo_)
				return;
			const int idx = layer_combo_.get_active_row_number();
			if (idx >= 0 && idx < static_cast<int>(graph_layers_.size())) {
				model_.set_active_layer(graph_layers_[idx]);
				selected_items_.clear();
				selected_wire_idx_ = -1;
				first_fit_done_ = false;
				refresh_scene();
			}
		});
		btn_new_graph_.signal_clicked().connect([this]() {
			Layer::Handle created = model_.create_node_graph_layer(_("Node Graph"));
			if (created) {
				refresh_layer_combo();
				first_fit_done_ = false;
				refresh_scene();
			}
		});
		btn_from_stack_.signal_clicked().connect([this]() {
			Layer::Handle converted = model_.convert_stack_to_node_graph(_("Node Graph"));
			if (converted) {
				refresh_layer_combo();
				first_fit_done_ = false;
				refresh_scene();
			}
		});
		btn_to_stack_.signal_clicked().connect([this]() {
			if (model_.flatten_node_graph_to_stack()) {
				selected_items_.clear();
				selected_wire_idx_ = -1;
				refresh_layer_combo();
				refresh_scene();
			}
		});
		btn_add_node_.signal_clicked().connect([this]() {
			double wx, wy;
			screen_to_world(area_.get_allocated_width() * 0.5, area_.get_allocated_height() * 0.5, wx, wy);
			open_quick_insert(wx, wy, btn_add_node_);
		});
		btn_group_.signal_clicked().connect([this]() { action_group_selected(); });
		btn_ungroup_.signal_clicked().connect([this]() { action_ungroup_selected(); });
		btn_auto_layout_.signal_clicked().connect([this]() {
			if (model_.auto_layout_current_group()) {
				refresh_scene();
				fit_view();
			}
		});
		btn_fit_.signal_clicked().connect([this]() { fit_view(); });
		btn_up_.signal_clicked().connect([this]() {
			if (model_.exit_group()) {
				selected_items_.clear();
				selected_wire_idx_ = -1;
				refresh_scene();
				fit_view();
			}
		});

		// Subscribe to CanvasInterface signals so Ctrl+Z / external edits sync immediately
		if (canvas_view_ && canvas_view_->canvas_interface()) {
			etl::loose_handle<CanvasInterface> ci = canvas_view_->canvas_interface();
			conn_param_changed_ = ci->signal_layer_param_changed().connect(
				[this](Layer::Handle layer, String param) {
					if (layer == model_.get_active_layer() && param == "graph_xml")
						refresh_scene();
				});
			conn_layer_inserted_ = ci->signal_layer_inserted().connect(
				[this](Layer::Handle, int) {
					refresh_layer_combo();
					refresh_scene();
				});
			conn_layer_removed_ = ci->signal_layer_removed().connect(
				[this](Layer::Handle) {
					refresh_layer_combo();
					refresh_scene();
				});
			conn_layer_desc_ = ci->signal_layer_new_description().connect(
				[this](Layer::Handle, String) {
					refresh_layer_combo();
				});
		}

		refresh_layer_combo();
		refresh_scene();
		show_all();
	}

	~NodeViewPanelWidget() override
	{
		conn_param_changed_.disconnect();
		conn_layer_inserted_.disconnect();
		conn_layer_removed_.disconnect();
		conn_layer_desc_.disconnect();
		if (active_menu_) {
			delete active_menu_;
			active_menu_ = nullptr;
		}
	}
};

} // namespace studio

Dock_NodeView::Dock_NodeView():
	Dock_CanvasSpecific("node_view", _("Node View"), "graphs_icon")
{
	set_name("node_view_panel");
	set_use_scrolled(false);
	get_style_context()->add_class("synfigstudio-efficient-workspace");
}

Dock_NodeView::~Dock_NodeView()
{
}

void
Dock_NodeView::init_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view)
{
	if (!canvas_view)
		return;
	NodeViewPanelWidget* panel = new NodeViewPanelWidget(canvas_view);
	canvas_view->set_ext_widget(get_name(), panel);
}

void
Dock_NodeView::changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view)
{
	if (canvas_view) {
		Gtk::Widget* panel = canvas_view->get_ext_widget(get_name());
		if (panel) {
			panel->show();
			add(*panel);
		}
	}
}
