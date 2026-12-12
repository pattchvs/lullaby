/* === L U L L A B Y ======================================================= */
/*!	\file dialogs/dialog_frames.h
**	\brief Insert Frames and Remove Frames dialogs (whole scene).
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


#ifndef __SYNFIG_STUDIO_DIALOG_FRAMES_H
#define __SYNFIG_STUDIO_DIALOG_FRAMES_H

#include <gtkmm/comboboxtext.h>
#include <gtkmm/dialog.h>
#include <gtkmm/spinbutton.h>

#include <vector>

#include <synfig/handle.h>
#include <synfig/layer.h>

namespace synfigapp { class CanvasInterface; }

namespace studio {

/*!	Asks how many frames to insert or remove in every layer of the scene,
**	then runs synfigapp::Frames as one undo step. Opens without blocking
**	(no Dialog::run) and deletes itself when closed.
*/
class Dialog_Frames : public Gtk::Dialog
{
public:
	enum Mode { INSERT, REMOVE, STEPS };

	//! Show the dialog for \a canvas_interface, starting from its current frame; STEPS acts on \a layers
	static void open(Gtk::Window& parent, etl::handle<synfigapp::CanvasInterface> canvas_interface, Mode mode, const std::vector<synfig::Layer::Handle>& layers = {}, synfig::Time range_from = synfig::Time::begin(), synfig::Time range_to = synfig::Time::end());

private:
	Dialog_Frames(Gtk::Window& parent, etl::handle<synfigapp::CanvasInterface> canvas_interface, Mode mode);

	void on_dialog_response(int response);

	etl::handle<synfigapp::CanvasInterface> canvas_interface_;
	Mode mode_;
	std::vector<synfig::Layer::Handle> layers_;
	synfig::Time range_from_, range_to_;
	int current_frame_;
	int first_frame_;
	int last_frame_;
	Gtk::SpinButton count_;
	Gtk::SpinButton from_;
	Gtk::SpinButton to_;
	Gtk::ComboBoxText where_;
};

}; // END of namespace studio

#endif
