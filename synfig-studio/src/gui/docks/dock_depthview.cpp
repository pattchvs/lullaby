/* === S Y N F I G ========================================================= */
/*!	\file docks/dock_depthview.cpp
**	\brief Depth: the Pérola Compositing screen's side view of the scene's Z planes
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

#include <gui/docks/dock_depthview.h>

#include <algorithm>
#include <cmath>

#include <gdkmm/general.h>
#include <glibmm/main.h>
#include <pangomm/layout.h>

#include <gui/canvasview.h>
#include <gui/docks/dock_cameraprops.h>
#include <gui/docks/dock_effects.h>
#include <gui/localization.h>
#include <gui/lullaby_icons.h>
#include <gui/lullaby_render.h>
#include <gui/lullaby_slider.h>
#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/selectionmanager.h>
#include <synfigapp/value_desc.h>

#endif

using namespace synfig;
using namespace studio;

namespace {

const double kCameraX = 110;   //!< the camera's centre, from the left
const double kAxisY = 138;     //!< the camera's line of sight, from the top
const double kZNear = 6, kZFar = -4;
const size_t kMaxThumbs = 48;  //!< 136 × 256 × 4 bytes each: under 7 MB
//! The camera's scallop of the design, centred at (74, 138)
const char* kCameraScallop = "M74.0 96.0L76.4 96.5L78.7 97.7L80.8 99.5L82.7 101.4L84.5 103.0L86.4 104.1L88.5 104.5L90.9 104.4L93.5 104.2L96.3 104.1L98.8 104.6L101.0 105.8L102.6 107.7L103.5 110.2L103.9 112.9L104.2 115.6L104.5 117.9L105.3 119.9L106.6 121.6L108.5 123.1L110.7 124.6L112.8 126.4L114.5 128.4L115.4 130.7L115.3 133.2L114.5 135.6L113.1 138.0L111.5 140.2L110.3 142.2L109.6 144.3L109.5 146.4L110.0 148.8L110.7 151.4L111.2 154.1L111.2 156.7L110.4 159.0L108.8 160.9L106.5 162.2L103.9 163.1L101.3 163.8L99.1 164.6L97.2 165.7L95.8 167.3L94.7 169.4L93.5 171.8L92.2 174.2L90.5 176.2L88.4 177.5L85.9 177.9L83.3 177.4L80.8 176.5L78.4 175.3L76.1 174.5L74.0 174.1L71.9 174.5L69.6 175.3L67.2 176.5L64.7 177.4L62.1 177.9L59.6 177.5L57.5 176.2L55.8 174.2L54.5 171.8L53.3 169.4L52.2 167.3L50.8 165.7L48.9 164.6L46.7 163.8L44.1 163.1L41.5 162.2L39.2 160.9L37.6 159.0L36.8 156.7L36.8 154.1L37.3 151.4L38.0 148.8L38.5 146.4L38.4 144.3L37.7 142.2L36.5 140.2L34.9 138.0L33.5 135.6L32.7 133.2L32.6 130.7L33.5 128.4L35.2 126.4L37.3 124.6L39.5 123.1L41.4 121.6L42.7 119.9L43.5 117.9L43.8 115.6L44.1 112.9L44.5 110.2L45.4 107.7L47.0 105.8L49.2 104.6L51.7 104.1L54.5 104.2L57.1 104.4L59.5 104.5L61.6 104.1L63.5 103.0L65.3 101.4L67.2 99.5L69.3 97.7L71.6 96.5Z";
const char* kCameraGlyph = "M3 7h12v10H3zM15 11l6-3.500v9L15 13";

//! Card height of the design: farther planes are taller (they fill more of the view)
double card_height(double x) { return std::max(76.0, std::min(128.0, (x - kCameraX) * 0.055 + 40)); }

//! Render one layer alone, its own bounds within the frame
Cairo::RefPtr<Cairo::ImageSurface> render_layer(const Canvas::Handle& canvas, const Layer::Handle& layer, Time t,
                                                int max_w, int max_h)
{
	const RendDesc& rd = canvas->rend_desc();
	Rect frame(rd.get_tl(), rd.get_br());
	CanvasBase single;
	single.push_back(layer);
	single.push_back(Layer::Handle());
	ContextParams params;
	Context ctx(single.begin(), params);
	const Time saved = canvas->get_time();
	canvas->set_time(t);
	Rect bounds = ctx.get_full_bounding_rect();
	canvas->set_time(saved);
	const bool covers_frame = !bounds.is_valid() || bounds.area() >= 0.6 * frame.area() || bounds.area() > 1e12;
	Rect src = covers_frame ? frame : (bounds & frame);
	if (!src.is_valid() || src.area() <= 1e-9) src = frame;
	const double sw = src.maxx - src.minx, sh = src.maxy - src.miny;
	const double scale = std::min(max_w / sw, max_h / sh);
	const int w = std::max(1, int(std::round(sw * scale))), h = std::max(1, int(std::round(sh * scale)));
	return ::lullaby::render_layers(canvas, { layer }, t, src, w, h);
}

} // namespace

double Dock_DepthView::x_of_z(double z, double width)
{
	// 165 px a unit on the 1904 px mesa of the design; narrower mesas keep the same ends
	const double unit = (std::max(400.0, width) - kCameraX - 144) / (kZNear - kZFar);
	return kCameraX + (kZNear - z) * unit;
}

double Dock_DepthView::z_of_x(double x, double width)
{
	const double unit = (std::max(400.0, width) - kCameraX - 144) / (kZNear - kZFar);
	return kZNear - (x - kCameraX) / unit;
}

Dock_DepthView::Dock_DepthView():
	Dock_CanvasSpecific("depth_view", _("Depth"), "camera_icon")
{
	area_.get_style_context()->add_class("lb-profundidade");
	area_.set_size_request(-1, 120);
	area_.add_events(Gdk::BUTTON_PRESS_MASK | Gdk::BUTTON_RELEASE_MASK | Gdk::POINTER_MOTION_MASK);
	area_.signal_draw().connect(sigc::mem_fun(*this, &Dock_DepthView::on_draw_area));
	area_.set_has_tooltip(true);
	area_.signal_query_tooltip().connect([this](int x, int y, bool, const Glib::RefPtr<Gtk::Tooltip>& tip) {
		if (card_at(x, y) < 0) return false;
		tip->set_text(_("Drag to change the depth; a click puts the camera's focus here"));
		return true;
	});
	drag_ = Gtk::GestureDrag::create(area_);
	drag_->signal_drag_begin().connect([this](double x, double y) {
		dragging_ = card_at(x, y);
		if (dragging_ < 0) return;
		drag_z_ = Layer::Handle(cards_[dragging_].layer)->get_z_depth();
		press(dragging_);
	});
	drag_->signal_drag_update().connect([this](double dx, double) {
		if (dragging_ < 0 || dragging_ >= int(cards_.size()) || !cards_[dragging_].layer) return;
		const double w = area_.get_allocated_width();
		const double unit = x_of_z(0, w) - x_of_z(1, w);
		const double z = std::max(kZFar, std::min(kZNear - 1, std::round((drag_z_ - dx / unit) * 10) / 10));
		set_depth(Layer::Handle(cards_[dragging_].layer), z, false);
	});
	drag_->signal_drag_end().connect([this](double, double) {
		if (dragging_ >= 0 && dragging_ < int(cards_.size()) && cards_[dragging_].layer)
			set_depth(Layer::Handle(cards_[dragging_].layer), Layer::Handle(cards_[dragging_].layer)->get_z_depth(), true);
		dragging_ = -1;
		drag_group_.reset();
	});
	add(area_);
	area_.show();
}

Dock_DepthView::~Dock_DepthView()
{
	for (sigc::connection& c : connections_) c.disconnect();
}

void
Dock_DepthView::changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view)
{
	for (sigc::connection& c : connections_) c.disconnect();
	connections_.clear();
	thumbs_.clear();
	if (canvas_view) {
		etl::loose_handle<synfigapp::CanvasInterface> ci = canvas_view->canvas_interface();
		auto redraw = [this]() { area_.queue_draw(); };
		auto fresh = [this]() { thumbs_.clear(); queue_thumbs(); };
		connections_.push_back(ci->signal_layer_inserted().connect(sigc::hide(sigc::hide(fresh))));
		connections_.push_back(ci->signal_layer_removed().connect(sigc::hide(fresh)));
		connections_.push_back(ci->signal_layer_status_changed().connect(sigc::hide(sigc::hide(redraw))));
		connections_.push_back(ci->signal_layer_new_description().connect(sigc::hide(sigc::hide(redraw))));
		connections_.push_back(ci->signal_layer_param_changed().connect([this](Layer::Handle l, String param) {
			if (param != "z_depth" && param != "focus_z" && l) thumbs_.erase(l.get());
			queue_thumbs();
			area_.queue_draw();
		}));
		connections_.push_back(canvas_view->signal_layer_selection_changed().connect(redraw));
		connections_.push_back(canvas_view->time_model()->signal_time_changed().connect(fresh));
	}
	queue_thumbs();
	area_.queue_draw();
}

std::vector<Layer::Handle>
Dock_DepthView::planes() const
{
	std::vector<Layer::Handle> out;
	etl::loose_handle<CanvasView> cv = const_cast<Dock_DepthView*>(this)->get_canvas_view();
	if (!cv) return out;
	Canvas::Handle canvas = cv->get_canvas();
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		const Layer::Handle& l = *it;
		if (!l->active() || l->get_name() == "lullaby_camera" || Dock_Effects::is_effect(l)) continue;
		out.push_back(l);
	}
	return out;
}

void
Dock_DepthView::queue_thumbs()
{
	if (thumbs_queued_) return;
	thumbs_queued_ = true;
	Glib::signal_idle().connect_once([this]() { thumbs_queued_ = false; render_thumbs(); }, Glib::PRIORITY_LOW);
}

void
Dock_DepthView::render_thumbs()
{
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	if (!cv) return;
	Canvas::Handle canvas = cv->get_canvas();
	const Time t = cv->get_time();
	const Time saved = canvas->get_time();
	if (thumbs_.size() > kMaxThumbs) thumbs_.clear();
	bool any = false;
	for (const Layer::Handle& l : planes()) {
		if (thumbs_.count(l.get())) continue;
		thumbs_[l.get()] = render_layer(canvas, l, t, 136, 256);
		any = true;
	}
	canvas->set_time(saved);
	if (any) area_.queue_draw();
}

int
Dock_DepthView::card_at(double x, double y) const
{
	for (int i = int(cards_.size()) - 1; i >= 0; --i) {
		const Card& c = cards_[i];
		if (x >= c.x && x <= c.x + c.w && y >= c.y - 50 && y <= c.y + c.h) return i;
	}
	return -1;
}

void
Dock_DepthView::press(int card)
{
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	if (!cv || card < 0 || card >= int(cards_.size()) || !cards_[card].layer) return;
	Layer::Handle l(cards_[card].layer);
	cv->get_selection_manager()->clear_selected_layers();
	cv->get_selection_manager()->set_selected_layer(l);
	// The camera keeps this plane sharp
	if (Layer::Handle cam = Dock_CameraProps::scene_camera(cv->get_canvas()))
		if (std::fabs(cam->get_param("focus_z").get(Real()) - l->get_z_depth()) > 1e-6)
			cv->canvas_interface()->change_value(synfigapp::ValueDesc(cam, "focus_z"), ValueBase(Real(l->get_z_depth())));
	area_.queue_draw();
}

void
Dock_DepthView::set_depth(const Layer::Handle& layer, double z, bool done)
{
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	if (!cv || !layer) return;
	if (!done && !drag_group_)
		drag_group_.reset(new synfigapp::Action::PassiveGrouper(cv->canvas_interface()->get_instance().get(), _("Change Depth")));
	if (std::fabs(layer->get_z_depth() - z) > 1e-9) {
		cv->canvas_interface()->change_value(synfigapp::ValueDesc(layer, "z_depth"), ValueBase(Real(z)));
		// The focus moves with the plane it is on
		if (Layer::Handle cam = Dock_CameraProps::scene_camera(cv->get_canvas()))
			if (layer == cv->get_selection_manager()->get_selected_layer())
				cv->canvas_interface()->change_value(synfigapp::ValueDesc(cam, "focus_z"), ValueBase(Real(z)));
	}
	if (done) drag_group_.reset();
}

bool
Dock_DepthView::on_draw_area(const Cairo::RefPtr<Cairo::Context>& cr)
{
	auto colour = [this](const char* name, const char* fallback) { return lullaby_icons::theme_color(area_, name, fallback); };
	const double w = area_.get_allocated_width(), h = area_.get_allocated_height();
	const Gdk::RGBA faixa = colour("lb_faixa", "#0F1E23"), azul = colour("lb_azul", "#73A7B3"),
		azul_tom = colour("lb_azul_tom", "#2F5E6B"), texto = colour("lb_texto", "#FFF7EE"),
		texto2 = colour("lb_texto_2", "#C2D2D6"), rosa = colour("lb_rosa", "#E596C4"),
		controle = colour("lb_controle", "#29454E"), sobre_azul = colour("lb_sobre_azul", "#10242A");
	Gdk::Cairo::set_source_rgba(cr, faixa);
	cr->paint();

	const double axis = std::min(kAxisY, h * 0.6);
	const double right = w - 24;
	// The field of view: a soft cone from the camera to the far end
	cr->move_to(kCameraX, axis);
	cr->line_to(right, axis - 72);
	cr->line_to(right, axis + 72);
	cr->close_path();
	Gdk::RGBA cone = azul_tom;
	cone.set_alpha(0.55);
	Gdk::Cairo::set_source_rgba(cr, cone);
	cr->fill();
	cr->move_to(kCameraX, axis); cr->line_to(right, axis - 72);
	cr->move_to(kCameraX, axis); cr->line_to(right, axis + 72);
	Gdk::Cairo::set_source_rgba(cr, azul);
	cr->set_line_width(2.5);
	cr->stroke();
	cr->move_to(kCameraX, axis); cr->line_to(right, axis);
	cr->set_line_width(2);
	cr->set_line_cap(Cairo::LINE_CAP_ROUND);
	std::vector<double> dash = { 3, 9 };
	cr->set_dash(dash, 0);
	cr->stroke();
	cr->unset_dash();

	// Depth marks: 5 … −4
	auto text = [&](const std::string& s, const char* font, const Gdk::RGBA& c, double cx, double y) {
		Glib::RefPtr<Pango::Layout> layout = area_.create_pango_layout(s);
		layout->set_font_description(Pango::FontDescription(font));
		int tw, th;
		layout->get_pixel_size(tw, th);
		Gdk::Cairo::set_source_rgba(cr, c);
		cr->move_to(std::round(cx - tw / 2.0), y);
		layout->show_in_cairo_context(cr);
		return tw;
	};
	for (int z = 5; z >= -4; --z)
		text(lullaby::design_number(z, 0), "Nunito SemiBold 9", texto2, x_of_z(z, w), h - 18);

	etl::loose_handle<CanvasView> cv = get_canvas_view();
	Layer::Handle cam = cv ? Dock_CameraProps::scene_camera(cv->get_canvas()) : Layer::Handle();
	Layer::Handle selected = cv ? cv->get_selection_manager()->get_selected_layer() : Layer::Handle();

	// The focus: a pink line where the camera is sharp
	if (cam) {
		const double fx = x_of_z(cam->get_param("focus_z").get(Real()), w);
		Gdk::Cairo::set_source_rgba(cr, rosa);
		cr->rectangle(std::round(fx) - 1.5, 56, 3, std::max(0.0, h - 22 - 56));
		cr->fill();
	}

	// The planes, far ones first
	std::vector<Layer::Handle> all = planes();
	std::stable_sort(all.begin(), all.end(), [](const Layer::Handle& a, const Layer::Handle& b) {
		return a->get_z_depth() < b->get_z_depth(); });
	cards_.clear();
	for (const Layer::Handle& l : all) {
		const double z = std::max(kZFar, std::min(kZNear - 0.5, double(l->get_z_depth())));
		const double cx = x_of_z(z, w);
		const double ch = std::min(card_height(cx), h - 70.0);
		const double x = cx - 34, y = axis - ch / 2;
		const bool chosen = l == selected;
		cards_.push_back({ l, x, y, 68, ch });
		auto rounded = [&](double x0, double y0, double ww, double hh, double r) {
			cr->begin_new_sub_path();
			cr->arc(x0 + ww - r, y0 + r, r, -M_PI/2, 0);
			cr->arc(x0 + ww - r, y0 + hh - r, r, 0, M_PI/2);
			cr->arc(x0 + r, y0 + hh - r, r, M_PI/2, M_PI);
			cr->arc(x0 + r, y0 + r, r, M_PI, 3*M_PI/2);
			cr->close_path();
		};
		if (chosen) {
			rounded(x - 6, y - 6, 80, ch + 12, 28);
			Gdk::Cairo::set_source_rgba(cr, rosa);
			cr->fill();
			rounded(x - 3, y - 3, 74, ch + 6, 25);
			Gdk::Cairo::set_source_rgba(cr, faixa);
			cr->fill();
		}
		rounded(x, y, 68, ch, 22);
		cr->set_source_rgb(0xE6/255.0, 0xEA/255.0, 0xE8/255.0);
		cr->fill_preserve();
		auto it = thumbs_.find(l.get());
		if (it != thumbs_.end() && it->second) {
			cr->save();
			cr->clip();
			const double iw = it->second->get_width(), ih = it->second->get_height();
			const double s = std::min(68 / iw, ch / ih);
			cr->translate(x + (68 - iw*s) / 2, y + (ch - ih*s) / 2);
			cr->scale(s, s);
			cr->set_source(it->second, 0, 0);
			cr->paint();
			cr->restore();
		} else {
			cr->begin_new_path();
		}
		// Name and depth over the card
		text(l->get_non_empty_description(), "Nunito Bold 11", texto, cx, 6);
		const std::string zt = "Z " + lullaby::design_number(l->get_z_depth(), 1);
		Glib::RefPtr<Pango::Layout> zl = area_.create_pango_layout(zt);
		zl->set_font_description(Pango::FontDescription("Nunito Bold 9.5"));
		int tw, th;
		zl->get_pixel_size(tw, th);
		const double pw = tw + 18;
		rounded(cx - pw/2, 30, pw, 24, 12);
		Gdk::Cairo::set_source_rgba(cr, chosen ? rosa : controle);
		cr->fill();
		Gdk::Cairo::set_source_rgba(cr, chosen ? sobre_azul : texto);
		cr->move_to(std::round(cx - tw/2.0), 30 + (24 - th) / 2.0);
		zl->show_in_cairo_context(cr);
	}

	// The camera: the scallop of the design at the eye of the cone
	cr->save();
	cr->translate(0, axis - kAxisY);
	cr->begin_new_path();
	lullaby_icons::append_svg_path(cr, kCameraScallop);
	Gdk::Cairo::set_source_rgba(cr, azul);
	cr->fill();
	cr->translate(57, 121);
	cr->scale(1.4, 1.4);
	lullaby_icons::append_svg_path(cr, kCameraGlyph);
	Gdk::Cairo::set_source_rgba(cr, sobre_azul);
	cr->set_line_width(2);
	cr->set_line_join(Cairo::LINE_JOIN_ROUND);
	cr->stroke();
	cr->restore();
	if (!cam) text(_("No camera: Camera in the tools adds one"), "Nunito SemiBold 10", texto2, kCameraX + 160, axis + 44);
	return true;
}
