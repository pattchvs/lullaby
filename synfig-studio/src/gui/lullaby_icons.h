/* === S Y N F I G ========================================================= */
/*!	\file lullaby_icons.h
**	\brief Interface icons of the Lullaby "Pérola" design
**
**	The icons and the logo are the SVG paths of the approved prototype, drawn
**	with Cairo in the colours of the current theme, so they stay sharp at any
**	scale and follow the dark, light and calm themes.
**
**	This file is part of Lullaby, a fork of Synfig Studio.
**	Licensed under the GNU General Public License, version 3 or later.
*/
/* ========================================================================= */

#ifndef __LULLABY_ICONS_H
#define __LULLABY_ICONS_H

#include <cairomm/context.h>
#include <gdkmm/rgba.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/stylecontext.h>

#include <cctype>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

namespace studio {
namespace lullaby_icons {

//! Adds an SVG path ("d" attribute) to the Cairo path. Supports M L H V C S Q T A Z, absolute and relative.
inline void
append_svg_path(const Cairo::RefPtr<Cairo::Context>& cr, const std::string& d)
{
	size_t i = 0;
	const size_t n = d.size();
	auto skip = [&]() { while (i < n && (std::isspace((unsigned char)d[i]) || d[i] == ',')) ++i; };
	// Reads a number in SVG syntax ("-.6", "1.500", "2e-3"). Not strtod: that follows the
	// locale, and with a comma decimal separator (pt_BR) it would stop at every '.'.
	auto number = [&]() -> double {
		skip();
		double sign = 1, v = 0;
		if (i < n && (d[i] == '-' || d[i] == '+')) { if (d[i] == '-') sign = -1; ++i; }
		while (i < n && std::isdigit((unsigned char)d[i])) v = v * 10 + (d[i++] - '0');
		if (i < n && d[i] == '.') {
			++i;
			double scale = 0.1;
			while (i < n && std::isdigit((unsigned char)d[i])) { v += (d[i++] - '0') * scale; scale *= 0.1; }
		}
		if (i < n && (d[i] == 'e' || d[i] == 'E')
		 && i + 1 < n && (std::isdigit((unsigned char)d[i + 1]) || d[i + 1] == '-' || d[i + 1] == '+')) {
			++i;
			int esign = 1, e = 0;
			if (d[i] == '-' || d[i] == '+') { if (d[i] == '-') esign = -1; ++i; }
			while (i < n && std::isdigit((unsigned char)d[i])) e = e * 10 + (d[i++] - '0');
			v *= std::pow(10.0, esign * e);
		}
		return sign * v;
	};
	auto flag = [&]() -> bool { skip(); const bool f = d[i] == '1'; ++i; return f; };
	auto has_number = [&]() {
		skip();
		return i < n && (std::isdigit((unsigned char)d[i]) || d[i] == '-' || d[i] == '+' || d[i] == '.');
	};

	double x = 0, y = 0, sx = 0, sy = 0;      // current point and subpath start
	double cx2 = 0, cy2 = 0;                  // last control point, for S and T
	char cmd = 0, prev = 0;
	size_t last_i = (size_t)-1;
	while (true) {
		skip();
		if (i >= n || i == last_i) break;   // nothing read: stop rather than loop
		last_i = i;
		if (std::isalpha((unsigned char)d[i])) cmd = d[i++];
		const bool rel = std::islower((unsigned char)cmd);
		const double ox = rel ? x : 0, oy = rel ? y : 0;
		switch (std::toupper((unsigned char)cmd)) {
		case 'M':
			x = ox + number(); y = oy + number();
			cr->move_to(x, y); sx = x; sy = y;
			cmd = rel ? 'l' : 'L';   // following pairs are lines
			break;
		case 'L': x = ox + number(); y = oy + number(); cr->line_to(x, y); break;
		case 'H': x = (rel ? x : 0) + number(); cr->line_to(x, y); break;
		case 'V': y = (rel ? y : 0) + number(); cr->line_to(x, y); break;
		case 'C': {
			const double x1 = ox + number(), y1 = oy + number();
			cx2 = ox + number(); cy2 = oy + number();
			x = ox + number(); y = oy + number();
			cr->curve_to(x1, y1, cx2, cy2, x, y);
			break;
		}
		case 'S': {
			const bool smooth = prev == 'C' || prev == 'S';
			const double x1 = smooth ? 2 * x - cx2 : x, y1 = smooth ? 2 * y - cy2 : y;
			cx2 = ox + number(); cy2 = oy + number();
			x = ox + number(); y = oy + number();
			cr->curve_to(x1, y1, cx2, cy2, x, y);
			break;
		}
		case 'Q': case 'T': {
			double qx, qy;
			if (std::toupper((unsigned char)cmd) == 'Q') { qx = ox + number(); qy = oy + number(); }
			else {
				const bool smooth = prev == 'Q' || prev == 'T';
				qx = smooth ? 2 * x - cx2 : x; qy = smooth ? 2 * y - cy2 : y;
			}
			const double ex = ox + number(), ey = oy + number();
			cr->curve_to(x + 2.0 / 3 * (qx - x), y + 2.0 / 3 * (qy - y),
			             ex + 2.0 / 3 * (qx - ex), ey + 2.0 / 3 * (qy - ey), ex, ey);
			cx2 = qx; cy2 = qy; x = ex; y = ey;
			break;
		}
		case 'A': {
			double rx = std::fabs(number()), ry = std::fabs(number());
			const double phi = number() * M_PI / 180.0;
			const bool large = flag(), sweep = flag();
			const double ex = ox + number(), ey = oy + number();
			if (rx == 0 || ry == 0) { cr->line_to(ex, ey); x = ex; y = ey; break; }
			// SVG endpoint arc to centre form (SVG 1.1, appendix F.6.5)
			const double c = std::cos(phi), s = std::sin(phi);
			const double dx = (x - ex) / 2, dy = (y - ey) / 2;
			const double x1p = c * dx + s * dy, y1p = -s * dx + c * dy;
			const double lambda = x1p * x1p / (rx * rx) + y1p * y1p / (ry * ry);
			if (lambda > 1) { rx *= std::sqrt(lambda); ry *= std::sqrt(lambda); }
			double num = rx * rx * ry * ry - rx * rx * y1p * y1p - ry * ry * x1p * x1p;
			const double den = rx * rx * y1p * y1p + ry * ry * x1p * x1p;
			double k = den > 0 ? std::sqrt(std::max(0.0, num / den)) : 0;
			if (large == sweep) k = -k;
			const double cxp = k * rx * y1p / ry, cyp = -k * ry * x1p / rx;
			const double ccx = c * cxp - s * cyp + (x + ex) / 2, ccy = s * cxp + c * cyp + (y + ey) / 2;
			auto angle = [](double ux, double uy, double vx, double vy) {
				return std::atan2(ux * vy - uy * vx, ux * vx + uy * vy);
			};
			const double t1 = angle(1, 0, (x1p - cxp) / rx, (y1p - cyp) / ry);
			double dt = angle((x1p - cxp) / rx, (y1p - cyp) / ry, (-x1p - cxp) / rx, (-y1p - cyp) / ry);
			if (!sweep && dt > 0) dt -= 2 * M_PI;
			if (sweep && dt < 0) dt += 2 * M_PI;
			cr->save();
			cr->translate(ccx, ccy);
			cr->rotate(phi);
			cr->scale(rx, ry);
			if (sweep) cr->arc(0, 0, 1, t1, t1 + dt);
			else       cr->arc_negative(0, 0, 1, t1, t1 + dt);
			cr->restore();
			x = ex; y = ey;
			break;
		}
		case 'Z':
			cr->close_path(); x = sx; y = sy;
			break;
		default:
			return; // unknown command: stop rather than loop
		}
		prev = (char)std::toupper((unsigned char)cmd);
		if (prev == 'Z') { cmd = 0; continue; }
		if (!has_number() && i < n && !std::isalpha((unsigned char)d[i])) break;
	}
}

//! One stroked line icon of the prototype: 24 x 24 view box, round caps and joins
struct LineIcon { const char* name; double stroke; const char* d; };

inline const std::vector<LineIcon>&
line_icons()
{
	static const std::vector<LineIcon> icons = {
		// top bar
		{ "chevron-down", 2.6, "M6 9l6 6 6-6" },
		{ "close",        2.4, "M6 6l12 12M18 6L6 18" },
		{ "sun",          1.8, "M12 8a4 4 0 1 0 0 8a4 4 0 1 0 0-8zM12 2v2M12 20v2M2 12h2M20 12h2M5 5l1.400 1.400M17.600 17.600L19 19M5 19l1.400-1.400M17.600 6.400L19 5" },
		{ "moon",         1.8, "M20 14.500A8.500 8.500 0 1 1 10.500 4a7 7 0 0 0 9.500 10.500z" },
		{ "export",       2.0, "M12 15V4M8 8l4-4 4 4M5 14v6h14v-6" },
		// right rail
		{ "color",        1.8, "M12 3a9 9 0 1 0 0 18c1.800 0 2-1.200 1.500-2.300-.6-1.500.3-2.700 1.800-2.700H18a3 3 0 0 0 3-3c0-5.500-4-10-9-10zM7.500 12h.01M9.500 7.500h.01M14.500 7.500h.01" },
		{ "library",      1.8, "M4 4h7v7H4zM13 4h7v7h-7zM4 13h7v7H4zM16.500 13v7M13 16.500h7" },
		{ "sound",        1.8, "M4 10v4M8 6v12M12 3v18M16 7v10M20 10v4" },
		{ "mouth",        1.8, "M4 10c3-3 6-3 8-1c2-2 5-2 8 1c-2 6-14 6-16 0zM4 10h16" },
		{ "camera",       1.8, "M3 7h12v10H3zM15 11l6-3.500v9L15 13" },
		{ "particles",    1.8, "M12 4v4M10 6h4M6 13v4M4 15h4M17 13v6M14 16h6" },
		{ "guides",       1.8, "M3 20L12 4l9 16zM12 4v16" },
		{ "poses",        1.8, "M10 4.500a2 2 0 1 0 4 0a2 2 0 1 0-4 0M5 9l7 2 7-2M12 11v4M8.500 21l3.500-6 3.500 6" },
		{ "metadata",     1.8, "M12 11v6M12 7.500h.01M3 12a9 9 0 1 0 18 0a9 9 0 1 0-18 0" },
		// tools
		{ "tool-select",    1.8, "M5 3l13 8-6 1.6L9 19z" },
		{ "tool-transform", 2.2, "M6 6h12v12H6zM4 4h4v4H4zM16 4h4v4h-4zM4 16h4v4H4zM16 16h4v4h-4z" },
		{ "tool-brush",     1.8, "M19.5 3.500l-8.500 9 2.500 2.500 8-9.500a1.500 1.500 0 0 0-2-2zM10 13.500c-3 0-3.500 2-3.800 4-.2 1.300-1.200 2-2.700 2.200 2.500 1.600 9 1 9-3.200z" },
		{ "tool-pencil",    1.8, "M4 20l1-4.500L16 4.500l3.500 3.500L8.500 19zM14 6.500l3.500 3.500" },
		{ "tool-eraser",    1.8, "M4 15l9-10 7 6-8 9H8zM8.500 10l7 6" },
		{ "tool-fill",      1.8, "M11 3.500l8 8-8 8-7.500-7.500zM4 12h14.500M20.500 15c1 1.500 1.500 2.500 1.500 3.200a1.600 1.600 0 0 1-3.200 0c0-.7.7-1.700 1.700-3.200z" },
		{ "tool-eyedrop",   1.8, "M12.500 7.500l4 4L8 20H4v-4zM11 6l7 7M15 6l1.500-2a2.500 2.500 0 0 1 4 4L18.500 10" },
		{ "tool-text",      1.8, "M5 7V4h14v3M12 4v16M9 20h6" },
		{ "tool-shapes",    1.8, "M3.500 3.500h10v10h-10zM20.500 15a5.500 5.500 0 1 1-11 0a5.500 5.500 0 1 1 11 0z" },
		{ "tool-cut",       1.8, "M3.500 6.500a2.500 2.500 0 1 0 5 0a2.500 2.500 0 1 0-5 0M3.500 17.500a2.500 2.500 0 1 0 5 0a2.500 2.500 0 1 0-5 0M8 8l12 10M8 16L20 6" },
		{ "tool-skeleton",  1.8, "M4 17a2.800 2.800 0 1 0 5.600 0a2.800 2.800 0 1 0-5.600 0M14.400 7a2.800 2.800 0 1 0 5.600 0a2.800 2.800 0 1 0-5.600 0M8 14.500L14.500 8M9.500 16L16 9.500" },
		{ "tool-pivot",     1.8, "M12 3v18M3 12h18M7.500 12a4.500 4.500 0 1 0 9 0a4.500 4.500 0 1 0-9 0" },
		// transport and layers
		{ "first-frame",  2.0, "M6 5v14M19 5l-9 7 9 7z" },
		{ "prev-frame",   2.0, "M16 5l-9 7 9 7z" },
		{ "next-frame",   2.0, "M8 5l9 7-9 7z" },
		{ "last-frame",   2.0, "M18 5v14M5 5l9 7-9 7z" },
		{ "fullscreen",   2.0, "M4 9V4h5M15 4h5v5M20 15v5h-5M9 20H4v-5" },
		{ "plus",         2.4, "M12 5v14M5 12h14" },
		// node view (screen 05)
		{ "node-peg",       2.0, "M12 3v18M3 12h18M7.500 12a4.500 4.500 0 1 0 9 0a4.500 4.500 0 1 0-9 0" },
		{ "node-deformer",  2.0, "M4 17a2.800 2.800 0 1 0 5.600 0a2.800 2.800 0 1 0-5.600 0M14.400 7a2.800 2.800 0 1 0 5.600 0a2.800 2.800 0 1 0-5.600 0M8 14.500L14.500 8M9.500 16L16 9.500" },
		{ "node-composite", 2.0, "M8 8h12v12H8zM5 16H4V4h12v1" },
		{ "tool-camera",  1.8, "M3 7h12v10H3zM15 11l6-3.500v9L15 13" },
		{ "tool-light",   1.8, "M12 8a4 4 0 1 0 0 8a4 4 0 1 0 0-8zM12 2v2M12 20v2M2 12h2M20 12h2M5 5l1.400 1.400M17.600 17.600L19 19M5 19l1.400-1.400M17.600 6.400L19 5" },
		{ "tool-mask",    1.8, "M4 4h16v16H4zM12 7a5 5 0 1 0 0 10a5 5 0 1 0 0-10z" },
		{ "tool-particles", 1.8, "M12 4v4M10 6h4M6 13v4M4 15h4M17 13v6M14 16h6" },
		{ "folder",       2.0, "M3 7a2 2 0 0 1 2-2h4l2 2h8a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z" },
		{ "export-video",    1.9, "M4 5h16v14H4zM8 5v14M16 5v14M4 12h4M16 12h4" },
		{ "export-gif",      1.9, "M4 12a8 8 0 1 0 16 0a8 8 0 1 0-16 0M12 7v5l3 2" },
		{ "export-sequence", 1.9, "M8 8h12v12H8zM5 16H4V4h12v1" },
		{ "export-sheet",    1.9, "M4 4h16v16H4zM4 12h16M12 4v16" },
		{ "tool-trim",    1.8, "M7 4H4v16h3M17 4h3v16h-3M10 12h4M12 10l2 2-2 2" },
		{ "tool-volume",  1.8, "M4 9v6h4l5 4V5L8 9zM16.500 9a4 4 0 0 1 0 6M19 6.500a8 8 0 0 1 0 11" },
		{ "tool-fade",    1.8, "M3 19L14 5h7v14z" },
		{ "tool-marker",  1.8, "M7 4h10v16l-5-4-5 4z" },
		{ "tool-record",  1.8, "M5 12a7 7 0 1 0 14 0a7 7 0 1 0-14 0M10 12a2 2 0 1 0 4 0a2 2 0 1 0-4 0" },
		{ "fx-night",     2.1, "M20 14.500A8.500 8.500 0 1 1 10.500 4a7 7 0 0 0 9.500 10.500z" },
		{ "fx-fog",       2.1, "M4 8h12M8 12h12M4 16h10" },
		{ "fx-glow",      2.1, "M12 8a4 4 0 1 0 0 8a4 4 0 1 0 0-8zM12 2v2M12 20v2M2 12h2M20 12h2M5 5l1.400 1.400M17.600 17.600L19 19M5 19l1.400-1.400M17.600 6.400L19 5" },
		{ "fx-vignette",  2.1, "M4 4h16v16H4zM7 12a5 5 0 1 0 10 0a5 5 0 1 0-10 0" },
		{ "search",         2.0, "M10.500 4a6.500 6.500 0 1 0 0 13a6.500 6.500 0 1 0 0-13zM15.500 15.500L20 20" },
		{ "loop",         2.0, "M4 12a8 8 0 0 1 14-5l2 2M20 4v5h-5M20 12a8 8 0 0 1-14 5l-2-2M4 20v-5h5" },
		{ "eye",          2.0, "M2.500 12S6 5.500 12 5.500 21.500 12 21.500 12 18 18.500 12 18.500 2.500 12 2.500 12zM9.500 12a2.500 2.500 0 1 0 5 0a2.500 2.500 0 1 0-5 0" },
		{ "lock",         2.0, "M5 11h14v9H5zM8 11V8a4 4 0 0 1 8 0v3" },
		{ "unlock",       2.0, "M5 11h14v9H5zM8 11V7.500a4 4 0 0 1 7.500-2" },
	};
	return icons;
}

//! Draws the named line icon in a size x size square, in the given colour. False if unknown.
inline bool
draw_line_icon(const Cairo::RefPtr<Cairo::Context>& cr, const std::string& name, double size, const Gdk::RGBA& color)
{
	for (const LineIcon& icon : line_icons()) {
		if (name != icon.name) continue;
		cr->save();
		cr->scale(size / 24.0, size / 24.0);
		cr->begin_new_path();
		append_svg_path(cr, icon.d);
		cr->set_source_rgba(color.get_red(), color.get_green(), color.get_blue(), color.get_alpha());
		cr->set_line_width(icon.stroke);
		cr->set_line_cap(Cairo::LINE_CAP_ROUND);
		cr->set_line_join(Cairo::LINE_JOIN_ROUND);
		cr->stroke();
		cr->restore();
		return true;
	}
	return false;
}

//! The Lullaby symbol ("Berço" logo): a crescent cradle and a pink play triangle.
//! The crescent uses \a crescent, the triangle \a pink. Drawn in a size x size square.
inline void
draw_logo(const Cairo::RefPtr<Cairo::Context>& cr, double size, const Gdk::RGBA& crescent, const Gdk::RGBA& pink)
{
	cr->save();
	cr->scale(size / 106.0, size / 106.0);
	cr->translate(3, 3);            // viewBox -3 -3 106 106
	cr->set_line_join(Cairo::LINE_JOIN_ROUND);

	cr->save();                     // transform="rotate(-14 50 54)"
	cr->translate(50, 54);
	cr->rotate(-14 * M_PI / 180.0);
	cr->translate(-50, -54);
	cr->begin_new_path();
	append_svg_path(cr, "M15.1 27.2A44 44 0 1 0 84.9 27.2A36 36 0 1 1 15.1 27.2Z");
	cr->restore();
	cr->set_source_rgba(crescent.get_red(), crescent.get_green(), crescent.get_blue(), crescent.get_alpha());
	cr->fill_preserve();
	cr->set_line_width(5);
	cr->stroke();

	cr->begin_new_path();
	append_svg_path(cr, "M39.1 24.5V48.5L58.6 36.5Z");
	cr->set_source_rgba(pink.get_red(), pink.get_green(), pink.get_blue(), pink.get_alpha());
	cr->fill_preserve();
	cr->set_line_width(13);
	cr->stroke();
	cr->restore();
}

//! The scalloped play button of the design (its 60 x 60 outline), with a play
//! triangle, or two pause bars while playing
inline void
draw_play_button(const Cairo::RefPtr<Cairo::Context>& cr, double size, const Gdk::RGBA& bg, const Gdk::RGBA& fg, bool playing)
{
	static const char* const scallop = "M30.0 1.0L31.7 1.3L33.2 2.3L34.7 3.6L35.9 5.0L37.2 6.1L38.4 6.8L39.9 7.1L41.6 7.0L43.4 6.8L45.3 6.7L47.1 7.0L48.6 7.8L49.7 9.1L50.3 10.8L50.5 12.8L50.6 14.6L50.8 16.3L51.3 17.7L52.3 18.8L53.6 19.8L55.2 20.8L56.7 22.0L57.9 23.4L58.6 25.0L58.5 26.7L57.9 28.4L56.8 30.0L55.7 31.5L54.8 32.9L54.3 34.3L54.3 35.8L54.7 37.4L55.2 39.2L55.6 41.1L55.7 42.9L55.1 44.5L54.0 45.8L52.4 46.7L50.5 47.2L48.7 47.7L47.1 48.1L45.8 48.9L44.9 50.0L44.1 51.5L43.4 53.2L42.5 54.9L41.4 56.4L39.9 57.3L38.2 57.5L36.4 57.2L34.7 56.4L33.0 55.6L31.5 54.9L30.0 54.7L28.5 54.9L27.0 55.6L25.3 56.4L23.6 57.2L21.8 57.5L20.1 57.3L18.6 56.4L17.5 54.9L16.6 53.2L15.9 51.5L15.1 50.0L14.2 48.9L12.9 48.1L11.3 47.7L9.5 47.2L7.6 46.7L6.0 45.8L4.9 44.5L4.3 42.9L4.4 41.1L4.8 39.2L5.3 37.4L5.7 35.8L5.7 34.3L5.2 32.9L4.3 31.5L3.2 30.0L2.1 28.4L1.5 26.7L1.4 25.0L2.1 23.4L3.3 22.0L4.8 20.8L6.4 19.8L7.7 18.8L8.7 17.7L9.2 16.3L9.4 14.6L9.5 12.8L9.7 10.8L10.3 9.1L11.4 7.8L12.9 7.0L14.7 6.7L16.6 6.8L18.4 7.0L20.1 7.1L21.6 6.8L22.8 6.1L24.1 5.0L25.3 3.6L26.8 2.3L28.3 1.3Z";
	cr->save();
	cr->scale(size / 60.0, size / 60.0);
	cr->begin_new_path();
	append_svg_path(cr, scallop);
	cr->set_source_rgba(bg.get_red(), bg.get_green(), bg.get_blue(), bg.get_alpha());
	cr->fill();
	cr->set_source_rgba(fg.get_red(), fg.get_green(), fg.get_blue(), fg.get_alpha());
	cr->translate(17, 17);
	cr->scale(1.08, 1.08);
	cr->begin_new_path();
	append_svg_path(cr, playing ? "M7 5h3.500v14H7zM13.500 5H17v14h-3.500z" : "M8 5v14l11-7z");
	cr->set_line_width(1.6);
	cr->set_line_join(Cairo::LINE_JOIN_ROUND);
	cr->fill_preserve();
	cr->stroke();
	cr->restore();
}

//! A theme colour (\@lb_*) from a widget's style, or \a fallback
inline Gdk::RGBA
theme_color(Gtk::Widget& w, const char* name, const char* fallback)
{
	Gdk::RGBA c;
	if (!w.get_style_context()->lookup_color(name, c))
		c.set(fallback);
	return c;
}

//! A drawing area showing a line icon in the widget's text colour.
//! \a name_fn gives the icon name at draw time, so the icon can change (for example with the theme).
inline Gtk::DrawingArea*
make_icon(std::function<std::string()> name_fn, int size)
{
	auto area = Gtk::manage(new Gtk::DrawingArea());
	area->set_size_request(size, size);
	area->set_halign(Gtk::ALIGN_CENTER);
	area->set_valign(Gtk::ALIGN_CENTER);
	area->signal_draw().connect([area, name_fn, size](const Cairo::RefPtr<Cairo::Context>& cr) {
		const Gdk::RGBA fg = area->get_style_context()->get_color(area->get_state_flags());
		draw_line_icon(cr, name_fn(), size, fg);
		return true;
	});
	return area;
}

inline Gtk::DrawingArea*
make_icon(const std::string& name, int size)
{
	return make_icon([name]() { return name; }, size);
}

//! GTK 3 does not clip children to a rounded card: paint the window's
//! background over the corners after the children are drawn.
inline void
round_corners(Gtk::Widget& widget, double radius)
{
	widget.signal_draw().connect([&widget, radius](const Cairo::RefPtr<Cairo::Context>& cr) {
		Gdk::RGBA bg("#0C181C");
		widget.get_style_context()->lookup_color("lb_fundo", bg);
		const double w = widget.get_allocated_width(), h = widget.get_allocated_height();
		const double r = std::min(radius, std::min(w, h)*0.5);
		cr->save();
		cr->set_fill_rule(Cairo::FILL_RULE_EVEN_ODD);
		cr->rectangle(0, 0, w, h);
		cr->begin_new_sub_path();
		cr->arc(w - r, r, r, -M_PI*0.5, 0.0);
		cr->arc(w - r, h - r, r, 0.0, M_PI*0.5);
		cr->arc(r, h - r, r, M_PI*0.5, M_PI);
		cr->arc(r, r, r, M_PI, M_PI*1.5);
		cr->close_path();
		cr->set_source_rgba(bg.get_red(), bg.get_green(), bg.get_blue(), 1.0);
		cr->fill();
		cr->restore();
		return false;
	}, true);
}

} // namespace lullaby_icons
} // namespace studio

#endif
