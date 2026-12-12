/* === L U L L A B Y ======================================================= */
/*!	\file dialogs/dialog_expression.h
**	\brief Editor of the formula of a value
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

#ifndef __SYNFIG_STUDIO_DIALOG_EXPRESSION_H
#define __SYNFIG_STUDIO_DIALOG_EXPRESSION_H

#include <gtkmm/dialog.h>
#include <gtkmm/label.h>
#include <gtkmm/menu.h>
#include <gtkmm/textview.h>

#include <synfig/valuenodes/valuenode_lullaby_expression.h>
#include <synfigapp/value_desc.h>

namespace synfigapp { class CanvasInterface; }

namespace studio {

//! Edits the formula of an expression, or creates one. Shows the result, or the mistake, while typing. Deletes itself when closed.
class Dialog_Expression : public Gtk::Dialog
{
public:
	static void open(Gtk::Window& parent, etl::handle<synfigapp::CanvasInterface> canvas_interface, const synfigapp::ValueDesc& value_desc);

private:
	Dialog_Expression(Gtk::Window& parent, etl::handle<synfigapp::CanvasInterface> canvas_interface, const synfigapp::ValueDesc& value_desc);

	synfig::String get_text() const;
	//! Put \a text at the cursor; the first argument of a function gets selected
	void insert(const synfig::String& text);
	void fill_values(Gtk::Menu& menu);
	void fill_functions(Gtk::Menu& menu);
	void refresh();
	void on_dialog_response(int response);

	etl::handle<synfigapp::CanvasInterface> canvas_interface_;
	synfigapp::ValueDesc value_desc_;
	//! The expression, or a draft to try the text of a new one
	synfig::ValueNode_LullabyExpression::Handle node_;
	bool is_distance_ = false;
	Gtk::TextView text_;
	Glib::RefPtr<Gtk::TextTag> mistake_;
	Gtk::Label result_;
};

}; // END of namespace studio

#endif
