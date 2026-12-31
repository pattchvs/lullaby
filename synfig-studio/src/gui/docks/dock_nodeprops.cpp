/* === S Y N F I G ========================================================= */
/*!	\file docks/dock_nodeprops.cpp
**	\brief Node Properties: the Pérola Rig screen's panel for the selected node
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

#include <gui/docks/dock_nodeprops.h>

#include <cmath>

#include <glibmm/main.h>
#include <gtkmm/grid.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/viewport.h>

#include <gui/app.h>
#include <gui/canvasview.h>
#include <gui/localization.h>
#include <gui/lullaby_icons.h>
#include <gdkmm/general.h>
#include <gui/mainwindow.h>
#include <gui/mesa.h>
#include <gui/timemodel.h>
#include <gui/workarea.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/transformation.h>
#include <synfig/valuenodes/valuenode_composite.h>
#include <synfig/valuenodes/valuenode_range.h>
#include <synfig/valuenodes/valuenode_bone.h>
#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/selectionmanager.h>
#include <synfigapp/value_desc.h>

#endif

using namespace synfig;
using namespace studio;

namespace {

void add_class(Gtk::Widget& w, const char* c) { w.get_style_context()->add_class(c); }

// The badge of the design (screen 05): a 56 px scalloped disc
const char* kBadge = "M28.0 1.0L29.7 1.3L31.4 2.3L32.8 3.6L34.1 5.0L35.4 6.2L36.7 7.0L38.2 7.4L39.9 7.4L41.8 7.3L43.8 7.4L45.6 7.9L47.1 8.9L48.1 10.4L48.6 12.2L48.7 14.2L48.6 16.1L48.6 17.8L49.0 19.3L49.8 20.6L51.0 21.9L52.4 23.2L53.7 24.6L54.7 26.3L55.0 28.0L54.7 29.7L53.7 31.4L52.4 32.8L51.0 34.1L49.8 35.4L49.0 36.7L48.6 38.2L48.6 39.9L48.7 41.8L48.6 43.8L48.1 45.6L47.1 47.1L45.6 48.1L43.8 48.6L41.8 48.7L39.9 48.6L38.2 48.6L36.7 49.0L35.4 49.8L34.1 51.0L32.8 52.4L31.4 53.7L29.7 54.7L28.0 55.0L26.3 54.7L24.6 53.7L23.2 52.4L21.9 51.0L20.6 49.8L19.3 49.0L17.8 48.6L16.1 48.6L14.2 48.7L12.2 48.6L10.4 48.1L8.9 47.1L7.9 45.6L7.4 43.8L7.3 41.8L7.4 39.9L7.4 38.2L7.0 36.7L6.2 35.4L5.0 34.1L3.6 32.8L2.3 31.4L1.3 29.7L1.0 28.0L1.3 26.3L2.3 24.6L3.6 23.2L5.0 21.9L6.2 20.6L7.0 19.3L7.4 17.8L7.4 16.1L7.3 14.2L7.4 12.2L7.9 10.4L8.9 8.9L10.4 7.9L12.2 7.4L14.2 7.3L16.1 7.4L17.8 7.4L19.3 7.0L20.6 6.2L21.9 5.0L23.2 3.6L24.6 2.3L26.3 1.3Z";

//! Scene units in a pixel
double unit_of_pixel(etl::loose_handle<CanvasView> cv)
{
	const double pw = cv ? std::fabs(cv->get_canvas()->rend_desc().get_pw()) : 0.0;
	return pw > 1e-12 ? pw : 1.0/60.0;
}

//! A number as the design writes it: comma decimals and a true minus
String shown_number(double v, int digits, const char* unit)
{
	String s = strprintf("%.*f", digits, v);
	for (char& c : s) if (c == '.') c = ',';
	if (!s.empty() && s[0] == '-') s = "\xe2\x88\x92" + s.substr(1);
	return s + unit;
}

bool read_number(String s, double& v)
{
	for (size_t p; (p = s.find("\xe2\x88\x92")) != String::npos; ) s.replace(p, 3, "-");
	String clean;
	for (char c : s) if ((c >= '0' && c <= '9') || c == '-' || c == '.' || c == ',') clean += c == ',' ? '.' : c;
	if (clean.empty()) return false;
	// No strtod: it follows the locale
	double sign = 1, value = 0, scale = 1;
	size_t i = 0;
	if (clean[i] == '-') { sign = -1; ++i; }
	bool any = false;
	for (; i < clean.size() && clean[i] != '.'; ++i) if (clean[i] != '-') { value = value*10 + (clean[i] - '0'); any = true; }
	if (i < clean.size() && clean[i] == '.')
		for (++i; i < clean.size(); ++i) if (clean[i] != '-' && clean[i] != '.') { scale /= 10; value += (clean[i] - '0')*scale; any = true; }
	v = sign*value;
	return any;
}

bool get_transformation(const Layer::Handle& layer, Transformation& t, Time time)
{
	if (!layer || !layer->get_param_list().count("transformation")) return false;
	synfigapp::ValueDesc vd(layer, "transformation");
	ValueBase v = vd.get_value(time);
	if (v.get_type() != type_transformation) return false;
	t = v.get(Transformation());
	return true;
}

//! The rotation limit of a layer: its transformation is a composite whose angle is a Range
struct RotationLimit {
	ValueNode_Composite::Handle composite;
	ValueNode_Range::Handle range;
	bool on() const { return bool(range); }
};

RotationLimit read_limit(const Layer::Handle& layer)
{
	RotationLimit r;
	if (!layer || !layer->get_param_list().count("transformation")) return r;
	synfigapp::ValueDesc vd(layer, "transformation");
	if (!vd.is_value_node()) return r;
	r.composite = ValueNode_Composite::Handle::cast_dynamic(vd.get_value_node());
	if (r.composite) {
		const int angle = r.composite->get_link_index_from_name("angle");
		if (angle >= 0) r.range = ValueNode_Range::Handle::cast_dynamic(r.composite->get_link(angle));
	}
	return r;
}

double link_degrees(const LinkableValueNode::Handle& node, const char* name, Time t)
{
	return Angle::deg((*node->get_link(name))(t).get(Angle())).get();
}

bool convert(etl::loose_handle<CanvasView> cv, const synfigapp::ValueDesc& vd, const char* type)
{
	synfigapp::Action::Handle action = synfigapp::Action::create("ValueDescConvert");
	if (!action) return false;
	action->set_param("canvas", cv->get_canvas());
	action->set_param("canvas_interface", cv->canvas_interface());
	action->set_param("value_desc", vd);
	action->set_param("type", String(type));
	action->set_param("time", cv->get_time());
	return action->is_ready() && cv->canvas_interface()->get_instance()->perform_action(action);
}

} // namespace

Dock_NodeProps::Dock_NodeProps():
	Dock_CanvasSpecific("node_props", _("Node Properties"), "node_view_icon"),
	box_(Gtk::ORIENTATION_VERTICAL, 14)
{
	add_class(box_, "lb-props-no");
	add_class(kind_, "lb-props-tipo");
	add_class(name_, "lb-props-nome");
	kind_.set_halign(Gtk::ALIGN_START);
	name_.set_halign(Gtk::ALIGN_START);
	name_.set_ellipsize(Pango::ELLIPSIZE_END);
	// Badge, then the kind over the name
	auto head = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 14));
	badge_ = Gtk::manage(new Gtk::DrawingArea());
	badge_->set_size_request(56, 56);
	badge_->signal_draw().connect([this](const Cairo::RefPtr<Cairo::Context>& cr) {
		cr->begin_new_path();
		lullaby_icons::append_svg_path(cr, kBadge);
		Gdk::Cairo::set_source_rgba(cr, lullaby_icons::theme_color(*badge_, "lb_rosa", "#E596C4"));
		cr->fill();
		cr->translate(14, 14);
		lullaby_icons::draw_line_icon(cr, badge_icon_, 28, lullaby_icons::theme_color(*badge_, "lb_sobre_azul", "#10242A"));
		return true;
	});
	head->pack_start(*badge_, false, false, 0);
	auto names = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 0));
	names->set_valign(Gtk::ALIGN_CENTER);
	names->pack_start(kind_, false, false, 0);
	names->pack_start(name_, false, false, 0);
	head->pack_start(*names, true, true, 0);
	box_.pack_start(*head, false, false, 0);

	empty_.set_text(_("Choose a node to see its place, turn and size."));
	empty_.set_line_wrap(true);
	empty_.set_max_width_chars(36);
	empty_.set_xalign(0);
	empty_.set_halign(Gtk::ALIGN_START);
	add_class(empty_, "lb-props-vazio");
	box_.pack_start(empty_, false, false, 0);

	// Two rows of three fields, labels over them
	auto grid = Gtk::manage(new Gtk::Grid());
	grid->set_column_spacing(8);
	grid->set_row_spacing(14);
	grid->set_column_homogeneous(true);
	auto time_of = [this]() {
		etl::loose_handle<CanvasView> cv = get_canvas_view();
		return cv ? cv->get_time() : Time(0);
	};
	auto change_transformation = [this, time_of](const Layer::Handle& layer, std::function<void(Transformation&)> edit) {
		etl::loose_handle<synfigapp::CanvasInterface> ci = get_canvas_interface();
		Transformation t;
		if (!ci || !get_transformation(layer, t, time_of())) return;
		const Transformation old = t;
		edit(t);
		RotationLimit limit = read_limit(layer);
		if (!limit.composite) {
			ci->change_value(synfigapp::ValueDesc(layer, "transformation"), ValueBase(t));
			return;
		}
		// A composite: change only the parts that moved; a limited angle moves its Range's link
		auto part = [&](const char* name, const ValueBase& v) {
			const int i = limit.composite->get_link_index_from_name(name);
			if (i >= 0) ci->change_value(synfigapp::ValueDesc(LinkableValueNode::Handle(limit.composite), i), v);
		};
		if (old.offset != t.offset) part("offset", ValueBase(t.offset));
		if (old.scale != t.scale) part("scale", ValueBase(t.scale));
		if (old.angle != t.angle) {
			if (limit.on()) {
				const double lo = link_degrees(limit.range, "min", time_of()), hi = link_degrees(limit.range, "max", time_of());
				const double v = std::max(lo, std::min(hi, double(Angle::deg(t.angle).get())));
				ci->change_value(synfigapp::ValueDesc(LinkableValueNode::Handle(limit.range),
					limit.range->get_link_index_from_name("link")), ValueBase(Angle(Angle::deg(v))));
			} else {
				part("angle", ValueBase(t.angle));
			}
		}
	};
	struct Def { const char* label; int digits; const char* unit;
		std::function<bool(const Layer::Handle&, double&)> get; std::function<void(const Layer::Handle&, double)> set; };
	std::vector<Def> defs = {
		{ N_("Position X"), 1, "",
		  [this, time_of](const Layer::Handle& l, double& v) { Transformation t; if (!get_transformation(l, t, time_of())) return false; v = t.offset[0] / unit_of_pixel(get_canvas_view()); return true; },
		  [this, change_transformation](const Layer::Handle& l, double v) { const double u = unit_of_pixel(get_canvas_view()); change_transformation(l, [u, v](Transformation& t) { t.offset[0] = v*u; }); } },
		{ N_("Position Y"), 1, "",
		  [this, time_of](const Layer::Handle& l, double& v) { Transformation t; if (!get_transformation(l, t, time_of())) return false; v = t.offset[1] / unit_of_pixel(get_canvas_view()); return true; },
		  [this, change_transformation](const Layer::Handle& l, double v) { const double u = unit_of_pixel(get_canvas_view()); change_transformation(l, [u, v](Transformation& t) { t.offset[1] = v*u; }); } },
		{ N_("Position Z"), 1, "",
		  [time_of](const Layer::Handle& l, double& v) { if (!l->get_param_list().count("z_depth")) return false; v = synfigapp::ValueDesc(l, "z_depth").get_value(time_of()).get(Real()); return true; },
		  [this](const Layer::Handle& l, double v) { if (auto ci = get_canvas_interface()) ci->change_value(synfigapp::ValueDesc(l, "z_depth"), ValueBase(Real(v))); } },
		{ N_("Rotation"), 1, "\xc2\xb0",
		  [time_of](const Layer::Handle& l, double& v) { Transformation t; if (!get_transformation(l, t, time_of())) return false; v = Angle::deg(t.angle).get(); return true; },
		  [change_transformation](const Layer::Handle& l, double v) { change_transformation(l, [v](Transformation& t) { t.angle = Angle::deg(v); }); } },
		{ N_("Scale X"), 0, "%",
		  [time_of](const Layer::Handle& l, double& v) { Transformation t; if (!get_transformation(l, t, time_of())) return false; v = t.scale[0]*100; return true; },
		  [change_transformation](const Layer::Handle& l, double v) { change_transformation(l, [v](Transformation& t) { t.scale[0] = v/100; }); } },
		{ N_("Scale Y"), 0, "%",
		  [time_of](const Layer::Handle& l, double& v) { Transformation t; if (!get_transformation(l, t, time_of())) return false; v = t.scale[1]*100; return true; },
		  [change_transformation](const Layer::Handle& l, double v) { change_transformation(l, [v](Transformation& t) { t.scale[1] = v/100; }); } },
	};
	for (size_t i = 0; i < defs.size(); ++i) {
		auto cell = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 4));
		auto l = Gtk::manage(new Gtk::Label(_(defs[i].label)));
		l->set_halign(Gtk::ALIGN_START);
		add_class(*l, "lb-props-rotulo");
		auto e = Gtk::manage(new Gtk::Entry());
		add_class(*e, "lb-props-campo");
		e->set_width_chars(1);
		cell->pack_start(*l, false, false, 0);
		cell->pack_start(*e, false, false, 0);
		grid->attach(*cell, i % 3, i / 3, 1, 1);
		fields_.push_back({ e, defs[i].get, defs[i].set, defs[i].digits, defs[i].unit });
		const size_t index = i;
		auto commit = [this, index]() {
			if (syncing_) return;
			Layer::Handle l = layer();
			double v;
			if (l && read_number(fields_[index].entry->get_text(), v)) fields_[index].set(l, v);
			// Show what the node took (a limit may have stopped it), also in this field
			force_ = true;
			refresh();
			force_ = false;
		};
		e->signal_activate().connect(commit);
		e->signal_focus_out_event().connect([commit](GdkEventFocus*) { commit(); return false; });
	}
	fields_box_ = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 0));
	fields_box_->pack_start(*grid, false, false, 0);

	// Rotation limit (screen 05): the smallest turn, a gauge of the current one, the largest
	{
		auto row = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 6));
		row->set_margin_top(14);
		auto head = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
		auto l = Gtk::manage(new Gtk::Label(_("Rotation limit")));
		l->set_halign(Gtk::ALIGN_START);
		add_class(*l, "lb-props-rotulo");
		head->pack_start(*l, false, false, 0);
		limit_off_ = Gtk::manage(new Gtk::Button(_("Remove")));
		limit_off_->set_relief(Gtk::RELIEF_NONE);
		limit_off_->set_tooltip_text(_("Let this node turn freely again"));
		add_class(*limit_off_, "lb-props-limite-tirar");
		limit_off_->signal_clicked().connect([this]() { Glib::signal_idle().connect_once([this]() { remove_limit(); }); });
		head->pack_end(*limit_off_, false, false, 0);
		row->pack_start(*head, false, false, 0);

		auto line = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 14));
		line->set_size_request(-1, 48);
		auto end = [this](Gtk::Entry*& e, bool is_min) {
			e = Gtk::manage(new Gtk::Entry());
			add_class(*e, "lb-props-limite");
			e->set_width_chars(5);
			e->set_alignment(is_min ? 0.0 : 1.0);
			e->set_has_frame(false);
			e->set_tooltip_text(is_min ? _("The smallest turn of this node") : _("The largest turn of this node"));
			auto commit = [this, e, is_min]() {
				if (syncing_) return;
				double v;
				if (read_number(e->get_text(), v)) set_limit_end(is_min, v);
				force_ = true;
				refresh();
				force_ = false;
			};
			e->signal_activate().connect(commit);
			e->signal_focus_out_event().connect([commit](GdkEventFocus*) { commit(); return false; });
		};
		end(limit_min_, true);
		end(limit_max_, false);
		limit_gauge_ = Gtk::manage(new Gtk::DrawingArea());
		limit_gauge_->set_size_request(-1, 36);
		limit_gauge_->set_valign(Gtk::ALIGN_CENTER);
		limit_gauge_->signal_draw().connect([this](const Cairo::RefPtr<Cairo::Context>& cr) {
			const double w = limit_gauge_->get_allocated_width(), y = 0.5*limit_gauge_->get_allocated_height() - 8;
			auto pill = [&cr](double x, double y, double w, double h, double rl, double rr) {
				cr->begin_new_sub_path();
				cr->arc(x + w - rr, y + rr, rr, -M_PI/2, 0); cr->arc(x + w - rr, y + h - rr, rr, 0, M_PI/2);
				cr->arc(x + rl, y + h - rl, rl, M_PI/2, M_PI); cr->arc(x + rl, y + rl, rl, M_PI, 3*M_PI/2);
				cr->close_path();
			};
			pill(0, y, w, 16, 8, 8);
			Gdk::Cairo::set_source_rgba(cr, lullaby_icons::theme_color(*limit_gauge_, "lb_controle", "#29454E"));
			cr->fill();
			if (limit_fraction_ < 0) return true;
			const double f = std::max(0.0, std::min(1.0, limit_fraction_));
			if (f*w > 11) {
				pill(0, y, f*w - 3, 16, 8, 3);
				Gdk::Cairo::set_source_rgba(cr, lullaby_icons::theme_color(*limit_gauge_, "lb_azul", "#73A7B3"));
				cr->fill();
			}
			const double mx = std::max(0.0, std::min(w - 6, f*w));
			pill(mx, y - 10, 6, 36, 3, 3);
			Gdk::Cairo::set_source_rgba(cr, lullaby_icons::theme_color(*limit_gauge_, "lb_texto", "#FFF7EE"));
			cr->fill();
			return true;
		});
		line->pack_start(*limit_min_, false, false, 0);
		line->pack_start(*limit_gauge_, true, true, 0);
		line->pack_start(*limit_max_, false, false, 0);
		row->pack_start(*line, false, false, 0);
		fields_box_->pack_start(*row, false, false, 0);
	}
	box_.pack_start(*fields_box_, false, false, 0);

	// New Bone | Link Drawing | Reset Pose
	actions_ = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
	actions_->set_homogeneous(true);

	auto action = [this](const char* label, const char* tip, const char* shape, std::function<void()> run) {
		auto b = Gtk::manage(new Gtk::Button(_(label)));
		b->set_tooltip_text(_(tip));
		// Narrow windows: the name shortens instead of widening the panel
		if (auto l = dynamic_cast<Gtk::Label*>(b->get_child())) { l->set_ellipsize(Pango::ELLIPSIZE_END); l->set_width_chars(1); }
		add_class(*b, "lb-props-acao");
		add_class(*b, shape);
		b->signal_clicked().connect(run);
		actions_->pack_start(*b, true, true, 0);
		return b;
	};
	action(N_("New Bone"), N_("Choose the Skeleton tool and draw a bone on the stage"), "primeiro", []() {
		if (App::main_window) App::main_window->mesa().select_tool("skeleton");
	});
	link_ = action(N_("Link Drawing"), N_("Make the selected drawing follow the active bone"), "meio", [this]() { link_drawing(); });
	action(N_("Reset pose"), N_("Put the selected node back in place: no move, no turn, full size"), "ultimo", [this]() { reset_pose(); });
	box_.pack_end(*actions_, false, false, 0);

	box_.set_margin_start(20);
	box_.set_margin_end(20);
	box_.set_margin_top(18);
	box_.set_margin_bottom(18);
	// Short windows (1366 × 768): the panel scrolls instead of cutting its buttons
	auto scroll = Gtk::manage(new Gtk::ScrolledWindow());
	scroll->set_policy(Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
	scroll->set_propagate_natural_height(false);
	scroll->add(box_);
	if (auto vp = dynamic_cast<Gtk::Viewport*>(scroll->get_child())) vp->set_shadow_type(Gtk::SHADOW_NONE);
	add(*scroll);
	scroll->show();
	box_.show_all();
}

Dock_NodeProps::~Dock_NodeProps()
{
	selection_connection_.disconnect();
	time_connection_.disconnect();
	changed_connection_.disconnect();
}

void
Dock_NodeProps::changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view)
{
	selection_connection_.disconnect();
	time_connection_.disconnect();
	changed_connection_.disconnect();
	if (canvas_view) {
		selection_connection_ = canvas_view->signal_layer_selection_changed().connect(sigc::mem_fun(*this, &Dock_NodeProps::refresh));
		time_connection_ = canvas_view->time_model()->signal_time_changed().connect(sigc::mem_fun(*this, &Dock_NodeProps::refresh));
		changed_connection_ = canvas_view->canvas_interface()->signal_layer_param_changed().connect(
			sigc::hide(sigc::hide(sigc::mem_fun(*this, &Dock_NodeProps::refresh))));
	}
	refresh();
}

Layer::Handle
Dock_NodeProps::layer() const
{
	etl::loose_handle<CanvasView> cv = const_cast<Dock_NodeProps*>(this)->get_canvas_view();
	return cv ? cv->get_selection_manager()->get_selected_layer() : Layer::Handle();
}

void
Dock_NodeProps::refresh()
{
	Layer::Handle l = layer();
	empty_.set_visible(!l);
	badge_->set_visible(bool(l));
	fields_box_->set_visible(bool(l));
	actions_->set_sensitive(bool(l));
	if (!l) {
		kind_.set_text(_("Node Properties"));
		name_.set_text("");
		return;
	}
	// "Peg, child of Body": groups move what they hold; skeleton deformations bend it
	String kind = _("Drawing");
	badge_icon_ = "tool-pencil";
	if (l->get_name() == "skeleton_deformation") { kind = _("Deformer"); badge_icon_ = "node-deformer"; }
	else if (etl::handle<Layer_PasteCanvas>::cast_dynamic(l)) { kind = _("Peg"); badge_icon_ = "node-peg"; }
	badge_->queue_draw();
	Layer::Handle parent(l->get_parent_paste_canvas_layer());
	kind_.set_text(parent ? strprintf(_("%s, child of %s"), kind.c_str(), parent->get_non_empty_description().c_str()) : kind);
	name_.set_text(l->get_non_empty_description());

	syncing_ = true;
	for (Field& f : fields_) {
		double v = 0;
		const bool ok = f.get(l, v);
		f.entry->set_sensitive(ok);
		if (force_ || !f.entry->has_focus())
			f.entry->set_text(ok ? shown_number(v, f.digits, f.unit) : "\xe2\x80\x94");
	}
	{
		RotationLimit limit = read_limit(l);
		const bool can = l->get_param_list().count("transformation") > 0;
		const Time t = get_canvas_view() ? get_canvas_view()->get_time() : Time(0);
		limit_min_->set_sensitive(can);
		limit_max_->set_sensitive(can);
		limit_off_->set_visible(limit.on());
		limit_fraction_ = -1;
		if (limit.on()) {
			const double lo = link_degrees(limit.range, "min", t), hi = link_degrees(limit.range, "max", t);
			const double now = Angle::deg((*limit.range)(t).get(Angle())).get();
			if (force_ || !limit_min_->has_focus()) limit_min_->set_text(shown_number(lo, 0, "\xc2\xb0"));
			if (force_ || !limit_max_->has_focus()) limit_max_->set_text(shown_number(hi, 0, "\xc2\xb0"));
			limit_fraction_ = hi > lo ? (now - lo)/(hi - lo) : 0.5;
		} else {
			if (force_ || !limit_min_->has_focus()) limit_min_->set_text("");
			if (force_ || !limit_max_->has_focus()) limit_max_->set_text("");
			limit_min_->set_placeholder_text(_("Min"));
			limit_max_->set_placeholder_text(_("Max"));
		}
		limit_gauge_->queue_draw();
	}
	syncing_ = false;
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	const bool bone = cv && cv->get_work_area() && cv->get_work_area()->get_active_bone_value_node();
	link_->set_sensitive(bone);
	link_->set_tooltip_text(bone ? _("Make the selected drawing follow the active bone")
		: _("Right-click a bone on the stage and choose Make Active Bone first"));
}

bool
Dock_NodeProps::link_to_active_bone(etl::loose_handle<CanvasView> cv)
{
	Layer::Handle l = cv ? cv->get_selection_manager()->get_selected_layer() : Layer::Handle();
	if (!cv || !l || !cv->get_work_area()) return false;
	ValueNode::LooseHandle bone = cv->get_work_area()->get_active_bone_value_node();
	if (!bone) return false;
	const char* param = l->get_param_list().count("transformation") ? "transformation" : "origin";
	if (!l->get_param_list().count(param)) return false;
	synfigapp::Action::Handle action = synfigapp::Action::create("ValueDescBoneLink");
	if (!action) return false;
	// The bone comes as one of its own links; the drawing's place is what gets linked to it
	LinkableValueNode::Handle bone_node = LinkableValueNode::Handle::cast_dynamic(ValueNode::Handle(bone));
	if (!bone_node) return false;
	action->set_param("canvas", cv->get_canvas());
	action->set_param("canvas_interface", cv->canvas_interface());
	action->set_param("value_desc", synfigapp::ValueDesc(bone_node, 0));
	action->set_param("selected_value_desc", synfigapp::ValueDesc(l, param));
	action->set_param("time", cv->get_time());
	return action->is_ready() && cv->canvas_interface()->get_instance()->perform_action(action);
}

void
Dock_NodeProps::link_drawing()
{
	link_to_active_bone(get_canvas_view());
	refresh();
}

void
Dock_NodeProps::reset_pose()
{
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	Layer::Handle l = layer();
	if (!cv || !l || !l->get_param_list().count("transformation")) return;
	cv->canvas_interface()->change_value(synfigapp::ValueDesc(l, "transformation"), ValueBase(Transformation()));
	refresh();
}

void
Dock_NodeProps::set_limit_end(bool is_min, double degrees)
{
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	Layer::Handle l = layer();
	if (!cv || !l || !l->get_param_list().count("transformation")) return;
	const Time t = cv->get_time();
	Transformation now;
	if (!get_transformation(l, now, t)) return;
	RotationLimit limit = read_limit(l);
	double lo, hi;
	if (limit.on()) {
		lo = link_degrees(limit.range, "min", t);
		hi = link_degrees(limit.range, "max", t);
	} else {
		// A new limit: a quarter turn each way from where the node is
		const double a = Angle::deg(now.angle).get();
		lo = a - 90;
		hi = a + 90;
	}
	(is_min ? lo : hi) = degrees;
	if (lo > hi) std::swap(lo, hi);

	synfigapp::Action::PassiveGrouper group(cv->canvas_interface()->get_instance().get(), _("Set Rotation Limit"));
	if (!limit.composite) {
		convert(cv, synfigapp::ValueDesc(l, "transformation"), "composite");
		limit = read_limit(l);
		if (!limit.composite) return;
	}
	if (!limit.on()) {
		convert(cv, synfigapp::ValueDesc(LinkableValueNode::Handle(limit.composite),
			limit.composite->get_link_index_from_name("angle")), "range");
		limit = read_limit(l);
		if (!limit.on()) return;
	}
	auto set = [&](const char* name, double v) {
		cv->canvas_interface()->change_value(synfigapp::ValueDesc(LinkableValueNode::Handle(limit.range),
			limit.range->get_link_index_from_name(name)), ValueBase(Angle(Angle::deg(v))));
	};
	set("min", lo);
	set("max", hi);
}

void
Dock_NodeProps::remove_limit()
{
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	Layer::Handle l = layer();
	RotationLimit limit = read_limit(l);
	if (!cv || !limit.on()) return;
	// The angle keeps the turn it has now, without the limit
	synfigapp::Action::Handle action = synfigapp::Action::create("ValueDescDisconnect");
	if (!action) return;
	action->set_param("canvas", cv->get_canvas());
	action->set_param("canvas_interface", cv->canvas_interface());
	action->set_param("value_desc", synfigapp::ValueDesc(LinkableValueNode::Handle(limit.composite),
		limit.composite->get_link_index_from_name("angle")));
	action->set_param("time", cv->get_time());
	if (action->is_ready()) cv->canvas_interface()->get_instance()->perform_action(action);
	refresh();
}
