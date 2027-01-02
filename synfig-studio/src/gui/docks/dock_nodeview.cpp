/* === L U L L A B Y ======================================================= */
/*!	\file docks/dock_nodeview.cpp
**	\brief Interactive Harmony-style Node View dock panel (T4.3).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "dock_nodeview.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <vector>

#include <gdkmm/cursor.h>
#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/colorbutton.h>
#include <gtkmm/colorchooserdialog.h>
#include <gtkmm/comboboxtext.h>
#include <gtkmm/dialog.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/entry.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/gesturezoom.h>
#include <gtkmm/grid.h>
#include <gtkmm/label.h>
#include <gtkmm/listbox.h>
#include <gtkmm/menu.h>
#include <gtkmm/menubutton.h>
#include <gtkmm/checkmenuitem.h>
#include <gtkmm/menuitem.h>
#include <gtkmm/popover.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/separator.h>
#include <gtkmm/separatormenuitem.h>
#include <gtkmm/spinbutton.h>
#include <gtkmm/textview.h>
#include <gtkmm/togglebutton.h>
#include <gtkmm/tooltip.h>
#include <gdk/gdkkeysyms.h>

#include <gui/app.h>
#include <gui/lullaby_icons.h>
#include <gdkmm/general.h>
#include <gui/canvasview.h>
#include <gui/docks/dockmanager.h>
#include <gui/layerthumbnail.h>
#include <gui/localization.h>
#include <gui/macos_pinch.h>
#include <synfig/context.h>
#include <synfig/layers/layer_switch.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/software/surfacesw.h>
#include <synfigapp/action.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/nodeviewmodel.h>
#include <synfigapp/previewcache.h>
#include <synfigapp/xsheetmodel.h>

#endif

using namespace synfig;
using namespace synfigapp;
using namespace studio;

namespace {

static const double kPortRadius = 3.2;
static const double kPortHitRadius = 8.5;
static const double kGroupEnterBtnWidth = 20.0;
static const double kMinimapW = 172.0;
static const double kMinimapH = 112.0;
static const double kMinimapMargin = 12.0;

static bool perola_nodes();

struct PortHit {
	String item_id;
	int port_index;
	String kind;   // "transform" or "image"
	bool is_output;
	double wx;
	double wy;
	String name;
	String tip;

	PortHit(): port_index(0), is_output(false), wx(0.0), wy(0.0) {}
};

static double wire_bezier_dy(double y0, double y3)
{
	const double diff = y3 - y0;
	if (diff >= 0.0)
		return std::max(6.0, std::min(55.0, diff * 0.42));
	return std::max(18.0, std::min(70.0, (-diff) * 0.32));
}

static void parse_hex_rgb(const String& hex, double& r, double& g, double& b)
{
	r = 0.24; g = 0.28; b = 0.34;
	String s = hex;
	if (!s.empty() && s[0] == '#')
		s = s.substr(1);
	if (s.size() < 6)
		return;
	auto hex_byte = [](const String& str, size_t off) -> int {
		unsigned int val = 0;
		for (size_t i = 0; i < 2; ++i) {
			char c = str[off + i];
			val <<= 4;
			if (c >= '0' && c <= '9')      val |= static_cast<unsigned int>(c - '0');
			else if (c >= 'a' && c <= 'f') val |= static_cast<unsigned int>(10 + (c - 'a'));
			else if (c >= 'A' && c <= 'F') val |= static_cast<unsigned int>(10 + (c - 'A'));
			else return -1;
		}
		return static_cast<int>(val);
	};
	const int ri = hex_byte(s, 0);
	const int gi = hex_byte(s, 2);
	const int bi = hex_byte(s, 4);
	if (ri >= 0 && gi >= 0 && bi >= 0) {
		r = ri / 255.0;
		g = gi / 255.0;
		b = bi / 255.0;
	}
}

static String fit_text_ellipsis(const Cairo::RefPtr<Cairo::Context>& cr, const String& text, double max_width)
{
	if (text.empty() || max_width <= 6.0)
		return String();
	Cairo::TextExtents ext;
	cr->get_text_extents(text, ext);
	if (ext.x_advance <= max_width)
		return text;

	static const String kEllipsis = "…";
	Cairo::TextExtents ell_ext;
	cr->get_text_extents(kEllipsis, ell_ext);
	const double avail = max_width - ell_ext.x_advance;
	if (avail <= 2.0)
		return String();

	// Collect UTF-8 character boundaries for clean truncation
	std::vector<size_t> cuts;
	for (size_t i = 0; i < text.size(); ) {
		cuts.push_back(i);
		unsigned char ch = static_cast<unsigned char>(text[i]);
		size_t step = 1;
		if ((ch & 0xE0) == 0xC0)      step = 2;
		else if ((ch & 0xF0) == 0xE0) step = 3;
		else if ((ch & 0xF8) == 0xF0) step = 4;
		i = std::min(text.size(), i + step);
	}
	size_t lo = 0;
	size_t hi = cuts.size();
	while (lo + 1 < hi) {
		const size_t mid = (lo + hi) / 2;
		const String sub = text.substr(0, cuts[mid]);
		cr->get_text_extents(sub, ext);
		if (ext.x_advance <= avail)
			lo = mid;
		else
			hi = mid;
	}
	if (lo == 0)
		return String();
	return text.substr(0, cuts[lo]) + kEllipsis;
}

static const char* item_badge_glyph(const String& type)
{
	if (type == "peg")            return "P";
	if (type == "apply_peg")      return "A";
	if (type == "deformer")       return "~";
	if (type == "retime_transform") return "T";
	if (type == "loop_transform") return "L";
	if (type == "drawing")        return "D";
	if (type == "composite")      return "C";
	if (type == "cutter")         return "M";
	if (type == "effect")         return "E";
	if (type == "art_layer")      return "L";
	if (type == "auto_patch")     return "A";
	if (type == "group")          return "G";
	if (type == "display")        return "O";
	if (type == "write")          return "W";
	if (type == "camera")         return "K";
	if (type == "waypoint")       return "•";
	if (type == "note")           return "N";
	return "N";
}

static void rounded_rect(const Cairo::RefPtr<Cairo::Context>& cr, double x, double y, double w, double h, double r)
{
	const double pi = 3.14159265358979323846;
	const double rad = std::min(r, std::min(w * 0.5, h * 0.5));
	cr->begin_new_sub_path();
	cr->arc(x + w - rad, y + rad,     rad, -0.5 * pi, 0.0);
	cr->arc(x + w - rad, y + h - rad, rad,  0.0,      0.5 * pi);
	cr->arc(x + rad,     y + h - rad, rad,  0.5 * pi, pi);
	cr->arc(x + rad,     y + rad,     rad,  pi,       1.5 * pi);
	cr->close_path();
}

static void composite_trapezoid(const Cairo::RefPtr<Cairo::Context>& cr, double x, double y, double w, double h)
{
	const double inset = std::min(7.5, w * 0.14);
	cr->begin_new_sub_path();
	cr->move_to(x, y);
	cr->line_to(x + w, y);
	cr->line_to(x + w - inset, y + h);
	cr->line_to(x + inset, y + h);
	cr->close_path();
}

static void item_accent_color(const String& type, double& r, double& g, double& b)
{
	if (type == "peg")            { r = 0.28; g = 0.72; b = 0.48; } // Harmony Peg green
	else if (type == "deformer")  { r = 0.55; g = 0.45; b = 0.82; } // Curve deformer violet
	else if (type == "retime_transform" || type == "loop_transform") { r = 0.80; g = 0.72; b = 0.30; } // Timing gold
	else if (type == "apply_peg") { r = 0.24; g = 0.68; b = 0.62; } // Peg-apply teal
	else if (type == "drawing")   { r = 0.36; g = 0.62; b = 0.78; } // Harmony Drawing blue
	else if (type == "composite") { r = 0.26; g = 0.54; b = 0.74; } // Composite cyan-blue
	else if (type == "cutter")    { r = 0.88; g = 0.48; b = 0.70; } // Cutter magenta-pink
	else if (type == "effect")    { r = 0.86; g = 0.60; b = 0.28; } // Effect amber
	else if (type == "art_layer") { r = 0.46; g = 0.76; b = 0.64; } // Art-layer mint
	else if (type == "auto_patch"){ r = 0.66; g = 0.54; b = 0.84; } // Auto-patch lavender
	else if (type == "group")     { r = 0.54; g = 0.46; b = 0.78; } // Group violet
	else if (type == "display")   { r = 0.84; g = 0.34; b = 0.36; } // Display crimson
	else if (type == "write")     { r = 0.24; g = 0.74; b = 0.60; } // Write output emerald
	else if (type == "camera")    { r = 0.48; g = 0.66; b = 0.86; } // Camera slate-blue
	else if (type == "waypoint")  { r = 0.90; g = 0.74; b = 0.34; } // Waypoint junction gold
	else if (type == "note")      { r = 0.91; g = 0.84; b = 0.47; } // Sticky note yellow
	else if (type == "multi_in" || type == "multi_out") { r = 0.46; g = 0.54; b = 0.64; }
	else                          { r = 0.55; g = 0.60; b = 0.68; }
}

static bool is_matte_port(const NodeViewItem& item, const PortHit& p)
{
	if (p.is_output || p.kind != "image")
		return false;
	if (item.type == "drawing" && p.port_index == 0)
		return true;
	if ((item.type == "cutter" || (item.type == "effect" && item.image_in_count == 2)) && p.port_index == 1)
		return true;
	return false;
}

static void get_item_ports(const NodeViewItem& item, std::vector<PortHit>& out)
{
	out.clear();
	const double left = item.x - item.width * 0.5;
	const double top = item.y - item.height * 0.5;
	const double bot = item.y + item.height * 0.5;

	if (item.is_group_box || item.is_port_bar) {
		for (int side = 0; side < 2; ++side) {
			int count = 0, i = 0;
			for (const NodeViewPort& port : item.ports)
				count += port.is_output == (side == 1);
			for (const NodeViewPort& port : item.ports) {
				if (port.is_output != (side == 1))
					continue;
				PortHit p;
				p.item_id = item.id;
				p.port_index = port.index;
				p.kind = port.kind;
				// Seen from inside, what goes into the group comes out of the bar.
				p.is_output = port.is_output != item.is_port_bar;
				p.wx = item.x + (i++ - 0.5*(count - 1))*std::min(24.0, (item.width - 20.0)/std::max(1, count));
				p.wy = p.is_output ? bot : top;
				p.name = port.name;
				p.tip = port.tip;
				out.push_back(p);
			}
		}
		return;
	}

	// Top inputs
	if (item.has_transform_in) {
		PortHit p;
		p.item_id = item.id;
		p.port_index = 0;
		p.kind = "transform";
		p.is_output = false;
		p.wx = (item.image_in_count > 0) ? (left + 16.0) : item.x;
		p.wy = top;
		out.push_back(p);
	}

	if (item.image_in_count > 0) {
		const double x_start = item.has_transform_in ? (left + 34.0) : (left + 11.0);
		const double x_end = left + item.width - (item.has_z_in ? 22.0 : 11.0);
		if (item.type == "cutter" || (item.type == "effect" && item.image_in_count == 2)) {
			// Harmony Matte convention: Matte (port 1) on left, Image (port 0) on right
			PortHit p_matte;
			p_matte.item_id = item.id;
			p_matte.port_index = 1;
			p_matte.kind = "image";
			p_matte.is_output = false;
			p_matte.wx = left + item.width * 0.30;
			p_matte.wy = top;
			out.push_back(p_matte);

			PortHit p_img;
			p_img.item_id = item.id;
			p_img.port_index = 0;
			p_img.kind = "image";
			p_img.is_output = false;
			p_img.wx = left + item.width * 0.70;
			p_img.wy = top;
			out.push_back(p_img);
		} else if (item.image_in_count == 1) {
			PortHit p;
			p.item_id = item.id;
			p.port_index = 0;
			p.kind = "image";
			p.is_output = false;
			p.wx = item.has_transform_in ? (0.5 * (x_start + x_end)) : item.x;
			p.wy = top;
			out.push_back(p);
		} else {
			for (int k = 0; k < item.image_in_count; ++k) {
				const double frac = static_cast<double>(k) / static_cast<double>(item.image_in_count - 1);
				PortHit p;
				p.item_id = item.id;
				p.port_index = k;
				p.kind = "image";
				p.is_output = false;
				p.wx = x_start + frac * (x_end - x_start);
				p.wy = top;
				out.push_back(p);
			}
		}
	}

	if (item.has_z_in) {
		PortHit pz;
		pz.item_id = item.id;
		pz.port_index = 0;
		pz.kind = "z";
		pz.is_output = false;
		pz.wx = left + item.width - 9.0;
		pz.wy = top;
		out.push_back(pz);
	}

	// Bottom outputs
	if (item.has_transform_out && item.has_image_out) {
		PortHit pt;
		pt.item_id = item.id;
		pt.port_index = 0;
		pt.kind = "transform";
		pt.is_output = true;
		pt.wx = left + item.width * 0.30;
		pt.wy = bot;
		out.push_back(pt);

		PortHit pi;
		pi.item_id = item.id;
		pi.port_index = 0;
		pi.kind = "image";
		pi.is_output = true;
		pi.wx = left + item.width * 0.70;
		pi.wy = bot;
		out.push_back(pi);
	} else if (item.has_transform_out) {
		PortHit pt;
		pt.item_id = item.id;
		pt.port_index = 0;
		pt.kind = "transform";
		pt.is_output = true;
		pt.wx = item.x;
		pt.wy = bot;
		out.push_back(pt);
	} else if (item.has_image_out && item.has_z_out) {
		PortHit pi;
		pi.item_id = item.id;
		pi.port_index = 0;
		pi.kind = "image";
		pi.is_output = true;
		pi.wx = item.x - 10.0;
		pi.wy = bot;
		out.push_back(pi);

		PortHit pz;
		pz.item_id = item.id;
		pz.port_index = 1;
		pz.kind = "z";
		pz.is_output = true;
		pz.wx = item.x + 14.0;
		pz.wy = bot;
		out.push_back(pz);
	} else if (item.has_image_out) {
		PortHit pi;
		pi.item_id = item.id;
		pi.port_index = 0;
		pi.kind = "image";
		pi.is_output = true;
		pi.wx = item.x;
		pi.wy = bot;
		out.push_back(pi);
	}
}

static bool find_port_pos(
	const NodeViewItem& item,
	bool is_output,
	const String& kind,
	int port_index,
	double& out_x,
	double& out_y )
{
	std::vector<PortHit> ports;
	get_item_ports(item, ports);
	const PortHit* fallback = nullptr;
	for (size_t i = 0; i < ports.size(); ++i) {
		if (ports[i].is_output == is_output && ports[i].kind == kind) {
			if (ports[i].port_index == port_index) {
				out_x = ports[i].wx;
				out_y = ports[i].wy;
				return true;
			}
			if (!fallback)
				fallback = &ports[i];
		}
	}
	if (fallback) {
		out_x = fallback->wx;
		out_y = fallback->wy;
		return true;
	}
	out_x = item.x;
	out_y = is_output ? (item.y + item.height * 0.5) : (item.y - item.height * 0.5);
	return false;
}

//! One piece of a wire: the ends and the two control points of a Bezier curve.
struct WireCurve {
	double x0, y0, x1, y1, x2, y2, x3, y3;
	Point at(double t) const
	{
		const double u = 1.0 - t;
		return Point(u*u*u*x0 + 3.0*u*u*t*x1 + 3.0*u*t*t*x2 + t*t*t*x3,
		             u*u*u*y0 + 3.0*u*u*t*y1 + 3.0*u*t*t*y2 + t*t*t*y3);
	}
};

static std::vector<WireCurve> get_wire_curves(const NodeViewScene& scene, const NodeViewWire& w)
{
	std::vector<WireCurve> curves;
	const NodeViewItem* src = scene.find_item(w.src_item_id);
	const NodeViewItem* dst = scene.find_item(w.dst_item_id);
	if (!src || !dst)
		return curves;
	std::vector<Point> points(1);
	points.insert(points.end(), w.bends.begin(), w.bends.end());
	points.push_back(Point());
	find_port_pos(*src, true, w.kind, w.src_port, points.front()[0], points.front()[1]);
	find_port_pos(*dst, false, w.kind, w.dst_port, points.back()[0], points.back()[1]);
	const size_t last = points.size() - 1;
	auto tangent = [&](size_t i, size_t next) {
		if (i == 0 || i == last) {
			// Pérola: the design's curves, control points half way across
			if (perola_nodes())
				return Vector(0.0, std::max(4.0, 0.5 * std::fabs(points[next + 1][1] - points[next][1])));
			return Vector(0.0, wire_bezier_dy(points[next][1], points[next + 1][1]));
		}
		const Vector around = points[i + 1] - points[i - 1];
		return around.mag() < 1e-6 ? Vector() : around.norm()*0.3*(points[next + 1] - points[next]).mag();
	};
	for (size_t i = 0; i < last; ++i) {
		const Point a = points[i] + tangent(i, i), b = points[i + 1] - tangent(i + 1, i);
		curves.push_back({ points[i][0], points[i][1], a[0], a[1], b[0], b[1], points[i + 1][0], points[i + 1][1] });
	}
	return curves;
}

static bool is_box_id(const String& id)
{
	return id.compare(0, 8, "__grp__:") == 0;
}

static bool is_open_end(const NodeViewItem& item)
{
	return item.is_group_box || item.is_port_bar;
}

// Pérola node view (screen 05): the graph runs left to right with big cards. The model keeps
// Harmony's top-to-bottom layout; the view shows it transposed and stretched: screen x comes
// from the model's y (layers 66 apart become columns about 210 apart), screen y from the
// model's x (siblings 148 apart become rows about 118 apart).
static bool perola_nodes() { return !App::enable_mainwin_toolbar; }
static const double kPerolaA = 3.2;  //!< model y -> screen x
static const double kPerolaB = 0.8;  //!< model x -> screen y

//! The design's card size of a node, in screen pixels at 100%
static void perola_card_size(const NodeViewItem& it, double label_w, double& w, double& h)
{
	if (it.type == "drawing" || it.type == "art_layer")        { w = 204; h = 92; }
	else if (it.type == "deformer")                            { w = 172; h = 88; }
	else if (it.type == "composite")                           { w = 136; h = 140; }
	else if (it.type == "display")                             { w = 80;  h = 80; }
	else if (it.type == "note")                                { w = 200; h = 92; }
	else if (it.type == "waypoint")                            { w = 24;  h = 24; }
	else if (it.is_group_box)                                  { w = std::max(170.0, std::min(260.0, label_w + 100.0)); h = 72; }
	else { w = std::max(110.0, std::min(240.0, label_w + 92.0)); h = 56; }
}

//! Arrange keeps the cards of the design apart: the room of each card, back in model units
static LullabyNodeGraph::LayoutSizes perola_layout_sizes()
{
	LullabyNodeGraph::LayoutSizes sizes;
	if (!perola_nodes())
		return sizes;
	sizes.size = [](const LullabyGraphNode& n, Real& across, Real& along) {
		NodeViewItem it;
		it.type = n.type;
		it.is_group_box = false;
		double w = 0, h = 0;
		perola_card_size(it, 7.5 * (n.name.empty() ? n.id : n.name).size(), w, h);
		across = h / kPerolaB;
		along = w / kPerolaA;
	};
	sizes.gap_across = 36.0 / kPerolaB;
	sizes.gap_along = 90.0 / kPerolaA;
	return sizes;
}

static const char* kPerolaOutput = "M40.0 1.0L42.2 1.4L44.4 2.6L46.3 4.3L48.0 6.0L49.7 7.5L51.5 8.5L53.4 8.9L55.7 8.8L58.1 8.6L60.7 8.6L63.1 9.0L65.1 10.1L66.5 11.9L67.4 14.2L67.8 16.7L68.0 19.2L68.3 21.4L69.0 23.2L70.3 24.8L72.1 26.2L74.1 27.6L76.1 29.2L77.6 31.1L78.4 33.2L78.4 35.5L77.6 37.8L76.3 40.0L74.8 42.0L73.7 43.9L73.0 45.8L73.0 47.8L73.4 50.0L74.1 52.4L74.6 54.9L74.5 57.3L73.8 59.5L72.3 61.2L70.2 62.5L67.8 63.3L65.4 64.0L63.3 64.7L61.6 65.7L60.2 67.2L59.2 69.2L58.1 71.4L56.9 73.6L55.3 75.5L53.3 76.6L51.1 77.0L48.7 76.6L46.3 75.7L44.1 74.7L42.0 73.8L40.0 73.5L38.0 73.8L35.9 74.7L33.7 75.7L31.3 76.6L28.9 77.0L26.7 76.6L24.7 75.5L23.1 73.6L21.9 71.4L20.8 69.2L19.8 67.2L18.4 65.7L16.7 64.7L14.6 64.0L12.2 63.3L9.8 62.5L7.7 61.2L6.2 59.5L5.5 57.3L5.4 54.9L5.9 52.4L6.6 50.0L7.0 47.8L7.0 45.8L6.3 43.9L5.2 42.0L3.7 40.0L2.4 37.8L1.6 35.5L1.6 33.2L2.4 31.1L3.9 29.2L5.9 27.6L7.9 26.2L9.7 24.8L11.0 23.2L11.7 21.4L12.0 19.2L12.2 16.7L12.6 14.2L13.5 11.9L14.9 10.1L16.9 9.0L19.3 8.6L21.9 8.6L24.3 8.8L26.6 8.9L28.5 8.5L30.3 7.5L32.0 6.0L33.7 4.3L35.6 2.6L37.8 1.4Z";

static const double kThumbW = 56.0;
static const double kThumbH = 34.0;
static const size_t kMaxThumbs = 256; // 4 bytes a pixel, so less than 8 MB

static String to_lower_ascii(const String& s)
{
	String out = s;
	for (size_t i = 0; i < out.size(); ++i)
		out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[i])));
	return out;
}

static bool matches_search_tokens(const NodeCatalogEntry& e, const String& query)
{
	const String q = to_lower_ascii(query);
	if (q.empty())
		return true;
	const String hay = to_lower_ascii(e.label + " " + e.category + " " + e.type + " " + e.effect_type + " " + e.description);
	std::istringstream iss(q);
	String tok;
	while (iss >> tok) {
		if (hay.find(tok) == String::npos)
			return false;
	}
	return true;
}

static bool supports_thumbnail(const NodeViewItem& it)
{
	return !it.is_port_bar && (it.type == "drawing" || it.type == "composite" || it.type == "effect"
	                        || it.type == "cutter" || it.is_group_box);
}

static const double kThumbToggleW = 14.0;

} // anonymous namespace

namespace studio {

class NodeViewPanelWidget : public Gtk::Box
{
private:
	etl::loose_handle<CanvasView> canvas_view_;
	NodeViewModel model_;
	NodeViewScene scene_;
	std::vector<Layer::Handle> graph_layers_;
	bool updating_layer_combo_;

	// Toolbar & Breadcrumbs
	Gtk::Box toolbar_;
	Gtk::ComboBoxText layer_combo_;
	Gtk::ToggleButton btn_library_;
	Gtk::Button btn_add_node_;
	Gtk::Button btn_zoom_100_;
	Gtk::Button btn_fit_;
	Gtk::MenuButton btn_actions_;
	Gtk::Popover actions_popover_;
	Gtk::Box actions_box_;
	Gtk::Button btn_new_graph_;
	Gtk::Button btn_add_drawing_dlg_;
	Gtk::Button btn_from_stack_;
	Gtk::Button btn_to_stack_;
	Gtk::Button btn_group_;
	Gtk::Button btn_group_comp_;
	Gtk::Button btn_ungroup_;
	Gtk::Button btn_auto_layout_;
	Gtk::Button btn_order_dlg_;
	Gtk::Button btn_set_many_;
	Gtk::Button btn_thumb_settings_;
	Gtk::CheckButton chk_default_passthrough_;
	Gtk::CheckButton chk_auto_rename_;
	Gtk::CheckButton chk_snap_align_;
	Gtk::CheckButton chk_navigator_;
	Gtk::ComboBoxText combo_nav_corner_;
	// T6.10 Global Display toolbar, Preview Resolution, Render Write Nodes & Performance/Cache popovers
	Gtk::ComboBoxText display_combo_;
	bool updating_display_combo_ = false;
	Gtk::ComboBoxText preview_res_combo_;
	Gtk::Button btn_render_write_;
	Gtk::Button btn_perf_cache_;

	// Collapsible Harmony Node Library drawer
	Gtk::Box content_box_;
	Gtk::Box library_box_;
	Gtk::Entry library_search_;
	Gtk::ComboBoxText library_cat_combo_;
	Gtk::Box library_cat_btns_;
	Gtk::Button btn_cat_add_;
	Gtk::Button btn_cat_rename_;
	Gtk::Button btn_cat_remove_;
	Gtk::ScrolledWindow library_scroll_;
	Gtk::ListBox library_list_;
	std::vector<NodeCatalogEntry> library_entries_;
	bool updating_lib_cat_ = false;
	String active_lib_cat_ = "All";

	// Custom category inline popover (GTK4-safe, no Dialog::run)
	Gtk::Popover cat_popover_;
	Gtk::Entry cat_entry_;
	Gtk::Button cat_ok_btn_;
	bool cat_popover_rename_ = false;

	// Order Node View (Up / Down / Arc) popover
	Gtk::Popover order_popover_;
	Gtk::ComboBoxText order_dir_combo_;
	Gtk::SpinButton order_arc_spin_;
	Gtk::SpinButton order_h_spin_;
	Gtk::SpinButton order_v_spin_;
	Gtk::Button order_apply_btn_;

	// Thumbnail settings popover (Size, Resolution, Background)
	Gtk::Popover thumb_popover_;
	Gtk::ComboBoxText thumb_size_combo_;
	Gtk::ComboBoxText thumb_res_combo_;
	Gtk::ComboBoxText thumb_bg_combo_;
	Gtk::Button thumb_show_sel_btn_;
	Gtk::Button thumb_hide_all_btn_;

	// Add Drawing Layer popover (Vector/Bitmap, Extend Exposure, Add Parent Peg)
	Gtk::Popover add_drawing_popover_;
	Gtk::Entry add_drw_name_;
	Gtk::ComboBoxText add_drw_type_;
	Gtk::CheckButton add_drw_extend_;
	Gtk::CheckButton add_drw_peg_;
	Gtk::Button add_drw_ok_;

	// Set Properties for Many Layers popover
	Gtk::Popover set_many_popover_;
	Gtk::ComboBoxText many_enabled_combo_;
	Gtk::ComboBoxText many_comp_combo_;
	Gtk::CheckButton many_color_chk_;
	Gtk::ColorButton many_color_btn_;
	Gtk::CheckButton many_color_default_chk_;
	Gtk::CheckButton many_opacity_chk_;
	Gtk::SpinButton many_opacity_spin_;
	Gtk::CheckButton many_z_chk_;
	Gtk::SpinButton many_z_spin_;
	Gtk::Button many_apply_btn_;

	// Sticky Note inline editor popover
	Gtk::Popover note_popover_;
	Gtk::TextView note_text_view_;
	Gtk::Button note_save_btn_;
	String editing_note_id_;

	// T6.6 Colour-Override / Colour Fade editor popover
	Gtk::Popover cov_popover_;
	Gtk::Entry cov_indiv_entry_;
	Gtk::Entry cov_pal_entry_;
	Gtk::ComboBoxText cov_mode_combo_;
	Gtk::SpinButton cov_fade_spin_;
	Gtk::Button cov_apply_btn_;
	String editing_cov_id_;

	// T6.6 Animated Matte (Define Matte Point / Add / Remove / Inner-Outer Feather) popover
	Gtk::Popover matte_popover_;
	Gtk::SpinButton matte_idx_spin_;
	Gtk::SpinButton matte_x_spin_;
	Gtk::SpinButton matte_y_spin_;
	Gtk::SpinButton matte_vf_spin_;
	Gtk::SpinButton matte_frame_spin_;
	Gtk::SpinButton matte_fin_spin_;
	Gtk::SpinButton matte_fout_spin_;
	Gtk::Button matte_add_btn_;
	Gtk::Button matte_move_btn_;
	Gtk::Button matte_rem_btn_;
	Gtk::Button matte_feather_btn_;
	String editing_matte_id_;

	// T6.6 Drawing Render Properties popover (Turn Before Alignment / Flip H/V / AA / Texture Filter)
	Gtk::Popover drw_props_popover_;
	Gtk::ComboBoxText drw_turn_combo_;
	Gtk::CheckButton drw_fliph_chk_;
	Gtk::CheckButton drw_flipv_chk_;
	Gtk::ComboBoxText drw_aa_qual_combo_;
	Gtk::SpinButton drw_aa_exp_spin_;
	Gtk::ComboBoxText drw_tex_filter_combo_;
	Gtk::Button drw_props_apply_btn_;
	String editing_drw_id_;

	Gtk::Box crumb_bar_;
	Gtk::Button btn_up_;
	Gtk::Box crumb_buttons_box_;
	Gtk::Entry search_entry_;
	std::vector<NodeSearchHit> search_hits_;
	int search_hit_idx_;
	Gtk::Label status_label_;

	// Quick-Insert Popover
	Gtk::Popover insert_popover_;
	Gtk::Box insert_box_;
	Gtk::Entry insert_search_;
	Gtk::ScrolledWindow insert_scroll_;
	Gtk::ListBox insert_list_;
	std::vector<NodeCatalogEntry> filtered_catalog_;
	double pending_insert_wx_;
	double pending_insert_wy_;

	// Interactive Cairo Canvas
	Gtk::DrawingArea area_;
	Glib::RefPtr<Gtk::GestureZoom> zoom_gesture_;
	double pinch_start_zoom_;
	double pan_x_;
	double pan_y_;
	double zoom_;
	bool first_fit_done_;
	int fitted_w_ = 0, fitted_h_ = 0;
	double fitted_zoom_ = 0, fitted_pan_x_ = 0, fitted_pan_y_ = 0;

	// Selection & Interaction State
	std::set<String> selected_items_;
	int selected_wire_idx_;
	int selected_backdrop_ = -1;       //!< Index in the graph
	std::set<std::pair<int, int> > selected_bends_; //!< Multi-selected (wire_idx, bend_idx)
	std::vector< std::vector<Point> > drag_bends_; //!< Bend points of all wires when a drag starts
	int drag_bend_ = -1;               //!< Point of the selected wire being dragged
	NodeViewBackdrop drag_backdrop_;   //!< As it was when the drag started
	bool drag_backdrop_only_ = false;  //!< Alt+drag backdrop moves backdrop without nodes
	int drag_edge_x_ = 0;              //!< Side being resized: -1, 0 or 1. Both 0 to move.
	int drag_edge_y_ = 0;
	std::vector<NodeViewBackdrop> drag_backdrops_; //!< Those that move together
	bool show_thumbs_ = false;
	std::set<String> thumb_nodes_;     //!< Per-node thumbnail visibility (T / node arrow toggle)
	int thumb_size_idx_ = 0;           //!< 0=Small, 1=Medium, 2=Large
	int thumb_res_idx_ = 1;            //!< 0=Low, 1=Medium, 2=High
	int thumb_bg_idx_ = 0;             //!< 0=Checker, 1=Dark, 2=Light
	struct Thumb { Cairo::RefPtr<Cairo::ImageSurface> image; Layer::Handle drawing; bool dirty; };
	std::map<Layer::Handle, Thumb> thumbs_;
	std::map<String, Layer::Handle> thumb_layers_; //!< Resolved preview layer per node in scene
	sigc::connection conn_thumbs_;
	sigc::connection conn_time_;
	Gtk::CheckButton btn_thumbs_;
	int drop_wire_idx_ = -1;           //!< Wire under the node being dragged
	bool drag_detach_ = false;         //!< Alt+drag, as in Harmony, or Ctrl+drag, because some Linux desktops use Alt
	bool cut_mode_ = false;            //!< The next drag cuts wires
	bool snap_align_enabled_ = true;   //!< Magnetic snap-to-align while dragging nodes
	bool snap_guide_x_valid_ = false;
	double snap_guide_x_ = 0.0;
	bool snap_guide_y_valid_ = false;
	double snap_guide_y_ = 0.0;
	bool navigator_visible_ = true;    //!< Show/Hide Node View Navigator minimap
	int navigator_corner_ = 1;         //!< 0=Bottom-Left, 1=Bottom-Right, 2=Top-Left, 3=Top-Right
	bool has_pending_port_ = false;    //!< Ctrl+click first port waiting for second port
	PortHit pending_port_;
	bool has_clicked_port_ = false;    //!< Port name shown on click
	PortHit clicked_port_;
	String clicked_port_label_;
	std::vector<String> copied_items_; //!< Copied with Ctrl+C or cut with Ctrl+X
	Layer::Handle copied_from_;
	bool cut_clipboard_move_ = false;  //!< True after Ctrl+X to move items between groups on Ctrl+V
	int copied_backdrop_ = -1;
	bool copied_backdrop_with_contents_ = false;

	enum DragMode {
		DRAG_NONE,
		DRAG_PAN,
		DRAG_ZOOM,
		DRAG_NODES,
		DRAG_WIRE,
		DRAG_MARQUEE,
		DRAG_MINIMAP,
		DRAG_CUT,
		DRAG_BEND,
		DRAG_BACKDROP
	};
	DragMode drag_mode_;
	double drag_start_sx_;
	double drag_start_sy_;
	double drag_cur_sx_;
	double drag_cur_sy_;
	double pan_start_x_;
	double pan_start_y_;
	double drag_zoom_start_;
	std::map<String, Point> drag_node_origins_;
	PortHit drag_port_;
	bool space_pressed_;

	// Signal connections
	sigc::connection conn_param_changed_;
	sigc::connection conn_layer_inserted_;
	sigc::connection conn_layer_removed_;
	sigc::connection conn_layer_desc_;
	sigc::connection conn_selection_;
	sigc::connection conn_show_selection_;

	Gtk::Menu* active_menu_;
	Gtk::Popover paste_special_popover_;
	Gtk::ComboBoxText ps_mode_combo_;
	Gtk::CheckButton ps_keep_keys_;
	Gtk::Button ps_apply_btn_;

	void set_canvas_cursor(const char* name)
	{
		Glib::RefPtr<Gdk::Window> win = area_.get_window();
		if (!win)
			return;
		if (!name) {
			win->set_cursor();
			return;
		}
		Glib::RefPtr<Gdk::Display> disp = win->get_display();
		if (disp) {
			Glib::RefPtr<Gdk::Cursor> cur = Gdk::Cursor::create(disp, name);
			if (cur)
				win->set_cursor(cur);
		}
	}

	void zoom_at_screen(double target_zoom, double sx, double sy)
	{
		if (!std::isfinite(target_zoom) || target_zoom <= 0.0)
			return;
		double wx_before, wy_before;
		screen_to_world(sx, sy, wx_before, wy_before);

		zoom_ = std::max(0.04, std::min(3.5, target_zoom));

		double wx_after, wy_after;
		screen_to_world(sx, sy, wx_after, wy_after);
		pan_x_ += (wx_after - wx_before);
		pan_y_ += (wy_after - wy_before);
		update_status_zoom();
		area_.queue_draw();
	}

	// Coordinate transforms
	void world_to_screen(double wx, double wy, double& sx, double& sy) const
	{
		const double cx = area_.get_allocated_width() * 0.5;
		const double cy = area_.get_allocated_height() * 0.5;
		if (perola_nodes()) {
			sx = cx + (wy + pan_y_) * kPerolaA * zoom_;
			sy = cy + (wx + pan_x_) * kPerolaB * zoom_;
			return;
		}
		sx = cx + (wx + pan_x_) * zoom_;
		sy = cy + (wy + pan_y_) * zoom_;
	}

	//! A move of the pointer on screen, as a move of the pan (model units)
	void pan_by_screen(double dx, double dy, double base_x, double base_y)
	{
		if (perola_nodes()) {
			pan_x_ = base_x + dy / (kPerolaB * zoom_);
			pan_y_ = base_y + dx / (kPerolaA * zoom_);
		} else {
			pan_x_ = base_x + dx / zoom_;
			pan_y_ = base_y + dy / zoom_;
		}
	}

	void screen_to_world(double sx, double sy, double& wx, double& wy) const
	{
		const double cx = area_.get_allocated_width() * 0.5;
		const double cy = area_.get_allocated_height() * 0.5;
		if (perola_nodes()) {
			wx = (sy - cy) / (kPerolaB * zoom_) - pan_x_;
			wy = (sx - cx) / (kPerolaA * zoom_) - pan_y_;
			return;
		}
		wx = (sx - cx) / zoom_ - pan_x_;
		wy = (sy - cy) / zoom_ - pan_y_;
	}

	bool hit_port(double wx, double wy, PortHit& out) const
	{
		const double hit_r = kPortHitRadius / std::max(0.35, zoom_);
		for (int i = static_cast<int>(scene_.items.size()) - 1; i >= 0; --i) {
			std::vector<PortHit> ports;
			get_item_ports(scene_.items[i], ports);
			for (size_t k = 0; k < ports.size(); ++k) {
				// The middle of a node always belongs to the node, also when zoomed out.
				const NodeViewItem& item = scene_.items[i];
				if (!item.is_port_bar && std::fabs(wx - item.x) < item.width*0.5 && std::fabs(wy - item.y) < item.height*0.25)
					continue;
				if (std::hypot(wx - ports[k].wx, wy - ports[k].wy) <= hit_r) {
					out = ports[k];
					return true;
				}
			}
		}
		return false;
	}

	const NodeViewItem* hit_item(double wx, double wy) const
	{
		for (int i = static_cast<int>(scene_.items.size()) - 1; i >= 0; --i) {
			const NodeViewItem& it = scene_.items[i];
			if (wx >= it.x - it.width * 0.5 && wx <= it.x + it.width * 0.5
			 && wy >= it.y - it.height * 0.5 && wy <= it.y + it.height * 0.5)
				return &it;
		}
		return nullptr;
	}

	bool hit_group_enter_button(const NodeViewItem& it, double wx, double wy) const
	{
		if (!it.is_group_box)
			return false;
		const double right = it.x + it.width * 0.5;
		const double top = it.y - it.height * 0.5;
		const double bot = it.y + it.height * 0.5;
		return wx >= (right - kGroupEnterBtnWidth) && wx <= right && wy >= top && wy <= bot;
	}

	bool hit_thumb_toggle(const NodeViewItem& it, double wx, double wy) const
	{
		if (!supports_thumbnail(it) || it.type == "composite")
			return false;
		const double right_edge = it.x + it.width * 0.5 - (it.is_group_box ? kGroupEnterBtnWidth : 2.0);
		const double top = it.y - it.height * 0.5;
		const double label_h = node_shows_thumb(it) ? (it.height - thumb_box_h() - 4.0) : it.height;
		return wx >= (right_edge - kThumbToggleW) && wx <= right_edge
		    && wy >= top && wy <= (top + label_h);
	}

	double thumb_box_w() const
	{
		if (perola_nodes()) return 72.0;
		return thumb_size_idx_ == 2 ? 96.0 : (thumb_size_idx_ == 1 ? 74.0 : kThumbW);
	}

	double thumb_box_h() const
	{
		if (perola_nodes()) return 72.0;
		return thumb_size_idx_ == 2 ? 56.0 : (thumb_size_idx_ == 1 ? 44.0 : kThumbH);
	}

	int thumb_render_scale() const
	{
		return thumb_res_idx_ == 2 ? 3 : (thumb_res_idx_ == 1 ? 2 : 1);
	}

	bool node_shows_thumb(const NodeViewItem& it) const
	{
		if (!supports_thumbnail(it))
			return false;
		if (thumb_nodes_.count(it.id) > 0)
			return true;
		return (show_thumbs_ || perola_nodes()) && it.type == "drawing";
	}

	//! Resolve a previewable layer for any node (Drawing directly, or first upstream Drawing for Effects/Composites/Groups).
	Layer::Handle resolve_preview_layer(const String& item_id) const
	{
		if (is_box_id(item_id)) {
			const std::vector<String> inside = model_.nodes_of_items(std::vector<String>(1, item_id));
			for (size_t i = 0; i < inside.size(); ++i) {
				const LullabyGraphNode* n = model_.graph().find_node(inside[i]);
				if (n && n->type == "drawing") {
					if (Layer::Handle l = model_.find_layer_for_node(n->id))
						return l;
				}
			}
			return Layer::Handle();
		}
		const LullabyGraphNode* n = model_.graph().find_node(item_id);
		if (!n)
			return Layer::Handle();
		if (n->type == "drawing")
			return model_.find_layer_for_node(n->id);
		// Breadth-first search upstream along image wires to find a Drawing layer to preview.
		std::set<String> visited;
		std::vector<String> queue(1, item_id);
		visited.insert(item_id);
		for (size_t qi = 0; qi < queue.size(); ++qi) {
			const std::vector<LullabyGraphLink> inc = model_.graph().incoming_links(queue[qi], "image");
			for (size_t k = 0; k < inc.size(); ++k) {
				if (!visited.insert(inc[k].from).second)
					continue;
				const LullabyGraphNode* src = model_.graph().find_node(inc[k].from);
				if (src && src->type == "drawing") {
					if (Layer::Handle l = model_.find_layer_for_node(src->id))
						return l;
				}
				queue.push_back(inc[k].from);
			}
		}
		return Layer::Handle();
	}

	bool scene_world_bounds(double& minx, double& miny, double& maxx, double& maxy) const
	{
		if (scene_.items.empty() && scene_.backdrops.empty())
			return false;
		minx =  1e9; miny =  1e9;
		maxx = -1e9; maxy = -1e9;
		for (size_t i = 0; i < scene_.items.size(); ++i) {
			const NodeViewItem& it = scene_.items[i];
			minx = std::min(minx, it.x - it.width * 0.5);
			maxx = std::max(maxx, it.x + it.width * 0.5);
			miny = std::min(miny, it.y - it.height * 0.5);
			maxy = std::max(maxy, it.y + it.height * 0.5);
		}
		for (size_t i = 0; i < scene_.backdrops.size(); ++i) {
			const NodeViewBackdrop& bd = scene_.backdrops[i];
			minx = std::min(minx, bd.x);
			maxx = std::max(maxx, bd.x + bd.width);
			miny = std::min(miny, bd.y);
			maxy = std::max(maxy, bd.y + bd.height);
		}
		return (minx < maxx && miny < maxy);
	}

	bool minimap_visible() const
	{
		if (perola_nodes())
			return false;
		if (!navigator_visible_ || !model_.get_active_layer())
			return false;
		if (area_.get_allocated_width() < 260 || area_.get_allocated_height() < 180)
			return false;
		return !scene_.items.empty() || !scene_.backdrops.empty();
	}

	bool minimap_rect(double& mx, double& my, double& mw, double& mh) const
	{
		if (!minimap_visible())
			return false;
		const double aw = static_cast<double>(area_.get_allocated_width());
		const double ah = static_cast<double>(area_.get_allocated_height());
		mw = std::max(84.0, std::min(kMinimapW, aw * 0.36));
		mh = std::max(58.0, std::min(kMinimapH, ah * 0.34));
		// 0=Bottom-Left, 1=Bottom-Right, 2=Top-Left, 3=Top-Right
		const bool left = (navigator_corner_ == 0 || navigator_corner_ == 2);
		const bool top  = (navigator_corner_ == 2 || navigator_corner_ == 3);
		mx = left ? kMinimapMargin : (aw - mw - kMinimapMargin);
		my = top  ? kMinimapMargin : (ah - mh - kMinimapMargin);
		return true;
	}

	bool pan_from_minimap(double sx, double sy)
	{
		double mx, my, mw, mh;
		if (!minimap_rect(mx, my, mw, mh))
			return false;
		double minx, miny, maxx, maxy;
		if (!scene_world_bounds(minx, miny, maxx, maxy))
			return false;
		const double pad = 80.0;
		minx -= pad; miny -= pad; maxx += pad; maxy += pad;
		const double bw = std::max(100.0, maxx - minx);
		const double bh = std::max(100.0, maxy - miny);
		const double scale = std::min((mw - 12.0) / bw, (mh - 12.0) / bh);
		const double ox = mx + (mw - bw * scale) * 0.5;
		const double oy = my + (mh - bh * scale) * 0.5;
		const double wx = minx + (sx - ox) / scale;
		const double wy = miny + (sy - oy) / scale;
		pan_x_ = -wx;
		pan_y_ = -wy;
		area_.queue_draw();
		return true;
	}

	//! Wire under a point. `insert_id` keeps only the wires that this node can go into.
	int hit_wire(double wx, double wy, const String& insert_id = String(), int* segment = nullptr) const
	{
		double best_d = 8.0 / std::max(0.25, zoom_);
		int best_idx = -1;
		for (size_t i = 0; i < scene_.wires.size(); ++i) {
			const NodeViewWire& w = scene_.wires[i];
			const std::vector<WireCurve> curves = get_wire_curves(scene_, w);
			for (size_t k = 0; k < curves.size(); ++k) {
				double d = 1e9;
				for (int n = 0; n <= 20; ++n)
					d = std::min(d, double((curves[k].at(n/20.0) - Point(wx, wy)).mag()));
				if (d < best_d && (insert_id.empty() || (!w.links.empty() && model_.can_insert(insert_id, w.orig_link)))) {
					best_d = d;
					best_idx = static_cast<int>(i);
					if (segment)
						*segment = static_cast<int>(k);
				}
			}
		}
		return best_idx;
	}

	//! Bend point under a point: index of the wire and of the bend.
	bool hit_bend(double wx, double wy, int& wire, int& bend) const
	{
		const double tol = 7.0 / std::max(0.35, zoom_);
		for (size_t i = 0; i < scene_.wires.size(); ++i)
			for (size_t k = 0; k < scene_.wires[i].bends.size(); ++k)
				if ((scene_.wires[i].bends[k] - Point(wx, wy)).mag() <= tol) {
					wire = static_cast<int>(i);
					bend = static_cast<int>(k);
					return true;
				}
		return false;
	}

	//! Wires that the line of the cutter crosses.
	std::vector<NodeViewWire> wires_across(double ax, double ay, double bx, double by) const
	{
		std::vector<NodeViewWire> wires;
		auto side = [](double x0, double y0, double x1, double y1, double x, double y) {
			return (x1 - x0)*(y - y0) - (y1 - y0)*(x - x0) > 0.0;
		};
		for (const NodeViewWire& w : scene_.wires) {
			bool cut = false;
			for (const WireCurve& c : get_wire_curves(scene_, w)) {
				Point last(c.x0, c.y0);
				for (int i = 1; i <= 32 && !cut; ++i) {
					const Point p = c.at(i/32.0);
					cut = side(ax, ay, bx, by, last[0], last[1]) != side(ax, ay, bx, by, p[0], p[1])
					   && side(last[0], last[1], p[0], p[1], ax, ay) != side(last[0], last[1], p[0], p[1], bx, by);
					last = p;
				}
			}
			if (cut)
				wires.push_back(w);
		}
		return wires;
	}

	static double backdrop_header(const NodeViewBackdrop& bd, double zoom)
	{
		return std::min(bd.height * 0.35, std::max(24.0, std::min(72.0, 22.0 / std::max(0.08, zoom))));
	}

	//! Backdrop with its title bar or its border under a point, the smallest first. Sides are -1, 0 or 1.
	const NodeViewBackdrop* hit_backdrop(double wx, double wy, int& edge_x, int& edge_y) const
	{
		const double tol = 6.0 / std::max(0.1, zoom_);
		for (int i = static_cast<int>(scene_.backdrops.size()) - 1; i >= 0; --i) {
			const NodeViewBackdrop& bd = scene_.backdrops[i];
			if (wx < bd.x - tol || wx > bd.x + bd.width + tol || wy < bd.y - tol || wy > bd.y + bd.height + tol)
				continue;
			edge_x = std::fabs(wx - bd.x) <= tol ? -1 : std::fabs(wx - bd.x - bd.width) <= tol ? 1 : 0;
			edge_y = std::fabs(wy - bd.y) <= tol ? -1 : std::fabs(wy - bd.y - bd.height) <= tol ? 1 : 0;
			if (edge_x || edge_y || wy <= bd.y + backdrop_header(bd, zoom_))
				return &bd;
		}
		return nullptr;
	}

	const NodeViewBackdrop* find_backdrop(int index) const
	{
		for (const NodeViewBackdrop& bd : scene_.backdrops)
			if (bd.index == index)
				return &bd;
		return nullptr;
	}

	// Drawings show what they expose now. Only the ones in view are drawn, one at a time, when there is nothing else to do.
	static Layer::Handle exposed_drawing(const Layer::Handle& layer)
	{
		etl::handle<Layer_Switch> sw = etl::handle<Layer_Switch>::cast_dynamic(layer);
		return sw ? sw->get_current_layer() : layer;
	}

	void queue_thumbs()
	{
		if ((show_thumbs_ || perola_nodes() || !thumb_nodes_.empty()) && !conn_thumbs_.connected())
			conn_thumbs_ = Glib::signal_timeout().connect([this]() { return draw_next_thumb(); }, 30, Glib::PRIORITY_LOW);
	}

	bool draw_next_thumb()
	{
		if ((!show_thumbs_ && !perola_nodes() && thumb_nodes_.empty()) || !area_.get_mapped() || (canvas_view_ && canvas_view_->is_playing()))
			return false;
		double x0, y0, x1, y1;
		screen_to_world(0.0, 0.0, x0, y0);
		screen_to_world(area_.get_allocated_width(), area_.get_allocated_height(), x1, y1);
		const int rw = std::max(24, static_cast<int>(thumb_box_w()) * thumb_render_scale());
		const int rh = std::max(16, static_cast<int>(thumb_box_h()) * thumb_render_scale());
		for (const NodeViewItem& it : scene_.items) {
			if (!node_shows_thumb(it) || zoom_ < 0.45 || it.x + it.width < x0 || it.x - it.width > x1 || it.y + it.height < y0 || it.y - it.height > y1)
				continue;
			const Layer::Handle layer = thumb_layers_[it.id];
			if (!layer)
				continue;
			const Layer::Handle drawing = exposed_drawing(layer);
			const auto found = thumbs_.find(layer);
			if (found != thumbs_.end() && !found->second.dirty && found->second.drawing == drawing)
				continue;
			if (found == thumbs_.end() && thumbs_.size() >= kMaxThumbs)
				thumbs_.clear();
			thumbs_[layer] = { drawing ? render_layer_thumbnail(drawing, rw, rh) : Cairo::RefPtr<Cairo::ImageSurface>(), drawing, false };
			area_.queue_draw();
			return true;
		}
		return false;
	}

	//! A layer changed: the drawing that holds it is drawn again.
	void mark_thumb(const Layer::Handle& layer)
	{
		if (!show_thumbs_ && !perola_nodes() && thumb_nodes_.empty())
			return;
		for (Layer::Handle l = layer; l; l = Layer::Handle(l->get_parent_paste_canvas_layer())) {
			const auto found = thumbs_.find(l);
			if (found == thumbs_.end())
				continue;
			found->second.dirty = true;
			queue_thumbs();
			return;
		}
	}

	void refresh_display_combo()
	{
		updating_display_combo_ = true;
		display_combo_.remove_all();
		display_combo_.append("__ALL__", _("Display All"));
		const auto displays = model_.list_display_nodes();
		for (size_t i = 0; i < displays.size(); ++i)
			display_combo_.append(displays[i].first, displays[i].second);
		const String cur = model_.get_active_display();
		if (!cur.empty() && display_combo_.set_active_id(cur)) {
			// selected active display
		} else if (!displays.empty()) {
			display_combo_.set_active_id(displays.front().first);
		} else {
			display_combo_.set_active_id("__ALL__");
		}
		updating_display_combo_ = false;
	}

	void refresh_layer_combo()
	{
		updating_layer_combo_ = true;
		layer_combo_.remove_all();
		graph_layers_ = model_.find_node_graph_layers();

		int active_idx = -1;
		Layer::Handle cur = model_.get_active_layer();
		for (size_t i = 0; i < graph_layers_.size(); ++i) {
			String label = graph_layers_[i]->get_description();
			if (label.empty())
				label = _("Node Graph");
			layer_combo_.append(label);
			if (graph_layers_[i] == cur)
				active_idx = static_cast<int>(i);
		}
		refresh_display_combo();
		if (active_idx < 0 && !graph_layers_.empty()) {
			active_idx = 0;
			model_.set_active_layer(graph_layers_[0]);
		} else if (graph_layers_.empty()) {
			model_.set_active_layer(Layer::Handle());
		}
		if (active_idx >= 0)
			layer_combo_.set_active(active_idx);
		updating_layer_combo_ = false;
	}

	void rebuild_breadcrumbs()
	{
		std::vector<Gtk::Widget*> children = crumb_buttons_box_.get_children();
		for (size_t i = 0; i < children.size(); ++i) {
			crumb_buttons_box_.remove(*children[i]);
			delete children[i];
		}

		const std::vector<String> crumbs = model_.breadcrumbs();
		btn_up_.set_sensitive(crumbs.size() > 1);

		for (size_t i = 0; i < crumbs.size(); ++i) {
			if (i > 0) {
				Gtk::Label* sep = Gtk::manage(new Gtk::Label(" › "));
				crumb_buttons_box_.pack_start(*sep, false, false, 0);
			}
			const String path = crumbs[i];
			String label = _("Root");
			if (!path.empty()) {
				const size_t slash = path.rfind('/');
				label = (slash == String::npos) ? path : path.substr(slash + 1);
			}
			if (perola_nodes() && path.empty()) label = _("Scene");
			Gtk::Button* btn = Gtk::manage(new Gtk::Button(label));
			btn->set_relief(Gtk::RELIEF_NONE);
			btn->set_focus_on_click(false);
			if (i + 1 == crumbs.size()) btn->get_style_context()->add_class("atual");
			btn->signal_clicked().connect([this, path]() {
				// Not from inside the handler: the crumbs are rebuilt, this button too
				Glib::signal_idle().connect_once([this, path]() {
					model_.set_current_group(path);
					selected_items_.clear();
					selected_wire_idx_ = -1;
					refresh_scene();
					fit_view();
				});
			});
			crumb_buttons_box_.pack_start(*btn, false, false, 0);
		}
		crumb_buttons_box_.show_all_children();
		if (!perola_nodes()) crumb_buttons_box_.show();
		// Pérola: the trail shows only inside a group
		if (perola_nodes()) crumb_buttons_box_.set_visible(crumbs.size() > 1);
	}

	void refresh_scene()
	{
		model_.reload();
		scene_ = model_.build_scene();
		if (perola_nodes())
			apply_perola_sizes();
		sync_perola_empty();
		if (!find_backdrop(selected_backdrop_))
			selected_backdrop_ = -1;
		if (show_thumbs_ || perola_nodes() || !thumb_nodes_.empty()) {
			thumb_layers_.clear();
			const double tw = thumb_box_w();
			const double th = thumb_box_h();
			for (NodeViewItem& it : scene_.items)
				if (node_shows_thumb(it)) {
					if (!perola_nodes()) { // Pérola cards already hold their thumbnail
						it.height += th + 4.0;
						it.width = std::max(it.width, tw + 26.0);
					}
					thumb_layers_[it.id] = resolve_preview_layer(it.id);
				}
			queue_thumbs();
		}
		rebuild_breadcrumbs();

		// Drop stale selections
		for (auto it = selected_items_.begin(); it != selected_items_.end(); ) {
			if (!scene_.find_item(*it))
				it = selected_items_.erase(it);
			else
				++it;
		}
		if (selected_wire_idx_ >= static_cast<int>(scene_.wires.size()))
			selected_wire_idx_ = -1;

		const bool has_layer = bool(model_.get_active_layer());
		btn_add_node_.set_sensitive(true); // starts a graph when there is none
		btn_to_stack_.set_sensitive(has_layer);
		btn_auto_layout_.set_sensitive(has_layer && !scene_.items.empty());
		btn_zoom_100_.set_sensitive(has_layer && !scene_.items.empty());
		btn_fit_.set_sensitive(has_layer && !scene_.items.empty());
		search_entry_.set_sensitive(has_layer);
		update_selection_buttons();

		if (!has_layer) {
			status_label_.set_text(_("Press + to add the first node"));
		} else {
			status_label_.set_text(
				strprintf(_("%d/%d nodes  •  %d%%"),
					static_cast<int>(scene_.items.size()),
					static_cast<int>(model_.graph().nodes.size()),
					static_cast<int>(std::round(zoom_ * 100.0))) );
		}

		if (!first_fit_done_ && !scene_.items.empty() && area_.get_allocated_width() > 20) {
			fit_view();
			first_fit_done_ = true;
		}
		area_.queue_draw();
	}

	void update_selection_buttons()
	{
		bool has_real_node = false;
		bool has_group_box = false;
		for (auto it = selected_items_.begin(); it != selected_items_.end(); ++it) {
			const NodeViewItem* item = scene_.find_item(*it);
			if (!item)
				continue;
			if (item->is_group_box)
				has_group_box = true;
			else if (!item->is_port_bar)
				has_real_node = true;
		}
		btn_group_.set_sensitive(has_real_node || has_group_box);
		btn_ungroup_.set_sensitive(has_group_box || !model_.current_group().empty());
		Dock_NodeView::signal_node_selection_changed().emit();
	}

	void update_status_zoom()
	{
		if (!model_.get_active_layer())
			return;
		status_label_.set_text(
			strprintf(_("%d/%d nodes  •  %d%%"),
				static_cast<int>(scene_.items.size()),
				static_cast<int>(model_.graph().nodes.size()),
				static_cast<int>(std::round(zoom_ * 100.0))) );
	}

	void compute_fit_transform(double vw, double vh)
	{
		double minx, miny, maxx, maxy;
		if (!scene_world_bounds(minx, miny, maxx, maxy)) {
			pan_x_ = 0.0;
			pan_y_ = 0.0;
			zoom_ = 1.0;
			return;
		}
		const bool perola = perola_nodes();
		const double w = perola ? std::max(120.0, (maxy - miny) * kPerolaA + 80.0) : std::max(120.0, maxx - minx + 80.0);
		const double h = perola ? std::max(100.0, (maxx - minx) * kPerolaB + 80.0) : std::max(100.0, maxy - miny + 80.0);
		zoom_ = std::max(0.04, std::min(perola ? 1.0 : 1.5, std::min(vw / w, vh / h)));
		pan_x_ = -0.5 * (minx + maxx);
		pan_y_ = -0.5 * (miny + maxy);
	}

	void fit_view()
	{
		const double vw = std::max(200.0, static_cast<double>(area_.get_allocated_width()));
		const double vh = std::max(150.0, static_cast<double>(area_.get_allocated_height()));
		compute_fit_transform(vw, vh);
		update_status_zoom();
		area_.queue_draw();
	}

	void fit_selection_or_all()
	{
		if (selected_items_.empty()) {
			fit_view();
			return;
		}
		double minx =  1e9, miny =  1e9;
		double maxx = -1e9, maxy = -1e9;
		int count = 0;
		for (auto it = selected_items_.begin(); it != selected_items_.end(); ++it) {
			const NodeViewItem* item = scene_.find_item(*it);
			if (!item)
				continue;
			minx = std::min(minx, item->x - item->width * 0.5);
			maxx = std::max(maxx, item->x + item->width * 0.5);
			miny = std::min(miny, item->y - item->height * 0.5);
			maxy = std::max(maxy, item->y + item->height * 0.5);
			++count;
		}
		if (count == 0) {
			fit_view();
			return;
		}
		const double w = perola_nodes() ? std::max(240.0, (maxy - miny) * kPerolaA + 120.0) : std::max(240.0, maxx - minx + 120.0);
		const double h = perola_nodes() ? std::max(160.0, (maxx - minx) * kPerolaB + 120.0) : std::max(160.0, maxy - miny + 120.0);
		const double vw = std::max(200.0, static_cast<double>(area_.get_allocated_width()));
		const double vh = std::max(150.0, static_cast<double>(area_.get_allocated_height()));
		zoom_ = std::max(0.08, std::min(1.5, std::min(vw / w, vh / h)));
		pan_x_ = -0.5 * (minx + maxx);
		pan_y_ = -0.5 * (miny + maxy);
		update_status_zoom();
		area_.queue_draw();
	}

	void reset_zoom_100()
	{
		zoom_ = 1.0;
		update_status_zoom();
		area_.queue_draw();
	}

	void reset_pan()
	{
		pan_x_ = 0.0;
		pan_y_ = 0.0;
		area_.queue_draw();
	}

	void reset_view()
	{
		zoom_ = 1.0;
		pan_x_ = 0.0;
		pan_y_ = 0.0;
		update_status_zoom();
		area_.queue_draw();
	}

	void zoom_in()
	{
		zoom_at_screen(zoom_ * 1.2, area_.get_allocated_width() * 0.5, area_.get_allocated_height() * 0.5);
	}

	void zoom_out()
	{
		zoom_at_screen(zoom_ / 1.2, area_.get_allocated_width() * 0.5, area_.get_allocated_height() * 0.5);
	}

	void center_on_selection()
	{
		if (selected_items_.empty()) {
			fit_view();
			return;
		}
		double sumx = 0.0, sumy = 0.0;
		int count = 0;
		for (auto it = selected_items_.begin(); it != selected_items_.end(); ++it) {
			if (const NodeViewItem* item = scene_.find_item(*it)) {
				sumx += item->x;
				sumy += item->y;
				++count;
			}
		}
		if (count > 0) {
			pan_x_ = -(sumx / count);
			pan_y_ = -(sumy / count);
			area_.queue_draw();
		}
	}

	void warn(const char* text) const
	{
		if (canvas_view_)
			canvas_view_->get_ui_interface()->warning(text);
	}

	//! Tells the user to select nodes when there are none
	bool need_nodes() const
	{
		if (!selected_items_.empty())
			return true;
		warn(_("Select nodes in the Node View first."));
		return false;
	}

	void jump_to_next_search_hit()
	{
		const String q = search_entry_.get_text();
		if (q.empty())
			return;
		search_hits_ = model_.search_nodes(q);
		if (search_hits_.empty()) {
			warn(_("No node has this name."));
			return;
		}
		search_hit_idx_ = (search_hit_idx_ + 1) % static_cast<int>(search_hits_.size());
		const NodeSearchHit& hit = search_hits_[search_hit_idx_];
		if (model_.current_group() != hit.group) {
			model_.set_current_group(hit.group);
			refresh_scene();
		}
		selected_items_.clear();
		selected_items_.insert(hit.id);
		selected_wire_idx_ = -1;
		zoom_ = std::max(zoom_, 0.95);
		pan_x_ = -hit.x;
		pan_y_ = -hit.y;
		sync_studio_layer_selection(hit.id);
		update_selection_buttons();
		update_status_zoom();
		area_.queue_draw();
	}

	String port_display_name(const NodeViewItem& item, const PortHit& p) const
	{
		if (!p.name.empty())
			return p.name;
		if (p.kind == "transform")
			return p.is_output ? _("Transform Out") : _("Transform In");
		if (p.kind == "z")
			return p.is_output ? _("Output Z") : _("Input Z");
		if (is_matte_port(item, p))
			return item.is_inverted ? _("Matte (Inverted)") : _("Matte");
		if (!p.is_output && item.type == "composite")
			return strprintf(_("Input %d"), p.port_index + 1);
		return p.is_output ? _("Image Out") : _("Image In");
	}

	String port_tooltip_text(const PortHit& port) const
	{
		const NodeViewItem* owner = scene_.find_item(port.item_id);
		const String pname = owner ? port_display_name(*owner, port) : port.name;
		if (!port.tip.empty())
			return (pname.empty() ? String() : pname + "\n") + port.tip;

		String connected;
		for (size_t i = 0; i < scene_.wires.size(); ++i) {
			const NodeViewWire& w = scene_.wires[i];
			if (w.kind != port.kind)
				continue;
			if (port.is_output && w.src_item_id == port.item_id && w.src_port == port.port_index) {
				if (const NodeViewItem* dst = scene_.find_item(w.dst_item_id))
					connected += (connected.empty() ? "" : ", ") + dst->label;
			} else if (!port.is_output && w.dst_item_id == port.item_id && w.dst_port == port.port_index) {
				if (const NodeViewItem* src = scene_.find_item(w.src_item_id))
					connected += (connected.empty() ? "" : ", ") + src->label;
			}
		}
		String tip = pname;
		if (owner)
			tip += " (" + owner->label + ")";
		if (!connected.empty())
			tip += "\n" + String(port.is_output ? _("Connected to: ") : _("Connected from: ")) + connected;
		else
			tip += "\n" + String(_("Unconnected (Ctrl+click two ports to connect)"));
		return tip;
	}

	bool on_query_tooltip(int sx, int sy, bool, const Glib::RefPtr<Gtk::Tooltip>& tooltip)
	{
		double wx, wy;
		screen_to_world(sx, sy, wx, wy);
		PortHit port;
		if (hit_port(wx, wy, port)) {
			tooltip->set_text(port_tooltip_text(port));
			return true;
		}
		if (const NodeViewItem* it = hit_item(wx, wy)) {
			String tip = it->label;
			if (it->is_group_box) {
				tip += strprintf(_(" (Group • %d nodes)\nClick ▶ or double-click to enter"), it->member_count);
			} else if (!it->sublabel.empty() && it->sublabel != it->label) {
				tip += "  [" + it->type + " • " + it->sublabel + "]";
			} else {
				tip += "  [" + it->type + "]";
			}
			if (!it->enabled)
				tip += _("  (Disabled)");
			tooltip->set_text(tip);
			return true;
		}
		return false;
	}

	//! Nodes marked with a star come first. They are kept in the settings of the program.
	static String favorite_key(const NodeCatalogEntry& e) { return e.type + ":" + e.effect_type; }

	static std::set<String> read_favorites()
	{
		std::set<String> keys;
		std::istringstream in(synfigapp::Main::settings().get_value("node_view.favorites", ""));
		for (String key; std::getline(in, key, ' '); )
			if (!key.empty())
				keys.insert(key);
		return keys;
	}

	void toggle_favorite(const NodeCatalogEntry& e)
	{
		std::set<String> keys = read_favorites();
		if (!keys.erase(favorite_key(e)))
			keys.insert(favorite_key(e));
		String text;
		for (const String& key : keys)
			text += (text.empty() ? "" : " ") + key;
		synfigapp::Main::settings().set_value("node_view.favorites", text);
		populate_library_list();
	}

	//! Quick Insert MRU history (last 5 inserted node types).
	static std::vector<String> read_recent_nodes()
	{
		std::vector<String> keys;
		std::istringstream in(synfigapp::Main::settings().get_value("nodeview.recent_nodes", ""));
		for (String key; std::getline(in, key, ' '); )
			if (!key.empty() && keys.size() < 5)
				keys.push_back(key);
		return keys;
	}

	static void push_recent_node(const NodeCatalogEntry& e)
	{
		const String key = favorite_key(e);
		std::vector<String> keys = read_recent_nodes();
		keys.erase(std::remove(keys.begin(), keys.end(), key), keys.end());
		keys.insert(keys.begin(), key);
		if (keys.size() > 5)
			keys.resize(5);
		String text;
		for (size_t i = 0; i < keys.size(); ++i)
			text += (i == 0 ? "" : " ") + keys[i];
		synfigapp::Main::settings().set_value("nodeview.recent_nodes", text);
	}

	//! User-defined custom Node Library categories stored as "Cat=key1,key2;Cat2=key3".
	static std::map<String, std::vector<String> > read_custom_categories()
	{
		std::map<String, std::vector<String> > cats;
		const String raw = synfigapp::Main::settings().get_value("nodeview.custom_categories", "");
		std::istringstream in(raw);
		for (String entry; std::getline(in, entry, ';'); ) {
			const size_t eq = entry.find('=');
			if (eq == String::npos || eq == 0)
				continue;
			const String name = entry.substr(0, eq);
			std::vector<String>& items = cats[name];
			std::istringstream ks(entry.substr(eq + 1));
			for (String k; std::getline(ks, k, ','); )
				if (!k.empty())
					items.push_back(k);
		}
		return cats;
	}

	static void write_custom_categories(const std::map<String, std::vector<String> >& cats)
	{
		String out;
		for (auto it = cats.begin(); it != cats.end(); ++it) {
			if (!out.empty())
				out += ";";
			out += it->first + "=";
			for (size_t i = 0; i < it->second.size(); ++i)
				out += (i == 0 ? "" : ",") + it->second[i];
		}
		synfigapp::Main::settings().set_value("nodeview.custom_categories", out);
	}

	static std::vector<String> builtin_library_categories()
	{
		return {
			"All", "Favorites", "Recent",
			"3D", "Color", "Combine", "Deformation", "Filter", "Generator",
			"Group", "Matte", "Misc", "Move", "Output", "Particle", "Shading", "Timing"
		};
	}

	static bool is_builtin_category(const String& id)
	{
		const std::vector<String> b = builtin_library_categories();
		return std::find(b.begin(), b.end(), id) != b.end();
	}

	static String localized_category_label(const String& id)
	{
		if (id == "All")         return _("All");
		if (id == "Favorites")   return _("Favorites");
		if (id == "Recent")      return _("Recent (Last 5)");
		if (id == "3D")          return _("3D");
		if (id == "Color")       return _("Color");
		if (id == "Combine")     return _("Combine");
		if (id == "Deformation") return _("Deformation");
		if (id == "Filter")      return _("Filter");
		if (id == "Generator")   return _("Generator");
		if (id == "Group")       return _("Group");
		if (id == "Matte")       return _("Matte");
		if (id == "Misc")        return _("Misc");
		if (id == "Move")        return _("Move");
		if (id == "Output")      return _("Output");
		if (id == "Particle")    return _("Particle");
		if (id == "Shading")     return _("Shading");
		if (id == "Timing")      return _("Timing");
		return id;
	}

	void rebuild_library_categories()
	{
		updating_lib_cat_ = true;
		library_cat_combo_.remove_all();
		const std::vector<String> builtins = builtin_library_categories();
		for (size_t i = 0; i < builtins.size(); ++i)
			library_cat_combo_.append(builtins[i], localized_category_label(builtins[i]));
		const std::map<String, std::vector<String> > custom = read_custom_categories();
		for (auto it = custom.begin(); it != custom.end(); ++it)
			library_cat_combo_.append("custom:" + it->first, "★ " + it->first);
		if (!library_cat_combo_.set_active_id(active_lib_cat_)) {
			active_lib_cat_ = "All";
			library_cat_combo_.set_active_id("All");
		}
		const bool is_custom = active_lib_cat_.compare(0, 7, "custom:") == 0;
		btn_cat_rename_.set_sensitive(is_custom);
		btn_cat_remove_.set_sensitive(is_custom);
		updating_lib_cat_ = false;
	}

	void populate_library_list()
	{
		std::vector<Gtk::Widget*> children = library_list_.get_children();
		for (size_t i = 0; i < children.size(); ++i) {
			library_list_.remove(*children[i]);
			delete children[i];
		}
		library_entries_.clear();

		const String query = library_search_.get_text();
		const std::vector<NodeCatalogEntry> all = sorted_catalog();
		const std::set<String> favorites = read_favorites();
		const std::vector<String> recent = read_recent_nodes();
		const std::map<String, std::vector<String> > custom = read_custom_categories();

		std::vector<NodeCatalogEntry> source;
		if (!query.empty() || active_lib_cat_ == "All") {
			source = all;
		} else if (active_lib_cat_ == "Favorites") {
			for (size_t i = 0; i < all.size(); ++i)
				if (favorites.count(favorite_key(all[i])) > 0)
					source.push_back(all[i]);
		} else if (active_lib_cat_ == "Recent") {
			for (size_t r = 0; r < recent.size(); ++r)
				for (size_t i = 0; i < all.size(); ++i)
					if (favorite_key(all[i]) == recent[r])
						source.push_back(all[i]);
		} else if (active_lib_cat_.compare(0, 7, "custom:") == 0) {
			const String cname = active_lib_cat_.substr(7);
			auto cit = custom.find(cname);
			if (cit != custom.end()) {
				for (size_t k = 0; k < cit->second.size(); ++k)
					for (size_t i = 0; i < all.size(); ++i)
						if (favorite_key(all[i]) == cit->second[k])
							source.push_back(all[i]);
			}
		} else {
			const String loc_cat = localized_category_label(active_lib_cat_);
			for (size_t i = 0; i < all.size(); ++i) {
				if (all[i].category == active_lib_cat_ || all[i].category == loc_cat)
					source.push_back(all[i]);
			}
		}

		for (size_t i = 0; i < source.size(); ++i) {
			if (!matches_search_tokens(source[i], query))
				continue;
			const NodeCatalogEntry entry = source[i];
			library_entries_.push_back(entry);

			Gtk::Box* row = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 4));
			row->set_margin_start(4);
			row->set_margin_end(4);
			row->set_margin_top(2);
			row->set_margin_bottom(2);
			Gtk::Label* lbl = Gtk::manage(new Gtk::Label(entry.label));
			lbl->set_halign(Gtk::ALIGN_START);
			lbl->set_ellipsize(Pango::ELLIPSIZE_END);
			if (!entry.description.empty())
				row->set_tooltip_text(entry.label + " (" + entry.category + ")\n" + entry.description);

			Gtk::Button* star = Gtk::manage(new Gtk::Button(favorites.count(favorite_key(entry)) ? "★" : "☆"));
			star->set_relief(Gtk::RELIEF_NONE);
			star->set_can_focus(false);
			star->signal_clicked().connect([this, entry]() {
				toggle_favorite(entry);
				Glib::signal_idle().connect_once([this]() { populate_library_list(); });
			});

			Gtk::MenuButton* more = Gtk::manage(new Gtk::MenuButton());
			more->set_label("⋯");
			more->set_relief(Gtk::RELIEF_NONE);
			more->set_can_focus(false);
			Gtk::Menu* cmenu = Gtk::manage(new Gtk::Menu());
			Gtk::MenuItem* mi_ins = Gtk::manage(new Gtk::MenuItem(_("Insert Node")));
			mi_ins->signal_activate().connect([this, entry]() {
				if (!model_.get_active_layer() && !create_graph())
					return;
				double wx, wy;
				screen_to_world(area_.get_allocated_width() * 0.5, area_.get_allocated_height() * 0.5, wx, wy);
				add_catalog_node(entry, wx, wy);
			});
			cmenu->append(*mi_ins);
			if (!custom.empty()) {
				cmenu->append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
				for (auto cit = custom.begin(); cit != custom.end(); ++cit) {
					const String cname = cit->first;
					const String key = favorite_key(entry);
					const bool has = std::find(cit->second.begin(), cit->second.end(), key) != cit->second.end();
					Gtk::MenuItem* mi_c = Gtk::manage(new Gtk::MenuItem(
						has ? strprintf(_("Remove from '%s'"), cname.c_str())
						    : strprintf(_("Add to '%s'"), cname.c_str()) ));
					mi_c->signal_activate().connect([this, cname, key, has]() {
						std::map<String, std::vector<String> > cats = read_custom_categories();
						std::vector<String>& list = cats[cname];
						if (has)
							list.erase(std::remove(list.begin(), list.end(), key), list.end());
						else if (std::find(list.begin(), list.end(), key) == list.end())
							list.push_back(key);
						write_custom_categories(cats);
						Glib::signal_idle().connect_once([this]() { populate_library_list(); });
					});
					cmenu->append(*mi_c);
				}
			}
			cmenu->show_all();
			more->set_popup(*cmenu);

			row->pack_start(*star, false, false, 0);
			row->pack_start(*lbl, true, true, 0);
			row->pack_end(*more, false, false, 0);
			library_list_.append(*row);
		}
		library_list_.show_all();
	}

	static std::vector<NodeCatalogEntry> sorted_catalog()
	{
		std::vector<NodeCatalogEntry> all = NodeViewModel::node_catalog();
		const std::set<String> favorites = read_favorites();
		std::stable_partition(all.begin(), all.end(), [&](const NodeCatalogEntry& e) { return favorites.count(favorite_key(e)) > 0; });
		return all;
	}

	void populate_insert_list(const String& query)
	{
		std::vector<Gtk::Widget*> children = insert_list_.get_children();
		for (size_t i = 0; i < children.size(); ++i) {
			insert_list_.remove(*children[i]);
			delete children[i];
		}
		filtered_catalog_.clear();

		const std::vector<NodeCatalogEntry> all = sorted_catalog();
		const std::set<String> favorites = read_favorites();
		const std::vector<String> recent = read_recent_nodes();
		std::set<String> recent_shown;

		auto append_entry = [&](const NodeCatalogEntry& entry, bool is_recent) {
			filtered_catalog_.push_back(entry);
			Gtk::Box* row_box = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
			row_box->set_margin_start(6);
			row_box->set_margin_end(6);
			row_box->set_margin_top(3);
			row_box->set_margin_bottom(3);
			if (!entry.description.empty())
				row_box->set_tooltip_text(entry.description);
			Gtk::Label* lbl = Gtk::manage(new Gtk::Label(entry.label));
			lbl->set_halign(Gtk::ALIGN_START);
			Gtk::Label* cat = Gtk::manage(new Gtk::Label(is_recent ? _("Recent") : entry.category));
			cat->set_opacity(0.6);
			Gtk::Button* star = Gtk::manage(new Gtk::Button(favorites.count(favorite_key(entry)) ? "★" : "☆"));
			star->set_relief(Gtk::RELIEF_NONE);
			star->set_can_focus(false);
			star->set_tooltip_text(_("Keep this node at the top of the list"));
			star->signal_clicked().connect([this, entry]() {
				toggle_favorite(entry);
				Glib::signal_idle().connect_once([this]() { populate_insert_list(insert_search_.get_text()); });
			});
			row_box->pack_start(*star, false, false, 0);
			row_box->pack_start(*lbl, true, true, 0);
			row_box->pack_end(*cat, false, false, 0);
			insert_list_.append(*row_box);
		};

		// When query is empty, show Quick Insert MRU history (last 5 nodes) first.
		if (query.empty()) {
			for (size_t r = 0; r < recent.size(); ++r) {
				for (size_t i = 0; i < all.size(); ++i) {
					if (favorite_key(all[i]) == recent[r] && recent_shown.insert(recent[r]).second)
						append_entry(all[i], true);
				}
			}
		}

		for (size_t i = 0; i < all.size(); ++i) {
			if (recent_shown.count(favorite_key(all[i])) > 0)
				continue;
			if (!matches_search_tokens(all[i], query))
				continue;
			append_entry(all[i], false);
		}
		insert_list_.show_all();
		if (Gtk::ListBoxRow* first = insert_list_.get_row_at_index(0))
			insert_list_.select_row(*first);
	}

	void open_quick_insert(double wx, double wy, Gtk::Widget& anchor)
	{
		pending_insert_wx_ = wx;
		pending_insert_wy_ = wy;
		insert_popover_.set_relative_to(anchor);
		insert_search_.set_text("");
		populate_insert_list("");
		insert_popover_.popup();
		insert_search_.grab_focus();
	}

	void commit_quick_insert(int index)
	{
		if (index < 0 || index >= static_cast<int>(filtered_catalog_.size()))
			return;
		const NodeCatalogEntry e = filtered_catalog_[index];
		if (!model_.get_active_layer() && !create_graph())
			return;
		insert_popover_.popdown();
		add_catalog_node(e, pending_insert_wx_, pending_insert_wy_);
	}

	//! Goes into the selected wire when it fits there.
	void add_catalog_node(const NodeCatalogEntry& e, double wx, double wy)
	{
		push_recent_node(e);
		if (active_lib_cat_ == "Recent")
			populate_library_list();
		String id;
		if (e.type == "note") {
			id = model_.add_note_node(e.default_name, "", wx, wy);
			select_new_node(id);
			if (!id.empty())
				action_edit_note(id);
			return;
		}
		if (selected_wire_idx_ >= 0 && selected_wire_idx_ < static_cast<int>(scene_.wires.size())) {
			const NodeViewWire& wire = scene_.wires[selected_wire_idx_];
			const NodeViewItem* src = scene_.find_item(wire.src_item_id);
			const NodeViewItem* dst = scene_.find_item(wire.dst_item_id);
			if (src && dst)
				id = model_.add_node_on_link(
					e.type, e.default_name, 0.5*(src->x + dst->x), 0.5*(src->y + dst->y), e.effect_type, LullabyGraphLink(wire.orig_link) );
		}
		if (id.empty())
			id = model_.add_node(e.type, e.default_name, wx, wy, e.effect_type, String(), selected_node_id());
		select_new_node(id);
	}

	bool create_graph()
	{
		if (!model_.create_node_graph_layer(_("Node Graph")))
			return false;
		refresh_layer_combo();
		first_fit_done_ = false;
		refresh_scene();
		return true;
	}

	//! The only selected node, or empty.
	String selected_node_id() const
	{
		return selected_items_.size() == 1 ? *selected_items_.begin() : String();
	}

	void select_new_node(const String& node_id)
	{
		if (node_id.empty())
			return;
		selected_items_.clear();
		selected_items_.insert(node_id);
		selected_wire_idx_ = -1;
		refresh_scene();
		sync_studio_layer_selection(node_id);
		area_.grab_focus(); // so F2, Delete and the other keys act on the new node

		const NodeViewItem* item = scene_.find_item(node_id);
		double x0, y0, x1, y1;
		screen_to_world(0.0, 0.0, x0, y0);
		screen_to_world(area_.get_allocated_width(), area_.get_allocated_height(), x1, y1);
		if (item && (item->x - 0.5*item->width < x0 || item->x + 0.5*item->width > x1
		          || item->y - item->height < y0 || item->y + item->height > y1))
			fit_view();
	}

	std::vector<String> selected_ids() const
	{
		return std::vector<String>(selected_items_.begin(), selected_items_.end());
	}

	void copy_items(const std::vector<String>& items, NodeViewModel::CopyMode mode)
	{
		if (items.empty()) {
			need_nodes();
			return;
		}
		const std::vector<String> copies = model_.copy_items(items, mode);
		if (copies.empty()) {
			warn(_("These nodes cannot be copied."));
			return;
		}
		selected_items_ = std::set<String>(copies.begin(), copies.end());
		selected_wire_idx_ = -1;
		refresh_scene();
		fit_view();
		area_.grab_focus();
	}

	void action_copy()
	{
		if (selected_backdrop_ >= 0 && selected_items_.empty()) {
			copied_backdrop_ = selected_backdrop_;
			copied_backdrop_with_contents_ = false;
			copied_items_.clear();
			cut_clipboard_move_ = false;
			copied_from_ = model_.get_active_layer();
			return;
		}
		if (!need_nodes())
			return;
		copied_backdrop_ = -1;
		copied_items_ = selected_ids();
		cut_clipboard_move_ = false;
		copied_from_ = model_.get_active_layer();
	}

	void action_cut()
	{
		if (!need_nodes())
			return;
		copied_backdrop_ = -1;
		copied_items_ = selected_ids();
		cut_clipboard_move_ = true;
		copied_from_ = model_.get_active_layer();
	}

	void action_paste()
	{
		if (copied_backdrop_ >= 0 && copied_items_.empty()) {
			if (copied_from_ != model_.get_active_layer())
				return;
			const int idx = model_.copy_backdrop(copied_backdrop_, copied_backdrop_with_contents_, Vector(36.0, 36.0));
			if (idx >= 0) {
				selected_backdrop_ = idx;
				selected_items_.clear();
				refresh_scene();
			}
			return;
		}
		if (copied_items_.empty()) {
			warn(_("There is nothing to paste. Copy some nodes first."));
			return;
		}
		if (copied_from_ != model_.get_active_layer()) {
			if (canvas_view_)
				canvas_view_->get_ui_interface()->error(_("Nodes can only be pasted in the Node Graph they came from. Use Plug-Ins > Save as Template for other scenes."));
			return;
		}
		if (cut_clipboard_move_) {
			const std::vector<String> to_move = copied_items_;
			cut_clipboard_move_ = false;
			copied_items_.clear();
			if (model_.move_items_to_group(to_move, model_.current_group())) {
				selected_items_ = std::set<String>(to_move.begin(), to_move.end());
				refresh_scene();
			}
			return;
		}
		copy_items(copied_items_, NodeViewModel::COPY_CLONE);
	}

	//! Harmony's clone: shared drawings and timing, own position (the Local parameters of Harmony)
	void action_clone_drawings_and_timing()
	{
		if (!need_nodes())
			return;
		const std::vector<String> created = model_.clone_drawings_and_timing(selected_ids());
		if (created.empty()) {
			warn(_("These nodes cannot be cloned."));
			return;
		}
		selected_items_ = std::set<String>(created.begin(), created.end());
		selected_wire_idx_ = -1;
		refresh_scene();
		fit_view();
		area_.grab_focus();
	}

	void action_clone_drawings_only()
	{
		if (!need_nodes())
			return;
		const std::vector<String> created = model_.clone_drawings_only(selected_ids());
		if (created.empty()) {
			warn(_("These nodes cannot be cloned."));
			return;
		}
		selected_items_ = std::set<String>(created.begin(), created.end());
		selected_wire_idx_ = -1;
		refresh_scene();
		fit_view();
		area_.grab_focus();
	}

	void action_parent_peg(bool one_per_node)
	{
		if (!model_.get_active_layer() && !create_graph())
			return;
		if (selected_items_.empty()) {
			double wx, wy;
			screen_to_world(area_.get_allocated_width() * 0.5, area_.get_allocated_height() * 0.5, wx, wy);
			select_new_node(model_.add_node("peg", "Peg", wx, wy));
			return;
		}
		const std::vector<String> pegs = model_.add_parent_peg(selected_ids(), one_per_node);
		if (pegs.empty()) {
			warn(_("Select nodes that accept a parent Peg first."));
			return;
		}
		selected_items_ = std::set<String>(pegs.begin(), pegs.end());
		selected_wire_idx_ = -1;
		refresh_scene();
		sync_studio_layer_selection(pegs.front());
		area_.grab_focus();
	}

	void action_move_to_parent_group()
	{
		if (!need_nodes())
			return;
		if (model_.current_group().empty()) {
			warn(_("Already at the Root group."));
			return;
		}
		if (model_.move_items_to_parent_group(selected_ids())) {
			selected_items_.clear();
			refresh_scene();
		}
	}

	void action_toggle_selected_thumbs()
	{
		if (!need_nodes())
			return;
		bool any_hidden = false;
		for (auto it = selected_items_.begin(); it != selected_items_.end(); ++it) {
			const NodeViewItem* item = scene_.find_item(*it);
			if (item && supports_thumbnail(*item) && !node_shows_thumb(*item)) {
				any_hidden = true;
				break;
			}
		}
		for (auto it = selected_items_.begin(); it != selected_items_.end(); ++it) {
			const NodeViewItem* item = scene_.find_item(*it);
			if (!item || !supports_thumbnail(*item))
				continue;
			if (any_hidden)
				thumb_nodes_.insert(*it);
			else
				thumb_nodes_.erase(*it);
		}
		if (!any_hidden && show_thumbs_) {
			show_thumbs_ = false;
			btn_thumbs_.set_active(false);
		}
		refresh_scene();
	}

	void action_hide_all_thumbs()
	{
		thumb_nodes_.clear();
		if (show_thumbs_) {
			show_thumbs_ = false;
			synfigapp::Main::settings().set_value("node_view.thumbnails", false);
			btn_thumbs_.set_active(false);
		}
		thumbs_.clear();
		refresh_scene();
	}

	void action_edit_note(const String& node_id)
	{
		const LullabyGraphNode* n = model_.graph().find_node(node_id);
		if (!n || n->type != "note")
			return;
		editing_note_id_ = node_id;
		auto it = n->params.find("text");
		note_text_view_.get_buffer()->set_text(it != n->params.end() ? it->second : String());
		double sx = area_.get_allocated_width() * 0.5;
		double sy = area_.get_allocated_height() * 0.5;
		world_to_screen(n->x, n->y, sx, sy);
		note_popover_.set_pointing_to(Gdk::Rectangle(
			std::max(10, std::min(area_.get_allocated_width() - 10, static_cast<int>(sx))),
			std::max(10, std::min(area_.get_allocated_height() - 10, static_cast<int>(sy))), 1, 1));
		note_popover_.popup();
		note_text_view_.grab_focus();
	}

	void action_open_order_popover()
	{
		order_popover_.set_pointing_to(Gdk::Rectangle(
			area_.get_allocated_width() / 2, area_.get_allocated_height() / 2, 1, 1));
		order_popover_.popup();
	}

	void action_open_thumb_settings()
	{
		thumb_popover_.set_pointing_to(Gdk::Rectangle(
			area_.get_allocated_width() / 2, area_.get_allocated_height() / 2, 1, 1));
		thumb_popover_.popup();
	}

	void action_open_add_drawing_popover(double wx, double wy)
	{
		pending_insert_wx_ = wx;
		pending_insert_wy_ = wy;
		add_drw_name_.set_text("Drawing");
		add_drawing_popover_.set_pointing_to(Gdk::Rectangle(
			area_.get_allocated_width() / 2, area_.get_allocated_height() / 2, 1, 1));
		add_drawing_popover_.popup();
		add_drw_name_.grab_focus();
	}

	void action_open_set_many_popover()
	{
		if (!need_nodes())
			return;
		many_enabled_combo_.set_active_id("keep");
		many_comp_combo_.set_active_id("keep");
		many_color_chk_.set_active(false);
		many_color_default_chk_.set_active(false);
		many_opacity_chk_.set_active(false);
		many_z_chk_.set_active(false);
		set_many_popover_.set_pointing_to(Gdk::Rectangle(
			area_.get_allocated_width() / 2, area_.get_allocated_height() / 2, 1, 1));
		set_many_popover_.popup();
	}

	void action_paste_special()
	{
		if (copied_items_.empty()) {
			warn(_("There is nothing to paste. Copy some nodes first."));
			return;
		}
		if (copied_from_ != model_.get_active_layer()) {
			if (canvas_view_)
				canvas_view_->get_ui_interface()->error(_("Nodes can only be pasted in the Node Graph they came from. Use Plug-Ins > Save as Template for other scenes."));
			return;
		}
		paste_special_popover_.set_pointing_to(Gdk::Rectangle(
			area_.get_allocated_width() / 2, area_.get_allocated_height() / 2, 1, 1));
		paste_special_popover_.popup();
	}

	void action_composite()
	{
		if (!need_nodes())
			return;
		const String id = model_.add_composite(selected_ids());
		if (id.empty())
			warn(_("The selected nodes have no image to join."));
		select_new_node(id);
	}

	//! Put the selected nodes in a row or in a column, without covering each other.
	void action_align(bool row)
	{
		std::vector<const NodeViewItem*> items;
		for (const String& id : selected_items_)
			if (const NodeViewItem* item = scene_.find_item(id))
				if (!item->is_port_bar)
					items.push_back(item);
		if (items.size() < 2) {
			warn(_("Select two or more nodes to align."));
			return;
		}
		std::sort(items.begin(), items.end(), [row](const NodeViewItem* a, const NodeViewItem* b) {
			return row ? a->x < b->x : a->y < b->y;
		});
		double line = 0.0;
		for (const NodeViewItem* item : items)
			line += (row ? item->y : item->x)/items.size();
		std::map<String, Point> places;
		double next = row ? items.front()->x : items.front()->y;
		for (size_t i = 0; i < items.size(); ++i) {
			const NodeViewItem& item = *items[i];
			if (i > 0)
				next = std::max(row ? item.x : item.y,
					next + (row ? 0.5*(items[i - 1]->width + item.width) + 18.0 : 0.5*(items[i - 1]->height + item.height) + 26.0));
			places[item.id] = row ? Point(next, line) : Point(line, next);
		}
		if (model_.move_nodes(places))
			refresh_scene();
	}

	void add_menu_item(const String& label, const std::function<void()>& action)
	{
		Gtk::MenuItem* item = Gtk::manage(new Gtk::MenuItem(label));
		item->signal_activate().connect(action);
		active_menu_->append(*item);
	}

	//! Commands for all the selected nodes and group boxes.
	void add_selection_menu()
	{
		active_menu_->append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
		add_menu_item(_("Enable Selected (A)"), [this]() {
			if (model_.set_nodes_enabled(selected_ids(), true))
				refresh_scene();
		});
		add_menu_item(_("Disable Selected (D)"), [this]() {
			if (model_.set_nodes_enabled(selected_ids(), false))
				refresh_scene();
		});
		add_menu_item(_("Enable All Nodes"), [this]() {
			if (model_.set_all_nodes_enabled(true))
				refresh_scene();
		});
		add_menu_item(_("Disable All Others"), [this]() {
			if (model_.disable_other_nodes(selected_ids()))
				refresh_scene();
		});
		active_menu_->append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
		add_menu_item(_("Add Shared Parent Peg (Ctrl+P)"), [this]() { action_parent_peg(false); });
		add_menu_item(_("Add Parent Peg to Each (Ctrl+Shift+P)"), [this]() { action_parent_peg(true); });
		add_menu_item(_("New Composite for Selection (Ctrl+H)"), [this]() { action_composite(); });
		add_menu_item(_("Group Selection (Ctrl+G)"), [this]() { action_group_selected(); });
		add_menu_item(_("Group Selection With Composite (Ctrl+Shift+G)"), [this]() { action_group_with_composite(); });
		if (!model_.current_group().empty())
			add_menu_item(_("Move to Parent Group"), [this]() { action_move_to_parent_group(); });
		active_menu_->append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
		add_menu_item(_("Cut for Group Move (Ctrl+X)"), [this]() { action_cut(); });
		add_menu_item(_("Copy (Ctrl+C, paste with Ctrl+V)"), [this]() { action_copy(); });
		add_menu_item(_("Clone: Drawings and Timing"), [this]() { action_clone_drawings_and_timing(); });
		add_menu_item(_("Clone: Drawings Only"), [this]() { action_clone_drawings_only(); });
		add_menu_item(_("Duplicate (Ctrl+Shift+D)"), [this]() { copy_items(selected_ids(), NodeViewModel::COPY_DUPLICATE); });
		add_menu_item(_("Duplicate Mirrored (Ctrl+M)"), [this]() { copy_items(selected_ids(), NodeViewModel::COPY_MIRROR); });
		add_menu_item(_("Set Properties for Many Layers..."), [this]() { action_open_set_many_popover(); });
		add_menu_item(_("Show / Hide Selected Thumbnails (T)"), [this]() { action_toggle_selected_thumbs(); });
		add_menu_item(_("Hide All Thumbnails"), [this]() { action_hide_all_thumbs(); });
		add_menu_item(_("Color..."), [this]() { action_color(false); });
		add_menu_item(_("Default Color"), [this]() { action_color(true); });
		add_menu_item(_("Backdrop Around Selection (Ctrl+B)"), [this]() { action_add_backdrop(0.0, 0.0); });
		if (selected_items_.size() > 1) {
			add_menu_item(_("Align Nodes Horizontally"), [this]() { action_align(true); });
			add_menu_item(_("Align Nodes Vertically"), [this]() { action_align(false); });
		}
		active_menu_->append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
	}

	std::vector<String> selected_drawings() const
	{
		std::vector<String> ids;
		for (const String& id : selected_items_) {
			const LullabyGraphNode* n = model_.graph().find_node(id);
			if (n && n->type == "drawing")
				ids.push_back(id);
		}
		return ids;
	}

	//! Hide the lines where the selected drawings meet.
	void action_quick_joint()
	{
		const std::vector<String> ids = selected_drawings();
		if (ids.size() < 2 || !canvas_view_) {
			warn(_("Select the two drawings that meet, in the Node View."));
			return;
		}
		if (model_.add_quick_joint(ids).empty())
			canvas_view_->get_ui_interface()->error(_("Connect the drawings to the same Composite to create a joint."));
		refresh_scene();
		fit_view();
	}

	//! Add an empty drawing to a Drawing node, such as another mouth, and show it from the current frame on.
	void action_new_drawing(const String& node_id)
	{
		XsheetModel xsheet(model_.get_canvas_interface());
		xsheet.refresh();
		const Layer::Handle layer = model_.find_layer_for_node(node_id);
		for (int i = 0; layer && i < xsheet.column_count(); ++i)
			if (xsheet.columns()[i].layer == layer) {
				xsheet.add_drawing(i, xsheet.frame_of_time(canvas_view_->get_time()));
				sync_studio_layer_selection(node_id);
				break;
			}
	}

	/*!	Harmony's Add Sync Drawing Layer: a new drawing node next to this one with the same timing, so that a swap
	**	or a new drawing (Alt+Shift+D) happens in both, like the heel and the tip of a foot.
	*/
	void action_add_sync_drawing(const String& node_id)
	{
		XsheetModel xsheet(model_.get_canvas_interface());
		xsheet.refresh();
		const Layer::Handle layer = model_.find_layer_for_node(node_id);
		for (int i = 0; layer && i < xsheet.column_count(); ++i)
			if (xsheet.columns()[i].layer == layer) {
				Action::PassiveGrouper group(model_.get_canvas_interface()->get_instance().get(), _("Add Sync Drawing Layer"));
				// TRANSLATORS: name of a drawing synced with the drawing %s
				if (!xsheet.add_column(strprintf(_("%s-sync"), xsheet.columns()[i].name.c_str()), i, false, true, true))
					group.cancel();
				refresh_scene();
				return;
			}
		canvas_view_->get_ui_interface()->warning(_("This node has no drawings to sync with."));
	}

	void action_rename_node(const String& node_id)
	{
		const LullabyGraphNode* node = model_.graph().find_node(node_id);
		if (!node)
			return;
		String name = node->name;
		if (App::dialog_entry(_("Rename Node"), _("Name:"), name, _("Cancel"), _("Rename"))
		 && model_.rename_node(node_id, name))
			refresh_scene();
	}

	//! Show the parameters of a node in the Parameters panel.
	void action_properties(const String& node_id)
	{
		if (!model_.open_properties(node_id)) {
			warn(_("This node has no properties to edit."));
			return;
		}
		refresh_scene();
		sync_studio_layer_selection(node_id);
		try {
			App::dock_manager->find_dockable("params").present();
		} catch (...) {
			// The panel is not in this workspace.
		}
	}

	void action_group_selected()
	{
		std::vector<String> ids;
		for (auto it = selected_items_.begin(); it != selected_items_.end(); ++it) {
			const NodeViewItem* item = scene_.find_item(*it);
			if (item && !item->is_port_bar)
				ids.push_back(item->id);
		}
		if (ids.empty()) {
			need_nodes();
			return;
		}

		// Pick a clean unique group name
		const std::vector<LullabyGraphNode>& nodes = model_.graph().nodes;
		String gname = "Group-G";
		for (int i = 1; i < 1000; ++i) {
			const String cand = (i == 1) ? "Group-G" : ("Group_" + std::to_string(i) + "-G");
			const String full = model_.current_group().empty() ? cand : (model_.current_group() + "/" + cand);
			if (std::none_of(nodes.begin(), nodes.end(), [&](const LullabyGraphNode& n) { return LullabyNodeGraph::is_inside(n.group, full); })) {
				gname = cand;
				break;
			}
		}

		if (model_.group_selection(ids, gname)) {
			selected_items_.clear();
			selected_items_.insert("__grp__:" + (model_.current_group().empty() ? String() : model_.current_group() + "/") + gname);
			refresh_scene();
		}
	}

	void action_group_with_composite()
	{
		std::vector<String> ids;
		for (auto it = selected_items_.begin(); it != selected_items_.end(); ++it) {
			const NodeViewItem* item = scene_.find_item(*it);
			if (item && !item->is_port_bar)
				ids.push_back(item->id);
		}
		if (ids.empty()) {
			need_nodes();
			return;
		}
		const std::vector<LullabyGraphNode>& nodes = model_.graph().nodes;
		String gname = "Group-G";
		for (int i = 1; i < 1000; ++i) {
			const String cand = (i == 1) ? "Group-G" : ("Group_" + std::to_string(i) + "-G");
			const String full = model_.current_group().empty() ? cand : (model_.current_group() + "/" + cand);
			if (std::none_of(nodes.begin(), nodes.end(), [&](const LullabyGraphNode& n) { return LullabyNodeGraph::is_inside(n.group, full); })) {
				gname = cand;
				break;
			}
		}
		if (model_.group_selection_with_composite(ids, gname)) {
			selected_items_.clear();
			selected_items_.insert("__grp__:" + (model_.current_group().empty() ? String() : model_.current_group() + "/") + gname);
			refresh_scene();
		}
	}

	void action_rename_group(const String& path)
	{
		String name = path.substr(path.rfind('/') + 1);
		if (!App::dialog_entry(_("Rename Group"), _("Name:"), name, _("Cancel"), _("Rename")))
			return;
		selected_items_.clear();
		if (!model_.rename_group(path, name) && canvas_view_ && name != path.substr(path.rfind('/') + 1))
			canvas_view_->get_ui_interface()->error(_("This name is in use, or has a slash."));
		refresh_scene();
	}

	void action_rename_port(const String& path, int index, String name)
	{
		if (App::dialog_entry(_("Port Name"), _("Name:"), name, _("Cancel"), _("Rename"))
		 && model_.rename_port(path, index, name))
			refresh_scene();
	}

	//! Ask for a color. Returns false when the user cancels.
	bool ask_color(String& color)
	{
		double r, g, b;
		parse_hex_rgb(color, r, g, b);
		Gdk::RGBA rgba;
		rgba.set_rgba(r, g, b);
		Gtk::ColorChooserDialog dialog(_("Color"));
		if (Gtk::Window* window = dynamic_cast<Gtk::Window*>(get_toplevel()))
			dialog.set_transient_for(*window);
		dialog.set_use_alpha(false);
		dialog.set_rgba(rgba);
		if (dialog.run() != Gtk::RESPONSE_OK)
			return false;
		color = rgba_to_hex(dialog.get_rgba());
		return true;
	}

	static String rgba_to_hex(const Gdk::RGBA& c)
	{
		return strprintf("#%02X%02X%02X", int(std::round(c.get_red()*255.0)), int(std::round(c.get_green()*255.0)), int(std::round(c.get_blue()*255.0)));
	}

	void action_color(bool reset)
	{
		const NodeViewItem* item = selected_items_.empty() ? nullptr : scene_.find_item(*selected_items_.begin());
		String color = reset || !item ? String() : item->color;
		if (!reset && !ask_color(color))
			return;
		if (model_.set_color(selected_ids(), color))
			refresh_scene();
	}

	void action_edit_backdrop(int index)
	{
		const NodeViewBackdrop* found = find_backdrop(index);
		if (!found)
			return;
		NodeViewBackdrop bd = *found;
		Gtk::Dialog dialog(_("Backdrop"), true);
		if (Gtk::Window* window = dynamic_cast<Gtk::Window*>(get_toplevel()))
			dialog.set_transient_for(*window);
		Gtk::Grid grid;
		grid.set_border_width(12);
		grid.set_row_spacing(8);
		grid.set_column_spacing(8);
		Gtk::Label title_label(_("Title:")), note_label(_("Note:")), color_label(_("Color:"));
		Gtk::Entry title, note;
		title.set_text(bd.title);
		title.set_activates_default(true);
		title.set_width_chars(28);
		note.set_text(bd.description);
		note.set_activates_default(true);
		double r, g, b;
		parse_hex_rgb(bd.color, r, g, b);
		Gdk::RGBA rgba;
		rgba.set_rgba(r, g, b);
		Gtk::ColorButton color(rgba);
		grid.attach(title_label, 0, 0, 1, 1);
		grid.attach(title, 1, 0, 1, 1);
		grid.attach(note_label, 0, 1, 1, 1);
		grid.attach(note, 1, 1, 1, 1);
		grid.attach(color_label, 0, 2, 1, 1);
		grid.attach(color, 1, 2, 1, 1);
		dialog.get_content_area()->pack_start(grid);
		dialog.add_button(_("Cancel"), Gtk::RESPONSE_CANCEL);
		dialog.add_button(_("OK"), Gtk::RESPONSE_OK);
		dialog.set_default_response(Gtk::RESPONSE_OK);
		dialog.show_all();
		if (dialog.run() != Gtk::RESPONSE_OK)
			return;
		bd.title = title.get_text();
		bd.description = note.get_text();
		bd.color = rgba_to_hex(color.get_rgba());
		if (model_.edit_backdrop(index, bd))
			refresh_scene();
	}

	//! Around the selection, or at a point when nothing is selected.
	void action_add_backdrop(double wx, double wy)
	{
		NodeViewBackdrop bd;
		bd.title = _("Backdrop");
		bd.color = "#73A7B3";
		double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
		for (const String& id : selected_items_)
			if (const NodeViewItem* it = scene_.find_item(id)) {
				x0 = std::min(x0, it->x - 0.5*it->width);
				x1 = std::max(x1, it->x + 0.5*it->width);
				y0 = std::min(y0, it->y - 0.5*it->height);
				y1 = std::max(y1, it->y + 0.5*it->height);
			}
		if (x0 > x1) {
			x0 = wx;
			x1 = wx + 220.0;
			y0 = wy;
			y1 = wy + 100.0;
		}
		bd.x = x0 - 24.0;
		bd.width = x1 - x0 + 48.0;
		bd.height = y1 - y0 + 24.0;
		const double header = std::max(24.0, std::min(72.0, 22.0 / std::max(0.08, zoom_)));
		bd.height += header + 20.0;
		bd.y = y0 - header - 20.0;
		const int index = model_.add_backdrop(bd);
		if (index < 0)
			return;
		selected_items_.clear();
		selected_backdrop_ = index;
		refresh_scene();
		action_edit_backdrop(index);
	}

	void action_remove_backdrop(int index)
	{
		selected_backdrop_ = -1;
		if (model_.remove_backdrop(index))
			refresh_scene();
	}

	//! New ports of a closed group, without going into it.
	void add_port_menu(const String& path)
	{
		Gtk::MenuItem* top = Gtk::manage(new Gtk::MenuItem(_("Add Port")));
		Gtk::Menu* menu = Gtk::manage(new Gtk::Menu());
		const struct { bool is_output; const char* kind; String label; } sides[] = {
			{ false, "transform", _("Transformation Input") },
			{ false, "image", _("Image Input") },
			{ true, "transform", _("Transformation Output") },
			{ true, "image", _("Image Output") } };
		for (const auto& side : sides) {
			Gtk::MenuItem* mi = Gtk::manage(new Gtk::MenuItem(side.label));
			Gtk::Menu* sub = Gtk::manage(new Gtk::Menu());
			const bool is_output = side.is_output;
			const String kind = side.kind;
			const bool any = fill_choices(*sub, path, is_output, kind, [this, path, is_output, kind](const std::vector<String>& nodes) {
				if (model_.add_port(path, is_output, kind, nodes))
					refresh_scene();
			});
			mi->set_submenu(*sub);
			mi->set_sensitive(any);
			menu->append(*mi);
		}
		top->set_submenu(*menu);
		active_menu_->append(*top);
	}

	bool fill_choices(Gtk::Menu& menu, const String& path, bool is_output, const String& kind,
		const std::function<void(const std::vector<String>&)>& action)
	{
		const std::vector< std::vector<String> > choices = model_.port_choices(path, is_output, kind);
		for (size_t i = 0; i < choices.size() && i < 25; ++i) {
			const std::vector<String> nodes = choices[i];
			const LullabyGraphNode* n = model_.graph().find_node(nodes.front());
			Gtk::MenuItem* mi = Gtk::manage(new Gtk::MenuItem(
				nodes.size() > 1 ? strprintf(_("All (%d)"), int(nodes.size())) : n->name.empty() ? n->id : n->name ));
			mi->signal_activate().connect([action, nodes]() { action(nodes); });
			menu.append(*mi);
		}
		return !choices.empty();
	}

	//! Finish a wire. On the body of a group box it makes a port, and asks for the node inside when there is a choice.
	void connect_wire(const PortHit& src, const PortHit& dst, const GdkEvent* ev)
	{
		const bool new_out = src.port_index < 0 && is_box_id(src.item_id), new_in = dst.port_index < 0 && is_box_id(dst.item_id);
		if (!new_out && !new_in) {
			if (model_.connect_items(src.item_id, src.port_index, dst.item_id, dst.port_index, dst.kind))
				refresh_scene();
			else
				warn(_("These ports cannot be connected."));
			return;
		}
		const String path = (new_out ? src : dst).item_id.substr(8);
		const std::vector< std::vector<String> > choices = model_.port_choices(path, new_out, dst.kind);
		auto connect = [this, src, dst](const std::vector<String>& nodes) {
			if (model_.connect_items(src.item_id, src.port_index, dst.item_id, dst.port_index, dst.kind, nodes))
				refresh_scene();
		};
		if (choices.empty()) {
			if (canvas_view_)
				canvas_view_->get_ui_interface()->error(_("Nothing in this group can take this wire."));
		} else if (choices.size() == 1) {
			connect(choices.front());
		} else {
			delete active_menu_;
			active_menu_ = new Gtk::Menu();
			fill_choices(*active_menu_, path, new_out, dst.kind, connect);
			active_menu_->show_all();
			active_menu_->popup_at_pointer(ev);
		}
	}

	void action_ungroup_selected()
	{
		for (auto it = selected_items_.begin(); it != selected_items_.end(); ++it) {
			const NodeViewItem* item = scene_.find_item(*it);
			if (item && item->is_group_box) {
				if (model_.ungroup(item->group_path)) {
					selected_items_.clear();
					refresh_scene();
				}
				return;
			}
		}
		if (!model_.current_group().empty()) {
			if (model_.ungroup(model_.current_group())) {
				selected_items_.clear();
				refresh_scene();
			}
		} else {
			warn(_("Select a group in the Node View first."));
		}
	}

	void action_delete_selected()
	{
		if (selected_wire_idx_ >= 0 && selected_wire_idx_ < static_cast<int>(scene_.wires.size())) {
			const NodeViewWire wire = scene_.wires[selected_wire_idx_];
			selected_wire_idx_ = -1;
			if (model_.disconnect_wires(std::vector<NodeViewWire>(1, wire)))
				refresh_scene();
			return;
		}
		if (selected_backdrop_ >= 0) {
			action_remove_backdrop(selected_backdrop_);
			return;
		}
		if (!need_nodes())
			return;
		const std::vector<String> ids = model_.nodes_of_items(selected_ids());
		if (!ids.empty() && model_.remove_nodes(ids)) {
			selected_items_.clear();
			refresh_scene();
		} else {
			warn(_("These nodes cannot be deleted."));
		}
	}

	void sync_studio_layer_selection(const String& node_id)
	{
		if (!canvas_view_)
			return;
		NodeViewModel::LayerList layers;
		if (selected_items_.count(node_id))
			layers = selected_layers();
		else if (Layer::Handle layer = model_.find_layer_for_node(node_id))
			layers.push_back(layer);
		if (!layers.empty() && canvas_view_->get_selection_manager()) {
			canvas_view_->get_selection_manager()->clear_selected_layers();
			canvas_view_->get_selection_manager()->set_selected_layers(layers);
		}
	}

	//! Layers of the selected nodes.
	NodeViewModel::LayerList selected_layers() const
	{
		NodeViewModel::LayerList layers;
		for (const String& id : selected_items_)
			if (Layer::Handle layer = model_.find_layer_for_node(id))
				layers.push_back(layer);
		return layers;
	}

	//! Select and show the nodes of the layers selected on the stage or in the Layers panel.
	void show_selected_layers()
	{
		if (!canvas_view_ || drag_mode_ != DRAG_NONE)
			return;
		const NodeViewModel::LayerList layers = canvas_view_->get_selection_manager()->get_selected_layers();
		const NodeViewModel::LayerList current = selected_layers();
		// Already shown. Clones share a layer, so the selected node must not change here.
		if (std::set<Layer::Handle>(layers.begin(), layers.end()) == std::set<Layer::Handle>(current.begin(), current.end()))
			return;

		Layer::Handle graph_layer = layers.empty() ? Layer::Handle() : NodeViewModel::find_graph_layer_of(layers.front());
		if (graph_layer && graph_layer != layers.front() && graph_layer != model_.get_active_layer()) {
			model_.set_active_layer(graph_layer);
			refresh_layer_combo();
		}
		const std::vector<String> ids = model_.nodes_of_layers(layers);
		selected_items_ = std::set<String>(ids.begin(), ids.end());
		selected_wire_idx_ = -1;
		if (!ids.empty())
			model_.set_current_group(model_.graph().find_node(ids.front())->group);
		refresh_scene();

		const NodeViewItem* item = ids.empty() ? nullptr : scene_.find_item(ids.front());
		double x0, y0, x1, y1;
		screen_to_world(0.0, 0.0, x0, y0);
		screen_to_world(area_.get_allocated_width(), area_.get_allocated_height(), x1, y1);
		if (item && (item->x - 0.5*item->width < x0 || item->x + 0.5*item->width > x1
		          || item->y - item->height < y0 || item->y + item->height > y1)) {
			pan_x_ = -item->x;
			pan_y_ = -item->y;
		}
		area_.queue_draw();
	}

	void show_context_menu(GdkEventButton* ev, double wx, double wy)
	{
		if (active_menu_) {
			delete active_menu_;
			active_menu_ = nullptr;
		}
		active_menu_ = new Gtk::Menu();

		PortHit port;
		if (hit_port(wx, wy, port) && !port.tip.empty()) {
			const String path = is_box_id(port.item_id) ? port.item_id.substr(8) : model_.current_group();
			const int index = port.port_index;
			const String name = port.name;
			add_menu_item(_("Rename Port"), [this, path, index, name]() { action_rename_port(path, index, name); });
			add_menu_item(_("Move Port to the Left"), [this, path, index]() { if (model_.move_port(path, index, -1)) refresh_scene(); });
			add_menu_item(_("Move Port to the Right"), [this, path, index]() { if (model_.move_port(path, index, 1)) refresh_scene(); });
			add_menu_item(_("Remove Port"), [this, path, index]() { if (model_.remove_port(path, index)) refresh_scene(); });
			active_menu_->show_all();
			active_menu_->popup_at_pointer(reinterpret_cast<const GdkEvent*>(ev));
			return;
		}

		const NodeViewItem* item = hit_item(wx, wy);
		int edge_x, edge_y;
		if (item && !item->is_port_bar) {
			click_select(item->id, false);
			update_selection_buttons();
			area_.queue_draw();
		}
		if (item && item->is_group_box) {
			const String gpath = item->group_path;
			Gtk::MenuItem* mi_enter = Gtk::manage(new Gtk::MenuItem(_("Enter Group")));
			mi_enter->signal_activate().connect([this, gpath]() {
				if (model_.enter_group(gpath)) {
					selected_items_.clear();
					refresh_scene();
					fit_view();
				}
			});
			active_menu_->append(*mi_enter);

			Gtk::MenuItem* mi_ungroup = Gtk::manage(new Gtk::MenuItem(_("Ungroup")));
			mi_ungroup->signal_activate().connect([this, gpath]() {
				if (model_.ungroup(gpath)) {
					selected_items_.clear();
					refresh_scene();
				}
			});
			active_menu_->append(*mi_ungroup);
			add_menu_item(_("Rename Group (F2)"), [this, gpath]() { action_rename_group(gpath); });
			add_port_menu(gpath);
			add_menu_item(_("Group Selected (Ctrl+G)"), [this]() { action_group_selected(); });
			add_selection_menu();
			add_menu_item(_("Delete Group (Del)"), [this]() { action_delete_selected(); });
		} else if (item && !item->is_port_bar) {
			const String nid = item->id;
			const String ntype = item->type;

			Gtk::MenuItem* mi_en = Gtk::manage(new Gtk::MenuItem(
				item->enabled ? _("Disable Node (D)") : _("Enable Node (D)") ));
			mi_en->signal_activate().connect([this, nid]() {
				if (model_.toggle_node_enabled(nid))
					refresh_scene();
			});
			active_menu_->append(*mi_en);

			if (ntype == "composite") {
				Gtk::MenuItem* mi_mode = Gtk::manage(new Gtk::MenuItem(_("Composite Mode")));
				Gtk::Menu* msub = Gtk::manage(new Gtk::Menu());
				Gtk::MenuItem* mi_pt = Gtk::manage(new Gtk::MenuItem(_("Pass-Through")));
				mi_pt->signal_activate().connect([this]() {
					if (model_.set_composite_mode(selected_ids(), "passthrough"))
						refresh_scene();
				});
				Gtk::MenuItem* mi_bm = Gtk::manage(new Gtk::MenuItem(_("As Bitmap")));
				mi_bm->signal_activate().connect([this]() {
					if (model_.set_composite_mode(selected_ids(), "bitmap"))
						refresh_scene();
				});
				Gtk::MenuItem* mi_sb = Gtk::manage(new Gtk::MenuItem(_("As Seamless Bitmap")));
				mi_sb->signal_activate().connect([this]() {
					if (model_.set_composite_mode(selected_ids(), "seamless_bitmap"))
						refresh_scene();
				});
				msub->append(*mi_pt);
				msub->append(*mi_bm);
				msub->append(*mi_sb);
				mi_mode->set_submenu(*msub);
				active_menu_->append(*mi_mode);
			}
			if (ntype == "note") {
				add_menu_item(_("Edit Note Text (Double-Click)"), [this, nid]() { action_edit_note(nid); });
			}
			if (ntype == "effect" && (item->sublabel == "colour_override" || item->sublabel == "color_override"
			                       || item->sublabel == "colour_fade" || item->sublabel == "color_fade")) {
				add_menu_item(_("Edit Colour-Override / Palette..."), [this, nid]() {
					editing_cov_id_ = nid;
					String ov, pal;
					int mode = 0;
					Real fade = 1.0;
					model_.get_colour_overrides(nid, ov, pal, mode, fade);
					cov_indiv_entry_.set_text(ov);
					cov_pal_entry_.set_text(pal);
					cov_mode_combo_.set_active_id(std::to_string(mode));
					cov_fade_spin_.set_value(fade);
					cov_popover_.popup();
				});
			}
			if (ntype == "effect" && item->sublabel == "Animated Matte") {
				add_menu_item(_("Define Matte Points (Inner/Outer Feather)..."), [this, nid]() {
					editing_matte_id_ = nid;
					matte_popover_.popup();
				});
			}
			if (ntype == "cutter" || ntype == "drawing" || (ntype == "effect" && item->image_in_count == 2)) {
				Gtk::MenuItem* mi_inv = Gtk::manage(new Gtk::MenuItem(_("Toggle Inverted Matte (Double-Click Matte)")));
				mi_inv->signal_activate().connect([this, nid]() {
					if (model_.toggle_cutter_inverted(nid))
						refresh_scene();
				});
				active_menu_->append(*mi_inv);
			}
			if (ntype == "cutter" || (ntype == "effect" && item->image_in_count == 2)) {
				Gtk::MenuItem* mi_matte = Gtk::manage(new Gtk::MenuItem(_("Set Matte Drawing")));
				Gtk::Menu* msub = Gtk::manage(new Gtk::Menu());
				Gtk::MenuItem* mi_clear = Gtk::manage(new Gtk::MenuItem(_("None (Use Matte Port Wire)")));
				mi_clear->signal_activate().connect([this, nid]() {
					if (model_.set_effect_matte_layer(nid, String()))
						refresh_scene();
				});
				msub->append(*mi_clear);
				const std::vector<String> child_layers = model_.available_child_layers();
				if (!child_layers.empty())
					msub->append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
				for (size_t i = 0; i < child_layers.size(); ++i) {
					const String ldesc = child_layers[i];
					Gtk::MenuItem* li = Gtk::manage(new Gtk::MenuItem(ldesc));
					li->signal_activate().connect([this, nid, ldesc]() {
						if (model_.set_effect_matte_layer(nid, ldesc))
							refresh_scene();
					});
					msub->append(*li);
				}
				mi_matte->set_submenu(*msub);
				active_menu_->append(*mi_matte);
			}
			if (ntype == "drawing" || ntype == "peg" || ntype == "deformer") {
				const std::vector<String> child_layers = model_.available_child_layers();
				if (!child_layers.empty()) {
					Gtk::MenuItem* mi_bind = Gtk::manage(new Gtk::MenuItem(_("Bind to Child Layer")));
					Gtk::Menu* sub = Gtk::manage(new Gtk::Menu());
					for (size_t i = 0; i < child_layers.size(); ++i) {
						const String ldesc = child_layers[i];
						Gtk::MenuItem* li = Gtk::manage(new Gtk::MenuItem(ldesc));
						li->signal_activate().connect([this, nid, ldesc]() {
							if (model_.bind_node_layer(nid, ldesc))
								refresh_scene();
						});
						sub->append(*li);
					}
					mi_bind->set_submenu(*sub);
					active_menu_->append(*mi_bind);
				}
				// Harmony's Controls > Animate Using Animation Tools
				Gtk::CheckMenuItem* mi_anim = Gtk::manage(new Gtk::CheckMenuItem(_("Animate Using Animation Tools")));
				mi_anim->set_active(model_.animates_with_tools(nid));
				mi_anim->set_tooltip_text(_("Off: moving this node changes its whole animation and adds no keyframe, like the sockets of a rig."));
				mi_anim->signal_toggled().connect([this, nid, mi_anim]() {
					std::vector<String> ids = selected_ids();
					if (std::find(ids.begin(), ids.end(), nid) == ids.end())
						ids.assign(1, nid);
					if (model_.set_animate_with_tools(ids, mi_anim->get_active()))
						refresh_scene();
				});
				active_menu_->append(*mi_anim);
			}

			if (ntype == "drawing") {
				Gtk::MenuItem* mi_new = Gtk::manage(new Gtk::MenuItem(_("New Drawing at Current Frame")));
				mi_new->signal_activate().connect([this, nid]() { action_new_drawing(nid); });
				active_menu_->append(*mi_new);
				add_menu_item(_("Add Sync Drawing Layer"), [this, nid]() { action_add_sync_drawing(nid); });

				add_menu_item(_("Drawing Render Properties (Turn / Flip / AA / Filter)..."), [this, nid]() {
					editing_drw_id_ = nid;
					int turn = 0, aaq = 2, tf = 0;
					bool fh = false, fv = false;
					Real aae = 1.0;
					model_.get_drawing_render_props(nid, turn, fh, fv, aaq, aae, tf);
					drw_turn_combo_.set_active_id(std::to_string(turn));
					drw_fliph_chk_.set_active(fh);
					drw_flipv_chk_.set_active(fv);
					drw_aa_qual_combo_.set_active_id(std::to_string(aaq));
					drw_aa_exp_spin_.set_value(aae);
					drw_tex_filter_combo_.set_active_id(std::to_string(tf));
					drw_props_popover_.popup();
				});

				Gtk::MenuItem* mi_tex = Gtk::manage(new Gtk::MenuItem(_("Apply Texture to Drawing")));
				Gtk::Menu* tsub = Gtk::manage(new Gtk::Menu());
				bool any_tex = false;
				for (size_t ti = 0; ti < scene_.items.size(); ++ti) {
					const NodeViewItem& cand = scene_.items[ti];
					if (cand.id == nid) continue;
					if (cand.type == "drawing" || cand.sublabel == "Turbulent Noise" || cand.sublabel == "Gradient" || cand.sublabel == "Grid") {
						const String tid = cand.id;
						Gtk::MenuItem* tmi = Gtk::manage(new Gtk::MenuItem(cand.label));
						tmi->signal_activate().connect([this, nid, tid]() {
							const String bid = model_.apply_texture_to_drawing(nid, tid);
							if (!bid.empty())
								refresh_scene();
						});
						tsub->append(*tmi);
						any_tex = true;
					}
				}
				if (any_tex) {
					mi_tex->set_submenu(*tsub);
					active_menu_->append(*mi_tex);
				}
			}

			if (ntype == "deformer" || ntype == "bone_deformer" || ntype == "weighted_deform" || ntype == "deformation_switch") {
				if (ntype == "deformer") {
					Gtk::MenuItem* mi_attach = Gtk::manage(new Gtk::MenuItem(_("Attach Drawing to the Tip")));
					mi_attach->signal_activate().connect([this, nid]() { select_new_node(model_.attach_drawing(nid)); });
					active_menu_->append(*mi_attach);
				}
				add_menu_item(_("Insert Kinematic Output"), [this, nid]() {
					select_new_node(model_.insert_kinematic_output(nid, false, 1.0));
				});
				add_menu_item(_("Insert Point Kinematic Output"), [this, nid]() {
					select_new_node(model_.insert_kinematic_output(nid, true, 0.5));
				});
				add_menu_item(_("Show Selected Deformation Chain (Hide Others)"), [this, nid]() {
					if (model_.set_deformer_chain_visibility(nid, false))
						refresh_scene();
				});
				add_menu_item(_("Show All Deformation Chains"), [this]() {
					if (model_.set_deformer_chain_visibility(String(), true))
						refresh_scene();
				});
			}
			if (ntype == "drawing" || ntype == "peg" || ntype == "skeleton_bone" || ntype == "bone_deformer") {
				add_menu_item(_("Insert IK Nail (Lock Position)"), [this, nid]() {
					select_new_node(model_.insert_ik_nail(nid, Point(0.0, 0.0), false));
				});
			}
			if (ntype == "skeleton_controller") {
				add_menu_item(_("Bind Selected Nodes to Skeleton"), [this, nid]() {
					std::vector<std::pair<String, String>> pairs;
					const auto& nodes = model_.graph().nodes;
					for (const auto& s : selected_ids()) {
						if (s == nid) continue;
						for (const auto& n : nodes) {
							if (n.id == s) {
								pairs.push_back(std::make_pair(s, n.name));
								break;
							}
						}
					}
					if (!pairs.empty() && model_.bind_nodes_to_skeleton(nid, pairs))
						refresh_scene();
				});
				add_menu_item(_("Update Bone Bindings"), [this, nid]() {
					const auto cur = model_.get_skeleton_bindings(nid);
					std::vector<std::pair<String, String>> updates(cur.begin(), cur.end());
					if (!updates.empty() && model_.update_skeleton_bindings(nid, updates))
						refresh_scene();
				});
				add_menu_item(_("Delete Bone Bindings"), [this, nid]() {
					std::vector<String> ids;
					for (const auto& s : selected_ids()) {
						if (s != nid) ids.push_back(s);
					}
					if (!ids.empty() && model_.delete_skeleton_bindings(nid, ids))
						refresh_scene();
				});
				add_menu_item(_("Edit Skeleton Rest-Pose"), [this, nid]() {
					Layer::Handle pl = model_.find_layer_for_node(nid);
					const bool cur = pl && pl->get_param("rest_pose_mode").get(bool());
					if (model_.set_skeleton_rest_pose_mode(nid, !cur))
						refresh_scene();
				});
			}
			if (ntype == "skeleton_bone") {
				add_menu_item(_("Edit Skeleton Rest-Pose"), [this, nid]() {
					Layer::Handle pl = model_.find_layer_for_node(nid);
					const bool cur = pl && pl->get_param("rest_pose_mode").get(bool());
					if (model_.set_skeleton_rest_pose_mode(nid, !cur))
						refresh_scene();
				});
				add_menu_item(_("Apply Current Pose as Rest-Pose"), [this, nid]() {
					if (model_.apply_current_as_rest_pose(nid))
						refresh_scene();
				});
				add_menu_item(_("Reset Bone to Rest-Pose"), [this, nid]() {
					if (model_.reset_to_rest_pose(nid))
						refresh_scene();
				});
			}
			if (ntype == "master_controller") {
				add_menu_item(_("Master Controller Wizard..."), [this, nid]() {
					Layer::Handle pl = model_.find_layer_for_node(nid);
					if (!pl) return;
					auto* pop = Gtk::manage(new Gtk::Popover());
					pop->set_relative_to(area_);
					auto* grid = Gtk::manage(new Gtk::Grid());
					grid->set_row_spacing(6);
					grid->set_column_spacing(8);
					grid->set_border_width(10);

					auto* lbl_w = Gtk::manage(new Gtk::Label(_("Widget:")));
					auto* cb_w = Gtk::manage(new Gtk::ComboBoxText());
					cb_w->append(_("Slider"));
					cb_w->append(_("2D Point"));
					cb_w->append(_("Checkbox"));
					cb_w->append(_("2D Line Display"));
					cb_w->set_active(pl->get_param("widget_type").get(int()));

					auto* lbl_m = Gtk::manage(new Gtk::Label(_("Interpolator:")));
					auto* cb_m = Gtk::manage(new Gtk::ComboBoxText());
					cb_m->append(_("Slider Interpolator"));
					cb_m->append(_("Grid 2D Interpolator"));
					cb_m->append(_("Multi-Point Blend Interpolator"));
					cb_m->append(_("Slider Timeline Interpolator"));
					cb_m->append(_("Function: Set Value"));
					cb_m->set_active(pl->get_param("interp_mode").get(int()));

					auto* chk_setup = Gtk::manage(new Gtk::CheckButton(_("Setup Mode")));
					chk_setup->set_active(pl->get_param("setup_mode").get(bool()));
					auto* chk_inv = Gtk::manage(new Gtk::CheckButton(_("Invert")));
					chk_inv->set_active(pl->get_param("invert").get(bool()));
					auto* chk_horiz = Gtk::manage(new Gtk::CheckButton(_("Horizontal")));
					chk_horiz->set_active(pl->get_param("horizontal").get(bool()));
					auto* chk_glines = Gtk::manage(new Gtk::CheckButton(_("Show Grid Lines")));
					chk_glines->set_active(pl->get_param("show_grid_lines").get(bool()));
					auto* chk_ginterp = Gtk::manage(new Gtk::CheckButton(_("Interpolate Grid")));
					chk_ginterp->set_active(pl->get_param("interpolate_grid").get(bool()));
					auto* chk_filter = Gtk::manage(new Gtk::CheckButton(_("Filter Attributes")));
					chk_filter->set_active(true);

					auto* btn_apply = Gtk::manage(new Gtk::Button(_("Apply Settings")));
					btn_apply->signal_clicked().connect([this, nid, cb_w, cb_m, chk_setup, chk_inv, chk_horiz, chk_glines, chk_ginterp, pop]() {
						if (Layer::Handle p = model_.find_layer_for_node(nid)) {
							p->set_param("widget_type", ValueBase(cb_w->get_active_row_number()));
							p->set_param("interp_mode", ValueBase(cb_m->get_active_row_number()));
							p->set_param("invert", ValueBase(chk_inv->get_active()));
							p->set_param("horizontal", ValueBase(chk_horiz->get_active()));
							p->set_param("show_grid_lines", ValueBase(chk_glines->get_active()));
							p->set_param("interpolate_grid", ValueBase(chk_ginterp->get_active()));
						}
						model_.mc_set_setup_mode(nid, chk_setup->get_active());
						refresh_scene();
						pop->popdown();
					});

					auto* btn_train = Gtk::manage(new Gtk::Button(_("Apply to Controller (Train Nearest)")));
					btn_train->signal_clicked().connect([this, nid, pop]() {
						std::vector<String> targets;
						for (const auto& s : selected_ids())
							if (s != nid) targets.push_back(s);
						if (!targets.empty() && model_.mc_apply_to_controller(nid, targets, true, true))
							refresh_scene();
						pop->popdown();
					});

					grid->attach(*lbl_w, 0, 0, 1, 1);      grid->attach(*cb_w, 1, 0, 1, 1);
					grid->attach(*lbl_m, 0, 1, 1, 1);      grid->attach(*cb_m, 1, 1, 1, 1);
					grid->attach(*chk_setup, 0, 2, 1, 1);  grid->attach(*chk_inv, 1, 2, 1, 1);
					grid->attach(*chk_horiz, 0, 3, 1, 1);  grid->attach(*chk_glines, 1, 3, 1, 1);
					grid->attach(*chk_ginterp, 0, 4, 1, 1);grid->attach(*chk_filter, 1, 4, 1, 1);
					grid->attach(*btn_train, 0, 5, 2, 1);
					grid->attach(*btn_apply, 0, 6, 2, 1);
					pop->add(*grid);
					pop->show_all();
					pop->popup();
				});
				add_menu_item(_("Toggle Setup Mode"), [this, nid]() {
					Layer::Handle pl = model_.find_layer_for_node(nid);
					const bool cur = pl && pl->get_param("setup_mode").get(bool());
					if (model_.mc_set_setup_mode(nid, !cur))
						refresh_scene();
				});
				add_menu_item(_("Apply to Controller (Train Nearest)"), [this, nid]() {
					std::vector<String> targets;
					for (const auto& s : selected_ids())
						if (s != nid) targets.push_back(s);
					if (!targets.empty() && model_.mc_apply_to_controller(nid, targets, true, true))
						refresh_scene();
				});
			}
			if (ntype == "camera") {
				add_menu_item(_("Add Camera Quake"), [this]() { select_new_node(model_.add_camera_shake(false)); });
				add_menu_item(_("Add Camera Shake"), [this]() { select_new_node(model_.add_camera_shake(true)); });
			}
			if (ntype == "quadmap") {
				add_menu_item(_("Reset Quadmap Corners"), [this, nid]() {
					if (model_.reset_quadmap_corners(nid))
						refresh_scene();
				});
			}
			if (ntype == "transform_switch") {
				add_menu_item(_("Switch Active Input Port (Next)"), [this, nid]() {
					if (model_.cycle_transform_switch_port(nid))
						refresh_scene();
				});
			}

			if (selected_drawings().size() > 1) {
				Gtk::MenuItem* mi_joint = Gtk::manage(new Gtk::MenuItem(_("Quick Joint with Auto-Patch (J)")));
				mi_joint->signal_activate().connect([this]() { action_quick_joint(); });
				active_menu_->append(*mi_joint);
			}

			if (ntype == "effect" || ntype == "cutter" || ntype == "retime_transform" || ntype == "loop_transform" || ntype == "peg" || ntype == "drawing" || ntype == "deformer")
				add_menu_item(_("Properties (Double-Click)"), [this, nid]() { action_properties(nid); });

			Gtk::MenuItem* mi_rename = Gtk::manage(new Gtk::MenuItem(_("Rename Node (F2)")));
			mi_rename->signal_activate().connect([this, nid]() { action_rename_node(nid); });
			active_menu_->append(*mi_rename);

			Gtk::MenuItem* mi_out = Gtk::manage(new Gtk::MenuItem(_("Set as Display Output")));
			mi_out->signal_activate().connect([this, nid]() {
				if (model_.set_output_node(nid))
					refresh_scene();
			});
			active_menu_->append(*mi_out);

			if (selected_items_.size() == 1) {
				const Point place(item->x, item->y);
				add_menu_item(_("Detach from Wires (Ctrl+Drag)"), [this, nid, place]() {
					if (model_.rewire_node(nid, place))
						refresh_scene();
				});
			}
			add_selection_menu();

			Gtk::MenuItem* mi_grp = Gtk::manage(new Gtk::MenuItem(_("Group Selected (Ctrl+G)")));
			mi_grp->signal_activate().connect([this]() { action_group_selected(); });
			active_menu_->append(*mi_grp);

			Gtk::MenuItem* mi_del = Gtk::manage(new Gtk::MenuItem(_("Delete Node (Del)")));
			mi_del->signal_activate().connect([this]() { action_delete_selected(); });
			active_menu_->append(*mi_del);
		} else {
			int segment = 0, bend_wire = -1, bend = -1;
			int widx = hit_wire(wx, wy, String(), &segment);
			if (hit_bend(wx, wy, bend_wire, bend))
				widx = bend_wire;
			if (widx >= 0) {
				const NodeViewWire wire = scene_.wires[widx];
				if (bend >= 0) {
					add_menu_item(_("Remove Bend Point"), [this, wire, bend]() {
						std::vector<Point> points = wire.bends;
						points.erase(points.begin() + bend);
						if (model_.set_bends(wire, points))
							refresh_scene();
					});
				} else if (!wire.links.empty()) {
					add_menu_item(_("Add Bend Point (Double-Click)"), [this, wire, segment, wx, wy]() {
						std::vector<Point> points = wire.bends;
						points.insert(points.begin() + segment, Point(wx, wy));
						if (model_.set_bends(wire, points))
							refresh_scene();
					});
					add_menu_item(_("Split Wire with Waypoint"), [this, wire, wx, wy]() {
						const String wp = model_.split_wire_at_waypoint(wire.orig_link, Point(wx, wy));
						if (!wp.empty())
							select_new_node(wp);
					});
				}
				if (!wire.bends.empty())
					add_menu_item(_("Straighten Wire"), [this, wire]() {
						if (model_.set_bends(wire, std::vector<Point>()))
							refresh_scene();
					});
				const LullabyGraphNode* dst_node = model_.graph().find_node(wire.orig_link.to);
				if (dst_node && dst_node->type == "composite" && wire.orig_link.kind == "image") {
					const int port = wire.orig_link.to_port;
					const String cid = dst_node->id;
					Gtk::MenuItem* mi_left = Gtk::manage(new Gtk::MenuItem(_("Move Port Left (Back)")));
					mi_left->set_sensitive(port > 0);
					mi_left->signal_activate().connect([this, cid, port]() {
						if (model_.reorder_composite_input(cid, port, port - 1))
							refresh_scene();
					});
					active_menu_->append(*mi_left);

					Gtk::MenuItem* mi_right = Gtk::manage(new Gtk::MenuItem(_("Move Port Right (Front)")));
					mi_right->signal_activate().connect([this, cid, port]() {
						if (model_.reorder_composite_input(cid, port, port + 1))
							refresh_scene();
					});
					active_menu_->append(*mi_right);
					active_menu_->append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
				}
				Gtk::MenuItem* mi_disc = Gtk::manage(new Gtk::MenuItem(_("Disconnect Wire")));
				mi_disc->signal_activate().connect([this, wire]() {
					if (model_.disconnect_wires(std::vector<NodeViewWire>(1, wire))) {
						selected_wire_idx_ = -1;
						refresh_scene();
					}
				});
				active_menu_->append(*mi_disc);
			} else if (const NodeViewBackdrop* bd = hit_backdrop(wx, wy, edge_x, edge_y)) {
				const int index = bd->index;
				selected_items_.clear();
				selected_backdrop_ = index;
				area_.queue_draw();
				add_menu_item(_("Edit Backdrop (Double-Click)"), [this, index]() { action_edit_backdrop(index); });
				add_menu_item(_("Select Nodes on Backdrop"), [this, index]() {
					const std::vector<String> ids = model_.items_on_backdrop(index);
					selected_backdrop_ = -1;
					selected_items_ = std::set<String>(ids.begin(), ids.end());
					if (!ids.empty())
						sync_studio_layer_selection(ids.front());
					update_selection_buttons();
					area_.queue_draw();
				});
				add_menu_item(_("Copy Backdrop"), [this, index]() {
					copied_backdrop_ = index;
					copied_backdrop_with_contents_ = false;
					copied_items_.clear();
					copied_from_ = model_.get_active_layer();
				});
				add_menu_item(_("Copy Backdrop with Contents"), [this, index]() {
					copied_backdrop_ = index;
					copied_backdrop_with_contents_ = true;
					copied_items_.clear();
					copied_from_ = model_.get_active_layer();
				});
				add_menu_item(_("Duplicate Backdrop"), [this, index]() {
					const int ni = model_.copy_backdrop(index, false, Vector(36.0, 36.0));
					if (ni >= 0) {
						selected_backdrop_ = ni;
						refresh_scene();
					}
				});
				add_menu_item(_("Duplicate Backdrop with Contents"), [this, index]() {
					const int ni = model_.copy_backdrop(index, true, Vector(36.0, 36.0));
					if (ni >= 0) {
						selected_backdrop_ = ni;
						refresh_scene();
					}
				});
				active_menu_->append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
				add_menu_item(_("Delete Backdrop (Del)"), [this, index]() { action_remove_backdrop(index); });
				add_menu_item(_("Delete Backdrop and Contents"), [this, index]() {
					selected_backdrop_ = -1;
					if (model_.remove_backdrop_with_contents(index))
						refresh_scene();
				});
			} else if (model_.get_active_layer()) {
				// Categorized Harmony Insert sub-menu
				Gtk::MenuItem* mi_insert = Gtk::manage(new Gtk::MenuItem(_("Insert")));
				Gtk::Menu* ins_menu = Gtk::manage(new Gtk::Menu());
				const std::vector<NodeCatalogEntry> cat = sorted_catalog();
				std::vector<String> cat_order;
				std::map<String, std::vector<NodeCatalogEntry> > by_cat;
				for (size_t i = 0; i < cat.size(); ++i) {
					if (!by_cat.count(cat[i].category))
						cat_order.push_back(cat[i].category);
					by_cat[cat[i].category].push_back(cat[i]);
				}
				const std::vector<String> recent = read_recent_nodes();
				if (!recent.empty()) {
					Gtk::MenuItem* mi_rec = Gtk::manage(new Gtk::MenuItem(_("Recent")));
					Gtk::Menu* rsub = Gtk::manage(new Gtk::Menu());
					for (size_t r = 0; r < recent.size(); ++r) {
						for (size_t i = 0; i < cat.size(); ++i) {
							if (favorite_key(cat[i]) == recent[r]) {
								const NodeCatalogEntry entry = cat[i];
								Gtk::MenuItem* ri = Gtk::manage(new Gtk::MenuItem(entry.label));
								ri->signal_activate().connect([this, entry, wx, wy]() { add_catalog_node(entry, wx, wy); });
								rsub->append(*ri);
								break;
							}
						}
					}
					mi_rec->set_submenu(*rsub);
					ins_menu->append(*mi_rec);
					ins_menu->append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
				}
				for (size_t c = 0; c < cat_order.size(); ++c) {
					const String& cname = cat_order[c];
					Gtk::MenuItem* mi_c = Gtk::manage(new Gtk::MenuItem(cname));
					Gtk::Menu* csub = Gtk::manage(new Gtk::Menu());
					const std::vector<NodeCatalogEntry>& list = by_cat[cname];
					for (size_t i = 0; i < list.size(); ++i) {
						const NodeCatalogEntry entry = list[i];
						Gtk::MenuItem* ni = Gtk::manage(new Gtk::MenuItem(entry.label));
						ni->signal_activate().connect([this, entry, wx, wy]() { add_catalog_node(entry, wx, wy); });
						csub->append(*ni);
					}
					mi_c->set_submenu(*csub);
					ins_menu->append(*mi_c);
				}
				mi_insert->set_submenu(*ins_menu);
				active_menu_->append(*mi_insert);

				add_menu_item(_("Add Drawing Layer..."), [this, wx, wy]() { action_open_add_drawing_popover(wx, wy); });
				add_menu_item(_("Add Note"), [this, wx, wy]() {
					const String id = model_.add_note_node("Note", "", wx, wy);
					select_new_node(id);
					if (!id.empty())
						action_edit_note(id);
				});
				add_menu_item(_("Add Backdrop (Ctrl+B)"), [this, wx, wy]() {
					selected_items_.clear();
					action_add_backdrop(wx, wy);
				});
				active_menu_->append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
				if (!copied_items_.empty() || copied_backdrop_ >= 0) {
					add_menu_item(cut_clipboard_move_ ? _("Paste (Move Here) (Ctrl+V)") : _("Paste (Ctrl+V)"), [this]() { action_paste(); });
					if (!copied_items_.empty())
						add_menu_item(_("Paste Special... (Ctrl+Shift+V)"), [this]() { action_paste_special(); });
				}
				add_menu_item(_("Enable All Nodes"), [this]() {
					if (model_.set_all_nodes_enabled(true))
						refresh_scene();
				});
				add_menu_item(_("Cut Wires (K / Ctrl+Drag)"), [this]() {
					cut_mode_ = true;
					set_canvas_cursor("crosshair");
				});
				active_menu_->append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
				add_menu_item(_("Order Node View..."), [this]() { action_open_order_popover(); });
				add_menu_item(_("Order Node View Down"), [this]() {
					if (model_.order_nodes_layout(false, 0.0)) {
						refresh_scene();
						fit_view();
					}
				});
				add_menu_item(_("Order Node View Up"), [this]() {
					if (model_.order_nodes_layout(true, 0.0)) {
						refresh_scene();
						fit_view();
					}
				});
				active_menu_->append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
				add_menu_item(_("Show All Nodes (F)"), [this]() { fit_view(); });
				add_menu_item(_("Centre on Selection (O)"), [this]() { center_on_selection(); });
				add_menu_item(_("Reset Zoom (1)"), [this]() { reset_zoom_100(); });
				add_menu_item(_("Reset Pan (Shift+1)"), [this]() { reset_pan(); });
				add_menu_item(_("Reset View (Shift+R)"), [this]() { reset_view(); });
				active_menu_->append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
				add_menu_item(_("Thumbnail Settings..."), [this]() { action_open_thumb_settings(); });
				add_menu_item(_("Hide All Thumbnails"), [this]() { action_hide_all_thumbs(); });
				add_menu_item(navigator_visible_ ? _("Hide Navigator") : _("Show Navigator"), [this]() {
					navigator_visible_ = !navigator_visible_;
					synfigapp::Main::settings().set_value("nodeview.navigator_visible", navigator_visible_);
					chk_navigator_.set_active(navigator_visible_);
					area_.queue_draw();
				});
			}
		}

		active_menu_->show_all();
		active_menu_->popup_at_pointer(reinterpret_cast<const GdkEvent*>(ev));
	}

	// Drawing

	//! Screen 05: "Nodes", a filter, the wire legend, Arrange and Fit, Add Node
	//! Pérola: a scene without nodes says so, and offers to make them from its layers
	Gtk::Box* perola_empty_ = nullptr;
	void sync_perola_empty()
	{
		if (!perola_empty_) return;
		const bool empty = scene_.items.empty() && scene_.backdrops.empty();
		perola_empty_->set_visible(empty);
		area_.set_visible(!empty);
	}

	void build_perola_head()
	{
		auto add_class = [](Gtk::Widget& w, const char* c) { w.get_style_context()->add_class(c); };
		{
			perola_empty_ = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 10));
			add_class(*perola_empty_, "lb-nos-vazio");
			perola_empty_->set_valign(Gtk::ALIGN_CENTER);
			perola_empty_->set_halign(Gtk::ALIGN_CENTER);
			auto t = Gtk::manage(new Gtk::Label(_("This scene has no nodes yet")));
			add_class(*t, "lb-nos-vazio-titulo");
			auto d = Gtk::manage(new Gtk::Label(_("Nodes show how drawings, pegs and effects connect. Make them from the layers of the scene; you can go back to layers at any time.")));
			d->set_line_wrap(true);
			d->set_max_width_chars(48);
			d->set_justify(Gtk::JUSTIFY_CENTER);
			add_class(*d, "lb-nos-vazio-texto");
			auto b = Gtk::manage(new Gtk::Button(_("Make nodes from the layers")));
			add_class(*b, "lb-nos-adicionar");
			b->set_halign(Gtk::ALIGN_CENTER);
			b->set_margin_top(8);
			b->signal_clicked().connect([this]() { btn_from_stack_.clicked(); });
			perola_empty_->pack_start(*t, false, false, 0);
			perola_empty_->pack_start(*d, false, false, 0);
			perola_empty_->pack_start(*b, false, false, 0);
			perola_empty_->show_all_children();
			perola_empty_->set_no_show_all(true);
			content_box_.pack_start(*perola_empty_, true, true, 0);
			content_box_.reorder_child(*perola_empty_, 1);
			sync_perola_empty();
		}
		auto head = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 10));
		add_class(*head, "lb-nos-cabeca");
		head->set_size_request(-1, 64);
		auto title = Gtk::manage(new Gtk::Label(_("Nodes")));
		add_class(*title, "lb-nos-titulo");
		head->pack_start(*title, false, false, 0);

		auto filter = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 10));
		add_class(*filter, "lb-nos-filtro");
		filter->set_size_request(280, 44);
		filter->set_valign(Gtk::ALIGN_CENTER);
		filter->set_margin_start(12);
		filter->pack_start(*lullaby_icons::make_icon("search", 18), false, false, 0);
		auto entry = Gtk::manage(new Gtk::Entry());
		entry->set_placeholder_text(_("Filter nodes"));
		entry->set_has_frame(false);
		entry->set_width_chars(1);
		entry->signal_changed().connect([this, entry]() { search_entry_.set_text(entry->get_text()); });
		entry->signal_activate().connect([this]() { jump_to_next_search_hit(); });
		filter->pack_start(*entry, true, true, 0);
		head->pack_start(*filter, false, false, 0);

		// Legend: what the colours of the wires mean
		auto legend = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 18));
		legend->set_margin_start(8);
		for (const auto& item : { std::make_pair("#7FB6DC", N_("Movement")), std::make_pair("#FFF7EE", N_("Image")),
		                          std::make_pair("#E596C4", N_("Selection")) }) {
			auto box = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
			auto bar = Gtk::manage(new Gtk::DrawingArea());
			bar->set_size_request(22, 4);
			bar->set_valign(Gtk::ALIGN_CENTER);
			const Gdk::RGBA c(item.first);
			bar->signal_draw().connect([c](const Cairo::RefPtr<Cairo::Context>& cr) {
				cr->arc(2, 2, 2, M_PI/2, 3*M_PI/2); cr->arc(20, 2, 2, -M_PI/2, M_PI/2); cr->close_path();
				Gdk::Cairo::set_source_rgba(cr, c); cr->fill(); return true; });
			box->pack_start(*bar, false, false, 0);
			auto l = Gtk::manage(new Gtk::Label(_(item.second)));
			add_class(*l, "lb-nos-legenda");
			box->pack_start(*l, false, false, 0);
			legend->pack_start(*box, false, false, 0);
		}
		head->pack_start(*legend, false, false, 0);
		// Narrow panels (1366 windows): the legend goes first, then the filter gets shorter
		legend->set_no_show_all(true);
		signal_size_allocate().connect([legend, filter](Gtk::Allocation& a) {
			const bool show_legend = a.get_width() >= 1180;
			const int filter_w = a.get_width() >= 1000 ? 280 : 180;
			int fw = 0, fh = 0;
			filter->get_size_request(fw, fh);
			if (show_legend == legend->get_visible() && fw == filter_w) return;
			Glib::signal_idle().connect_once([legend, filter, show_legend, filter_w]() {
				legend->set_visible(show_legend);
				if (show_legend) legend->show_all_children();
				filter->set_size_request(filter_w, 44);
			});
		});

		auto add = Gtk::manage(new Gtk::Button());
		add_class(*add, "lb-nos-adicionar");
		add->set_valign(Gtk::ALIGN_CENTER);
		{
			auto b = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
			b->pack_start(*lullaby_icons::make_icon("plus", 18), false, false, 0);
			b->pack_start(*Gtk::manage(new Gtk::Label(_("Add node"))), false, false, 0);
			add->add(*b);
		}
		add->set_tooltip_text(_("Insert a node (Enter)"));
		add->signal_clicked().connect([this, add]() {
			double wx, wy;
			screen_to_world(area_.get_allocated_width() * 0.5, area_.get_allocated_height() * 0.5, wx, wy);
			open_quick_insert(wx, wy, *add);
		});
		head->pack_end(*add, false, false, 0);

		auto view = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
		view->set_valign(Gtk::ALIGN_CENTER);
		view->set_margin_end(6);
		auto arrange = Gtk::manage(new Gtk::Button(_("Arrange")));
		arrange->set_tooltip_text(_("Place the nodes again from left to right"));
		arrange->signal_clicked().connect([this]() {
			if (model_.auto_layout_current_group(perola_layout_sizes())) { refresh_scene(); fit_view(); }
		});
		auto fit = Gtk::manage(new Gtk::Button(_("Fit")));
		fit->set_tooltip_text(_("Show all nodes (F; Shift+F fits selection; O centres on selection)"));
		fit->signal_clicked().connect([this]() { fit_view(); });
		add_class(*arrange, "lb-nos-botao"); add_class(*arrange, "primeiro");
		add_class(*fit, "lb-nos-botao"); add_class(*fit, "ultimo");
		view->pack_start(*arrange, false, false, 0);
		view->pack_start(*fit, false, false, 0);
		head->pack_end(*view, false, false, 0);

		// The actions menu of the classic toolbar stays at hand
		btn_actions_.get_parent()->remove(btn_actions_);
		add_class(btn_actions_, "lb-nos-botao");
		add_class(btn_actions_, "redondo");
		btn_actions_.set_valign(Gtk::ALIGN_CENTER);
		head->pack_end(btn_actions_, false, false, 0);

		// Inside a group: the way back, after the title ("Nodes › Charlotte_RIG")
		crumb_buttons_box_.get_parent()->remove(crumb_buttons_box_);
		add_class(crumb_buttons_box_, "lb-nos-trilha");
		crumb_buttons_box_.set_valign(Gtk::ALIGN_CENTER);
		head->pack_start(crumb_buttons_box_, false, false, 0);
		head->reorder_child(crumb_buttons_box_, 1);
		crumb_buttons_box_.set_no_show_all(true);

		pack_start(*head, false, false, 0);
		reorder_child(*head, 0);
		head->show_all();
		rebuild_breadcrumbs();
		toolbar_.set_no_show_all(true);
		toolbar_.hide();
		crumb_bar_.set_no_show_all(true);
		crumb_bar_.hide();
		add_class(content_box_, "lb-nos-area");
	}


	//! The design's card sizes, as model sizes (the view stretches the model, see kPerolaA)
	void apply_perola_sizes()
	{
		Glib::RefPtr<Pango::Layout> layout = area_.create_pango_layout("");
		layout->set_font_description(Pango::FontDescription("Nunito Bold 10.5"));
		for (NodeViewItem& it : scene_.items) {
			if (it.is_port_bar)
				continue;
			int tw = 0, th = 0;
			layout->set_text(it.label);
			layout->get_pixel_size(tw, th);
			double w = 0, h = 0;
			perola_card_size(it, tw, w, h);
			it.width = h / kPerolaB;
			it.height = w / kPerolaA;
		}
	}

	//! Screen rectangle of a node: x, y of the top left corner, width and height
	void perola_rect(const NodeViewItem& it, double& x, double& y, double& w, double& h) const
	{
		double cx, cy;
		world_to_screen(it.x, it.y, cx, cy);
		w = it.height * kPerolaA * zoom_;
		h = it.width * kPerolaB * zoom_;
		x = cx - 0.5 * w;
		y = cy - 0.5 * h;
	}

	static void perola_round_rect(const Cairo::RefPtr<Cairo::Context>& cr, double x, double y, double w, double h,
	                              double r_tl, double r_tr, double r_br, double r_bl)
	{
		const double m = 0.5 * std::min(w, h);
		r_tl = std::min(r_tl, m); r_tr = std::min(r_tr, m); r_br = std::min(r_br, m); r_bl = std::min(r_bl, m);
		cr->begin_new_sub_path();
		cr->arc(x + w - r_tr, y + r_tr, r_tr, -M_PI/2, 0);
		cr->arc(x + w - r_br, y + h - r_br, r_br, 0, M_PI/2);
		cr->arc(x + r_bl, y + h - r_bl, r_bl, M_PI/2, M_PI);
		cr->arc(x + r_tl, y + r_tl, r_tl, M_PI, 3*M_PI/2);
		cr->close_path();
	}

	void perola_text(const Cairo::RefPtr<Cairo::Context>& cr, const String& text, const char* font, double size,
	                 const Gdk::RGBA& color, double x, double y, double max_w, bool centre = false)
	{
		Glib::RefPtr<Pango::Layout> layout = area_.create_pango_layout(text);
		Pango::FontDescription fd(font);
		fd.set_absolute_size(size * PANGO_SCALE);
		layout->set_font_description(fd);
		if (max_w > 0) {
			layout->set_width(static_cast<int>(max_w * PANGO_SCALE));
			layout->set_ellipsize(Pango::ELLIPSIZE_END);
		}
		if (centre) layout->set_alignment(Pango::ALIGN_CENTER);
		Gdk::Cairo::set_source_rgba(cr, color);
		cr->move_to(x, y);
		layout->show_in_cairo_context(cr);
	}

	//! The kind of a node, as the design names it over its name
	static String perola_kind(const NodeViewItem& it)
	{
		if (it.type == "peg") return _("Peg");
		if (it.type == "drawing" || it.type == "art_layer") return _("Drawing");
		if (it.type == "deformer") return _("Deformer");
		if (it.type == "composite") return _("Compositing");
		if (it.type == "cutter") return _("Cutter");
		if (it.type == "effect") return _("Effect");
		if (it.type == "camera") return _("Camera");
		if (it.type == "group") return _("Group");
		if (it.type == "write") return _("Write");
		if (it.type == "note") return _("Note");
		return it.sublabel.empty() ? it.type : it.sublabel;
	}

	bool draw_perola(const Cairo::RefPtr<Cairo::Context>& cr)
	{
		const int w = area_.get_allocated_width();
		const int h = area_.get_allocated_height();
		// Fit the graph the first time, and again when the panel changes size (another
		// workspace) as long as the view was not moved since
		const bool untouched = fitted_w_ > 0 && zoom_ == fitted_zoom_ && pan_x_ == fitted_pan_x_ && pan_y_ == fitted_pan_y_;
		if ((!first_fit_done_ || (untouched && (w != fitted_w_ || h != fitted_h_)))
			&& (!scene_.items.empty() || !scene_.backdrops.empty()) && w > 40 && h > 40) {
			compute_fit_transform(static_cast<double>(w), static_cast<double>(h));
			first_fit_done_ = true;
			fitted_w_ = w; fitted_h_ = h;
			fitted_zoom_ = zoom_; fitted_pan_x_ = pan_x_; fitted_pan_y_ = pan_y_;
			update_status_zoom();
		}
		auto colour = [this](const char* name, const char* fallback) {
			return lullaby_icons::theme_color(area_, name, fallback);
		};
		const Gdk::RGBA faixa = colour("lb_faixa", "#0F1E23"), texto = colour("lb_texto", "#FFF7EE"),
			texto2 = colour("lb_texto_2", "#C2D2D6"), azul = colour("lb_azul", "#73A7B3"),
			azul_tom = colour("lb_azul_tom", "#2F5E6B"), sobre_azul_tom = colour("lb_sobre_azul_tom", "#E3F3F6"),
			sobre_azul = colour("lb_sobre_azul", "#10242A"), rosa = colour("lb_rosa", "#E596C4"),
			rosa_tom = colour("lb_rosa_tom", "#5B3350"), sobre_rosa_tom = colour("lb_sobre_rosa_tom", "#FFE1F0"),
			controle = colour("lb_controle", "#29454E");
		Gdk::RGBA movimento("#7FB6DC"), profundidade("#B9A3E3"), tinta("#1F3A42"), papel("#E6EAE8");

		Gdk::Cairo::set_source_rgba(cr, faixa);
		cr->paint();
		queue_thumbs();
		const double z = zoom_;
		const bool draw_text = z >= 0.3;

		// Backdrops: soft cards behind their nodes
		for (const NodeViewBackdrop& bd : scene_.backdrops) {
			double x0, y0, x1, y1;
			world_to_screen(bd.x, bd.y, x0, y0);
			world_to_screen(bd.x + bd.width, bd.y + bd.height, x1, y1);
			double br = 0.3, bg = 0.5, bb = 0.6;
			if (!bd.color.empty()) parse_hex_rgb(bd.color, br, bg, bb);
			perola_round_rect(cr, std::min(x0, x1), std::min(y0, y1), std::fabs(x1 - x0), std::fabs(y1 - y0), 24*z, 24*z, 24*z, 24*z);
			cr->set_source_rgba(br, bg, bb, 0.16);
			cr->fill();
			if (draw_text && !bd.title.empty())
				perola_text(cr, bd.title, "Nunito Bold", 13*z, texto2, std::min(x0, x1) + 16*z, std::min(y0, y1) + 10*z, std::fabs(x1 - x0) - 32*z);
		}

		// Wires: movement (blue), image (cream), depth (lilac); the selected chain in pink
		auto wire_path = [&](const NodeViewWire& wire) {
			const std::vector<WireCurve> curves = get_wire_curves(scene_, wire);
			if (curves.empty()) return false;
			double sx, sy, ax, ay, bx, by;
			world_to_screen(curves.front().x0, curves.front().y0, sx, sy);
			cr->move_to(sx, sy);
			for (const WireCurve& c : curves) {
				world_to_screen(c.x1, c.y1, ax, ay);
				world_to_screen(c.x2, c.y2, bx, by);
				world_to_screen(c.x3, c.y3, sx, sy);
				cr->curve_to(ax, ay, bx, by, sx, sy);
			}
			return true;
		};
		cr->set_line_cap(Cairo::LINE_CAP_ROUND);
		for (int pass = 0; pass < 2; ++pass) {
			for (size_t i = 0; i < scene_.wires.size(); ++i) {
				const NodeViewWire& wire = scene_.wires[i];
				const bool hi = static_cast<int>(i) == selected_wire_idx_ || static_cast<int>(i) == drop_wire_idx_
					|| (!selected_items_.empty() && (selected_items_.count(wire.src_item_id) || selected_items_.count(wire.dst_item_id)));
				if ((pass == 0) == hi) continue;
				if (!wire_path(wire)) continue;
				if (hi) { Gdk::Cairo::set_source_rgba(cr, rosa); cr->set_line_width(std::max(2.0, 5.0*z)); }
				else if (wire.kind == "transform") { Gdk::Cairo::set_source_rgba(cr, movimento); cr->set_line_width(std::max(1.5, 3.5*z)); }
				else if (wire.kind == "z") { Gdk::Cairo::set_source_rgba(cr, profundidade); cr->set_line_width(std::max(1.5, 3.0*z)); }
				else { Gdk::Cairo::set_source_rgba(cr, texto); cr->set_line_width(std::max(1.5, 3.0*z)); }
				if (wire.crosses_group_boundary) cr->set_dash(std::vector<double>{ 8*z, 6*z }, 0); else cr->unset_dash();
				cr->stroke();
			}
		}
		cr->unset_dash();
		if (drag_mode_ == DRAG_WIRE) {
			double cur_wx, cur_wy;
			screen_to_world(drag_cur_sx_, drag_cur_sy_, cur_wx, cur_wy);
			double ax, ay, bx, by;
			world_to_screen(drag_port_.wx, drag_port_.wy, ax, ay);
			world_to_screen(cur_wx, cur_wy, bx, by);
			if (!drag_port_.is_output) std::swap(ax, bx), std::swap(ay, by);
			const double mid = 0.5 * std::fabs(bx - ax);
			cr->move_to(ax, ay);
			cr->curve_to(ax + mid, ay, bx - mid, by, bx, by);
			Gdk::Cairo::set_source_rgba(cr, drag_port_.kind == "transform" ? movimento : texto);
			cr->set_line_width(std::max(1.5, 3.0*z));
			cr->stroke();
		}

		// Cards
		for (const NodeViewItem& it : scene_.items) {
			double x, y, cw, ch;
			perola_rect(it, x, y, cw, ch);
			if (x > w || y > h || x + cw < 0 || y + ch < 0) continue;
			const bool sel = selected_items_.count(it.id) > 0;
			const double alpha = it.enabled ? 1.0 : 0.45;
			cr->push_group();
			if (it.is_group_box) {
				// A closed group: a card with its name and how many nodes it holds (double-click opens it)
				perola_round_rect(cr, x, y, cw, ch, 24*z, 24*z, 24*z, 24*z);
				Gdk::Cairo::set_source_rgba(cr, controle);
				cr->fill_preserve();
				Gdk::Cairo::set_source_rgba(cr, sel ? rosa : azul_tom);
				cr->set_line_width(std::max(1.0, (sel ? 3.0 : 2.0)*z));
				cr->stroke();
				if (draw_text) {
					cr->save();
					cr->translate(x + 18*z, y + 0.5*ch - 11*z);
					lullaby_icons::draw_line_icon(cr, "node-composite", 22*z, texto);
					cr->restore();
					const double lx = x + 52*z, lw = cw - 66*z;
					perola_text(cr, strprintf(_("Group, %d nodes"), it.member_count), "Nunito SemiBold", 12*z, texto2, lx, y + 0.5*ch - 19*z, lw);
					perola_text(cr, it.label, "Nunito Bold", 14*z, texto, lx, y + 0.5*ch - 1*z, lw);
				}
			} else if (it.is_port_bar) {
				perola_round_rect(cr, x, y, cw, ch, 20*z, 20*z, 20*z, 20*z);
				Gdk::Cairo::set_source_rgba(cr, controle);
				cr->fill_preserve();
				Gdk::Cairo::set_source_rgba(cr, sel ? rosa : azul_tom);
				cr->set_line_width(std::max(1.0, 2.0*z));
				cr->stroke();
				if (draw_text)
					perola_text(cr, it.label, "Nunito Bold", 14*z, texto, x + 16*z, y + 0.5*ch - 10*z, cw - 32*z);
			} else if (it.type == "display") {
				cr->save();
				cr->translate(x, y);
				cr->scale(cw / 80.0, ch / 80.0);
				cr->begin_new_path();
				lullaby_icons::append_svg_path(cr, kPerolaOutput);
				Gdk::Cairo::set_source_rgba(cr, sel ? rosa : texto);
				cr->fill();
				cr->restore();
				if (draw_text) {
					Glib::RefPtr<Pango::Layout> l = area_.create_pango_layout(it.label.empty() || it.label == "Display" ? String(_("Output")) : it.label);
					Pango::FontDescription fd("Nunito Bold"); fd.set_absolute_size(14*z*PANGO_SCALE);
					l->set_font_description(fd);
					int tw, th; l->get_pixel_size(tw, th);
					Gdk::Cairo::set_source_rgba(cr, tinta);
					cr->move_to(x + 0.5*(cw - tw), y + 0.5*(ch - th));
					l->show_in_cairo_context(cr);
				}
			} else if (it.type == "drawing" || it.type == "art_layer") {
				perola_round_rect(cr, x, y, cw, ch, 24*z, 24*z, 24*z, 24*z);
				Gdk::Cairo::set_source_rgba(cr, controle);
				cr->fill();
				// thumbnail, 72 x 72 on paper
				const double ts = 72*z, tx = x + 10*z, ty = y + 0.5*(ch - ts);
				perola_round_rect(cr, tx, ty, ts, ts, 16*z, 16*z, 16*z, 16*z);
				Gdk::Cairo::set_source_rgba(cr, papel);
				cr->fill_preserve();
				const auto thumb = thumbs_.find(thumb_layers_[it.id]);
				if (thumb != thumbs_.end() && thumb->second.image) {
					cr->save();
					cr->clip();
					const double iw = thumb->second.image->get_width(), ih = thumb->second.image->get_height();
					const double sc = std::min(ts / std::max(1.0, iw), ts / std::max(1.0, ih));
					cr->translate(tx + 0.5*(ts - iw*sc), ty + 0.5*(ts - ih*sc));
					cr->scale(sc, sc);
					cr->set_source(thumb->second.image, 0, 0);
					cr->paint();
					cr->restore();
				}
				cr->begin_new_path();
				if (sel) {
					perola_round_rect(cr, x, y, cw, ch, 24*z, 24*z, 24*z, 24*z);
					Gdk::Cairo::set_source_rgba(cr, rosa);
					cr->set_line_width(std::max(1.5, 3.0*z));
					cr->stroke();
				}
				if (draw_text) {
					const double lx = tx + ts + 12*z, lw = x + cw - lx - 10*z;
					perola_text(cr, perola_kind(it), "Nunito SemiBold", 12*z, texto2, lx, y + 0.5*ch - 28*z, lw);
					perola_text(cr, it.label, "Nunito Bold", 15*z, texto, lx, y + 0.5*ch - 11*z, lw);
					String depth;
					if (Layer::Handle layer = model_.find_layer_for_node(it.id)) {
						const double zd = layer->get_param("z_depth").get(Real());
						depth = synfig::strprintf(_("Z %s"), synfig::strprintf("%.1f", zd).c_str());
						for (char& c : depth) if (c == '.') c = ',';
						if (zd < 0 && depth.find('-') != String::npos) depth.replace(depth.find('-'), 1, "\xe2\x88\x92");
					}
					perola_text(cr, depth, "Nunito SemiBold", 12*z, texto2, lx, y + 0.5*ch + 8*z, lw);
				}
			} else if (it.type == "composite") {
				perola_round_rect(cr, x, y, cw, ch, 28*z, 28*z, 28*z, 28*z);
				Gdk::Cairo::set_source_rgba(cr, sel ? rosa : azul);
				cr->fill();
				if (draw_text) {
					cr->save();
					cr->translate(x + 0.5*cw - 14*z, y + 0.5*ch - 34*z);
					lullaby_icons::draw_line_icon(cr, "node-composite", 28*z, sobre_azul);
					cr->restore();
					perola_text(cr, perola_kind(it), "Nunito SemiBold", 12*z, sobre_azul, x + 8*z, y + 0.5*ch - 2*z, cw - 16*z, true);
					perola_text(cr, it.label, "Fredoka", 20*z, sobre_azul, x + 8*z, y + 0.5*ch + 14*z, cw - 16*z, true);
				}
			} else if (it.type == "deformer") {
				perola_round_rect(cr, x, y, cw, ch, 24*z, 24*z, 6*z, 24*z);
				Gdk::Cairo::set_source_rgba(cr, sel ? rosa : rosa_tom);
				cr->fill();
				const Gdk::RGBA fg = sel ? sobre_azul : sobre_rosa_tom;
				if (draw_text) {
					cr->save();
					cr->translate(x + 14*z, y + 0.5*ch - 13*z);
					lullaby_icons::draw_line_icon(cr, "node-deformer", 26*z, fg);
					cr->restore();
					const double lx = x + 50*z, lw = cw - 64*z;
					perola_text(cr, perola_kind(it), "Nunito SemiBold", 12*z, fg, lx, y + 0.5*ch - 27*z, lw);
					perola_text(cr, it.label, "Nunito Bold", 14*z, fg, lx, y + 0.5*ch - 9*z, lw);
					perola_text(cr, it.sublabel, "Nunito SemiBold", 12*z, fg, lx, y + 0.5*ch + 9*z, lw);
				}
			} else if (it.type == "note") {
				perola_round_rect(cr, x, y, cw, ch, 20*z, 20*z, 20*z, 20*z);
				cr->set_source_rgb(0.97, 0.81, 0.45);
				cr->fill();
				if (draw_text)
					perola_text(cr, it.sublabel, "Nunito SemiBold", 13*z, tinta, x + 14*z, y + 12*z, cw - 28*z);
			} else if (it.type == "waypoint") {
				cr->arc(x + 0.5*cw, y + 0.5*ch, 0.5*cw, 0, 2*M_PI);
				Gdk::Cairo::set_source_rgba(cr, sel ? rosa : texto);
				cr->fill();
			} else {
				// Pegs and the other nodes: a pill with an icon, the kind and the name
				perola_round_rect(cr, x, y, cw, ch, 0.5*ch, 0.5*ch, 0.5*ch, 0.5*ch);
				Gdk::Cairo::set_source_rgba(cr, sel ? rosa : azul_tom);
				cr->fill();
				const Gdk::RGBA fg = sel ? sobre_azul : sobre_azul_tom;
				if (draw_text) {
					cr->save();
					cr->translate(x + 16*z, y + 0.5*ch - 10*z);
					lullaby_icons::draw_line_icon(cr, it.type == "peg" ? "node-peg" : "node-composite", 20*z, fg);
					cr->restore();
					const double lx = x + 46*z, lw = cw - 60*z;
					perola_text(cr, perola_kind(it), "Nunito SemiBold", 12*z, fg, lx, y + 0.5*ch - 18*z, lw);
					perola_text(cr, it.label, "Nunito Bold", 14*z, fg, lx, y + 0.5*ch - 1*z, lw);
				}
			}
			cr->pop_group_to_source();
			cr->paint_with_alpha(alpha);
		}

		// Ports: cream dots in a ring of the background
		if (z >= 0.24) {
			// The design shows the ports in use; the others show on the selected node and
			// while a wire is dragged
			std::set<std::string> used;
			for (const NodeViewWire& wire : scene_.wires) {
				used.insert(wire.src_item_id + "|1|" + wire.kind + "|" + std::to_string(wire.src_port));
				used.insert(wire.dst_item_id + "|0|" + wire.kind + "|" + std::to_string(wire.dst_port));
			}
			std::vector<PortHit> ports;
			for (const NodeViewItem& it : scene_.items) {
				if (it.type == "waypoint") continue;
				const bool all = drag_mode_ == DRAG_WIRE || selected_items_.count(it.id) > 0 || is_open_end(it);
				get_item_ports(it, ports);
				for (const PortHit& port : ports) {
					if (!all && !used.count(port.item_id + (port.is_output ? "|1|" : "|0|") + port.kind + "|" + std::to_string(port.port_index)))
						continue;
					double px, py;
					world_to_screen(port.wx, port.wy, px, py);
					if (px < -10 || py < -10 || px > w + 10 || py > h + 10) continue;
					cr->arc(px, py, 9.0*z, 0, 2*M_PI);
					Gdk::Cairo::set_source_rgba(cr, faixa);
					cr->fill();
					cr->arc(px, py, 6.0*z, 0, 2*M_PI);
					const bool clicked = has_clicked_port_ && clicked_port_.item_id == port.item_id
						&& clicked_port_.port_index == port.port_index && clicked_port_.is_output == port.is_output && clicked_port_.kind == port.kind;
					Gdk::Cairo::set_source_rgba(cr, clicked ? rosa : (port.kind == "transform" ? movimento : texto));
					cr->fill();
				}
			}
		}

		// The name of a clicked port
		if (has_clicked_port_ && !clicked_port_label_.empty()) {
			double px, py;
			world_to_screen(clicked_port_.wx, clicked_port_.wy, px, py);
			Glib::RefPtr<Pango::Layout> l = area_.create_pango_layout(clicked_port_label_);
			Pango::FontDescription fd("Nunito Bold"); fd.set_absolute_size(13*PANGO_SCALE);
			l->set_font_description(fd);
			int tw, th; l->get_pixel_size(tw, th);
			const double bx = px + (clicked_port_.is_output ? 14 : -tw - 38), by = py - 0.5*th - 8;
			perola_round_rect(cr, bx, by, tw + 24, th + 16, 14, 14, 14, 14);
			Gdk::Cairo::set_source_rgba(cr, texto);
			cr->fill();
			Gdk::Cairo::set_source_rgba(cr, tinta);
			cr->move_to(bx + 12, by + 8);
			l->show_in_cairo_context(cr);
		}

		if (drag_mode_ == DRAG_MARQUEE) {
			const double mx0 = std::min(drag_start_sx_, drag_cur_sx_), my0 = std::min(drag_start_sy_, drag_cur_sy_);
			perola_round_rect(cr, mx0, my0, std::fabs(drag_cur_sx_ - drag_start_sx_), std::fabs(drag_cur_sy_ - drag_start_sy_), 8, 8, 8, 8);
			cr->set_source_rgba(azul.get_red(), azul.get_green(), azul.get_blue(), 0.18);
			cr->fill_preserve();
			Gdk::Cairo::set_source_rgba(cr, azul);
			cr->set_line_width(1.5);
			cr->stroke();
		}
		return true;
	}

	bool on_draw_canvas(const Cairo::RefPtr<Cairo::Context>& cr)
	{
		if (perola_nodes())
			return draw_perola(cr);
		const int w = area_.get_allocated_width();
		const int h = area_.get_allocated_height();

		// Background
		// Harmony neutral dark grey Node View backdrop (#242424)
		cr->set_source_rgb(0.141, 0.141, 0.141);
		cr->rectangle(0, 0, w, h);
		cr->fill();

		// Adaptive dot grid
		const double step_w = 40.0;
		const double step_s = step_w * zoom_;
		if (step_s >= 10.0) {
			double wx0, wy0, wx1, wy1;
			screen_to_world(0, 0, wx0, wy0);
			screen_to_world(w, h, wx1, wy1);
			const double gx0 = std::floor(wx0 / step_w) * step_w;
			const double gy0 = std::floor(wy0 / step_w) * step_w;
			cr->set_source_rgba(1.0, 1.0, 1.0, 0.08);
			for (double gy = gy0; gy <= wy1; gy += step_w) {
				for (double gx = gx0; gx <= wx1; gx += step_w) {
					double sx, sy;
					world_to_screen(gx, gy, sx, sy);
					cr->rectangle(sx - 1.0, sy - 1.0, 2.0, 2.0);
				}
			}
			cr->fill();
		}

		if (!model_.get_active_layer()) {
			cr->set_source_rgba(0.85, 0.89, 0.93, 0.65);
			cr->select_font_face("Sans", Cairo::FONT_SLANT_NORMAL, Cairo::FONT_WEIGHT_NORMAL);
			cr->set_font_size(14.0);
			const String msg = _("Press + to add the first node");
			Cairo::TextExtents ext;
			cr->get_text_extents(msg, ext);
			cr->move_to((w - ext.width) * 0.5, h * 0.5);
			cr->show_text(msg);
			return true;
		}

		if (!first_fit_done_ && (!scene_.items.empty() || !scene_.backdrops.empty()) && w > 40 && h > 40) {
			compute_fit_transform(static_cast<double>(w), static_cast<double>(h));
			first_fit_done_ = true;
			update_status_zoom();
		}

		queue_thumbs(); // other drawings may be in view now

		cr->save();
		cr->translate(w * 0.5, h * 0.5);
		cr->scale(zoom_, zoom_);
		cr->translate(pan_x_, pan_y_);

		const double inv_zoom = 1.0 / std::max(0.05, zoom_);
		const bool draw_text = (zoom_ >= 0.28);
		const bool draw_badges = (zoom_ >= 0.36);
		const bool draw_ports = (zoom_ >= 0.24);
		const bool draw_shadows = (zoom_ >= 0.45);

		// 0. Draw Harmony Backdrops (largest-area-first so outer containers sit behind inner ones)
		for (size_t i = 0; i < scene_.backdrops.size(); ++i) {
			const NodeViewBackdrop& bd = scene_.backdrops[i];
			double br, bg, bb;
			parse_hex_rgb(bd.color, br, bg, bb);

			// Adaptive header height so backdrop titles stay readable even when zoomed out on 200+ node rigs
			const double header_h = backdrop_header(bd, zoom_);
			const double corner_r = std::min(10.0, std::max(5.0, 5.0 / std::max(0.15, zoom_)));

			// Translucent body fill
			cr->set_source_rgba(br, bg, bb, 0.20);
			rounded_rect(cr, bd.x, bd.y, bd.width, bd.height, corner_r);
			cr->fill();

			// Crisp tinted header strip clipped to backdrop rounded rect
			cr->save();
			rounded_rect(cr, bd.x, bd.y, bd.width, bd.height, corner_r);
			cr->clip();
			cr->set_source_rgba(br, bg, bb, 0.52);
			cr->rectangle(bd.x, bd.y, bd.width, header_h);
			cr->fill();

			// Title text inside header strip
			if (!bd.title.empty()) {
				const double font_sz = std::max(12.0, std::min(header_h * 0.60, 40.0));
				cr->select_font_face("Sans", Cairo::FONT_SLANT_NORMAL, Cairo::FONT_WEIGHT_BOLD);
				cr->set_font_size(font_sz);
				const String title_fit = fit_text_ellipsis(cr, bd.title, bd.width - 20.0);
				if (!title_fit.empty()) {
					cr->set_source_rgba(0.97, 0.98, 1.0, 0.95);
					cr->move_to(bd.x + 10.0, bd.y + header_h * 0.72);
					cr->show_text(title_fit);
				}
			}

			// Optional description below header strip (e.g. rigging notes)
			if (!bd.description.empty() && zoom_ >= 0.14) {
				const double dsz = std::max(10.0, std::min(22.0, 11.0 / std::max(0.14, zoom_)));
				cr->select_font_face("Sans", Cairo::FONT_SLANT_ITALIC, Cairo::FONT_WEIGHT_NORMAL);
				cr->set_font_size(dsz);
				const String desc_fit = fit_text_ellipsis(cr, bd.description, bd.width - 20.0);
				if (!desc_fit.empty()) {
					cr->set_source_rgba(0.92, 0.95, 0.98, 0.80);
					cr->move_to(bd.x + 10.0, bd.y + header_h + dsz + 6.0);
					cr->show_text(desc_fit);
				}
			}
			cr->restore();

			// Subtle crisp outline
			if (bd.index == selected_backdrop_)
				cr->set_source_rgb(0.98, 0.78, 0.30);
			else
				cr->set_source_rgba(br, bg, bb, 0.72);
			cr->set_line_width(std::max(1.2, std::min(4.0, 1.4 / std::max(0.15, zoom_))));
			rounded_rect(cr, bd.x, bd.y, bd.width, bd.height, corner_r);
			cr->stroke();
		}

		// 1. Draw wires in two passes: normal wires first, selected/attached wires highlighted on top
		for (int pass = 0; pass < 2; ++pass) {
			for (size_t i = 0; i < scene_.wires.size(); ++i) {
				const NodeViewWire& wire = scene_.wires[i];
				const bool is_sel = (static_cast<int>(i) == selected_wire_idx_ || static_cast<int>(i) == drop_wire_idx_);
				const bool is_attached = !selected_items_.empty()
					&& (selected_items_.count(wire.src_item_id) || selected_items_.count(wire.dst_item_id));
				const bool is_hi = (is_sel || is_attached);
				if ((pass == 0 && is_hi) || (pass == 1 && !is_hi))
					continue;

				const std::vector<WireCurve> curves = get_wire_curves(scene_, wire);
				if (curves.empty())
					continue;

				if (is_sel) {
					cr->set_source_rgb(0.98, 0.78, 0.30);
					cr->set_line_width(std::max(2.6, std::min(14.0, 2.2 * inv_zoom)));
				} else if (is_attached) {
					if (wire.kind == "transform")
						cr->set_source_rgba(0.42, 0.94, 0.66, 1.0);
					else if (wire.kind == "z")
						cr->set_source_rgba(0.82, 0.62, 1.0, 1.0);
					else
						cr->set_source_rgba(0.54, 0.84, 1.0, 1.0);
					cr->set_line_width(std::max(2.1, std::min(12.0, 1.7 * inv_zoom)));
				} else {
					if (wire.kind == "transform")
						cr->set_source_rgba(0.32, 0.78, 0.54, 0.74);
					else if (wire.kind == "z")
						cr->set_source_rgba(0.72, 0.52, 0.92, 0.76);
					else
						cr->set_source_rgba(0.42, 0.70, 0.90, 0.72);
					cr->set_line_width(std::max(1.35, std::min(8.0, 0.85 * inv_zoom)));
				}

				if (wire.crosses_group_boundary) {
					std::vector<double> dash;
					dash.push_back(6.0);
					dash.push_back(4.0);
					cr->set_dash(dash, 0.0);
				} else {
					cr->unset_dash();
				}
				cr->move_to(curves.front().x0, curves.front().y0);
				for (const WireCurve& c : curves)
					cr->curve_to(c.x1, c.y1, c.x2, c.y2, c.x3, c.y3);
				cr->stroke();
				if (draw_ports)
					for (size_t bi = 0; bi < wire.bends.size(); ++bi) {
						const Point& p = wire.bends[bi];
						const bool bsel = selected_bends_.count(std::make_pair(static_cast<int>(i), static_cast<int>(bi))) > 0;
						if (bsel) {
							cr->set_source_rgb(0.98, 0.82, 0.25);
							cr->rectangle(p[0] - 3.6, p[1] - 3.6, 7.2, 7.2);
						} else {
							cr->rectangle(p[0] - 2.6, p[1] - 2.6, 5.2, 5.2);
						}
						cr->fill();
					}
			}
		}
		cr->unset_dash();

		// Live rubber-band wire while dragging
		if (drag_mode_ == DRAG_WIRE) {
			double cur_wx, cur_wy;
			screen_to_world(drag_cur_sx_, drag_cur_sy_, cur_wx, cur_wy);
			const double x0 = drag_port_.is_output ? drag_port_.wx : cur_wx;
			const double y0 = drag_port_.is_output ? drag_port_.wy : cur_wy;
			const double x3 = drag_port_.is_output ? cur_wx : drag_port_.wx;
			const double y3 = drag_port_.is_output ? cur_wy : drag_port_.wy;
			const double dy = wire_bezier_dy(y0, y3);
			if (drag_port_.kind == "transform")
				cr->set_source_rgba(0.40, 0.92, 0.64, 0.95);
			else
				cr->set_source_rgba(0.50, 0.82, 1.0, 0.95);
			cr->set_line_width(2.2);
			cr->move_to(x0, y0);
			cr->curve_to(x0, y0 + dy, x3, y3 - dy, x3, y3);
			cr->stroke();
		}

		// 2. Draw compact Harmony-style nodes, group boxes & multi-port bars
		for (size_t i = 0; i < scene_.items.size(); ++i) {
			const NodeViewItem& it = scene_.items[i];
			const double x = it.x - it.width * 0.5;
			const double y = it.y - it.height * 0.5;
			const bool is_sel = (selected_items_.find(it.id) != selected_items_.end());

			double ar, ag, ab;
			if (it.color.empty())
				item_accent_color(it.type, ar, ag, ab);
			else
				parse_hex_rgb(it.color, ar, ag, ab);
			const bool has_thumb = node_shows_thumb(it);
			const double label_h = has_thumb ? (it.height - thumb_box_h() - 4.0) : it.height;

			// Compact circular junction dot for cable Waypoint nodes
			if (it.type == "waypoint") {
				const double wr = 8.0;
				cr->begin_new_sub_path();
				cr->arc(it.x, it.y, wr, 0.0, 2.0 * 3.14159265358979323846);
				cr->set_source_rgba(ar, ag, ab, it.enabled ? 0.92 : 0.40);
				cr->fill_preserve();
				if (is_sel)
					cr->set_source_rgb(0.98, 0.78, 0.30);
				else
					cr->set_source_rgb(0.10, 0.12, 0.15);
				cr->set_line_width(is_sel ? 2.2 : 1.3);
				cr->stroke();
				continue;
			}

			// Subtle drop shadow (LOD: skip when zoomed far out)
			if (draw_shadows) {
				cr->set_source_rgba(0.0, 0.0, 0.0, 0.32);
				if (it.type == "composite")
					composite_trapezoid(cr, x + 2.0, y + 2.5, it.width, it.height);
				else
					rounded_rect(cr, x + 2.0, y + 2.5, it.width, it.height, 3.8);
				cr->fill();
			}

			// Body fill — authentic Toon Boom Harmony neutral dark grey (#303030)
			const double alpha_body = it.enabled ? 0.97 : 0.42;
			if (it.type == "note")
				cr->set_source_rgba(ar * 0.92, ag * 0.88, ab * 0.76, alpha_body);
			else if (it.type == "composite")
				cr->set_source_rgba(ar * 0.44, ag * 0.50, ab * 0.56, alpha_body);
			else if (!it.color.empty())
				cr->set_source_rgba(0.11 + ar*0.34, 0.11 + ag*0.34, 0.11 + ab*0.34, alpha_body);
			else if (is_sel)
				cr->set_source_rgba(0.24, 0.29, 0.36, alpha_body);
			else
				cr->set_source_rgba(0.19, 0.19, 0.19, alpha_body);

			if (it.type == "composite")
				composite_trapezoid(cr, x, y, it.width, it.height);
			else
				rounded_rect(cr, x, y, it.width, it.height, 3.8);
			cr->fill_preserve();

			// Crisp border (scales gracefully when zoomed out on 200+ node rigs)
			if (is_sel) {
				cr->set_source_rgb(0.98, 0.78, 0.30);
				cr->set_line_width(std::max(1.9, std::min(10.0, 2.0 * inv_zoom)));
			} else if (it.is_output) {
				cr->set_source_rgb(0.92, 0.42, 0.44);
				cr->set_line_width(std::max(1.6, std::min(8.0, 1.6 * inv_zoom)));
			} else {
				cr->set_source_rgba(ar, ag, ab, it.enabled ? 0.85 : 0.35);
				cr->set_line_width(std::max(1.1, std::min(5.0, 0.9 * inv_zoom)));
			}
			cr->stroke();

			// Sticky Note multiline body rendering
			if (it.type == "note") {
				if (draw_text) {
					cr->save();
					rounded_rect(cr, x + 1.0, y + 1.0, it.width - 2.0, it.height - 2.0, 3.0);
					cr->clip();
					cr->set_source_rgba(0.14, 0.12, 0.08, 0.92);
					cr->select_font_face("Sans", Cairo::FONT_SLANT_NORMAL, Cairo::FONT_WEIGHT_BOLD);
					cr->set_font_size(9.5);
					cr->move_to(x + 7.0, y + 13.0);
					cr->show_text(fit_text_ellipsis(cr, it.label, it.width - 14.0));
					cr->set_source_rgba(0.14, 0.12, 0.08, 0.25);
					cr->set_line_width(0.8);
					cr->move_to(x + 5.0, y + 17.0);
					cr->line_to(x + it.width - 5.0, y + 17.0);
					cr->stroke();
					cr->set_source_rgba(0.16, 0.14, 0.09, 0.90);
					cr->select_font_face("Sans", Cairo::FONT_SLANT_NORMAL, Cairo::FONT_WEIGHT_NORMAL);
					cr->set_font_size(8.8);
					std::istringstream ns(it.sublabel);
					String line;
					double ly = y + 29.0;
					while (std::getline(ns, line) && ly < y + it.height - 4.0) {
						cr->move_to(x + 7.0, ly);
						cr->show_text(fit_text_ellipsis(cr, line, it.width - 14.0));
						ly += 11.5;
					}
					cr->restore();
				}
				continue;
			}

			// Left colored type badge pill (Harmony style)
			const double badge_w = (!it.is_port_bar && it.type != "composite") ? 16.0 : 0.0;
			if (badge_w > 0.0) {
				cr->save();
				rounded_rect(cr, x + 0.6, y + 0.6, it.width - 1.2, it.height - 1.2, 3.2);
				cr->clip();
				cr->set_source_rgba(ar, ag, ab, it.enabled ? 0.95 : 0.38);
				cr->rectangle(x, y, badge_w, it.height);
				cr->fill();
				if (draw_badges) {
					cr->select_font_face("Sans", Cairo::FONT_SLANT_NORMAL, Cairo::FONT_WEIGHT_BOLD);
					cr->set_font_size(9.5);
					const char* glyph = item_badge_glyph(it.type);
					Cairo::TextExtents ge;
					cr->get_text_extents(glyph, ge);
					cr->set_source_rgba(0.08, 0.10, 0.13, it.enabled ? 0.95 : 0.55);
					cr->move_to(x + (badge_w - ge.width) * 0.5 - ge.x_bearing, y + label_h * 0.5 + ge.height * 0.42);
					cr->show_text(glyph);
				}
				cr->restore();
			}

			// Right clickable Enter-Group button (`▶`) and Thumbnail toggle arrow (`▸`/`▾`)
			const bool has_thumb_arrow = supports_thumbnail(it) && it.type != "composite";
			const double right_reserve = (it.is_group_box ? kGroupEnterBtnWidth : 4.0)
			                           + (has_thumb_arrow ? kThumbToggleW : 0.0);
			if (has_thumb_arrow && draw_badges) {
				const double ax = x + it.width - (it.is_group_box ? kGroupEnterBtnWidth : 2.0) - kThumbToggleW * 0.5;
				const double ay = y + label_h * 0.5;
				cr->set_source_rgba(0.84, 0.88, 0.94, 0.78);
				if (has_thumb) {
					cr->move_to(ax - 3.2, ay - 2.0);
					cr->line_to(ax + 3.2, ay - 2.0);
					cr->line_to(ax, ay + 2.8);
				} else {
					cr->move_to(ax - 2.0, ay - 3.2);
					cr->line_to(ax + 2.8, ay);
					cr->line_to(ax - 2.0, ay + 3.2);
				}
				cr->close_path();
				cr->fill();
			}
			if (it.is_group_box) {
				const double bx = x + it.width - kGroupEnterBtnWidth;
				cr->save();
				rounded_rect(cr, x + 0.6, y + 0.6, it.width - 1.2, it.height - 1.2, 3.2);
				cr->clip();
				cr->set_source_rgba(ar, ag, ab, 0.32);
				cr->rectangle(bx, y, kGroupEnterBtnWidth, it.height);
				cr->fill();
				cr->set_source_rgba(ar, ag, ab, 0.65);
				cr->set_line_width(0.9);
				cr->move_to(bx, y);
				cr->line_to(bx, y + it.height);
				cr->stroke();
				// Crisp right-pointing triangle (`▶`)
				const double tcx = bx + kGroupEnterBtnWidth * 0.52;
				const double tcy = y + it.height * 0.5;
				cr->set_source_rgba(0.96, 0.97, 1.0, 0.95);
				cr->move_to(tcx - 3.2, tcy - 4.2);
				cr->line_to(tcx + 3.8, tcy);
				cr->line_to(tcx - 3.2, tcy + 4.2);
				cr->close_path();
				cr->fill();
				cr->restore();
			}

			// Single-line Cairo-clipped + ellipsis-truncated label (LOD: skip when zoomed far out)
			if (draw_text) {
				const double pad_l = (it.type == "composite" || it.is_port_bar) ? 8.0 : (badge_w + 5.0);
				const double pad_r = (it.type == "composite" || it.is_port_bar) ? 8.0 : right_reserve + 2.0;
				const double text_max_w = std::max(10.0, it.width - pad_l - pad_r);

				cr->save();
				cr->rectangle(x + pad_l - 1.0, y + 1.0, text_max_w + 2.0, it.height - 2.0);
				cr->clip();

				cr->set_source_rgba(0.94, 0.96, 0.98, it.enabled ? 0.98 : 0.48);
				cr->select_font_face("Sans", Cairo::FONT_SLANT_NORMAL, Cairo::FONT_WEIGHT_BOLD);
				cr->set_font_size(it.type == "composite" ? 9.0 : 10.0);

				const String display_label = fit_text_ellipsis(cr, it.label, text_max_w);
				if (!display_label.empty()) {
					Cairo::TextExtents te;
					cr->get_text_extents(display_label, te);
					const double text_x = (it.type == "composite" || it.is_port_bar)
						? (it.x - te.width * 0.5 - te.x_bearing)
						: (x + pad_l);
					const double text_y = y + label_h * 0.5 + (it.type == "composite" ? 3.2 : 3.6);
					cr->move_to(text_x, text_y);
					cr->show_text(display_label);
				}
				cr->restore();
			}

			if (has_thumb && zoom_ >= 0.45) {
				const double tw = thumb_box_w();
				const double th = thumb_box_h();
				const double tx = x + 16.0 + 0.5*(it.width - 16.0 - tw), ty = y + label_h;
				if (thumb_bg_idx_ == 1) {
					cr->set_source_rgb(0.14, 0.16, 0.19);
					cr->rectangle(tx, ty, tw, th);
					cr->fill();
				} else if (thumb_bg_idx_ == 2) {
					cr->set_source_rgb(0.92, 0.93, 0.95);
					cr->rectangle(tx, ty, tw, th);
					cr->fill();
				} else {
					cr->set_source_rgb(0.78, 0.80, 0.83);
					cr->rectangle(tx, ty, tw, th);
					cr->fill();
					cr->set_source_rgb(0.66, 0.68, 0.72);
					const double cs = 6.0;
					for (double cy = 0.0; cy < th; cy += cs) {
						for (double cx = (static_cast<int>(cy / cs) % 2) * cs; cx < tw; cx += 2.0 * cs) {
							cr->rectangle(tx + cx, ty + cy, std::min(cs, tw - cx), std::min(cs, th - cy));
						}
					}
					cr->fill();
				}
				const auto thumb = thumbs_.find(thumb_layers_[it.id]);
				if (thumb != thumbs_.end() && thumb->second.image) {
					cr->save();
					cr->translate(tx, ty);
					cr->scale(tw / std::max(1, thumb->second.image->get_width()),
					          th / std::max(1, thumb->second.image->get_height()));
					cr->set_source(thumb->second.image, 0.0, 0.0);
					cr->paint();
					cr->restore();
				}
			}

			// Compact Harmony port pins (LOD: skip when zoomed very far out)
			if (draw_ports) {
				std::vector<PortHit> ports;
				get_item_ports(it, ports);
				for (size_t k = 0; k < ports.size(); ++k) {
					const PortHit& p = ports[k];
					const bool matte_pin = is_matte_port(it, p);
					if (p.kind == "transform")
						cr->set_source_rgb(0.32, 0.82, 0.54);
					else if (p.kind == "z")
						cr->set_source_rgb(0.76, 0.56, 0.96); // Composite / Drawing Z port in violet
					else if (matte_pin)
						cr->set_source_rgb(0.92, 0.52, 0.74); // Matte port in pink
					else
						cr->set_source_rgb(0.45, 0.76, 0.96);

					cr->begin_new_sub_path();
					cr->arc(p.wx, p.wy, kPortRadius, 0.0, 2.0 * 3.14159265358979323846);
					cr->fill_preserve();
					cr->set_source_rgb(0.08, 0.10, 0.12);
					cr->set_line_width(0.95);
					cr->stroke();
					if (matte_pin && it.is_inverted) {
						// Inverted Matte icon indicator (dark center dot, double-click to toggle)
						cr->begin_new_sub_path();
						cr->arc(p.wx, p.wy, kPortRadius * 0.45, 0.0, 2.0 * 3.14159265358979323846);
						cr->set_source_rgb(0.08, 0.10, 0.12);
						cr->fill();
					}
					if (has_pending_port_ && pending_port_.item_id == p.item_id
					 && pending_port_.is_output == p.is_output && pending_port_.port_index == p.port_index
					 && pending_port_.kind == p.kind) {
						cr->begin_new_sub_path();
						cr->arc(p.wx, p.wy, kPortRadius + 3.2, 0.0, 2.0 * 3.14159265358979323846);
						cr->set_source_rgb(0.98, 0.82, 0.25);
						cr->set_line_width(1.8);
						cr->stroke();
					}
					if (!p.name.empty() && draw_text) {
						// Slanted, so that names of neighbor ports do not cover each other.
						cr->save();
						cr->translate(p.wx + 3.0, p.wy + (p.is_output ? 9.0 : -6.0));
						cr->rotate(p.is_output ? 0.5 : -0.5);
						cr->select_font_face("Sans", Cairo::FONT_SLANT_NORMAL, Cairo::FONT_WEIGHT_NORMAL);
						cr->set_font_size(8.5);
						cr->set_source_rgba(0.90, 0.93, 0.96, 0.92);
						cr->move_to(0.0, 0.0);
						cr->show_text(p.name);
						cr->restore();
					}
				}
			}
		}

		// Snap-to-align guide lines during node drag
		if (drag_mode_ == DRAG_NODES && (snap_guide_x_valid_ || snap_guide_y_valid_)) {
			double wx0, wy0, wx1, wy1;
			screen_to_world(0, 0, wx0, wy0);
			screen_to_world(w, h, wx1, wy1);
			std::vector<double> gdash = { 5.0 * inv_zoom, 4.0 * inv_zoom };
			cr->set_dash(gdash, 0.0);
			cr->set_source_rgba(0.32, 0.88, 0.96, 0.78);
			cr->set_line_width(1.1 * inv_zoom);
			if (snap_guide_x_valid_) {
				cr->move_to(snap_guide_x_, wy0);
				cr->line_to(snap_guide_x_, wy1);
				cr->stroke();
			}
			if (snap_guide_y_valid_) {
				cr->move_to(wx0, snap_guide_y_);
				cr->line_to(wx1, snap_guide_y_);
				cr->stroke();
			}
			cr->unset_dash();
		}

		// Port name floating pill shown on port click
		if (has_clicked_port_ && !clicked_port_label_.empty() && draw_ports) {
			cr->select_font_face("Sans", Cairo::FONT_SLANT_NORMAL, Cairo::FONT_WEIGHT_BOLD);
			cr->set_font_size(9.5 * std::max(0.8, std::min(1.6, inv_zoom)));
			Cairo::TextExtents te;
			cr->get_text_extents(clicked_port_label_, te);
			const double pad = 5.0 * std::max(0.8, std::min(1.4, inv_zoom));
			const double pw = te.width + 2.0 * pad;
			const double ph = te.height + 2.0 * pad;
			const double px = clicked_port_.wx + 6.0 * inv_zoom;
			const double py = clicked_port_.wy + (clicked_port_.is_output ? 6.0 : -(ph + 6.0)) * inv_zoom;
			rounded_rect(cr, px, py, pw, ph, 3.0);
			cr->set_source_rgba(0.06, 0.08, 0.11, 0.92);
			cr->fill_preserve();
			cr->set_source_rgba(0.98, 0.80, 0.30, 0.90);
			cr->set_line_width(1.0 * inv_zoom);
			cr->stroke();
			cr->set_source_rgb(0.96, 0.98, 1.0);
			cr->move_to(px + pad - te.x_bearing, py + pad - te.y_bearing);
			cr->show_text(clicked_port_label_);
		}

		cr->restore();

		// 3. Interactive Bottom-Right Minimap (screen coordinates)
		double mx, my, mw, mh;
		if (minimap_rect(mx, my, mw, mh)) {
			double bminx, bminy, bmaxx, bmaxy;
			if (scene_world_bounds(bminx, bminy, bmaxx, bmaxy)) {
				const double pad = 80.0;
				bminx -= pad; bminy -= pad; bmaxx += pad; bmaxy += pad;
				const double bw = std::max(100.0, bmaxx - bminx);
				const double bh = std::max(100.0, bmaxy - bminy);
				const double mscale = std::min((mw - 12.0) / bw, (mh - 12.0) / bh);
				const double ox = mx + (mw - bw * mscale) * 0.5;
				const double oy = my + (mh - bh * mscale) * 0.5;

				cr->save();
				rounded_rect(cr, mx, my, mw, mh, 6.0);
				cr->set_source_rgba(0.07, 0.09, 0.11, 0.86);
				cr->fill_preserve();
				cr->set_source_rgba(0.45, 0.55, 0.68, 0.45);
				cr->set_line_width(1.0);
				cr->stroke();

				rounded_rect(cr, mx + 2.0, my + 2.0, mw - 4.0, mh - 4.0, 4.0);
				cr->clip();

				// Minimap backdrops
				for (size_t i = 0; i < scene_.backdrops.size(); ++i) {
					const NodeViewBackdrop& bd = scene_.backdrops[i];
					double br, bg, bb;
					parse_hex_rgb(bd.color, br, bg, bb);
					cr->set_source_rgba(br, bg, bb, 0.40);
					cr->rectangle(ox + (bd.x - bminx) * mscale, oy + (bd.y - bminy) * mscale,
						std::max(2.0, bd.width * mscale), std::max(2.0, bd.height * mscale));
					cr->fill();
				}

				// Minimap nodes
				for (size_t i = 0; i < scene_.items.size(); ++i) {
					const NodeViewItem& it = scene_.items[i];
					double ar, ag, ab;
					if (it.color.empty())
						item_accent_color(it.type, ar, ag, ab);
					else
						parse_hex_rgb(it.color, ar, ag, ab);
					const bool is_sel = (selected_items_.count(it.id) > 0);
					if (is_sel)
						cr->set_source_rgb(0.98, 0.80, 0.30);
					else
						cr->set_source_rgba(ar, ag, ab, 0.90);
					const double nx = ox + (it.x - it.width * 0.5 - bminx) * mscale;
					const double ny = oy + (it.y - it.height * 0.5 - bminy) * mscale;
					cr->rectangle(nx, ny, std::max(2.4, it.width * mscale), std::max(1.8, it.height * mscale));
					cr->fill();
				}

				// Minimap current viewport rectangle
				double vx0, vy0, vx1, vy1;
				screen_to_world(0, 0, vx0, vy0);
				screen_to_world(w, h, vx1, vy1);
				const double rx = ox + (vx0 - bminx) * mscale;
				const double ry = oy + (vy0 - bminy) * mscale;
				const double rw = (vx1 - vx0) * mscale;
				const double rh = (vy1 - vy0) * mscale;
				cr->set_source_rgba(0.75, 0.90, 1.0, 0.14);
				cr->rectangle(rx, ry, rw, rh);
				cr->fill_preserve();
				cr->set_source_rgba(0.78, 0.92, 1.0, 0.85);
				cr->set_line_width(1.2);
				cr->stroke();

				cr->restore();
			}
		}

		if (drag_mode_ == DRAG_CUT) {
			cr->set_source_rgb(0.95, 0.35, 0.35);
			cr->set_line_width(1.6);
			cr->move_to(drag_start_sx_, drag_start_sy_);
			cr->line_to(drag_cur_sx_, drag_cur_sy_);
			cr->stroke();
		}

		// Marquee selection box (screen coordinates)
		if (drag_mode_ == DRAG_MARQUEE) {
			const double mx0 = std::min(drag_start_sx_, drag_cur_sx_);
			const double my0 = std::min(drag_start_sy_, drag_cur_sy_);
			const double mw = std::fabs(drag_cur_sx_ - drag_start_sx_);
			const double mh = std::fabs(drag_cur_sy_ - drag_start_sy_);
			cr->set_source_rgba(0.45, 0.65, 0.70, 0.22);
			cr->rectangle(mx0, my0, mw, mh);
			cr->fill_preserve();
			cr->set_source_rgba(0.45, 0.65, 0.70, 0.85);
			cr->set_line_width(1.2);
			cr->stroke();
		}

		return true;
	}

	void click_select(const String& id, bool toggle)
	{
		selected_wire_idx_ = -1;
		selected_backdrop_ = -1;
		if (toggle) {
			if (!selected_items_.erase(id))
				selected_items_.insert(id);
		} else if (!selected_items_.count(id)) {
			selected_items_.clear();
			selected_items_.insert(id);
		}
	}

	bool is_loose(const String& node_id) const
	{
		for (const LullabyGraphLink& l : model_.graph().links)
			if (l.from == node_id || l.to == node_id)
				return false;
		return true;
	}

	void start_cut(GdkEventButton* ev)
	{
		cut_mode_ = false;
		drag_mode_ = DRAG_CUT;
		drag_start_sx_ = drag_cur_sx_ = ev->x;
		drag_start_sy_ = drag_cur_sy_ = ev->y;
		set_canvas_cursor("crosshair");
	}

	void save_bends()
	{
		drag_bends_.clear();
		for (const NodeViewWire& w : scene_.wires)
			drag_bends_.push_back(w.bends);
	}

	//! Show the dragged nodes, and the bend points between them, in the new place (with magnetic snap-to-align).
	void drag_items(double dx, double dy, bool allow_snap = false)
	{
		snap_guide_x_valid_ = false;
		snap_guide_y_valid_ = false;
		if (allow_snap && snap_align_enabled_ && !drag_node_origins_.empty()) {
			const double tol = 6.0 / std::max(0.4, zoom_);
			double best_dx = tol + 1.0;
			double best_dy = tol + 1.0;
			double snap_dx = 0.0, snap_dy = 0.0;
			for (auto orig = drag_node_origins_.begin(); orig != drag_node_origins_.end(); ++orig) {
				const double tx = orig->second[0] + dx;
				const double ty = orig->second[1] + dy;
				for (size_t i = 0; i < scene_.items.size(); ++i) {
					const NodeViewItem& other = scene_.items[i];
					if (other.is_port_bar || drag_node_origins_.count(other.id))
						continue;
					const double ex = std::fabs(other.x - tx);
					if (ex < best_dx) {
						best_dx = ex;
						snap_dx = other.x - tx;
						snap_guide_x_ = other.x;
						snap_guide_x_valid_ = true;
					}
					const double ey = std::fabs(other.y - ty);
					if (ey < best_dy) {
						best_dy = ey;
						snap_dy = other.y - ty;
						snap_guide_y_ = other.y;
						snap_guide_y_valid_ = true;
					}
				}
			}
			if (snap_guide_x_valid_) dx += snap_dx;
			if (snap_guide_y_valid_) dy += snap_dy;
		}
		for (size_t i = 0; i < scene_.items.size(); ++i) {
			auto it = drag_node_origins_.find(scene_.items[i].id);
			if (it != drag_node_origins_.end()) {
				scene_.items[i].x = it->second[0] + dx;
				scene_.items[i].y = it->second[1] + dy;
			}
		}
		for (size_t i = 0; i < scene_.wires.size() && i < drag_bends_.size(); ++i) {
			NodeViewWire& w = scene_.wires[i];
			if (drag_node_origins_.count(w.src_item_id) && drag_node_origins_.count(w.dst_item_id))
				for (size_t k = 0; k < w.bends.size() && k < drag_bends_[i].size(); ++k)
					w.bends[k] = drag_bends_[i][k] + Vector(dx, dy);
		}
	}

	void drag_backdrop(double dx, double dy)
	{
		const NodeViewBackdrop& o = drag_backdrop_;
		for (size_t i = 0; i < scene_.backdrops.size() && i < drag_backdrops_.size(); ++i) {
			NodeViewBackdrop& bd = scene_.backdrops[i];
			const NodeViewBackdrop& was = drag_backdrops_[i];
			if (!drag_edge_x_ && !drag_edge_y_) {
				const bool match = drag_backdrop_only_
					? (bd.index == o.index)
					: (was.x >= o.x && was.y >= o.y && was.x + was.width <= o.x + o.width && was.y + was.height <= o.y + o.height);
				if (match) {
					bd.x = was.x + dx;
					bd.y = was.y + dy;
				}
			} else if (bd.index == o.index) {
				bd.width = std::max(60.0, double(o.width + drag_edge_x_*dx));
				bd.height = std::max(40.0, double(o.height + drag_edge_y_*dy));
				bd.x = drag_edge_x_ < 0 ? o.x + o.width - bd.width : o.x;
				bd.y = drag_edge_y_ < 0 ? o.y + o.height - bd.height : o.y;
			}
		}
		if (!drag_backdrop_only_)
			drag_items(dx, dy, false);
	}

	bool on_button_press(GdkEventButton* ev)
	{
		area_.grab_focus();
		double wx, wy;
		screen_to_world(ev->x, ev->y, wx, wy);

		if (ev->button == 3) {
			show_context_menu(ev, wx, wy);
			return true;
		}

		if (ev->button == 2) {
			if ((ev->state & (GDK_CONTROL_MASK | GDK_MOD1_MASK)) != 0) {
				drag_mode_ = DRAG_ZOOM;
				drag_start_sx_ = ev->x;
				drag_start_sy_ = ev->y;
				drag_zoom_start_ = zoom_;
				set_canvas_cursor("ns-resize");
				return true;
			}
			drag_mode_ = DRAG_PAN;
			drag_start_sx_ = ev->x;
			drag_start_sy_ = ev->y;
			pan_start_x_ = pan_x_;
			pan_start_y_ = pan_y_;
			set_canvas_cursor("grabbing");
			return true;
		}

		if (ev->button == 1 && space_pressed_) {
			drag_mode_ = DRAG_PAN;
			drag_start_sx_ = ev->x;
			drag_start_sy_ = ev->y;
			pan_start_x_ = pan_x_;
			pan_start_y_ = pan_y_;
			set_canvas_cursor("grabbing");
			return true;
		}

		if (ev->button != 1)
			return false;

		// 0. Click inside Minimap -> jump / drag viewport
		{
			double mx, my, mw, mh;
			if (minimap_rect(mx, my, mw, mh)
			 && ev->x >= mx && ev->x <= mx + mw
			 && ev->y >= my && ev->y <= my + mh) {
				drag_mode_ = DRAG_MINIMAP;
				pan_from_minimap(ev->x, ev->y);
				return true;
			}
		}

		if (cut_mode_) {
			start_cut(ev);
			return true;
		}

		// Double-click Matte port icon to toggle Inverted Matte, or Group box to enter it
		if (ev->type == GDK_2BUTTON_PRESS) {
			PortHit dph;
			if (hit_port(wx, wy, dph)) {
				const NodeViewItem* owner = scene_.find_item(dph.item_id);
				if (owner && is_matte_port(*owner, dph)) {
					if (model_.toggle_cutter_inverted(owner->id))
						refresh_scene();
					return true;
				}
			}
			if (const NodeViewItem* it = hit_item(wx, wy)) {
				if (it->is_group_box && model_.enter_group(it->group_path)) {
					selected_items_.clear();
					selected_wire_idx_ = -1;
					refresh_scene();
					fit_view();
					return true;
				}
				if (!it->is_group_box && !it->is_port_bar) {
					if (it->type == "note")
						action_edit_note(it->id);
					else
						action_properties(it->id);
					return true;
				}
			} else {
				// A double click bends a wire, or edits a backdrop.
				int wire = -1, bend = -1, segment = 0, edge_x, edge_y;
				if (hit_bend(wx, wy, wire, bend))
					return true;
				wire = hit_wire(wx, wy, String(), &segment);
				if (wire >= 0) {
					const NodeViewWire w = scene_.wires[wire];
					std::vector<Point> points = w.bends;
					points.insert(points.begin() + segment, Point(wx, wy));
					if (model_.set_bends(w, points))
						refresh_scene();
					return true;
				}
				if (const NodeViewBackdrop* bd = hit_backdrop(wx, wy, edge_x, edge_y)) {
					drag_mode_ = DRAG_NONE;
					action_edit_backdrop(bd->index);
					return true;
				}
			}
		}

		// 1. Port hit -> show port name on click, Ctrl+click to connect ports, or start wire drag
		PortHit ph;
		if (hit_port(wx, wy, ph)) {
			const NodeViewItem* owner = scene_.find_item(ph.item_id);
			if (owner) {
				has_clicked_port_ = true;
				clicked_port_ = ph;
				clicked_port_label_ = port_display_name(*owner, ph);
				if ((ev->state & (GDK_CONTROL_MASK | GDK_META_MASK)) != 0) {
					if (has_pending_port_
					 && pending_port_.item_id != ph.item_id
					 && pending_port_.is_output != ph.is_output
					 && pending_port_.kind == ph.kind) {
						const PortHit src = pending_port_.is_output ? pending_port_ : ph;
						const PortHit dst = pending_port_.is_output ? ph : pending_port_;
						has_pending_port_ = false;
						connect_wire(src, dst, reinterpret_cast<const GdkEvent*>(ev));
					} else {
						has_pending_port_ = true;
						pending_port_ = ph;
					}
					area_.queue_draw();
					return true;
				}
				has_pending_port_ = false;
				drag_mode_ = DRAG_WIRE;
				drag_port_ = ph;
				drag_start_sx_ = ev->x;
				drag_start_sy_ = ev->y;
				drag_cur_sx_ = ev->x;
				drag_cur_sy_ = ev->y;
				area_.queue_draw();
				return true;
			}
		}
		has_clicked_port_ = false;
		has_pending_port_ = false;

		// 2. Item hit -> 1-click enter on Group `▶`, thumbnail arrow toggle, Alt+click connect, else select & drag
		if (const NodeViewItem* it = hit_item(wx, wy)) {
			if (hit_group_enter_button(*it, wx, wy)) {
				if (model_.enter_group(it->group_path)) {
					selected_items_.clear();
					selected_wire_idx_ = -1;
					refresh_scene();
					fit_view();
					return true;
				}
			}
			if (hit_thumb_toggle(*it, wx, wy)) {
				if (node_shows_thumb(*it)) {
					thumb_nodes_.erase(it->id);
					if (show_thumbs_ && it->type == "drawing") {
						show_thumbs_ = false;
						btn_thumbs_.set_active(false);
					}
				} else {
					thumb_nodes_.insert(it->id);
				}
				refresh_scene();
				return true;
			}
			// Alt+click connects selected nodes into clicked node (e.g. Composite); Alt+Shift+click connects clicked node as parent Peg.
			if ((ev->state & GDK_MOD1_MASK) != 0 && !selected_items_.empty()
			 && !selected_items_.count(it->id) && !it->is_port_bar && !it->is_group_box) {
				const bool as_parent = (ev->state & GDK_SHIFT_MASK) != 0;
				if (model_.connect_selected_to_target(selected_ids(), it->id, as_parent)) {
					refresh_scene();
					return true;
				}
			}

			selected_bends_.clear();
			click_select(it->id, (ev->state & GDK_SHIFT_MASK) != 0);

			if (!it->is_port_bar) {
				if (!it->is_group_box)
					sync_studio_layer_selection(it->id);
				drag_mode_ = DRAG_NODES;
				drag_detach_ = (ev->state & (GDK_MOD1_MASK | GDK_CONTROL_MASK | GDK_META_MASK)) != 0 && selected_items_.size() == 1 && !it->is_group_box;
				drop_wire_idx_ = -1;
				drag_start_sx_ = ev->x;
				drag_start_sy_ = ev->y;
				save_bends();
				drag_node_origins_.clear();
				for (auto s = selected_items_.begin(); s != selected_items_.end(); ++s) {
					if (const NodeViewItem* si = scene_.find_item(*s)) {
						if (!si->is_port_bar)
							drag_node_origins_[si->id] = Point(si->x, si->y);
					}
				}
			}
			update_selection_buttons();
			area_.queue_draw();
			return true;
		}

		// Ctrl+drag from an empty place cuts the wires it crosses
		if ((ev->state & (GDK_CONTROL_MASK | GDK_META_MASK)) != 0) {
			start_cut(ev);
			return true;
		}

		// 3. Bend point -> select/multi-select & drag it. Wire hit -> select wire
		int widx = -1;
		if (hit_bend(wx, wy, widx, drag_bend_)) {
			const std::pair<int, int> key(widx, drag_bend_);
			if (ev->state & GDK_SHIFT_MASK) {
				if (!selected_bends_.erase(key))
					selected_bends_.insert(key);
			} else if (!selected_bends_.count(key)) {
				selected_bends_.clear();
				selected_bends_.insert(key);
			}
			drag_mode_ = DRAG_BEND;
			drag_start_sx_ = ev->x;
			drag_start_sy_ = ev->y;
			save_bends();
		} else {
			selected_bends_.clear();
			widx = hit_wire(wx, wy);
		}
		if (widx >= 0) {
			selected_backdrop_ = -1;
			selected_items_.clear();
			selected_wire_idx_ = widx;
			update_selection_buttons();
			area_.queue_draw();
			return true;
		}

		// 4. Title bar or border of a backdrop -> move (Alt = backdrop only) or resize it
		selected_wire_idx_ = -1;
		if (const NodeViewBackdrop* bd = hit_backdrop(wx, wy, drag_edge_x_, drag_edge_y_)) {
			selected_items_.clear();
			selected_backdrop_ = bd->index;
			drag_mode_ = DRAG_BACKDROP;
			drag_backdrop_ = *bd;
			drag_backdrop_only_ = (ev->state & GDK_MOD1_MASK) != 0;
			drag_backdrops_ = scene_.backdrops;
			drag_start_sx_ = drag_cur_sx_ = ev->x;
			drag_start_sy_ = drag_cur_sy_ = ev->y;
			save_bends();
			drag_node_origins_.clear();
			if (!drag_edge_x_ && !drag_edge_y_ && !drag_backdrop_only_)
				for (const String& id : model_.items_on_backdrop(bd->index))
					if (const NodeViewItem* it = scene_.find_item(id))
						drag_node_origins_[id] = Point(it->x, it->y);
			update_selection_buttons();
			area_.queue_draw();
			return true;
		}
		selected_backdrop_ = -1;

		// 5. Empty space -> marquee select
		if (!(ev->state & GDK_SHIFT_MASK))
			selected_items_.clear();
		drag_mode_ = DRAG_MARQUEE;
		drag_start_sx_ = ev->x;
		drag_start_sy_ = ev->y;
		drag_cur_sx_ = ev->x;
		drag_cur_sy_ = ev->y;
		update_selection_buttons();
		area_.queue_draw();
		return true;
	}

	bool on_motion(GdkEventMotion* ev)
	{
		drag_cur_sx_ = ev->x;
		drag_cur_sy_ = ev->y;

		if (drag_mode_ == DRAG_MINIMAP) {
			pan_from_minimap(ev->x, ev->y);
			return true;
		}
		if (drag_mode_ == DRAG_PAN) {
			pan_by_screen(ev->x - drag_start_sx_, ev->y - drag_start_sy_, pan_start_x_, pan_start_y_);
			area_.queue_draw();
			return true;
		}
		if (drag_mode_ == DRAG_ZOOM) {
			const double dy = ev->y - drag_start_sy_;
			const double target = drag_zoom_start_ * std::pow(1.007, -dy);
			zoom_at_screen(target, drag_start_sx_, drag_start_sy_);
			return true;
		}
		if (drag_mode_ == DRAG_NODES) {
			const double dx = (ev->x - drag_start_sx_) / zoom_;
			const double dy = (ev->y - drag_start_sy_) / zoom_;
			const bool allow_snap = (ev->state & GDK_MOD1_MASK) == 0;
			drag_items(dx, dy, allow_snap);
			// A loose node, or one dragged with Ctrl or Alt, goes into the wire it is dropped on.
			drop_wire_idx_ = -1;
			if (drag_node_origins_.size() == 1 && std::hypot(ev->x - drag_start_sx_, ev->y - drag_start_sy_) >= 3.0) {
				const String& id = drag_node_origins_.begin()->first;
				const NodeViewItem* item = scene_.find_item(id);
				const LullabyGraphNode* node = model_.graph().find_node(id);
				if (item && node && (drag_detach_ || is_loose(id)))
					drop_wire_idx_ = hit_wire(item->x, item->y, id);
			}
			area_.queue_draw();
			return true;
		}
		if (drag_mode_ == DRAG_BACKDROP) {
			drag_backdrop((ev->x - drag_start_sx_)/zoom_, (ev->y - drag_start_sy_)/zoom_);
			area_.queue_draw();
			return true;
		}
		if (drag_mode_ == DRAG_BEND) {
			const double dx = (ev->x - drag_start_sx_) / zoom_;
			const double dy = (ev->y - drag_start_sy_) / zoom_;
			for (auto it = selected_bends_.begin(); it != selected_bends_.end(); ++it) {
				const int wi = it->first;
				const int bi = it->second;
				if (wi >= 0 && wi < static_cast<int>(scene_.wires.size()) && wi < static_cast<int>(drag_bends_.size())
				 && bi >= 0 && bi < static_cast<int>(scene_.wires[wi].bends.size()) && bi < static_cast<int>(drag_bends_[wi].size())) {
					scene_.wires[wi].bends[bi] = drag_bends_[wi][bi] + Vector(dx, dy);
				}
			}
			area_.queue_draw();
			return true;
		}
		if (drag_mode_ == DRAG_WIRE || drag_mode_ == DRAG_MARQUEE || drag_mode_ == DRAG_CUT) {
			area_.queue_draw();
			return true;
		}
		return false;
	}

	bool on_button_release(GdkEventButton* ev)
	{
		if (drag_mode_ == DRAG_PAN || drag_mode_ == DRAG_ZOOM) {
			drag_mode_ = DRAG_NONE;
			set_canvas_cursor(nullptr);
			return true;
		}
		if (drag_mode_ == DRAG_MINIMAP) {
			drag_mode_ = DRAG_NONE;
			return true;
		}
		if (drag_mode_ == DRAG_NODES) {
			std::map<String, Point> moved;
			for (size_t i = 0; i < scene_.items.size(); ++i) {
				if (drag_node_origins_.count(scene_.items[i].id))
					moved[scene_.items[i].id] = Point(scene_.items[i].x, scene_.items[i].y);
			}
			const bool dragged = std::hypot(ev->x - drag_start_sx_, ev->y - drag_start_sy_) >= 3.0;
			const int drop = drop_wire_idx_;
			drag_mode_ = DRAG_NONE;
			drag_node_origins_.clear();
			drop_wire_idx_ = -1;
			snap_guide_x_valid_ = false;
			snap_guide_y_valid_ = false;
			bool changed = false;
			if (dragged && moved.size() == 1 && drop >= 0) {
				const LullabyGraphLink link = scene_.wires[drop].orig_link;
				changed = model_.rewire_node(moved.begin()->first, moved.begin()->second, &link);
			} else if (dragged && moved.size() == 1 && drag_detach_) {
				changed = model_.rewire_node(moved.begin()->first, moved.begin()->second);
			}
			if (changed || model_.move_nodes(moved))
				refresh_scene();
			return true;
		}
		if (drag_mode_ == DRAG_BEND || drag_mode_ == DRAG_BACKDROP) {
			const bool bend = drag_mode_ == DRAG_BEND;
			const bool dragged = std::hypot(ev->x - drag_start_sx_, ev->y - drag_start_sy_) >= 3.0;
			drag_mode_ = DRAG_NONE;
			drag_node_origins_.clear();
			if (dragged && bend) {
				const Vector delta((ev->x - drag_start_sx_) / zoom_, (ev->y - drag_start_sy_) / zoom_);
				std::vector<std::pair<NodeViewWire, int> > to_nudge;
				for (auto it = selected_bends_.begin(); it != selected_bends_.end(); ++it) {
					if (it->first >= 0 && it->first < static_cast<int>(scene_.wires.size()))
						to_nudge.push_back(std::make_pair(scene_.wires[it->first], it->second));
				}
				if (!to_nudge.empty())
					model_.nudge_bends(to_nudge, delta);
			} else if (dragged) {
				const NodeViewBackdrop* bd = find_backdrop(drag_backdrop_.index);
				const Vector delta((ev->x - drag_start_sx_) / zoom_, (ev->y - drag_start_sy_) / zoom_);
				if (!drag_edge_x_ && !drag_edge_y_) {
					if (drag_backdrop_only_)
						model_.move_backdrop_only(drag_backdrop_.index, delta);
					else
						model_.move_backdrop(drag_backdrop_.index, delta);
				} else if (bd) {
					model_.edit_backdrop(bd->index, NodeViewBackdrop(*bd));
				}
			}
			drag_backdrop_only_ = false;
			refresh_scene();
			return true;
		}
		if (drag_mode_ == DRAG_CUT) {
			double ax, ay, bx, by;
			screen_to_world(drag_start_sx_, drag_start_sy_, ax, ay);
			screen_to_world(ev->x, ev->y, bx, by);
			drag_mode_ = DRAG_NONE;
			set_canvas_cursor(nullptr);
			selected_wire_idx_ = -1;
			if (model_.disconnect_wires(wires_across(ax, ay, bx, by)))
				refresh_scene();
			area_.queue_draw();
			return true;
		}

		if (drag_mode_ == DRAG_WIRE) {
			double wx, wy;
			screen_to_world(ev->x, ev->y, wx, wy);
			PortHit target;
			// The body of a group box or of a Multi-Port bar makes a new port.
			bool found = hit_port(wx, wy, target) && target.item_id != drag_port_.item_id
			          && target.is_output != drag_port_.is_output && target.kind == drag_port_.kind;
			const NodeViewItem* under = hit_item(wx, wy);
			if (!found && under && is_open_end(*under) && under->id != drag_port_.item_id
			 && under->id != (drag_port_.is_output ? "__multi_in__" : "__multi_out__")) {
				target = drag_port_;
				target.item_id = under->id;
				target.port_index = -1;
				target.is_output = !drag_port_.is_output;
				found = true;
			}
			if (std::hypot(ev->x - drag_start_sx_, ev->y - drag_start_sy_) < 3.0) {
				// A click without a drag selects the node.
				click_select(drag_port_.item_id, (ev->state & GDK_SHIFT_MASK) != 0);
				sync_studio_layer_selection(drag_port_.item_id);
				update_selection_buttons();
			} else if (found) {
				const PortHit& src_p = drag_port_.is_output ? drag_port_ : target;
				const PortHit& dst_p = drag_port_.is_output ? target : drag_port_;
				// From or to one of several selected nodes, the wire goes for all of them.
				std::vector<LullabyGraphLink> links;
				const LullabyGraphNode* dst = model_.graph().find_node(dst_p.item_id);
				if (selected_items_.size() > 1 && src_p.kind == "image" && dst && dst->type == "composite"
				 && !is_box_id(src_p.item_id) && selected_items_.count(src_p.item_id) && !selected_items_.count(dst_p.item_id)) {
					std::vector<const NodeViewItem*> sources;
					for (const String& id : selected_items_)
						if (const NodeViewItem* it = scene_.find_item(id))
							if (!is_open_end(*it))
								sources.push_back(it);
					std::sort(sources.begin(), sources.end(), [](const NodeViewItem* a, const NodeViewItem* b) { return a->x < b->x; });
					for (const NodeViewItem* it : sources)
						links.push_back(LullabyGraphLink(it->id, 0, dst_p.item_id, -1, "image"));
				} else if (selected_items_.size() > 1 && src_p.kind == "transform" && model_.graph().find_node(src_p.item_id)
				        && model_.graph().find_node(dst_p.item_id) && selected_items_.count(dst_p.item_id) && !selected_items_.count(src_p.item_id)) {
					for (const String& id : selected_items_)
						links.push_back(LullabyGraphLink(src_p.item_id, 0, id, 0, "transform"));
				}
				if (links.empty())
					connect_wire(PortHit(src_p), PortHit(dst_p), reinterpret_cast<const GdkEvent*>(ev));
				else if (model_.connect_links(links))
					refresh_scene();
			}
			drag_mode_ = DRAG_NONE;
			area_.queue_draw();
			return true;
		}

		if (drag_mode_ == DRAG_MARQUEE) {
			double wx0, wy0, wx1, wy1;
			screen_to_world(std::min(drag_start_sx_, ev->x), std::min(drag_start_sy_, ev->y), wx0, wy0);
			screen_to_world(std::max(drag_start_sx_, ev->x), std::max(drag_start_sy_, ev->y), wx1, wy1);
			for (size_t i = 0; i < scene_.items.size(); ++i) {
				const NodeViewItem& it = scene_.items[i];
				if (it.is_port_bar)
					continue;
				if (it.x >= wx0 && it.x <= wx1 && it.y >= wy0 && it.y <= wy1)
					selected_items_.insert(it.id);
			}
			drag_mode_ = DRAG_NONE;
			if (!selected_items_.empty())
				sync_studio_layer_selection(*selected_items_.begin());
			update_selection_buttons();
			area_.queue_draw();
			return true;
		}

		drag_mode_ = DRAG_NONE;
		return false;
	}

	bool on_scroll(GdkEventScroll* ev)
	{
		const bool zoom_mod = (ev->state & (GDK_CONTROL_MASK | GDK_META_MASK | GDK_MOD2_MASK)) != 0;

#ifdef __APPLE__
		// On macOS trackpads, GTK3 Quartz delivers 2-finger swipe as GDK_SCROLL_SMOOTH
		// with delta_x/delta_y already in Cocoa scrollingDelta points (~1:1 screen pixels).
		// Two-finger swipe pans 1:1 in 2D; pinch (macos_pinch) or Cmd/Ctrl+scroll zooms around pointer.
		if (ev->direction == GDK_SCROLL_SMOOTH) {
			if (std::fabs(ev->delta_x) < 1e-6 && std::fabs(ev->delta_y) < 1e-6)
				return true;
			if (zoom_mod) {
				const double dy = std::max(-24.0, std::min(24.0, ev->delta_y));
				if (std::fabs(dy) >= 1e-6)
					zoom_at_screen(zoom_ * std::pow(1.015, -dy), ev->x, ev->y);
			} else {
				const double kMacTrackpadPanScale = 1.0;
				pan_by_screen(-ev->delta_x * kMacTrackpadPanScale, -ev->delta_y * kMacTrackpadPanScale, pan_x_, pan_y_);
				area_.queue_draw();
			}
			return true;
		}
#else
		// On Windows & Linux:
		// - Touchpad 2-finger smooth scroll pans freely in 2D (Ctrl+scroll or GestureZoom pinches to zoom).
		// - Mouse wheel scrolls smoothly zoom in/out anchored at the mouse pointer.
		if (ev->direction == GDK_SCROLL_SMOOTH) {
			if (std::fabs(ev->delta_x) < 1e-6 && std::fabs(ev->delta_y) < 1e-6)
				return true;
			GdkDevice* src_dev = gdk_event_get_source_device(reinterpret_cast<const GdkEvent*>(ev));
			const bool is_touchpad = src_dev && gdk_device_get_source(src_dev) == GDK_SOURCE_TOUCHPAD;
			if (is_touchpad && !zoom_mod) {
				const double kTrackpadPanPx = 16.0;
				pan_by_screen(-ev->delta_x * kTrackpadPanPx, -ev->delta_y * kTrackpadPanPx, pan_x_, pan_y_);
				area_.queue_draw();
				return true;
			}
			const double dy = std::max(-4.0, std::min(4.0, ev->delta_y));
			if (std::fabs(dy) >= 1e-6)
				zoom_at_screen(zoom_ * std::pow(1.14, -dy), ev->x, ev->y);
			return true;
		}
#endif

		if (ev->direction == GDK_SCROLL_UP) {
			zoom_at_screen(zoom_ * 1.15, ev->x, ev->y);
			return true;
		}
		if (ev->direction == GDK_SCROLL_DOWN) {
			zoom_at_screen(zoom_ / 1.15, ev->x, ev->y);
			return true;
		}
		if (ev->direction == GDK_SCROLL_LEFT) {
			pan_by_screen(48.0, 0.0, pan_x_, pan_y_);
			area_.queue_draw();
			return true;
		}
		if (ev->direction == GDK_SCROLL_RIGHT) {
			pan_by_screen(-48.0, 0.0, pan_x_, pan_y_);
			area_.queue_draw();
			return true;
		}
		return false;
	}

	bool on_key_press(GdkEventKey* ev)
	{
		if (ev->keyval == GDK_KEY_space) {
			space_pressed_ = true;
			return true;
		}
		const bool accel = (ev->state & (GDK_CONTROL_MASK | GDK_META_MASK)) != 0;
		const bool shift = (ev->state & GDK_SHIFT_MASK) != 0;

		const guint lower = gdk_keyval_to_lower(ev->keyval);

		if (accel && lower == GDK_KEY_f) {
			search_entry_.grab_focus();
			search_entry_.select_region(0, -1);
			return true;
		}
		if (ev->keyval == GDK_KEY_F2) {
			if (selected_backdrop_ >= 0)
				action_edit_backdrop(selected_backdrop_);
			else if (is_box_id(selected_node_id()))
				action_rename_group(selected_node_id().substr(8));
			else
				action_rename_node(selected_node_id());
			return true;
		}
		if (!accel && lower == GDK_KEY_f) {
			if (shift)
				fit_selection_or_all();
			else
				fit_view();
			return true;
		}
		if (!accel && lower == GDK_KEY_o) {
			center_on_selection();
			return true;
		}
		if (!accel && (ev->keyval == GDK_KEY_1 || ev->keyval == GDK_KEY_KP_1 || ev->keyval == GDK_KEY_exclam)) {
			if (shift || ev->keyval == GDK_KEY_exclam)
				reset_pan();
			else
				reset_zoom_100();
			return true;
		}
		if (!accel && shift && lower == GDK_KEY_r) {
			reset_view();
			return true;
		}
		if (!accel && (ev->keyval == GDK_KEY_plus || ev->keyval == GDK_KEY_equal || ev->keyval == GDK_KEY_KP_Add)) {
			zoom_in();
			return true;
		}
		if (!accel && (ev->keyval == GDK_KEY_minus || ev->keyval == GDK_KEY_KP_Subtract)) {
			zoom_out();
			return true;
		}
		if (ev->keyval == GDK_KEY_Return || ev->keyval == GDK_KEY_KP_Enter) {
			double wx, wy;
			screen_to_world(area_.get_allocated_width() * 0.5, area_.get_allocated_height() * 0.5, wx, wy);
			open_quick_insert(wx, wy, btn_add_node_);
			return true;
		}
		if (accel && shift) {
			switch (lower) {
			case GDK_KEY_v: action_paste_special(); return true;
			case GDK_KEY_p: action_parent_peg(true); return true;
			case GDK_KEY_g: action_group_with_composite(); return true;
			case GDK_KEY_u: action_ungroup_selected(); return true;
			case GDK_KEY_d: copy_items(selected_ids(), NodeViewModel::COPY_DUPLICATE); return true;
			default: break;
			}
		}
		if (accel && !shift) {
			switch (lower) {
			case GDK_KEY_x: action_cut(); return true;
			case GDK_KEY_c: action_copy(); return true;
			case GDK_KEY_v: action_paste(); return true;
			case GDK_KEY_d: // Harmony: Ctrl+D renames, Ctrl+Shift+D duplicates
				if (selected_backdrop_ >= 0)
					action_edit_backdrop(selected_backdrop_);
				else if (is_box_id(selected_node_id()))
					action_rename_group(selected_node_id().substr(8));
				else
					action_rename_node(selected_node_id());
				return true;
			case GDK_KEY_r: { // Harmony: Ctrl+R adds a drawing
				double wx, wy;
				screen_to_world(area_.get_allocated_width() * 0.5, area_.get_allocated_height() * 0.5, wx, wy);
				action_open_add_drawing_popover(wx, wy);
				return true;
			}
			case GDK_KEY_m: copy_items(selected_ids(), NodeViewModel::COPY_MIRROR); return true;
			case GDK_KEY_h: action_composite(); return true;
			case GDK_KEY_p: action_parent_peg(false); return true;
			case GDK_KEY_g: action_group_selected(); return true;
			case GDK_KEY_b: {
				double wx, wy;
				screen_to_world(area_.get_allocated_width()*0.5 - 100.0, area_.get_allocated_height()*0.5, wx, wy);
				action_add_backdrop(wx, wy);
				return true;
			}
			default: break;
			}
		}
		if (ev->keyval == GDK_KEY_Escape) {
			bool handled = false;
			if (cut_mode_) {
				cut_mode_ = false;
				set_canvas_cursor(nullptr);
				handled = true;
			}
			if (has_pending_port_ || has_clicked_port_) {
				has_pending_port_ = false;
				has_clicked_port_ = false;
				area_.queue_draw();
				handled = true;
			}
			if (handled)
				return true;
		}
		if (!accel && !shift) {
			// Configurable Cable Cutter shortcut key (default 'k')
			const String cutter_key = to_lower_ascii(synfigapp::Main::settings().get_value("nodeview.cable_cutter_key", "k"));
			if (cutter_key.size() == 1 && lower == static_cast<guint>(static_cast<unsigned char>(cutter_key[0]))) {
				cut_mode_ = !cut_mode_;
				set_canvas_cursor(cut_mode_ ? "crosshair" : nullptr);
				return true;
			}
		}
		if (!accel && lower == GDK_KEY_j) {
			action_quick_joint();
			return true;
		}
		if (!accel && lower == GDK_KEY_a) {
			if (model_.set_nodes_enabled(selected_ids(), true))
				refresh_scene();
			return true;
		}
		if (!accel && lower == GDK_KEY_d) {
			if (model_.set_nodes_enabled(selected_ids(), false))
				refresh_scene();
			return true;
		}
		if (!accel && lower == GDK_KEY_t) {
			action_toggle_selected_thumbs();
			return true;
		}
		// Arrow keys: nudge selected cable waypoints (bends) or selected nodes
		if (!accel && (ev->keyval == GDK_KEY_Left || ev->keyval == GDK_KEY_Right
		            || ev->keyval == GDK_KEY_Up   || ev->keyval == GDK_KEY_Down)) {
			const double step = shift ? 20.0 : 4.0;
			const Vector delta(
				ev->keyval == GDK_KEY_Left ? -step : (ev->keyval == GDK_KEY_Right ? step : 0.0),
				ev->keyval == GDK_KEY_Up   ? -step : (ev->keyval == GDK_KEY_Down  ? step : 0.0) );
			if (!selected_bends_.empty()) {
				std::vector<std::pair<NodeViewWire, int> > to_nudge;
				for (auto it = selected_bends_.begin(); it != selected_bends_.end(); ++it) {
					if (it->first >= 0 && it->first < static_cast<int>(scene_.wires.size()))
						to_nudge.push_back(std::make_pair(scene_.wires[it->first], it->second));
				}
				if (model_.nudge_bends(to_nudge, delta))
					refresh_scene();
				return true;
			}
			if (!selected_items_.empty()) {
				std::map<String, Point> places;
				for (auto it = selected_items_.begin(); it != selected_items_.end(); ++it) {
					if (const NodeViewItem* item = scene_.find_item(*it)) {
						if (!item->is_port_bar)
							places[item->id] = Point(item->x, item->y) + delta;
					}
				}
				if (model_.move_nodes(places))
					refresh_scene();
				return true;
			}
		}
		if (ev->keyval == GDK_KEY_Delete) {
			action_delete_selected();
			return true;
		}
		if (ev->keyval == GDK_KEY_BackSpace) {
			if (!selected_items_.empty() || selected_wire_idx_ >= 0 || selected_backdrop_ >= 0) {
				action_delete_selected();
			} else if (model_.exit_group()) {
				refresh_scene();
				fit_view();
			}
			return true;
		}
		return false;
	}

	bool on_key_release(GdkEventKey* ev)
	{
		if (ev->keyval == GDK_KEY_space) {
			space_pressed_ = false;
			return true;
		}
		return false;
	}

public:
	explicit NodeViewPanelWidget(etl::loose_handle<CanvasView> cv):
		Gtk::Box(Gtk::ORIENTATION_VERTICAL, 0),
		canvas_view_(cv),
		model_(cv ? etl::loose_handle<CanvasInterface>(cv->canvas_interface()) : etl::loose_handle<CanvasInterface>()),
		updating_layer_combo_(false),
		toolbar_(Gtk::ORIENTATION_HORIZONTAL, 3),
		btn_library_(_("Library")),
		btn_add_node_("+"),
		btn_zoom_100_("100%"),
		btn_fit_(_("Fit")),
		btn_actions_(),
		actions_box_(Gtk::ORIENTATION_VERTICAL, 3),
		btn_new_graph_(_("+ New Graph")),
		btn_add_drawing_dlg_(_("Add Drawing Layer...")),
		btn_from_stack_(_("Stack → Nodes")),
		btn_to_stack_(_("Nodes → Stack")),
		btn_group_(_("Group Selected (Ctrl+G)")),
		btn_group_comp_(_("Group With Composite (Ctrl+Shift+G)")),
		btn_ungroup_(_("Ungroup (Ctrl+Shift+U)")),
		btn_auto_layout_(_("Auto Layout")),
		btn_order_dlg_(_("Order Node View...")),
		btn_set_many_(_("Set Properties for Many...")),
		btn_thumb_settings_(_("Thumbnail Settings...")),
		chk_default_passthrough_(_("Default Pass-Through Composite")),
		chk_auto_rename_(_("Auto-rename Elements")),
		chk_snap_align_(_("Snap to Align Nodes")),
		chk_navigator_(_("Show Navigator")),
		content_box_(Gtk::ORIENTATION_HORIZONTAL, 0),
		library_box_(Gtk::ORIENTATION_VERTICAL, 4),
		library_cat_btns_(Gtk::ORIENTATION_HORIZONTAL, 2),
		btn_cat_add_("+"),
		btn_cat_rename_("✎"),
		btn_cat_remove_("−"),
		cat_popover_(),
		cat_ok_btn_(_("Save")),
		order_popover_(),
		order_apply_btn_(_("Apply Layout")),
		thumb_popover_(),
		thumb_show_sel_btn_(_("Show/Hide Selected (T)")),
		thumb_hide_all_btn_(_("Hide All Thumbnails")),
		add_drawing_popover_(),
		add_drw_extend_(_("Extend Exposure")),
		add_drw_peg_(_("Add Parent Peg")),
		add_drw_ok_(_("Add Drawing")),
		set_many_popover_(),
		many_color_chk_(_("Apply Color:")),
		many_color_default_chk_(_("Reset to Default Color")),
		many_opacity_chk_(_("Apply Opacity:")),
		many_z_chk_(_("Apply Z Depth:")),
		many_apply_btn_(_("Apply to Selected")),
		note_popover_(),
		note_save_btn_(_("Save Note")),
		cov_popover_(),
		cov_apply_btn_(_("Apply Overrides")),
		matte_popover_(),
		matte_add_btn_(_("Add Matte Point")),
		matte_move_btn_(_("Move / Keyframe Point")),
		matte_rem_btn_(_("Remove Matte Point")),
		matte_feather_btn_(_("Apply Inner/Outer Feather")),
		drw_props_popover_(),
		drw_fliph_chk_(_("Flip Horizontal")),
		drw_flipv_chk_(_("Flip Vertical")),
		drw_props_apply_btn_(_("Apply Drawing Properties")),
		crumb_bar_(Gtk::ORIENTATION_HORIZONTAL, 4),
		btn_up_("↑"),
		crumb_buttons_box_(Gtk::ORIENTATION_HORIZONTAL, 2),
		search_hit_idx_(-1),
		insert_box_(Gtk::ORIENTATION_VERTICAL, 4),
		pending_insert_wx_(0.0),
		pending_insert_wy_(0.0),
		pinch_start_zoom_(1.0),
		pan_x_(0.0),
		pan_y_(0.0),
		zoom_(1.0),
		first_fit_done_(false),
		selected_wire_idx_(-1),
		drag_mode_(DRAG_NONE),
		drag_start_sx_(0.0),
		drag_start_sy_(0.0),
		drag_cur_sx_(0.0),
		drag_cur_sy_(0.0),
		pan_start_x_(0.0),
		pan_start_y_(0.0),
		drag_zoom_start_(1.0),
		space_pressed_(false),
		active_menu_(nullptr),
		ps_keep_keys_(_("Keep Keyframes / Animation")),
		ps_apply_btn_(_("Paste Special"))
	{
		// gtkmm 3.24's Popover(relative_to) leaves the C++ side without its own reference, so it
		// dangles once the widget leaves the window: relate it after construction instead
		paste_special_popover_.set_relative_to(area_);
		// Read persisted T8.4 preferences
		snap_align_enabled_ = synfigapp::Main::settings().get_value("nodeview.snap_to_align", true);
		navigator_visible_  = synfigapp::Main::settings().get_value("nodeview.navigator_visible", true);
		navigator_corner_   = synfigapp::Main::settings().get_value("nodeview.navigator_corner", 1);
		thumb_size_idx_     = synfigapp::Main::settings().get_value("nodeview.thumb_size", 0);
		thumb_res_idx_      = synfigapp::Main::settings().get_value("nodeview.thumb_res", 1);
		thumb_bg_idx_       = synfigapp::Main::settings().get_value("nodeview.thumb_bg", 0);

		cat_popover_.set_relative_to(btn_cat_add_);
		order_popover_.set_relative_to(area_);
		thumb_popover_.set_relative_to(area_);
		add_drawing_popover_.set_relative_to(area_);
		set_many_popover_.set_relative_to(area_);
		note_popover_.set_relative_to(area_);
		cov_popover_.set_relative_to(area_);
		matte_popover_.set_relative_to(area_);
		drw_props_popover_.set_relative_to(area_);

		// Custom Category inline popover
		{
			auto* cbox = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 4));
			cbox->set_border_width(6);
			cat_entry_.set_placeholder_text(_("Category name"));
			cat_entry_.set_width_chars(16);
			auto commit_cat = [this]() {
				String name = cat_entry_.get_text();
				name.erase(std::remove(name.begin(), name.end(), ';'), name.end());
				name.erase(std::remove(name.begin(), name.end(), '='), name.end());
				if (name.empty())
					return;
				std::map<String, std::vector<String> > cats = read_custom_categories();
				if (cat_popover_rename_ && active_lib_cat_.compare(0, 7, "custom:") == 0) {
					const String old_name = active_lib_cat_.substr(7);
					if (old_name != name && cats.count(old_name)) {
						cats[name] = cats[old_name];
						cats.erase(old_name);
					}
				} else {
					if (!cats.count(name))
						cats[name] = std::vector<String>();
				}
				write_custom_categories(cats);
				active_lib_cat_ = "custom:" + name;
				cat_popover_.popdown();
				rebuild_library_categories();
				populate_library_list();
			};
			cat_entry_.signal_activate().connect(commit_cat);
			cat_ok_btn_.signal_clicked().connect(commit_cat);
			cbox->pack_start(cat_entry_, true, true, 0);
			cbox->pack_start(cat_ok_btn_, false, false, 0);
			cbox->show_all();
			cat_popover_.add(*cbox);
		}

		// Order Node View (Up / Down / Arc) popover
		{
			order_dir_combo_.append("down", _("Down (Top → Bottom)"));
			order_dir_combo_.append("up", _("Up (Bottom → Top)"));
			order_dir_combo_.set_active_id("down");
			order_arc_spin_.set_range(-1.0, 1.0);
			order_arc_spin_.set_increments(0.1, 0.25);
			order_arc_spin_.set_digits(2);
			order_arc_spin_.set_value(0.0);
			order_h_spin_.set_range(60.0, 320.0);
			order_h_spin_.set_increments(10.0, 40.0);
			order_h_spin_.set_value(140.0);
			order_v_spin_.set_range(44.0, 220.0);
			order_v_spin_.set_increments(8.0, 24.0);
			order_v_spin_.set_value(84.0);
			order_apply_btn_.signal_clicked().connect([this]() {
				const bool up = (order_dir_combo_.get_active_id() == "up");
				const Real arc = order_arc_spin_.get_value();
				const Real hs = order_h_spin_.get_value();
				const Real vs = order_v_spin_.get_value();
				order_popover_.popdown();
				if (model_.order_nodes_layout(up, arc, hs, vs)) {
					refresh_scene();
					fit_view();
				}
			});
			auto* g = Gtk::manage(new Gtk::Grid());
			g->set_border_width(8);
			g->set_row_spacing(6);
			g->set_column_spacing(6);
			g->attach(*Gtk::manage(new Gtk::Label(_("Direction:"), Gtk::ALIGN_START)), 0, 0, 1, 1);
			g->attach(order_dir_combo_, 1, 0, 1, 1);
			g->attach(*Gtk::manage(new Gtk::Label(_("Arc Curvature:"), Gtk::ALIGN_START)), 0, 1, 1, 1);
			g->attach(order_arc_spin_, 1, 1, 1, 1);
			g->attach(*Gtk::manage(new Gtk::Label(_("Horizontal Spacing:"), Gtk::ALIGN_START)), 0, 2, 1, 1);
			g->attach(order_h_spin_, 1, 2, 1, 1);
			g->attach(*Gtk::manage(new Gtk::Label(_("Vertical Spacing:"), Gtk::ALIGN_START)), 0, 3, 1, 1);
			g->attach(order_v_spin_, 1, 3, 1, 1);
			g->attach(order_apply_btn_, 0, 4, 2, 1);
			g->show_all();
			order_popover_.add(*g);
		}

		// Thumbnail Settings popover (Size, Resolution, Background)
		{
			thumb_size_combo_.append("0", _("Small"));
			thumb_size_combo_.append("1", _("Medium"));
			thumb_size_combo_.append("2", _("Large"));
			thumb_size_combo_.set_active_id(std::to_string(thumb_size_idx_));
			thumb_res_combo_.append("0", _("Low (1x)"));
			thumb_res_combo_.append("1", _("Medium (2x)"));
			thumb_res_combo_.append("2", _("High (3x)"));
			thumb_res_combo_.set_active_id(std::to_string(thumb_res_idx_));
			thumb_bg_combo_.append("0", _("Checkerboard"));
			thumb_bg_combo_.append("1", _("Dark"));
			thumb_bg_combo_.append("2", _("Light"));
			thumb_bg_combo_.set_active_id(std::to_string(thumb_bg_idx_));

			auto on_thumb_opt = [this]() {
				thumb_size_idx_ = std::atoi(thumb_size_combo_.get_active_id().c_str());
				thumb_res_idx_  = std::atoi(thumb_res_combo_.get_active_id().c_str());
				thumb_bg_idx_   = std::atoi(thumb_bg_combo_.get_active_id().c_str());
				synfigapp::Main::settings().set_value("nodeview.thumb_size", thumb_size_idx_);
				synfigapp::Main::settings().set_value("nodeview.thumb_res", thumb_res_idx_);
				synfigapp::Main::settings().set_value("nodeview.thumb_bg", thumb_bg_idx_);
				thumbs_.clear();
				refresh_scene();
			};
			thumb_size_combo_.signal_changed().connect(on_thumb_opt);
			thumb_res_combo_.signal_changed().connect(on_thumb_opt);
			thumb_bg_combo_.signal_changed().connect(on_thumb_opt);
			thumb_show_sel_btn_.signal_clicked().connect([this]() {
				thumb_popover_.popdown();
				action_toggle_selected_thumbs();
			});
			thumb_hide_all_btn_.signal_clicked().connect([this]() {
				thumb_popover_.popdown();
				action_hide_all_thumbs();
			});
			auto* g = Gtk::manage(new Gtk::Grid());
			g->set_border_width(8);
			g->set_row_spacing(6);
			g->set_column_spacing(6);
			g->attach(*Gtk::manage(new Gtk::Label(_("Size:"), Gtk::ALIGN_START)), 0, 0, 1, 1);
			g->attach(thumb_size_combo_, 1, 0, 1, 1);
			g->attach(*Gtk::manage(new Gtk::Label(_("Resolution:"), Gtk::ALIGN_START)), 0, 1, 1, 1);
			g->attach(thumb_res_combo_, 1, 1, 1, 1);
			g->attach(*Gtk::manage(new Gtk::Label(_("Background:"), Gtk::ALIGN_START)), 0, 2, 1, 1);
			g->attach(thumb_bg_combo_, 1, 2, 1, 1);
			g->attach(thumb_show_sel_btn_, 0, 3, 2, 1);
			g->attach(thumb_hide_all_btn_, 0, 4, 2, 1);
			g->show_all();
			thumb_popover_.add(*g);
		}

		// Add Drawing Layer popover
		{
			add_drw_name_.set_text("Drawing");
			add_drw_type_.append("vector", _("Vector (4 Art Layers)"));
			add_drw_type_.append("bitmap", _("Bitmap (Raster)"));
			add_drw_type_.set_active_id("vector");
			add_drw_extend_.set_active(true);
			add_drw_peg_.set_active(false);
			auto commit_drw = [this]() {
				if (!model_.get_active_layer() && !create_graph())
					return;
				const String name = add_drw_name_.get_text();
				const bool bitmap = (add_drw_type_.get_active_id() == "bitmap");
				const bool extend = add_drw_extend_.get_active();
				const bool peg = add_drw_peg_.get_active();
				add_drawing_popover_.popdown();
				const String id = model_.add_drawing_node_ex(name, bitmap, extend, peg, pending_insert_wx_, pending_insert_wy_);
				select_new_node(id);
			};
			add_drw_name_.signal_activate().connect(commit_drw);
			add_drw_ok_.signal_clicked().connect(commit_drw);
			auto* g = Gtk::manage(new Gtk::Grid());
			g->set_border_width(8);
			g->set_row_spacing(6);
			g->set_column_spacing(6);
			g->attach(*Gtk::manage(new Gtk::Label(_("Name:"), Gtk::ALIGN_START)), 0, 0, 1, 1);
			g->attach(add_drw_name_, 1, 0, 1, 1);
			g->attach(*Gtk::manage(new Gtk::Label(_("Art Type:"), Gtk::ALIGN_START)), 0, 1, 1, 1);
			g->attach(add_drw_type_, 1, 1, 1, 1);
			g->attach(add_drw_extend_, 0, 2, 2, 1);
			g->attach(add_drw_peg_, 0, 3, 2, 1);
			g->attach(add_drw_ok_, 0, 4, 2, 1);
			g->show_all();
			add_drawing_popover_.add(*g);
		}

		// Set Properties for Many Layers popover
		{
			many_enabled_combo_.append("keep", _("Unchanged"));
			many_enabled_combo_.append("on", _("Enable"));
			many_enabled_combo_.append("off", _("Disable"));
			many_enabled_combo_.set_active_id("keep");
			many_comp_combo_.append("keep", _("Unchanged"));
			many_comp_combo_.append("passthrough", _("Pass-Through"));
			many_comp_combo_.append("bitmap", _("As Bitmap"));
			many_comp_combo_.append("seamless_bitmap", _("As Seamless Bitmap"));
			many_comp_combo_.set_active_id("keep");
			many_opacity_spin_.set_range(0.0, 1.0);
			many_opacity_spin_.set_increments(0.05, 0.2);
			many_opacity_spin_.set_digits(2);
			many_opacity_spin_.set_value(1.0);
			many_z_spin_.set_range(-1000.0, 1000.0);
			many_z_spin_.set_increments(0.1, 1.0);
			many_z_spin_.set_digits(2);
			many_z_spin_.set_value(0.0);
			many_apply_btn_.signal_clicked().connect([this]() {
				const String en_id = many_enabled_combo_.get_active_id();
				const int en_state = (en_id == "on") ? 1 : ((en_id == "off") ? 0 : -1);
				const String cm_id = many_comp_combo_.get_active_id();
				const String comp_mode = (cm_id == "keep") ? String() : cm_id;
				String color;
				if (many_color_default_chk_.get_active())
					color = "default";
				else if (many_color_chk_.get_active())
					color = rgba_to_hex(many_color_btn_.get_rgba());
				const bool do_op = many_opacity_chk_.get_active();
				const Real op = many_opacity_spin_.get_value();
				const bool do_z = many_z_chk_.get_active();
				const Real zv = many_z_spin_.get_value();
				set_many_popover_.popdown();
				if (model_.set_properties_for_many(selected_ids(), en_state, comp_mode, color, do_op, op, do_z, zv))
					refresh_scene();
			});
			auto* g = Gtk::manage(new Gtk::Grid());
			g->set_border_width(8);
			g->set_row_spacing(6);
			g->set_column_spacing(6);
			g->attach(*Gtk::manage(new Gtk::Label(_("State:"), Gtk::ALIGN_START)), 0, 0, 1, 1);
			g->attach(many_enabled_combo_, 1, 0, 1, 1);
			g->attach(*Gtk::manage(new Gtk::Label(_("Composite Mode:"), Gtk::ALIGN_START)), 0, 1, 1, 1);
			g->attach(many_comp_combo_, 1, 1, 1, 1);
			g->attach(many_color_chk_, 0, 2, 1, 1);
			g->attach(many_color_btn_, 1, 2, 1, 1);
			g->attach(many_color_default_chk_, 0, 3, 2, 1);
			g->attach(many_opacity_chk_, 0, 4, 1, 1);
			g->attach(many_opacity_spin_, 1, 4, 1, 1);
			g->attach(many_z_chk_, 0, 5, 1, 1);
			g->attach(many_z_spin_, 1, 5, 1, 1);
			g->attach(many_apply_btn_, 0, 6, 2, 1);
			g->show_all();
			set_many_popover_.add(*g);
		}

		// Sticky Note inline editor popover
		{
			note_text_view_.set_wrap_mode(Gtk::WRAP_WORD);
			note_text_view_.set_size_request(210, 96);
			auto* nscroll = Gtk::manage(new Gtk::ScrolledWindow());
			nscroll->set_policy(Gtk::POLICY_AUTOMATIC, Gtk::POLICY_AUTOMATIC);
			nscroll->add(note_text_view_);
			note_save_btn_.signal_clicked().connect([this]() {
				const String txt = note_text_view_.get_buffer()->get_text();
				note_popover_.popdown();
				if (!editing_note_id_.empty() && model_.set_note_text(editing_note_id_, txt))
					refresh_scene();
			});
			auto* nbox = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 6));
			nbox->set_border_width(8);
			nbox->pack_start(*nscroll, true, true, 0);
			nbox->pack_start(note_save_btn_, false, false, 0);
			nbox->show_all();
			note_popover_.add(*nbox);
		}

		// T6.6 Colour-Override / Colour Fade Editor popover
		{
			cov_indiv_entry_.set_placeholder_text("#FF0000:#00FF00;#0000FF:#FFFF0080");
			cov_indiv_entry_.set_width_chars(28);
			cov_pal_entry_.set_placeholder_text("skin_base:skin_night");
			cov_pal_entry_.set_width_chars(28);
			cov_mode_combo_.append("0", _("New RGBA"));
			cov_mode_combo_.append("1", _("New RGB Only"));
			cov_mode_combo_.append("2", _("New Alpha Only"));
			cov_mode_combo_.append("3", _("Render Selected Only"));
			cov_mode_combo_.append("4", _("Colour Not Visible"));
			cov_mode_combo_.set_active_id("0");
			cov_fade_spin_.set_range(0.0, 1.0);
			cov_fade_spin_.set_increments(0.05, 0.25);
			cov_fade_spin_.set_digits(2);
			cov_fade_spin_.set_value(1.0);
			cov_apply_btn_.signal_clicked().connect([this]() {
				const int mode = std::atoi(cov_mode_combo_.get_active_id().c_str());
				const Real fade = cov_fade_spin_.get_value();
				cov_popover_.popdown();
				if (!editing_cov_id_.empty()
				 && model_.set_colour_overrides(editing_cov_id_, cov_indiv_entry_.get_text(), cov_pal_entry_.get_text(), mode, fade))
					refresh_scene();
			});
			auto* g = Gtk::manage(new Gtk::Grid());
			g->set_border_width(8);
			g->set_row_spacing(6);
			g->set_column_spacing(6);
			g->attach(*Gtk::manage(new Gtk::Label(_("Individual Overrides:"), Gtk::ALIGN_START)), 0, 0, 1, 1);
			g->attach(cov_indiv_entry_, 1, 0, 1, 1);
			g->attach(*Gtk::manage(new Gtk::Label(_("Palette Overrides:"), Gtk::ALIGN_START)), 0, 1, 1, 1);
			g->attach(cov_pal_entry_, 1, 1, 1, 1);
			g->attach(*Gtk::manage(new Gtk::Label(_("Override Mode:"), Gtk::ALIGN_START)), 0, 2, 1, 1);
			g->attach(cov_mode_combo_, 1, 2, 1, 1);
			g->attach(*Gtk::manage(new Gtk::Label(_("Fade (0..1):"), Gtk::ALIGN_START)), 0, 3, 1, 1);
			g->attach(cov_fade_spin_, 1, 3, 1, 1);
			g->attach(cov_apply_btn_, 0, 4, 2, 1);
			g->show_all();
			cov_popover_.add(*g);
		}

		// T6.6 Animated Matte (Define Matte Point / Add / Remove / Feathered Output) popover
		{
			matte_idx_spin_.set_range(0, 128);
			matte_idx_spin_.set_increments(1, 5);
			matte_x_spin_.set_range(-20.0, 20.0);
			matte_x_spin_.set_increments(0.1, 0.5);
			matte_x_spin_.set_digits(2);
			matte_y_spin_.set_range(-20.0, 20.0);
			matte_y_spin_.set_increments(0.1, 0.5);
			matte_y_spin_.set_digits(2);
			matte_vf_spin_.set_range(0.0, 5.0);
			matte_vf_spin_.set_increments(0.05, 0.25);
			matte_vf_spin_.set_digits(2);
			matte_frame_spin_.set_range(-1.0, 10000.0);
			matte_frame_spin_.set_increments(1.0, 10.0);
			matte_frame_spin_.set_value(-1.0);
			matte_fin_spin_.set_range(0.0, 5.0);
			matte_fin_spin_.set_increments(0.05, 0.25);
			matte_fin_spin_.set_digits(2);
			matte_fout_spin_.set_range(0.0, 5.0);
			matte_fout_spin_.set_increments(0.05, 0.25);
			matte_fout_spin_.set_digits(2);
			matte_fout_spin_.set_value(0.15);

			matte_add_btn_.signal_clicked().connect([this]() {
				if (!editing_matte_id_.empty()
				 && model_.add_matte_point(editing_matte_id_, matte_x_spin_.get_value(), matte_y_spin_.get_value(), matte_vf_spin_.get_value()))
					refresh_scene();
			});
			matte_move_btn_.signal_clicked().connect([this]() {
				if (!editing_matte_id_.empty()
				 && model_.move_matte_point(editing_matte_id_, matte_idx_spin_.get_value_as_int(),
				                            matte_x_spin_.get_value(), matte_y_spin_.get_value(),
				                            matte_vf_spin_.get_value(), matte_frame_spin_.get_value()))
					refresh_scene();
			});
			matte_rem_btn_.signal_clicked().connect([this]() {
				if (!editing_matte_id_.empty()
				 && model_.remove_matte_point(editing_matte_id_, matte_idx_spin_.get_value_as_int()))
					refresh_scene();
			});
			matte_feather_btn_.signal_clicked().connect([this]() {
				if (!editing_matte_id_.empty()
				 && model_.set_matte_feather(editing_matte_id_, matte_fin_spin_.get_value(), matte_fout_spin_.get_value()))
					refresh_scene();
			});

			auto* g = Gtk::manage(new Gtk::Grid());
			g->set_border_width(8);
			g->set_row_spacing(6);
			g->set_column_spacing(6);
			g->attach(*Gtk::manage(new Gtk::Label(_("Point Index:"), Gtk::ALIGN_START)), 0, 0, 1, 1);
			g->attach(matte_idx_spin_, 1, 0, 1, 1);
			g->attach(*Gtk::manage(new Gtk::Label(_("X / Y:"), Gtk::ALIGN_START)), 0, 1, 1, 1);
			auto* xy = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 4));
			xy->pack_start(matte_x_spin_, true, true, 0);
			xy->pack_start(matte_y_spin_, true, true, 0);
			g->attach(*xy, 1, 1, 1, 1);
			g->attach(*Gtk::manage(new Gtk::Label(_("Point Feather:"), Gtk::ALIGN_START)), 0, 2, 1, 1);
			g->attach(matte_vf_spin_, 1, 2, 1, 1);
			g->attach(*Gtk::manage(new Gtk::Label(_("Keyframe (-1=none):"), Gtk::ALIGN_START)), 0, 3, 1, 1);
			g->attach(matte_frame_spin_, 1, 3, 1, 1);
			g->attach(matte_add_btn_, 0, 4, 1, 1);
			g->attach(matte_move_btn_, 1, 4, 1, 1);
			g->attach(matte_rem_btn_, 0, 5, 2, 1);
			g->attach(*Gtk::manage(new Gtk::Label(_("Inner / Outer Feather:"), Gtk::ALIGN_START)), 0, 6, 1, 1);
			auto* fio = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 4));
			fio->pack_start(matte_fin_spin_, true, true, 0);
			fio->pack_start(matte_fout_spin_, true, true, 0);
			g->attach(*fio, 1, 6, 1, 1);
			g->attach(matte_feather_btn_, 0, 7, 2, 1);
			g->show_all();
			matte_popover_.add(*g);
		}

		// T6.6 Drawing Render Properties popover
		{
			drw_turn_combo_.append("0",   _("None (0°)"));
			drw_turn_combo_.append("90",  _("90° CW"));
			drw_turn_combo_.append("180", _("180°"));
			drw_turn_combo_.append("270", _("90° CCW"));
			drw_turn_combo_.set_active_id("0");
			drw_aa_qual_combo_.append("0", _("Low (Aliased)"));
			drw_aa_qual_combo_.append("1", _("Medium Low"));
			drw_aa_qual_combo_.append("2", _("Medium"));
			drw_aa_qual_combo_.append("3", _("High"));
			drw_aa_qual_combo_.set_active_id("2");
			drw_aa_exp_spin_.set_range(0.1, 10.0);
			drw_aa_exp_spin_.set_increments(0.1, 0.5);
			drw_aa_exp_spin_.set_digits(2);
			drw_aa_exp_spin_.set_value(1.0);
			drw_tex_filter_combo_.append("0", _("Bilinear"));
			drw_tex_filter_combo_.append("1", _("Nearest"));
			drw_tex_filter_combo_.append("2", _("Nearest Filtered"));
			drw_tex_filter_combo_.set_active_id("0");
			drw_props_apply_btn_.signal_clicked().connect([this]() {
				const int turn = std::atoi(drw_turn_combo_.get_active_id().c_str());
				const int aaq = std::atoi(drw_aa_qual_combo_.get_active_id().c_str());
				const int tf = std::atoi(drw_tex_filter_combo_.get_active_id().c_str());
				drw_props_popover_.popdown();
				if (!editing_drw_id_.empty()
				 && model_.set_drawing_render_props(editing_drw_id_, turn,
				                                    drw_fliph_chk_.get_active(), drw_flipv_chk_.get_active(),
				                                    aaq, drw_aa_exp_spin_.get_value(), tf))
					refresh_scene();
			});
			auto* g = Gtk::manage(new Gtk::Grid());
			g->set_border_width(8);
			g->set_row_spacing(6);
			g->set_column_spacing(6);
			g->attach(*Gtk::manage(new Gtk::Label(_("Turn Before Alignment:"), Gtk::ALIGN_START)), 0, 0, 1, 1);
			g->attach(drw_turn_combo_, 1, 0, 1, 1);
			g->attach(drw_fliph_chk_, 0, 1, 1, 1);
			g->attach(drw_flipv_chk_, 1, 1, 1, 1);
			g->attach(*Gtk::manage(new Gtk::Label(_("Antialiasing Quality:"), Gtk::ALIGN_START)), 0, 2, 1, 1);
			g->attach(drw_aa_qual_combo_, 1, 2, 1, 1);
			g->attach(*Gtk::manage(new Gtk::Label(_("Antialiasing Exponent:"), Gtk::ALIGN_START)), 0, 3, 1, 1);
			g->attach(drw_aa_exp_spin_, 1, 3, 1, 1);
			g->attach(*Gtk::manage(new Gtk::Label(_("Texture Filter:"), Gtk::ALIGN_START)), 0, 4, 1, 1);
			g->attach(drw_tex_filter_combo_, 1, 4, 1, 1);
			g->attach(drw_props_apply_btn_, 0, 5, 2, 1);
			g->show_all();
			drw_props_popover_.add(*g);
		}

		// Paste Special popover (Create New Columns / Clone / Mirror)
		ps_mode_combo_.append("dup", _("Create New Columns (Independent Drawings & Timing)"));
		ps_mode_combo_.append("clone", _("Reuse Drawings (Clone)"));
		ps_mode_combo_.append("mirror", _("Duplicate Mirrored"));
		ps_mode_combo_.set_active_id("dup");
		ps_keep_keys_.set_active(true);
		ps_apply_btn_.signal_clicked().connect([this]() {
			const String id = ps_mode_combo_.get_active_id();
			NodeViewModel::CopyMode mode = NodeViewModel::COPY_DUPLICATE;
			if (id == "clone") mode = NodeViewModel::COPY_CLONE;
			else if (id == "mirror") mode = NodeViewModel::COPY_MIRROR;
			const bool keep_keys = ps_keep_keys_.get_active();
			paste_special_popover_.popdown();
			const std::vector<String> created = model_.paste_special_items(copied_items_, mode, keep_keys);
			if (!created.empty()) {
				selected_items_ = std::set<String>(created.begin(), created.end());
				selected_wire_idx_ = -1;
				refresh_scene();
				fit_view();
				area_.grab_focus();
			}
		});
		auto* ps_grid = Gtk::manage(new Gtk::Grid());
		ps_grid->set_border_width(8);
		ps_grid->set_row_spacing(6);
		ps_grid->set_column_spacing(6);
		ps_grid->attach(*Gtk::manage(new Gtk::Label(_("Paste Mode:"), Gtk::ALIGN_START)), 0, 0, 1, 1);
		ps_grid->attach(ps_mode_combo_, 1, 0, 1, 1);
		ps_grid->attach(ps_keep_keys_, 0, 1, 2, 1);
		ps_grid->attach(ps_apply_btn_, 0, 2, 2, 1);
		ps_grid->show_all();
		paste_special_popover_.add(*ps_grid);
		// Compact Toolbar (fits cleanly inside the bottom-right dock beside Sets)
		toolbar_.set_margin_start(4);
		toolbar_.set_margin_end(4);
		toolbar_.set_margin_top(3);
		toolbar_.set_margin_bottom(2);

		layer_combo_.set_tooltip_text(_("Select Node Graph layer in this canvas"));
		btn_library_.set_tooltip_text(_("Show / Hide Node Library categories panel"));
		btn_add_node_.set_tooltip_text(_("Insert a node (Enter)"));
		btn_zoom_100_.set_tooltip_text(_("Reset zoom to 100% (1)"));
		btn_fit_.set_tooltip_text(_("Show all nodes (F; Shift+F fits selection; O centres on selection)"));
		btn_actions_.set_label("⋮");
		btn_actions_.set_tooltip_text(_("Graph actions & Node View settings"));

		btn_new_graph_.set_tooltip_text(_("Create a new Node Graph layer"));
		btn_add_drawing_dlg_.set_tooltip_text(_("Add Drawing layer (Vector/Bitmap, Extend Exposure, Parent Peg)"));
		btn_from_stack_.set_tooltip_text(_("Convert the current layer stack into a Node View graph (Ctrl+Z undoable)"));
		btn_to_stack_.set_tooltip_text(_("Flatten the active Node Graph back into classic stack layers (Ctrl+Z undoable)"));
		btn_group_.set_tooltip_text(_("Group selected nodes (Ctrl+G)"));
		btn_group_comp_.set_tooltip_text(_("Group selected nodes with an internal Composite (Ctrl+Shift+G)"));
		btn_ungroup_.set_tooltip_text(_("Ungroup selected or current group (Ctrl+Shift+U)"));
		btn_auto_layout_.set_tooltip_text(_("Automatically arrange nodes top-to-bottom"));
		btn_order_dlg_.set_tooltip_text(_("Order Node View Up / Down with arc layout and spacing"));
		btn_set_many_.set_tooltip_text(_("Set properties across many selected nodes and layers at once"));
		btn_thumb_settings_.set_tooltip_text(_("Adjust node thumbnail size, resolution, and background"));

		// Secondary graph actions popover so narrow docks never force the sidebar wide
		actions_box_.set_margin_start(6);
		actions_box_.set_margin_end(6);
		actions_box_.set_margin_top(6);
		actions_box_.set_margin_bottom(6);
		for (Gtk::Button* b : {&btn_new_graph_, &btn_add_drawing_dlg_, &btn_from_stack_, &btn_to_stack_,
		                       &btn_group_, &btn_group_comp_, &btn_ungroup_, &btn_auto_layout_,
		                       &btn_order_dlg_, &btn_set_many_, &btn_thumb_settings_}) {
			b->set_relief(Gtk::RELIEF_NONE);
			b->set_halign(Gtk::ALIGN_FILL);
			actions_box_.pack_start(*b, false, false, 0);
		}
		actions_box_.pack_start(*Gtk::manage(new Gtk::Separator(Gtk::ORIENTATION_HORIZONTAL)), false, false, 2);

		btn_thumbs_.set_label(_("Show Drawings"));
		btn_thumbs_.set_tooltip_text(_("Show a small picture in each Drawing node (or press T for selected nodes)"));
		show_thumbs_ = synfigapp::Main::settings().get_value("node_view.thumbnails", false);
		btn_thumbs_.set_active(show_thumbs_);
		btn_thumbs_.signal_toggled().connect([this]() {
			show_thumbs_ = btn_thumbs_.get_active();
			synfigapp::Main::settings().set_value("node_view.thumbnails", show_thumbs_);
			thumbs_.clear();
			refresh_scene();
		});
		actions_box_.pack_start(btn_thumbs_, false, false, 0);

		chk_default_passthrough_.set_active(synfigapp::Main::settings().get_value("nodeview.default_pass_through_composite", true));
		chk_default_passthrough_.signal_toggled().connect([this]() {
			synfigapp::Main::settings().set_value("nodeview.default_pass_through_composite", chk_default_passthrough_.get_active());
		});
		actions_box_.pack_start(chk_default_passthrough_, false, false, 0);

		chk_auto_rename_.set_active(synfigapp::Main::settings().get_value("nodeview.auto_rename_elements", true));
		chk_auto_rename_.signal_toggled().connect([this]() {
			synfigapp::Main::settings().set_value("nodeview.auto_rename_elements", chk_auto_rename_.get_active());
		});
		actions_box_.pack_start(chk_auto_rename_, false, false, 0);

		chk_snap_align_.set_active(snap_align_enabled_);
		chk_snap_align_.signal_toggled().connect([this]() {
			snap_align_enabled_ = chk_snap_align_.get_active();
			synfigapp::Main::settings().set_value("nodeview.snap_to_align", snap_align_enabled_);
		});
		actions_box_.pack_start(chk_snap_align_, false, false, 0);

		chk_navigator_.set_active(navigator_visible_);
		chk_navigator_.signal_toggled().connect([this]() {
			navigator_visible_ = chk_navigator_.get_active();
			synfigapp::Main::settings().set_value("nodeview.navigator_visible", navigator_visible_);
			area_.queue_draw();
		});
		actions_box_.pack_start(chk_navigator_, false, false, 0);

		combo_nav_corner_.append("0", _("Navigator: Bottom-Left"));
		combo_nav_corner_.append("1", _("Navigator: Bottom-Right"));
		combo_nav_corner_.append("2", _("Navigator: Top-Left"));
		combo_nav_corner_.append("3", _("Navigator: Top-Right"));
		combo_nav_corner_.set_active_id(std::to_string(navigator_corner_));
		combo_nav_corner_.signal_changed().connect([this]() {
			navigator_corner_ = std::atoi(combo_nav_corner_.get_active_id().c_str());
			synfigapp::Main::settings().set_value("nodeview.navigator_corner", navigator_corner_);
			area_.queue_draw();
		});
		actions_box_.pack_start(combo_nav_corner_, false, false, 2);

		// T6.10 Render Write Nodes popover (Local / Chunks / Farm)
		btn_render_write_.set_label(_("Render Write Nodes..."));
		btn_render_write_.signal_clicked().connect([this]() {
			actions_popover_.popdown();
			auto* pop = Gtk::manage(new Gtk::Popover());
			pop->set_relative_to(btn_actions_);
			auto* grid = Gtk::manage(new Gtk::Grid());
			grid->set_row_spacing(6);
			grid->set_column_spacing(8);
			grid->set_border_width(10);

			auto* lbl_mode = Gtk::manage(new Gtk::Label(_("Render Mode:")));
			auto* cb_mode = Gtk::manage(new Gtk::ComboBoxText());
			cb_mode->append("0", _("Local Sequence"));
			cb_mode->append("1", _("Chunks (Split + Manifest)"));
			cb_mode->append("2", _("Farm Job Descriptor (JSON)"));
			cb_mode->set_active(0);

			auto* lbl_f0 = Gtk::manage(new Gtk::Label(_("Start Frame:")));
			auto* sp_f0 = Gtk::manage(new Gtk::SpinButton());
			sp_f0->set_range(0, 100000); sp_f0->set_increments(1, 10); sp_f0->set_value(0);

			auto* lbl_f1 = Gtk::manage(new Gtk::Label(_("End Frame (-1 = All):")));
			auto* sp_f1 = Gtk::manage(new Gtk::SpinButton());
			sp_f1->set_range(-1, 100000); sp_f1->set_increments(1, 10); sp_f1->set_value(-1);

			auto* lbl_ch = Gtk::manage(new Gtk::Label(_("Chunks:")));
			auto* sp_ch = Gtk::manage(new Gtk::SpinButton());
			sp_ch->set_range(1, 64); sp_ch->set_increments(1, 4); sp_ch->set_value(4);

			auto* lbl_status = Gtk::manage(new Gtk::Label(""));
			auto* btn_go = Gtk::manage(new Gtk::Button(_("Render Now")));
			btn_go->signal_clicked().connect([this, cb_mode, sp_f0, sp_f1, sp_ch, lbl_status]() {
				const int mode = std::atoi(cb_mode->get_active_id().c_str());
				const auto rep = model_.render_write_nodes(mode, sp_f0->get_value_as_int(), sp_f1->get_value_as_int(), sp_ch->get_value_as_int());
				if (rep.ok)
					lbl_status->set_text(strprintf(_("Done: %d file(s) written"), rep.files_written));
				else
					lbl_status->set_text(_("No active Write nodes found"));
			});

			grid->attach(*lbl_mode, 0, 0, 1, 1); grid->attach(*cb_mode, 1, 0, 1, 1);
			grid->attach(*lbl_f0, 0, 1, 1, 1);   grid->attach(*sp_f0, 1, 1, 1, 1);
			grid->attach(*lbl_f1, 0, 2, 1, 1);   grid->attach(*sp_f1, 1, 2, 1, 1);
			grid->attach(*lbl_ch, 0, 3, 1, 1);   grid->attach(*sp_ch, 1, 3, 1, 1);
			grid->attach(*btn_go, 0, 4, 2, 1);
			grid->attach(*lbl_status, 0, 5, 2, 1);
			pop->add(*grid);
			pop->show_all();
			pop->popup();
		});
		actions_box_.pack_start(btn_render_write_, false, false, 2);

		// T6.10 Camera View Performance Report & Preview/Playback/Disk Cache Manager popover
		btn_perf_cache_.set_label(_("Performance & Cache Manager..."));
		btn_perf_cache_.signal_clicked().connect([this]() {
			actions_popover_.popdown();
			auto* pop = Gtk::manage(new Gtk::Popover());
			pop->set_relative_to(btn_actions_);
			auto* grid = Gtk::manage(new Gtk::Grid());
			grid->set_row_spacing(6);
			grid->set_column_spacing(8);
			grid->set_border_width(10);

			auto& pcm = synfigapp::PreviewCacheManager::instance();
			auto* chk_comp = Gtk::manage(new Gtk::CheckButton(_("Composite Preview Cache")));
			chk_comp->set_active(true);
			chk_comp->signal_toggled().connect([this, chk_comp]() {
				model_.set_composite_preview_cache(chk_comp->get_active());
			});

			auto* chk_prog = Gtk::manage(new Gtk::CheckButton(_("Progressive Render Preview")));
			chk_prog->set_active(pcm.progressive_preview());
			chk_prog->signal_toggled().connect([this, chk_prog]() {
				model_.set_progressive_preview(chk_prog->get_active());
			});

			auto* chk_play = Gtk::manage(new Gtk::CheckButton(_("Playback Caching")));
			chk_play->set_active(pcm.playback_cache_enabled());
			chk_play->signal_toggled().connect([chk_play]() {
				synfigapp::PreviewCacheManager::instance().set_playback_cache_enabled(chk_play->get_active());
			});

			auto* lbl_mb = Gtk::manage(new Gtk::Label(_("Playback Cache Size (MB):")));
			auto* sp_mb = Gtk::manage(new Gtk::SpinButton());
			sp_mb->set_range(16, 8192); sp_mb->set_increments(32, 128);
			sp_mb->set_value(static_cast<double>(pcm.playback_cache_max_mb()));
			sp_mb->signal_value_changed().connect([sp_mb]() {
				synfigapp::PreviewCacheManager::instance().set_playback_cache_max_mb(static_cast<size_t>(sp_mb->get_value_as_int()));
			});

			auto* lbl_ram = Gtk::manage(new Gtk::Label(_("Render View Cache RAM (%):")));
			auto* sp_ram = Gtk::manage(new Gtk::SpinButton());
			sp_ram->set_range(5, 85); sp_ram->set_increments(5, 10);
			sp_ram->set_value(pcm.ram_percent());
			sp_ram->signal_value_changed().connect([sp_ram]() {
				synfigapp::PreviewCacheManager::instance().set_ram_percent(sp_ram->get_value_as_int());
			});

			auto* lbl_disk = Gtk::manage(new Gtk::Label(_("Disk Cache Path:")));
			auto* ent_disk = Gtk::manage(new Gtk::Entry());
			ent_disk->set_text(pcm.disk_cache_path());
			ent_disk->signal_changed().connect([ent_disk]() {
				synfigapp::PreviewCacheManager::instance().set_disk_cache_path(ent_disk->get_text());
			});

			auto* btn_flush = Gtk::manage(new Gtk::Button(_("Flush Preview & Composite Cache")));
			btn_flush->signal_clicked().connect([this]() { model_.flush_composite_preview_cache(); });

			// Per-node Camera View Performance Report
			const auto entries = model_.get_performance_report(true);
			std::ostringstream rep_ss;
			rep_ss << _("Camera View Performance Report") << ":\n";
			if (entries.empty()) {
				rep_ss << _("  (No active nodes evaluated)");
			} else {
				for (size_t i = 0; i < entries.size() && i < 12; ++i) {
					rep_ss << "  " << entries[i].name << " [" << entries[i].type << "]: "
					       << strprintf("%.2f ms", entries[i].microseconds / 1000.0)
					       << (entries[i].cache_hit ? " (cache)" : "") << "\n";
				}
			}
			auto* lbl_rep = Gtk::manage(new Gtk::Label(rep_ss.str()));
			lbl_rep->set_halign(Gtk::ALIGN_START);

			grid->attach(*chk_comp, 0, 0, 2, 1);
			grid->attach(*chk_prog, 0, 1, 2, 1);
			grid->attach(*chk_play, 0, 2, 2, 1);
			grid->attach(*lbl_mb, 0, 3, 1, 1);    grid->attach(*sp_mb, 1, 3, 1, 1);
			grid->attach(*lbl_ram, 0, 4, 1, 1);   grid->attach(*sp_ram, 1, 4, 1, 1);
			grid->attach(*lbl_disk, 0, 5, 1, 1);  grid->attach(*ent_disk, 1, 5, 1, 1);
			grid->attach(*btn_flush, 0, 6, 2, 1);
			grid->attach(*lbl_rep, 0, 7, 2, 1);
			pop->add(*grid);
			pop->show_all();
			pop->popup();
		});
		actions_box_.pack_start(btn_perf_cache_, false, false, 2);

		actions_popover_.add(actions_box_);
		actions_box_.show_all();
		btn_actions_.set_popover(actions_popover_);

		// Global Display selector & Harmony Preview Resolution (1:1..1:32) in toolbar
		display_combo_.set_tooltip_text(_("Global Display selector (switch active Display node or Display All)"));
		display_combo_.append("__ALL__", _("Display All"));
		display_combo_.set_active_id("__ALL__");
		display_combo_.signal_changed().connect([this]() {
			if (updating_display_combo_) return;
			const String id = display_combo_.get_active_id();
			if (!id.empty() && model_.set_active_display(id))
				refresh_scene();
		});

		preview_res_combo_.set_tooltip_text(_("Preview Resolution (1:1 to 1:32)"));
		preview_res_combo_.append("1",  "1:1");
		preview_res_combo_.append("2",  "1:2");
		preview_res_combo_.append("4",  "1:4");
		preview_res_combo_.append("8",  "1:8");
		preview_res_combo_.append("16", "1:16");
		preview_res_combo_.append("32", "1:32");
		preview_res_combo_.set_active_id("1");
		preview_res_combo_.signal_changed().connect([this]() {
			const int div = std::atoi(preview_res_combo_.get_active_id().c_str());
			if (div >= 1)
				model_.set_preview_resolution(div);
		});

		toolbar_.pack_start(layer_combo_, true, true, 0);
		toolbar_.pack_start(display_combo_, false, false, 2);
		toolbar_.pack_start(preview_res_combo_, false, false, 2);
		toolbar_.pack_end(btn_actions_, false, false, 0);
		toolbar_.pack_end(btn_fit_, false, false, 0);
		toolbar_.pack_end(btn_zoom_100_, false, false, 0);
		toolbar_.pack_end(btn_add_node_, false, false, 0);
		toolbar_.pack_end(btn_library_, false, false, 0);
		pack_start(toolbar_, false, false, 0);

		// Breadcrumb & Search bar
		crumb_bar_.set_margin_start(4);
		crumb_bar_.set_margin_end(4);
		crumb_bar_.set_margin_bottom(2);
		btn_up_.set_relief(Gtk::RELIEF_NONE);
		btn_up_.set_tooltip_text(_("Exit current group (Backspace)"));
		search_entry_.set_placeholder_text(_("Find (Ctrl+F)…"));
		search_entry_.set_width_chars(8);
		search_entry_.set_max_width_chars(16);
		search_entry_.set_tooltip_text(_("Search nodes across all groups and press Enter to jump"));
		search_entry_.signal_changed().connect([this]() { search_hit_idx_ = -1; });
		search_entry_.signal_activate().connect([this]() { jump_to_next_search_hit(); });
		status_label_.set_opacity(0.75);
		status_label_.set_ellipsize(Pango::ELLIPSIZE_END);
		crumb_bar_.pack_start(btn_up_, false, false, 0);
		crumb_bar_.pack_start(crumb_buttons_box_, false, false, 0);
		crumb_bar_.pack_end(status_label_, false, false, 2);
		crumb_bar_.pack_end(search_entry_, false, false, 2);
		pack_start(crumb_bar_, false, false, 0);

		// Quick-Insert Popover
		insert_box_.set_margin_start(6);
		insert_box_.set_margin_end(6);
		insert_box_.set_margin_top(6);
		insert_box_.set_margin_bottom(6);
		insert_search_.set_placeholder_text(_("Search node (Peg, Drawing, Cutter, Blur...)"));
		insert_scroll_.set_min_content_width(240);
		insert_scroll_.set_min_content_height(220);
		insert_scroll_.set_policy(Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
		insert_scroll_.add(insert_list_);
		insert_box_.pack_start(insert_search_, false, false, 0);
		insert_box_.pack_start(insert_scroll_, true, true, 0);
		insert_popover_.add(insert_box_);
		insert_box_.show_all();

		insert_search_.signal_changed().connect([this]() {
			populate_insert_list(insert_search_.get_text());
		});
		insert_search_.signal_activate().connect([this]() {
			if (Gtk::ListBoxRow* row = insert_list_.get_selected_row())
				commit_quick_insert(row->get_index());
		});
		insert_list_.signal_row_activated().connect([this](Gtk::ListBoxRow* row) {
			if (row)
				commit_quick_insert(row->get_index());
		});

		// DrawingArea
		area_.set_can_focus(true);
		area_.set_has_tooltip(true);
		area_.add_events(
			Gdk::BUTTON_PRESS_MASK | Gdk::BUTTON_RELEASE_MASK |
			Gdk::POINTER_MOTION_MASK | Gdk::SCROLL_MASK | Gdk::SMOOTH_SCROLL_MASK |
			Gdk::TOUCHPAD_GESTURE_MASK | Gdk::TOUCH_MASK |
			Gdk::KEY_PRESS_MASK | Gdk::KEY_RELEASE_MASK );
		area_.signal_draw().connect(sigc::mem_fun(*this, &NodeViewPanelWidget::on_draw_canvas));
		area_.signal_button_press_event().connect(sigc::mem_fun(*this, &NodeViewPanelWidget::on_button_press));
		area_.signal_button_release_event().connect(sigc::mem_fun(*this, &NodeViewPanelWidget::on_button_release));
		area_.signal_motion_notify_event().connect(sigc::mem_fun(*this, &NodeViewPanelWidget::on_motion));
		area_.signal_scroll_event().connect(sigc::mem_fun(*this, &NodeViewPanelWidget::on_scroll));
		area_.signal_key_press_event().connect(sigc::mem_fun(*this, &NodeViewPanelWidget::on_key_press));
		area_.signal_key_release_event().connect(sigc::mem_fun(*this, &NodeViewPanelWidget::on_key_release));
		area_.signal_query_tooltip().connect(sigc::mem_fun(*this, &NodeViewPanelWidget::on_query_tooltip));

		// Pinch-to-zoom for Wayland/X11 touchpads & touchscreens
		zoom_gesture_ = Gtk::GestureZoom::create(area_);
		zoom_gesture_->set_propagation_phase(Gtk::PHASE_BUBBLE);
		zoom_gesture_->signal_begin().connect([this](GdkEventSequence*) {
			pinch_start_zoom_ = zoom_;
		});
		zoom_gesture_->signal_scale_changed().connect([this](double scale) {
			if (scale <= 0.0 || !std::isfinite(scale))
				return;
			double cx = area_.get_allocated_width() * 0.5;
			double cy = area_.get_allocated_height() * 0.5;
			zoom_gesture_->get_bounding_box_center(cx, cy);
			zoom_at_screen(pinch_start_zoom_ * scale, cx, cy);
		});

#ifdef __APPLE__
		// Native macOS trackpad pinch-to-zoom via NSEventMaskMagnify (GTK3 Quartz omits GDK_TOUCHPAD_PINCH)
		register_macos_pinch_target(&area_, [this](double factor, double sx, double sy) {
			zoom_at_screen(zoom_ * factor, sx, sy);
		});
#endif
		// Collapsible Node Library panel (categories, search, custom categories, MRU)
		library_box_.set_size_request(196, -1);
		library_box_.set_margin_start(4);
		library_box_.set_margin_end(4);
		library_box_.set_margin_top(2);
		library_box_.set_margin_bottom(4);
		library_search_.set_placeholder_text(_("Filter nodes & descriptions…"));
		library_search_.signal_changed().connect([this]() { populate_library_list(); });
		library_cat_combo_.signal_changed().connect([this]() {
			if (updating_lib_cat_)
				return;
			active_lib_cat_ = library_cat_combo_.get_active_id();
			const bool is_custom = active_lib_cat_.compare(0, 7, "custom:") == 0;
			btn_cat_rename_.set_sensitive(is_custom);
			btn_cat_remove_.set_sensitive(is_custom);
			populate_library_list();
		});
		btn_cat_add_.set_relief(Gtk::RELIEF_NONE);
		btn_cat_add_.set_tooltip_text(_("Add custom Node Library category"));
		btn_cat_add_.signal_clicked().connect([this]() {
			cat_popover_rename_ = false;
			cat_entry_.set_text("");
			cat_popover_.set_relative_to(btn_cat_add_);
			cat_popover_.popup();
			cat_entry_.grab_focus();
		});
		btn_cat_rename_.set_relief(Gtk::RELIEF_NONE);
		btn_cat_rename_.set_tooltip_text(_("Rename selected custom category"));
		btn_cat_rename_.signal_clicked().connect([this]() {
			if (active_lib_cat_.compare(0, 7, "custom:") != 0)
				return;
			cat_popover_rename_ = true;
			cat_entry_.set_text(active_lib_cat_.substr(7));
			cat_popover_.set_relative_to(btn_cat_rename_);
			cat_popover_.popup();
			cat_entry_.grab_focus();
		});
		btn_cat_remove_.set_relief(Gtk::RELIEF_NONE);
		btn_cat_remove_.set_tooltip_text(_("Remove selected custom category"));
		btn_cat_remove_.signal_clicked().connect([this]() {
			if (active_lib_cat_.compare(0, 7, "custom:") != 0)
				return;
			std::map<String, std::vector<String> > cats = read_custom_categories();
			cats.erase(active_lib_cat_.substr(7));
			write_custom_categories(cats);
			active_lib_cat_ = "All";
			rebuild_library_categories();
			populate_library_list();
		});
		library_cat_btns_.pack_start(library_cat_combo_, true, true, 0);
		library_cat_btns_.pack_start(btn_cat_add_, false, false, 0);
		library_cat_btns_.pack_start(btn_cat_rename_, false, false, 0);
		library_cat_btns_.pack_start(btn_cat_remove_, false, false, 0);
		library_scroll_.set_policy(Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
		library_scroll_.add(library_list_);
		library_list_.signal_row_activated().connect([this](Gtk::ListBoxRow* row) {
			if (!row)
				return;
			const int idx = row->get_index();
			if (idx < 0 || idx >= static_cast<int>(library_entries_.size()))
				return;
			if (!model_.get_active_layer() && !create_graph())
				return;
			double wx, wy;
			screen_to_world(area_.get_allocated_width() * 0.5, area_.get_allocated_height() * 0.5, wx, wy);
			add_catalog_node(library_entries_[idx], wx, wy);
		});
		library_box_.pack_start(library_search_, false, false, 0);
		library_box_.pack_start(library_cat_btns_, false, false, 0);
		library_box_.pack_start(library_scroll_, true, true, 0);
		rebuild_library_categories();
		populate_library_list();

		btn_library_.signal_toggled().connect([this]() {
			if (btn_library_.get_active()) {
				library_box_.show_all();
				populate_library_list();
			} else {
				library_box_.hide();
			}
		});

		content_box_.pack_start(library_box_, false, false, 0);
		content_box_.pack_start(area_, true, true, 0);
		pack_start(content_box_, true, true, 0);
		if (perola_nodes())
			build_perola_head();

		// Button signals
		layer_combo_.signal_changed().connect([this]() {
			if (updating_layer_combo_)
				return;
			const int idx = layer_combo_.get_active_row_number();
			if (idx >= 0 && idx < static_cast<int>(graph_layers_.size())) {
				model_.set_active_layer(graph_layers_[idx]);
				selected_items_.clear();
				selected_wire_idx_ = -1;
				first_fit_done_ = false;
				refresh_scene();
			}
		});
		btn_new_graph_.signal_clicked().connect([this]() {
			actions_popover_.popdown();
			create_graph();
		});
		btn_from_stack_.signal_clicked().connect([this]() {
			actions_popover_.popdown();
			Layer::Handle converted = model_.convert_stack_to_node_graph(_("Node Graph"));
			if (converted) {
				refresh_layer_combo();
				first_fit_done_ = false;
				refresh_scene();
			} else {
				warn(_("There are no layers to turn into nodes."));
			}
		});
		btn_to_stack_.signal_clicked().connect([this]() {
			actions_popover_.popdown();
			if (model_.flatten_node_graph_to_stack()) {
				selected_items_.clear();
				selected_wire_idx_ = -1;
				refresh_layer_combo();
				refresh_scene();
			}
		});
		btn_add_node_.signal_clicked().connect([this]() {
			double wx, wy;
			screen_to_world(area_.get_allocated_width() * 0.5, area_.get_allocated_height() * 0.5, wx, wy);
			open_quick_insert(wx, wy, btn_add_node_);
		});
		btn_add_drawing_dlg_.signal_clicked().connect([this]() {
			actions_popover_.popdown();
			double wx, wy;
			screen_to_world(area_.get_allocated_width() * 0.5, area_.get_allocated_height() * 0.5, wx, wy);
			action_open_add_drawing_popover(wx, wy);
		});
		btn_group_.signal_clicked().connect([this]() { actions_popover_.popdown(); action_group_selected(); });
		btn_group_comp_.signal_clicked().connect([this]() { actions_popover_.popdown(); action_group_with_composite(); });
		btn_ungroup_.signal_clicked().connect([this]() { actions_popover_.popdown(); action_ungroup_selected(); });
		btn_order_dlg_.signal_clicked().connect([this]() { actions_popover_.popdown(); action_open_order_popover(); });
		btn_set_many_.signal_clicked().connect([this]() { actions_popover_.popdown(); action_open_set_many_popover(); });
		btn_thumb_settings_.signal_clicked().connect([this]() { actions_popover_.popdown(); action_open_thumb_settings(); });
		btn_auto_layout_.signal_clicked().connect([this]() {
			actions_popover_.popdown();
			if (model_.auto_layout_current_group()) {
				refresh_scene();
				fit_view();
			}
		});
		btn_zoom_100_.signal_clicked().connect([this]() { reset_zoom_100(); });
		btn_fit_.signal_clicked().connect([this]() { fit_view(); });
		btn_up_.signal_clicked().connect([this]() {
			if (model_.exit_group()) {
				selected_items_.clear();
				selected_wire_idx_ = -1;
				refresh_scene();
				fit_view();
			}
		});

		// Subscribe to CanvasInterface signals so Ctrl+Z / external edits sync immediately
		if (canvas_view_ && canvas_view_->canvas_interface()) {
			etl::loose_handle<CanvasInterface> ci = canvas_view_->canvas_interface();
			conn_param_changed_ = ci->signal_layer_param_changed().connect(
				[this](Layer::Handle layer, String param) {
					if (layer == model_.get_active_layer() && param == "graph_xml")
						refresh_scene();
					else
						mark_thumb(layer);
				});
			conn_time_ = ci->signal_time_changed().connect([this]() { queue_thumbs(); });
			conn_layer_inserted_ = ci->signal_layer_inserted().connect(
				[this](Layer::Handle, int) {
					refresh_layer_combo();
					refresh_scene();
				});
			conn_layer_removed_ = ci->signal_layer_removed().connect(
				[this](Layer::Handle) {
					refresh_layer_combo();
					refresh_scene();
				});
			// The selection is cleared before it is set, so wait for the end.
			conn_selection_ = canvas_view_->signal_layer_selection_changed().connect([this]() {
				conn_show_selection_.disconnect();
				conn_show_selection_ = Glib::signal_idle().connect([this]() { show_selected_layers(); return false; });
			});
			conn_layer_desc_ = ci->signal_layer_new_description().connect(
				[this](Layer::Handle, String) {
					refresh_layer_combo();
				});
		}

		refresh_layer_combo();
		refresh_scene();
		show_all();
		library_box_.hide();
	}

	std::vector<Layer::Handle> resolved_selected_layers() const
	{
		std::vector<Layer::Handle> out;
		std::set<Layer*> seen;
		auto add_node_layer = [&](const String& nid) {
			if (Layer::Handle l = model_.find_layer_for_node(nid)) {
				if (seen.insert(l.get()).second)
					out.push_back(l);
			}
		};
		for (const String& id : selected_items_) {
			if (id.compare(0, 8, "__grp__:") == 0) {
				const String gpath = id.substr(8);
				const String prefix = gpath + "/";
				for (const LullabyGraphNode& n : model_.graph().nodes) {
					if (n.group == gpath || (n.group.size() > prefix.size() && n.group.compare(0, prefix.size(), prefix) == 0))
						add_node_layer(n.id);
				}
			} else if (id != "__multi_in__" && id != "__multi_out__") {
				add_node_layer(id);
			}
		}
		return out;
	}

	~NodeViewPanelWidget() override
	{
#ifdef __APPLE__
		unregister_macos_pinch_target(&area_);
#endif
		conn_param_changed_.disconnect();
		conn_layer_inserted_.disconnect();
		conn_layer_removed_.disconnect();
		conn_layer_desc_.disconnect();
		conn_selection_.disconnect();
		conn_show_selection_.disconnect();
		conn_thumbs_.disconnect();
		conn_time_.disconnect();
		if (active_menu_) {
			delete active_menu_;
			active_menu_ = nullptr;
		}
	}
};

} // namespace studio

Dock_NodeView::Dock_NodeView():
	Dock_CanvasSpecific("node_view", _("Node View"), "graphs_icon")
{
	set_name("node_view_panel");
	set_use_scrolled(false);
	get_style_context()->add_class("synfigstudio-efficient-workspace");
}

Dock_NodeView::~Dock_NodeView()
{
}

void
Dock_NodeView::init_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view)
{
	if (!canvas_view)
		return;
	NodeViewPanelWidget* panel = new NodeViewPanelWidget(canvas_view);
	canvas_view->set_ext_widget(get_name(), panel);
}

void
Dock_NodeView::changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view)
{
	if (canvas_view) {
		Gtk::Widget* panel = canvas_view->get_ext_widget(get_name());
		if (panel) {
			panel->show();
			add(*panel);
		}
	}
}

std::vector<synfig::Layer::Handle>
Dock_NodeView::selected_node_layers(etl::loose_handle<CanvasView> canvas_view)
{
	if (!canvas_view)
		return {};
	if (NodeViewPanelWidget* panel = dynamic_cast<NodeViewPanelWidget*>(canvas_view->get_ext_widget("node_view")))
		return panel->resolved_selected_layers();
	return {};
}

sigc::signal<void>&
Dock_NodeView::signal_node_selection_changed()
{
	static sigc::signal<void> sig;
	return sig;
}
