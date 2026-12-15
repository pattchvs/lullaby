/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/lineshapes.cpp
**	\brief Harmony-parity Line, Shape, Contour Editor, Centerline Editor,
**	       Perspective, Gradient-in-Shape, Z-Order, Tool Colour Swatches,
**	       and Text Properties engine (T8.7).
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

#include <synfigapp/lineshapes.h>

#include <algorithm>
#include <cmath>
#include <list>

#include <synfig/bezier.h>
#include <synfig/general.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/localization.h>
#include <synfig/valuenodes/valuenode_bline.h>
#include <synfig/valuenodes/valuenode_wplist.h>
#include <synfig/widthpoint.h>

#include <synfigapp/action.h>
#include <synfigapp/action_system.h>
#include <synfigapp/brushmanager.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

static const double kPi = 3.14159265358979323846;
static const double kKappa = 0.5522847498307936; // 4/3 * (sqrt(2) - 1)

static bool is_bline_layer(const Layer::Handle& layer)
{
	if (!layer)
		return false;
	const String n = layer->get_name();
	return n == "outline" || n == "advanced_outline" || n == "lullaby_textured_outline" || n == "region";
}

static bool read_bline(const Layer::Handle& layer, const Time& t, std::vector<BLinePoint>& out_pts, bool& out_loop)
{
	if (!layer)
		return false;
	const Layer::DynamicParamList& dyn = layer->dynamic_param_list();
	Layer::DynamicParamList::const_iterator it = dyn.find("bline");
	ValueBase vb;
	if (it != dyn.end() && it->second)
		vb = (*it->second)(t);
	else
		vb = layer->get_param("bline");
	if (vb.get_type() != type_list)
		return false;
	out_pts = vb.get_list_of(BLinePoint());
	out_loop = vb.get_loop();
	return !out_pts.empty();
}

static bool write_bline(
	const etl::handle<CanvasInterface>& ci,
	const Layer::Handle& layer,
	const std::vector<BLinePoint>& pts,
	bool loop)
{
	if (!layer)
		return false;
	ValueBase vb;
	vb.set_list_of(pts);
	vb.set_loop(loop);

	if (ci && ci->get_instance() && layer->get_canvas()) {
		ValueNode_BLine::Handle vn = ValueNode_BLine::create(vb);
		Action::Handle act = Action::create("LayerParamConnect");
		if (act) {
			act->set_param("canvas", layer->get_canvas());
			act->set_param("canvas_interface", ci);
			act->set_param("layer", layer);
			act->set_param("param", String("bline"));
			act->set_param("value_node", ValueNode::Handle(vn));
			if (act->is_ready() && ci->get_instance()->perform_action(act))
				return true;
		}
	}

	layer->disconnect_dynamic_param("bline");
	const bool ok = layer->set_param("bline", vb);
	if (ci && ok)
		ci->signal_layer_param_changed()(layer, "bline");
	return ok;
}

static void collect_canvas_bline_layers(const Canvas::Handle& canvas, std::vector<Layer::Handle>& out)
{
	if (!canvas)
		return;
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		const Layer::Handle& l = *it;
		if (!l || !l->active())
			continue;
		if (is_bline_layer(l))
			out.push_back(l);
		if (Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(l)) {
			if (pc->get_sub_canvas())
				collect_canvas_bline_layers(pc->get_sub_canvas(), out);
		}
	}
}

static Point closest_point_on_segment(const Point& a, const Point& b, const Point& p)
{
	const Vector ab = b - a;
	const double ab2 = ab.mag_squared();
	if (ab2 <= 1e-12)
		return a;
	const double t = std::max(0.0, std::min(1.0, ((p - a) * ab) / ab2));
	return a + ab * t;
}

} // anonymous namespace

/* === ToolColorSwatches =================================================== */

ToolColorSwatches&
ToolColorSwatches::instance()
{
	static ToolColorSwatches* inst = new ToolColorSwatches();
	return *inst;
}

ToolColorSwatches::ToolColorSwatches():
	linked_(true),
	active_tool_(SWATCH_PENCIL)
{
	reset_defaults();
}

void
ToolColorSwatches::reset_defaults()
{
	linked_ = true;
	active_tool_ = SWATCH_PENCIL;
	outline_[SWATCH_BRUSH] = Color::black();
	outline_[SWATCH_PAINT] = Color::black();
	outline_[SWATCH_PENCIL] = Color::black();
	fill_[SWATCH_BRUSH] = Color::white();
	fill_[SWATCH_PAINT] = Color::white();
	fill_[SWATCH_PENCIL] = Color::white();
}

void
ToolColorSwatches::set_linked(bool linked)
{
	linked_ = linked;
	if (linked_) {
		const Color oc = outline_[active_tool_];
		const Color fc = fill_[active_tool_];
		for (int i = 0; i < 3; ++i) {
			outline_[i] = oc;
			fill_[i] = fc;
		}
	}
}

void
ToolColorSwatches::set_active_tool(ToolSwatchSlot slot, bool sync_main)
{
	active_tool_ = slot;
	if (sync_main) {
		synfigapp::Main::set_outline_color(outline_[slot]);
		synfigapp::Main::set_fill_color(fill_[slot]);
	}
}

Color
ToolColorSwatches::get_outline_color(ToolSwatchSlot slot) const
{
	return outline_[slot];
}

Color
ToolColorSwatches::get_fill_color(ToolSwatchSlot slot) const
{
	return fill_[slot];
}

void
ToolColorSwatches::set_outline_color(ToolSwatchSlot slot, const Color& c, bool sync_main)
{
	if (linked_) {
		for (int i = 0; i < 3; ++i)
			outline_[i] = c;
	} else {
		outline_[slot] = c;
	}
	if (sync_main && (linked_ || slot == active_tool_))
		synfigapp::Main::set_outline_color(c);
}

void
ToolColorSwatches::set_fill_color(ToolSwatchSlot slot, const Color& c, bool sync_main)
{
	if (linked_) {
		for (int i = 0; i < 3; ++i)
			fill_[i] = c;
	} else {
		fill_[slot] = c;
	}
	if (sync_main && (linked_ || slot == active_tool_))
		synfigapp::Main::set_fill_color(c);
}

/* === ContourSnapper ====================================================== */

ContourSnapResult
ContourSnapper::find_nearest_contour_point(
	const Canvas::Handle& canvas,
	const Point& query,
	double max_radius,
	const Layer::Handle& exclude,
	const Time& t)
{
	ContourSnapResult best;
	best.point = query;
	best.distance = max_radius;
	if (!canvas || max_radius <= 0.0)
		return best;

	std::vector<Layer::Handle> layers;
	collect_canvas_bline_layers(canvas, layers);

	for (size_t li = 0; li < layers.size(); ++li) {
		const Layer::Handle& layer = layers[li];
		if (!layer || layer == exclude)
			continue;
		std::vector<BLinePoint> pts;
		bool loop = false;
		if (!read_bline(layer, t, pts, loop))
			continue;
		const Point origin = layer->get_param("origin").get(Point());

		// Check vertices
		for (size_t i = 0; i < pts.size(); ++i) {
			const Point vp = pts[i].get_vertex() + origin;
			const double d = (vp - query).mag();
			if (d <= best.distance) {
				best.snapped = true;
				best.distance = d;
				best.point = vp;
				best.layer = layer;
			}
		}

		// Check sampled Hermite curve segments
		const size_t segs = loop ? pts.size() : (pts.size() > 1 ? pts.size() - 1 : 0);
		for (size_t s = 0; s < segs; ++s) {
			const BLinePoint& p0 = pts[s];
			const BLinePoint& p1 = pts[(s + 1) % pts.size()];
			hermite<Vector> curve(
				p0.get_vertex() + origin,
				p1.get_vertex() + origin,
				p0.get_tangent2(),
				p1.get_tangent1() );
			Point prev = curve(0.0f);
			const int kSteps = 12;
			for (int k = 1; k <= kSteps; ++k) {
				const Point cur = curve(static_cast<float>(k) / static_cast<float>(kSteps));
				const Point cp = closest_point_on_segment(prev, cur, query);
				const double d = (cp - query).mag();
				if (d < best.distance) {
					best.snapped = true;
					best.distance = d;
					best.point = cp;
					best.layer = layer;
				}
				prev = cur;
			}
		}
	}
	return best;
}

ContourSnapResult
ContourSnapper::snap_and_align(
	const Canvas::Handle& canvas,
	const Point& query,
	double snap_radius,
	const Layer::Handle& exclude,
	const Time& t)
{
	ContourSnapResult res = find_nearest_contour_point(canvas, query, snap_radius, exclude, t);
	if (res.snapped)
		return res;

	if (!canvas || snap_radius <= 0.0)
		return res;

	std::vector<Layer::Handle> layers;
	collect_canvas_bline_layers(canvas, layers);

	double best_dx = snap_radius;
	double best_dy = snap_radius;
	Point out = query;
	for (size_t li = 0; li < layers.size(); ++li) {
		const Layer::Handle& layer = layers[li];
		if (!layer || layer == exclude)
			continue;
		std::vector<BLinePoint> pts;
		bool loop = false;
		if (!read_bline(layer, t, pts, loop))
			continue;
		const Point origin = layer->get_param("origin").get(Point());
		for (size_t i = 0; i < pts.size(); ++i) {
			const Point vp = pts[i].get_vertex() + origin;
			const double dx = std::fabs(vp[0] - query[0]);
			const double dy = std::fabs(vp[1] - query[1]);
			if (dx < best_dx) {
				best_dx = dx;
				out[0] = vp[0];
				res.aligned_x = true;
				res.snapped = true;
				res.layer = layer;
			}
			if (dy < best_dy) {
				best_dy = dy;
				out[1] = vp[1];
				res.aligned_y = true;
				res.snapped = true;
				res.layer = layer;
			}
		}
	}
	res.point = out;
	res.distance = (out - query).mag();
	return res;
}

bool
ContourSnapper::connect_stroke_ends(
	const Canvas::Handle& canvas,
	std::vector<BLinePoint>& stroke,
	double snap_radius,
	bool auto_close_gap,
	const Layer::Handle& exclude,
	const Time& t)
{
	if (stroke.size() < 2 || snap_radius <= 0.0)
		return false;

	bool changed = false;
	if (canvas) {
		ContourSnapResult s0 = find_nearest_contour_point(canvas, stroke.front().get_vertex(), snap_radius, exclude, t);
		if (s0.snapped) {
			stroke.front().set_vertex(s0.point);
			changed = true;
		}
		ContourSnapResult s1 = find_nearest_contour_point(canvas, stroke.back().get_vertex(), snap_radius, exclude, t);
		if (s1.snapped) {
			stroke.back().set_vertex(s1.point);
			changed = true;
		}
	}

	if (auto_close_gap && stroke.size() >= 3) {
		const double gap = (stroke.front().get_vertex() - stroke.back().get_vertex()).mag();
		if (gap <= snap_radius) {
			stroke.back().set_vertex(stroke.front().get_vertex());
			changed = true;
		}
	}
	return changed;
}

/* === ShapeBuilder ======================================================== */

std::vector<BLinePoint>
ShapeBuilder::build_straight_line(const Point& p0, const Point& p1)
{
	std::vector<BLinePoint> pts(2);
	const Vector dir = (p1 - p0) * 0.3333333333;
	pts[0].set_vertex(p0);
	pts[0].set_tangent(dir);
	pts[0].set_width(1.0f);
	pts[1].set_vertex(p1);
	pts[1].set_tangent(dir);
	pts[1].set_width(1.0f);
	return pts;
}

std::vector<BLinePoint>
ShapeBuilder::build_curved_line(const Point& p0, const Point& p1, const Point& control)
{
	// Exact degree elevation of quadratic Bezier (p0, control, p1) to cubic Hermite
	const Vector t0 = (control - p0) * 2.0;
	const Vector t1 = (p1 - control) * 2.0;
	std::vector<BLinePoint> pts(2);
	pts[0].set_vertex(p0);
	pts[0].set_tangent(t0);
	pts[0].set_width(1.0f);
	pts[1].set_vertex(p1);
	pts[1].set_tangent(t1);
	pts[1].set_width(1.0f);
	return pts;
}

std::vector<BLinePoint>
ShapeBuilder::build_s_curve_line(const Point& p0, const Point& p1, const Point& ctrl1, const Point& ctrl2)
{
	// Cubic Bezier (p0, ctrl1, ctrl2, p1) -> Hermite tangents T0 = 3*(ctrl1 - p0), T1 = 3*(p1 - ctrl2)
	std::vector<BLinePoint> pts(2);
	pts[0].set_vertex(p0);
	pts[0].set_tangent((ctrl1 - p0) * 3.0);
	pts[0].set_width(1.0f);
	pts[1].set_vertex(p1);
	pts[1].set_tangent((p1 - ctrl2) * 3.0);
	pts[1].set_width(1.0f);
	return pts;
}

std::vector<BLinePoint>
ShapeBuilder::build_ellipse(const Point& center, double rx, double ry, double rotation_rad)
{
	const double arx = std::max(1e-4, std::fabs(rx));
	const double ary = std::max(1e-4, std::fabs(ry));
	const double cs = std::cos(rotation_rad);
	const double sn = std::sin(rotation_rad);

	auto rot = [&](const Vector& v) -> Vector {
		return Vector(v[0] * cs - v[1] * sn, v[0] * sn + v[1] * cs);
	};

	// 4 cubic Bezier vertices at Right, Top, Left, Bottom (CCW)
	// Hermite tangent length for quarter-ellipse = 3 * kappa * radius
	const double tx = 3.0 * kKappa * arx;
	const double ty = 3.0 * kKappa * ary;

	std::vector<BLinePoint> pts(4);
	pts[0].set_vertex(center + rot(Vector(arx, 0.0)));
	pts[0].set_tangent(rot(Vector(0.0, ty)));
	pts[0].set_width(1.0f);

	pts[1].set_vertex(center + rot(Vector(0.0, ary)));
	pts[1].set_tangent(rot(Vector(-tx, 0.0)));
	pts[1].set_width(1.0f);

	pts[2].set_vertex(center + rot(Vector(-arx, 0.0)));
	pts[2].set_tangent(rot(Vector(0.0, -ty)));
	pts[2].set_width(1.0f);

	pts[3].set_vertex(center + rot(Vector(0.0, -ary)));
	pts[3].set_tangent(rot(Vector(tx, 0.0)));
	pts[3].set_width(1.0f);

	return pts;
}

Vector
ShapeBuilder::quantize_handle_15deg(const Vector& handle)
{
	const double mag = handle.mag();
	if (mag <= 1e-9)
		return handle;
	const double ang = std::atan2(handle[1], handle[0]);
	const double step = kPi / 12.0; // 15 degrees
	const double snapped = std::floor(ang / step + 0.5) * step;
	return Vector(std::cos(snapped) * mag, std::sin(snapped) * mag);
}

void
ShapeBuilder::move_outer_handle_only(BLinePoint& pt, const Vector& outer_t2)
{
	const Vector saved_t1 = pt.get_tangent1();
	pt.set_split_tangent_both(true);
	pt.set_tangent1(saved_t1);
	pt.set_tangent2(outer_t2);
}

void
ShapeBuilder::apply_cap_and_join(
	const Layer::Handle& layer,
	CapTipStyle start_tip,
	CapTipStyle end_tip,
	JoinCornerStyle join_style)
{
	if (!layer)
		return;
	const String lname = layer->get_name();
	if (lname == "advanced_outline") {
		layer->set_param("start_tip", ValueBase(int(start_tip)));
		layer->set_param("end_tip", ValueBase(int(end_tip)));
		layer->set_param("cusp_type", ValueBase(int(join_style))); // 0=sharp/miter, 1=rounded, 2=bevel
	} else if (lname == "outline") {
		layer->set_param("round_tip[0]", ValueBase(bool(start_tip == CAP_ROUND)));
		layer->set_param("round_tip[1]", ValueBase(bool(end_tip == CAP_ROUND)));
		layer->set_param("sharp_cusps", ValueBase(bool(join_style == JOIN_MITER)));
	}
}

Layer::Handle
ShapeBuilder::create_line_or_shape(
	const etl::handle<CanvasInterface>& ci,
	const std::vector<BLinePoint>& bline,
	bool loop,
	double width,
	bool make_region,
	bool make_outline,
	CapTipStyle start_tip,
	CapTipStyle end_tip,
	JoinCornerStyle join_style,
	bool auto_flatten,
	const String& description)
{
	if (!ci || !ci->get_canvas() || bline.size() < 2)
		return Layer::Handle();

	std::unique_ptr<Action::PassiveGrouper> group;
	if (ci->get_instance())
		group.reset(new Action::PassiveGrouper(ci->get_instance().get(), _("Create Shape")));

	Canvas::Handle canvas = ci->get_canvas();
	Layer::Handle created;

	// Auto-Flatten: if requested and an existing compatible outline of the same color shares an endpoint,
	// append points into it instead of stacking duplicate layers!
	if (auto_flatten && make_outline && !make_region && !loop) {
		const Color target_col = synfigapp::Main::get_outline_color();
		for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
			const Layer::Handle& existing = *it;
			if (!existing || !existing->active())
				continue;
			if (existing->get_name() != "outline" && existing->get_name() != "advanced_outline")
				continue;
			const Color c = existing->get_param("color").get(Color());
			if (std::fabs(c.get_r() - target_col.get_r()) > 0.02f
			 || std::fabs(c.get_g() - target_col.get_g()) > 0.02f
			 || std::fabs(c.get_b() - target_col.get_b()) > 0.02f)
				continue;
			std::vector<BLinePoint> ex_pts;
			bool ex_loop = false;
			if (read_bline(existing, ci->get_time(), ex_pts, ex_loop) && !ex_loop && ex_pts.size() >= 2) {
				if ((ex_pts.back().get_vertex() - bline.front().get_vertex()).mag() < 0.25) {
					for (size_t k = 1; k < bline.size(); ++k)
						ex_pts.push_back(bline[k]);
					write_bline(ci, existing, ex_pts, false);
					return existing;
				}
			}
		}
	}

	if (make_region) {
		Layer::Handle reg = ci->add_layer_to("region", canvas, 0);
		if (reg) {
			reg->set_description(description + " Region");
			reg->set_param("color", ValueBase(synfigapp::Main::get_fill_color()));
			write_bline(ci, reg, bline, loop);
			created = reg;
		}
	}

	if (make_outline) {
		Layer::Handle out = ci->add_layer_to("advanced_outline", canvas, 0);
		if (out) {
			out->set_description(description);
			out->set_param("color", ValueBase(synfigapp::Main::get_outline_color()));
			out->set_param("width", ValueBase(Real(std::max(1e-4, width))));
			apply_cap_and_join(out, start_tip, end_tip, join_style);
			write_bline(ci, out, bline, loop);
			created = out;
		}
	}

	return created;
}

/* === VectorEditTools ===================================================== */

bool
VectorEditTools::point_in_polygon(const Point& p, const std::vector<Point>& poly)
{
	if (poly.size() < 3)
		return false;
	bool inside = false;
	const size_t n = poly.size();
	for (size_t i = 0, j = n - 1; i < n; j = i++) {
		const double xi = poly[i][0], yi = poly[i][1];
		const double xj = poly[j][0], yj = poly[j][1];
		const bool intersect = ((yi > p[1]) != (yj > p[1]))
			&& (p[0] < (xj - xi) * (p[1] - yi) / ((yj - yi) + 1e-18) + xi);
		if (intersect)
			inside = !inside;
	}
	return inside;
}

std::set<int>
VectorEditTools::select_points_in_lasso(
	const std::vector<BLinePoint>& bline,
	const Point& origin,
	const std::vector<Point>& lasso_poly,
	const std::set<int>& existing_selection,
	bool additive_shift)
{
	std::set<int> out = additive_shift ? existing_selection : std::set<int>();
	for (size_t i = 0; i < bline.size(); ++i) {
		if (point_in_polygon(bline[i].get_vertex() + origin, lasso_poly))
			out.insert(static_cast<int>(i));
	}
	return out;
}

bool
VectorEditTools::transform_selected_points(
	const etl::handle<CanvasInterface>& ci,
	const Layer::Handle& layer,
	const std::set<int>& selected_indices,
	const Point& pivot,
	double scale_x,
	double scale_y,
	double angle_deg,
	const Vector& translate)
{
	if (!layer || selected_indices.empty())
		return false;
	const Time t = ci ? ci->get_time() : Time(0);
	std::vector<BLinePoint> pts;
	bool loop = false;
	if (!read_bline(layer, t, pts, loop))
		return false;

	const Point origin = layer->get_param("origin").get(Point());
	const double rad = angle_deg * kPi / 180.0;
	const double cs = std::cos(rad);
	const double sn = std::sin(rad);

	auto xform_vec = [&](const Vector& v) -> Vector {
		const double sx = v[0] * scale_x;
		const double sy = v[1] * scale_y;
		return Vector(sx * cs - sy * sn, sx * sn + sy * cs);
	};

	bool modified = false;
	for (std::set<int>::const_iterator it = selected_indices.begin(); it != selected_indices.end(); ++it) {
		const int idx = *it;
		if (idx < 0 || idx >= static_cast<int>(pts.size()))
			continue;
		const Point world = pts[idx].get_vertex() + origin;
		const Point moved = pivot + xform_vec(world - pivot) + translate;
		pts[idx].set_vertex(moved - origin);
		pts[idx].set_tangent1(xform_vec(pts[idx].get_tangent1()));
		pts[idx].set_tangent2(xform_vec(pts[idx].get_tangent2()));
		modified = true;
	}
	if (!modified)
		return false;

	std::unique_ptr<Action::PassiveGrouper> group;
	if (ci && ci->get_instance())
		group.reset(new Action::PassiveGrouper(ci->get_instance().get(), _("Transform Selected Contour Points")));
	return write_bline(ci, layer, pts, loop);
}

Layer::Handle
VectorEditTools::convert_contour_to_centerline(
	const etl::handle<CanvasInterface>& ci,
	const Layer::Handle& contour_layer)
{
	if (!ci || !contour_layer || !contour_layer->get_canvas())
		return Layer::Handle();

	const Time t = ci->get_time();
	std::vector<BLinePoint> poly;
	bool loop = false;
	if (!read_bline(contour_layer, t, poly, loop) || poly.size() < 4)
		return Layer::Handle();

	// Fold opposing contour halves (i vs N-1-i) to compute medial centerline & local thickness
	const size_t n = poly.size();
	const size_t half = n / 2;
	std::vector<BLinePoint> center_pts;
	center_pts.reserve(half);
	double max_thick = 1e-4;
	std::vector<double> thicks(half, 0.0);

	for (size_t i = 0; i < half; ++i) {
		const Point a = poly[i].get_vertex();
		const Point b = poly[n - 1 - i].get_vertex();
		const Point mid = (a + b) * 0.5;
		const double dist = (a - b).mag();
		thicks[i] = dist;
		max_thick = std::max(max_thick, dist);

		BLinePoint bp;
		bp.set_vertex(mid);
		bp.set_width(1.0f);
		center_pts.push_back(bp);
	}

	for (size_t i = 0; i < center_pts.size(); ++i) {
		center_pts[i].set_width(static_cast<float>(std::max(0.05, thicks[i] / max_thick)));
		Vector tan(0.0, 0.0);
		if (i > 0 && i + 1 < center_pts.size())
			tan = (center_pts[i + 1].get_vertex() - center_pts[i - 1].get_vertex()) * 0.5;
		else if (i + 1 < center_pts.size())
			tan = center_pts[i + 1].get_vertex() - center_pts[i].get_vertex();
		else if (i > 0)
			tan = center_pts[i].get_vertex() - center_pts[i - 1].get_vertex();
		center_pts[i].set_tangent(tan);
	}

	std::unique_ptr<Action::PassiveGrouper> group;
	if (ci->get_instance())
		group.reset(new Action::PassiveGrouper(ci->get_instance().get(), _("Convert to Centerline")));

	Canvas::Handle canvas = contour_layer->get_canvas();
	Layer::Handle cl = ci->add_layer_to("advanced_outline", canvas, contour_layer->get_depth());
	if (!cl)
		return Layer::Handle();
	cl->set_description(contour_layer->get_description() + " Centerline");
	cl->set_param("color", contour_layer->get_param("color"));
	cl->set_param("origin", contour_layer->get_param("origin"));
	cl->set_param("width", ValueBase(Real(max_thick)));
	write_bline(ci, cl, center_pts, false);
	return cl;
}

bool
VectorEditTools::add_width_point(
	const etl::handle<CanvasInterface>& ci,
	const Layer::Handle& layer,
	double norm_pos,
	double width)
{
	if (!layer)
		return false;
	const double pos = std::max(0.0, std::min(1.0, norm_pos));
	const double w = std::max(0.02, width);
	const Time t = ci ? ci->get_time() : Time(0);

	std::unique_ptr<Action::PassiveGrouper> group;
	if (ci && ci->get_instance())
		group.reset(new Action::PassiveGrouper(ci->get_instance().get(), _("Add Width Point")));

	if (layer->get_name() == "advanced_outline") {
		ValueBase vb = layer->get_param("wplist");
		if (layer->dynamic_param_list().count("wplist"))
			vb = (*layer->dynamic_param_list().at("wplist"))(t);
		std::vector<WidthPoint> wps;
		if (vb.get_type() == type_list)
			wps = vb.get_list_of(WidthPoint());
		wps.push_back(WidthPoint(pos, w));
		std::sort(wps.begin(), wps.end(), [](const WidthPoint& a, const WidthPoint& b) {
			return a.get_position() < b.get_position();
		});
		ValueBase new_vb;
		new_vb.set_list_of(wps);
		layer->disconnect_dynamic_param("wplist");
		const bool ok = layer->set_param("wplist", new_vb);
		if (ci && ok)
			ci->signal_layer_param_changed()(layer, "wplist");
		return ok;
	}

	// For outline / lullaby_textured_outline: insert an interpolated BLinePoint at pos
	std::vector<BLinePoint> pts;
	bool loop = false;
	if (!read_bline(layer, t, pts, loop) || pts.size() < 2)
		return false;

	const double scaled = pos * static_cast<double>(pts.size() - 1);
	const size_t seg = std::min(pts.size() - 2, static_cast<size_t>(std::floor(scaled)));
	const float frac = static_cast<float>(scaled - static_cast<double>(seg));
	const BLinePoint& p0 = pts[seg];
	const BLinePoint& p1 = pts[seg + 1];
	hermite<Vector> curve(p0.get_vertex(), p1.get_vertex(), p0.get_tangent2(), p1.get_tangent1());

	BLinePoint np;
	np.set_vertex(curve(frac));
	np.set_tangent(curve.derivative(frac) * 0.5);
	np.set_width(static_cast<float>(w));
	pts.insert(pts.begin() + static_cast<ptrdiff_t>(seg + 1), np);
	return write_bline(ci, layer, pts, loop);
}

bool
VectorEditTools::adjust_width_sides(
	const etl::handle<CanvasInterface>& ci,
	const Layer::Handle& layer,
	int point_index,
	double delta_left,
	double delta_right,
	bool symmetric_shift)
{
	if (!layer)
		return false;
	const Time t = ci ? ci->get_time() : Time(0);
	std::vector<BLinePoint> pts;
	bool loop = false;
	if (!read_bline(layer, t, pts, loop))
		return false;
	if (point_index < 0 || point_index >= static_cast<int>(pts.size()))
		return false;

	const double base_w = std::max(1e-4, std::fabs(layer->get_param("width").get(Real())));
	const double dl = delta_left;
	const double dr = symmetric_shift ? delta_left : delta_right;

	// Total width changes by (dl + dr), while asymmetric shift offsets vertex along normal by 0.5*(dl - dr)*base_w
	const double old_w = static_cast<double>(pts[point_index].get_width());
	const double new_w = std::max(0.02, old_w + (dl + dr));
	pts[point_index].set_width(static_cast<float>(new_w));

	const double asym = dl - dr;
	if (std::fabs(asym) > 1e-6) {
		Vector tan = pts[point_index].get_tangent1() + pts[point_index].get_tangent2();
		if (tan.mag_squared() < 1e-9 && point_index + 1 < static_cast<int>(pts.size()))
			tan = pts[point_index + 1].get_vertex() - pts[point_index].get_vertex();
		if (tan.mag_squared() < 1e-9 && point_index > 0)
			tan = pts[point_index].get_vertex() - pts[point_index - 1].get_vertex();
		const double len = tan.mag();
		const Vector normal = (len > 1e-9) ? Vector(-tan[1] / len, tan[0] / len) : Vector(0.0, 1.0);
		pts[point_index].set_vertex(pts[point_index].get_vertex() + normal * (0.5 * asym * base_w));
	}

	std::unique_ptr<Action::PassiveGrouper> group;
	if (ci && ci->get_instance())
		group.reset(new Action::PassiveGrouper(ci->get_instance().get(), _("Adjust Pencil Width Sides")));
	return write_bline(ci, layer, pts, loop);
}

int
VectorEditTools::apply_perspective_to_layers(
	const etl::handle<CanvasInterface>& ci,
	const std::vector<Layer::Handle>& layers,
	const Point src_quad[4],
	const Point dst_quad[4])
{
	if (layers.empty())
		return 0;
	std::unique_ptr<Action::PassiveGrouper> group;
	if (ci && ci->get_instance())
		group.reset(new Action::PassiveGrouper(ci->get_instance().get(), _("Perspective Distort")));

	int count = 0;
	for (size_t i = 0; i < layers.size(); ++i) {
		if (PencilEditEngine::distort_stroke_quad(ci, layers[i], src_quad, dst_quad, true))
			++count;
	}
	return count;
}

Layer::Handle
VectorEditTools::edit_shape_gradient(
	const etl::handle<CanvasInterface>& ci,
	const Layer::Handle& shape_layer,
	const Point& p1,
	const Point& p2,
	bool radial,
	const Gradient& gradient)
{
	if (!ci || !shape_layer || !shape_layer->get_canvas())
		return Layer::Handle();

	std::unique_ptr<Action::PassiveGrouper> group;
	if (ci->get_instance())
		group.reset(new Action::PassiveGrouper(ci->get_instance().get(), _("Edit Shape Gradient")));

	Canvas::Handle canvas = shape_layer->get_canvas();
	const int depth = shape_layer->get_depth();
	const String target_type = radial ? String("radial_gradient") : String("linear_gradient");

	// Reuse existing Onto gradient directly above shape_layer if present
	Layer::Handle grad_layer;
	if (depth > 0) {
		Canvas::const_iterator it = canvas->begin();
		std::advance(it, depth - 1);
		if (it != canvas->end() && *it && (*it)->get_name() == target_type
		 && (*it)->get_param("blend_method").get(int()) == Color::BLEND_ONTO)
			grad_layer = *it;
	}

	if (!grad_layer) {
		grad_layer = ci->add_layer_to(target_type, canvas, depth);
		if (!grad_layer)
			return Layer::Handle();
		grad_layer->set_description(shape_layer->get_description() + " Gradient");
		grad_layer->set_param("blend_method", ValueBase(int(Color::BLEND_ONTO)));
	}

	grad_layer->set_param("gradient", ValueBase(gradient));
	if (radial) {
		grad_layer->set_param("center", ValueBase(p1));
		grad_layer->set_param("radius", ValueBase(Real(std::max(1e-4, (p2 - p1).mag()))));
	} else {
		grad_layer->set_param("p1", ValueBase(p1));
		grad_layer->set_param("p2", ValueBase(p2));
	}
	ci->signal_layer_param_changed()(grad_layer, "gradient");
	return grad_layer;
}

bool
VectorEditTools::reorder_layers(
	const etl::handle<CanvasInterface>& ci,
	const std::vector<Layer::Handle>& layers,
	ZOrderOperation op)
{
	if (!ci || layers.empty())
		return false;

	std::unique_ptr<Action::PassiveGrouper> group;
	if (ci->get_instance())
		group.reset(new Action::PassiveGrouper(ci->get_instance().get(), _("Reorder Artwork Layers")));

	bool any = false;
	for (size_t i = 0; i < layers.size(); ++i) {
		const Layer::Handle& layer = layers[i];
		if (!layer || !layer->get_canvas())
			continue;
		Canvas::Handle canvas = layer->get_canvas();
		const int count = static_cast<int>(canvas->size());
		if (count <= 1)
			continue;
		const int cur = layer->get_depth();
		int target = cur;
		switch (op) {
		case ZORDER_BRING_TO_FRONT: target = 0; break;
		case ZORDER_BRING_FORWARD:  target = std::max(0, cur - 1); break;
		case ZORDER_SEND_BACKWARD:  target = std::min(count - 1, cur + 1); break;
		case ZORDER_SEND_TO_BACK:   target = count - 1; break;
		}
		if (target == cur)
			continue;

		Action::Handle act = Action::create("LayerMove");
		if (act) {
			act->set_param("canvas", canvas);
			act->set_param("canvas_interface", ci);
			act->set_param("layer", layer);
			act->set_param("new_index", target);
			if (act->is_ready() && ci->get_instance() && ci->get_instance()->perform_action(act))
				any = true;
		}
	}
	return any;
}

int
VectorEditTools::smooth_selected_strokes(
	const etl::handle<CanvasInterface>& ci,
	const std::vector<Layer::Handle>& layers,
	double strength)
{
	if (layers.empty())
		return 0;

	std::unique_ptr<Action::PassiveGrouper> group;
	if (ci && ci->get_instance())
		group.reset(new Action::PassiveGrouper(ci->get_instance().get(), _("Smooth Selected Strokes")));

	const Time t = ci ? ci->get_time() : Time(0);
	int count = 0;
	for (size_t li = 0; li < layers.size(); ++li) {
		const Layer::Handle& layer = layers[li];
		std::vector<BLinePoint> pts;
		bool loop = false;
		if (!read_bline(layer, t, pts, loop) || pts.size() < 3)
			continue;

		std::list<Point> pos_list;
		std::list<Real> w_list;
		for (size_t i = 0; i < pts.size(); ++i) {
			pos_list.push_back(pts[i].get_vertex());
			w_list.push_back(pts[i].get_width());
		}
		StrokeSmoother::smooth_centerline(pos_list, strength);
		StrokeSmoother::smooth_contour(w_list, strength);

		std::list<Point>::const_iterator pit = pos_list.begin();
		std::list<Real>::const_iterator wit = w_list.begin();
		for (size_t i = 0; i < pts.size(); ++i, ++pit, ++wit) {
			pts[i].set_vertex(*pit);
			pts[i].set_width(static_cast<float>(*wit));
		}
		// Recompute smooth Catmull-Rom tangents
		for (size_t i = 0; i < pts.size(); ++i) {
			const Point prev = (i > 0) ? pts[i - 1].get_vertex() : (loop ? pts.back().get_vertex() : pts[i].get_vertex());
			const Point next = (i + 1 < pts.size()) ? pts[i + 1].get_vertex() : (loop ? pts.front().get_vertex() : pts[i].get_vertex());
			pts[i].set_tangent((next - prev) * 0.5);
		}
		if (write_bline(ci, layer, pts, loop))
			++count;
	}
	return count;
}

int
VectorEditTools::step_transform_layers(
	const etl::handle<CanvasInterface>& ci,
	const std::vector<Layer::Handle>& layers,
	StepTransformOp op)
{
	if (layers.empty())
		return 0;

	const Time t = ci ? ci->get_time() : Time(0);
	// Compute shared pivot across all selected layers
	bool has_bounds = false;
	double minx = 0, maxx = 0, miny = 0, maxy = 0;
	for (size_t li = 0; li < layers.size(); ++li) {
		std::vector<BLinePoint> pts;
		bool loop = false;
		if (!read_bline(layers[li], t, pts, loop))
			continue;
		const Point origin = layers[li]->get_param("origin").get(Point());
		for (size_t i = 0; i < pts.size(); ++i) {
			const Point w = pts[i].get_vertex() + origin;
			if (!has_bounds) {
				minx = maxx = w[0];
				miny = maxy = w[1];
				has_bounds = true;
			} else {
				minx = std::min(minx, double(w[0]));
				maxx = std::max(maxx, double(w[0]));
				miny = std::min(miny, double(w[1]));
				maxy = std::max(maxy, double(w[1]));
			}
		}
	}
	if (!has_bounds)
		return 0;

	const Point pivot((minx + maxx) * 0.5, (miny + maxy) * 0.5);
	double sx = 1.0, sy = 1.0, ang = 0.0;
	switch (op) {
	case STEP_FLIP_HORIZONTAL: sx = -1.0; break;
	case STEP_FLIP_VERTICAL:   sy = -1.0; break;
	case STEP_ROTATE_90_CW:    ang = -90.0; break;
	case STEP_ROTATE_90_CCW:   ang = 90.0; break;
	case STEP_ROTATE_180:      ang = 180.0; break;
	}

	std::unique_ptr<Action::PassiveGrouper> group;
	if (ci && ci->get_instance())
		group.reset(new Action::PassiveGrouper(ci->get_instance().get(), _("Transform Selected Artwork")));

	int count = 0;
	for (size_t li = 0; li < layers.size(); ++li) {
		std::vector<BLinePoint> pts;
		bool loop = false;
		if (!read_bline(layers[li], t, pts, loop))
			continue;
		std::set<int> all_idx;
		for (size_t i = 0; i < pts.size(); ++i)
			all_idx.insert(static_cast<int>(i));
		if (transform_selected_points(ci, layers[li], all_idx, pivot, sx, sy, ang))
			++count;
	}
	return count;
}

int
VectorEditTools::apply_text_style_to_layers(
	const etl::handle<CanvasInterface>& ci,
	const std::vector<Layer::Handle>& layers,
	const TextStyleParams& style)
{
	if (layers.empty())
		return 0;

	std::unique_ptr<Action::PassiveGrouper> group;
	if (ci && ci->get_instance())
		group.reset(new Action::PassiveGrouper(ci->get_instance().get(), _("Edit Text Style")));

	int count = 0;
	for (size_t i = 0; i < layers.size(); ++i) {
		const Layer::Handle& layer = layers[i];
		if (!layer || layer->get_name() != "text")
			continue;

		auto set_p = [&](const String& pname, const ValueBase& val) {
			if (ci)
				ci->change_value(ValueDesc(layer, pname), val);
			else
				layer->set_param(pname, val);
		};

		if (style.set_family)
			set_p("family", ValueBase(style.family));
		if (style.set_bold)
			set_p("weight", ValueBase(int(style.bold ? 700 : 400)));
		if (style.set_italic)
			set_p("style", ValueBase(int(style.italic ? 2 : 0)));
		if (style.set_alignment) {
			Vector orient = layer->get_param("orient").get(Vector());
			orient[0] = (style.alignment == 0) ? 0.0 : (style.alignment == 2 ? 1.0 : 0.5);
			set_p("orient", ValueBase(orient));
		}
		if (style.set_kerning)
			set_p("kerning", ValueBase(Real(style.kerning)));
		if (style.set_auto_kern)
			set_p("use_kerning", ValueBase(bool(style.auto_kern)));
		if (style.set_indent)
			set_p("indent", ValueBase(Real(style.indent)));
		if (style.set_line_spacing)
			set_p("vcompress", ValueBase(Real(std::max(0.1, style.line_spacing))));

		++count;
	}
	return count;
}
