/* === S Y N F I G ========================================================= */
/*!	\file lullaby_slider.h
**	\brief The Pérola slider row: a label, a pill track with a tall knob, the value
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

#ifndef __LULLABY_SLIDER_H
#define __LULLABY_SLIDER_H

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>

#include <gdkmm/general.h>
#include <gtkmm/box.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/gesturedrag.h>
#include <gtkmm/label.h>

namespace lullaby {

//! The track of screen 10: 16 px tall, the filled part in blue, a 6 × 36 cream knob
class SliderTrack : public Gtk::DrawingArea
{
public:
	SliderTrack()
	{
		set_size_request(60, 40);
		set_hexpand(true);
		add_events(Gdk::BUTTON_PRESS_MASK | Gdk::BUTTON_RELEASE_MASK | Gdk::POINTER_MOTION_MASK | Gdk::SCROLL_MASK);
		drag_ = Gtk::GestureDrag::create(*this);
		drag_->signal_drag_begin().connect([this](double x, double) { start_x_ = x; move_to(x, false); });
		drag_->signal_drag_update().connect([this](double dx, double) { move_to(start_x_ + dx, false); });
		drag_->signal_drag_end().connect([this](double dx, double) { move_to(start_x_ + dx, true); });
	}
	//! 0..1
	double get_fraction() const { return fraction_; }
	void set_fraction(double f) { fraction_ = std::max(0.0, std::min(1.0, f)); queue_draw(); }
	//! The knob moved; the flag is true when the drag ends
	sigc::signal<void, double, bool>& signal_moved() { return signal_moved_; }

protected:
	bool on_draw(const Cairo::RefPtr<Cairo::Context>& cr) override
	{
		auto ctx = get_style_context();
		auto colour = [&](const char* name, const char* fallback) {
			Gdk::RGBA c;
			if (!ctx->lookup_color(name, c)) c.set(fallback);
			return c;
		};
		const double w = get_allocated_width(), h = get_allocated_height();
		const double top = std::round((h - 16) / 2);
		auto pill = [&](double x0, double y0, double x1, double y1, double rl, double rr) {
			cr->begin_new_sub_path();
			cr->arc(x1 - rr, y0 + rr, rr, -M_PI/2, 0);
			cr->arc(x1 - rr, y1 - rr, rr, 0, M_PI/2);
			cr->arc(x0 + rl, y1 - rl, rl, M_PI/2, M_PI);
			cr->arc(x0 + rl, y0 + rl, rl, M_PI, 3*M_PI/2);
			cr->close_path();
		};
		const bool on = is_sensitive();
		pill(0, top, w, top + 16, 8, 8);
		Gdk::Cairo::set_source_rgba(cr, colour("lb_controle", "#29454E"));
		cr->fill();
		if (!on) return true;
		const double kx = std::round(fraction_ * (w - 6));
		if (kx - 3 > 11) {
			pill(0, top, kx - 3, top + 16, 8, 3);
			Gdk::Cairo::set_source_rgba(cr, colour("lb_azul", "#73A7B3"));
			cr->fill();
		}
		pill(kx, top - 10, kx + 6, top + 26, 3, 3);
		Gdk::Cairo::set_source_rgba(cr, colour("lb_texto", "#FFF7EE"));
		cr->fill();
		return true;
	}

	bool on_scroll_event(GdkEventScroll* event) override
	{
		const double step = 0.02;
		if (event->direction == GDK_SCROLL_UP || event->direction == GDK_SCROLL_RIGHT) set_fraction(fraction_ + step);
		else if (event->direction == GDK_SCROLL_DOWN || event->direction == GDK_SCROLL_LEFT) set_fraction(fraction_ - step);
		else return false;
		signal_moved_.emit(fraction_, true);
		return true;
	}

private:
	void move_to(double x, bool done)
	{
		const double w = std::max(1, get_allocated_width() - 6);
		set_fraction((x - 3) / w);
		signal_moved_.emit(fraction_, done);
	}
	Glib::RefPtr<Gtk::GestureDrag> drag_;
	double fraction_ = 0;
	double start_x_ = 0;
	sigc::signal<void, double, bool> signal_moved_;
};

//! "Zoom ───●── 112%": a 92 px label, the track, a 56 px value
class SliderRow : public Gtk::Box
{
public:
	//! \a show turns a value into its text ("112%", "f 5,6")
	SliderRow(const std::string& label, double lo, double hi, std::function<std::string(double)> show,
	          int value_width = 56):
		Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 14), lo_(lo), hi_(hi), show_(show)
	{
		set_size_request(-1, 40);
		name_.set_text(label);
		name_.set_xalign(0);
		name_.set_size_request(92, -1);
		name_.set_ellipsize(Pango::ELLIPSIZE_END);
		name_.get_style_context()->add_class("lb-deslizante-nome");
		value_.set_xalign(1);
		value_.set_size_request(value_width, -1);
		value_.get_style_context()->add_class("lb-deslizante-valor");
		pack_start(name_, false, false, 0);
		pack_start(track_, true, true, 0);
		pack_start(value_, false, false, 0);
		track_.signal_moved().connect([this](double f, bool done) {
			const double v = lo_ + f * (hi_ - lo_);
			value_.set_text(show_(v));
			signal_changed_.emit(v, done);
		});
	}
	void set_value(double v)
	{
		track_.set_fraction(hi_ > lo_ ? (v - lo_) / (hi_ - lo_) : 0);
		value_.set_text(show_(v));
	}
	double get_value() const { return lo_ + track_.get_fraction() * (hi_ - lo_); }
	void set_enabled(bool on)
	{
		track_.set_sensitive(on);
		if (!on) value_.set_text("\xe2\x80\x94");
	}
	//! The value moved; the flag is true when the drag ends (the moment to make one undo step)
	sigc::signal<void, double, bool>& signal_changed() { return signal_changed_; }

private:
	Gtk::Label name_, value_;
	SliderTrack track_;
	double lo_, hi_;
	std::function<std::string(double)> show_;
	sigc::signal<void, double, bool> signal_changed_;
};

//! A number as the design writes it: comma decimals and a true minus ("−2,0")
inline std::string design_number(double v, int digits)
{
	char buf[64];
	std::snprintf(buf, sizeof buf, "%.*f", digits, v);
	std::string s = buf;
	for (char& c : s) if (c == '.') c = ',';
	if (s == "-0" || s == "-0,0" || s == "-0,00") s = s.substr(1);
	if (!s.empty() && s[0] == '-') s = "\xe2\x88\x92" + s.substr(1);
	return s;
}

} // namespace lullaby

#endif
