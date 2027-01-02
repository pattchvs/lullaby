/* === L U L L A B Y ======================================================= */
/*!	\file dialogs/dialog_ease.h
**	\brief Set Ease dialog: ease-in and ease-out of many waypoints.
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

#ifndef __SYNFIG_STUDIO_DIALOG_EASE_H
#define __SYNFIG_STUDIO_DIALOG_EASE_H

#include <gtkmm/checkbutton.h>
#include <gtkmm/dialog.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/spinbutton.h>

#include <vector>

#include <synfig/handle.h>
#include <synfig/layer.h>
#include <synfig/time.h>

namespace synfigapp { class CanvasInterface; }

namespace studio {

/*!	Asks for the strength of the ease-in and of the ease-out, then sets them on
**	every waypoint of the selected layers as one undo step. Opens without
**	blocking (no Dialog::run) and deletes itself when closed.
*/
class Dialog_Ease : public Gtk::Dialog
{
public:
	//! Show the dialog for the waypoints of \a layers between \a from and \a to
	static void open(Gtk::Window& parent, etl::handle<synfigapp::CanvasInterface> canvas_interface, const std::vector<synfig::Layer::Handle>& layers, synfig::Time from, synfig::Time to);

private:
	Dialog_Ease(Gtk::Window& parent, etl::handle<synfigapp::CanvasInterface> canvas_interface, const std::vector<synfig::Layer::Handle>& layers, synfig::Time from, synfig::Time to);

	void update_sensitive();
	void on_dialog_response(int response);
	//! The curve of the ease between two keys, like the Set Ease dialog of Harmony
	bool on_curve_draw(const Cairo::RefPtr<Cairo::Context>& cr);
	void apply();

	etl::handle<synfigapp::CanvasInterface> canvas_interface_;
	std::vector<synfig::Layer::Handle> layers_;
	synfig::Time from_, to_;
	Gtk::CheckButton use_in_, use_out_;
	Gtk::SpinButton in_, out_;
	Gtk::DrawingArea curve_;
};

}; // END of namespace studio

#endif
