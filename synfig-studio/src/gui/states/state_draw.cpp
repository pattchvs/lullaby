/* === S Y N F I G ========================================================= */
/*!	\file state_draw.cpp
**	\brief Template File
**
**	\legal
**	Copyright (c) 2002-2005 Robert B. Quattlebaum Jr., Adrian Bentley
**	Copyright (c) 2007 Chris Moore
**	Copyright (c) 2009 Nikita Kitaev
**  Copyright (c) 2010 Carlos López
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

#include <gui/states/state_draw.h>

#include <gtkmm/comboboxtext.h>
#include <gtkmm/popover.h>
#include <gtkmm/radiobutton.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/separator.h>

#include <gui/app.h>
#include <gui/canvasview.h>
#include <gui/docks/dialog_tooloptions.h>
#include <gui/docks/dock_toolbox.h>
#include <gui/event_mouse.h>
#include <gui/localization.h>
#include <gui/states/state_normal.h>
#include <gui/states/state_stroke.h>
#include <gui/widgets/widget_distance.h>
#include <gui/widgets/widget_enum.h>
#include <gui/workarea.h>

#include <synfig/general.h>
#include <synfig/valuenodes/valuenode_bline.h>
#include <synfig/valuenodes/valuenode_wplist.h>
#include <synfig/valuenodes/valuenode_composite.h>

#include <synfigapp/blineconvert.h>
#include <synfigapp/brushmanager.h>
#include <synfigapp/drawingguides.h>
#include <synfigapp/vectorcut.h>
#include <gtkmm/switch.h>
#include <synfigapp/contourink.h>
#include <synfigapp/main.h>
#include <synfigapp/wplistconverter.h>

#endif

/* === U S I N G =========================================================== */

using namespace synfig;
using namespace studio;

/* === M A C R O S ========================================================= */

#ifndef LAYER_CREATION
#define LAYER_CREATION(button, icon_name, tooltip)	\
	button.set_image_from_icon_name(icon_name, Gtk::BuiltinIconSize::ICON_SIZE_SMALL_TOOLBAR); \
	button.set_relief(Gtk::RELIEF_NONE); \
	button.set_tooltip_text(tooltip); \
	button.signal_toggled().connect(sigc::mem_fun(*this, \
		&studio::StateDraw_Context::toggle_layer_creation))
#endif

const int GAP = 3;

/* === G L O B A L S ======================================================= */

StateDraw studio::state_draw;

/* === C L A S S E S & S T R U C T S ======================================= */

class studio::StateDraw_Context : public sigc::trackable
{
	typedef std::shared_ptr<std::list<synfig::Point>> StrokeData;
	typedef std::shared_ptr<std::list<synfig::Real>> WidthData;

	typedef std::list< std::pair<StrokeData,WidthData>> StrokeQueue;

	StrokeQueue stroke_queue;


	CanvasView::Handle canvas_view_;
	CanvasView::IsWorking is_working;

	WorkArea::PushState push_state;

	int nested;
	sigc::connection process_queue_connection;

	ValueNode_BLine::Handle last_stroke;
	synfig::String last_stroke_id;
	ValueNode::Handle last_value_node_origin;

	std::list<std::shared_ptr<std::list<synfig::Point>>> stroke_list;

	void refresh_ducks();

	void fill_last_stroke();
	Smach::event_result fill_last_stroke_and_unselect_other_layers();

	Smach::event_result new_bline(std::list<synfig::BLinePoint> bline, std::list<synfig::WidthPoint> wplist, bool loop_bline_flag, float radius, ValueNode::Handle& value_node_origin);
	Smach::event_result new_region(std::list<synfig::BLinePoint> bline, synfig::Real radius, ValueNode::Handle& value_node_origin);

	Smach::event_result extend_bline_from_begin(ValueNode_BLine::Handle value_node,std::list<synfig::BLinePoint> bline,std::list<synfig::WidthPoint> wplist,bool complete_loop);
	Smach::event_result extend_bline_from_end(ValueNode_BLine::Handle value_node,std::list<synfig::BLinePoint> bline,std::list<synfig::WidthPoint> wplist,bool complete_loop);
	void reverse_bline(std::list<synfig::BLinePoint> &bline);
	void reverse_wplist(std::list<synfig::WidthPoint> &wplist);

	bool link_layer_origin(Layer::Handle& layer, ValueNode::Handle &value_node) const;

	// Toolbox settings
	synfigapp::Settings& settings;

	Gtk::Grid options_grid;

	Gtk::Label title_label;

	Gtk::Label id_label;
	Gtk::Entry id_entry;
	Gtk::Box id_box;

	Gtk::Label layer_types_label;
	Gtk::ToggleButton layer_region_togglebutton;
	Gtk::ToggleButton layer_outline_togglebutton;
	Gtk::ToggleButton layer_advanced_outline_togglebutton;
	Gtk::ToggleButton layer_textured_outline_togglebutton;
	Gtk::Box layer_types_box;

	Gtk::Label blend_label;
	Widget_Enum blend_enum;
	Gtk::Box blend_box;

	Gtk::Label opacity_label;
	Gtk::Scale opacity_hscl;

	Gtk::Label bline_width_label;
	Widget_Distance bline_width_dist;

	Gtk::Label pressure_width_label;
	Gtk::CheckButton pressure_width_checkbutton;
	Gtk::Box pressure_width_box;

	Gtk::Label min_pressure_label;
	Gtk::Box min_pressure_label_box;

	Gtk::CheckButton min_pressure_checkbutton;
	Glib::RefPtr<Gtk::Adjustment> min_pressure_adj;
	Gtk::SpinButton  min_pressure_spin;
	Gtk::Box min_pressure_box;

	Gtk::Label smoothness_label;
	Gtk::RadioButton::Group smoothness_group;

	Gtk::RadioButton localthres_radiobutton;
	Glib::RefPtr<Gtk::Adjustment> localthres_adj;
	Gtk::SpinButton localthres_spin;
	Gtk::Box localthres_box;

	Gtk::RadioButton globalthres_radiobutton;
	Glib::RefPtr<Gtk::Adjustment> globalthres_adj;
	Gtk::SpinButton globalthres_spin;
	Gtk::Box globalthres_box;

	Gtk::Label width_max_error_label;
	Gtk::Box width_max_error_box;
	Glib::RefPtr<Gtk::Adjustment> width_max_error_adj;
	Gtk::SpinButton width_max_error_spin;

	Gtk::Label round_ends_label;
	Gtk::CheckButton round_ends_checkbutton;
	Gtk::Box round_ends_box;

	// what is left over where a closed line crosses itself
	Gtk::CheckButton trim_checkbutton;
	Gtk::CheckButton align_trim_checkbutton;

	Gtk::Label auto_loop_label;
	Gtk::CheckButton auto_loop_checkbutton;
	Gtk::Box auto_loop_box;

	Gtk::Label auto_extend_label;
	Gtk::CheckButton auto_extend_checkbutton;
	Gtk::Box auto_extend_box;

	Gtk::Label auto_link_label;
	Gtk::CheckButton auto_link_checkbutton;
	Gtk::Box auto_link_box;

	Gtk::Label feather_label;
	Widget_Distance feather_dist;

	// Contour ink: an outline with a fill inside each stroke (Lullaby)
	Gtk::Label contour_label;
	Gtk::Switch contour_switch;
	Gtk::Label contour_thickness_label;
	Widget_Distance contour_thickness_dist;
	Gtk::Label contour_connect_label;
	Gtk::Switch contour_connect_switch;
	bool get_contour_flag() const { return contour_switch.get_active(); }
	//! Contour ink makes only its two advanced outlines: no region, plain or textured outline
	void use_contour_layers() {
		set_layer_advanced_outline_flag(true);
		set_layer_region_flag(false);
		set_layer_outline_flag(false);
		set_layer_textured_outline_flag(false);
	}
	bool get_contour_connect_flag() const { return contour_connect_switch.get_active(); }
	Real get_contour_thickness() const {
		return contour_thickness_dist.get_value().get(Distance::SYSTEM_UNITS, get_canvas_view()->get_canvas()->rend_desc());
	}

	Gtk::Label link_origins_label;
	Gtk::CheckButton layer_link_origins_checkbutton;
	Gtk::Box link_origins_box;

	Gtk::Label auto_export_label;
	Gtk::CheckButton auto_export_checkbutton;
	Gtk::Box auto_export_box;

	Gtk::Button fill_last_stroke_button;

	// T8.6 Harmony Brush / Pencil Controls (GTK 4-safe Popovers)
	Gtk::Label stabilizer_mode_label;
	Gtk::ComboBoxText stabilizer_mode_combo;
	Gtk::Label stabilizer_dist_label;
	Glib::RefPtr<Gtk::Adjustment> stabilizer_dist_adj;
	Gtk::SpinButton stabilizer_dist_spin;

	Gtk::Label centerline_smooth_label;
	Glib::RefPtr<Gtk::Adjustment> centerline_smooth_adj;
	Gtk::SpinButton centerline_smooth_spin;

	Gtk::Label contour_smooth_label;
	Glib::RefPtr<Gtk::Adjustment> contour_smooth_adj;
	Gtk::SpinButton contour_smooth_spin;

	Gtk::Label draw_option_label;
	Gtk::ComboBoxText draw_option_combo;

	Gtk::Label pencil_texture_label;
	Gtk::ComboBoxText pencil_texture_combo;

	Gtk::Label pencil_stencil_label;
	Gtk::ComboBoxText pencil_stencil_combo;

	Gtk::Button pressure_feel_button;
	Gtk::Button brush_props_button;
	Gtk::Button edit_pencil_lines_button;
	Gtk::Box t86_buttons_box;

	Gtk::Popover* pressure_popover;
	Gtk::Popover* props_popover;
	Gtk::Popover* edit_lines_popover;

	float last_stroke_tilt_x;
	float last_stroke_tilt_y;
	float last_stroke_rotation;

	void rebuild_pencil_texture_combo();
	void open_pressure_feel_popover();
	void open_brush_properties_popover();
	void open_edit_pencil_lines_popover();


	void UpdateUsePressure();
	void UpdateCreateAdvancedOutline();
	void UpdateSmoothness();

	//Added by Adrian - data drive HOOOOO
	synfigapp::BLineConverter blineconv;
	synfigapp::WPListConverter wplistconv;

public:
	synfig::String get_id()const { return id_entry.get_text(); }
	void set_id(const synfig::String& x) { return id_entry.set_text(x); }

	int get_blend()const { return blend_enum.get_value(); }
	void set_blend(int x) { return blend_enum.set_value(x); }

	Real get_opacity()const { return opacity_hscl.get_value(); }
	void set_opacity(Real x) { opacity_hscl.set_value(x); }

	Real get_bline_width() const {
		return bline_width_dist.get_value().get(
			Distance::SYSTEM_UNITS,
			get_canvas_view()->get_canvas()->rend_desc()
		);
	}
	void set_bline_width(Distance x) { return bline_width_dist.set_value(x);}

	bool get_pressure_width_flag()const { return pressure_width_checkbutton.get_active(); }
	void set_pressure_width_flag(bool x) { return pressure_width_checkbutton.set_active(x); }

	bool get_auto_loop_flag()const { return auto_loop_checkbutton.get_active(); }
	void set_auto_loop_flag(bool x) { return auto_loop_checkbutton.set_active(x); }

	bool get_auto_extend_flag()const { return auto_extend_checkbutton.get_active(); }
	void set_auto_extend_flag(bool x) { return auto_extend_checkbutton.set_active(x); }

	bool get_auto_link_flag()const { return auto_link_checkbutton.get_active(); }
	void set_auto_link_flag(bool x) { return auto_link_checkbutton.set_active(x); }

	bool get_layer_region_flag()const { return layer_region_togglebutton.get_active(); }
	void set_layer_region_flag(bool x) { return layer_region_togglebutton.set_active(x); }

	bool get_layer_outline_flag()const { return layer_outline_togglebutton.get_active(); }
	void set_layer_outline_flag(bool x) { return layer_outline_togglebutton.set_active(x); }

	bool get_layer_advanced_outline_flag()const { return layer_advanced_outline_togglebutton.get_active(); }
	void set_layer_advanced_outline_flag(bool x) { return layer_advanced_outline_togglebutton.set_active(x); }

	bool get_layer_textured_outline_flag()const { return layer_textured_outline_togglebutton.get_active(); }
	void set_layer_textured_outline_flag(bool x) { return layer_textured_outline_togglebutton.set_active(x); }

	bool get_layer_link_origins_flag()const { return layer_link_origins_checkbutton.get_active(); }
	void set_layer_link_origins_flag(bool x) { return layer_link_origins_checkbutton.set_active(x); }

	bool get_auto_export_flag()const { return auto_export_checkbutton.get_active(); }
	void set_auto_export_flag(bool x) { return auto_export_checkbutton.set_active(x); }

	Real get_min_pressure() const { return min_pressure_adj->get_value(); }
	void set_min_pressure(Real x) { return min_pressure_adj->set_value(x); }

	Real get_feather_size() const {
		return feather_dist.get_value().get(Distance::SYSTEM_UNITS,
		get_canvas_view()->get_canvas()->rend_desc());
	}
	void set_feather_size(Distance x) { return feather_dist.set_value(x); }

	Real get_gthres() const { return globalthres_adj->get_value(); }
	void set_gthres(Real x) { return globalthres_adj->set_value(x); }

	Real get_lthres() const { return localthres_adj->get_value(); }
	void set_lthres(Real x) { return localthres_adj->set_value(x); }

	Real get_width_max_error() const { return width_max_error_adj->get_value(); }
	void set_width_max_error(Real x) { return width_max_error_adj->set_value(x); }

	bool get_local_threshold_flag() const { return localthres_radiobutton.get_active(); }
	void set_local_threshold_flag(bool x) { localthres_radiobutton.set_active(x); }

	bool get_global_threshold_flag() const { return globalthres_radiobutton.get_active(); }
	void set_global_threshold_flag(bool x) { globalthres_radiobutton.set_active(x); }

	bool get_min_pressure_flag()const { return min_pressure_checkbutton.get_active(); }
	void set_min_pressure_flag(bool x) { min_pressure_checkbutton.set_active(x); }

	bool get_round_ends_flag()const { return round_ends_checkbutton.get_active();}
	void set_round_ends_flag(bool x) {round_ends_checkbutton.set_active(x);}

  bool layer_region_flag;
  bool layer_outline_flag;
  bool layer_advanced_outline_flag;
  bool layer_textured_outline_flag;

	void load_settings();
	void save_settings();
	void increment_id();

	Smach::event_result event_stop_handler(const Smach::event& x);

	Smach::event_result event_refresh_handler(const Smach::event& x);

	Smach::event_result event_mouse_down_handler(const Smach::event& x);

	Smach::event_result event_stroke(const Smach::event& x);
	Smach::event_result event_refresh_tool_options(const Smach::event& x);
	void refresh_tool_options();

	Smach::event_result process_stroke(StrokeData stroke_data, WidthData width_data, bool region_flag=false);

	bool process_queue();


	StateDraw_Context(CanvasView* canvas_view);

	~StateDraw_Context();

	const CanvasView::Handle& get_canvas_view()const{return canvas_view_;}
	etl::handle<synfigapp::CanvasInterface> get_canvas_interface()const{return canvas_view_->canvas_interface();}
	synfig::Time get_time()const { return get_canvas_interface()->get_time(); }
	synfig::Canvas::Handle get_canvas()const{return canvas_view_->get_canvas();}
	WorkArea * get_work_area()const{return canvas_view_->get_work_area();}

	//void on_user_click(synfig::Point point);

//	bool run();

	void toggle_layer_creation();

};	// END of class StateDraw_Context


/* === M E T H O D S ======================================================= */

StateDraw::StateDraw():
	Smach::state<StateDraw_Context>("draw", N_("Draw Tool"))
{
	insert(event_def(EVENT_STOP,&StateDraw_Context::event_stop_handler));
	insert(event_def(EVENT_REFRESH,&StateDraw_Context::event_refresh_handler));
	insert(event_def(EVENT_WORKAREA_MOUSE_BUTTON_DOWN,&StateDraw_Context::event_mouse_down_handler));
	insert(event_def(EVENT_WORKAREA_STROKE,&StateDraw_Context::event_stroke));
	insert(event_def(EVENT_REFRESH_TOOL_OPTIONS,&StateDraw_Context::event_refresh_tool_options));
}

StateDraw::~StateDraw()
{
}

void* StateDraw::enter_state(studio::CanvasView* machine_context) const
{
	return new StateDraw_Context(machine_context);
}

void
StateDraw_Context::load_settings()
{
	try
	{
		set_id(settings.get_value("draw.id","NewDrawing"));

		set_blend(settings.get_value("draw.blend", int(Color::BLEND_COMPOSITE)));

		set_opacity(settings.get_value("draw.opacity", 1.0));

		set_bline_width(settings.get_value("draw.bline_width", Distance("1px")).as(App::distance_system, get_canvas()->rend_desc()));

		set_pressure_width_flag(settings.get_value("draw.pressure_width", true));

		set_auto_loop_flag(settings.get_value("draw.auto_loop", true));
		trim_checkbutton.set_active(settings.get_value("draw.trim_extra", false));
		align_trim_checkbutton.set_active(settings.get_value("draw.trim_align", true));

		set_auto_extend_flag(settings.get_value("draw.auto_extend", true));

		set_auto_link_flag(settings.get_value("draw.auto_link", true));

		set_layer_region_flag(settings.get_value("draw.region", true));

		set_layer_outline_flag(settings.get_value("draw.outline", true));

		set_layer_advanced_outline_flag(settings.get_value("draw.advanced_outline", true));

		set_layer_textured_outline_flag(settings.get_value("draw.textured_outline", false));

		contour_switch.set_active(settings.get_value("draw.contour", false));
		contour_connect_switch.set_active(settings.get_value("draw.contour_connect", true));
		contour_thickness_dist.set_value(settings.get_value("draw.contour_thickness", Distance("2px")).as(App::distance_system, get_canvas()->rend_desc()));
		if (contour_switch.get_active()) use_contour_layers();

		set_layer_link_origins_flag(settings.get_value("draw.layer_link_origins", true));

		set_auto_export_flag(settings.get_value("draw.auto_export", false));

		set_min_pressure_flag(settings.get_value("draw.min_pressure_on", true));

		set_min_pressure(settings.get_value("draw.min_pressure", 0.0));

		set_feather_size(settings.get_value("draw.feather", Distance("0px")).as(App::distance_system, get_canvas()->rend_desc()));

		set_gthres(settings.get_value("draw.gthreshold", 0.7));

		set_width_max_error(settings.get_value("draw.widthmaxerror", 1.0));

		set_lthres(settings.get_value("draw.lthreshold", 20.0));

		set_local_threshold_flag(settings.get_value("draw.localize", false));

		set_round_ends_flag(settings.get_value("draw.round_ends", false));

		// determine layer flags
		layer_region_flag = get_layer_region_flag();
		layer_outline_flag = get_layer_outline_flag();
		layer_advanced_outline_flag = get_layer_advanced_outline_flag();
		layer_textured_outline_flag = get_layer_textured_outline_flag();
	}
	catch(...)
	{
		synfig::warning("State Draw: Caught exception when attempting to load settings.");
	}
}

void
StateDraw_Context::save_settings()
{
	try
	{
		settings.set_value("draw.id",get_id());
		settings.set_value("draw.blend",get_blend());
		settings.set_value("draw.opacity",get_opacity());
		settings.set_value("draw.bline_width", bline_width_dist.get_value());
		settings.set_value("draw.pressure_width",get_pressure_width_flag());
		settings.set_value("draw.auto_loop",get_auto_loop_flag());
		settings.set_value("draw.trim_extra", trim_checkbutton.get_active());
		settings.set_value("draw.trim_align", align_trim_checkbutton.get_active());
		settings.set_value("draw.auto_extend",get_auto_extend_flag());
		settings.set_value("draw.auto_link",get_auto_link_flag());
		settings.set_value("draw.region",get_layer_region_flag());
		settings.set_value("draw.outline",get_layer_outline_flag());
		settings.set_value("draw.advanced_outline",get_layer_advanced_outline_flag());
		settings.set_value("draw.textured_outline",get_layer_textured_outline_flag());
		settings.set_value("draw.layer_link_origins",get_layer_link_origins_flag());
		settings.set_value("draw.auto_export",get_auto_export_flag());
		settings.set_value("draw.min_pressure",get_min_pressure());
		settings.set_value("draw.feather",feather_dist.get_value());
		settings.set_value("draw.contour", contour_switch.get_active());
		settings.set_value("draw.contour_connect", contour_connect_switch.get_active());
		settings.set_value("draw.contour_thickness", contour_thickness_dist.get_value());
		settings.set_value("draw.min_pressure_on",get_min_pressure_flag());
		settings.set_value("draw.gthreshold",get_gthres());
		settings.set_value("draw.widthmaxerror",get_width_max_error());
		settings.set_value("draw.lthreshold",get_lthres());
		settings.set_value("draw.localize",get_local_threshold_flag());
		settings.set_value("draw.round_ends", get_round_ends_flag());
	}
	catch(...)
	{
		synfig::warning("State Draw: Caught exception when attempting to save settings.");
	}
}

void
StateDraw_Context::increment_id()
{
	String id(get_id());
	int number=1;
	int digits=0;

	if(id.empty())
		id="Drawing";

	// If there is a number
	// already at the end of the
	// id, then remove it.
	if(id[id.size()-1]<='9' && id[id.size()-1]>='0')
	{
		// figure out how many digits it is
		for (digits = 0;
			 (int)id.size()-1 >= digits && id[id.size()-1-digits] <= '9' && id[id.size()-1-digits] >= '0';
			 digits++)
			;

		String str_number;
		str_number=String(id,id.size()-digits,id.size());
		id=String(id,0,id.size()-digits);
		// synfig::info("---------------- \"%s\"",str_number.c_str());

		number=atoi(str_number.c_str());
	}
	else
	{
		number=1;
		digits=3;
	}

	number++;

	// Add the number back onto the id
	{
		const String format(strprintf("%%0%dd",digits));
		id+=strprintf(format.c_str(),number);
	}

	// Set the ID
	set_id(id);
}

StateDraw_Context::StateDraw_Context(CanvasView* canvas_view):
	canvas_view_(canvas_view),
	is_working(*canvas_view),
	push_state(*get_work_area()),
	settings(synfigapp::Main::get_selected_input_device()->settings()),
	opacity_hscl(Gtk::Adjustment::create(1.0, 0.0, 1.0, 0.01, 0.1)),
	min_pressure_adj(Gtk::Adjustment::create(0,0,1,0.01,0.1)),
	min_pressure_spin(min_pressure_adj,0.1,3),
	localthres_adj(Gtk::Adjustment::create(20, 1, 100000, 0.1, 1)),
	localthres_spin(localthres_adj, 0.1, 1),
	globalthres_adj(Gtk::Adjustment::create(0.70f, 0.01, 10000, 0.01, 0.1)),
	globalthres_spin(globalthres_adj, 0.01, 3),
	width_max_error_adj(Gtk::Adjustment::create(1.0f, 0.01, 100.0, 0.1,1)),
	width_max_error_spin(width_max_error_adj, 0.01, 2),
	fill_last_stroke_button(_("Fill Last Stroke")),
	stabilizer_dist_adj(Gtk::Adjustment::create(0.0, 0.0, 100.0, 1.0, 10.0)),
	stabilizer_dist_spin(stabilizer_dist_adj, 1.0, 0),
	centerline_smooth_adj(Gtk::Adjustment::create(0.0, 0.0, 100.0, 1.0, 10.0)),
	centerline_smooth_spin(centerline_smooth_adj, 1.0, 0),
	contour_smooth_adj(Gtk::Adjustment::create(0.0, 0.0, 100.0, 1.0, 10.0)),
	contour_smooth_spin(contour_smooth_adj, 1.0, 0),
	pressure_feel_button(_("Pressure Feel...")),
	brush_props_button(_("Properties & Tips...")),
	edit_pencil_lines_button(_("Edit Pencil Lines...")),
	pressure_popover(nullptr),
	props_popover(nullptr),
	edit_lines_popover(nullptr),
	last_stroke_tilt_x(0.0f),
	last_stroke_tilt_y(0.0f),
	last_stroke_rotation(0.0f)
{
	// Toolbox widgets
	title_label.set_label(_("Draw Tool"));
	Pango::AttrList list;
	Pango::AttrInt attr = Pango::Attribute::create_attr_weight(Pango::WEIGHT_BOLD);
	list.insert(attr);
	title_label.set_attributes(list);
	title_label.set_hexpand();
	title_label.set_halign(Gtk::ALIGN_START);
	title_label.set_valign(Gtk::ALIGN_CENTER);

	id_label.set_label(_("Name:"));
	id_label.set_halign(Gtk::ALIGN_START);
	id_label.set_valign(Gtk::ALIGN_CENTER);
	id_label.get_style_context()->add_class("gap");
	id_box.pack_start(id_label, false, false, 0);
	id_box.pack_start(id_entry, true, true, 0);

	layer_types_label.set_label(_("Layer Type:"));
	layer_types_label.set_halign(Gtk::ALIGN_START);
	layer_types_label.set_valign(Gtk::ALIGN_CENTER);

	LAYER_CREATION(layer_region_togglebutton,
		"layer_geometry_region_icon", _("Create a region layer"));
	LAYER_CREATION(layer_outline_togglebutton,
		"layer_geometry_outline_icon", _("Create an outline layer"));
	LAYER_CREATION(layer_advanced_outline_togglebutton,
		"layer_geometry_advanced_outline_icon", _("Create an advanced outline layer"));
	LAYER_CREATION(layer_textured_outline_togglebutton,
		"tool_brush_icon", _("Create a textured outline layer"));

	layer_region_togglebutton.get_style_context()->add_class("indentation");

	layer_types_box.pack_start(layer_region_togglebutton, false, false, 0);
	layer_types_box.pack_start(layer_outline_togglebutton, false, false, 0);
	layer_types_box.pack_start(layer_advanced_outline_togglebutton, false, false, 0);
	layer_types_box.pack_start(layer_textured_outline_togglebutton, false, false, 0);

	blend_label.set_label(_("Blend Method:"));
	blend_label.set_halign(Gtk::ALIGN_START);
	blend_label.set_valign(Gtk::ALIGN_CENTER);
	blend_label.get_style_context()->add_class("gap");
	blend_box.pack_start(blend_label, false, false, 0);

	blend_enum.set_param_desc(ParamDesc("blend_method")
		.set_local_name(_("Blend Method"))
		.set_description(_("Defines the blend method to be used for draws")));

	opacity_label.set_label(_("Opacity:"));
	opacity_label.set_halign(Gtk::ALIGN_START);
	opacity_label.set_valign(Gtk::ALIGN_CENTER);

	opacity_hscl.set_digits(2);
	opacity_hscl.set_value_pos(Gtk::POS_LEFT);
	opacity_hscl.set_tooltip_text(_("Opacity"));

	bline_width_label.set_label(_("Brush Size:"));
	bline_width_label.set_halign(Gtk::ALIGN_START);
	bline_width_label.set_valign(Gtk::ALIGN_CENTER);

	bline_width_dist.set_digits(2);
	bline_width_dist.set_range(0,10000000);

	pressure_width_label.set_label(_("Pressure Sensitive"));
	pressure_width_label.set_halign(Gtk::ALIGN_START);
	pressure_width_label.set_valign(Gtk::ALIGN_CENTER);

	pressure_width_box.pack_start(pressure_width_label, true, true, 0);
	pressure_width_box.pack_start(pressure_width_checkbutton, false, false, 0);

	min_pressure_label.get_style_context()->add_class("indentation");
	min_pressure_spin.get_style_context()->add_class("gap");

	min_pressure_label.set_label(_("Min Width:"));
	min_pressure_label.set_halign(Gtk::ALIGN_START);
	min_pressure_label.set_valign(Gtk::ALIGN_CENTER);
	min_pressure_label_box.pack_start(min_pressure_label, false, false, 0);

	min_pressure_box.pack_start(min_pressure_spin, true, true, 0);
	min_pressure_box.pack_start(min_pressure_checkbutton, false, false, 0);

	smoothness_label.set_label(_("Smoothness"));
	smoothness_label.set_halign(Gtk::ALIGN_START);
	smoothness_label.set_valign(Gtk::ALIGN_CENTER);

	localthres_radiobutton.get_style_context()->add_class("indentation");
	localthres_box.pack_start(localthres_radiobutton, false, false, 0);
	localthres_radiobutton.set_label(_("Local:"));

	globalthres_radiobutton.get_style_context()->add_class("indentation");
	globalthres_box.pack_start(globalthres_radiobutton, false, false, 0);
	globalthres_radiobutton.set_label(_("Global:"));

	smoothness_group = localthres_radiobutton.get_group();
	globalthres_radiobutton.set_group(smoothness_group);

	width_max_error_label.set_label(_("Width Max Error:"));
	width_max_error_label.get_style_context()->add_class("gap");
	width_max_error_label.set_halign(Gtk::ALIGN_START);
	width_max_error_label.set_valign(Gtk::ALIGN_CENTER);
	width_max_error_box.pack_start(width_max_error_label, false, false, 0);

	round_ends_label.set_label(_("Round Ends"));
	round_ends_label.set_halign(Gtk::ALIGN_START);
	round_ends_label.set_valign(Gtk::ALIGN_CENTER);

	round_ends_box.pack_start(round_ends_label, true, true, 0);
	round_ends_box.pack_start(round_ends_checkbutton, false, false, 0);

	auto_loop_label.set_label(_("Auto Loop"));
	auto_loop_label.set_halign(Gtk::ALIGN_START);
	auto_loop_label.set_valign(Gtk::ALIGN_CENTER);

	auto_loop_box.pack_start(auto_loop_label, true, true, 0);
	auto_loop_box.pack_start(auto_loop_checkbutton, false, false, 0);

	auto_extend_label.set_label(_("Auto Extend"));
	auto_extend_label.set_halign(Gtk::ALIGN_START);
	auto_extend_label.set_valign(Gtk::ALIGN_CENTER);

	auto_extend_box.pack_start(auto_extend_label, true, true, 0);
	auto_extend_box.pack_start(auto_extend_checkbutton, false, false, 0);

	auto_link_label.set_label(_("Auto Link"));
	auto_link_label.set_halign(Gtk::ALIGN_START);
	auto_link_label.set_valign(Gtk::ALIGN_CENTER);

	auto_link_box.pack_start(auto_link_label, true, true, 0);
	auto_link_box.pack_start(auto_link_checkbutton, false, false, 0);

	feather_label.set_label(_("Feather:"));
	feather_label.set_halign(Gtk::ALIGN_START);
	feather_label.set_valign(Gtk::ALIGN_CENTER);

	feather_dist.set_digits(2);
	feather_dist.set_range(0,10000000);

	link_origins_label.set_label(_("Link Origins"));
	link_origins_label.set_halign(Gtk::ALIGN_START);
	link_origins_label.set_valign(Gtk::ALIGN_CENTER);

	link_origins_box.pack_start(link_origins_label, true, true, 0);
	link_origins_box.pack_start(layer_link_origins_checkbutton, false, false, 0);
	link_origins_box.set_sensitive(false);

	auto_export_label.set_label(_("Auto Export"));
	auto_export_label.set_halign(Gtk::ALIGN_START);
	auto_export_label.set_valign(Gtk::ALIGN_CENTER);

	auto_export_box.pack_start(auto_export_label, true, true, 0);
	auto_export_box.pack_start(auto_export_checkbutton, false, false, 0);

	trim_checkbutton.set_label(_("Trim Extra Lines"));
	trim_checkbutton.set_tooltip_text(_("Remove the ends of a line that crosses itself, and close it"));
	align_trim_checkbutton.set_label(_("Align Handles After Trim"));
	align_trim_checkbutton.set_tooltip_text(_("Close the line with a smooth curve instead of a corner"));
	align_trim_checkbutton.set_sensitive(false);
	trim_checkbutton.signal_toggled().connect([this]() {
		align_trim_checkbutton.set_sensitive(trim_checkbutton.get_active()); });

	nested=0;
	load_settings();

	UpdateUsePressure();
	UpdateCreateAdvancedOutline();
	UpdateSmoothness();

	// Toolbox layout
	options_grid.attach(title_label,
		0, 0, 2, 1);
	options_grid.attach(id_box,
		0, 1, 2, 1);
	options_grid.attach(layer_types_label,
		0, 2, 2, 1);
	options_grid.attach(layer_types_box,
		0, 3, 2, 1);
	options_grid.attach(blend_box,
		0, 4, 1, 1);
	options_grid.attach(blend_enum,
		1, 4, 1, 1);
	options_grid.attach(opacity_label,
		0, 5, 1, 1);
	options_grid.attach(opacity_hscl,
		1, 5, 1, 1);
	options_grid.attach(bline_width_label,
		0, 6, 1, 1);
	options_grid.attach(bline_width_dist,
		1, 6, 1, 1);
	options_grid.attach(pressure_width_box,
		0, 7, 2, 1);
	options_grid.attach(min_pressure_label_box,
		0, 8, 1, 1);
	options_grid.attach(min_pressure_box,
		1, 8, 1, 1);
	options_grid.attach(smoothness_label,
		0, 9, 2, 1);
	options_grid.attach(localthres_box,
		0, 10, 1, 1);
	options_grid.attach(localthres_spin,
		1, 10, 1, 1);
	options_grid.attach(globalthres_box,
		0, 11, 1, 1);
	options_grid.attach(globalthres_spin,
		1, 11, 1, 1);
	options_grid.attach(width_max_error_box,
		0, 12, 1, 1);
	options_grid.attach(width_max_error_spin,
		1, 12, 1, 1);
	options_grid.attach(round_ends_box,
		0, 13, 2, 1);
	options_grid.attach(auto_loop_box,
		0, 14, 2, 1);
	options_grid.attach(auto_extend_box,
		0, 15, 2, 1);
	options_grid.attach(auto_link_box,
		0, 16, 2, 1);
	options_grid.attach(feather_label,
		0, 17, 1, 1);
	options_grid.attach(feather_dist,
		1, 17, 1, 1);
	options_grid.attach(link_origins_box,
		0, 18, 2, 1);
	options_grid.attach(auto_export_box,
		0, 19, 2, 1);
	options_grid.attach(trim_checkbutton,
		0, 20, 2, 1);
	options_grid.attach(align_trim_checkbutton,
		0, 21, 2, 1);

	// T8.6 Pen Stabilizer, Centerline/Contour Smoothing, Drawing Options, Pencil Textures & Popovers
	{
		synfigapp::BrushManager& bm = synfigapp::BrushManager::instance();
		bm.load_from_settings();

		stabilizer_mode_label.set_label(_("Stabilizer:"));
		stabilizer_mode_label.set_halign(Gtk::ALIGN_START);
		stabilizer_mode_combo.append("0", _("Off"));
		stabilizer_mode_combo.append("1", _("Average"));
		stabilizer_mode_combo.append("2", _("Weighted"));
		stabilizer_mode_combo.append("3", _("Pulled String"));
		stabilizer_mode_combo.set_active(static_cast<int>(bm.stabilizer().mode));
		stabilizer_mode_combo.signal_changed().connect([this]() {
			synfigapp::BrushManager& m = synfigapp::BrushManager::instance();
			m.stabilizer().mode = static_cast<synfigapp::StabilizerMode>(std::max(0, stabilizer_mode_combo.get_active_row_number()));
			m.save_to_settings();
		});

		stabilizer_dist_label.set_label(_("Stabilizer Distance:"));
		stabilizer_dist_label.set_halign(Gtk::ALIGN_START);
		stabilizer_dist_adj->set_value(bm.stabilizer().distance);
		stabilizer_dist_spin.signal_value_changed().connect([this]() {
			synfigapp::BrushManager& m = synfigapp::BrushManager::instance();
			m.stabilizer().distance = stabilizer_dist_adj->get_value();
			m.save_to_settings();
		});

		synfigapp::BrushPreset active_p = bm.get_active_preset(synfigapp::PRESET_PENCIL);
		centerline_smooth_label.set_label(_("Centerline Smoothing:"));
		centerline_smooth_label.set_halign(Gtk::ALIGN_START);
		centerline_smooth_adj->set_value(active_p.centerline_smoothing);
		centerline_smooth_spin.signal_value_changed().connect([this]() {
			synfigapp::BrushManager& m = synfigapp::BrushManager::instance();
			synfigapp::BrushPreset p = m.get_active_preset(synfigapp::PRESET_PENCIL);
			p.centerline_smoothing = centerline_smooth_adj->get_value();
			m.update_preset(p.id, p);
		});

		contour_smooth_label.set_label(_("Contour Smoothing:"));
		contour_smooth_label.set_halign(Gtk::ALIGN_START);
		contour_smooth_adj->set_value(active_p.contour_smoothing);
		contour_smooth_spin.signal_value_changed().connect([this]() {
			synfigapp::BrushManager& m = synfigapp::BrushManager::instance();
			synfigapp::BrushPreset p = m.get_active_preset(synfigapp::PRESET_PENCIL);
			p.contour_smoothing = contour_smooth_adj->get_value();
			m.update_preset(p.id, p);
		});

		draw_option_label.set_label(_("Drawing Option:"));
		draw_option_label.set_halign(Gtk::ALIGN_START);
		draw_option_combo.append("0", _("Normal"));
		draw_option_combo.append("1", _("Draw Behind"));
		draw_option_combo.append("2", _("Auto Fill"));
		draw_option_combo.append("3", _("Stencil Brush"));
		draw_option_combo.append("4", _("Overlay"));
		draw_option_combo.append("5", _("Repaint Brush"));
		draw_option_combo.set_active(static_cast<int>(bm.get_draw_option()));
		draw_option_combo.signal_changed().connect([this]() {
			synfigapp::BrushManager& m = synfigapp::BrushManager::instance();
			m.set_draw_option(static_cast<synfigapp::DrawOptionMode>(std::max(0, draw_option_combo.get_active_row_number())));
			m.save_to_settings();
		});

		pencil_texture_label.set_label(_("Pencil Texture:"));
		pencil_texture_label.set_halign(Gtk::ALIGN_START);
		rebuild_pencil_texture_combo();
		pencil_texture_combo.signal_changed().connect([this]() {
			synfig::String tid = pencil_texture_combo.get_active_id();
			if (!tid.empty()) {
				synfigapp::BrushManager& m = synfigapp::BrushManager::instance();
				m.set_selected_pencil_texture_id(tid);
				synfigapp::BrushPreset p = m.get_active_preset(synfigapp::PRESET_PENCIL);
				p.tip_id = tid;
				p.textured_tip = true;
				m.update_preset(p.id, p);
			}
		});

		pencil_stencil_label.set_label(_("Pencil Stencil:"));
		pencil_stencil_label.set_halign(Gtk::ALIGN_START);
		pencil_stencil_combo.append("0", _("Uniform"));
		pencil_stencil_combo.append("1", _("Taper Both Ends"));
		pencil_stencil_combo.append("2", _("Taper Start"));
		pencil_stencil_combo.append("3", _("Taper End"));
		pencil_stencil_combo.append("4", _("Calligraphy"));
		pencil_stencil_combo.append("5", _("Swell Middle"));
		pencil_stencil_combo.set_active(static_cast<int>(active_p.stencil));
		pencil_stencil_combo.signal_changed().connect([this]() {
			synfigapp::BrushManager& m = synfigapp::BrushManager::instance();
			synfigapp::BrushPreset p = m.get_active_preset(synfigapp::PRESET_PENCIL);
			p.stencil = static_cast<synfigapp::PencilStencilType>(std::max(0, pencil_stencil_combo.get_active_row_number()));
			m.update_preset(p.id, p);
		});

		t86_buttons_box.set_orientation(Gtk::ORIENTATION_VERTICAL);
		t86_buttons_box.set_spacing(3);
		t86_buttons_box.pack_start(pressure_feel_button, false, false, 0);
		t86_buttons_box.pack_start(brush_props_button, false, false, 0);
		t86_buttons_box.pack_start(edit_pencil_lines_button, false, false, 0);

		pressure_feel_button.signal_clicked().connect(sigc::mem_fun(*this, &StateDraw_Context::open_pressure_feel_popover));
		brush_props_button.signal_clicked().connect(sigc::mem_fun(*this, &StateDraw_Context::open_brush_properties_popover));
		edit_pencil_lines_button.signal_clicked().connect(sigc::mem_fun(*this, &StateDraw_Context::open_edit_pencil_lines_popover));

		options_grid.attach(stabilizer_mode_label, 0, 22, 1, 1);
		options_grid.attach(stabilizer_mode_combo, 1, 22, 1, 1);
		options_grid.attach(stabilizer_dist_label, 0, 23, 1, 1);
		options_grid.attach(stabilizer_dist_spin,  1, 23, 1, 1);
		options_grid.attach(centerline_smooth_label, 0, 24, 1, 1);
		options_grid.attach(centerline_smooth_spin,  1, 24, 1, 1);
		options_grid.attach(contour_smooth_label, 0, 25, 1, 1);
		options_grid.attach(contour_smooth_spin,  1, 25, 1, 1);
		options_grid.attach(draw_option_label, 0, 26, 1, 1);
		options_grid.attach(draw_option_combo, 1, 26, 1, 1);
		options_grid.attach(pencil_texture_label, 0, 27, 1, 1);
		options_grid.attach(pencil_texture_combo, 1, 27, 1, 1);
		options_grid.attach(pencil_stencil_label, 0, 28, 1, 1);
		options_grid.attach(pencil_stencil_combo, 1, 28, 1, 1);
		options_grid.attach(t86_buttons_box, 0, 29, 2, 1);
	}

	// Contour ink
	contour_label.set_label(_("Contour Ink"));
	contour_label.set_halign(Gtk::ALIGN_START);
	contour_switch.set_halign(Gtk::ALIGN_START);
	contour_switch.set_tooltip_text(_("Each stroke gets an outline in the outline colour and a fill in the fill colour"));
	contour_thickness_label.set_label(_("Contour Thickness"));
	contour_thickness_label.set_halign(Gtk::ALIGN_START);
	contour_thickness_dist.set_digits(2);
	contour_thickness_dist.set_range(0, 10000000);
	contour_connect_label.set_label(_("Join Fills"));
	contour_connect_label.set_halign(Gtk::ALIGN_START);
	contour_connect_switch.set_halign(Gtk::ALIGN_START);
	contour_connect_switch.set_tooltip_text(_("Where strokes cross, their fills join and the outlines stay around them"));
	// Right under the layer types, where it is seen without scrolling
	options_grid.insert_row(4); options_grid.insert_row(4); options_grid.insert_row(4);
	options_grid.attach(contour_label, 0, 4, 1, 1);
	options_grid.attach(contour_switch, 1, 4, 1, 1);
	options_grid.attach(contour_thickness_label, 0, 5, 1, 1);
	options_grid.attach(contour_thickness_dist, 1, 5, 1, 1);
	options_grid.attach(contour_connect_label, 0, 6, 1, 1);
	options_grid.attach(contour_connect_switch, 1, 6, 1, 1);
	// The contour is drawn with advanced outlines
	contour_switch.property_active().signal_changed().connect([this]() {
		const bool on = contour_switch.get_active();
		contour_thickness_dist.set_sensitive(on);
		contour_connect_switch.set_sensitive(on);
		if (on) use_contour_layers();
	});

	options_grid.set_vexpand(false);
	options_grid.set_border_width(GAP*2);
	options_grid.set_row_spacing(GAP);
	options_grid.set_margin_bottom(0);
	options_grid.show_all();

	fill_last_stroke_button.signal_clicked().connect(
		sigc::mem_fun(*this, &StateDraw_Context::fill_last_stroke));
	pressure_width_checkbutton.signal_toggled().connect(
		sigc::mem_fun(*this, &StateDraw_Context::UpdateUsePressure));
	layer_advanced_outline_togglebutton.signal_toggled().connect(
		sigc::mem_fun(*this, &StateDraw_Context::UpdateCreateAdvancedOutline));
	localthres_spin.signal_value_changed().connect(
		sigc::mem_fun(*this, &StateDraw_Context::UpdateSmoothness));
	globalthres_spin.signal_value_changed().connect(
		sigc::mem_fun(*this, &StateDraw_Context::UpdateSmoothness));

	refresh_tool_options();
	App::dialog_tool_options->present();

	// Hide all tangent and width ducks
	get_work_area()->set_type_mask(get_work_area()->get_type_mask()-Duck::TYPE_TANGENT-Duck::TYPE_WIDTH);
	get_canvas_view()->toggle_duck_mask(Duck::TYPE_NONE);

	// Turn off layer clicking
	get_work_area()->set_allow_layer_clicks(false);

	// Turn off duck clicking
	get_work_area()->set_allow_duck_clicks(false);

	// Disable the time bar
	get_canvas_view()->set_sensitive_timebar(false);

	// Connect a signal
	//get_work_area()->signal_user_click().connect(sigc::mem_fun(*this,&studio::StateDraw_Context::on_user_click));

	get_work_area()->set_cursor(Gdk::PENCIL);

	App::dock_toolbox->refresh();

	refresh_ducks();
}

void
StateDraw_Context::UpdateUsePressure()
{
	bool status(get_pressure_width_flag());
	min_pressure_label.set_sensitive(status);
	min_pressure_checkbutton.set_sensitive(status);
	min_pressure_spin.set_sensitive(status);
}

void
StateDraw_Context::UpdateCreateAdvancedOutline()
{
	width_max_error_label.set_sensitive(get_layer_advanced_outline_flag());
	width_max_error_spin.set_sensitive(get_layer_advanced_outline_flag());
}

void
StateDraw_Context::UpdateSmoothness()
{
	localthres_radiobutton.set_active(localthres_spin.is_focus());
	globalthres_radiobutton.set_active(globalthres_spin.is_focus());
}

void
StateDraw_Context::refresh_tool_options()
{
	App::dialog_tool_options->clear();
	App::dialog_tool_options->set_widget(options_grid);
	App::dialog_tool_options->set_local_name(_("Draw Tool"));
	App::dialog_tool_options->set_icon("tool_draw_icon");

	App::dialog_tool_options->add_button(
		"tool_fill_icon",
		_("Fill Last Stroke")
	)->signal_clicked().connect(
		sigc::mem_fun(
			*this,
			&StateDraw_Context::fill_last_stroke));
}

Smach::event_result
StateDraw_Context::event_refresh_tool_options(const Smach::event& /*x*/)
{
	refresh_tool_options();
	return Smach::RESULT_ACCEPT;
}

StateDraw_Context::~StateDraw_Context()
{
	delete pressure_popover;
	delete props_popover;
	delete edit_lines_popover;
	save_settings();

	App::dialog_tool_options->clear();

	get_work_area()->reset_cursor();

	// Enable the time bar
	get_canvas_view()->set_sensitive_timebar(true);

	// Refresh the work area
	get_work_area()->queue_draw();

	App::dock_toolbox->refresh();
}

Smach::event_result
StateDraw_Context::event_stop_handler(const Smach::event& /*x*/)
{
	//throw Smach::egress_exception();
	throw &state_normal;
	return Smach::RESULT_OK;
}

Smach::event_result
StateDraw_Context::event_refresh_handler(const Smach::event& /*x*/)
{
	refresh_ducks();
	return Smach::RESULT_ACCEPT;
}

Smach::event_result
StateDraw_Context::event_mouse_down_handler(const Smach::event& x)
{
	const EventMouse& event(*reinterpret_cast<const EventMouse*>(&x));
	switch(event.button)
	{
	case BUTTON_LEFT:
		{
			// Enter the stroke state to get the stroke
			get_canvas_view()->get_smach().push_state(&state_stroke);
			return Smach::RESULT_ACCEPT;
		}

	default:
		return Smach::RESULT_OK;
	}
}

#define SIMILAR_TANGENT_THRESHOLD	(0.2)

struct DepthCounter
{
	int &i;
	DepthCounter(int &i):i(i) { i++; }
	~DepthCounter() { i--; }
};

Smach::event_result
StateDraw_Context::event_stroke(const Smach::event& x)
{
//	debugclass debugger("StateDraw_Context::event_stroke(const Smach::event& x)");

	const EventStroke& event(*reinterpret_cast<const EventStroke*>(&x));

	assert(event.stroke_data);

	last_stroke_tilt_x = event.avg_tilt_x;
	last_stroke_tilt_y = event.avg_tilt_y;
	last_stroke_rotation = event.avg_rotation;

	get_work_area()->add_stroke(event.stroke_data,synfigapp::Main::get_outline_color());

	if(nested==0)
	{
		WorkArea::DirtyTrap dirty_trap(*get_work_area());
		Smach::event_result result;
		result = process_stroke(event.stroke_data, event.width_data, (event.modifier&Gdk::CONTROL_MASK) || (event.modifier&Gdk::BUTTON2_MASK));
		process_queue();
		return result;
	}

	stroke_queue.push_back(std::pair<StrokeData,WidthData>(event.stroke_data,event.width_data));

	return Smach::RESULT_ACCEPT;
}

bool
StateDraw_Context::process_queue()
{
//	debugclass debugger("StateDraw_Context::process_queue()");
	if(nested)
		return true;
	DepthCounter depth_counter(nested);
	while(!stroke_queue.empty())
	{
		std::pair<StrokeData,WidthData> front(stroke_queue.front());
		process_stroke(front.first,front.second);
		stroke_queue.pop_front();
	}
	return false;
}

Smach::event_result
StateDraw_Context::process_stroke(StrokeData stroke_data, WidthData width_data, bool region_flag)
{
//	debugclass debugger("StateDraw_Context::process_stroke");
	DepthCounter depth_counter(nested);

	const float radius(
		// synfigapp::Main::get_bline_width().units(get_canvas()->rend_desc()) +
		get_bline_width() +
		(std::fabs(get_work_area()->get_pw())+ std::fabs(get_work_area()->get_ph()))*5);

	// If we aren't using pressure width,
	// then set all the width to 1
	if(!get_pressure_width_flag())
	{
		std::list<synfig::Real>::iterator iter;
		for(iter=width_data->begin();iter!=width_data->end();++iter)
		{
			*iter=1.0;
		}
	}

	std::list<synfig::BLinePoint> bline;
	std::list<synfig::WidthPoint> wplist;
	bool loop_bline_flag(false);

	//Changed by Adrian - use resident class :)
	//synfigapp::convert_stroke_to_bline(bline, *event.stroke_data,*event.width_data, synfigapp::Main::get_bline_width());
	// blineconv.width = synfigapp::Main::get_bline_width().units(get_canvas()->rend_desc());
	blineconv.width = get_bline_width();

	if (get_local_threshold_flag())
	{
		float pw = get_work_area()->get_pw();
		float ph = get_work_area()->get_ph();

		blineconv.pixelwidth = sqrt(pw*pw+ph*ph);
		blineconv.smoothness = get_lthres();
	}

	if (get_global_threshold_flag())
	{
		blineconv.pixelwidth = 1;
		blineconv.smoothness = get_gthres();
	}

	// Apply separate Centerline and Contour smoothing (T8.6)
	{
		const synfigapp::BrushPreset active_p = synfigapp::BrushManager::instance().get_active_preset(synfigapp::PRESET_PENCIL);
		if (active_p.centerline_smoothing > 0.1)
			synfigapp::StrokeSmoother::smooth_centerline(*stroke_data, active_p.centerline_smoothing);
		if (active_p.contour_smoothing > 0.1)
			synfigapp::StrokeSmoother::smooth_contour(*width_data, active_p.contour_smoothing);
	}

	// Apply Drawing Guide stroke constraint (T7.5: Ruler / Square Grid / Alignment)
	synfigapp::DrawingGuides::instance().constrain_stroke(*stroke_data);

	blineconv(bline,*stroke_data,*width_data);

	// Apply Pencil Stencil profile if selected
	{
		const synfigapp::BrushPreset active_p = synfigapp::BrushManager::instance().get_active_preset(synfigapp::PRESET_PENCIL);
		if (active_p.stencil != synfigapp::STENCIL_UNIFORM && !bline.empty()) {
			std::vector<synfig::BLinePoint> pts(bline.begin(), bline.end());
			synfigapp::StrokeSmoother::apply_pencil_stencil(pts, active_p.stencil, active_p.min_size, active_p.max_size);
			bline.assign(pts.begin(), pts.end());
		}
	}

	if(get_layer_advanced_outline_flag())
	{
		wplistconv.err2max=get_width_max_error()/100;
		wplistconv(wplist, *stroke_data,*width_data);
		// returned widths are homogeneous position
		// let's convert it to standard position
		// as it is the default for new adv. outlines layers
		for (std::list<synfig::WidthPoint>::iterator iter = wplist.begin(); iter != wplist.end(); ++iter)
			iter->set_position(hom_to_std(ValueBase::List(bline.begin(), bline.end()), iter->get_position(), false, false));
	}
	// print out results
	//synfig::info("-----------widths");
	//for (std::list<synfig::WidthPoint>::iterator iter = wplist.begin(); iter != wplist.end(); ++iter) {
		//if(!iter->get_dash())
			//synfig::info("Widthpoint W=%f, P=%f", iter->get_width(), iter->get_position());
	//}
	// results end

	//Postprocess to require minimum pressure
	if(get_min_pressure_flag())
	{
		synfigapp::BLineConverter::EnforceMinWidth(bline,get_min_pressure());
		if(get_layer_advanced_outline_flag())
			synfigapp::WPListConverter::EnforceMinWidth(wplist,get_min_pressure());
	}

	if (trim_checkbutton.get_active()) {
		std::vector<BLinePoint> points(bline.begin(), bline.end());
		std::vector<WidthPoint> widths(wplist.begin(), wplist.end());
		if (synfigapp::VectorCut::trim_loop(points, widths, align_trim_checkbutton.get_active())) {
			bline.assign(points.begin(), points.end());
			wplist.assign(widths.begin(), widths.end());
			loop_bline_flag = true;
		}
	}

	// If the start and end points are similar, then make them the same point
	if (!loop_bline_flag && get_auto_loop_flag() &&
		bline.size() > 2 &&
		(bline.front().get_vertex() - bline.back().get_vertex()).mag() <= radius)
	{
		loop_bline_flag=true;
		Vector tangent;
		Real width(0);

		while (bline.size() > 2 &&
			   (bline.front().get_vertex() - bline.back().get_vertex()).mag() <= radius)
		{
			Real size(Real(bline.size()));
			tangent=bline.back().get_tangent1();
			width=bline.back().get_width();
			bline.pop_back();
			if(get_layer_advanced_outline_flag())
				for (std::list<synfig::WidthPoint>::iterator iter = wplist.begin(); iter != wplist.end(); ++iter)
					iter->set_position(iter->get_position()+1/(size-1));
		}

		if(std::fabs(bline.front().get_tangent1().norm()*tangent.norm().perp())>SIMILAR_TANGENT_THRESHOLD)
		{
			// If the tangents are not similar, then
			// split the tangents
			bline.front().set_split_tangent_both(true);
			bline.front().set_tangent1(tangent);
		}
		else
		{
			// If the tangents are similar, then set the tangent
			// to the average of the two
			bline.front().set_tangent((tangent+bline.front().get_tangent1())*0.5f);
		}

		// Add the widths of the two points
		{
			Real tmp_width(bline.front().get_width()+width);
			tmp_width=tmp_width<=1?tmp_width:1;
			bline.front().set_width(tmp_width);
			if(get_layer_advanced_outline_flag())
			{
				Real width_front=wplist.front().get_width();
				Real width_back=wplist.back().get_width();
				wplist.front().set_width((width_front+width_back)/2.0);
				wplist.pop_back();
			}
		}
	}

	// If the bline only has one blinepoint, then there is nothing to do.
	if(bline.size() < 2)
	{
		// hide the 'stroke' line we were drawing, unless the user
		// explicitly requests that they are kept
		if (!getenv("SYNFIG_KEEP_ABORTED_DRAW_LINES"))
			refresh_ducks();

		return Smach::RESULT_OK;
	}

	ValueNode::Handle value_node_origin = nullptr;
	int layers_to_create = get_layer_region_flag() +
			get_layer_outline_flag() +
			get_layer_advanced_outline_flag() +
			get_layer_textured_outline_flag();
	if (get_layer_link_origins_flag() && layers_to_create > 1)
		value_node_origin = ValueNode_Const::create(Vector());

	if(region_flag)
		return new_region(bline,radius,value_node_origin);

	if (synfigapp::DrawingGuides::instance().has_active_symmetry()) {
		synfigapp::Action::PassiveGrouper sym_group(get_canvas_interface()->get_instance().get(), _("Symmetry Sketch"));
		const std::vector<std::list<synfig::BLinePoint> > mirrors = synfigapp::DrawingGuides::instance().mirror_bline(bline);
		Smach::event_result res = new_bline(bline, wplist, loop_bline_flag, radius, value_node_origin);
		for (size_t m = 0; m < mirrors.size(); ++m) {
			ValueNode::Handle mirror_origin = nullptr;
			new_bline(mirrors[m], wplist, loop_bline_flag, radius, mirror_origin);
		}
		return res;
	}

	return new_bline(bline,wplist,loop_bline_flag,radius,value_node_origin);
}

Smach::event_result
StateDraw_Context::new_bline(std::list<synfig::BLinePoint> bline,std::list<synfig::WidthPoint> wplist,bool loop_bline_flag,float radius,ValueNode::Handle &value_node_origin)
{
	synfigapp::SelectionManager::LayerList layer_list;

	// Create the action group
	synfigapp::Action::PassiveGrouper group(get_canvas_interface()->get_instance().get(),_("Sketch Spline"));

	bool shift_origin = false;
	Vector shift_origin_vector;
	bool join_start_no_extend=false,join_finish_no_extend=false;
	synfigapp::ValueDesc start_duck_value_desc,finish_duck_value_desc;
	bool extend_start=false,extend_finish=false,complete_loop=false;
	bool extend_start_join_same=false,extend_start_join_different=false;
	bool extend_finish_join_same=false,extend_finish_join_different=false;
	int start_duck_index = 0,finish_duck_index = 0; // initialized to keep the compiler happy; shouldn't be needed though
	ValueNode_BLine::Handle start_duck_value_node_bline=nullptr,finish_duck_value_node_bline=nullptr;

	// Set blend_method to static (consistent with other Layers)
	ValueBase blend_param_value(get_blend());
	blend_param_value.set_static(true);

	// Find any ducks at the start or end that we might attach to
	// (this used to only run if we didn't just draw a loop - ie. !loop_bline_flag
	// but having loops auto-connect can be useful as well)
	if(get_auto_extend_flag() || get_auto_link_flag())
	{
		Duck::Handle start_duck(get_work_area()->find_duck(bline.front().get_vertex(), radius, Duck::TYPE_VERTEX));
		Duck::Handle finish_duck(get_work_area()->find_duck(bline.back().get_vertex(), radius, Duck::TYPE_VERTEX));

		// check whether the start of the new line extends an
		// existing line.  this is only the case if the new
		// line isn't a self-contained loop, and if the new
		// line starts at one of the ends of an existing line
		if(start_duck)do
		{
			if(!(start_duck_value_desc=start_duck->get_value_desc()))break;
			if(loop_bline_flag)break; // loops don't extend anything
			if(!start_duck_value_desc.parent_is_value_node())break;
			start_duck_index=start_duck_value_desc.get_index(); // which point on the line did we start drawing at
			start_duck_value_node_bline=ValueNode_BLine::Handle::cast_dynamic(start_duck_value_desc.get_parent_value_node());
			if(!get_auto_extend_flag())break;

			// don't extend looped blines
			if(start_duck_value_node_bline&&!start_duck_value_node_bline->get_loop()&&
			   // did we start drawing at either end of the line?
			   (start_duck_index==0||start_duck_index==start_duck_value_node_bline->link_count()-1))
			{
				extend_start=true;
				shift_origin=true;
				shift_origin_vector=start_duck->get_origin();
			}
		}while(0);

		// check whether the end of the new line extends an
		// existing line.  this is only the case if the new
		// line isn't a self-contained loop, and if the new
		// line ends at one of the ends of an existing line
		if(finish_duck)do
		{
			if(!(finish_duck_value_desc=finish_duck->get_value_desc()))break;
			if(loop_bline_flag)break;
			if(!finish_duck_value_desc.parent_is_value_node())break;
			finish_duck_index=finish_duck_value_desc.get_index();
			finish_duck_value_node_bline=ValueNode_BLine::Handle::cast_dynamic(finish_duck_value_desc.get_parent_value_node());
			if(!get_auto_extend_flag())break;

			// don't extend looped blines
			if(finish_duck_value_node_bline&&!finish_duck_value_node_bline->get_loop()&&
			   (finish_duck_index==0||finish_duck_index==finish_duck_value_node_bline->link_count()-1))
			{
				if(extend_start)
				{
					// we've started and finished drawing at the end of a bline.  we can't
					// extend both blines, so unless we started and finished at the 2 ends
					// of the same bline, only extend the one we started on
					if(start_duck_value_node_bline==finish_duck_value_node_bline)
						complete_loop=extend_finish=true;
				}else{
					extend_finish=true;
					shift_origin=true;
					shift_origin_vector=finish_duck->get_origin();
				}
			}
		}while(0);

		// if the new line's start didn't extend an existing line,
		// check whether it needs to be linked to an existing duck
		if(!extend_start&&get_auto_link_flag()&&start_duck&&start_duck_value_desc)
		{
			synfig::Type &type(start_duck_value_desc.get_value_type());
			if (type == synfig::type_bline_point)
				start_duck_value_desc=synfigapp::ValueDesc(LinkableValueNode::Handle::cast_dynamic(start_duck_value_desc.get_value_node()),0);
			if (type == synfig::type_bline_point || type == synfig::type_vector)
			{
				if (!shift_origin || shift_origin_vector == start_duck->get_origin())
				{
					shift_origin = true;
					shift_origin_vector = start_duck->get_origin();
					if (extend_finish)
						if(start_duck_value_node_bline&&start_duck_value_node_bline==finish_duck_value_node_bline)
							extend_finish_join_same=true;
						else
							extend_finish_join_different=true;
					else
						join_start_no_extend=true;
				}
			}
		}
		// if the new line's end didn't extend an existing line,
		// check whether it needs to be linked to an existing duck
		if(!extend_finish&&get_auto_link_flag()&&finish_duck&&finish_duck_value_desc)
		{
			synfig::Type &type(finish_duck_value_desc.get_value_type());
			if (type == synfig::type_bline_point)
				finish_duck_value_desc=synfigapp::ValueDesc(LinkableValueNode::Handle::cast_dynamic(finish_duck_value_desc.get_value_node()),0);
			if (type == synfig::type_bline_point || type == synfig::type_vector)
			{
				if (!shift_origin || shift_origin_vector == finish_duck->get_origin())
				{
					shift_origin = true;
					shift_origin_vector = finish_duck->get_origin();
					if(extend_start)
						if(finish_duck_value_node_bline&&start_duck_value_node_bline==finish_duck_value_node_bline)
							extend_start_join_same=true;
						else
							extend_start_join_different=true;
					else
						join_finish_no_extend=true;
				}
			}
		}
	}

	ValueNode_BLine::Handle value_node;
	std::list<synfig::BLinePoint> trans_bline;

	{
		std::list<synfig::BLinePoint>::iterator iter;
		const synfig::TransformStack& transform(get_work_area()->get_curr_transform_stack());

		for(iter=bline.begin();iter!=bline.end();++iter)
		{
			BLinePoint bline_point(*iter);
			Point new_vertex(transform.unperform(bline_point.get_vertex()));

			bline_point.set_tangents(
				transform.unperform(
					bline_point.get_tangent1()+bline_point.get_vertex()
				) -new_vertex,
				transform.unperform(
					bline_point.get_tangent2()+bline_point.get_vertex()
				) -new_vertex
			);

			if (shift_origin)
				new_vertex=new_vertex-shift_origin_vector;

			bline_point.set_vertex(new_vertex);

			trans_bline.push_back(bline_point);
		}
		value_node=ValueNode_BLine::create(synfig::ValueBase(synfig::ValueBase::List(trans_bline.begin(), trans_bline.end()),loop_bline_flag));

		Canvas::Handle canvas(get_canvas_view()->get_canvas());
		Layer::Handle layer(get_canvas_view()->get_selection_manager()->get_selected_layer());
		if (layer) canvas=layer->get_canvas();
		value_node->set_member_canvas(canvas);
	}

	Smach::event_result result;
	synfig::ValueNode_DynamicList::ListEntry source;

	// the new line's start extends an existing line
	if(extend_start)
	{
		int target_offset = 0;
		if(complete_loop)trans_bline.pop_back();
		trans_bline.pop_front();
		if(start_duck_index==0)
		{	// We need to reverse the BLine first.
			reverse_bline(trans_bline);
			reverse_wplist(wplist);
			result=extend_bline_from_begin(start_duck_value_node_bline,trans_bline,wplist,complete_loop);
			source=start_duck_value_node_bline->list.front();
			target_offset=trans_bline.size();
		}
		else
		{
			result=extend_bline_from_end(start_duck_value_node_bline,trans_bline,wplist,complete_loop);
			source=start_duck_value_node_bline->list.back();
		}

		if(extend_start_join_different)
			LinkableValueNode::Handle::cast_dynamic(source.value_node)->
				set_link("point",finish_duck_value_desc.get_value_node());
		else if(extend_start_join_same)
			LinkableValueNode::Handle::cast_dynamic(source.value_node)->
				set_link("point",synfigapp::ValueDesc(LinkableValueNode::Handle::cast_dynamic(start_duck_value_node_bline->
													list[target_offset+finish_duck_index].value_node),0).get_value_node());
		return result;
	}

	// the new line's end extends an existing line
	if(extend_finish)
	{
		int target_offset = 0;
		trans_bline.pop_back();
		if(finish_duck_index==0)
		{
			result=extend_bline_from_begin(finish_duck_value_node_bline,trans_bline, wplist,false);
			source=finish_duck_value_node_bline->list.front();
			target_offset=trans_bline.size();
		}
		else
		{	// We need to reverse the BLine first.
			reverse_bline(trans_bline);
			reverse_wplist(wplist);
			result=extend_bline_from_end(finish_duck_value_node_bline,trans_bline, wplist,false);
			source=finish_duck_value_node_bline->list.back();
		}

		if(extend_finish_join_different)
			LinkableValueNode::Handle::cast_dynamic(source.value_node)->
				set_link("point",start_duck_value_desc.get_value_node());
		else if(extend_finish_join_same)
			LinkableValueNode::Handle::cast_dynamic(source.value_node)->
				set_link("point",synfigapp::ValueDesc(LinkableValueNode::Handle::cast_dynamic(finish_duck_value_node_bline->
													list[target_offset+start_duck_index].value_node),0).get_value_node());
		return result;
	}

	if (join_start_no_extend)
		LinkableValueNode::Handle::cast_dynamic(value_node->list.front().value_node)->
		  set_link("point",start_duck_value_desc.get_value_node());

	if (join_finish_no_extend)
		LinkableValueNode::Handle::cast_dynamic(value_node->list.back().value_node)->
		  set_link("point",finish_duck_value_desc.get_value_node());

	if(get_auto_export_flag())
		if (!get_canvas_interface()->add_value_node(value_node,get_id()))
		{
			/* it's no big deal, is it?  let's keep the shape anyway */
			// get_canvas_view()->get_ui_interface()->error(_("Unable to add value node"));
			// group.cancel();
			// increment_id();
			// return Smach::RESULT_ERROR;
		}

	last_stroke=value_node;
	last_stroke_id=get_id();
	last_value_node_origin = value_node_origin;

	{
		// Create the layer(s)
		Layer::Handle layer, layer2, layer3, somelayer;
		Canvas::Handle canvas(get_canvas_view()->get_canvas());
		int depth(0);

		// we are temporarily using the layer to hold something
		somelayer=get_canvas_view()->get_selection_manager()->get_selected_layer();
		if(somelayer)
		{
			depth=somelayer->get_depth();
			canvas=somelayer->get_canvas();
		}

		// T8.6 Drawing Options (Draw Behind, Auto Fill, Stencil Brush, Overlay, Repaint Brush)
		const synfigapp::DrawOptionMode draw_opt = synfigapp::BrushManager::instance().get_draw_option();
		if (draw_opt == synfigapp::DRAW_BEHIND && canvas) {
			depth = static_cast<int>(canvas->size());
		} else if (draw_opt == synfigapp::DRAW_STENCIL_BRUSH || draw_opt == synfigapp::DRAW_REPAINT_BRUSH) {
			blend_param_value = ValueBase(int(Color::BLEND_ONTO));
		} else if (draw_opt == synfigapp::DRAW_OVERLAY) {
			blend_param_value = ValueBase(int(Color::BLEND_OVERLAY));
		}

		const bool want_region = get_layer_region_flag() || (draw_opt == synfigapp::DRAW_AUTO_FILL && loop_bline_flag);

		// Contour ink: the stroke goes to the outlines, its fill above (joined fills share one group)
		const bool contour = get_contour_flag() && get_layer_advanced_outline_flag();
		synfigapp::ContourInk::Target contour_target;
		if (contour) {
			Layer::Handle near = somelayer;
			if (!near && canvas && depth >= 0 && depth < (int)canvas->size()) near = *std::next(canvas->begin(), depth);
			if (!synfigapp::ContourInk::target(get_canvas_interface(), canvas, depth, near, get_contour_connect_flag(), contour_target)) {
				get_canvas_view()->get_ui_interface()->error(_("Unable to create layer"));
				group.cancel();
				return Smach::RESULT_ERROR;
			}
		}

		// fill_last_stroke() will take care of clearing the selection if we're calling it
		if((get_layer_outline_flag() || get_layer_advanced_outline_flag() || get_layer_textured_outline_flag()) && want_region)
		{
			if (fill_last_stroke_and_unselect_other_layers() == Smach::RESULT_ERROR)
			{
				get_canvas_view()->get_selection_manager()->set_selected_layers(layer_list);
				get_canvas_view()->get_ui_interface()->error(_("Unable to create layer"));
				group.cancel();
				return Smach::RESULT_ERROR;
			}
		}
		else
			get_canvas_interface()->get_selection_manager()->clear_selected_layers();

		//int number(synfig::UniqueID().get_uid());

		synfigapp::PushMode push_mode(get_canvas_interface(),synfigapp::MODE_NORMAL);

		// if they're both defined, we'll add the region later
		if(get_layer_outline_flag() || get_layer_advanced_outline_flag() || get_layer_textured_outline_flag())
		{
			if(get_layer_outline_flag())
			{
				layer=get_canvas_interface()->add_drawn_layer("outline",canvas,depth);
				if (!layer)
				{
					get_canvas_view()->get_selection_manager()->set_selected_layers(layer_list);
					get_canvas_view()->get_ui_interface()->error(_("Unable to create layer"));
					group.cancel();
					return Smach::RESULT_ERROR;
				}
				layer->set_description(get_id()+_(" Outline"));

				layer->set_param("blend_method",blend_param_value);
				get_canvas_interface()->signal_layer_param_changed()(layer,"blend_method");

				layer->set_param("amount",get_opacity());
				get_canvas_interface()->signal_layer_param_changed()(layer,"amount");

				layer->set_param("width",get_bline_width());
				get_canvas_interface()->signal_layer_param_changed()(layer,"width");

				layer->set_param("round_tip[0]", get_round_ends_flag());
				get_canvas_interface()->signal_layer_param_changed()(layer, "round_tip[0]");

				layer->set_param("round_tip[1]", get_round_ends_flag());
				get_canvas_interface()->signal_layer_param_changed()(layer, "round_tip[1]");
			}
			if(get_layer_advanced_outline_flag())
			{
				layer2 = contour
					? get_canvas_interface()->add_layer_to("advanced_outline", contour_target.lines, contour_target.lines_depth)
					: get_canvas_interface()->add_drawn_layer("advanced_outline",canvas,depth);
				if (!layer2)
				{
					get_canvas_view()->get_selection_manager()->set_selected_layers(layer_list);
					get_canvas_view()->get_ui_interface()->error(_("Unable to create layer"));
					group.cancel();
					return Smach::RESULT_ERROR;
				}
				layer2->set_description(get_id()+_(" Advanced Outline"));

				layer2->set_param("blend_method",blend_param_value);
				get_canvas_interface()->signal_layer_param_changed()(layer2,"blend_method");

				layer2->set_param("amount",get_opacity());
				get_canvas_interface()->signal_layer_param_changed()(layer2,"amount");

				layer2->set_param("width",get_bline_width());
				get_canvas_interface()->signal_layer_param_changed()(layer2,"width");

				// advanced outline tip types: 1, rounded 2, squared 3, peak 4, flat
				if(get_round_ends_flag())
				{
					layer2->set_param((ValueBase(),"start_tip"), 1);
					get_canvas_interface()->signal_layer_param_changed()(layer2, (ValueBase(),"start_tip"));

					layer2->set_param((ValueBase(),"end_tip"), 1);
					get_canvas_interface()->signal_layer_param_changed()(layer2, (ValueBase(), "end_tip"));
				}
				else
				{
					layer2->set_param((ValueBase(),"start_tip"), 4);
					get_canvas_interface()->signal_layer_param_changed()(layer2, (ValueBase(), "start_tip"));

					layer2->set_param((ValueBase(),"end_tip"), 4);
					get_canvas_interface()->signal_layer_param_changed()(layer2, (ValueBase(), "end_tip"));
				}
			}
			if(get_layer_textured_outline_flag())
			{
				layer3=get_canvas_interface()->add_drawn_layer("lullaby_textured_outline",canvas,depth);
				if (!layer3)
				{
					get_canvas_view()->get_selection_manager()->set_selected_layers(layer_list);
					get_canvas_view()->get_ui_interface()->error(_("Unable to create layer"));
					group.cancel();
					return Smach::RESULT_ERROR;
				}
				layer3->set_description(get_id()+_(" Textured Outline"));

				layer3->set_param("blend_method",blend_param_value);
				get_canvas_interface()->signal_layer_param_changed()(layer3,"blend_method");

				synfigapp::BrushManager& bm = synfigapp::BrushManager::instance();
				synfigapp::BrushPreset active_p = bm.get_active_preset(synfigapp::PRESET_PENCIL);
				active_p.base_width = get_bline_width();
				active_p.tip_id = bm.get_selected_pencil_texture_id();
				bm.apply_preset_to_layer(active_p, layer3, last_stroke_tilt_x, last_stroke_tilt_y, last_stroke_rotation);

				layer3->set_param("amount", get_opacity() * bm.get_default_pencil_opacity());
				get_canvas_interface()->signal_layer_param_changed()(layer3,"amount");
				get_canvas_interface()->signal_layer_param_changed()(layer3,"width");
			}
		}
		else if(get_layer_region_flag())
		{
			layer=get_canvas_interface()->add_drawn_layer("region",canvas,depth);
			if (!layer)
			{
				get_canvas_view()->get_selection_manager()->set_selected_layers(layer_list);
				get_canvas_view()->get_ui_interface()->error(_("Unable to create layer"));
				group.cancel();
				return Smach::RESULT_ERROR;
			}
			layer->set_description(get_id()+_(" Region"));

			layer->set_param("blend_method",blend_param_value);
			get_canvas_interface()->signal_layer_param_changed()(layer,"blend_method");

			layer->set_param("amount",get_opacity());
			get_canvas_interface()->signal_layer_param_changed()(layer,"amount");
		}

		if(get_feather_size())
		{
			if(layer)
			{
				layer->set_param("feather",get_feather_size());
				get_canvas_interface()->signal_layer_param_changed()(layer,"feather");
			}
			if(get_layer_advanced_outline_flag())
			{
				layer2->set_param("feather",get_feather_size());
				get_canvas_interface()->signal_layer_param_changed()(layer2,"feather");
			}

		}
		if(get_layer_outline_flag()) assert(layer);
		if(get_layer_advanced_outline_flag()) assert(layer2);
		if(get_layer_textured_outline_flag()) assert(layer3);
		//layer->set_description(strprintf("Stroke %d",number));
		//get_canvas_interface()->signal_layer_new_description()(layer,layer->get_description());

		if (shift_origin)
		{
			if(layer)
				get_canvas_interface()->change_value(synfigapp::ValueDesc(layer,"origin"),shift_origin_vector);
			if(layer2)
				get_canvas_interface()->change_value(synfigapp::ValueDesc(layer2,"origin"),shift_origin_vector);
			if(layer3)
				get_canvas_interface()->change_value(synfigapp::ValueDesc(layer3,"origin"),shift_origin_vector);
		}
			// Regular Outline or Region
		if(layer)
		{
			synfigapp::Action::Handle action(synfigapp::Action::create("LayerParamConnect"));
			assert(action);
			action->set_param("canvas",get_canvas());
			action->set_param("canvas_interface",get_canvas_interface());
			action->set_param("layer",layer);
			if(!action->set_param("param",String("bline")))
				synfig::error("LayerParamConnect didn't like \"param\"");
			if(!action->set_param("value_node",ValueNode::Handle(value_node)))
				synfig::error("LayerParamConnect didn't like \"value_node\"");

			if(!get_canvas_interface()->get_instance()->perform_action(action))
			{
				get_canvas_view()->get_ui_interface()->error(_("Unable to create layer"));
				group.cancel();
				increment_id();
				//refresh_ducks();
				return Smach::RESULT_ERROR;
			}
			layer_list.push_back(layer);

			// only link the outline's origin parameter if the option is selected and we're creating more than one layer
			if (value_node_origin)
			{
				bool linked = link_layer_origin(layer, value_node_origin);
				if (!linked)
				{
					group.cancel();
					get_canvas_view()->get_ui_interface()->error(_("Unable to create Outline layer"));
					return Smach::RESULT_ERROR;
				}
			}
		}
		// Advanced Outline
		if(layer2)
		{
			synfigapp::Action::Handle action2(synfigapp::Action::create("LayerParamConnect"));
			assert(action2);
			ValueNode_WPList::Handle value_node_wplist;
			value_node_wplist=ValueNode_WPList::create(synfig::ValueBase(synfig::ValueBase::List(wplist.begin(), wplist.end())));
			if(value_node_wplist) value_node_wplist->set_member_canvas(get_canvas());
			action2->set_param("canvas",get_canvas());
			action2->set_param("canvas_interface",get_canvas_interface());
			action2->set_param("layer", layer2);
			action2->set_param("param", String("wplist"));
			action2->set_param("value_node", ValueNode::Handle(value_node_wplist));
			if(!get_canvas_interface()->get_instance()->perform_action(action2))
			{
				get_canvas_view()->get_ui_interface()->error(_("Unable to create layer"));
				group.cancel();
				increment_id();
				//refresh_ducks();
				return Smach::RESULT_ERROR;
			}
			synfigapp::Action::Handle action3(synfigapp::Action::create("LayerParamConnect"));
			assert(action3);
			action3->set_param("canvas",get_canvas());
			action3->set_param("canvas_interface",get_canvas_interface());
			action3->set_param("layer", layer2);
			if(!action3->set_param("param",String("bline")))
				synfig::error("LayerParamConnect didn't like \"param\"");
			if(!action3->set_param("value_node",ValueNode::Handle(value_node)))
				synfig::error("LayerParamConnect didn't like \"value_node\"");
			if(!get_canvas_interface()->get_instance()->perform_action(action3))
			{
				get_canvas_view()->get_ui_interface()->error(_("Unable to create layer"));
				group.cancel();
				increment_id();
				//refresh_ducks();
				return Smach::RESULT_ERROR;
			}
			layer_list.push_back(layer2);

			// only link the advanced outline's origin parameter if the option is selected and we're creating more than one layer
			if (value_node_origin)
			{
				bool linked = link_layer_origin(layer2, value_node_origin);
				if (!linked)
				{
					group.cancel();
					get_canvas_view()->get_ui_interface()->error(_("Unable to create Advanced Outline layer"));
					return Smach::RESULT_ERROR;
				}
			}
			if (contour) {
				// The fill colour; white, like paper, while it is the outline colour too
				Color fill_color = synfigapp::Main::get_fill_color();
				if (fill_color == synfigapp::Main::get_outline_color()) fill_color = Color::white();
				Layer::Handle fill = synfigapp::ContourInk::add_fill(get_canvas_interface(), layer2, contour_target,
					fill_color, get_contour_thickness());
				if (!fill) {
					group.cancel();
					get_canvas_view()->get_ui_interface()->error(_("Unable to create layer"));
					return Smach::RESULT_ERROR;
				}
				layer_list.push_back(fill);
			}
		}
		// Textured Outline (Lullaby T3.5)
		if(layer3)
		{
			synfigapp::Action::Handle action_tex(synfigapp::Action::create("LayerParamConnect"));
			assert(action_tex);
			action_tex->set_param("canvas",get_canvas());
			action_tex->set_param("canvas_interface",get_canvas_interface());
			action_tex->set_param("layer",layer3);
			if(!action_tex->set_param("param",String("bline")))
				synfig::error("LayerParamConnect didn't like \"param\"");
			if(!action_tex->set_param("value_node",ValueNode::Handle(value_node)))
				synfig::error("LayerParamConnect didn't like \"value_node\"");

			if(!get_canvas_interface()->get_instance()->perform_action(action_tex))
			{
				get_canvas_view()->get_ui_interface()->error(_("Unable to create layer"));
				group.cancel();
				increment_id();
				return Smach::RESULT_ERROR;
			}
			layer_list.push_back(layer3);

			if (value_node_origin)
			{
				bool linked = link_layer_origin(layer3, value_node_origin);
				if (!linked)
				{
					group.cancel();
					get_canvas_view()->get_ui_interface()->error(_("Unable to create Textured Outline layer"));
					return Smach::RESULT_ERROR;
				}
			}
		}
		get_canvas_view()->get_selection_manager()->set_selected_layers(layer_list);
	}
	increment_id();
	return Smach::RESULT_ACCEPT;
}

#ifdef _DEBUG
static void
debug_show_vertex_list(int iteration, std::list<synfigapp::ValueDesc>& vertex_list,
					   std::string title, int current)
{
	std::list<synfigapp::ValueDesc>::iterator i = vertex_list.begin();
	printf("\n%s\n  ----- iter %d : ", title.c_str(), iteration);
	int c = 0;
	synfig::LinkableValueNode::Handle last = 0;
	int start = -1;
	int index;
	int prev;
	int dir = 0;
	bool started = false;
	for ( ; i != vertex_list.end(); ++i, ++c) {
		synfigapp::ValueDesc value_desc(*i);

		if (value_desc.parent_is_value_node()) {
			if(value_desc.parent_is_linkable_value_node())
			{
				index = value_desc.get_index();
				// printf("<%d>", index);
				if (last == synfig::LinkableValueNode::Handle::cast_reinterpret(value_desc.get_parent_value_node()))
				{
					// printf("\n%s:%d\n", __FILE__, __LINE__);
					if (start != -1)
					{
						// printf("\n%s:%d\n", __FILE__, __LINE__);
						if (c == current)
						{
							// printf("\n%s:%d\n", __FILE__, __LINE__);
							if (dir)
							{
								if (started) printf(", "); else started = true;
								printf("%d--%d", start, prev);
							}
							else
							{
								if (started) printf(", "); else started = true;
								printf("%d", start);
							}
							printf(", *%d*", index);
							start = -1;
						}
						else if (dir == 0)
						{
							// printf("\n%s:%d\n", __FILE__, __LINE__);
							if (index == start + 1)
							{
								// printf("\n%s:%d\n", __FILE__, __LINE__);
								dir = 1;
								prev = index;
							}
							else if (index == start - 1)
							{
								// printf("\n%s:%d\n", __FILE__, __LINE__);
								dir = -1;
								prev = index;
							}
							else
							{
								if (started) printf(", "); else started = true;
								printf("%d", start);
								start = index;
							}
						}
						else if (index == prev + dir)
						{
							// printf("\n%s:%d\n", __FILE__, __LINE__);
							prev = index;
						}
						else
						{
							// printf("\n%s:%d\n", __FILE__, __LINE__);
							if (started) printf(", "); else started = true;
							if (prev != start)
								printf("%d--%d", start, prev);
							else
								printf("%d", start);
							// printf("\n%s:%d\n", __FILE__, __LINE__);
							start = index;
							dir = 0;
						}
					}
					else
					{
						// printf("\n%s:%d\n", __FILE__, __LINE__);
						if (c == current)
						{
							if (started) printf(", "); else started = true;
							printf("*%d*", index);
						}
						else
						{
							// printf("\n%s:%d\n", __FILE__, __LINE__);
							start = index;
							dir = 0;
						}
					}
				}
				else
				{
					// printf("\n%s:%d\n", __FILE__, __LINE__);
					if (last)
					{
						// printf("\n%s:%d\n", __FILE__, __LINE__);
						if (start != -1)
						{
							if (started) printf(", "); else started = true;
							if (dir != 0)
								printf("%d--%d", start, prev);
							else
								printf("%d", start);
						}
						// printf("\n%s:%d\n", __FILE__, __LINE__);
						printf(") ");
					}
					// printf("\n%s:%d\n", __FILE__, __LINE__);
					last = synfig::LinkableValueNode::Handle::cast_reinterpret(value_desc.get_parent_value_node());
					printf("%d:(", synfig::LinkableValueNode::Handle::cast_reinterpret(value_desc.get_parent_value_node())->link_count());
					started = false;
					// printf("\n%s:%d\n", __FILE__, __LINE__);
					if (c == current)
					{
						start = -1;
						printf("*%d*", index);
					}
					else
					{
						// printf("\n%s:%d\n", __FILE__, __LINE__);
						start = index;
						dir = 0;
					}
					// printf("\n%s:%d\n", __FILE__, __LINE__);
				}
				// printf("\n%s:%d\n", __FILE__, __LINE__);
			}
			else if (last)
				if (last) printf("?!) ");
		}
		else
		{
			last = 0;
			printf("? ");
		}
	}
	if (last)
	{
		if (started) printf(", "); else started = true;
		if (start != -1)
		{
			if (dir != 0)
				printf("%d--%d", start, prev);
			else
				printf("%d", start);
		}
		printf(")");
	}
	printf("\n");
}
#else  // _DEBUG
#define debug_show_vertex_list(a,b,c,d)
#endif	// _DEBUG

Smach::event_result
StateDraw_Context::new_region(std::list<synfig::BLinePoint> bline, synfig::Real radius, ValueNode::Handle &value_node_origin)
{
	// Create the action group
	synfigapp::Action::PassiveGrouper group(get_canvas_interface()->get_instance().get(),_("Define Region"));

	std::list<synfigapp::ValueDesc> vertex_list;

	printf("new_region with %zd bline points\n", bline.size());

	// First we need to come up with a rough list of
	// BLinePoints that we are going to be using to
	// define our region.
	{
		std::list<synfig::BLinePoint>::iterator iter;
		for(iter=bline.begin();iter!=bline.end();++iter)
		{
			Duck::Handle duck(get_work_area()->find_duck(iter->get_vertex(), 0, Duck::TYPE_VERTEX));

			if(!duck)
			{
				synfig::info(__FILE__":%d: Nothing to enclose!",__LINE__);
				return Smach::RESULT_OK;
			}

			assert(duck->get_type()==Duck::TYPE_VERTEX);

			synfigapp::ValueDesc value_desc(duck->get_value_desc());

			if(!value_desc)
			{
				synfig::info(__FILE__":%d: Got a hit, but no ValueDesc on this duck",__LINE__);
				continue;
			}

			if (value_desc.get_value_type() == synfig::type_bline_point)
			{
				//if(vertex_list.empty() || value_desc!=vertex_list.back())
				vertex_list.push_back(value_desc);
				assert(vertex_list.back().is_valid());
			}
		}
	}

	assert(vertex_list.back().is_valid());

	printf("vertex list with %zd bline points\n", vertex_list.size());

	// Remove any duplicates
	{
	}

	ValueNode_BLine::Handle value_node_bline;

	// Now we need to test for the trivial case,
	// which is where all of the vertices
	// come from one BLine.
	if(vertex_list.front().parent_is_linkable_value_node())
	{
		bool trivial_case(true);
		ValueNode::Handle trivial_case_value_node;

		trivial_case_value_node=vertex_list.front().get_parent_value_node();

		std::list<synfigapp::ValueDesc>::iterator iter;
		for(iter=vertex_list.begin();iter!=vertex_list.end();++iter)
		{
			if(trivial_case_value_node!=iter->get_parent_value_node())
			{
				trivial_case=false;
				break;
			}
		}

		// \todo - re-enable this code
		if(trivial_case && false)
		{
			synfig::info("all points are on the same bline, so just fill that line");
			value_node_bline=ValueNode_BLine::Handle::cast_dynamic(trivial_case_value_node);

			synfig::info("the line has %d vertices", value_node_bline->link_count());

			if(value_node_bline->link_count() <= 2)
			{
				synfig::info(__FILE__":%d: Vertex list too small to make region.",__LINE__);
				return Smach::RESULT_OK;
			}
		}
	}

	if(!value_node_bline && vertex_list.size() <= 2)
	{
		synfig::info(__FILE__":%d: Vertex list too small to make region.",__LINE__);
		return Smach::RESULT_OK;
	}

	// Now we need to clean the list of vertices up
	// a bit. This includes inserting missing vertices
	// and removing extraneous ones.
	// We can do this in multiple passes.
	if(!value_node_bline)
	{
		debug_show_vertex_list(0, vertex_list, "before shifting stuff", -1);
		// rearrange the list so that the first and last node are on different blines
		std::list<synfigapp::ValueDesc>::iterator iter, start;
		ValueNode::Handle last_value_node = vertex_list.back().get_parent_value_node();
		for (iter = vertex_list.begin(); iter != vertex_list.end(); ++iter) {
			if (iter->get_parent_value_node() != last_value_node)
			{
				vertex_list.insert(vertex_list.end(), vertex_list.begin(), iter);
				vertex_list.erase(vertex_list.begin(), iter);
				break;
			}
		}

		debug_show_vertex_list(0, vertex_list, "before detecting direction and limits", -1);
		// rearrange the list so that the first and last node are on different blines
		iter = vertex_list.begin();
		while (iter!=vertex_list.end())
		{
			// make a note of which bline we're looking at
			ValueNode::Handle parent_value_node = iter->get_parent_value_node();
			start = iter;
			int points_in_line = synfig::LinkableValueNode::Handle::cast_reinterpret(parent_value_node)->link_count();
			bool looped = (*parent_value_node)(get_time()).get_loop();
			int this_index, last_index = iter->get_index();
			int min_index = last_index, max_index = last_index;
			bool whole;
			int direction = 0;

			// printf("there are %d points in this line - first is index %d\n", points_in_line, last_index);

			// while we're looking at the same bline, keep going
			++iter;
			while (iter != vertex_list.end() && iter->get_parent_value_node() == parent_value_node)
			{
				this_index = iter->get_index();
				// printf("index went from %d to %d\n", last_index, this_index);
				if (looped)
				{
					if (this_index - last_index > points_in_line/2)
						while (this_index - last_index > points_in_line/2)
							this_index -= points_in_line;
					else if (last_index - this_index > points_in_line/2)
						while (last_index - this_index > points_in_line/2)
							this_index += points_in_line;
				}

				if (this_index < min_index) min_index = this_index;
				if (this_index > max_index) max_index = this_index;

				// printf("so let's imagine index went from %d to %d\n", last_index, this_index);
				if (this_index > last_index)
					direction++;
				else if (this_index < last_index)
					direction--;

				last_index = this_index;
				++iter;
			}

			// printf("min %d and max %d\n", min_index, max_index);
			whole = max_index - min_index >= points_in_line;
			min_index = (min_index % points_in_line + points_in_line) % points_in_line;
			max_index = (max_index % points_in_line + points_in_line) % points_in_line;
			// they drew around a shape more than once - what's the start/end point?  does it matter?
			if (whole) min_index = max_index = (min_index + max_index) / 2;
			// printf("processed min %d max %d whole %d\n", min_index, max_index, whole);

			LinkableValueNode::Handle linkable_parent = LinkableValueNode::Handle::cast_dynamic(parent_value_node);
			assert(linkable_parent);

			if (direction < 0)
			{
				if (whole)
				{
					// printf("whole (down) (%d) ", min_index);
					for (int i = min_index; i >= 0; i--)
					{
						// printf("%d ", i);
						vertex_list.insert(start, synfigapp::ValueDesc(linkable_parent, i));
					}
					for (int i = points_in_line - 1; i >= min_index; i--)
					{
						// printf("%d ", i);
						vertex_list.insert(start, synfigapp::ValueDesc(linkable_parent, i));
					}
				}
				else
				{
					// printf("part (down) (%d -> %d) ", max_index, min_index);
					for (int i = max_index; i != min_index; i--)
					{
						if (i == -1) i = points_in_line - 1;
						// printf("%d ", i);
						vertex_list.insert(start, synfigapp::ValueDesc(linkable_parent, i));
					}
					vertex_list.insert(start, synfigapp::ValueDesc(linkable_parent, min_index));
				}
			}
			else
			{
				if (whole)
				{
					// printf("whole (%d) ", min_index);
					for (int i = min_index; i < points_in_line; i++)
					{
						// printf("%d ", i);
						vertex_list.insert(start, synfigapp::ValueDesc(linkable_parent, i));
					}
					for (int i = 0; i <= min_index; i++)
					{
						// printf("%d ", i);
						vertex_list.insert(start, synfigapp::ValueDesc(linkable_parent, i));
					}
				}
				else
				{
					// printf("part (%d -> %d) ", min_index, max_index);
					for (int i = min_index; i != max_index; i++)
					{
						if (i == points_in_line) i = 0;
						// printf("%d ", i);
						vertex_list.insert(start, synfigapp::ValueDesc(linkable_parent, i));
					}
					vertex_list.insert(start, synfigapp::ValueDesc(linkable_parent, max_index));
				}
			}
			// printf("\n");
			// debug_show_vertex_list(0, vertex_list, "after insert", -1);
			vertex_list.erase(start, iter);
			// debug_show_vertex_list(0, vertex_list, "after delete", -1);
		}

		debug_show_vertex_list(0, vertex_list, "continuous vertices", -1);

		// \todo re-enable or delete this section
		int i=100;
		for(bool done=false;!done && i<30;i++)
		{
			debug_show_vertex_list(i, vertex_list, "in big loop", -1);

			// Set done to "true" for now. If
			// any updates are performed, we will
			// change it back to false.
			done=true;

			std::list<synfigapp::ValueDesc>::iterator prev,next;
			prev=vertex_list.end();
			--prev;	// Set prev to the last ValueDesc
			next=vertex_list.begin();
			iter=next++; // Set iter to the first value desc, and next to the second

			int current = 0;
			for ( ; iter != vertex_list.end(); prev = iter++, ++next, ++current) {
				// we need to be able to erase(next) and can't do that if next is end()
				if (next == vertex_list.end()) next = vertex_list.begin();
				debug_show_vertex_list(i, vertex_list, "in loop around vertices", current);
				synfigapp::ValueDesc value_prev(*prev);
				synfigapp::ValueDesc value_desc(*iter);
				synfigapp::ValueDesc value_next(*next);

				assert(value_desc.is_valid());
				assert(value_next.is_valid());
				assert(value_prev.is_valid());

				// synfig::info("-------");
				// synfig::info(__FILE__":%d: value_prev 0x%08X:%d",__LINE__,value_prev.get_parent_value_node().get(),value_prev.get_index());
				// synfig::info(__FILE__":%d: value_desc 0x%08X:%d",__LINE__,value_desc.get_parent_value_node().get(),value_desc.get_index());
				// synfig::info(__FILE__":%d: value_next 0x%08X:%d",__LINE__,value_next.get_parent_value_node().get(),value_next.get_index());

				/*
				  if(value_prev.parent_is_value_node() && value_desc.parent_is_value_node() && value_next.parent_is_value_node())
				  {
				  // Remove random extraneous vertices
				  if(value_prev.get_parent_value_node()==value_next.get_parent_value_node() &&
				  value_prev.get_parent_value_node()!=value_desc.get_parent_value_node())
				  {
				  vertex_list.erase(iter);
				  done=false;
				  break;
				  }
				  }
				*/

				// // Remove duplicate vertices

				// // if previous is the same as current or
				// //    current is the same as next, remove current
				// if(value_prev.get_value_node()==value_desc.get_value_node() ||
				//    value_desc.get_value_node()==value_next.get_value_node())
				// {
				//	vertex_list.erase(iter);
				//	done=false;
				//	printf("erased node - i = %d\n", i);
				//	break;
				// }

				// // if previous is the same as next, remove previous?  or next?
				// if(value_prev.get_value_node()==value_next.get_value_node())
				// {
				// 	vertex_list.erase(next);
				// 	// vertex_list.erase(prev);
				// 	done=false;
				// 	printf("erased node - i = %d\n", i);
				// 	break;
				// }

				// if 'this' and 'next' both have parents
				if (value_desc.parent_is_value_node() && value_next.parent_is_value_node())
				{
					// if they are both on the same bline - this has been handled by new code above
					if (value_desc.get_parent_value_node() == value_next.get_parent_value_node())
					{
						// // if (next != vertex_list.end())
						// {
						// 	printf("parent loop is %d and node loop is ??\n",
						// 		   (*(value_desc.get_parent_value_node()))(get_time()).get_loop()
						// 		   // value_desc.get_value_node().get_loop(),
						// 		);
						//
						// 	// Fill in missing vertices
						// 	// \todo take loops into account: seeing (15, 2, 3, 4) probably means that (0, 1) is missing, not 14 through 3
						// 	if(value_desc.get_index()<value_next.get_index()-1)
						// 	{
						// 		debug_show_vertex_list(i, vertex_list,
						// 							   strprintf("same parent, different points this %d < next-1 %d",
						// 										 value_desc.get_index(), ((value_next.get_index()-1))),
						// 							   current);
						// 		for (int index = value_desc.get_index()+1; index < value_next.get_index(); index++)
						// 		{
						// 			printf("inserting up %d\n", index);
						// 			vertex_list.insert(next, synfigapp::ValueDesc(value_desc.get_parent_value_node(), index));
						// 		}
						// 		debug_show_vertex_list(i, vertex_list, "new list", current);
						// 		done=false;
						// 		break;
						// 	}
						// 	if(value_next.get_index()<value_desc.get_index()-1)
						// 	{
						// 		debug_show_vertex_list(i, vertex_list,
						// 							   strprintf("same parent, different points next %d < this-1 %d",
						// 										 value_next.get_index(), ((value_desc.get_index()-1))),
						// 							   current);
						// 		for (int index = value_desc.get_index()-1; index > value_next.get_index(); index--)
						// 		{
						// 			printf("inserting down %d\n", index);
						// 			vertex_list.insert(next, synfigapp::ValueDesc(value_desc.get_parent_value_node(), index));
						// 		}
						// 		debug_show_vertex_list(i, vertex_list, "new list", current);
						// 		done=false;
						// 		break;
						// 	}
						// }
					}
					// 'this' and 'next' have different parents
					else
					{
						ValueNode::Handle v1 = value_desc.get_value_node();
						ValueNode::Handle v2 = value_desc.get_parent_value_node();
						if (v1 == v2)
							printf("same\n");
						else
							printf("different\n");

						if (value_desc.get_value_node() != value_next.get_value_node())
						{
							// Ensure that connections between blines are properly connected
							BLinePoint vertex(value_desc.get_value(get_time()).get(BLinePoint()));
							BLinePoint vertex_next(value_next.get_value(get_time()).get(BLinePoint()));

							//synfig::info("--------");
							//synfig::info(__FILE__":%d: vertex: [%f, %f]",__LINE__,vertex.get_vertex()[0],vertex.get_vertex()[1]);
							//synfig::info(__FILE__":%d: vertex_next: [%f, %f]",__LINE__,vertex_next.get_vertex()[0],vertex_next.get_vertex()[1]);

							// if this vertex is close to the next one, replace this vertex with a new one
							// and erase the next one
							printf("this point is %5.2f from the next point - compare with %5.2f\n",
								   (vertex.get_vertex()-vertex_next.get_vertex()).mag_squared(),
								   radius*radius);
							if((vertex.get_vertex()-vertex_next.get_vertex()).mag_squared()<radius*radius)
							{
								printf("in one - it's close\n");
								ValueNode_Composite::Handle value_node;
								ValueNode_Composite::Handle value_node_next;
								value_node=ValueNode_Composite::Handle::cast_dynamic(value_desc.get_value_node()->
																					 clone(value_desc.get_value_node()->get_parent_canvas()));
								value_node_next=ValueNode_Composite::Handle::cast_dynamic(value_next.get_value_node()->
																						  clone(value_next.get_value_node()->get_parent_canvas()));
								if(!value_node || !value_node_next)
								{
									synfig::info(__FILE__":%d: Unable to properly connect blines.",__LINE__);
									continue;
								}
								// \todo if next isn't split, don't we want to copy its 'Tangent 1' instead?
								value_node->set_link("t2",value_node_next->get_link("t2"));
								value_node->set_link("split",ValueNode_Const::create(true));

								printf("exporting\n");
								get_canvas_interface()->add_value_node(value_node,value_node->get_id() + strprintf("foo %d", rand()));

								assert(value_node->is_exported());
								// replace 'this' with the new valuenode
								*iter=synfigapp::ValueDesc(get_canvas(),value_node->get_id());
								printf("erasing next\n");
								printf("erasing next point\n");
								vertex_list.erase(next);
								done=false;
								break;
							} // this vertex isn't close to the next one
							else if (value_prev.parent_is_value_node())
							{
								printf("in two - it's far\n");
								// \todo this only makes sense if prev is on the same bline
								printf("this is index %d\n", value_desc.get_index());
								printf("prev is index %d\n", value_prev.get_index());
								bool positive_trend(value_desc.get_index()>value_prev.get_index());

								if(positive_trend)
								{
									printf("positive trend\n");
									printf("comparing index %d < link_count()-1 = %d-1 = %d\n",
										   value_desc.get_index(),
										   LinkableValueNode::Handle::cast_static(value_desc.get_parent_value_node())->link_count(),
										   LinkableValueNode::Handle::cast_static(value_desc.get_parent_value_node())->link_count()-1);
									if (value_desc.get_index()<LinkableValueNode::Handle::cast_static(value_desc.get_parent_value_node())->link_count()-1)
									{
										printf("in two - b\n");
										printf("inserting node with index %d\n", value_desc.get_index()+1);
										vertex_list.insert(next,
														   synfigapp::ValueDesc(LinkableValueNode::Handle::cast_dynamic(value_desc.get_parent_value_node()),
																				value_desc.get_index()+1));
										done=false;
										break;
									}
								}
								else // !positive_trend
								{
									printf("negative trend\n");
									if(value_desc.get_index()>0)
									{
										printf("in two - a\n");
										printf("inserting node on this line with index %d\n",
											   value_desc.get_index()-1);
										vertex_list.insert(next,
														   synfigapp::ValueDesc(LinkableValueNode::Handle::cast_dynamic(value_desc.get_parent_value_node()),
																				value_desc.get_index()-1));
										done=false;
										break;
									}
								}
							}
						}
					}
				}
			}
		}

		if(vertex_list.size()<=2)
		{
			synfig::info(__FILE__":%d: Vertex list too small to make region.",__LINE__);
			return Smach::RESULT_OK;
		}

		debug_show_vertex_list(i, vertex_list, "finished tidying list", -1);
	}

	// If we aren't the trivial case,
	// then go ahead and create the new
	// BLine value node
	if(!value_node_bline)
	{
		synfig::info("not all points are on the same bline");
		value_node_bline=ValueNode_BLine::create();

		std::list<synfigapp::ValueDesc>::iterator iter;
		for(iter=vertex_list.begin();iter!=vertex_list.end();++iter)
		{
			value_node_bline->add(iter->get_value_node());
		}

		value_node_bline->set_loop(true);
	}

	// Now we create the region layer
	// Create the layer
	{
		Layer::Handle layer;
		Canvas::Handle canvas(get_canvas_view()->get_canvas());
		int depth(0);

		// we are temporarily using the layer to hold something
		layer=get_canvas_view()->get_selection_manager()->get_selected_layer();
		if(layer)
		{
			depth=layer->get_depth();
			canvas=layer->get_canvas();
		}

		synfigapp::PushMode push_mode(get_canvas_interface(),synfigapp::MODE_NORMAL);

		layer=get_canvas_interface()->add_drawn_layer("region",canvas,depth);
		if (!layer)
		{
			get_canvas_view()->get_ui_interface()->error(_("Unable to create layer"));
			group.cancel();
			return Smach::RESULT_ERROR;
		}

		if(get_feather_size())
		{
			layer->set_param("feather",get_feather_size());
			get_canvas_interface()->signal_layer_param_changed()(layer,"feather");
		}
		get_canvas_interface()->signal_layer_param_changed()(layer,"color");

		synfigapp::Action::Handle action(synfigapp::Action::create("LayerParamConnect"));

		assert(action);

		action->set_param("canvas",get_canvas());
		action->set_param("canvas_interface",get_canvas_interface());
		action->set_param("layer",layer);
		if(!action->set_param("param",String("bline")))
			synfig::error("LayerParamConnect didn't like \"param\"");
		if(!action->set_param("value_node",ValueNode::Handle(value_node_bline)))
			synfig::error("LayerParamConnect didn't like \"value_node\"");

		if(!get_canvas_interface()->get_instance()->perform_action(action))
		{
			get_canvas_view()->get_ui_interface()->error(_("Unable to create Region layer"));
			group.cancel();
			return Smach::RESULT_ERROR;
		}

		// only link the region's origin parameter if the option is selected and we're creating more than one layer
		if (value_node_origin)
		{
			bool linked = link_layer_origin(layer, value_node_origin);
			if (!linked) {
				group.cancel();
				throw String(_("Unable to create Region layer"));
				return Smach::RESULT_ERROR;
			}
		}

		get_canvas_view()->get_selection_manager()->set_selected_layer(layer);
	}

	return Smach::RESULT_ACCEPT;
}

void
StateDraw_Context::refresh_ducks()
{
	get_canvas_view()->queue_rebuild_ducks();
/*
	get_work_area()->clear_ducks();


	std::list<std::shared_ptr<std::list<synfig::Point>>>::iterator iter;

	for(iter=stroke_list.begin();iter!=stroke_list.end();++iter)
	{
		get_work_area()->add_stroke(*iter);
	}

	get_work_area()->queue_draw();
*/
}


Smach::event_result
StateDraw_Context::extend_bline_from_begin(ValueNode_BLine::Handle value_node,std::list<synfig::BLinePoint> bline,std::list<synfig::WidthPoint> wplist,bool complete_loop)
{

	// Recreate the bline that is going to be inserted
	// First copy the list of BlinePoints
	std::list<synfig::BLinePoint> inserted_bline(bline.begin(), bline.end());
	// Add at the end the first BLinePoint of the bline to extend (it is the place where it connects)
	inserted_bline.push_back((*value_node)(get_canvas()->get_time()).get_list().front().get(BLinePoint()));
	// if doing complete loop then add at the start the last BLinePoint of the bline to extend
	// (it is where the loop closes)
	if(complete_loop)
		inserted_bline.push_front((*value_node)(get_canvas()->get_time()).get_list().back().get(BLinePoint()));
	// store the length of the inserted bline and the number of segments
	Real inserted_length(bline_length(ValueBase::List(inserted_bline.begin(), inserted_bline.end()), false, nullptr));
	int inserted_size(inserted_bline.size());
	// Determine if the bline that the layer belongs to is a Advanced Outline
	Layer::Handle layer_parent = value_node->find_first_parent_of_type<Layer>([](const Layer::Handle& layer) -> bool {
		return layer->get_name() == "advanced_outline";
	});
	bool is_advanced_outline(layer_parent);

	// Create the action group
	synfigapp::Action::PassiveGrouper group(get_canvas_interface()->get_instance().get(),_("Extend Spline"));

	if(is_advanced_outline)
	{
		ValueNode_WPList::Handle wplist_value_node(ValueNode_WPList::Handle::cast_dynamic(layer_parent->dynamic_param_list().find("wplist")->second));
		if(wplist_value_node)
		{
			// Calculate the number of blinepoints of the original bline
			int value_node_size((*value_node)(get_canvas()->get_time()).get_list().size());
			// Calculate the length of the original bline
			Real value_node_length(bline_length(ValueBase((*value_node)(get_canvas()->get_time()).get_list()), false, nullptr));
			// Retrieve the homogeneous parameter value form the layer
			bool homogeneous(layer_parent->get_param("homogeneous").get(bool()));
			//
			// Calculate the new boundaries for each width point on the old wplist
			// and modify the boundaries on the old wplist
			//
			std::list<synfig::WidthPoint> old_wplist;
			ValueBase wplist_value_base((*wplist_value_node)(get_canvas()->get_time()));
			const ValueBase::List &wplist_value_base_list = wplist_value_base.get_list();
			for(ValueBase::List::const_iterator i = wplist_value_base_list.begin(); i != wplist_value_base_list.end(); ++i)
				old_wplist.push_back(i->get(synfig::WidthPoint()));
			std::list<synfig::WidthPoint>::iterator witer;
			int i;
			for (i = 0, witer = old_wplist.begin(); witer != old_wplist.end(); ++witer, ++i) {
				synfigapp::Action::Handle action(synfigapp::Action::create("ValueDescSet"));
				assert(action);
				action->set_param("canvas", get_canvas());
				action->set_param("canvas_interface",get_canvas_interface());
				synfigapp::ValueDesc value_desc;
				Real lb_new;
				ValueNode_Composite::Handle composite(ValueNode_Composite::Handle::cast_dynamic(wplist_value_node->get_link(i)));
				if(composite)
				{
					value_desc=synfigapp::ValueDesc(composite,4);
					assert(value_desc.is_valid());
					WidthPoint wpi(*witer);
					Real lb(wpi.get_lower_bound());
					Real ub(wpi.get_upper_bound());
					Real range(ub-lb);
					Real l1(inserted_length);
					Real l2(value_node_length);
					int s1(complete_loop?inserted_size-2:inserted_size-1);
					int s2(value_node_size-1);
					if(homogeneous)
					{
						lb_new=ub-(l1+l2)*range/l2;
					}
					else
					{
						lb_new=ub-(s1+s2)*range/s2;
					}
				}
				else
				{
					group.cancel();
					return Smach::RESULT_ERROR;
				}
				action->set_param("value_desc",value_desc);
				action->set_param("new_value", ValueBase(lb_new));
				if(!get_canvas_interface()->get_instance()->perform_action(action))
				{
					get_canvas_view()->get_ui_interface()->error(_("Unable to set lower boundary for wplist"));
					group.cancel();
					return Smach::RESULT_ERROR;
				}
			}
			//
			// Calculate the new boundaries for each widthpoint of the inserted wplist
			// and insert each one in the wplist form the layer.
			// Don't add the widthpoint with position equal to 1.0
			// to avoid conflicts with the first of the existing wplist.
			// Don't add the widthpoint with position equal to 0.0 if doing
			// complete loops.
			//
			for (witer = wplist.begin(); witer != wplist.end(); ++witer) {
				if(witer->get_position() == 1.0)
					continue;
				if(complete_loop && witer->get_position() == 0.0)
					continue;
				synfigapp::Action::Handle action(synfigapp::Action::create("ValueNodeDynamicListInsert"));
				assert(action);
				synfigapp::ValueDesc value_desc(wplist_value_node,0);
				action->set_param("canvas", get_canvas());
				action->set_param("canvas_interface",get_canvas_interface());
				action->set_param("value_desc", value_desc);
				// Prepare the time to insert
				Real lb(witer->get_lower_bound());
				Real ub(witer->get_upper_bound());
				Real range(ub-lb);
				Real l1(inserted_length);
				Real l2(value_node_length);
				int s1(complete_loop?inserted_size-2:inserted_size-1);
				int s2(value_node_size-1);
				if(homogeneous)
				{
					witer->set_upper_bound(lb+(l1+l2)*range/l1);
				}
				else
				{
					witer->set_upper_bound(lb+(s1+s2)*range/s1);
				}
				if(!action->set_param("item",ValueNode::Handle(ValueNode_Composite::create(*witer))))
					synfig::error("ACTION didn't like \"item\"");
				if(!get_canvas_interface()->get_instance()->perform_action(action))
				{
					get_canvas_view()->get_ui_interface()->error(_("Unable to insert item"));
					group.cancel();
					return Smach::RESULT_ERROR;
				}
			}
		} // endif wplist_value_node exists
	} // endif is advanced outline

	if (complete_loop)
	{
		synfigapp::Action::Handle action(synfigapp::Action::create("ValueNodeDynamicListLoop"));
		assert(action);

		action->set_param("canvas",get_canvas());
		action->set_param("canvas_interface",get_canvas_interface());
		action->set_param("value_node",ValueNode::Handle(value_node));

		if(!get_canvas_interface()->get_instance()->perform_action(action))
		{
			get_canvas_view()->get_ui_interface()->error(_("Unable to set loop for spline"));
			group.cancel();
			return Smach::RESULT_ERROR;
		}
	}

	std::list<synfig::BLinePoint>::reverse_iterator iter;
	for(iter=bline.rbegin();!(iter==bline.rend());++iter)
	{
		ValueNode_Composite::Handle composite(ValueNode_Composite::create(*iter));

		synfigapp::Action::Handle action(synfigapp::Action::create("ValueNodeDynamicListInsert"));

		assert(action);
		synfigapp::ValueDesc value_desc(value_node,0);

		action->set_param("canvas",get_canvas());
		action->set_param("canvas_interface",get_canvas_interface());
		action->set_param("value_desc",value_desc);
		if(!action->set_param("item",ValueNode::Handle(composite)))
			synfig::error("ACTION didn't like \"item\"");

		if(!get_canvas_interface()->get_instance()->perform_action(action))
		{
			get_canvas_view()->get_ui_interface()->error(_("Unable to insert item"));
			group.cancel();
			return Smach::RESULT_ERROR;
		}
	}

	last_stroke=value_node;
	return Smach::RESULT_ACCEPT;
}

Smach::event_result
StateDraw_Context::extend_bline_from_end(ValueNode_BLine::Handle value_node,std::list<synfig::BLinePoint> bline,std::list<synfig::WidthPoint> wplist,bool complete_loop)
{
	// Recreate the bline that is going to be inserted
	// First copy the list of BlinePoints
	std::list<synfig::BLinePoint> inserted_bline(bline.begin(), bline.end());
	// Add at the start, the last BLinePoint of the bline to extend (it is the place where it connects)
	inserted_bline.push_front((*value_node)(get_canvas()->get_time()).get_list().back().get(BLinePoint()));
	// if doing complete loop then add at the end the last BLinePoint of the bline to extend
	// (it is where the loop closes)
	if(complete_loop)
		inserted_bline.push_back((*value_node)(get_canvas()->get_time()).get_list().front().get(BLinePoint()));
	// store the length of the inserted bline and the number of segments
	Real inserted_length(bline_length(ValueBase::List(inserted_bline.begin(), inserted_bline.end()), false, nullptr));
	int inserted_size(inserted_bline.size());
	// Determine if the bline that the layer belongs to is a Advanced Outline
	Layer::Handle layer_parent = value_node->find_first_parent_of_type<Layer>([](const Layer::Handle& layer) -> bool {
		return layer->get_name() == "advanced_outline";
	});
	bool is_advanced_outline(layer_parent);

	// Create the action group
	synfigapp::Action::PassiveGrouper group(get_canvas_interface()->get_instance().get(),_("Extend Spline"));

	if(is_advanced_outline)
	{
		ValueNode_WPList::Handle wplist_value_node(ValueNode_WPList::Handle::cast_dynamic(layer_parent->dynamic_param_list().find("wplist")->second));
		if(wplist_value_node)
		{
			// Calculate the number of blinepoints of the original bline
			int value_node_size((*value_node)(get_canvas()->get_time()).get_list().size());
			// Calculate the length of the original bline
			Real value_node_length(bline_length(ValueBase((*value_node)(get_canvas()->get_time()).get_list()), false, nullptr));
			// Retrieve the homogeneous parameter value form the layer
			bool homogeneous(layer_parent->get_param("homogeneous").get(bool()));
			//
			// Calculate the new boundaries for each width point on the old wplist
			// and modify the boundaries on the old wplist
			//
			std::list<synfig::WidthPoint> old_wplist;
			ValueBase wplist_value_base((*wplist_value_node)(get_canvas()->get_time()));
			const ValueBase::List &wplist_value_base_list = wplist_value_base.get_list();
			for(ValueBase::List::const_iterator i = wplist_value_base_list.begin(); i != wplist_value_base_list.end(); ++i)
				old_wplist.push_back(i->get(synfig::WidthPoint()));
			std::list<synfig::WidthPoint>::iterator witer;
			int i;
			for (i = 0, witer = old_wplist.begin(); witer != old_wplist.end(); ++witer, ++i) {
				synfigapp::Action::Handle action(synfigapp::Action::create("ValueDescSet"));
				assert(action);
				action->set_param("canvas", get_canvas());
				action->set_param("canvas_interface",get_canvas_interface());
				synfigapp::ValueDesc value_desc;
				Real ub_new;
				ValueNode_Composite::Handle composite(ValueNode_Composite::Handle::cast_dynamic(wplist_value_node->get_link(i)));
				if(composite)
				{
					value_desc=synfigapp::ValueDesc(composite,5);
					assert(value_desc.is_valid());
					WidthPoint wpi(*witer);
					Real lb(wpi.get_lower_bound());
					Real ub(wpi.get_upper_bound());
					Real range(ub-lb);
					Real l1(inserted_length);
					Real l2(value_node_length);
					int s1(complete_loop?inserted_size-2:inserted_size-1);
					int s2(value_node_size-1);
					if(homogeneous)
					{
						ub_new=lb+(l1+l2)*range/l2;
					}
					else
					{
						ub_new=lb+(s1+s2)*range/s2;
					}
				}
				else
				{
					group.cancel();
					return Smach::RESULT_ERROR;
				}
				action->set_param("value_desc",value_desc);
				action->set_param("new_value", ValueBase(ub_new));
				if(!get_canvas_interface()->get_instance()->perform_action(action))
				{
					get_canvas_view()->get_ui_interface()->error(_("Unable to set upper boundary for wplist"));
					group.cancel();
					return Smach::RESULT_ERROR;
				}
			}
			//
			// Calculate the new boundaries for each widthpoint of the inserted wplist
			// and insert each one in the wplist form the layer.
			// Don't add the widthpoint with position equal to 1.0
			// to avoid conflicts with the first of the existing wplist.
			// Don't add the widthpoint with position equal to 0.0 if doing
			// complete loops.
			//
			for (witer = wplist.begin(); witer != wplist.end(); ++witer) {
				if(witer->get_position() == 0.0)
					continue;
				if(complete_loop && witer->get_position() == 1.0)
					continue;
				synfigapp::Action::Handle action(synfigapp::Action::create("ValueNodeDynamicListInsert"));
				assert(action);
				synfigapp::ValueDesc value_desc(wplist_value_node,0);
				action->set_param("canvas", get_canvas());
				action->set_param("canvas_interface",get_canvas_interface());
				action->set_param("value_desc", value_desc);
				// Prepare the time to insert
				Real lb(witer->get_lower_bound());
				Real ub(witer->get_upper_bound());
				Real range(ub-lb);
				Real l1(inserted_length);
				Real l2(value_node_length);
				int s1(complete_loop?inserted_size-2:inserted_size-1);
				int s2(value_node_size-1);
				if(homogeneous)
				{
					witer->set_lower_bound(ub-(l1+l2)*range/l1);
				}
				else
				{
					witer->set_lower_bound(ub-(s1+s2)*range/s1);
				}
				if(!action->set_param("item",ValueNode::Handle(ValueNode_Composite::create(*witer))))
					synfig::error("ACTION didn't like \"item\"");
				if(!get_canvas_interface()->get_instance()->perform_action(action))
				{
					get_canvas_view()->get_ui_interface()->error(_("Unable to insert item"));
					group.cancel();
					return Smach::RESULT_ERROR;
				}
			}
		} // endif wplist_value_node exists
	} // endif is advanced outline

	if (complete_loop)
	{
		synfigapp::Action::Handle action(synfigapp::Action::create("ValueNodeDynamicListLoop"));
		assert(action);

		action->set_param("canvas",get_canvas());
		action->set_param("canvas_interface",get_canvas_interface());
		action->set_param("value_node",ValueNode::Handle(value_node));

		if(!get_canvas_interface()->get_instance()->perform_action(action))
		{
			get_canvas_view()->get_ui_interface()->error(_("Unable to set loop for spline"));
			group.cancel();
			return Smach::RESULT_ERROR;
		}
	}

	std::list<synfig::BLinePoint>::iterator iter;
	for(iter=bline.begin();iter!=bline.end();++iter)
	{
		ValueNode_Composite::Handle composite(ValueNode_Composite::create(*iter));

		synfigapp::Action::Handle action(synfigapp::Action::create("ValueNodeDynamicListInsert"));

		assert(action);
		synfigapp::ValueDesc value_desc(value_node,value_node->link_count());

		action->set_param("canvas",get_canvas());
		action->set_param("canvas_interface",get_canvas_interface());
		action->set_param("value_desc",value_desc);
		if(!action->set_param("item",ValueNode::Handle(composite)))
			synfig::error("ACTION didn't like \"item\"");

		if(!get_canvas_interface()->get_instance()->perform_action(action))
		{
			get_canvas_view()->get_ui_interface()->error(_("Unable to insert item"));
			group.cancel();
			//refresh_ducks();
			return Smach::RESULT_ERROR;
		}
	}
	last_stroke=value_node;
	return Smach::RESULT_ACCEPT;
}

void
StateDraw_Context::reverse_bline(std::list<synfig::BLinePoint> &bline)
{
	int i;

	std::list<synfig::BLinePoint>::iterator iter,eiter;
	iter=bline.begin();
	eiter=bline.end();
	--eiter;
	for (i = 0; i < (int)bline.size()/2; ++iter, --eiter, ++i) {
		iter_swap(iter,eiter);
		iter->reverse();
		eiter->reverse();
	}
}

void
StateDraw_Context::reverse_wplist(std::list<synfig::WidthPoint> &wplist)
{
	for (std::list<synfig::WidthPoint>::iterator iter = wplist.begin(); iter != wplist.end(); ++iter)
		iter->reverse();
}

bool StateDraw_Context::link_layer_origin(Layer::Handle& layer, ValueNode::Handle& value_node) const
{
	synfigapp::Action::Handle action(synfigapp::Action::create("LayerParamConnect"));
	assert(action);

	action->set_param("canvas",get_canvas());
	action->set_param("canvas_interface",get_canvas_interface());
	action->set_param("layer",layer);
	if(!action->set_param("param",String("origin")))
		synfig::error("LayerParamConnect didn't like \"param\"");
	if(!action->set_param("value_node",value_node))
		synfig::error("LayerParamConnect didn't like \"value_node\"");

	if(!get_canvas_interface()->get_instance()->perform_action(action))
		return false;
	return true;
}


Smach::event_result
StateDraw_Context::fill_last_stroke_and_unselect_other_layers()
{
	if(!last_stroke)
		return Smach::RESULT_OK;

	synfigapp::Action::PassiveGrouper group(get_canvas_interface()->get_instance().get(),_("Fill Stroke"));

	Layer::Handle layer;

	synfigapp::PushMode push_mode(get_canvas_interface(),synfigapp::MODE_NORMAL);

	Canvas::Handle canvas(get_canvas_view()->get_canvas());
	int depth(0);

	layer=get_canvas_view()->get_selection_manager()->get_selected_layer();
	if(layer)
	{
		depth=layer->get_depth();
		canvas=layer->get_canvas();
	}

	get_canvas_interface()->get_selection_manager()->clear_selected_layers();
	layer=get_canvas_interface()->add_drawn_layer("region", canvas, depth);
	if (!layer) return Smach::RESULT_ERROR;
	layer->set_description(last_stroke_id + _(" Region"));

	// Set blend_method to static (consistent with other Layers)
	ValueBase blend_param_value(get_blend());
	blend_param_value.set_static(true);

	layer->set_param("blend_method",blend_param_value);
	get_canvas_interface()->signal_layer_param_changed()(layer,"blend_method");

	layer->set_param("amount",get_opacity());
	get_canvas_interface()->signal_layer_param_changed()(layer,"amount");

	synfigapp::Action::Handle action(synfigapp::Action::create("LayerParamConnect"));

	assert(action);

	action->set_param("canvas",get_canvas());
	action->set_param("canvas_interface",get_canvas_interface());
	action->set_param("layer",layer);
	if(!action->set_param("param",String("bline")))
		synfig::error("LayerParamConnect didn't like \"param\"");
	if(!action->set_param("value_node",ValueNode::Handle(last_stroke)))
		synfig::error("LayerParamConnect didn't like \"value_node\"");

	if(!get_canvas_interface()->get_instance()->perform_action(action))
	{
		get_canvas_view()->get_ui_interface()->error(_("Unable to create Region layer"));
		group.cancel();
		return Smach::RESULT_OK;
	}

	if (last_value_node_origin)
	{
		bool linked = link_layer_origin(layer, last_value_node_origin);
		if (!linked) {
			group.cancel();
			get_canvas_view()->get_ui_interface()->error(_("Unable to link origin for Region layer"));
			return Smach::RESULT_ERROR;
		}
	}
	get_canvas_view()->get_selection_manager()->set_selected_layer(layer);
	return Smach::RESULT_OK;
}

void
StateDraw_Context::fill_last_stroke()
{
	if(!last_stroke)
		return;

	synfigapp::SelectionManager::LayerList layer_list = get_canvas_view()->get_selection_manager()->get_selected_layers();
	fill_last_stroke_and_unselect_other_layers();
	get_canvas_view()->get_selection_manager()->set_selected_layers(layer_list);
}

void
StateDraw_Context::toggle_layer_creation()
{
  // don't allow none layer creation
  if (get_layer_region_flag() +
     get_layer_outline_flag() +
     get_layer_advanced_outline_flag() +
     get_layer_textured_outline_flag() == 0)
  {
    if(layer_region_flag) set_layer_region_flag(true);
    else if(layer_outline_flag) set_layer_outline_flag(true);
    else if(layer_advanced_outline_flag) set_layer_advanced_outline_flag(true);
    else if(layer_textured_outline_flag) set_layer_textured_outline_flag(true);
  }

	// update layer flags
	layer_region_flag = get_layer_region_flag();
	layer_outline_flag = get_layer_outline_flag();
	layer_advanced_outline_flag = get_layer_advanced_outline_flag();
	layer_textured_outline_flag = get_layer_textured_outline_flag();

	// link origins
	if (get_layer_region_flag() +
		get_layer_outline_flag() +
		get_layer_advanced_outline_flag() +
		get_layer_textured_outline_flag() >= 2)
		{
			link_origins_box.set_sensitive(true);
		}
	else link_origins_box.set_sensitive(false);
}

void
StateDraw_Context::rebuild_pencil_texture_combo()
{
	pencil_texture_combo.remove_all();
	synfigapp::BrushManager& bm = synfigapp::BrushManager::instance();
	std::vector<synfigapp::BrushTipEntry> texs = bm.list_pencil_textures();
	for (size_t i = 0; i < texs.size(); ++i)
		pencil_texture_combo.append(texs[i].id, texs[i].name);
	if (!bm.get_selected_pencil_texture_id().empty())
		pencil_texture_combo.set_active_id(bm.get_selected_pencil_texture_id());
	else if (!texs.empty())
		pencil_texture_combo.set_active(0);
}

void
StateDraw_Context::open_pressure_feel_popover()
{
	delete pressure_popover;
	pressure_popover = new Gtk::Popover(pressure_feel_button);
	pressure_popover->set_border_width(10);

	Gtk::Grid* g = Gtk::manage(new Gtk::Grid());
	g->set_row_spacing(6);
	g->set_column_spacing(8);

	synfigapp::BrushManager& bm = synfigapp::BrushManager::instance();
	synfigapp::PressureCurve& pc = bm.pressure_curve();

	Gtk::Label* title = Gtk::manage(new Gtk::Label(_("Pen Pressure Feel")));
	g->attach(*title, 0, 0, 2, 1);

	Gtk::ComboBoxText* preset_cb = Gtk::manage(new Gtk::ComboBoxText());
	preset_cb->append("0", _("Linear"));
	preset_cb->append("1", _("Soft"));
	preset_cb->append("2", _("Hard"));
	preset_cb->append("3", _("Custom"));
	preset_cb->set_active(static_cast<int>(pc.preset));

	Gtk::SpinButton* cp1y = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(pc.cp1_y, 0.0, 1.0, 0.05, 0.1), 0.05, 2));
	Gtk::SpinButton* cp2y = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(pc.cp2_y, 0.0, 1.0, 0.05, 0.1), 0.05, 2));
	Gtk::SpinButton* min_o = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(pc.min_output, 0.0, 1.0, 0.05, 0.1), 0.05, 2));
	Gtk::SpinButton* max_o = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(pc.max_output, 0.0, 1.0, 0.05, 0.1), 0.05, 2));

	preset_cb->signal_changed().connect([preset_cb, cp1y, cp2y]() {
		int idx = std::max(0, preset_cb->get_active_row_number());
		synfigapp::BrushManager& m = synfigapp::BrushManager::instance();
		if (idx < 3) {
			m.pressure_curve().apply_preset(static_cast<synfigapp::PressureCurvePreset>(idx));
			cp1y->set_value(m.pressure_curve().cp1_y);
			cp2y->set_value(m.pressure_curve().cp2_y);
		} else {
			m.pressure_curve().preset = synfigapp::PRESSURE_CURVE_CUSTOM;
		}
		m.save_to_settings();
	});
	auto update_curve = [cp1y, cp2y, min_o, max_o]() {
		synfigapp::BrushManager& m = synfigapp::BrushManager::instance();
		m.pressure_curve().cp1_y = cp1y->get_value();
		m.pressure_curve().cp2_y = cp2y->get_value();
		m.pressure_curve().min_output = min_o->get_value();
		m.pressure_curve().max_output = max_o->get_value();
		m.save_to_settings();
	};
	cp1y->signal_value_changed().connect(update_curve);
	cp2y->signal_value_changed().connect(update_curve);
	min_o->signal_value_changed().connect(update_curve);
	max_o->signal_value_changed().connect(update_curve);

	g->attach(*Gtk::manage(new Gtk::Label(_("Curve Preset:"))), 0, 1, 1, 1);
	g->attach(*preset_cb, 1, 1, 1, 1);
	g->attach(*Gtk::manage(new Gtk::Label(_("Low Pressure Boost:"))), 0, 2, 1, 1);
	g->attach(*cp1y, 1, 2, 1, 1);
	g->attach(*Gtk::manage(new Gtk::Label(_("High Pressure Boost:"))), 0, 3, 1, 1);
	g->attach(*cp2y, 1, 3, 1, 1);
	g->attach(*Gtk::manage(new Gtk::Label(_("Min Output:"))), 0, 4, 1, 1);
	g->attach(*min_o, 1, 4, 1, 1);
	g->attach(*Gtk::manage(new Gtk::Label(_("Max Output:"))), 0, 5, 1, 1);
	g->attach(*max_o, 1, 5, 1, 1);

	pressure_popover->add(*g);
	pressure_popover->show_all();
	pressure_popover->popup();
}

void
StateDraw_Context::open_brush_properties_popover()
{
	delete props_popover;
	props_popover = new Gtk::Popover(brush_props_button);
	props_popover->set_border_width(10);

	Gtk::ScrolledWindow* sc = Gtk::manage(new Gtk::ScrolledWindow());
	sc->set_policy(Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
	sc->set_size_request(330, 380);

	Gtk::Grid* g = Gtk::manage(new Gtk::Grid());
	g->set_row_spacing(5);
	g->set_column_spacing(8);

	synfigapp::BrushManager& bm = synfigapp::BrushManager::instance();
	synfigapp::BrushPreset p = bm.get_active_preset(synfigapp::PRESET_PENCIL);

	int r = 0;
	g->attach(*Gtk::manage(new Gtk::Label(_("Brush & Pencil Properties"))), 0, r++, 2, 1);

	Gtk::SpinButton* round_sp = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(p.roundness, 0.05, 1.0, 0.05, 0.1), 0.05, 2));
	Gtk::SpinButton* angle_sp = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(p.angle_deg, -180.0, 180.0, 5.0, 15.0), 1.0, 1));
	Gtk::ComboBoxText* angfn_cb = Gtk::manage(new Gtk::ComboBoxText());
	angfn_cb->append("0", _("Constant"));
	angfn_cb->append("1", _("Heading"));
	angfn_cb->append("2", _("Azimuth"));
	angfn_cb->append("3", _("Twist"));
	angfn_cb->set_active(p.angle_function);

	Gtk::SpinButton* tilt_sp = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(p.pen_tilt_sensitivity, 0.0, 1.0, 0.05, 0.1), 0.05, 2));
	Gtk::SpinButton* hard_sp = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(p.hardness, 0.05, 1.0, 0.05, 0.1), 0.05, 2));
	Gtk::SpinButton* space_sp = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(p.spacing, 0.04, 2.0, 0.02, 0.1), 0.02, 2));
	Gtk::SpinButton* flow_sp = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(p.flow, 0.01, 1.0, 0.05, 0.1), 0.05, 2));
	Gtk::SpinButton* min_op_sp = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(p.min_opacity, 0.0, 1.0, 0.05, 0.1), 0.05, 2));
	Gtk::SpinButton* max_op_sp = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(p.max_opacity, 0.0, 1.0, 0.05, 0.1), 0.05, 2));
	Gtk::CheckButton* opa_press_cb = Gtk::manage(new Gtk::CheckButton(_("Opacity by Pressure")));
	opa_press_cb->set_active(p.opacity_by_pressure);
	Gtk::CheckButton* aa_cb = Gtk::manage(new Gtk::CheckButton(_("Antialiasing")));
	aa_cb->set_active(p.antialiasing);

	Gtk::SpinButton* sz_jit_sp = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(p.size_jitter, 0.0, 0.8, 0.05, 0.1), 0.05, 2));
	Gtk::SpinButton* ang_jit_sp = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(p.angle_jitter_deg, 0.0, 180.0, 5.0, 15.0), 1.0, 1));
	Gtk::SpinButton* sp_jit_sp = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(p.spacing_jitter, 0.0, 0.9, 0.05, 0.1), 0.05, 2));
	Gtk::SpinButton* cnt_sp = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(p.count_per_stamp, 1.0, 8.0, 1.0, 1.0), 1.0, 0));

	Gtk::CheckButton* dual_cb = Gtk::manage(new Gtk::CheckButton(_("Dual Tip")));
	dual_cb->set_active(p.dual_tip_enabled);

	Gtk::ComboBoxText* paper_cb = Gtk::manage(new Gtk::ComboBoxText());
	paper_cb->append("", _("None"));
	paper_cb->append("paper:rough", _("Rough Paper"));
	paper_cb->append("paper:canvas", _("Canvas Weave"));
	paper_cb->append("paper:watercolor", _("Watercolor Paper"));
	paper_cb->set_active_id(p.paper_texture_filename);

	Gtk::SpinButton* paper_sc_sp = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(p.paper_scale, 0.1, 10.0, 0.25, 1.0), 0.25, 2));
	Gtk::CheckButton* paper_add_cb = Gtk::manage(new Gtk::CheckButton(_("Paper Additive")));
	paper_add_cb->set_active(p.paper_additive);
	Gtk::CheckButton* paper_aln_cb = Gtk::manage(new Gtk::CheckButton(_("Paper Aligned")));
	paper_aln_cb->set_active(p.paper_aligned);

	Gtk::CheckButton* anim_tex_cb = Gtk::manage(new Gtk::CheckButton(_("Animate Pencil Line Texture")));
	anim_tex_cb->set_active(p.animate_texture);
	Gtk::ComboBoxText* off_type_cb = Gtk::manage(new Gtk::ComboBoxText());
	off_type_cb->append("0", _("Fixed"));
	off_type_cb->append("1", _("Per Drawing"));
	off_type_cb->append("2", _("Random Seed"));
	off_type_cb->append("3", _("Scroll Along Curve"));
	off_type_cb->set_active(p.texture_offset_type);

	Gtk::SpinButton* density_sp = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(bm.get_default_texture_pixel_density(), 0.25, 8.0, 0.25, 1.0), 0.25, 2));
	Gtk::CheckButton* autosave_cb = Gtk::manage(new Gtk::CheckButton(_("Auto Save Pencil Styles")));
	autosave_cb->set_active(bm.get_auto_save_pencil_styles());
	Gtk::SpinButton* def_opa_sp = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(bm.get_default_pencil_opacity(), 0.0, 1.0, 0.05, 0.1), 0.05, 2));

	Gtk::Entry* tip_path_entry = Gtk::manage(new Gtk::Entry());
	tip_path_entry->set_placeholder_text(_("Texture path (PNG, TGA, TIF, PSD, SGI)"));
	Gtk::Button* add_tip_btn = Gtk::manage(new Gtk::Button(_("Add Pencil Line Texture")));

	Gtk::Entry* preset_name_entry = Gtk::manage(new Gtk::Entry());
	preset_name_entry->set_text(p.name);
	Gtk::Button* save_preset_btn = Gtk::manage(new Gtk::Button(_("Save New Preset")));
	Gtk::Button* apply_btn = Gtk::manage(new Gtk::Button(_("Apply")));

	auto add_row = [&](const Glib::ustring& lbl, Gtk::Widget& w) {
		Gtk::Label* l = Gtk::manage(new Gtk::Label(lbl));
		l->set_halign(Gtk::ALIGN_START);
		g->attach(*l, 0, r, 1, 1);
		g->attach(w, 1, r, 1, 1);
		++r;
	};

	add_row(_("Roundness:"), *round_sp);
	add_row(_("Angle:"), *angle_sp);
	add_row(_("Angle Function:"), *angfn_cb);
	add_row(_("Pen Tilt Sensitivity:"), *tilt_sp);
	add_row(_("Hardness:"), *hard_sp);
	add_row(_("Spacing:"), *space_sp);
	add_row(_("Flow:"), *flow_sp);
	add_row(_("Min Opacity:"), *min_op_sp);
	add_row(_("Max Opacity:"), *max_op_sp);
	g->attach(*opa_press_cb, 0, r++, 2, 1);
	g->attach(*aa_cb, 0, r++, 2, 1);
	add_row(_("Size Jitter:"), *sz_jit_sp);
	add_row(_("Angle Jitter:"), *ang_jit_sp);
	add_row(_("Spacing Jitter:"), *sp_jit_sp);
	add_row(_("Stamp Count:"), *cnt_sp);
	g->attach(*dual_cb, 0, r++, 2, 1);
	add_row(_("Paper Texture:"), *paper_cb);
	add_row(_("Paper Scale:"), *paper_sc_sp);
	g->attach(*paper_add_cb, 0, r++, 2, 1);
	g->attach(*paper_aln_cb, 0, r++, 2, 1);
	g->attach(*anim_tex_cb, 0, r++, 2, 1);
	add_row(_("Texture Offset Type:"), *off_type_cb);
	add_row(_("Default Texture Pixel Density:"), *density_sp);
	g->attach(*autosave_cb, 0, r++, 2, 1);
	add_row(_("Default Pencil Opacity:"), *def_opa_sp);
	g->attach(*tip_path_entry, 0, r, 1, 1);
	g->attach(*add_tip_btn, 1, r++, 1, 1);
	g->attach(*preset_name_entry, 0, r, 1, 1);
	g->attach(*save_preset_btn, 1, r++, 1, 1);
	g->attach(*apply_btn, 0, r++, 2, 1);

	auto collect_preset = [=]() -> synfigapp::BrushPreset {
		synfigapp::BrushPreset out = synfigapp::BrushManager::instance().get_active_preset(synfigapp::PRESET_PENCIL);
		out.name = preset_name_entry->get_text();
		out.roundness = round_sp->get_value();
		out.angle_deg = angle_sp->get_value();
		out.angle_function = std::max(0, angfn_cb->get_active_row_number());
		out.pen_tilt_sensitivity = tilt_sp->get_value();
		out.hardness = hard_sp->get_value();
		out.spacing = space_sp->get_value();
		out.flow = flow_sp->get_value();
		out.min_opacity = min_op_sp->get_value();
		out.max_opacity = max_op_sp->get_value();
		out.opacity_by_pressure = opa_press_cb->get_active();
		out.antialiasing = aa_cb->get_active();
		out.size_jitter = sz_jit_sp->get_value();
		out.angle_jitter_deg = ang_jit_sp->get_value();
		out.spacing_jitter = sp_jit_sp->get_value();
		out.count_per_stamp = cnt_sp->get_value_as_int();
		out.dual_tip_enabled = dual_cb->get_active();
		out.paper_texture_filename = paper_cb->get_active_id();
		out.paper_scale = paper_sc_sp->get_value();
		out.paper_additive = paper_add_cb->get_active();
		out.paper_aligned = paper_aln_cb->get_active();
		out.animate_texture = anim_tex_cb->get_active();
		out.texture_offset_type = std::max(0, off_type_cb->get_active_row_number());
		return out;
	};

	add_tip_btn->signal_clicked().connect([this, tip_path_entry]() {
		synfig::String path = tip_path_entry->get_text();
		if (synfigapp::BrushManager::is_supported_texture_extension(path)) {
			synfig::String tid = synfigapp::BrushManager::instance().add_tip("", path, true);
			synfigapp::BrushManager::instance().set_selected_pencil_texture_id(tid);
			rebuild_pencil_texture_combo();
			tip_path_entry->set_text("");
		}
	});

	save_preset_btn->signal_clicked().connect([collect_preset]() {
		synfigapp::BrushPreset np = collect_preset();
		np.id.clear();
		synfigapp::BrushManager::instance().create_preset(np);
	});

	apply_btn->signal_clicked().connect([this, collect_preset, density_sp, autosave_cb, def_opa_sp]() {
		synfigapp::BrushManager& m = synfigapp::BrushManager::instance();
		synfigapp::BrushPreset np = collect_preset();
		m.update_preset(np.id, np);
		m.set_default_texture_pixel_density(density_sp->get_value());
		m.set_auto_save_pencil_styles(autosave_cb->get_active());
		m.set_default_pencil_opacity(def_opa_sp->get_value());
		m.save_to_settings();
		if (props_popover)
			props_popover->popdown();
	});

	sc->add(*g);
	props_popover->add(*sc);
	props_popover->show_all();
	props_popover->popup();
}

void
StateDraw_Context::open_edit_pencil_lines_popover()
{
	delete edit_lines_popover;
	edit_lines_popover = new Gtk::Popover(edit_pencil_lines_button);
	edit_lines_popover->set_border_width(10);

	Gtk::Grid* g = Gtk::manage(new Gtk::Grid());
	g->set_row_spacing(6);
	g->set_column_spacing(8);

	g->attach(*Gtk::manage(new Gtk::Label(_("Edit Selected Pencil Lines"))), 0, 0, 2, 1);

	Gtk::SpinButton* w_sp = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(get_bline_width(), 0.01, 50.0, 0.02, 0.1), 0.02, 3));
	Gtk::SpinButton* op_sp = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(get_opacity(), 0.0, 1.0, 0.05, 0.1), 0.05, 2));
	Gtk::CheckButton* apply_w = Gtk::manage(new Gtk::CheckButton(_("Set Width:")));
	apply_w->set_active(true);
	Gtk::CheckButton* apply_op = Gtk::manage(new Gtk::CheckButton(_("Set Opacity:")));
	Gtk::CheckButton* apply_tex = Gtk::manage(new Gtk::CheckButton(_("Apply Active Pencil Texture")));
	Gtk::CheckButton* apply_st = Gtk::manage(new Gtk::CheckButton(_("Apply Active Pencil Stencil")));

	Gtk::Button* batch_btn = Gtk::manage(new Gtk::Button(_("Apply to Selected Lines")));
	Gtk::Button* pump_btn = Gtk::manage(new Gtk::Button(_("Pump Pencil Pressure (+20%)")));
	Gtk::Button* deflate_btn = Gtk::manage(new Gtk::Button(_("Deflate Pencil Pressure (-20%)")));

	g->attach(*apply_w, 0, 1, 1, 1);
	g->attach(*w_sp, 1, 1, 1, 1);
	g->attach(*apply_op, 0, 2, 1, 1);
	g->attach(*op_sp, 1, 2, 1, 1);
	g->attach(*apply_tex, 0, 3, 2, 1);
	g->attach(*apply_st, 0, 4, 2, 1);
	g->attach(*batch_btn, 0, 5, 2, 1);
	g->attach(*pump_btn, 0, 6, 2, 1);
	g->attach(*deflate_btn, 0, 7, 2, 1);

	batch_btn->signal_clicked().connect([this, apply_w, w_sp, apply_op, op_sp, apply_tex, apply_st]() {
		synfigapp::SelectionManager::LayerList sel = get_canvas_view()->get_selection_manager()->get_selected_layers();
		std::vector<synfig::Layer::Handle> layers(sel.begin(), sel.end());
		synfigapp::EditPencilLinesParams ep;
		ep.set_width = apply_w->get_active();
		ep.width = w_sp->get_value();
		ep.set_opacity = apply_op->get_active();
		ep.opacity = op_sp->get_value();
		if (apply_tex->get_active()) {
			ep.set_tip = true;
			ep.tip_id = synfigapp::BrushManager::instance().get_selected_pencil_texture_id();
		}
		if (apply_st->get_active()) {
			ep.set_stencil = true;
			ep.stencil = synfigapp::BrushManager::instance().get_active_preset(synfigapp::PRESET_PENCIL).stencil;
		}
		synfigapp::PencilEditEngine::batch_edit_pencil_lines(get_canvas_interface(), layers, ep);
		if (edit_lines_popover)
			edit_lines_popover->popdown();
	});

	pump_btn->signal_clicked().connect([this]() {
		synfigapp::SelectionManager::LayerList sel = get_canvas_view()->get_selection_manager()->get_selected_layers();
		for (synfigapp::SelectionManager::LayerList::const_iterator it = sel.begin(); it != sel.end(); ++it)
			synfigapp::PencilEditEngine::pump_deflate_pencil_pressure(get_canvas_interface(), *it, 1.20);
	});

	deflate_btn->signal_clicked().connect([this]() {
		synfigapp::SelectionManager::LayerList sel = get_canvas_view()->get_selection_manager()->get_selected_layers();
		for (synfigapp::SelectionManager::LayerList::const_iterator it = sel.begin(); it != sel.end(); ++it)
			synfigapp::PencilEditEngine::pump_deflate_pencil_pressure(get_canvas_interface(), *it, 0.80);
	});

	edit_lines_popover->add(*g);
	edit_lines_popover->show_all();
	edit_lines_popover->popup();
}
