/* === S Y N F I G ========================================================= */
/*!	\file welcome_screen.cpp
**	\brief The welcome screen (Pérola screen 01): new project, recent scenes, this version's news
**
**	\legal
**	Copyright (c) 2026 Lullaby contributors
**
**	This file is part of Lullaby, a fork of Synfig Studio.
**
**	Lullaby is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**	\endlegal
*/

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include <gui/welcome_screen.h>

#include <algorithm>
#include <cmath>
#include <ctime>

#include <glib/gstdio.h>

#include <gdkmm/general.h>
#include <gdkmm/pixbuf.h>
#include <glibmm/checksum.h>
#include <glibmm/datetime.h>
#include <glibmm/fileutils.h>
#include <glibmm/main.h>
#include <glibmm/miscutils.h>
#include <giomm/file.h>
#include <gtkmm/label.h>
#include <gtkmm/overlay.h>
#include <gtkmm/scrolledwindow.h>

#include <gui/app.h>
#include <gui/dialogs/dialog_whatsnew.h>
#include <gui/localization.h>
#include <gui/lullaby_icons.h>
#include <gui/lullaby_render.h>
#include <gui/resourcehelper.h>
#include <synfig/canvas.h>
#include <synfig/canvasfilenaming.h>
#include <synfig/filesystem_path.h>
#include <synfig/general.h>
#include <synfig/loadcanvas.h>
#include <synfigapp/main.h>

#endif

using namespace synfig;
using namespace studio;

namespace {

void add_class(Gtk::Widget& w, const char* name) { w.get_style_context()->add_class(name); }

Gtk::Button*
flat_button(const char* css)
{
	auto b = Gtk::manage(new Gtk::Button());
	b->set_relief(Gtk::RELIEF_NONE);
	b->set_focus_on_click(false);
	add_class(*b, css);
	return b;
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

Glib::RefPtr<Gdk::Pixbuf>
image(const char* name)
{
	try { return Gdk::Pixbuf::create_from_file(ResourceHelper::get_image_path(name)); }
	catch (...) { synfig::warning("Welcome: %s was not found", name); }
	return Glib::RefPtr<Gdk::Pixbuf>();
}

const int kFps[] = { 12, 24, 25, 30, 60 };
const size_t kShown = 6; //!< recent scenes on the screen

} // namespace

const std::vector<WelcomeScreen::Format>&
WelcomeScreen::formats()
{
	static const std::vector<Format> list = {
		{ N_("Full HD"), 1920, 1080 }, { N_("4K"), 3840, 2160 }, { N_("Cinema 2K"), 2048, 1080 },
		{ N_("Vertical"), 1080, 1920 }, { N_("Square"), 1080, 1080 } };
	return list;
}

std::string
WelcomeScreen::when(long long seconds, long long now)
{
	Glib::DateTime t = Glib::DateTime::create_now_local(gint64(seconds));
	Glib::DateTime today = Glib::DateTime::create_now_local(gint64(now));
	const Glib::DateTime midnight = Glib::DateTime::create_local(today.get_year(), today.get_month(), today.get_day_of_month(), 0, 0, 0);
	if (t.compare(midnight) >= 0) return strprintf(_("Today, %s"), t.format("%H:%M").c_str());
	if (t.compare(midnight.add_days(-1)) >= 0) return _("Yesterday");
	// Our own month names: GLib's follow the system's locale, which macOS does not hand over,
	// so they came out in English in a Portuguese interface
	static const char* const kMonths[] = { N_("January"), N_("February"), N_("March"), N_("April"),
		N_("May"), N_("June"), N_("July"), N_("August"), N_("September"), N_("October"),
		N_("November"), N_("December") };
	const int month = std::max(1, std::min(12, t.get_month()));
	// TRANSLATORS: a day of this year; keep {month} and {day}: "{day} de {month}" in Portuguese
	std::string text = _("{month} {day}");
	const auto put = [&text](const std::string& key, const std::string& value) {
		const size_t at = text.find(key);
		if (at != std::string::npos) text.replace(at, key.size(), value);
	};
	put("{month}", _(kMonths[month - 1]));
	put("{day}", std::to_string(t.get_day_of_month()));
	return text;
}

WelcomeScreen::WelcomeScreen():
	Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 40)
{
	add_class(*this, "lb-boas-vindas");
	art_ = image("welcome-art.png");
	logo_ = image("welcome-logo.png");
	const std::string fps = synfigapp::Main::settings().get_value("lullaby.welcome.fps", "24");
	for (size_t i = 0; i < 5; ++i) if (std::to_string(kFps[i]) == fps) fps_ = int(i);
	pack_start(*build_left(), true, true, 0);
	pack_start(*build_right(), true, true, 0);
	// The design is 1920 px wide: below 1500 (a 1440 px Mac window) the left card shrinks
	signal_size_allocate().connect([this](Gtk::Allocation& a) {
		const bool narrow = a.get_width() < 1500;
		if (narrow != narrow_)
			Glib::signal_idle().connect_once([this, narrow]() { set_narrow(narrow); });
	});
	set_states();
	recent_connection_ = App::signal_recent_files_changed().connect(sigc::mem_fun(*this, &WelcomeScreen::refresh));
	show_all_children();
}

void
WelcomeScreen::set_narrow(bool narrow)
{
	if (narrow == narrow_ || !create_ || !fps_row_ || !create_row_) return;
	narrow_ = narrow;
	if (narrow) add_class(*this, "estreito");
	else get_style_context()->remove_class("estreito");
	create_->reference();
	create_->get_parent()->remove(*create_);
	if (narrow) create_row_->pack_start(*create_, true, true, 0);
	else fps_row_->pack_end(*create_, false, false, 0);
	create_->unreference();
	create_->set_size_request(narrow ? -1 : 218, narrow ? 60 : 72);
	for (Gtk::Button* b : format_buttons_) b->set_size_request(-1, narrow ? 118 : 148);
	for (Gtk::Button* b : fps_buttons_) b->set_size_request(narrow ? 54 : 64, narrow ? 50 : 56);
	create_row_->set_visible(narrow);
}

WelcomeScreen::~WelcomeScreen()
{
	thumb_idle_.disconnect();
	recent_connection_.disconnect();
}

bool
WelcomeScreen::is_harmony(const std::string& file)
{
	const std::string ext = synfig::filesystem::Path(file).extension().u8string();
	return ext == ".xstage" || ext == ".XSTAGE" || ext == ".tpl";
}

Gtk::Widget*
WelcomeScreen::build_left()
{
	// The blue card: the question, the formats, the frame rate, Create, and Lia under the moon
	auto card = Gtk::manage(new Gtk::Overlay());
	card->set_size_request(560, -1);
	auto back = Gtk::manage(new Gtk::DrawingArea());
	back->signal_draw().connect([this, back](const Cairo::RefPtr<Cairo::Context>& cr) {
		const double w = back->get_allocated_width(), h = back->get_allocated_height();
		rounded(cr, 0, 0, w, h, 40);
		cr->clip();
		Gdk::Cairo::set_source_rgba(cr, lullaby_icons::theme_color(*back, "lb_azul", "#73A7B3"));
		cr->paint();
		if (art_) {
			// As wide as the card, standing on its bottom edge
			const double scale = w/art_->get_width();
			cr->translate(0, h - art_->get_height()*scale);
			cr->scale(scale, scale);
			Gdk::Cairo::set_source_pixbuf(cr, art_, 0, 0);
			cr->paint();
		}
		return true;
	});
	card->add(*back);

	auto content = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 22));
	content->set_valign(Gtk::ALIGN_START);
	content->set_margin_start(40);
	content->set_margin_end(40);
	content->set_margin_top(40);
	auto question = Gtk::manage(new Gtk::Label(_("What shall we animate today?")));
	add_class(*question, "lb-boas-vindas-pergunta");
	question->set_halign(Gtk::ALIGN_START);
	question->set_xalign(0);
	question->set_line_wrap(true);
	content->pack_start(*question, false, false, 0);

	auto list = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
	list->set_homogeneous(true);
	for (size_t i = 0; i < formats().size(); ++i) {
		const Format f = formats()[i];
		auto b = flat_button("lb-boas-vindas-formato");
		b->set_size_request(-1, 148);
		auto col = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 2));
		col->set_valign(Gtk::ALIGN_CENTER);
		auto shape = Gtk::manage(new Gtk::DrawingArea());
		shape->set_size_request(-1, 66);
		const int index = int(i);
		shape->signal_draw().connect([this, shape, f, index](const Cairo::RefPtr<Cairo::Context>& cr) {
			// The frame's shape: 64 wide for landscape, 53 tall for portrait
			const double aspect = double(f.w)/f.h;
			double w = aspect >= 1 ? (aspect > 1.8 ? 72.0 : (aspect > 1.2 ? 64.0 : 46.0)) : 30.0;
			double h = aspect >= 1 ? w/aspect : 53.0;
			if (f.w == 3840) { w = 72; h = 41; }
			const double x = (shape->get_allocated_width() - w)/2, y = (shape->get_allocated_height() - h)/2 - 6;
			rounded(cr, x, y, w, h, 9);
			Gdk::RGBA c(index == format_ ? "#E596C4" : "#B9D6DD");
			Gdk::Cairo::set_source_rgba(cr, c);
			cr->fill();
			return true;
		});
		col->pack_start(*shape, false, false, 0);
		auto name = Gtk::manage(new Gtk::Label(_(f.name)));
		add_class(*name, "lb-boas-vindas-formato-nome");
		auto size = Gtk::manage(new Gtk::Label(strprintf("%d \xC3\x97 %d", f.w, f.h)));
		add_class(*size, "lb-boas-vindas-formato-tamanho");
		col->pack_start(*name, false, false, 0);
		col->pack_start(*size, false, false, 0);
		b->add(*col);
		b->signal_clicked().connect([this, index]() { format_ = index; set_states(); });
		list->pack_start(*b, true, true, 0);
		format_buttons_.push_back(b);
	}
	content->pack_start(*list, false, false, 0);

	auto row = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
	for (size_t i = 0; i < 5; ++i) {
		auto b = flat_button("lb-boas-vindas-fps");
		b->set_label(std::to_string(kFps[i]));
		b->set_size_request(64, 56);
		b->set_valign(Gtk::ALIGN_CENTER);
		const int index = int(i);
		b->signal_clicked().connect([this, index]() {
			fps_ = index;
			synfigapp::Main::settings().set_value("lullaby.welcome.fps", std::to_string(kFps[index]));
			set_states();
		});
		row->pack_start(*b, false, false, 0);
		fps_buttons_.push_back(b);
	}
	auto fps = Gtk::manage(new Gtk::Label(_("fps")));
	add_class(*fps, "lb-boas-vindas-fps-nome");
	fps->set_margin_start(14);
	row->pack_start(*fps, false, false, 0);
	auto create = flat_button("lb-boas-vindas-criar");
	create->set_label(_("Create Project"));
	create->set_size_request(218, 72);
	create->signal_clicked().connect(sigc::mem_fun(*this, &WelcomeScreen::create_project));
	row->pack_end(*create, false, false, 0);
	content->pack_start(*row, false, false, 0);
	// On narrow windows Create goes to a row of its own, see set_narrow()
	create_row_ = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 0));
	content->pack_start(*create_row_, false, false, 0);
	fps_row_ = row;
	create_ = create;
	card->add_overlay(*content);
	return card;
}

Gtk::Widget*
WelcomeScreen::build_right()
{
	auto scroll = Gtk::manage(new Gtk::ScrolledWindow());
	scroll->set_policy(Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
	auto col = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 0));
	col->set_margin_end(8);
	scroll->add(*col);

	// The logo, Open File and Learn
	auto head = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
	head->set_margin_top(14);
	auto logo = Gtk::manage(new Gtk::DrawingArea());
	logo->set_size_request(240, 84);
	logo->signal_draw().connect([this](const Cairo::RefPtr<Cairo::Context>& cr) {
		if (!logo_) return true;
		cr->scale(0.5, 0.5);
		Gdk::Cairo::set_source_pixbuf(cr, logo_, 0, 0);
		cr->paint();
		return true;
	});
	head->pack_start(*logo, false, false, 0);
	auto learn = flat_button("lb-boas-vindas-topo");
	learn->set_label(_("Learn"));
	learn->set_valign(Gtk::ALIGN_CENTER);
	learn->signal_clicked().connect([]() { App::open_uri(_("https://synfig.readthedocs.io/en/latest/tutorials.html")); });
	head->pack_end(*learn, false, false, 0);
	auto open = flat_button("lb-boas-vindas-topo");
	{
		auto in = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
		in->pack_start(*lullaby_icons::make_icon("folder", 18), false, false, 0);
		in->pack_start(*Gtk::manage(new Gtk::Label(_("Open File"))), false, false, 0);
		open->add(*in);
	}
	open->set_valign(Gtk::ALIGN_CENTER);
	open->signal_clicked().connect(sigc::mem_fun(*this, &WelcomeScreen::open_file));
	head->pack_end(*open, false, false, 0);
	col->pack_start(*head, false, false, 0);

	auto title = [col](const char* text, Gtk::Widget* beside) {
		auto row = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 0));
		auto l = Gtk::manage(new Gtk::Label(_(text)));
		add_class(*l, "lb-boas-vindas-titulo");
		l->set_halign(Gtk::ALIGN_START);
		row->pack_start(*l, true, true, 0);
		if (beside) row->pack_end(*beside, false, false, 0);
		col->pack_start(*row, false, false, 0);
		return row;
	};
	title(N_("Continue where you left off"), nullptr)->set_margin_top(4);
	recent_ = Gtk::manage(new Gtk::Grid());
	recent_->set_column_spacing(18);
	recent_->set_row_spacing(20);
	recent_->set_column_homogeneous(true);
	recent_->set_margin_top(18);
	col->pack_start(*recent_, false, false, 0);

	auto all = flat_button("lb-boas-vindas-topo");
	all->set_label(_("See All"));
	all->set_valign(Gtk::ALIGN_CENTER);
	all->signal_clicked().connect([this]() {
		if (Gtk::Window* top = dynamic_cast<Gtk::Window*>(get_toplevel())) Dialog_WhatsNew::open(*top);
	});
	title(N_("New in this version"), all)->set_margin_top(28);

	// This version's highlights, as small cards
	auto news = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 14));
	news->set_homogeneous(true);
	news->set_margin_top(20);
	static const char* kCards[] = { "lb-novidades-cartao-onda", "lb-novidades-cartao-xsheet", "lb-novidades-cartao-nos" };
	static const char* kArt[] = { "wave", "xsheet", "nodes" };
	const std::vector<Dialog_WhatsNew::Item> items = Dialog_WhatsNew::highlights();
	for (size_t i = 0; i < std::min<size_t>(3, items.size()); ++i) {
		const Dialog_WhatsNew::Item item = items[i];
		auto card = flat_button("lb-novidades-cartao");
		add_class(*card, kCards[i]);
		add_class(*card, "lb-boas-vindas-novidade");
		card->set_size_request(-1, 204);
		auto box = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 0));
		auto art = Gtk::manage(new Gtk::DrawingArea());
		art->set_size_request(-1, 76);
		const std::string name = item.icon.empty() ? std::string(kArt[i]) : item.icon;
		art->signal_draw().connect([art, name](const Cairo::RefPtr<Cairo::Context>& cr) {
			const double w = art->get_allocated_width(), h = art->get_allocated_height();
			const double scale = std::min(w/300.0, h/76.0);
			cr->translate((w - 300*scale)/2, (h - 100*scale)/2);
			cr->scale(scale, scale);
			Dialog_WhatsNew::draw_art(cr, name);
			return true;
		});
		box->pack_start(*art, false, false, 0);
		auto words = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 4));
		words->set_valign(Gtk::ALIGN_END);
		auto t = Gtk::manage(new Gtk::Label(item.title));
		add_class(*t, "lb-boas-vindas-novidade-titulo");
		t->set_halign(Gtk::ALIGN_START);
		auto d = Gtk::manage(new Gtk::Label(item.text));
		add_class(*d, "lb-boas-vindas-novidade-texto");
		d->set_halign(Gtk::ALIGN_START);
		d->set_xalign(0);
		d->set_line_wrap(true);
		words->pack_start(*t, false, false, 0);
		words->pack_start(*d, false, false, 0);
		box->pack_end(*words, false, false, 0);
		card->add(*box);
		card->signal_clicked().connect([this]() {
			if (Gtk::Window* top = dynamic_cast<Gtk::Window*>(get_toplevel())) Dialog_WhatsNew::open(*top);
		});
		news->pack_start(*card, true, true, 0);
	}
	col->pack_start(*news, false, false, 0);

	auto credit = Gtk::manage(new Gtk::Label(_("Based on Synfig Studio. GPL-3.0 license.")));
	add_class(*credit, "lb-boas-vindas-credito");
	credit->set_halign(Gtk::ALIGN_START);
	credit->set_margin_top(28);
	credit->set_margin_bottom(14);
	col->pack_end(*credit, false, false, 0);
	return scroll;
}

void
WelcomeScreen::set_states()
{
	auto mark = [](const std::vector<Gtk::Button*>& list, int active, bool ends) {
		for (size_t i = 0; i < list.size(); ++i) {
			auto ctx = list[i]->get_style_context();
			if (int(i) == active) ctx->add_class("ativo"); else ctx->remove_class("ativo");
			if (ends && i == 0) ctx->add_class("primeiro");
			if (ends && i + 1 == list.size()) ctx->add_class("ultimo");
			list[i]->queue_draw();
		}
	};
	mark(format_buttons_, format_, false);
	mark(fps_buttons_, fps_, true);
}

void
WelcomeScreen::refresh()
{
	for (Gtk::Widget* w : recent_->get_children()) { recent_->remove(*w); delete w; }
	std::vector<std::string> files;
	for (const filesystem::Path& p : App::get_recent_files()) {
		if (files.size() >= kShown) break;
		if (Glib::file_test(p.u8string(), Glib::FILE_TEST_IS_REGULAR)) files.push_back(p.u8string());
	}
	// Only the thumbnails on the screen stay in memory
	for (auto it = thumbs_.begin(); it != thumbs_.end();)
		it = std::find(files.begin(), files.end(), it->first) == files.end() ? thumbs_.erase(it) : std::next(it);
	pending_.clear();
	const long long now = (long long)std::time(nullptr);
	for (size_t i = 0; i < files.size(); ++i) {
		const std::string file = files[i];
		auto card = flat_button("lb-boas-vindas-recente");
		if (i == 0) add_class(*card, "ultimo-aberto");
		auto col = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 2));
		auto thumb = Gtk::manage(new Gtk::DrawingArea());
		thumb->set_size_request(-1, 212);
		const bool latest = i == 0;
		thumb->signal_draw().connect([this, thumb, file, latest](const Cairo::RefPtr<Cairo::Context>& cr) {
			const double w = thumb->get_allocated_width(), h = thumb->get_allocated_height();
			if (latest) {
				// The scene opened last has a pink ring
				rounded(cr, 0, 0, w, h, 32);
				Gdk::Cairo::set_source_rgba(cr, lullaby_icons::theme_color(*thumb, "lb_rosa", "#E596C4"));
				cr->fill();
				rounded(cr, 4, 4, w - 8, h - 8, 28);
				Gdk::Cairo::set_source_rgba(cr, lullaby_icons::theme_color(*thumb, "lb_fundo", "#0C181C"));
				cr->fill();
			}
			const double inset = latest ? 8 : 0;
			rounded(cr, inset, inset, w - 2*inset, h - 2*inset, latest ? 24 : 28);
			cr->clip();
			Gdk::Cairo::set_source_rgba(cr, lullaby_icons::theme_color(*thumb, "lb_controle", "#29454E"));
			cr->paint();
			auto found = thumbs_.find(file);
			if (is_harmony(file)) {
				// Opening a rig only for its picture would take long: the card says what it is
				auto layout = thumb->create_pango_layout(_("Harmony scene"));
				layout->set_font_description(Pango::FontDescription("Fredoka SemiBold 18"));
				int lw = 0, lh = 0;
				layout->get_pixel_size(lw, lh);
				Gdk::Cairo::set_source_rgba(cr, lullaby_icons::theme_color(*thumb, "lb_texto_2", "#9FB5BA"));
				cr->move_to((w - lw)/2, (h - lh)/2);
				layout->show_in_cairo_context(cr);
			} else if (found != thumbs_.end() && found->second) {
				// Cover the card with the scene's first frame
				const double sw = found->second->get_width(), sh = found->second->get_height();
				const double scale = std::max((w - 2*inset)/sw, (h - 2*inset)/sh);
				cr->translate(w/2 - sw*scale/2, h/2 - sh*scale/2);
				cr->scale(scale, scale);
				cr->set_source(found->second, 0, 0);
				cr->paint();
			}
			return true;
		});
		col->pack_start(*thumb, false, false, 0);
		std::string name = Glib::path_get_basename(file);
		for (const char* ext : { ".sifz", ".sif", ".sfg" }) {
			const size_t n = std::string(ext).size();
			if (name.size() > n && name.compare(name.size() - n, n, ext) == 0) { name.erase(name.size() - n); break; }
		}
		auto l = Gtk::manage(new Gtk::Label(name));
		add_class(*l, "lb-boas-vindas-recente-nome");
		l->set_halign(Gtk::ALIGN_START);
		l->set_ellipsize(Pango::ELLIPSIZE_END);
		l->set_margin_start(8);
		l->set_margin_top(10);
		long long modified = now;
		try {
			Glib::RefPtr<Gio::FileInfo> info = Gio::File::create_for_path(file)->query_info(G_FILE_ATTRIBUTE_TIME_MODIFIED);
			modified = (long long)info->get_attribute_uint64(G_FILE_ATTRIBUTE_TIME_MODIFIED);
		} catch (...) {}
		auto d = Gtk::manage(new Gtk::Label(when(modified, now)));
		add_class(*d, "lb-boas-vindas-recente-data");
		d->set_halign(Gtk::ALIGN_START);
		d->set_margin_start(8);
		col->pack_start(*l, false, false, 0);
		col->pack_start(*d, false, false, 0);
		card->add(*col);
		card->set_tooltip_text(file);
		card->signal_clicked().connect([file]() { App::open_recent(filesystem::Path(file)); });
		recent_->attach(*card, int(i % 3), int(i / 3), 1, 1);
		if (!thumbs_.count(file) && !is_harmony(file)) pending_.push_back(file);
	}
	if (files.empty()) {
		auto none = Gtk::manage(new Gtk::Label(_("The scenes you open show here.")));
		add_class(*none, "lb-boas-vindas-recente-data");
		none->set_halign(Gtk::ALIGN_START);
		recent_->attach(*none, 0, 0, 3, 1);
	}
	recent_->show_all();
	// One thumbnail at a time, while the screen is idle
	thumb_idle_.disconnect();
	if (!pending_.empty())
		thumb_idle_ = Glib::signal_idle().connect(sigc::mem_fun(*this, &WelcomeScreen::make_next_thumbnail), Glib::PRIORITY_LOW);
}

bool
WelcomeScreen::make_next_thumbnail()
{
	if (pending_.empty()) return false;
	const std::string file = pending_.front();
	pending_.erase(pending_.begin());
	Cairo::RefPtr<Cairo::ImageSurface> surface;
	const std::string cache = thumbnail_cache(file);
	if (!cache.empty() && Glib::file_test(cache, Glib::FILE_TEST_IS_REGULAR)) {
		try { surface = Cairo::ImageSurface::create_from_png(cache); } catch (...) {}
	}
	if (!surface) {
		surface = render_thumbnail(file);
		if (surface && !cache.empty()) {
			try { surface->write_to_png(cache); } catch (...) {}
		}
	}
	thumbs_[file] = surface;
	queue_draw();
	return !pending_.empty();
}

std::string
WelcomeScreen::thumbnail_cache(const std::string& file)
{
	// One small PNG per scene and version of it, in Lullaby's folder; the 60 newest stay
	long long modified = 0;
	try {
		Glib::RefPtr<Gio::FileInfo> info = Gio::File::create_for_path(file)->query_info(G_FILE_ATTRIBUTE_TIME_MODIFIED);
		modified = (long long)info->get_attribute_uint64(G_FILE_ATTRIBUTE_TIME_MODIFIED);
	} catch (...) { return std::string(); }
	const std::string folder = Glib::build_filename(synfigapp::Main::get_user_app_directory().u8string(), "thumbnails");
	if (!Glib::file_test(folder, Glib::FILE_TEST_IS_DIR) && g_mkdir_with_parents(folder.c_str(), 0700) != 0) return std::string();
	const std::string key = Glib::Checksum::compute_checksum(Glib::Checksum::CHECKSUM_SHA1, file + "|" + std::to_string(modified));
	try {
		std::vector<std::pair<long long, std::string>> old;
		Glib::Dir dir(folder);
		for (const std::string& name : dir) {
			const std::string path = Glib::build_filename(folder, name);
			Glib::RefPtr<Gio::FileInfo> info = Gio::File::create_for_path(path)->query_info(G_FILE_ATTRIBUTE_TIME_MODIFIED);
			old.push_back({ (long long)info->get_attribute_uint64(G_FILE_ATTRIBUTE_TIME_MODIFIED), path });
		}
		if (old.size() > 60) {
			std::sort(old.begin(), old.end());
			for (size_t i = 0; i + 60 < old.size(); ++i) ::g_remove(old[i].second.c_str());
		}
	} catch (...) {}
	return Glib::build_filename(folder, key + ".png");
}

Cairo::RefPtr<Cairo::ImageSurface>
WelcomeScreen::render_thumbnail(const std::string& file)
{
	try {
		FileSystem::Handle container = CanvasFileNaming::make_filesystem_container(file, 0);
		if (!container) return Cairo::RefPtr<Cairo::ImageSurface>();
		FileSystem::Handle fs = CanvasFileNaming::make_filesystem(container);
		String errors, warnings;
		Canvas::Handle canvas = open_canvas_as(fs->get_identifier(CanvasFileNaming::project_file(file)), file, errors, warnings);
		if (!canvas) return Cairo::RefPtr<Cairo::ImageSurface>();
		std::vector<Layer::Handle> layers(canvas->begin(), canvas->end());
		const RendDesc& rd = canvas->rend_desc();
		// 640 pixels wide is enough for a card of 306
		const int w = 640, h = std::max(1, int(std::round(640.0*rd.get_h()/std::max(1, rd.get_w()))));
		return ::lullaby::render_layers(canvas, layers, rd.get_time_start(), Rect(rd.get_tl(), rd.get_br()), w, h);
	} catch (...) {
		synfig::warning("Welcome: no thumbnail for %s", file.c_str());
	}
	return Cairo::RefPtr<Cairo::ImageSurface>();
}

void
WelcomeScreen::create_project()
{
	// The chosen format and frame rate, for this project only
	const Format& f = formats()[format_];
	const int w = App::preferred_x_size, h = App::preferred_y_size;
	const float fps = App::preferred_fps;
	App::preferred_x_size = f.w;
	App::preferred_y_size = f.h;
	App::preferred_fps = float(kFps[fps_]);
	App::new_instance();
	App::preferred_x_size = w;
	App::preferred_y_size = h;
	App::preferred_fps = fps;
}

void
WelcomeScreen::open_file()
{
	App::dialog_open();
}
