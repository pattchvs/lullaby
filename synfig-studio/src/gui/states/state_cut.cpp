/* === L U L L A B Y ======================================================= */
/*!	\file states/state_cut.cpp
**	\brief Eraser and Cutter tools for vector artwork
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

#include <gui/states/state_cut.h>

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
#include <synfigapp/nodeviewmodel.h>
#include <synfigapp/selectionmanager.h>
#include <synfigapp/settings.h>
#include <synfigapp/vectorcut.h>

#endif

using namespace synfig;
using namespace studio;
using namespace synfigapp;

StateEraser studio::state_eraser;
StateCutter studio::state_cutter;

namespace {

//! What both tools share: which artwork they change, and where.
class CutTool : public sigc::trackable
{
protected:
	CanvasView::Handle canvas_view;
	CanvasView::IsWorking is_working;
	WorkArea::PushState push_state;
	Settings& settings;
	const String key;  //!< of the settings
	const String name;
	const String icon;

	Gtk::Grid options_grid;
	Gtk::Label title_label;
	Gtk::CheckButton all_art_check;
	Gtk::CheckButton all_drawings_check;
	int rows;

	CutTool(CanvasView* view, const String& key, const String& name, const String& icon):
		canvas_view(view),
		is_working(*view),
		push_state(*view->get_work_area()),
		settings(synfigapp::Main::get_selected_input_device()->settings()),
		key(key), name(name), icon(icon),
		rows(0)
	{
		title_label.set_label(name);
		Pango::AttrList list;
		Pango::AttrInt attr = Pango::Attribute::create_attr_weight(Pango::WEIGHT_BOLD);
		list.insert(attr);
		title_label.set_attributes(list);
		title_label.set_halign(Gtk::ALIGN_START);
		add_row(title_label);

		all_art_check.set_label(_("All Art Layers"));
		all_art_check.set_tooltip_text(_("Off: only the art layer chosen in the toolbox (Line Art when it is automatic)"));
		all_drawings_check.set_label(_("All Drawings"));
		all_drawings_check.set_tooltip_text(_("Change every drawing of the layer, not only the one in this frame"));
		all_art_check.set_active(settings.get_value(key + ".all_art", true));

		options_grid.set_vexpand(false);
		options_grid.set_border_width(6);
		options_grid.set_row_spacing(6);
		options_grid.set_column_spacing(6);

		get_work_area()->set_allow_layer_clicks(false);
		get_work_area()->set_allow_duck_clicks(false);
		get_work_area()->set_allow_bezier_clicks(false);
		get_work_area()->set_type_mask(Duck::TYPE_NONE);
		canvas_view->toggle_duck_mask(Duck::TYPE_NONE);
		get_work_area()->set_cursor(Gdk::CROSSHAIR);
	}

	~CutTool()
	{
		settings.set_value(key + ".all_art", all_art_check.get_active());
		get_work_area()->get_renderer_tool_shape()->clear();
		get_work_area()->reset_cursor();
		App::dialog_tool_options->clear();
		App::dock_toolbox->refresh();
	}

	void add_row(Gtk::Widget& widget) { options_grid.attach(widget, 0, rows++, 2, 1); }

	void add_row(const char* label, Gtk::Widget& widget)
	{
		Gtk::Label* text = manage(new Gtk::Label(label));
		text->set_halign(Gtk::ALIGN_START);
		widget.set_hexpand();
		options_grid.attach(*text, 0, rows, 1, 1);
		options_grid.attach(widget, 1, rows++, 1, 1);
	}

	void show()
	{
		add_row(all_art_check);
		add_row(all_drawings_check);
		options_grid.show_all();
		refresh_tool_options();
		App::dialog_tool_options->present();
		App::dock_toolbox->refresh();
	}

	void refresh_tool_options()
	{
		App::dialog_tool_options->clear();
		App::dialog_tool_options->set_widget(options_grid);
		App::dialog_tool_options->set_local_name(name);
		App::dialog_tool_options->set_icon(icon);
	}

	WorkArea* get_work_area() const { return canvas_view->get_work_area(); }
	CanvasInterface& canvas_interface() const { return *canvas_view->canvas_interface(); }
	Real screen_pixel() const { return std::fabs(get_work_area()->get_pw()); }

	Layer::Handle get_drawing() const
		{ return NodeViewModel::find_drawing_of(canvas_view->get_selection_manager()->get_selected_layer()); }

	//! With nothing selected, take what is under the pointer.
	void select_at(const Point& point)
	{
		etl::handle<SelectionManager> selection = canvas_view->get_selection_manager();
		if (selection->get_selected_layer())
			return;
		Layer::Handle layer = canvas_view->get_canvas()->find_layer(canvas_view->get_context_params(), point);
		if (Layer::Handle drawing = NodeViewModel::find_drawing_of(layer))
			layer = drawing;
		if (!layer)
			return;
		selection->set_selected_layer(layer);
		canvas_view->rebuild_ducks();
	}

	//! From the stage to the space of the targets. A drawing may be bent by a deformer.
	Point to_local(const Point& p) const
		{ return get_drawing() ? get_work_area()->get_curr_transform_stack().unperform(p) : p; }

	VectorCut::Shape to_local(const VectorCut::Shape& shape) const
		{ return VectorCut::transform(shape, [this](const Point& p) { return to_local(p); }); }

	VectorCut::TargetList get_targets() const
	{
		if (Layer::Handle drawing = get_drawing()) {
			ArtLayers::Art art = ArtLayers::get_current();
			if (all_art_check.get_active())
				art = ArtLayers::AUTO;
			else if (art == ArtLayers::AUTO)
				art = ArtLayers::LINE_ART;
			return VectorCut::targets_of_drawing(drawing, art, all_drawings_check.get_active());
		}
		return VectorCut::targets_of_layers(canvas_view->get_selection_manager()->get_selected_layers(), canvas_view->get_canvas());
	}

	//! While it lives, layers made by the tool join the selection, so the next stroke changes them too.
	class KeepSelected {
		CutTool& tool;
		const bool enabled;
		std::list<Layer::Handle> layers;
		sigc::connection inserted, removed;
	public:
		explicit KeepSelected(CutTool& tool):
			tool(tool),
			enabled(!tool.get_drawing()),
			layers(tool.canvas_view->get_selection_manager()->get_selected_layers())
		{
			if (!enabled)
				return;
			inserted = tool.canvas_interface().signal_layer_inserted().connect(
				[this](Layer::Handle layer, int) { layers.push_back(layer); });
			removed = tool.canvas_interface().signal_layer_removed().connect(
				[this](Layer::Handle layer) { layers.remove(layer); });
		}
		~KeepSelected()
		{
			inserted.disconnect();
			removed.disconnect();
			if (!enabled || layers == tool.canvas_view->get_selection_manager()->get_selected_layers())
				return;
			tool.canvas_view->get_selection_manager()->set_selected_layers(layers);
		}
	};

	void report(const VectorCut::Result& result) const
	{
		if (result.animated)
			canvas_view->get_ui_interface()->warning(_("Shapes with animated points were left as they are."));
	}

	bool check(const VectorCut::TargetList& targets) const
	{
		if (targets.empty())
			canvas_view->get_ui_interface()->warning(_("Select a drawing or vector layers first"));
		return !targets.empty();
	}
};

} // anonymous namespace

// --- Eraser -----------------------------------------------------------------

class studio::StateEraser_Context : public CutTool
{
	Gtk::SpinButton size_spin;
	Gtk::CheckButton pressure_check;
	Gtk::SpinButton minimum_spin;

	bool dragging;
	Renderer_ToolShape::Item stroke;

	Real get_radius(Real pressure) const
	{
		const RendDesc& desc = canvas_view->get_canvas()->rend_desc();
		const Real pixel = std::fabs(desc.get_br()[0] - desc.get_tl()[0])/desc.get_w();
		const Real minimum = minimum_spin.get_value()*0.01;
		if (pressure_check.get_active())
			pressure = minimum + (1.0 - minimum)*std::max(Real(0.0), std::min(Real(1.0), pressure));
		else
			pressure = 1.0;
		return 0.5*size_spin.get_value()*pixel*pressure;
	}

	void show_stroke() { get_work_area()->get_renderer_tool_shape()->set(Renderer_ToolShape::ItemList(1, stroke)); }

	void show_brush(const Point& point)
	{
		stroke = Renderer_ToolShape::Item();
		stroke.points.push_back(point);
		stroke.radii.push_back(get_radius(1.0));
		show_stroke();
	}

	void erase()
	{
		const VectorCut::TargetList targets = get_targets();
		if (!check(targets))
			return;
		KeepSelected keep(*this);
		const VectorCut::Shape shape = VectorCut::brush(stroke.points, stroke.radii, screen_pixel()*0.25);
		report(VectorCut::cut(canvas_interface(), targets, to_local(shape), VectorCut::ERASE_INSIDE));
	}

public:
	explicit StateEraser_Context(CanvasView* canvas_view):
		CutTool(canvas_view, "eraser", _("Eraser Tool"), "tool_eraser_icon"),
		size_spin(Gtk::Adjustment::create(30.0, 1.0, 2000.0, 1.0, 10.0)),
		minimum_spin(Gtk::Adjustment::create(20.0, 0.0, 100.0, 1.0, 10.0)),
		dragging(false)
	{
		size_spin.set_value(settings.get_value("eraser.size", 30.0));
		minimum_spin.set_value(settings.get_value("eraser.minimum", 20.0));
		pressure_check.set_active(settings.get_value("eraser.pressure", true));
		pressure_check.set_label(_("Pressure Sensitive"));
		size_spin.set_tooltip_text(_("Press [ or ] over the drawing to change it"));
		add_row(_("Size (px):"), size_spin);
		add_row(pressure_check);
		add_row(_("Minimum Size (%):"), minimum_spin);
		show();
	}

	~StateEraser_Context()
	{
		settings.set_value("eraser.size", double(size_spin.get_value()));
		settings.set_value("eraser.minimum", double(minimum_spin.get_value()));
		settings.set_value("eraser.pressure", pressure_check.get_active());
	}

	Smach::event_result event_stop_handler(const Smach::event&)
	{
		dragging = false;
		get_work_area()->get_renderer_tool_shape()->clear();
		return Smach::RESULT_ACCEPT;
	}

	Smach::event_result event_refresh_tool_options(const Smach::event&)
		{ refresh_tool_options(); return Smach::RESULT_ACCEPT; }

	Smach::event_result event_mouse_handler(const Smach::event& x)
	{
		const EventMouse& event(*reinterpret_cast<const EventMouse*>(&x));
		if (event.key == EVENT_WORKAREA_MOUSE_MOTION) {
			if (!dragging)
				show_brush(event.pos);
			return Smach::RESULT_OK;
		}
		if (event.button != BUTTON_LEFT)
			return Smach::RESULT_OK;
		if (event.key == EVENT_WORKAREA_MOUSE_BUTTON_DOWN) {
			select_at(event.pos);
			dragging = true;
			stroke = Renderer_ToolShape::Item();
		}
		if (!dragging)
			return Smach::RESULT_ACCEPT;
		if (event.key == EVENT_WORKAREA_MOUSE_BUTTON_UP) {
			dragging = false;
			if (!stroke.points.empty())
				erase();
			show_brush(event.pos);
			return Smach::RESULT_ACCEPT;
		}
		if (stroke.points.empty() || (event.pos - stroke.points.back()).mag() > screen_pixel()) {
			stroke.points.push_back(event.pos);
			stroke.radii.push_back(get_radius(event.pressure));
			show_stroke();
		}
		return Smach::RESULT_ACCEPT;
	}

	Smach::event_result event_key_press_handler(const Smach::event& x)
	{
		const EventKeyboard& event(*reinterpret_cast<const EventKeyboard*>(&x));
		const Real step = std::max(Real(1.0), size_spin.get_value()*0.1);
		switch (event.keyval) {
		case GDK_KEY_bracketleft:
		case GDK_KEY_bracketright:
			size_spin.set_value(size_spin.get_value() + (event.keyval == GDK_KEY_bracketleft ? -step : step));
			if (!dragging && !stroke.points.empty())
				show_brush(Point(stroke.points.back()));
			return Smach::RESULT_ACCEPT;
		case GDK_KEY_Escape:
			return event_stop_handler(x);
		}
		return Smach::RESULT_OK;
	}
};

StateEraser::StateEraser():
	Smach::state<StateEraser_Context>("eraser", N_("Eraser Tool"))
{
	insert(event_def(EVENT_STOP, &StateEraser_Context::event_stop_handler));
	insert(event_def(EVENT_WORKAREA_MOUSE_BUTTON_DOWN, &StateEraser_Context::event_mouse_handler));
	insert(event_def(EVENT_WORKAREA_MOUSE_BUTTON_DRAG, &StateEraser_Context::event_mouse_handler));
	insert(event_def(EVENT_WORKAREA_MOUSE_BUTTON_UP, &StateEraser_Context::event_mouse_handler));
	insert(event_def(EVENT_WORKAREA_MOUSE_MOTION, &StateEraser_Context::event_mouse_handler));
	insert(event_def(EVENT_WORKAREA_KEY_DOWN, &StateEraser_Context::event_key_press_handler));
	insert(event_def(EVENT_REFRESH_TOOL_OPTIONS, &StateEraser_Context::event_refresh_tool_options));
}

void*
StateEraser::enter_state(studio::CanvasView* machine_context) const
{
	return new StateEraser_Context(machine_context);
}

// --- Cutter -----------------------------------------------------------------

/*!	The first drag draws the selection. Nothing changes until the artwork inside is moved, copied
**	or deleted, so choosing a place leaves no cut behind.
*/
class studio::StateCutter_Context : public CutTool
{
	enum Mode { LASSO, RECTANGLE, TRIM };
	enum Drag { NONE, SELECT, MOVE, ROTATE, SCALE };

	Gtk::ComboBoxText mode_combo;
	Gtk::Button duplicate_button;
	Gtk::Button delete_button;
	Gtk::Button delete_outside_button;
	Gtk::Label help_label;

	Drag drag;
	Point start, current;
	VectorCut::Points points;    //!< line being drawn
	VectorCut::Shape selection;  //!< on the stage
	bool is_cut;                 //!< the artwork inside is in its own layers
	VectorCut::TargetList pieces;
	bool working;                //!< the selection of layers changes because of this tool

	Mode get_mode() const { return Mode(std::max(0, mode_combo.get_active_row_number())); }

	Point get_center() const
	{
		Rect rect(selection.loops.front().front());
		for (const VectorCut::Points& loop : selection.loops)
			for (const Point& p : loop)
				rect.expand(p);
		return Point((rect.minx + rect.maxx)*0.5, (rect.miny + rect.maxy)*0.5);
	}

	//! What the drag does, on the stage.
	Matrix get_matrix() const
	{
		Matrix matrix;
		if (selection.empty() || drag == NONE || drag == SELECT)
			return matrix;
		if (drag == MOVE)
			return matrix.set_translate(current - start);
		const Point center = get_center();
		const Vector a = start - center, b = current - center;
		Matrix change, to, back;
		if (drag == ROTATE)
			change.set_rotate(b.angle() - a.angle());
		else
			change.set_scale(std::max(Real(0.01), b.mag()/std::max(a.mag(), screen_pixel())));
		to.set_translate(-center);
		back.set_translate(center);
		return back*change*to;
	}

	//! The same change in the space of the targets.
	Matrix to_local(const Matrix& matrix) const
	{
		const Point c = get_center();
		const Real step = 8.0*screen_pixel();
		auto frame = [&](const std::function<Point(const Point&)>& f) {
			const Point o = f(c), x = f(c + Vector(step, 0.0)), y = f(c + Vector(0.0, step));
			return Matrix(x - o, y - o, o);
		};
		const Matrix before = frame([this](const Point& p) { return CutTool::to_local(p); });
		const Matrix after = frame([&](const Point& p) { return CutTool::to_local(matrix.get_transformed(p)); });
		return before.is_invertible() ? after*before.get_inverted() : Matrix();
	}

	void refresh()
	{
		Renderer_ToolShape::ItemList items;
		const Matrix matrix = get_matrix();
		for (const VectorCut::Points& loop : selection.loops) {
			Renderer_ToolShape::Item item;
			for (const Point& p : loop)
				item.points.push_back(matrix.get_transformed(p));
			item.closed = true;
			items.push_back(item);
		}
		if (drag == SELECT && points.size() > 1) {
			Renderer_ToolShape::Item item;
			item.points = points;
			item.closed = get_mode() != TRIM;
			items.push_back(item);
		}
		get_work_area()->get_renderer_tool_shape()->set(items);
		for (Gtk::Button* button : { &duplicate_button, &delete_button, &delete_outside_button })
			button->set_sensitive(!selection.empty());
	}

	void clear()
	{
		drag = NONE;
		selection = VectorCut::Shape();
		pieces.clear();
		is_cut = false;
		refresh();
	}

	//! Put the artwork inside the selection in its own layers.
	bool cut()
	{
		if (is_cut)
			return true;
		const VectorCut::TargetList targets = get_targets();
		if (!check(targets))
			return false;
		const VectorCut::Result result = VectorCut::cut(canvas_interface(), targets, CutTool::to_local(selection), VectorCut::SPLIT);
		report(result);
		pieces = result.inside;
		is_cut = true;
		return true;
	}

	void on_duplicate()
	{
		if (selection.empty()) {
			canvas_view->get_ui_interface()->warning(_("Select the part to cut first, with the Cutter."));
			return;
		}
		working = true;
		{
			KeepSelected keep(*this);
			Action::PassiveGrouper group(canvas_interface().get_instance().get(), _("Duplicate Artwork"));
			if (is_cut) {
				pieces = VectorCut::duplicate(canvas_interface(), pieces);
			} else if (check(get_targets())) {
				// Copy everything and leave only the part inside. The original is not cut.
				const VectorCut::TargetList copies = VectorCut::duplicate(canvas_interface(), get_targets());
				pieces = VectorCut::cut(canvas_interface(), copies, CutTool::to_local(selection), VectorCut::ERASE_OUTSIDE).inside;
				is_cut = true;
			}
		}
		working = false;
		canvas_view->get_ui_interface()->task(_("Drag to move the copy"));
		refresh();
	}

	void on_delete(VectorCut::Mode mode)
	{
		if (selection.empty()) {
			canvas_view->get_ui_interface()->warning(_("Select the part to cut first, with the Cutter."));
			return;
		}
		working = true;
		{
			KeepSelected keep(*this);
			if (is_cut && mode == VectorCut::ERASE_INSIDE) {
				VectorCut::remove(canvas_interface(), pieces);
			} else {
				const VectorCut::TargetList targets = get_targets();
				if (check(targets))
					report(VectorCut::cut(canvas_interface(), targets, CutTool::to_local(selection), mode));
			}
		}
		working = false;
		if (mode == VectorCut::ERASE_INSIDE)
			clear();
	}

	void finish_selection()
	{
		const Real pixel = screen_pixel()*0.25;
		if (get_mode() == TRIM) {
			VectorCut::Points local;
			for (const Point& p : points)
				local.push_back(CutTool::to_local(p));
			const VectorCut::TargetList targets = get_targets();
			if (points.size() > 1 && check(targets)) {
				KeepSelected keep(*this);
				const VectorCut::Result result = VectorCut::trim(canvas_interface(), targets, local);
				report(result);
				if (!result.changed && !result.animated)
					canvas_view->get_ui_interface()->warning(_("No line to trim here. Cross the part that passes over another line."));
			}
			clear();
			return;
		}
		clear();
		selection = get_mode() == RECTANGLE ? VectorCut::rectangle(start, current, pixel) : VectorCut::lasso(points, pixel);
	}

public:
	explicit StateCutter_Context(CanvasView* canvas_view):
		CutTool(canvas_view, "cutter", _("Cutter Tool"), "tool_cutter_icon"),
		duplicate_button(_("Duplicate")),
		delete_button(_("Delete Inside")),
		delete_outside_button(_("Delete Outside")),
		drag(NONE),
		is_cut(false),
		working(false)
	{
		mode_combo.append(_("Lasso"));
		mode_combo.append(_("Rectangle"));
		mode_combo.append(_("Trim Lines"));
		mode_combo.set_active(std::max(0, std::min(2, int(settings.get_value("cutter.mode", 0.0)))));
		help_label.set_halign(Gtk::ALIGN_START);
		help_label.set_xalign(0.0);
		help_label.set_line_wrap();
		help_label.set_max_width_chars(30);
		auto update = [this]() {
			help_label.set_label(get_mode() == TRIM
				? _("Draw a short line across the end that passes over another line.")
				: _("Draw around a part of the drawing. Then drag it to move, Ctrl+drag to rotate, Alt+drag to scale, or press Delete."));
			clear();
		};
		mode_combo.signal_changed().connect(update);
		duplicate_button.signal_clicked().connect(sigc::mem_fun(*this, &StateCutter_Context::on_duplicate));
		delete_button.signal_clicked().connect(sigc::bind(sigc::mem_fun(*this, &StateCutter_Context::on_delete), VectorCut::ERASE_INSIDE));
		delete_outside_button.signal_clicked().connect(sigc::bind(sigc::mem_fun(*this, &StateCutter_Context::on_delete), VectorCut::ERASE_OUTSIDE));
		// The pieces may be gone after these.
		canvas_interface().get_instance()->signal_undo().connect(sigc::mem_fun(*this, &StateCutter_Context::clear));
		canvas_interface().get_instance()->signal_redo().connect(sigc::mem_fun(*this, &StateCutter_Context::clear));
		add_row(_("Mode:"), mode_combo);
		add_row(help_label);
		add_row(duplicate_button);
		options_grid.attach(delete_button, 0, rows, 1, 1);
		options_grid.attach(delete_outside_button, 1, rows++, 1, 1);
		update();
		show();
	}

	~StateCutter_Context()
	{
		settings.set_value("cutter.mode", double(get_mode()));
	}

	Smach::event_result event_stop_handler(const Smach::event&)
		{ clear(); return Smach::RESULT_ACCEPT; }

	Smach::event_result event_refresh_tool_options(const Smach::event&)
		{ refresh_tool_options(); return Smach::RESULT_ACCEPT; }

	//! Another layer, or undo: the pieces may be gone.
	Smach::event_result event_layer_selection_changed_handler(const Smach::event&)
	{
		if (!working && drag == NONE)
			clear();
		return Smach::RESULT_OK;
	}

	Smach::event_result event_mouse_handler(const Smach::event& x)
	{
		const EventMouse& event(*reinterpret_cast<const EventMouse*>(&x));
		if (event.button != BUTTON_LEFT)
			return Smach::RESULT_OK;
		current = event.pos;
		if (event.key == EVENT_WORKAREA_MOUSE_BUTTON_DOWN) {
			start = event.pos;
			bool inside = false;
			for (const VectorCut::Points& loop : selection.loops)
				for (size_t i = 0, k = loop.size() - 1; i < loop.size(); k = i++)
					if ((loop[i][1] > start[1]) != (loop[k][1] > start[1])
					 && start[0] < loop[i][0] + (loop[k][0] - loop[i][0])*(start[1] - loop[i][1])/(loop[k][1] - loop[i][1]))
						inside = !inside;
			if (inside || (!selection.empty() && (event.modifier & (Gdk::CONTROL_MASK | Gdk::MOD1_MASK)))) {
				drag = event.modifier & Gdk::CONTROL_MASK ? ROTATE : event.modifier & Gdk::MOD1_MASK ? SCALE : MOVE;
			} else {
				clear();
				working = true;
				select_at(event.pos);
				working = false;
				drag = SELECT;
				points.assign(1, event.pos);
			}
		} else if (drag == SELECT) {
			if (get_mode() == RECTANGLE)
				points = { start, Point(current[0], start[1]), current, Point(start[0], current[1]) };
			else if ((current - points.back()).mag() > 2.0*screen_pixel())
				points.push_back(current);
		}

		if (event.key == EVENT_WORKAREA_MOUSE_BUTTON_UP && drag != NONE) {
			if (drag == SELECT) {
				drag = NONE;
				finish_selection();
			} else if ((current - start).mag() > 2.0*screen_pixel()) {
				const Matrix matrix = get_matrix();
				const Matrix local = to_local(matrix);
				working = true;
				{
					KeepSelected keep(*this);
					Action::PassiveGrouper group(canvas_interface().get_instance().get(), _("Move Artwork"));
					if (cut())
						pieces = VectorCut::move(canvas_interface(), pieces, local);
				}
				working = false;
				for (VectorCut::Points& loop : selection.loops)
					for (Point& p : loop)
						p = matrix.get_transformed(p);
			}
			drag = NONE;
		}
		refresh();
		return Smach::RESULT_ACCEPT;
	}

	Smach::event_result event_key_press_handler(const Smach::event& x)
	{
		const EventKeyboard& event(*reinterpret_cast<const EventKeyboard*>(&x));
		switch (event.keyval) {
		case GDK_KEY_Delete:
		case GDK_KEY_KP_Delete:
		case GDK_KEY_BackSpace:
			if (selection.empty())
				return Smach::RESULT_OK;
			on_delete(VectorCut::ERASE_INSIDE);
			return Smach::RESULT_ACCEPT;
		case GDK_KEY_Escape:
			clear();
			return Smach::RESULT_ACCEPT;
		}
		return Smach::RESULT_OK;
	}
};

StateCutter::StateCutter():
	Smach::state<StateCutter_Context>("cutter", N_("Cutter Tool"))
{
	insert(event_def(EVENT_STOP, &StateCutter_Context::event_stop_handler));
	insert(event_def(EVENT_LAYER_SELECTION_CHANGED, &StateCutter_Context::event_layer_selection_changed_handler));
	insert(event_def(EVENT_WORKAREA_MOUSE_BUTTON_DOWN, &StateCutter_Context::event_mouse_handler));
	insert(event_def(EVENT_WORKAREA_MOUSE_BUTTON_DRAG, &StateCutter_Context::event_mouse_handler));
	insert(event_def(EVENT_WORKAREA_MOUSE_BUTTON_UP, &StateCutter_Context::event_mouse_handler));
	insert(event_def(EVENT_WORKAREA_KEY_DOWN, &StateCutter_Context::event_key_press_handler));
	insert(event_def(EVENT_REFRESH_TOOL_OPTIONS, &StateCutter_Context::event_refresh_tool_options));
}

void*
StateCutter::enter_state(studio::CanvasView* machine_context) const
{
	return new StateCutter_Context(machine_context);
}
