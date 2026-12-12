/* === L U L L A B Y ======================================================= */
/*!	\file dialogs/dialog_ease.cpp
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

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include <gui/dialogs/dialog_ease.h>

#include <glibmm/main.h>
#include <gtkmm/grid.h>
#include <gtkmm/stylecontext.h>

#include <gui/localization.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/waypointease.h>

#endif

using namespace synfig;
using namespace studio;

void
Dialog_Ease::open(Gtk::Window& parent, etl::handle<synfigapp::CanvasInterface> canvas_interface, const std::vector<Layer::Handle>& layers, Time from, Time to)
{
	if (!canvas_interface || layers.empty())
		return;
	// Deletes itself in on_dialog_response
	Dialog_Ease* dialog = new Dialog_Ease(parent, canvas_interface, layers, from, to);
	dialog->present();
}

Dialog_Ease::Dialog_Ease(Gtk::Window& parent, etl::handle<synfigapp::CanvasInterface> canvas_interface, const std::vector<Layer::Handle>& layers, Time from, Time to):
	Gtk::Dialog(_("Set Ease"), parent, true),
	canvas_interface_(canvas_interface),
	layers_(layers),
	from_(from),
	to_(to),
	use_in_(_("Ease _in (%)"), true),
	use_out_(_("Ease _out (%)"), true)
{
	set_resizable(false);

	Gtk::Grid* grid = manage(new Gtk::Grid());
	grid->get_style_context()->add_class("dialog-main-content");
	grid->set_row_spacing(6);
	grid->set_column_spacing(12);
	grid->set_border_width(12);
	get_content_area()->pack_start(*grid, false, false, 0);

	// Starts from what the first waypoint has now
	Real ease_in = 0, ease_out = 0;
	synfigapp::WaypointEase::first_strength(layers_, from_, to_, ease_in, ease_out);

	int row = 0;
	auto add_row = [&](Gtk::CheckButton& check, Gtk::SpinButton& spin, Real value) {
		check.set_active(true);
		check.signal_toggled().connect(sigc::mem_fun(*this, &Dialog_Ease::update_sensitive));
		spin.set_range(0, 100);
		spin.set_increments(5, 20);
		spin.set_value(value * 100);
		spin.set_activates_default(true);
		spin.set_hexpand(true);
		grid->attach(check, 0, row, 1, 1);
		grid->attach(spin, 1, row, 1, 1);
		++row;
	};
	add_row(use_in_, in_, ease_in);
	add_row(use_out_, out_, ease_out);

	add_button(_("_Cancel"), Gtk::RESPONSE_CANCEL);
	add_button(_("_Apply"), Gtk::RESPONSE_OK);
	set_default_response(Gtk::RESPONSE_OK);

	signal_response().connect(sigc::mem_fun(*this, &Dialog_Ease::on_dialog_response));
	get_content_area()->show_all();
}

void
Dialog_Ease::update_sensitive()
{
	in_.set_sensitive(use_in_.get_active());
	out_.set_sensitive(use_out_.get_active());
	set_response_sensitive(Gtk::RESPONSE_OK, use_in_.get_active() || use_out_.get_active());
}

void
Dialog_Ease::on_dialog_response(int response)
{
	if (response == Gtk::RESPONSE_OK && (use_in_.get_active() || use_out_.get_active())) {
		const synfigapp::WaypointEase::Side side =
			!use_out_.get_active() ? synfigapp::WaypointEase::EASE_IN :
			!use_in_.get_active()  ? synfigapp::WaypointEase::EASE_OUT :
			                         synfigapp::WaypointEase::EASE_BOTH;
		in_.update();
		out_.update();
		synfigapp::WaypointEase::apply_strength(canvas_interface_, layers_, in_.get_value() / 100, out_.get_value() / 100, from_, to_, side);
	}
	hide();
	// Not from inside our own signal handler
	Glib::signal_idle().connect_once([this]() { delete this; });
}
