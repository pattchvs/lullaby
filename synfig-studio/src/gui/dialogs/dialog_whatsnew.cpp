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

#include <cmath>

#include <gdkmm/general.h>
#include <gdkmm/pixbuf.h>
#include <gdkmm/monitor.h>
#include <glibmm/markup.h>
#include <glibmm/fileutils.h>
#include <glibmm/main.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/label.h>
#include <gtkmm/overlay.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/separator.h>

#include <gui/app.h>
#include <gui/localization.h>
#include <gui/lullaby_icons.h>
#include <gui/mainwindow.h>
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

void add_class(Gtk::Widget& w, const char* name) { w.get_style_context()->add_class(name); }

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

//! The 48 px scallop behind each item's icon
const char* kBadge =
	"M24.0 0.5L25.4 0.8L26.6 1.5L27.8 2.5L28.9 3.5L29.9 4.4L30.9 5.0L32.1 5.2L33.4 5.2L34.9 5.1L36.5 5.1L37.9 5.3L3"
	"9.1 6.0L40.0 7.1L40.5 8.4L40.7 10.0L40.9 11.4L41.1 12.8L41.5 13.9L42.3 14.8L43.3 15.7L44.5 16.5L45.7 17.5L46.7"
	" 18.6L47.1 19.9L47.1 21.3L46.6 22.7L45.9 24.0L45.0 25.2L44.3 26.4L43.9 27.5L43.9 28.7L44.1 30.0L44.5 31.5L44.8"
	" 33.0L44.8 34.4L44.4 35.7L43.4 36.8L42.2 37.5L40.7 38.0L39.3 38.4L38.0 38.9L37.0 39.5L36.2 40.4L35.6 41.6L34.9"
	" 42.9L34.2 44.3L33.2 45.4L32.0 46.1L30.7 46.3L29.2 46.1L27.8 45.5L26.4 44.9L25.2 44.4L24.0 44.2L22.8 44.4L21.6"
	" 44.9L20.2 45.5L18.8 46.1L17.3 46.3L16.0 46.1L14.8 45.4L13.8 44.3L13.1 42.9L12.4 41.6L11.8 40.4L11.0 39.5L10.0"
	" 38.9L8.7 38.4L7.3 38.0L5.8 37.5L4.6 36.8L3.6 35.8L3.2 34.4L3.2 33.0L3.5 31.5L3.9 30.0L4.1 28.7L4.1 27.5L3.7 2"
	"6.4L3.0 25.2L2.1 24.0L1.4 22.7L0.9 21.3L0.9 19.9L1.3 18.6L2.3 17.5L3.5 16.5L4.7 15.7L5.7 14.8L6.5 13.9L6.9 12."
	"8L7.1 11.4L7.3 10.0L7.5 8.4L8.0 7.1L8.9 6.0L10.1 5.3L11.5 5.1L13.1 5.1L14.6 5.2L15.9 5.2L17.1 5.0L18.1 4.4L19."
	"1 3.5L20.2 2.5L21.4 1.5L22.6 0.8Z";

//! The scallop at the end of the rig card
const char* kRigScallop =
	"M262.0 16.0L264.0 16.4L265.8 17.6L267.4 19.2L268.9 20.9L270.3 22.3L271.8 23.2L273.5 23.4L275.4 23.3L277.6 22.9"
	"L279.9 22.7L282.1 23.0L283.9 24.0L285.1 25.5L285.7 27.6L286.0 29.9L286.0 32.1L286.2 34.1L286.7 35.7L287.8 37.0"
	"L289.5 38.1L291.4 39.3L293.3 40.6L294.7 42.2L295.5 44.1L295.4 46.1L294.6 48.1L293.3 50.0L291.9 51.7L290.7 53.4"
	"L290.1 55.0L290.1 56.7L290.7 58.6L291.4 60.7L292.0 62.9L292.1 65.1L291.4 67.0L290.1 68.5L288.2 69.5L286.0 70.1"
	"L283.8 70.5L281.8 71.0L280.4 71.9L279.3 73.2L278.4 75.0L277.6 77.1L276.6 79.2L275.3 80.9L273.6 81.9L271.6 82.2"
	"L269.5 81.8L267.4 80.8L265.5 79.7L263.7 78.9L262.0 78.6L260.3 78.9L258.5 79.7L256.6 80.8L254.5 81.8L252.4 82.2"
	"L250.4 81.9L248.7 80.9L247.4 79.2L246.4 77.1L245.6 75.0L244.7 73.2L243.6 71.9L242.2 71.0L240.2 70.5L238.0 70.1"
	"L235.8 69.5L233.9 68.5L232.6 67.0L231.9 65.1L232.0 62.9L232.6 60.7L233.3 58.6L233.9 56.7L233.9 55.0L233.3 53.4"
	"L232.1 51.7L230.7 50.0L229.4 48.1L228.6 46.1L228.5 44.1L229.3 42.2L230.7 40.6L232.6 39.3L234.5 38.1L236.2 37.0"
	"L237.3 35.7L237.8 34.1L238.0 32.1L238.0 29.9L238.3 27.6L238.9 25.5L240.1 24.0L241.9 23.0L244.1 22.7L246.4 22.9"
	"L248.6 23.3L250.5 23.4L252.2 23.2L253.7 22.3L255.1 20.9L256.6 19.2L258.2 17.6L260.0 16.4Z";

//! Line icons of the items, from the design (24 x 24)
const char*
item_icon(const String& name)
{
	static const std::pair<const char*, const char*> icons[] = {
		{ "wave",    "M3 12c3-8 6-8 9 0s6 8 9 0" },
		{ "xsheet",  "M4 4h16v16H4zM10 4v16M15 4v16M4 9h16" },
		{ "bones",   "M4 17a2.800 2.800 0 1 0 5.600 0a2.800 2.800 0 1 0-5.600 0M14.400 7a2.800 2.800 0 1 0 5.600 0a2.800 2.800 0 1 0-5.600 0M8 14.500L14.500 8M9.500 16L16 9.500" },
		{ "focus",   "M4 9V4h5M15 4h5v5M20 15v5h-5M9 20H4v-5" },
		{ "moon",    "M20 14.500A8.500 8.500 0 1 1 10.500 4a7 7 0 0 0 9.500 10.500z" },
		{ "layers",  "M12 3l9 5-9 5-9-5zM3 13l9 5 9-5" },
		{ "mic",     "M12 4a3 3 0 0 1 3 3v4a3 3 0 0 1-6 0V7a3 3 0 0 1 3-3zM6 11a6 6 0 0 0 12 0M12 17v4" },
		{ "options", "M6 6h12v12H6zM4 4h4v4H4zM16 4h4v4h-4zM4 16h4v4H4zM16 16h4v4h-4z" },
		{ "export",  "M12 15V4M8 8l4-4 4 4M5 14v6h14v-6" },
		{ "panels",  "M4 4h7v7H4zM13 4h7v7h-7zM4 13h7v7H4zM16.500 13v7M13 16.500h7" },
		{ "menu",    "M5 7h14M5 12h14M5 17h9" },
		{ "info",    "M12 11v6M12 7.500h.01M3 12a9 9 0 1 0 18 0a9 9 0 1 0-18 0" },
		{ "sun",     "M12 8a4 4 0 1 0 0 8a4 4 0 1 0 0-8zM12 2v2M12 20v2M2 12h2M20 12h2M5 5l1.400 1.400M17.600 17.600L19 19M5 19l1.400-1.400M17.600 6.400L19 5" },
		{ "screen",  "M4 5h16v11H4zM9 20h6" },
		{ "text",    "M5 7V4h14v3M12 4v16M9 20h6" },
	};
	for (const auto& i : icons) if (name == i.first) return i.second;
	return "M12 11a1 1 0 1 0 0 2a1 1 0 1 0 0-2";
}

void rgba(const Cairo::RefPtr<Cairo::Context>& cr, const char* hex, double alpha = 1.0)
{
	Gdk::RGBA c(hex);
	cr->set_source_rgba(c.get_red(), c.get_green(), c.get_blue(), alpha);
}

void rounded(const Cairo::RefPtr<Cairo::Context>& cr, double x, double y, double w, double h, double r)
{
	cr->begin_new_sub_path();
	cr->arc(x + w - r, y + r, r, -M_PI/2, 0);
	cr->arc(x + w - r, y + h - r, r, 0, M_PI/2);
	cr->arc(x + r, y + h - r, r, M_PI/2, M_PI);
	cr->arc(x + r, y + r, r, M_PI, 3*M_PI/2);
	cr->close_path();
}

//! The art of a highlight card, in its 300 x 100 box
void draw_card_art(const Cairo::RefPtr<Cairo::Context>& cr, const String& art)
{
	cr->set_line_cap(Cairo::LINE_CAP_ROUND);
	if (art == "wave") {
		lullaby_icons::append_svg_path(cr, "M8 74C44 74 44 26 80 26S116 74 152 74S188 26 224 26S260 74 292 74");
		rgba(cr, "#E596C4"); cr->set_line_width(8); cr->stroke();
		rgba(cr, "#FFF7EE");
		for (const auto& p : { std::make_pair(80.0, 26.0), std::make_pair(152.0, 74.0), std::make_pair(224.0, 26.0) }) {
			cr->arc(p.first, p.second, 13, 0, 2*M_PI); cr->fill();
		}
		lullaby_icons::append_svg_path(cr, "M116 40a11 11 0 0 0 0 22zM188 40a11 11 0 0 0 0 22z");
		cr->fill();
	} else if (art == "xsheet") {
		static const double cells[][4] = { {8,0,42,46}, {8,50,42,50}, {56,0,42,100}, {104,0,42,22}, {104,26,42,74},
			{152,0,42,70}, {152,74,42,26}, {200,0,42,30}, {200,34,42,30}, {200,68,42,32}, {248,0,42,100} };
		rgba(cr, "#FFF7EE", 0.9);
		for (const auto& r : cells) { rounded(cr, r[0], r[1], r[2], r[3], 9); cr->fill(); }
		rgba(cr, "#E596C4");
		rounded(cr, 0, 40, 300, 20, 10); cr->fill();
	} else {
		lullaby_icons::append_svg_path(cr, "M70 50C104 50 92 20 128 20M70 50C104 50 92 80 128 80M178 20C216 20 206 50 236 50M178 80C216 80 206 50 236 50");
		rgba(cr, "#73A7B3"); cr->set_line_width(6); cr->set_line_cap(Cairo::LINE_CAP_BUTT); cr->stroke();
		rgba(cr, "#E596C4"); rounded(cr, 6, 32, 70, 36, 18); cr->fill();
		rgba(cr, "#FFF7EE"); rounded(cr, 122, 2, 62, 36, 12); cr->fill(); rounded(cr, 122, 62, 62, 36, 12); cr->fill();
		lullaby_icons::append_svg_path(cr, kRigScallop);
		rgba(cr, "#73A7B3"); cr->fill();
	}
}

Gtk::Button*
plain_button(const Glib::ustring& text, const char* css)
{
	// No text: the caller adds its own child
	auto b = text.empty() ? Gtk::manage(new Gtk::Button()) : Gtk::manage(new Gtk::Button(text));
	b->set_relief(Gtk::RELIEF_NONE);
	b->set_focus_on_click(false);
	add_class(*b, css);
	return b;
}

} // END of anonymous namespace

Dialog_WhatsNew* Dialog_WhatsNew::instance_ = nullptr;

void
Dialog_WhatsNew::draw_art(const Cairo::RefPtr<Cairo::Context>& cr, const String& name)
{
	draw_card_art(cr, name);
}

std::vector<Dialog_WhatsNew::Item>
Dialog_WhatsNew::highlights()
{
	// The items under the newest version's first heading
	std::vector<Item> items;
	const std::vector<synfigapp::WhatsNew::Section> sections = load_sections();
	if (sections.empty()) return items;
	int heading = -1;
	for (const synfigapp::WhatsNew::Entry& e : sections.front().entries) {
		if (e.type == synfigapp::WhatsNew::Entry::HEADING) { if (++heading > 0) break; continue; }
		if (heading == 0 && e.type == synfigapp::WhatsNew::Entry::ITEM) items.push_back(parse_item(e.text));
	}
	return items;
}

Dialog_WhatsNew::Item
Dialog_WhatsNew::parse_item(const String& line)
{
	Item item;
	String rest = line;
	if (!rest.empty() && rest[0] == '{') {
		const size_t end = rest.find('}');
		if (end != String::npos) {
			const String tags = rest.substr(1, end - 1);
			const size_t space = tags.find(' ');
			item.icon = tags.substr(0, space);
			if (space != String::npos) item.target = tags.substr(space + 1);
			rest = rest.substr(end + 1);
			while (!rest.empty() && rest[0] == ' ') rest.erase(0, 1);
		}
	}
	// "**Title**: text"
	if (rest.compare(0, 2, "**") == 0) {
		const size_t close = rest.find("**", 2);
		if (close != String::npos) {
			item.title = rest.substr(2, close - 2);
			rest = rest.substr(close + 2);
			if (!rest.empty() && rest[0] == ':') rest.erase(0, 1);
			while (!rest.empty() && rest[0] == ' ') rest.erase(0, 1);
		}
	}
	item.text = rest;
	return item;
}

void
Dialog_WhatsNew::open(Gtk::Window& parent)
{
	if (!instance_)
		instance_ = new Dialog_WhatsNew(parent); // deletes itself when closed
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
	Gtk::Window(Gtk::WINDOW_TOPLEVEL)
{
	set_title(strprintf(_("What's New in Lullaby %s"), synfigapp::WhatsNew::get_version().c_str()));
	set_transient_for(parent);
	set_modal(true);
	set_decorated(false);
	set_position(Gtk::WIN_POS_CENTER_ON_PARENT);
	add_class(*this, "lb-novidades");
	// 1200 x 880, smaller on small screens: the list scrolls
	int width = 1200, height = 880;
	if (Glib::RefPtr<Gdk::Screen> screen = parent.get_screen()) {
		Gdk::Rectangle area;
		screen->get_display()->get_monitor_at_window(parent.get_window() ? parent.get_window() : screen->get_root_window())->get_workarea(area);
		width = std::min(width, area.get_width() - 48);
		height = std::min(height, area.get_height() - 48);
	}
	set_default_size(width, height);

	const std::vector<synfigapp::WhatsNew::Section> sections = load_sections();
	auto root = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 0));
	add(*root);

	// Banner: the design's art, the version, the name and what it is about
	String name = "Lullaby", about;
	if (!sections.empty()) {
		if (!sections.front().title.empty()) name = sections.front().title;
		for (const synfigapp::WhatsNew::Entry& e : sections.front().entries)
			if (e.type == synfigapp::WhatsNew::Entry::TEXT) { about = e.text; break; }
	}
	auto banner = Gtk::manage(new Gtk::Overlay());
	banner->set_margin_start(16);
	banner->set_margin_end(16);
	banner->set_margin_top(16);
	auto art = Gtk::manage(new Gtk::DrawingArea());
	art->set_size_request(-1, height < 800 ? 220 : 320);
	Glib::RefPtr<Gdk::Pixbuf> picture;
	try { picture = Gdk::Pixbuf::create_from_file(ResourceHelper::get_image_path("whatsnew-banner.png")); }
	catch (...) { synfig::warning("What's New: the banner image was not found"); }
	art->signal_draw().connect([art, picture](const Cairo::RefPtr<Cairo::Context>& cr) {
		const double w = art->get_allocated_width(), h = art->get_allocated_height();
		rounded(cr, 0, 0, w, h, 40);
		cr->clip();
		rgba(cr, "#73A7B3");
		cr->paint();
		if (picture) {
			// Cover the card, anchored at the bottom right like the design
			const double scale = std::max(w/picture->get_width(), h/picture->get_height());
			cr->translate(w - picture->get_width()*scale, h - picture->get_height()*scale);
			cr->scale(scale, scale);
			Gdk::Cairo::set_source_pixbuf(cr, picture, 0, 0);
			cr->paint();
		}
		return true;
	});
	banner->add(*art);
	auto words = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 4));
	words->set_halign(Gtk::ALIGN_START);
	words->set_valign(Gtk::ALIGN_START);
	words->set_margin_start(40);
	words->set_margin_top(34);
	String version = synfigapp::WhatsNew::get_version();
	// "0.10.0" reads as "0.10"
	if (version.size() > 2 && version.compare(version.size() - 2, 2, ".0") == 0) version.erase(version.size() - 2);
	auto kicker = Gtk::manage(new Gtk::Label(strprintf(_("What's new in version %s"), version.c_str())));
	add_class(*kicker, "lb-novidades-versao");
	kicker->set_halign(Gtk::ALIGN_START);
	auto title = Gtk::manage(new Gtk::Label(name));
	add_class(*title, height < 800 ? "lb-novidades-nome-menor" : "lb-novidades-nome");
	title->set_halign(Gtk::ALIGN_START);
	auto lede = Gtk::manage(new Gtk::Label(about));
	add_class(*lede, "lb-novidades-sobre");
	lede->set_halign(Gtk::ALIGN_START);
	lede->set_xalign(0);
	lede->set_line_wrap(true);
	lede->set_max_width_chars(40);
	lede->set_size_request(420, -1);
	words->pack_start(*kicker, false, false, 0);
	words->pack_start(*title, false, false, 0);
	words->pack_start(*lede, false, false, 0);
	banner->add_overlay(*words);
	banner->set_overlay_pass_through(*words, true);
	auto close = Gtk::manage(new Gtk::Button());
	close->set_relief(Gtk::RELIEF_NONE);
	close->set_focus_on_click(false);
	add_class(*close, "lb-novidades-fechar");
	close->set_halign(Gtk::ALIGN_END);
	close->set_valign(Gtk::ALIGN_START);
	close->set_margin_top(16);
	close->set_margin_end(16);
	close->set_tooltip_text(_("Close"));
	close->add(*lullaby_icons::make_icon("close", 20));
	close->signal_clicked().connect([this]() { close_and(""); });
	banner->add_overlay(*close);
	root->pack_start(*banner, false, false, 0);

	// Tabs: Highlights, then the other headings with their counts
	auto tabs = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
	tabs->set_margin_start(32);
	tabs->set_margin_top(22);
	root->pack_start(*tabs, false, false, 0);
	pages_.set_transition_type(Gtk::STACK_TRANSITION_TYPE_CROSSFADE);
	pages_.set_margin_start(32);
	pages_.set_margin_end(32);
	pages_.set_margin_top(20);
	root->pack_start(pages_, true, true, 0);

	static const char* kBadgeColors[] = { "#E596C4", "#73A7B3", "#9BD3AE" };
	int heading = -1;
	Gtk::Box* page = nullptr;
	std::vector<String> names;
	if (!sections.empty())
		for (const synfigapp::WhatsNew::Entry& e : sections.front().entries) {
			if (e.type == synfigapp::WhatsNew::Entry::HEADING) {
				++heading;
				names.push_back(e.text);
				auto tab = plain_button("", "lb-novidades-aba");
				auto label = Gtk::manage(new Gtk::Label());
				label->set_markup(Glib::Markup::escape_text(e.text));
				tab->add(*label);
				const int index = heading;
				tab->signal_clicked().connect([this, index]() { show_tab(index); });
				tabs->pack_start(*tab, false, false, 0);
				tabs_.push_back(tab);
				if (heading == 0) {
					page = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 12));
					page->set_homogeneous(true);
					page->set_valign(Gtk::ALIGN_START);
					pages_.add(*page, "0");
				} else {
					page = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 4));
					auto scroll = Gtk::manage(new Gtk::ScrolledWindow());
					scroll->set_policy(Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
					scroll->add(*page);
					pages_.add(*scroll, std::to_string(heading));
				}
				continue;
			}
			if (e.type != synfigapp::WhatsNew::Entry::ITEM || !page) continue;
			const Item item = parse_item(e.text);
			if (heading > 0)
				if (Gtk::Label* label = dynamic_cast<Gtk::Label*>(tabs_.back()->get_child())) {
					// "Novo 5": the heading and how many items it has
					const int count = int(page->get_children().size()) + 1;
					label->set_markup(Glib::Markup::escape_text(names.back()) + "  <span weight=\"600\">" + std::to_string(count) + "</span>");
				}
			if (heading == 0) {
				// A highlight card: its art, its name and one line
				static const char* kCards[][2] = { { "lb-novidades-cartao-onda", "wave" }, { "lb-novidades-cartao-xsheet", "xsheet" },
				                                  { "lb-novidades-cartao-nos", "nodes" } };
				const int n = int(page->get_children().size()) % 3;
				auto card = plain_button("", "lb-novidades-cartao");
				add_class(*card, kCards[n][0]);
				card->set_size_request(-1, height < 800 ? 240 : 316);
				auto col = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 0));
				auto drawing = Gtk::manage(new Gtk::DrawingArea());
				drawing->set_size_request(-1, height < 800 ? 90 : 140);
				const String art_name = item.icon.empty() ? String(kCards[n][1]) : item.icon;
				drawing->signal_draw().connect([drawing, art_name](const Cairo::RefPtr<Cairo::Context>& cr) {
					const double w = drawing->get_allocated_width(), h = drawing->get_allocated_height();
					const double scale = std::min(w/300.0, h/100.0);
					cr->translate((w - 300*scale)/2, (h - 100*scale)/2);
					cr->scale(scale, scale);
					draw_card_art(cr, art_name);
					return true;
				});
				col->pack_start(*drawing, false, false, 0);
				auto words = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 5));
				words->set_valign(Gtk::ALIGN_END);
				auto t = Gtk::manage(new Gtk::Label(item.title));
				add_class(*t, "lb-novidades-cartao-titulo");
				t->set_halign(Gtk::ALIGN_START);
				auto d = Gtk::manage(new Gtk::Label(item.text));
				add_class(*d, "lb-novidades-cartao-texto");
				d->set_halign(Gtk::ALIGN_START);
				d->set_xalign(0);
				d->set_line_wrap(true);
				words->pack_start(*t, false, false, 0);
				words->pack_start(*d, false, false, 0);
				col->pack_end(*words, false, false, 0);
				card->add(*col);
				const String target = item.target;
				card->signal_clicked().connect([this, target]() { close_and(target); });
				page->pack_start(*card, true, true, 0);
				continue;
			}
			// A row: the scalloped badge with its icon, the name and the text, Ver
			auto row = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 16));
			row->set_size_request(-1, 62);
			auto badge = Gtk::manage(new Gtk::DrawingArea());
			badge->set_size_request(48, 48);
			badge->set_valign(Gtk::ALIGN_CENTER);
			const char* color = kBadgeColors[std::min(2, heading - 1)];
			const String icon = item.icon;
			badge->signal_draw().connect([color, icon](const Cairo::RefPtr<Cairo::Context>& cr) {
				lullaby_icons::append_svg_path(cr, kBadge);
				rgba(cr, color);
				cr->fill();
				cr->translate(12.5, 12.5);
				cr->scale(0.96, 0.96);
				lullaby_icons::append_svg_path(cr, item_icon(icon));
				rgba(cr, "#10242A");
				cr->set_line_width(2.1);
				cr->set_line_cap(Cairo::LINE_CAP_ROUND);
				cr->set_line_join(Cairo::LINE_JOIN_ROUND);
				cr->stroke();
				return true;
			});
			row->pack_start(*badge, false, false, 0);
			auto words = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 0));
			words->set_valign(Gtk::ALIGN_CENTER);
			auto t = Gtk::manage(new Gtk::Label(item.title));
			add_class(*t, "lb-novidades-item-titulo");
			t->set_halign(Gtk::ALIGN_START);
			auto d = Gtk::manage(new Gtk::Label(item.text));
			add_class(*d, "lb-novidades-item-texto");
			d->set_halign(Gtk::ALIGN_START);
			d->set_xalign(0);
			d->set_line_wrap(true);
			words->pack_start(*t, false, false, 0);
			words->pack_start(*d, false, false, 0);
			row->pack_start(*words, true, true, 0);
			if (!item.target.empty() && item.target != "calm") {
				auto see = plain_button(_("See"), "lb-novidades-ver");
				see->set_valign(Gtk::ALIGN_CENTER);
				const String target = item.target;
				see->signal_clicked().connect([this, target]() { close_and(target); });
				row->pack_end(*see, false, false, 0);
			}
			page->pack_start(*row, false, false, 0);
		}

	// The older versions, as a plain list
	auto older = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 6));
	fill_older(*older);
	auto older_scroll = Gtk::manage(new Gtk::ScrolledWindow());
	older_scroll->set_policy(Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
	older_scroll->add(*older);
	pages_.add(*older_scroll, "anteriores");

	// Footer: show at each version, the older versions, start animating
	auto footer = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 24));
	footer->set_size_request(-1, 88);
	footer->set_margin_start(32);
	footer->set_margin_end(16);
	auto show_row = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 12));
	add_class(show_switch_, "lb-interruptor");
	add_class(show_switch_, "lb-exportar-interruptor");
	show_switch_.set_valign(Gtk::ALIGN_CENTER);
	show_switch_.set_active(synfigapp::Main::settings().get_value(key_hide, "0") != "1");
	show_switch_.property_active().signal_changed().connect([this]() {
		synfigapp::Main::settings().set_value(key_hide, show_switch_.get_active() ? "0" : "1");
	});
	show_row->pack_start(show_switch_, false, false, 0);
	auto show_label = Gtk::manage(new Gtk::Label(_("Show at each version")));
	add_class(*show_label, "lb-novidades-rodape");
	show_row->pack_start(*show_label, false, false, 0);
	footer->pack_start(*show_row, false, false, 0);
	auto older_button = plain_button(_("Older versions"), "lb-novidades-anteriores");
	older_button->set_valign(Gtk::ALIGN_CENTER);
	older_button->signal_clicked().connect([this]() { show_tab(-1); });
	footer->pack_start(*older_button, false, false, 0);
	auto go = plain_button(_("Start animating"), "lb-novidades-comecar");
	go->set_valign(Gtk::ALIGN_CENTER);
	go->signal_clicked().connect([this]() { close_and(""); });
	footer->pack_end(*go, false, false, 0);
	root->pack_end(*footer, false, false, 0);

	// Esc closes (an event controller, as in GTK 4)
	keys_ = gtk_event_controller_key_new(GTK_WIDGET(gobj()));
	g_signal_connect(keys_, "key-pressed", G_CALLBACK(+[](GtkEventControllerKey*, guint key, guint, GdkModifierType, gpointer self) -> gboolean {
		if (key != GDK_KEY_Escape) return FALSE;
		static_cast<Dialog_WhatsNew*>(self)->close_and("");
		return TRUE;
	}), this);
	signal_delete_event().connect([this](GdkEventAny*) { close_and(""); return true; });

	root->show_all();
	show_tab(0);
	go->grab_focus();
}

Dialog_WhatsNew::~Dialog_WhatsNew()
{
	if (keys_) g_object_unref(keys_);
	instance_ = nullptr;
}

void
Dialog_WhatsNew::show_tab(int tab)
{
	if (tab < 0) pages_.set_visible_child("anteriores");
	else if (pages_.get_child_by_name(std::to_string(tab))) pages_.set_visible_child(std::to_string(tab));
	for (size_t i = 0; i < tabs_.size(); ++i) {
		auto ctx = tabs_[i]->get_style_context();
		if (int(i) == tab) ctx->add_class("ativo"); else ctx->remove_class("ativo");
		if (i == 0) ctx->add_class("primeiro");
		if (i + 1 == tabs_.size()) ctx->add_class("ultimo");
	}
}

void
Dialog_WhatsNew::close_and(const String& target)
{
	if (closing_) return;
	closing_ = true;
	hide();
	// Not inside of its own signal
	Glib::signal_idle().connect_once([this, target]() {
		if (!target.empty() && App::main_window) App::main_window->go_to(target);
		delete this;
	});
}

void
Dialog_WhatsNew::fill_older(Gtk::Box& box)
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
			String text = entry.text;
			if (entry.type == Entry::ITEM && !text.empty() && text[0] == '{') {
				const Item item = parse_item(text);
				text = item.title.empty() ? item.text : "**" + item.title + "**: " + item.text;
			}
			const String markup = synfigapp::WhatsNew::to_markup(text);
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
