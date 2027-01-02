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
#include <gtkmm/button.h>
#include <gtkmm/grid.h>
#include <gtkmm/label.h>
#include <gtkmm/stylecontext.h>

#include <gui/localization.h>

#include <synfig/string_helper.h>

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

	// The curve on top: out of the first key on the left, into the next key on the right
	curve_.set_size_request(220, 140);
	curve_.signal_draw().connect(sigc::mem_fun(*this, &Dialog_Ease::on_curve_draw));
	grid->attach(curve_, 0, 0, 2, 1);

	int row = 1;
	auto add_row = [&](Gtk::CheckButton& check, Gtk::SpinButton& spin, Real value) {
		check.set_active(true);
		check.signal_toggled().connect(sigc::mem_fun(*this, &Dialog_Ease::update_sensitive));
		spin.set_range(0, 100);
		spin.set_increments(1, 10);
		spin.set_value(value * 100);
		spin.set_activates_default(true);
		spin.set_hexpand(true);
		spin.signal_value_changed().connect([this]() { curve_.queue_draw(); });
		grid->attach(check, 0, row, 1, 1);
		grid->attach(spin, 1, row, 1, 1);
		++row;
	};
	add_row(use_out_, out_, ease_out);
	add_row(use_in_, in_, ease_in);

	// Presets: ease out %, ease in %
	Gtk::Label* presets_label = manage(new Gtk::Label(_("Presets")));
	presets_label->set_halign(Gtk::ALIGN_START);
	grid->attach(*presets_label, 0, row++, 2, 1);
	Gtk::Grid* presets = manage(new Gtk::Grid());
	presets->set_row_spacing(4);
	presets->set_column_spacing(4);
	presets->set_column_homogeneous(true);
	const int values[9][2] = { {0, 0}, {33, 33}, {50, 50}, {66, 66}, {100, 100}, {33, 0}, {0, 33}, {100, 0}, {0, 100} };
	for (int i = 0; i < 9; ++i) {
		const int out = values[i][0], in = values[i][1];
		Gtk::Button* button = manage(new Gtk::Button(strprintf("%d / %d", out, in)));
		button->set_tooltip_text(strprintf(_("Ease out %d%%, ease in %d%%"), out, in));
		button->signal_clicked().connect([this, out, in]() {
			use_out_.set_active(true);
			use_in_.set_active(true);
			out_.set_value(out);
			in_.set_value(in);
		});
		presets->attach(*button, i % 5, i / 5, 1, 1);
	}
	grid->attach(*presets, 0, row++, 2, 1);

	add_button(_("_Close"), Gtk::RESPONSE_CANCEL);
	add_button(_("A_pply"), Gtk::RESPONSE_APPLY);
	add_button(_("_OK"), Gtk::RESPONSE_OK);
	set_default_response(Gtk::RESPONSE_OK);

	signal_response().connect(sigc::mem_fun(*this, &Dialog_Ease::on_dialog_response));
	get_content_area()->show_all();
}

void
Dialog_Ease::update_sensitive()
{
	in_.set_sensitive(use_in_.get_active());
	out_.set_sensitive(use_out_.get_active());
	const bool any = use_in_.get_active() || use_out_.get_active();
	set_response_sensitive(Gtk::RESPONSE_OK, any);
	set_response_sensitive(Gtk::RESPONSE_APPLY, any);
	curve_.queue_draw();
}

bool
Dialog_Ease::on_curve_draw(const Cairo::RefPtr<Cairo::Context>& cr)
{
	const double w = curve_.get_allocated_width(), h = curve_.get_allocated_height();
	const double m = 12.0;
	auto X = [&](double x) { return m + x * (w - 2 * m); };
	auto Y = [&](double y) { return h - m - y * (h - 2 * m); };
	const double out = use_out_.get_active() ? out_.get_value() / 100.0 : 0.0;
	const double in = use_in_.get_active() ? in_.get_value() / 100.0 : 0.0;

	cr->set_source_rgba(0.5, 0.5, 0.5, 0.35);
	cr->rectangle(X(0), Y(1), X(1) - X(0), Y(0) - Y(1));
	cr->stroke();
	// The handles, in red like Harmony
	cr->set_line_width(1.5);
	cr->set_source_rgb(0.85, 0.2, 0.2);
	cr->move_to(X(0), Y(0)); cr->line_to(X(out), Y(0)); cr->stroke();
	cr->move_to(X(1), Y(1)); cr->line_to(X(1 - in), Y(1)); cr->stroke();
	cr->arc(X(out), Y(0), 3.5, 0, 2 * 3.14159265358979); cr->fill();
	cr->arc(X(1 - in), Y(1), 3.5, 0, 2 * 3.14159265358979); cr->fill();
	// The curve
	cr->set_line_width(2.0);
	cr->set_source_rgb(0x73/255.0, 0xA7/255.0, 0xB3/255.0); // Lullaby blue
	cr->move_to(X(0), Y(0));
	cr->curve_to(X(out), Y(0), X(1 - in), Y(1), X(1), Y(1));
	cr->stroke();
	return true;
}

void
Dialog_Ease::apply()
{
	if (!use_in_.get_active() && !use_out_.get_active())
		return;
	const synfigapp::WaypointEase::Side side =
		!use_out_.get_active() ? synfigapp::WaypointEase::EASE_IN :
		!use_in_.get_active()  ? synfigapp::WaypointEase::EASE_OUT :
		                         synfigapp::WaypointEase::EASE_BOTH;
	in_.update();
	out_.update();
	synfigapp::WaypointEase::apply_strength(canvas_interface_, layers_, in_.get_value() / 100, out_.get_value() / 100, from_, to_, side);
}

void
Dialog_Ease::on_dialog_response(int response)
{
	if (response == Gtk::RESPONSE_OK || response == Gtk::RESPONSE_APPLY)
		apply();
	if (response == Gtk::RESPONSE_APPLY)
		return;
	hide();
	// Not from inside our own signal handler
	Glib::signal_idle().connect_once([this]() { delete this; });
}
