/* === L U L L A B Y ======================================================= */
/*!	\file docks/dock_pythonconsole.h
**	\brief Interactive embedded Python Console dock panel (T2.4).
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

#ifndef __SYNFIG_STUDIO_DOCK_PYTHONCONSOLE_H
#define __SYNFIG_STUDIO_DOCK_PYTHONCONSOLE_H

#include <string>
#include <vector>

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/entry.h>
#include <gtkmm/label.h>
#include <gtkmm/paned.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/textview.h>

#include <gui/docks/dockable.h>

namespace studio {

class Dock_PythonConsole : public Dockable
{
public:
	Dock_PythonConsole();
	~Dock_PythonConsole() override = default;

private:
	Gtk::Box root_box_;
	Gtk::Box toolbar_;
	Gtk::Button btn_run_;
	Gtk::Button btn_debug_;
	Gtk::Button btn_run_file_;
	Gtk::Button btn_msg_log_;
	Gtk::Button btn_clear_;
	Gtk::Button btn_reset_;
	Gtk::Label lbl_bp_;
	Gtk::Entry entry_breakpoints_;

	Gtk::Paned paned_;
	Gtk::ScrolledWindow out_scroll_;
	Gtk::TextView out_view_;
	Gtk::ScrolledWindow in_scroll_;
	Gtk::TextView in_view_;

	Glib::RefPtr<Gtk::TextTag> tag_code_;
	Glib::RefPtr<Gtk::TextTag> tag_error_;

	std::vector<std::string> history_;
	int history_index_ = -1;

	void append_output(const std::string& text, const Glib::RefPtr<Gtk::TextTag>& tag = Glib::RefPtr<Gtk::TextTag>());
	void run_input();
	void debug_input();
	void show_message_log();
	void run_script_file();
	void clear_output();
	void reset_interpreter_namespace();
	bool on_input_key_press(GdkEventKey* ev);
};

} // namespace studio

#endif
