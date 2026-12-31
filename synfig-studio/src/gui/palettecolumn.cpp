/* === S Y N F I G ========================================================= */
/*!	\file palettecolumn.cpp
**	\brief The colours beside the stage in the Pérola Drawing screen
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

#include <gui/palettecolumn.h>

#include <cmath>

#include <gdkmm/general.h>
#include <glibmm/main.h>
#include <gtkmm/button.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/label.h>
#include <gtkmm/scrolledwindow.h>

#include <gui/app.h>
#include <gui/localization.h>
#include <gui/lullaby_icons.h>
#include <gui/modules/mod_palette/dock_paledit.h>
#include <synfigapp/main.h>

#endif

using namespace studio;

namespace {

// The current colour of the design: a 60 x 60 scalloped disc (screen 06, its own path)
const char* kScallop = "M30.0 1.0L31.9 1.4L33.6 2.4L35.2 3.8L36.6 5.3L37.9 6.6L39.3 7.5L40.9 7.9L42.8 7.9L44.8 7.8L46.9 7.9L48.9 8.4L50.5 9.5L51.6 11.1L52.1 13.1L52.2 15.2L52.1 17.2L52.1 19.1L52.5 20.7L53.4 22.1L54.7 23.4L56.2 24.8L57.6 26.4L58.6 28.1L59.0 30.0L58.6 31.9L57.6 33.6L56.2 35.2L54.7 36.6L53.4 37.9L52.5 39.3L52.1 40.9L52.1 42.8L52.2 44.8L52.1 46.9L51.6 48.9L50.5 50.5L48.9 51.6L46.9 52.1L44.8 52.2L42.8 52.1L40.9 52.1L39.3 52.5L37.9 53.4L36.6 54.7L35.2 56.2L33.6 57.6L31.9 58.6L30.0 59.0L28.1 58.6L26.4 57.6L24.8 56.2L23.4 54.7L22.1 53.4L20.7 52.5L19.1 52.1L17.2 52.1L15.2 52.2L13.1 52.1L11.1 51.6L9.5 50.5L8.4 48.9L7.9 46.9L7.8 44.8L7.9 42.8L7.9 40.9L7.5 39.3L6.6 37.9L5.3 36.6L3.8 35.2L2.4 33.6L1.4 31.9L1.0 30.0L1.4 28.1L2.4 26.4L3.8 24.8L5.3 23.4L6.6 22.1L7.5 20.7L7.9 19.1L7.9 17.2L7.8 15.2L7.9 13.1L8.4 11.1L9.5 9.5L11.1 8.4L13.1 7.9L15.2 7.8L17.2 7.9L19.1 7.9L20.7 7.5L22.1 6.6L23.4 5.3L24.8 3.8L26.4 2.4L28.1 1.4Z";

// A number of the path, always with a dot (strtod follows the locale: "30.5" stops at the dot in pt_BR)
double
read_number(const char*& p)
{
	while (*p == ' ' || *p == ',') ++p;
	double sign = 1, value = 0, scale = 1;
	if (*p == '-') { sign = -1; ++p; }
	while (*p >= '0' && *p <= '9') value = value*10 + (*p++ - '0');
	if (*p == '.') {
		++p;
		while (*p >= '0' && *p <= '9') { scale /= 10; value += (*p++ - '0')*scale; }
	}
	return sign*value;
}

void
scallop_path(const Cairo::RefPtr<Cairo::Context>& cr, double scale)
{
	const char* p = kScallop;
	while (*p) {
		const char op = *p;
		if (op == 'M' || op == 'L') {
			++p;
			const double x = read_number(p);
			const double y = read_number(p);
			if (op == 'M') cr->move_to(x*scale, y*scale); else cr->line_to(x*scale, y*scale);
		} else {
			if (op == 'Z') cr->close_path();
			++p;
		}
	}
}

bool
same_colour(const synfig::Color& a, const synfig::Color& b)
{
	return std::fabs(a.get_r() - b.get_r()) < 0.004 && std::fabs(a.get_g() - b.get_g()) < 0.004
	    && std::fabs(a.get_b() - b.get_b()) < 0.004;
}

class Swatch : public Gtk::DrawingArea
{
public:
	Swatch(const synfig::Color& colour, bool current) : colour_(colour), current_(current)
	{
		set_size_request(56, 56);
	}
protected:
	bool on_draw(const Cairo::RefPtr<Cairo::Context>& cr) override
	{
		const double w = get_allocated_width(), h = get_allocated_height();
		const synfig::Color c = colour_.clamped();
		// Palette colours are linear; the screen wants them gamma corrected like the Palette panel
		const synfig::Color shown = App::get_selected_canvas_gamma().get_inverted().apply(c);
		if (current_) {
			cr->save();
			cr->translate((w - 60*56.0/60)/2, (h - 56)/2);
			scallop_path(cr, 56.0/60);
			cr->set_source_rgb(shown.get_r(), shown.get_g(), shown.get_b());
			cr->fill();
			cr->restore();
		} else {
			cr->arc(w/2, h/2, 23, 0, 2*M_PI);
			cr->set_source_rgb(shown.get_r(), shown.get_g(), shown.get_b());
			cr->fill_preserve();
			Gdk::RGBA ring;
			if (!get_style_context()->lookup_color("lb_texto_2", ring)) ring.set("#C2D2D6");
			Gdk::Cairo::set_source_rgba(cr, ring);
			cr->set_line_width(1);
			cr->stroke();
		}
		return true;
	}
private:
	synfig::Color colour_;
	bool current_;
};

} // namespace

PaletteColumn::PaletteColumn():
	Gtk::Box(Gtk::ORIENTATION_VERTICAL, 6)
{
	get_style_context()->add_class("lb-paleta-coluna");
	set_size_request(96, -1);
	set_hexpand(false);

	auto title = Gtk::manage(new Gtk::Label(_("Colour")));
	title->get_style_context()->add_class("lb-paleta-titulo");
	title->set_margin_bottom(6);
	pack_start(*title, false, false, 0);

	// Many colours scroll; the column keeps its width
	auto scroll = Gtk::manage(new Gtk::ScrolledWindow());
	scroll->set_policy(Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
	scroll->set_propagate_natural_height(true);
	swatches_ = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 6));
	swatches_->set_halign(Gtk::ALIGN_CENTER);
	scroll->add(*swatches_);
	pack_start(*scroll, false, true, 0);

	auto add = Gtk::manage(new Gtk::Button());
	add->set_relief(Gtk::RELIEF_NONE);
	add->set_focus_on_click(false);
	add->get_style_context()->add_class("lb-paleta-mais");
	add->set_halign(Gtk::ALIGN_CENTER);
	add->set_margin_top(8);
	add->set_tooltip_text(_("Add colour"));
	add->add(*lullaby_icons::make_icon("plus", 20));
	add->signal_clicked().connect([this]() {
		// The outline colour joins the palette (the Palette panel keeps and saves it)
		if (Dock_PalEdit* dock = Dock_PalEdit::get_instance()) {
			synfig::Palette p = dock->get_palette();
			p.push_back(synfig::PaletteItem(synfigapp::Main::get_outline_color()));
			dock->set_palette(p);
		} else {
			fallback_.push_back(synfig::PaletteItem(synfigapp::Main::get_outline_color()));
		}
		Glib::signal_idle().connect_once([this]() { refresh(); });
	});
	pack_start(*add, false, false, 0);

	// Until a Palette panel exists: the colours of the design
	for (const char* hex : { "#D94F45", "#F7E7CF", "#F0B035", "#D8922A", "#CF8C5E", "#B87449",
	                         "#35211F", "#3B2E4A", "#D9483B", "#A93228", "#E6EAE8", "#5E94A3" }) {
		Gdk::RGBA rgba(hex);
		synfig::Color c(rgba.get_red(), rgba.get_green(), rgba.get_blue(), 1.0);
		fallback_.push_back(synfig::PaletteItem(App::get_selected_canvas_gamma().apply(c)));
	}

	// Rebuilt when idle: a click on a colour changes the colour inside its own button's handler
	auto later = [this]() {
		if (refresh_queued_) return;
		refresh_queued_ = true;
		Glib::signal_idle().connect_once([this]() { refresh_queued_ = false; refresh(); });
	};
	synfigapp::Main::signal_outline_color_changed().connect(later);
	if (Dock_PalEdit* dock = Dock_PalEdit::get_instance())
		const_cast<sigc::signal<void>&>(dock->signal_changed()).connect(later);
	signal_map().connect(sigc::mem_fun(*this, &PaletteColumn::refresh));

	title->show();
	scroll->show_all();
	add->show_all();
}

const synfig::Palette&
PaletteColumn::palette() const
{
	Dock_PalEdit* dock = Dock_PalEdit::get_instance();
	return dock && !dock->get_palette().empty() ? dock->get_palette() : fallback_;
}

void
PaletteColumn::refresh()
{
	if (!get_mapped()) return;
	for (Gtk::Widget* w : swatches_->get_children()) {
		swatches_->remove(*w);
		delete w;
	}
	const synfig::Color current = synfigapp::Main::get_outline_color();
	// Of the default palette: the design's colours and those added later, not Synfig's ramps
	Dock_PalEdit* dock = Dock_PalEdit::get_instance();
	const size_t design = dock && &palette() == &dock->get_palette() ? dock->get_design_colours() : 0;
	const size_t added_from = design ? dock->get_default_size() : 0;
	size_t index = 0;
	for (const synfig::PaletteItem& item : palette()) {
		const size_t i = index++;
		if (design && i >= design && i < added_from) continue;
		const synfig::Color colour = item.color;
		auto b = new Gtk::Button();
		b->set_relief(Gtk::RELIEF_NONE);
		b->set_focus_on_click(false);
		b->get_style_context()->add_class("lb-paleta-cor");
		b->set_tooltip_text(item.name.empty() ? Glib::ustring(_("Colour")) : Glib::ustring(item.name));
		b->add(*Gtk::manage(new Swatch(colour, same_colour(colour, current))));
		b->signal_clicked().connect([colour]() {
			// Lines, brush strokes and fills of the drawing tools use it
			synfigapp::Main::set_outline_color(colour);
			synfigapp::Main::set_fill_color(colour);
		});
		swatches_->pack_start(*b, false, false, 0);
	}
	swatches_->show_all();
}
