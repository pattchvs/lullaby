/* === S Y N F I G ========================================================= */
/*!	\file stage_compare.cpp
**	\brief The Compositing screen's before/after split over the stage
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

#include <gui/stage_compare.h>

#include <algorithm>
#include <cmath>

#include <gdkmm/general.h>
#include <glibmm/main.h>
#include <pangomm/layout.h>

#include <gui/canvasview.h>
#include <gui/docks/dock_effects.h>
#include <gui/localization.h>
#include <gui/lullaby_icons.h>
#include <gui/lullaby_render.h>
#include <gui/workarea.h>
#include <synfig/canvas.h>
#include <synfigapp/canvasinterface.h>

#endif

using namespace synfig;
using namespace studio;

namespace {
const char* kHandle = "M28.0 1.0L29.6 1.3L31.0 2.2L32.3 3.4L33.5 4.7L34.7 5.8L35.8 6.4L37.2 6.7L38.8 6.6L40.5 6.4L42.3 6.3L44.0 6.6L45.4 7.3L46.3 8.6L46.9 10.2L47.1 11.9L47.2 13.7L47.4 15.2L47.9 16.5L48.8 17.6L50.0 18.5L51.5 19.5L52.9 20.5L54.0 21.8L54.6 23.3L54.5 24.9L53.9 26.5L53.0 28.0L51.9 29.4L51.1 30.7L50.6 32.0L50.6 33.4L51.0 34.9L51.5 36.5L51.9 38.3L51.9 40.0L51.4 41.5L50.3 42.7L48.8 43.5L47.1 44.1L45.4 44.4L43.9 44.9L42.8 45.6L41.9 46.6L41.2 48.0L40.5 49.6L39.7 51.2L38.6 52.5L37.2 53.4L35.7 53.6L34.0 53.3L32.3 52.6L30.8 51.8L29.4 51.2L28.0 51.0L26.6 51.2L25.2 51.8L23.7 52.6L22.0 53.3L20.3 53.6L18.8 53.4L17.4 52.5L16.3 51.2L15.5 49.6L14.8 48.0L14.1 46.6L13.2 45.6L12.1 44.9L10.6 44.4L8.9 44.1L7.2 43.5L5.7 42.7L4.6 41.5L4.1 40.0L4.1 38.3L4.5 36.5L5.0 34.9L5.4 33.4L5.4 32.0L4.9 30.7L4.1 29.4L3.0 28.0L2.1 26.5L1.5 24.9L1.4 23.3L2.0 21.8L3.1 20.5L4.5 19.5L6.0 18.5L7.2 17.6L8.1 16.5L8.6 15.2L8.8 13.7L8.9 11.9L9.1 10.2L9.7 8.6L10.6 7.3L12.0 6.6L13.7 6.3L15.5 6.4L17.2 6.6L18.8 6.7L20.2 6.4L21.3 5.8L22.5 4.7L23.7 3.4L25.0 2.2L26.4 1.3Z";
const char* kArrows = "M22 21l-7 7 7 7M34 21l7 7-7 7";
const int kMaxWidth = 1280; //!< the plain picture is at most this wide: about 3.7 MB
}

StageCompare::StageCompare(CanvasView& view, Gtk::Overlay& stage):
	view_(view)
{
	picture_ = Gtk::manage(new Gtk::DrawingArea());
	picture_->signal_draw().connect(sigc::mem_fun(*this, &StageCompare::draw_picture));
	picture_->set_no_show_all(true);
	stage.add_overlay(*picture_);
	stage.set_overlay_pass_through(*picture_, true);

	handle_ = Gtk::manage(new Gtk::DrawingArea());
	handle_->set_size_request(56, 56);
	handle_->set_halign(Gtk::ALIGN_START);
	handle_->set_valign(Gtk::ALIGN_START);
	handle_->set_tooltip_text(_("Drag to compare the scene with and without its effects"));
	handle_->add_events(Gdk::BUTTON_PRESS_MASK | Gdk::BUTTON_RELEASE_MASK | Gdk::POINTER_MOTION_MASK);
	handle_->signal_draw().connect(sigc::mem_fun(*this, &StageCompare::draw_handle));
	handle_->signal_realize().connect([this]() {
		if (auto w = handle_->get_window())
			w->set_cursor(Gdk::Cursor::create(handle_->get_display(), "ew-resize"));
	});
	handle_->set_no_show_all(true);
	stage.add_overlay(*handle_);
	drag_ = Gtk::GestureDrag::create(*handle_);
	drag_->signal_drag_begin().connect([this](double, double) { drag_split_ = split_; });
	drag_->signal_drag_update().connect([this](double dx, double) {
		double x0, y0, x1, y1;
		if (!frame_on_screen(x0, y0, x1, y1) || x1 - x0 < 10) return;
		split_ = std::max(0.0, std::min(1.0, drag_split_ + dx / (x1 - x0)));
		place_handle();
		picture_->queue_draw();
	});

	WorkArea* wa = view_.get_work_area();
	etl::loose_handle<synfigapp::CanvasInterface> ci = view_.canvas_interface();
	auto stale = [this]() { dirty_ = true; queue_render(); };
	connections_.push_back(ci->signal_layer_param_changed().connect(sigc::hide(sigc::hide(stale))));
	connections_.push_back(ci->signal_layer_status_changed().connect(sigc::hide(sigc::hide([this]() { refresh(); }))));
	connections_.push_back(ci->signal_layer_inserted().connect(sigc::hide(sigc::hide([this]() { refresh(); }))));
	connections_.push_back(ci->signal_layer_removed().connect(sigc::hide([this]() { refresh(); })));
	connections_.push_back(view_.time_model()->signal_time_changed().connect(stale));
	if (wa) {
		connections_.push_back(wa->signal_view_window_changed().connect([this]() {
			place_handle(); picture_->queue_draw(); queue_render(); }));
		connections_.push_back(wa->get_drawing_area()->signal_size_allocate().connect(sigc::hide([this]() {
			place_handle(); queue_render(); })));
	}
}

StageCompare::~StageCompare()
{
	for (sigc::connection& c : connections_) c.disconnect();
}

void
StageCompare::set_mode(bool compositing)
{
	compositing_ = compositing;
	refresh();
}

bool
StageCompare::has_effects() const
{
	Canvas::Handle canvas = view_.get_canvas();
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it)
		if ((*it)->active() && Dock_Effects::is_effect(*it)) return true;
	return false;
}

void
StageCompare::refresh()
{
	const bool on = compositing_ && has_effects();
	picture_->set_visible(on);
	handle_->set_visible(on);
	if (!on) { plain_.clear(); return; }
	dirty_ = true;
	place_handle();
	queue_render();
	picture_->queue_draw();
}

bool
StageCompare::frame_on_screen(double& x0, double& y0, double& x1, double& y1) const
{
	WorkArea* wa = const_cast<CanvasView&>(view_).get_work_area();
	if (!wa || !wa->get_drawing_area() || !picture_->get_realized()) return false;
	const RendDesc& rd = view_.get_canvas()->rend_desc();
	const Point a = wa->comp_to_screen_coords(rd.get_tl()), b = wa->comp_to_screen_coords(rd.get_br());
	int ax, ay, bx, by;
	if (!wa->get_drawing_area()->translate_coordinates(*picture_, int(std::round(std::min(a[0], b[0]))),
		int(std::round(std::min(a[1], b[1]))), ax, ay)) return false;
	wa->get_drawing_area()->translate_coordinates(*picture_, int(std::round(std::max(a[0], b[0]))),
		int(std::round(std::max(a[1], b[1]))), bx, by);
	x0 = ax; y0 = ay; x1 = bx; y1 = by;
	return x1 > x0 && y1 > y0;
}

void
StageCompare::place_handle()
{
	double x0, y0, x1, y1;
	if (!frame_on_screen(x0, y0, x1, y1)) return;
	const double x = x0 + split_ * (x1 - x0);
	handle_->set_margin_start(std::max(0, int(std::round(x - 28))));
	handle_->set_margin_top(std::max(0, int(std::round((y0 + y1) / 2 - 28))));
}

void
StageCompare::queue_render()
{
	if (queued_ || !picture_->get_visible()) return;
	queued_ = true;
	// After the stage itself: low priority, and once for a burst of changes
	Glib::signal_timeout().connect_once([this]() { queued_ = false; render_plain(); }, 120, Glib::PRIORITY_LOW);
}

void
StageCompare::render_plain()
{
	double x0, y0, x1, y1;
	if (!picture_->get_visible() || !frame_on_screen(x0, y0, x1, y1)) return;
	const int w = std::min(kMaxWidth, int(std::round(x1 - x0)));
	const int h = std::max(1, int(std::round(w * (y1 - y0) / std::max(1.0, x1 - x0))));
	const Time t = view_.get_time();
	if (!dirty_ && plain_ && w == plain_w_ && h == plain_h_ && t == plain_time_) return;
	Canvas::Handle canvas = view_.get_canvas();
	std::vector<Layer::Handle> layers;
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it)
		if ((*it)->active() && !Dock_Effects::is_effect(*it)) layers.push_back(*it);
	const RendDesc& rd = canvas->rend_desc();
	const Rect src(std::min(rd.get_tl()[0], rd.get_br()[0]), std::min(rd.get_tl()[1], rd.get_br()[1]),
	               std::max(rd.get_tl()[0], rd.get_br()[0]), std::max(rd.get_tl()[1], rd.get_br()[1]));
	plain_ = ::lullaby::render_layers(canvas, layers, t, src, w, h);
	plain_w_ = w; plain_h_ = h; plain_time_ = t;
	dirty_ = false;
	picture_->queue_draw();
}

bool
StageCompare::draw_picture(const Cairo::RefPtr<Cairo::Context>& cr)
{
	double x0, y0, x1, y1;
	if (!frame_on_screen(x0, y0, x1, y1)) return false;
	const double split = x0 + split_ * (x1 - x0);
	auto colour = [this](const char* name, const char* fallback) { return lullaby_icons::theme_color(*picture_, name, fallback); };
	const Gdk::RGBA rosa = colour("lb_rosa", "#E596C4"), sobre = colour("lb_sobre_azul", "#10242A"),
		texto = colour("lb_texto", "#FFF7EE");

	if (plain_ && split > x0) {
		cr->save();
		cr->rectangle(x0, y0, split - x0, y1 - y0);
		cr->clip();
		// The stage's own checkerboard under the plain scene, so that clear parts read the same
		WorkArea* wa = view_.get_work_area();
		int ox = 0, oy = 0;
		if (wa && wa->get_drawing_area()->translate_coordinates(*picture_, 0, 0, ox, oy)) {
			cr->save();
			cr->translate(ox, oy);
			cr->set_source(wa->get_background_pattern());
			cr->paint();
			cr->restore();
		}
		cr->translate(x0, y0);
		cr->scale((x1 - x0) / plain_w_, (y1 - y0) / plain_h_);
		cr->set_source(plain_, 0, 0);
		cr->paint();
		cr->restore();
	}
	// Labels: 32 px pills, 14 px in from the corners
	auto pill = [&](const std::string& s, bool left, double clip_right) {
		Glib::RefPtr<Pango::Layout> layout = picture_->create_pango_layout(s);
		layout->set_font_description(Pango::FontDescription("Nunito 10"));
		int tw, th;
		layout->get_pixel_size(tw, th);
		const double w = tw + 28, h = 32;
		const double x = left ? x0 + 14 : x1 - 14 - w, y = y1 - 14 - h;
		cr->save();
		if (left) { cr->rectangle(x0, y0, std::max(0.0, clip_right - x0), y1 - y0); cr->clip(); }
		cr->begin_new_sub_path();
		cr->arc(x + w - 16, y + 16, 16, -M_PI/2, M_PI/2);
		cr->arc(x + 16, y + 16, 16, M_PI/2, 3*M_PI/2);
		cr->close_path();
		Gdk::Cairo::set_source_rgba(cr, sobre);
		cr->fill();
		Gdk::Cairo::set_source_rgba(cr, texto);
		cr->move_to(x + 14, y + (h - th) / 2.0);
		layout->show_in_cairo_context(cr);
		cr->restore();
	};
	pill(_("Without effects"), true, split);
	pill(_("With effects"), false, 0);
	// The divider
	Gdk::Cairo::set_source_rgba(cr, rosa);
	cr->rectangle(std::round(split) - 2, y0, 4, y1 - y0);
	cr->fill();
	return false;
}

bool
StageCompare::draw_handle(const Cairo::RefPtr<Cairo::Context>& cr)
{
	const Gdk::RGBA rosa = lullaby_icons::theme_color(*handle_, "lb_rosa", "#E596C4"),
		sobre = lullaby_icons::theme_color(*handle_, "lb_sobre_azul", "#10242A");
	lullaby_icons::append_svg_path(cr, kHandle);
	Gdk::Cairo::set_source_rgba(cr, rosa);
	cr->fill();
	lullaby_icons::append_svg_path(cr, kArrows);
	Gdk::Cairo::set_source_rgba(cr, sobre);
	cr->set_line_width(3.5);
	cr->set_line_cap(Cairo::LINE_CAP_ROUND);
	cr->set_line_join(Cairo::LINE_JOIN_ROUND);
	cr->stroke();
	return true;
}
