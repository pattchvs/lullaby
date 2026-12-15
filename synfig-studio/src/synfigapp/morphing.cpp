/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/morphing.cpp
**	\brief T7.7 Vector Drawing Morphing Engine implementation.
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

#include "morphing.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/layers/layer_switch.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_bline.h>
#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/localization.h>
#include <synfigapp/paintbucket.h>

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

static double clamp01(double v)
{
	return std::max(0.0, std::min(1.0, v));
}

static double cubic_bezier_1d(double t, double p1, double p2)
{
	const double mt = 1.0 - t;
	return 3.0 * mt * mt * t * p1 + 3.0 * mt * t * t * p2 + t * t * t;
}

static double cubic_bezier_1d_deriv(double t, double p1, double p2)
{
	const double mt = 1.0 - t;
	return 3.0 * mt * mt * p1 + 6.0 * mt * t * (p2 - p1) + 3.0 * t * t * (1.0 - p2);
}

static Point eval_bline_segment(const BLinePoint& a, const BLinePoint& b, double t)
{
	const Point p0 = a.get_vertex();
	const Point p3 = b.get_vertex();
	const Point p1 = p0 + a.get_tangent2() / 3.0;
	const Point p2 = p3 - b.get_tangent1() / 3.0;
	const double mt = 1.0 - t;
	return p0 * (mt * mt * mt)
		+ p1 * (3.0 * mt * mt * t)
		+ p2 * (3.0 * mt * t * t)
		+ p3 * (t * t * t);
}

static double contour_signed_area(const std::vector<BLinePoint>& pts)
{
	if (pts.size() < 3)
		return 0.0;
	double a = 0.0;
	for (size_t i = 0; i < pts.size(); ++i) {
		const Point& p = pts[i].get_vertex();
		const Point& q = pts[(i + 1) % pts.size()].get_vertex();
		a += p[0] * q[1] - q[0] * p[1];
	}
	return 0.5 * a;
}

static std::vector<BLinePoint> reverse_contour(const std::vector<BLinePoint>& pts)
{
	std::vector<BLinePoint> rev(pts.rbegin(), pts.rend());
	for (size_t i = 0; i < rev.size(); ++i) {
		const Vector t1 = rev[i].get_tangent1();
		const Vector t2 = rev[i].get_tangent2();
		rev[i].set_tangent1(-t2);
		rev[i].set_tangent2(-t1);
	}
	return rev;
}

static void recompute_smooth_tangents(std::vector<BLinePoint>& pts, bool loop)
{
	const size_t n = pts.size();
	if (n < 2) return;
	for (size_t i = 0; i < n; ++i) {
		const Point& cur = pts[i].get_vertex();
		Point prev = cur, next = cur;
		if (loop) {
			prev = pts[(i + n - 1) % n].get_vertex();
			next = pts[(i + 1) % n].get_vertex();
		} else {
			prev = (i > 0) ? pts[i - 1].get_vertex() : cur;
			next = (i + 1 < n) ? pts[i + 1].get_vertex() : cur;
		}
		const Vector tan = (next - prev) * 0.5;
		pts[i].set_split_tangent_both(false);
		pts[i].set_tangent(tan);
	}
}

static void sample_polyline_from_bline(
	const std::vector<BLinePoint>& pts,
	bool loop,
	std::vector<Point>& out_poly,
	std::vector<double>& out_cumlen)
{
	out_poly.clear();
	out_cumlen.clear();
	if (pts.empty())
		return;
	const size_t segs = loop ? pts.size() : (pts.size() > 1 ? pts.size() - 1 : 0);
	const int sub = 12;
	out_poly.reserve(segs * sub + 1);
	out_cumlen.reserve(segs * sub + 1);
	out_poly.push_back(pts[0].get_vertex());
	out_cumlen.push_back(0.0);

	double total = 0.0;
	for (size_t s = 0; s < segs; ++s) {
		const BLinePoint& a = pts[s];
		const BLinePoint& b = pts[(s + 1) % pts.size()];
		for (int k = 1; k <= sub; ++k) {
			const Point p = eval_bline_segment(a, b, double(k) / double(sub));
			total += (p - out_poly.back()).mag();
			out_poly.push_back(p);
			out_cumlen.push_back(total);
		}
	}
}

static Point sample_poly_at_u(
	const std::vector<Point>& poly,
	const std::vector<double>& cumlen,
	double u)
{
	if (poly.empty()) return Point(0, 0);
	const double total = cumlen.back();
	if (total < 1e-9) return poly.front();
	const double target = clamp01(u) * total;
	std::vector<double>::const_iterator it = std::lower_bound(cumlen.begin(), cumlen.end(), target);
	if (it == cumlen.begin()) return poly.front();
	if (it == cumlen.end()) return poly.back();
	const size_t idx = static_cast<size_t>(it - cumlen.begin());
	const double d0 = cumlen[idx - 1];
	const double d1 = cumlen[idx];
	const double frac = (d1 - d0 > 1e-9) ? (target - d0) / (d1 - d0) : 0.0;
	return poly[idx - 1] * (1.0 - frac) + poly[idx] * frac;
}

static bool remove_layer_undoable(CanvasInterface& ci, const Layer::Handle& layer)
{
	if (!layer || !layer->get_canvas() || !ci.get_instance())
		return false;
	Action::Handle act = Action::create("LayerRemove");
	if (!act) return false;
	act->set_param("canvas", layer->get_canvas());
	act->set_param("canvas_interface", etl::handle<CanvasInterface>(&ci));
	act->set_param("layer", layer);
	return act->is_ready() && ci.get_instance()->perform_action(act);
}

static Layer::Handle create_vector_layer_from_shape(
	CanvasInterface& ci,
	const Canvas::Handle& target_canvas,
	const MorphShape& shape,
	const String& description,
	bool flatten_holes)
{
	const String layer_type = shape.is_outline ? "outline" : "region";
	Layer::Handle layer = ci.layer_create(layer_type, target_canvas);
	if (!layer)
		return Layer::Handle();
	layer->set_description(description);
	layer->disconnect_dynamic_param("bline");
	layer->disconnect_dynamic_param("width");
	layer->set_param("color", ValueBase(shape.color));
	layer->set_param("origin", ValueBase(shape.origin));
	if (shape.is_outline)
		layer->set_param("width", ValueBase(shape.width));

	std::vector<BLinePoint> final_pts = shape.contour;
	if (!shape.is_outline && shape.loop && flatten_holes && !shape.holes.empty())
		final_pts = MorphingEngine::flatten_with_holes(shape.contour, shape.holes);

	ValueBase vb;
	vb.set_list_of(final_pts);
	vb.set_loop(shape.loop);
	layer->set_param("bline", vb);
	ValueNode_BLine::Handle vn(ValueNode_BLine::create(vb, target_canvas));
	vn->set_loop(shape.loop);
	layer->connect_dynamic_param("bline", ValueNode::LooseHandle(vn));
	return layer;
}

} // anonymous namespace

/* === MorphVelocityCurve ================================================== */

MorphVelocityCurve::MorphVelocityCurve(MorphEasePreset p)
{
	*this = from_preset(p);
}

MorphVelocityCurve
MorphVelocityCurve::from_preset(MorphEasePreset p)
{
	MorphVelocityCurve c(0.0, 0.0, 1.0, 1.0);
	c.preset = p;
	switch (p) {
	case MORPH_EASE_LINEAR: c.x1 = 0.0;  c.y1 = 0.0; c.x2 = 1.0;  c.y2 = 1.0; break;
	case MORPH_EASE_IN:     c.x1 = 0.42; c.y1 = 0.0; c.x2 = 1.0;  c.y2 = 1.0; break;
	case MORPH_EASE_OUT:    c.x1 = 0.0;  c.y1 = 0.0; c.x2 = 0.58; c.y2 = 1.0; break;
	case MORPH_EASE_IN_OUT: c.x1 = 0.42; c.y1 = 0.0; c.x2 = 0.58; c.y2 = 1.0; break;
	case MORPH_EASE_CUSTOM: break;
	}
	return c;
}

double
MorphVelocityCurve::evaluate(double u) const
{
	u = clamp01(u);
	if (u <= 0.0) return 0.0;
	if (u >= 1.0) return 1.0;
	if (preset == MORPH_EASE_LINEAR)
		return u;

	// Solve cubic_bezier_1d(t, x1, x2) == u with Newton-Raphson + bisection fallback
	double t = u;
	for (int iter = 0; iter < 12; ++iter) {
		const double x = cubic_bezier_1d(t, x1, x2) - u;
		if (std::fabs(x) < 1e-6) break;
		const double dx = cubic_bezier_1d_deriv(t, x1, x2);
		if (std::fabs(dx) < 1e-6) break;
		t = clamp01(t - x / dx);
	}
	return clamp01(cubic_bezier_1d(t, y1, y2));
}

/* === MorphingEngine ====================================================== */

MorphingEngine&
MorphingEngine::instance()
{
	static MorphingEngine eng;
	return eng;
}

String
MorphingEngine::alloc_id()
{
	char buf[32];
	std::snprintf(buf, sizeof(buf), "morph_%d", next_id_++);
	return String(buf);
}

int
MorphingEngine::find_index(const String& id) const
{
	for (size_t i = 0; i < sequences_.size(); ++i)
		if (sequences_[i].id == id)
			return static_cast<int>(i);
	return -1;
}

const MorphSequence*
MorphingEngine::find_sequence(const String& id) const
{
	const int idx = find_index(id);
	return idx >= 0 ? &sequences_[static_cast<size_t>(idx)] : nullptr;
}

bool
MorphingEngine::extract_shape(const Layer::Handle& layer, Time t, MorphShape& out)
{
	if (!layer)
		return false;
	const String name = layer->get_name();
	const bool is_outline = (name == "outline" || name == "advanced_outline" || name == "lullaby_textured_outline");
	const bool is_region = (name == "region");
	if (!is_outline && !is_region)
		return false;

	ValueBase vb = layer->dynamic_param_list().count("bline")
		? (*layer->dynamic_param_list().at("bline"))(t)
		: layer->get_param("bline");
	if (vb.get_type() != type_list)
		return false;

	std::vector<BLinePoint> pts = vb.get_list_of(BLinePoint());
	if (pts.size() < 2)
		return false;

	out = MorphShape();
	out.contour = pts;
	out.loop = is_region ? true : vb.get_loop();
	out.is_outline = is_outline;
	ValueBase col_vb = layer->get_param("color");
	if (col_vb.get_type() == type_color)
		out.color = col_vb.get(Color());
	ValueBase org_vb = layer->get_param("origin");
	if (org_vb.get_type() == type_vector)
		out.origin = org_vb.get(Point());
	if (is_outline) {
		ValueBase w_vb = layer->get_param("width");
		if (w_vb.get_type() == type_real)
			out.width = w_vb.get(Real());
	}
	return true;
}

void
MorphingEngine::add_hole(MorphShape& shape, const std::vector<BLinePoint>& hole_loop)
{
	if (hole_loop.size() >= 3)
		shape.holes.push_back(hole_loop);
}

std::vector<BLinePoint>
MorphingEngine::resample_contour(const std::vector<BLinePoint>& pts, bool loop, int target_count)
{
	const int n = std::max(3, target_count);
	std::vector<Point> poly;
	std::vector<double> cumlen;
	sample_polyline_from_bline(pts, loop, poly, cumlen);

	std::vector<BLinePoint> out(static_cast<size_t>(n));
	for (int i = 0; i < n; ++i) {
		const double u = loop ? (double(i) / double(n)) : (double(i) / double(n - 1));
		out[static_cast<size_t>(i)].set_vertex(sample_poly_at_u(poly, cumlen, u));
		out[static_cast<size_t>(i)].set_width(1.0f);
	}
	recompute_smooth_tangents(out, loop);
	return out;
}

void
MorphingEngine::align_contours(
	const std::vector<BLinePoint>& src_in,
	const std::vector<BLinePoint>& dst_in,
	bool loop,
	int target_count,
	const std::vector<MorphHint>& hints,
	std::vector<BLinePoint>& out_src,
	std::vector<BLinePoint>& out_dst)
{
	const int n = std::max(6, target_count > 0 ? target_count
		: std::max(24, static_cast<int>(std::max(src_in.size(), dst_in.size())) * 2));

	std::vector<BLinePoint> dst_oriented = dst_in;
	if (loop && contour_signed_area(src_in) * contour_signed_area(dst_in) < 0.0)
		dst_oriented = reverse_contour(dst_in);

	// Hint-guided piecewise resampling when hints are supplied
	if (!hints.empty()) {
		std::vector<MorphHint> sorted = hints;
		std::sort(sorted.begin(), sorted.end(), [](const MorphHint& a, const MorphHint& b) {
			return a.source_u < b.source_u;
		});

		std::vector<Point> spoly, dpoly;
		std::vector<double> scum, dcum;
		sample_polyline_from_bline(src_in, loop, spoly, scum);
		sample_polyline_from_bline(dst_oriented, loop, dpoly, dcum);

		std::vector<std::pair<double, double> > anchors;
		if (!loop) {
			anchors.push_back(std::make_pair(0.0, 0.0));
			for (size_t i = 0; i < sorted.size(); ++i)
				anchors.push_back(std::make_pair(clamp01(sorted[i].source_u), clamp01(sorted[i].target_u)));
			anchors.push_back(std::make_pair(1.0, 1.0));
		} else {
			for (size_t i = 0; i < sorted.size(); ++i)
				anchors.push_back(std::make_pair(clamp01(sorted[i].source_u), clamp01(sorted[i].target_u)));
			anchors.push_back(std::make_pair(anchors.front().first + 1.0, anchors.front().second + 1.0));
		}

		out_src.clear();
		out_dst.clear();
		const size_t segs = anchors.size() - 1;
		for (size_t s = 0; s < segs; ++s) {
			const int seg_pts = std::max(1, static_cast<int>(std::round(double(n) / double(segs))));
			for (int k = 0; k < seg_pts; ++k) {
				const double f = double(k) / double(seg_pts);
				double su = anchors[s].first + (anchors[s + 1].first - anchors[s].first) * f;
				double du = anchors[s].second + (anchors[s + 1].second - anchors[s].second) * f;
				if (loop) {
					su = std::fmod(su + 1.0, 1.0);
					du = std::fmod(du + 1.0, 1.0);
				}
				BLinePoint bs, bd;
				bs.set_vertex(sample_poly_at_u(spoly, scum, su)); bs.set_width(1.0f);
				bd.set_vertex(sample_poly_at_u(dpoly, dcum, du)); bd.set_width(1.0f);
				out_src.push_back(bs);
				out_dst.push_back(bd);
			}
		}
		if (!loop) {
			BLinePoint bs, bd;
			bs.set_vertex(sample_poly_at_u(spoly, scum, 1.0)); bs.set_width(1.0f);
			bd.set_vertex(sample_poly_at_u(dpoly, dcum, 1.0)); bd.set_width(1.0f);
			out_src.push_back(bs);
			out_dst.push_back(bd);
		}
		recompute_smooth_tangents(out_src, loop);
		recompute_smooth_tangents(out_dst, loop);
		return;
	}

	out_src = resample_contour(src_in, loop, n);
	out_dst = resample_contour(dst_oriented, loop, n);

	// For closed contours, pick optimal cyclic shift minimizing squared vertex travel distance
	if (loop && !out_src.empty() && out_src.size() == out_dst.size()) {
		const size_t sz = out_src.size();
		size_t best_shift = 0;
		double best_cost = 1e30;
		for (size_t sh = 0; sh < sz; ++sh) {
			double cost = 0.0;
			for (size_t i = 0; i < sz; ++i) {
				const Vector d = out_src[i].get_vertex() - out_dst[(i + sh) % sz].get_vertex();
				cost += d.mag_squared();
			}
			if (cost < best_cost) {
				best_cost = cost;
				best_shift = sh;
			}
		}
		if (best_shift != 0) {
			std::vector<BLinePoint> shifted(sz);
			for (size_t i = 0; i < sz; ++i)
				shifted[i] = out_dst[(i + best_shift) % sz];
			out_dst.swap(shifted);
		}
	}
}

MorphShape
MorphingEngine::interpolate_shape(
	const MorphShape& src,
	const MorphShape& dst,
	double progress,
	int sample_count,
	const std::vector<MorphHint>& hints)
{
	const double p = clamp01(progress);
	MorphShape out;
	out.loop = src.loop;
	out.is_outline = src.is_outline;
	out.width = src.width * (1.0 - p) + dst.width * p;
	out.origin = src.origin * (1.0 - p) + dst.origin * p;
	out.color = Color(
		src.color.get_r() * (1.0f - float(p)) + dst.color.get_r() * float(p),
		src.color.get_g() * (1.0f - float(p)) + dst.color.get_g() * float(p),
		src.color.get_b() * (1.0f - float(p)) + dst.color.get_b() * float(p),
		src.color.get_a() * (1.0f - float(p)) + dst.color.get_a() * float(p));

	std::vector<BLinePoint> a, b;
	align_contours(src.contour, dst.contour, src.loop, sample_count, hints, a, b);
	out.contour.resize(a.size());
	for (size_t i = 0; i < a.size(); ++i) {
		BLinePoint bp;
		bp.set_vertex(a[i].get_vertex() * (1.0 - p) + b[i].get_vertex() * p);
		bp.set_tangent1(a[i].get_tangent1() * (1.0 - p) + b[i].get_tangent1() * p);
		bp.set_tangent2(a[i].get_tangent2() * (1.0 - p) + b[i].get_tangent2() * p);
		bp.set_width(a[i].get_width() * float(1.0 - p) + b[i].get_width() * float(p));
		bp.set_split_tangent_both(false);
		out.contour[i] = bp;
	}

	// Interpolate transparent inner holes simultaneously
	const size_t hole_count = std::min(src.holes.size(), dst.holes.size());
	for (size_t h = 0; h < hole_count; ++h) {
		std::vector<BLinePoint> ha, hb;
		align_contours(src.holes[h], dst.holes[h], true, std::max(12, sample_count / 2), std::vector<MorphHint>(), ha, hb);
		std::vector<BLinePoint> hmid(ha.size());
		for (size_t i = 0; i < ha.size(); ++i) {
			BLinePoint bp;
			bp.set_vertex(ha[i].get_vertex() * (1.0 - p) + hb[i].get_vertex() * p);
			bp.set_tangent1(ha[i].get_tangent1() * (1.0 - p) + hb[i].get_tangent1() * p);
			bp.set_tangent2(ha[i].get_tangent2() * (1.0 - p) + hb[i].get_tangent2() * p);
			bp.set_width(1.0f);
			hmid[i] = bp;
		}
		out.holes.push_back(hmid);
	}
	return out;
}

std::vector<BLinePoint>
MorphingEngine::flatten_with_holes(
	const std::vector<BLinePoint>& outer,
	const std::vector<std::vector<BLinePoint> >& holes)
{
	if (holes.empty() || outer.size() < 3)
		return outer;

	// Ensure outer is positive area and every hole has opposite winding before join_loops
	std::vector<BLinePoint> flat = outer;
	const double outer_area = contour_signed_area(flat);
	std::vector<std::vector<BLinePoint> > oriented_holes;
	for (size_t i = 0; i < holes.size(); ++i) {
		if (holes[i].size() < 3) continue;
		std::vector<BLinePoint> h = holes[i];
		if (outer_area * contour_signed_area(h) > 0.0)
			h = reverse_contour(h);
		oriented_holes.push_back(h);
	}
	PaintBucket::join_loops(flat, oriented_holes);
	return flat;
}

Layer::Handle
MorphingEngine::create_morph_layer(
	CanvasInterface& ci,
	const String& name,
	const Canvas::Handle& parent_canvas)
{
	Canvas::Handle target = parent_canvas ? parent_canvas : ci.get_canvas();
	if (!target || !ci.get_instance())
		return Layer::Handle();
	Action::PassiveGrouper group(ci.get_instance().get(), _("Create Morphing Layer"));
	Layer::Handle grp = ci.layer_create("group", target);
	if (!grp) return Layer::Handle();
	grp->set_description("MorphLayer: " + (name.empty() ? String("Layer") : name));
	if (!ci.layer_add_action(grp))
		return Layer::Handle();
	return grp;
}

std::vector<Layer::Handle>
MorphingEngine::list_morph_layers(const Canvas::Handle& canvas)
{
	std::vector<Layer::Handle> out;
	if (!canvas) return out;
	const String prefix = "MorphLayer:";
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		if (*it && (*it)->get_description().compare(0, prefix.size(), prefix) == 0)
			out.push_back(*it);
	}
	return out;
}

bool
MorphingEngine::rebuild_switch_frames(CanvasInterface& ci, MorphSequence& seq)
{
	Layer_Switch::Handle sw = Layer_Switch::Handle::cast_dynamic(seq.switch_layer);
	if (!sw) return false;
	Canvas::Handle sub = sw->get_sub_canvas();
	if (!sub) return false;

	// Clear existing frame layers inside switch
	std::vector<Layer::Handle> existing(sub->begin(), sub->end());
	for (size_t i = 0; i < existing.size(); ++i)
		remove_layer_undoable(ci, existing[i]);

	const float fps = std::max(1.0f, ci.get_canvas()->rend_desc().get_frame_rate());
	const int start_f = std::min(seq.start_frame, seq.end_frame);
	const int end_f = std::max(seq.start_frame, seq.end_frame);
	const int span = std::max(1, end_f - start_f);

	ValueNode_Animated::Handle anim = ValueNode_Animated::create(type_string);
	anim->set_interpolation(INTERPOLATION_CONSTANT);

	for (int f = start_f; f <= end_f; ++f) {
		const double u = double(f - start_f) / double(span);
		const double p = seq.velocity.evaluate(u);
		const MorphShape mid = interpolate_shape(seq.source_shape, seq.target_shape, p, seq.sample_count, seq.hints);

		char fname[32];
		std::snprintf(fname, sizeof(fname), "morph_f%04d", f);
		Layer::Handle frame_layer = create_vector_layer_from_shape(ci, sub, mid, String(fname), seq.flatten_holes);
		if (frame_layer) {
			ci.layer_add_action(frame_layer);
			Waypoint wp(ValueBase(String(fname)), Time(double(f) / double(fps)));
			wp.set_before(INTERPOLATION_CONSTANT);
			wp.set_after(INTERPOLATION_CONSTANT);
			anim->add(wp);
		}
	}

	char init_name[32];
	std::snprintf(init_name, sizeof(init_name), "morph_f%04d", start_f);
	sw->disconnect_dynamic_param("layer_name");
	sw->set_param("layer_name", ValueBase(String(init_name)));
	sw->connect_dynamic_param("layer_name", ValueNode::LooseHandle(anim));
	return true;
}

String
MorphingEngine::create_morphing_from_shapes(
	CanvasInterface& ci,
	const MorphShape& source_shape,
	const MorphShape& target_shape,
	const MorphOptions& opts,
	const String& name)
{
	if (!ci.get_canvas() || !ci.get_instance() || source_shape.contour.size() < 2 || target_shape.contour.size() < 2)
		return String();

	Action::PassiveGrouper group(ci.get_instance().get(), _("Create Morphing"));

	Canvas::Handle dest_canvas = ci.get_canvas();
	Layer::Handle morph_group = opts.target_morph_layer;
	if (morph_group) {
		if (Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(morph_group)) {
			if (pc->get_sub_canvas())
				dest_canvas = pc->get_sub_canvas();
		}
	}

	Layer::Handle sw_layer = ci.layer_create("switch", dest_canvas);
	if (!sw_layer) return String();
	const String seq_id = alloc_id();
	const String label = name.empty() ? ("MorphSequence: " + seq_id) : name;
	sw_layer->set_description(label);
	if (!ci.layer_add_action(sw_layer))
		return String();

	MorphSequence seq;
	seq.id = seq_id;
	seq.name = label;
	seq.start_frame = std::min(opts.start_frame, opts.end_frame);
	seq.end_frame = std::max(opts.start_frame, opts.end_frame);
	seq.sample_count = opts.sample_count > 0 ? opts.sample_count
		: std::max(24, static_cast<int>(std::max(source_shape.contour.size(), target_shape.contour.size())) * 2);
	seq.source_shape = source_shape;
	seq.target_shape = target_shape;
	seq.velocity = opts.velocity;
	seq.hints = opts.hints;
	seq.flatten_holes = opts.flatten_holes;
	seq.switch_layer = sw_layer;
	seq.morph_layer_group = morph_group;

	if (!rebuild_switch_frames(ci, seq))
		return String();

	sequences_.push_back(seq);
	return seq_id;
}

String
MorphingEngine::create_morphing(
	CanvasInterface& ci,
	const Layer::Handle& source_layer,
	const Layer::Handle& target_layer,
	const MorphOptions& opts)
{
	MorphShape src, dst;
	const Time t = ci.get_time();
	if (!extract_shape(source_layer, t, src) || !extract_shape(target_layer, t, dst))
		return String();
	const String nm = "Morph: "
		+ (source_layer->get_description().empty() ? source_layer->get_name() : source_layer->get_description())
		+ " -> "
		+ (target_layer->get_description().empty() ? target_layer->get_name() : target_layer->get_description());
	return create_morphing_from_shapes(ci, src, dst, opts, nm);
}

bool
MorphingEngine::update_velocity_curve(
	CanvasInterface& ci,
	const String& sequence_id,
	const MorphVelocityCurve& new_curve)
{
	const int idx = find_index(sequence_id);
	if (idx < 0 || !ci.get_instance())
		return false;
	Action::PassiveGrouper group(ci.get_instance().get(), _("Update Morph Velocity Curve"));
	sequences_[static_cast<size_t>(idx)].velocity = new_curve;
	return rebuild_switch_frames(ci, sequences_[static_cast<size_t>(idx)]);
}

std::pair<String, String>
MorphingEngine::insert_morphing_key_drawing(
	CanvasInterface& ci,
	const String& sequence_id,
	int at_frame,
	const MorphShape* custom_mid_shape,
	Layer::Handle* out_key_layer)
{
	const int idx = find_index(sequence_id);
	if (idx < 0 || !ci.get_instance())
		return std::make_pair(String(), String());

	const MorphSequence orig = sequences_[static_cast<size_t>(idx)];
	if (at_frame <= orig.start_frame || at_frame >= orig.end_frame)
		return std::make_pair(String(), String());

	Action::PassiveGrouper group(ci.get_instance().get(), _("Insert Morphing Key Drawing"));

	const double u = double(at_frame - orig.start_frame) / double(orig.end_frame - orig.start_frame);
	const double p = orig.velocity.evaluate(u);
	const MorphShape mid_shape = custom_mid_shape ? *custom_mid_shape
		: interpolate_shape(orig.source_shape, orig.target_shape, p, orig.sample_count, orig.hints);

	// Create standalone editable Key Drawing layer at the split frame
	Canvas::Handle dest_canvas = (orig.switch_layer && orig.switch_layer->get_canvas())
		? Canvas::Handle(orig.switch_layer->get_canvas()) : ci.get_canvas();
	char kname[48];
	std::snprintf(kname, sizeof(kname), "MorphKey_f%04d", at_frame);
	Layer::Handle key_layer = create_vector_layer_from_shape(ci, dest_canvas, mid_shape, String(kname), orig.flatten_holes);
	if (key_layer) {
		ci.layer_add_action(key_layer);
		if (out_key_layer)
			*out_key_layer = key_layer;
	}

	// Remove original sequence and create left [start, at_frame] and right [at_frame, end] halves
	delete_morphing(ci, sequence_id);

	MorphOptions left_opts;
	left_opts.start_frame = orig.start_frame;
	left_opts.end_frame = at_frame;
	left_opts.sample_count = orig.sample_count;
	left_opts.velocity = orig.velocity;
	left_opts.hints = orig.hints;
	left_opts.flatten_holes = orig.flatten_holes;
	left_opts.target_morph_layer = orig.morph_layer_group;

	MorphOptions right_opts = left_opts;
	right_opts.start_frame = at_frame;
	right_opts.end_frame = orig.end_frame;

	const String left_id = create_morphing_from_shapes(ci, orig.source_shape, mid_shape, left_opts, orig.name + " (A)");
	const String right_id = create_morphing_from_shapes(ci, mid_shape, orig.target_shape, right_opts, orig.name + " (B)");
	return std::make_pair(left_id, right_id);
}

bool
MorphingEngine::delete_morphing(CanvasInterface& ci, const String& sequence_id)
{
	const int idx = find_index(sequence_id);
	if (idx < 0 || !ci.get_instance())
		return false;
	Action::PassiveGrouper group(ci.get_instance().get(), _("Delete Morphing"));
	Layer::Handle sw = sequences_[static_cast<size_t>(idx)].switch_layer;
	if (sw && sw->get_canvas())
		remove_layer_undoable(ci, sw);
	sequences_.erase(sequences_.begin() + idx);
	return true;
}
