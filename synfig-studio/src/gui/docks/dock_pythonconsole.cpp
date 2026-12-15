/* === L U L L A B Y ======================================================= */
/*!	\file docks/dock_pythonconsole.cpp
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

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "dock_pythonconsole.h"

#include <gdk/gdkkeysyms.h>
#include <gtkmm/filechooserdialog.h>
#include <gtkmm/filefilter.h>
#include <gtkmm/stylecontext.h>

#include <gui/app.h>
#include <gui/localization.h>
#include <gui/mainwindow.h>
#include <synfigapp/python_engine.h>

#endif

using namespace synfig;
using namespace synfigapp;
using namespace studio;

Dock_PythonConsole::Dock_PythonConsole():
	Dockable("python_console", _("Python Console"), "type_string_icon"),
	root_box_(Gtk::ORIENTATION_VERTICAL, 4),
	toolbar_(Gtk::ORIENTATION_HORIZONTAL, 4),
	paned_(Gtk::ORIENTATION_VERTICAL)
{
	set_name("python_console_panel");
	set_use_scrolled(false);
	get_style_context()->add_class("synfigstudio-efficient-workspace");

	toolbar_.set_margin_start(4);
	toolbar_.set_margin_end(4);
	toolbar_.set_margin_top(2);

	btn_run_.set_label(_("Run"));
	btn_run_.set_tooltip_text(_("Run code (Ctrl+Enter)"));
	btn_run_.signal_clicked().connect(sigc::mem_fun(*this, &Dock_PythonConsole::run_input));

	btn_debug_.set_label(_("Debug"));
	btn_debug_.set_tooltip_text(_("Run script under Script Debugger with line breakpoints"));
	btn_debug_.signal_clicked().connect(sigc::mem_fun(*this, &Dock_PythonConsole::debug_input));

	lbl_bp_.set_label(_("Breakpoints:"));
	entry_breakpoints_.set_placeholder_text("1,3");
	entry_breakpoints_.set_width_chars(7);
	entry_breakpoints_.set_tooltip_text(_("Comma-separated line numbers for breakpoints"));

	btn_run_file_.set_label(_("Run File..."));
	btn_run_file_.set_tooltip_text(_("Run a Python script file against the open scene"));
	btn_run_file_.signal_clicked().connect(sigc::mem_fun(*this, &Dock_PythonConsole::run_script_file));

	btn_msg_log_.set_label(_("Message Log"));
	btn_msg_log_.set_tooltip_text(_("Show Lullaby Message Log entries"));
	btn_msg_log_.signal_clicked().connect(sigc::mem_fun(*this, &Dock_PythonConsole::show_message_log));

	btn_clear_.set_label(_("Clear"));
	btn_clear_.set_tooltip_text(_("Clear console output"));
	btn_clear_.signal_clicked().connect(sigc::mem_fun(*this, &Dock_PythonConsole::clear_output));

	btn_reset_.set_label(_("Reset"));
	btn_reset_.set_tooltip_text(_("Reset console variables"));
	btn_reset_.signal_clicked().connect(sigc::mem_fun(*this, &Dock_PythonConsole::reset_interpreter_namespace));

	toolbar_.pack_start(btn_run_, Gtk::PACK_SHRINK);
	toolbar_.pack_start(btn_debug_, Gtk::PACK_SHRINK);
	toolbar_.pack_start(lbl_bp_, Gtk::PACK_SHRINK);
	toolbar_.pack_start(entry_breakpoints_, Gtk::PACK_SHRINK);
	toolbar_.pack_start(btn_run_file_, Gtk::PACK_SHRINK);
	toolbar_.pack_start(btn_msg_log_, Gtk::PACK_SHRINK);
	toolbar_.pack_start(btn_clear_, Gtk::PACK_SHRINK);
	toolbar_.pack_start(btn_reset_, Gtk::PACK_SHRINK);
	root_box_.pack_start(toolbar_, Gtk::PACK_SHRINK);

	// Output area
	out_view_.set_editable(false);
	out_view_.set_cursor_visible(false);
	out_view_.set_monospace(true);
	out_view_.set_wrap_mode(Gtk::WRAP_WORD_CHAR);
	out_view_.set_left_margin(6);
	out_view_.set_right_margin(6);

	auto out_buf = out_view_.get_buffer();
	tag_code_ = out_buf->create_tag("py_code");
	tag_code_->property_foreground() = "#73A7B3";
	tag_error_ = out_buf->create_tag("py_error");
	tag_error_->property_foreground() = "#E06C75";

	out_scroll_.set_policy(Gtk::POLICY_AUTOMATIC, Gtk::POLICY_AUTOMATIC);
	out_scroll_.add(out_view_);

	// Input area
	in_view_.set_monospace(true);
	in_view_.set_wrap_mode(Gtk::WRAP_WORD_CHAR);
	in_view_.set_left_margin(6);
	in_view_.set_right_margin(6);
	in_view_.signal_key_press_event().connect(sigc::mem_fun(*this, &Dock_PythonConsole::on_input_key_press), false);

	in_scroll_.set_policy(Gtk::POLICY_AUTOMATIC, Gtk::POLICY_AUTOMATIC);
	in_scroll_.set_size_request(-1, 64);
	in_scroll_.add(in_view_);

	paned_.pack1(out_scroll_, true, false);
	paned_.pack2(in_scroll_, false, false);
	paned_.set_position(180);
	root_box_.pack_start(paned_, Gtk::PACK_EXPAND_WIDGET);

	auto& py = PythonEngine::instance();
	append_output(
		"Lullaby Python " + py.python_version() + " — `lullaby` module ready (try: lullaby.active_scene())\n",
		tag_code_);

	root_box_.show_all();
	add(root_box_);
}

void
Dock_PythonConsole::append_output(const std::string& text, const Glib::RefPtr<Gtk::TextTag>& tag)
{
	if (text.empty())
		return;
	auto buf = out_view_.get_buffer();
	auto end = buf->end();
	if (tag)
		buf->insert_with_tag(end, text, tag);
	else
		buf->insert(end, text);
	auto mark = buf->create_mark(buf->end());
	out_view_.scroll_to(mark);
	buf->delete_mark(mark);
}

void
Dock_PythonConsole::run_input()
{
	auto in_buf = in_view_.get_buffer();
	const std::string code = in_buf->get_text().raw();
	if (code.find_first_not_of(" \t\r\n") == std::string::npos)
		return;

	history_.push_back(code);
	history_index_ = static_cast<int>(history_.size());
	in_buf->set_text("");

	append_output(">>> " + code + (code.back() == '\n' ? "" : "\n"), tag_code_);
	const PythonExecResult res = PythonEngine::instance().exec_console(code);
	if (!res.stdout_text.empty())
		append_output(res.stdout_text);
	if (!res.stderr_text.empty())
		append_output(res.stderr_text + (res.stderr_text.back() == '\n' ? "" : "\n"), tag_error_);
}

void
Dock_PythonConsole::debug_input()
{
	auto in_buf = in_view_.get_buffer();
	const std::string code = in_buf->get_text().raw();
	if (code.find_first_not_of(" \t\r\n") == std::string::npos)
		return;

	std::vector<int> bps;
	const std::string bp_text = entry_breakpoints_.get_text().raw();
	size_t pos = 0;
	while (pos < bp_text.size()) {
		size_t comma = bp_text.find(',', pos);
		if (comma == std::string::npos) comma = bp_text.size();
		const int ln = std::atoi(bp_text.substr(pos, comma - pos).c_str());
		if (ln > 0) bps.push_back(ln);
		pos = comma + 1;
	}

	append_output(">>> [debug]\n", tag_code_);
	const PythonDebugResult res = PythonEngine::instance().debug_exec(code, bps);
	if (!res.trace_log.empty())
		append_output(res.trace_log, tag_code_);
	if (!res.stdout_text.empty())
		append_output(res.stdout_text);
	if (!res.stderr_text.empty())
		append_output(res.stderr_text + (res.stderr_text.back() == '\n' ? "" : "\n"), tag_error_);
}

void
Dock_PythonConsole::show_message_log()
{
	const auto& log = PythonEngine::instance().message_log();
	append_output("--- Message Log ---\n", tag_code_);
	if (log.empty()) {
		append_output("(empty)\n");
		return;
	}
	for (size_t i = 0; i < log.size(); ++i)
		append_output(log[i] + "\n");
}

void
Dock_PythonConsole::run_script_file()
{
	Gtk::FileChooserDialog fc(_("Run Python Script"), Gtk::FILE_CHOOSER_ACTION_OPEN);
	if (App::main_window)
		fc.set_transient_for(*App::main_window);
	fc.add_button(_("_Cancel"), Gtk::RESPONSE_CANCEL);
	fc.add_button(_("_Run"), Gtk::RESPONSE_OK);

	auto filter = Gtk::FileFilter::create();
	filter->set_name(_("Python scripts (*.py)"));
	filter->add_pattern("*.py");
	fc.add_filter(filter);

	if (fc.run() != Gtk::RESPONSE_OK)
		return;

	const std::string path = fc.get_filename();
	append_output(">>> [file] " + path + "\n", tag_code_);
	const PythonExecResult res = PythonEngine::instance().exec_file(path);
	if (!res.stdout_text.empty())
		append_output(res.stdout_text);
	if (!res.stderr_text.empty())
		append_output(res.stderr_text + (res.stderr_text.back() == '\n' ? "" : "\n"), tag_error_);
}

void
Dock_PythonConsole::clear_output()
{
	out_view_.get_buffer()->set_text("");
}

void
Dock_PythonConsole::reset_interpreter_namespace()
{
	PythonEngine::instance().reset_console_namespace();
	append_output("--- namespace reset ---\n", tag_code_);
}

bool
Dock_PythonConsole::on_input_key_press(GdkEventKey* ev)
{
	const bool ctrl = (ev->state & (Gdk::CONTROL_MASK | Gdk::META_MASK)) != 0;
	const bool shift = (ev->state & Gdk::SHIFT_MASK) != 0;

	if ((ev->keyval == GDK_KEY_Return || ev->keyval == GDK_KEY_KP_Enter)) {
		const std::string text = in_view_.get_buffer()->get_text().raw();
		const bool single_line = (text.find('\n') == std::string::npos);
		const bool ends_block = !text.empty() && text.back() == ':';
		if (ctrl || (!shift && single_line && !ends_block)) {
			run_input();
			return true;
		}
	}

	// Up / Down history when single-line or Ctrl+Up/Down
	if (ctrl && ev->keyval == GDK_KEY_Up && !history_.empty()) {
		if (history_index_ > 0)
			--history_index_;
		in_view_.get_buffer()->set_text(history_[static_cast<size_t>(history_index_)]);
		return true;
	}
	if (ctrl && ev->keyval == GDK_KEY_Down && !history_.empty()) {
		if (history_index_ + 1 < static_cast<int>(history_.size())) {
			++history_index_;
			in_view_.get_buffer()->set_text(history_[static_cast<size_t>(history_index_)]);
		} else {
			history_index_ = static_cast<int>(history_.size());
			in_view_.get_buffer()->set_text("");
		}
		return true;
	}

	return false;
}
