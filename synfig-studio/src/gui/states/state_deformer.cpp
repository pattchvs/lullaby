/* === S Y N F I G ========================================================= */
/*!	\file states/state_deformer.cpp
**	\brief Tool to create curve deformers over Node View drawings
**
**	\legal
**	Copyright (c) 2026 Lullaby contributors
**
**	This file is part of Synfig.
**
**	Synfig is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	Synfig is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with Synfig.  If not, see <https://www.gnu.org/licenses/>.
**	\endlegal
*/
/* ========================================================================= */

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include <gui/states/state_deformer.h>

#include <gdk/gdkkeysyms.h>

#include <gui/app.h>
#include <gui/canvasview.h>
#include <gui/docks/dialog_tooloptions.h>
#include <gui/docks/dock_toolbox.h>
#include <gui/event_keyboard.h>
#include <gui/event_mouse.h>
#include <gui/localization.h>
#include <gui/states/state_normal.h>
#include <gui/workarea.h>

#include <synfigapp/nodeviewmodel.h>

#endif

using namespace synfig;
using namespace studio;

StateDeformer studio::state_deformer;

/*!	With a drawing selected, clicks place the points of a new deformer.
**	With a deformer selected, its rest curve can be adjusted.
*/
class studio::StateDeformer_Context : public sigc::trackable
{
	CanvasView::Handle canvas_view_;
	CanvasView::IsWorking is_working;
	bool prev_workarea_layer_status_;
	LockDucks lock_ducks; //!< keeps the handles of the selected layer away; must outlive duckmatic_push
	Duckmatic::Push duckmatic_push;

	std::vector<Point> points;
	std::vector<Vector> tangents;
	Layer::Handle deformer; //!< its rest curve is being adjusted
	bool creating;
	bool dragging_handle;
	Point drag_anchor;

	Gtk::Grid options_grid;
	Gtk::Label title_label;
	Gtk::Label help_label;
	Gtk::ComboBoxText mode_combo;
	Gtk::SpinButton radius_spin;
	Gtk::CheckButton create_group_chk;
	Gtk::CheckButton show_all_chk;
	Gtk::CheckButton show_roi_chk;
	Gtk::CheckButton lasso_chk;
	Gtk::CheckButton offset_following_chk;
	Gtk::Button show_selected_btn;
	Gtk::Button add_articulation_btn;

	WorkArea* get_work_area() const { return canvas_view_->get_work_area(); }

	Layer::Handle get_selected_layer() const
		{ return canvas_view_->get_selection_manager()->get_selected_layer(); }

	void refresh_tool_options();
	void refresh_ducks();
	void read_selection();
	bool on_duck_change(const Duck& duck, int index);
	//! Create the deformer and go to the Transform tool, ready to pose it.
	void create();

public:
	StateDeformer_Context(CanvasView* canvas_view);
	~StateDeformer_Context();

	Smach::event_result event_stop_handler(const Smach::event& x);
	Smach::event_result event_refresh_handler(const Smach::event& x);
	Smach::event_result event_layer_selection_changed_handler(const Smach::event& x);
	Smach::event_result event_mouse_click_handler(const Smach::event& x);
	Smach::event_result event_mouse_motion_handler(const Smach::event& x);
	Smach::event_result event_mouse_release_handler(const Smach::event& x);
	Smach::event_result event_mouse_doubleclick_handler(const Smach::event& x);
	Smach::event_result event_key_press_handler(const Smach::event& x);
	Smach::event_result event_refresh_tool_options(const Smach::event& x);
};

StateDeformer::StateDeformer():
	Smach::state<StateDeformer_Context>("deformer", N_("Deformer Tool"))
{
	insert(event_def(EVENT_LAYER_SELECTION_CHANGED, &StateDeformer_Context::event_layer_selection_changed_handler));
	insert(event_def(EVENT_STOP, &StateDeformer_Context::event_stop_handler));
	insert(event_def(EVENT_REFRESH, &StateDeformer_Context::event_refresh_handler));
	insert(event_def(EVENT_REFRESH_DUCKS, &StateDeformer_Context::event_refresh_handler));
	insert(event_def(EVENT_WORKAREA_MOUSE_BUTTON_DOWN, &StateDeformer_Context::event_mouse_click_handler));
	insert(event_def(EVENT_WORKAREA_MOUSE_MOTION, &StateDeformer_Context::event_mouse_motion_handler));
	insert(event_def(EVENT_WORKAREA_MOUSE_BUTTON_UP, &StateDeformer_Context::event_mouse_release_handler));
	insert(event_def(EVENT_WORKAREA_MOUSE_2BUTTON_DOWN, &StateDeformer_Context::event_mouse_doubleclick_handler));
	insert(event_def(EVENT_WORKAREA_KEY_DOWN, &StateDeformer_Context::event_key_press_handler));
	insert(event_def(EVENT_REFRESH_TOOL_OPTIONS, &StateDeformer_Context::event_refresh_tool_options));
}

void*
StateDeformer::enter_state(studio::CanvasView* machine_context) const
{
	return new StateDeformer_Context(machine_context);
}

StateDeformer_Context::StateDeformer_Context(CanvasView* canvas_view):
	canvas_view_(canvas_view),
	is_working(*canvas_view),
	prev_workarea_layer_status_(get_work_area()->get_allow_layer_clicks()),
	lock_ducks(*canvas_view),
	duckmatic_push(get_work_area()),
	creating(false),
	dragging_handle(false),
	create_group_chk(_("Create Group for New Rig")),
	show_all_chk(_("Show All Manipulators")),
	show_roi_chk(_("Show All Regions of Influence")),
	lasso_chk(_("Lasso Multi-Point Selection")),
	offset_following_chk(_("Offset Following Points (Alt)")),
	show_selected_btn(_("Show Selected Chain Only")),
	add_articulation_btn(_("Add Articulation (Alt+Click)"))
{
	title_label.set_label(_("Deformer Rigging Tool"));
	Pango::AttrList list;
	Pango::AttrInt attr = Pango::Attribute::create_attr_weight(Pango::WEIGHT_BOLD);
	list.insert(attr);
	title_label.set_attributes(list);
	title_label.set_halign(Gtk::ALIGN_START);
	help_label.set_halign(Gtk::ALIGN_START);
	help_label.set_xalign(0.0);
	help_label.set_line_wrap();

	mode_combo.append("auto",        _("Automatic"));
	mode_combo.append("curve",       _("Curve"));
	mode_combo.append("bone",        _("Bone"));
	mode_combo.append("envelope",    _("Envelope"));
	mode_combo.append("game_bone",   _("Game Bone"));
	mode_combo.append("free_form",   _("Free Form"));
	mode_combo.append("shape_aware", _("Shape Aware"));
	mode_combo.set_active_id("auto");

	radius_spin.set_range(0.05, 10.0);
	radius_spin.set_increments(0.05, 0.25);
	radius_spin.set_digits(2);
	radius_spin.set_value(0.50);

	show_all_chk.signal_toggled().connect([this]() {
		if (show_all_chk.get_active()) {
			synfigapp::NodeViewModel model(canvas_view_->canvas_interface());
			if (deformer)
				model.set_active_layer(synfigapp::NodeViewModel::find_graph_layer_of(deformer));
			model.set_deformer_chain_visibility(String(), true);
			refresh_ducks();
		}
	});
	show_selected_btn.signal_clicked().connect([this]() {
		if (!deformer) return;
		synfigapp::NodeViewModel model(canvas_view_->canvas_interface());
		model.set_active_layer(synfigapp::NodeViewModel::find_graph_layer_of(deformer));
		const std::vector<String> ids = model.nodes_using_layers({ deformer });
		if (!ids.empty()) {
			model.set_deformer_chain_visibility(ids.front(), false);
			show_all_chk.set_active(false);
			refresh_ducks();
		}
	});
	add_articulation_btn.signal_clicked().connect([this]() {
		if (!deformer) return;
		synfigapp::NodeViewModel model(canvas_view_->canvas_interface());
		if (model.add_bone_articulation(deformer, 0, 0.5))
			refresh_ducks();
	});

	options_grid.attach(title_label, 0, 0, 2, 1);
	options_grid.attach(help_label, 0, 1, 2, 1);
	options_grid.attach(*Gtk::manage(new Gtk::Label(_("Mode:"), Gtk::ALIGN_START)), 0, 2, 1, 1);
	options_grid.attach(mode_combo, 1, 2, 1, 1);
	options_grid.attach(*Gtk::manage(new Gtk::Label(_("Joint Radius:"), Gtk::ALIGN_START)), 0, 3, 1, 1);
	options_grid.attach(radius_spin, 1, 3, 1, 1);
	options_grid.attach(create_group_chk, 0, 4, 2, 1);
	options_grid.attach(show_all_chk, 0, 5, 2, 1);
	options_grid.attach(show_roi_chk, 0, 6, 2, 1);
	options_grid.attach(lasso_chk, 0, 7, 2, 1);
	options_grid.attach(offset_following_chk, 0, 8, 2, 1);
	options_grid.attach(show_selected_btn, 0, 9, 2, 1);
	options_grid.attach(add_articulation_btn, 0, 10, 2, 1);
	options_grid.set_vexpand(false);
	options_grid.set_border_width(6);
	options_grid.set_row_spacing(6);
	options_grid.set_column_spacing(6);
	options_grid.show_all();

	refresh_tool_options();
	App::dialog_tool_options->present();

	get_work_area()->set_allow_layer_clicks(false);
	get_work_area()->set_cursor(Gdk::CROSSHAIR);
	canvas_view_->set_sensitive_timebar(false);
	read_selection();
	App::dock_toolbox->refresh();
}

StateDeformer_Context::~StateDeformer_Context()
{
	get_work_area()->set_allow_layer_clicks(prev_workarea_layer_status_);
	App::dialog_tool_options->clear();
	get_work_area()->reset_cursor();
	canvas_view_->set_sensitive_timebar(true);
	// Duckmatic::Push brings back the handles from before, maybe of another layer.
	canvas_view_->queue_rebuild_ducks();
	get_work_area()->queue_draw();
	App::dock_toolbox->refresh();
}

void
StateDeformer_Context::refresh_tool_options()
{
	App::dialog_tool_options->clear();
	App::dialog_tool_options->set_widget(options_grid);
	App::dialog_tool_options->set_local_name(_("Deformer Tool"));
	App::dialog_tool_options->set_icon("layer_distortion_curvewarp_icon");
}

void
StateDeformer_Context::read_selection()
{
	points.clear();
	deformer = get_selected_layer();
	if (synfigapp::NodeViewModel::get_rest_points(deformer).empty())
		deformer = Layer::Handle();

	if (deformer)
		help_label.set_label(_("Drag the points to adjust the rest curve. The pose follows until you bend it."));
	else if (synfigapp::NodeViewModel::find_drawing_of(get_selected_layer()))
		help_label.set_label(_("Click the joints over the drawing, such as shoulder, elbow and wrist. Press Enter or double-click to finish, Esc to start over."));
	else
		help_label.set_label(_("Select a Drawing in the Node View to create a deformer, or a deformer to adjust its rest curve."));
	refresh_ducks();
}

void
StateDeformer_Context::refresh_ducks()
{
	get_work_area()->clear_ducks();
	if (deformer)
		points = synfigapp::NodeViewModel::get_rest_points(deformer);

	WorkArea::Duck::Handle previous;
	for (size_t i = 0; i < points.size(); ++i) {
		WorkArea::Duck::Handle duck = new WorkArea::Duck(points[i]);
		duck->set_editable(true);
		duck->set_name(strprintf("deformer-%d", (int)i));
		duck->set_type(i ? Duck::TYPE_VERTEX : Duck::TYPE_FIRST_VERTEX);
		duck->signal_edited().connect(
			sigc::bind(sigc::mem_fun(*this, &StateDeformer_Context::on_duck_change), (int)i));
		get_work_area()->add_duck(duck);
		if (previous) {
			WorkArea::Bezier::Handle bezier(new WorkArea::Bezier());
			bezier->p1 = bezier->c1 = previous;
			bezier->p2 = bezier->c2 = duck;
			get_work_area()->add_bezier(bezier);
		}
		previous = duck;
	}
	get_work_area()->queue_draw();
}

bool
StateDeformer_Context::on_duck_change(const Duck& duck, int index)
{
	if (index >= (int)points.size())
		return false;
	points[index] = duck.get_point();
	if (!deformer)
		return true;
	synfigapp::NodeViewModel model(canvas_view_->canvas_interface());
	return model.move_rest_point_ex(deformer, index, points[index], offset_following_chk.get_active());
}

void
StateDeformer_Context::create()
{
	// The second press of a double click repeats the last point.
	std::vector<Point> clean;
	std::vector<Vector> clean_tan;
	for (size_t i = 0; i < points.size(); ++i) {
		if (clean.empty() || (points[i] - clean.back()).mag() > 4.0*get_work_area()->get_pw()) {
			clean.push_back(points[i]);
			clean_tan.push_back(i < tangents.size() ? tangents[i] : Vector(0.0, 0.0));
		}
	}
	if (deformer || clean.size() < 2)
		return;

	const String mode_id = mode_combo.get_active_id();
	int mode = 0; // Curve
	if (mode_id == "bone") mode = 1;
	else if (mode_id == "envelope") mode = 2;
	else if (mode_id == "game_bone") mode = 3;
	else if (mode_id == "free_form") mode = 4;
	else if (mode_id == "shape_aware") mode = 5;
	else if (mode_id == "auto") {
		// Automatic mode: closed loop (>=4 pts near start) -> Envelope; dragged handles -> Curve; straight -> Bone
		bool has_handles = false;
		for (size_t i = 0; i < clean_tan.size(); ++i)
			if (clean_tan[i].mag_squared() > 1e-4) has_handles = true;
		const bool closed_loop = clean.size() >= 4 && (clean.back() - clean.front()).mag() < 24.0 * get_work_area()->get_pw();
		mode = closed_loop ? 2 : (has_handles ? 0 : 1);
	}

	creating = true;
	synfigapp::NodeViewModel model(canvas_view_->canvas_interface());
	const String id = model.add_deformer(
		get_selected_layer(), clean, mode, create_group_chk.get_active(), radius_spin.get_value(), &clean_tan);
	Layer::Handle layer = id.empty() ? Layer::Handle() : model.find_layer_for_node(id);
	if (layer) {
		canvas_view_->get_selection_manager()->clear_selected_layers();
		canvas_view_->get_selection_manager()->set_selected_layer(layer);
	}
	creating = false;
	if (layer)
		throw &state_normal;
	canvas_view_->get_ui_interface()->error(_("Unable to create the deformer. Select a Drawing in the Node View first."));
}

Smach::event_result
StateDeformer_Context::event_stop_handler(const Smach::event& /*x*/)
{
	if (!deformer)
		points.clear();
	refresh_ducks();
	return Smach::RESULT_ACCEPT;
}

Smach::event_result
StateDeformer_Context::event_refresh_handler(const Smach::event& /*x*/)
{
	refresh_ducks();
	return Smach::RESULT_ACCEPT;
}

Smach::event_result
StateDeformer_Context::event_layer_selection_changed_handler(const Smach::event& /*x*/)
{
	if (!creating)
		read_selection();
	return Smach::RESULT_ACCEPT;
}

Smach::event_result
StateDeformer_Context::event_mouse_click_handler(const Smach::event& x)
{
	const EventMouse& event(*reinterpret_cast<const EventMouse*>(&x));
	if (event.button != BUTTON_LEFT)
		return Smach::RESULT_OK;
	// Alt+click on an existing deformer inserts a Bone/Curve articulation midpoint!
	if (deformer && (event.modifier & Gdk::MOD1_MASK) && points.size() >= 2) {
		int best_seg = 0;
		Real best_t = 0.5;
		Real best_d2 = 1e18;
		for (size_t i = 0; i + 1 < points.size(); ++i) {
			const Vector e = points[i + 1] - points[i];
			const Real el2 = e.mag_squared();
			Real t = el2 > 1e-12 ? ((event.pos - points[i]) * e) / el2 : 0.5;
			t = t < 0.05 ? 0.05 : (t > 0.95 ? 0.95 : t);
			const Point proj = points[i] + e * t;
			const Real d2 = (event.pos - proj).mag_squared();
			if (d2 < best_d2) { best_d2 = d2; best_seg = static_cast<int>(i); best_t = t; }
		}
		synfigapp::NodeViewModel model(canvas_view_->canvas_interface());
		if (model.add_bone_articulation(deformer, best_seg, best_t))
			refresh_ducks();
		return Smach::RESULT_ACCEPT;
	}
	if (!deformer && synfigapp::NodeViewModel::find_drawing_of(get_selected_layer())) {
		drag_anchor = get_work_area()->snap_point_to_grid(event.pos);
		points.push_back(drag_anchor);
		tangents.push_back(Vector(0.0, 0.0));
		dragging_handle = true;
		refresh_ducks();
	}
	return Smach::RESULT_ACCEPT;
}

Smach::event_result
StateDeformer_Context::event_mouse_motion_handler(const Smach::event& x)
{
	if (!dragging_handle || tangents.empty())
		return Smach::RESULT_OK;
	const EventMouse& event(*reinterpret_cast<const EventMouse*>(&x));
	tangents.back() = (event.pos - drag_anchor) * 3.0;
	return Smach::RESULT_ACCEPT;
}

Smach::event_result
StateDeformer_Context::event_mouse_release_handler(const Smach::event& /*x*/)
{
	dragging_handle = false;
	return Smach::RESULT_OK;
}

Smach::event_result
StateDeformer_Context::event_mouse_doubleclick_handler(const Smach::event& x)
{
	const EventMouse& event(*reinterpret_cast<const EventMouse*>(&x));
	if (event.button != BUTTON_LEFT)
		return Smach::RESULT_OK;
	create();
	return Smach::RESULT_ACCEPT;
}

Smach::event_result
StateDeformer_Context::event_key_press_handler(const Smach::event& x)
{
	const EventKeyboard& event(*reinterpret_cast<const EventKeyboard*>(&x));
	switch (event.keyval) {
	case GDK_KEY_Return:
	case GDK_KEY_KP_Enter:
		create();
		return Smach::RESULT_ACCEPT;
	case GDK_KEY_Escape:
		return event_stop_handler(x);
	}
	return Smach::RESULT_OK;
}

Smach::event_result
StateDeformer_Context::event_refresh_tool_options(const Smach::event& /*x*/)
{
	refresh_tool_options();
	return Smach::RESULT_ACCEPT;
}
