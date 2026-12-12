/* === L U L L A B Y ======================================================= */
/*!	\file dialogs/dialog_frames.cpp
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


#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include <gui/dialogs/dialog_frames.h>

#include <cmath>

#include <glibmm/main.h>
#include <gtkmm/grid.h>
#include <gtkmm/label.h>
#include <gtkmm/stylecontext.h>

#include <gui/localization.h>

#include <synfig/canvas.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/frames.h>
#include <synfigapp/waypointease.h>

#endif

using namespace synfig;
using namespace studio;

namespace {
enum Where { BEFORE_CURRENT, AFTER_CURRENT, AT_START, AT_END };
}

void
Dialog_Frames::open(Gtk::Window& parent, etl::handle<synfigapp::CanvasInterface> canvas_interface, Mode mode, const std::vector<Layer::Handle>& layers, Time range_from, Time range_to)
{
	if (!canvas_interface)
		return;
	// Deletes itself in on_dialog_response
	Dialog_Frames* dialog = new Dialog_Frames(parent, canvas_interface, mode);
	dialog->layers_ = layers;
	dialog->range_from_ = range_from;
	dialog->range_to_ = range_to;
	if (mode == STEPS) {
		const float fps = canvas_interface->get_canvas()->rend_desc().get_frame_rate();
		if (range_from != Time::begin())
			dialog->from_.set_value(std::round(range_from * fps));
		if (range_to != Time::end())
			dialog->to_.set_value(std::round(range_to * fps));
	}
	dialog->present();
}

Dialog_Frames::Dialog_Frames(Gtk::Window& parent, etl::handle<synfigapp::CanvasInterface> canvas_interface, Mode mode):
	Gtk::Dialog(mode == INSERT ? _("Insert Frames") : mode == REMOVE ? _("Remove Frames") : _("Steps On"), parent, true),
	canvas_interface_(canvas_interface),
	mode_(mode)
{
	const RendDesc& rend_desc = canvas_interface_->get_canvas()->rend_desc();
	const float fps = rend_desc.get_frame_rate();
	first_frame_ = (int)std::round(rend_desc.get_time_start() * fps);
	last_frame_ = (int)std::round(rend_desc.get_time_end() * fps);
	current_frame_ = (int)std::round(canvas_interface_->get_time() * fps);

	set_resizable(false);

	Gtk::Grid* grid = manage(new Gtk::Grid());
	grid->get_style_context()->add_class("dialog-main-content");
	grid->set_row_spacing(6);
	grid->set_column_spacing(12);
	grid->set_border_width(12);
	get_content_area()->pack_start(*grid, false, false, 0);

	int row = 0;
	auto add_row = [&](const Glib::ustring& text, Gtk::Widget& widget) {
		Gtk::Label* label = manage(new Gtk::Label(text, true));
		label->set_halign(Gtk::ALIGN_START);
		label->set_mnemonic_widget(widget);
		widget.set_hexpand(true);
		grid->attach(*label, 0, row, 1, 1);
		grid->attach(widget, 1, row, 1, 1);
		++row;
	};

	count_.set_range(1, 100000);
	count_.set_increments(1, 10);
	count_.set_value(mode_ == STEPS ? 2 : 1);
	count_.set_activates_default(true);
	add_row(mode_ == STEPS ? _("_Frames per step") : _("_Frames"), count_);

	if (mode_ == INSERT) {
		where_.append(_("Before the current frame"));
		where_.append(_("After the current frame"));
		where_.append(_("At the start of the scene"));
		where_.append(_("At the end of the scene"));
		where_.set_active(BEFORE_CURRENT);
		add_row(_("_Where"), where_);
	} else if (mode_ == REMOVE) {
		from_.set_range(first_frame_, std::max(first_frame_, last_frame_ - 1));
		from_.set_increments(1, 10);
		from_.set_value(current_frame_);
		from_.set_activates_default(true);
		add_row(_("F_rom frame"), from_);
	}

	add_button(_("_Cancel"), Gtk::RESPONSE_CANCEL);
	add_button(mode_ == INSERT ? _("_Insert") : mode_ == REMOVE ? _("_Remove") : _("_Apply"), Gtk::RESPONSE_OK);
	set_default_response(Gtk::RESPONSE_OK);

	if (mode_ == STEPS) {
		from_.set_range(first_frame_, last_frame_);
		from_.set_increments(1, 10);
		to_.set_range(first_frame_, last_frame_);
		to_.set_increments(1, 10);
		// Starts with the playback range when it is on, else the whole scene
		from_.set_value(first_frame_);
		to_.set_value(last_frame_);
		add_row(_("F_rom frame"), from_);
		add_row(_("_To frame"), to_);
	}

	signal_response().connect(sigc::mem_fun(*this, &Dialog_Frames::on_dialog_response));
	get_content_area()->show_all();
}

void
Dialog_Frames::on_dialog_response(int response)
{
	if (response == Gtk::RESPONSE_OK) {
		const int count = count_.get_value_as_int();
		if (mode_ == INSERT) {
			int frame = current_frame_;
			switch (where_.get_active_row_number()) {
			case AFTER_CURRENT: frame = current_frame_ + 1; break;
			case AT_START:      frame = first_frame_; break;
			case AT_END:        frame = last_frame_ + 1; break;
			default: break;
			}
			synfigapp::Frames::insert(canvas_interface_, frame, count);
		} else if (mode_ == STEPS) {
			const float fps = canvas_interface_->get_canvas()->rend_desc().get_frame_rate();
			synfigapp::WaypointEase::steps_on(canvas_interface_, layers_, count, Time(from_.get_value_as_int()) / fps, Time(to_.get_value_as_int()) / fps);
		} else {
			synfigapp::Frames::remove(canvas_interface_, from_.get_value_as_int(), count);
		}
	}
	hide();
	// Not from inside our own signal handler
	Glib::signal_idle().connect_once([this]() { delete this; });
}
