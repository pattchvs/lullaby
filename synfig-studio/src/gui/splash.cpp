/* === S Y N F I G ========================================================= */
/*!	\file splash.cpp
**	\brief writeme
**
**	\legal
**	Copyright (c) 2002-2005 Robert B. Quattlebaum Jr., Adrian Bentley
**	Copyright (c) 2007 Chris Moore
**	Copyright (c) 2008 Paul Wise
**
**	This file is part of Synfig.
**
**	Synfig is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 2 of the License, or
**	(at your option) any later version.
**
**	Synfig is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with Synfig.  If not, see <https://www.gnu.org/licenses/>.
**	\endlegal
**
** ========================================================================= */

/* === H E A D E R S ======================================================= */

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "splash.h"

// Defines VERSION
#include <autorevision.h>

#include <string>

#include <algorithm>
#include <cmath>

#include <gdkmm/general.h>
#include <glibmm/markup.h>
#include <gtkmm/drawingarea.h>

#include <gui/app.h>
#include <gui/localization.h>
#include <gui/resourcehelper.h>
#include <synfigapp/whatsnew.h>

#include <synfig/general.h>
#include <synfig/string_helper.h>

#endif

using namespace studio;

/* === M A C R O S ========================================================= */

#ifndef VERSION
#define VERSION	"unknown"
#endif

#ifndef IMAGE_EXT
#	define IMAGE_EXT	"png"
#endif

/* === G L O B A L S ======================================================= */

/* === P R O C E D U R E S ================================================= */

class studio::SplashProgress : public synfig::ProgressCallback
{
	Splash &splash;

public:

	SplashProgress(Splash &splash):splash(splash) { }

	virtual bool task(const std::string &task)
	{
		splash.set_task(task);

		synfig::info(task);

		studio::App::process_all_events();
		return true;
	}

	virtual bool error(const std::string &task)
	{
		splash.set_task(_("ERROR:")+task);

		synfig::error(task);

		studio::App::process_all_events();
		return true;
	}

	virtual bool warning(const std::string &task)
	{
		splash.set_task(_("WARNING:")+task);

		synfig::warning(task);

		studio::App::process_all_events();
		return true;
	}

	virtual bool amount_complete(int current, int total)
	{
		splash.set_fraction(total > 0 ? double(current)/total : 0.0);

		studio::App::process_all_events();
		return true;
	}
}; // END of class SplashProgress

/* === M E T H O D S ======================================================= */

Splash::Splash():
	Gtk::Window(Gtk::WINDOW_TOPLEVEL),
	area_(manage(new Gtk::DrawingArea())),
	fraction_(0.0)
{
	// The art is drawn at twice the window size, so it stays sharp on HiDPI screens
	try {
		art_ = Gdk::Pixbuf::create_from_file(ResourceHelper::get_image_path() + "/splash_screen." IMAGE_EXT);
	} catch (...) {
		synfig::warning("Unable to open the splash image");
	}
	area_->set_size_request(480, 300);
	area_->signal_draw().connect(sigc::mem_fun(*this, &Splash::draw));
	area_->show();
	add(*area_);

	// Set up the parameters for this pop-up window
	set_title(LULLABY_PRODUCT_NAME " " VERSION);
	set_modal(false);
	set_decorated(false);
	property_window_position().set_value(Gtk::WIN_POS_CENTER);
	set_resizable(false);
	set_type_hint(Gdk::WINDOW_TYPE_HINT_SPLASHSCREEN);
	set_auto_startup_notification(false);
	try {
		set_icon_name("synfig_icon");
	} catch(...) {
		synfig::warning("Unable to open synfig icon for Splash");
	}

	// Once the splash is shown, we want startup stuff to continue as normal
	signal_map().connect(sigc::mem_fun(*this, &Splash::enable_startup_notification));

	cb=new SplashProgress(*this);
}

void
Splash::set_task(const std::string &task)
{
	task_ = task;
	area_->queue_draw();
}

void
Splash::set_fraction(double fraction)
{
	fraction_ = std::max(0.0, std::min(1.0, fraction));
	area_->queue_draw();
}

bool
Splash::draw(const Cairo::RefPtr<Cairo::Context> &cr)
{
	const double w = area_->get_allocated_width(), h = area_->get_allocated_height();
	// Brand blue under the art, also when the image is missing
	cr->set_source_rgb(0x73/255.0, 0xA7/255.0, 0xB3/255.0);
	cr->paint();
	if (art_) {
		cr->save();
		cr->scale(w / art_->get_width(), h / art_->get_height());
		Gdk::Cairo::set_source_pixbuf(cr, art_, 0, 0);
		cr->paint();
		cr->restore();
	}

	// Ink text on the blue (brand/BRAND.md): version under the logo, the task at the bottom
	auto text = [&](const std::string &markup, double y, const char *font) {
		auto layout = area_->create_pango_layout("");
		layout->set_markup(markup);
		layout->set_font_description(Pango::FontDescription(font));
		layout->set_width(int((w - 48) * PANGO_SCALE));
		layout->set_ellipsize(Pango::ELLIPSIZE_END);
		layout->set_alignment(Pango::ALIGN_CENTER);
		cr->set_source_rgb(0x1F/255.0, 0x3A/255.0, 0x42/255.0);
		cr->move_to(24, y);
		layout->show_in_cairo_context(cr);
	};
	text(Glib::Markup::escape_text(synfig::strprintf(_("Version %s"), synfigapp::WhatsNew::get_version().c_str())), 196, "Nunito Bold 11");
	text(Glib::Markup::escape_text(task_), h - 56, "Nunito 9");

	// Progress: a cream track with the pink fill, both rounded
	auto bar = [&](double x, double y, double bw, double bh) {
		const double r = bh / 2;
		cr->begin_new_sub_path();
		cr->arc(x + bw - r, y + r, r, -M_PI / 2, M_PI / 2);
		cr->arc(x + r, y + r, r, M_PI / 2, 3 * M_PI / 2);
		cr->close_path();
	};
	const double bx = 96, by = h - 28, bw = w - 192, bh = 6;
	bar(bx, by, bw, bh);
	cr->set_source_rgba(0xFF/255.0, 0xF7/255.0, 0xEE/255.0, 0.55);
	cr->fill();
	if (fraction_ > 0) {
		bar(bx, by, std::max(bh, bw * fraction_), bh);
		cr->set_source_rgb(0xE5/255.0, 0x96/255.0, 0xC4/255.0);
		cr->fill();
	}
	return true;
}

Splash::~Splash()
{
	delete cb;
}

synfig::ProgressCallback *
Splash::get_callback()
{
	return cb;
}

void
Splash::enable_startup_notification(){
	set_auto_startup_notification(true);
}
