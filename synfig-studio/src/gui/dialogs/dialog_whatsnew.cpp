/* === L U L L A B Y ======================================================= */
/*!	\file dialogs/dialog_whatsnew.cpp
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

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include <gui/dialogs/dialog_whatsnew.h>

#include <glibmm/fileutils.h>
#include <glibmm/main.h>
#include <gtkmm/label.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/separator.h>

#include <gui/app.h>
#include <gui/localization.h>
#include <gui/resourcehelper.h>

#include <synfig/general.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <synfigapp/whatsnew.h>

#endif

using namespace synfig;
using namespace studio;

namespace {

const char* const key_seen = "whats_new.seen";
const char* const key_hide = "whats_new.hide";

std::vector<synfigapp::WhatsNew::Section>
load_sections()
{
	// TRANSLATORS: name of the file with the news in your language, in docs/changelog. Keep the English one if there is none.
	for (const String& name : { String(_("CHANGELOG.en.md")), String("CHANGELOG.en.md") }) {
		try {
			return synfigapp::WhatsNew::parse(Glib::file_get_contents(ResourceHelper::get_synfig_data_path() + "/changelog/" + name));
		} catch (const Glib::Error& error) {
			synfig::warning("What's New: %s", error.what().c_str());
		}
	}
	return {};
}

Gtk::Label*
make_label(const String& markup)
{
	Gtk::Label* label = Gtk::manage(new Gtk::Label());
	label->set_markup(markup);
	label->set_line_wrap(true);
	label->set_xalign(0);
	label->set_yalign(0);
	return label;
}

} // END of anonymous namespace

Dialog_WhatsNew* Dialog_WhatsNew::instance_ = nullptr;

void
Dialog_WhatsNew::open(Gtk::Window& parent)
{
	if (!instance_)
		instance_ = new Dialog_WhatsNew(parent); // deletes itself in on_dialog_response
	instance_->present();
	synfigapp::Main::settings().set_value(key_seen, synfigapp::WhatsNew::get_version());
}

void
Dialog_WhatsNew::open_if_new(Gtk::Window& parent)
{
	const synfigapp::Settings& settings = synfigapp::Main::settings();
	if (synfigapp::WhatsNew::should_open(settings.get_value(key_seen, ""), settings.get_value(key_hide, "0") != "1"))
		open(parent);
}

Dialog_WhatsNew::Dialog_WhatsNew(Gtk::Window& parent):
	Gtk::Dialog(strprintf(_("What's New in Lullaby %s"), synfigapp::WhatsNew::get_version().c_str()), parent),
	hide_(_("_Don't show again after updates"), true)
{
	set_default_size(680, 600);

	Gtk::Box* list = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 6));
	list->set_border_width(18);
	fill(*list);
	Gtk::ScrolledWindow* scroll = Gtk::manage(new Gtk::ScrolledWindow());
	scroll->set_policy(Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
	scroll->add(*list);
	get_content_area()->pack_start(*scroll, true, true, 0);

	hide_.set_active(synfigapp::Main::settings().get_value(key_hide, "0") == "1");
	hide_.set_tooltip_text(_("The news are always in Help > What's New."));
	hide_.set_margin_start(18);
	hide_.set_margin_top(6);
	hide_.signal_toggled().connect([this]() {
		synfigapp::Main::settings().set_value(key_hide, hide_.get_active() ? "1" : "0");
	});
	get_content_area()->pack_start(hide_, false, false, 0);

	add_button(_("_Close"), Gtk::RESPONSE_CLOSE)->grab_focus();
	set_default_response(Gtk::RESPONSE_CLOSE);
	signal_response().connect(sigc::mem_fun(*this, &Dialog_WhatsNew::on_dialog_response));
	get_content_area()->show_all();
}

Dialog_WhatsNew::~Dialog_WhatsNew()
{
	instance_ = nullptr;
}

void
Dialog_WhatsNew::fill(Gtk::Box& box)
{
	using synfigapp::WhatsNew::Entry;
	const std::vector<synfigapp::WhatsNew::Section> sections = load_sections();
	if (sections.empty())
		box.pack_start(*make_label(_("The list of changes was not found in this installation.")), false, false, 0);
	for (const synfigapp::WhatsNew::Section& section : sections) {
		if (&section != &sections.front()) {
			Gtk::Separator* line = Gtk::manage(new Gtk::Separator(Gtk::ORIENTATION_HORIZONTAL));
			line->set_margin_top(18);
			line->set_margin_bottom(12);
			box.pack_start(*line, false, false, 0);
		}
		const String title = section.version + (section.title.empty() ? String() : " \xC2\xB7 " + section.title);
		box.pack_start(*make_label("<span size=\"x-large\" weight=\"bold\">" + synfigapp::WhatsNew::to_markup(title) + "</span>"), false, false, 0);
		for (const Entry& entry : section.entries) {
			const String markup = synfigapp::WhatsNew::to_markup(entry.text);
			if (entry.type == Entry::HEADING) {
				Gtk::Label* label = make_label("<span size=\"large\" weight=\"bold\">" + markup + "</span>");
				label->set_margin_top(12);
				box.pack_start(*label, false, false, 0);
			} else if (entry.type == Entry::ITEM) {
				Gtk::Box* row = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
				row->set_margin_start(6);
				row->pack_start(*make_label("\xE2\x80\xA2"), false, false, 0); // bullet
				row->pack_start(*make_label(markup), true, true, 0);
				box.pack_start(*row, false, false, 0);
			} else {
				box.pack_start(*make_label(markup), false, false, 0);
			}
		}
	}
}

void
Dialog_WhatsNew::on_dialog_response(int /*response*/)
{
	hide();
	// Not inside of its own signal
	Glib::signal_idle().connect_once([this]() { delete this; });
}
