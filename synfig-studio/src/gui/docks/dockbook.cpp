/* === S Y N F I G ========================================================= */
/*!	\file dockbook.cpp
**	\brief Template File
**
**	\legal
**	Copyright (c) 2002-2005 Robert B. Quattlebaum Jr., Adrian Bentley
**	Copyright (c) 2007 Chris Moore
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

#include "docks/dockbook.h"

#include <gtkmm/button.h>
#include <gtkmm/imagemenuitem.h>
#include <gtkmm/menu.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/window.h>

#include <gui/app.h>
#include <gui/canvasview.h>
#include <gui/exception_guard.h>
#include <gui/docks/dockable.h>
#include <gui/docks/dockmanager.h>
#include <gui/docks/dockdroparea.h>
#include <gui/localization.h>
#include <gui/mainwindow.h>

#endif

/* === U S I N G =========================================================== */

using namespace synfig;
using namespace studio;

/* === M A C R O S ========================================================= */

/* === G L O B A L S ======================================================= */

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

/* === M E T H O D S ======================================================= */

DockBook::DockBook():
	allow_empty(false)
{
	std::vector<Gtk::TargetEntry> listTargets;
	listTargets.push_back( Gtk::TargetEntry("SYNFIG_DOCK") );

	drag_dest_set(listTargets);
	//set_sensitive(true);
	set_receives_default(true);
	set_can_default(true);
	//add_events(Gdk::ALL_EVENTS_MASK);
	//set_extension_events(Gdk::EXTENSION_EVENTS_ALL);
	set_show_tabs(true);
	set_scrollable(true);
	deleting_=false;

	dock_area = manage(new DockDropArea(this));
	dock_area->hide();

	// Harmony-style "≡" View Menu button at the top-left of every panel tab bar (GTK 4-safe Popover)
	view_menu_btn_ = manage(new Gtk::MenuButton());
	view_menu_btn_->set_label("≡");
	view_menu_btn_->set_relief(Gtk::RELIEF_NONE);
	view_menu_btn_->get_style_context()->add_class("harmony-view-menu-btn");
	view_menu_btn_->set_tooltip_text(_("View Menu (Harmony Panel Actions & Workspaces)"));
	view_menu_popover_ = manage(new Gtk::Popover(*view_menu_btn_));
	view_menu_popover_->set_position(Gtk::POS_BOTTOM);
	{
		Gtk::Box *vbox = manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 2));
		vbox->set_border_width(4);
		auto add_vm_item = [&](const Glib::ustring& label, std::function<void()> cb) {
			Gtk::Button *b = manage(new Gtk::Button(label));
			b->set_relief(Gtk::RELIEF_NONE);
			b->set_halign(Gtk::ALIGN_FILL);
			if (Gtk::Widget *child = b->get_child())
				child->set_halign(Gtk::ALIGN_START);
			b->signal_clicked().connect([this, cb]() {
				view_menu_popover_->popdown();
				cb();
			});
			vbox->pack_start(*b, false, false, 0);
		};
		add_vm_item(_("Restore Default Harmony Workspace"), []() { MainWindow::set_workspace_default(); });
		add_vm_item(_("Hand-Drawn Workspace"),              []() { MainWindow::set_workspace_hand_drawn(); });
		add_vm_item(_("Animating Workspace"),               []() { MainWindow::set_workspace_animating(); });
		add_vm_item(_("Compositing Workspace"),             []() { MainWindow::set_workspace_compositing(); });
		add_vm_item(_("Scripting Workspace"),               []() { MainWindow::set_workspace_scripting(); });
		vbox->show_all();
		view_menu_popover_->add(*vbox);
	}
	view_menu_btn_->set_popover(*view_menu_popover_);
	view_menu_btn_->show();
	set_action_widget(view_menu_btn_, Gtk::PACK_START);

	// Harmony-style "+" Add View button at the right end of every panel tab bar (GTK 4-safe Popover)
	action_box_ = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 1));
	add_view_btn_ = manage(new Gtk::MenuButton());
	add_view_btn_->set_label("+");
	add_view_btn_->set_relief(Gtk::RELIEF_NONE);
	add_view_btn_->get_style_context()->add_class("harmony-add-view-btn");
	add_view_btn_->set_tooltip_text(_("Add View (Toon Boom Harmony View Picker)"));

	add_view_popover_ = manage(new Gtk::Popover(*add_view_btn_));
	add_view_popover_->set_position(Gtk::POS_BOTTOM);
	{
		Gtk::ScrolledWindow *sw = manage(new Gtk::ScrolledWindow());
		sw->set_policy(Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
		sw->set_min_content_height(260);
		sw->set_min_content_width(170);
		Gtk::Box *vbox = manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 1));
		vbox->set_border_width(4);

		struct ViewDef { const char* id; const char* label; };
		static const ViewDef kViews[] = {
			{ "timeline",       N_("Timeline") },
			{ "xsheet",         N_("Xsheet") },
			{ "node_view",      N_("Node View") },
			{ "pal_edit",       N_("Colour") },
			{ "tool_options",   N_("Tool Properties") },
			{ "children",       N_("Library") },
			{ "toolbox",        N_("Tools") },
			{ "layers",         N_("Layers") },
			{ "groups",         N_("Sets") },
			{ "params",         N_("Parameters") },
			{ "value_graph",    N_("Value Graph") },
			{ "curves",         N_("Curves") },
			{ "soundwave",      N_("Sound Wave") },
			{ "navigator",      N_("Navigator") },
			{ "keyframes",      N_("Keyframes") },
			{ "history",        N_("History") },
			{ "info",           N_("Info") },
			{ "python_console", N_("Script Editor") }
		};
		for (size_t i = 0; i < sizeof(kViews) / sizeof(kViews[0]); ++i) {
			const synfig::String view_id(kViews[i].id);
			Gtk::Button *item = manage(new Gtk::Button(_(kViews[i].label)));
			item->set_relief(Gtk::RELIEF_NONE);
			item->set_halign(Gtk::ALIGN_FILL);
			if (Gtk::Widget *child = item->get_child())
				child->set_halign(Gtk::ALIGN_START);
			item->signal_clicked().connect([this, view_id]() {
				add_view_popover_->popdown();
				if (!App::dock_manager) return;
				try {
					Dockable& d = App::dock_manager->find_dockable(view_id);
					if (d.get_parent() != this)
						this->add(d);
					d.present();
				} catch (...) {}
			});
			vbox->pack_start(*item, false, false, 0);
		}
		sw->add(*vbox);
		sw->show_all();
		add_view_popover_->add(*sw);
	}
	add_view_btn_->set_popover(*add_view_popover_);
	add_view_btn_->show();

	action_box_->pack_start(*dock_area, false, false, 0);
	action_box_->pack_start(*add_view_btn_, false, false, 0);
	action_box_->show();
	set_action_widget(action_box_, Gtk::PACK_END);
}

DockBook::~DockBook()
{
	deleting_=true;
	clear();
	DockManager::containers_to_remove_.erase(this);
}

void
DockBook::clear()
{
	// here the point: get_n_pages is fails because this is not notebook type
	// i didn't know why this happens, possibly because clear() is called from destructor
	// and 'this' is already deleted. Or, this function maybe never work right.
	// So here quick-hack again. Btw, as you can see from commented code later newly created 
	// dockbook is works fine, so this situation is required more detailed investigation.
	if (!GTK_IS_NOTEBOOK (this)) return; // because we always fail if 'this' is not notebook

	/*Gtk::Notebook note;
	int x = note.get_n_pages();

	DockBook db;
	x = db.get_n_pages();

	const Gtk::Notebook* nb = (const Gtk::Notebook*)this;*/
	//assert(GTK_IS_NOTEBOOK (nb));
	while (this->get_n_pages())
		remove(static_cast<Dockable&>(*get_nth_page(get_n_pages()-1)));
}

void
DockBook::on_drag_data_received(const Glib::RefPtr<Gdk::DragContext>& context, int, int, const Gtk::SelectionData& selection_data, guint, guint time)
{
	if ((selection_data.get_length() >= 0) && (selection_data.get_format() == 8))
	{
		Dockable& dockable(**reinterpret_cast<Dockable**>(const_cast<guint8*>(selection_data.get_data())));
		if(dockable.get_parent()!=this)
			add(dockable);
		dockable.present();
		context->drag_finish(true, false, time);
		return;
	}

	context->drag_finish(false, false, time);
}

void
DockBook::add(Dockable& dockable, int position)
{
	DockManager::remove_widget_recursive(dockable);

	if(position==-1)
		append_page(dockable, " ");
	else
		insert_page(dockable, " ", position);

	refresh_tab(&dockable);

	dockable.signal_icon_changed().connect(
		sigc::bind(
			sigc::mem_fun(
				*this,
				&DockBook::refresh_tab
			),
			&dockable
		)
	);

	dockable.show();

	signal_changed_();
}

void
DockBook::refresh_tab(Dockable* dockable)
{
	Gtk::Widget* label(dockable->create_tab_label());

	label->signal_button_press_event().connect(
		sigc::bind(
			sigc::mem_fun(
				*this,
				&DockBook::tab_button_pressed
			),
			dockable
		)
	);

	set_tab_label(*dockable, *label);
	label->show();
}


void
DockBook::remove(Dockable& dockable)
{
	dockable.hide();
	remove_page(dockable);

	if(!deleting_)
	{
		signal_changed_();

		if(get_n_pages()==0)
			signal_empty()();
	}
}

void
DockBook::present()
{
	show();
	if (Gtk::Window *window = dynamic_cast<Gtk::Window*>(get_toplevel()))
		window->present();
}

synfig::String
DockBook::get_local_contents()const
{
	synfig::String ret;

	for(int i(0);i!=const_cast<DockBook*>(this)->get_n_pages();i++)
	{
		Dockable& dockable(static_cast<Dockable&>(*const_cast<DockBook*>(this)->get_nth_page(i)));

		if(i)
			ret+=", ";
		ret+=dockable.get_local_name();
	}

	return ret;
}

synfig::String
DockBook::get_contents()const
{
	synfig::String ret;

	for(int i(0);i!=const_cast<DockBook*>(this)->get_n_pages();i++)
	{
		Dockable& dockable(static_cast<Dockable&>(*const_cast<DockBook*>(this)->get_nth_page(i)));

		if(i)
			ret+=' ';
		ret+=dockable.get_name();
	}

	return ret;
}

void
DockBook::set_contents(const synfig::String& x)
{
	synfig::String str(x);
	while(!str.empty())
	{
		synfig::String::size_type separator=str.find_first_of(' ');
		synfig::String dock;
		if(separator==synfig::String::npos)
		{
			dock=str;
			str.clear();
		}
		else
		{
			dock=String(str.begin(),str.begin()+separator);
			str=String(str.begin()+separator+1,str.end());
		}

		try
		{
			add(App::dock_manager->find_dockable(dock));
		}catch(...) { }
	}
}

bool
DockBook::tab_button_pressed(GdkEventButton* event, Dockable* dockable)
{
	SYNFIG_EXCEPTION_GUARD_BEGIN()
	CanvasView *canvas_view = dynamic_cast<CanvasView*>(dockable);

	// Handle middle mouse click event first before showing the canvas
	if (event->button == 2 && canvas_view) {
		canvas_view->close_view();
		return true;
	}

	if (canvas_view && canvas_view != App::get_selected_canvas_view())
		App::set_selected_canvas_view(canvas_view);

	if(event->button!=3)
		return false;

	Gtk::Menu *tabmenu=manage(new class Gtk::Menu());
	tabmenu->signal_hide().connect(sigc::bind(sigc::ptr_fun(&delete_widget), tabmenu));

	if (get_n_pages() > 1 || (get_parent() && get_parent()->get_children().size() > 1)) {
		Gtk::MenuItem *item = manage(new Gtk::MenuItem(_("Undock panel")));
		item->signal_activate().connect(sigc::mem_fun(*dockable, &Dockable::detach_to_pointer));
		item->show();
		tabmenu->append(*item);
	}

	Gtk::MenuItem *item = manage(new Gtk::ImageMenuItem(
		*Gtk::manage(create_image_from_icon("window-close", Gtk::ICON_SIZE_MENU)),
		_("Close")));
	item->signal_activate().connect(
		sigc::bind(sigc::ptr_fun(&DockManager::remove_widget_by_pointer_recursive), dockable) );
	item->show();
	tabmenu->append(*item);

	tabmenu->popup(event->button,gtk_get_current_event_time());

	return true;
	SYNFIG_EXCEPTION_GUARD_END_BOOL(true)
}

void
DockBook::on_switch_page(Gtk::Widget* page, guint page_num)
{
	if (page && this->page_num(*page) != -1) {
		CanvasView *canvas_view = dynamic_cast<CanvasView*>(page);
		if (canvas_view && canvas_view != App::get_selected_canvas_view())
			App::set_selected_canvas_view(canvas_view);
	}
	Notebook::on_switch_page(page, page_num);
}

void DockBook::set_dock_area_visibility(bool visible, DockBook* source)
{
	if (visible && source == this && get_n_pages() == 1)
		return;

	dock_area->set_visible(visible);
}
