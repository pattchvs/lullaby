/* === L U L L A B Y ======================================================= */
/*!	\file gui/harmony_icons.h
**	\brief Crisp procedural Cairo vector icons matching Toon Boom Harmony's
**	       flat monochrome + blue/orange/green accent iconography.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**
**	This file is part of Lullaby (a fork of Synfig).
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_STUDIO_HARMONY_ICONS_H
#define __SYNFIG_STUDIO_HARMONY_ICONS_H

#include <cmath>
#include <string>
#include <vector>

#include <cairomm/context.h>
#include <cairomm/surface.h>
#include <gdkmm/pixbuf.h>
#include <gtkmm/image.h>

namespace studio {
namespace HarmonyIcons {

//! Render a Toon Boom Harmony-style flat vector tool icon as a crisp Gdk::Pixbuf.
//! Returns null refptr if `tool_name` is unrecognized so callers can fall back cleanly.
inline Glib::RefPtr<Gdk::Pixbuf> render_tool_pixbuf(const std::string& tool_name, int size = 20)
{
	Cairo::RefPtr<Cairo::ImageSurface> surf = Cairo::ImageSurface::create(Cairo::FORMAT_ARGB32, size, size);
	Cairo::RefPtr<Cairo::Context> cr = Cairo::Context::create(surf);

	// Normalize coordinate system to 24x24 virtual artboard
	const double s = double(size) / 24.0;
	cr->scale(s, s);
	cr->set_line_cap(Cairo::LINE_CAP_ROUND);
	cr->set_line_join(Cairo::LINE_JOIN_ROUND);

	// Harmony dark-theme flat vector palette
	auto set_fg     = [&]() { cr->set_source_rgba(0.88, 0.88, 0.88, 0.96); };
	auto set_dim    = [&]() { cr->set_source_rgba(0.66, 0.66, 0.66, 0.90); };
	auto set_blue   = [&]() { cr->set_source_rgba(0.29, 0.56, 0.89, 1.00); }; // #4A90E2
	auto set_orange = [&]() { cr->set_source_rgba(0.88, 0.54, 0.18, 1.00); }; // #E08A2E
	auto set_green  = [&]() { cr->set_source_rgba(0.31, 0.79, 0.47, 1.00); }; // #4EC978
	auto set_dark   = [&]() { cr->set_source_rgba(0.14, 0.14, 0.14, 1.00); };

	bool drawn = true;

	if (tool_name == "normal") {
		// Harmony Select / Transform arrow (filled crisp cursor with subtle dark edge)
		cr->move_to(5.5, 3.0);
		cr->line_to(5.5, 19.2);
		cr->line_to(9.8, 15.2);
		cr->line_to(13.2, 21.0);
		cr->line_to(15.6, 19.7);
		cr->line_to(12.2, 14.0);
		cr->line_to(18.2, 13.6);
		cr->close_path();
		set_fg();
		cr->fill_preserve();
		set_dark();
		cr->set_line_width(1.1);
		cr->stroke();
	} else if (tool_name == "smooth_move") {
		// Harmony Contour Editor (hollow white-outlined arrow + blue Bezier node)
		cr->move_to(4.5, 3.5);
		cr->line_to(4.5, 16.5);
		cr->line_to(8.5, 13.2);
		cr->line_to(14.5, 13.2);
		cr->close_path();
		set_dark();
		cr->fill_preserve();
		set_fg();
		cr->set_line_width(1.6);
		cr->stroke();
		// Bezier vertex square
		set_blue();
		cr->rectangle(14.5, 15.5, 5.0, 5.0);
		cr->fill();
	} else if (tool_name == "brush") {
		// Harmony Paintbrush (angled handle + blue ferrule + organic bristle tip)
		cr->set_line_width(2.6);
		set_fg();
		cr->move_to(19.5, 4.5);
		cr->line_to(11.0, 13.0);
		cr->stroke();
		// Blue ferrule band
		set_blue();
		cr->set_line_width(3.0);
		cr->move_to(12.2, 11.8);
		cr->line_to(9.8, 14.2);
		cr->stroke();
		// Bristle teardrop
		set_fg();
		cr->move_to(9.6, 14.4);
		cr->curve_to(6.2, 15.2, 4.2, 18.0, 4.0, 20.4);
		cr->curve_to(7.2, 20.2, 10.0, 18.4, 10.6, 15.2);
		cr->close_path();
		cr->fill();
	} else if (tool_name == "draw") {
		// Harmony Pencil (sharp angled pencil with orange body accent + fine tip)
		cr->save();
		cr->translate(12.0, 12.0);
		cr->rotate(-0.785398); // -45 deg
		set_orange();
		cr->rectangle(-5.5, -2.4, 11.5, 4.8);
		cr->fill();
		set_fg();
		cr->move_to(-5.5, -2.4);
		cr->line_to(-10.2, 0.0);
		cr->line_to(-5.5, 2.4);
		cr->close_path();
		cr->fill();
		set_dim();
		cr->rectangle(6.0, -2.4, 2.8, 4.8);
		cr->fill();
		cr->restore();
	} else if (tool_name == "eraser") {
		// Harmony Eraser (two-tone angled block)
		cr->save();
		cr->translate(12.0, 12.5);
		cr->rotate(-0.68);
		set_fg();
		cr->rectangle(-7.5, -3.8, 8.5, 7.6);
		cr->fill();
		set_orange();
		cr->rectangle(1.0, -3.8, 6.2, 7.6);
		cr->fill();
		set_dark();
		cr->set_line_width(1.1);
		cr->rectangle(-7.5, -3.8, 14.7, 7.6);
		cr->stroke();
		cr->restore();
		set_dim();
		cr->set_line_width(1.5);
		cr->move_to(4.0, 19.5);
		cr->line_to(19.5, 19.5);
		cr->stroke();
	} else if (tool_name == "fill") {
		// Harmony Paint Bucket (tilted bucket + blue paint droplet)
		cr->save();
		cr->translate(10.5, 11.0);
		cr->rotate(-0.65);
		set_fg();
		cr->rectangle(-5.0, -4.5, 9.5, 9.5);
		cr->fill();
		set_dark();
		cr->set_line_width(1.2);
		cr->rectangle(-5.0, -4.5, 9.5, 9.5);
		cr->stroke();
		cr->restore();
		// Paint drop pouring right
		set_blue();
		cr->move_to(18.0, 12.0);
		cr->curve_to(20.6, 15.6, 20.4, 19.5, 18.0, 19.8);
		cr->curve_to(15.6, 19.5, 15.4, 15.6, 18.0, 12.0);
		cr->close_path();
		cr->fill();
	} else if (tool_name == "eyedrop") {
		// Harmony Dropper pipette
		set_fg();
		cr->set_line_width(2.0);
		cr->move_to(5.0, 19.0);
		cr->line_to(14.0, 10.0);
		cr->stroke();
		set_blue();
		cr->set_line_width(4.2);
		cr->move_to(15.5, 8.5);
		cr->line_to(18.8, 5.2);
		cr->stroke();
		set_fg();
		cr->set_line_width(1.8);
		cr->move_to(12.0, 7.5);
		cr->line_to(16.5, 12.0);
		cr->stroke();
	} else if (tool_name == "cutter") {
		// Harmony Cutter (dashed lasso selection with scissors/blade accent)
		set_blue();
		cr->set_line_width(1.6);
		std::vector<double> dash = { 2.5, 2.2 };
		cr->set_dash(dash, 0.0);
		cr->arc(11.5, 12.5, 6.8, 0.4, 5.4);
		cr->stroke();
		cr->unset_dash();
		set_fg();
		cr->move_to(13.0, 4.0);
		cr->line_to(20.0, 11.0);
		cr->line_to(15.5, 12.2);
		cr->close_path();
		cr->fill();
	} else if (tool_name == "lasso") {
		// Harmony Cutout / Transform bounding lasso
		set_orange();
		cr->set_line_width(1.6);
		cr->rectangle(4.5, 4.5, 15.0, 15.0);
		cr->stroke();
		set_fg();
		const double pts[4][2] = { {4.5, 4.5}, {19.5, 4.5}, {4.5, 19.5}, {19.5, 19.5} };
		for (int i = 0; i < 4; ++i) {
			cr->rectangle(pts[i][0] - 1.8, pts[i][1] - 1.8, 3.6, 3.6);
			cr->fill();
		}
	} else if (tool_name == "pivot") {
		// Harmony Rotate/Pivot Crosshair
		set_blue();
		cr->set_line_width(1.8);
		cr->arc(12.0, 12.0, 4.5, 0.0, 2.0 * M_PI);
		cr->stroke();
		set_fg();
		cr->set_line_width(1.5);
		cr->move_to(12.0, 3.0);  cr->line_to(12.0, 7.5);
		cr->move_to(12.0, 16.5); cr->line_to(12.0, 21.0);
		cr->move_to(3.0, 12.0);  cr->line_to(7.5, 12.0);
		cr->move_to(16.5, 12.0); cr->line_to(21.0, 12.0);
		cr->stroke();
	} else if (tool_name == "bone") {
		// Harmony Rigging Bone
		set_green();
		cr->set_line_width(1.6);
		cr->move_to(6.0, 18.0);
		cr->line_to(9.5, 12.5);
		cr->line_to(18.0, 6.0);
		cr->line_to(11.5, 14.5);
		cr->close_path();
		cr->fill_preserve();
		set_fg();
		cr->stroke();
		cr->arc(6.0, 18.0, 2.4, 0.0, 2.0 * M_PI);
		cr->fill();
		cr->arc(18.0, 6.0, 1.8, 0.0, 2.0 * M_PI);
		cr->fill();
	} else if (tool_name == "deformer") {
		// Harmony Curve Deformer (Bezier arc with green articulation dots)
		set_green();
		cr->set_line_width(2.0);
		cr->move_to(4.5, 18.5);
		cr->curve_to(6.0, 6.0, 18.0, 18.0, 19.5, 5.5);
		cr->stroke();
		set_fg();
		cr->arc(4.5, 18.5, 2.3, 0.0, 2.0 * M_PI); cr->fill();
		cr->arc(12.0, 12.0, 2.1, 0.0, 2.0 * M_PI); cr->fill();
		cr->arc(19.5, 5.5, 2.3, 0.0, 2.0 * M_PI); cr->fill();
	} else if (tool_name == "bline") {
		// Harmony Polyline / Bezier Spline
		set_fg();
		cr->set_line_width(1.8);
		cr->move_to(4.0, 18.0);
		cr->curve_to(6.5, 6.0, 17.5, 6.0, 20.0, 18.0);
		cr->stroke();
		set_blue();
		cr->set_line_width(1.2);
		cr->move_to(5.0, 8.0); cr->line_to(19.0, 8.0);
		cr->stroke();
		cr->rectangle(10.0, 6.0, 4.0, 4.0);
		cr->fill();
	} else if (tool_name == "width") {
		// Harmony Pencil/Line Width Editor (tapered variable-width stroke)
		set_fg();
		cr->move_to(4.0, 19.0);
		cr->curve_to(9.0, 10.0, 13.0, 8.0, 20.0, 5.0);
		cr->curve_to(15.0, 13.0, 12.0, 16.0, 4.0, 19.0);
		cr->close_path();
		cr->fill();
		set_blue();
		cr->arc(12.0, 11.5, 2.5, 0.0, 2.0 * M_PI);
		cr->fill();
	} else if (tool_name == "sketch") {
		// Freehand Sketch wave
		set_fg();
		cr->set_line_width(1.8);
		cr->move_to(4.0, 16.0);
		cr->curve_to(7.0, 6.0, 10.0, 20.0, 13.0, 10.0);
		cr->curve_to(15.5, 3.0, 18.0, 17.0, 20.5, 11.0);
		cr->stroke();
	} else if (tool_name == "text") {
		// Harmony Text Tool ("T")
		set_fg();
		cr->set_line_width(2.2);
		cr->move_to(5.0, 5.5);  cr->line_to(19.0, 5.5);
		cr->move_to(12.0, 5.5); cr->line_to(12.0, 19.0);
		cr->move_to(8.5, 19.0); cr->line_to(15.5, 19.0);
		cr->stroke();
		cr->set_line_width(1.6);
		cr->move_to(5.0, 5.5);  cr->line_to(5.0, 8.0);
		cr->move_to(19.0, 5.5); cr->line_to(19.0, 8.0);
		cr->stroke();
	} else if (tool_name == "circle") {
		// Harmony Ellipse Tool
		set_fg();
		cr->set_line_width(1.9);
		cr->arc(12.0, 12.0, 7.2, 0.0, 2.0 * M_PI);
		cr->stroke();
		set_blue();
		cr->arc(19.2, 12.0, 2.0, 0.0, 2.0 * M_PI);
		cr->fill();
	} else if (tool_name == "rectangle") {
		// Harmony Rectangle Tool
		set_fg();
		cr->set_line_width(1.9);
		cr->rectangle(4.5, 5.5, 15.0, 13.0);
		cr->stroke();
		set_blue();
		cr->rectangle(17.5, 16.5, 3.6, 3.6);
		cr->fill();
	} else if (tool_name == "polygon") {
		// Harmony Polygon Tool (pentagon)
		set_fg();
		cr->set_line_width(1.8);
		for (int i = 0; i < 5; ++i) {
			const double a = -M_PI * 0.5 + i * (2.0 * M_PI / 5.0);
			const double px = 12.0 + 7.5 * std::cos(a);
			const double py = 12.5 + 7.5 * std::sin(a);
			if (i == 0) cr->move_to(px, py);
			else        cr->line_to(px, py);
		}
		cr->close_path();
		cr->stroke();
	} else if (tool_name == "star") {
		// Harmony Star Tool
		set_fg();
		cr->set_line_width(1.6);
		for (int i = 0; i < 10; ++i) {
			const double a = -M_PI * 0.5 + i * (M_PI / 5.0);
			const double r = (i % 2 == 0) ? 7.8 : 3.4;
			const double px = 12.0 + r * std::cos(a);
			const double py = 12.5 + r * std::sin(a);
			if (i == 0) cr->move_to(px, py);
			else        cr->line_to(px, py);
		}
		cr->close_path();
		cr->stroke();
	} else if (tool_name == "gradient") {
		// Harmony Edit Gradient Tool
		Cairo::RefPtr<Cairo::LinearGradient> g = Cairo::LinearGradient::create(4.5, 12.0, 19.5, 12.0);
		g->add_color_stop_rgba(0.0, 0.90, 0.90, 0.90, 1.0);
		g->add_color_stop_rgba(1.0, 0.29, 0.56, 0.89, 1.0);
		cr->set_source(g);
		cr->rectangle(4.5, 6.0, 15.0, 12.0);
		cr->fill();
		set_fg();
		cr->set_line_width(1.2);
		cr->rectangle(4.5, 6.0, 15.0, 12.0);
		cr->stroke();
	} else if (tool_name == "scale") {
		// Harmony Scale Tool (nested boxes + diagonal resize arrow)
		set_dim();
		cr->set_line_width(1.5);
		cr->rectangle(4.5, 11.5, 8.0, 8.0);
		cr->stroke();
		set_fg();
		cr->set_line_width(1.7);
		cr->rectangle(4.5, 4.5, 15.0, 15.0);
		cr->stroke();
		set_blue();
		cr->set_line_width(1.8);
		cr->move_to(11.5, 12.5); cr->line_to(17.5, 6.5);
		cr->move_to(13.5, 6.5);  cr->line_to(17.5, 6.5); cr->line_to(17.5, 10.5);
		cr->stroke();
	} else if (tool_name == "rotate") {
		// Harmony Rotate Tool (circular arc + arrowhead)
		set_fg();
		cr->set_line_width(1.9);
		cr->arc(12.0, 12.0, 6.8, -0.4, 4.5);
		cr->stroke();
		set_blue();
		cr->move_to(19.0, 5.0);
		cr->line_to(19.5, 10.5);
		cr->line_to(14.2, 9.2);
		cr->close_path();
		cr->fill();
	} else if (tool_name == "mirror") {
		// Harmony Mirror / Flip Tool
		set_blue();
		cr->set_line_width(1.5);
		cr->move_to(12.0, 3.5); cr->line_to(12.0, 20.5);
		cr->stroke();
		set_fg();
		cr->move_to(9.5, 6.0); cr->line_to(4.0, 17.5); cr->line_to(9.5, 17.5); cr->close_path();
		cr->fill();
		cr->set_line_width(1.5);
		cr->move_to(14.5, 6.0); cr->line_to(20.0, 17.5); cr->line_to(14.5, 17.5); cr->close_path();
		cr->stroke();
	} else if (tool_name == "zoom") {
		// Harmony Zoom magnifying glass
		set_fg();
		cr->set_line_width(2.0);
		cr->arc(10.5, 10.5, 5.6, 0.0, 2.0 * M_PI);
		cr->stroke();
		set_blue();
		cr->set_line_width(2.6);
		cr->move_to(14.8, 14.8);
		cr->line_to(19.8, 19.8);
		cr->stroke();
	} else {
		drawn = false;
	}

	if (!drawn)
		return Glib::RefPtr<Gdk::Pixbuf>();

	surf->flush();
	return Gdk::Pixbuf::create(surf, 0, 0, size, size);
}

//! Convenience helper creating a managed Gtk::Image with a Harmony vector tool icon.
inline Gtk::Image* create_tool_icon_widget(const std::string& tool_name, int size = 20)
{
	Glib::RefPtr<Gdk::Pixbuf> pb = render_tool_pixbuf(tool_name, size);
	if (!pb) return nullptr;
	Gtk::Image* img = Gtk::manage(new Gtk::Image(pb));
	img->show();
	return img;
}

} // namespace HarmonyIcons
} // namespace studio

#endif
