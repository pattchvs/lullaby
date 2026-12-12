/* === L U L L A B Y ======================================================= */
/*!	\file dialogs/dialog_expression.cpp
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

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include <gui/dialogs/dialog_expression.h>

#include <cmath>

#include <glibmm/main.h>
#include <gtkmm/grid.h>
#include <gtkmm/menubutton.h>
#include <gtkmm/menuitem.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/separatormenuitem.h>
#include <gtkmm/stylecontext.h>

#include <gui/app.h>
#include <gui/localization.h>

#include <synfig/canvas.h>
#include <synfig/distance.h>
#include <synfig/general.h>
#include <synfig/valuenodes/valuenode_const.h>
#include <synfig/vector.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/functions.h>

#endif

using namespace synfig;
using namespace studio;

namespace {

String
number_text(Real number)
{
	return strprintf("%.4g", number);
}

String
result_text(const ValueBase& value, Real fps)
{
	const Type& type = value.get_type();
	if (type == type_vector)
		return number_text(value.get(Vector())[0]) + ", " + number_text(value.get(Vector())[1]);
	if (type == type_angle)
		return number_text(Angle::deg(value.get(Angle())).get()) + "\u00b0";
	if (type == type_time)
		return strprintf(_("frame %s"), number_text(Real(value.get(Time()))*fps).c_str());
	if (type == type_bool)
		return value.get(bool()) ? _("on") : _("off");
	if (type == type_integer)
		return strprintf("%d", value.get(int()));
	return number_text(value.get(Real()));
}

} // END of anonymous namespace

void
Dialog_Expression::open(Gtk::Window& parent, etl::handle<synfigapp::CanvasInterface> canvas_interface, const synfigapp::ValueDesc& value_desc)
{
	if (!canvas_interface || !synfigapp::Functions::can_have_expression(value_desc))
		return;
	// Deletes itself in on_dialog_response
	(new Dialog_Expression(parent, canvas_interface, value_desc))->present();
}

Dialog_Expression::Dialog_Expression(Gtk::Window& parent, etl::handle<synfigapp::CanvasInterface> canvas_interface, const synfigapp::ValueDesc& value_desc):
	Gtk::Dialog(_("Expression"), parent, true),
	canvas_interface_(canvas_interface),
	value_desc_(value_desc),
	node_(synfigapp::Functions::get_expression(value_desc))
{
	const Time time = canvas_interface_->get_time();
	if (!node_) {
		node_ = ValueNode_LullabyExpression::create(value_desc_.get_value(time));
		if (value_desc_.is_value_node())
			node_->set_link("base", value_desc_.get_value_node());
		node_->set_parent_canvas(canvas_interface_->get_canvas());
	}

	if (value_desc_.parent_is_layer()) {
		for (const ParamDesc& param : value_desc_.get_layer()->get_param_vocab())
			if (param.get_name() == value_desc_.get_param_name())
				is_distance_ = param.get_is_distance();
	}

	set_default_size(480, 240);

	Gtk::Grid* grid = manage(new Gtk::Grid());
	grid->get_style_context()->add_class("dialog-main-content");
	grid->set_row_spacing(6);
	grid->set_column_spacing(6);
	grid->set_border_width(12);
	get_content_area()->pack_start(*grid, true, true, 0);

	text_.set_monospace(true);
	text_.set_wrap_mode(Gtk::WRAP_WORD_CHAR);
	text_.set_accepts_tab(false);
	text_.get_buffer()->set_text((*node_->get_link("expression"))(time).get(String()));
	mistake_ = text_.get_buffer()->create_tag();
	mistake_->property_underline() = Pango::UNDERLINE_ERROR;
	Gtk::ScrolledWindow* scroll = manage(new Gtk::ScrolledWindow());
	scroll->set_shadow_type(Gtk::SHADOW_IN);
	scroll->set_hexpand(true);
	scroll->set_vexpand(true);
	scroll->add(text_);
	grid->attach(*scroll, 0, 0, 2, 1);

	result_.set_halign(Gtk::ALIGN_START);
	result_.set_xalign(0);
	result_.set_line_wrap(true);
	result_.set_selectable(true);
	grid->attach(result_, 0, 1, 2, 1);

	int column = 0;
	const auto add_menu = [&](const char* label, void (Dialog_Expression::*fill)(Gtk::Menu&)) {
		Gtk::Menu* menu = manage(new Gtk::Menu());
		(this->*fill)(*menu);
		menu->show_all();
		Gtk::MenuButton* button = manage(new Gtk::MenuButton());
		button->set_label(label);
		button->set_popup(*menu);
		button->set_halign(Gtk::ALIGN_START);
		grid->attach(*button, column++, 2, 1, 1);
	};
	add_menu(_("Insert Value"), &Dialog_Expression::fill_values);
	add_menu(_("Insert Function"), &Dialog_Expression::fill_functions);

	add_button(_("_Cancel"), Gtk::RESPONSE_CANCEL);
	add_button(_("_Apply"), Gtk::RESPONSE_OK);

	text_.get_buffer()->signal_changed().connect(sigc::mem_fun(*this, &Dialog_Expression::refresh));
	signal_response().connect(sigc::mem_fun(*this, &Dialog_Expression::on_dialog_response));
	refresh();
	get_content_area()->show_all();
	text_.grab_focus();
}

String
Dialog_Expression::get_text() const
{
	return const_cast<Gtk::TextView&>(text_).get_buffer()->get_text();
}

void
Dialog_Expression::insert(const String& text)
{
	Glib::RefPtr<Gtk::TextBuffer> buffer = text_.get_buffer();
	buffer->begin_user_action();
	buffer->erase_selection();
	const int start = buffer->get_insert()->get_iter().get_offset();
	buffer->insert_at_cursor(text);
	buffer->end_user_action();
	const Glib::ustring inserted(text);
	const Glib::ustring::size_type open = inserted.find('('), close = inserted.find(')');
	if (open != Glib::ustring::npos && close > open && inserted[open + 1] != '"')
		buffer->select_range(buffer->get_iter_at_offset(start + open + 1), buffer->get_iter_at_offset(start + close));
	text_.grab_focus();
}

void
Dialog_Expression::fill_values(Gtk::Menu& menu)
{
	const auto append = [&](const String& text, const String& label) {
		Gtk::MenuItem* item = manage(new Gtk::MenuItem(label));
		item->signal_activate().connect([this, text]() { insert(text); });
		menu.append(*item);
	};
	append(node_->get_type() == type_vector ? "base.x" : "base", _("base: the value before the expression"));
	append("currentFrame", _("currentFrame: the current frame"));
	append("numFrames", _("numFrames: length of the scene in frames"));
	append("fps", _("fps: frames per second"));

	bool first = true;
	for (const ValueNode::Handle& value : canvas_interface_->get_canvas()->value_node_list()) {
		Type& type = value->get_type();
		if (!ValueNode_LullabyExpression::check_type(type) || value->is_ancestor_of(node_))
			continue;
		if (first)
			menu.append(*manage(new Gtk::SeparatorMenuItem()));
		first = false;
		const String text = "value(" + LullabyExpression::quote(value->get_id()) + ")";
		if (type == type_vector) {
			append(text + ".x", value->get_id() + " (X)");
			append(text + ".y", value->get_id() + " (Y)");
		} else {
			append(text, value->get_id());
		}
	}
}

void
Dialog_Expression::fill_functions(Gtk::Menu& menu)
{
	for (const LullabyExpression::Function& function : LullabyExpression::functions()) {
		const String text = strprintf("%s(%s)", function.name, function.arguments);
		Gtk::MenuItem* item = manage(new Gtk::MenuItem(text));
		item->signal_activate().connect([this, text]() { insert(text); });
		menu.append(*item);
	}
}

void
Dialog_Expression::refresh()
{
	const String text = get_text();
	const Time time = canvas_interface_->get_time();
	const float fps = canvas_interface_->get_canvas()->rend_desc().get_frame_rate();
	ValueBase value;
	String error;
	const bool ok = node_->try_text(text, time, value, error);
	if (ok && is_distance_ && App::distance_system != Distance::SYSTEM_UNITS) {
		// Formulas use the units of the scene, the panels may show pixels
		const RendDesc& desc = canvas_interface_->get_canvas()->rend_desc();
		const auto shown = [&](Real x) {
			Distance distance(x, Distance::SYSTEM_UNITS);
			distance.convert(App::distance_system, desc);
			return String(distance.get_string(1));
		};
		const String distance = value.get_type() == type_vector
			? shown(value.get(Vector())[0]) + ", " + shown(value.get(Vector())[1]) : shown(value.get(Real()));
		result_.set_text(strprintf(_("Frame %d: %s (%s)"), (int)std::round(time*fps), result_text(value, fps).c_str(), distance.c_str()));
	} else if (ok)
		result_.set_text(strprintf(_("Frame %d: %s"), (int)std::round(time*fps), result_text(value, fps).c_str()));
	else
		result_.set_text(error);

	// Mark from the mistake on
	Glib::RefPtr<Gtk::TextBuffer> buffer = text_.get_buffer();
	buffer->remove_tag(mistake_, buffer->begin(), buffer->end());
	const LullabyExpression::Handle formula = LullabyExpression::parse(text);
	if (!formula->error().empty() && formula->error_position() < text.size()) {
		// The position is in bytes, and may be inside of a letter that this language does not use in formulas
		const Glib::ustring letters(text);
		const int offset = (int)g_utf8_pointer_to_offset(letters.c_str(), letters.c_str() + formula->error_position());
		buffer->apply_tag(mistake_, buffer->get_iter_at_offset(offset), buffer->end());
	}
	// A mistake that only exists in this frame (a division by zero) can be applied
	set_response_sensitive(Gtk::RESPONSE_OK, formula->error().empty() && formula->is_vector() == (node_->get_type() == type_vector));
}

void
Dialog_Expression::on_dialog_response(int response)
{
	hide();
	if (response == Gtk::RESPONSE_OK) {
		const String text = get_text();
		node_ = nullptr;
		synfigapp::Functions::set_expression(canvas_interface_, value_desc_, text);
	}
	// Not from inside our own signal handler
	Glib::signal_idle().connect_once([this]() { delete this; });
}
