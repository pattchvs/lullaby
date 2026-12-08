/* === L U L L A B Y ======================================================= */
/*!	\file docks/dock_valuegraph.cpp
**	\brief Interactive ValueNode Graph dock panel for riggers (T2.6).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**
**	This file is part of Lullaby (derived from Synfig Studio).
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

#include "dock_valuegraph.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include <gdk/gdkkeysyms.h>
#include <glibmm/main.h>
#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/comboboxtext.h>
#include <gtkmm/dialog.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/entry.h>
#include <gtkmm/label.h>
#include <gtkmm/menu.h>
#include <gtkmm/menuitem.h>
#include <gtkmm/searchentry.h>
#include <gtkmm/separatormenuitem.h>
#include <gtkmm/stylecontext.h>
#include <gtkmm/treeview.h>
#include <pangomm/layout.h>

#include <gui/canvasview.h>
#include <gui/localization.h>
#include <gui/smoothscroll.h>
#include <gui/timemodel.h>
#include <gui/trees/layerparamtreestore.h>
#include <gui/trees/layertree.h>
#include <synfig/general.h>
#include <synfig/type.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/selectionmanager.h>
#include <synfigapp/valuegraphmodel.h>

#endif

using namespace synfig;
using namespace synfigapp;
using namespace studio;

namespace {

template <typename T>
inline T clamp_v(T v, T lo, T hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

static std::string to_lower_ascii(const std::string& s)
{
	std::string out;
	out.reserve(s.size());
	for (size_t i = 0; i < s.size(); ++i)
		out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(s[i]))));
	return out;
}

struct RGB { double r, g, b; };

static RGB color_for_value_type(const Type* t)
{
	if (!t) return {0.68, 0.72, 0.78};
	if (*t == type_real)    return {0.45, 0.78, 0.85}; // cyan
	if (*t == type_vector)  return {0.40, 0.82, 0.56}; // emerald
	if (*t == type_angle)   return {0.93, 0.74, 0.34}; // amber
	if (*t == type_color)   return {0.90, 0.52, 0.77}; // pink/magenta
	if (*t == type_bool)    return {0.72, 0.56, 0.92}; // lavender
	if (*t == type_integer) return {0.46, 0.66, 0.95}; // sky
	if (*t == type_string)  return {0.92, 0.58, 0.45}; // coral
	if (*t == type_time)    return {0.60, 0.85, 0.75}; // mint
	return {0.74, 0.78, 0.84};
}

static RGB header_color_for_kind(ValueGraphNodeKind kind, bool is_exported)
{
	if (is_exported && kind != VG_NODE_LAYER)
		return {0.68, 0.52, 0.22}; // warm gold for exported library values
	switch (kind) {
	case VG_NODE_LAYER:          return {0.26, 0.42, 0.58};
	case VG_NODE_CONVERTER:      return {0.26, 0.52, 0.58};
	case VG_NODE_ANIMATED:       return {0.58, 0.32, 0.48};
	case VG_NODE_EXPORTED_CONST: return {0.68, 0.52, 0.22};
	}
	return {0.30, 0.36, 0.44};
}

static void draw_rounded_rect(
	const Cairo::RefPtr<Cairo::Context>& cr,
	double x, double y, double w, double h, double r )
{
	const double pi = 3.14159265358979323846;
	cr->begin_new_sub_path();
	cr->arc(x + w - r, y + r, r, -pi * 0.5, 0.0);
	cr->arc(x + w - r, y + h - r, r, 0.0, pi * 0.5);
	cr->arc(x + r, y + h - r, r, pi * 0.5, pi);
	cr->arc(x + r, y + r, r, pi, pi * 1.5);
	cr->close_path();
}

static void draw_rounded_top_rect(
	const Cairo::RefPtr<Cairo::Context>& cr,
	double x, double y, double w, double h, double r )
{
	const double pi = 3.14159265358979323846;
	cr->begin_new_sub_path();
	cr->arc(x + w - r, y + r, r, -pi * 0.5, 0.0);
	cr->line_to(x + w, y + h);
	cr->line_to(x, y + h);
	cr->arc(x + r, y + r, r, pi, pi * 1.5);
	cr->close_path();
}

static double dist_point_to_bezier(
	double px, double py,
	double x0, double y0,
	double cx1, double cy1,
	double cx2, double cy2,
	double x1, double y1 )
{
	const int steps = 16;
	double best = 1e9;
	double prev_x = x0, prev_y = y0;
	for (int i = 1; i <= steps; ++i) {
		const double t = static_cast<double>(i) / static_cast<double>(steps);
		const double u = 1.0 - t;
		const double bx = u*u*u*x0 + 3*u*u*t*cx1 + 3*u*t*t*cx2 + t*t*t*x1;
		const double by = u*u*u*y0 + 3*u*u*t*cy1 + 3*u*t*t*cy2 + t*t*t*y1;

		const double dx = bx - prev_x;
		const double dy = by - prev_y;
		const double len2 = dx*dx + dy*dy;
		double proj = (len2 > 1e-8) ? ((px - prev_x)*dx + (py - prev_y)*dy) / len2 : 0.0;
		proj = clamp_v(proj, 0.0, 1.0);
		const double nx = prev_x + proj * dx;
		const double ny = prev_y + proj * dy;
		const double d = std::hypot(px - nx, py - ny);
		if (d < best) best = d;
		prev_x = bx;
		prev_y = by;
	}
	return best;
}

} // anonymous namespace

namespace studio {

/* === ValueGraphCanvas ==================================================== */

class ValueGraphCanvas : public Gtk::DrawingArea
{
private:
	enum DragMode {
		DRAG_NONE = 0,
		DRAG_PAN,
		DRAG_NODE,
		DRAG_WIRE
	};

	etl::loose_handle<CanvasView> canvas_view_;
	ValueGraphModel* model_;

	double pan_x_;
	double pan_y_;
	double zoom_;

	std::string search_query_;
	int selected_edge_id_;
	int selected_node_id_;
	int selected_port_index_;

	DragMode drag_mode_;
	double drag_start_sx_;
	double drag_start_sy_;
	double drag_orig_pan_x_;
	double drag_orig_pan_y_;
	int drag_node_id_;
	double drag_node_orig_x_;
	double drag_node_orig_y_;

	int wire_src_node_id_;
	double wire_cur_gx_;
	double wire_cur_gy_;
	int hover_input_node_id_;
	int hover_input_port_idx_;
	bool hover_input_valid_;

	sigc::signal<void, ValueDesc> signal_target_clicked_;
	sigc::signal<void> signal_graph_mutated_;
	sigc::signal<void, std::string> signal_status_changed_;

	void screen_to_graph(double sx, double sy, double& gx, double& gy) const
	{
		gx = (sx - pan_x_) / zoom_;
		gy = (sy - pan_y_) / zoom_;
	}

	bool hit_output_port(double gx, double gy, int& out_node_id) const
	{
		const double r = 9.0 / std::max(0.5, std::min(1.5, zoom_));
		const std::vector<ValueGraphNode>& nodes = model_->nodes();
		for (int i = static_cast<int>(nodes.size()) - 1; i >= 0; --i) {
			if (!nodes[i].has_output) continue;
			double ox, oy;
			nodes[i].output_port_pos(ox, oy);
			if (std::hypot(gx - ox, gy - oy) <= r) {
				out_node_id = nodes[i].id;
				return true;
			}
		}
		return false;
	}

	bool hit_input_port(double gx, double gy, int& out_node_id, int& out_port_idx, bool whole_row) const
	{
		const double r = 9.0 / std::max(0.5, std::min(1.5, zoom_));
		const std::vector<ValueGraphNode>& nodes = model_->nodes();
		for (int i = static_cast<int>(nodes.size()) - 1; i >= 0; --i) {
			const ValueGraphNode& n = nodes[i];
			for (size_t p = 0; p < n.inputs.size(); ++p) {
				double ix, iy;
				n.input_port_pos(static_cast<int>(p), ix, iy);
				if (std::hypot(gx - ix, gy - iy) <= r) {
					out_node_id = n.id;
					out_port_idx = static_cast<int>(p);
					return true;
				}
				if (whole_row
				 && gx >= n.x && gx <= n.x + n.width
				 && gy >= iy - ValueGraphModel::kPortRowHeight * 0.5
				 && gy <= iy + ValueGraphModel::kPortRowHeight * 0.5)
				{
					out_node_id = n.id;
					out_port_idx = static_cast<int>(p);
					return true;
				}
			}
		}
		return false;
	}

	int hit_node(double gx, double gy) const
	{
		const std::vector<ValueGraphNode>& nodes = model_->nodes();
		for (int i = static_cast<int>(nodes.size()) - 1; i >= 0; --i) {
			const ValueGraphNode& n = nodes[i];
			if (gx >= n.x && gx <= n.x + n.width && gy >= n.y && gy <= n.y + n.height)
				return n.id;
		}
		return -1;
	}

	int hit_edge(double gx, double gy) const
	{
		const double thresh = 7.0 / std::max(0.4, zoom_);
		int best_id = -1;
		double best_d = thresh;
		const std::vector<ValueGraphEdge>& edges = model_->edges();
		for (size_t i = 0; i < edges.size(); ++i) {
			const ValueGraphNode* src = model_->find_node(edges[i].src_node_id);
			const ValueGraphNode* dst = model_->find_node(edges[i].dst_node_id);
			if (!src || !dst) continue;
			double x0, y0, x1, y1;
			src->output_port_pos(x0, y0);
			dst->input_port_pos(edges[i].dst_input_index, x1, y1);
			const double dx = std::max(45.0, std::fabs(x1 - x0) * 0.45);
			const double d = dist_point_to_bezier(gx, gy, x0, y0, x0 + dx, y0, x1 - dx, y1, x1, y1);
			if (d < best_d) {
				best_d = d;
				best_id = edges[i].id;
			}
		}
		return best_id;
	}

	bool matches_search(const ValueGraphNode& n) const
	{
		if (search_query_.empty())
			return true;
		const std::string q = to_lower_ascii(search_query_);
		if (to_lower_ascii(n.title).find(q) != std::string::npos) return true;
		if (to_lower_ascii(n.subtitle).find(q) != std::string::npos) return true;
		if (to_lower_ascii(n.export_id).find(q) != std::string::npos) return true;
		for (size_t i = 0; i < n.inputs.size(); ++i) {
			if (to_lower_ascii(n.inputs[i].label).find(q) != std::string::npos)
				return true;
		}
		return false;
	}

	void popup_port_context_menu(const ValueDesc& vd, bool is_connected, GdkEventButton* event)
	{
		if (!vd.is_valid() || !canvas_view_)
			return;

		Gtk::Menu* menu = Gtk::manage(new Gtk::Menu());

		// Convert submenu
		Type& vtype = vd.get_value_type();
		const std::vector<ConverterChoice> converters = ValueGraphModel::list_compatible_converters(vtype);
		if (!converters.empty()) {
			Gtk::MenuItem* convert_item = Gtk::manage(new Gtk::MenuItem(_("Convert / Swap Converter")));
			Gtk::Menu* sub = Gtk::manage(new Gtk::Menu());
			for (size_t i = 0; i < converters.size(); ++i) {
				const std::string conv_name = converters[i].name;
				Gtk::MenuItem* ci_item = Gtk::manage(new Gtk::MenuItem(converters[i].local_name));
				ci_item->signal_activate().connect([this, vd, conv_name]() {
					if (!canvas_view_) return;
					const Time t = canvas_view_->get_time();
					if (ValueGraphModel::convert(canvas_view_->canvas_interface(), vd, conv_name, t)) {
						signal_graph_mutated_();
					}
				});
				sub->append(*ci_item);
			}
			convert_item->set_submenu(*sub);
			menu->append(*convert_item);
		}

		// Disconnect
		if (is_connected || (vd.is_value_node() && !vd.is_const())) {
			Gtk::MenuItem* disc_item = Gtk::manage(new Gtk::MenuItem(_("Disconnect")));
			disc_item->signal_activate().connect([this, vd]() {
				if (!canvas_view_) return;
				const Time t = canvas_view_->get_time();
				if (ValueGraphModel::disconnect(canvas_view_->canvas_interface(), vd, t)) {
					signal_graph_mutated_();
				}
			});
			menu->append(*disc_item);
		}

		// Export ValueNode
		if (!vd.is_exported()) {
			menu->append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
			Gtk::MenuItem* exp_item = Gtk::manage(new Gtk::MenuItem(_("Export Value...")));
			exp_item->signal_activate().connect([this, vd]() {
				if (!canvas_view_) return;
				Gtk::Dialog dlg(_("Export Value"), true);
				dlg.add_button(_("_Cancel"), Gtk::RESPONSE_CANCEL);
				dlg.add_button(_("_Export"), Gtk::RESPONSE_OK);
				dlg.set_default_response(Gtk::RESPONSE_OK);
				Gtk::Box* content = dlg.get_content_area();
				content->set_spacing(6);
				content->set_border_width(10);
				Gtk::Label lbl(_("Exported Value ID:"));
				lbl.set_halign(Gtk::ALIGN_START);
				Gtk::Entry entry;
				entry.set_activates_default(true);
				content->pack_start(lbl, Gtk::PACK_SHRINK);
				content->pack_start(entry, Gtk::PACK_SHRINK);
				content->show_all();
				if (dlg.run() == Gtk::RESPONSE_OK) {
					const std::string id = entry.get_text().raw();
					if (!id.empty() && ValueGraphModel::export_value(canvas_view_->canvas_interface(), vd, id)) {
						signal_graph_mutated_();
					}
				}
			});
			menu->append(*exp_item);
		}

		menu->show_all();
		menu->popup(event->button, event->time);
	}

	void popup_edge_context_menu(int edge_id, GdkEventButton* event)
	{
		const ValueGraphEdge* edge = model_->find_edge(edge_id);
		if (!edge || !canvas_view_) return;
		const ValueGraphNode* dst = model_->find_node(edge->dst_node_id);
		if (!dst || edge->dst_input_index < 0
		 || static_cast<size_t>(edge->dst_input_index) >= dst->inputs.size())
			return;
		popup_port_context_menu(dst->inputs[edge->dst_input_index].value_desc, true, event);
	}

public:
	ValueGraphCanvas(etl::loose_handle<CanvasView> cv, ValueGraphModel* model):
		canvas_view_(cv),
		model_(model),
		pan_x_(24.0),
		pan_y_(24.0),
		zoom_(1.0),
		selected_edge_id_(-1),
		selected_node_id_(-1),
		selected_port_index_(-1),
		drag_mode_(DRAG_NONE),
		drag_start_sx_(0.0),
		drag_start_sy_(0.0),
		drag_orig_pan_x_(0.0),
		drag_orig_pan_y_(0.0),
		drag_node_id_(-1),
		drag_node_orig_x_(0.0),
		drag_node_orig_y_(0.0),
		wire_src_node_id_(-1),
		wire_cur_gx_(0.0),
		wire_cur_gy_(0.0),
		hover_input_node_id_(-1),
		hover_input_port_idx_(-1),
		hover_input_valid_(false)
	{
		set_can_focus(true);
		add_events(
			Gdk::BUTTON_PRESS_MASK |
			Gdk::BUTTON_RELEASE_MASK |
			Gdk::POINTER_MOTION_MASK |
			Gdk::SCROLL_MASK |
			Gdk::SMOOTH_SCROLL_MASK |
			Gdk::KEY_PRESS_MASK );
	}

	sigc::signal<void, ValueDesc>& signal_target_clicked() { return signal_target_clicked_; }
	sigc::signal<void>& signal_graph_mutated() { return signal_graph_mutated_; }
	sigc::signal<void, std::string>& signal_status_changed() { return signal_status_changed_; }

	void set_search_query(const std::string& q)
	{
		search_query_ = q;
		queue_draw();
	}

	void fit_to_view()
	{
		double min_x, min_y, max_x, max_y;
		if (!model_->compute_bounds(min_x, min_y, max_x, max_y)) {
			pan_x_ = 24.0;
			pan_y_ = 24.0;
			zoom_ = 1.0;
			queue_draw();
			return;
		}
		const int vw = std::max(200, get_allocated_width());
		const int vh = std::max(160, get_allocated_height());
		const double gw = std::max(100.0, max_x - min_x + 64.0);
		const double gh = std::max(80.0, max_y - min_y + 64.0);
		zoom_ = clamp_v(std::min(vw / gw, vh / gh), 0.22, 1.15);
		const double cx = (min_x + max_x) * 0.5;
		const double cy = (min_y + max_y) * 0.5;
		pan_x_ = vw * 0.5 - cx * zoom_;
		pan_y_ = vh * 0.5 - cy * zoom_;
		queue_draw();
	}

protected:
	bool on_draw(const Cairo::RefPtr<Cairo::Context>& cr) override
	{
		const int w = get_allocated_width();
		const int h = get_allocated_height();
		if (w <= 0 || h <= 0)
			return true;

		// Theme background detection
		Gdk::RGBA bg_rgba;
		bool dark = true;
		if (get_style_context()->lookup_color("theme_bg_color", bg_rgba)) {
			const double luma = 0.299 * bg_rgba.get_red() + 0.587 * bg_rgba.get_green() + 0.114 * bg_rgba.get_blue();
			dark = luma < 0.5;
		}

		if (dark)
			cr->set_source_rgb(0.11, 0.13, 0.16);
		else
			cr->set_source_rgb(0.93, 0.94, 0.96);
		cr->paint();

		// Subtle dot grid
		const double grid_step = 28.0 * zoom_;
		if (grid_step >= 8.0) {
			const double ox = std::fmod(pan_x_, grid_step);
			const double oy = std::fmod(pan_y_, grid_step);
			cr->set_source_rgba(dark ? 1.0 : 0.0, dark ? 1.0 : 0.0, dark ? 1.0 : 0.0, dark ? 0.08 : 0.09);
			for (double x = ox; x < w; x += grid_step) {
				for (double y = oy; y < h; y += grid_step) {
					cr->rectangle(x, y, 1.5, 1.5);
				}
			}
			cr->fill();
		}

		const std::vector<ValueGraphNode>& nodes = model_->nodes();
		const std::vector<ValueGraphEdge>& edges = model_->edges();

		if (nodes.empty()) {
			cr->set_source_rgba(dark ? 0.85 : 0.25, dark ? 0.88 : 0.28, dark ? 0.92 : 0.32, 0.75);
			Glib::RefPtr<Pango::Layout> layout = create_pango_layout(
				_("No ValueNode connections in current scope.\nSelect a layer, enable 'All Params', or switch scope to 'Whole Canvas'.") );
			layout->set_alignment(Pango::ALIGN_CENTER);
			int tw = 0, th = 0;
			layout->get_pixel_size(tw, th);
			cr->move_to((w - tw) * 0.5, (h - th) * 0.5);
			layout->show_in_cairo_context(cr);
			return true;
		}

		cr->save();
		cr->translate(pan_x_, pan_y_);
		cr->scale(zoom_, zoom_);

		const bool has_hl = model_->has_highlight();

		// 1. Draw wires (non-highlighted first, then highlighted on top)
		for (int pass = 0; pass < 2; ++pass) {
			for (size_t i = 0; i < edges.size(); ++i) {
				const ValueGraphEdge& e = edges[i];
				const bool is_hl = e.on_highlighted_path || (e.id == selected_edge_id_);
				if ((pass == 0 && is_hl) || (pass == 1 && !is_hl))
					continue;

				const ValueGraphNode* src = model_->find_node(e.src_node_id);
				const ValueGraphNode* dst = model_->find_node(e.dst_node_id);
				if (!src || !dst) continue;

				double x0, y0, x1, y1;
				src->output_port_pos(x0, y0);
				dst->input_port_pos(e.dst_input_index, x1, y1);
				const double dx = std::max(45.0, std::fabs(x1 - x0) * 0.45);

				const RGB c = color_for_value_type(e.value_type);
				double alpha = 0.88;
				double width = 2.0;
				if (e.id == selected_edge_id_) {
					width = 3.4;
					alpha = 1.0;
				} else if (is_hl) {
					width = 3.0;
					alpha = 1.0;
				} else if (has_hl) {
					alpha = 0.30;
					width = 1.5;
				}

				if (is_hl) {
					// Subtle glow halo along highlighted signal path
					cr->set_source_rgba(0.45, 0.65, 0.70, 0.32);
					cr->set_line_width(width + 4.0);
					cr->move_to(x0, y0);
					cr->curve_to(x0 + dx, y0, x1 - dx, y1, x1, y1);
					cr->stroke();
				}

				if (e.id == selected_edge_id_)
					cr->set_source_rgba(0.90, 0.59, 0.77, alpha);
				else
					cr->set_source_rgba(c.r, c.g, c.b, alpha);
				cr->set_line_width(width);
				cr->move_to(x0, y0);
				cr->curve_to(x0 + dx, y0, x1 - dx, y1, x1, y1);
				cr->stroke();
			}
		}

		// 2. Draw nodes
		Glib::RefPtr<Pango::Layout> layout = create_pango_layout("");
		Pango::FontDescription title_font("Sans Bold 9");
		Pango::FontDescription sub_font("Sans 7.5");
		Pango::FontDescription port_font("Sans 8.5");

		for (size_t i = 0; i < nodes.size(); ++i) {
			const ValueGraphNode& n = nodes[i];
			const bool search_hit = matches_search(n);
			const bool dimmed = (has_hl && !n.on_highlighted_path) || (!search_query_.empty() && !search_hit);
			const double node_alpha = dimmed ? 0.42 : 1.0;

			// Shadow
			draw_rounded_rect(cr, n.x + 2.0, n.y + 3.0, n.width, n.height, 7.0);
			cr->set_source_rgba(0.0, 0.0, 0.0, dark ? 0.30 * node_alpha : 0.14 * node_alpha);
			cr->fill();

			// Card body
			draw_rounded_rect(cr, n.x, n.y, n.width, n.height, 7.0);
			if (dark)
				cr->set_source_rgba(0.16, 0.19, 0.23, 0.96 * node_alpha);
			else
				cr->set_source_rgba(0.99, 0.99, 1.00, 0.98 * node_alpha);
			cr->fill();

			// Header strip
			const RGB hc = header_color_for_kind(n.kind, n.is_exported);
			draw_rounded_top_rect(cr, n.x, n.y, n.width, ValueGraphModel::kHeaderHeight, 7.0);
			cr->set_source_rgba(hc.r, hc.g, hc.b, 0.96 * node_alpha);
			cr->fill();

			// Card border (glows on highlighted path or selected target)
			draw_rounded_rect(cr, n.x, n.y, n.width, n.height, 7.0);
			if (n.is_selected_target || n.id == selected_node_id_) {
				cr->set_source_rgba(0.90, 0.59, 0.77, 1.0);
				cr->set_line_width(2.4);
			} else if (n.on_highlighted_path) {
				cr->set_source_rgba(0.45, 0.65, 0.70, 0.98);
				cr->set_line_width(2.0);
			} else if (!search_query_.empty() && search_hit) {
				cr->set_source_rgba(0.95, 0.80, 0.30, 0.95);
				cr->set_line_width(2.0);
			} else {
				cr->set_source_rgba(dark ? 0.32 : 0.72, dark ? 0.36 : 0.75, dark ? 0.42 : 0.80, node_alpha);
				cr->set_line_width(1.1);
			}
			cr->stroke();

			// Title & subtitle
			layout->set_font_description(title_font);
			layout->set_ellipsize(Pango::ELLIPSIZE_END);
			layout->set_width(static_cast<int>((n.width - 24.0) * Pango::SCALE));
			layout->set_text(n.title);
			cr->set_source_rgba(1.0, 1.0, 1.0, 0.98 * node_alpha);
			cr->move_to(n.x + 10.0, n.y + 4.0);
			layout->show_in_cairo_context(cr);

			layout->set_font_description(sub_font);
			layout->set_text(n.subtitle);
			cr->set_source_rgba(0.92, 0.95, 0.98, 0.78 * node_alpha);
			cr->move_to(n.x + 10.0, n.y + 19.0);
			layout->show_in_cairo_context(cr);

			// Output port (right side of header)
			if (n.has_output) {
				double ox, oy;
				n.output_port_pos(ox, oy);
				const RGB oc = color_for_value_type(n.output_type);
				cr->arc(ox, oy, 5.5, 0.0, 2.0 * 3.14159265358979323846);
				cr->set_source_rgba(oc.r, oc.g, oc.b, node_alpha);
				cr->fill_preserve();
				cr->set_source_rgba(0.08, 0.10, 0.13, node_alpha);
				cr->set_line_width(1.4);
				cr->stroke();
			}

			// Input ports
			layout->set_font_description(port_font);
			for (size_t p = 0; p < n.inputs.size(); ++p) {
				const ValueGraphPort& port = n.inputs[p];
				double ix, iy;
				n.input_port_pos(static_cast<int>(p), ix, iy);
				const double row_y = iy - ValueGraphModel::kPortRowHeight * 0.5;

				const bool is_hover_drop = (drag_mode_ == DRAG_WIRE
					&& hover_input_node_id_ == n.id
					&& hover_input_port_idx_ == static_cast<int>(p));

				if (is_hover_drop) {
					cr->set_source_rgba(hover_input_valid_ ? 0.25 : 0.88, hover_input_valid_ ? 0.78 : 0.28, hover_input_valid_ ? 0.45 : 0.28, 0.30);
					cr->rectangle(n.x + 1.0, row_y, n.width - 2.0, ValueGraphModel::kPortRowHeight);
					cr->fill();
				} else if (port.is_selected_target || (n.id == selected_node_id_ && static_cast<int>(p) == selected_port_index_)) {
					cr->set_source_rgba(0.90, 0.59, 0.77, 0.22);
					cr->rectangle(n.x + 1.0, row_y, n.width - 2.0, ValueGraphModel::kPortRowHeight);
					cr->fill();
				} else if (port.on_highlighted_path) {
					cr->set_source_rgba(0.45, 0.65, 0.70, 0.14);
					cr->rectangle(n.x + 1.0, row_y, n.width - 2.0, ValueGraphModel::kPortRowHeight);
					cr->fill();
				}

				const RGB pc = color_for_value_type(port.value_type);
				const double pr = is_hover_drop ? 6.5 : 4.8;
				cr->arc(ix, iy, pr, 0.0, 2.0 * 3.14159265358979323846);
				if (port.is_connected || is_hover_drop) {
					cr->set_source_rgba(pc.r, pc.g, pc.b, node_alpha);
					cr->fill_preserve();
				} else {
					cr->set_source_rgba(dark ? 0.14 : 0.94, dark ? 0.16 : 0.95, dark ? 0.20 : 0.97, node_alpha);
					cr->fill_preserve();
				}
				cr->set_source_rgba(pc.r, pc.g, pc.b, node_alpha);
				cr->set_line_width(1.6);
				cr->stroke();

				// Port label + inline constant value preview
				std::string text = port.label;
				if (!port.is_connected && !port.value_preview.empty()) {
					text += "  [" + port.value_preview + "]";
				}
				layout->set_width(static_cast<int>((n.width - 20.0) * Pango::SCALE));
				layout->set_text(text);
				if (dark)
					cr->set_source_rgba(0.90, 0.92, 0.96, (port.is_connected ? 0.95 : 0.72) * node_alpha);
				else
					cr->set_source_rgba(0.15, 0.17, 0.21, (port.is_connected ? 0.95 : 0.72) * node_alpha);
				cr->move_to(n.x + 11.0, row_y + 3.0);
				layout->show_in_cairo_context(cr);
			}
		}

		// 3. Active wire-drag preview
		if (drag_mode_ == DRAG_WIRE) {
			const ValueGraphNode* src = model_->find_node(wire_src_node_id_);
			if (src) {
				double x0, y0;
				src->output_port_pos(x0, y0);
				const double x1 = wire_cur_gx_;
				const double y1 = wire_cur_gy_;
				const double dx = std::max(45.0, std::fabs(x1 - x0) * 0.45);
				if (hover_input_node_id_ >= 0) {
					if (hover_input_valid_)
						cr->set_source_rgba(0.28, 0.85, 0.48, 0.98);
					else
						cr->set_source_rgba(0.92, 0.30, 0.30, 0.98);
				} else {
					const RGB c = color_for_value_type(src->output_type);
					cr->set_source_rgba(c.r, c.g, c.b, 0.92);
				}
				std::vector<double> dashes;
				dashes.push_back(6.0);
				dashes.push_back(4.0);
				cr->set_dash(dashes, 0.0);
				cr->set_line_width(2.5);
				cr->move_to(x0, y0);
				cr->curve_to(x0 + dx, y0, x1 - dx, y1, x1, y1);
				cr->stroke();
				cr->unset_dash();
			}
		}

		cr->restore();
		return true;
	}

	bool on_button_press_event(GdkEventButton* event) override
	{
		grab_focus();
		double gx, gy;
		screen_to_graph(event->x, event->y, gx, gy);

		if (event->button == 2) {
			drag_mode_ = DRAG_PAN;
			drag_start_sx_ = event->x;
			drag_start_sy_ = event->y;
			drag_orig_pan_x_ = pan_x_;
			drag_orig_pan_y_ = pan_y_;
			return true;
		}

		if (event->button == 3) {
			int nid = -1, pidx = -1;
			if (hit_input_port(gx, gy, nid, pidx, true)) {
				const ValueGraphNode* n = model_->find_node(nid);
				if (n && pidx >= 0 && static_cast<size_t>(pidx) < n->inputs.size()) {
					popup_port_context_menu(n->inputs[pidx].value_desc, n->inputs[pidx].is_connected, event);
					return true;
				}
			}
			const int eid = hit_edge(gx, gy);
			if (eid >= 0) {
				selected_edge_id_ = eid;
				queue_draw();
				popup_edge_context_menu(eid, event);
				return true;
			}
			return false;
		}

		if (event->button == 1) {
			int out_nid = -1;
			if (hit_output_port(gx, gy, out_nid)) {
				drag_mode_ = DRAG_WIRE;
				wire_src_node_id_ = out_nid;
				wire_cur_gx_ = gx;
				wire_cur_gy_ = gy;
				hover_input_node_id_ = -1;
				hover_input_port_idx_ = -1;
				hover_input_valid_ = false;
				queue_draw();
				return true;
			}

			int in_nid = -1, in_pidx = -1;
			if (hit_input_port(gx, gy, in_nid, in_pidx, true)) {
				selected_node_id_ = in_nid;
				selected_port_index_ = in_pidx;
				selected_edge_id_ = -1;
				const ValueGraphNode* n = model_->find_node(in_nid);
				if (n && in_pidx >= 0 && static_cast<size_t>(in_pidx) < n->inputs.size()) {
					signal_target_clicked_(n->inputs[in_pidx].value_desc);
				}
				queue_draw();
				return true;
			}

			const int nid = hit_node(gx, gy);
			if (nid >= 0) {
				selected_node_id_ = nid;
				selected_port_index_ = -1;
				selected_edge_id_ = -1;
				const ValueGraphNode* n = model_->find_node(nid);
				if (n) {
					drag_mode_ = DRAG_NODE;
					drag_node_id_ = nid;
					drag_start_sx_ = event->x;
					drag_start_sy_ = event->y;
					drag_node_orig_x_ = n->x;
					drag_node_orig_y_ = n->y;
					if (n->primary_value_desc.is_valid())
						signal_target_clicked_(n->primary_value_desc);
				}
				queue_draw();
				return true;
			}

			const int eid = hit_edge(gx, gy);
			if (eid >= 0) {
				selected_edge_id_ = eid;
				selected_node_id_ = -1;
				selected_port_index_ = -1;
				signal_status_changed_(_("Wire selected — press Delete to disconnect, or right-click to swap converter."));
				queue_draw();
				return true;
			}

			// Empty background -> pan
			selected_edge_id_ = -1;
			drag_mode_ = DRAG_PAN;
			drag_start_sx_ = event->x;
			drag_start_sy_ = event->y;
			drag_orig_pan_x_ = pan_x_;
			drag_orig_pan_y_ = pan_y_;
			queue_draw();
			return true;
		}

		return false;
	}

	bool on_motion_notify_event(GdkEventMotion* event) override
	{
		if (drag_mode_ == DRAG_PAN) {
			pan_x_ = drag_orig_pan_x_ + (event->x - drag_start_sx_);
			pan_y_ = drag_orig_pan_y_ + (event->y - drag_start_sy_);
			queue_draw();
			return true;
		}
		if (drag_mode_ == DRAG_NODE) {
			const double dx = (event->x - drag_start_sx_) / zoom_;
			const double dy = (event->y - drag_start_sy_) / zoom_;
			model_->set_node_position(drag_node_id_, drag_node_orig_x_ + dx, drag_node_orig_y_ + dy);
			queue_draw();
			return true;
		}
		if (drag_mode_ == DRAG_WIRE) {
			screen_to_graph(event->x, event->y, wire_cur_gx_, wire_cur_gy_);
			hover_input_node_id_ = -1;
			hover_input_port_idx_ = -1;
			hover_input_valid_ = false;
			int nid = -1, pidx = -1;
			if (hit_input_port(wire_cur_gx_, wire_cur_gy_, nid, pidx, true)) {
				const ValueGraphNode* src = model_->find_node(wire_src_node_id_);
				const ValueGraphNode* dst = model_->find_node(nid);
				if (src && dst && src->value_node && pidx >= 0 && static_cast<size_t>(pidx) < dst->inputs.size()) {
					hover_input_node_id_ = nid;
					hover_input_port_idx_ = pidx;
					hover_input_valid_ = ValueGraphModel::can_connect(src->value_node, dst->inputs[pidx].value_desc);
				}
			}
			queue_draw();
			return true;
		}
		return false;
	}

	bool on_button_release_event(GdkEventButton* event) override
	{
		if (drag_mode_ == DRAG_WIRE && event->button == 1) {
			if (hover_input_node_id_ >= 0 && hover_input_valid_ && canvas_view_) {
				const ValueGraphNode* src = model_->find_node(wire_src_node_id_);
				const ValueGraphNode* dst = model_->find_node(hover_input_node_id_);
				if (src && dst && src->value_node
				 && hover_input_port_idx_ >= 0
				 && static_cast<size_t>(hover_input_port_idx_) < dst->inputs.size())
				{
					const ValueDesc dest_vd = dst->inputs[hover_input_port_idx_].value_desc;
					if (ValueGraphModel::connect(canvas_view_->canvas_interface(), dest_vd, src->value_node)) {
						signal_graph_mutated_();
					}
				}
			}
			drag_mode_ = DRAG_NONE;
			wire_src_node_id_ = -1;
			hover_input_node_id_ = -1;
			hover_input_port_idx_ = -1;
			hover_input_valid_ = false;
			queue_draw();
			return true;
		}

		if (drag_mode_ != DRAG_NONE) {
			drag_mode_ = DRAG_NONE;
			drag_node_id_ = -1;
			return true;
		}
		return false;
	}

	bool on_scroll_event(GdkEventScroll* event) override
	{
		double factor = 1.0;
		if (event->direction == GDK_SCROLL_UP) {
			factor = 1.12;
		} else if (event->direction == GDK_SCROLL_DOWN) {
			factor = 1.0 / 1.12;
		} else if (event->direction == GDK_SCROLL_SMOOTH) {
			if (std::fabs(event->delta_y) > 1e-4)
				factor = std::pow(1.12, -clamp_v(smooth_scroll_steps(event->delta_y), -3.0, 3.0));
		}
		if (std::fabs(factor - 1.0) > 1e-4) {
			double gx, gy;
			screen_to_graph(event->x, event->y, gx, gy);
			zoom_ = clamp_v(zoom_ * factor, 0.20, 2.50);
			pan_x_ = event->x - gx * zoom_;
			pan_y_ = event->y - gy * zoom_;
			queue_draw();
			return true;
		}
		return false;
	}

	bool on_key_press_event(GdkEventKey* event) override
	{
		if (event->keyval == GDK_KEY_Delete || event->keyval == GDK_KEY_BackSpace) {
			if (selected_edge_id_ >= 0 && canvas_view_) {
				const ValueGraphEdge* e = model_->find_edge(selected_edge_id_);
				if (e) {
					const ValueGraphNode* dst = model_->find_node(e->dst_node_id);
					if (dst && e->dst_input_index >= 0 && static_cast<size_t>(e->dst_input_index) < dst->inputs.size()) {
						const ValueDesc vd = dst->inputs[e->dst_input_index].value_desc;
						selected_edge_id_ = -1;
						if (ValueGraphModel::disconnect(canvas_view_->canvas_interface(), vd, canvas_view_->get_time())) {
							signal_graph_mutated_();
						}
						return true;
					}
				}
			}
		} else if (event->keyval == GDK_KEY_f || event->keyval == GDK_KEY_F) {
			fit_to_view();
			return true;
		}
		return false;
	}
};

/* === ValueGraphPanelWidget =============================================== */

class ValueGraphPanelWidget : public Gtk::Box
{
private:
	etl::loose_handle<CanvasView> canvas_view_;
	ValueGraphModel model_;
	ValueGraphCanvas canvas_widget_;

	Gtk::ComboBoxText scope_combo_;
	Gtk::CheckButton show_all_params_check_;
	Gtk::CheckButton show_exports_check_;
	Gtk::SearchEntry search_entry_;
	Gtk::Button fit_btn_;
	Gtk::Button layout_btn_;
	Gtk::Label status_label_;

	ValueDesc local_focus_vd_;
	bool rebuild_queued_;
	bool first_fit_done_;
	sigc::connection idle_conn_;
	std::vector<sigc::connection> conns_;

	ValueDesc current_selected_param() const
	{
		if (!canvas_view_)
			return local_focus_vd_;

		Gtk::TreeView* param_tv = static_cast<Gtk::TreeView*>(canvas_view_->get_ext_widget("params"));
		if (param_tv && param_tv->get_selection() && param_tv->get_selection()->count_selected_rows() > 0) {
			LayerParamTreeStore::Model pm;
			std::vector<Gtk::TreeModel::Path> paths = param_tv->get_selection()->get_selected_rows();
			Gtk::TreeModel::iterator iter = param_tv->get_model()->get_iter(paths.front());
			if (iter) {
				const ValueDesc vd = (*iter)[pm.value_desc];
				if (vd.is_valid())
					return vd;
			}
		}
		return local_focus_vd_;
	}

	std::vector<Layer::Handle> current_selected_layers() const
	{
		std::vector<Layer::Handle> out;
		if (!canvas_view_ || !canvas_view_->get_selection_manager())
			return out;
		const SelectionManager::LayerList layers = canvas_view_->get_selection_manager()->get_selected_layers();
		for (SelectionManager::LayerList::const_iterator it = layers.begin(); it != layers.end(); ++it) {
			if (*it) out.push_back(*it);
		}
		return out;
	}

	ValueGraphModel::ScopeMode current_scope() const
	{
		const int idx = scope_combo_.get_active_row_number();
		if (idx == 1) return ValueGraphModel::SCOPE_SELECTED_PARAM;
		if (idx == 2) return ValueGraphModel::SCOPE_WHOLE_CANVAS;
		return ValueGraphModel::SCOPE_SELECTED_LAYERS;
	}

	void schedule_rebuild()
	{
		if (rebuild_queued_)
			return;
		rebuild_queued_ = true;
		idle_conn_ = Glib::signal_idle().connect([this]() {
			rebuild_queued_ = false;
			rebuild_now();
			return false;
		});
	}

	void rebuild_now()
	{
		if (!canvas_view_)
			return;
		Canvas::Handle canvas = canvas_view_->get_canvas();
		if (!canvas)
			return;

		const std::vector<Layer::Handle> sel_layers = current_selected_layers();
		const ValueDesc sel_param = current_selected_param();
		const Time t = canvas_view_->get_time();

		model_.build(
			canvas,
			sel_layers,
			sel_param,
			t,
			current_scope(),
			show_all_params_check_.get_active(),
			show_exports_check_.get_active() );

		if (!first_fit_done_ && !model_.nodes().empty()) {
			first_fit_done_ = true;
			canvas_widget_.fit_to_view();
		} else {
			canvas_widget_.queue_draw();
		}

		update_status_default();
	}

	void update_status_default()
	{
		char buf[196];
		std::snprintf(
			buf, sizeof(buf),
			_("%zu nodes, %zu links  •  Drag output → input to connect  •  Right-click port: Convert / Disconnect  •  F: Fit"),
			model_.nodes().size(),
			model_.edges().size() );
		status_label_.set_text(buf);
	}

public:
	explicit ValueGraphPanelWidget(etl::loose_handle<CanvasView> cv):
		Gtk::Box(Gtk::ORIENTATION_VERTICAL, 0),
		canvas_view_(cv),
		canvas_widget_(cv, &model_),
		show_all_params_check_(_("All Params")),
		show_exports_check_(_("Exports")),
		fit_btn_(_("Fit")),
		layout_btn_(_("Auto Layout")),
		rebuild_queued_(false),
		first_fit_done_(false)
	{
		// Top toolbar
		Gtk::Box* bar = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 6));
		bar->set_border_width(4);

		scope_combo_.append(_("Selected Layers"));
		scope_combo_.append(_("Selected Param"));
		scope_combo_.append(_("Whole Canvas"));
		scope_combo_.set_active(0);
		scope_combo_.set_tooltip_text(_("Choose which ValueNodes to display"));
		scope_combo_.signal_changed().connect(sigc::mem_fun(*this, &ValueGraphPanelWidget::schedule_rebuild));

		show_all_params_check_.set_active(false);
		show_all_params_check_.set_tooltip_text(_("Show unconnected layer parameters so they can be converted or wired"));
		show_all_params_check_.signal_toggled().connect(sigc::mem_fun(*this, &ValueGraphPanelWidget::schedule_rebuild));

		show_exports_check_.set_active(true);
		show_exports_check_.set_tooltip_text(_("Show canvas exported ValueNodes (Library)"));
		show_exports_check_.signal_toggled().connect(sigc::mem_fun(*this, &ValueGraphPanelWidget::schedule_rebuild));

		search_entry_.set_placeholder_text(_("Filter nodes..."));
		search_entry_.set_width_chars(14);
		search_entry_.signal_search_changed().connect([this]() {
			canvas_widget_.set_search_query(search_entry_.get_text().raw());
		});

		fit_btn_.set_tooltip_text(_("Fit graph to panel (F)"));
		fit_btn_.signal_clicked().connect(sigc::mem_fun(canvas_widget_, &ValueGraphCanvas::fit_to_view));

		layout_btn_.set_tooltip_text(_("Re-run automatic layered DAG layout"));
		layout_btn_.signal_clicked().connect([this]() {
			model_.reset_layout();
			canvas_widget_.fit_to_view();
		});

		bar->pack_start(scope_combo_, Gtk::PACK_SHRINK);
		bar->pack_start(show_all_params_check_, Gtk::PACK_SHRINK);
		bar->pack_start(show_exports_check_, Gtk::PACK_SHRINK);
		bar->pack_start(search_entry_, Gtk::PACK_EXPAND_WIDGET);
		bar->pack_start(layout_btn_, Gtk::PACK_SHRINK);
		bar->pack_start(fit_btn_, Gtk::PACK_SHRINK);
		pack_start(*bar, Gtk::PACK_SHRINK);

		// Main graph canvas
		canvas_widget_.set_hexpand(true);
		canvas_widget_.set_vexpand(true);
		canvas_widget_.signal_target_clicked().connect([this](ValueDesc vd) {
			local_focus_vd_ = vd;
			schedule_rebuild();
		});
		canvas_widget_.signal_graph_mutated().connect(sigc::mem_fun(*this, &ValueGraphPanelWidget::schedule_rebuild));
		canvas_widget_.signal_status_changed().connect([this](const std::string& msg) {
			status_label_.set_text(msg);
		});
		pack_start(canvas_widget_, Gtk::PACK_EXPAND_WIDGET);

		// Compact bottom status bar
		status_label_.set_halign(Gtk::ALIGN_START);
		status_label_.set_margin_start(6);
		status_label_.set_margin_end(6);
		status_label_.set_margin_top(2);
		status_label_.set_margin_bottom(2);
		status_label_.set_ellipsize(Pango::ELLIPSIZE_END);
		pack_start(status_label_, Gtk::PACK_SHRINK);

		// Connect CanvasInterface & selection signals
		if (canvas_view_) {
			etl::handle<CanvasInterface> ci = canvas_view_->canvas_interface();
			if (ci) {
				conns_.push_back(ci->signal_layer_param_changed().connect(
					sigc::hide(sigc::hide(sigc::mem_fun(*this, &ValueGraphPanelWidget::schedule_rebuild)))));
				conns_.push_back(ci->signal_value_node_changed().connect(
					sigc::hide(sigc::mem_fun(*this, &ValueGraphPanelWidget::schedule_rebuild))));
				conns_.push_back(ci->signal_value_node_added().connect(
					sigc::hide(sigc::mem_fun(*this, &ValueGraphPanelWidget::schedule_rebuild))));
				conns_.push_back(ci->signal_value_node_deleted().connect(
					sigc::hide(sigc::mem_fun(*this, &ValueGraphPanelWidget::schedule_rebuild))));
				conns_.push_back(ci->signal_value_node_replaced().connect(
					sigc::hide(sigc::hide(sigc::mem_fun(*this, &ValueGraphPanelWidget::schedule_rebuild)))));
				conns_.push_back(ci->signal_value_node_child_added().connect(
					sigc::hide(sigc::hide(sigc::mem_fun(*this, &ValueGraphPanelWidget::schedule_rebuild)))));
				conns_.push_back(ci->signal_value_node_child_removed().connect(
					sigc::hide(sigc::hide(sigc::mem_fun(*this, &ValueGraphPanelWidget::schedule_rebuild)))));
				conns_.push_back(ci->signal_layer_inserted().connect(
					sigc::hide(sigc::hide(sigc::mem_fun(*this, &ValueGraphPanelWidget::schedule_rebuild)))));
				conns_.push_back(ci->signal_layer_removed().connect(
					sigc::hide(sigc::mem_fun(*this, &ValueGraphPanelWidget::schedule_rebuild))));
				conns_.push_back(ci->signal_time_changed().connect(
					sigc::mem_fun(*this, &ValueGraphPanelWidget::schedule_rebuild)));
			}

			if (Gtk::TreeView* param_tv = static_cast<Gtk::TreeView*>(canvas_view_->get_ext_widget("params"))) {
				if (param_tv->get_selection()) {
					conns_.push_back(param_tv->get_selection()->signal_changed().connect([this]() {
						local_focus_vd_ = ValueDesc();
						schedule_rebuild();
					}));
				}
			}

			if (LayerTree* layer_tree = dynamic_cast<LayerTree*>(canvas_view_->get_ext_widget("layers_cmp"))) {
				conns_.push_back(layer_tree->get_selection()->signal_changed().connect(
					sigc::mem_fun(*this, &ValueGraphPanelWidget::schedule_rebuild)));
			}
		}

		show_all();
		schedule_rebuild();
	}

	~ValueGraphPanelWidget() override
	{
		idle_conn_.disconnect();
		for (size_t i = 0; i < conns_.size(); ++i)
			conns_[i].disconnect();
	}
};

} // namespace studio

/* === Dock_ValueGraph ===================================================== */

Dock_ValueGraph::Dock_ValueGraph():
	Dock_CanvasSpecific("value_graph", _("Value Graph"), "graphs_icon")
{
	set_name("value_graph_panel");
	set_use_scrolled(false);
	get_style_context()->add_class("synfigstudio-efficient-workspace");
}

Dock_ValueGraph::~Dock_ValueGraph() = default;

void
Dock_ValueGraph::init_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view)
{
	ValueGraphPanelWidget* panel = new ValueGraphPanelWidget(canvas_view);
	canvas_view->set_ext_widget(get_name(), panel);
}

void
Dock_ValueGraph::changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view)
{
	if (canvas_view) {
		Gtk::Widget* panel = canvas_view->get_ext_widget(get_name());
		if (panel) {
			panel->show();
			add(*panel);
		}
	}
}
