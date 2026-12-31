/* === S Y N F I G ========================================================= */
/*!	\file state_fill.cpp
**	\brief Template File
**
**	\legal
**	Copyright (c) 2002-2005 Robert B. Quattlebaum Jr., Adrian Bentley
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

#include <gui/states/state_fill.h>

#include <cmath>
#include <vector>

#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/colorbutton.h>
#include <gtkmm/comboboxtext.h>
#include <gtkmm/menubutton.h>
#include <gtkmm/popover.h>
#include <gtkmm/separator.h>

#include <gui/app.h>
#include <gui/canvasview.h>
#include <gui/docks/dialog_tooloptions.h>
#include <gui/docks/dock_toolbox.h>
#include <gui/event_layerclick.h>
#include <gui/localization.h>
#include <gui/states/state_normal.h>
#include <gui/workarea.h>

#include <synfig/general.h>
#include <synfig/layers/layer_bitmap.h>
#include <synfig/layers/layer_switch.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/software/surfacesw.h>
#include <synfig/rendering/surface.h>
#include <synfig/rendering/task.h>
#include <synfig/surface.h>
#include <synfigapp/main.h>
#include <synfigapp/nodeviewmodel.h>
#include <synfigapp/paintbucket.h>

#endif

/* === U S I N G =========================================================== */

using namespace studio;

/* === M A C R O S ========================================================= */

namespace {

synfig::Color
gdk_rgba_to_synfig(const Gdk::RGBA& rgba)
{
	return synfig::Color(rgba.get_red(), rgba.get_green(), rgba.get_blue(), rgba.get_alpha());
}

Gdk::RGBA
synfig_to_gdk_rgba(const synfig::Color& c)
{
	Gdk::RGBA rgba;
	rgba.set_rgba(
		std::max(0.0, std::min(1.0, double(c.get_r()))),
		std::max(0.0, std::min(1.0, double(c.get_g()))),
		std::max(0.0, std::min(1.0, double(c.get_b()))),
		std::max(0.0, std::min(1.0, double(c.get_a()))));
	return rgba;
}

bool
render_canvas_reference(
	const synfig::Canvas::Handle& canvas,
	const synfig::Point& tl,
	const synfig::Point& br,
	int w,
	int h,
	synfig::Surface& out_surface)
{
	if (!canvas || w <= 0 || h <= 0)
		return false;
	synfig::rendering::Renderer::Handle renderer = synfig::rendering::Renderer::get_renderer("software");
	if (!renderer)
		renderer = synfig::rendering::Renderer::get_renderer("");
	if (!renderer)
		return false;
	synfig::ContextParams ctx_params;
	synfig::rendering::Task::Handle task = canvas->get_context(ctx_params).build_rendering_task();
	if (!task)
		return false;
	synfig::rendering::SurfaceResource::Handle sr = new synfig::rendering::SurfaceResource();
	sr->create(w, h);
	task->target_surface = sr;
	task->target_rect = synfig::RectInt(0, 0, w, h);
	task->source_rect = synfig::Rect(tl, br);
	synfig::rendering::Task::List list;
	list.push_back(task);
	renderer->run(list);
	synfig::rendering::SurfaceResource::LockRead<synfig::rendering::SurfaceSW> lock(sr);
	if (!lock)
		return false;
	out_surface = lock->get_surface();
	return out_surface.get_w() == w && out_surface.get_h() == h;
}

} // anonymous namespace

/* === C L A S S E S & S T R U C T S ======================================= */

class studio::StateFill_Context
{
	CanvasView *canvas_view;
	CanvasView::IsWorking is_working;

	WorkArea::PushState push_state;

	synfigapp::Settings& settings;
	Gtk::Grid options_grid;
	Gtk::Label title_label;
	Gtk::Label mode_label;
	Gtk::ComboBoxText mode_combo;
	Gtk::Label gap_label;
	Gtk::SpinButton gap_spin;
	Gtk::CheckButton paint_lines_check;
	Gtk::CheckButton keep_zone_check;

	// Action buttons & GTK 4-safe popovers
	Gtk::Button create_color_art_button;
	Gtk::MenuButton close_gaps_menu_button;
	Gtk::Popover close_gaps_popover;
	Gtk::Grid close_gaps_grid;
	Gtk::Label auto_gap_label;
	Gtk::SpinButton auto_gap_spin;
	Gtk::Button auto_close_gaps_button;

	Gtk::MenuButton recolour_menu_button;
	Gtk::Popover recolour_popover;
	Gtk::Grid recolour_grid;
	Gtk::Label recolour_from_label;
	Gtk::ColorButton recolour_from_btn;
	Gtk::Label recolour_to_label;
	Gtk::ColorButton recolour_to_btn;
	Gtk::Label recolour_tol_label;
	Gtk::SpinButton recolour_tol_spin;
	Gtk::CheckButton recolour_lines_check;
	Gtk::Button recolour_selected_button;
	Gtk::Button recolour_all_button;

	Gtk::MenuButton bitmap_opts_menu_button;
	Gtk::Popover bitmap_opts_popover;
	Gtk::Grid bitmap_opts_grid;
	Gtk::Label bitmap_src_label;
	Gtk::ComboBoxText bitmap_src_combo;
	Gtk::Label bitmap_alpha_label;
	Gtk::SpinButton bitmap_alpha_spin;
	Gtk::Label bitmap_tol_label;
	Gtk::SpinButton bitmap_tol_spin;
	Gtk::Label bitmap_overlap_label;
	Gtk::SpinButton bitmap_overlap_spin;
	Gtk::CheckButton bitmap_smooth_check;

	bool has_gap_start;
	synfig::Point gap_start_point;

	void refresh_tool_options();
	synfigapp::PaintBucket::PaintMode get_paint_mode() const;
	synfigapp::PaintBucket::BitmapFillOptions get_bitmap_options() const;
	synfig::Layer::Handle resolve_active_drawing() const;
	void on_auto_close_gaps_clicked();
	void on_create_color_art_clicked();
	void on_recolour_clicked(bool all_drawings);

public:
	StateFill_Context(CanvasView *canvas_view);
	~StateFill_Context();

	Smach::event_result event_stop_handler(const Smach::event& x);

	Smach::event_result event_refresh_handler(const Smach::event& x);

	Smach::event_result event_workarea_layer_clicked_handler(const Smach::event& x);

	Smach::event_result event_refresh_tool_options(const Smach::event& x);

	CanvasView::Handle get_canvas_view()const{return canvas_view;}
	etl::handle<synfigapp::CanvasInterface> get_canvas_interface()const{return canvas_view->canvas_interface();}
	synfig::Canvas::Handle get_canvas()const{return canvas_view->get_canvas();}
	WorkArea * get_work_area()const{return canvas_view->get_work_area();}


}; // END of class StateFill_Context

/* === G L O B A L S ======================================================= */

StateFill studio::state_fill;

/* === P R O C E D U R E S ================================================= */

/* === M E T H O D S ======================================================= */

StateFill::StateFill():
	Smach::state<StateFill_Context>("fill", N_("Fill Tool"))
{
	insert(event_def(EVENT_LAYER_SELECTION_CHANGED,&StateFill_Context::event_stop_handler));
	insert(event_def(EVENT_STOP,&StateFill_Context::event_stop_handler));
	insert(event_def(EVENT_REFRESH,&StateFill_Context::event_refresh_handler));
	insert(event_def(EVENT_WORKAREA_LAYER_CLICKED,&StateFill_Context::event_workarea_layer_clicked_handler));
	insert(event_def(EVENT_REFRESH_TOOL_OPTIONS,&StateFill_Context::event_refresh_tool_options));
}

StateFill::~StateFill()
{
}

void* StateFill::enter_state(studio::CanvasView* machine_context) const
{
	return new StateFill_Context(machine_context);
}

StateFill_Context::StateFill_Context(CanvasView *canvasView):
	canvas_view(canvasView),
	is_working(*canvasView),
	push_state(*get_work_area()),
	settings(synfigapp::Main::get_selected_input_device()->settings()),
	gap_spin(Gtk::Adjustment::create(8.0, 0.0, 200.0, 1.0, 10.0)),
	paint_lines_check(_("Paint Pencil Lines")),
	keep_zone_check(_("Keep Unpainted Zone")),
	create_color_art_button(_("Create Colour Art from Line Art")),
	auto_gap_spin(Gtk::Adjustment::create(12.0, 1.0, 200.0, 1.0, 10.0)),
	auto_close_gaps_button(_("Close Gaps Now")),
	recolour_tol_spin(Gtk::Adjustment::create(0.05, 0.0, 1.0, 0.01, 0.05), 0.01, 2),
	recolour_lines_check(_("Include Pencil Lines")),
	recolour_selected_button(_("Selected Drawing")),
	recolour_all_button(_("All Drawings")),
	bitmap_alpha_spin(Gtk::Adjustment::create(0.30, 0.01, 1.0, 0.05, 0.10), 0.05, 2),
	bitmap_tol_spin(Gtk::Adjustment::create(0.15, 0.0, 1.0, 0.02, 0.10), 0.02, 2),
	bitmap_overlap_spin(Gtk::Adjustment::create(1.0, 0.0, 16.0, 1.0, 2.0)),
	bitmap_smooth_check(_("Smooth Edges")),
	has_gap_start(false),
	gap_start_point(0, 0)
{
	synfig::info("Entered Fill State");

	// Disable duck and bezier clicking
	get_work_area()->set_allow_duck_clicks(false);
	get_work_area()->set_allow_bezier_clicks(false);

	// Hide all ducks
	get_work_area()->set_type_mask(Duck::TYPE_NONE);
	get_canvas_view()->toggle_duck_mask(Duck::TYPE_NONE);

	canvas_view->get_work_area()->set_cursor(Gdk::CROSSHAIR);

	title_label.set_label(_("Paint / Fill Tool"));
	Pango::AttrList list;
	Pango::AttrInt attr = Pango::Attribute::create_attr_weight(Pango::WEIGHT_BOLD);
	list.insert(attr);
	title_label.set_attributes(list);
	title_label.set_halign(Gtk::ALIGN_START);

	mode_label.set_label(_("Paint Mode:"));
	mode_label.set_halign(Gtk::ALIGN_START);
	mode_combo.append("0", _("Paint"));
	mode_combo.append("1", _("Paint Unpainted"));
	mode_combo.append("2", _("Repaint"));
	mode_combo.append("3", _("Unpaint"));
	mode_combo.append("4", _("Close Gap"));
	mode_combo.set_active(0);
	mode_combo.set_hexpand();
	mode_combo.signal_changed().connect([this]() { has_gap_start = false; });

	gap_label.set_label(_("Close Gaps (px):"));
	gap_label.set_halign(Gtk::ALIGN_START);
	gap_spin.set_tooltip_text(_("Widest opening between lines that still counts as closed, in Node View drawings"));
	gap_spin.set_hexpand();

	paint_lines_check.set_active(true);
	paint_lines_check.set_tooltip_text(_("Allow Paint and Repaint modes to recolour pencil / outline strokes on click"));
	keep_zone_check.set_active(true);
	keep_zone_check.set_tooltip_text(_("In Unpaint mode, clear fill transparency while preserving the zone boundary"));

	// Close Gaps popover (GTK 4-safe)
	close_gaps_menu_button.set_label(_("Close Gaps..."));
	close_gaps_popover.set_relative_to(close_gaps_menu_button);
	auto_gap_label.set_label(_("Max Gap (px):"));
	auto_gap_label.set_halign(Gtk::ALIGN_START);
	auto_close_gaps_button.signal_clicked().connect(sigc::mem_fun(*this, &StateFill_Context::on_auto_close_gaps_clicked));
	close_gaps_grid.set_border_width(8);
	close_gaps_grid.set_row_spacing(6);
	close_gaps_grid.set_column_spacing(6);
	close_gaps_grid.attach(auto_gap_label, 0, 0, 1, 1);
	close_gaps_grid.attach(auto_gap_spin, 1, 0, 1, 1);
	close_gaps_grid.attach(auto_close_gaps_button, 0, 1, 2, 1);
	close_gaps_grid.show_all();
	close_gaps_popover.add(close_gaps_grid);
	close_gaps_menu_button.set_popover(close_gaps_popover);

	// Create Colour Art from Line Art button
	create_color_art_button.set_tooltip_text(_("Generate invisible boundary strokes in Color Art from Line Art strokes"));
	create_color_art_button.signal_clicked().connect(sigc::mem_fun(*this, &StateFill_Context::on_create_color_art_clicked));

	// Recolour Drawings popover (GTK 4-safe)
	recolour_menu_button.set_label(_("Recolour Drawings..."));
	recolour_popover.set_relative_to(recolour_menu_button);
	recolour_from_label.set_label(_("From Colour:"));
	recolour_from_label.set_halign(Gtk::ALIGN_START);
	recolour_from_btn.set_use_alpha(true);
	recolour_from_btn.set_rgba(synfig_to_gdk_rgba(synfigapp::Main::get_outline_color()));
	recolour_to_label.set_label(_("To Colour:"));
	recolour_to_label.set_halign(Gtk::ALIGN_START);
	recolour_to_btn.set_use_alpha(true);
	recolour_to_btn.set_rgba(synfig_to_gdk_rgba(synfigapp::Main::get_fill_color()));
	recolour_tol_label.set_label(_("Tolerance:"));
	recolour_tol_label.set_halign(Gtk::ALIGN_START);
	recolour_lines_check.set_active(true);
	recolour_selected_button.signal_clicked().connect(sigc::bind(sigc::mem_fun(*this, &StateFill_Context::on_recolour_clicked), false));
	recolour_all_button.signal_clicked().connect(sigc::bind(sigc::mem_fun(*this, &StateFill_Context::on_recolour_clicked), true));
	recolour_grid.set_border_width(8);
	recolour_grid.set_row_spacing(6);
	recolour_grid.set_column_spacing(6);
	recolour_grid.attach(recolour_from_label, 0, 0, 1, 1);
	recolour_grid.attach(recolour_from_btn, 1, 0, 1, 1);
	recolour_grid.attach(recolour_to_label, 0, 1, 1, 1);
	recolour_grid.attach(recolour_to_btn, 1, 1, 1, 1);
	recolour_grid.attach(recolour_tol_label, 0, 2, 1, 1);
	recolour_grid.attach(recolour_tol_spin, 1, 2, 1, 1);
	recolour_grid.attach(recolour_lines_check, 0, 3, 2, 1);
	recolour_grid.attach(recolour_selected_button, 0, 4, 1, 1);
	recolour_grid.attach(recolour_all_button, 1, 4, 1, 1);
	recolour_grid.show_all();
	recolour_popover.add(recolour_grid);
	recolour_menu_button.set_popover(recolour_popover);

	// Bitmap Options popover (GTK 4-safe)
	bitmap_opts_menu_button.set_label(_("Bitmap Options..."));
	bitmap_opts_popover.set_relative_to(bitmap_opts_menu_button);
	bitmap_src_label.set_label(_("Source:"));
	bitmap_src_label.set_halign(Gtk::ALIGN_START);
	bitmap_src_combo.append("0", _("Current Layer"));
	bitmap_src_combo.append("1", _("All Visible"));
	bitmap_src_combo.set_active(0);
	bitmap_alpha_label.set_label(_("Alpha Threshold:"));
	bitmap_alpha_label.set_halign(Gtk::ALIGN_START);
	bitmap_tol_label.set_label(_("Colour Tolerance:"));
	bitmap_tol_label.set_halign(Gtk::ALIGN_START);
	bitmap_overlap_label.set_label(_("Maximum Overlap (px):"));
	bitmap_overlap_label.set_halign(Gtk::ALIGN_START);
	bitmap_smooth_check.set_active(true);
	bitmap_opts_grid.set_border_width(8);
	bitmap_opts_grid.set_row_spacing(6);
	bitmap_opts_grid.set_column_spacing(6);
	bitmap_opts_grid.attach(bitmap_src_label, 0, 0, 1, 1);
	bitmap_opts_grid.attach(bitmap_src_combo, 1, 0, 1, 1);
	bitmap_opts_grid.attach(bitmap_alpha_label, 0, 1, 1, 1);
	bitmap_opts_grid.attach(bitmap_alpha_spin, 1, 1, 1, 1);
	bitmap_opts_grid.attach(bitmap_tol_label, 0, 2, 1, 1);
	bitmap_opts_grid.attach(bitmap_tol_spin, 1, 2, 1, 1);
	bitmap_opts_grid.attach(bitmap_overlap_label, 0, 3, 1, 1);
	bitmap_opts_grid.attach(bitmap_overlap_spin, 1, 3, 1, 1);
	bitmap_opts_grid.attach(bitmap_smooth_check, 0, 4, 2, 1);
	bitmap_opts_grid.show_all();
	bitmap_opts_popover.add(bitmap_opts_grid);
	bitmap_opts_menu_button.set_popover(bitmap_opts_popover);

	try {
		gap_spin.set_value(settings.get_value("fill.close_gaps", 8.0));
		mode_combo.set_active(settings.get_value("fill.paint_mode", 0));
		paint_lines_check.set_active(settings.get_value("fill.paint_pencil_lines", true));
		keep_zone_check.set_active(settings.get_value("fill.keep_unpainted_zone", true));
		bitmap_src_combo.set_active(settings.get_value("fill.bitmap_source", 0));
		bitmap_alpha_spin.set_value(settings.get_value("fill.bitmap_alpha_threshold", 0.30));
		bitmap_tol_spin.set_value(settings.get_value("fill.bitmap_colour_tolerance", 0.15));
		bitmap_overlap_spin.set_value(settings.get_value("fill.bitmap_max_overlap", 1.0));
		bitmap_smooth_check.set_active(settings.get_value("fill.bitmap_smooth", true));
	} catch (...) {
		synfig::warning("State Fill: Caught exception when attempting to load settings.");
	}

	int row = 0;
	options_grid.attach(title_label, 0, row++, 2, 1);
	options_grid.attach(mode_label, 0, row, 1, 1);
	options_grid.attach(mode_combo, 1, row++, 1, 1);
	options_grid.attach(gap_label, 0, row, 1, 1);
	options_grid.attach(gap_spin, 1, row++, 1, 1);
	options_grid.attach(paint_lines_check, 0, row++, 2, 1);
	options_grid.attach(keep_zone_check, 0, row++, 2, 1);
	options_grid.attach(create_color_art_button, 0, row++, 2, 1);
	options_grid.attach(close_gaps_menu_button, 0, row++, 2, 1);
	options_grid.attach(recolour_menu_button, 0, row++, 2, 1);
	options_grid.attach(bitmap_opts_menu_button, 0, row++, 2, 1);
	options_grid.set_vexpand(false);
	options_grid.set_border_width(6);
	options_grid.set_row_spacing(6);
	options_grid.set_column_spacing(6);
	options_grid.show_all();
	refresh_tool_options();
	App::dialog_tool_options->present();

	App::dock_toolbox->refresh();
}

StateFill_Context::~StateFill_Context()
{
	close_gaps_menu_button.unset_popover();
	recolour_menu_button.unset_popover();
	bitmap_opts_menu_button.unset_popover();

	synfig::info("Left Fill State");
	settings.set_value("fill.close_gaps", double(gap_spin.get_value()));
	settings.set_value("fill.paint_mode", int(mode_combo.get_active_row_number()));
	settings.set_value("fill.paint_pencil_lines", bool(paint_lines_check.get_active()));
	settings.set_value("fill.keep_unpainted_zone", bool(keep_zone_check.get_active()));
	settings.set_value("fill.bitmap_source", int(bitmap_src_combo.get_active_row_number()));
	settings.set_value("fill.bitmap_alpha_threshold", double(bitmap_alpha_spin.get_value()));
	settings.set_value("fill.bitmap_colour_tolerance", double(bitmap_tol_spin.get_value()));
	settings.set_value("fill.bitmap_max_overlap", double(bitmap_overlap_spin.get_value()));
	settings.set_value("fill.bitmap_smooth", bool(bitmap_smooth_check.get_active()));
	App::dialog_tool_options->clear();
	canvas_view->get_work_area()->reset_cursor();
	App::dock_toolbox->refresh();
}

synfigapp::PaintBucket::PaintMode
StateFill_Context::get_paint_mode() const
{
	int row = mode_combo.get_active_row_number();
	if (row < 0 || row > int(synfigapp::PaintBucket::MODE_CLOSE_GAP))
		return synfigapp::PaintBucket::MODE_PAINT;
	return static_cast<synfigapp::PaintBucket::PaintMode>(row);
}

synfigapp::PaintBucket::BitmapFillOptions
StateFill_Context::get_bitmap_options() const
{
	synfigapp::PaintBucket::BitmapFillOptions opts;
	opts.source = bitmap_src_combo.get_active_row_number() == 1
		? synfigapp::PaintBucket::BITMAP_SRC_ALL_VISIBLE
		: synfigapp::PaintBucket::BITMAP_SRC_CURRENT_LAYER;
	opts.alpha_threshold = static_cast<float>(bitmap_alpha_spin.get_value());
	opts.colour_tolerance = static_cast<float>(bitmap_tol_spin.get_value());
	opts.max_overlap_px = static_cast<int>(std::round(bitmap_overlap_spin.get_value()));
	opts.smooth_edges = bitmap_smooth_check.get_active();
	return opts;
}

synfig::Layer::Handle
StateFill_Context::resolve_active_drawing() const
{
	return synfigapp::NodeViewModel::find_drawing_of(
		get_canvas_view()->get_selection_manager()->get_selected_layer());
}

void
StateFill_Context::on_auto_close_gaps_clicked()
{
	close_gaps_popover.popdown();
	synfig::Layer::Handle drawing = resolve_active_drawing();
	if (!drawing) {
		get_canvas_view()->get_ui_interface()->warning(_("Select a Node View drawing first."));
		return;
	}
	const synfig::RendDesc& desc = get_canvas()->rend_desc();
	const synfig::Real gap = auto_gap_spin.get_value() * std::fabs(desc.get_br()[0] - desc.get_tl()[0]) / std::max(1, desc.get_w());
	const int count = synfigapp::PaintBucket::close_gaps_auto(*get_canvas_interface(), drawing, gap);
	if (count > 0)
		get_canvas_view()->get_ui_interface()->task(synfig::strprintf(_("Closed %d gap(s)"), count));
	else
		get_canvas_view()->get_ui_interface()->warning(_("No open gaps within tolerance were found."));
}

void
StateFill_Context::on_create_color_art_clicked()
{
	synfig::Layer::Handle drawing = resolve_active_drawing();
	if (!drawing) {
		get_canvas_view()->get_ui_interface()->warning(_("Select a Node View drawing first."));
		return;
	}
	const int count = synfigapp::PaintBucket::create_colour_art_from_line_art(*get_canvas_interface(), drawing);
	if (count > 0)
		get_canvas_view()->get_ui_interface()->task(synfig::strprintf(_("Created %d Colour Art stroke(s) from Line Art"), count));
	else
		get_canvas_view()->get_ui_interface()->warning(_("No Line Art strokes found to convert."));
}

void
StateFill_Context::on_recolour_clicked(bool all_drawings)
{
	recolour_popover.popdown();
	std::vector<synfig::Layer::Handle> targets;
	if (all_drawings) {
		for (synfig::Canvas::const_iterator it = get_canvas()->begin(); it != get_canvas()->end(); ++it)
			targets.push_back(*it);
	} else {
		synfig::Layer::Handle selected = get_canvas_view()->get_selection_manager()->get_selected_layer();
		if (selected)
			targets.push_back(selected);
	}
	if (targets.empty()) {
		get_canvas_view()->get_ui_interface()->warning(_("No drawings selected to recolour."));
		return;
	}
	const synfig::Color from_c = gdk_rgba_to_synfig(recolour_from_btn.get_rgba());
	const synfig::Color to_c = gdk_rgba_to_synfig(recolour_to_btn.get_rgba());
	const int count = synfigapp::PaintBucket::recolour_drawings(
		*get_canvas_interface(),
		targets,
		from_c,
		to_c,
		recolour_tol_spin.get_value(),
		recolour_lines_check.get_active());
	get_canvas_view()->get_ui_interface()->task(synfig::strprintf(_("Recoloured %d item(s)"), count));
}

void
StateFill_Context::refresh_tool_options()
{
	App::dialog_tool_options->clear();
	App::dialog_tool_options->set_widget(options_grid);
	App::dialog_tool_options->set_local_name(_("Fill Tool"));
	App::dialog_tool_options->set_icon("tool_fill_icon");
}

Smach::event_result
StateFill_Context::event_refresh_tool_options(const Smach::event& /*x*/)
{
	refresh_tool_options();
	return Smach::RESULT_ACCEPT;
}

Smach::event_result
StateFill_Context::event_stop_handler(const Smach::event& /*x*/)
{
	synfig::info("STATE FILL: Received Stop Event");
	throw &state_normal;
	return Smach::RESULT_OK;
}

Smach::event_result
StateFill_Context::event_refresh_handler(const Smach::event& /*x*/)
{
	synfig::info("STATE FILL: Received Refresh Event");
	canvas_view->get_work_area()->queue_render();
	return Smach::RESULT_ACCEPT;
}

Smach::event_result
StateFill_Context::event_workarea_layer_clicked_handler(const Smach::event& x)
{
	synfig::info("STATE FILL: Received layer clicked Event");
	const EventLayerClick& event(*reinterpret_cast<const EventLayerClick*>(&x));

	const synfigapp::PaintBucket::PaintMode mode = get_paint_mode();

	// 1. In a Node View drawing, handle Close Gap or Advanced Paint modes.
	synfig::Layer::Handle drawing = resolve_active_drawing();
	if (!drawing && synfig::Layer_Switch::Handle::cast_dynamic(event.layer)
	 && (drawing = synfigapp::NodeViewModel::find_drawing_of(event.layer)))
	{
		get_canvas_view()->get_selection_manager()->set_selected_layer(drawing);
		get_canvas_view()->rebuild_ducks();
	}
	if (drawing && event.button == BUTTON_LEFT)
	{
		const synfig::Point point = get_work_area()->get_curr_transform_stack().unperform(event.pos);
		if (mode == synfigapp::PaintBucket::MODE_CLOSE_GAP) {
			if (!has_gap_start) {
				gap_start_point = point;
				has_gap_start = true;
				get_canvas_view()->get_ui_interface()->task(_("Close Gap: click the second endpoint"));
			} else {
				has_gap_start = false;
				synfig::Layer::Handle stroke = synfigapp::PaintBucket::close_gap_stroke(
					*get_canvas_interface(), drawing, gap_start_point, point);
				if (stroke)
					get_canvas_view()->get_ui_interface()->task(_("Inserted invisible gap-closing stroke"));
				else
					get_canvas_view()->get_ui_interface()->warning(_("Unable to insert gap-closing stroke"));
			}
			return Smach::RESULT_ACCEPT;
		}

		const synfig::RendDesc& desc = get_canvas()->rend_desc();
		const synfig::Real gap = gap_spin.get_value()*std::fabs(desc.get_br()[0] - desc.get_tl()[0])/std::max(1, desc.get_w());
		switch (synfigapp::PaintBucket::fill_advanced(
			*get_canvas_interface(),
			drawing,
			point,
			gap,
			synfigapp::Main::get_fill_color(),
			mode,
			paint_lines_check.get_active(),
			keep_zone_check.get_active()))
		{
		case synfigapp::PaintBucket::OPEN:
			get_canvas_view()->get_ui_interface()->warning(_("This area is not closed. Raise Close Gaps or finish the line."));
			break;
		case synfigapp::PaintBucket::FAILED:
			get_canvas_view()->get_ui_interface()->warning(_("Unable to paint here"));
			break;
		case synfigapp::PaintBucket::UNPAINTED:
			get_canvas_view()->get_ui_interface()->task(_("Unpainted zone"));
			break;
		case synfigapp::PaintBucket::LINE_PAINTED:
			get_canvas_view()->get_ui_interface()->task(_("Painted pencil line"));
			break;
		case synfigapp::PaintBucket::IGNORED:
			get_canvas_view()->get_ui_interface()->task(_("Skipped (Paint Mode condition not met)"));
			break;
		default:
			break;
		}
		return Smach::RESULT_ACCEPT;
	}

	// 2. Bitmap layer flood fill (Source, Alpha Threshold, Colour Tolerance, Max Overlap, Smooth)
	synfig::Layer_Bitmap::Handle bitmap = synfig::Layer_Bitmap::Handle::cast_dynamic(
		get_canvas_view()->get_selection_manager()->get_selected_layer());
	if (!bitmap)
		bitmap = synfig::Layer_Bitmap::Handle::cast_dynamic(event.layer);
	if (bitmap && bitmap->rendering_surface && event.button == BUTTON_LEFT)
	{
		const synfig::Point pos = get_work_area()->get_curr_transform_stack().unperform(event.pos);
		const synfig::Point tl = bitmap->get_param("tl").get(synfig::Point());
		const synfig::Point br = bitmap->get_param("br").get(synfig::Point());
		const double dx = br[0] - tl[0];
		const double dy = br[1] - tl[1];
		if (std::fabs(dx) > 1e-6 && std::fabs(dy) > 1e-6) {
			const synfigapp::PaintBucket::BitmapFillOptions bopts = get_bitmap_options();
			synfig::Surface composite_ref;
			int w = 0, h = 0;
			{
				synfig::rendering::SurfaceResource::LockRead<synfig::rendering::SurfaceSW> rlock(bitmap->rendering_surface);
				if (rlock) {
					w = rlock->get_surface().get_w();
					h = rlock->get_surface().get_h();
				}
			}
			const synfig::Surface* ref_ptr = nullptr;
			if (bopts.source == synfigapp::PaintBucket::BITMAP_SRC_ALL_VISIBLE && w > 0 && h > 0) {
				if (render_canvas_reference(get_canvas(), tl, br, w, h, composite_ref))
					ref_ptr = &composite_ref;
			}
			synfig::rendering::SurfaceResource::LockWrite<synfig::rendering::SurfaceSW> wlock(bitmap->rendering_surface);
			if (wlock) {
				synfig::Surface& surf = wlock->get_surface();
				const int sx = static_cast<int>(std::floor(((pos[0] - tl[0]) / dx) * surf.get_w()));
				const int sy = static_cast<int>(std::floor(((pos[1] - tl[1]) / dy) * surf.get_h()));
				const int filled = synfigapp::PaintBucket::fill_bitmap_surface(
					surf, ref_ptr, sx, sy, synfigapp::Main::get_fill_color(), bopts, mode);
				if (filled > 0) {
					bitmap->add_surface_modification_id(synfig::GUID());
					if (bitmap->is_animated_raster())
						bitmap->commit_active_surface_to_cel();
					bitmap->changed();
					get_canvas_interface()->signal_dirty_preview()();
					canvas_view->get_work_area()->queue_render();
					get_canvas_view()->get_ui_interface()->task(synfig::strprintf(_("Filled %d bitmap pixel(s)"), filled));
				}
				return Smach::RESULT_ACCEPT;
			}
		}
	}

	if(!event.layer)
	{
		get_canvas_view()->get_ui_interface()->warning(_("No layer here"));
		return Smach::RESULT_ACCEPT;
	}

	synfigapp::ValueDesc value_desc(event.layer,"color");

	if(!get_canvas_interface()->change_value(value_desc,synfig::ValueBase(synfigapp::Main::get_fill_color())))
	{
		get_canvas_view()->get_ui_interface()->warning(_("Unable to set layer color"));
		return Smach::RESULT_ERROR;
	}
	return Smach::RESULT_ACCEPT;
}
