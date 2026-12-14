/* === L U L L A B Y ======================================================= */
/*!	\file docks/dock_breakdown.cpp
**	\brief Breakdown Assistant live dock panel and toolbar (T8.3).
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

#include <gui/docks/dock_breakdown.h>

#include <algorithm>
#include <cmath>

#include <glibmm/main.h>
#include <gtkmm/grid.h>
#include <gtkmm/separator.h>

#include <gui/canvasview.h>
#include <gui/docks/dock_nodeview.h>
#include <gui/localization.h>
#include <gui/trees/layertree.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#endif

using namespace synfig;
using namespace synfigapp;
using namespace studio;

namespace {

static const char* kPrefOvershoot  = "breakdown.allow_overshoot";
static const char* kPrefSnap       = "breakdown.snap_handle";
static const char* kPrefAutoApply  = "breakdown.auto_apply";
static const char* kPrefLarge      = "breakdown.large_slider";
static const char* kPrefMode       = "breakdown.selection_mode";
static const char* kPrefNudgeStep  = "breakdown.nudge_step";

} // anonymous namespace

Dock_Breakdown::Dock_Breakdown():
	Dock_CanvasSpecific("breakdown", _("Breakdown Assistant"), "interpolation_type_ease_icon"),
	box_(Gtk::ORIENTATION_VERTICAL, 4),
	options_box_(Gtk::ORIENTATION_VERTICAL, 4),
	overshoot_(_("Allow Overshoot (-125%..+125%)")),
	snap_handle_(_("Snap Handle (5%)")),
	auto_apply_(_("Auto-Apply")),
	large_slider_(_("Large Slider")),
	adj_(Gtk::Adjustment::create(50.0, 0.0, 100.0, 1.0, 5.0, 0.0)),
	slider_(adj_, Gtk::ORIENTATION_HORIZONTAL),
	percent_spin_(adj_, 1.0, 0),
	nudge_minus_("−"),
	nudge_plus_("+"),
	apply_btn_(_("Apply"))
{
	set_name("breakdown_panel");
	get_style_context()->add_class("synfigstudio-efficient-workspace");
	box_.set_border_width(4);

	// 1. Top row: Selection mode + status + Apply + Options popover (⚙)
	Gtk::Box* top_row = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 4));
	mode_combo_.append("auto", _("Auto"));
	mode_combo_.append("timeline", _("Timeline"));
	mode_combo_.append("node", _("Node View"));
	const String saved_mode = synfigapp::Main::settings().get_value(kPrefMode, String("auto"));
	if (!mode_combo_.set_active_id(saved_mode))
		mode_combo_.set_active_id("auto");
	mode_combo_.set_tooltip_text(_("Choose which selection the Breakdown Assistant acts on (Auto, Timeline, or Node View)"));

	status_.set_halign(Gtk::ALIGN_START);
	status_.set_ellipsize(Pango::ELLIPSIZE_END);
	status_.set_opacity(0.82);

	options_btn_.set_label("⚙");
	options_btn_.set_tooltip_text(_("Breakdown options (Overshoot, Snap, Slider Size, Auto-Apply, Nudge Step)"));

	nudge_step_combo_.append("1", "±1%");
	nudge_step_combo_.append("5", "±5%");
	nudge_step_combo_.append("10", "±10%");
	const String saved_step = synfigapp::Main::settings().get_value(kPrefNudgeStep, String("5"));
	if (!nudge_step_combo_.set_active_id(saved_step))
		nudge_step_combo_.set_active_id("5");
	nudge_step_combo_.set_tooltip_text(_("Nudge step size"));

	overshoot_.set_active(synfigapp::Main::settings().get_value(kPrefOvershoot, false));
	snap_handle_.set_active(synfigapp::Main::settings().get_value(kPrefSnap, true));
	auto_apply_.set_active(synfigapp::Main::settings().get_value(kPrefAutoApply, true));
	large_slider_.set_active(synfigapp::Main::settings().get_value(kPrefLarge, false));

	overshoot_.set_tooltip_text(_("Extend slider range to -125% .. +125% for anticipation and overshoot"));
	snap_handle_.set_tooltip_text(_("Snap slider handle to 5% increments"));
	auto_apply_.set_tooltip_text(_("Apply pose immediately on slider or button changes"));
	large_slider_.set_tooltip_text(_("Use a larger slider handle for easier dragging"));
	apply_btn_.set_tooltip_text(_("Apply current breakdown percentage to selected layers"));

	options_box_.set_border_width(8);
	options_box_.pack_start(overshoot_, false, false, 0);
	options_box_.pack_start(snap_handle_, false, false, 0);
	options_box_.pack_start(large_slider_, false, false, 0);
	options_box_.pack_start(auto_apply_, false, false, 0);
	Gtk::Box* step_row = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 6));
	step_row->pack_start(*manage(new Gtk::Label(_("Nudge step:"))), false, false, 0);
	step_row->pack_end(nudge_step_combo_, false, false, 0);
	options_box_.pack_start(*step_row, false, false, 2);
	options_popover_.add(options_box_);
	options_box_.show_all();
	options_btn_.set_popover(options_popover_);

	top_row->pack_start(mode_combo_, false, false, 0);
	top_row->pack_start(status_, true, true, 2);
	top_row->pack_end(options_btn_, false, false, 0);
	top_row->pack_end(apply_btn_, false, false, 0);
	box_.pack_start(*top_row, false, false, 0);

	// 2. Slider + Nudge + Percent spinbox row
	Gtk::Box* slider_row = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
	slider_.set_draw_value(false);
	slider_.set_hexpand(true);
	slider_.set_tooltip_text(_("Drag to blend pose between previous (0%) and next (100%) keyframes"));

	percent_spin_.set_width_chars(3);
	percent_spin_.set_tooltip_text(_("Breakdown percentage"));

	nudge_minus_.set_tooltip_text(_("Nudge breakdown towards previous keyframe"));
	nudge_plus_.set_tooltip_text(_("Nudge breakdown towards next keyframe"));

	slider_row->pack_start(nudge_minus_, false, false, 0);
	slider_row->pack_start(slider_, true, true, 0);
	slider_row->pack_start(nudge_plus_, false, false, 0);
	slider_row->pack_start(percent_spin_, false, false, 0);
	box_.pack_start(*slider_row, false, false, 0);

	// 3. Position preset buttons in two crisp rows (fits cleanly inside narrow docks)
	Gtk::Box* main_pos_row = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 2));
	main_pos_row->set_homogeneous(true);
	static const int kMainPresets[] = { 0, 25, 50, 75, 100 };
	for (int pct : kMainPresets) {
		Gtk::Button* btn = manage(new Gtk::Button(strprintf("%d", pct)));
		btn->set_tooltip_text(strprintf(_("Set breakdown to %d%%"), pct));
		btn->signal_clicked().connect([this, pct]() {
			set_percent_and_maybe_apply(double(pct), true);
		});
		main_pos_row->pack_start(*btn, true, true, 0);
		pos_buttons_.push_back(std::make_pair(pct, btn));
	}
	box_.pack_start(*main_pos_row, false, false, 0);

	Gtk::Box* over_pos_row = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 2));
	over_pos_row->set_homogeneous(true);
	static const int kOverPresets[] = { -125, -75, -25, 125 };
	for (int pct : kOverPresets) {
		Gtk::Button* btn = manage(new Gtk::Button(strprintf("%+d", pct)));
		btn->set_tooltip_text(strprintf(_("Set breakdown to %d%%"), pct));
		btn->signal_clicked().connect([this, pct]() {
			if (!overshoot_.get_active())
				overshoot_.set_active(true);
			set_percent_and_maybe_apply(double(pct), true);
		});
		over_pos_row->pack_start(*btn, true, true, 0);
		pos_buttons_.push_back(std::make_pair(pct, btn));
	}
	box_.pack_start(*over_pos_row, false, false, 0);

	// Signals
	mode_combo_.signal_changed().connect([this]() {
		synfigapp::Main::settings().set_value(kPrefMode, String(mode_combo_.get_active_id()));
		refresh();
	});
	nudge_step_combo_.signal_changed().connect([this]() {
		synfigapp::Main::settings().set_value(kPrefNudgeStep, String(nudge_step_combo_.get_active_id()));
	});
	overshoot_.signal_toggled().connect([this]() {
		synfigapp::Main::settings().set_value(kPrefOvershoot, overshoot_.get_active());
		update_slider_range();
	});
	snap_handle_.signal_toggled().connect([this]() {
		synfigapp::Main::settings().set_value(kPrefSnap, snap_handle_.get_active());
	});
	large_slider_.signal_toggled().connect([this]() {
		synfigapp::Main::settings().set_value(kPrefLarge, large_slider_.get_active());
		update_slider_size();
	});
	auto_apply_.signal_toggled().connect([this]() {
		synfigapp::Main::settings().set_value(kPrefAutoApply, auto_apply_.get_active());
		apply_btn_.set_sensitive(!auto_apply_.get_active());
	});

	nudge_minus_.signal_clicked().connect([this]() { nudge(-current_nudge_step()); });
	nudge_plus_.signal_clicked().connect([this]() { nudge(current_nudge_step()); });
	apply_btn_.signal_clicked().connect([this]() { apply_percent(adj_->get_value(), true); });

	// Snap slider handle while dragging; apply on release or immediately when auto-apply is active.
	slider_.signal_change_value().connect([this](Gtk::ScrollType, double val) {
		if (snap_handle_.get_active())
			val = std::round(val / 5.0) * 5.0;
		val = std::max(adj_->get_lower(), std::min(adj_->get_upper(), val));
		updating_ui_ = true;
		adj_->set_value(val);
		updating_ui_ = false;
		if (auto_apply_.get_active() && !slider_dragging_)
			apply_percent(val, false);
		return true;
	}, false);

	slider_.add_events(Gdk::BUTTON_PRESS_MASK | Gdk::BUTTON_RELEASE_MASK);
	slider_.signal_button_press_event().connect([this](GdkEventButton*) {
		slider_dragging_ = true;
		return false;
	}, false);
	slider_.signal_button_release_event().connect([this](GdkEventButton*) {
		slider_dragging_ = false;
		if (auto_apply_.get_active())
			apply_percent(adj_->get_value(), true);
		return false;
	}, false);

	percent_spin_.signal_value_changed().connect([this]() {
		if (updating_ui_ || slider_dragging_)
			return;
		if (auto_apply_.get_active())
			apply_percent(percent_spin_.get_value(), false);
	});

	update_slider_range();
	update_slider_size();
	apply_btn_.set_sensitive(!auto_apply_.get_active());
}

Dock_Breakdown::~Dock_Breakdown()
{
	for (sigc::connection& c : connections_)
		c.disconnect();
	refresh_conn_.disconnect();
}

BreakdownSelectionMode
Dock_Breakdown::current_mode() const
{
	const String id = mode_combo_.get_active_id();
	if (id == "timeline")
		return BREAKDOWN_TIMELINE;
	if (id == "node")
		return BREAKDOWN_NODE;
	return BREAKDOWN_AUTO;
}

double
Dock_Breakdown::current_nudge_step() const
{
	const String id = nudge_step_combo_.get_active_id();
	if (id == "1")
		return 1.0;
	if (id == "10")
		return 10.0;
	return 5.0;
}

std::vector<Layer::Handle>
Dock_Breakdown::target_layers()
{
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	if (!cv || !cv->canvas_interface())
		return {};
	const std::vector<Layer::Handle> node_layers = Dock_NodeView::selected_node_layers(cv);
	return Breakdown::resolve_layers(cv->canvas_interface(), current_mode(), node_layers);
}

void
Dock_Breakdown::update_slider_range()
{
	const bool allow = overshoot_.get_active();
	const double lo = allow ? -125.0 : 0.0;
	const double hi = allow ? 125.0 : 100.0;

	updating_ui_ = true;
	adj_->set_lower(lo);
	adj_->set_upper(hi);
	adj_->set_value(std::max(lo, std::min(hi, adj_->get_value())));
	slider_.clear_marks();
	if (allow) {
		slider_.add_mark(-100.0, Gtk::POS_BOTTOM, "");
		slider_.add_mark(0.0, Gtk::POS_BOTTOM, "0");
		slider_.add_mark(50.0, Gtk::POS_BOTTOM, "50");
		slider_.add_mark(100.0, Gtk::POS_BOTTOM, "100");
	} else {
		slider_.add_mark(0.0, Gtk::POS_BOTTOM, "0");
		slider_.add_mark(25.0, Gtk::POS_BOTTOM, "");
		slider_.add_mark(50.0, Gtk::POS_BOTTOM, "50");
		slider_.add_mark(75.0, Gtk::POS_BOTTOM, "");
		slider_.add_mark(100.0, Gtk::POS_BOTTOM, "100");
	}
	for (const auto& entry : pos_buttons_) {
		const bool is_overshoot = (entry.first < 0 || entry.first > 100);
		entry.second->set_opacity((!is_overshoot || allow) ? 1.0 : 0.55);
	}
	updating_ui_ = false;
}

void
Dock_Breakdown::update_slider_size()
{
	const bool large = large_slider_.get_active();
	slider_.set_size_request(large ? 140 : 80, large ? 36 : -1);
}

void
Dock_Breakdown::init_canvas_view_vfunc(CanvasView::LooseHandle /*canvas_view*/)
{ }

void
Dock_Breakdown::changed_canvas_view_vfunc(CanvasView::LooseHandle canvas_view)
{
	for (sigc::connection& c : connections_)
		c.disconnect();
	connections_.clear();
	refresh_conn_.disconnect();
	reset_container();

	if (!canvas_view)
		return;

	if (studio::LayerTree* layers = dynamic_cast<studio::LayerTree*>(canvas_view->get_ext_widget("layers_cmp")))
		connections_.push_back(layers->get_selection()->signal_changed().connect(sigc::mem_fun(*this, &Dock_Breakdown::queue_refresh)));
	connections_.push_back(canvas_view->canvas_interface()->signal_time_changed().connect(sigc::mem_fun(*this, &Dock_Breakdown::queue_refresh)));
	connections_.push_back(canvas_view->canvas_interface()->signal_value_node_changed().connect(sigc::hide(sigc::mem_fun(*this, &Dock_Breakdown::queue_refresh))));
	connections_.push_back(Dock_NodeView::signal_node_selection_changed().connect(sigc::mem_fun(*this, &Dock_Breakdown::queue_refresh)));

	add(box_);
	box_.show_all();
	refresh();
}

void
Dock_Breakdown::queue_refresh()
{
	if (!refresh_conn_.connected())
		refresh_conn_ = Glib::signal_idle().connect([this]() { refresh(); return false; });
}

void
Dock_Breakdown::refresh()
{
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	if (!cv || !cv->canvas_interface()) {
		status_.set_text(_("No active scene"));
		return;
	}
	const std::vector<Layer::Handle> layers = target_layers();
	if (layers.empty()) {
		status_.set_text(_("Select a layer or node"));
		return;
	}
	const int ready = Breakdown::count_ready_params(layers, cv->canvas_interface()->get_time());
	if (ready == 0) {
		status_.set_text(_("Move between two keyframes"));
	} else {
		status_.set_text(strprintf(_("%d layer(s) • %d param(s) ready"), int(layers.size()), ready));
	}
}

void
Dock_Breakdown::apply_percent(double percent, bool announce_empty)
{
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	if (!cv || !cv->canvas_interface())
		return;

	const std::vector<Layer::Handle> layers = target_layers();
	const BreakdownResult res = Breakdown::apply(
		cv->canvas_interface(),
		layers,
		cv->canvas_interface()->get_time(),
		percent );

	if (res.updated_params == 0) {
		status_.set_text(res.message);
		if (announce_empty)
			cv->get_ui_interface()->warning(res.message);
	} else {
		status_.set_text(res.message);
	}
}

void
Dock_Breakdown::set_percent_and_maybe_apply(double percent, bool announce_empty)
{
	percent = std::max(adj_->get_lower(), std::min(adj_->get_upper(), percent));
	updating_ui_ = true;
	adj_->set_value(percent);
	updating_ui_ = false;
	if (auto_apply_.get_active())
		apply_percent(percent, announce_empty);
}

void
Dock_Breakdown::nudge(double delta)
{
	double target = adj_->get_value() + delta;
	if ((target < 0.0 || target > 100.0) && !overshoot_.get_active())
		target = std::max(0.0, std::min(100.0, target));
	set_percent_and_maybe_apply(target, true);
}
