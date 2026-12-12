/* === L U L L A B Y ======================================================= */
/*!	\file docks/dock_coordinates.cpp
**	\brief Coordinates panel: the keyframe of the current frame, always at hand (T8.2)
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

#include <gui/docks/dock_coordinates.h>

#include <glibmm/main.h>
#include <gtkmm/treeview.h>

#include <gui/canvasview.h>
#include <gui/localization.h>
#include <gui/trees/layerparamtreestore.h>
#include <gui/trees/layertree.h>
#include <gui/widgets/widget_waypoint.h>

#include <synfigapp/action.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/motionpath.h>
#include <synfigapp/motionspline.h>
#include <synfigapp/settings.h>

#endif

using namespace synfig;
using namespace studio;
using synfigapp::ValueDesc;

static bool
same_key(const Waypoint& a, const Waypoint& b)
{
	return a.get_time().is_equal(b.get_time())
		&& a.is_static() == b.is_static()
		&& (!a.is_static() || a.get_value() == b.get_value())
		&& a.get_before() == b.get_before()
		&& a.get_after() == b.get_after()
		&& a.get_tension() == b.get_tension()
		&& a.get_continuity() == b.get_continuity()
		&& a.get_bias() == b.get_bias()
		&& a.get_temporal_tension() == b.get_temporal_tension()
		&& a.get_temporal_tension_in() == b.get_temporal_tension_in();
}

static const char* auto_apply_setting = "coordinates.auto_apply";

Dock_Coordinates::Dock_Coordinates():
	Dock_CanvasSpecific("coordinates", _("Coordinates"), "type_vector_icon"),
	box_(Gtk::ORIENTATION_VERTICAL, 6),
	previous_(_("Previous")),
	next_(_("Next")),
	add_(_("Add")),
	remove_(_("Remove")),
	apply_(_("Apply")),
	auto_apply_(_("Auto-apply")),
	key_(ValueBase(), 0),
	loaded_(ValueBase(), 0)
{
	title_.set_ellipsize(Pango::ELLIPSIZE_END);
	title_.set_halign(Gtk::ALIGN_START);
	box_.set_border_width(6);
	box_.pack_start(title_, false, false, 0);

	Gtk::Box* key_bar = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 6));
	for (Gtk::Button* button : { &previous_, &next_, &add_, &remove_ })
		key_bar->pack_start(*button, false, false, 0);
	box_.pack_start(*key_bar, false, false, 0);

	Gtk::Box* apply_bar = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 6));
	apply_bar->pack_start(auto_apply_, false, false, 0);
	apply_bar->pack_end(apply_, false, false, 0);
	box_.pack_end(*apply_bar, false, false, 0);

	previous_.set_tooltip_text(_("Go to the previous keyframe"));
	next_.set_tooltip_text(_("Go to the next keyframe"));
	add_.set_tooltip_text(_("Add a keyframe at the current frame"));
	remove_.set_tooltip_text(_("Remove this keyframe"));
	auto_apply_.set_tooltip_text(_("Change the scene at each edit. When off, the edits wait for Apply."));
	auto_apply_.set_active(synfigapp::Main::settings().get_value(auto_apply_setting, true));

	previous_.signal_clicked().connect([this]() { seek_key(false); });
	next_.signal_clicked().connect([this]() { seek_key(true); });
	add_.signal_clicked().connect([this]() { add_key(); });
	remove_.signal_clicked().connect([this]() { remove_key(); });
	apply_.signal_clicked().connect([this]() { apply(); });
	auto_apply_.signal_toggled().connect([this]() {
		synfigapp::Main::settings().set_value(auto_apply_setting, auto_apply_.get_active());
		if (auto_apply_.get_active() && is_edited())
			apply();
		update_buttons();
	});
}

Dock_Coordinates::~Dock_Coordinates()
{
	// A field that loses the focus while it goes away is not an edit
	loading_ = true;
	for (sigc::connection& connection : connections_)
		connection.disconnect();
	node_connection_.disconnect();
	refresh_connection_.disconnect();
}

void
Dock_Coordinates::init_canvas_view_vfunc(CanvasView::LooseHandle /*canvas_view*/)
{ }

void
Dock_Coordinates::changed_canvas_view_vfunc(CanvasView::LooseHandle canvas_view)
{
	// A field that loses the focus while it goes away is not an edit
	loading_ = true;
	for (sigc::connection& connection : connections_)
		connection.disconnect();
	connections_.clear();
	node_connection_.disconnect();
	refresh_connection_.disconnect();
	reset_container();
	if (form_)
		box_.remove(*form_);
	form_.reset();
	value_desc_ = ValueDesc();
	node_.reset();
	has_key_ = loading_ = false;

	if (!canvas_view)
		return;

	form_.reset(new Widget_Waypoint(canvas_view->get_canvas()));
	form_->signal_changed().connect(sigc::mem_fun(*this, &Dock_Coordinates::on_form_changed));
	box_.pack_start(*form_, false, false, 0);
	form_->show();

	if (Gtk::TreeView* params = dynamic_cast<Gtk::TreeView*>(canvas_view->get_ext_widget("params")))
		connections_.push_back(params->get_selection()->signal_changed().connect(sigc::mem_fun(*this, &Dock_Coordinates::queue_refresh)));
	if (studio::LayerTree* layers = dynamic_cast<studio::LayerTree*>(canvas_view->get_ext_widget("layers_cmp")))
		connections_.push_back(layers->get_selection()->signal_changed().connect(sigc::mem_fun(*this, &Dock_Coordinates::queue_refresh)));
	connections_.push_back(canvas_view->canvas_interface()->signal_time_changed().connect(sigc::mem_fun(*this, &Dock_Coordinates::queue_refresh)));
	// A value that starts or stops its animation
	connections_.push_back(canvas_view->canvas_interface()->signal_value_node_replaced().connect(sigc::hide(sigc::hide(sigc::mem_fun(*this, &Dock_Coordinates::queue_refresh)))));

	add(box_);
	box_.show_all();
	refresh();
}

void
Dock_Coordinates::queue_refresh()
{
	// Many signals can come from one edit
	if (!refresh_connection_.connected())
		refresh_connection_ = Glib::signal_idle().connect([this]() { refresh(); return false; });
}

void
Dock_Coordinates::find_value()
{
	ValueDesc found;
	const CanvasView::LooseHandle canvas_view = get_canvas_view();
	if (Gtk::TreeView* params = dynamic_cast<Gtk::TreeView*>(canvas_view->get_ext_widget("params"))) {
		const LayerParamTreeStore::Model model;
		for (const Gtk::TreePath& path : params->get_selection()->get_selected_rows()) {
			const ValueDesc value = (*params->get_model()->get_iter(path))[model.value_desc];
			if (value.is_value_node() && ValueNode_Animated::Handle::cast_dynamic(value.get_value_node())) {
				found = value;
				break;
			}
		}
	}
	if (!found.is_valid()) {
		const synfigapp::SelectionManager::LayerList layers = canvas_view->get_selection_manager()->get_selected_layers();
		if (!layers.empty())
			found = synfigapp::MotionPath::position_value(layers.front());
		// On a path with control points, the keys are in the place along the path
		if (found.is_valid() && synfigapp::MotionSpline::is_spline(found.get_value_node())) {
			const LinkableValueNode::Handle spline = LinkableValueNode::Handle::cast_dynamic(found.get_value_node());
			found = ValueDesc(spline, spline->get_link_index_from_name("amount"), found);
		}
	}

	const ValueNode_Animated::Handle node = found.is_valid() ? ValueNode_Animated::Handle::cast_dynamic(found.get_value_node()) : ValueNode_Animated::Handle();
	value_desc_ = node ? found : ValueDesc();
	if (node == node_)
		return;
	node_ = node;
	has_key_ = false;
	node_connection_.disconnect();
	if (node_)
		node_connection_ = node_->signal_changed().connect(sigc::mem_fun(*this, &Dock_Coordinates::queue_refresh));
}

void
Dock_Coordinates::refresh()
{
	if (!get_canvas_view() || !form_)
		return;
	find_value();

	const Waypoint* found = nullptr;
	if (node_)
		for (const Waypoint& w : node_->waypoint_list())
			if (w.get_time().is_equal(get_canvas_view()->get_time()))
				found = &w;

	// Nothing to load when the form already shows this keyframe: the user may be typing in the next field.
	// Edits that wait for Apply stay too.
	const bool keep = found && has_key_ && found->get_uid() == key_.get_uid() && (is_edited() || same_key(*found, key_));
	has_key_ = found;
	if (found)
		key_ = *found;
	if (found && !keep) {
		loading_ = true;
		form_->set_valuedesc(value_desc_);
		form_->set_waypoint(key_);
		loaded_ = form_->get_waypoint();
		loading_ = false;
	}

	title_.set_text(!node_ ? _("Select a layer or a parameter with keyframes") : value_desc_.get_description(false));
	form_->set_sensitive(has_key_);
	update_buttons();
}

void
Dock_Coordinates::update_buttons()
{
	previous_.set_sensitive((bool)node_);
	next_.set_sensitive((bool)node_);
	add_.set_sensitive(node_ && !has_key_);
	// An animated value without waypoints has no value
	remove_.set_sensitive(has_key_ && node_->waypoint_list().size() > 1);
	apply_.set_sensitive(has_key_ && !auto_apply_.get_active());
}

bool
Dock_Coordinates::is_edited() const
{
	return has_key_ && form_ && !same_key(form_->get_waypoint(), loaded_);
}

void
Dock_Coordinates::on_form_changed()
{
	if (!loading_ && auto_apply_.get_active())
		apply();
}

void
Dock_Coordinates::apply()
{
	if (!node_ || !is_edited())
		return;
	Waypoint waypoint = form_->get_waypoint();
	const Waypoint shown = waypoint;
	// The fields round: a value that was not edited stays exact
	if (waypoint.is_static() && waypoint.get_value() == loaded_.get_value())
		waypoint.set_value(key_.get_value());
	const etl::handle<synfigapp::CanvasInterface> ci = get_canvas_interface();
	// Two keyframes cannot share a frame
	for (const Waypoint& other : node_->waypoint_list())
		if (other.get_uid() != key_.get_uid() && other.get_time().is_equal(waypoint.get_time())) {
			if (auto_apply_.get_active())
				has_key_ = false; // back to the keyframe of the scene
			queue_refresh();
			ci->get_ui_interface()->error(_("There is another keyframe at that time."));
			return;
		}

	synfigapp::Action::Handle action = synfigapp::Action::create("WaypointSet");
	action->set_param("canvas", ci->get_canvas());
	action->set_param("canvas_interface", ci);
	action->set_param("value_node", ValueNode::Handle(node_));
	action->set_param("waypoint", waypoint);
	const bool moved = !waypoint.get_time().is_equal(key_.get_time());
	if (action->is_ready() && ci->get_instance()->perform_action(action)) {
		key_ = waypoint;
		loaded_ = shown;
		if (moved)
			ci->set_time(waypoint.get_time()); // stay on the keyframe
	} else {
		has_key_ = false;
	}
	queue_refresh();
}

void
Dock_Coordinates::add_key()
{
	if (!node_ || has_key_)
		return;
	const etl::handle<synfigapp::CanvasInterface> ci = get_canvas_interface();
	synfigapp::Action::Handle action = synfigapp::Action::create("WaypointAdd");
	action->set_param("canvas", ci->get_canvas());
	action->set_param("canvas_interface", ci);
	action->set_param("value_node", ValueNode::Handle(node_));
	action->set_param("time", ci->get_time());
	if (action->is_ready())
		ci->get_instance()->perform_action(action);
	queue_refresh();
}

void
Dock_Coordinates::remove_key()
{
	if (!node_ || !has_key_ || node_->waypoint_list().size() < 2)
		return;
	const etl::handle<synfigapp::CanvasInterface> ci = get_canvas_interface();
	synfigapp::Action::Handle action = synfigapp::Action::create("WaypointRemove");
	action->set_param("canvas", ci->get_canvas());
	action->set_param("canvas_interface", ci);
	action->set_param("value_node", ValueNode::Handle(node_));
	action->set_param("waypoint", key_);
	if (action->is_ready())
		ci->get_instance()->perform_action(action);
	queue_refresh();
}

void
Dock_Coordinates::seek_key(bool next)
{
	if (!node_)
		return;
	const Time now = get_canvas_interface()->get_time();
	Time target = now;
	for (const Waypoint& w : node_->waypoint_list()) {
		const Time& t = w.get_time();
		if (t.is_equal(now) || (t > now) != next)
			continue;
		if (target.is_equal(now) || (next ? t < target : t > target))
			target = t;
	}
	if (!target.is_equal(now))
		get_canvas_interface()->set_time(target);
}
