/* === L U L L A B Y ======================================================= */
/*!	\file states/state_pivot.cpp
**	\brief Pivot tool for layers, Pegs and drawings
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

#include <gui/states/state_pivot.h>

#include <cmath>
#include <functional>
#include <list>

#include <gdk/gdkkeysyms.h>

#include <gui/app.h>
#include <gui/canvasview.h>
#include <gui/docks/dialog_tooloptions.h>
#include <gui/docks/dock_toolbox.h>
#include <gui/event_keyboard.h>
#include <gui/event_mouse.h>
#include <gui/localization.h>
#include <gui/workarea.h>
#include <gui/workarearenderer/renderer_toolshape.h>

#include <synfig/layers/layer_switch.h>

#include <synfigapp/action.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/pivots.h>
#include <synfigapp/selectionmanager.h>
#include <synfigapp/settings.h>

#endif

using namespace synfig;
using namespace studio;
using synfigapp::CanvasInterface;
namespace Pivots = synfigapp::Pivots;

StatePivot studio::state_pivot;

/*!	Click or drag to put the pivot.
**	Drawing: pivot of the exposed drawing, which turns the drawing layer or its Peg.
**	Layer: permanent pivot of all selected groups, Pegs and drawing layers.
*/
class studio::StatePivot_Context : public sigc::trackable
{
	enum Mode { DRAWING, LAYER };

	CanvasView::Handle canvas_view;
	CanvasView::IsWorking is_working;
	WorkArea::PushState push_state;
	synfigapp::Settings& settings;

	Gtk::Grid options_grid;
	Gtk::Label title_label, help_label;
	Gtk::ComboBoxText mode_combo, use_combo;
	Gtk::CheckButton all_check, keep_check;
	Gtk::Button copy_button, paste_button, parent_button, reset_button;

	bool updating;
	bool dragging;
	Point dragged;
	std::vector<sigc::connection> connections;

	static bool has_copy;
	static Point copied;

	WorkArea* get_work_area() const { return canvas_view->get_work_area(); }
	CanvasInterface& canvas_interface() const { return *canvas_view->canvas_interface(); }
	Mode get_mode() const
	{
		if (mode_combo.get_active_row_number() == 1)
			return LAYER;
		// A group or a Peg has no drawings of its own: its pivot is the one to move
		if (!get_switch() && !get_layers().empty())
			return LAYER;
		return DRAWING;
	}

	std::list<Layer::Handle> get_layers() const
	{
		std::list<Layer::Handle> layers;
		for (const Layer::Handle& layer : canvas_view->get_selection_manager()->get_selected_layers())
			if (Pivots::has_pivot(layer))
				layers.push_back(layer);
		return layers;
	}

	//! The selected Switch, or the one around the selected layer.
	Layer::Handle get_switch() const
	{
		for (Layer::Handle l = canvas_view->get_selection_manager()->get_selected_layer(); l; l = Layer::Handle(l->get_parent_paste_canvas_layer()))
			if (etl::handle<Layer_Switch>::cast_dynamic(l))
				return l;
		return Layer::Handle();
	}

	static String get_drawing(const Layer::Handle& layer)
	{
		const Layer::Handle drawing = layer ? etl::handle<Layer_Switch>::cast_dynamic(layer)->get_current_layer() : Layer::Handle();
		return drawing ? drawing->get_description() : String();
	}

	//! The layer that turns around the drawing pivot.
	static Layer::Handle get_turned(const Layer::Handle& layer)
		{ return Pivots::get_use(layer) == Pivots::ON_PEG ? Pivots::get_peg(layer) : layer; }

	void warn(const char* text) const { canvas_view->get_ui_interface()->warning(text); }

	void add_marker(Renderer_ToolShape::ItemList& items, const Point& center) const
	{
		const Real unit = std::fabs(get_work_area()->get_pw());
		Renderer_ToolShape::Item circle;
		circle.closed = circle.marker = true;
		for (int i = 0; i < 24; ++i)
			circle.points.push_back(center + Vector(std::cos(i*PI/12.0), std::sin(i*PI/12.0))*7.0*unit);
		items.push_back(circle);
		for (const Vector& v : { Vector(13.0*unit, 0.0), Vector(0.0, 13.0*unit) }) {
			Renderer_ToolShape::Item line;
			line.marker = true;
			line.points.push_back(center - v);
			line.points.push_back(center + v);
			items.push_back(line);
		}
	}

	void refresh()
	{
		updating = true;
		Renderer_ToolShape::ItemList items;
		const Layer::Handle drawing_layer = get_switch();
		const bool drawing_mode = get_mode() == DRAWING;
		if (dragging)
			add_marker(items, dragged);
		else if (drawing_mode && drawing_layer)
			add_marker(items, Pivots::get_on_stage(get_turned(drawing_layer)));
		else if (!drawing_mode)
			for (const Layer::Handle& layer : get_layers())
				add_marker(items, Pivots::get_on_stage(layer));
		get_work_area()->get_renderer_tool_shape()->set(items);

		if (drawing_layer)
			use_combo.set_active(Pivots::get_use(drawing_layer) == Pivots::ON_PEG ? 1 : 0);
		const bool has_drawing = drawing_mode && !get_drawing(drawing_layer).empty();
		use_combo.set_sensitive(has_drawing && Pivots::get_peg(drawing_layer));
		all_check.set_sensitive(drawing_mode);
		keep_check.set_sensitive(!drawing_mode);
		copy_button.set_sensitive(has_drawing);
		paste_button.set_sensitive(has_drawing && has_copy);
		parent_button.set_sensitive(has_drawing && Pivots::get_peg(drawing_layer));
		reset_button.set_sensitive(drawing_mode ? has_drawing : !get_layers().empty());
		updating = false;
	}

	//! Set the pivot of the exposed drawing, or of all drawings.
	void set_drawing_pivot(const Point& pivot)
	{
		const Layer::Handle layer = get_switch();
		const String drawing = get_drawing(layer);
		if (drawing.empty()) {
			warn(_("Select a drawing first"));
			return;
		}
		Pivots::Map pivots = Pivots::get_drawing_pivots(layer);
		if (all_check.get_active()) {
			const Canvas::Handle canvas = etl::handle<Layer_Switch>::cast_dynamic(layer)->get_sub_canvas();
			for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it)
				if (!(*it)->get_description().empty())
					pivots[(*it)->get_description()] = pivot;
		} else {
			pivots[drawing] = pivot;
		}
		apply(layer, pivots, Pivots::get_use(layer));
	}

	void apply(const Layer::Handle& layer, Pivots::Map pivots, Pivots::Use use)
	{
		// Without pivots the scene has ordinary values again.
		bool empty = true;
		for (const auto& item : pivots)
			empty = empty && item.second.mag() < 1e-9;
		if (empty && use == Pivots::ON_DRAWING)
			pivots.clear();
		if (!Pivots::set_drawing_pivots(canvas_interface(), layer, pivots, use))
			warn(_("The pivot cannot change: the transformation is linked to something else."));
		canvas_view->queue_rebuild_ducks();
		refresh();
	}

	Point get_drawing_pivot() const
	{
		const Layer::Handle layer = get_switch();
		const Pivots::Map pivots = Pivots::get_drawing_pivots(layer);
		const Pivots::Map::const_iterator it = pivots.find(get_drawing(layer));
		return it == pivots.end() ? Point(0.0, 0.0) : it->second;
	}

	void set_layer_pivots(const std::list<Layer::Handle>& layers, const std::function<Point(const Layer::Handle&)>& get)
	{
		if (layers.empty()) {
			warn(_("Select groups, Pegs or drawings first"));
			return;
		}
		synfigapp::Action::PassiveGrouper group(canvas_view->get_instance().get(), _("Move Pivot"));
		// All points first: a Peg and a drawing inside it may both be selected.
		std::vector<std::pair<Layer::Handle, Point> > points;
		for (const Layer::Handle& layer : layers)
			points.push_back(std::make_pair(layer, get(layer)));
		for (const auto& item : points)
			if (!Pivots::set_layer_pivot(canvas_interface(), item.first, item.second, keep_check.get_active()))
				warn(_("The pivot cannot change: the transformation is linked to something else."));
		canvas_view->queue_rebuild_ducks();
		refresh();
	}

	void put(const Point& stage)
	{
		if (get_mode() == LAYER) {
			set_layer_pivots(get_layers(), [stage](const Layer::Handle& layer) { return Pivots::from_stage(layer, stage); });
			return;
		}
		const Layer::Handle layer = get_switch();
		if (get_drawing(layer).empty()) {
			warn(_("Select a drawing first"));
			return;
		}
		// The origin has the permanent pivot too.
		const Layer::Handle turned = get_turned(layer);
		const Vector permanent = turned->get_param("origin").get(Vector()) - get_drawing_pivot();
		set_drawing_pivot(Pivots::from_stage(turned, stage) - permanent);
	}

	void select_at(const Point& point)
	{
		etl::handle<synfigapp::SelectionManager> selection = canvas_view->get_selection_manager();
		if (selection->get_selected_layer())
			return;
		Layer::Handle layer = canvas_view->get_canvas()->find_layer(canvas_view->get_context_params(), point);
		for (Layer::Handle l = layer; l; l = Layer::Handle(l->get_parent_paste_canvas_layer()))
			if (etl::handle<Layer_Switch>::cast_dynamic(l)) {
				layer = l;
				break;
			}
		if (layer)
			selection->set_selected_layer(layer);
	}

	void refresh_tool_options()
	{
		App::dialog_tool_options->clear();
		App::dialog_tool_options->set_widget(options_grid);
		App::dialog_tool_options->set_local_name(_("Pivot Tool"));
		App::dialog_tool_options->set_icon("tool_pivot_icon");
	}

public:
	explicit StatePivot_Context(CanvasView* view):
		canvas_view(view),
		is_working(*view),
		push_state(*view->get_work_area()),
		settings(synfigapp::Main::get_selected_input_device()->settings()),
		copy_button(_("Copy Pivot")),
		paste_button(_("Paste Pivot")),
		parent_button(_("Copy to Parent Peg")),
		reset_button(_("Reset Pivot")),
		updating(false),
		dragging(false)
	{
		title_label.set_label(_("Pivot Tool"));
		Pango::AttrList list;
		Pango::AttrInt attr = Pango::Attribute::create_attr_weight(Pango::WEIGHT_BOLD);
		list.insert(attr);
		title_label.set_attributes(list);
		title_label.set_halign(Gtk::ALIGN_START);
		help_label.set_label(_("Click or drag on the stage to put the pivot."));
		help_label.set_halign(Gtk::ALIGN_START);
		help_label.set_xalign(0.0);
		help_label.set_line_wrap();
		help_label.set_max_width_chars(30);

		mode_combo.append(_("Current Drawing"));
		mode_combo.append(_("Selected Layers"));
		mode_combo.set_tooltip_text(_("Set the pivots of the drawings before you animate: a drawing that is already turned changes place."));
		mode_combo.set_active(settings.get_value("pivot.mode", 0.0) > 0.5 ? 1 : 0);
		use_combo.append(_("Drawing Layer"));
		use_combo.append(_("Parent Peg"));
		use_combo.set_tooltip_text(_("What turns around the pivots of the drawings"));
		all_check.set_label(_("All Drawings"));
		all_check.set_tooltip_text(_("Give the same pivot to every drawing of the layer"));
		keep_check.set_label(_("Keep Poses"));
		keep_check.set_tooltip_text(_("Change the position in each key, so that the animation still looks the same"));
		keep_check.set_active(settings.get_value("pivot.keep_poses", true));
		parent_button.set_tooltip_text(_("Put the permanent pivot of the Peg in the same place"));

		int row = 0;
		auto add = [&](const char* text, Gtk::Widget& widget) {
			Gtk::Label* label = manage(new Gtk::Label(text));
			label->set_halign(Gtk::ALIGN_START);
			widget.set_hexpand();
			options_grid.attach(*label, 0, row, 1, 1);
			options_grid.attach(widget, 1, row++, 1, 1);
		};
		options_grid.attach(title_label, 0, row++, 2, 1);
		options_grid.attach(help_label, 0, row++, 2, 1);
		add(_("Pivot of:"), mode_combo);
		add(_("Apply on:"), use_combo);
		options_grid.attach(all_check, 0, row, 1, 1);
		options_grid.attach(keep_check, 1, row++, 1, 1);
		options_grid.attach(copy_button, 0, row, 1, 1);
		options_grid.attach(paste_button, 1, row++, 1, 1);
		options_grid.attach(reset_button, 0, row, 1, 1);
		options_grid.attach(parent_button, 1, row++, 1, 1);
		options_grid.set_vexpand(false);
		options_grid.set_border_width(6);
		options_grid.set_row_spacing(6);
		options_grid.set_column_spacing(6);

		mode_combo.signal_changed().connect(sigc::mem_fun(*this, &StatePivot_Context::refresh));
		use_combo.signal_changed().connect([this]() {
			const Layer::Handle layer = get_switch();
			if (updating || !layer)
				return;
			const Pivots::Use use = use_combo.get_active_row_number() == 1 ? Pivots::ON_PEG : Pivots::ON_DRAWING;
			Pivots::Map pivots = Pivots::get_drawing_pivots(layer);
			pivots.insert(std::make_pair(get_drawing(layer), Point(0.0, 0.0))); // remembers the choice
			apply(layer, pivots, use);
		});
		copy_button.signal_clicked().connect([this]() {
			copied = get_drawing_pivot();
			has_copy = true;
			refresh();
		});
		paste_button.signal_clicked().connect([this]() { set_drawing_pivot(copied); });
		reset_button.signal_clicked().connect([this]() {
			if (get_mode() == DRAWING)
				set_drawing_pivot(Point(0.0, 0.0));
			else
				set_layer_pivots(get_layers(), [](const Layer::Handle&) { return Point(0.0, 0.0); });
		});
		parent_button.signal_clicked().connect([this]() {
			const Layer::Handle layer = get_switch(), peg = Pivots::get_peg(layer);
			if (!peg || Pivots::get_use(layer) == Pivots::ON_PEG) {
				warn(_("The Peg already follows the pivots of the drawings."));
				return;
			}
			const Point stage = Pivots::get_on_stage(layer);
			set_layer_pivots(std::list<Layer::Handle>(1, peg), [stage](const Layer::Handle& l) { return Pivots::from_stage(l, stage); });
		});

		const etl::loose_handle<CanvasInterface> ci = canvas_view->canvas_interface();
		auto update = [this]() { refresh(); };
		connections.push_back(canvas_view->signal_layer_selection_changed().connect(update));
		connections.push_back(ci->signal_time_changed().connect(update));
		// Undo changes the value nodes. The layers get the values when the time is set.
		auto undone = [this]() {
			canvas_view->get_canvas()->set_time(canvas_interface().get_time());
			refresh();
		};
		connections.push_back(canvas_view->get_instance()->signal_undo().connect(undone));
		connections.push_back(canvas_view->get_instance()->signal_redo().connect(undone));

		get_work_area()->set_allow_layer_clicks(false);
		get_work_area()->set_allow_duck_clicks(false);
		get_work_area()->set_allow_bezier_clicks(false);
		get_work_area()->set_type_mask(Duck::TYPE_NONE);
		canvas_view->toggle_duck_mask(Duck::TYPE_NONE);
		get_work_area()->set_cursor(Gdk::CROSSHAIR);

		options_grid.show_all();
		refresh_tool_options();
		App::dialog_tool_options->present();
		App::dock_toolbox->refresh();
		refresh();
	}

	~StatePivot_Context()
	{
		for (sigc::connection& connection : connections)
			connection.disconnect();
		settings.set_value("pivot.mode", double(mode_combo.get_active_row_number() == 1 ? 1 : 0));
		settings.set_value("pivot.keep_poses", keep_check.get_active());
		get_work_area()->get_renderer_tool_shape()->clear();
		get_work_area()->reset_cursor();
		App::dialog_tool_options->clear();
		App::dock_toolbox->refresh();
	}

	Smach::event_result event_stop_handler(const Smach::event&)
		{ dragging = false; refresh(); return Smach::RESULT_ACCEPT; }

	Smach::event_result event_refresh_tool_options(const Smach::event&)
		{ refresh_tool_options(); return Smach::RESULT_ACCEPT; }

	Smach::event_result event_mouse_handler(const Smach::event& x)
	{
		const EventMouse& event(*reinterpret_cast<const EventMouse*>(&x));
		if (event.button != BUTTON_LEFT)
			return Smach::RESULT_OK;
		if (event.key == EVENT_WORKAREA_MOUSE_BUTTON_DOWN) {
			select_at(event.pos);
			dragging = true;
		}
		if (!dragging)
			return Smach::RESULT_ACCEPT;
		dragged = get_work_area()->snap_point_to_grid(event.pos);
		if (event.key == EVENT_WORKAREA_MOUSE_BUTTON_UP) {
			dragging = false;
			put(dragged);
		}
		refresh();
		return Smach::RESULT_ACCEPT;
	}

	Smach::event_result event_key_press_handler(const Smach::event& x)
	{
		const EventKeyboard& event(*reinterpret_cast<const EventKeyboard*>(&x));
		return event.keyval == GDK_KEY_Escape ? event_stop_handler(x) : Smach::RESULT_OK;
	}
};

bool StatePivot_Context::has_copy = false;
Point StatePivot_Context::copied;

StatePivot::StatePivot():
	Smach::state<StatePivot_Context>("pivot", N_("Pivot Tool"))
{
	insert(event_def(EVENT_STOP, &StatePivot_Context::event_stop_handler));
	insert(event_def(EVENT_WORKAREA_MOUSE_BUTTON_DOWN, &StatePivot_Context::event_mouse_handler));
	insert(event_def(EVENT_WORKAREA_MOUSE_BUTTON_DRAG, &StatePivot_Context::event_mouse_handler));
	insert(event_def(EVENT_WORKAREA_MOUSE_BUTTON_UP, &StatePivot_Context::event_mouse_handler));
	insert(event_def(EVENT_WORKAREA_KEY_DOWN, &StatePivot_Context::event_key_press_handler));
	insert(event_def(EVENT_REFRESH_TOOL_OPTIONS, &StatePivot_Context::event_refresh_tool_options));
}

void*
StatePivot::enter_state(studio::CanvasView* machine_context) const
{
	return new StatePivot_Context(machine_context);
}
