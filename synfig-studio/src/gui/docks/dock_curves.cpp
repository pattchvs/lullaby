/* === S Y N F I G ========================================================= */
/*!	\file dock_curves.cpp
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

#include "dock_curves.h"

#include <gtkmm/checkbutton.h>
#include <gtkmm/label.h>
#include <gtkmm/menubutton.h>
#include <gtkmm/popover.h>
#include <gtkmm/separator.h>

#include <gui/canvasview.h>
#include <gui/localization.h>
#include <gui/trees/layerparamtreestore.h>
#include <gui/widgets/widget_curves.h>

#include <synfigapp/layerkeys.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#endif

/* === U S I N G =========================================================== */

using namespace synfig;
using namespace studio;

/* === M A C R O S ========================================================= */

/* === G L O B A L S ======================================================= */

/* === P R O C E D U R E S ================================================= */

/* === M E T H O D S ======================================================= */

Dock_Curves::Dock_Curves():
	Dock_CanvasSpecific("curves",_("Graphs"),"graphs_icon"),
	table_(),
	last_widget_curves_()
{
	vscrollbar_.set_orientation(Gtk::ORIENTATION_VERTICAL);

	const std::pair<Widget_Curves::ViewOption, const char*> options[] = {
		{ Widget_Curves::SHOW_MOTION,        N_("Motion") },
		{ Widget_Curves::SHOW_ROTATION,      N_("Rotation") },
		{ Widget_Curves::SHOW_SCALE,         N_("Scale") },
		{ Widget_Curves::SHOW_SKEW,          N_("Skew") },
		{ Widget_Curves::SHOW_VELOCITY,      N_("Velocity") },
		{ Widget_Curves::SHOW_GRID,          N_("Grid") },
		{ Widget_Curves::SHOW_CURRENT_FRAME, N_("Current Frame") },
	};
	Gtk::Box* view_box = manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 6));
	view_box->set_border_width(12);
	for (const auto& option : options) {
		Gtk::CheckButton* button = manage(new Gtk::CheckButton(_(option.second)));
		const Widget_Curves::ViewOption id = option.first;
		button->signal_toggled().connect([this, button, id]() {
			if (!updating_view_bar_ && last_widget_curves_)
				last_widget_curves_->set_view_option(id, button->get_active());
		});
		view_box->pack_start(*button, false, false, 0);
		view_buttons_.push_back({ id, button });
	}
	Gtk::CheckButton* constant_z = manage(new Gtk::CheckButton(_("Constant Z")));
	constant_z->set_tooltip_text(_("New keyframes of Z Depth hold their value until the next one, so layers change order at once."));
	constant_z->signal_toggled().connect([constant_z]() {
		synfigapp::Main::settings().set_value("pref.constant_z", constant_z->get_active());
	});
	// The preference can also change in the Preferences window
	view_box->signal_map().connect([constant_z]() { constant_z->set_active(synfigapp::Main::get_constant_z()); });
	view_box->pack_start(*manage(new Gtk::Separator(Gtk::ORIENTATION_HORIZONTAL)), false, false, 0);
	view_box->pack_start(*constant_z, false, false, 0);
	view_box->pack_start(*manage(new Gtk::Separator(Gtk::ORIENTATION_HORIZONTAL)), false, false, 0);
	Gtk::CheckButton* auto_load = manage(new Gtk::CheckButton(_("Auto Load Selection")));
	auto_load->set_tooltip_text(_("Show the parameters selected in the Parameters panel. When off, the graphs stay until you load others."));
	auto_load->set_active(auto_load_);
	auto_load->signal_toggled().connect([this, auto_load]() {
		auto_load_ = auto_load->get_active();
		if (auto_load_)
			edit_shown(LOAD_SELECTION);
		for (Gtk::Widget* widget : selection_buttons_)
			widget->set_sensitive(!auto_load_);
	});
	view_box->pack_start(*auto_load, false, false, 0);
	const std::pair<SelectionEdit, const char*> edits[] = {
		{ LOAD_SELECTION,   N_("Load Selection") },
		{ ADD_SELECTION,    N_("Add Selection") },
		{ REMOVE_SELECTION, N_("Remove Selection") },
	};
	for (const auto& item : edits) {
		Gtk::Button* button = manage(new Gtk::Button(_(item.second)));
		const SelectionEdit edit = item.first;
		button->signal_clicked().connect([this, edit]() { edit_shown(edit); });
		button->set_sensitive(!auto_load_);
		view_box->pack_start(*button, false, false, 0);
		selection_buttons_.push_back(button);
	}
	view_box->show_all();
	Gtk::Popover* view_popover = manage(new Gtk::Popover());
	view_popover->add(*view_box);
	Gtk::MenuButton* view_button = manage(new Gtk::MenuButton());
	view_button->set_label(_("View"));
	view_button->set_tooltip_text(_("What the graphs show"));
	view_button->set_relief(Gtk::RELIEF_NONE);
	view_button->set_focus_on_click(false);
	view_button->set_popover(*view_popover);
	view_bar_.pack_start(*view_button, false, false, 0);

	// What acts on the selected points
	view_bar_.pack_start(*manage(new Gtk::Separator(Gtk::ORIENTATION_VERTICAL)), false, false, 6);
	const struct { synfigapp::WaypointEase::HandleMode mode; const char* label; const char* tooltip; } modes[] = {
		{ synfigapp::WaypointEase::HANDLE_STRAIGHT, N_("Straight"), N_("Straight lines to and from the selected keyframes") },
		{ synfigapp::WaypointEase::HANDLE_CORNER,   N_("Corner"),   N_("Curves that may change direction at the selected keyframes") },
		{ synfigapp::WaypointEase::HANDLE_SMOOTH,   N_("Smooth"),   N_("Curves that keep their direction at the selected keyframes") },
	};
	for (const auto& item : modes) {
		Gtk::Button* button = manage(new Gtk::Button(_(item.label)));
		button->set_relief(Gtk::RELIEF_NONE);
		button->set_focus_on_click(false);
		button->set_tooltip_text(_(item.tooltip));
		const synfigapp::WaypointEase::HandleMode mode = item.mode;
		button->signal_clicked().connect([this, mode]() {
			if (last_widget_curves_)
				last_widget_curves_->set_handle_mode(mode);
		});
		view_bar_.pack_start(*button, false, false, 0);
		point_widgets_.push_back(button);
	}
	const struct { synfigapp::WaypointEase::Side side; Gtk::SpinButton& spin; const char* label; const char* tooltip; } eases[] = {
		{ synfigapp::WaypointEase::EASE_IN,  ease_in_,  N_("Ease in"), N_("How many frames the ease into the selected keyframes lasts") },
		{ synfigapp::WaypointEase::EASE_OUT, ease_out_, N_("Ease out"), N_("How many frames the ease out of the selected keyframes lasts") },
	};
	for (const auto& item : eases) {
		Gtk::SpinButton& spin = item.spin;
		spin.set_range(0, 100000);
		spin.set_increments(1, 5);
		spin.set_digits(1);
		spin.set_width_chars(5);
		spin.set_tooltip_text(_(item.tooltip));
		const synfigapp::WaypointEase::Side side = item.side;
		spin.signal_value_changed().connect([this, &spin, side]() {
			if (!updating_view_bar_ && last_widget_curves_)
				last_widget_curves_->set_selected_ease(side, spin.get_value());
		});
		view_bar_.pack_start(*manage(new Gtk::Label(_(item.label))), false, false, 6);
		view_bar_.pack_start(spin, false, false, 0);
		point_widgets_.push_back(&spin);
	}

	// The bar may be wider than the panel
	view_scroll_.set_policy(Gtk::POLICY_EXTERNAL, Gtk::POLICY_NEVER);
	view_scroll_.add(view_bar_);
	update_ease();
}

void
Dock_Curves::update_ease()
{
	Real ease_in = 0, ease_out = 0;
	const bool selected = last_widget_curves_ && last_widget_curves_->get_selected_ease(ease_in, ease_out);
	const bool was_updating = updating_view_bar_;
	updating_view_bar_ = true;
	ease_in_.set_value(ease_in);
	ease_out_.set_value(ease_out);
	for (Gtk::Widget* widget : point_widgets_)
		widget->set_sensitive(selected);
	updating_view_bar_ = was_updating;
}

Dock_Curves::~Dock_Curves()
{
	if (table_) delete table_;
}

static std::list< std::pair<std::string, synfigapp::ValueDesc> >
selected_params(Gtk::TreeView* param_tree_view)
{
	LayerParamTreeStore::Model param_model;
	std::list< std::pair<std::string, synfigapp::ValueDesc> > value_descs;

	auto path_list = param_tree_view->get_selection()->get_selected_rows();
	auto model = param_tree_view->get_model();
	for (const auto& path_it : path_list) {
		auto iter = model->get_iter(path_it);
		std::string name;

		{
			auto iter2 = iter;
			while (iter2) {
				std::string current_label = (*iter2)[param_model.label].operator Glib::ustring();
				name = current_label + ":" + name;
				iter2 = iter2->parent();
			}
			name.pop_back();
		}

		value_descs.push_back( std::pair<std::string, synfigapp::ValueDesc> (name, (*iter)[param_model.value_desc]));
	}
	return value_descs;
}

Dock_Curves::ValueList
Dock_Curves::get_selected_params()
{
	const CanvasView::LooseHandle canvas_view = get_canvas_view();
	Gtk::TreeView* params = canvas_view ? dynamic_cast<Gtk::TreeView*>(canvas_view->get_ext_widget("params")) : nullptr;
	return params ? selected_params(params) : ValueList();
}

void
Dock_Curves::edit_shown(SelectionEdit edit)
{
	if (!last_widget_curves_)
		return;
	const ValueList selected = get_selected_params();
	if (selected.empty() && get_canvas_view()) {
		get_canvas_view()->get_ui_interface()->warning(_("Select a value in the Parameters panel first."));
		return;
	}
	ValueList shown;
	if (edit != LOAD_SELECTION)
		shown = last_widget_curves_->get_value_descs();
	for (const auto& item : selected) {
		// Added again, a value moves to the end
		shown.remove_if([&item](const ValueList::value_type& other) { return other.second == item.second; });
		if (edit != REMOVE_SELECTION)
			shown.push_back(item);
	}
	last_widget_curves_->set_value_descs(get_canvas_interface(), shown);
	last_widget_curves_->refresh();
}

// "Origin", or "Angle" for a part of a converted value: the layer name comes before it
static std::string
curve_name(const synfigapp::ValueDesc& value_desc)
{
	if (value_desc.parent_is_layer())
		return value_desc.get_layer()->get_param_local_name(value_desc.get_param_name());
	if (value_desc.parent_is_linkable_value_node()) {
		synfig::LinkableValueNode::Handle parent = synfig::LinkableValueNode::Handle::cast_dynamic(value_desc.get_parent_value_node());
		if (parent)
			return parent->link_local_name(value_desc.get_index());
	}
	return value_desc.get_description(false);
}

// With no value picked in the Parameters panel, the curves of the selected layers, like the
// Function View of Harmony: the Animation mode shows no Parameters panel.
static std::list< std::pair<std::string, synfigapp::ValueDesc> >
shown_params(CanvasView::LooseHandle canvas_view, Gtk::TreeView* param_tree_view)
{
	std::list< std::pair<std::string, synfigapp::ValueDesc> > value_descs = selected_params(param_tree_view);
	if (!value_descs.empty() || !canvas_view)
		return value_descs;
	for (const synfig::Layer::Handle& layer : canvas_view->get_selection_manager()->get_selected_layers())
		for (const synfigapp::ValueDesc& value_desc : synfigapp::LayerKeys::animated_values(layer))
			value_descs.push_back(std::make_pair(layer->get_non_empty_description() + ":" + curve_name(value_desc), value_desc));
	return value_descs;
}

void
Dock_Curves::on_param_selection_changed(Gtk::TreeView* param_tree_view, Widget_Curves* curves)
{
	if (auto_load_) {
		curves->set_value_descs(get_canvas_interface(), shown_params(get_canvas_view(), param_tree_view));
		curves->refresh();
	}
}

void
Dock_Curves::init_canvas_view_vfunc(CanvasView::LooseHandle canvas_view)
{
	//! Curves is registered thru CanvasView::set_ext_widget
	//! and will be deleted during CanvasView::~CanvasView()
	//! \see CanvasView::set_ext_widget
	//! \see CanvasView::~CanvasView
	Widget_Curves* curves(new Widget_Curves());
	curves->set_time_model(canvas_view->time_model());

	Gtk::TreeView* param_tree_view(
		static_cast<Gtk::TreeView*>(canvas_view->get_ext_widget("params"))
	);

	param_tree_view->get_selection()->signal_changed().connect(
		sigc::bind(sigc::mem_fun(*this, &Dock_Curves::on_param_selection_changed), param_tree_view, curves)
	);

	if (studio::LayerTree* tree_layer = dynamic_cast<studio::LayerTree*>(canvas_view->get_ext_widget("layers_cmp"))) {
		tree_layer->signal_param_tree_header_height_changed().connect(
				sigc::mem_fun(*this, &studio::Dock_Curves::on_update_header_height) );
	}

	canvas_view->signal_layer_selection_changed().connect([this, param_tree_view, curves]() {
		if (get_canvas_view() && get_canvas_view()->get_ext_widget(get_name()) == curves)
			on_param_selection_changed(param_tree_view, curves);
	});

	curves->signal_waypoint_clicked().connect(sigc::mem_fun(*this, &Dock_Curves::on_curves_waypoint_clicked));

	curves->signal_waypoint_double_clicked().connect(sigc::mem_fun(*this, &Dock_Curves::on_curves_waypoint_double_clicked));

	canvas_view->set_ext_widget(get_name(),curves);
}

void
Dock_Curves::refresh_selected_param()
{
/*	Gtk::TreeView* tree_view(
		static_cast<Gtk::TreeView*>(get_canvas_view()->get_ext_widget(get_name()))
	);
	Gtk::TreeModel::iterator iter(tree_view->get_selection()->get_selected());

	if(iter)
	{
		LayerParamTreeStore::Model model;
		get_canvas_view()->work_area->set_selected_value_node(
			(synfig::ValueNode::Handle)(*iter)[model.value_node]
		);
	}
	else
	{
		get_canvas_view()->work_area->set_selected_value_node(0);
	}
*/
}

void
Dock_Curves::changed_canvas_view_vfunc(CanvasView::LooseHandle canvas_view)
{
	if(table_)
	{
		ease_changed_connection_.disconnect();
		table_->remove(view_scroll_);
		delete table_;
		table_ = 0;

		last_widget_curves_ = 0;

		hscrollbar_.unset_adjustment();
		vscrollbar_.unset_adjustment();

		widget_timeslider_.set_canvas_view( CanvasView::Handle() );

		widget_kf_list_.set_time_model( etl::handle<TimeModel>() );
		widget_kf_list_.set_canvas_interface( etl::loose_handle<synfigapp::CanvasInterface>() );
	}


	if(canvas_view)
	{
		last_widget_curves_=dynamic_cast<Widget_Curves*>( canvas_view->get_ext_widget(get_name()) );
		if (!last_widget_curves_) {
			return;
		}

		vscrollbar_.set_adjustment(last_widget_curves_->get_range_adjustment());
		hscrollbar_.set_adjustment(canvas_view->time_model()->scroll_time_adjustment());

		widget_timeslider_.set_canvas_view(canvas_view);

		widget_kf_list_.set_time_model(canvas_view->time_model());
		widget_kf_list_.set_canvas_interface(canvas_view->canvas_interface());

		updating_view_bar_ = true;
		for (const auto& item : view_buttons_)
			item.second->set_active(last_widget_curves_->get_view_option(item.first));
		updating_view_bar_ = false;
		ease_changed_connection_ = last_widget_curves_->signal_ease_changed().connect(sigc::mem_fun(*this, &Dock_Curves::update_ease));
		update_ease();

		table_=new Gtk::Table(3, 2);
		table_->attach(widget_kf_list_,      0, 1, 0, 1, Gtk::FILL|Gtk::EXPAND, Gtk::FILL|Gtk::SHRINK);
		table_->attach(widget_timeslider_,   0, 1, 1, 2, Gtk::FILL|Gtk::EXPAND, Gtk::FILL|Gtk::SHRINK);
		table_->attach(*last_widget_curves_, 0, 1, 2, 3, Gtk::FILL|Gtk::EXPAND, Gtk::FILL|Gtk::EXPAND);
		table_->attach(hscrollbar_,          0, 1, 3, 4, Gtk::FILL|Gtk::EXPAND, Gtk::FILL|Gtk::SHRINK);
		table_->attach(vscrollbar_,          1, 2, 0, 3, Gtk::FILL|Gtk::SHRINK, Gtk::FILL|Gtk::EXPAND);
		table_->attach(view_scroll_,            0, 2, 4, 5, Gtk::FILL|Gtk::EXPAND, Gtk::FILL|Gtk::SHRINK);
		table_->show_all();
		add(*table_);
	}
}

void
Dock_Curves::on_update_header_height(int height)
{
	int w = 0, h = 0;
	widget_kf_list_.get_size_request(w, h);
	int ts_height = std::max(1, height - h);

	widget_timeslider_.get_size_request(w, h);
	if (h != ts_height)
		widget_timeslider_.set_size_request(-1, ts_height);
}

void
Dock_Curves::on_curves_waypoint_clicked(synfigapp::ValueDesc value_desc, std::set<synfig::Waypoint, std::less<synfig::UniqueID> > waypoint_set, int button)
{
	if (button != 3)
		return;
	button = 2;
	CanvasView::LooseHandle canvas_view = get_canvas_view();
	if (canvas_view)
		canvas_view->on_waypoint_clicked_canvasview(value_desc, waypoint_set, button);
}

void
Dock_Curves::on_curves_waypoint_double_clicked(synfigapp::ValueDesc value_desc, std::set<synfig::Waypoint, std::less<synfig::UniqueID> > waypoint_set, int button)
{
	if (button != 1)
		return;
	button = -1;
	CanvasView::LooseHandle canvas_view = get_canvas_view();
	if (canvas_view)
		canvas_view->on_waypoint_clicked_canvasview(value_desc, waypoint_set, button);
}
