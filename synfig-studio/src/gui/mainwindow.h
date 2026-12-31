/* === S Y N F I G ========================================================= */
/*!	\file mainwindow.h
**	\brief MainWindow
**
**	\legal
**	......... ... 2013 Ivan Mahonin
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

/* === S T A R T =========================================================== */

#ifndef __SYNFIG_STUDIO_MAINWINDOW_H
#define __SYNFIG_STUDIO_MAINWINDOW_H

/* === H E A D E R S ======================================================= */

#include <functional>
#include <gtkmm/actiongroup.h>
#include <gtkmm/applicationwindow.h>
#include <gtkmm/box.h>
#include <gtkmm/label.h>
#include <gtkmm/revealer.h>
#include <map>
#include <string>

#include <synfig/filesystem_path.h>
#include <synfig/string.h>

/* === M A C R O S ========================================================= */

/* === T Y P E D E F S ===================================================== */

/* === C L A S S E S & S T R U C T S ======================================= */

namespace Gtk { class Stack; }

namespace studio {
	class Dockable;
	class DockBook;
	class WorkspaceHandler;
	class Mesa;

	class MainWindow: public Gtk::ApplicationWindow
	{
	private:
		Gtk::Bin *bin_;
		DockBook *main_dock_book_;
		//! Stage row of the Pérola design: stage | side panel | rail. The layout places it
		//! where "[mainnotebook]" is written, so the bottom panels span the whole width.
		Gtk::Box *stage_row_;
		class ExportPanel* export_panel_ = nullptr;
		class WelcomeScreen* welcome_ = nullptr;
		Gtk::Stack* root_stack_ = nullptr;
		void update_welcome();
		//! Bottom section: tools, transport and the time views ("[mesa|...]" in layouts)
		Mesa *mesa_;
		//! Side panel: a title, a close button and a book (no tabs) of the panel shown
		Gtk::Box *side_panel_;
		Gtk::Widget *side_head_;
		Gtk::Label *side_title_;
		sigc::connection side_title_connection_; //!< follows the name of the panel shown, e.g. the tool
		void follow_side_title(Dockable& dockable);
		DockBook *side_book_;
		std::map<std::string, Gtk::Widget*> rail_buttons_;
		std::vector<Gtk::Widget*> rail_pills_, rail_btns_;
		Gtk::Box* rail_box_ = nullptr;
		std::function<void(int)> apply_width_;
		sigc::signal<void, bool> signal_wide_panel_;
		sigc::signal<void, const std::string&> signal_mode_changed_;
		Gtk::Widget* top_bar_ = nullptr;
		Gtk::Widget* palette_column_ = nullptr;
		bool drawing_focus_ = false;
		std::string mode_before_drawing_;
		bool asked_for_tool_options_ = false;
	public:
		//! The mode of the top bar ("drawing", "animation", "rig"...)
		std::string mode_;
		//! Open the Tool Options panel, also where tools don't open it themselves (Rig)
		void present_tool_options();
	private:
		void sync_rail_buttons();
		Glib::RefPtr<Gtk::ActionGroup> window_action_group;

		//! Constructor Helper - Initializes all of the menus
		void init_menus();

		//! Mandatory for constructing custom widgets from GTKBuilder files
		void register_custom_widget_types();

		static void show_dialog_input();
		void on_recent_files_changed();
		void on_custom_workspaces_changed();
		void on_dockable_registered(Dockable* dockable);
		void on_dockable_unregistered(Dockable* dockable);
		void toggle_show_menubar();
		void toggle_show_toolbar();

		static void save_all();

		guint save_workspace_merge_id;
		guint custom_workspaces_merge_id;

		void add_custom_workspace_menu_item_handlers();
		void remove_custom_workspace_menu_item_handlers();

		static std::unique_ptr<studio::WorkspaceHandler> workspaces;
		static const std::vector<std::string> get_workspaces();

		void save_custom_workspace();
		static void edit_custom_workspace_list();

	protected:
		virtual bool on_key_press_event(GdkEventKey *key_event);

	public:
		MainWindow(const Glib::RefPtr<Gtk::Application>& application);
		virtual ~MainWindow();

		Gtk::Bin& root() { return *bin_; }
		const Gtk::Bin& root() const { return *bin_; }

		DockBook& main_dock_book() { return *main_dock_book_; }
		Gtk::Box& stage_row() { return *stage_row_; }
		Mesa& mesa() { return *mesa_; }
		DockBook& side_book() { return *side_book_; }
		//! Shows a panel (dock name) in the side panel beside the stage
		void show_side_panel(Dockable& dockable);
		void hide_side_panel();
		//! The Export panel (screen 07) on the right, from the top bar's Export
		void show_export_panel(bool show);
		bool export_open() const;
		//! The welcome screen (01) in place of the work area
		void show_welcome(bool show);
		//! Opens a screen (a mode, the Xsheet, Export) or a theme, from What's New
		void go_to(const std::string& where);
		//! Drawing mode: only the stage, the colours and the drawing bar (Tab toggles it)
		void set_drawing_focus(bool on);
		bool get_drawing_focus() const { return drawing_focus_; }
		void apply_drawing_focus_to_stage();
		void leave_drawing_focus();
		//! The Xsheet stands beside the stage (true) or not: the stage shows its compact toggles
		sigc::signal<void, bool>& signal_wide_panel() { return signal_wide_panel_; }
		//! The mode of the top bar changed ("drawing", "animation", "rig"...)
		sigc::signal<void, const std::string&>& signal_mode_changed() { return signal_mode_changed_; }
		bool side_panel_shows(const std::string& dock_name) const;
		const DockBook& main_dock_book() const { return *main_dock_book_; }

		static void set_workspace_default();
		static void set_workspace_hand_drawn();
		static void set_workspace_compositing();
		static void set_workspace_animating();
		static void set_workspace_scripting();
		static void set_workspace_rig();
		//! Opens a stage popover (camera, particles, sound, library, guides, onion, view,
		//! morph, workspace...) of the current scene beside \a anchor, or over the stage
		static bool show_stage_popover(const std::string& id, Gtk::Widget* anchor = nullptr);
		static void set_workspace_sound();
		static void sync_left_toolbar_state(const std::string &state_name);
		static void set_workspace_from_template(const std::string &tpl);
		static void set_workspace_from_name(const std::string &name);
		static void load_custom_workspaces();
		static void save_custom_workspaces();
		static WorkspaceHandler* get_workspace_handler() { return workspaces.get(); }

		static sigc::signal<void>& signal_custom_workspaces_changed();

		static void make_short_filenames(
			const std::vector<synfig::filesystem::Path>& fullnames,
			std::vector<synfig::String>& shortnames );
	};
}; // END of namespace studio

/* === E N D =============================================================== */

#endif
