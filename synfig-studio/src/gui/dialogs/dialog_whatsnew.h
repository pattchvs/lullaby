/* === L U L L A B Y ======================================================= */
/*!	\file dialogs/dialog_whatsnew.h
**	\brief Window with the changes of each version (T8.16)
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

#ifndef __SYNFIG_STUDIO_DIALOG_WHATSNEW_H
#define __SYNFIG_STUDIO_DIALOG_WHATSNEW_H

#include <gtkmm/box.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/dialog.h>

namespace studio {

//! Help > What's New. Opens by itself in the first run of each version. Deletes itself when closed.
class Dialog_WhatsNew : public Gtk::Dialog
{
public:
	static void open(Gtk::Window& parent);
	//! Open it only if the news of this version were not shown yet
	static void open_if_new(Gtk::Window& parent);

private:
	explicit Dialog_WhatsNew(Gtk::Window& parent);
	~Dialog_WhatsNew();

	void fill(Gtk::Box& box);
	void on_dialog_response(int response);

	static Dialog_WhatsNew* instance_;
	Gtk::CheckButton hide_;
};

}; // END of namespace studio

#endif
