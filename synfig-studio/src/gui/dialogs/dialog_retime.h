/* === L U L L A B Y ======================================================= */
/*!	\file dialogs/dialog_retime.h
**	\brief Dialog to change the timing of layers (T8.2)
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

#ifndef __SYNFIG_STUDIO_DIALOG_RETIME_H
#define __SYNFIG_STUDIO_DIALOG_RETIME_H

#include <functional>
#include <vector>

#include <gtkmm/dialog.h>
#include <gtkmm/label.h>
#include <gtkmm/spinbutton.h>

#include <synfig/handle.h>
#include <synfig/layer.h>

namespace synfigapp { class CanvasInterface; }

namespace studio {

//! Asks which frames of the layers play in which frames of the scene, then runs synfigapp::Retime. Deletes itself when closed.
class Dialog_Retime : public Gtk::Dialog
{
public:
	typedef std::function<void(const synfig::Layer::Handle&)> DoneSlot;

	//! Both ranges start as \a from to \a to; \a done gets the retimed group
	static void open(Gtk::Window& parent, etl::handle<synfigapp::CanvasInterface> canvas_interface, const std::vector<synfig::Layer::Handle>& layers, int from, int to, const DoneSlot& done);

private:
	Dialog_Retime(Gtk::Window& parent, etl::handle<synfigapp::CanvasInterface> canvas_interface, const std::vector<synfig::Layer::Handle>& layers, int from, int to, const DoneSlot& done);

	void refresh();
	void on_dialog_response(int response);

	etl::handle<synfigapp::CanvasInterface> canvas_interface_;
	std::vector<synfig::Layer::Handle> layers_;
	DoneSlot done_;
	Gtk::SpinButton source_from_, source_to_, from_, to_;
	Gtk::Label speed_;
};

}; // END of namespace studio

#endif
