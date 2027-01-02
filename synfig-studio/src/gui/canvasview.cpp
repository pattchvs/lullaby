/* === S Y N F I G ========================================================= */
/*!	\file canvasview.cpp
**	\brief Template File
**
**	\legal
**	Copyright (c) 2002-2005 Robert B. Quattlebaum Jr., Adrian Bentley
**	Copyright (c) 2007, 2008 Chris Moore
**	Copyright (c) 2009, 2011, 2012 Carlos López
**	Copyright (c) 2009, 2011 Nikita Kitaev
**	Copyright (c) 2012 Konstantin Dmitriev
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

#include <gui/canvasview.h>
#include <gui/stage_compare.h>
#include <gui/transform_prefs.h>

#include <algorithm>
#include <cmath>

#include <glibmm/convert.h>
#include <glibmm/markup.h>
#include <glibmm/uriutils.h>

#include <memory>
#include <gtkmm/filechoosernative.h>
#include <gtkmm/eventbox.h>
#include <gtkmm/frame.h>
#include <gtkmm/overlay.h>
#include <gtkmm/separator.h>
#include <gtkmm/imagemenuitem.h>
#include <gtkmm/label.h>
#include <gtkmm/messagedialog.h>
#include <gtkmm/menuitem.h>
#include <gtkmm/radioaction.h>
#include <gtkmm/radiobutton.h>
#include <gtkmm/scrollbar.h>
#include <gtkmm/separatormenuitem.h>
#include <gtkmm/stock.h>
#include <gtkmm/stylecontext.h>
#include <gtkmm/switch.h>
#include <gtkmm/toolbutton.h>
#include <gtkmm/toolitem.h>

#include <gui/app.h>
#include <gui/mainwindow.h>
#include <gui/autorecover.h>
#include <gui/dialogs/dialog_canvasdependencies.h>
#include <gui/dialogs/dialog_ease.h>
#include <gui/dialogs/dialog_frames.h>
#include <gui/dialogs/dialog_retime.h>
#include <synfigapp/layerkeys.h>
#include <synfigapp/retime.h>
#include <synfigapp/waypointease.h>
#include <synfigapp/frames.h>
#include <gui/dials/keyframedial.h>
#include <gui/dials/resolutiondial.h>
#include <gui/docks/dockbook.h>
#include <gui/docks/dock_curves.h>
#include <gui/docks/dock_substitutions.h>
#include <gui/docks/dockmanager.h>
#include <gui/docks/dock_toolbox.h>
#include <gui/eventkey.h>
#include <gui/exception_guard.h>
#include <gui/localization.h>
#include <gui/preview.h>
#include <gui/states/state_normal.h>
#include <gui/widgets/widget_canvastimeslider.h>
#include <gui/widgets/widget_interpolation.h>
#include <gui/workarea.h>

#include <pangomm.h>
#include <string>

#include <synfig/layers/layer_switch.h>
#include <synfig/rendering/renderer.h>
#ifdef WITH_WGPU
#include <synfig/rendering/wgpu/rendererwgpu.h>
#endif
#include <synfig/valuenodes/valuenode_animated.h>

#include <synfigapp/artlayers.h>
#include <synfigapp/cameramanager.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/drawingguides.h>
#include <synfigapp/exportpresets.h>
#include <synfigapp/importvectorizer.h>
#include <synfigapp/librarymanager.h>
#include <synfigapp/morphing.h>
#include <synfigapp/particlesystem.h>
#include <synfigapp/soundmanager.h>
#include <synfigapp/viewcontrols.h>
#include <synfigapp/workspaceprefs.h>
#include <synfigapp/main.h>
#include <synfigapp/inputdevice.h>
#include <synfigapp/selectionmanager.h>
#include <synfigapp/uimanager.h>

#endif

/* === U S I N G =========================================================== */

using namespace synfig;
using namespace synfigapp;
using namespace studio;

/* === M A C R O S ========================================================= */

#define DEFAULT_TIME_WINDOW_SIZE (10.0)

#define SLOT_EVENT(x) \
	sigc::hide_return(sigc::bind(sigc::mem_fun(*this, &CanvasView::process_event_key), x))

/* === P R O C E D U R E S ================================================= */

static Gtk::Image*
create_image_from_icon(const std::string& icon_name, Gtk::IconSize icon_size)
{
#if GTK_CHECK_VERSION(3,24,0)
	return new Gtk::Image(icon_name, icon_size);
#else
	Gtk::Image* image = new Gtk::Image();
	image->set_from_icon_name(icon_name, icon_size);
	return image;
#endif
}

/* === C L A S S E S ======================================================= */

class studio::CanvasViewUIInterface : public UIInterface
{
	CanvasView *view;
private:
	float cur_progress = 0.0;
public:

	CanvasViewUIInterface(CanvasView *view):
		view(view)
		{ 
			view->statusbar->push(_("Idle")); 
			view->progressbar->hide();
		}
	~CanvasViewUIInterface() { }

	virtual Response confirmation(
			const std::string &message,
			const std::string &details,
			const std::string &confirm,
			const std::string &cancel,
			Response dflt = RESPONSE_OK )
	{
		view->present();
		//App::process_all_events();
		Gtk::MessageDialog dialog(
			*App::main_window,
			message,
			false,
			Gtk::MESSAGE_WARNING,
			Gtk::BUTTONS_NONE,
			true
		);

		if (! details.empty())
			dialog.set_secondary_text(details);

		dialog.add_button(cancel, RESPONSE_CANCEL);
		dialog.add_button(confirm, RESPONSE_OK);
		dialog.set_default_response(dflt);

		dialog.show_all();
		int response = dialog.run();
		if (response != RESPONSE_OK)
			return RESPONSE_CANCEL;
		return RESPONSE_OK;
	}

	virtual Response yes_no_cancel(
				const std::string &message,
				const std::string &details,
				const std::string &button1,
				const std::string &button2,
				const std::string &button3,
				bool hasDestructiveAction,
				Response dflt=RESPONSE_YES )
	{
		view->present();
		//App::process_all_events();
		Gtk::MessageDialog dialog(
			*App::main_window,
			message,
			false,
			Gtk::MESSAGE_QUESTION,
			Gtk::BUTTONS_NONE,
			true
		);

		dialog.set_secondary_text(details);
		Gtk::Button* no_button = dialog.add_button(button1, RESPONSE_NO);
		dialog.add_button(button2, RESPONSE_CANCEL);
		dialog.add_button(button3, RESPONSE_YES);
		//add destructive-action colored button if closed without saving
		if (hasDestructiveAction)
			no_button->get_style_context()->add_class("destructive-action");
		dialog.set_default_response(dflt);
		dialog.show();
		int response = dialog.run();
		if (response != RESPONSE_YES && response != RESPONSE_NO)
			return RESPONSE_CANCEL;
		return Response(response);
	}

	virtual bool
	task(const std::string &task)
	{
		if(!view->is_playing())
		{
			view->statusbar->pop();
			view->statusbar->push(task);
			view->statusbar->set_tooltip_text(task);
		}
		//App::process_all_events();
		if(view->cancel){return false;}
		return true;
	}

	virtual bool
	error(const std::string &err)
	{
		view->statusbar->push(_("ERROR"));

		// If we are in the process of canceling,
		// then just go ahead and return false --
		// don't bother displaying a dialog
		if(view->cancel)return false;
		Gtk::MessageDialog dialog(*App::main_window, err, false, Gtk::MESSAGE_ERROR, Gtk::BUTTONS_CLOSE, true);
		dialog.show();
		dialog.run();
		view->statusbar->pop();
		return true;
	}

	virtual bool
	warning(const std::string &err)
	{
		view->statusbar->pop();
		view->statusbar->push(err);
		view->show_notice(err);

		//App::process_all_events();
		if(view->cancel)return false;
		return true;
	}

	virtual bool
	amount_complete(int current, int total)
	{
		float temp = (float)current/(float)total;
		
		if(temp >= 1.0)
		{
			view->statusbar->show();
			view->progressbar->hide();
		}

		else if(fabs(temp-cur_progress) >= 0.01)
		{
			cur_progress = temp;
			view->statusbar->hide();
			view->progressbar->show();
			view->progressbar->set_fraction(cur_progress);
			studio::App::process_all_events(); 
			return true;
		}
		
		
		
		if(!view->is_playing())
		{
			if(!view->working_depth)
			{
				if(current)
					view->stopbutton->set_sensitive(true);
				else
					view->stopbutton->set_sensitive(false);
			}
			float x((float)current/(float)total);
			if(x<0)x=0;
			else if(x>1)x=1;
		}
		//App::process_all_events();
		if(view->cancel){/*view->cancel=false;*/return false;}
		return true;
	}

	void
	not_implemented()
		{ error(_("Feature not yet implemented")); }
};


class studio::CanvasViewSelectionManager : public SelectionManager
{
	CanvasView *view;
	CanvasView::LayerTreeModel layer_tree_model;
	CanvasView::ChildrenTreeModel children_tree_model;

public:
	CanvasViewSelectionManager(CanvasView *view): view(view) { }

	//! Returns the number of layers selected.
	virtual int get_selected_layer_count()const
		{ return get_selected_layers().size(); }

	//! Returns a list of the currently selected layers.
	virtual LayerList get_selected_layers()const
	{
		if(!view->layer_tree) { error("%s:%d canvas_view.layer_tree not defined!?", __FILE__, __LINE__); return LayerList(); }
		return view->layer_tree->get_selected_layers();
	}

	//! Returns the first layer selected or an empty handle if none are selected.
	virtual Layer::Handle get_selected_layer()const
	{
		if(!view->layer_tree) { error("%s:%d canvas_view.layer_tree not defined!?", __FILE__, __LINE__); return 0; }
		return view->layer_tree->get_selected_layer();
	}

	//! Sets which layers should be selected
	virtual void set_selected_layers(const LayerList &layer_list)
	{
		if(!view->layer_tree) { error("%s:%d canvas_view.layer_tree not defined!?", __FILE__, __LINE__); return; }
		view->layer_tree->select_layers(layer_list);
	}

	//! Sets which layer should be selected.
	virtual void set_selected_layer(const Layer::Handle &layer)
	{
		if(!view->layer_tree) { error("canvas_view.layer_tree not defined!?"); return; }
		view->layer_tree->select_layer(layer);
	}

	//! Clears the layer selection list
	virtual void clear_selected_layers()
	{
		if(!view->layer_tree) return;
		view->layer_tree->clear_selected_layers();
	}

	virtual LayerList get_expanded_layers()const
	{
		if(!view->layer_tree) { error("%s:%d canvas_view.layer_tree not defined!?", __FILE__, __LINE__); return LayerList(); }
		return view->layer_tree->get_expanded_layers();
	}

	virtual void set_expanded_layers(const LayerList &layer_list)
	{
		if(!view->layer_tree) { error("%s:%d canvas_view.layer_tree not defined!?", __FILE__, __LINE__); return; }
		view->layer_tree->expand_layers(layer_list);
	}

	//! Returns the number of value_nodes selected.
	virtual int get_selected_children_count()const
		{ return get_selected_children().size(); }

	static inline void __child_grabber(const Gtk::TreeModel::iterator& iter, ChildrenList* ret)
	{
		const CanvasView::ChildrenTreeModel children_tree_model;
		ValueDesc value_desc((*iter)[children_tree_model.value_desc]);
		if(value_desc)
			ret->push_back(value_desc);
	}

	//! Returns a list of the currently selected value_nodes.
	virtual ChildrenList get_selected_children()const
	{
		if(!view->children_tree) return ChildrenList();
		Glib::RefPtr<Gtk::TreeSelection> selection=view->children_tree->get_selection();
		if(!selection)
			return ChildrenList();
		ChildrenList ret;
		selection->selected_foreach_iter( sigc::bind(
				sigc::ptr_fun( &CanvasViewSelectionManager::__child_grabber ),
				&ret ));
		return ret;
	}

	//! Returns the first value_node selected or an empty handle if none are selected.
	virtual ChildrenList::value_type get_selected_child()const
	{
		if(!view->children_tree) return ChildrenList::value_type();
		ChildrenList children(get_selected_children());
		if(children.empty())
			return ChildrenList::value_type();
		return children.front();
	}

	//! Sets which value_nodes should be selected
	virtual void set_selected_children(const ChildrenList &/*children_list*/) { }

	//! Sets which value_node should be selected. Empty handle if none.
	virtual void set_selected_child(const ChildrenList::value_type &/*child*/) { }

	//! Clears the value_node selection list
	virtual void clear_selected_children() { }

	int get_selected_layer_parameter_count()const
		{ return get_selected_layer_parameters().size(); }

	LayerParamList get_selected_layer_parameters()const
	{
		if(!view->layer_tree) return LayerParamList();
		Glib::RefPtr<Gtk::TreeSelection> selection=view->layer_tree->get_selection();
		if(!selection)
			return LayerParamList();
		LayerParamList ret;
		Gtk::TreeModel::Children children = view->layer_tree_store()->children();
		for(Gtk::TreeModel::Children::const_iterator i = children.begin(); i != children.end(); ++i)
			for(Gtk::TreeModel::Children::const_iterator j = i->children().begin(); j != i->children().end(); ++j)
				if(selection->is_selected(*j))
					ret.push_back(LayerParam((*j)[layer_tree_model.layer], (Glib::ustring)(*j)[layer_tree_model.id]));
		return ret;
	}

	LayerParam get_selected_layer_parameter() const
	{
		if(!view->layer_tree) return LayerParam();
		return get_selected_layer_parameters().front();
	}

	void set_selected_layer_parameters(const LayerParamList &/*layer_param_list*/) { }

	void set_selected_layer_param(const LayerParam &/*layer_param*/) { }

	void clear_selected_layer_parameters() { }
}; // END of class SelectionManager


CanvasView::IsWorking::IsWorking(CanvasView &canvas_view_):
	canvas_view_(canvas_view_)
{
	if(!canvas_view_.working_depth)
		canvas_view_.stopbutton->set_sensitive(true);
	canvas_view_.working_depth++;
	canvas_view_.cancel=false;
}

CanvasView::IsWorking::~IsWorking()
{
	canvas_view_.working_depth--;
	if(!canvas_view_.working_depth)
		canvas_view_.stopbutton->set_sensitive(false);
}

CanvasView::IsWorking::operator bool()const
{
	if(canvas_view_.cancel)
		return false;
	return true;
}


// A toolbar item that is a popover button has no menu entry of its own, so when the
// toolbar runs out of room GTK drops it from the overflow menu and it vanishes. Give it
// an entry that opens the same popover, pointing at the toolbar's end while the button
// is hidden.
static void
add_popover_overflow_entry(Gtk::ToolItem* item, Gtk::MenuButton* button, Gtk::Popover* popover,
                           Gtk::Toolbar* toolbar, const Glib::ustring& label)
{
	item->signal_create_menu_proxy().connect([item, button, popover, toolbar, label]() -> bool {
		Gtk::MenuItem* entry = Gtk::manage(new Gtk::MenuItem(label + "..."));
		entry->signal_activate().connect([button, popover, toolbar]() {
			// wait for the overflow menu to close before showing the popover
			Glib::signal_idle().connect_once([button, popover, toolbar]() {
				Gtk::Allocation a = toolbar->get_allocation();
				Gdk::Rectangle r(std::max(0, a.get_width() - 24), 0, 24, a.get_height());
				popover->set_relative_to(*toolbar);
				popover->set_pointing_to(r);
				popover->set_position(Gtk::POS_BOTTOM);
				popover->popup();
				auto conn = std::make_shared<sigc::connection>();
				*conn = popover->signal_closed().connect([button, popover, conn]() {
					conn->disconnect();
					popover->set_relative_to(*button);
				});
			});
		});
		entry->show();
		item->set_proxy_menu_item("lullaby-popover", *entry);
		return true;
	});
}

/* === M E T H O D S ======================================================= */

LockDucks::LockDucks(const CanvasView::Handle &canvas_view):
	canvas_view_handle(canvas_view.get()),
	canvas_view(canvas_view.get())
{
	if (!this->canvas_view) return;
	++(this->canvas_view->ducks_locks);
}

LockDucks::LockDucks(CanvasView &canvas_view):
	canvas_view(&canvas_view)
{
	if (!this->canvas_view) return;
	++(this->canvas_view->ducks_locks);
}

LockDucks::~LockDucks() {
	if (!canvas_view) return;
	SYNFIG_EXCEPTION_GUARD_BEGIN()
	if (--(canvas_view->ducks_locks) == 0) {
		if (canvas_view->ducks_rebuild_requested)
			canvas_view->rebuild_ducks();
		else
		if (canvas_view->ducks_rebuild_queue_requested)
			canvas_view->queue_rebuild_ducks();
	}
	SYNFIG_EXCEPTION_GUARD_END()
}


CanvasView::ActivationIndex CanvasView::ActivationIndex::last__;

CanvasView::CanvasView(etl::loose_handle<studio::Instance> instance,etl::handle<CanvasInterface> canvas_interface_):
	Dockable(synfig::GUID().get_string(),_("Canvas View")),
	work_area                (),
	activation_index_        (true),
	smach_                   (this),
	instance_                (instance),
	canvas_interface_        (canvas_interface_),
	context_params_          (true),
	time_model_              (new TimeModel()),
	statusbar                (manage(new class Gtk::Statusbar())),
	progressbar              (manage(new class Gtk::ProgressBar())),
	toggleducksdial          (Gtk::IconSize::from_name("synfig-small_icon_16x16")),
	resolutiondial_          (new studio::ResolutionDial()),
	future_onion_adjustment_ (Gtk::Adjustment::create(0,0,ONION_SKIN_FUTURE,1,1,0)),
	past_onion_adjustment_   (Gtk::Adjustment::create(1,0,ONION_SKIN_PAST,1,1,0)),

	timeslider               (manage(new Widget_CanvasTimeslider)),
	widget_kf_list           (manage(new Widget_Keyframe_List)),

	ui_interface_            (new CanvasViewUIInterface(this)),
	selection_manager_       (new CanvasViewSelectionManager(this)),

	jack_enabled             (false),
	jack_actual_enabled      (false),
	jack_locks               (0),
	jack_enabled_in_preview  (false),

#ifdef WITH_JACK
	jack_client              (nullptr),
	jack_synchronizing       (true),
	jack_is_playing          (false),
	jack_time                (0),
	toggling_jack            (false),
#endif

	ducks_locks              (0),
	ducks_rebuild_requested  (false),
	ducks_rebuild_queue_requested(false),

	working_depth            (0),
	cancel                   (false),

	canvas_properties        (*App::main_window,canvas_interface_),
	canvas_resize            (*App::main_window,canvas_interface_,canvas_properties),
	render_settings          (*App::main_window,canvas_interface_),
	waypoint_dialog          (*App::main_window,canvas_interface_->get_canvas()),
	keyframe_dialog          (*App::main_window,canvas_interface_),
	preview_dialog           ()
{
	// Make this toolbar small for space efficiency
	get_style_context()->add_class("synfigstudio-efficient-workspace");
	set_name("canvasview");

	layer_tree=0;
	children_tree=0;
	toggling_ducks_=false;
	toggling_animate_mode_=false;
	changing_resolution_=false;
	toggling_show_grid=false;
	toggling_snap_grid=false;
	toggling_show_guides=false;
	toggling_snap_guides=false;
	toggling_onion_skin=false;
	toggling_onion_skin_keyframes=false;
	toggling_shift_trace=false;
	updating_onion_popover_=false;
	shift_trace_button=nullptr;
	onion_options_button=nullptr;
	onion_options_popover=nullptr;
	onion_tint_check=nullptr;
	onion_past_color_btn=nullptr;
	onion_future_color_btn=nullptr;
	onion_opacity_scale=nullptr;
	onion_falloff_scale=nullptr;
	onion_outline_check=nullptr;
	onion_on_top_check=nullptr;
	shift_trace_apply_check=nullptr;
	shift_trace_edit_check=nullptr;
	shift_trace_frame_combo=nullptr;
	shift_trace_reset_frame_btn=nullptr;
	shift_trace_reset_all_btn=nullptr;
	toggling_background_rendering=false;

	set_use_scrolled(false);

	//info("Canvasview: Entered constructor");
	// Minor hack
	get_canvas()->set_time(0);
	//layer_tree_store_->rebuild();

	// Set up the UI and Selection managers
	canvas_interface()->set_ui_interface(get_ui_interface());
	canvas_interface()->set_selection_manager(get_selection_manager());

	//info("Canvasview: Before big chunk of allocation and tabling stuff");
	//create all allocated stuff for this canvas

	Gtk::Widget *widget_work_area = create_work_area();
	canvas_properties.set_canvas_view(this);
	widget_work_area->set_margin_top(4);
	init_menus();
	Gtk::Widget *widget_top_bar = create_top_toolbar();
	Gtk::Widget *widget_stopbutton = create_stop_button();
	Gtk::Widget *widget_right_bar = create_right_toolbar();
	Gtk::Widget *widget_time_bar = create_time_bar();
	
	Gtk::Grid *layout_grid = manage(new Gtk::Grid());
	layout_grid->attach(*widget_top_bar,     0, 0, 1, 1);
	layout_grid->attach(*widget_stopbutton,  1, 0, 1, 1);
	layout_grid->attach(*widget_right_bar,   1, 1, 1, 2);
	layout_grid->attach(*widget_work_area,   0, 2, 1, 1);
	layout_grid->attach(*widget_time_bar,    0, 3, 2, 1);
	layout_grid->show();
	// The Pérola stage has no icon bars unless View > Toolbar asks for them
	set_show_toolbars(App::enable_mainwin_toolbar);

	Gtk::EventBox *event_box = manage(new Gtk::EventBox());
	event_box->get_style_context()->add_class("lb-palco");
	layout_grid->get_style_context()->add_class("lb-palco");
	event_box->add(*layout_grid);
	event_box->show();
	event_box->signal_button_press_event().connect(sigc::mem_fun(*this,&CanvasView::on_button_press_event));
	add(*event_box);

	update_title();

	smach_.set_default_state(&state_normal);

	//info("Canvasview: Before Signals");
	//SIGNALS
	#define CONNECT(x, y) x().connect(sigc::mem_fun(*this, y))
	CONNECT(canvas_interface()->signal_dirty_preview, &CanvasView::on_dirty_preview);
	CONNECT(canvas_interface()->signal_mode_changed,  &CanvasView::on_mode_changed);
	CONNECT(canvas_interface()->signal_time_changed,  &CanvasView::on_interface_time_changed);
	#undef CONNECT

	canvas_interface()->signal_id_changed().connect(sigc::mem_fun(*this,&CanvasView::on_id_changed));
	canvas_interface()->signal_rend_desc_changed().connect(sigc::mem_fun(*this,&CanvasView::refresh_rend_desc));
	waypoint_dialog.signal_changed().connect(sigc::mem_fun(*this,&CanvasView::on_waypoint_changed));
	waypoint_dialog.signal_delete().connect(sigc::mem_fun(*this,&CanvasView::on_waypoint_delete));

	//MODIFIED TIME ADJUSTMENT STUFF....
	time_model()->signal_time_changed().connect(
		sigc::mem_fun(*this, &CanvasView::on_time_changed));
	time_model()->signal_visible_changed().connect(
		sigc::mem_fun(*this, &CanvasView::refresh_time_window));
	time_model()->signal_play_bounds_changed().connect(
		sigc::mem_fun(*this, &CanvasView::refresh_time_window));

	work_area->signal_layer_selected().connect(sigc::mem_fun(*this,&CanvasView::workarea_layer_selected));
	work_area->signal_input_device_changed().connect(sigc::mem_fun(*this,&CanvasView::on_input_device_changed));
	work_area->signal_meta_data_changed().connect(sigc::mem_fun(*this,&CanvasView::on_meta_data_changed));
	work_area->signal_onion_skin_changed().connect(sigc::mem_fun(*this,&CanvasView::refresh_onion_skin_ui));
	synfigapp::ArtLayers::signal_display_changed().connect(
		sigc::track_obj([this]() {
			if (work_area)
				work_area->queue_render(true);
		}, *this));
	synfigapp::ViewControls::instance().signal_changed().connect(
		sigc::track_obj([this]() {
			if (work_area) {
				work_area->queue_draw();
				work_area->queue_render(false);
			}
		}, *this));
	synfigapp::DrawingGuides::instance().signal_changed().connect(
		sigc::track_obj([this]() {
			if (work_area)
				work_area->queue_draw();
		}, *this));
	if (get_canvas()) {
		synfigapp::DrawingGuides::instance().load_from_canvas(get_canvas());
		get_canvas()->signal_meta_data_changed(synfigapp::DrawingGuides::metadata_key()).connect(
			sigc::track_obj([this]() {
				if (get_canvas())
					synfigapp::DrawingGuides::instance().load_from_canvas(get_canvas());
			}, *this));
	}
	signal_layer_selection_changed_.connect(
		sigc::track_obj([this]() {
			if (!work_area)
				return;
			const synfigapp::ArtLayers::LightTableConfig& lt = synfigapp::ArtLayers::get_light_table_config();
			if (lt.enabled || lt.breakdown_trace_mode || synfigapp::ArtLayers::get_preview_mode() != synfigapp::ArtLayers::PREVIEW_ALL)
				work_area->queue_render(true);
		}, *this));

	canvas_interface()->signal_canvas_added().connect(
		sigc::hide( sigc::mem_fun(*instance,&studio::Instance::refresh_canvas_tree)));
	canvas_interface()->signal_canvas_removed().connect(
		sigc::hide( sigc::mem_fun(*instance,&studio::Instance::refresh_canvas_tree)));
	canvas_interface()->signal_layer_param_changed().connect(
		sigc::hide(sigc::hide( SLOT_EVENT(EVENT_REFRESH_DUCKS))));
	canvas_interface()->signal_keyframe_properties().connect(
		sigc::mem_fun(*this, &CanvasView::show_dialog_for_selected_keyframe));

	//MUCH TIME STUFF TAKES PLACE IN HERE
	refresh_rend_desc();
	refresh_time_window();

	std::vector<Gtk::TargetEntry> listTargets;
	listTargets.push_back(Gtk::TargetEntry("text/uri-list"));
	listTargets.push_back(Gtk::TargetEntry("text/plain"));
	listTargets.push_back(Gtk::TargetEntry("STRING"));

	drag_dest_set(listTargets);
	signal_drag_data_received().connect(sigc::mem_fun(*this, &CanvasView::on_drop_drag_data_received));

	show();

	instance->canvas_view_list().push_front(this);
	instance->signal_canvas_view_created()(this);
	//info("Canvasview: Constructor Done");

	if (App::jack_is_locked())
		jack_lock();

	#ifdef WITH_JACK
	jack_dispatcher.connect(sigc::mem_fun(*this, &CanvasView::on_jack_sync));
	#endif

	App::dock_manager->register_dockable(*this);
	App::main_window->main_dock_book().add(*this);

	time_model()->all_changed();
	apply_screen(synfigapp::Main::settings().get_value("pref.workspace_mode", "animation"));
	present();
	App::set_selected_canvas_view(this);
}

void
CanvasView::apply_screen(const std::string& screen)
{
	const bool on = records_keys_in(screen);
	if (on != bool(get_mode() & MODE_ANIMATE))
		canvas_interface()->set_mode_quietly(on ? Mode(get_mode() | MODE_ANIMATE) : Mode(get_mode() - MODE_ANIMATE));
}

CanvasView::~CanvasView()
{
	SYNFIG_EXCEPTION_GUARD_BEGIN()
	notice_timeout.disconnect();

	#ifdef WITH_JACK
	set_jack_enabled(false);
	#endif

	App::dock_manager->unregister_dockable(*this);
	signal_deleted()();

	// I didn't find a proper way to check if actiongroup is already removed on CanvasView::deactivate
	// So here is a quick-hack. This error is mostly invisible because it fails on App exiting
	// but i didn't think it worth to spend time to it, because remove_action_group is deprecated
	// and this code is required to rewrite.

	if (!this->_action_group_removed)
		App::ui_manager()->remove_action_group(action_group);

	// Shut down the smach
	smach_.egress();
	smach_.set_default_state(0);

	// We want to ensure that the UI_Manager and
	// the selection manager get destructed right now.
	ui_interface_.reset();
	selection_manager_.reset();

	// don't be calling on_dirty_preview once this object has been deleted;
	// this was causing a crash before
	canvas_interface()->signal_dirty_preview().clear();

	delete resolutiondial_;

	DEBUG_LOG("SYNFIG_DEBUG_DESTRUCTORS",
		"CanvasView::~CanvasView(): Deleted");

	SYNFIG_EXCEPTION_GUARD_END()
}

void CanvasView::activate()
{
	activation_index_.activate();
	get_smach().process_event(EVENT_REFRESH_TOOL_OPTIONS);
	App::ui_manager()->insert_action_group(action_group);
	this->_action_group_removed = false;
	update_title();
	present();
	grab_focus();
}

void CanvasView::deactivate()
{
	get_smach().process_event(EVENT_YIELD_TOOL_OPTIONS);
	App::ui_manager()->remove_action_group(action_group);
	this->_action_group_removed = true;
	update_title();
}

void CanvasView::present()
{
	show(); // gtk_widget_show also checks visibility, so there is no need to call `is_visible()`
	App::set_selected_canvas_view(this);
	update_title();
	Dockable::present();
}

void CanvasView::jack_lock()
{
	++jack_locks;
	#ifdef WITH_JACK
	if (jack_locks == 1)
		set_jack_enabled(get_jack_enabled());
	#endif
}

void CanvasView::jack_unlock()
{
	--jack_locks;
	assert(jack_locks >= 0);
	#ifdef WITH_JACK
	if (jack_locks == 0)
		set_jack_enabled(get_jack_enabled());
	#endif
}

#ifdef WITH_JACK
void CanvasView::set_jack_enabled(bool value)
{
	bool actual_value = value && !jack_is_locked();
	if (jack_actual_enabled != actual_value) {
		jack_actual_enabled = actual_value;
		if (jack_actual_enabled)
		{
			// initialize jack
			stop();
			jack_client = jack_client_open("synfigstudiocanvas", JackNullOption, 0);
			jack_set_sync_callback(jack_client, jack_sync_callback, this);
			if (jack_activate(jack_client) != 0)
			{
				jack_client_close(jack_client);
				jack_client = nullptr;
				jack_actual_enabled = false;
				// make conditions to update button
				jack_enabled = true;
				value = false;
			}
		}
		else
		{
			// deinitialize jack
			jack_deactivate(jack_client);
			jack_client_close(jack_client);
			jack_client = nullptr;
		}
	}

	if (jack_enabled != value)
	{
		jack_enabled = value;
		jackdial->set_state(jack_enabled);
	}
}
#endif

const std::vector<int>&
CanvasView::get_pixel_sizes()
{
	// prime factors of 64 is 2, 2, 2, 2, 2, 2 - see TILE_SIZE in synfig-core/trunk/src/synfig/target_tile.h
	// also see available low-res renderer engines in rendering::Renderer::initialize_renderers()
	static const std::vector<int> pixel_sizes {2, 4, 8, 16};
	return pixel_sizes;
}

Gtk::Widget*
CanvasView::create_time_bar()
{
	//Setup the keyframe list widget
	widget_kf_list->set_time_model(time_model());
	widget_kf_list->set_canvas_interface(canvas_interface());
	widget_kf_list->show();

	// Setup Time Slider
	timeslider->set_canvas_view(this);
	timeslider->set_can_focus(true);
	timeslider->show();

	// Setup Time Scroll
	Gtk::Scrollbar *time_window_scroll = manage(new class Gtk::Scrollbar(time_model()->scroll_time_adjustment()));
	time_window_scroll->set_tooltip_text(_("Moves the time window"));
	//time_window_scroll->set_can_focus(true); // Uncomment this produce bad render of the HScroll
	time_window_scroll->show();

	timetrack = manage(new Gtk::Grid());
	time_window_scroll->set_hexpand(true);
	timetrack->attach(*time_window_scroll, 0, 0, 1, 1);
	timeslider->set_hexpand(true);
	timetrack->attach(*timeslider, 0, 1, 1, 1);
	timeslider->set_hexpand(true);
	timetrack->attach(*widget_kf_list, 0, 2, 1, 1);
	timetrack->hide();

	// Interpolation widget
	widget_interpolation = manage(new Widget_Interpolation(Widget_Interpolation::SIDE_BOTH));
	widget_interpolation->set_tooltip_text(_("Default Interpolation"));
	widget_interpolation->set_popup_fixed_width(false);
	widget_interpolation->set_hexpand(false);
	widget_interpolation->show();
	widget_interpolation->signal_changed().connect(sigc::mem_fun(*this, &CanvasView::on_interpolation_changed));

	synfigapp::Main::signal_interpolation_changed().connect(sigc::mem_fun(*this, &CanvasView::interpolation_refresh));
	synfigapp::Main::set_interpolation(INTERPOLATION_CLAMPED); // Clamped by default.
	interpolation_refresh();

	//Setup the Animation Mode Button and the Keyframe Lock button
	{
		Gtk::IconSize iconsize=Gtk::IconSize::from_name("synfig-small_icon_16x16");
		animatebutton = Gtk::manage(new Gtk::ToggleButton());
		animatebutton->set_image_from_icon_name("animate_mode_off_icon", iconsize);
		animatebutton->set_tooltip_text(_("Turn on animate editing mode"));

		// Ctrl+Space goes through the "animate" action: this button is hidden in the Pérola layout

		animatebutton->signal_toggled().connect(sigc::mem_fun(*this, &CanvasView::toggle_animatebutton));
		animatebutton->set_relief(Gtk::RELIEF_NONE);
		animatebutton->show();
	}

	{
		Gtk::IconSize iconsize=Gtk::IconSize::from_name("synfig-small_icon_16x16");
		timetrackbutton = Gtk::manage(new Gtk::ToggleButton());
		timetrackbutton->set_image_from_icon_name("time_track_icon", iconsize);
		timetrackbutton->set_tooltip_text(_("Toggle timebar"));

		timetrackbutton->signal_toggled().connect(sigc::mem_fun(*this, &CanvasView::toggle_timetrackbutton));
		timetrackbutton->set_relief(Gtk::RELIEF_NONE);
		timetrackbutton->show();
	}

	//Setup the current time widget
	current_time_widget=manage(new Widget_Time);
	current_time_widget->set_value(get_time());
	current_time_widget->set_fps(get_canvas()->rend_desc().get_frame_rate());
	current_time_widget->signal_value_changed().connect(
		sigc::mem_fun(*this,&CanvasView::on_current_time_widget_changed)
	);
	current_time_widget->set_size_request(0,-1); // request horizontal shrink
	current_time_widget->set_width_chars(5);
	current_time_widget->set_tooltip_text(_("Current time"));
	current_time_widget->show();

	//Setup the FrameDial widget
	framedial = manage(new class FrameDial());
	//Setup end time widget
	framedial->set_end_time(get_canvas()->rend_desc().get_frame_rate(), get_canvas()->rend_desc().get_time_end());

	framedial->signal_seek_begin().connect(
		sigc::mem_fun(*this, &CanvasView::on_seek_begin_pressed) );
	framedial->signal_seek_prev_keyframe().connect(
		sigc::mem_fun(*canvas_interface().get(), &CanvasInterface::jump_to_prev_keyframe));
	framedial->signal_seek_prev_frame().connect(
		sigc::bind(sigc::mem_fun(*canvas_interface().get(), &CanvasInterface::seek_frame), -1));
	framedial->signal_play().connect(
		sigc::mem_fun(*this, &CanvasView::on_play_pause_pressed));
	framedial->signal_pause().connect(
		sigc::mem_fun(*this, &CanvasView::on_play_pause_pressed));
	framedial->signal_seek_next_frame().connect(
		sigc::bind(sigc::mem_fun(*canvas_interface().get(), &CanvasInterface::seek_frame), 1));
	framedial->signal_seek_next_keyframe().connect(
		sigc::mem_fun(*canvas_interface().get(), &CanvasInterface::jump_to_next_keyframe));
	framedial->signal_seek_end().connect(
		sigc::mem_fun(*this, &CanvasView::on_seek_end_pressed) );
	framedial->signal_end_time_changed().connect(
		sigc::mem_fun(*this,&CanvasView::on_set_end_time_widget_changed));
	framedial->signal_repeat().connect(
		sigc::mem_fun(*time_model(), &TimeModel::set_play_repeat));
	framedial->signal_bounds_enable().connect(
		sigc::mem_fun(*time_model(), &TimeModel::set_play_bounds_enabled));
	framedial->signal_bound_lower().connect(
		sigc::bind(sigc::mem_fun(*time_model(), &TimeModel::set_play_bounds_enabled), true));
	framedial->signal_bound_lower().connect(
		sigc::mem_fun(*time_model(), &TimeModel::set_play_bounds_lower_to_current));
	framedial->signal_bound_upper().connect(
		sigc::bind(sigc::mem_fun(*time_model(), &TimeModel::set_play_bounds_enabled), true));
	framedial->signal_bound_upper().connect(
		sigc::mem_fun(*time_model(), &TimeModel::set_play_bounds_upper_to_current));
	framedial->show();

	Gtk::Separator *separator = manage(new Gtk::Separator());
	separator->show();

	//Setup the KeyFrameDial widget
	keyframedial = Gtk::manage(new KeyFrameDial());
	keyframedial->signal_toggle_keyframe_past().connect(sigc::mem_fun(*this, &CanvasView::toggle_past_keyframe_button));
	keyframedial->signal_toggle_keyframe_future().connect(sigc::mem_fun(*this, &CanvasView::toggle_future_keyframe_button));
	keyframedial->set_margin_start(4);
	keyframedial->set_margin_end(4);
	keyframedial->show();

	//Adjust both widgets to be the same as the
	int header_height = 0;
	if(getenv("SYNFIG_TIMETRACK_HEADER_HEIGHT"))
		header_height = atoi(getenv("SYNFIG_TIMETRACK_HEADER_HEIGHT"));
	if (header_height < 3)
		header_height = 24;
	timeslider->set_size_request(-1,header_height-header_height/3+1);
	widget_kf_list->set_size_request(-1,header_height/3+1);

	jackdial = manage(new class JackDial());

	#ifdef WITH_JACK
	jackdial->signal_toggle_jack().connect(sigc::mem_fun(*this, &CanvasView::toggle_jack_button));
	jackdial->signal_offset_changed().connect(sigc::mem_fun(*this, &CanvasView::on_jack_offset_changed));
	jackdial->set_fps(get_canvas()->rend_desc().get_frame_rate());
	jackdial->set_offset(get_jack_offset());
	if ( !getenv("SYNFIG_DISABLE_JACK") )
		jackdial->show();
	#endif

	// fix thickness of statusbar
	assert(statusbar);

	Gtk::Widget *widget = statusbar;
	while(Gtk::Container *container = dynamic_cast<Gtk::Container*>(widget)) {
		widget->set_margin_top(0);
		widget->set_margin_bottom(0);
		widget = container->get_children().empty() ? nullptr : container->get_children().front();
	}
	statusbar->show();

	//Attach widgets to the timebar

	Gtk::Grid *controls = manage(new Gtk::Grid());
	{
		int left_pos = 0;
		controls->attach(*timetrackbutton, left_pos++, 0, 1, 1);
		controls->attach(*current_time_widget, left_pos++, 0, 1, 1);
		controls->attach(*framedial, left_pos++, 0, 1, 1);
		controls->attach(*separator, left_pos++, 0, 1, 1);
		controls->attach(*jackdial, left_pos++, 0, 1, 1);
		controls->attach(*statusbar, left_pos++, 0, 1, 1);
		controls->attach(*progressbar, left_pos++, 0, 1, 1);
		controls->attach(*widget_interpolation, left_pos++, 0, 1, 1);
		controls->attach(*keyframedial, left_pos++, 0, 1, 1);
		controls->attach(*animatebutton, left_pos++, 0, 1, 1);

		// Make progress bar bigger than the default GTK one
		progressbar->set_name("status-progress");

		progressbar->set_hexpand(true);
		progressbar->set_halign(Gtk::Align::ALIGN_FILL);

		statusbar->set_hexpand(true);
		statusbar->set_halign(Gtk::Align::ALIGN_FILL);

		controls->show();
	}

	// Harmony Camera View Bottom Control Bar (OpenGL/Render, Light Table, Onion, Grid, Mask, Reset View, Sound & Scrubbing)
	Gtk::Box *cam_bar = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
	cam_bar->get_style_context()->add_class("lb-camera-bar");
	{
		Gtk::ToggleButton *cb_render = Gtk::manage(new Gtk::ToggleButton(_("Render")));
		cb_render->set_tooltip_text(_("Switch between OpenGL Fast Preview and Full Render View"));
		cb_render->set_active(synfigapp::ViewControls::instance().render_mode() == synfigapp::RENDER_NORMAL);
		cb_render->signal_toggled().connect([this, cb_render]() {
			synfigapp::ViewControls::instance().set_render_mode(
				cb_render->get_active() ? synfigapp::RENDER_NORMAL : synfigapp::RENDER_OPENGL_FAST);
			if (work_area) work_area->queue_render();
		});

		Gtk::ToggleButton *cb_lt = Gtk::manage(new Gtk::ToggleButton(_("Light Table")));
		cb_lt->set_tooltip_text(_("Toggle Light Table (dim non-active layers)"));
		cb_lt->set_active(synfigapp::ArtLayers::get_light_table_config().enabled);
		cb_lt->signal_toggled().connect([this, cb_lt]() {
			synfigapp::ArtLayers::LightTableConfig lt = synfigapp::ArtLayers::get_light_table_config();
			lt.enabled = cb_lt->get_active();
			synfigapp::ArtLayers::set_light_table_config(lt);
			if (work_area) work_area->queue_render();
		});

		Gtk::ToggleButton *cb_onion = Gtk::manage(new Gtk::ToggleButton(_("Onion")));
		cb_onion->set_tooltip_text(_("Toggle Onion Skin in Camera View"));
		cb_onion->set_active(work_area && work_area->get_onion_skin());
		cb_onion->signal_toggled().connect([this, cb_onion]() {
			if (work_area) {
				work_area->set_onion_skin(cb_onion->get_active());
				work_area->queue_draw();
			}
		});

		Gtk::ToggleButton *cb_grid = Gtk::manage(new Gtk::ToggleButton(_("Grid")));
		cb_grid->set_tooltip_text(_("Toggle Grid / Field Chart in Camera View"));
		cb_grid->set_active(work_area && work_area->grid_status());
		cb_grid->signal_toggled().connect([this, cb_grid]() {
			if (work_area) {
				if (work_area->grid_status() != cb_grid->get_active())
					work_area->toggle_grid();
				work_area->queue_draw();
			}
		});

		Gtk::ToggleButton *cb_mask = Gtk::manage(new Gtk::ToggleButton(_("Safe Area")));
		cb_mask->set_tooltip_text(_("Show the title-safe and action-safe frames"));
		cb_mask->set_active(synfigapp::ViewControls::instance().grid().show_safe_area);
		cb_mask->signal_toggled().connect([this, cb_mask]() {
			synfigapp::ViewControls::instance().grid().show_safe_area = cb_mask->get_active();
			synfigapp::ViewControls::instance().notify_changed();
			if (work_area) work_area->queue_draw();
		});

		Gtk::Button *cb_reset = Gtk::manage(new Gtk::Button(_("Reset View")));
		cb_reset->set_tooltip_text(_("Reset Camera View pan, zoom and rotation (Shift+X)"));
		cb_reset->signal_clicked().connect([this]() {
			synfigapp::ViewControls::instance().transform().rotation_deg = 0.0;
			synfigapp::ViewControls::instance().notify_changed();
			if (work_area) work_area->zoom_fit();
		});

		Gtk::ToggleButton *cb_snd = Gtk::manage(new Gtk::ToggleButton(_("Sound")));
		cb_snd->set_tooltip_text(_("Enable Sound in Playback (A/V sync)"));
		cb_snd->set_active(synfigapp::SoundManager::instance().is_playback_sound_enabled());
		cb_snd->signal_toggled().connect([this, cb_snd]() {
			synfigapp::SoundManager::instance().set_playback_sound_enabled(cb_snd->get_active());
			if (!cb_snd->get_active())
				soundProcessor.set_playing(false);
		});

		Gtk::ToggleButton *cb_scrub = Gtk::manage(new Gtk::ToggleButton(_("Scrub")));
		cb_scrub->set_tooltip_text(_("Enable Sound Scrubbing when dragging playhead"));
		cb_scrub->set_active(synfigapp::SoundManager::instance().is_sound_scrubbing_enabled());
		cb_scrub->signal_toggled().connect([cb_scrub]() {
			synfigapp::SoundManager::instance().set_sound_scrubbing_enabled(cb_scrub->get_active());
		});

		cam_bar->pack_start(*cb_render, false, false, 0);
		cam_bar->pack_start(*cb_lt,     false, false, 0);
		cam_bar->pack_start(*cb_onion,  false, false, 0);
		cam_bar->pack_start(*cb_grid,   false, false, 0);
		cam_bar->pack_start(*cb_mask,   false, false, 0);
		cam_bar->pack_start(*cb_reset,  false, false, 0);
		cam_bar->pack_end(*cb_scrub,    false, false, 0);
		cam_bar->pack_end(*cb_snd,      false, false, 0);
		cam_bar->show_all();
		cam_bar->set_no_show_all(true);
		cam_bar->set_visible(App::enable_mainwin_toolbar);
		stage_cam_bar_ = cam_bar;
	}

	timebar = Gtk::manage(new Gtk::Grid());
	timebar->attach(*cam_bar,   0, 0, 1, 1);
	timebar->attach(*controls,  0, 1, 1, 1);
	// Pérola: the transport lives in the mesa
	controls->set_no_show_all(true);
	controls->set_visible(App::enable_mainwin_toolbar);
	stage_controls_ = controls;
	timebar->attach(*timetrack, 0, 2, 1, 1);
	timebar->set_hexpand();
	timebar->show();

	return timebar;
}

Gtk::Widget *
CanvasView::create_work_area()
{
	work_area = manage(new WorkArea(canvas_interface_));
	work_area->set_instance(get_instance());
	work_area->set_canvas(get_canvas());
	work_area->set_canvas_view(this);
	work_area->set_progress_callback(get_ui_interface().get());
	work_area->signal_popup_menu().connect(sigc::mem_fun(*this, &CanvasView::popup_main_menu));
	work_area->set_hexpand();
	work_area->set_vexpand();
	work_area->show();

	// Short messages over the stage, such as why a command did nothing
	notice_label = manage(new Gtk::Label());
	notice_label->set_line_wrap(true);
	notice_label->set_margin_start(14);
	notice_label->set_margin_end(14);
	notice_label->set_margin_top(8);
	notice_label->set_margin_bottom(8);
	Gtk::Frame* frame = manage(new Gtk::Frame());
	frame->get_style_context()->add_class("stage-notice");
	frame->add(*notice_label);
	notice = manage(new Gtk::Revealer());
	notice->set_transition_type(Gtk::REVEALER_TRANSITION_TYPE_CROSSFADE);
	notice->set_halign(Gtk::ALIGN_CENTER);
	notice->set_valign(Gtk::ALIGN_START);
	notice->set_margin_top(36); // below the ruler
	notice->add(*frame);
	Gtk::Overlay* overlay = manage(new Gtk::Overlay());
	overlay->add(*work_area);
	overlay->add_overlay(*notice);
	overlay->set_overlay_pass_through(*notice, true);
	notice->show_all();
	overlay->show();
	build_stage_overlays();
	return overlay;
}

bool
CanvasView::activate_action(const std::string& name)
{
	if (!action_group) return false;
	Glib::RefPtr<Gtk::Action> action = action_group->get_action(name);
	if (!action) return false;
	action->activate();
	return true;
}

void
CanvasView::build_stage_overlays()
{
	Gtk::Overlay& stage = work_area->get_stage_overlay();
	auto add_class = [](Gtk::Widget& w, const char* c) { w.get_style_context()->add_class(c); };

	// Top left: what the stage shows ("Camera") and the scene size and frame rate
	Gtk::Widget* camera_sub = nullptr;
	Gtk::Label* camera_title = nullptr;
	{
		auto box = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 2));
		box->set_halign(Gtk::ALIGN_START);
		box->set_valign(Gtk::ALIGN_START);
		box->set_margin_start(14);
		box->set_margin_top(12);
		auto title = Gtk::manage(new Gtk::Label(_("Camera")));
		camera_title = title;
		title->set_halign(Gtk::ALIGN_START);
		add_class(*title, "lb-palco-titulo");
		auto sub = Gtk::manage(new Gtk::Label());
		sub->set_halign(Gtk::ALIGN_START);
		add_class(*sub, "lb-palco-sub");
		box->pack_start(*title, false, false, 0);
		box->pack_start(*sub, false, false, 0);
		auto refresh = [this, sub]() {
			const synfig::RendDesc& rd = get_canvas()->rend_desc();
			sub->set_text(synfig::strprintf(_("%d × %d, %s fps"), rd.get_w(), rd.get_h(),
				synfig::strprintf("%g", rd.get_frame_rate()).c_str()));
		};
		refresh();
		canvas_interface()->signal_rend_desc_changed().connect(refresh);
		camera_sub = sub;
		box->show_all();
		stage.add_overlay(*box);
		stage.set_overlay_pass_through(*box, true);
	}

	// Bottom left: onion skin card, then the safe area and 12 field chart buttons
	Gtk::Widget* bottom_left = nullptr;
	Gtk::ToggleButton* safe_button = nullptr;
	Gtk::ToggleButton* field_button = nullptr;
	{
		auto col = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 6));
		col->set_halign(Gtk::ALIGN_START);
		col->set_valign(Gtk::ALIGN_END);
		col->set_margin_start(14);
		col->set_margin_bottom(12);
		col->set_size_request(200, -1);

		auto card = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 4));
		add_class(*card, "lb-palco-cartao");
		add_class(*card, "lb-onion-card");
		auto row1 = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
		auto name = Gtk::manage(new Gtk::Label(_("Onion skin")));
		name->set_halign(Gtk::ALIGN_START);
		add_class(*name, "lb-palco-nome");
		auto sw = Gtk::manage(new Gtk::Switch());
		sw->set_valign(Gtk::ALIGN_CENTER);
		sw->set_tooltip_text(_("Show Onion Skin"));
		row1->pack_start(*name, true, true, 0);
		row1->pack_end(*sw, false, false, 0);

		// "2 before" and "2 after": open the onion skin options
		auto counts = Gtk::manage(new Gtk::Button());
		counts->set_relief(Gtk::RELIEF_NONE);
		add_class(*counts, "lb-onion-counts");
		counts->set_tooltip_text(_("Onion Skin Options"));
		auto crow = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 6));
		auto dot = [&](const char* cls) {
			auto d = Gtk::manage(new Gtk::Box());
			d->set_size_request(10, 10);
			d->set_valign(Gtk::ALIGN_CENTER);
			add_class(*d, "lb-onion-dot");
			add_class(*d, cls);
			return d;
		};
		auto past = Gtk::manage(new Gtk::Label());
		auto future = Gtk::manage(new Gtk::Label());
		add_class(*past, "lb-palco-sub");
		add_class(*future, "lb-palco-sub");
		crow->pack_start(*dot("antes"), false, false, 0);
		crow->pack_start(*past, false, false, 0);
		crow->pack_end(*future, false, false, 0);
		crow->pack_end(*dot("depois"), false, false, 0);
		counts->add(*crow);
		counts->signal_clicked().connect([this, counts]() {
			auto it = side_popovers_.find("onion");
			if (it == side_popovers_.end() || !it->second) return;
			Gtk::Popover* pop = it->second;
			Gtk::Widget* owner = pop->get_relative_to();
			const Gtk::PositionType pos = pop->get_position();
			pop->set_relative_to(*counts);
			pop->set_position(Gtk::POS_TOP);
			auto conn = std::make_shared<sigc::connection>();
			*conn = pop->signal_closed().connect([pop, owner, pos, conn]() {
				conn->disconnect();
				if (owner) pop->set_relative_to(*owner);
				pop->set_position(pos);
			});
			pop->popup();
		});

		card->pack_start(*row1, false, false, 0);
		card->pack_start(*counts, false, false, 0);

		auto syncing = std::make_shared<bool>(false);
		auto refresh = [this, sw, past, future, syncing]() {
			*syncing = true;
			sw->set_active(work_area->get_onion_skin());
			past->set_text(synfig::strprintf(_("%d before"), work_area->get_onion_skins()[0]));
			future->set_text(synfig::strprintf(_("%d after"), work_area->get_onion_skins()[1]));
			*syncing = false;
		};
		refresh();
		work_area->signal_onion_skin_changed().connect(refresh);
		sw->property_active().signal_changed().connect([this, sw, syncing]() {
			if (*syncing || sw->get_active() == work_area->get_onion_skin()) return;
			toggle_onion_skin();
		});

		auto buttons = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
		buttons->set_homogeneous(true);
		auto safe = Gtk::manage(new Gtk::ToggleButton(_("Safe Area")));
		safe->set_tooltip_text(_("Show the title-safe and action-safe frames"));
		add_class(*safe, "lb-palco-botao");
		add_class(*safe, "esquerda");
		auto field = Gtk::manage(new Gtk::ToggleButton(_("12 Field")));
		field->set_tooltip_text(_("Show the 12 field chart"));
		add_class(*field, "lb-palco-botao");
		add_class(*field, "direita");
		buttons->pack_start(*safe, true, true, 0);
		buttons->pack_start(*field, true, true, 0);

		auto vc_sync = std::make_shared<bool>(false);
		auto vc_refresh = [this, safe, field, vc_sync]() {
			*vc_sync = true;
			auto& g = synfigapp::ViewControls::instance().grid();
			safe->set_active(g.show_safe_area);
			field->set_active(g.kind == synfigapp::GRID_FIELD_12 && work_area->grid_status());
			*vc_sync = false;
		};
		vc_refresh();
		synfigapp::ViewControls::instance().signal_changed().connect(sigc::track_obj(vc_refresh, *this));
		safe->signal_toggled().connect([this, safe, vc_sync]() {
			if (*vc_sync) return;
			synfigapp::ViewControls::instance().grid().show_safe_area = safe->get_active();
			synfigapp::ViewControls::instance().notify_changed();
			work_area->queue_draw();
		});
		field->signal_toggled().connect([this, field, vc_sync]() {
			if (*vc_sync) return;
			auto& g = synfigapp::ViewControls::instance().grid();
			g.kind = field->get_active() ? synfigapp::GRID_FIELD_12 : synfigapp::GRID_SQUARE;
			if (work_area->grid_status() != field->get_active())
				toggle_show_grid();
			synfigapp::ViewControls::instance().notify_changed();
			work_area->queue_draw();
		});

		col->pack_start(*card, false, false, 0);
		col->pack_start(*buttons, false, false, 0);
		col->show_all();
		stage.add_overlay(*col);
		bottom_left = col;
		safe_button = safe;
		field_button = field;
	}

	// Top right, beside the Xsheet (screen 04): the same toggles in one row
	{
		auto row = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
		row->set_halign(Gtk::ALIGN_END);
		row->set_valign(Gtk::ALIGN_START);
		row->set_margin_end(14);
		row->set_margin_top(3); // centred on the "Camera" title, as in screen 04
		auto onion = Gtk::manage(new Gtk::ToggleButton());
		add_class(*onion, "lb-palco-botao");
		add_class(*onion, "inicio");
		onion->set_tooltip_text(_("Show Onion Skin"));
		auto content = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 7));
		content->pack_start(*Gtk::manage(new Gtk::Label(_("Onion skin"))), false, false, 0);
		auto dot = [&](const char* cls) {
			auto d = Gtk::manage(new Gtk::Box());
			d->set_size_request(12, 12);
			d->set_valign(Gtk::ALIGN_CENTER);
			add_class(*d, "lb-onion-dot");
			add_class(*d, cls);
			return d;
		};
		auto past = Gtk::manage(new Gtk::Label());
		auto future = Gtk::manage(new Gtk::Label());
		content->pack_start(*dot("antes"), false, false, 0);
		content->pack_start(*past, false, false, 0);
		content->pack_start(*dot("depois"), false, false, 0);
		content->pack_start(*future, false, false, 0);
		onion->add(*content);
		auto safe2 = Gtk::manage(new Gtk::ToggleButton(_("Safe Area")));
		add_class(*safe2, "lb-palco-botao");
		add_class(*safe2, "meio");
		auto field2 = Gtk::manage(new Gtk::ToggleButton(_("12 Field")));
		add_class(*field2, "lb-palco-botao");
		add_class(*field2, "fim");
		for (Gtk::Widget* w : std::vector<Gtk::Widget*>{ onion, safe2, field2 })
			row->pack_start(*w, false, false, 0);

		auto syncing = std::make_shared<bool>(false);
		auto refresh = [this, onion, past, future, safe2, field2, syncing]() {
			*syncing = true;
			onion->set_active(work_area->get_onion_skin());
			past->set_text(synfig::strprintf("%d", work_area->get_onion_skins()[0]));
			future->set_text(synfig::strprintf("%d", work_area->get_onion_skins()[1]));
			auto& g = synfigapp::ViewControls::instance().grid();
			safe2->set_active(g.show_safe_area);
			field2->set_active(g.kind == synfigapp::GRID_FIELD_12 && work_area->grid_status());
			*syncing = false;
		};
		refresh();
		work_area->signal_onion_skin_changed().connect(refresh);
		synfigapp::ViewControls::instance().signal_changed().connect(sigc::track_obj(refresh, *this));
		onion->signal_toggled().connect([this, onion, syncing]() {
			if (*syncing || onion->get_active() == work_area->get_onion_skin()) return;
			toggle_onion_skin();
		});
		safe2->signal_toggled().connect([safe2, safe_button, syncing]() { if (!*syncing && safe_button) safe_button->set_active(safe2->get_active()); });
		field2->signal_toggled().connect([field2, field_button, syncing]() { if (!*syncing && field_button) field_button->set_active(field2->get_active()); });
		row->show_all_children();
		row->set_no_show_all(true);
		row->hide();
		stage.add_overlay(*row);
		if (App::main_window)
			App::main_window->signal_wide_panel().connect(sigc::track_obj([bottom_left, camera_sub, row](bool wide) {
				if (App::main_window && App::main_window->get_drawing_focus()) return;
				if (bottom_left) bottom_left->set_visible(!wide);
				if (camera_sub) camera_sub->set_visible(!wide);
				row->set_visible(wide);
			}, *this));
	}

	// Bottom right: zoom pill (- 36% + Fit)
	Gtk::Widget* zoom_pill = nullptr;
	{
		auto pill = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 2));
		zoom_pill = pill;
		add_class(*pill, "lb-palco-cartao");
		add_class(*pill, "lb-zoom-pill");
		pill->set_halign(Gtk::ALIGN_END);
		pill->set_valign(Gtk::ALIGN_END);
		pill->set_margin_end(14);
		pill->set_margin_bottom(12);
		auto mk = [&](const Glib::ustring& text, const Glib::ustring& tip) {
			auto b = Gtk::manage(new Gtk::Button(text));
			b->set_relief(Gtk::RELIEF_NONE);
			b->set_tooltip_text(tip);
			add_class(*b, "lb-palco-botao");
			return b;
		};
		auto minus = mk("\u2212", _("Zoom Out"));
		auto pct = Gtk::manage(new Gtk::Label());
		add_class(*pct, "lb-zoom-valor");
		pct->set_width_chars(5);
		auto plus = mk("+", _("Zoom In"));
		auto fit = mk(_("Fit"), _("Best Fit"));
		minus->signal_clicked().connect([this]() { work_area->zoom_out(); });
		plus->signal_clicked().connect([this]() { work_area->zoom_in(); });
		fit->signal_clicked().connect([this]() { work_area->zoom_fit(); });
		pill->pack_start(*minus, false, false, 0);
		pill->pack_start(*pct, false, false, 0);
		pill->pack_start(*plus, false, false, 0);
		pill->pack_start(*fit, false, false, 0);
		auto refresh = [this, pct]() {
			pct->set_text(synfig::strprintf("%d%%", (int)std::round(work_area->get_zoom() * 100.0)));
		};
		refresh();
		work_area->signal_view_window_changed().connect(refresh);
		pill->show_all();
		stage.add_overlay(*pill);
	}

	// Compositing screen (10): the scene with and without its effects, side by side
	stage_compare_.reset(new StageCompare(*this, stage));
	if (App::main_window) stage_compare_->set_mode(App::main_window->mode_ == "compositing");

	// Rig screen (05): a small stage with only its title and the rulers
	if (App::main_window) {
		App::main_window->signal_mode_changed().connect(sigc::track_obj(
			[this, bottom_left, camera_sub, camera_title, zoom_pill](const std::string& mode) {
				const bool rig = mode == "rig", compositing = mode == "compositing", sound = mode == "sound";
				if (stage_compare_) stage_compare_->set_mode(compositing);
				for (Gtk::Widget* w : { bottom_left, camera_sub })
					if (w) w->set_visible(!rig && !compositing && !sound);
				if (zoom_pill) zoom_pill->set_visible(!rig && !compositing);
				if (camera_title) {
					camera_title->set_visible(!compositing);
					camera_title->set_text(rig ? _("Camera, with bones") : _("Camera"));
				}
			}, *this));
	}
}

Gtk::ToolButton*
CanvasView::create_action_toolbutton(const Glib::RefPtr<Gtk::Action> &action)
{
	Gtk::ToolButton *button = Gtk::manage(new Gtk::ToolButton());
	button->set_related_action(action);
	button->show();
	return button;
}

Gtk::SeparatorToolItem*
CanvasView::create_tool_separator()
{
	Gtk::SeparatorToolItem *separator = Gtk::manage(new Gtk::SeparatorToolItem());
	separator->show();
	return separator;
}

void CanvasView::toggle_render_combobox()
{
	App::navigator_renderer = App::workarea_renderer = render_combobox->get_active_id();

	App::save_settings();
	App::setup_changed();
}

Gtk::Widget*
CanvasView::create_top_toolbar()
{
	top_toolbar = manage(new Gtk::Toolbar());
	top_toolbar->set_icon_size(Gtk::IconSize::from_name("synfig-small_icon_16x16"));
	top_toolbar->set_toolbar_style(Gtk::TOOLBAR_ICONS);
	top_toolbar->set_show_arrow(true);
	top_toolbar->get_style_context()->add_class("lb-view-toolbar");

	// File buttons
	if (App::show_file_toolbar) {
		top_toolbar->append(*create_action_toolbutton(App::ui_manager()->get_action("/toolbar-main/new")));
		top_toolbar->append(*create_action_toolbutton(App::ui_manager()->get_action("/toolbar-main/open")));
		top_toolbar->append(*create_action_toolbutton(action_group->get_action("save")));
		top_toolbar->append(*create_action_toolbutton(action_group->get_action("save-as")));
		top_toolbar->append(*create_action_toolbutton(App::ui_manager()->get_action("/toolbar-main/save-all")));

		// Separator
		top_toolbar->append( *create_tool_separator() );
	}

	// Undo/Redo buttons
	top_toolbar->append(*create_action_toolbutton(App::ui_manager()->get_action("/toolbar-main/undo")));
	top_toolbar->append(*create_action_toolbutton(App::ui_manager()->get_action("/toolbar-main/redo")));

	// Separator
	top_toolbar->append(*create_tool_separator());

	{ // Preview Settings dialog button
		preview_options_button = Gtk::manage(new Gtk::ToolButton());
		preview_options_button->set_icon_name("preview_options_icon");
		preview_options_button->signal_clicked().connect(
			sigc::mem_fun(*this,&CanvasView::on_preview_option));
		preview_options_button->set_label(_("Preview"));
		preview_options_button->set_tooltip_text(_("Shows the Preview Settings Dialog"));
		preview_options_button->show();

		top_toolbar->append(*preview_options_button);
	}

	{ // Render Settings dialog button
		render_options_button = Gtk::manage(new Gtk::ToolButton());
		render_options_button->set_icon_name("render_options_icon");
		render_options_button->signal_clicked().connect(
			sigc::mem_fun0(render_settings,&RenderSettings::present));
		render_options_button->set_label(_("Render"));
		render_options_button->set_tooltip_text(_("Shows the Render Settings Dialog"));
		render_options_button->show();

		top_toolbar->append(*render_options_button);
	}

	// Separator
	top_toolbar->append(*create_tool_separator());

	{ // Refresh button
		refreshbutton = Gtk::manage(new Gtk::ToolButton());
		refreshbutton->set_icon_name("view-refresh");
		refreshbutton->signal_clicked().connect(SLOT_EVENT(EVENT_REFRESH));
		refreshbutton->set_label(_("Refresh"));
		refreshbutton->set_tooltip_text( _("Refresh workarea"));
		refreshbutton->show();

		top_toolbar->append(*refreshbutton);
	}

	{ // Rendering mode ComboBox
		render_combobox = Gtk::manage(new class Gtk::ComboBoxText());
		render_combobox->append("software-draft", _("Draft"));
		if (synfig::rendering::Renderer::get_renderers().count("gl") != 0)
			render_combobox->append("gl", _("GL"));
#ifdef WITH_WGPU
		if (synfig::rendering::Renderer::get_renderers().count("gpu-preview") != 0)
			render_combobox->append("gpu-preview", _("GPU Preview"));
		if (synfig::rendering::Renderer::get_renderers().count("gpu") != 0)
			render_combobox->append("gpu", _("GPU"));
#endif
		render_combobox->append("software-preview", _("Preview"));
		render_combobox->append("software", _("Final"));
		render_combobox->signal_changed().connect(sigc::mem_fun(*this, &CanvasView::toggle_render_combobox));
		render_combobox->set_tooltip_text(_("Select rendering mode"));
		String initial_renderer = App::workarea_renderer;
		if (initial_renderer.empty()) {
#ifdef WITH_WGPU
			if (synfig::rendering::RendererWGPU::is_hardware_available())
				initial_renderer = "gpu-preview";
			else
#endif
				initial_renderer = "software-preview";
		}
		if (!render_combobox->set_active_id(initial_renderer))
			render_combobox->set_active_id("software-preview");
		render_combobox->show();
		auto container = Gtk::manage(new class Gtk::ToolItem());
		container->add(*render_combobox);

		container->show();
		top_toolbar->add(*container);
	}

	{ // Background rendering button
		background_rendering_button = Gtk::manage(new Gtk::ToggleToolButton());
		background_rendering_button->set_active(work_area->get_background_rendering());
		background_rendering_button->set_icon_name("background_rendering_icon");
		background_rendering_button->signal_toggled().connect(
			sigc::mem_fun(*this, &CanvasView::toggle_background_rendering));
		background_rendering_button->set_label(_("Background rendering"));
		background_rendering_button->set_tooltip_text(_("Render future and past frames in background when enabled"));
		background_rendering_button->show();

		top_toolbar->append(*background_rendering_button);
	}

	// Separator
	top_toolbar->append(*create_tool_separator());

	// ResolutionDial widget
	resolutiondial_->update_lowres(work_area->get_low_resolution_flag());
	resolutiondial_->signal_increase_resolution().connect(
		sigc::mem_fun(*this, &CanvasView::decrease_low_res_pixel_size));
	resolutiondial_->signal_decrease_resolution().connect(
		sigc::mem_fun(*this, &CanvasView::increase_low_res_pixel_size));
	resolutiondial_->signal_use_low_resolution().connect(
		sigc::mem_fun(*this, &CanvasView::toggle_low_res_pixel_flag));
	resolutiondial_->insert_to_toolbar(*top_toolbar);

	// Separator
	top_toolbar->append(*create_tool_separator());

	{ // Onion skin toggle button
		onion_skin = Gtk::manage(new Gtk::ToggleToolButton());
		onion_skin->set_active(work_area->get_onion_skin());
		onion_skin->set_icon_name("onion_skin_icon");
		onion_skin->signal_toggled().connect(
			sigc::mem_fun(*this, &CanvasView::toggle_onion_skin));
		onion_skin->set_label(_("Onion Skin"));
		onion_skin->set_tooltip_text(_("Show Onion Skin when enabled"));
		onion_skin->show();

		top_toolbar->append(*onion_skin);
	}

	{ // Past onion skin spin button
		past_onion_spin=Gtk::manage(new class Gtk::SpinButton(past_onion_adjustment_));
		past_onion_spin->set_value(work_area->get_onion_skins()[0]);
		past_onion_spin->signal_value_changed().connect(
			sigc::mem_fun(*this, &CanvasView::set_onion_skins));
		past_onion_spin->set_tooltip_text(_("Past Onion Skins"));
		past_onion_spin->show();

		Gtk::ToolItem *toolitem = Gtk::manage(new Gtk::ToolItem());
		toolitem->add(*past_onion_spin);
		toolitem->set_is_important(true);
		toolitem->show();

		top_toolbar->append(*toolitem);
	}

	{ // Future onion skin spin button
		future_onion_spin=Gtk::manage(new class Gtk::SpinButton(future_onion_adjustment_));
		future_onion_spin->set_value(work_area->get_onion_skins()[1]);
		future_onion_spin->signal_value_changed().connect(
			sigc::mem_fun(*this, &CanvasView::set_onion_skins));
		future_onion_spin->set_tooltip_text(_("Future Onion Skins"));
		future_onion_spin->show();

		Gtk::ToolItem *toolitem = Gtk::manage(new Gtk::ToolItem());
		toolitem->add(*future_onion_spin);
		toolitem->set_is_important(true);
		toolitem->show();

		top_toolbar->append(*toolitem);
	}

	{ // Onion skin on Keyframes/Frames toggle button
		onion_skin_keyframes = Gtk::manage(new Gtk::ToggleToolButton());
		onion_skin_keyframes->set_active(work_area->get_onion_skin_keyframes());
		onion_skin_keyframes->set_icon_name("keyframe_icon");
		onion_skin_keyframes->signal_toggled().connect(
			sigc::mem_fun(*this, &CanvasView::toggle_onion_skin_keyframes));
		onion_skin_keyframes->set_label(_("Keyframes"));
		onion_skin_keyframes->set_tooltip_text(_("Show Onion Skin on Keyframes when enabled, on Frames when disabled"));
		onion_skin_keyframes->show();

		top_toolbar->append(*onion_skin_keyframes);
	}

	{ // Shift & Trace interactive edit mode toggle button
		shift_trace_button = Gtk::manage(new Gtk::ToggleToolButton());
		shift_trace_button->set_active(work_area->get_shift_trace_edit_mode());
		shift_trace_button->set_icon_name("tool_rotate_icon");
		shift_trace_button->signal_toggled().connect(
			sigc::mem_fun(*this, &CanvasView::toggle_shift_trace));
		shift_trace_button->set_label(_("Shift & Trace"));
		shift_trace_button->set_tooltip_text(_("Shift & Trace: temporarily move and rotate onion skin reference frames on canvas (never alters file or final render)"));
		shift_trace_button->show();

		top_toolbar->append(*shift_trace_button);
	}

	{ // Advanced Onion Skin & Shift & Trace popover menu button
		onion_options_button = Gtk::manage(new Gtk::MenuButton());
		onion_options_button->set_image_from_icon_name("pan-down-symbolic", Gtk::ICON_SIZE_SMALL_TOOLBAR);
		onion_options_button->set_relief(Gtk::RELIEF_NONE);
		onion_options_button->set_tooltip_text(_("Onion Skin, Light Table & Shift & Trace Settings"));

		onion_options_popover = Gtk::manage(new Gtk::Popover(*onion_options_button));
		onion_options_popover->set_border_width(10);
		onion_options_popover->signal_show().connect(
			sigc::mem_fun(*this, &CanvasView::refresh_onion_skin_ui));

		Gtk::Grid *grid = Gtk::manage(new Gtk::Grid());
		grid->set_row_spacing(6);
		grid->set_column_spacing(8);

		int row = 0;

		Gtk::Label *os_header = Gtk::manage(new Gtk::Label());
		os_header->set_markup(strprintf("<b>%s</b>", _("Onion Skin Appearance")));
		os_header->set_halign(Gtk::ALIGN_START);
		grid->attach(*os_header, 0, row++, 2, 1);

		onion_tint_check = Gtk::manage(new Gtk::CheckButton(_("Tint past / future frames")));
		onion_tint_check->signal_toggled().connect(
			sigc::mem_fun(*this, &CanvasView::on_onion_options_changed));
		grid->attach(*onion_tint_check, 0, row++, 2, 1);

		Gtk::Box *color_box = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
		Gtk::Label *past_lbl = Gtk::manage(new Gtk::Label(_("Past:")));
		onion_past_color_btn = Gtk::manage(new Gtk::ColorButton());
		onion_past_color_btn->set_title(_("Past Onion Skin Color"));
		onion_past_color_btn->signal_color_set().connect(
			sigc::mem_fun(*this, &CanvasView::on_onion_options_changed));

		Gtk::Label *future_lbl = Gtk::manage(new Gtk::Label(_("Future:")));
		onion_future_color_btn = Gtk::manage(new Gtk::ColorButton());
		onion_future_color_btn->set_title(_("Future Onion Skin Color"));
		onion_future_color_btn->signal_color_set().connect(
			sigc::mem_fun(*this, &CanvasView::on_onion_options_changed));

		color_box->pack_start(*past_lbl, Gtk::PACK_SHRINK);
		color_box->pack_start(*onion_past_color_btn, Gtk::PACK_SHRINK);
		color_box->pack_start(*future_lbl, Gtk::PACK_SHRINK);
		color_box->pack_start(*onion_future_color_btn, Gtk::PACK_SHRINK);
		grid->attach(*color_box, 0, row++, 2, 1);

		Gtk::Label *op_lbl = Gtk::manage(new Gtk::Label(_("Opacity:")));
		op_lbl->set_halign(Gtk::ALIGN_START);
		onion_opacity_scale = Gtk::manage(new Gtk::Scale(Gtk::ORIENTATION_HORIZONTAL));
		onion_opacity_scale->set_range(0.05, 1.0);
		onion_opacity_scale->set_increments(0.05, 0.10);
		onion_opacity_scale->set_digits(2);
		onion_opacity_scale->set_size_request(150, -1);
		onion_opacity_scale->signal_value_changed().connect(
			sigc::mem_fun(*this, &CanvasView::on_onion_options_changed));
		grid->attach(*op_lbl, 0, row, 1, 1);
		grid->attach(*onion_opacity_scale, 1, row++, 1, 1);

		Gtk::Label *falloff_lbl = Gtk::manage(new Gtk::Label(_("Falloff curve:")));
		falloff_lbl->set_halign(Gtk::ALIGN_START);
		onion_falloff_scale = Gtk::manage(new Gtk::Scale(Gtk::ORIENTATION_HORIZONTAL));
		onion_falloff_scale->set_range(0.25, 4.0);
		onion_falloff_scale->set_increments(0.1, 0.25);
		onion_falloff_scale->set_digits(2);
		onion_falloff_scale->set_size_request(150, -1);
		onion_falloff_scale->signal_value_changed().connect(
			sigc::mem_fun(*this, &CanvasView::on_onion_options_changed));
		grid->attach(*falloff_lbl, 0, row, 1, 1);
		grid->attach(*onion_falloff_scale, 1, row++, 1, 1);

		onion_outline_check = Gtk::manage(new Gtk::CheckButton(_("Outline only")));
		onion_outline_check->signal_toggled().connect(
			sigc::mem_fun(*this, &CanvasView::on_onion_options_changed));
		grid->attach(*onion_outline_check, 0, row++, 2, 1);

		onion_on_top_check = Gtk::manage(new Gtk::CheckButton(_("Show onion skin on top")));
		onion_on_top_check->signal_toggled().connect(
			sigc::mem_fun(*this, &CanvasView::on_onion_options_changed));
		grid->attach(*onion_on_top_check, 0, row++, 2, 1);

		Gtk::Separator *sep = Gtk::manage(new Gtk::Separator(Gtk::ORIENTATION_HORIZONTAL));
		grid->attach(*sep, 0, row++, 2, 1);

		Gtk::Label *st_header = Gtk::manage(new Gtk::Label());
		st_header->set_markup(strprintf("<b>%s</b>", Glib::Markup::escape_text(_("Shift & Trace")).c_str()));
		st_header->set_halign(Gtk::ALIGN_START);
		grid->attach(*st_header, 0, row++, 2, 1);

		shift_trace_apply_check = Gtk::manage(new Gtk::CheckButton(_("Apply Shift & Trace offsets")));
		shift_trace_apply_check->signal_toggled().connect(
			sigc::mem_fun(*this, &CanvasView::on_onion_options_changed));
		grid->attach(*shift_trace_apply_check, 0, row++, 2, 1);

		shift_trace_edit_check = Gtk::manage(new Gtk::CheckButton(_("Show move / rotate handles on canvas")));
		shift_trace_edit_check->signal_toggled().connect(
			sigc::mem_fun(*this, &CanvasView::on_onion_options_changed));
		grid->attach(*shift_trace_edit_check, 0, row++, 2, 1);

		Gtk::Label *ref_lbl = Gtk::manage(new Gtk::Label(_("Reference frame:")));
		ref_lbl->set_halign(Gtk::ALIGN_START);
		shift_trace_frame_combo = Gtk::manage(new Gtk::ComboBoxText());
		shift_trace_frame_combo->signal_changed().connect(
			sigc::mem_fun(*this, &CanvasView::on_shift_trace_frame_selected));
		grid->attach(*ref_lbl, 0, row, 1, 1);
		grid->attach(*shift_trace_frame_combo, 1, row++, 1, 1);

		Gtk::Box *reset_box = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 6));
		shift_trace_reset_frame_btn = Gtk::manage(new Gtk::Button(_("Reset Frame")));
		shift_trace_reset_frame_btn->signal_clicked().connect(
			sigc::mem_fun(*this, &CanvasView::on_shift_trace_reset_frame));
		shift_trace_reset_all_btn = Gtk::manage(new Gtk::Button(_("Reset All")));
		shift_trace_reset_all_btn->signal_clicked().connect(
			sigc::mem_fun(*this, &CanvasView::on_shift_trace_reset_all));
		reset_box->pack_start(*shift_trace_reset_frame_btn, Gtk::PACK_EXPAND_WIDGET);
		reset_box->pack_start(*shift_trace_reset_all_btn, Gtk::PACK_EXPAND_WIDGET);
		grid->attach(*reset_box, 0, row++, 2, 1);

		Gtk::Label *note_lbl = Gtk::manage(new Gtk::Label());
		note_lbl->set_markup(strprintf("<small><i>%s</i></small>", _("Temporary only — never alters saved file or final render.")));
		note_lbl->set_halign(Gtk::ALIGN_START);
		grid->attach(*note_lbl, 0, row++, 2, 1);

		// T7.4: Light Table Transparency & Art Layer Preview (display-only)
		Gtk::Separator *lt_sep = Gtk::manage(new Gtk::Separator(Gtk::ORIENTATION_HORIZONTAL));
		grid->attach(*lt_sep, 0, row++, 2, 1);

		Gtk::Label *lt_header = Gtk::manage(new Gtk::Label());
		lt_header->set_markup(strprintf("<b>%s</b>", Glib::Markup::escape_text(_("Light Table & Art Layer Preview")).c_str()));
		lt_header->set_halign(Gtk::ALIGN_START);
		grid->attach(*lt_header, 0, row++, 2, 1);

		Gtk::CheckButton *lt_enable_check = Gtk::manage(new Gtk::CheckButton(_("Light Table (Dim Other Layers)")));
		Gtk::CheckButton *lt_breakdown_check = Gtk::manage(new Gtk::CheckButton(_("Character Breakdown Trace Mode")));
		Gtk::Label *lt_op_lbl = Gtk::manage(new Gtk::Label(_("Light Table Opacity:")));
		lt_op_lbl->set_halign(Gtk::ALIGN_START);
		Gtk::Scale *lt_op_scale = Gtk::manage(new Gtk::Scale(Gtk::ORIENTATION_HORIZONTAL));
		lt_op_scale->set_range(0.05, 1.0);
		lt_op_scale->set_increments(0.05, 0.10);
		lt_op_scale->set_digits(2);
		lt_op_scale->set_size_request(150, -1);

		Gtk::Label *lt_art_op_lbl = Gtk::manage(new Gtk::Label(_("Art Layer Washout:")));
		lt_art_op_lbl->set_halign(Gtk::ALIGN_START);
		Gtk::Scale *lt_art_op_scale = Gtk::manage(new Gtk::Scale(Gtk::ORIENTATION_HORIZONTAL));
		lt_art_op_scale->set_range(0.05, 1.0);
		lt_art_op_scale->set_increments(0.05, 0.10);
		lt_art_op_scale->set_digits(2);
		lt_art_op_scale->set_size_request(150, -1);

		Gtk::Label *lt_preview_lbl = Gtk::manage(new Gtk::Label(_("Art Layer Preview:")));
		lt_preview_lbl->set_halign(Gtk::ALIGN_START);
		Gtk::ComboBoxText *lt_preview_combo = Gtk::manage(new Gtk::ComboBoxText());
		lt_preview_combo->append("0", _("Preview All Art Layers"));
		lt_preview_combo->append("1", _("Isolate Active Art Layer"));
		lt_preview_combo->append("2", _("Line Art + Colour Art"));
		lt_preview_combo->append("3", _("Active + Light Table"));

		Gtk::Box *art_quick_box = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 6));
		Gtk::Button *switch_color_btn = Gtk::manage(new Gtk::Button(_("Switch to Colour Art")));
		Gtk::Button *switch_line_btn = Gtk::manage(new Gtk::Button(_("Switch to Line Art")));
		art_quick_box->pack_start(*switch_color_btn, Gtk::PACK_EXPAND_WIDGET);
		art_quick_box->pack_start(*switch_line_btn, Gtk::PACK_EXPAND_WIDGET);

		auto sync_lt_ui = [this, lt_enable_check, lt_breakdown_check, lt_op_scale, lt_art_op_scale, lt_preview_combo]() {
			const bool prev = updating_onion_popover_;
			updating_onion_popover_ = true;
			const synfigapp::ArtLayers::LightTableConfig& lt = synfigapp::ArtLayers::get_light_table_config();
			lt_enable_check->set_active(lt.enabled);
			lt_breakdown_check->set_active(lt.breakdown_trace_mode);
			lt_op_scale->set_value(lt.other_layers_opacity);
			lt_art_op_scale->set_value(lt.art_layer_opacity);
			lt_preview_combo->set_active(static_cast<int>(synfigapp::ArtLayers::get_preview_mode()));
			updating_onion_popover_ = prev;
		};
		auto apply_lt_ui = [this, lt_enable_check, lt_breakdown_check, lt_op_scale, lt_art_op_scale, lt_preview_combo]() {
			if (updating_onion_popover_)
				return;
			synfigapp::ArtLayers::LightTableConfig lt = synfigapp::ArtLayers::get_light_table_config();
			lt.enabled = lt_enable_check->get_active();
			lt.breakdown_trace_mode = lt_breakdown_check->get_active();
			lt.other_layers_opacity = static_cast<float>(lt_op_scale->get_value());
			lt.art_layer_opacity = static_cast<float>(lt_art_op_scale->get_value());
			synfigapp::ArtLayers::set_light_table_config(lt);
			const int pm = std::max(0, lt_preview_combo->get_active_row_number());
			synfigapp::ArtLayers::set_preview_mode(static_cast<synfigapp::ArtLayers::PreviewMode>(pm));
		};

		sync_lt_ui();
		onion_options_popover->signal_show().connect(sync_lt_ui);
		lt_enable_check->signal_toggled().connect(apply_lt_ui);
		lt_breakdown_check->signal_toggled().connect(apply_lt_ui);
		lt_op_scale->signal_value_changed().connect(apply_lt_ui);
		lt_art_op_scale->signal_value_changed().connect(apply_lt_ui);
		lt_preview_combo->signal_changed().connect(apply_lt_ui);
		switch_color_btn->signal_clicked().connect([]() {
			synfigapp::ArtLayers::switch_to(synfigapp::ArtLayers::COLOR_ART);
		});
		switch_line_btn->signal_clicked().connect([]() {
			synfigapp::ArtLayers::switch_to(synfigapp::ArtLayers::LINE_ART);
		});

		grid->attach(*lt_enable_check, 0, row++, 2, 1);
		grid->attach(*lt_breakdown_check, 0, row++, 2, 1);
		grid->attach(*lt_op_lbl, 0, row, 1, 1);
		grid->attach(*lt_op_scale, 1, row++, 1, 1);
		grid->attach(*lt_art_op_lbl, 0, row, 1, 1);
		grid->attach(*lt_art_op_scale, 1, row++, 1, 1);
		grid->attach(*lt_preview_lbl, 0, row, 1, 1);
		grid->attach(*lt_preview_combo, 1, row++, 1, 1);
		grid->attach(*art_quick_box, 0, row++, 2, 1);

		grid->show_all();
		onion_options_popover->add(*grid);
		onion_options_button->set_popover(*onion_options_popover);
		side_popovers_["onion"] = onion_options_popover;
		onion_options_button->show();

		Gtk::ToolItem *toolitem = Gtk::manage(new Gtk::ToolItem());
		toolitem->add(*onion_options_button);
		toolitem->show();
		top_toolbar->append(*toolitem);
		add_popover_overflow_entry(toolitem, onion_options_button, onion_options_popover, top_toolbar, _("Onion Skin Options"));

		refresh_onion_skin_ui();
	}

	{ // T8.8: Harmony View, Grid/Field Chart, Render Modes, Onion Quick Count, Shift&Trace & Playback popover (GTK 4-safe)
		Gtk::MenuButton *view_btn = Gtk::manage(new Gtk::MenuButton());
		view_btn->set_label(_("View"));
		view_btn->set_relief(Gtk::RELIEF_NONE);
		view_btn->set_tooltip_text(_("View Rotation, Field Charts, Safe Area, Render Modes, Quick Onion Skin, Flipping & References"));

		Gtk::Popover *view_pop = Gtk::manage(new Gtk::Popover(*view_btn));
		view_pop->set_border_width(10);
		Gtk::Grid *vg = Gtk::manage(new Gtk::Grid());
		vg->set_row_spacing(5);
		vg->set_column_spacing(6);
		int vr = 0;

		// 1. View Rotation, Quick Close-up & Fullscreen
		Gtk::Label *rot_hdr = Gtk::manage(new Gtk::Label());
		rot_hdr->set_markup(strprintf("<b>%s</b>", Glib::Markup::escape_text(_("View & Navigation")).c_str()));
		rot_hdr->set_halign(Gtk::ALIGN_START);
		vg->attach(*rot_hdr, 0, vr++, 4, 1);

		Gtk::Button *rot_ccw = Gtk::manage(new Gtk::Button(_("Rot -15°")));
		Gtk::Button *rot_rst = Gtk::manage(new Gtk::Button(_("Reset Rot")));
		Gtk::Button *rot_cw  = Gtk::manage(new Gtk::Button(_("Rot +15°")));
		Gtk::Button *closeup = Gtk::manage(new Gtk::Button(_("Close-up")));
		rot_ccw->signal_clicked().connect([]() {
			synfigapp::ViewControls::instance().transform().rotate_ccw(15.0);
			synfigapp::ViewControls::instance().notify_changed();
		});
		rot_rst->signal_clicked().connect([]() {
			synfigapp::ViewControls::instance().transform().reset_rotation();
			synfigapp::ViewControls::instance().notify_changed();
		});
		rot_cw->signal_clicked().connect([]() {
			synfigapp::ViewControls::instance().transform().rotate_cw(15.0);
			synfigapp::ViewControls::instance().notify_changed();
		});
		closeup->signal_clicked().connect([this]() {
			if (work_area) {
				const double nz = synfigapp::ViewControls::instance().transform().toggle_quick_closeup(work_area->get_zoom());
				work_area->set_zoom(static_cast<float>(nz));
			}
		});
		vg->attach(*rot_ccw, 0, vr, 1, 1);
		vg->attach(*rot_rst, 1, vr, 1, 1);
		vg->attach(*rot_cw,  2, vr, 1, 1);
		vg->attach(*closeup, 3, vr++, 1, 1);

		// Render Mode & Auto Render / Render Current Frame
		Gtk::Label *rm_lbl = Gtk::manage(new Gtk::Label(_("Render Mode:")));
		rm_lbl->set_halign(Gtk::ALIGN_START);
		Gtk::ComboBoxText *rm_combo = Gtk::manage(new Gtk::ComboBoxText());
		rm_combo->append("0", _("Normal"));
		rm_combo->append("1", _("OpenGL Fast View"));
		rm_combo->append("2", _("Matte View"));
		rm_combo->append("3", _("Show Strokes"));
		rm_combo->append("4", _("Strokes + Colour Wash"));
		rm_combo->set_active(static_cast<int>(synfigapp::ViewControls::instance().render_mode()));
		rm_combo->signal_changed().connect([this, rm_combo]() {
			const int idx = std::max(0, rm_combo->get_active_row_number());
			synfigapp::ViewControls::instance().set_render_mode(static_cast<synfigapp::ViewportRenderMode>(idx));
			if (work_area)
				work_area->queue_draw();
		});
		Gtk::CheckButton *auto_ren = Gtk::manage(new Gtk::CheckButton(_("Auto Render")));
		auto_ren->set_active(synfigapp::ViewControls::instance().auto_render());
		auto_ren->signal_toggled().connect([auto_ren]() {
			synfigapp::ViewControls::instance().set_auto_render(auto_ren->get_active());
		});
		Gtk::Button *ren_cur = Gtk::manage(new Gtk::Button(_("Render Frame")));
		ren_cur->signal_clicked().connect([this]() {
			synfigapp::ViewControls::instance().request_render_current_frame();
			if (work_area)
				work_area->queue_render(true);
		});
		vg->attach(*rm_lbl,   0, vr, 1, 1);
		vg->attach(*rm_combo, 1, vr++, 3, 1);
		vg->attach(*auto_ren, 0, vr, 2, 1);
		vg->attach(*ren_cur,  2, vr++, 2, 1);

		// 2. Grid, Field Chart (12 / 16), Safe Area & Proportion Grid
		vg->attach(*Gtk::manage(new Gtk::Separator(Gtk::ORIENTATION_HORIZONTAL)), 0, vr++, 4, 1);
		Gtk::Label *grid_lbl = Gtk::manage(new Gtk::Label(_("Grid / Field Chart:")));
		grid_lbl->set_halign(Gtk::ALIGN_START);
		Gtk::ComboBoxText *grid_combo = Gtk::manage(new Gtk::ComboBoxText());
		grid_combo->append("0", _("Square Grid"));
		grid_combo->append("1", _("12 Field Chart"));
		grid_combo->append("2", _("16 Field Chart"));
		grid_combo->append("3", _("Proportion Grid"));
		grid_combo->set_active(static_cast<int>(synfigapp::ViewControls::instance().grid().kind));
		grid_combo->signal_changed().connect([grid_combo]() {
			synfigapp::ViewControls::instance().grid().kind = static_cast<synfigapp::GridKind>(std::max(0, grid_combo->get_active_row_number()));
			synfigapp::ViewControls::instance().notify_changed();
		});
		Gtk::CheckButton *safe_chk = Gtk::manage(new Gtk::CheckButton(_("Safe Area")));
		safe_chk->set_active(synfigapp::ViewControls::instance().grid().show_safe_area);
		safe_chk->signal_toggled().connect([safe_chk]() {
			synfigapp::ViewControls::instance().grid().show_safe_area = safe_chk->get_active();
			synfigapp::ViewControls::instance().notify_changed();
		});
		Gtk::CheckButton *outline_chk = Gtk::manage(new Gtk::CheckButton(_("Grid Outline Only")));
		outline_chk->set_active(synfigapp::ViewControls::instance().grid().outline_only);
		outline_chk->signal_toggled().connect([outline_chk]() {
			synfigapp::ViewControls::instance().grid().outline_only = outline_chk->get_active();
			synfigapp::ViewControls::instance().notify_changed();
		});
		Gtk::SpinButton *prop_spin = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(3.0, 2.0, 16.0, 1.0, 1.0)));
		prop_spin->set_tooltip_text(_("Proportion Grid divisions"));
		prop_spin->signal_value_changed().connect([prop_spin]() {
			synfigapp::ViewControls::instance().grid().proportion_divisions = static_cast<int>(prop_spin->get_value());
			synfigapp::ViewControls::instance().notify_changed();
		});
		vg->attach(*grid_lbl,    0, vr, 1, 1);
		vg->attach(*grid_combo,  1, vr++, 3, 1);
		vg->attach(*safe_chk,    0, vr, 1, 1);
		vg->attach(*outline_chk, 1, vr, 2, 1);
		vg->attach(*prop_spin,   3, vr++, 1, 1);

		// 3. Onion Skin Quick Counts (0/1/2/3) & Shift & Trace Pegs / Crosshair
		vg->attach(*Gtk::manage(new Gtk::Separator(Gtk::ORIENTATION_HORIZONTAL)), 0, vr++, 4, 1);
		Gtk::Box *os_quick = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 4));
		os_quick->pack_start(*Gtk::manage(new Gtk::Label(_("Onion Count:"))), Gtk::PACK_SHRINK);
		for (int qc = 0; qc <= 3; ++qc) {
			Gtk::Button *qb = Gtk::manage(new Gtk::Button(strprintf("%d", qc)));
			qb->signal_clicked().connect([this, qc]() {
				synfigapp::ViewControls::instance().advanced_onion().set_quick_count(qc);
				if (work_area) {
					int counts[2] = { qc, qc };
					work_area->set_onion_skins(counts);
					work_area->set_onion_skin(qc > 0);
				}
			});
			os_quick->pack_start(*qb, Gtk::PACK_EXPAND_WIDGET);
		}
		vg->attach(*os_quick, 0, vr++, 4, 1);

		Gtk::CheckButton *pegs_chk = Gtk::manage(new Gtk::CheckButton(_("Shift & Trace Pegs")));
		pegs_chk->set_active(synfigapp::ViewControls::instance().shift_trace().show_pegs);
		pegs_chk->signal_toggled().connect([pegs_chk]() {
			synfigapp::ViewControls::instance().shift_trace().show_pegs = pegs_chk->get_active();
			synfigapp::ViewControls::instance().notify_changed();
		});
		Gtk::CheckButton *xhair_chk = Gtk::manage(new Gtk::CheckButton(_("Crosshair")));
		xhair_chk->set_active(synfigapp::ViewControls::instance().shift_trace().show_crosshair);
		xhair_chk->signal_toggled().connect([xhair_chk]() {
			synfigapp::ViewControls::instance().shift_trace().show_crosshair = xhair_chk->get_active();
			synfigapp::ViewControls::instance().notify_changed();
		});
		vg->attach(*pegs_chk,  0, vr, 2, 1);
		vg->attach(*xhair_chk, 2, vr++, 2, 1);

		// 4. Flipping, Mini Playback, Render & Play, and Reference Snapshot
		vg->attach(*Gtk::manage(new Gtk::Separator(Gtk::ORIENTATION_HORIZONTAL)), 0, vr++, 4, 1);
		Gtk::Button *flip_prev = Gtk::manage(new Gtk::Button(_("Prev Drawing")));
		Gtk::Button *flip_next = Gtk::manage(new Gtk::Button(_("Next Drawing")));
		Gtk::Button *mini_play = Gtk::manage(new Gtk::Button(_("Mini Playback")));
		Gtk::Button *ren_play  = Gtk::manage(new Gtk::Button(_("Render & Play")));
		flip_prev->signal_clicked().connect([this]() {
			if (!get_canvas()) return;
			const float fps = std::max(1.0f, get_canvas()->rend_desc().get_frame_rate());
			const int cur = static_cast<int>(std::round(double(get_time()) * fps));
			const int next = synfigapp::PlaybackController::jog_step(cur, -1, 0, 100000);
			set_time(Time(double(next) / fps));
		});
		flip_next->signal_clicked().connect([this]() {
			if (!get_canvas()) return;
			const float fps = std::max(1.0f, get_canvas()->rend_desc().get_frame_rate());
			const int cur = static_cast<int>(std::round(double(get_time()) * fps));
			const int next = synfigapp::PlaybackController::jog_step(cur, +1, 0, 100000);
			set_time(Time(double(next) / fps));
		});
		mini_play->signal_clicked().connect([this, view_pop]() {
			view_pop->popdown();
			if (!get_canvas() || !time_model()) return;
			const RendDesc& rd = get_canvas()->rend_desc();
			const float fps = std::max(1.0f, rd.get_frame_rate());
			const int cur = static_cast<int>(std::round(double(get_time()) * fps));
			const int min_f = static_cast<int>(std::round(double(rd.get_time_start()) * fps));
			const int max_f = static_cast<int>(std::round(double(rd.get_time_end()) * fps));
			const std::pair<int, int> range = synfigapp::ViewControls::instance().playback().compute_mini_playback_range(cur, min_f, max_f);
			time_model()->set_play_bounds_enabled(true);
			time_model()->set_play_bounds(Time(double(range.first) / fps), Time(double(range.second) / fps));
			play_async();
		});
		ren_play->signal_clicked().connect([this, view_pop]() {
			view_pop->popdown();
			on_preview_option();
		});
		vg->attach(*flip_prev, 0, vr, 2, 1);
		vg->attach(*flip_next, 2, vr++, 2, 1);
		vg->attach(*mini_play, 0, vr, 2, 1);
		vg->attach(*ren_play,  2, vr++, 2, 1);

		Gtk::Button *ref_cur = Gtk::manage(new Gtk::Button(_("Use Current as Reference")));
		Gtk::Button *prev_lyr = Gtk::manage(new Gtk::Button(_("Prev Layer")));
		Gtk::Button *next_lyr = Gtk::manage(new Gtk::Button(_("Next Layer")));
		ref_cur->signal_clicked().connect([this, view_pop]() {
			view_pop->popdown();
			if (get_selection_manager() && get_selection_manager()->get_selected_layer()) {
				synfigapp::ViewControls::instance().references().use_current_drawing_as_reference(
					*canvas_interface(), get_selection_manager()->get_selected_layer());
			}
		});
		prev_lyr->signal_clicked().connect([this]() {
			if (!get_canvas() || !get_selection_manager()) return;
			Layer::Handle nxt = synfigapp::PlaybackController::step_layer(get_canvas(), get_selection_manager()->get_selected_layer(), -1);
			if (nxt) get_selection_manager()->set_selected_layer(nxt);
		});
		next_lyr->signal_clicked().connect([this]() {
			if (!get_canvas() || !get_selection_manager()) return;
			Layer::Handle nxt = synfigapp::PlaybackController::step_layer(get_canvas(), get_selection_manager()->get_selected_layer(), +1);
			if (nxt) get_selection_manager()->set_selected_layer(nxt);
		});
		vg->attach(*ref_cur,  0, vr++, 4, 1);
		vg->attach(*prev_lyr, 0, vr, 2, 1);
		vg->attach(*next_lyr, 2, vr++, 2, 1);

		vg->show_all();
		view_pop->add(*vg);
		view_btn->set_popover(*view_pop);
		side_popovers_["view"] = view_pop;
		view_btn->show();

		Gtk::ToolItem *v_item = Gtk::manage(new Gtk::ToolItem());
		v_item->add(*view_btn);
		v_item->show();
		top_toolbar->append(*v_item);
		add_popover_overflow_entry(v_item, view_btn, view_pop, top_toolbar, _("View"));
	}

	{ // T7.5: Drawing Guides Manager popover (Ruler, Square Grid, Symmetry V/H/Dual, Alignment, Undoable Save — GTK 4-safe)
		Gtk::MenuButton *guides_btn = Gtk::manage(new Gtk::MenuButton());
		guides_btn->set_label(_("Guides"));
		guides_btn->set_relief(Gtk::RELIEF_NONE);
		guides_btn->set_tooltip_text(_("Drawing Guides (Ruler, Square Grid, Symmetry V/H/Dual, Alignment Guides, Shift+G)"));

		Gtk::Popover *guides_pop = Gtk::manage(new Gtk::Popover(*guides_btn));
		guides_pop->set_border_width(10);
		Gtk::Grid *gg = Gtk::manage(new Gtk::Grid());
		gg->set_row_spacing(5);
		gg->set_column_spacing(6);
		int gr = 0;

		Gtk::Label *g_hdr = Gtk::manage(new Gtk::Label());
		g_hdr->set_markup(strprintf("<b>%s</b>", Glib::Markup::escape_text(_("Drawing Guides")).c_str()));
		g_hdr->set_halign(Gtk::ALIGN_START);
		gg->attach(*g_hdr, 0, gr++, 3, 1);

		Gtk::CheckButton *g_en   = Gtk::manage(new Gtk::CheckButton(_("Enable Guides (Shift+G)")));
		Gtk::CheckButton *g_aln  = Gtk::manage(new Gtk::CheckButton(_("Align with Guide")));
		Gtk::CheckButton *g_lck  = Gtk::manage(new Gtk::CheckButton(_("Lock Guides")));
		Gtk::CheckButton *g_ref  = Gtk::manage(new Gtk::CheckButton(_("Show Reference Lines")));
		Gtk::CheckButton *g_fcur = Gtk::manage(new Gtk::CheckButton(_("Full Cursor Display")));
		g_en->set_active(synfigapp::DrawingGuides::instance().enabled());
		g_aln->set_active(synfigapp::DrawingGuides::instance().align_with_guide());
		g_lck->set_active(synfigapp::DrawingGuides::instance().lock_guides());
		g_ref->set_active(synfigapp::DrawingGuides::instance().show_reference_lines());
		g_fcur->set_active(synfigapp::DrawingGuides::instance().full_cursor_display());

		Gtk::ComboBoxText *g_list = Gtk::manage(new Gtk::ComboBoxText());
		Gtk::SpinButton *g_angle = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(0.0, -180.0, 180.0, 5.0, 15.0), 1.0, 1));
		Gtk::Entry *g_name = Gtk::manage(new Gtk::Entry());
		g_name->set_placeholder_text(_("Guide name"));

		auto persist_guides = [this]() {
			if (canvas_interface())
				synfigapp::DrawingGuides::instance().save_to_canvas(*canvas_interface());
		};
		auto sync_guides_ui = [g_en, g_aln, g_lck, g_ref, g_fcur, g_list, g_angle, g_name]() {
			const synfigapp::DrawingGuides& dg = synfigapp::DrawingGuides::instance();
			g_en->set_active(dg.enabled());
			g_aln->set_active(dg.align_with_guide());
			g_lck->set_active(dg.lock_guides());
			g_ref->set_active(dg.show_reference_lines());
			g_fcur->set_active(dg.full_cursor_display());
			g_list->remove_all();
			const std::vector<synfigapp::DrawingGuide>& all = dg.guides();
			const synfigapp::DrawingGuide* act = dg.active_guide();
			int active_row = 0;
			for (size_t i = 0; i < all.size(); ++i) {
				g_list->append(all[i].id, all[i].name);
				if (act && act->id == all[i].id)
					active_row = static_cast<int>(i);
			}
			if (!all.empty()) {
				g_list->set_active(active_row);
				if (act) {
					g_angle->set_value(act->angle_deg);
					g_name->set_text(act->name);
				}
			}
		};

		g_en->signal_toggled().connect([g_en, persist_guides]() {
			synfigapp::DrawingGuides::instance().set_enabled(g_en->get_active());
			persist_guides();
		});
		g_aln->signal_toggled().connect([g_aln, persist_guides]() {
			synfigapp::DrawingGuides::instance().set_align_with_guide(g_aln->get_active());
			persist_guides();
		});
		g_lck->signal_toggled().connect([g_lck, persist_guides]() {
			synfigapp::DrawingGuides::instance().set_lock_guides(g_lck->get_active());
			persist_guides();
		});
		g_ref->signal_toggled().connect([g_ref, persist_guides]() {
			synfigapp::DrawingGuides::instance().set_show_reference_lines(g_ref->get_active());
			persist_guides();
		});
		g_fcur->signal_toggled().connect([g_fcur, persist_guides]() {
			synfigapp::DrawingGuides::instance().set_full_cursor_display(g_fcur->get_active());
			persist_guides();
		});

		Gtk::Button *b_ruler = Gtk::manage(new Gtk::Button(_("+ Ruler")));
		Gtk::Button *b_sgrid = Gtk::manage(new Gtk::Button(_("+ Square Grid")));
		Gtk::Button *b_symv  = Gtk::manage(new Gtk::Button(_("+ Sym Vertical")));
		Gtk::Button *b_symh  = Gtk::manage(new Gtk::Button(_("+ Sym Horizontal")));
		Gtk::Button *b_symd  = Gtk::manage(new Gtk::Button(_("+ Sym Dual")));
		Gtk::Button *b_alnh  = Gtk::manage(new Gtk::Button(_("+ H-Align")));
		Gtk::Button *b_alnv  = Gtk::manage(new Gtk::Button(_("+ V-Align")));
		Gtk::Button *b_clra  = Gtk::manage(new Gtk::Button(_("Clear Align")));
		Gtk::Button *b_up    = Gtk::manage(new Gtk::Button(_("Up")));
		Gtk::Button *b_down  = Gtk::manage(new Gtk::Button(_("Down")));
		Gtk::Button *b_del   = Gtk::manage(new Gtk::Button(_("Delete")));
		Gtk::Button *b_ren   = Gtk::manage(new Gtk::Button(_("Rename")));

		b_ruler->signal_clicked().connect([sync_guides_ui, persist_guides]() {
			synfigapp::DrawingGuides::instance().add_guide(synfigapp::GUIDE_RULER);
			persist_guides(); sync_guides_ui();
		});
		b_sgrid->signal_clicked().connect([sync_guides_ui, persist_guides]() {
			synfigapp::DrawingGuides::instance().add_guide(synfigapp::GUIDE_SQUARE_GRID);
			persist_guides(); sync_guides_ui();
		});
		b_symv->signal_clicked().connect([sync_guides_ui, persist_guides]() {
			synfigapp::DrawingGuides::instance().add_symmetry_guide(synfigapp::GUIDE_SYMMETRY_VERTICAL);
			persist_guides(); sync_guides_ui();
		});
		b_symh->signal_clicked().connect([sync_guides_ui, persist_guides]() {
			synfigapp::DrawingGuides::instance().add_symmetry_guide(synfigapp::GUIDE_SYMMETRY_HORIZONTAL);
			persist_guides(); sync_guides_ui();
		});
		b_symd->signal_clicked().connect([sync_guides_ui, persist_guides]() {
			synfigapp::DrawingGuides::instance().add_symmetry_guide(synfigapp::GUIDE_SYMMETRY_DUAL);
			persist_guides(); sync_guides_ui();
		});
		b_alnh->signal_clicked().connect([sync_guides_ui, persist_guides]() {
			synfigapp::DrawingGuides::instance().add_alignment_guide(true, 0.0);
			persist_guides(); sync_guides_ui();
		});
		b_alnv->signal_clicked().connect([sync_guides_ui, persist_guides]() {
			synfigapp::DrawingGuides::instance().add_alignment_guide(false, 0.0);
			persist_guides(); sync_guides_ui();
		});
		b_clra->signal_clicked().connect([sync_guides_ui, persist_guides]() {
			synfigapp::DrawingGuides::instance().clear_alignment_guides();
			persist_guides(); sync_guides_ui();
		});
		g_list->signal_changed().connect([g_list, g_angle, g_name]() {
			const String id = g_list->get_active_id();
			if (!id.empty()) {
				synfigapp::DrawingGuides::instance().set_active_guide(id);
				if (const synfigapp::DrawingGuide* g = synfigapp::DrawingGuides::instance().find_guide(id)) {
					g_angle->set_value(g->angle_deg);
					g_name->set_text(g->name);
				}
			}
		});
		g_angle->signal_value_changed().connect([g_list, g_angle, persist_guides]() {
			const String id = g_list->get_active_id();
			if (!id.empty()) {
				synfigapp::DrawingGuides::instance().rotate_guide(id, g_angle->get_value());
				persist_guides();
			}
		});
		b_ren->signal_clicked().connect([g_list, g_name, sync_guides_ui, persist_guides]() {
			const String id = g_list->get_active_id();
			if (!id.empty() && !g_name->get_text().empty()) {
				synfigapp::DrawingGuides::instance().rename_guide(id, g_name->get_text());
				persist_guides(); sync_guides_ui();
			}
		});
		b_up->signal_clicked().connect([g_list, sync_guides_ui, persist_guides]() {
			const String id = g_list->get_active_id();
			if (!id.empty()) { synfigapp::DrawingGuides::instance().move_guide_up(id); persist_guides(); sync_guides_ui(); }
		});
		b_down->signal_clicked().connect([g_list, sync_guides_ui, persist_guides]() {
			const String id = g_list->get_active_id();
			if (!id.empty()) { synfigapp::DrawingGuides::instance().move_guide_down(id); persist_guides(); sync_guides_ui(); }
		});
		b_del->signal_clicked().connect([g_list, sync_guides_ui, persist_guides]() {
			const String id = g_list->get_active_id();
			if (!id.empty()) { synfigapp::DrawingGuides::instance().delete_guide(id); persist_guides(); sync_guides_ui(); }
		});

		guides_pop->signal_show().connect(sync_guides_ui);

		gg->attach(*g_en,   0, gr++, 3, 1);
		gg->attach(*g_aln,  0, gr,   2, 1);
		gg->attach(*g_lck,  2, gr++, 1, 1);
		gg->attach(*g_ref,  0, gr,   2, 1);
		gg->attach(*g_fcur, 2, gr++, 1, 1);
		gg->attach(*Gtk::manage(new Gtk::Separator(Gtk::ORIENTATION_HORIZONTAL)), 0, gr++, 3, 1);
		gg->attach(*b_ruler, 0, gr, 1, 1);
		gg->attach(*b_sgrid, 1, gr, 1, 1);
		gg->attach(*b_symv,  2, gr++, 1, 1);
		gg->attach(*b_symh,  0, gr, 1, 1);
		gg->attach(*b_symd,  1, gr, 1, 1);
		gg->attach(*b_clra,  2, gr++, 1, 1);
		gg->attach(*b_alnh,  0, gr, 1, 1);
		gg->attach(*b_alnv,  1, gr++, 2, 1);
		gg->attach(*Gtk::manage(new Gtk::Separator(Gtk::ORIENTATION_HORIZONTAL)), 0, gr++, 3, 1);
		gg->attach(*g_list,  0, gr, 2, 1);
		gg->attach(*g_angle, 2, gr++, 1, 1);
		gg->attach(*g_name,  0, gr, 2, 1);
		gg->attach(*b_ren,   2, gr++, 1, 1);
		gg->attach(*b_up,    0, gr, 1, 1);
		gg->attach(*b_down,  1, gr, 1, 1);
		gg->attach(*b_del,   2, gr++, 1, 1);

		gg->show_all();
		guides_pop->add(*gg);
		guides_btn->set_popover(*guides_pop);
		side_popovers_["guides"] = guides_pop;
		guides_btn->show();

		Gtk::ToolItem *g_item = Gtk::manage(new Gtk::ToolItem());
		g_item->add(*guides_btn);
		g_item->show();
		top_toolbar->append(*g_item);
		add_popover_overflow_entry(g_item, guides_btn, guides_pop, top_toolbar, _("Guides"));
	}

	{ // T7.7: Vector Drawing Morphing popover (Create Morphing, Morph Layers, Velocity Curve, Insert Key, Delete, Flatten Holes — GTK 4-safe)
		Gtk::MenuButton *morph_btn = Gtk::manage(new Gtk::MenuButton());
		morph_btn->set_label(_("Morph"));
		morph_btn->set_relief(Gtk::RELIEF_NONE);
		morph_btn->set_tooltip_text(_("Vector Morphing between drawings (Create, Velocity Curve, Morph Layers, Insert Key Drawing, Delete)"));

		Gtk::Popover *morph_pop = Gtk::manage(new Gtk::Popover(*morph_btn));
		morph_pop->set_border_width(10);
		Gtk::Grid *mg = Gtk::manage(new Gtk::Grid());
		mg->set_row_spacing(5);
		mg->set_column_spacing(6);
		int mr = 0;

		Gtk::Label *m_hdr = Gtk::manage(new Gtk::Label());
		m_hdr->set_markup(strprintf("<b>%s</b>", Glib::Markup::escape_text(_("Drawing Morphing")).c_str()));
		m_hdr->set_halign(Gtk::ALIGN_START);
		mg->attach(*m_hdr, 0, mr++, 2, 1);

		Gtk::Label *ms_lbl = Gtk::manage(new Gtk::Label(_("Start Frame:")));
		ms_lbl->set_halign(Gtk::ALIGN_START);
		Gtk::SpinButton *ms_spin = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(0.0, 0.0, 10000.0, 1.0, 10.0)));
		Gtk::Label *me_lbl = Gtk::manage(new Gtk::Label(_("End Frame:")));
		me_lbl->set_halign(Gtk::ALIGN_START);
		Gtk::SpinButton *me_spin = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(12.0, 1.0, 10000.0, 1.0, 10.0)));

		Gtk::Label *mv_lbl = Gtk::manage(new Gtk::Label(_("Velocity Curve:")));
		mv_lbl->set_halign(Gtk::ALIGN_START);
		Gtk::ComboBoxText *mv_combo = Gtk::manage(new Gtk::ComboBoxText());
		mv_combo->append("0", _("Linear"));
		mv_combo->append("1", _("Ease In"));
		mv_combo->append("2", _("Ease Out"));
		mv_combo->append("3", _("Ease In-Out"));
		mv_combo->set_active(3);

		Gtk::CheckButton *m_flat_chk = Gtk::manage(new Gtk::CheckButton(_("Flatten Transparent Holes")));
		m_flat_chk->set_active(true);

		Gtk::ComboBoxText *m_seq_combo = Gtk::manage(new Gtk::ComboBoxText());
		auto refresh_morph_seqs = [m_seq_combo]() {
			m_seq_combo->remove_all();
			const std::vector<synfigapp::MorphSequence>& seqs = synfigapp::MorphingEngine::instance().sequences();
			for (size_t i = 0; i < seqs.size(); ++i)
				m_seq_combo->append(seqs[i].id, seqs[i].name);
			if (!seqs.empty())
				m_seq_combo->set_active(static_cast<int>(seqs.size()) - 1);
		};
		morph_pop->signal_show().connect(refresh_morph_seqs);

		Gtk::Button *m_create_btn = Gtk::manage(new Gtk::Button(_("Create Morphing")));
		Gtk::Button *m_layer_btn  = Gtk::manage(new Gtk::Button(_("New Morph Layer")));
		Gtk::Button *m_vel_btn    = Gtk::manage(new Gtk::Button(_("Apply Velocity")));
		Gtk::Button *m_ins_btn    = Gtk::manage(new Gtk::Button(_("Insert Key Drawing")));
		Gtk::Button *m_del_btn    = Gtk::manage(new Gtk::Button(_("Delete Morphing")));

		m_create_btn->signal_clicked().connect([this, ms_spin, me_spin, mv_combo, m_flat_chk, refresh_morph_seqs]() {
			if (!get_selection_manager() || !canvas_interface()) return;
			synfigapp::SelectionManager::LayerList sel = get_selection_manager()->get_selected_layers();
			if (sel.size() < 2) {
				get_ui_interface()->warning(_("Select two vector layers (source and target) to create morphing."));
				return;
			}
			synfigapp::SelectionManager::LayerList::iterator it = sel.begin();
			Layer::Handle l_src = *it++;
			Layer::Handle l_dst = *it;
			synfigapp::MorphOptions opts;
			opts.start_frame = static_cast<int>(ms_spin->get_value());
			opts.end_frame = static_cast<int>(me_spin->get_value());
			opts.velocity = synfigapp::MorphVelocityCurve::from_preset(
				static_cast<synfigapp::MorphEasePreset>(std::max(0, mv_combo->get_active_row_number())));
			opts.flatten_holes = m_flat_chk->get_active();
			const String id = synfigapp::MorphingEngine::instance().create_morphing(*canvas_interface(), l_src, l_dst, opts);
			if (!id.empty()) {
				refresh_morph_seqs();
				get_ui_interface()->task(_("Created vector morphing sequence"));
			} else {
				get_ui_interface()->warning(_("Selected layers must be vector Region or Outline layers."));
			}
		});
		m_layer_btn->signal_clicked().connect([this]() {
			if (canvas_interface())
				synfigapp::MorphingEngine::instance().create_morph_layer(*canvas_interface(), "Morph");
		});
		m_vel_btn->signal_clicked().connect([this, m_seq_combo, mv_combo]() {
			const String id = m_seq_combo->get_active_id();
			if (!id.empty() && canvas_interface()) {
				synfigapp::MorphingEngine::instance().update_velocity_curve(
					*canvas_interface(), id,
					synfigapp::MorphVelocityCurve::from_preset(
						static_cast<synfigapp::MorphEasePreset>(std::max(0, mv_combo->get_active_row_number()))));
			}
		});
		m_ins_btn->signal_clicked().connect([this, m_seq_combo, refresh_morph_seqs]() {
			const String id = m_seq_combo->get_active_id();
			if (!id.empty() && canvas_interface() && get_canvas()) {
				const float fps = std::max(1.0f, get_canvas()->rend_desc().get_frame_rate());
				const int cur_f = static_cast<int>(std::round(double(get_time()) * fps));
				synfigapp::MorphingEngine::instance().insert_morphing_key_drawing(*canvas_interface(), id, cur_f);
				refresh_morph_seqs();
			}
		});
		m_del_btn->signal_clicked().connect([this, m_seq_combo, refresh_morph_seqs]() {
			const String id = m_seq_combo->get_active_id();
			if (!id.empty() && canvas_interface()) {
				synfigapp::MorphingEngine::instance().delete_morphing(*canvas_interface(), id);
				refresh_morph_seqs();
			}
		});

		mg->attach(*ms_lbl,       0, mr, 1, 1); mg->attach(*ms_spin,    1, mr++, 1, 1);
		mg->attach(*me_lbl,       0, mr, 1, 1); mg->attach(*me_spin,    1, mr++, 1, 1);
		mg->attach(*mv_lbl,       0, mr, 1, 1); mg->attach(*mv_combo,   1, mr++, 1, 1);
		mg->attach(*m_flat_chk,   0, mr++, 2, 1);
		mg->attach(*m_create_btn, 0, mr, 1, 1); mg->attach(*m_layer_btn, 1, mr++, 1, 1);
		mg->attach(*Gtk::manage(new Gtk::Separator(Gtk::ORIENTATION_HORIZONTAL)), 0, mr++, 2, 1);
		mg->attach(*m_seq_combo,  0, mr++, 2, 1);
		mg->attach(*m_vel_btn,    0, mr, 1, 1); mg->attach(*m_ins_btn,   1, mr++, 1, 1);
		mg->attach(*m_del_btn,    0, mr++, 2, 1);

		mg->show_all();
		morph_pop->add(*mg);
		morph_btn->set_popover(*morph_pop);
		side_popovers_["morph"] = morph_pop;
		morph_btn->show();

		Gtk::ToolItem *m_item = Gtk::manage(new Gtk::ToolItem());
		m_item->add(*morph_btn);
		m_item->show();
		top_toolbar->append(*m_item);
		add_popover_overflow_entry(m_item, morph_btn, morph_pop, top_toolbar, _("Morph"));
	}

	{ // T3.2: Native Core Camera popover (Add Camera/Peg, Active Camera, Perspective/Ortho, Z Truck, FOV, Maintain Size, Multiplane — GTK 4-safe)
		Gtk::MenuButton *cam_btn = Gtk::manage(new Gtk::MenuButton());
		cam_btn->set_label(_("Camera"));
		cam_btn->set_relief(Gtk::RELIEF_NONE);
		cam_btn->set_tooltip_text(_("Core Camera (Perspective/Orthographic, Truck Z, FOV, Parent Peg, Maintain Size, Multi-Camera)"));

		Gtk::Popover *cam_pop = Gtk::manage(new Gtk::Popover(*cam_btn));
		cam_pop->set_border_width(10);
		Gtk::Grid *cg = Gtk::manage(new Gtk::Grid());
		cg->set_row_spacing(5);
		cg->set_column_spacing(6);
		int cr = 0;

		Gtk::Label *c_hdr = Gtk::manage(new Gtk::Label());
		c_hdr->set_markup(strprintf("<b>%s</b>", Glib::Markup::escape_text(_("Core Camera")).c_str()));
		c_hdr->set_halign(Gtk::ALIGN_START);
		cg->attach(*c_hdr, 0, cr++, 3, 1);

		Gtk::ComboBoxText *c_list = Gtk::manage(new Gtk::ComboBoxText());
		Gtk::ComboBoxText *c_type = Gtk::manage(new Gtk::ComboBoxText());
		c_type->append("0", _("Perspective"));
		c_type->append("1", _("Orthographic"));
		c_type->set_active(0);

		Gtk::SpinButton *c_x    = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(0.0, -500.0, 500.0, 0.25, 1.0), 0.1, 2));
		Gtk::SpinButton *c_y    = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(0.0, -500.0, 500.0, 0.25, 1.0), 0.1, 2));
		Gtk::SpinButton *c_z    = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(0.0, -100.0, 100.0, 0.5, 2.0), 0.1, 2));
		Gtk::SpinButton *c_ang  = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(0.0, -360.0, 360.0, 1.0, 15.0), 0.1, 1));
		Gtk::SpinButton *c_zoom = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(1.0, 0.05, 50.0, 0.1, 0.5), 0.05, 2));
		Gtk::CheckButton *c_ovfov = Gtk::manage(new Gtk::CheckButton(_("Override Scene FOV")));
		Gtk::SpinButton *c_fov  = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(41.11, 5.0, 150.0, 1.0, 5.0), 0.1, 2));
		Gtk::CheckButton *c_lthk = Gtk::manage(new Gtk::CheckButton(_("Camera Line Thickness Preview")));

		auto sync_cam_ui = [this, c_list, c_type, c_x, c_y, c_z, c_ang, c_zoom, c_ovfov, c_fov, c_lthk]() {
			c_list->remove_all();
			if (!get_canvas()) return;
			const std::vector<Layer::Handle> cams = synfigapp::CameraManager::list_cameras(get_canvas());
			Layer::Handle act = synfigapp::CameraManager::get_active_camera(get_canvas());
			int active_idx = 0;
			for (size_t i = 0; i < cams.size(); ++i) {
				const String nm = cams[i]->get_description().empty() ? strprintf("Camera %d", int(i + 1)) : cams[i]->get_description();
				c_list->append(strprintf("%d", int(i)), nm);
				if (cams[i] == act) active_idx = static_cast<int>(i);
			}
			if (!cams.empty()) {
				c_list->set_active(active_idx);
				Layer::Handle cur = act ? act : cams[0];
				const Vector pos = cur->get_param("position").get(Vector());
				c_x->set_value(pos[0]);
				c_y->set_value(pos[1]);
				c_z->set_value(cur->get_param("z_pos").get(Real()));
				c_ang->set_value(Angle::deg(cur->get_param("angle").get(Angle())).get());
				c_zoom->set_value(cur->get_param("zoom").get(Real()));
				c_type->set_active(cur->get_param("camera_type").get(int()) == 1 ? 1 : 0);
				c_ovfov->set_active(cur->get_param("override_scene_fov").get(bool()));
				c_fov->set_value(cur->get_param("fov_deg").get(Real()));
				c_lthk->set_active(cur->get_param("line_thickness_preview").get(bool()));
			}
		};
		cam_pop->signal_show().connect(sync_cam_ui);

		Gtk::Button *b_add_cam = Gtk::manage(new Gtk::Button(_("+ Camera")));
		Gtk::Button *b_add_peg = Gtk::manage(new Gtk::Button(_("+ Camera & Peg")));
		Gtk::Button *b_apply   = Gtk::manage(new Gtk::Button(_("Apply Pose")));
		Gtk::Button *b_maint   = Gtk::manage(new Gtk::Button(_("Maintain Size (Z-2)")));

		b_add_cam->signal_clicked().connect([this, sync_cam_ui]() {
			if (canvas_interface()) {
				synfigapp::CameraManager::add_camera(*canvas_interface(), "Camera", false, false, true);
				sync_cam_ui();
			}
		});
		b_add_peg->signal_clicked().connect([this, sync_cam_ui]() {
			if (canvas_interface()) {
				synfigapp::CameraManager::add_camera(*canvas_interface(), "Camera", true, false, true);
				sync_cam_ui();
			}
		});
		c_list->signal_changed().connect([this, c_list]() {
			if (!get_canvas() || !canvas_interface()) return;
			const int idx = c_list->get_active_row_number();
			const std::vector<Layer::Handle> cams = synfigapp::CameraManager::list_cameras(get_canvas());
			if (idx >= 0 && static_cast<size_t>(idx) < cams.size())
				synfigapp::CameraManager::set_active_camera(*canvas_interface(), cams[static_cast<size_t>(idx)]);
		});
		b_apply->signal_clicked().connect([this, c_type, c_x, c_y, c_z, c_ang, c_zoom, c_ovfov, c_fov, c_lthk]() {
			if (!get_canvas() || !canvas_interface()) return;
			Layer::Handle cam = synfigapp::CameraManager::get_active_camera(get_canvas());
			if (!cam) return;
			synfigapp::CameraManager::set_camera_pose(
				*canvas_interface(), cam,
				Vector(c_x->get_value(), c_y->get_value()),
				c_z->get_value(),
				Angle::deg(c_ang->get_value()),
				c_zoom->get_value());
			synfigapp::CameraManager::set_camera_orthographic(*canvas_interface(), cam, c_type->get_active_row_number() == 1);
			synfigapp::CameraManager::set_camera_fov(*canvas_interface(), cam, c_ovfov->get_active(), c_fov->get_value());
			synfigapp::CameraManager::set_line_thickness_preview(*canvas_interface(), cam, c_lthk->get_active());
		});
		b_maint->signal_clicked().connect([this]() {
			if (!get_canvas() || !canvas_interface() || !get_selection_manager()) return;
			Layer::Handle sel = get_selection_manager()->get_selected_layer();
			Layer::Handle cam = synfigapp::CameraManager::get_active_camera(get_canvas());
			if (sel && sel != cam)
				synfigapp::CameraManager::apply_maintain_size(*canvas_interface(), sel, sel->get_z_depth() + 2.0, cam);
		});

		cg->attach(*b_add_cam, 0, cr, 1, 1);
		cg->attach(*b_add_peg, 1, cr++, 2, 1);
		cg->attach(*Gtk::manage(new Gtk::Label(_("Active:"))), 0, cr, 1, 1);
		cg->attach(*c_list,    1, cr++, 2, 1);
		cg->attach(*Gtk::manage(new Gtk::Label(_("Type:"))), 0, cr, 1, 1);
		cg->attach(*c_type,    1, cr++, 2, 1);
		cg->attach(*Gtk::manage(new Gtk::Label(_("Pos X / Y:"))), 0, cr, 1, 1);
		cg->attach(*c_x, 1, cr, 1, 1); cg->attach(*c_y, 2, cr++, 1, 1);
		cg->attach(*Gtk::manage(new Gtk::Label(_("Z / Angle:"))), 0, cr, 1, 1);
		cg->attach(*c_z, 1, cr, 1, 1); cg->attach(*c_ang, 2, cr++, 1, 1);
		cg->attach(*Gtk::manage(new Gtk::Label(_("Zoom / FOV:"))), 0, cr, 1, 1);
		cg->attach(*c_zoom, 1, cr, 1, 1); cg->attach(*c_fov, 2, cr++, 1, 1);
		cg->attach(*c_ovfov, 0, cr++, 3, 1);
		cg->attach(*c_lthk,  0, cr++, 3, 1);
		cg->attach(*b_apply, 0, cr, 1, 1);
		cg->attach(*b_maint, 1, cr++, 2, 1);

		cg->show_all();
		cam_pop->add(*cg);
		cam_btn->set_popover(*cam_pop);
		side_popovers_["camera"] = cam_pop;
		cam_btn->show();

		Gtk::ToolItem *c_item = Gtk::manage(new Gtk::ToolItem());
		c_item->add(*cam_btn);
		c_item->show();
		top_toolbar->append(*c_item);
		add_popover_overflow_entry(c_item, cam_btn, cam_pop, top_toolbar, _("Camera"));
	}

	{ // T8.11: Node-Based Particle System popover (Presets, Baker switches, Visualizer & Dots Mode — GTK 4-safe)
		Gtk::MenuButton *part_btn = Gtk::manage(new Gtk::MenuButton());
		part_btn->set_label(_("Particles"));
		part_btn->set_relief(Gtk::RELIEF_NONE);
		part_btn->set_tooltip_text(_("Add a particle effect, or adjust the selected one"));

		Gtk::Popover *part_pop = Gtk::manage(new Gtk::Popover(*part_btn));
		Gtk::Grid *pg = Gtk::manage(new Gtk::Grid());
		pg->set_border_width(8);
		pg->set_row_spacing(5);
		pg->set_column_spacing(6);
		int pr = 0;

		Gtk::Label *p_hdr = Gtk::manage(new Gtk::Label());
		p_hdr->set_markup(strprintf("<b>%s</b>", Glib::Markup::escape_text(_("Particles")).c_str()));
		p_hdr->set_halign(Gtk::ALIGN_START);
		pg->attach(*p_hdr, 0, pr++, 3, 1);

		Gtk::Button *b_basic    = Gtk::manage(new Gtk::Button(_("Basic")));
		Gtk::Button *b_rain     = Gtk::manage(new Gtk::Button(_("Rain")));
		Gtk::Button *b_snow     = Gtk::manage(new Gtk::Button(_("Snow")));
		Gtk::Button *b_swarm    = Gtk::manage(new Gtk::Button(_("Swarm")));
		Gtk::Button *b_confetti = Gtk::manage(new Gtk::Button(_("Confetti")));
		for (Gtk::Button* b : { b_basic, b_rain, b_snow, b_swarm, b_confetti })
			b->set_tooltip_text(_("Add this particle effect to the scene"));
		pg->attach(*b_basic, 0, pr, 1, 1);
		pg->attach(*b_rain,  1, pr, 1, 1);
		pg->attach(*b_snow,  2, pr++, 1, 1);
		pg->attach(*b_swarm, 0, pr, 1, 1);
		pg->attach(*b_confetti, 1, pr++, 2, 1);

		// Controls for the selected particles layer: each change is one undoable step.
		Gtk::Label *p_sel = Gtk::manage(new Gtk::Label());
		p_sel->set_halign(Gtk::ALIGN_START);
		p_sel->get_style_context()->add_class("dim-label");
		pg->attach(*p_sel, 0, pr++, 3, 1);

		struct PartField { const char* param; const char* label; double lo, hi, step; int digits; int axis; };
		static const PartField part_fields[] = {
			{ "rate",            N_("Per second:"),  1,   2000, 5,    0, -1 },
			{ "lifetime",        N_("Lifetime (s):"), 0.1, 30,  0.1,  1, -1 },
			{ "velocity_spread", N_("Spread:"),      0,   10,   0.05, 2,  0 },
			{ "gravity",         N_("Gravity:"),     -20, 20,   0.1,  1,  1 },
			{ "wind",            N_("Wind:"),        -20, 20,   0.1,  1,  0 },
			{ "scale",           N_("Size:"),        0.05, 20,  0.05, 2, -1 },
			{ "seed",            N_("Seed:"),        0,   99999, 1,   0, -1 },
		};
		auto part_spins = std::make_shared<std::vector<Gtk::SpinButton*>>();
		auto part_syncing = std::make_shared<bool>(false);
		auto selected_particles = [this]() -> Layer::Handle {
			if (!get_selection_manager()) return Layer::Handle();
			Layer::Handle l = get_selection_manager()->get_selected_layer();
			return (l && l->get_name() == "lullaby_particles") ? l : Layer::Handle();
		};
		for (const PartField& f : part_fields) {
			Gtk::Label *lab = Gtk::manage(new Gtk::Label(_(f.label)));
			lab->set_halign(Gtk::ALIGN_START);
			Gtk::SpinButton *spin = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(f.lo, f.lo, f.hi, f.step, f.step * 10), f.step, f.digits));
			spin->set_hexpand(true);
			pg->attach(*lab, 0, pr, 1, 1);
			pg->attach(*spin, 1, pr++, 2, 1);
			part_spins->push_back(spin);
			const PartField field = f;
			spin->signal_value_changed().connect([this, spin, field, part_syncing, selected_particles]() {
				if (*part_syncing || !canvas_interface()) return;
				Layer::Handle layer = selected_particles();
				if (!layer) return;
				ValueBase cur = layer->get_param(field.param);
				ValueBase next = cur;
				const double v = spin->get_value();
				if (cur.get_type() == type_vector) {
					Vector vec = cur.get(Vector());
					if (field.param == std::string("velocity_spread")) vec = Vector(v, v);
					else vec[field.axis] = (field.param == std::string("gravity")) ? -v : v;
					next = ValueBase(vec);
				} else if (cur.get_type() == type_integer) {
					next = ValueBase(int(std::lround(v)));
				} else {
					next = ValueBase(Real(v));
				}
				canvas_interface()->change_value(synfigapp::ValueDesc(layer, field.param), next);
			});
		}

		auto sync_part_ui = [part_spins, part_syncing, p_sel, selected_particles]() {
			Layer::Handle layer = selected_particles();
			*part_syncing = true;
			for (Gtk::SpinButton* sp : *part_spins) sp->set_sensitive(bool(layer));
			p_sel->set_text(layer
				? Glib::ustring::compose(_("Selected: %1"), layer->get_non_empty_description())
				: Glib::ustring(_("Select a particles layer to adjust it.")));
			if (layer) {
				for (size_t i = 0; i < part_spins->size(); ++i) {
					const PartField& f = part_fields[i];
					ValueBase v = layer->get_param(f.param);
					double d = 0;
					if (v.get_type() == type_vector) {
						const Vector vec = v.get(Vector());
						d = (f.param == std::string("gravity")) ? -vec[f.axis] : vec[f.axis < 0 ? 0 : f.axis];
					} else if (v.get_type() == type_integer) d = v.get(int());
					else d = v.get(Real());
					(*part_spins)[i]->set_value(d);
				}
			}
			*part_syncing = false;
		};
		part_pop->signal_show().connect(sync_part_ui);

		auto add_preset = [this, sync_part_ui](const String& name) {
			if (!canvas_interface()) return;
			const String id = synfigapp::ParticleSystemManager::instance().create_preset(*canvas_interface(), name);
			const synfigapp::ParticleSystemGraph* sys = synfigapp::ParticleSystemManager::instance().find_system(id);
			if (sys && sys->scene_layer && get_selection_manager()) {
				get_selection_manager()->clear_selected_layers();
				get_selection_manager()->set_selected_layer(sys->scene_layer);
			}
			sync_part_ui();
		};
		b_basic->signal_clicked().connect([add_preset]() { add_preset("Basic"); });
		b_rain->signal_clicked().connect([add_preset]() { add_preset("Rain"); });
		b_snow->signal_clicked().connect([add_preset]() { add_preset("Snow"); });
		b_swarm->signal_clicked().connect([add_preset]() { add_preset("Swarm"); });
		b_confetti->signal_clicked().connect([add_preset]() { add_preset("Confetti"); });

		pg->show_all();
		part_pop->add(*pg);
		part_btn->set_popover(*part_pop);
		side_popovers_["particles"] = part_pop;
		part_btn->show();

		Gtk::ToolItem *p_item = Gtk::manage(new Gtk::ToolItem());
		p_item->add(*part_btn);
		p_item->show();
		top_toolbar->append(*p_item);
		add_popover_overflow_entry(p_item, part_btn, part_pop, top_toolbar, _("Particles"));
	}

	{ // T8.10: Sound & Lip-Sync popover (Enable/Scrubbing, Display modes, Crop/Fade Editor, Lip-Sync & Audio Bin — GTK 4-safe)
		Gtk::MenuButton *snd_btn = Gtk::manage(new Gtk::MenuButton());
		snd_btn->set_label(_("Sound"));
		snd_btn->set_relief(Gtk::RELIEF_NONE);
		snd_btn->set_tooltip_text(_("Sound & Lip-Sync (Playback, Scrubbing, Waveforms, Crop, Fade In/Out, Mouth Shapes, Audio Bin)"));

		Gtk::Popover *snd_pop = Gtk::manage(new Gtk::Popover(*snd_btn));
		Gtk::Grid *sg = Gtk::manage(new Gtk::Grid());
		sg->set_border_width(8);
		sg->set_row_spacing(5);
		sg->set_column_spacing(6);
		int sr = 0;

		Gtk::Label *s_hdr = Gtk::manage(new Gtk::Label());
		s_hdr->set_markup(strprintf("<b>%s</b>", Glib::Markup::escape_text(_("Sound & Lip-Sync")).c_str()));
		s_hdr->set_halign(Gtk::ALIGN_START);
		sg->attach(*s_hdr, 0, sr++, 3, 1);

		Gtk::CheckButton *s_en_play  = Gtk::manage(new Gtk::CheckButton(_("Enable Sound in Playback")));
		Gtk::CheckButton *s_en_scrub = Gtk::manage(new Gtk::CheckButton(_("Enable Sound Scrubbing")));
		Gtk::CheckButton *s_tl_wave  = Gtk::manage(new Gtk::CheckButton(_("Show Waveforms in Timeline")));
		Gtk::CheckButton *s_d_name   = Gtk::manage(new Gtk::CheckButton(_("Sound Name")));
		Gtk::CheckButton *s_d_mouth  = Gtk::manage(new Gtk::CheckButton(_("Mouth Shapes")));
		Gtk::CheckButton *s_d_wave   = Gtk::manage(new Gtk::CheckButton(_("Waveform")));

		Gtk::SpinButton *s_start = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(0, 0, 100000, 1, 10), 1, 0));
		Gtk::SpinButton *s_end   = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(48, 0, 100000, 1, 10), 1, 0));
		Gtk::SpinButton *s_fin   = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(0, 0, 1000, 1, 5), 1, 0));
		Gtk::SpinButton *s_fout  = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(0, 0, 1000, 1, 5), 1, 0));
		Gtk::Button *b_crop_fade = Gtk::manage(new Gtk::Button(_("Apply Crop & Fade")));

		Gtk::ComboBoxText *s_phoneme = Gtk::manage(new Gtk::ComboBoxText());
		s_phoneme->append("X"); s_phoneme->append("A"); s_phoneme->append("B"); s_phoneme->append("C");
		s_phoneme->append("D"); s_phoneme->append("E"); s_phoneme->append("F"); s_phoneme->append("G");
		s_phoneme->set_active(0);
		Gtk::Button *b_auto_lip = Gtk::manage(new Gtk::Button(_("Auto Lip-Sync")));
		Gtk::Button *b_set_ph   = Gtk::manage(new Gtk::Button(_("Set Phoneme")));
		Gtk::Button *b_apply_sw = Gtk::manage(new Gtk::Button(_("Apply to Switch")));
		Gtk::Label *s_bin_lbl   = Gtk::manage(new Gtk::Label(_("Audio Bin: empty")));
		s_bin_lbl->set_halign(Gtk::ALIGN_START);

		auto sync_snd_ui = [this, s_en_play, s_en_scrub, s_tl_wave, s_d_name, s_d_mouth, s_d_wave, s_start, s_end, s_fin, s_fout, s_phoneme, s_bin_lbl]() {
			synfigapp::SoundManager& sm = synfigapp::SoundManager::instance();
			s_en_play->set_active(sm.is_playback_sound_enabled());
			s_en_scrub->set_active(sm.is_sound_scrubbing_enabled());
			s_tl_wave->set_active(sm.show_waveforms_in_timeline());
			s_d_name->set_active(sm.has_display_flag(synfigapp::SOUND_DISPLAY_NAME));
			s_d_mouth->set_active(sm.has_display_flag(synfigapp::SOUND_DISPLAY_MOUTH_SHAPES));
			s_d_wave->set_active(sm.has_display_flag(synfigapp::SOUND_DISPLAY_WAVEFORM));

			const double fps = get_canvas() ? double(get_canvas()->rend_desc().get_frame_rate()) : 24.0;
			if (synfigapp::SoundClip *clip = sm.active_clip()) {
				s_start->set_value(clip->start_frame);
				s_end->set_value(clip->end_frame);
				s_fin->set_value(clip->fade_in_frames);
				s_fout->set_value(clip->fade_out_frames);
				const int cur_f = static_cast<int>(std::round(double(get_time()) * fps));
				s_phoneme->set_active(static_cast<int>(sm.preview_mouth_at_frame(clip->id, cur_f)));
			}
			const std::vector<synfigapp::AudioBinEntry> bin = sm.get_audio_bin(get_canvas(), fps);
			if (bin.empty()) {
				s_bin_lbl->set_text(_("Audio Bin: empty"));
			} else {
				const synfigapp::AudioBinEntry& b = bin.back();
				s_bin_lbl->set_text(strprintf("%s [%s %dHz %dch %.2fs f%d-%d]",
					b.display_name.c_str(), b.format_label.c_str(),
					b.sample_rate, b.channels, b.duration_sec, b.start_frame, b.end_frame));
			}
		};
		snd_pop->signal_show().connect(sync_snd_ui);

		auto apply_snd_flags = [s_en_play, s_en_scrub, s_tl_wave, s_d_name, s_d_mouth, s_d_wave]() {
			synfigapp::SoundManager& sm = synfigapp::SoundManager::instance();
			sm.set_playback_sound_enabled(s_en_play->get_active());
			sm.set_sound_scrubbing_enabled(s_en_scrub->get_active());
			sm.set_show_waveforms_in_timeline(s_tl_wave->get_active());
			unsigned int fl = 0;
			if (s_d_name->get_active())  fl |= synfigapp::SOUND_DISPLAY_NAME;
			if (s_d_mouth->get_active()) fl |= synfigapp::SOUND_DISPLAY_MOUTH_SHAPES;
			if (s_d_wave->get_active())  fl |= synfigapp::SOUND_DISPLAY_WAVEFORM;
			sm.set_display_flags(fl);
		};
		s_en_play->signal_toggled().connect(apply_snd_flags);
		s_en_scrub->signal_toggled().connect(apply_snd_flags);
		s_tl_wave->signal_toggled().connect(apply_snd_flags);
		s_d_name->signal_toggled().connect(apply_snd_flags);
		s_d_mouth->signal_toggled().connect(apply_snd_flags);
		s_d_wave->signal_toggled().connect(apply_snd_flags);

		b_crop_fade->signal_clicked().connect([this, s_start, s_end, s_fin, s_fout, sync_snd_ui]() {
			if (!canvas_interface() || !get_canvas()) return;
			synfigapp::SoundManager& sm = synfigapp::SoundManager::instance();
			synfigapp::SoundClip *clip = sm.active_clip();
			if (!clip) return;
			const double fps = double(get_canvas()->rend_desc().get_frame_rate());
			sm.crop_sound(*canvas_interface(), clip->id, s_start->get_value_as_int(), s_end->get_value_as_int(), fps);
			sm.apply_fade_in_out(*canvas_interface(), clip->id, s_fin->get_value_as_int(), s_fout->get_value_as_int(), fps);
			sync_snd_ui();
		});
		b_auto_lip->signal_clicked().connect([this, sync_snd_ui]() {
			if (!get_canvas()) return;
			synfigapp::SoundManager& sm = synfigapp::SoundManager::instance();
			if (synfigapp::SoundClip *clip = sm.active_clip()) {
				sm.auto_detect_lipsync(clip->id, double(get_canvas()->rend_desc().get_frame_rate()));
				sync_snd_ui();
			}
		});
		b_set_ph->signal_clicked().connect([this, s_phoneme]() {
			if (!get_canvas()) return;
			synfigapp::SoundManager& sm = synfigapp::SoundManager::instance();
			if (synfigapp::SoundClip *clip = sm.active_clip()) {
				const double fps = double(get_canvas()->rend_desc().get_frame_rate());
				const int cur_f = static_cast<int>(std::round(double(get_time()) * fps));
				const int idx = s_phoneme->get_active_row_number();
				if (idx >= 0 && idx <= static_cast<int>(synfigapp::MOUTH_G))
					sm.set_phoneme_at_frame(clip->id, cur_f, static_cast<synfigapp::MouthShape>(idx));
			}
		});
		b_apply_sw->signal_clicked().connect([this]() {
			if (!canvas_interface() || !get_canvas() || !get_selection_manager()) return;
			synfigapp::SoundManager& sm = synfigapp::SoundManager::instance();
			synfigapp::SoundClip *clip = sm.active_clip();
			Layer::Handle sel = get_selection_manager()->get_selected_layer();
			if (clip && sel && sel->get_name() == "switch") {
				sm.apply_lipsync_to_switch_layer(*canvas_interface(), sel, clip->id, double(get_canvas()->rend_desc().get_frame_rate()));
			}
		});

		sg->attach(*s_en_play,  0, sr++, 3, 1);
		sg->attach(*s_en_scrub, 0, sr++, 3, 1);
		sg->attach(*s_tl_wave,  0, sr++, 3, 1);
		sg->attach(*s_d_name,   0, sr, 1, 1);
		sg->attach(*s_d_mouth,  1, sr, 1, 1);
		sg->attach(*s_d_wave,   2, sr++, 1, 1);
		sg->attach(*Gtk::manage(new Gtk::Label(_("Crop Start / End:"))), 0, sr, 1, 1);
		sg->attach(*s_start, 1, sr, 1, 1); sg->attach(*s_end, 2, sr++, 1, 1);
		sg->attach(*Gtk::manage(new Gtk::Label(_("Fade In / Out:"))), 0, sr, 1, 1);
		sg->attach(*s_fin,   1, sr, 1, 1); sg->attach(*s_fout, 2, sr++, 1, 1);
		sg->attach(*b_crop_fade, 0, sr++, 3, 1);
		sg->attach(*Gtk::manage(new Gtk::Label(_("Phoneme:"))), 0, sr, 1, 1);
		sg->attach(*s_phoneme, 1, sr, 1, 1); sg->attach(*b_set_ph, 2, sr++, 1, 1);
		sg->attach(*b_auto_lip, 0, sr, 1, 1); sg->attach(*b_apply_sw, 1, sr++, 2, 1);
		sg->attach(*s_bin_lbl,  0, sr++, 3, 1);

		sg->show_all();
		snd_pop->add(*sg);
		snd_btn->set_popover(*snd_pop);
		side_popovers_["sound"] = snd_pop;
		snd_btn->show();

		Gtk::ToolItem *s_item = Gtk::manage(new Gtk::ToolItem());
		s_item->add(*snd_btn);
		s_item->show();
		top_toolbar->append(*s_item);
		add_popover_overflow_entry(s_item, snd_btn, snd_pop, top_toolbar, _("Sound"));
	}

	{ // T8.9: Library, Symbols, Editing Stack & Skinning popover (GTK 4-safe)
		Gtk::MenuButton *lib_btn = Gtk::manage(new Gtk::MenuButton());
		lib_btn->set_label(_("Library"));
		lib_btn->set_relief(Gtk::RELIEF_NONE);
		lib_btn->set_tooltip_text(_("Symbols: drawings stored once and reused in many places"));

		Gtk::Popover *lib_pop = Gtk::manage(new Gtk::Popover(*lib_btn));
		Gtk::Grid *lg = Gtk::manage(new Gtk::Grid());
		lg->set_border_width(8);
		lg->set_row_spacing(5);
		lg->set_column_spacing(6);
		lg->set_column_homogeneous(true);
		int lr = 0;

		Gtk::Label *l_hdr = Gtk::manage(new Gtk::Label());
		l_hdr->set_markup(strprintf("<b>%s</b>", Glib::Markup::escape_text(_("Symbols")).c_str()));
		l_hdr->set_halign(Gtk::ALIGN_START);
		lg->attach(*l_hdr, 0, lr++, 2, 1);

		// A symbol is a group whose content is stored once in the file (an exported canvas):
		// every copy shows the same drawing, and editing it changes all copies.
		Gtk::Button *b_from_sel  = Gtk::manage(new Gtk::Button(_("Make Symbol from Selection")));
		b_from_sel->set_tooltip_text(_("Move the selected layers into a new symbol and put one copy of it in their place"));
		Gtk::Button *b_new_sym   = Gtk::manage(new Gtk::Button(_("New Empty Symbol")));
		Gtk::Button *b_dup_sym   = Gtk::manage(new Gtk::Button(_("Add Another Copy")));
		b_dup_sym->set_tooltip_text(_("Add a copy of the selected symbol that stays linked to it"));
		Gtk::Button *b_enter_sym = Gtk::manage(new Gtk::Button(_("Edit Symbol")));
		b_enter_sym->set_tooltip_text(_("Open the selected symbol in its own tab; changes show in every copy"));
		Gtk::Button *b_exp_sym   = Gtk::manage(new Gtk::Button(_("Turn into Plain Group")));
		b_exp_sym->set_tooltip_text(_("Replace the selected copy with an ordinary group that can be changed on its own"));
		Gtk::Button *b_unused    = Gtk::manage(new Gtk::Button(_("Remove Unused Symbols")));
		Gtk::Label *l_status = Gtk::manage(new Gtk::Label());
		l_status->set_halign(Gtk::ALIGN_START);
		l_status->set_line_wrap(true);
		l_status->set_max_width_chars(40);

		auto selected_symbol = [this]() -> synfig::Layer::Handle {
			if (!get_selection_manager()) return synfig::Layer::Handle();
			synfig::Layer::Handle sel = get_selection_manager()->get_selected_layer();
			return synfigapp::LibraryManager::symbol_canvas_of(sel) ? sel : synfig::Layer::Handle();
		};
		auto sync_lib_ui = [selected_symbol, b_dup_sym, b_enter_sym, b_exp_sym, l_status]() {
			const bool has = bool(selected_symbol());
			b_dup_sym->set_sensitive(has);
			b_enter_sym->set_sensitive(has);
			b_exp_sym->set_sensitive(has);
			l_status->set_text(has ? "" : _("Select a copy of a symbol to edit, copy or ungroup it."));
		};
		lib_pop->signal_show().connect(sync_lib_ui);

		b_new_sym->signal_clicked().connect([this, l_status]() {
			if (!canvas_interface()) return;
			synfig::Layer::Handle l = synfigapp::LibraryManager::instance().create_empty_symbol(*canvas_interface(), _("Symbol"));
			if (l && get_selection_manager()) {
				get_selection_manager()->clear_selected_layers();
				get_selection_manager()->set_selected_layer(l);
			}
			l_status->set_text(l ? _("Empty symbol added. Use Edit Symbol to draw in it.") : _("Could not create the symbol."));
		});
		b_from_sel->signal_clicked().connect([this, l_status, sync_lib_ui]() {
			if (!canvas_interface() || !get_selection_manager()) return;
			synfigapp::SelectionManager::LayerList sel = get_selection_manager()->get_selected_layers();
			if (sel.empty()) { l_status->set_text(_("Select the layers to turn into a symbol.")); return; }
			std::vector<synfig::Layer::Handle> v(sel.begin(), sel.end());
			const String nm = sel.front()->get_description().empty() ? String(_("Symbol")) : sel.front()->get_description();
			synfig::Layer::Handle l = synfigapp::LibraryManager::instance().create_symbol_from_layers(*canvas_interface(), v, nm);
			if (l) {
				get_selection_manager()->clear_selected_layers();
				get_selection_manager()->set_selected_layer(l);
			}
			sync_lib_ui();
			l_status->set_text(l ? _("Symbol created.") : _("Could not create the symbol."));
		});
		b_dup_sym->signal_clicked().connect([this, selected_symbol]() {
			synfig::Layer::Handle sel = selected_symbol();
			if (!sel || !canvas_interface()) return;
			synfig::Layer::Handle l = synfigapp::LibraryManager::instance().duplicate_selected_symbol(*canvas_interface(), sel, false);
			if (l && get_selection_manager()) {
				get_selection_manager()->clear_selected_layers();
				get_selection_manager()->set_selected_layer(l);
			}
		});
		b_enter_sym->signal_clicked().connect([this, selected_symbol, lib_pop]() {
			synfig::Layer::Handle sel = selected_symbol();
			if (!sel || !get_instance()) return;
			lib_pop->popdown();
			get_instance()->focus(synfigapp::LibraryManager::symbol_canvas_of(sel));
		});
		b_exp_sym->signal_clicked().connect([this, selected_symbol, sync_lib_ui]() {
			synfig::Layer::Handle sel = selected_symbol();
			if (!sel || !canvas_interface()) return;
			synfigapp::LibraryManager::instance().expand_symbol(*canvas_interface(), sel, true);
			sync_lib_ui();
		});
		b_unused->signal_clicked().connect([this, l_status]() {
			if (!canvas_interface()) return;
			const int n = synfigapp::LibraryManager::instance().remove_unused_symbol_canvases(*canvas_interface());
			l_status->set_text(n ? strprintf(_("Removed %d unused symbols."), n) : String(_("No unused symbols.")));
		});

		lg->attach(*b_from_sel,  0, lr, 1, 1); lg->attach(*b_new_sym, 1, lr++, 1, 1);
		lg->attach(*b_enter_sym, 0, lr, 1, 1); lg->attach(*b_dup_sym, 1, lr++, 1, 1);
		lg->attach(*b_exp_sym,   0, lr, 1, 1); lg->attach(*b_unused,  1, lr++, 1, 1);
		lg->attach(*l_status,    0, lr++, 2, 1);

		lg->show_all();
		lib_pop->add(*lg);
		lib_btn->set_popover(*lib_pop);
		side_popovers_["library"] = lib_pop;
		lib_btn->show();

		Gtk::ToolItem *l_item = Gtk::manage(new Gtk::ToolItem());
		l_item->add(*lib_btn);
		l_item->show();
		top_toolbar->append(*l_item);
		add_popover_overflow_entry(l_item, lib_btn, lib_pop, top_toolbar, _("Library"));
	}

	{ // T8.12: Import & Vectorize popover (Presets, .vof params, 6 Alignment Rules, Bitmap Density %, Distribute to Layers — GTK 4-safe)
		Gtk::MenuButton *imp_btn = Gtk::manage(new Gtk::MenuButton());
		imp_btn->set_label(_("Vectorize"));
		imp_btn->set_relief(Gtk::RELIEF_NONE);
		imp_btn->set_tooltip_text(_("Import & Vectorize (Presets B&W/Grey, Threshold, Gaps, Alignment Rules, Bitmap Resolution, Distribute to Layers)"));

		Gtk::Popover *imp_pop = Gtk::manage(new Gtk::Popover(*imp_btn));
		Gtk::Grid *ig = Gtk::manage(new Gtk::Grid());
		ig->set_border_width(8);
		ig->set_row_spacing(5);
		ig->set_column_spacing(6);
		int ir = 0;

		Gtk::Label *i_hdr = Gtk::manage(new Gtk::Label());
		i_hdr->set_markup(strprintf("<b>%s</b>", Glib::Markup::escape_text(_("Import & Vectorize")).c_str()));
		i_hdr->set_halign(Gtk::ALIGN_START);
		ig->attach(*i_hdr, 0, ir++, 3, 1);

		Gtk::ComboBoxText *i_preset = Gtk::manage(new Gtk::ComboBoxText());
		i_preset->append(_("Black and White"));
		i_preset->append(_("Grey"));
		i_preset->append(_("Color"));
		i_preset->set_active(0);

		Gtk::ComboBoxText *i_align = Gtk::manage(new Gtk::ComboBoxText());
		i_align->append(_("Fit"));
		i_align->append(_("Pan"));
		i_align->append(_("Project Resolution"));
		i_align->append(_("Vertical Fit"));
		i_align->append(_("Horizontal Fit"));
		i_align->append(_("Actual Size"));
		i_align->set_active(0);

		Gtk::SpinButton *i_thresh  = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(0.50, 0.05, 0.95, 0.05, 0.1), 0.05, 2));
		Gtk::SpinButton *i_gaps    = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(1, 0, 5, 1, 1), 1, 0));
		Gtk::SpinButton *i_density = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(100, 25, 400, 25, 50), 1, 0));
		Gtk::CheckButton *i_under  = Gtk::manage(new Gtk::CheckButton(_("Send Vectorized Art Below")));
		Gtk::CheckButton *i_sym    = Gtk::manage(new Gtk::CheckButton(_("Create Symbol on Import")));
		Gtk::Button *b_dist        = Gtk::manage(new Gtk::Button(_("Distribute to Layers")));

		auto sync_imp_ui = [i_align, i_density, i_sym]() {
			synfigapp::ImportVectorizer& iv = synfigapp::ImportVectorizer::instance();
			i_align->set_active(static_cast<int>(iv.default_element_alignment()));
			i_density->set_value(iv.bitmap_resolution().pixel_density_percent);
			i_sym->set_active(iv.remembered_import_settings().create_symbol);
		};
		imp_pop->signal_show().connect(sync_imp_ui);

		auto apply_imp_ui = [i_preset, i_align, i_thresh, i_gaps, i_density, i_under, i_sym]() {
			synfigapp::ImportVectorizer& iv = synfigapp::ImportVectorizer::instance();
			const int aidx = i_align->get_active_row_number();
			if (aidx >= 0 && aidx <= 5)
				iv.set_default_element_alignment(static_cast<synfigapp::ImportAlignmentRule>(aidx));
			iv.bitmap_resolution().pixel_density_percent = i_density->get_value();
			synfigapp::ImportSettings s = iv.remembered_import_settings();
			s.alignment = iv.default_element_alignment();
			s.create_symbol = i_sym->get_active();
			const int pidx = i_preset->get_active_row_number();
			s.vectorize_preset_name = (pidx == 1) ? "Grey" : (pidx == 2 ? "Color" : "Black and White");
			iv.set_remembered_import_settings(s);
			if (const synfigapp::VectorizePreset *cur = iv.find_preset(s.vectorize_preset_name)) {
				synfigapp::VectorizePreset upd = *cur;
				upd.threshold = i_thresh->get_value();
				upd.close_gaps_px = i_gaps->get_value_as_int();
				upd.expand_to_under_art = i_under->get_active();
				iv.add_or_update_preset(upd);
			}
		};
		i_preset->signal_changed().connect(apply_imp_ui);
		i_align->signal_changed().connect(apply_imp_ui);
		i_thresh->signal_value_changed().connect(apply_imp_ui);
		i_gaps->signal_value_changed().connect(apply_imp_ui);
		i_density->signal_value_changed().connect(apply_imp_ui);
		i_under->signal_toggled().connect(apply_imp_ui);
		i_sym->signal_toggled().connect(apply_imp_ui);
		b_dist->signal_clicked().connect([this]() {
			if (!canvas_interface() || !get_selection_manager()) return;
			Layer::Handle sel = get_selection_manager()->get_selected_layer();
			if (sel) synfigapp::ImportVectorizer::instance().distribute_to_layers(*canvas_interface(), sel);
		});

		ig->attach(*Gtk::manage(new Gtk::Label(_("Preset:"))), 0, ir, 1, 1);
		ig->attach(*i_preset,  1, ir++, 2, 1);
		ig->attach(*Gtk::manage(new Gtk::Label(_("Alignment:"))), 0, ir, 1, 1);
		ig->attach(*i_align,   1, ir++, 2, 1);
		ig->attach(*Gtk::manage(new Gtk::Label(_("Threshold / Gaps:"))), 0, ir, 1, 1);
		ig->attach(*i_thresh,  1, ir, 1, 1); ig->attach(*i_gaps, 2, ir++, 1, 1);
		ig->attach(*Gtk::manage(new Gtk::Label(_("Bitmap Density %:"))), 0, ir, 1, 1);
		ig->attach(*i_density, 1, ir++, 2, 1);
		ig->attach(*i_under,   0, ir++, 3, 1);
		ig->attach(*i_sym,     0, ir++, 3, 1);
		ig->attach(*b_dist,    0, ir++, 3, 1);

		ig->show_all();
		imp_pop->add(*ig);
		imp_btn->set_popover(*imp_pop);
		side_popovers_["vectorize"] = imp_pop;
		imp_btn->show();

		Gtk::ToolItem *i_item = Gtk::manage(new Gtk::ToolItem());
		i_item->add(*imp_btn);
		i_item->show();
		top_toolbar->append(*i_item);
		add_popover_overflow_entry(i_item, imp_btn, imp_pop, top_toolbar, _("Vectorize"));
	}

	{ // Export: pick a format, then render it through the real render dialog (File > Render).
		Gtk::MenuButton *exp_btn = Gtk::manage(new Gtk::MenuButton());
		exp_btn->set_label(_("Export"));
		exp_btn->set_relief(Gtk::RELIEF_NONE);
		exp_btn->set_tooltip_text(_("Export the scene as a video, an image sequence, a GIF or a sprite sheet"));

		Gtk::Popover *exp_pop = Gtk::manage(new Gtk::Popover(*exp_btn));
		Gtk::Grid *eg = Gtk::manage(new Gtk::Grid());
		eg->set_border_width(10);
		eg->set_row_spacing(6);
		eg->set_column_spacing(8);
		int er = 0;

		Gtk::Label *e_hdr = Gtk::manage(new Gtk::Label());
		e_hdr->set_markup(strprintf("<b>%s</b>", Glib::Markup::escape_text(_("Export")).c_str()));
		e_hdr->set_halign(Gtk::ALIGN_START);
		eg->attach(*e_hdr, 0, er++, 2, 1);

		Gtk::ComboBoxText *e_fmt = Gtk::manage(new Gtk::ComboBoxText());
		for (const synfigapp::ExportPreset& preset : synfigapp::export_presets())
			e_fmt->append(preset.id, _(preset.label.c_str()));
		const std::string last = synfigapp::Main::settings().get_value("export.preset", "mp4_h264");
		if (!e_fmt->set_active_id(last))
			e_fmt->set_active(0);

		Gtk::Label *e_note = Gtk::manage(new Gtk::Label());
		e_note->set_halign(Gtk::ALIGN_START);
		e_note->get_style_context()->add_class("dim-label");
		auto update_note = [e_fmt, e_note]() {
			const synfigapp::ExportPreset* preset = synfigapp::find_export_preset(e_fmt->get_active_id());
			if (!preset) return;
			const Glib::ustring kind = preset->is_movie ? _("One file") : _("One file per frame");
			const Glib::ustring alpha = preset->keeps_alpha ? _("keeps transparency") : _("no transparency");
			e_note->set_text(kind + " · " + alpha);
		};
		update_note();
		e_fmt->signal_changed().connect([e_fmt, update_note]() {
			synfigapp::Main::settings().set_value("export.preset", std::string(e_fmt->get_active_id()));
			update_note();
		});

		Gtk::Button *e_go = Gtk::manage(new Gtk::Button(_("Export...")));
		e_go->get_style_context()->add_class("suggested-action");
		e_go->set_tooltip_text(_("Choose the file name and start rendering"));
		e_go->signal_clicked().connect([this, e_fmt, exp_pop]() {
			const synfigapp::ExportPreset* preset = synfigapp::find_export_preset(e_fmt->get_active_id());
			if (!preset) return;
			exp_pop->popdown();
			render_settings.present_preset(*preset);
		});

		eg->attach(*Gtk::manage(new Gtk::Label(_("Format:"))), 0, er, 1, 1);
		eg->attach(*e_fmt, 1, er++, 1, 1);
		eg->attach(*e_note, 1, er++, 1, 1);
		eg->attach(*e_go, 1, er++, 1, 1);

		eg->show_all();
		exp_pop->add(*eg);
		exp_btn->set_popover(*exp_pop);
		side_popovers_["export"] = exp_pop;
		exp_btn->show();

		Gtk::ToolItem *e_item = Gtk::manage(new Gtk::ToolItem());
		e_item->add(*exp_btn);
		e_item->show();
		top_toolbar->append(*e_item);
		add_popover_overflow_entry(e_item, exp_btn, exp_pop, top_toolbar, _("Export"));
	}

	{ // T8.14: Workspace Preferences, Shortcuts & Scripts Manager popover (GTK 4-safe)
		Gtk::MenuButton *wsp_btn = Gtk::manage(new Gtk::MenuButton());
		wsp_btn->set_label(_("Workspace"));
		wsp_btn->set_relief(Gtk::RELIEF_NONE);
		wsp_btn->set_tooltip_text(_("Auto-save, missing files, preferences and shortcuts"));

		Gtk::Popover *wsp_pop = Gtk::manage(new Gtk::Popover(*wsp_btn));
		Gtk::Grid *wg = Gtk::manage(new Gtk::Grid());
		wg->set_border_width(8);
		wg->set_row_spacing(5);
		wg->set_column_spacing(6);
		int wr = 0;

		Gtk::Label *w_hdr = Gtk::manage(new Gtk::Label());
		w_hdr->set_markup(strprintf("<b>%s</b>", Glib::Markup::escape_text(_("Workspace")).c_str()));
		w_hdr->set_halign(Gtk::ALIGN_START);
		wg->attach(*w_hdr, 0, wr++, 2, 1);

		// Only settings the program really uses. Auto-save is the same setting as in
		// Preferences (AutoRecover), so it is saved with the other preferences.
		Gtk::CheckButton *w_asav_on = Gtk::manage(new Gtk::CheckButton(_("Auto-save a backup every")));
		Gtk::SpinButton *w_asav = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(15, 1, 3600, 1, 10), 1, 0));
		Gtk::Label *w_asav_unit = Gtk::manage(new Gtk::Label(_("seconds")));
		Gtk::Box *w_asav_box = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 6));
		w_asav_box->pack_start(*w_asav_on, false, false);
		w_asav_box->pack_start(*w_asav, false, false);
		w_asav_box->pack_start(*w_asav_unit, false, false);
		wg->attach(*w_asav_box, 0, wr++, 2, 1);

		auto syncing = std::make_shared<bool>(false);
		auto sync_wsp_ui = [w_asav_on, w_asav, syncing]() {
			if (!App::auto_recover) return;
			*syncing = true;
			w_asav_on->set_active(App::auto_recover->get_enabled());
			w_asav->set_value(std::max(1, App::auto_recover->get_timeout_ms() / 1000));
			w_asav->set_sensitive(App::auto_recover->get_enabled());
			*syncing = false;
		};
		wsp_pop->signal_show().connect(sync_wsp_ui);
		auto apply_asav = [w_asav_on, w_asav, syncing]() {
			if (*syncing || !App::auto_recover) return;
			App::auto_recover->set_timeout_ms(w_asav->get_value_as_int() * 1000);
			App::auto_recover->set_enabled(w_asav_on->get_active());
			w_asav->set_sensitive(w_asav_on->get_active());
		};
		w_asav_on->signal_toggled().connect(apply_asav);
		w_asav->signal_value_changed().connect(apply_asav);

		Gtk::Button *b_check = Gtk::manage(new Gtk::Button(_("Check Files")));
		b_check->set_tooltip_text(_("Look for imported images and sounds that are missing on disk"));
		Gtk::Label *w_status = Gtk::manage(new Gtk::Label());
		w_status->set_halign(Gtk::ALIGN_START);
		w_status->set_line_wrap(true);
		w_status->set_max_width_chars(40);
		b_check->signal_clicked().connect([this, w_status]() {
			if (!get_canvas()) return;
			const synfigapp::CheckFilesReport r = synfigapp::WorkspacePrefsManager::check_files(get_canvas());
			if (r.total_references == 0) {
				w_status->set_text(_("This scene uses no image or sound files."));
				return;
			}
			if (r.missing_files.empty()) {
				w_status->set_text(strprintf(_("All %d files were found."), r.total_references));
				return;
			}
			String text = strprintf(_("%d of %d files are missing:"), int(r.missing_files.size()), r.total_references);
			for (size_t i = 0; i < r.missing_files.size() && i < 6; ++i)
				text += "\n" + synfig::filesystem::Path(r.missing_files[i]).filename().u8string();
			if (r.missing_files.size() > 6)
				text += "\n…";
			w_status->set_text(text);
		});
		wg->attach(*b_check, 0, wr, 1, 1);

		Gtk::Button *b_prefs = Gtk::manage(new Gtk::Button(_("Preferences…")));
		b_prefs->signal_clicked().connect([wsp_pop]() { wsp_pop->popdown(); App::show_setup(); });
		wg->attach(*b_prefs, 1, wr++, 1, 1);
		Gtk::Button *b_keys = Gtk::manage(new Gtk::Button(_("Keyboard Shortcuts…")));
		b_keys->signal_clicked().connect([wsp_pop]() { wsp_pop->popdown(); App::window_shortcuts(); });
		wg->attach(*b_keys, 1, wr++, 1, 1);
		wg->attach(*w_status, 0, wr++, 2, 1);

		wg->show_all();
		wsp_pop->add(*wg);
		wsp_btn->set_popover(*wsp_pop);
		side_popovers_["workspace"] = wsp_pop;
		wsp_btn->show();

		Gtk::ToolItem *w_item = Gtk::manage(new Gtk::ToolItem());
		w_item->add(*wsp_btn);
		w_item->show();
		top_toolbar->append(*w_item);
		add_popover_overflow_entry(w_item, wsp_btn, wsp_pop, top_toolbar, _("Workspace"));
	}

	if(App::enable_mainwin_toolbar)
		top_toolbar->show();
	else
		top_toolbar->hide();
	cancel=false;

	return top_toolbar;
}

Gtk::Widget*
CanvasView::create_stop_button()
{
	stopbutton = Gtk::manage(new Gtk::Button());
	stopbutton->set_image_from_icon_name("process-stop");
	stopbutton->signal_clicked().connect(SLOT_EVENT(EVENT_STOP));
	stopbutton->set_relief(Gtk::RELIEF_NONE);
	stopbutton->set_tooltip_text(_("Stop current operation"));
	stopbutton->set_sensitive(false);
	stopbutton->show();

	return stopbutton;
}

Gtk::Widget*
CanvasView::create_right_toolbar()
{
	right_toolbar = manage(new Gtk::Toolbar());
	right_toolbar->set_icon_size(Gtk::IconSize::from_name("synfig-small_icon_16x16"));
	right_toolbar->set_toolbar_style(Gtk::TOOLBAR_ICONS);
	right_toolbar->set_property("orientation", Gtk::ORIENTATION_VERTICAL);
	right_toolbar->get_style_context()->add_class("lb-art-bar");

	// Harmony iconic vertical Art Layer selector (O / L / C / U + All) right inside Camera View
	{
		Gtk::Box *art_box = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 2));
		art_box->set_margin_top(2);
		art_box->set_margin_bottom(4);

		Gtk::RadioButton::Group art_grp;
		struct ArtBtnDef { const char* lbl; const char* tip; synfigapp::ArtLayers::Art art; };
		const ArtBtnDef defs[4] = {
			{ "O", N_("Overlay Art Layer"),  synfigapp::ArtLayers::OVERLAY },
			{ "L", N_("Line Art Layer"),     synfigapp::ArtLayers::LINE_ART },
			{ "C", N_("Colour Art Layer"),   synfigapp::ArtLayers::COLOR_ART },
			{ "U", N_("Underlay Art Layer"), synfigapp::ArtLayers::UNDERLAY }
		};
		for (int i = 0; i < 4; ++i) {
			Gtk::RadioButton *rb = Gtk::manage(new Gtk::RadioButton(art_grp, defs[i].lbl));
			rb->set_mode(false); // draw as toggle button
			rb->get_style_context()->add_class("lb-art-btn");
			rb->set_tooltip_text(_(defs[i].tip));
			if (defs[i].art == synfigapp::ArtLayers::LINE_ART)
				rb->set_active(true);
			const synfigapp::ArtLayers::Art target_art = defs[i].art;
			rb->signal_toggled().connect([this, rb, target_art]() {
				if (rb->get_active() && synfigapp::ArtLayers::get_current() != target_art) {
					synfigapp::ArtLayers::switch_to(target_art);
					if (work_area) work_area->queue_render();
				}
			});
			// The L key (Switch Line/Colour Art) changes the art layer too
			synfigapp::ArtLayers::signal_display_changed().connect(sigc::track_obj([rb, target_art]() {
				if (synfigapp::ArtLayers::get_current() == target_art && !rb->get_active())
					rb->set_active(true);
			}, *rb));
			art_box->pack_start(*rb, false, false, 0);
		}

		Gtk::ToggleButton *b_prev_all = Gtk::manage(new Gtk::ToggleButton("👁"));
		b_prev_all->get_style_context()->add_class("lb-art-btn");
		b_prev_all->set_tooltip_text(_("Preview All Art Layers (uncheck to isolate active Art Layer)"));
		b_prev_all->set_active(true);
		b_prev_all->signal_toggled().connect([this, b_prev_all]() {
			synfigapp::ArtLayers::set_preview_mode(
				b_prev_all->get_active()
					? synfigapp::ArtLayers::PREVIEW_ALL
					: synfigapp::ArtLayers::PREVIEW_ACTIVE_ONLY);
			if (work_area) work_area->queue_render();
		});
		art_box->pack_start(*b_prev_all, false, false, 2);
		art_box->show_all();

		Gtk::ToolItem *art_item = Gtk::manage(new Gtk::ToolItem());
		art_item->add(*art_box);
		art_item->show();
		right_toolbar->append(*art_item);
		right_toolbar->append(*create_tool_separator());
	}

	// Keep legacy Synfig grid/guide/duck controls wired inside a compact Harmony "Handles" popover
	// so the Camera View right rail stays pure Harmony (O / L / C / U / Preview All + Controls)
	Gtk::Toolbar *legacy_controls_tb = Gtk::manage(new Gtk::Toolbar());
	legacy_controls_tb->set_property("orientation", Gtk::ORIENTATION_HORIZONTAL);
	legacy_controls_tb->set_icon_size(Gtk::IconSize::from_name("synfig-small_icon_16x16"));
	legacy_controls_tb->set_toolbar_style(Gtk::TOOLBAR_ICONS);

	{ // Show grid toggle button
		show_grid = Gtk::manage(new Gtk::ToggleToolButton());
		show_grid->set_active(work_area->grid_status());
		show_grid->set_icon_name("show_grid_icon");
		show_grid->signal_toggled().connect(
			sigc::mem_fun(*this, &CanvasView::toggle_show_grid));
		show_grid->set_label(_("Show Grid"));
		show_grid->set_tooltip_text(_("Show Grid when enabled"));
		show_grid->show();

		legacy_controls_tb->append(*show_grid);
	}

	{ // Snap to grid toggle button
		snap_grid = Gtk::manage(new Gtk::ToggleToolButton());
		snap_grid->set_active(work_area->grid_status());
		snap_grid->set_icon_name("snap_grid_icon");
		snap_grid->signal_toggled().connect(
			sigc::mem_fun(*this, &CanvasView::toggle_snap_grid));
		snap_grid->set_label(_("Snap to Grid"));
		snap_grid->set_tooltip_text(_("Snap to Grid when enabled"));
		snap_grid->show();

		legacy_controls_tb->append(*snap_grid);
	}

	{ // Show guide toggle button
		show_guides = Gtk::manage(new Gtk::ToggleToolButton());
		show_guides->set_active(work_area->get_show_guides());
		show_guides->set_icon_name("show_guideline_icon");
		show_guides->signal_toggled().connect(
			sigc::mem_fun(*this, &CanvasView::toggle_show_guides));
		show_guides->set_label(_("Show Guides"));
		show_guides->set_tooltip_text(_("Show Guides when enabled"));
		show_guides->show();

		legacy_controls_tb->append(*show_guides);
	}

	{ // Snap to guides toggle button
		snap_guides = Gtk::manage(new Gtk::ToggleToolButton());
		snap_guides->set_active(work_area->get_guide_snap());
		snap_guides->set_icon_name("snap_guideline_icon");
		snap_guides->signal_toggled().connect(
			sigc::mem_fun(*this, &CanvasView::toggle_snap_guides));
		snap_guides->set_label(_("Snap to Guides"));
		snap_guides->set_tooltip_text(_("Snap to Guides when enabled"));
		snap_guides->show();

		legacy_controls_tb->append(*snap_guides);
	}

	legacy_controls_tb->append(*create_tool_separator());

	// ToggleDuckDial widget
	Duck::Type m = work_area->get_type_mask();
	toggleducksdial.update_toggles(m);
	toggleducksdial.signal_ducks_position().connect(
		sigc::bind(sigc::mem_fun(*this, &CanvasView::toggle_duck_mask),Duck::TYPE_POSITION));
	toggleducksdial.signal_ducks_vertex().connect(
		sigc::bind(sigc::mem_fun(*this, &CanvasView::toggle_duck_mask),Duck::TYPE_VERTEX));
	toggleducksdial.signal_ducks_tangent().connect(
		sigc::bind(sigc::mem_fun(*this, &CanvasView::toggle_duck_mask),Duck::TYPE_TANGENT));
	toggleducksdial.signal_ducks_radius().connect(
		sigc::bind(sigc::mem_fun(*this, &CanvasView::toggle_duck_mask),Duck::TYPE_RADIUS));
	toggleducksdial.signal_ducks_width().connect(
		sigc::bind(sigc::mem_fun(*this, &CanvasView::toggle_duck_mask),Duck::TYPE_WIDTH));
	toggleducksdial.signal_ducks_angle().connect(
		sigc::bind(sigc::mem_fun(*this, &CanvasView::toggle_duck_mask),Duck::TYPE_ANGLE));
	toggleducksdial.insert_to_toolbar(*legacy_controls_tb);
	legacy_controls_tb->show_all();

	{
		Gtk::MenuButton *handles_btn = Gtk::manage(new Gtk::MenuButton());
		handles_btn->set_label("⚙");
		handles_btn->set_relief(Gtk::RELIEF_NONE);
		handles_btn->get_style_context()->add_class("lb-art-btn");
		handles_btn->set_tooltip_text(_("Stage Controls, Grid, Guides & Handle Visibility"));
		Gtk::Popover *handles_pop = Gtk::manage(new Gtk::Popover(*handles_btn));
		handles_pop->set_position(Gtk::POS_LEFT);
		handles_pop->add(*legacy_controls_tb);
		handles_btn->set_popover(*handles_pop);
		handles_btn->show();

		Gtk::ToolItem *handles_item = Gtk::manage(new Gtk::ToolItem());
		handles_item->add(*handles_btn);
		handles_item->show();
		right_toolbar->append(*handles_item);
	}

	right_toolbar->show();

	return right_toolbar;
}

void CanvasView::grab_focus()
{
	work_area->grab_focus();
}

void
CanvasView::on_current_time_widget_changed()
{
	set_time(current_time_widget->get_value());

	// show the value being used - it will have been rounded to nearest frame
	// this was already being done elsewhere, but only if the time was really changed;
	// if the current time was 6f and the user edited it to 6.1f, then the 6.1f would
	// be left in the display without the following line to fix it
	current_time_widget->set_value(get_time());
	current_time_widget->set_position(-1); // leave the cursor at the end
}

void
CanvasView::on_set_end_time_widget_changed()
{
	if (framedial->get_end_time() == get_canvas()->rend_desc().get_time_end())
		return;

	RendDesc rend_desc = get_canvas()->rend_desc();
	rend_desc.set_time_end(framedial->get_end_time());
	canvas_interface()->set_rend_desc(rend_desc);
}

//! Selected layers as a vector, for synfigapp::LayerKeys
static synfigapp::LayerKeys::LayerList
layer_vector(const synfigapp::SelectionManager::LayerList& layers)
{
	return synfigapp::LayerKeys::LayerList(layers.begin(), layers.end());
}

void
CanvasView::init_menus()
{
	//cache the position of desired widgets

	/*Menus to worry about:
	- filemenu
	- editmenu
	- layermenu
	- duckmaskmenu
	- mainmenu
	- canvasmenu
	- viewmenu
	*/

	struct ActionMetadata {
		std::string name;
		std::string icon;
		std::string label;
		std::string tooltip;
		std::function<void()> slot;
	};

	const Glib::ustring no_keys = _("There is no keyframe to change. The selected layers need keyframes, inside the playback range when it is on.");
	const std::vector<ActionMetadata> action_list = {
		{"save",    "action_doc_save_icon",   N_("Save"),      N_("Save"), sigc::hide_return(sigc::mem_fun(*get_instance(), &studio::Instance::save)) },
		{"save-as", "action_doc_saveas_icon", N_("Save As..."), N_("Save As"), sigc::hide_return(sigc::mem_fun(*get_instance(), &studio::Instance::dialog_save_as)) },

		{"export",            "action_doc_saveas_icon", N_("Export..."),            N_("Export"), sigc::hide_return(sigc::mem_fun(*get_instance(), &studio::Instance::dialog_export)) },
		{"revert",            "document-revert",        N_("Revert"),               N_("Revert document as it was last saved"), sigc::hide_return(sigc::mem_fun(*get_instance(), &studio::Instance::safe_revert)) },
		{"import",            "",                       N_("Import..."),            "", sigc::hide_return(sigc::mem_fun(*this, &CanvasView::import_file)) },
		{"import-sequence",   "",                       N_("Import Sequence..."),   "", sigc::hide_return(sigc::mem_fun(*this, &CanvasView::import_sequence)) },
		{"show-dependencies", "",                       N_("Show Dependencies..."), "", sigc::hide_return(sigc::mem_fun(*this, &CanvasView::show_dependencies)) },
		{"render",            "render_options_icon",    N_("Render..."),            "", sigc::mem_fun0(render_settings, &RenderSettings::present) },
		{"preview",           "preview_options_icon",   N_("Preview..."),           "", sigc::mem_fun(*this, &CanvasView::on_preview_option) },
		{"close-document",    "window-close",           N_("Close Document"),       "", sigc::hide_return(sigc::mem_fun(*this, &CanvasView::close_instance)) },
		{"quit",              "application-exit",       N_("Quit"),                 "",  sigc::hide_return(sigc::ptr_fun(&App::quit)) },

		{"select-all-ducks",    "", N_("Select All Handles"), "", sigc::mem_fun(*work_area, &WorkArea::select_all_ducks) },
		{"unselect-all-ducks",  "", N_("Unselect All Handles"), "", sigc::mem_fun(*work_area, &WorkArea::unselect_all_ducks) },
		{"select-all-layers",   "", N_("Select All Layers"), "", sigc::mem_fun(*this, &CanvasView::on_select_layers) },
		{"unselect-all-layers", "", N_("Unselect All Layers"), "", sigc::mem_fun(*this, &CanvasView::on_unselect_layers) },
		{"select-invert-layers", "", N_("Invert Selection"), "", sigc::mem_fun(*this, &CanvasView::on_invert_layer_selection) },
		{"select-parent-layer", "", N_("Select Parent Layer"), "", sigc::mem_fun(*this, &CanvasView::on_select_parent_layer) },
		{"select-parent-node", "", N_("Select Parent Node"), "", sigc::bind(sigc::mem_fun(*this, &CanvasView::select_related_node), synfigapp::NodeViewModel::RELATION_PARENT, true) },
		{"select-child-node", "", N_("Select Child Node"), "", sigc::bind(sigc::mem_fun(*this, &CanvasView::select_related_node), synfigapp::NodeViewModel::RELATION_CHILD, true) },
		{"select-all-children-node", "", N_("Select All Children"), "", sigc::bind(sigc::mem_fun(*this, &CanvasView::select_related_node), synfigapp::NodeViewModel::RELATION_ALL_CHILDREN, true) },
		{"select-prev-node", "", N_("Select Previous Sibling Node"), "", sigc::bind(sigc::mem_fun(*this, &CanvasView::select_related_node), synfigapp::NodeViewModel::RELATION_PREVIOUS, true) },
		{"select-next-node", "", N_("Select Next Sibling Node"), "", sigc::bind(sigc::mem_fun(*this, &CanvasView::select_related_node), synfigapp::NodeViewModel::RELATION_NEXT, true) },
		{"select-parent-node-all", "", N_("Select Parent Node or Effect"), "", sigc::bind(sigc::mem_fun(*this, &CanvasView::select_related_node), synfigapp::NodeViewModel::RELATION_PARENT, false) },
		{"select-child-node-all", "", N_("Select Child Node or Effect"), "", sigc::bind(sigc::mem_fun(*this, &CanvasView::select_related_node), synfigapp::NodeViewModel::RELATION_CHILD, false) },
		{"select-all-children-node-all", "", N_("Select All Children (incl. Effects)"), "", sigc::bind(sigc::mem_fun(*this, &CanvasView::select_related_node), synfigapp::NodeViewModel::RELATION_ALL_CHILDREN, false) },
		{"layer-lock", "", N_("Lock Selected Layers"), "", sigc::bind(sigc::mem_fun(*this, &CanvasView::on_layers_lock), true) },
		{"layer-unlock", "", N_("Unlock Selected Layers"), "", sigc::bind(sigc::mem_fun(*this, &CanvasView::on_layers_lock), false) },
		{"layer-lock-all", "", N_("Lock All Layers"), "", sigc::bind(sigc::mem_fun(*this, &CanvasView::on_layers_lock_all), true, false) },
		{"layer-unlock-all", "", N_("Unlock All Layers"), "", sigc::bind(sigc::mem_fun(*this, &CanvasView::on_layers_lock_all), false, false) },
		{"layer-lock-others", "", N_("Lock All Other Layers"), "", sigc::bind(sigc::mem_fun(*this, &CanvasView::on_layers_lock_all), true, true) },
		{"layer-enable-all", "", N_("Enable All Layers"), "", sigc::bind(sigc::mem_fun(*this, &CanvasView::on_layers_enable_all), true) },
		{"layer-disable-all", "", N_("Disable All Layers"), "", sigc::bind(sigc::mem_fun(*this, &CanvasView::on_layers_enable_all), false) },
		{"breakdown-extra-views", "", N_("Break Down Extra Views into Existing Layers"), "", [this]() {
			if (!has_selected_layers()) {
				show_notice(_("Select one or more layers first."));
				return;
			}
			const auto sel = get_selection_manager()->get_selected_layers();
			synfigapp::LayerKeys::LayerList src(sel.begin(), sel.end());
			const int moved = synfigapp::LayerKeys::breakdown_extra_views(canvas_interface(), src, {}, get_time());
			if (moved > 0)
				show_notice(synfig::strprintf(_("Broke down %d view(s) into existing layers."), moved));
			else
				show_notice(_("No matching existing layers found to receive extra views."));
		} },

		{"pause",               "animate_pause_icon",  N_("Pause"), "", sigc::mem_fun(*this, &CanvasView::stop_async) },
		{"animate",             "animate_mode_off_icon", N_("Record Keyframes"), "", sigc::mem_fun(*this, &CanvasView::toggle_animatebutton) },
		{"refresh",             "view-refresh",        N_("Refresh"), "", sigc::hide_return(sigc::bind(sigc::mem_fun(*this, &CanvasView::process_event_key), EVENT_REFRESH)) },
		{"properties",          "document-properties", N_("Properties..."), "", sigc::mem_fun0(canvas_properties, &CanvasProperties::present) },
		{"resize-canvas",       "",                    N_("Resize..."), "", sigc::mem_fun0(canvas_resize, &CanvasResize::present)},
		{"add-keyframe-all",    "",                    N_("Add Keyframe"), "", [this]() { run_on_layers(_("Add Keyframe"), [this](const LayerVector& layers) -> bool { return synfigapp::LayerKeys::key_all(canvas_interface(), layers, get_time()); }, _("The selected layers already have a keyframe at this frame.")); } },
		{"add-keyframe-position", "",                  N_("Add Position Keyframe"), "", [this]() { run_on_layers(_("Add Position Keyframe"), [this](const LayerVector& layers) -> bool { return synfigapp::LayerKeys::key_position(canvas_interface(), layers, get_time()); }, _("The selected layers already have a position keyframe at this frame.")); } },
		{"seek-prev-layer-key", "",                    N_("Previous Keyframe of Selection"), "", [this]() { seek_layer_key(false); } },
		{"seek-next-layer-key", "",                    N_("Next Keyframe of Selection"), "", [this]() { seek_layer_key(true); } },
		{"reset-transform",     "",                    N_("Reset"), "", [this]() { run_on_layers(_("Reset"), [this](const LayerVector& layers) -> bool { return synfigapp::LayerKeys::reset(canvas_interface(), layers, get_time(), synfigapp::LayerKeys::RESET_TRANSFORM); }); } },
		{"reset-all",           "",                    N_("Reset All"), "", [this]() { run_on_layers(_("Reset All"), [this](const LayerVector& layers) -> bool { return synfigapp::LayerKeys::reset(canvas_interface(), layers, get_time(), synfigapp::LayerKeys::RESET_ALL); }); } },
		{"reset-all-except-z",  "",                    N_("Reset All Except Z"), "", [this]() { run_on_layers(_("Reset All Except Z"), [this](const LayerVector& layers) -> bool { return synfigapp::LayerKeys::reset(canvas_interface(), layers, get_time(), synfigapp::LayerKeys::RESET_ALL_EXCEPT_Z); }); } },
		{"clear-all-values",    "",                    N_("Clear All Values"), "", [this]() { run_on_layers(_("Clear All Values"), [this](const LayerVector& layers) -> bool { return synfigapp::LayerKeys::clear_values(canvas_interface(), layers, get_time()); }, _("The selected layers have no animation.")); } },
		{"flip-animation-h",    "",                    N_("Flip Horizontal"), "", [this]() { run_on_layers(_("Flip Horizontal"), [this](const LayerVector& layers) -> bool { return synfigapp::LayerKeys::flip(canvas_interface(), layers, get_time(), true); }); } },
		{"flip-animation-v",    "",                    N_("Flip Vertical"), "", [this]() { run_on_layers(_("Flip Vertical"), [this](const LayerVector& layers) -> bool { return synfigapp::LayerKeys::flip(canvas_interface(), layers, get_time(), false); }); } },
		{"remove-keyframe",     "",                    N_("Delete Keyframe"), "", [this]() { run_on_layers(_("Delete Keyframe"), [this](const LayerVector& layers) -> bool { return synfigapp::LayerKeys::remove_keys(canvas_interface(), layers, get_time()); }, _("The selected layers have no keyframe at this frame.")); } },
		{"toggle-tween",        "",                    N_("Tween On/Off"), "", [this]() { run_on_layers(_("Tween On/Off"), [this](const LayerVector& layers) -> bool { return synfigapp::WaypointEase::toggle_tween(canvas_interface(), layers, get_time()) > 0; }, _("There is no tween here: put the playhead between two keyframes.")); } },
		{"insert-frame-here",   "",                    N_("Insert Frame"), "", [this]() { insert_frame_here(1); } },
		{"remove-frame-here",   "",                    N_("Remove Frame"), "", [this]() { insert_frame_here(-1); } },
		{"extend-exposure",     "",                    N_("Extend Exposure"), "", [this]() { Dock_Substitutions::extend_exposure_selected(*this); } },
		{"rename-drawing",      "",                    N_("Rename Drawing..."), "", [this]() { Dock_Substitutions::rename_drawing_selected(*this); } },
		{"toggle-line-colour-art", "",                 N_("Switch Line/Colour Art"), "", [this]() {
			const synfigapp::ArtLayers::Art art = synfigapp::ArtLayers::get_current() == synfigapp::ArtLayers::LINE_ART
				? synfigapp::ArtLayers::COLOR_ART : synfigapp::ArtLayers::LINE_ART;
			synfigapp::ArtLayers::switch_to(art);
			show_notice(art == synfigapp::ArtLayers::LINE_ART ? _("Drawing in the Line Art") : _("Drawing in the Colour Art"));
			if (work_area) work_area->queue_render();
		} },
		{"nudge-z-forward",     "",                    N_("Nudge Forward (Z)"), "", [this]() { run_on_layers(_("Nudge Forward (Z)"), [this](const LayerVector& layers) -> bool { return synfigapp::LayerKeys::nudge_z(canvas_interface(), layers, get_time(), -TransformPrefs::get_z_nudge_step(), false); }); } },
		{"nudge-z-back",        "",                    N_("Nudge Backward (Z)"), "", [this]() { run_on_layers(_("Nudge Backward (Z)"), [this](const LayerVector& layers) -> bool { return synfigapp::LayerKeys::nudge_z(canvas_interface(), layers, get_time(), TransformPrefs::get_z_nudge_step(), false); }); } },
		{"nudge-z-maintain-forward", "",               N_("Maintain Size: Nudge Forward (Z)"), "", [this]() { run_on_layers(_("Maintain Size: Nudge Forward (Z)"), [this](const LayerVector& layers) -> bool { return synfigapp::LayerKeys::nudge_z(canvas_interface(), layers, get_time(), -TransformPrefs::get_z_nudge_step(), true); }); } },
		{"nudge-z-maintain-back",    "",               N_("Maintain Size: Nudge Backward (Z)"), "", [this]() { run_on_layers(_("Maintain Size: Nudge Backward (Z)"), [this](const LayerVector& layers) -> bool { return synfigapp::LayerKeys::nudge_z(canvas_interface(), layers, get_time(), TransformPrefs::get_z_nudge_step(), true); }); } },
		{"ease-none",         "",                    N_("No Ease"), "", [this, no_keys]() { run_on_layers(_("No Ease"), [this](const LayerVector& layers) -> bool { return synfigapp::WaypointEase::apply(canvas_interface(), layers, synfigapp::WaypointEase::NONE, edit_range_from(), edit_range_to()); }, no_keys); } },
		{"ease-fast",         "",                    N_("Fast Ease"), "", [this, no_keys]() { run_on_layers(_("Fast Ease"), [this](const LayerVector& layers) -> bool { return synfigapp::WaypointEase::apply(canvas_interface(), layers, synfigapp::WaypointEase::FAST, edit_range_from(), edit_range_to()); }, no_keys); } },
		{"ease-medium",       "",                    N_("Medium Ease"), "", [this, no_keys]() { run_on_layers(_("Medium Ease"), [this](const LayerVector& layers) -> bool { return synfigapp::WaypointEase::apply(canvas_interface(), layers, synfigapp::WaypointEase::MEDIUM, edit_range_from(), edit_range_to()); }, no_keys); } },
		{"ease-slow",         "",                    N_("Slow Ease"), "", [this, no_keys]() { run_on_layers(_("Slow Ease"), [this](const LayerVector& layers) -> bool { return synfigapp::WaypointEase::apply(canvas_interface(), layers, synfigapp::WaypointEase::SLOW, edit_range_from(), edit_range_to()); }, no_keys); } },
		{"ease-in-none", "", N_("No Ease In"), "", [this, no_keys]() { run_on_layers(_("No Ease In"), [this](const LayerVector& layers) -> bool { return synfigapp::WaypointEase::apply(canvas_interface(), layers, synfigapp::WaypointEase::NONE, edit_range_from(), edit_range_to(), synfigapp::WaypointEase::EASE_IN); }, no_keys); } },
		{"ease-in-fast", "", N_("Fast Ease In"), "", [this, no_keys]() { run_on_layers(_("Fast Ease In"), [this](const LayerVector& layers) -> bool { return synfigapp::WaypointEase::apply(canvas_interface(), layers, synfigapp::WaypointEase::FAST, edit_range_from(), edit_range_to(), synfigapp::WaypointEase::EASE_IN); }, no_keys); } },
		{"ease-in-medium", "", N_("Medium Ease In"), "", [this, no_keys]() { run_on_layers(_("Medium Ease In"), [this](const LayerVector& layers) -> bool { return synfigapp::WaypointEase::apply(canvas_interface(), layers, synfigapp::WaypointEase::MEDIUM, edit_range_from(), edit_range_to(), synfigapp::WaypointEase::EASE_IN); }, no_keys); } },
		{"ease-in-slow", "", N_("Slow Ease In"), "", [this, no_keys]() { run_on_layers(_("Slow Ease In"), [this](const LayerVector& layers) -> bool { return synfigapp::WaypointEase::apply(canvas_interface(), layers, synfigapp::WaypointEase::SLOW, edit_range_from(), edit_range_to(), synfigapp::WaypointEase::EASE_IN); }, no_keys); } },
		{"ease-out-none", "", N_("No Ease Out"), "", [this, no_keys]() { run_on_layers(_("No Ease Out"), [this](const LayerVector& layers) -> bool { return synfigapp::WaypointEase::apply(canvas_interface(), layers, synfigapp::WaypointEase::NONE, edit_range_from(), edit_range_to(), synfigapp::WaypointEase::EASE_OUT); }, no_keys); } },
		{"ease-out-fast", "", N_("Fast Ease Out"), "", [this, no_keys]() { run_on_layers(_("Fast Ease Out"), [this](const LayerVector& layers) -> bool { return synfigapp::WaypointEase::apply(canvas_interface(), layers, synfigapp::WaypointEase::FAST, edit_range_from(), edit_range_to(), synfigapp::WaypointEase::EASE_OUT); }, no_keys); } },
		{"ease-out-medium", "", N_("Medium Ease Out"), "", [this, no_keys]() { run_on_layers(_("Medium Ease Out"), [this](const LayerVector& layers) -> bool { return synfigapp::WaypointEase::apply(canvas_interface(), layers, synfigapp::WaypointEase::MEDIUM, edit_range_from(), edit_range_to(), synfigapp::WaypointEase::EASE_OUT); }, no_keys); } },
		{"ease-out-slow", "", N_("Slow Ease Out"), "", [this, no_keys]() { run_on_layers(_("Slow Ease Out"), [this](const LayerVector& layers) -> bool { return synfigapp::WaypointEase::apply(canvas_interface(), layers, synfigapp::WaypointEase::SLOW, edit_range_from(), edit_range_to(), synfigapp::WaypointEase::EASE_OUT); }, no_keys); } },
		{"ease-set", "", N_("Set Ease..."), "", [this]() { if (has_selected_layers()) Dialog_Ease::open(*App::main_window, canvas_interface(), layer_vector(get_selection_manager()->get_selected_layers()), edit_range_from(), edit_range_to()); } },
		{"retime", "", N_("Retime..."), "", [this]() {
			if (!has_selected_layers())
				return;
			const float fps = get_canvas()->rend_desc().get_frame_rate();
			const bool range = time_model()->get_play_bounds_enabled();
			const Time from = range ? time_model()->get_play_bounds_lower() : get_canvas()->rend_desc().get_time_start();
			const Time to = range ? time_model()->get_play_bounds_upper() : get_canvas()->rend_desc().get_time_end();
			Dialog_Retime::open(*App::main_window, canvas_interface(), layer_vector(get_selection_manager()->get_selected_layers()),
				(int)std::round(from * fps), (int)std::round(to * fps), [this](const Layer::Handle& group) {
					// Ready to change the rhythm: its curve shows in the Graphs panel
					get_selection_manager()->clear_selected_layers(); // a retimed node stays where it was, selected
					get_selection_manager()->set_selected_layer(group);
					// After LayerParamTreeStore::queue_rebuild() (150 ms) lists the parameters of the group
					Glib::signal_timeout().connect_once(sigc::bind(sigc::mem_fun(*this, &CanvasView::show_in_graphs), ValueDesc(group, synfigapp::Retime::get_curve_param(group))), 250);
				});
		} },
		{"stop-motion-keys",   "",                    N_("Stop Motion Keyframes"), "", [this, no_keys]() { run_on_layers(_("Stop Motion Keyframes"), [this](const LayerVector& layers) -> bool { return synfigapp::WaypointEase::stop_motion(canvas_interface(), layers, edit_range_from(), edit_range_to()); }, no_keys); } },
		{"steps-on-2",         "",                    N_("Steps On: Twos"), "", [this, no_keys]() { run_on_layers(_("Steps On: Twos"), [this](const LayerVector& layers) -> bool { return synfigapp::WaypointEase::steps_on(canvas_interface(), layers, 2, edit_range_from(), edit_range_to()); }, no_keys); } },
		{"steps-on-3",         "",                    N_("Steps On: Threes"), "", [this, no_keys]() { run_on_layers(_("Steps On: Threes"), [this](const LayerVector& layers) -> bool { return synfigapp::WaypointEase::steps_on(canvas_interface(), layers, 3, edit_range_from(), edit_range_to()); }, no_keys); } },
		{"steps-on-4",         "",                    N_("Steps On: Fours"), "", [this, no_keys]() { run_on_layers(_("Steps On: Fours"), [this](const LayerVector& layers) -> bool { return synfigapp::WaypointEase::steps_on(canvas_interface(), layers, 4, edit_range_from(), edit_range_to()); }, no_keys); } },
		{"join-position", "", N_("Position: X and Y Together"), "", [this]() { run_on_layers(_("Position: X and Y Together"), [this](const LayerVector& layers) -> bool { return synfigapp::LayerKeys::set_position_type(canvas_interface(), layers, get_time(), synfigapp::LayerKeys::PAIR_TOGETHER); }); } },
		{"separate-position", "", N_("Position: X and Y Separate"), "", [this]() { run_on_layers(_("Position: X and Y Separate"), [this](const LayerVector& layers) -> bool { return synfigapp::LayerKeys::set_position_type(canvas_interface(), layers, get_time(), synfigapp::LayerKeys::PAIR_SEPARATE); }); } },
		{"lock-scale", "", N_("Scale: Locked"), "", [this]() { run_on_layers(_("Scale: Locked"), [this](const LayerVector& layers) -> bool { return synfigapp::LayerKeys::set_scale_type(canvas_interface(), layers, get_time(), synfigapp::LayerKeys::PAIR_LOCKED); }); } },
		{"join-scale", "", N_("Scale: X and Y Together"), "", [this]() { run_on_layers(_("Scale: X and Y Together"), [this](const LayerVector& layers) -> bool { return synfigapp::LayerKeys::set_scale_type(canvas_interface(), layers, get_time(), synfigapp::LayerKeys::PAIR_TOGETHER); }); } },
		{"separate-scale", "", N_("Scale: X and Y Separate"), "", [this]() { run_on_layers(_("Scale: X and Y Separate"), [this](const LayerVector& layers) -> bool { return synfigapp::LayerKeys::set_scale_type(canvas_interface(), layers, get_time(), synfigapp::LayerKeys::PAIR_SEPARATE); }); } },
		{"motion-keys",        "",                    N_("Motion Keyframes"), "", [this, no_keys]() { run_on_layers(_("Motion Keyframes"), [this](const LayerVector& layers) -> bool { return synfigapp::WaypointEase::motion(canvas_interface(), layers, edit_range_from(), edit_range_to()); }, no_keys); } },
		{"steps-on-n",         "",                    N_("Steps On..."), "", [this]() { if (has_selected_layers()) Dialog_Frames::open(*App::main_window, canvas_interface(), Dialog_Frames::STEPS, layer_vector(get_selection_manager()->get_selected_layers()), edit_range_from(), edit_range_to()); } },
		{"insert-frames",       "",                    N_("Insert Frames..."), "", [this]() { Dialog_Frames::open(*App::main_window, canvas_interface(), Dialog_Frames::INSERT); } },
		{"remove-range-frames", "",                    N_("Remove Frames in Playback Range"), "", [this]() {
			if (!time_model()->get_play_bounds_enabled()) {
				show_notice(_("Turn on the playback range first."));
				return;
			}
			const float fps = get_canvas()->rend_desc().get_frame_rate();
			const int from = (int)std::round(time_model()->get_play_bounds_lower() * fps);
			const int to = (int)std::round(time_model()->get_play_bounds_upper() * fps);
			time_model()->set_play_bounds_enabled(false);
			synfigapp::Frames::remove(canvas_interface(), from, to - from + 1);
		} },
		{"remove-frames",       "",                    N_("Remove Frames..."), "", [this]() { Dialog_Frames::open(*App::main_window, canvas_interface(), Dialog_Frames::REMOVE); } },

		{"decrease-low-res-pixel-size", "", N_("Decrease Low-Res Pixel Size"), "", sigc::mem_fun(this, &CanvasView::decrease_low_res_pixel_size) },
		{"increase-low-res-pixel-size", "", N_("Increase Low-Res Pixel Size"), "",  sigc::mem_fun(this, &CanvasView::increase_low_res_pixel_size) },

		{"play",            "media-playback-start", N_("_Play"),          N_("Play"), sigc::mem_fun(*this, &CanvasView::on_play_pause_pressed) },
		{"dialog-flipbook", "",                     N_("Preview Window"), "", sigc::mem_fun0(preview_dialog, &Dialog_Preview::present) },

		{"canvas-zoom-fit",   "zoom-fit-best", N_("Best _Fit"),    N_("Best Fit"), sigc::mem_fun(*work_area, &WorkArea::zoom_fit) },
		{"canvas-zoom-100",   "zoom-original", N_("_Normal Size"), N_("Normal Size"), sigc::mem_fun(*work_area, &WorkArea::zoom_norm) },
		{"canvas-zoom-fit-2", "zoom-fit-best", N_("Best _Fit"),    N_("Best Fit"), sigc::mem_fun(*work_area, &WorkArea::zoom_fit) },
		{"canvas-zoom-in",    "zoom-in",       N_("Zoom _In"),     N_("Zoom In"), sigc::mem_fun(*work_area, &WorkArea::zoom_in) },
		{"canvas-zoom-in-2",  "zoom-in",       N_("Zoom _In"),     N_("Zoom In"), sigc::mem_fun(*work_area, &WorkArea::zoom_in) },
		{"canvas-zoom-out",   "zoom-out",      N_("Zoom _Out"),    N_("Zoom Out"), sigc::mem_fun(*work_area, &WorkArea::zoom_out) },
		{"canvas-zoom-out-2", "zoom-out",      N_("Zoom _Out"),    N_("Zoom Out"), sigc::mem_fun(*work_area, &WorkArea::zoom_out) },

		{"time-zoom-in",  "zoom-in",  N_("Zoom In on Timeline"),  "", sigc::mem_fun(*this, &CanvasView::time_zoom_in) },
		{"time-zoom-out", "zoom-out", N_("Zoom Out on Timeline"), "", sigc::mem_fun(*this, &CanvasView::time_zoom_out) },

		{"seek-next-frame", "animate_seek_next_frame_icon", N_("Seek to Next frame"),     "", sigc::bind(sigc::mem_fun(*canvas_interface(), &CanvasInterface::seek_frame),1) },
		{"seek-prev-frame", "animate_seek_prev_frame_icon", N_("Seek to Previous Frame"), "", sigc::bind(sigc::mem_fun(*canvas_interface(), &CanvasInterface::seek_frame),-1) },

		{"seek-next-second", "go-next",     N_("Seek Forward"),  N_("Seek Forward"), sigc::bind(sigc::mem_fun(*canvas_interface(), &CanvasInterface::seek_time),Time(1)) },
		{"seek-prev-second", "go-previous", N_("Seek Backward"), N_("Seek Backward"), sigc::bind(sigc::mem_fun(*canvas_interface(), &CanvasInterface::seek_time),Time(-1)) },

		{"seek-end",   "animate_seek_end_icon",   N_("Seek to End"),   "", sigc::mem_fun(*this, &CanvasView::on_seek_end_pressed) },
		{"seek-begin", "animate_seek_begin_icon", N_("Seek to Begin"), "", sigc::mem_fun(*this, &CanvasView::on_seek_begin_pressed) },

		{"swap-next-drawing", "go-next",     N_("Next Drawing"),     "", [this]() { Dock_Substitutions::step_selected(*this, 1); } },
		{"swap-prev-drawing", "go-previous", N_("Previous Drawing"), "", [this]() { Dock_Substitutions::step_selected(*this, -1); } },
		{"new-drawing",       "document-new", N_("New Drawing"),       "", [this]() { Dock_Substitutions::new_drawing_selected(*this, false); } },
		{"duplicate-drawing", "edit-copy",    N_("Duplicate Drawing"), "", [this]() { Dock_Substitutions::new_drawing_selected(*this, true); } },
		{"seek-next-exposure", "go-next",     N_("Seek to Next Exposure"),     "", [this]() { Dock_Substitutions::seek_exposure(*this, 1); } },
		{"seek-prev-exposure", "go-previous", N_("Seek to Previous Exposure"), "", [this]() { Dock_Substitutions::seek_exposure(*this, -1); } },

		{"jump-next-keyframe", "animate_seek_next_keyframe_icon", N_("Seek to Next Keyframe"),      "", sigc::mem_fun(*canvas_interface(), &CanvasInterface::jump_to_next_keyframe) },
		{"jump-prev-keyframe", "animate_seek_prev_keyframe_icon", N_("Seek to Previous Keyframe") , "", sigc::mem_fun(*canvas_interface(), &CanvasInterface::jump_to_prev_keyframe) },

	};

	action_group = Gtk::ActionGroup::create("canvasview");

	action_group->add(Gtk::Action::create("vectorize-image", _("Vectorize Image..."),
			_("Turn a scanned or drawn image into editable outline layers")),
		[this]() {
			// Non-modal chooser (GTK 4 has no Dialog::run); kept alive until it answers.
			static Glib::RefPtr<Gtk::FileChooserNative> chooser;
			chooser = Gtk::FileChooserNative::create(_("Vectorize Image"), *App::main_window,
				Gtk::FILE_CHOOSER_ACTION_OPEN, _("Vectorize"), _("Cancel"));
			Glib::RefPtr<Gtk::FileFilter> images = Gtk::FileFilter::create();
			images->set_name(_("Images"));
			for (const char* pat : { "*.png", "*.jpg", "*.jpeg", "*.bmp", "*.tif", "*.tiff", "*.tga", "*.psd" })
				images->add_pattern(pat);
			chooser->add_filter(images);
			chooser->signal_response().connect([this](int response) {
				if (response == Gtk::RESPONSE_ACCEPT && chooser) {
					const std::string file = chooser->get_filename();
					if (!canvas_interface()) return;
					const auto layers = synfigapp::ImportVectorizer::instance().vectorize_image_file(*canvas_interface(), file);
					if (layers.empty())
						show_notice(_("No line art was found in this image, or it could not be read."));
					else
						show_notice(Glib::ustring::compose(_("Vectorized into %1 outline layers."), layers.size()));
				}
				// Never destroy the chooser inside its own signal: drop it once GTK is idle.
				Glib::signal_idle().connect_once([]() { chooser.reset(); });
			});
			chooser->show();
		});

	for (const synfigapp::ExportPreset& preset : synfigapp::export_presets()) {
		const std::string id = preset.id;
		action_group->add(Gtk::Action::create("export-as-" + id, Glib::ustring(_(preset.label.c_str())) + "..."),
			[this, id]() {
				if (const synfigapp::ExportPreset* p = synfigapp::find_export_preset(id))
					render_settings.present_preset(*p);
			});
	}

	for (const auto& item : action_list) {
		if (!item.icon.empty()) {
			action_group->add( Gtk::Action::create_with_icon_name(item.name, item.icon, _(item.label.c_str()), _(item.tooltip.c_str())),
				item.slot
			);
		} else {
			action_group->add( Gtk::Action::create(item.name, _(item.label.c_str()), _(item.tooltip.c_str())), item.slot);
		}
	}

	// Prevent call to preview window before preview option has created the preview window
	action_group->get_action("dialog-flipbook")->set_sensitive(false);

	auto instance = get_instance().get();
	for ( const auto& plugin : App::plugin_manager.plugins() )
	{
		std::string id = plugin.id;
		action_group->add(
			Gtk::Action::create(id, plugin.name.get()),
			[instance, id](){instance->run_plugin(id, true);}
		);
	}

	// Low-Res Quality Menu
	for (int i : get_pixel_sizes()) {
		Glib::RefPtr<Gtk::RadioAction> action = Gtk::RadioAction::create(
			low_res_pixel_size_group,
			synfig::strprintf("lowres-pixel-%d", i),
			synfig::strprintf(_("Set Low-Res pixel size to %d"), i) );
		if (i == 2) { // default pixel size
			action->set_active();
			work_area->set_low_res_pixel_size(i);
		}
		action_group->add(
			action,
			sigc::bind(sigc::mem_fun(*work_area, &WorkArea::set_low_res_pixel_size), i) );
	}

	struct BoolActionMetadata {
		std::string name;
		std::string icon;
		std::string label;
		std::string tooltip;
		bool (WorkArea::*slot_to_get)(void) const;
		void (CanvasView::*slot_to_toogle)(void);
	};

	static const std::vector<BoolActionMetadata> bool_action_list = {
		{"toggle-rulers-show",          "",                          N_("Show Rulers"),             "", &WorkArea::get_show_rulers, &CanvasView::toggle_show_ruler },
		{"toggle-grid-show",            "show_grid_icon",            N_("Show Grid"),               "", &WorkArea::grid_status, &CanvasView::toggle_show_grid },
		{"toggle-grid-snap",            "snap_grid_icon",            N_("Snap to Grid"),            "", &WorkArea::get_grid_snap, &CanvasView::toggle_snap_grid },
		{"toggle-guide-show",           "show_guideline_icon",       N_("Show Guides"),             "", &WorkArea::get_show_guides, &CanvasView::toggle_show_guides },
		{"toggle-guide-snap",           "snap_guideline_icon",       N_("Snap to Guides"),          "", &WorkArea::get_guide_snap, &CanvasView::toggle_snap_guides },
		{"toggle-low-res",              "",                          N_("Use Low-Res"),             "", &WorkArea::get_low_resolution_flag, &CanvasView::toggle_low_res_pixel_flag },
		{"toggle-background-rendering", "background_rendering_icon", N_("Enable rendering in background"), "", &WorkArea::get_background_rendering, &CanvasView::toggle_background_rendering },
		{"toggle-onion-skin",           "onion_skin_icon",           N_("Show Onion Skin"),         "", &WorkArea::get_onion_skin, &CanvasView::toggle_onion_skin },
		{"toggle-onion-skin-keyframes", "keyframe_icon",             N_("Onion Skin on Keyframes"), "", &WorkArea::get_onion_skin_keyframes, &CanvasView::toggle_onion_skin_keyframes },
		{"toggle-motion-path",          "",                          N_("Show Motion Path"),        N_("Show the path of the selected layer. Drag a keyframe to move it, click it to go to its frame, right-click it for its options."), &WorkArea::get_show_motion_path, &CanvasView::toggle_motion_path },
		{"toggle-animate-range",        "",                          N_("Animate the Onion Skin Range"), N_("In Animate mode, an edit also moves the keyframes that the onion skin covers"), &WorkArea::get_animate_range, &CanvasView::toggle_animate_range },
		{"toggle-shift-trace",          "tool_rotate_icon",          N_("Shift & Trace"),           "", &WorkArea::get_shift_trace_edit_mode, &CanvasView::toggle_shift_trace },
		{"toggle-keyframe-lock-past",   "keyframe_lock_past_on_icon",   N_("Lock Past Keyframes"),    "", &WorkArea::get_keyframe_lock_past, &CanvasView::toggle_past_keyframe_button },
		{"toggle-keyframe-lock-future", "keyframe_lock_future_on_icon", N_("Lock Future Keyframes"),  "", &WorkArea::get_keyframe_lock_future, &CanvasView::toggle_future_keyframe_button },
	};

	for (const auto& item : bool_action_list) {
		bool current_value = (work_area->*item.slot_to_get)();

		auto action = Gtk::ToggleAction::create(item.name, _(item.label.c_str()));
		action->set_active(current_value);
		if (!item.icon.empty())
			action->set_icon_name(item.icon);
		if (!item.tooltip.empty())
			action->set_tooltip(_(item.tooltip.c_str()));
		action_group->add(action, sigc::mem_fun(*this, item.slot_to_toogle));
	}
	work_area->set_show_rulers(work_area->get_show_rulers());

	rulers_show_toggle = Glib::RefPtr<Gtk::ToggleAction>::cast_static(action_group->get_action("toggle-rulers-show"));
	grid_show_toggle = Glib::RefPtr<Gtk::ToggleAction>::cast_static(action_group->get_action("toggle-grid-show"));
	grid_snap_toggle = Glib::RefPtr<Gtk::ToggleAction>::cast_static(action_group->get_action("toggle-grid-snap"));
	guides_show_toggle = Glib::RefPtr<Gtk::ToggleAction>::cast_static(action_group->get_action("toggle-guide-show"));
	guides_snap_toggle = Glib::RefPtr<Gtk::ToggleAction>::cast_static(action_group->get_action("toggle-guide-snap"));
	background_rendering_toggle = Glib::RefPtr<Gtk::ToggleAction>::cast_static(action_group->get_action("toggle-background-rendering"));
	onion_skin_toggle = Glib::RefPtr<Gtk::ToggleAction>::cast_static(action_group->get_action("toggle-onion-skin"));
	onion_skin_keyframes_toggle = Glib::RefPtr<Gtk::ToggleAction>::cast_static(action_group->get_action("toggle-onion-skin-keyframes"));
	shift_trace_toggle = Glib::RefPtr<Gtk::ToggleAction>::cast_static(action_group->get_action("toggle-shift-trace"));

	// Pérola: the classic row under the stage is gone; its toggles live in View
	{
		auto lt = Gtk::ToggleAction::create("toggle-light-table", _("Light Table"), _("Dim the layers that are not being edited"));
		lt->set_active(synfigapp::ArtLayers::get_light_table_config().enabled);
		action_group->add(lt, [this, lt]() {
			synfigapp::ArtLayers::LightTableConfig c = synfigapp::ArtLayers::get_light_table_config();
			c.enabled = lt->get_active();
			synfigapp::ArtLayers::set_light_table_config(c);
			if (work_area) work_area->queue_render();
		});
		auto safe = Gtk::ToggleAction::create("toggle-safe-area", _("Safe Area"), _("Show the title-safe and action-safe frames"));
		safe->set_active(synfigapp::ViewControls::instance().grid().show_safe_area);
		action_group->add(safe, [this, safe]() {
			if (synfigapp::ViewControls::instance().grid().show_safe_area == safe->get_active()) return;
			synfigapp::ViewControls::instance().grid().show_safe_area = safe->get_active();
			synfigapp::ViewControls::instance().notify_changed();
			if (work_area) work_area->queue_draw();
		});
		synfigapp::ViewControls::instance().signal_changed().connect(sigc::track_obj([safe]() {
			const bool on = synfigapp::ViewControls::instance().grid().show_safe_area;
			if (safe->get_active() != on) safe->set_active(on);
		}, *this));
		auto full = Gtk::ToggleAction::create("toggle-full-render", _("Full Render in the Stage"), _("Off: fast OpenGL preview while you work"));
		full->set_active(synfigapp::ViewControls::instance().render_mode() == synfigapp::RENDER_NORMAL);
		action_group->add(full, [this, full]() {
			synfigapp::ViewControls::instance().set_render_mode(
				full->get_active() ? synfigapp::RENDER_NORMAL : synfigapp::RENDER_OPENGL_FAST);
			if (work_area) work_area->queue_render();
		});
		auto mirror = Gtk::ToggleAction::create("toggle-mirror-view", _("Mirror View"), _("Show the stage flipped left to right, to check a drawing. The render does not change."));
		mirror->set_active(synfigapp::ViewControls::instance().transform().mirror_view);
		action_group->add(mirror, [this, mirror]() {
			if (synfigapp::ViewControls::instance().transform().mirror_view == mirror->get_active()) return;
			synfigapp::ViewControls::instance().transform().mirror_view = mirror->get_active();
			synfigapp::ViewControls::instance().notify_changed();
			if (work_area) work_area->queue_draw();
		});
		synfigapp::ViewControls::instance().signal_changed().connect(sigc::track_obj([mirror]() {
			const bool on = synfigapp::ViewControls::instance().transform().mirror_view;
			if (mirror->get_active() != on) mirror->set_active(on);
		}, *this));
		action_group->add(Gtk::Action::create("reset-view", _("Reset View"), _("Reset the stage pan, zoom and rotation")), [this]() {
			synfigapp::ViewControls::instance().transform().rotation_deg = 0.0;
			synfigapp::ViewControls::instance().notify_changed();
			if (work_area) work_area->zoom_fit();
		});
	}
	past_keyframes_toggle = Glib::RefPtr<Gtk::ToggleAction>::cast_static(action_group->get_action("toggle-keyframe-lock-past"));
	future_keyframes_toggle = Glib::RefPtr<Gtk::ToggleAction>::cast_static(action_group->get_action("toggle-keyframe-lock-future"));

	{
		Glib::RefPtr<Gtk::ToggleAction> action;
		// toggle none/last visible
		action= Gtk::ToggleAction::create("mask-none-ducks", _("Toggle None/Last visible Handles"));
		action->set_active(false);
		action_group->add(action,  sigc::mem_fun(*this,&CanvasView::toggle_duck_mask_all));
		struct DuckActionMetaData {
			std::string action;
			Duck::Type type;
			const char* label;
		};

		static const std::vector<DuckActionMetaData> duck_action_list = {
			{"mask-position-ducks",            Duck::TYPE_POSITION,            N_("Show Position Handles")},
			{"mask-tangent-ducks",             Duck::TYPE_TANGENT,             N_("Show Tangent Handles")},
			{"mask-vertex-ducks",              Duck::TYPE_VERTEX,              N_("Show Vertex Handles")},
			{"mask-radius-ducks",              Duck::TYPE_RADIUS,              N_("Show Radius Handles")},
			{"mask-width-ducks",               Duck::TYPE_WIDTH,               N_("Show Width Handles")},
			{"mask-widthpoint-position-ducks", Duck::TYPE_WIDTHPOINT_POSITION, N_("Show WidthPoint Position Handles")},
			{"mask-angle-ducks",               Duck::TYPE_ANGLE,               N_("Show Angle Handles")},
			{"mask-bone-recursive-ducks",      Duck::TYPE_BONE_RECURSIVE,      N_("Show Recursive Scale Bone Handles")},
		};

		for (const auto& item : duck_action_list) {
			bool duck_active = work_area->get_type_mask() & item.type;
			auto duck_slot = sigc::bind(
						sigc::mem_fun(*this, &CanvasView::toggle_duck_mask),
						item.type);
			action=Gtk::ToggleAction::create(item.action, _(item.label));
			action->set_active(duck_active);
			action_group->add(action, duck_slot);
		}
		action_mask_bone_setup_ducks = Glib::RefPtr<Gtk::ToggleAction>::cast_static(action_group->get_action("mask-angle-ducks"));
		action_mask_bone_recursive_ducks = Glib::RefPtr<Gtk::ToggleAction>::cast_static(action_group->get_action("mask-bone-recursive-ducks"));

		action_group->add(Gtk::Action::create("mask-bone-ducks", _("Next Bone Handles")),
						  sigc::mem_fun(*this,&CanvasView::mask_bone_ducks));
	}

}

void
CanvasView::on_select_layers()
{
	Canvas::Handle canvas(get_canvas());
	for (CanvasBase::iterator iter = canvas->begin(); iter != canvas->end(); ++iter)
		layer_tree->select_all_children_layers(*iter);
}

void
CanvasView::on_unselect_layers()
{
	layer_tree->clear_selected_layers();
}

void
CanvasView::on_invert_layer_selection()
{
	const synfigapp::LayerKeys::LayerList inverted = synfigapp::LayerKeys::invert_layer_selection(canvas_interface());
	get_selection_manager()->clear_selected_layers();
	if (!inverted.empty()) {
		SelectionManager::LayerList list(inverted.begin(), inverted.end());
		get_selection_manager()->set_selected_layers(list);
	}
	show_notice(strprintf(_("Inverted selection: %d layer(s)"), int(inverted.size())));
}

void
CanvasView::on_layers_lock(bool locked)
{
	if (!has_selected_layers())
		return;
	const SelectionManager::LayerList sel = get_selection_manager()->get_selected_layers();
	const synfigapp::LayerKeys::LayerList vec(sel.begin(), sel.end());
	const int changed = synfigapp::LayerKeys::set_layers_locked(canvas_interface(), vec, locked);
	if (changed == 0)
		show_notice(locked ? _("Selected layer(s) are already locked.") : _("Selected layer(s) are already unlocked."));
	else
		show_notice(strprintf(locked ? _("Locked %d layer(s).") : _("Unlocked %d layer(s)."), changed));
}

void
CanvasView::on_layers_lock_all(bool locked, bool others_only)
{
	synfigapp::LayerKeys::LayerList except;
	if (others_only) {
		if (!has_selected_layers())
			return;
		const SelectionManager::LayerList sel = get_selection_manager()->get_selected_layers();
		except.assign(sel.begin(), sel.end());
	}
	const int changed = synfigapp::LayerKeys::set_all_layers_locked(canvas_interface(), locked, except);
	if (changed == 0)
		show_notice(locked ? _("No layers needed locking.") : _("No locked layers found."));
	else if (others_only)
		show_notice(strprintf(_("Locked %d other layer(s)."), changed));
	else
		show_notice(strprintf(locked ? _("Locked %d layer(s).") : _("Unlocked %d layer(s)."), changed));
}

void
CanvasView::on_layers_enable_all(bool enabled)
{
	const int changed = synfigapp::LayerKeys::set_all_layers_enabled(canvas_interface(), enabled);
	if (changed == 0)
		show_notice(enabled ? _("All layers are already enabled.") : _("All layers are already disabled."));
	else
		show_notice(strprintf(enabled ? _("Enabled %d layer(s).") : _("Disabled %d layer(s)."), changed));
}

void
CanvasView::on_select_parent_layer()
{
	if (!has_selected_layers())
		return;
	Layer::Handle layer = get_selection_manager()->get_selected_layer();
	Layer::Handle parent_layer = layer ? Layer::Handle(layer->get_parent_paste_canvas_layer()) : Layer::Handle();
	if (!parent_layer) {
		show_notice(_("The selected layer is not inside a group."));
		return;
	}

	get_selection_manager()->clear_selected_layers();
	get_selection_manager()->set_selected_layer(parent_layer);
}

void
CanvasView::select_related_node(synfigapp::NodeViewModel::Relation relation, bool skip_effects)
{
	if (!has_selected_layers())
		return;
	if (skip_effects
		&& TransformPrefs::get_alt_arrows_nudge_z()
		&& (relation == synfigapp::NodeViewModel::RELATION_PARENT || relation == synfigapp::NodeViewModel::RELATION_CHILD))
	{
		const synfig::Real dz = (relation == synfigapp::NodeViewModel::RELATION_PARENT)
			? TransformPrefs::get_z_nudge_step()
			: -TransformPrefs::get_z_nudge_step();
		const bool maintain = TransformPrefs::get_tool_mode() == TransformPrefs::MODE_MAINTAIN_SIZE;
		const SelectionManager::LayerList sel = get_selection_manager()->get_selected_layers();
		synfigapp::LayerKeys::LayerList layers(sel.begin(), sel.end());
		if (synfigapp::LayerKeys::nudge_z(canvas_interface(), layers, get_time(), dz, maintain))
			show_notice(dz < 0 ? _("Nudged forward on Z.") : _("Nudged backward on Z."));
		else
			show_notice(_("The selected layers cannot be nudged on Z."));
		return;
	}
	const SelectionManager::LayerList layers = synfigapp::NodeViewModel::find_related(
		get_selection_manager()->get_selected_layers(), relation, skip_effects );
	if (layers.empty()) {
		show_notice(_("There is no node to select in that direction."));
		return;
	}
	get_selection_manager()->clear_selected_layers();
	get_selection_manager()->set_selected_layers(layers);
}

void
CanvasView::add_layer(String x)
{
	Canvas::Handle canvas;
	SelectionManager::LayerList layer_list(get_selection_manager()->get_selected_layers());
	int target_depth(0);
	Layer::Handle layer;

	if (layer_list.empty()) {
		canvas = get_canvas();
	} 
	else 
	{
		canvas = layer_list.front()->get_canvas();
		target_depth=canvas->get_depth(*layer_list.begin());
	}
	// check if import or sound layer then show an input dialog window
	if(x=="import"||x=="sound")
	{
		filesystem::Path filename;
		bool selected = false;
		if (x == "sound") {
			selected = App::dialog_open_file_audio(_("Please choose an audio file"), filename, ANIMATION_DIR_PREFERENCE);
		} else {
			selected = App::dialog_open_file_image(_("Please choose an image file"), filename, IMAGE_DIR_PREFERENCE);
		}
		if (selected)
		{
			String errors, warnings;
			layer = canvas_interface()->import(filename, errors, warnings, App::resize_imported_images);
			if (!warnings.empty()) {
				App::dialog_message_1b("WARNING", synfig::strprintf("%s:\n\n%s", _("Warning"), warnings.c_str()),
					"details",	_("Close"));
			}
		}		
	}
	else
	{
		layer = canvas_interface()->add_layer_to(x,canvas,target_depth);
	}

	if(layer)
	{
		get_selection_manager()->clear_selected_layers();
		get_selection_manager()->set_selected_layer(layer);
	}
}

void
CanvasView::popup_layer_menu(Layer::Handle layer)
{
	if (!layer)
		return;

	Gtk::Menu* menu(&parammenu);
	std::vector<Widget*> children = menu->get_children();
	for(std::vector<Widget*>::iterator i = children.begin(); i != children.end(); ++i)
		menu->remove(**i);

	Action::ParamList param_list;
	param_list.add("time",canvas_interface()->get_time());
	param_list.add("canvas",Canvas::Handle(layer->get_canvas()));
	param_list.add("canvas_interface",canvas_interface());

	SelectionManager::LayerList layer_list = get_selection_manager()->get_selected_layers();

	auto found = std::find(layer_list.cbegin(), layer_list.cend(), layer);
	if (found == layer_list.cend())	{
		// if the layer is not in the list of already selected layers, then clear selection and select it
		get_selection_manager()->clear_selected_layers();
		get_selection_manager()->set_selected_layer(layer);
		param_list.add("layer", layer);
	} else {
		for (auto& layer_handle : layer_list) {
			param_list.add("layer", layer_handle);
		}
	}

	if(Layer_PasteCanvas::Handle::cast_dynamic(layer))
	{
		Gtk::MenuItem *item = manage(new Gtk::ImageMenuItem(
			*manage(create_image_from_icon("select_all_child_layers_icon", Gtk::ICON_SIZE_MENU)),
			_("Select All Children") ));
		item->signal_activate().connect(
			sigc::bind(
				sigc::mem_fun(
					*layer_tree,
					&LayerTree::select_all_children_layers ),
				layer ));
		item->show_all();
		menu->append(*item);
	}

	add_actions_to_menu(menu, param_list,Action::CATEGORY_LAYER);
	get_instance()->add_special_layer_actions_to_menu(menu, layer);

	menu->popup(3,gtk_get_current_event_time());
}

void
CanvasView::popup_main_menu()
{
	Gtk::Menu* menu = dynamic_cast<Gtk::Menu*>(App::ui_manager()->get_widget("/menu-main"));
	if(menu)
	{
		//menu->set_accel_group(App::ui_manager()->get_accel_group());
		//menu->accelerate(*this);
		menu->popup(0,gtk_get_current_event_time());
	}
}

void
CanvasView::on_refresh_pressed()
{
	rebuild_ducks();
	work_area->queue_render();
}

void
CanvasView::workarea_layer_selected(Layer::Handle layer)
{
	get_selection_manager()->clear_selected_layers();
	if(layer)
		get_selection_manager()->set_selected_layer(layer);
}

void
CanvasView::refresh_rend_desc()
{
	Time begin_time =get_canvas()->rend_desc().get_time_start();
	Time end_time = get_canvas()->rend_desc().get_time_end();
	float current_frame_rate = get_canvas()->rend_desc().get_frame_rate();

	// "responsive" current time widget width on time format
	const int current_time_min_length = 6;
	int current_time_length = current_time_widget->get_value().get_string(current_frame_rate, App::get_time_format()).length();
	current_time_length = current_time_length < current_time_min_length ? current_time_min_length : current_time_length;
	current_time_widget->set_width_chars(current_time_length);

	current_time_widget->set_fps(current_frame_rate);
	jackdial->set_fps(current_frame_rate);

	time_model()->set_bounds(begin_time, end_time, current_frame_rate);
	time_model()->set_visible_bounds(
		time_model()->get_time() - Time(DEFAULT_TIME_WINDOW_SIZE)*0.5,
		time_model()->get_time() + Time(DEFAULT_TIME_WINDOW_SIZE)*0.5 );

	//Update end time widget values
	framedial->set_end_time(get_canvas()->rend_desc().get_frame_rate(), get_canvas()->rend_desc().get_time_end());
	framedial->on_end_time_widget_changed();

	//if (begin_time == end_time) hide_timebar(); else show_timebar();

	work_area->queue_render();
}

bool
CanvasView::close_view()
{
	//prevent double click
	closebutton->set_sensitive(false);

	if(get_instance()->get_visible_canvases()==1)
		close_instance();
	else
		hide();
	return false;
}

static bool _close_instance(etl::handle<studio::Instance> instance)
{
	if (instance->safe_close())
		info("closed");
	return false;
}

bool
CanvasView::close_instance()
{
	Glib::signal_timeout().connect(
		sigc::bind(
			sigc::ptr_fun(_close_instance),
			(etl::handle<studio::Instance>)get_instance() ),
		250 );
	return false;
}

CanvasView::Handle
CanvasView::create(etl::loose_handle<studio::Instance> instance, Canvas::Handle canvas)
	{ return new CanvasView(instance,instance->Instance::find_canvas_interface(canvas)); }

void
CanvasView::update_title()
{
	bool modified = get_instance()->get_action_count() > 0;
	bool is_root = get_canvas()->is_root();
	String filename = get_instance()->has_real_filename()
					? filesystem::Path::basename(get_instance()->get_file_name()) : "";
	String canvas_name = get_canvas()->get_name();
	String canvas_id = get_canvas()->get_id();
	String &canvas_title = canvas_name.empty() ? canvas_id : canvas_name;

	String title = filename.empty() ? canvas_title
			     : is_root ? filename
			     : filename + " (" + canvas_title + ")";
	if (modified) title = "*" + title;

	set_local_name(title);
	App::dock_manager->update_window_titles();
}

void
CanvasView::on_hide()
{
	smach_.egress();
	Dockable::on_hide();
}

Gtk::Widget*
CanvasView::create_tab_label()
{
	Gtk::EventBox* event_box(manage(new Gtk::EventBox()));

	attach_dnd_to(*event_box);

	Glib::ustring text(get_local_name());

	Gtk::Grid* grid(manage(new Gtk::Grid()));
	event_box->add(*grid);
	grid->set_hexpand(false);
	grid->show();

	Gtk::Label* label(manage(new Gtk::Label(text)));
	label->set_halign(Gtk::ALIGN_START);
	label->set_hexpand();
	grid->attach(*label, 0, 0, 1, 1);
	if (this == App::get_selected_canvas_view().get())
	{
		Pango::AttrList list;
		Pango::AttrInt attr = Pango::Attribute::create_attr_weight(Pango::WEIGHT_BOLD);
		list.insert(attr);
		label->set_attributes(list);
	}
	label->show();

	closebutton = manage(new Gtk::Button());
	// Margin is needed to make sure the button is not partially hidden with Adwaita theme
	closebutton->set_margin_end(4);
	grid->attach(*closebutton, 1, 0, 1, 1);
	closebutton->set_image_from_icon_name("window-close");
	closebutton->signal_clicked().connect(
		sigc::hide_return(sigc::mem_fun(*this,&CanvasView::close_view)));
	closebutton->set_relief(Gtk::RELIEF_NONE);
	closebutton->show_all();

	return event_box;
}

bool
CanvasView::on_button_press_event(GdkEventButton * /* event */)
{
	SYNFIG_EXCEPTION_GUARD_BEGIN()
	if (this != App::get_selected_canvas_view())
		App::set_selected_canvas_view(this);
	return false;
	//return Dockable::on_button_press_event(event);
	SYNFIG_EXCEPTION_GUARD_END_BOOL(true)
}

bool
CanvasView::on_key_press_event(GdkEventKey* event)
{
	SYNFIG_EXCEPTION_GUARD_BEGIN()
	Gtk::Widget* focused_widget = App::main_window->get_focus();
	if(focused_widget && focused_widget_has_priority(focused_widget))
	{
		if(focused_widget->event((GdkEvent*)event))
			return true;
	}
	else if(Dockable::on_key_press_event(event))
			return true;
		else
			if (focused_widget) {
				if (focused_widget->event((GdkEvent*)event))
					return true;
			}

	if (event->type == GDK_KEY_PRESS) {
		// T7.5: Shift+G toggles Drawing Guides on/off
		if ((event->state & GDK_SHIFT_MASK) && !(event->state & (GDK_CONTROL_MASK | GDK_MOD1_MASK))
		 && (event->keyval == GDK_KEY_G || event->keyval == GDK_KEY_g))
		{
			synfigapp::DrawingGuides::instance().toggle_enabled();
			if (work_area)
				work_area->queue_draw();
			return true;
		}
		switch (event->keyval) {
		case GDK_KEY_Home:
		case GDK_KEY_KP_Home:
			action_group->get_action("seek-begin")->activate();
			return  true;
		case GDK_KEY_End:
		case GDK_KEY_KP_End:
			action_group->get_action("seek-end")->activate();
			return  true;
		}
	}
	return false;
	SYNFIG_EXCEPTION_GUARD_END_BOOL(true)
}

bool
CanvasView::focused_widget_has_priority(Gtk::Widget * focused)
{
	if(dynamic_cast<Gtk::Entry*>(focused))
		return true;
	return false;
}

void
CanvasView::on_layer_toggle(Layer::Handle layer)
{
	Action::Handle action(Action::create("LayerActivate"));
	assert(action);

	if(!action)
		return;

	action->set_param("canvas",Canvas::Handle(layer->get_canvas()));
	if(!action->set_param("canvas_interface",canvas_interface()))
//	if(!action->set_param("canvas_interface",get_instance()->find_canvas_interface(layer->get_canvas())))
		error("LayerActivate didn't like CanvasInterface...?");
	action->set_param("time",get_time());
	action->set_param("layer",layer);
	action->set_param("new_status",!layer->active());

	assert(action->is_ready());

	canvas_interface()->get_instance()->perform_action(action);
}

void
CanvasView::popup_param_menu(ValueDesc value_desc, float location, bool bezier)
{
	std::vector<Widget*> children = parammenu.get_children();
	for(std::vector<Widget*>::iterator i = children.begin(); i != children.end(); ++i)
		parammenu.remove(**i);
	get_instance()->make_param_menu(&parammenu,get_canvas(),value_desc,location,bezier);
	parammenu.popup(3,gtk_get_current_event_time());
}

void
CanvasView::create_new_vertex_on_bline(float location, synfigapp::ValueDesc value_desc)
{
	synfigapp::Action::Handle action = synfigapp::Action::create("ValueNodeDynamicListInsertSmartKeepShape");
	auto param_list = canvas_interface()->generate_param_list(value_desc);
	param_list.add("origin", location);
	action->set_param_list(param_list);
	if (action->is_ready())
		canvas_interface()->get_instance()->perform_action(action);
}

void
CanvasView::add_actions_to_menu(Gtk::Menu *menu, const Action::ParamList &param_list,Action::Category category)const
{
	get_instance()->add_actions_to_menu(menu, param_list, category);
}


bool
CanvasView::on_layer_user_click(int button, Gtk::TreeRow /*row*/, LayerTree::ColumnID /*column_id*/)
{
	switch(button)
	{
	case 3:
		{
			Gtk::MenuItem* menu = dynamic_cast<Gtk::MenuItem*>(App::ui_manager()->get_widget("/menu-main/menu-layer"));
			if(menu && menu->get_submenu())
			{
				//menu->set_accel_group(App::ui_manager()->get_accel_group());
				//menu->accelerate(*this);
			#if GTK_CHECK_VERSION(3, 22, 0)
				menu->get_submenu()->popup_at_pointer(nullptr);
			#else
				menu->get_submenu()->popup(button,gtk_get_current_event_time());
			#endif
			}
		}
		return true;

	default:
		break;
	}
	return false;
}

bool
CanvasView::on_children_user_click(int button, Gtk::TreeRow row, ChildrenTree::ColumnID column_id)
{
	switch(button)
	{
	case 3:
		{
			if(column_id==COLUMNID_TIME_TRACK)
				return false;
			if(!(bool)row[children_tree_model.is_canvas])
			{
				ValueDesc value_desc=row[children_tree_model.value_desc];
				if (!value_desc)
				{
					//! \todo fix properly -- what is the child dialog for?
					info("preventing child dialog right-click crash");
					return true;
				}
				assert(value_desc);
				popup_param_menu(value_desc);
				return true;
			}
		}
		return true;

	default:
		break;
	}
	return false;
}

bool
CanvasView::on_keyframe_tree_event(GdkEvent *event)
{
	if ( event->type == GDK_BUTTON_PRESS
	  && event->button.button == 3 )
	{
		//keyframemenu.popup(event->button.button,gtk_get_current_event_time());
		return true;
	}
	return false;
}

void
CanvasView::refresh_time_window()
{
	framedial->toggle_repeat(time_model()->get_play_repeat());
	framedial->toggle_bounds_enable(time_model()->get_play_bounds_enabled());

	//NOTE THIS SHOULD HOOK INTO THE CORRECT SIGNALS...
	if (children_tree)
		children_tree->queue_draw();
}

void
CanvasView::on_interface_time_changed()
	{ time_model()->set_time(canvas_interface_->get_time()); }

void
CanvasView::time_zoom_in()
	{ time_model()->zoom(1.0/0.75); }

void
CanvasView::time_zoom_out()
	{ time_model()->zoom(0.75); }

void
CanvasView::on_time_changed()
{
	Time time = time_model()->get_time();

	if (!is_playing() && canvas_interface_->get_time() != time)
		canvas_interface_->set_time(time);
	else {
		work_area->queue_draw();
	}

	const double cur_fps = get_canvas() ? std::max(1.0, double(get_canvas()->rend_desc().get_frame_rate())) : 24.0;
	const Time sync_tol(1.5 / cur_fps);
	if (is_playing()) {
		if (soundProcessor.has_audio() && !time_model()->almost_equal_to_current(soundProcessor.get_position(), sync_tol))
			soundProcessor.set_position(time);
	} else if (synfigapp::SoundManager::instance().is_sound_scrubbing_enabled()) {
		// Harmony-style audio scrubbing on playhead drag / frame step
		if (!soundProcessor.has_audio() && get_canvas()) {
			soundProcessor.clear();
			get_canvas()->fill_sound_processor(soundProcessor);
		}
		if (soundProcessor.has_audio())
			soundProcessor.scrub_slice(time, 1.5 / cur_fps);
	}

	#ifdef WITH_JACK
	if ( jack_enabled
	 && !jack_synchronizing
	 && !time_model()->almost_equal_to_current(jack_time - get_jack_offset()) )
	{
		jack_nframes_t sr = jack_get_sample_rate(jack_client);
		jack_nframes_t nframes = (jack_nframes_t)((time + get_jack_offset())*(double)sr);
		jack_transport_locate(jack_client, nframes);
	}
	#endif

	current_time_widget->set_value(time);
	if (!is_playing())
	{
		KeyframeList::iterator iter;
		if (get_canvas()->keyframe_list().find(time, iter)) {
			current_time_widget->get_style_context()->add_class("color-red");
		} else {
			current_time_widget->get_style_context()->remove_class("color-red");
		}

		// Shouldn't these trees just hook into
		// the time changed signal...?
		if (layer_tree) layer_tree->queue_draw();
		if (children_tree) children_tree->queue_draw();
		// Do we need this here?
		queue_rebuild_ducks();
	}
}

void
CanvasView::on_edited_value(ValueDesc value_desc,ValueBase new_value)
	{ canvas_interface()->change_value(value_desc,new_value); }

void
CanvasView::on_id_changed()
	{ update_title(); }

void
CanvasView::on_mode_changed(CanvasInterface::Mode mode)
{
	if(toggling_animate_mode_)
		return;
	toggling_animate_mode_=true;
	// If the animate flag was set in mode...
	if(mode&MODE_ANIMATE)
	{
		animatebutton->set_image_from_icon_name("animate_mode_on_icon");
		animatebutton->set_tooltip_text(_("Turn off animate editing mode"));
		animatebutton->set_active(true);
	}
	else
	{
		animatebutton->set_image_from_icon_name("animate_mode_off_icon");
		animatebutton->set_tooltip_text(_("Turn on animate editing mode"));
		animatebutton->set_active(false);
	}
	//Keyframe lock icons
	keyframedial->on_mode_changed(mode);

	work_area->queue_draw();
	toggling_animate_mode_=false;
}

void
CanvasView::toggle_animatebutton()
{
	if(toggling_animate_mode_)
		return;
	if(get_mode()&MODE_ANIMATE)
		set_mode(get_mode()-MODE_ANIMATE);
	else
		set_mode(get_mode()|MODE_ANIMATE);
}

void
CanvasView::toggle_timetrackbutton()
{
	if (timetrackbutton->get_active())
		timetrack->set_visible(true);
	else
		timetrack->set_visible(false);
}

void
CanvasView::toggle_past_keyframe_button()
{
	if(toggling_animate_mode_)
		return;
	CanvasInterface::Mode mode(get_mode());
	bool enable = !synfigapp::has_flag(mode, MODE_ANIMATE_PAST);
	work_area->set_keyframe_lock_past(enable);
}


void
CanvasView::toggle_future_keyframe_button()
{
	if(toggling_animate_mode_)
		return;
	CanvasInterface::Mode mode(get_mode());
	bool enable = !synfigapp::has_flag(mode, MODE_ANIMATE_FUTURE);
	work_area->set_keyframe_lock_future(enable);
}

bool
CanvasView::duck_change_param(const Point &value,Layer::Handle layer, String param_name)
{
	return canvas_interface()->change_value(ValueDesc(layer,param_name),value);
}

void
CanvasView::selected_layer_color_set(Color color)
{
	SelectionManager::LayerList selected_list(get_selection_manager()->get_selected_layers());
	SelectionManager::LayerList::iterator iter;

	// Create the action group
	//PassiveGrouper group(canvas_interface()->get_instance(),_("Set Colors"));

	Layer::Handle layer;
	for(iter=selected_list.begin();iter!=selected_list.end();++iter)
	{
		if(*iter==layer)
			continue;
		layer=*iter;
		on_edited_value(ValueDesc(layer,"color"),color);
	}
}

void
CanvasView::queue_rebuild_ducks()
{
	queue_rebuild_ducks_connection.disconnect();

	if (is_ducks_locked())
		{ ducks_rebuild_queue_requested = true; return; }

	queue_rebuild_ducks_connection = Glib::signal_timeout().connect(
		sigc::bind_return(
			sigc::mem_fun(*this,&CanvasView::rebuild_ducks),
			false
		),
		50
	);
}

void
CanvasView::rebuild_ducks()
{
	if (is_ducks_locked())
		{ ducks_rebuild_requested = true; return; }

	ducks_rebuild_queue_requested = false;
	ducks_rebuild_requested = false;
	queue_rebuild_ducks_connection.disconnect();

	bbox = Rect::zero();
	work_area->clear_ducks();
	work_area->clear_curr_transform_stack();
	work_area->set_time(get_time());
	get_canvas()->set_time(get_time());

	// First do the layers...
	TransformStack transform_stack;
	SelectionManager::LayerList selected_layers(get_selection_manager()->get_selected_layers());
	std::set<Layer::Handle> layer_set(selected_layers.begin(), selected_layers.end());

	// T8.3: expand duck layer set according to Selection Scope, Control Selection Mode, and Mixed Manipulation Mode
	const bool control_sel = TransformPrefs::get_control_selection_mode();
	const bool mixed_manip = TransformPrefs::get_mixed_manipulation();
	const TransformPrefs::SelectLayerScope scope = TransformPrefs::get_select_layer_scope();

	std::function<void(const Canvas::Handle&, bool, bool)> collect_scope_layers =
		[&](const Canvas::Handle& c, bool only_deformers, bool recurse) {
			if (!c)
				return;
			for (auto it = c->begin(); it != c->end(); ++it) {
				Layer::Handle l(*it);
				if (!l || !l->active() || synfigapp::LayerKeys::is_effectively_locked(l))
					continue;
				const String lname = l->get_name();
				const bool is_deformer = (lname == "lullaby_curve_deform" || lname == "skeleton" || lname == "skeleton_deformation");
				if (!only_deformers || is_deformer)
					layer_set.insert(l);
				if (recurse) {
					if (auto paste = Layer_PasteCanvas::Handle::cast_dynamic(l))
						collect_scope_layers(paste->get_sub_canvas(), only_deformers, true);
				}
			}
		};

	if (control_sel) {
		collect_scope_layers(get_canvas(), true, true);
	} else if (scope == TransformPrefs::SCOPE_ALL_VISIBLE) {
		collect_scope_layers(get_canvas(), false, true);
	} else if (scope == TransformPrefs::SCOPE_SYNCED && !selected_layers.empty()) {
		// Include visible sibling layers in the same parent canvas (synced drawing/group column)
		for (const Layer::Handle& l : selected_layers) {
			if (l && l->get_canvas())
				collect_scope_layers(l->get_canvas(), false, false);
		}
	}

	if (mixed_manip && !control_sel && !selected_layers.empty()) {
		// Include deformer layers inside selected Pegs/groups so Pegs + drawings + deformer controls move together
		for (const Layer::Handle& l : selected_layers) {
			if (auto paste = Layer_PasteCanvas::Handle::cast_dynamic(l))
				collect_scope_layers(paste->get_sub_canvas(), true, true);
		}
	}

	work_area->add_ducks_layers(get_canvas(), layer_set, this, transform_stack);

	// Now do the children
	transform_stack.clear();
	SelectionManager::ChildrenList selected_children = get_selection_manager()->get_selected_children();
	for(SelectionManager::ChildrenList::iterator i = selected_children.begin(); i != selected_children.end(); ++i)
		work_area->add_to_ducks(*i, this, transform_stack);
	work_area->refresh_selected_ducks();
	work_area->queue_draw();
}

void
CanvasView::decrease_low_res_pixel_size()
{
	if(changing_resolution_)
		return;
	changing_resolution_=true;

	const std::vector<int>& sizes = CanvasView::get_pixel_sizes();
	const int current_pixel_size = work_area->get_low_res_pixel_size();
	for (auto iter = sizes.begin(); iter != sizes.end(); ++iter)
		if (*iter == current_pixel_size) {
			if (iter == sizes.begin()) {
				// we already have the smallest low-res pixels possible - turn off low-res instead
				work_area->set_low_resolution_flag(false);
			} else {
				--iter;
				Glib::RefPtr<Gtk::Action> action = action_group->get_action(synfig::strprintf("lowres-pixel-%d", *iter));
				assert(action);
				action->activate(); // to make sure the radiobutton in the menu is updated too
				work_area->set_low_resolution_flag(true);
			}
			break;
		}
	// Update the "toggle-low-res" action
	Glib::RefPtr<Gtk::ToggleAction> action = Glib::RefPtr<Gtk::ToggleAction>::cast_dynamic(action_group->get_action("toggle-low-res"));
	action->set_active(work_area->get_low_resolution_flag());
	// Update toggle low res button
	resolutiondial_->update_lowres(work_area->get_low_resolution_flag());
	changing_resolution_=false;
}

void
CanvasView::increase_low_res_pixel_size()
{
	if(changing_resolution_)
		return;
	changing_resolution_=true;

	if (!work_area->get_low_resolution_flag())
	{
		// We were using "hi res" so change it to low res.
		work_area->set_low_resolution_flag(true);
		// Update the "toggle-low-res" action
		Glib::RefPtr<Gtk::ToggleAction> action = Glib::RefPtr<Gtk::ToggleAction>::cast_dynamic(action_group->get_action("toggle-low-res"));
		action->set_active(true);
		// Update the toggle low res button
		resolutiondial_->update_lowres(true);
		changing_resolution_=false;
		return;
	}

	const std::vector<int>& sizes = CanvasView::get_pixel_sizes();
	const int current_pixel_size = work_area->get_low_res_pixel_size();
	for (auto iter = sizes.begin(); iter != sizes.end(); ++iter)
		if (*iter == current_pixel_size) {
			if (++iter != sizes.end()) {
				Glib::RefPtr<Gtk::Action> action = action_group->get_action(synfig::strprintf("lowres-pixel-%d", *iter));
				assert(action);
				action->activate(); // to make sure the radiobutton in the menu is updated too
				work_area->set_low_resolution_flag(true);
			}
			break;
		}
	// Update the "toggle-low-res" action
	Glib::RefPtr<Gtk::ToggleAction> action = Glib::RefPtr<Gtk::ToggleAction>::cast_dynamic(action_group->get_action("toggle-low-res"));
	action->set_active(work_area->get_low_resolution_flag());
	// Update toggle low res button
	resolutiondial_->update_lowres(work_area->get_low_resolution_flag());
	changing_resolution_=false;
}

void
CanvasView::toggle_low_res_pixel_flag()
{
	if(changing_resolution_)
		return;
	changing_resolution_=true;
	work_area->toggle_low_resolution_flag();
	// Update the toggle low res button
	resolutiondial_->update_lowres(work_area->get_low_resolution_flag());
	// Update the "toggle-low-res" action
	Glib::RefPtr<Gtk::ToggleAction> action = Glib::RefPtr<Gtk::ToggleAction>::cast_dynamic(action_group->get_action("toggle-low-res"));
	action->set_active(work_area->get_low_resolution_flag());
	changing_resolution_=false;
}

void
CanvasView::set_onion_skins()
{
	if(toggling_onion_skin)
		return;
	int onion_skins[2];
	onion_skins[0]=past_onion_spin->get_value();
	onion_skins[1]=future_onion_spin->get_value();
	work_area->set_onion_skins(onion_skins);
}

void
CanvasView::toggle_show_ruler()
{
	bool visible = !(work_area->get_show_rulers());
	work_area->set_show_rulers(visible);
}

void
CanvasView::toggle_show_grid()
{
	if(toggling_show_grid)
		return;
	toggling_show_grid=true;
	work_area->toggle_grid();
	// Update the toggle grid show action
	set_grid_show_toggle(work_area->grid_status());
	// Update the toggle grid show check button
	show_grid->set_active(work_area->grid_status());
	toggling_show_grid=false;
}

void
CanvasView::toggle_snap_grid()
{
	if(toggling_snap_grid)
		return;
	toggling_snap_grid=true;
	work_area->toggle_grid_snap();
	// Update the toggle grid snap action
	set_grid_snap_toggle(work_area->get_grid_snap());
	// Update the toggle grid snap check button
	snap_grid->set_active(work_area->get_grid_snap());
	toggling_snap_grid=false;
}

void
CanvasView::toggle_show_guides()
{
	if(toggling_show_guides)
		return;
	toggling_show_guides=true;
	work_area->toggle_show_guides();
	set_guides_show_toggle(work_area->get_show_guides());
	show_guides->set_active(work_area->get_show_guides());
	toggling_show_guides=false;
}

void
CanvasView::toggle_snap_guides()
{
	if(toggling_snap_guides)
		return;
	toggling_snap_guides=true;
	work_area->toggle_guide_snap();
	set_guides_snap_toggle(work_area->get_guide_snap());
	snap_guides->set_active(work_area->get_guide_snap());
	toggling_snap_guides=false;
}

void
CanvasView::toggle_onion_skin()
{
	if(toggling_onion_skin)
		return;
	toggling_onion_skin=true;
	work_area->set_onion_skin(!work_area->get_onion_skin());
	// Update the toggle onion skin action
	set_onion_skin_toggle(work_area->get_onion_skin());
	// Update the toggle onion skin button
	onion_skin->set_active(work_area->get_onion_skin());
	toggling_onion_skin=false;
}

void
CanvasView::toggle_onion_skin_keyframes()
{
	if(toggling_onion_skin_keyframes)
		return;
	toggling_onion_skin_keyframes=true;
	work_area->set_onion_skin_keyframes(!work_area->get_onion_skin_keyframes());
	set_onion_skin_keyframes_toggle(work_area->get_onion_skin_keyframes());
	onion_skin_keyframes->set_active(work_area->get_onion_skin_keyframes());
	toggling_onion_skin_keyframes=false;
}

void
CanvasView::show_in_graphs(ValueDesc value_desc)
{
	// The panel shows the selected parameter
	if (studio::LayerTree* tree = dynamic_cast<studio::LayerTree*>(get_ext_widget("layers_cmp")))
		tree->select_param(value_desc);
	Dockable& graphs = App::dock_manager->find_dockable("curves");
	graphs.present();
	if (Dock_Curves* curves = dynamic_cast<Dock_Curves*>(&graphs))
		curves->add_selection();
}

void
CanvasView::toggle_motion_path()
{
	work_area->set_show_motion_path(!work_area->get_show_motion_path());
	if (work_area->get_show_motion_path())
		has_selected_layers();
}

void
CanvasView::show_notice(const Glib::ustring& text)
{
	if (!notice) // still being created
		return;
	notice_label->set_text(text);
	notice->set_reveal_child(true);
	notice_timeout.disconnect();
	notice_timeout = Glib::signal_timeout().connect([this]() { notice->set_reveal_child(false); return false; }, 4000);
}

bool
CanvasView::has_selected_layers()
{
	if (!get_selection_manager()->get_selected_layers().empty())
		return true;
	show_notice(_("Select a layer first, on the stage or in the Layers panel."));
	return false;
}

void
CanvasView::run_on_layers(const Glib::ustring& name, const std::function<bool(const LayerVector&)>& command, const Glib::ustring& nothing)
{
	if (!has_selected_layers())
		return;
	// TRANSLATORS: %s is a command of the Animation menu
	if (command(layer_vector(get_selection_manager()->get_selected_layers())))
		show_notice(synfig::strprintf(_("%s: done"), name.c_str()));
	else
		show_notice(nothing.empty() ? Glib::ustring(synfig::strprintf(_("%s: nothing to change in the selected layers."), name.c_str())) : nothing);
}

void
CanvasView::insert_frame_here(int frames)
{
	const float fps = get_canvas()->rend_desc().get_frame_rate();
	const int frame = (int)std::round(get_time() * fps);
	if (has_selected_layers()) {
		// Harmony's + and -: only the selected layers, from the current frame on
		const LayerVector layers = layer_vector(get_selection_manager()->get_selected_layers());
		if (!synfigapp::LayerKeys::shift_keys(canvas_interface(), layers, get_time(), frames))
			show_notice(_("There is no keyframe or exposure from this frame on in the selected layers."));
		return;
	}
	// Nothing selected: the whole scene
	if (frames > 0)
		synfigapp::Frames::insert(canvas_interface(), frame, frames);
	else
		synfigapp::Frames::remove(canvas_interface(), frame, -frames);
}

void
CanvasView::seek_layer_key(bool next)
{
	if (!has_selected_layers())
		return;
	const Time time = synfigapp::LayerKeys::neighbour_key(layer_vector(get_selection_manager()->get_selected_layers()), get_time(), next);
	if (time.is_equal(get_time()))
		show_notice(next ? _("There is no later keyframe in the selected layers.") : _("There is no earlier keyframe in the selected layers."));
	else
		canvas_interface()->set_time(time);
}

void
CanvasView::toggle_animate_range()
{
	work_area->set_animate_range(!work_area->get_animate_range());
	// Without the Animate mode it would do nothing
	if (work_area->get_animate_range() && !(get_mode() & MODE_ANIMATE))
		set_mode(get_mode() | MODE_ANIMATE);
	if (work_area->get_animate_range() && !work_area->get_onion_skin())
		show_notice(_("Turn on the onion skin too: its range is the one that gets animated."));
}

void
CanvasView::toggle_shift_trace()
{
	if (toggling_shift_trace)
		return;
	toggling_shift_trace = true;
	const bool next = !work_area->get_shift_trace_edit_mode();
	work_area->set_shift_trace_edit_mode(next);
	if (shift_trace_toggle)
		shift_trace_toggle->set_active(next);
	if (shift_trace_button)
		shift_trace_button->set_active(next);
	toggling_shift_trace = false;
	refresh_onion_skin_ui();
}

void
CanvasView::on_onion_options_changed()
{
	if (updating_onion_popover_ || !work_area)
		return;

	synfigapp::OnionSkinConfig cfg = work_area->get_onion_skin_config();
	if (onion_tint_check)
		cfg.tint_enabled = onion_tint_check->get_active();
	if (onion_past_color_btn) {
		Gdk::RGBA c = onion_past_color_btn->get_rgba();
		cfg.past_color = Color(c.get_red(), c.get_green(), c.get_blue(), 1.0f);
	}
	if (onion_future_color_btn) {
		Gdk::RGBA c = onion_future_color_btn->get_rgba();
		cfg.future_color = Color(c.get_red(), c.get_green(), c.get_blue(), 1.0f);
	}
	if (onion_opacity_scale)
		cfg.base_opacity = static_cast<float>(onion_opacity_scale->get_value());
	if (onion_falloff_scale)
		cfg.falloff_curve = static_cast<float>(onion_falloff_scale->get_value());
	if (onion_outline_check)
		cfg.outline_only = onion_outline_check->get_active();
	if (onion_on_top_check)
		cfg.draw_on_top = onion_on_top_check->get_active();

	work_area->set_onion_skin_config(cfg);

	if (shift_trace_apply_check)
		work_area->set_shift_trace_enabled(shift_trace_apply_check->get_active());
	if (shift_trace_edit_check) {
		const bool want_edit = shift_trace_edit_check->get_active();
		if (work_area->get_shift_trace_edit_mode() != want_edit) {
			toggling_shift_trace = true;
			work_area->set_shift_trace_edit_mode(want_edit);
			if (shift_trace_toggle)
				shift_trace_toggle->set_active(want_edit);
			if (shift_trace_button)
				shift_trace_button->set_active(want_edit);
			toggling_shift_trace = false;
		}
	}
}

void
CanvasView::on_shift_trace_frame_selected()
{
	if (updating_onion_popover_ || !work_area || !shift_trace_frame_combo)
		return;
	const int idx = shift_trace_frame_combo->get_active_row_number();
	if (idx >= 0 && static_cast<size_t>(idx) < shift_trace_frame_keys_.size())
		work_area->set_shift_trace_target_frame(shift_trace_frame_keys_[idx]);
}

void
CanvasView::on_shift_trace_reset_frame()
{
	if (!work_area)
		return;
	WorkArea::OnionReferenceFrame target;
	if (work_area->get_shift_trace_target_frame(target))
		work_area->reset_shift_trace_frame(target.frame_key);
}

void
CanvasView::on_shift_trace_reset_all()
{
	if (!work_area)
		return;
	work_area->reset_shift_trace_all();
}

void
CanvasView::refresh_onion_skin_ui()
{
	if (!work_area)
		return;

	const bool edit_mode = work_area->get_shift_trace_edit_mode();
	if (!toggling_shift_trace) {
		toggling_shift_trace = true;
		if (shift_trace_toggle)
			shift_trace_toggle->set_active(edit_mode);
		if (shift_trace_button)
			shift_trace_button->set_active(edit_mode);
		toggling_shift_trace = false;
	}

	if (!onion_options_popover)
		return;

	updating_onion_popover_ = true;

	const synfigapp::OnionSkinConfig& cfg = work_area->get_onion_skin_config();
	if (onion_tint_check)
		onion_tint_check->set_active(cfg.tint_enabled);
	if (onion_past_color_btn) {
		Gdk::RGBA c;
		c.set_rgba(cfg.past_color.get_r(), cfg.past_color.get_g(), cfg.past_color.get_b(), 1.0);
		onion_past_color_btn->set_rgba(c);
		onion_past_color_btn->set_sensitive(cfg.tint_enabled);
	}
	if (onion_future_color_btn) {
		Gdk::RGBA c;
		c.set_rgba(cfg.future_color.get_r(), cfg.future_color.get_g(), cfg.future_color.get_b(), 1.0);
		onion_future_color_btn->set_rgba(c);
		onion_future_color_btn->set_sensitive(cfg.tint_enabled);
	}
	if (onion_opacity_scale)
		onion_opacity_scale->set_value(cfg.base_opacity);
	if (onion_falloff_scale)
		onion_falloff_scale->set_value(cfg.falloff_curve);
	if (onion_outline_check)
		onion_outline_check->set_active(cfg.outline_only);
	if (onion_on_top_check)
		onion_on_top_check->set_active(cfg.draw_on_top);
	if (shift_trace_apply_check)
		shift_trace_apply_check->set_active(work_area->get_shift_trace_enabled());
	if (shift_trace_edit_check)
		shift_trace_edit_check->set_active(edit_mode);

	if (shift_trace_frame_combo) {
		shift_trace_frame_combo->remove_all();
		shift_trace_frame_keys_.clear();
		const std::vector<WorkArea::OnionReferenceFrame> refs = work_area->get_onion_reference_frames();
		WorkArea::OnionReferenceFrame target;
		const bool has_target = work_area->get_shift_trace_target_frame(target);
		int active_idx = -1;
		for (size_t i = 0; i < refs.size(); ++i) {
			const WorkArea::OnionReferenceFrame& r = refs[i];
			const bool shifted = work_area->get_shift_trace_table().has_transform(r.frame_key);
			const char* dir_str = (r.direction < 0) ? _("Past") : _("Future");
			const std::string label = strprintf(
				_("Frame %d (%s %d)%s"),
				r.frame_key,
				dir_str,
				r.distance,
				shifted ? " *" : "" );
			shift_trace_frame_combo->append(label);
			shift_trace_frame_keys_.push_back(r.frame_key);
			if (has_target && r.frame_key == target.frame_key)
				active_idx = static_cast<int>(i);
		}
		if (refs.empty()) {
			shift_trace_frame_combo->append(_("(no onion frames)"));
			shift_trace_frame_combo->set_active(0);
			shift_trace_frame_combo->set_sensitive(false);
		} else {
			shift_trace_frame_combo->set_sensitive(true);
			shift_trace_frame_combo->set_active(active_idx >= 0 ? active_idx : 0);
		}
		if (shift_trace_reset_frame_btn)
			shift_trace_reset_frame_btn->set_sensitive(has_target && work_area->get_shift_trace_table().has_transform(target.frame_key));
		if (shift_trace_reset_all_btn)
			shift_trace_reset_all_btn->set_sensitive(!work_area->get_shift_trace_table().empty());
	}

	updating_onion_popover_ = false;
}

void
CanvasView::toggle_background_rendering()
{
	if(toggling_background_rendering)
		return;
	toggling_background_rendering=true;
	work_area->set_background_rendering(!work_area->get_background_rendering());
	// Update the toggle background rendering action
	set_background_rendering_toggle(work_area->get_background_rendering());
	// Update the toggle background rendering button
	background_rendering_button->set_active(work_area->get_background_rendering());
	toggling_background_rendering=false;
}

void
CanvasView::on_dirty_preview()
{
	if (!is_playing()) {
		IsWorking is_working(*this);
		work_area->queue_render();
	}
}

void
CanvasView::play_async()
{
	if (is_playing()) return;

	playing_timer.reset();
	playing_time = time_model()->get_actual_play_time();

	// If we are already at the end of time, start over
	if (playing_time >= time_model()->get_actual_play_bounds_upper())
		playing_time = time_model()->get_actual_play_bounds_lower();

	ducks_playing_lock = new LockDucks(*this);

	work_area->clear_ducks();

	float fps = get_canvas()->rend_desc().get_frame_rate();
	int timeout = fps <= 0.f ? 0 : (int)roundf(500.f/fps);
	if (timeout < 10) timeout = 10;

	framedial->toggle_play_pause_button(is_playing());

	soundProcessor.clear();
	soundProcessor.set_frame_rate(fps > 0.f ? double(fps) : 24.0);
	canvas_interface()->get_canvas()->fill_sound_processor(soundProcessor);
	if (synfigapp::SoundManager::instance().is_playback_sound_enabled() && soundProcessor.has_audio()) {
		soundProcessor.set_position(playing_time);
		soundProcessor.set_playing(true);
	} else {
		soundProcessor.set_playing(false);
	}

	playing_connection = Glib::signal_timeout().connect(
		sigc::bind_return( sigc::mem_fun(*this, &CanvasView::on_play_timeout), true ),
		timeout,
		Glib::PRIORITY_LOW);
}

void
CanvasView::stop_async()
{
	playing_connection.disconnect();
	soundProcessor.set_playing(false);
	ducks_playing_lock.reset();
	framedial->toggle_play_pause_button(is_playing());

	on_time_changed();
}

void
CanvasView::on_play_timeout()
{
	// Used ifdef WITH_JACK
	bool repeat = time_model()->get_play_repeat();
	Time lower = time_model()->get_actual_play_bounds_lower();
	Time upper = time_model()->get_actual_play_bounds_upper();

	Time time;
	if (jack_enabled) {
		#ifdef WITH_JACK
		jack_position_t pos;
		jack_transport_query(jack_client, &pos);
		jack_time = Time((Time::value_type)pos.frame/(Time::value_type)pos.frame_rate);
		time = time_model()->round_time(jack_time - get_jack_offset());
		if (repeat) {
			if (time > upper) {
				time = time_model()->round_time(time - upper + lower);
				jack_nframes_t sr = jack_get_sample_rate(jack_client);
				jack_nframes_t nframes = (jack_nframes_t)round((double)(time + get_jack_offset())/(double)sr);
				jack_transport_locate(jack_client, nframes);
			}
		}
		time = synfig::clamp(time, lower, upper);
		#endif
	} else {
		// Harmony-style A/V master clock: lock video frame to active audio stream when playing with sound
		const double wall_t = double(playing_time + playing_timer());
		if (soundProcessor.get_playing() && soundProcessor.has_audio()) {
			const double audio_t = double(soundProcessor.get_position());
			// Follow the audio when it is on time or ahead (slow frames are dropped, and the wall
			// clock is moved to the audio so the two do not drift apart again). Use the wall clock
			// only when the audio is behind it, i.e. the sound ended before the scene.
			if (audio_t >= double(lower) && audio_t - wall_t > -0.25) {
				time = time_model()->round_time(Time(audio_t));
				playing_time = Time(audio_t - double(playing_timer()));
			} else {
				time = time_model()->round_time(Time(wall_t));
			}
		} else {
			time = time_model()->round_time(Time(wall_t));
		}

		if (repeat) {
			if (time > upper) {
				playing_time = lower;
				playing_timer.pop_time();
				time = time_model()->round_time(lower);
				if (soundProcessor.get_playing() && soundProcessor.has_audio())
					soundProcessor.set_position(lower);
			}
		} else
		if (time >= upper) {
			time_model()->set_time(upper);
			stop_async();
			return;
		}
	}

	// scroll the time window so we can see the time value as it races across the horizon
	Time::value_type step = (Time::value_type)(time_model()->get_page_size())*0.5;
	if (time < time_model()->get_visible_lower()) {
		Time::value_type dist = (Time::value_type)(time_model()->get_visible_lower() - time);
		time_model()->move_by( -Time(ceil(dist/step)*step) );
	} else
	if (time > time_model()->get_visible_upper()) {
		Time::value_type dist = (Time::value_type)(time - time_model()->get_visible_upper());
		time_model()->move_by( Time(ceil(dist/step)*step) );
	}

	// update actual time to next step
	time_model()->set_time(time);

	work_area->sync_render(false);
}

void
CanvasView::show_timebar()
{
	timebar->show();

	if(layer_tree)
		layer_tree->set_show_timetrack(true);
	if(children_tree)
		children_tree->set_show_timetrack(true);
}

void
CanvasView::hide_timebar()
{
	timebar->hide();
	if(layer_tree)
		layer_tree->set_show_timetrack(false);
	if(children_tree)
		children_tree->set_show_timetrack(false);
}

void
CanvasView::set_sensitive_timebar(bool sensitive)
{
	timebar->set_sensitive(sensitive);
	if(layer_tree)
		layer_tree->set_sensitive(sensitive);
	if(children_tree)
		children_tree->set_sensitive(sensitive);
}

static void
set_waypoint_model(std::set<Waypoint, std::less<UniqueID> > waypoints,
				   Waypoint::Model model,
				   etl::loose_handle<CanvasInterface> canvas_interface)
{
	// Create the action group
	Action::PassiveGrouper group(canvas_interface->get_instance().get(),_("Change Waypoint Group"));

	std::set<Waypoint, std::less<UniqueID> >::const_iterator iter;
	for(iter=waypoints.begin();iter!=waypoints.end();++iter)
	{
		Waypoint waypoint(*iter);
		waypoint.apply_model(model);

		Action::Handle action(Action::create("WaypointSet"));

		assert(action);

		action->set_param("canvas",canvas_interface->get_canvas());
		action->set_param("canvas_interface",canvas_interface);

		action->set_param("waypoint",waypoint);
		action->set_param("value_node",waypoint.get_parent_value_node());

		if(!canvas_interface->get_instance()->perform_action(action))
		{
			group.cancel();
			return;
		}
	}
}

static void
duplicate_waypoints(std::set<Waypoint, std::less<UniqueID> > waypoints,
					etl::loose_handle<CanvasInterface> canvas_interface)
{
	// Create the action group
	Action::PassiveGrouper group(canvas_interface->get_instance().get(),_("Duplicate Waypoints"));

	std::set<Waypoint, std::less<UniqueID> >::const_iterator iter;
	for (iter = waypoints.begin(); iter != waypoints.end(); ++iter) {
		Waypoint waypoint(*iter);
		ValueNode::Handle value_node(iter->get_parent_value_node());
		canvas_interface->waypoint_duplicate(value_node, waypoint);
	}
}

static void
remove_waypoints(std::set<Waypoint, std::less<UniqueID> > waypoints,
				 etl::loose_handle<CanvasInterface> canvas_interface)
{
	// Create the action group
	Action::PassiveGrouper group(canvas_interface->get_instance().get(),_("Remove Waypoints"));

	std::set<Waypoint, std::less<UniqueID> >::const_iterator iter;
	for (iter = waypoints.begin(); iter != waypoints.end(); ++iter) {
		Waypoint waypoint(*iter);
		ValueNode::Handle value_node(iter->get_parent_value_node());
		canvas_interface->waypoint_remove(value_node, waypoint);
	}
}

void
CanvasView::on_waypoint_clicked_canvasview(ValueDesc value_desc,
										   std::set<Waypoint, std::less<UniqueID> > waypoint_set,
										   int button)
{
	int size = waypoint_set.size();
	Waypoint waypoint(*(waypoint_set.begin()));
	Time time(waypoint.get_time());

	if (size == 1)
	{
		waypoint_dialog.set_value_desc(value_desc);
		waypoint_dialog.set_waypoint(waypoint);
	}

	switch(button)
	{
	case -1:
		if (size == 1)
			waypoint_dialog.show();
		break;
	case 2:
	{
		Gtk::Menu* waypoint_menu(manage(new Gtk::Menu()));
		waypoint_menu->signal_hide().connect(sigc::bind(sigc::ptr_fun(&delete_widget), waypoint_menu));

		Gtk::Menu* interp_menu_in(manage(new Gtk::Menu()));
		Gtk::Menu* interp_menu_out(manage(new Gtk::Menu()));
		Gtk::MenuItem *item = nullptr;

		// ------------------------------------------------------------------------
		if (size == 1)
		{
			const ValueDesc value_desc(ValueNode_Animated::Handle::cast_reinterpret(waypoint.get_parent_value_node()), time);
			get_instance()->make_param_menu(waypoint_menu,canvas_interface()->get_canvas(),value_desc,0.5f);

			// ------------------------------------------------------------------------
			item = manage(new Gtk::SeparatorMenuItem());
			item->show();
			waypoint_menu->append(*item);
		}

		// ------------------------------------------------------------------------
		item = manage(new Gtk::MenuItem(_("_Jump To")));
		item->set_use_underline(true);
		item->signal_activate().connect(
			sigc::bind(sigc::mem_fun(*canvas_interface(), &CanvasInterface::set_time), time));
		item->show();
		waypoint_menu->append(*item);

		item = manage(new Gtk::MenuItem(_("_Duplicate")));
		item->set_use_underline(true);
		item->signal_activate().connect(
			sigc::bind(sigc::ptr_fun(duplicate_waypoints), waypoint_set, canvas_interface()));
		item->show();
		waypoint_menu->append(*item);

		item = manage(new Gtk::MenuItem(size == 1 ? _("_Remove") : synfig::strprintf(_("_Remove %d Waypoints"), size)));
		item->set_use_underline(true);
		item->signal_activate().connect(
			sigc::bind(sigc::ptr_fun(remove_waypoints), waypoint_set, canvas_interface()));
		item->show();
		waypoint_menu->append(*item);

		if (size == 1 && value_desc.is_valid())
		{
			item = manage(new Gtk::MenuItem(_("_Edit")));
			item->set_use_underline(true);
			item->signal_activate().connect(
					sigc::mem_fun(waypoint_dialog,&Gtk::Widget::show));
			item->show();
			waypoint_menu->append(*item);
		}

		// ------------------------------------------------------------------------

		item = manage(new Gtk::SeparatorMenuItem());
		item->show();
		waypoint_menu->append(*item);

		// ------------------------------------------------------------------------

		item = manage(new Gtk::MenuItem(_("_In")));
		item->set_use_underline(true);
		item->set_submenu(*interp_menu_in);
		item->show();
		waypoint_menu->append(*item);

		item = manage(new Gtk::MenuItem(_("_Out")));
		item->set_use_underline(true);
		item->set_submenu(*interp_menu_out);
		item->show();
		waypoint_menu->append(*item);
		
		// ------------------------------------------------------------------------
		
		item = manage(new Gtk::SeparatorMenuItem());
		item->show();
		waypoint_menu->append(*item);
		
		// ------------------------------------------------------------------------
		
		{
			Waypoint::Model model;
			Gtk::Image *image;

			#define APPEND_MENU_ITEM(menu, IconName, Text) \
				image = manage(create_image_from_icon(IconName, Gtk::IconSize::from_name("synfig-small_icon"))); \
				item = manage(new Gtk::ImageMenuItem( \
					*image, \
					_(Text) )); \
				item->set_use_underline(true); \
				item->signal_activate().connect( \
					sigc::bind(sigc::ptr_fun(set_waypoint_model), waypoint_set, model, canvas_interface())); \
				item->show_all(); \
				menu->append(*item);

			#define APPEND_ITEMS_TO_ALL_MENUS3(Interpolation, IconName, TextIn, TextOut, TextBoth) \
				model.reset(); \
				model.set_before(Interpolation); \
				APPEND_MENU_ITEM(interp_menu_in, IconName, TextIn) \
				model.reset(); \
				model.set_after(Interpolation); \
				APPEND_MENU_ITEM(interp_menu_out, IconName, TextOut) \
				model.set_before(Interpolation); \
				APPEND_MENU_ITEM(waypoint_menu, IconName, TextBoth)

			#define APPEND_ITEMS_TO_ALL_MENUS(Interpolation, IconName, Text) \
				APPEND_ITEMS_TO_ALL_MENUS3(Interpolation, IconName, Text, Text, Text)

			APPEND_ITEMS_TO_ALL_MENUS(INTERPOLATION_CLAMPED, "interpolation_type_clamped_icon", _("_Clamped"))
			APPEND_ITEMS_TO_ALL_MENUS(INTERPOLATION_TCB, "interpolation_type_tcb_icon", _("_TCB"))
			APPEND_ITEMS_TO_ALL_MENUS(INTERPOLATION_CONSTANT, "interpolation_type_const_icon", _("_Constant"))
			APPEND_ITEMS_TO_ALL_MENUS3(INTERPOLATION_HALT, "interpolation_type_ease_icon", _("_Ease In"), _("_Ease Out"), _("_Ease In/Out"))
			APPEND_ITEMS_TO_ALL_MENUS(INTERPOLATION_LINEAR, "interpolation_type_linear_icon", _("_Linear"))

			#undef APPEND_ITEMS_TO_ALL_MENUS
			#undef APPEND_ITEMS_TO_ALL_MENUS3
			#undef APPEND_MENU_ITEM
		}

		// ------------------------------------------------------------------------
		waypoint_menu->popup(button+1,gtk_get_current_event_time());
	}
	break;

	default:
		break;
	}
}

void
CanvasView::on_waypoint_changed()
{
	Action::ParamList param_list;
	param_list.add("canvas",get_canvas());
	param_list.add("canvas_interface",canvas_interface());
	param_list.add("value_node",waypoint_dialog.get_value_desc().get_value_node());
	param_list.add("waypoint",waypoint_dialog.get_waypoint());
//	param_list.add("time",canvas_interface()->get_time());

	get_instance()->process_action("WaypointSetSmart", param_list);
}

void
CanvasView::on_waypoint_delete()
{
	Action::ParamList param_list;
	param_list.add("canvas",get_canvas());
	param_list.add("canvas_interface",canvas_interface());
	param_list.add("value_node",waypoint_dialog.get_value_desc().get_value_node());
	param_list.add("waypoint",waypoint_dialog.get_waypoint());
//	param_list.add("time",canvas_interface()->get_time());

	get_instance()->process_action("WaypointRemove", param_list);
}

void
CanvasView::on_drop_drag_data_received(const Glib::RefPtr<Gdk::DragContext>& context, int /*x*/, int /*y*/, const Gtk::SelectionData& selection_data_, guint /*info*/, guint time)
{
	// We will make this true once we have a solid drop
	bool success(false);
	//info("Dropped data of type \"%s\"",selection_data.get_data_type());
	//info("Dropped data of target \"%s\"",gdk_atom_name(selection_data->target));
	//info("selection=\"%s\"",gdk_atom_name(selection_data->selection));

	if ((selection_data_.get_length() >= 0) && (selection_data_.get_format() == 8))
	{
		if(String(selection_data_.get_data_type())=="STRING"
		|| String(selection_data_.get_data_type())=="text/plain")do
		{
			String selection_data((gchar *)(selection_data_.get_data()));

			Layer::Handle layer(Layer::create("Text"));
			if(!layer)
				break;
			if(!layer->set_param("text",ValueBase(selection_data)))
				break;

			Action::Handle 	action(Action::create("LayerAdd"));

			assert(action);
			if(!action)
				break;

			action->set_param("canvas",get_canvas());
			action->set_param("canvas_interface",canvas_interface());
			action->set_param("new",layer);

			if(!get_instance()->perform_action(action))
				break;

			// Ok, we have successfully imported at least one item.
			success=true;
		} while(0); // END of "STRING"

		if(String(selection_data_.get_data_type())=="text/uri-list")
		{
			std::vector<Glib::ustring> uris = selection_data_.get_uris();
			for (const auto& URI : uris) {
				// If we don't have an URI, move on.
				if(URI.empty())
					continue;

				filesystem::Path filename = filesystem::Path::from_uri(URI);
				if (filename.empty()) {
					warning("Cannot extract filename from URI \"%s\"", URI.c_str());
					continue;
				}

				String ext = filename.extension().u8string();
				if (!ext.empty()) ext = ext.substr(1); // skip initial '.'

				// If this is a SIF file, then we need to do things slightly differently
				if (ext == "sketch") {
					if(work_area->load_sketch(filename)) {
						success=true;
						work_area->queue_draw();
					}
				} else {
					String errors, warnings;
					if(canvas_interface()->import(filename, errors, warnings, App::resize_imported_images))
						success=true;
					if (warnings != "")
						App::dialog_message_1b(
							"WARNING",
							synfig::strprintf("%s:\n\n%s",_("Warning"),warnings.c_str()),
							"details",
							_("Close") );
				}
			}
		} // END of "text/uri-list"
	}
	else
		ui_interface_->error("Drop failed: bad selection data");

	// Finish the drag
	context->drag_finish(success, false, time);
}

void
CanvasView::on_keyframe_add_pressed()
{
	Action::Handle action(Action::create("KeyframeAdd"));

	if(!action)
	{
		ui_interface_->error("I am unable to find the appropriate action");
		return;
	}

	action->set_param("canvas",get_canvas());
	action->set_param("canvas_interface",canvas_interface());
	action->set_param("keyframe",Keyframe(get_time()));

	canvas_interface()->get_instance()->perform_action(action);
}

void
CanvasView::on_keyframe_duplicate_pressed()
{
	const KeyframeTreeStore::Model model;
	const Gtk::TreeRow row(*keyframe_tree->get_selection()->get_selected());
	Keyframe keyframe;
	if(!row)
	{
		ui_interface_->error("I am unable to duplicate the keyframe");
		return;
	}
	keyframe=row[model.keyframe];

	Action::Handle action(Action::create("KeyframeDuplicate"));

	if(!action)
	{
		ui_interface_->error("I am unable to find the appropriate action");
		return;
	}

	action->set_param("canvas",get_canvas());
	action->set_param("canvas_interface",canvas_interface());
	action->set_param("keyframe",keyframe);
	action->set_param("time",get_time());

	canvas_interface()->get_instance()->perform_action(action);
}

void
CanvasView::on_keyframe_remove_pressed()
{
	const KeyframeTreeStore::Model model;
	const Gtk::TreeRow row(*keyframe_tree->get_selection()->get_selected());
	Keyframe keyframe;
	if(!row)
	{
		ui_interface_->error("I am unable to remove the keyframe");
		return;
	}
	keyframe=row[model.keyframe];

	Action::Handle action(Action::create("KeyframeRemove"));

	if(!action)
	{
		ui_interface_->error("I am unable to find the appropriate action");
		return;
	}

	action->set_param("canvas",get_canvas());
	action->set_param("canvas_interface",canvas_interface());
	action->set_param("keyframe",keyframe);

	canvas_interface()->get_instance()->perform_action(action);
}

void
CanvasView::show_dialog_for_selected_keyframe()
{
	Glib::RefPtr<Gtk::TreeSelection> selection(keyframe_tree->get_selection());
	if(selection->get_selected())
	{
		Gtk::TreeRow row(*selection->get_selected());

		Keyframe keyframe(row[keyframe_tree->model.keyframe]);

		keyframe_dialog.set_keyframe(keyframe);
		keyframe_dialog.present();
	}
}

void
CanvasView::toggle_selected_keyframe()
{
	Glib::RefPtr<Gtk::TreeSelection> selection(keyframe_tree->get_selection());
	if(selection->get_selected())
	{
		Gtk::TreeRow row(*selection->get_selected());

		Keyframe keyframe(row[keyframe_tree->model.keyframe]);

		Action::Handle action(Action::create("KeyframeToggle"));

		if(!action)
			return;
		action->set_param("canvas",canvas_interface()->get_canvas());
		action->set_param("canvas_interface",canvas_interface());
		action->set_param("keyframe",keyframe);
		action->set_param("new_status",!keyframe.active ());

		canvas_interface()->get_instance()->perform_action(action);

	}
}

void
CanvasView::set_description_for_selected_keyframe()
{
	Glib::RefPtr<Gtk::TreeSelection> selection(keyframe_tree->get_selection());
	if(selection->get_selected())
	{
		Gtk::TreeRow row(*selection->get_selected());

		Keyframe keyframe(row[keyframe_tree->model.keyframe]);

		Action::Handle action(Action::create("KeyframeSet"));

		if(!action)
			return;

		String str(keyframe.get_description ());
		if(!App::dialog_entry(_("Set Keyframe Description"),
					_("Description: "),
					//action->get_local_name(),
					str,
					_("Cancel"),
					_("Ok")))
			return;

		keyframe.set_description(str);

		action->set_param("canvas",canvas_interface()->get_canvas());
		action->set_param("canvas_interface",canvas_interface());
		action->set_param("keyframe",keyframe);

		canvas_interface()->get_instance()->perform_action(action);

	}
}

void
CanvasView::toggle_duck_mask(Duckmatic::Type type)
{
	if(toggling_ducks_)
		return;
	toggling_ducks_=true;

	Duckmatic::Type check_type = type;
	if(type & Duck::TYPE_WIDTH)
		type=type|Duck::TYPE_WIDTHPOINT_POSITION;
	bool is_currently_on(work_area->get_type_mask()&check_type);

	if(is_currently_on)
		work_area->set_type_mask(work_area->get_type_mask()-type);
	else
		work_area->set_type_mask(work_area->get_type_mask()|type);

	if (type == Duck::TYPE_BONE_RECURSIVE)
		queue_rebuild_ducks();

	work_area->queue_draw();
	try
	{
		// Update the toggle ducks actions
		Glib::RefPtr<Gtk::ToggleAction> action;
		action = Glib::RefPtr<Gtk::ToggleAction>::cast_dynamic(action_group->get_action("mask-position-ducks"));
		action->set_active((bool)(work_area->get_type_mask()&Duck::TYPE_POSITION));
		action = Glib::RefPtr<Gtk::ToggleAction>::cast_dynamic(action_group->get_action("mask-tangent-ducks"));
		action->set_active((bool)(work_area->get_type_mask()&Duck::TYPE_TANGENT));
		action = Glib::RefPtr<Gtk::ToggleAction>::cast_dynamic(action_group->get_action("mask-vertex-ducks"));
		action->set_active((bool)(work_area->get_type_mask()&Duck::TYPE_VERTEX));
		action = Glib::RefPtr<Gtk::ToggleAction>::cast_dynamic(action_group->get_action("mask-radius-ducks"));
		action->set_active((bool)(work_area->get_type_mask()&Duck::TYPE_RADIUS));
		action = Glib::RefPtr<Gtk::ToggleAction>::cast_dynamic(action_group->get_action("mask-width-ducks"));
		action->set_active((bool)(work_area->get_type_mask()&Duck::TYPE_WIDTH));
		action = Glib::RefPtr<Gtk::ToggleAction>::cast_dynamic(action_group->get_action("mask-angle-ducks"));
		action->set_active((bool)(work_area->get_type_mask()&Duck::TYPE_ANGLE));
		// Update toggle ducks buttons
		action->get_active();
		toggleducksdial.update_toggles(work_area->get_type_mask());
	}
	catch(...)
	{
		toggling_ducks_=false;
	}
	toggling_ducks_=false;
}

void
CanvasView::toggle_duck_mask_all()
{
    if (work_area->get_type_mask_state ()== Duck::TYPE_NONE)
    {
        work_area->set_type_mask_state ( work_area->get_type_mask());
        work_area->set_type_mask(Duck::TYPE_NONE);
        toggle_duck_mask(Duck::TYPE_NONE);
    }
    else
    {
        work_area->set_type_mask(work_area->get_type_mask_state());
        work_area->set_type_mask_state ( Duck::TYPE_NONE);
        toggle_duck_mask(Duck::TYPE_NONE);
    }
}

void
CanvasView::mask_bone_ducks()
{
	Duck::Type mask(work_area->get_type_mask());
	bool recursive(mask & Duck::TYPE_BONE_RECURSIVE);

	if (recursive)
	{
		action_mask_bone_setup_ducks->set_active(true);
		action_mask_bone_recursive_ducks->set_active(false);
	}
	else
		action_mask_bone_recursive_ducks->set_active(true);
}

void
CanvasView::on_meta_data_changed()
{
	// update the buttons and actions that are associated
	toggling_show_grid=true;
	toggling_snap_grid=true;
	toggling_show_guides=true;
	toggling_snap_guides=true;
	toggling_onion_skin=true;
	toggling_onion_skin_keyframes=true;
	toggling_background_rendering=true;
	try
	{
		// Update the toggle ducks actions
		Glib::RefPtr<Gtk::ToggleAction> action;
		action = Glib::RefPtr<Gtk::ToggleAction>::cast_dynamic(action_group->get_action("toggle-background-rendering"));
		action->set_active((bool)(work_area->get_background_rendering()));
		action = Glib::RefPtr<Gtk::ToggleAction>::cast_dynamic(action_group->get_action("toggle-onion-skin"));
		action->set_active((bool)(work_area->get_onion_skin()));
		action = Glib::RefPtr<Gtk::ToggleAction>::cast_dynamic(action_group->get_action("toggle-onion-skin-keyframes"));
		action->set_active((bool)(work_area->get_onion_skin_keyframes()));
		action = Glib::RefPtr<Gtk::ToggleAction>::cast_dynamic(action_group->get_action("toggle-grid-show"));
		action->set_active((bool)(work_area->grid_status()));
		action = Glib::RefPtr<Gtk::ToggleAction>::cast_dynamic(action_group->get_action("toggle-grid-snap"));
		action->set_active((bool)(work_area->get_grid_snap()));
		action = Glib::RefPtr<Gtk::ToggleAction>::cast_dynamic(action_group->get_action("toggle-guide-show"));
		action->set_active((bool)(work_area->get_show_guides()));
		action = Glib::RefPtr<Gtk::ToggleAction>::cast_dynamic(action_group->get_action("toggle-guide-snap"));
		action->set_active((bool)(work_area->get_guide_snap()));
		// Update the toggle buttons
		background_rendering_button->set_active(work_area->get_background_rendering());
		onion_skin->set_active(work_area->get_onion_skin());
		onion_skin_keyframes->set_active(work_area->get_onion_skin_keyframes());
		snap_grid->set_active(work_area->get_grid_snap());
		show_grid->set_active(work_area->grid_status());
		snap_guides->set_active(work_area->get_guide_snap());
		show_guides->set_active(work_area->get_show_guides());
		// Update the onion skin spins
		past_onion_spin->set_value(work_area->get_onion_skins()[0]);
		future_onion_spin->set_value(work_area->get_onion_skins()[1]);
	}
	catch(...)
	{
		toggling_show_grid=false;
		toggling_snap_grid=false;
		toggling_show_guides=false;
		toggling_snap_guides=false;
		toggling_onion_skin=false;
		toggling_onion_skin_keyframes=false;
		toggling_background_rendering=false;
	}
	toggling_show_grid=false;
	toggling_snap_grid=false;
	toggling_show_guides=false;
	toggling_snap_guides=false;
	toggling_onion_skin=false;
	toggling_onion_skin_keyframes=false;
	toggling_background_rendering=false;
}

void
CanvasView::import_file()
{
	std::vector<filesystem::Path> filenames;
	LayerTree::LayerList layers;
	filenames.push_back({"*.*"});
	String errors, warnings;
	if(App::dialog_open_file(_("Please select files"), filenames, IMAGE_DIR_PREFERENCE))
	{
		for(const filesystem::Path& filename : filenames){
		// If this file is handled by a plugin importer (e.g. Harmony .xstage) rather than a
		// native image/audio/canvas import, dispatch directly to App::open_from_plugin.
		{
			std::string ext = filename.extension().u8string();
			std::string ext_lower = ext;
			std::transform(ext_lower.begin(), ext_lower.end(), ext_lower.begin(), ::tolower);
			bool has_plugin_importer = false;
			for (const auto& imp : App::plugin_manager.importers()) {
				if (imp.has_extension(ext)) {
					has_plugin_importer = true;
					break;
				}
			}
			if (has_plugin_importer
				&& ext_lower != ".wav" && ext_lower != ".ogg" && ext_lower != ".mp3" && ext_lower != ".flac"
				&& ext_lower != ".png" && ext_lower != ".jpg" && ext_lower != ".jpeg" && ext_lower != ".bmp"
				&& ext_lower != ".svg" && ext_lower != ".sif" && ext_lower != ".sifz" && ext_lower != ".sfg")
			{
				std::string importer_id;
				if (App::dialog_select_importer(filename, importer_id) && !importer_id.empty()) {
					App::open_from_plugin(filename, importer_id);
					continue;
				}
			}
		}

		// Don't let user import a file to itself
		// Check if it's the same file of this canvas
		{
			bool same_file = is_same_file(filename);
			if (same_file) {
				App::dialog_message_1b(
					"ERROR",
					_("You cannot import a file to itself"),
					"details",
					_("Close"));
				return;
			}
		}

		// Import
		Layer::Handle layer = canvas_interface()->import(filename, errors, warnings, App::resize_imported_images);
		if (!errors.empty())
			App::dialog_message_1b(
				"ERROR",
				synfig::strprintf("%s:\n\n%s", _("Error"), errors.c_str()),
				"details",
				_("Close"));
		if (!warnings.empty())
			App::dialog_message_1b(
				"WARNING",
				synfig::strprintf("%s:\n\n%s", _("Warning"), warnings.c_str()),
				"details",
				_("Close"));

		if (layer) {
			layers.push_back(layer);
		}
	}
	get_selection_manager()->clear_selected_layers();
	get_selection_manager()->set_selected_layers(layers);
	}
}

bool
CanvasView::is_same_file(const filesystem::Path& filename)
{
	bool is_same_file = get_canvas()->get_file_name() == filename;
	if (!is_same_file) {
		Glib::RefPtr<Gio::File> current_file;
		try {
			current_file = Gio::File::create_for_path(get_canvas()->get_file_name());
			if (current_file) {
				Glib::RefPtr<Gio::File> import_file = Gio::File::create_for_path(filename.u8string());
				is_same_file = current_file->equal(import_file);
				if (!is_same_file && import_file) {
					// One more sanity check
					Glib::RefPtr<Gio::FileInfo> current_file_info = current_file->query_info(G_FILE_ATTRIBUTE_ID_FILE);
					Glib::RefPtr<Gio::FileInfo> import_file_info = import_file->query_info(G_FILE_ATTRIBUTE_ID_FILE);
					is_same_file = current_file_info->get_attribute_string(G_FILE_ATTRIBUTE_ID_FILE) == import_file_info->get_attribute_string(G_FILE_ATTRIBUTE_ID_FILE);
				}
			}
		} catch (...) {
		}
	}
	return is_same_file;
}

void
CanvasView::import_sequence()
{
	std::set<filesystem::Path> filenames;
	String errors, warnings;
	if(App::dialog_open_file_image_sequence(_("Please select a file"), filenames, IMAGE_DIR_PREFERENCE))
	{
		int answer = get_ui_interface()->yes_no_cancel(
				("Remove Duplicates while importing?"),
				_("Synfig will detect and remove consecutive duplicates (if any)."),
				_("No"),
				_("Cancel"),
				_("Yes"),
				false,
				UIInterface::RESPONSE_NO);
		if(answer!=UIInterface::RESPONSE_CANCEL){
			canvas_interface()->import_sequence(filenames, errors, warnings, App::resize_imported_images,answer);
			if (!errors.empty())
				App::dialog_message_1b(
						"ERROR",
						synfig::strprintf("%s:\n\n%s", _("Error"), errors.c_str()),
						"details",
						_("Close"));
			if (!warnings.empty())
				App::dialog_message_1b(
						"WARNING",
						synfig::strprintf("%s:\n\n%s", _("Warning"), warnings.c_str()),
						"details",
						_("Close"));
		}
	}
}

Smach::event_result
CanvasView::process_event_key(EventKey x)
{
	return smach_.process_event(x);
}

void
CanvasView::on_input_device_changed(GdkDevice* device)
{
	if(!device)
	{
		get_smach().egress();
	}
	assert(device);

	InputDevice::Handle input_device;
	input_device = synfigapp::Main::select_input_device(gdk_device_get_name(device));

	if (!input_device) {
		return;
	}
	App::dock_toolbox->change_state(input_device->get_state(), true);
	process_event_key(EVENT_INPUT_DEVICE_CHANGED);
}

void
CanvasView::on_preview_option()
{
	if(Canvas::Handle canv = get_canvas())
	{
		RendDesc &r = canv->rend_desc();
		if(r.get_frame_rate())
		{
			Dialog_PreviewOptions *po = dynamic_cast<Dialog_PreviewOptions *>( get_ext_widget("prevoptions") );
			if(!po)
			{
				po = Dialog_PreviewOptions::create();
				set_ext_widget("prevoptions",po);
			}

			if (App::enable_preview_defaults)
			{
				po->set_zoom(App::preview_quality);
				po->set_fps(App::preview_fps);
			}
			else
			{
				po->set_zoom(0.5f);
				po->set_fps(r.get_frame_rate()/2);
			}

			if (!po->get_begin_override())
				po->set_begintime(r.get_time_start());
			if (!po->get_end_override())
				po->set_endtime(r.get_time_end());

			po->set_global_fps(r.get_frame_rate());
			po->signal_finish().connect(sigc::mem_fun(*this, &CanvasView::on_preview_create));
			po->present();
		}
	}
}

void
CanvasView::on_preview_create(const PreviewInfo &info)
{
	//set all the options
	etl::handle<Preview>	prev = new Preview;

	prev->set_canvasview(this);
	prev->set_zoom(info.zoom);
	prev->set_fps(info.fps);
	prev->set_overbegin(info.overbegin);
	prev->set_begintime(info.begintime);
	prev->set_overend(info.overend);
	prev->set_endtime(info.endtime);
#ifdef WITH_JACK
	prev->set_jack_offset(get_jack_offset());
#endif

	//render it out...
	prev->render();

	preview_dialog.set_default_size(700,510);
	preview_dialog.set_preview(prev.get());
	if (App::enable_preview_defaults)
		preview_dialog.get_widget().set_zoom_level(App::preview_zoom_level);
	else
		preview_dialog.get_widget().set_zoom_level("fit");
	preview_dialog.present();

	// Preview Window created, the action can be enabled
	{
		Glib::RefPtr< Gtk::Action > action = action_group->get_action("dialog-flipbook");
		action->set_sensitive(true);
	}

}

Glib::RefPtr<Glib::ObjectBase>
CanvasView::get_ref_obj(const String& x)
{
	RefObjBook::const_iterator i = ref_obj_book_.find(x);
	return i == ref_obj_book_.end() ? Glib::RefPtr<Glib::ObjectBase>() : i->second;
}

void
CanvasView::set_ref_obj(const String& x, Glib::RefPtr<Glib::ObjectBase> y)
{
	if (y)
		ref_obj_book_[x] = y;
	else
		ref_obj_book_.erase(x);
}

Glib::RefPtr<Gtk::TreeModel>
CanvasView::get_tree_model(const String& x)
{
	return Glib::RefPtr<Gtk::TreeModel>::cast_dynamic(get_ref_obj("_tree_model_"+x));
}

void
CanvasView::set_tree_model(const String& x, Glib::RefPtr<Gtk::TreeModel> y)
{
	set_ref_obj("_tree_model_"+x, y);
}

Gtk::Widget*
CanvasView::get_ext_widget(const String& x)
{
	WidgetBook::const_iterator i = ext_widget_book_.find(x);
	return i == ext_widget_book_.end() ? 0 : i->second.get();
}

void
CanvasView::set_ext_widget(const String& x, Gtk::Widget* y, bool own)
{
	assert(y);
	assert(!get_ext_widget(x));
	
	ext_widget_book_[x].set(y, own);
	if(x=="layers_cmp")
	{
		if ((layer_tree=dynamic_cast<LayerTree*>(y))) {
			layer_tree->get_selection()->signal_changed().connect(SLOT_EVENT(EVENT_LAYER_SELECTION_CHANGED));
			layer_tree->get_selection()->signal_changed().connect(SLOT_EVENT(EVENT_REFRESH_DUCKS));
			layer_tree->get_selection()->signal_changed().connect([this]() { signal_layer_selection_changed_(); });
			layer_tree->signal_layer_user_click().connect(sigc::mem_fun(*this, &CanvasView::on_layer_user_click));
	//		layer_tree->signal_param_user_click().connect(sigc::mem_fun(*this, &CanvasView::on_param_user_click));
			layer_tree->signal_waypoint_clicked_layertree().connect(sigc::mem_fun(*this, &CanvasView::on_waypoint_clicked_canvasview));
		}
	}
	if(x=="children")
	{
		if ((children_tree=dynamic_cast<ChildrenTree*>(y))) {
			children_tree->signal_user_click().connect(sigc::mem_fun(*this, &CanvasView::on_children_user_click));
			children_tree->signal_waypoint_clicked_childrentree().connect(sigc::mem_fun(*this, &CanvasView::on_waypoint_clicked_canvasview));
			children_tree->get_selection()->signal_changed().connect(SLOT_EVENT(EVENT_REFRESH_DUCKS));
		}
	}
	if(x=="keyframes")
		keyframe_tree=dynamic_cast<KeyframeTree*>(y);
}

AdjustmentGroup::Handle
CanvasView::get_adjustment_group(const synfig::String& x)
{
	AdjustmentGroupBook::const_iterator i = adjustment_group_book_.find(x);
	return i == adjustment_group_book_.end() ? AdjustmentGroup::Handle() : i->second;
}

void
CanvasView::set_adjustment_group(const synfig::String& x, AdjustmentGroup::Handle y)
{
	if (y)
		adjustment_group_book_[x] = y;
	else
		adjustment_group_book_.erase(x);
}

Gtk::UIManager::ui_merge_id
CanvasView::get_popup_id()
{
	return merge_id_popup_;
}

void
CanvasView::set_popup_id(Gtk::UIManager::ui_merge_id popup_id)
{
	merge_id_popup_ = popup_id;
}

Gtk::UIManager::ui_merge_id
CanvasView::get_toolbar_id()
{
	return merge_id_toolbar_;
}

void
CanvasView::set_toolbar_id(Gtk::UIManager::ui_merge_id toolbar_id)
{
	merge_id_toolbar_ = toolbar_id;
}

bool
CanvasView::on_delete_event(GdkEventAny* /*event*/)
{
	close_view();

	//! \todo This causes the window to be deleted straight away - but what if we prompt 'save?' and the user cancels?
	//		  Is there ever any need to pass on the delete event to the window here?
	// if(event) return Gtk::Window::on_delete_event(event);

	return true;
}

void
CanvasView::on_seek_begin_pressed()
{
	canvas_interface()->set_time(time_model()->get_actual_play_bounds_lower());
}

void
CanvasView::on_seek_end_pressed()
{
	canvas_interface()->set_time(time_model()->get_actual_play_bounds_upper());
}

//! Modify the play stop button apearence and play stop the animation
void
CanvasView::on_play_pause_pressed()
{
	if (jack_enabled)
	{
		#ifdef WITH_JACK
		if (jack_is_playing) {
			jack_transport_stop(jack_client);
			on_jack_sync();
			stop_async();
		} else
			jack_transport_start(jack_client);
		#endif
	}
	else
	{
		if(!is_playing())
			play_async();
		else
			stop_async();
	}
}

#ifdef WITH_JACK
void
CanvasView::toggle_jack_button()
{
	if (!toggling_jack)
	{
		String message;
		String details;
		if (get_jack_enabled())
		{
			message = synfig::strprintf(_("Are you sure you want to disable JACK synchronization?" ));
			details = synfig::strprintf(_("The JACK server will remain running."));
		} else {
			message = synfig::strprintf(_("Are you sure you want to enable JACK synchronization?" ));
			details = synfig::strprintf(_("This operation will launch a JACK server, if it isn't started yet."));
		}

		UIInterface::Response answer = get_ui_interface()->confirmation(
			message,
			details,
			_("Yes"),
			_("No"),
			UIInterface::RESPONSE_OK );
		if (answer == UIInterface::RESPONSE_OK)
			set_jack_enabled(!get_jack_enabled());

		// Update button state
		toggling_jack = true;
		jackdial->set_state(get_jack_enabled());
		toggling_jack = false;
	}
}

void
CanvasView::on_jack_offset_changed()
{
	set_jack_offset(jackdial->get_offset());
	if (get_jack_enabled()) on_jack_sync();
}

Time
CanvasView::get_jack_offset()const {
	return work_area->get_jack_offset();
}

void
CanvasView::set_jack_offset(const Time &value) {
	work_area->set_jack_offset(value);
}

void
CanvasView::on_jack_sync()
{
	jack_position_t pos;
	jack_transport_state_t state = jack_transport_query(jack_client, &pos);

	jack_is_playing = state == JackTransportRolling || state == JackTransportStarting;
	jack_time = Time((Time::value_type)pos.frame/(Time::value_type)pos.frame_rate);

	if (is_playing() != jack_is_playing) {
		if (jack_is_playing)
			play_async();
		else
			stop_async();
	}

	jack_synchronizing = true;
	time_model()->set_time(jack_time - get_jack_offset());
	jack_synchronizing = false;
}


int
CanvasView::jack_sync_callback(jack_transport_state_t /* state */, jack_position_t * /* pos */, void *arg)
{
	CanvasView *canvasView = static_cast<CanvasView*>(arg);
	canvasView->jack_dispatcher.emit();
	return 1;
}

#endif

void
CanvasView::show_dependencies() const
{
	Canvas::ConstHandle canvas = get_canvas();
	if (!canvas)
		return;

	Dialog_CanvasDependencies* dialog = Dialog_CanvasDependencies::create(*App::main_window);
	if (!dialog) {
		synfig::warning("Can't load Dialog_CanvasDependencies");
		return;
	}
	dialog->set_modal();
	dialog->set_canvas_interface(canvas_interface_);
	dialog->run();
	delete dialog;
}

void
CanvasView::interpolation_refresh()
	{ widget_interpolation->set_value(synfigapp::Main::get_interpolation()); }

void
CanvasView::on_interpolation_changed()
	{ synfigapp::Main::set_interpolation(Waypoint::Interpolation(widget_interpolation->get_value())); }

void 
CanvasView::set_show_toolbars(bool show)
{
	top_toolbar->set_visible(show);
	right_toolbar->set_visible(show);
	stopbutton->set_visible(show);
	if (work_area) work_area->set_show_stage_controls(show);
	if (stage_cam_bar_) stage_cam_bar_->set_visible(show);
	if (stage_controls_) stage_controls_->set_visible(show);
};
