/* === L U L L A B Y ======================================================= */
/*!	\file dialogs/dialog_retime.cpp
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

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include <cstdlib>

#include <gui/dialogs/dialog_retime.h>

#include <glibmm/main.h>
#include <gtkmm/grid.h>
#include <gtkmm/stylecontext.h>

#include <gui/localization.h>

#include <synfig/general.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/retime.h>

#endif

using namespace synfig;
using namespace studio;

void
Dialog_Retime::open(Gtk::Window& parent, etl::handle<synfigapp::CanvasInterface> canvas_interface, const std::vector<Layer::Handle>& layers, int from, int to, const DoneSlot& done)
{
	if (!canvas_interface || layers.empty())
		return;
	// Deletes itself in on_dialog_response
	(new Dialog_Retime(parent, canvas_interface, layers, from, to, done))->present();
}

Dialog_Retime::Dialog_Retime(Gtk::Window& parent, etl::handle<synfigapp::CanvasInterface> canvas_interface, const std::vector<Layer::Handle>& layers, int from, int to, const DoneSlot& done):
	Gtk::Dialog(_("Retime"), parent, true),
	canvas_interface_(canvas_interface),
	layers_(layers),
	done_(done)
{
	set_resizable(false);

	Gtk::Grid* grid = manage(new Gtk::Grid());
	grid->get_style_context()->add_class("dialog-main-content");
	grid->set_row_spacing(6);
	grid->set_column_spacing(12);
	grid->set_border_width(12);
	get_content_area()->pack_start(*grid, false, false, 0);

	int row = 0;
	auto add_row = [&](const Glib::ustring& text, Gtk::SpinButton& first, Gtk::SpinButton& last) {
		Gtk::Label* label = manage(new Gtk::Label(text, true));
		label->set_halign(Gtk::ALIGN_START);
		label->set_mnemonic_widget(first);
		grid->attach(*label, 0, row, 1, 1);
		int value = from, column = 1;
		for (Gtk::SpinButton* spin : { &first, &last }) {
			spin->set_range(-100000, 100000);
			spin->set_increments(1, 10);
			spin->set_value(value);
			spin->set_activates_default(true);
			// While typing too: the value itself changes only when the field is left
			spin->signal_changed().connect(sigc::mem_fun(*this, &Dialog_Retime::refresh));
			grid->attach(*spin, column, row, 1, 1);
			value = to;
			column += 2;
		}
		grid->attach(*manage(new Gtk::Label(_("to"))), 2, row, 1, 1);
		++row;
	};

	add_button(_("_Cancel"), Gtk::RESPONSE_CANCEL);
	add_button(_("_Apply"), Gtk::RESPONSE_OK);
	set_default_response(Gtk::RESPONSE_OK);

	add_row(_("_Play the frames"), source_from_, source_to_);
	add_row(_("_In the scene, from frame"), from_, to_);
	Gtk::Label* speed = manage(new Gtk::Label(_("Speed")));
	speed->set_halign(Gtk::ALIGN_START);
	grid->attach(*speed, 0, row, 1, 1);
	speed_.set_halign(Gtk::ALIGN_START);
	grid->attach(speed_, 1, row, 3, 1);
	refresh();

	signal_response().connect(sigc::mem_fun(*this, &Dialog_Retime::on_dialog_response));
	get_content_area()->show_all();
}

void
Dialog_Retime::refresh()
{
	const auto shown = [](const Gtk::SpinButton& spin) { return std::atoi(spin.get_text().c_str()); };
	const int length = shown(to_) - shown(from_);
	const int source_length = shown(source_to_) - shown(source_from_);
	speed_.set_text(length > 0 ? strprintf("%.0f%%", 100.0 * source_length / length) : String("-"));
	set_response_sensitive(Gtk::RESPONSE_OK, length > 0);
}

void
Dialog_Retime::on_dialog_response(int response)
{
	hide();
	if (response == Gtk::RESPONSE_OK) {
		// A number may still be only typed
		for (Gtk::SpinButton* spin : { &source_from_, &source_to_, &from_, &to_ })
			spin->update();
		const Layer::Handle group = synfigapp::Retime::apply(canvas_interface_, layers_,
			from_.get_value_as_int(), to_.get_value_as_int(), source_from_.get_value_as_int(), source_to_.get_value_as_int());
		if (group && done_)
			done_(group);
	}
	// Not from inside our own signal handler
	Glib::signal_idle().connect_once([this]() { delete this; });
}
