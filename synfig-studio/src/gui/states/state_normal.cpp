/* === S Y N F I G ========================================================= */
/*!	\file state_normal.cpp
**	\brief Template File
**
**	\legal
**	Copyright (c) 2002-2005 Robert B. Quattlebaum Jr., Adrian Bentley
**	Copyright (c) 2007, 2008 Chris Moore
**	Copyright (c) 2009 Nikita Kitaev
**
**	This file is part of Synfig.
**
**	Synfig is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 2 of the License, or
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

/* === H E A D E R S ======================================================= */

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include <gui/states/state_normal.h>

#include <gui/app.h>
#include <gui/canvasview.h>
#include <gui/event_keyboard.h>
#include <gui/event_layerclick.h>
#include <gui/event_mouse.h>
#include <gui/docks/dialog_tooloptions.h>
#include <gui/docks/dock_toolbox.h>
#include <gui/localization.h>
#include <gui/transform_prefs.h>
#include <gui/workarea.h>

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/comboboxtext.h>
#include <gtkmm/menubutton.h>
#include <gtkmm/popover.h>
#include <gtkmm/separator.h>
#include <gtkmm/spinbutton.h>
#include <gtkmm/togglebutton.h>

#include <synfig/angle.h>

#include <synfigapp/layerkeys.h>
#include <synfigapp/lineshapes.h>
#include <synfigapp/main.h>

#endif

/* === U S I N G =========================================================== */

using namespace synfig;
using namespace studio;

/* === M A C R O S ========================================================= */

#ifndef EPSILON
#define EPSILON	0.0000001
#endif

const int GAP = 3;

/* === G L O B A L S ======================================================= */

StateNormal studio::state_normal;

/* === C L A S S E S & S T R U C T S ======================================= */

class DuckDrag_Combo : public DuckDrag_Base
{
	synfig::Vector last_move;
	synfig::Vector drag_offset;
	synfig::Vector center;

	synfig::Angle original_angle;
	synfig::Real original_mag;

	std::vector<synfig::Vector> last_;
	std::vector<synfig::Vector> positions;


	bool bad_drag;
	bool move_only;

	bool is_moving;

public:
	CanvasView* canvas_view_;
	bool scale;
	bool rotate;
	bool skew;
	bool constrain;
	DuckDrag_Combo();
	void begin_duck_drag(Duckmatic* duckmatic, const synfig::Vector& begin);
	bool end_duck_drag(Duckmatic* duckmatic);
	void duck_drag(Duckmatic* duckmatic, const synfig::Vector& vector);

	etl::handle<synfigapp::CanvasInterface> get_canvas_interface()const{return canvas_view_->canvas_interface();}
};


class studio::StateNormal_Context : public sigc::trackable
{
	CanvasView* canvas_view_;

	etl::handle<DuckDrag_Combo> duck_dragger_;

	Gtk::Grid options_grid;
	Gtk::Label title_label;
	Gtk::ToggleButton peg_mode_btn_;
	Gtk::ComboBoxText mode_combo_;
	Gtk::ComboBoxText select_style_combo_;
	Gtk::ComboBoxText layer_scope_combo_;
	Gtk::ComboBoxText bbox_style_combo_;
	Gtk::Button flip_h_btn_;
	Gtk::Button flip_v_btn_;
	Gtk::SpinButton nudge_factor_spin_;
	Gtk::Button nudge_z_fwd_btn_;
	Gtk::Button nudge_z_back_btn_;
	Gtk::CheckButton easy_drag_check_;
	Gtk::CheckButton snap_align_check_;
	Gtk::CheckButton mixed_manip_check_;
	Gtk::CheckButton control_sel_check_;
	Gtk::ToggleButton temp_pivot_btn_;
	Gtk::Button reset_pivot_btn_;
	Gtk::CheckButton alt_z_check_;
	Gtk::CheckButton rot_lever_check_;
	Gtk::MenuButton reposition_menu_btn_;
	Gtk::Popover reposition_popover_;
	Gtk::SpinButton repos_dx_spin_;
	Gtk::SpinButton repos_dy_spin_;
	Gtk::SpinButton repos_angle_spin_;
	Gtk::SpinButton repos_scale_spin_;
	Gtk::CheckButton repos_synced_check_;
	Gtk::Button repos_apply_btn_;
	Gtk::Button breakdown_views_btn_;
	Gtk::Label hint_label_;
	TransformPrefs::ToolMode tool_mode_;
	bool updating_ui_;
	bool placing_temp_pivot_;
	bool easy_drag_active_;
	synfig::Point easy_drag_start_;
	synfig::Point easy_drag_last_;

	bool ctrl_pressed;
	bool alt_pressed;
	bool shift_pressed;
	bool space_pressed;

	void set_ctrl_pressed(bool value);
	void set_alt_pressed(bool value);
	void set_shift_pressed(bool value);
	void set_space_pressed(bool value);
	void sync_mode_to_dragger();
	void on_mode_changed();
	void on_flip(bool horizontal);
	void on_nudge_z(int direction);
	void on_reposition_all_drawings();
	void on_breakdown_extra_views();
	void on_selection_changed();

public:

	void refresh_cursor();

	bool get_rotate_flag()const { if(duck_dragger_) return duck_dragger_->rotate; else return false; }
	void set_rotate_flag(bool x) { if(duck_dragger_ && x!=duck_dragger_->rotate)
		                               {duck_dragger_->rotate=x; refresh_cursor();} }

	bool get_scale_flag()const { if(duck_dragger_) return duck_dragger_->scale; else return false; }
	void set_scale_flag(bool x) { if(duck_dragger_ && x!=duck_dragger_->scale)
		                              {duck_dragger_->scale=x; refresh_cursor();} }

	bool get_skew_flag()const { if(duck_dragger_) return duck_dragger_->skew; else return false; }
	void set_skew_flag(bool x) { if(duck_dragger_ && x!=duck_dragger_->skew)
		                             {duck_dragger_->skew=x; refresh_cursor();} }

	bool get_constrain_flag()const { if(duck_dragger_) return duck_dragger_->constrain; else return false; }
	void set_constrain_flag(bool x) { if(duck_dragger_ && x!=duck_dragger_->constrain)
		                                  {duck_dragger_->constrain=x; refresh_cursor();} }

	bool get_alternative_flag()const
	{
		return get_canvas_view()
			&& get_canvas_view()->get_work_area()
			&& get_canvas_view()->get_work_area()->get_alternative_mode();
	}
	void set_alternative_flag(bool x)
	{
		if ( get_canvas_view()
		  && get_canvas_view()->get_work_area()
		  && get_canvas_view()->get_work_area()->get_alternative_mode() != x )
		{
			get_canvas_view()->get_work_area()->set_alternative_mode(x);
			get_canvas_view()->get_work_area()->queue_draw();
			refresh_cursor();
		}
	}

	bool get_lock_animation_flag()const
	{
		return get_canvas_view()
			&& get_canvas_view()->get_work_area()
			&& get_canvas_view()->get_work_area()->get_lock_animation_mode();
	}
	void set_lock_animation_flag(bool x)
	{
		if ( get_canvas_view()
		  && get_canvas_view()->get_work_area()
		  && get_canvas_view()->get_work_area()->get_lock_animation_mode() != x )
		{
			get_canvas_view()->get_work_area()->set_lock_animation_mode(x);
			get_canvas_view()->get_work_area()->queue_draw();
			refresh_cursor();
		}
	}

	StateNormal_Context(CanvasView* canvas_view);

	~StateNormal_Context();

	CanvasView* get_canvas_view()const{return canvas_view_;}
	etl::handle<synfigapp::CanvasInterface> get_canvas_interface()const{return canvas_view_->canvas_interface();}
	synfig::Canvas::Handle get_canvas()const{return canvas_view_->get_canvas();}
	WorkArea * get_work_area()const{return canvas_view_->get_work_area();}

	Smach::event_result event_stop_handler(const Smach::event& x);
	Smach::event_result event_refresh_handler(const Smach::event& x);
	Smach::event_result event_refresh_ducks_handler(const Smach::event& x);
	Smach::event_result event_undo_handler(const Smach::event& x);
	Smach::event_result event_redo_handler(const Smach::event& x);
	Smach::event_result event_mouse_button_down_handler(const Smach::event& x);
	Smach::event_result event_mouse_button_up_handler(const Smach::event& x);
	Smach::event_result event_multiple_ducks_clicked_handler(const Smach::event& x);
	Smach::event_result event_mouse_motion_handler(const Smach::event& x);
	Smach::event_result event_key_down_handler(const Smach::event& x);
	Smach::event_result event_key_up_handler(const Smach::event& x);
	Smach::event_result event_refresh_tool_options(const Smach::event& x);
	void refresh_tool_options();
	Smach::event_result event_layer_click(const Smach::event& x);

	// T8.7 Contour Editor, Z-Order, Fixed-Step Rotate, Smooth, Centerline, Perspective
	Gtk::MenuButton contour_tools_menu_btn_;
	Gtk::Popover contour_tools_popover_;
	Gtk::CheckButton show_contour_ctrl_check_;
	Gtk::CheckButton snap_contour_check_;
	Gtk::ComboBoxText tip_style_combo_;


};	// END of class StateNormal_Context

/* === M E T H O D S ======================================================= */

StateNormal::StateNormal():
	Smach::state<StateNormal_Context>("normal", N_("Transform Tool"))
{
	insert(event_def(EVENT_STOP,&StateNormal_Context::event_stop_handler));
	insert(event_def(EVENT_REFRESH,&StateNormal_Context::event_refresh_handler));
	insert(event_def(EVENT_REFRESH_DUCKS,&StateNormal_Context::event_refresh_ducks_handler));
	insert(event_def(EVENT_UNDO,&StateNormal_Context::event_undo_handler));
	insert(event_def(EVENT_REDO,&StateNormal_Context::event_redo_handler));
	insert(event_def(EVENT_WORKAREA_MOUSE_BUTTON_DOWN,&StateNormal_Context::event_mouse_button_down_handler));
	insert(event_def(EVENT_WORKAREA_MOUSE_BUTTON_UP,&StateNormal_Context::event_mouse_button_up_handler));
	insert(event_def(EVENT_WORKAREA_MULTIPLE_DUCKS_CLICKED,&StateNormal_Context::event_multiple_ducks_clicked_handler));
	insert(event_def(EVENT_REFRESH_TOOL_OPTIONS,&StateNormal_Context::event_refresh_tool_options));
	insert(event_def(EVENT_WORKAREA_MOUSE_MOTION,		&StateNormal_Context::event_mouse_motion_handler));
	insert(event_def(EVENT_WORKAREA_MOUSE_BUTTON_DRAG,	&StateNormal_Context::event_mouse_motion_handler));
	insert(event_def(EVENT_WORKAREA_KEY_DOWN,&StateNormal_Context::event_key_down_handler));
	insert(event_def(EVENT_WORKAREA_KEY_UP,&StateNormal_Context::event_key_up_handler));
	insert(event_def(EVENT_WORKAREA_LAYER_CLICKED,&StateNormal_Context::event_layer_click));

}

StateNormal::~StateNormal()
{
}

void* StateNormal::enter_state(studio::CanvasView* machine_context) const
{
	return new StateNormal_Context(machine_context);
}

void StateNormal_Context::refresh_cursor()
{
	// Check the current state and return when applicable
	synfig::String sname;
	sname=get_canvas_view()->get_smach().get_state_name();
	if (sname!="normal")
			return;

	// Change the cursor based on key flags
	if (get_skew_flag())
	{
		get_work_area()->set_cursor(Gdk::SB_H_DOUBLE_ARROW);
		return;
	}
	if(get_rotate_flag() && !get_scale_flag())
	{
	    //!TODO Do not change the cursor in WorkArea::DragMode mode, but actually not stable enough to catch
	    //! real DRAGBOX mode (go to DRAGNONE too quick)
		get_work_area()->set_cursor(Gdk::EXCHANGE);
		return;
	}
	if(!get_rotate_flag() && get_scale_flag())
	{
		get_work_area()->set_cursor(Gdk::SIZING);
		return;
	}
	if(get_rotate_flag() && get_scale_flag())
	{
		get_work_area()->set_cursor(Gdk::CROSSHAIR);
		return;
	}
	if(get_lock_animation_flag())
	{
		get_work_area()->set_cursor(Gdk::DRAFT_LARGE);
		return;
	}

	// Default cursor for Transform tool
	get_work_area()->set_cursor(Gdk::ARROW);

}

StateNormal_Context::StateNormal_Context(CanvasView* canvas_view):
	canvas_view_(canvas_view),
	duck_dragger_(new DuckDrag_Combo()),
	peg_mode_btn_(_("Peg Selection Mode")),
	flip_h_btn_(_("Flip H")),
	flip_v_btn_(_("Flip V")),
	nudge_z_fwd_btn_(_("-Z")),
	nudge_z_back_btn_(_("+Z")),
	easy_drag_check_(_("Easy Drag")),
	snap_align_check_(_("Snap & Align")),
	mixed_manip_check_(_("Mixed Manipulation")),
	control_sel_check_(_("Control Selection (Lasso)")),
	temp_pivot_btn_(_("Temp Pivot")),
	reset_pivot_btn_(_("Reset Pivot")),
	alt_z_check_(_("Alt+Up/Down nudges Z")),
	rot_lever_check_(_("Rotation Lever")),
	repos_synced_check_(_("Include synced layers")),
	repos_apply_btn_(_("Apply to All Drawings")),
	breakdown_views_btn_(_("Break Down Extra Views")),
	tool_mode_(TransformPrefs::get_tool_mode()),
	updating_ui_(false),
	placing_temp_pivot_(false),
	easy_drag_active_(false),
	ctrl_pressed(),
	alt_pressed(),
	shift_pressed(),
	space_pressed(false)
{
	duck_dragger_->canvas_view_=get_canvas_view();

	// Toolbox widgets
	title_label.set_label(_("Transform Tool"));
	Pango::AttrList list;
	Pango::AttrInt attr = Pango::Attribute::create_attr_weight(Pango::WEIGHT_BOLD);
	list.insert(attr);
	title_label.set_attributes(list);
	title_label.set_hexpand();
	title_label.set_halign(Gtk::ALIGN_START);
	title_label.set_valign(Gtk::ALIGN_CENTER);

	// Peg Selection Mode toggle button
	peg_mode_btn_.set_active(TransformPrefs::get_peg_selection_mode());
	peg_mode_btn_.set_tooltip_text(_("When enabled, clicking a drawing on the stage selects its controlling Peg instead."));
	peg_mode_btn_.signal_toggled().connect([this]() {
		if (!updating_ui_)
			TransformPrefs::set_peg_selection_mode(peg_mode_btn_.get_active());
	});

	// Mode selector (Advanced Animation tools)
	mode_combo_.append("0", _("Transform"));
	mode_combo_.append("1", _("Translate (XYZ)"));
	mode_combo_.append("2", _("Rotate"));
	mode_combo_.append("3", _("Scale"));
	mode_combo_.append("4", _("Skew"));
	mode_combo_.append("5", _("Maintain Size"));
	mode_combo_.set_active_id(synfig::strprintf("%d", int(tool_mode_)));
	mode_combo_.set_hexpand(true);
	mode_combo_.set_tooltip_text(_("Advanced Animation tool mode: Transform, Translate (X/Y/Z), Rotate, Scale, Skew, or Maintain Size (Z with scale compensation)."));
	mode_combo_.signal_changed().connect(sigc::mem_fun(*this, &StateNormal_Context::on_mode_changed));

	// Selection drag style (Marquee / Lasso)
	select_style_combo_.append("0", _("Marquee"));
	select_style_combo_.append("1", _("Lasso"));
	select_style_combo_.set_active_id(synfig::strprintf("%d", int(TransformPrefs::get_select_drag_style())));
	select_style_combo_.set_hexpand(true);
	select_style_combo_.set_tooltip_text(_("Selection region shape: rectangle Marquee or freehand Lasso."));
	select_style_combo_.signal_changed().connect([this]() {
		if (updating_ui_) return;
		const int id = std::atoi(select_style_combo_.get_active_id().c_str());
		TransformPrefs::set_select_drag_style(id == 1 ? TransformPrefs::SELECT_LASSO : TransformPrefs::SELECT_MARQUEE);
	});

	// Layer scope for selecting artwork across layers
	layer_scope_combo_.append("0", _("Selected Layers"));
	layer_scope_combo_.append("1", _("All Visible Layers"));
	layer_scope_combo_.append("2", _("Synced Layers"));
	layer_scope_combo_.set_active_id(synfig::strprintf("%d", int(TransformPrefs::get_select_layer_scope())));
	layer_scope_combo_.set_hexpand(true);
	layer_scope_combo_.set_tooltip_text(_("Choose whether artwork selection targets selected layers, all visible unlocked layers, or synced sibling layers."));
	layer_scope_combo_.signal_changed().connect([this]() {
		if (updating_ui_) return;
		const int id = std::atoi(layer_scope_combo_.get_active_id().c_str());
		if (id >= 0 && id <= 2) {
			TransformPrefs::set_select_layer_scope(static_cast<TransformPrefs::SelectLayerScope>(id));
			canvas_view_->queue_rebuild_ducks();
		}
	});

	// BBox Selection Style
	bbox_style_combo_.append("0", _("Solid Box"));
	bbox_style_combo_.append("1", _("Dashed Box"));
	bbox_style_combo_.append("2", _("Corner Brackets"));
	bbox_style_combo_.append("3", _("Hidden"));
	bbox_style_combo_.set_active_id(synfig::strprintf("%d", int(TransformPrefs::get_bbox_style())));
	bbox_style_combo_.set_hexpand(true);
	bbox_style_combo_.set_tooltip_text(_("Bounding box display style around selected artwork and rigs."));
	bbox_style_combo_.signal_changed().connect([this]() {
		if (updating_ui_) return;
		const int id = std::atoi(bbox_style_combo_.get_active_id().c_str());
		if (id >= 0 && id <= 3) {
			TransformPrefs::set_bbox_style(static_cast<TransformPrefs::BBoxStyle>(id));
			get_work_area()->queue_draw();
		}
	});

	// Flip buttons
	flip_h_btn_.set_tooltip_text(_("Flip selected layers horizontally"));
	flip_v_btn_.set_tooltip_text(_("Flip selected layers vertically"));
	flip_h_btn_.signal_clicked().connect(sigc::bind(sigc::mem_fun(*this, &StateNormal_Context::on_flip), true));
	flip_v_btn_.signal_clicked().connect(sigc::bind(sigc::mem_fun(*this, &StateNormal_Context::on_flip), false));
	auto* flip_row = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, GAP));
	flip_row->pack_start(flip_h_btn_, true, true, 0);
	flip_row->pack_start(flip_v_btn_, true, true, 0);

	// Nudge factor + Z nudge controls
	auto nudge_adj = Gtk::Adjustment::create(TransformPrefs::get_nudge_factor(), 0.1, 100.0, 0.5, 5.0, 0.0);
	nudge_factor_spin_.set_adjustment(nudge_adj);
	nudge_factor_spin_.set_digits(1);
	nudge_factor_spin_.set_width_chars(5);
	nudge_factor_spin_.set_tooltip_text(_("Nudging factor in pixels (Shift+Arrow multiplies by 10)."));
	nudge_factor_spin_.signal_value_changed().connect([this]() {
		if (!updating_ui_)
			TransformPrefs::set_nudge_factor(nudge_factor_spin_.get_value());
	});
	nudge_z_fwd_btn_.set_tooltip_text(_("Nudge selected layers forward on Z (closer to camera)"));
	nudge_z_back_btn_.set_tooltip_text(_("Nudge selected layers backward on Z (away from camera)"));
	nudge_z_fwd_btn_.signal_clicked().connect(sigc::bind(sigc::mem_fun(*this, &StateNormal_Context::on_nudge_z), -1));
	nudge_z_back_btn_.signal_clicked().connect(sigc::bind(sigc::mem_fun(*this, &StateNormal_Context::on_nudge_z), +1));
	auto* nudge_row = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, GAP));
	nudge_row->pack_start(*manage(new Gtk::Label(_("Nudge:"), Gtk::ALIGN_START)), false, false, 0);
	nudge_row->pack_start(nudge_factor_spin_, true, true, 0);
	nudge_row->pack_start(nudge_z_fwd_btn_, false, false, 0);
	nudge_row->pack_start(nudge_z_back_btn_, false, false, 0);

	// Easy Drag + Snap & Align row
	easy_drag_check_.set_active(TransformPrefs::get_easy_drag());
	easy_drag_check_.set_tooltip_text(_("Drag selected layers directly by clicking anywhere on their artwork without grabbing a handle."));
	easy_drag_check_.signal_toggled().connect([this]() {
		if (!updating_ui_)
			TransformPrefs::set_easy_drag(easy_drag_check_.get_active());
	});
	snap_align_check_.set_active(get_work_area()->get_grid_snap() || get_work_area()->get_guide_snap());
	snap_align_check_.set_tooltip_text(_("Snap and align handles to the canvas grid and guides."));
	snap_align_check_.signal_toggled().connect([this]() {
		if (updating_ui_) return;
		const bool on = snap_align_check_.get_active();
		get_work_area()->set_grid_snap(on);
		get_work_area()->set_guide_snap(on);
		get_work_area()->queue_draw();
	});
	auto* drag_snap_row = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, GAP));
	drag_snap_row->pack_start(easy_drag_check_, true, true, 0);
	drag_snap_row->pack_start(snap_align_check_, true, true, 0);

	// Mixed Manipulation & Control Selection Mode
	mixed_manip_check_.set_active(TransformPrefs::get_mixed_manipulation());
	mixed_manip_check_.set_tooltip_text(_("Allow transforming Pegs, drawings, and deformation controls together in one selection."));
	mixed_manip_check_.signal_toggled().connect([this]() {
		if (updating_ui_) return;
		TransformPrefs::set_mixed_manipulation(mixed_manip_check_.get_active());
		canvas_view_->queue_rebuild_ducks();
	});
	control_sel_check_.set_active(TransformPrefs::get_control_selection_mode());
	control_sel_check_.set_tooltip_text(_("Lasso-select deformation control points (Curve Deformer & Skeleton) without selecting background artwork."));
	control_sel_check_.signal_toggled().connect([this]() {
		if (updating_ui_) return;
		TransformPrefs::set_control_selection_mode(control_sel_check_.get_active());
		canvas_view_->queue_rebuild_ducks();
		get_work_area()->queue_draw();
	});

	// Temporary Pivot for multi-layer transforms
	temp_pivot_btn_.set_tooltip_text(_("Click on the stage to set a temporary shared pivot for rotating, scaling, or skewing multiple selected items."));
	temp_pivot_btn_.signal_toggled().connect([this]() {
		placing_temp_pivot_ = temp_pivot_btn_.get_active();
		if (placing_temp_pivot_)
			get_work_area()->set_cursor(Gdk::CROSSHAIR);
		else
			refresh_cursor();
	});
	reset_pivot_btn_.set_tooltip_text(_("Clear the temporary shared pivot and return to the selection center."));
	reset_pivot_btn_.signal_clicked().connect([this]() {
		placing_temp_pivot_ = false;
		temp_pivot_btn_.set_active(false);
		get_work_area()->clear_temp_pivot();
		get_work_area()->queue_draw();
		refresh_cursor();
	});
	auto* pivot_row = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, GAP));
	pivot_row->pack_start(temp_pivot_btn_, true, true, 0);
	pivot_row->pack_start(reset_pivot_btn_, true, true, 0);

	// Alt+Up/Down Z-nudge toggle
	alt_z_check_.set_active(TransformPrefs::get_alt_arrows_nudge_z());
	alt_z_check_.set_tooltip_text(_("Use Alt+Up/Down to nudge selected layers along the Z-axis instead of navigating parent/child nodes."));
	alt_z_check_.signal_toggled().connect([this]() {
		if (!updating_ui_)
			TransformPrefs::set_alt_arrows_nudge_z(alt_z_check_.get_active());
	});

	// Rotation lever toggle
	rot_lever_check_.set_active(TransformPrefs::get_rotation_lever());
	rot_lever_check_.set_tooltip_text(_("Show a long rotation lever on the transform handles."));
	rot_lever_check_.signal_toggled().connect([this]() {
		if (updating_ui_)
			return;
		TransformPrefs::set_rotation_lever(rot_lever_check_.get_active());
		canvas_view_->queue_rebuild_ducks();
		get_work_area()->queue_draw();
	});

	// Reposition All Drawings popover (GTK4-safe, no Dialog::run)
	reposition_menu_btn_.set_label(_("Reposition All Drawings..."));
	reposition_menu_btn_.set_tooltip_text(_("Translate, rotate, or scale artwork across every drawing inside selected Switch layers (and optionally synced layers)."));
	reposition_menu_btn_.set_popover(reposition_popover_);
	repos_dx_spin_.set_adjustment(Gtk::Adjustment::create(0.0, -50.0, 50.0, 0.1, 1.0, 0.0));
	repos_dx_spin_.set_digits(2);
	repos_dy_spin_.set_adjustment(Gtk::Adjustment::create(0.0, -50.0, 50.0, 0.1, 1.0, 0.0));
	repos_dy_spin_.set_digits(2);
	repos_angle_spin_.set_adjustment(Gtk::Adjustment::create(0.0, -360.0, 360.0, 1.0, 15.0, 0.0));
	repos_angle_spin_.set_digits(1);
	repos_scale_spin_.set_adjustment(Gtk::Adjustment::create(1.0, 0.05, 10.0, 0.05, 0.25, 0.0));
	repos_scale_spin_.set_digits(2);
	repos_synced_check_.set_tooltip_text(_("Apply the same reposition offset to sibling synced drawing layers."));
	repos_apply_btn_.signal_clicked().connect(sigc::mem_fun(*this, &StateNormal_Context::on_reposition_all_drawings));

	auto* pop_grid = manage(new Gtk::Grid());
	pop_grid->set_border_width(8);
	pop_grid->set_row_spacing(4);
	pop_grid->set_column_spacing(6);
	pop_grid->attach(*manage(new Gtk::Label(_("Delta X:"), Gtk::ALIGN_START)), 0, 0, 1, 1);
	pop_grid->attach(repos_dx_spin_, 1, 0, 1, 1);
	pop_grid->attach(*manage(new Gtk::Label(_("Delta Y:"), Gtk::ALIGN_START)), 0, 1, 1, 1);
	pop_grid->attach(repos_dy_spin_, 1, 1, 1, 1);
	pop_grid->attach(*manage(new Gtk::Label(_("Angle (°):"), Gtk::ALIGN_START)), 0, 2, 1, 1);
	pop_grid->attach(repos_angle_spin_, 1, 2, 1, 1);
	pop_grid->attach(*manage(new Gtk::Label(_("Scale:"), Gtk::ALIGN_START)), 0, 3, 1, 1);
	pop_grid->attach(repos_scale_spin_, 1, 3, 1, 1);
	pop_grid->attach(repos_synced_check_, 0, 4, 2, 1);
	pop_grid->attach(repos_apply_btn_, 0, 5, 2, 1);
	pop_grid->show_all();
	reposition_popover_.add(*pop_grid);

	// Break Down Extra Views button
	breakdown_views_btn_.set_tooltip_text(_("Distribute extra view drawings from the selected layer into matching existing Switch/Group layers."));
	breakdown_views_btn_.signal_clicked().connect(sigc::mem_fun(*this, &StateNormal_Context::on_breakdown_extra_views));

	hint_label_.set_halign(Gtk::ALIGN_START);
	hint_label_.set_line_wrap(true);
	hint_label_.set_max_width_chars(28);
	hint_label_.set_label(_("Ctrl: rotate · Alt: scale · Shift: constrain · Arrows: nudge"));

	int r = 0;
	options_grid.attach(title_label, 0, r++, 1, 1);
	options_grid.attach(peg_mode_btn_, 0, r++, 1, 1);

	auto* mode_row = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, GAP));
	mode_row->pack_start(*manage(new Gtk::Label(_("Mode:"), Gtk::ALIGN_START)), false, false, 0);
	mode_row->pack_start(mode_combo_, true, true, 0);
	options_grid.attach(*mode_row, 0, r++, 1, 1);

	auto* sel_row = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, GAP));
	sel_row->pack_start(*manage(new Gtk::Label(_("Select:"), Gtk::ALIGN_START)), false, false, 0);
	sel_row->pack_start(select_style_combo_, true, true, 0);
	options_grid.attach(*sel_row, 0, r++, 1, 1);

	auto* scope_row = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, GAP));
	scope_row->pack_start(*manage(new Gtk::Label(_("Scope:"), Gtk::ALIGN_START)), false, false, 0);
	scope_row->pack_start(layer_scope_combo_, true, true, 0);
	options_grid.attach(*scope_row, 0, r++, 1, 1);

	auto* bbox_row = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, GAP));
	bbox_row->pack_start(*manage(new Gtk::Label(_("BBox:"), Gtk::ALIGN_START)), false, false, 0);
	bbox_row->pack_start(bbox_style_combo_, true, true, 0);
	options_grid.attach(*bbox_row, 0, r++, 1, 1);

	options_grid.attach(*flip_row, 0, r++, 1, 1);
	options_grid.attach(*nudge_row, 0, r++, 1, 1);
	options_grid.attach(*pivot_row, 0, r++, 1, 1);
	options_grid.attach(*drag_snap_row, 0, r++, 1, 1);
	options_grid.attach(mixed_manip_check_, 0, r++, 1, 1);
	options_grid.attach(control_sel_check_, 0, r++, 1, 1);
	options_grid.attach(alt_z_check_, 0, r++, 1, 1);
	options_grid.attach(rot_lever_check_, 0, r++, 1, 1);
	options_grid.attach(*manage(new Gtk::Separator(Gtk::ORIENTATION_HORIZONTAL)), 0, r++, 1, 1);
	options_grid.attach(reposition_menu_btn_, 0, r++, 1, 1);
	options_grid.attach(breakdown_views_btn_, 0, r++, 1, 1);

	// T8.7 Contour Editor, Ordering, Step Rotate, Smooth, Centerline & Perspective Popover
	{
		contour_tools_menu_btn_.set_label(_("Contour & Shape Tools..."));
		contour_tools_menu_btn_.set_popover(contour_tools_popover_);
		show_contour_ctrl_check_.set_label(_("Show Contour Editor Control"));
		snap_contour_check_.set_label(_("Snap to Contour"));
		tip_style_combo_.append("1", _("Tip: Round"));
		tip_style_combo_.append("4", _("Tip: Flat"));
		tip_style_combo_.append("2", _("Tip: Squared"));
		tip_style_combo_.set_active(0);

		Gtk::Grid* cg = manage(new Gtk::Grid());
		cg->set_border_width(8);
		cg->set_row_spacing(4);
		cg->set_column_spacing(4);
		int cr = 0;

		cg->attach(show_contour_ctrl_check_, 0, cr++, 2, 1);
		cg->attach(snap_contour_check_, 0, cr++, 2, 1);
		cg->attach(tip_style_combo_, 0, cr++, 2, 1);

		auto get_sel = [this]() -> std::vector<synfig::Layer::Handle> {
			synfigapp::SelectionManager::LayerList sl = get_canvas_view()->get_selection_manager()->get_selected_layers();
			return std::vector<synfig::Layer::Handle>(sl.begin(), sl.end());
		};

		// Z-Order buttons
		Gtk::Button* b_front = manage(new Gtk::Button(_("Bring to Front")));
		Gtk::Button* b_fwd   = manage(new Gtk::Button(_("Bring Forward")));
		Gtk::Button* b_bwd   = manage(new Gtk::Button(_("Send Backward")));
		Gtk::Button* b_back  = manage(new Gtk::Button(_("Send to Back")));
		b_front->signal_clicked().connect([this, get_sel]() {
			synfigapp::VectorEditTools::reorder_layers(get_canvas_interface(), get_sel(), synfigapp::ZORDER_BRING_TO_FRONT);
		});
		b_fwd->signal_clicked().connect([this, get_sel]() {
			synfigapp::VectorEditTools::reorder_layers(get_canvas_interface(), get_sel(), synfigapp::ZORDER_BRING_FORWARD);
		});
		b_bwd->signal_clicked().connect([this, get_sel]() {
			synfigapp::VectorEditTools::reorder_layers(get_canvas_interface(), get_sel(), synfigapp::ZORDER_SEND_BACKWARD);
		});
		b_back->signal_clicked().connect([this, get_sel]() {
			synfigapp::VectorEditTools::reorder_layers(get_canvas_interface(), get_sel(), synfigapp::ZORDER_SEND_TO_BACK);
		});
		cg->attach(*b_front, 0, cr, 1, 1);
		cg->attach(*b_fwd,   1, cr++, 1, 1);
		cg->attach(*b_bwd,   0, cr, 1, 1);
		cg->attach(*b_back,  1, cr++, 1, 1);

		// Fixed-step Rotate 90 CW / 90 CCW / 180
		Gtk::Button* r_cw  = manage(new Gtk::Button(_("Rotate 90° CW")));
		Gtk::Button* r_ccw = manage(new Gtk::Button(_("Rotate 90° CCW")));
		Gtk::Button* r_180 = manage(new Gtk::Button(_("Rotate 180°")));
		r_cw->signal_clicked().connect([this, get_sel]() {
			synfigapp::VectorEditTools::step_transform_layers(get_canvas_interface(), get_sel(), synfigapp::STEP_ROTATE_90_CW);
		});
		r_ccw->signal_clicked().connect([this, get_sel]() {
			synfigapp::VectorEditTools::step_transform_layers(get_canvas_interface(), get_sel(), synfigapp::STEP_ROTATE_90_CCW);
		});
		r_180->signal_clicked().connect([this, get_sel]() {
			synfigapp::VectorEditTools::step_transform_layers(get_canvas_interface(), get_sel(), synfigapp::STEP_ROTATE_180);
		});
		cg->attach(*r_cw,  0, cr, 1, 1);
		cg->attach(*r_ccw, 1, cr++, 1, 1);
		cg->attach(*r_180, 0, cr++, 2, 1);

		// Smooth Selected Strokes & Centerline Editor & Perspective
		Gtk::Button* smooth_btn = manage(new Gtk::Button(_("Smooth Selected Strokes")));
		Gtk::Button* center_btn = manage(new Gtk::Button(_("Convert to Centerline")));
		Gtk::Button* persp_btn  = manage(new Gtk::Button(_("Apply Perspective Taper")));

		smooth_btn->signal_clicked().connect([this, get_sel]() {
			synfigapp::VectorEditTools::smooth_selected_strokes(get_canvas_interface(), get_sel(), 50.0);
		});
		center_btn->signal_clicked().connect([this, get_sel]() {
			std::vector<synfig::Layer::Handle> sel = get_sel();
			for (size_t i = 0; i < sel.size(); ++i)
				synfigapp::VectorEditTools::convert_contour_to_centerline(get_canvas_interface(), sel[i]);
		});
		persp_btn->signal_clicked().connect([this, get_sel]() {
			synfig::Point src[4] = { synfig::Point(-2, 2), synfig::Point(2, 2), synfig::Point(2, -2), synfig::Point(-2, -2) };
			synfig::Point dst[4] = { synfig::Point(-1.4, 2.0), synfig::Point(1.4, 2.0), synfig::Point(2.2, -2.0), synfig::Point(-2.2, -2.0) };
			synfigapp::VectorEditTools::apply_perspective_to_layers(get_canvas_interface(), get_sel(), src, dst);
		});

		cg->attach(*smooth_btn, 0, cr++, 2, 1);
		cg->attach(*center_btn, 0, cr++, 2, 1);
		cg->attach(*persp_btn,  0, cr++, 2, 1);
		cg->show_all();
		contour_tools_popover_.add(*cg);
		options_grid.attach(contour_tools_menu_btn_, 0, r++, 1, 1);
	}
	options_grid.attach(*manage(new Gtk::Separator(Gtk::ORIENTATION_HORIZONTAL)), 0, r++, 1, 1);
	options_grid.attach(hint_label_, 0, r++, 1, 1);

	options_grid.set_border_width(GAP*2);
	options_grid.set_row_spacing(GAP);
	options_grid.set_margin_bottom(0);
	options_grid.show_all();

	canvas_view_->signal_layer_selection_changed().connect(
		sigc::mem_fun(*this, &StateNormal_Context::on_selection_changed));

	sync_mode_to_dragger();
	refresh_tool_options();

	get_work_area()->set_allow_layer_clicks(true);
	get_work_area()->set_duck_dragger(duck_dragger_);

	App::dock_toolbox->refresh();
}

void
StateNormal_Context::on_selection_changed()
{
	if (get_work_area() && get_work_area()->has_temp_pivot()) {
		get_work_area()->clear_temp_pivot();
		get_work_area()->queue_draw();
	}
}

void
StateNormal_Context::sync_mode_to_dragger()
{
	if (!duck_dragger_)
		return;
	switch (tool_mode_) {
	case TransformPrefs::MODE_ROTATE:
		duck_dragger_->rotate = true;
		duck_dragger_->scale = alt_pressed;
		duck_dragger_->skew = false;
		break;
	case TransformPrefs::MODE_SCALE:
		duck_dragger_->rotate = ctrl_pressed;
		duck_dragger_->scale = true;
		duck_dragger_->skew = false;
		break;
	case TransformPrefs::MODE_SKEW:
		duck_dragger_->rotate = false;
		duck_dragger_->scale = false;
		duck_dragger_->skew = true;
		break;
	case TransformPrefs::MODE_TRANSLATE:
	case TransformPrefs::MODE_MAINTAIN_SIZE:
	case TransformPrefs::MODE_TRANSFORM:
	default:
		duck_dragger_->rotate = ctrl_pressed && get_work_area()->get_selected_ducks().size() > 1;
		duck_dragger_->scale = alt_pressed;
		duck_dragger_->skew = false;
		break;
	}
	refresh_cursor();
}

void
StateNormal_Context::on_mode_changed()
{
	if (updating_ui_)
		return;
	const int id = std::atoi(mode_combo_.get_active_id().c_str());
	if (id >= TransformPrefs::MODE_TRANSFORM && id <= TransformPrefs::MODE_MAINTAIN_SIZE) {
		tool_mode_ = static_cast<TransformPrefs::ToolMode>(id);
		TransformPrefs::set_tool_mode(tool_mode_);
		updating_ui_ = true;
		alt_z_check_.set_active(TransformPrefs::get_alt_arrows_nudge_z());
		updating_ui_ = false;
		sync_mode_to_dragger();
	}
}

void
StateNormal_Context::on_flip(bool horizontal)
{
	const auto sel = canvas_view_->get_selection_manager()->get_selected_layers();
	if (sel.empty()) {
		get_canvas_interface()->get_ui_interface()->warning(_("Select one or more layers first."));
		return;
	}
	synfigapp::LayerKeys::LayerList layers(sel.begin(), sel.end());
	if (synfigapp::LayerKeys::flip(get_canvas_interface(), layers, canvas_view_->get_time(), horizontal))
		get_canvas_interface()->get_ui_interface()->task(horizontal ? _("Flipped horizontally.") : _("Flipped vertically."));
	else
		get_canvas_interface()->get_ui_interface()->warning(_("The selected layers cannot be flipped."));
}

void
StateNormal_Context::on_nudge_z(int direction)
{
	const auto sel = canvas_view_->get_selection_manager()->get_selected_layers();
	if (sel.empty()) {
		get_canvas_interface()->get_ui_interface()->warning(_("Select one or more layers first."));
		return;
	}
	synfigapp::LayerKeys::LayerList layers(sel.begin(), sel.end());
	const Real dz = TransformPrefs::get_z_nudge_step() * Real(direction);
	const bool maintain = (tool_mode_ == TransformPrefs::MODE_MAINTAIN_SIZE);
	if (synfigapp::LayerKeys::nudge_z(get_canvas_interface(), layers, canvas_view_->get_time(), dz, maintain))
		get_canvas_interface()->get_ui_interface()->task(dz < 0 ? _("Nudged forward on Z.") : _("Nudged backward on Z."));
	else
		get_canvas_interface()->get_ui_interface()->warning(_("The selected layers cannot be nudged on Z."));
}

void
StateNormal_Context::on_reposition_all_drawings()
{
	const auto sel = canvas_view_->get_selection_manager()->get_selected_layers();
	if (sel.empty()) {
		get_canvas_interface()->get_ui_interface()->warning(_("Select one or more layers first."));
		return;
	}
	synfigapp::LayerKeys::LayerList layers(sel.begin(), sel.end());
	const Vector delta(repos_dx_spin_.get_value(), repos_dy_spin_.get_value());
	const Real angle_deg = repos_angle_spin_.get_value();
	const Real sc = repos_scale_spin_.get_value();
	const bool synced = repos_synced_check_.get_active();
	const int n = synfigapp::LayerKeys::reposition_all_drawings(
		get_canvas_interface(), layers, canvas_view_->get_time(),
		delta, angle_deg, Vector(sc, sc), synced );
	reposition_popover_.popdown();
	if (n > 0)
		get_canvas_interface()->get_ui_interface()->task(synfig::strprintf(_("Repositioned %d drawing(s)."), n));
	else
		get_canvas_interface()->get_ui_interface()->warning(_("No unlocked drawings to reposition."));
}

void
StateNormal_Context::on_breakdown_extra_views()
{
	const auto sel = canvas_view_->get_selection_manager()->get_selected_layers();
	if (sel.empty()) {
		get_canvas_interface()->get_ui_interface()->warning(_("Select one or more layers first."));
		return;
	}
	synfigapp::LayerKeys::LayerList layers(sel.begin(), sel.end());
	const int moved = synfigapp::LayerKeys::breakdown_extra_views(
		get_canvas_interface(), layers, {}, canvas_view_->get_time() );
	if (moved > 0)
		get_canvas_interface()->get_ui_interface()->task(synfig::strprintf(_("Broke down %d view(s) into existing layers."), moved));
	else
		get_canvas_interface()->get_ui_interface()->warning(_("No matching existing layers found to receive extra views."));
}

void
StateNormal_Context::refresh_tool_options()
{
	App::dialog_tool_options->clear();
	App::dialog_tool_options->set_widget(options_grid);
	App::dialog_tool_options->set_local_name(_("Transform Tool"));
	App::dialog_tool_options->set_icon("tool_normal_icon");
}



StateNormal_Context::~StateNormal_Context()
{
	// The menu buttons hold their popovers; detach them first so each popover is
	// destroyed once, by its own member destructor (leaving this tool used to crash).
	reposition_menu_btn_.unset_popover();
	contour_tools_menu_btn_.unset_popover();

	get_work_area()->clear_duck_dragger();
	get_work_area()->reset_cursor();

	App::dialog_tool_options->clear();

	App::dock_toolbox->refresh();
}

DuckDrag_Combo::DuckDrag_Combo():
	original_angle(),
	original_mag(),
	bad_drag(),
	move_only(),
	is_moving(false),
	canvas_view_(nullptr),
	scale(false),
	rotate(false),
	skew(false),
	constrain(false) // Lock aspect for scale
{ }

void
DuckDrag_Combo::begin_duck_drag(Duckmatic* duckmatic, const synfig::Vector& offset)
{
	is_moving = false;
	last_move=Vector(1,1);

	const DuckList selected_ducks(duckmatic->get_selected_ducks());
	DuckList::const_iterator iter;

	bad_drag=false;

	drag_offset = duckmatic->find_duck(offset)->get_trans_point();

	// Calculate center
	Point vmin(100000000,100000000);
	Point vmax(-100000000,-100000000);
	//std::set<Duck::Handle>::iterator iter;
	positions.clear();
	int i;
	for(i=0,iter=selected_ducks.begin();iter!=selected_ducks.end();++iter,i++)
	{
		Point p((*iter)->get_trans_point());
		vmin[0]=std::min(vmin[0],p[0]);
		vmin[1]=std::min(vmin[1],p[1]);
		vmax[0]=std::max(vmax[0],p[0]);
		vmax[1]=std::max(vmax[1],p[1]);
		positions.push_back(p);
	}
	center = duckmatic->has_temp_pivot() ? duckmatic->get_temp_pivot() : ((vmin+vmax)*0.5);
	if((vmin-vmax).mag()<=EPSILON && !duckmatic->has_temp_pivot())
		move_only=true;
	else
		move_only=false;


	synfig::Vector vect(offset-center);
	original_angle=Angle::tan(vect[1],vect[0]);
	original_mag=vect.mag();
}


void
DuckDrag_Combo::duck_drag(Duckmatic* duckmatic, const synfig::Vector& vector)
{
	if (!duckmatic) return;

	if(bad_drag)
		return;

	// this is quick-hack mostly, so need to check if nothing broken
	//if (!move_only && !scale && !rotate) return; // nothing to do

	//Override axis lock set in workarea when holding down the shift key
	if (!move_only && (scale || rotate || skew))
		duckmatic->set_axis_lock(false);

	synfig::Vector vect;
	if (move_only || (!scale && !rotate && !skew))
		vect = duckmatic->snap_point_to_grid(vector) - drag_offset;
	else
		vect = duckmatic->snap_point_to_grid(vector) - center;

	last_move=vect;

	const DuckList selected_ducks(duckmatic->get_selected_ducks());
	DuckList::const_iterator iter;

	Time time(duckmatic->get_time());

	int i;
	if( move_only || (!scale && !rotate && !skew) )
	{
		for(i=0,iter=selected_ducks.begin();iter!=selected_ducks.end();++iter,i++)
		{
			if((*iter)->get_type()==Duck::TYPE_VERTEX || (*iter)->get_type()==Duck::TYPE_POSITION)
				(*iter)->set_trans_point(positions[i]+vect, time);
		}
		for(i=0,iter=selected_ducks.begin();iter!=selected_ducks.end();++iter,i++)
		{
			if((*iter)->get_type()!=Duck::TYPE_VERTEX&&(*iter)->get_type()!=Duck::TYPE_POSITION)
				(*iter)->set_trans_point(positions[i]+vect, time);
		}
	}

	if (skew && !move_only)
	{
		// Shear selected ducks around bounding-box center
		const Vector delta = vector - drag_offset;
		const Real ref_h = std::max(Real(0.25), std::fabs(drag_offset[1] - center[1]));
		const Real ref_w = std::max(Real(0.25), std::fabs(drag_offset[0] - center[0]));
		Real sx = delta[0] / ref_h;
		Real sy = delta[1] / ref_w;
		if (constrain) {
			if (std::fabs(delta[0]) >= std::fabs(delta[1]))
				sy = 0.0;
			else
				sx = 0.0;
		}
		for(i=0,iter=selected_ducks.begin();iter!=selected_ducks.end();++iter,i++)
		{
			if((*iter)->get_type()!=Duck::TYPE_VERTEX&&(*iter)->get_type()!=Duck::TYPE_POSITION)continue;
			Vector rel(positions[i]-center);
			Vector p(rel[0] + sx * rel[1], rel[1] + sy * rel[0]);
			(*iter)->set_trans_point(p + center, time);
		}
		for(i=0,iter=selected_ducks.begin();iter!=selected_ducks.end();++iter,i++)
		{
			if(!((*iter)->get_type()!=Duck::TYPE_VERTEX&&(*iter)->get_type()!=Duck::TYPE_POSITION))continue;
			Vector rel(positions[i]-center);
			Vector p(rel[0] + sx * rel[1], rel[1] + sy * rel[0]);
			(*iter)->set_trans_point(p + center, time);
		}
	} else if (rotate)
	{
		Angle::deg angle(Angle::tan(vect[1],vect[0]));
		angle=original_angle-angle;
		if (constrain)
		{
			float degrees = angle.get()/15;
			angle= Angle::deg (degrees>0?std::floor(degrees)*15:std::ceil(degrees)*15);
		}
		Real mag(vect.mag()/original_mag);
		Real sine(Angle::sin(angle).get());
		Real cosine(Angle::cos(angle).get());

		for(i=0,iter=selected_ducks.begin();iter!=selected_ducks.end();++iter,i++)
		{
			if((*iter)->get_type()!=Duck::TYPE_VERTEX&&(*iter)->get_type()!=Duck::TYPE_POSITION)continue;

			Vector x(positions[i]-center),p;

			p[0]=cosine*x[0]+sine*x[1];
			p[1]=-sine*x[0]+cosine*x[1];
			if(scale)p*=mag;
			p+=center;
			(*iter)->set_trans_point(p, time);
		}
		for(i=0,iter=selected_ducks.begin();iter!=selected_ducks.end();++iter,i++)
		{
			if(!((*iter)->get_type()!=Duck::TYPE_VERTEX&&(*iter)->get_type()!=Duck::TYPE_POSITION))continue;

			Vector x(positions[i]-center),p;

			p[0]=cosine*x[0]+sine*x[1];
			p[1]=-sine*x[0]+cosine*x[1];
			if(scale)p*=mag;
			p+=center;
			(*iter)->set_trans_point(p, time);
		}
	} else if (scale)
	{
		if(!constrain)
		{
			if(std::fabs(drag_offset[0]-center[0])>EPSILON)
				vect[0]/=drag_offset[0]-center[0];
			else
				vect[0]=1;
			if(std::fabs(drag_offset[1]-center[1])>EPSILON)
				vect[1]/=drag_offset[1]-center[1];
			else
				vect[1]=1;
			}
		else
		{
			Real amount;
			if((drag_offset-center).mag() < EPSILON)
				amount = 1;
			else
				amount = vect.mag()/(drag_offset-center).mag();

			vect[0]=vect[1]=amount;
		}

		if(vect[0]<EPSILON && vect[0]>-EPSILON)
			vect[0]=1;
		if(vect[1]<EPSILON && vect[1]>-EPSILON)
			vect[1]=1;

		for(i=0,iter=selected_ducks.begin();iter!=selected_ducks.end();++iter,i++)
		{
			if(((*iter)->get_type()!=Duck::TYPE_VERTEX&&(*iter)->get_type()!=Duck::TYPE_POSITION))continue;

			Vector p(positions[i]-center);

			p[0]*=vect[0];
			p[1]*=vect[1];
			p+=center;
			(*iter)->set_trans_point(p, time);
		}
		for(i=0,iter=selected_ducks.begin();iter!=selected_ducks.end();++iter,i++)
		{
			if(!((*iter)->get_type()!=Duck::TYPE_VERTEX&&(*iter)->get_type()!=Duck::TYPE_POSITION))continue;

			Vector p(positions[i]-center);

			p[0]*=vect[0];
			p[1]*=vect[1];
			p+=center;
			(*iter)->set_trans_point(p, time);
		}

	}

	last_move=vect;

	if((last_move-Vector(1,1)).mag()>0.0001)
		is_moving = true;

	if (is_moving)
		duckmatic->signal_edited_selected_ducks(true);

	// then patch up the tangents for the vertices we've moved
	duckmatic->update_ducks();
}

bool
DuckDrag_Combo::end_duck_drag(Duckmatic* duckmatic)
{
	if(bad_drag)return false;

	//synfigapp::Action::PassiveGrouper group(get_canvas_interface()->get_instance().get(),_("Rotate Ducks"));

	if(is_moving)
	{
		duckmatic->signal_edited_selected_ducks();
		return true;
	}
	else
	{
		duckmatic->signal_user_click_selected_ducks(0);
		return false;
	}
}

Smach::event_result
StateNormal_Context::event_refresh_tool_options(const Smach::event& /*x*/)
{
	refresh_tool_options();
	return Smach::RESULT_ACCEPT;
}

Smach::event_result
StateNormal_Context::event_stop_handler(const Smach::event& /*x*/)
{
	// synfig::info("STATE NORMAL: Received Stop Event");
	canvas_view_->stop();
	return Smach::RESULT_ACCEPT;
}

Smach::event_result
StateNormal_Context::event_refresh_handler(const Smach::event& /*x*/)
{
	// synfig::info("STATE NORMAL: Received Refresh Event");
	canvas_view_->get_work_area()->queue_render();
	return Smach::RESULT_ACCEPT;
}

Smach::event_result
StateNormal_Context::event_refresh_ducks_handler(const Smach::event& /*x*/)
{
	// synfig::info("STATE NORMAL: Received Refresh Ducks");
	canvas_view_->queue_rebuild_ducks();
	return Smach::RESULT_ACCEPT;
}

Smach::event_result
StateNormal_Context::event_undo_handler(const Smach::event& /*x*/)
{
	// synfig::info("STATE NORMAL: Received Undo Event");
	canvas_view_->get_instance()->undo();
	return Smach::RESULT_ACCEPT;
}

Smach::event_result
StateNormal_Context::event_redo_handler(const Smach::event& /*x*/)
{
	// synfig::info("STATE NORMAL: Received Redo Event");
	canvas_view_->get_instance()->redo();
	return Smach::RESULT_ACCEPT;
}

Smach::event_result
StateNormal_Context::event_mouse_button_down_handler(const Smach::event& x)
{
	const EventMouse& event(*reinterpret_cast<const EventMouse*>(&x));

	switch(event.button)
	{
	case BUTTON_LEFT:
		if (placing_temp_pivot_) {
			get_work_area()->set_temp_pivot(event.pos);
			placing_temp_pivot_ = false;
			temp_pivot_btn_.set_active(false);
			get_work_area()->queue_draw();
			refresh_cursor();
			get_canvas_interface()->get_ui_interface()->task(_("Temporary pivot set."));
			return Smach::RESULT_ACCEPT;
		}
		if (TransformPrefs::get_easy_drag() && !get_work_area()->find_duck(event.pos)) {
			Layer::Handle hit = get_canvas()->find_layer(canvas_view_->get_context_params(), event.pos);
			if (hit && TransformPrefs::get_peg_selection_mode())
				hit = synfigapp::LayerKeys::resolve_peg_target(hit);
			if (hit && !synfigapp::LayerKeys::is_effectively_locked(hit)) {
				const auto sel = canvas_view_->get_selection_manager()->get_selected_layers();
				bool already_selected = false;
				for (const auto& l : sel) {
					if (l == hit) { already_selected = true; break; }
				}
				if (already_selected) {
					easy_drag_active_ = true;
					easy_drag_start_ = event.pos;
					easy_drag_last_ = event.pos;
					get_work_area()->set_cursor(Gdk::FLEUR);
					return Smach::RESULT_ACCEPT;
				}
			}
		}
		return Smach::RESULT_OK;
	case BUTTON_RIGHT:
		canvas_view_->popup_main_menu();
		return Smach::RESULT_ACCEPT;
	default:
		return Smach::RESULT_OK;
	}
}

Smach::event_result
StateNormal_Context::event_mouse_button_up_handler(const Smach::event& x)
{
	const EventMouse& event(*reinterpret_cast<const EventMouse*>(&x));
	if (easy_drag_active_ && event.button == BUTTON_LEFT) {
		easy_drag_active_ = false;
		refresh_cursor();
		const Vector delta = event.pos - easy_drag_start_;
		if (delta.mag_squared() > 1e-8) {
			const auto sel = canvas_view_->get_selection_manager()->get_selected_layers();
			synfigapp::LayerKeys::LayerList layers(sel.begin(), sel.end());
			synfigapp::LayerKeys::nudge_xy(get_canvas_interface(), layers, canvas_view_->get_time(), delta);
		}
		return Smach::RESULT_ACCEPT;
	}
	return Smach::RESULT_OK;
}

Smach::event_result
StateNormal_Context::event_mouse_motion_handler(const Smach::event& x)
{
	const EventMouse& event(*reinterpret_cast<const EventMouse*>(&x));

	if (easy_drag_active_) {
		easy_drag_last_ = event.pos;
		return Smach::RESULT_ACCEPT;
	}

	set_ctrl_pressed(event.modifier&GDK_CONTROL_MASK);
	set_alt_pressed(event.modifier&GDK_MOD1_MASK);
	set_shift_pressed(event.modifier&GDK_SHIFT_MASK);

	return Smach::RESULT_OK;
}

void
StateNormal_Context::set_ctrl_pressed(bool value)
{
	if (ctrl_pressed == value) return;
	ctrl_pressed = value;

	if (ctrl_pressed)
	{
		if (get_canvas_view()->get_work_area()->get_selected_ducks().size() <= 1
		 /* && get_canvas_view()->get_work_area()->get_selected_duck()->get_value_desc().get_value_type() == synfig::type_transformation */ )
		{
			set_alternative_flag(true);
		}
		else
		{
			set_alternative_flag(false);
		}
	}
	else
	{
		set_alternative_flag(false);
	}
	sync_mode_to_dragger();
}

void
StateNormal_Context::set_alt_pressed(bool value)
{
	if (alt_pressed == value) return;
	alt_pressed = value;
	sync_mode_to_dragger();
}

void
StateNormal_Context::set_shift_pressed(bool value)
{
	if (shift_pressed == value) return;
	shift_pressed = value;
	set_constrain_flag(shift_pressed);
}

void
StateNormal_Context::set_space_pressed(bool value)
{
	if (space_pressed == value) return;
	space_pressed = value;
	set_lock_animation_flag(space_pressed);
}

Smach::event_result
StateNormal_Context::event_key_down_handler(const Smach::event& x)
{
	// event.modifier yet not set when ctrl (or alt or shift)
	// key pressed event handled. So we need to check this keys manually.
	// We may encounter some cosmetic problems with mouse-cursor image
	// if user will redefine modifier keys.
	// Anyway processing of keys Ctrl+Right, Ctrl+Left etc will works fine.
	// see 'xmodmap' command
	const EventKeyboard& event(*reinterpret_cast<const EventKeyboard*>(&x));
	switch(event.keyval)
	{
	case GDK_KEY_Control_L:
	case GDK_KEY_Control_R:
		set_ctrl_pressed(true);
		break;
	case GDK_KEY_Alt_L:
	case GDK_KEY_Alt_R:
	case GDK_KEY_Meta_L:
		set_alt_pressed(true);
		break;
	case GDK_KEY_Shift_L:
	case GDK_KEY_Shift_R:
		set_shift_pressed(true);
		break;
	case GDK_KEY_space:
		set_space_pressed(true);
		break;
	default:
		set_ctrl_pressed(event.modifier&GDK_CONTROL_MASK);
		set_alt_pressed(event.modifier&GDK_MOD1_MASK);
		set_shift_pressed(event.modifier&GDK_SHIFT_MASK);
		break;
	}
	return Smach::RESULT_OK;
}

Smach::event_result
StateNormal_Context::event_key_up_handler(const Smach::event& x)
{
	// see event_key_down_handler for possible problems
	const EventKeyboard& event(*reinterpret_cast<const EventKeyboard*>(&x));
	switch(event.keyval)
	{
	case GDK_KEY_Control_L:
	case GDK_KEY_Control_R:
		set_ctrl_pressed(false);
		break;
	case GDK_KEY_Alt_L:
	case GDK_KEY_Alt_R:
	case GDK_KEY_Meta_L:
		set_alt_pressed(false);
		break;
	case GDK_KEY_Shift_L:
	case GDK_KEY_Shift_R:
		set_shift_pressed(false);
		break;
	case GDK_KEY_space:
		set_space_pressed(false);
		break;
	default:
		break;
	}
	return Smach::RESULT_OK;
}

Smach::event_result
StateNormal_Context::event_layer_click(const Smach::event& x)
{
	const EventLayerClick& event(*reinterpret_cast<const EventLayerClick*>(&x));

	if(event.layer)
	{
		// synfig::info("STATE NORMAL: Received layer click Event, \"%s\"",event.layer->get_name().c_str());
	}
	else
	{
		// synfig::info("STATE NORMAL: Received layer click Event with an empty layer.");
	}

	switch(event.button)
	{
	case BUTTON_LEFT:
		if(!(event.modifier&(Gdk::CONTROL_MASK|Gdk::SHIFT_MASK|Gdk::META_MASK)))
			canvas_view_->get_selection_manager()->clear_selected_layers();
		if(event.layer)
		{
			Layer::Handle target_layer = TransformPrefs::get_peg_selection_mode()
				? synfigapp::LayerKeys::resolve_peg_target(Layer::Handle(event.layer))
				: Layer::Handle(event.layer);
			std::list<Layer::Handle> layer_list(canvas_view_->get_selection_manager()->get_selected_layers());
			std::set<Layer::Handle> layers(layer_list.begin(),layer_list.end());
			if(layers.count(target_layer))
			{
				layers.erase(target_layer);
				layer_list=std::list<Layer::Handle>(layers.begin(),layers.end());
				canvas_view_->get_selection_manager()->clear_selected_layers();
				canvas_view_->get_selection_manager()->set_selected_layers(layer_list);
			}
			else
			{
				canvas_view_->get_selection_manager()->set_selected_layer(target_layer);
			}
		}
		return Smach::RESULT_ACCEPT;
	case BUTTON_RIGHT:
		canvas_view_->popup_layer_menu(event.layer);
		return Smach::RESULT_ACCEPT;
	default:
		return Smach::RESULT_OK;
	}
}

Smach::event_result
StateNormal_Context::event_multiple_ducks_clicked_handler(const Smach::event& x)
{
	// synfig::info("STATE NORMAL: Received multiple duck click event");

	//const EventMouse& event(*reinterpret_cast<const EventMouse*>(&x));

	std::list<synfigapp::ValueDesc> value_desc_list;

	// Create a list of value_descs associated with selection
	const DuckList selected_ducks(get_work_area()->get_selected_ducks());
	DuckList::const_iterator iter;
	for(iter=selected_ducks.begin();iter!=selected_ducks.end();++iter)
	{
		synfigapp::ValueDesc value_desc((*iter)->get_value_desc());

		if(!value_desc.is_valid())
			continue;
		value_desc_list.push_back(value_desc);
	}

	Gtk::Menu *menu=manage(new Gtk::Menu());
	menu->signal_hide().connect(sigc::bind(sigc::ptr_fun(&delete_widget), menu));

	const EventMouse& event(*reinterpret_cast<const EventMouse*>(&x));
	canvas_view_->get_instance()->make_param_menu(
			menu,
			canvas_view_->get_canvas(),
			value_desc_list,
			event.duck ? event.duck->get_value_desc() : synfigapp::ValueDesc()
		);

	menu->popup(3,gtk_get_current_event_time());

	return Smach::RESULT_ACCEPT;
}


