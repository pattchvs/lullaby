/* === L U L L A B Y ======================================================= */
/*!	\file workarearenderer/renderer_motionpath.cpp
**	\brief Motion path of the selected layer on the stage (T8.2)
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

#include "renderer_motionpath.h"

#include <algorithm>
#include <cmath>

#include <gdk/gdkkeysyms.h>
#include <gtkmm/box.h>
#include <gtkmm/modelbutton.h>

#include <gui/canvasview.h>
#include <gui/exception_guard.h>
#include <gui/localization.h>
#include <gui/workarea.h>

#include <synfigapp/instance.h>
#include <synfigapp/motionpath.h>
#include <synfigapp/motionspline.h>

#endif

using namespace synfig;
using namespace studio;
using synfigapp::ValueDesc;

namespace {
const double key_radius = 4.0;
const double hit_radius = 8.0;
const double drag_threshold = 3.0;
//! Longer paths are drawn with fewer points
const int max_points = 2000;
}

Renderer_MotionPath::Renderer_MotionPath():
	dragging_(false),
	moved_(false),
	drag_point_(-1)
{ }

bool
Renderer_MotionPath::get_enabled_vfunc() const
{
	return get_work_area() && get_work_area()->get_show_motion_path();
}

ValueDesc
Renderer_MotionPath::get_path() const
{
	const etl::loose_handle<CanvasView> canvas_view = get_work_area()->get_canvas_view();
	if (!canvas_view)
		return ValueDesc();
	const synfigapp::SelectionManager::LayerList layers = canvas_view->get_selection_manager()->get_selected_layers();
	return layers.empty() ? ValueDesc() : synfigapp::MotionPath::position_value(layers.front());
}

Point
Renderer_MotionPath::to_screen(const Vector& position) const
{
	return comp_to_screen_coords(get_work_area()->get_selected_parent_transform_stack().perform(position));
}

Vector
Renderer_MotionPath::to_position(const Point& pos) const
{
	return get_work_area()->get_selected_parent_transform_stack().unperform(screen_to_comp_coords(pos));
}

int
Renderer_MotionPath::find_control_point(const ValueDesc& path, const Point& pos) const
{
	int found = -1;
	double best = hit_radius;
	for (const std::pair<int, Vector>& point : synfigapp::MotionSpline::control_points(path.get_value_node())) {
		const double distance = (to_screen(point.second) - pos).mag();
		if (distance < best) {
			best = distance;
			found = point.first;
		}
	}
	return found;
}

std::vector<Point>
Renderer_MotionPath::screen_points(const ValueDesc& path, int& step) const
{
	std::vector<Point> points;
	const std::vector<Time> keys = synfigapp::MotionPath::keys(path);
	const float fps = get_work_area()->get_canvas_view()->get_canvas()->rend_desc().get_frame_rate();
	if (keys.empty() || fps <= 0)
		return points;
	const int first = (int)std::round(keys.front() * fps), last = (int)std::round(keys.back() * fps);
	step = std::max(1, (last - first + max_points - 1) / max_points);
	for (int frame = first; frame < last; frame += step)
		points.push_back(to_screen(synfigapp::MotionPath::position(path, Time(frame) / fps)));
	points.push_back(to_screen(synfigapp::MotionPath::position(path, keys.back())));
	return points;
}

bool
Renderer_MotionPath::is_on_path(const ValueDesc& path, const Point& pos) const
{
	int step = 1;
	const std::vector<Point> points = screen_points(path, step);
	for (size_t i = 1; i < points.size(); ++i) {
		const Vector line = points[i] - points[i - 1];
		const double length = line.mag_squared();
		const double at = length > 0 ? std::max(0.0, std::min(1.0, (pos - points[i - 1])*line/length)) : 0;
		if ((points[i - 1] + line*at - pos).mag() < hit_radius)
			return true;
	}
	return false;
}

bool
Renderer_MotionPath::find_key(const ValueDesc& path, const Point& pos, Time& time) const
{
	const Time now = get_work_area()->get_canvas_view()->get_time();
	double best = hit_radius;
	for (const Time& key : synfigapp::MotionPath::keys(path)) {
		const double distance = (to_screen(synfigapp::MotionPath::position(path, key)) - pos).mag();
		if (distance > best)
			continue;
		if (key.is_equal(now))
			return false;
		best = distance;
		time = key;
	}
	return best < hit_radius;
}

void
Renderer_MotionPath::render_vfunc(const Glib::RefPtr<Gdk::Window>& drawable, const Gdk::Rectangle& /*expose_area*/)
{
	if (!get_enabled_vfunc())
		return;
	const ValueDesc path = get_path();
	if (!path.is_valid())
		return;
	const std::vector<Time> keys = synfigapp::MotionPath::keys(path);
	int step = 1;
	const std::vector<Point> points = screen_points(path, step);
	if (points.empty())
		return;

	Cairo::RefPtr<Cairo::Context> cr = drawable->create_cairo_context();
	cr->save();
	cr->set_line_join(Cairo::LINE_JOIN_ROUND);
	// A dark line under a light one shows over any drawing
	for (int pass = 0; pass < 2; ++pass) {
		for (const Point& point : points)
			cr->line_to(point[0], point[1]);
		cr->set_line_width(pass ? 1.2 : 3.0);
		if (pass)
			cr->set_source_rgb(0.45, 0.65, 0.70); // brand blue
		else
			cr->set_source_rgba(0.12, 0.23, 0.26, 0.6); // ink
		cr->stroke();
	}

	// One dot per frame: their distance is the speed
	if (step == 1)
		for (const Point& point : points) {
			cr->arc(point[0], point[1], 1.8, 0, 6.2832);
			cr->set_source_rgb(1.0, 0.97, 0.93); // cream
			cr->fill_preserve();
			cr->set_source_rgb(0.12, 0.23, 0.26);
			cr->set_line_width(0.6);
			cr->stroke();
		}

	for (const std::pair<int, Vector>& control : synfigapp::MotionSpline::control_points(path.get_value_node())) {
		Point point = to_screen(control.second);
		if (dragging_ && moved_ && control.first == drag_point_)
			point += pointer_ - press_;
		cr->arc(point[0], point[1], key_radius, 0, 6.2832);
		cr->set_source_rgb(0.45, 0.65, 0.70);
		cr->fill_preserve();
		cr->set_source_rgb(0.12, 0.23, 0.26);
		cr->set_line_width(1.2);
		cr->stroke();
	}

	const Time now = get_work_area()->get_canvas_view()->get_time();
	for (const Time& key : keys) {
		const bool dragged = dragging_ && moved_ && drag_point_ < 0 && key.is_equal(drag_time_);
		const Point point = to_screen(synfigapp::MotionPath::position(path, key));
		const Point shown = dragged ? point + (pointer_ - press_) : point;
		if (dragged) {
			cr->move_to(point[0], point[1]);
			cr->line_to(shown[0], shown[1]);
			cr->set_source_rgb(0.90, 0.59, 0.77);
			cr->set_line_width(1.0);
			cr->stroke();
		}
		cr->rectangle(shown[0] - key_radius, shown[1] - key_radius, 2 * key_radius, 2 * key_radius);
		if (key.is_equal(now))
			cr->set_source_rgb(1.0, 0.97, 0.93);
		else
			cr->set_source_rgb(0.90, 0.59, 0.77); // brand pink
		cr->fill_preserve();
		cr->set_source_rgb(0.12, 0.23, 0.26);
		cr->set_line_width(1.2);
		cr->stroke();
	}
	cr->restore();
}

void
Renderer_MotionPath::open_menu(const Point& pos, const MenuItems& items)
{
	menu_.reset(new Gtk::Popover(*get_work_area()->get_drawing_area()));
	menu_->set_pointing_to(Gdk::Rectangle((int)pos[0], (int)pos[1], 1, 1));
	Gtk::Box* box = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL));
	box->set_border_width(6);
	for (const auto& item : items) {
		Gtk::ModelButton* button = Gtk::manage(new Gtk::ModelButton());
		button->property_text() = item.first;
		button->signal_clicked().connect(item.second);
		box->pack_start(*button, false, false, 0);
	}
	menu_->add(*box);
	box->show_all();
	menu_->popup();
}

void
Renderer_MotionPath::open_key_menu(const ValueDesc& path, const Time& time, const Point& pos)
{
	const etl::handle<synfigapp::CanvasInterface> ci = get_work_area()->get_canvas_view()->canvas_interface();
	auto handle = [ci, path, time](synfigapp::WaypointEase::HandleMode mode) {
		return [ci, path, time, mode]() { synfigapp::MotionPath::set_handle_mode(ci, path, time, mode); };
	};
	open_menu(pos, {
		{ _("Linear Motion"), handle(synfigapp::WaypointEase::HANDLE_STRAIGHT) },
		{ _("Corner"), handle(synfigapp::WaypointEase::HANDLE_CORNER) },
		{ _("Smooth"), handle(synfigapp::WaypointEase::HANDLE_SMOOTH) },
		{ _("Remove Keyframe"), [ci, path, time]() { synfigapp::MotionPath::remove_key(ci, path, time); } },
	});
}

void
Renderer_MotionPath::open_control_point_menu(const ValueDesc& path, int index, const Point& pos)
{
	const etl::handle<synfigapp::CanvasInterface> ci = get_work_area()->get_canvas_view()->canvas_interface();
	auto handle = [ci, path, index](synfigapp::WaypointEase::HandleMode mode) {
		return [ci, path, index, mode]() { synfigapp::MotionSpline::set_point_mode(ci, path, index, mode); };
	};
	open_menu(pos, {
		{ _("Corner"), handle(synfigapp::WaypointEase::HANDLE_CORNER) },
		{ _("Smooth"), handle(synfigapp::WaypointEase::HANDLE_SMOOTH) },
		{ _("Remove Control Point"), [ci, path, index]() { synfigapp::MotionSpline::remove_point(ci, path, index); } },
	});
}

void
Renderer_MotionPath::open_path_menu(const ValueDesc& path, const Point& pos)
{
	const etl::handle<synfigapp::CanvasInterface> ci = get_work_area()->get_canvas_view()->canvas_interface();
	const Vector position = to_position(pos);
	open_menu(pos, { { _("Add Control Point"), [ci, path, position]() {
		synfigapp::Action::PassiveGrouper group(ci->get_instance().get(), _("Add Control Point"));
		if (synfigapp::MotionSpline::is_spline(path.get_value_node()) || synfigapp::MotionSpline::convert(ci, path))
			synfigapp::MotionSpline::add_point(ci, path, position);
		else
			ci->get_ui_interface()->error(_("Control points need a position with X and Y together and at least two keyframes."));
	} } });
}

bool
Renderer_MotionPath::event_vfunc(GdkEvent* event)
{
	SYNFIG_EXCEPTION_GUARD_BEGIN()

	WorkArea* work_area = get_work_area();
	switch (event->type) {
	case GDK_BUTTON_PRESS: {
		const Point pos(event->button.x, event->button.y);
		const ValueDesc path = get_path();
		if ((event->button.button != 1 && event->button.button != 3) || !path.is_valid())
			return false;
		const bool menu = event->button.button == 3;
		Time time;
		drag_point_ = -1;
		if (find_key(path, pos, time)) {
			if (menu)
				open_key_menu(path, time, pos);
		} else if ((drag_point_ = find_control_point(path, pos)) >= 0) {
			if (menu)
				open_control_point_menu(path, drag_point_, pos);
		} else if (menu && is_on_path(path, pos)) {
			open_path_menu(path, pos);
		} else {
			return false;
		}
		if (menu)
			return true;
		dragging_ = true;
		moved_ = false;
		drag_time_ = time;
		press_ = pointer_ = pos;
		return true;
	}
	case GDK_MOTION_NOTIFY:
		if (!dragging_)
			return false;
		pointer_ = Point(event->motion.x, event->motion.y);
		if ((pointer_ - press_).mag() >= drag_threshold)
			moved_ = true;
		work_area->queue_draw();
		return true;
	case GDK_BUTTON_RELEASE: {
		if (!dragging_ || event->button.button != 1)
			return false;
		dragging_ = false;
		const etl::handle<synfigapp::CanvasInterface> ci = work_area->get_canvas_view()->canvas_interface();
		const ValueDesc path = get_path();
		if (drag_point_ >= 0) {
			// The scene may have changed during the drag
			for (const std::pair<int, Vector>& control : path.is_valid() ? synfigapp::MotionSpline::control_points(path.get_value_node()) : std::vector<std::pair<int, Vector>>())
				if (moved_ && control.first == drag_point_) {
					synfigapp::MotionSpline::move_point(ci, path, drag_point_, to_position(to_screen(control.second) + Point(event->button.x, event->button.y) - press_));
					break;
				}
		} else if (!moved_) {
			ci->set_time(drag_time_);
		} else if (path.is_valid()) {
			const Point target = to_screen(synfigapp::MotionPath::position(path, drag_time_)) + Point(event->button.x, event->button.y) - press_;
			synfigapp::MotionPath::move_key(ci, path, drag_time_, to_position(target));
		}
		work_area->queue_draw();
		return true;
	}
	case GDK_KEY_PRESS:
		if (!dragging_ || event->key.keyval != GDK_KEY_Escape)
			return false;
		dragging_ = false;
		work_area->queue_draw();
		return true;
	default:
		return false;
	}

	SYNFIG_EXCEPTION_GUARD_END_BOOL(false)
}
