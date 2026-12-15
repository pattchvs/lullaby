/* === L U L L A B Y ======================================================= */
/*!	\file curve_deformation.cpp
**	\brief Unified deformation engine for Node Graph drawings (T6.8):
**	       Curve, Bone, Game Bone, Envelope (MVC), Free Form (MLS), Shape Aware,
**	       Weighted Deform, Region of Influence, Glue joints, Kinematic Output,
**	       chained deformations, and Bitmap warping.
**
**	\legal
**	Copyright (c) 2026 Lullaby contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "curve_deformation.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <synfig/rendering/common/task/taskcontour.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/software/task/tasksw.h>

using namespace synfig;

namespace {

const int SAMPLES = 24; // per segment, to find the closest one before refining

inline Vector normal_of(const Vector& t) { return Vector(-t[1], t[0]); }

inline Vector lerp_vec(const Vector& a, const Vector& b, Real t) { return a + (b - a) * t; }

inline Real clamp_real(Real v, Real lo, Real hi) { return v < lo ? lo : (v > hi ? hi : v); }

inline Real smoothstep_real(Real edge0, Real edge1, Real x)
{
	if (edge1 <= edge0 + 1e-9)
		return x < edge0 ? 0.0 : 1.0;
	const Real t = clamp_real((x - edge0) / (edge1 - edge0), 0.0, 1.0);
	return t * t * (3.0 - 2.0 * t);
}

static bool point_in_polygon(const std::vector<Point>& poly, const Point& p)
{
	bool inside = false;
	const size_t n = poly.size();
	for (size_t i = 0, j = n - 1; i < n; j = i++) {
		const Real xi = poly[i][0], yi = poly[i][1];
		const Real xj = poly[j][0], yj = poly[j][1];
		if (((yi > p[1]) != (yj > p[1])) &&
			(p[0] < (xj - xi) * (p[1] - yi) / (yj - yi + 1e-18) + xi))
			inside = !inside;
	}
	return inside;
}

static Color sample_surface_bilinear_deform(const Surface& surf, float fx, float fy)
{
	const int w = surf.get_w();
	const int h = surf.get_h();
	if (w <= 0 || h <= 0)
		return Color::alpha();
	const int x0 = static_cast<int>(std::floor(fx));
	const int y0 = static_cast<int>(std::floor(fy));
	if (x0 < -1 || x0 >= w || y0 < -1 || y0 >= h)
		return Color::alpha();
	const float tx = fx - static_cast<float>(x0);
	const float ty = fy - static_cast<float>(y0);
	auto fetch = [&](int xi, int yi) -> Color {
		if (xi < 0 || xi >= w || yi < 0 || yi >= h)
			return Color::alpha();
		return surf[yi][xi];
	};
	const Color c00 = fetch(x0, y0);
	const Color c10 = fetch(x0 + 1, y0);
	const Color c01 = fetch(x0, y0 + 1);
	const Color c11 = fetch(x0 + 1, y0 + 1);
	const float w00 = (1.0f - tx) * (1.0f - ty);
	const float w10 = tx * (1.0f - ty);
	const float w01 = (1.0f - tx) * ty;
	const float w11 = tx * ty;
	const float a = c00.get_a()*w00 + c10.get_a()*w10 + c01.get_a()*w01 + c11.get_a()*w11;
	if (a <= 1e-6f)
		return Color::alpha();
	const float r = (c00.get_r()*c00.get_a()*w00 + c10.get_r()*c10.get_a()*w10
	               + c01.get_r()*c01.get_a()*w01 + c11.get_r()*c11.get_a()*w11) / a;
	const float g = (c00.get_g()*c00.get_a()*w00 + c10.get_g()*c10.get_a()*w10
	               + c01.get_g()*c01.get_a()*w01 + c11.get_g()*c11.get_a()*w11) / a;
	const float b = (c00.get_b()*c00.get_a()*w00 + c10.get_b()*c10.get_a()*w10
	               + c01.get_b()*c01.get_a()*w01 + c11.get_b()*c11.get_a()*w11) / a;
	return Color(r, g, b, a > 1.0f ? 1.0f : a);
}

} // anonymous namespace

Vector
CurveDeformation::Segment::point(Real t) const
{
	const Real s = 1.0 - t;
	return p[0]*(s*s*s) + p[1]*(3.0*s*s*t) + p[2]*(3.0*s*t*t) + p[3]*(t*t*t);
}

Vector
CurveDeformation::Segment::tangent(Real t) const
{
	const Real s = 1.0 - t;
	Vector d = (p[1] - p[0])*(s*s) + (p[2] - p[1])*(2.0*s*t) + (p[3] - p[2])*(t*t);
	if (d.mag_squared() < 1e-16)
		d = t < 0.5 ? p[2] - p[0] : p[3] - p[1];
	if (d.mag_squared() < 1e-16)
		d = p[3] - p[0];
	const Real mag = d.mag();
	return mag > 1e-8 ? d/mag : Vector(1.0, 0.0);
}

std::vector<CurveDeformation::Segment>
CurveDeformation::make_segments(const std::vector<BLinePoint>& points, bool closed)
{
	std::vector<Segment> result;
	if (points.size() < 2)
		return result;
	const size_t count = closed ? points.size() : (points.size() - 1);
	for (size_t i = 0; i < count; ++i) {
		const BLinePoint& a = points[i];
		const BLinePoint& b = points[(i + 1) % points.size()];
		Segment s;
		s.p[0] = a.get_vertex();
		s.p[1] = s.p[0] + a.get_tangent2() / 3.0;
		s.p[3] = b.get_vertex();
		s.p[2] = s.p[3] - b.get_tangent1() / 3.0;
		result.push_back(s);
	}
	return result;
}

CurveDeformation::CurveDeformation(
	const std::vector<BLinePoint>& rest_points,
	const std::vector<BLinePoint>& deformed_points,
	const DeformConfig& cfg ):
	config(cfg),
	length(0.0),
	active(false)
{
	const bool is_closed = (config.mode == LULLABY_DEFORM_ENVELOPE && rest_points.size() >= 3);
	rest = make_segments(rest_points, is_closed);
	deformed = make_segments(deformed_points, is_closed);
	if (rest_points.size() != deformed_points.size() || rest_points.empty())
		return;

	// Build pins for Free Form / Shape Aware
	for (size_t i = 0; i < rest_points.size(); ++i) {
		PinPoint pin;
		pin.rest_p = rest_points[i].get_vertex();
		pin.def_p = deformed_points[i].get_vertex();
		pin.radius = std::max(Real(0.1), Real(rest_points[i].get_width()));
		pins.push_back(pin);
		if ((pin.rest_p - pin.def_p).mag() > 1e-6)
			active = true;
	}

	// Build bones for Bone / Game Bone / Shape Aware
	for (size_t i = 1; i < rest_points.size(); ++i) {
		BoneSeg bs;
		bs.rest_a = rest_points[i - 1].get_vertex();
		bs.rest_b = rest_points[i].get_vertex();
		bs.def_a = deformed_points[i - 1].get_vertex();
		bs.def_b = deformed_points[i].get_vertex();
		bs.radius_a = std::max(Real(0.05), Real(rest_points[i - 1].get_width()));
		bs.radius_b = std::max(Real(0.05), Real(rest_points[i].get_width()));
		const Vector rd = bs.rest_b - bs.rest_a;
		const Vector dd = bs.def_b - bs.def_a;
		bs.rest_len = rd.mag();
		bs.def_len = dd.mag();
		bs.rest_dir = bs.rest_len > 1e-8 ? (rd / bs.rest_len) : Vector(1.0, 0.0);
		bs.def_dir = bs.def_len > 1e-8 ? (dd / bs.def_len) : Vector(1.0, 0.0);
		if (bs.rest_len > 1e-6)
			bones.push_back(bs);
	}

	if (!rest.empty() && rest.size() == deformed.size()) {
		for (const Segment& s : rest) {
			for (int i = 0; i <= SAMPLES; ++i) {
				samples.push_back(s.point(Real(i) / SAMPLES));
				if (i)
					length += (samples.back() - samples[samples.size() - 2]).mag();
			}
		}
		for (size_t i = 0; i < rest.size() && !active; ++i)
			for (int j = 0; j < 4; ++j)
				if ((rest[i].p[j] - deformed[i].p[j]).mag() > 1e-6)
					active = true;

		// Build closed polygon cage samples for Envelope (Mean Value Coordinates)
		if (is_closed) {
			const int cage_steps = (config.quality <= 0) ? 4 : (config.quality == 1 ? 6 : (config.quality == 2 ? 10 : 14));
			cage_rest.reserve(rest.size() * cage_steps);
			cage_def.reserve(rest.size() * cage_steps);
			for (size_t si = 0; si < rest.size(); ++si) {
				for (int k = 0; k < cage_steps; ++k) {
					const Real t = Real(k) / Real(cage_steps);
					cage_rest.push_back(rest[si].point(t));
					cage_def.push_back(deformed[si].point(t));
				}
			}
		}
	}

	if (length < 1e-6) {
		// Free Form single/multi-pin fallback length
		length = 1.0;
		for (size_t i = 1; i < pins.size(); ++i)
			length = std::max(length, (pins[i].rest_p - pins[0].rest_p).mag());
	}
}

CurveDeformation
CurveDeformation::make_weighted(const std::vector<CurveDeformation>& sources)
{
	CurveDeformation out;
	out.config.mode = LULLABY_DEFORM_WEIGHTED;
	out.length = 1.0;
	for (size_t i = 0; i < sources.size(); ++i) {
		if (sources[i].is_active()) {
			out.weighted_children.push_back(sources[i]);
			out.length = std::max(out.length, sources[i].length);
			out.active = true;
		}
	}
	return out;
}

void
CurveDeformation::mix_hash(uint64_t& hash) const
{
	auto mix_d = [&](double v) {
		uint64_t bits;
		std::memcpy(&bits, &v, sizeof(bits));
		hash = (hash ^ bits) * 1099511628211ULL;
	};
	mix_d(config.mode);
	mix_d(config.influence_mode);
	mix_d(config.influence_radius);
	mix_d(config.influence_longitudinal);
	mix_d(config.influence_fade);
	mix_d(config.quality);
	mix_d(config.glue_mode);
	mix_d(config.glue_tension);
	mix_d(config.bias);
	for (const std::vector<Segment>* list : { &rest, &deformed })
		for (const Segment& s : *list)
			for (const Vector& v : s.p) {
				mix_d(v[0]);
				mix_d(v[1]);
			}
	for (size_t i = 0; i < weighted_children.size(); ++i)
		weighted_children[i].mix_hash(hash);
}

Real
CurveDeformation::influence_weight(const Vector& p) const
{
	if (config.mode == LULLABY_DEFORM_WEIGHTED)
		return 1.0;
	if (config.influence_mode == LULLABY_ROI_INFINITE)
		return 1.0;

	// Compute closest distance to rest geometry (curve/bones/cage/pins)
	Real min_d = 1e18;
	Real end_excess = 0.0;
	if (!bones.empty() && (config.mode == LULLABY_DEFORM_BONE || config.mode == LULLABY_DEFORM_GAME_BONE)) {
		for (size_t i = 0; i < bones.size(); ++i) {
			const BoneSeg& b = bones[i];
			const Vector rel = p - b.rest_a;
			const Real proj = rel * b.rest_dir;
			const Real clamped = clamp_real(proj, 0.0, b.rest_len);
			const Real perp = std::fabs(rel * normal_of(b.rest_dir));
			const Real excess = std::fabs(proj - clamped);
			const Real r_trans = std::max(Real(0.05), config.influence_radius);
			const Real r_long = config.influence_longitudinal > 1e-4 ? config.influence_longitudinal : r_trans;
			const Real ed = std::sqrt((perp / r_trans) * (perp / r_trans) + (excess / r_long) * (excess / r_long));
			if (ed < min_d) min_d = ed;
		}
		const Real fade = std::max(Real(1e-4), config.influence_fade / std::max(Real(0.05), config.influence_radius));
		return 1.0 - smoothstep_real(1.0, 1.0 + fade, min_d);
	}

	if (!samples.empty()) {
		for (size_t i = 0; i < samples.size(); ++i) {
			const Real d = (p - samples[i]).mag();
			if (d < min_d) min_d = d;
		}
		if (config.influence_longitudinal > 1e-4 && samples.size() >= 2) {
			const Real d_start = (p - samples.front()).mag();
			const Real d_end = (p - samples.back()).mag();
			end_excess = std::min(d_start, d_end);
		}
	} else if (!pins.empty()) {
		for (size_t i = 0; i < pins.size(); ++i) {
			const Real d = (p - pins[i].rest_p).mag();
			if (d < min_d) min_d = d;
		}
	} else {
		return 1.0;
	}
	(void)end_excess;

	const Real rad = std::max(Real(0.05), config.influence_radius);
	const Real fade = std::max(Real(1e-4), config.influence_fade);
	if (min_d <= rad)
		return 1.0;
	return 1.0 - smoothstep_real(rad, rad + fade, min_d);
}

Vector
CurveDeformation::map_curve_raw(const Vector& p) const
{
	if (samples.empty() || rest.empty())
		return p;

	size_t best = 0;
	Real best_distance = (p - samples[0]).mag_squared();
	for (size_t i = 1; i < samples.size(); ++i) {
		const Real d = (p - samples[i]).mag_squared();
		if (d < best_distance) { best_distance = d; best = i; }
	}

	const size_t index = std::min(rest.size() - 1, best / (SAMPLES + 1));
	const Segment& from = rest[index];
	const Segment& to = deformed[index];

	const Real ratio = 0.6180339887498949;
	const Real center = Real(best % (SAMPLES + 1)) / SAMPLES;
	Real a = std::max(Real(0.0), center - 1.0 / SAMPLES);
	Real b = std::min(Real(1.0), center + 1.0 / SAMPLES);
	for (int i = 0; i < 32; ++i) {
		const Real t0 = b - (b - a) * ratio;
		const Real t1 = a + (b - a) * ratio;
		if ((p - from.point(t0)).mag_squared() < (p - from.point(t1)).mag_squared())
			b = t1;
		else
			a = t0;
	}
	Real t = 0.5 * (a + b);
	if (t < 1e-6) t = 0.0;
	if (t > 1.0 - 1e-6) t = 1.0;

	const Vector offset = p - from.point(t);
	const Vector t_from = from.tangent(t);
	const Vector t_to = to.tangent(t);
	return to.point(t) + t_to * (offset * t_from) + normal_of(t_to) * (offset * normal_of(t_from));
}

Vector
CurveDeformation::map_bone_raw(const Vector& p) const
{
	if (bones.empty())
		return p;

	const Real bias = clamp_real(config.bias, 0.05, 0.95);
	const Real tension = clamp_real(config.glue_tension, 0.0, 1.0);
	const bool is_game_bone = (config.mode == LULLABY_DEFORM_GAME_BONE);

	Vector accum(0.0, 0.0);
	Real wsum = 0.0;
	Real best_d = 1e18;
	Vector best_pt = p;

	for (size_t i = 0; i < bones.size(); ++i) {
		const BoneSeg& b = bones[i];
		const Vector rel = p - b.rest_a;
		const Real along = rel * b.rest_dir;
		const Real perp = rel * normal_of(b.rest_dir);
		const Real t_clamped = clamp_real(along / b.rest_len, 0.0, 1.0);
		const Point closest = b.rest_a + b.rest_dir * (t_clamped * b.rest_len);
		const Real dist = (p - closest).mag();
		const Real local_rad = b.radius_a * (1.0 - t_clamped) + b.radius_b * t_clamped;

		// Rigid/stretched bone frame transform
		const Real scale_along = (b.rest_len > 1e-8 && !is_game_bone) ? (b.def_len / b.rest_len) : 1.0;
		const Vector mapped = b.def_a + b.def_dir * (along * scale_along) + normal_of(b.def_dir) * perp;

		if (dist < best_d) {
			best_d = dist;
			best_pt = mapped;
		}

		// Glue mode controls articulation blend sharpness across joints
		if (config.glue_mode == LULLABY_GLUE_CORNER) {
			continue; // crisp nearest bone
		}
		const Real sharpness = (config.glue_mode == LULLABY_GLUE_LINE)
			? (1.5 + tension * 3.0)
			: (2.0 + tension * 6.0);
		const Real norm_d = dist / std::max(Real(0.05), local_rad * (0.5 + bias));
		const Real w = 1.0 / std::pow(norm_d + 0.05, sharpness);
		accum += mapped * w;
		wsum += w;
	}

	if (config.glue_mode == LULLABY_GLUE_CORNER || wsum <= 1e-12)
		return best_pt;
	return accum / wsum;
}

Vector
CurveDeformation::map_envelope_raw(const Vector& p) const
{
	const size_t n = cage_rest.size();
	if (n < 3 || cage_def.size() != n)
		return map_curve_raw(p);

	// 2D Mean Value Coordinates (Floater 2003) — C-infinity smooth inside closed cage,
	// exact on the boundary, preserves crisp vector lines on 3/4 head turns!
	const bool inside = point_in_polygon(cage_rest, p);
	if (!inside) {
		// Smooth exterior projection onto nearest boundary edge
		return map_curve_raw(p);
	}

	std::vector<Real> w(n, 0.0);
	Real wsum = 0.0;
	for (size_t i = 0; i < n; ++i) {
		const Vector vi = cage_rest[i] - p;
		const Real ri = vi.mag();
		if (ri < 1e-7)
			return cage_def[i];
	}
	for (size_t i = 0; i < n; ++i) {
		const size_t prev = (i + n - 1) % n;
		const size_t next = (i + 1) % n;
		const Vector vp = cage_rest[prev] - p;
		const Vector vi = cage_rest[i] - p;
		const Vector vn = cage_rest[next] - p;
		const Real rp = vp.mag();
		const Real ri = vi.mag();
		const Real rn = vn.mag();

		// tan(alpha / 2) = sin(alpha) / (1 + cos(alpha))
		auto tan_half = [](const Vector& a, Real ra, const Vector& b, Real rb) -> Real {
			const Real denom_r = ra * rb;
			if (denom_r < 1e-12) return 0.0;
			const Real cos_a = clamp_real((a * b) / denom_r, -1.0, 1.0);
			const Real sin_a = (a[0] * b[1] - a[1] * b[0]) / denom_r;
			if (1.0 + cos_a < 1e-9) return 0.0;
			return sin_a / (1.0 + cos_a);
		};

		const Real t_prev = tan_half(vp, rp, vi, ri);
		const Real t_next = tan_half(vi, ri, vn, rn);
		w[i] = (t_prev + t_next) / ri;
		wsum += w[i];
	}

	if (std::fabs(wsum) < 1e-10)
		return map_curve_raw(p);

	Vector out(0.0, 0.0);
	for (size_t i = 0; i < n; ++i)
		out += cage_def[i] * (w[i] / wsum);
	return out;
}

Vector
CurveDeformation::map_freeform_raw(const Vector& p) const
{
	if (pins.empty())
		return p;
	if (pins.size() == 1)
		return p + (pins[0].def_p - pins[0].rest_p);

	// Moving Least Squares (Similarity) deformation over rest->deformed pins (Schaefer et al. 2006)
	const size_t n = pins.size();
	std::vector<Real> w(n);
	Real wsum = 0.0;
	Point p_star(0.0, 0.0), q_star(0.0, 0.0);

	for (size_t i = 0; i < n; ++i) {
		const Real d2 = (p - pins[i].rest_p).mag_squared();
		if (d2 < 1e-10)
			return pins[i].def_p;
		const Real r2 = std::max(Real(0.01), pins[i].radius * pins[i].radius);
		w[i] = r2 / (d2 + 1e-6);
		wsum += w[i];
		p_star += pins[i].rest_p * w[i];
		q_star += pins[i].def_p * w[i];
	}
	p_star /= wsum;
	q_star /= wsum;

	Real mu_s = 0.0;
	Real a00 = 0.0, a01 = 0.0;
	for (size_t i = 0; i < n; ++i) {
		const Vector ph = pins[i].rest_p - p_star;
		const Vector qh = pins[i].def_p - q_star;
		mu_s += w[i] * ph.mag_squared();
		a00 += w[i] * (ph[0] * qh[0] + ph[1] * qh[1]);
		a01 += w[i] * (ph[0] * qh[1] - ph[1] * qh[0]);
	}
	if (mu_s < 1e-10)
		return q_star + (p - p_star);

	const Vector v = p - p_star;
	const Real c = a00 / mu_s;
	const Real s = a01 / mu_s;
	return Point(
		q_star[0] + c * v[0] - s * v[1],
		q_star[1] + s * v[0] + c * v[1] );
}

Vector
CurveDeformation::map_raw(const Vector& p) const
{
	switch (config.mode) {
	case LULLABY_DEFORM_BONE:
	case LULLABY_DEFORM_GAME_BONE:
		return map_bone_raw(p);
	case LULLABY_DEFORM_ENVELOPE:
		return map_envelope_raw(p);
	case LULLABY_DEFORM_FREE_FORM:
		return map_freeform_raw(p);
	case LULLABY_DEFORM_SHAPE_AWARE: {
		// Unified Shape-Aware: blends smooth MLS pins with bone/curve frame!
		const Vector fb = !bones.empty() ? map_bone_raw(p) : map_curve_raw(p);
		const Vector ff = map_freeform_raw(p);
		return lerp_vec(fb, ff, 0.5);
	}
	case LULLABY_DEFORM_WEIGHTED: {
		if (weighted_children.empty())
			return p;
		Vector disp_acc(0.0, 0.0);
		Real w_total = 0.0;
		for (size_t i = 0; i < weighted_children.size(); ++i) {
			const CurveDeformation& child = weighted_children[i];
			// Proximity weight * Region of Influence weight
			Real roi = child.influence_weight(p);
			Real dist = 1e9;
			for (size_t k = 0; k < child.samples.size(); ++k)
				dist = std::min(dist, (p - child.samples[k]).mag());
			if (dist > 1e8) {
				for (size_t k = 0; k < child.pins.size(); ++k)
					dist = std::min(dist, (p - child.pins[k].rest_p).mag());
			}
			const Real rad = std::max(Real(0.25), child.config.influence_radius);
			const Real prox = 1.0 / (1.0 + (dist / rad) * (dist / rad));
			const Real w = roi * prox;
			disp_acc += (child.map(p) - p) * w;
			w_total += w;
		}
		if (w_total <= 1e-9)
			return p;
		return p + disp_acc / std::max(Real(1.0), w_total);
	}
	case LULLABY_DEFORM_CURVE:
	default:
		return map_curve_raw(p);
	}
}

Vector
CurveDeformation::map(const Vector& p) const
{
	if (!active)
		return p;
	const Real w = influence_weight(p);
	if (w <= 1e-6)
		return p;
	const Vector m = map_raw(p);
	return (w >= 1.0 - 1e-6) ? m : lerp_vec(p, m, w);
}

Vector
CurveDeformation::inverse_map(const Vector& deformed_p) const
{
	if (!active)
		return deformed_p;
	// Damped Newton-Raphson inversion of map(x) = deformed_p
	Vector x = deformed_p;
	const Real eps = std::max(Real(1e-4), length * 1e-3);
	for (int iter = 0; iter < 12; ++iter) {
		const Vector fx = map(x);
		const Vector err = deformed_p - fx;
		if (err.mag_squared() < 1e-10)
			break;
		const Vector jx = (map(x + Vector(eps, 0.0)) - fx) / eps;
		const Vector jy = (map(x + Vector(0.0, eps)) - fx) / eps;
		const Real det = jx[0] * jy[1] - jx[1] * jy[0];
		if (std::fabs(det) > 1e-8) {
			const Vector step(
				( jy[1] * err[0] - jy[0] * err[1]) / det,
				(-jx[1] * err[0] + jx[0] * err[1]) / det );
			const Real smag = step.mag();
			const Real max_step = std::max(Real(0.5), length * 0.5);
			x += (smag > max_step) ? (step * (max_step / smag)) : step;
		} else {
			x += err * 0.5;
		}
	}
	return x;
}

bool
CurveDeformation::find_tip(const std::vector<BLinePoint>& points, Vector& tip, Vector& direction)
{
	const std::vector<Segment> segments = make_segments(points, false);
	if (segments.empty())
		return false;
	tip = segments.back().p[3];
	direction = segments.back().tangent(1.0);
	return true;
}

bool
CurveDeformation::rest_at_t(Real t, Point& out_pt, Vector& out_dir) const
{
	if (rest.empty()) {
		if (!pins.empty()) {
			out_pt = pins.back().rest_p;
			out_dir = Vector(1.0, 0.0);
			return true;
		}
		return false;
	}
	const Real tc = clamp_real(t, 0.0, 1.0);
	const Real scaled = tc * Real(rest.size());
	const size_t idx = std::min(rest.size() - 1, static_cast<size_t>(std::floor(scaled)));
	const Real local_t = clamp_real(scaled - Real(idx), 0.0, 1.0);
	out_pt = rest[idx].point(local_t);
	out_dir = rest[idx].tangent(local_t);
	return true;
}

KinematicPose
CurveDeformation::eval_kinematic_at_t(Real t) const
{
	KinematicPose pose;
	Point rp;
	Vector rd;
	if (!rest_at_t(t, rp, rd))
		return pose;
	return eval_kinematic_at_point(rp);
}

KinematicPose
CurveDeformation::eval_kinematic_at_point(const Point& rest_pt) const
{
	KinematicPose pose;
	pose.position = map(rest_pt);
	const Vector jx = map_direction(rest_pt, Vector(1.0, 0.0));
	const Real mag = jx.mag();
	pose.scale = mag > 1e-6 ? mag : 1.0;
	pose.direction = mag > 1e-6 ? (jx / mag) : Vector(1.0, 0.0);
	pose.valid = true;
	return pose;
}

void
CurveDeformation::carry(Vector& p, Vector& direction) const
{
	const Vector moved = map(p);
	const Vector along = map(p + direction * (length * 1e-3)) - moved;
	p = moved;
	if (along.mag() > 1e-12)
		direction = along / along.mag();
}

Vector
CurveDeformation::map_chain(const std::vector<CurveDeformation>& chain, const Vector& p)
{
	Vector cur = p;
	for (size_t i = 0; i < chain.size(); ++i)
		cur = chain[i].map(cur);
	return cur;
}

KinematicPose
CurveDeformation::eval_chain_kinematic(
	const std::vector<CurveDeformation>& chain,
	const Point& rest_pt,
	const Vector& rest_dir )
{
	KinematicPose pose;
	Vector unit_dir = rest_dir.mag() > 1e-9 ? (rest_dir / rest_dir.mag()) : Vector(1.0, 0.0);
	const Real step = 1e-3;
	const Vector p0 = map_chain(chain, rest_pt);
	const Vector p1 = map_chain(chain, rest_pt + unit_dir * step);
	const Vector d = (p1 - p0) / step;
	const Real mag = d.mag();
	pose.position = p0;
	pose.scale = mag > 1e-6 ? mag : 1.0;
	pose.direction = mag > 1e-6 ? (d / mag) : unit_dir;
	pose.valid = true;
	return pose;
}

Vector
CurveDeformation::map_direction(const Vector& p, const Vector& direction) const
{
	const Real mag = direction.mag();
	if (mag < 1e-9)
		return Vector(0.0, 0.0);
	const Real step = std::min(Real(1.0), length * 1e-3 / mag);
	return (map(p + direction * step) - map(p)) / step;
}

void
CurveDeformation::add_cubic(rendering::Contour& dst, const Vector& p0, const Vector& c0, const Vector& c1, const Vector& p1) const
{
	const Real size = (c0 - p0).mag() + (c1 - c0).mag() + (p1 - c1).mag();
	if (size < length * 0.01) {
		dst.line_to(map(p1));
		return;
	}
	// Quality setting (0=Low .. 4=Extreme) controls adaptive Bezier subdivision density
	const Real q_scale = (config.quality <= 0) ? 8.0
	                   : (config.quality == 1) ? 12.0
	                   : (config.quality == 2) ? 16.0
	                   : (config.quality == 3) ? 24.0 : 36.0;
	const int max_sub = (config.quality >= 4) ? 64 : 32;
	const int count = std::max(1, std::min(max_sub, static_cast<int>(std::ceil(size / length * q_scale))));
	const Real step = 1.0 / count;
	Segment s;
	s.p[0] = p0; s.p[1] = c0; s.p[2] = c1; s.p[3] = p1;
	auto derivative = [&s](Real t) {
		const Real u = 1.0 - t;
		return ((s.p[1] - s.p[0])*(u*u) + (s.p[2] - s.p[1])*(2.0*u*t) + (s.p[3] - s.p[2])*(t*t))*3.0;
	};

	Vector prev = map(p0);
	for (int i = 0; i < count; ++i) {
		const Real t0 = i * step, t1 = (i + 1) * step;
		const Vector a = s.point(t0), b = s.point(t1);
		const Vector next = map(b);
		const Vector da = map_direction(a, derivative(t0) * (step / 3.0));
		const Vector db = map_direction(b, derivative(t1) * (-step / 3.0));
		const Real limit = 3.0 * (next - prev).mag() + 1e-6;
		if (da.mag() > limit || db.mag() > limit)
			dst.line_to(next);
		else
			dst.cubic_to(next, prev + da, next + db);
		prev = next;
	}
}

rendering::Contour::Handle
CurveDeformation::map(const rendering::Contour& src, const Matrix& matrix) const
{
	rendering::Contour::Handle dst = std::make_shared<rendering::Contour>();
	dst->invert = src.invert;
	dst->antialias = src.antialias;
	dst->winding_style = src.winding_style;
	dst->color = src.color;

	Vector start, p0;
	for (const rendering::Contour::Chunk& chunk : src.get_chunks()) {
		const Vector p1 = matrix.get_transformed(chunk.p1);
		const Vector pp0 = matrix.get_transformed(chunk.pp0);
		const Vector pp1 = matrix.get_transformed(chunk.pp1);
		switch (chunk.type) {
		case rendering::Contour::MOVE:
			dst->move_to(map(p1));
			start = p1;
			break;
		case rendering::Contour::CLOSE:
			if ((start - p0).mag() > 1e-9)
				add_cubic(*dst, p0, lerp_vec(p0, start, 1.0 / 3.0), lerp_vec(p0, start, 2.0 / 3.0), start);
			dst->close();
			p0 = start;
			continue;
		case rendering::Contour::LINE:
			add_cubic(*dst, p0, lerp_vec(p0, p1, 1.0 / 3.0), lerp_vec(p0, p1, 2.0 / 3.0), p1);
			break;
		case rendering::Contour::CONIC:
			add_cubic(*dst, p0, lerp_vec(p0, pp0, 2.0 / 3.0), lerp_vec(p1, pp0, 2.0 / 3.0), p1);
			break;
		case rendering::Contour::CUBIC:
			add_cubic(*dst, p0, pp0, pp1, p1);
			break;
		}
		p0 = p1;
	}
	return dst;
}

rendering::Task::Handle
CurveDeformation::map(const rendering::Task::Handle& task, const Matrix& matrix) const
{
	if (!task)
		return task;

	if (auto contour = rendering::TaskContour::Handle::cast_dynamic(task)) {
		rendering::TaskContour::Handle result(new rendering::TaskContour());
		result->detail = contour->detail;
		result->allow_antialias = contour->allow_antialias;
		if (contour->contour)
			result->contour = map(*contour->contour, matrix * contour->transformation->matrix);
		return result;
	}

	if (auto affine = rendering::TaskTransformationAffine::Handle::cast_dynamic(task))
		return map(affine->sub_task(), matrix * affine->transformation->matrix);

	if (task->sub_tasks.empty()) {
		// Bitmap / raster leaf task: wrap in TaskNodeDeformBitmap so bitmaps bend cleanly too!
		TaskNodeDeformBitmap::Handle warp(new TaskNodeDeformBitmap());
		warp->deform = std::make_shared<CurveDeformation>(*this);
		warp->pre_matrix = matrix;
		warp->sub_task(0) = task;
		return warp;
	}

	rendering::Task::Handle result = task->clone();
	for (rendering::Task::Handle& sub_task : result->sub_tasks)
		sub_task = map(sub_task, matrix);
	return result;
}

// =========================================================================
// TaskNodeDeformBitmap (Bitmap warping through any T6.8 Deformer)
// =========================================================================

Rect
TaskNodeDeformBitmap::calc_bounds() const
{
	if (!sub_task(0) || !deform)
		return Rect::zero();
	const Rect sb = sub_task(0)->get_bounds();
	if (sb.is_nan_or_inf() || !sb.valid())
		return sb;

	// Sample 9x9 grid over source bounds transformed by pre_matrix -> deform->map()
	bool first = true;
	Rect out = Rect::zero();
	for (int iy = 0; iy <= 8; ++iy) {
		const Real fy = Real(iy) / 8.0;
		const Real y = sb.miny + (sb.maxy - sb.miny) * fy;
		for (int ix = 0; ix <= 8; ++ix) {
			const Real fx = Real(ix) / 8.0;
			const Real x = sb.minx + (sb.maxx - sb.minx) * fx;
			const Point mp = deform->map(pre_matrix.get_transformed(Point(x, y)));
			if (first) { out = Rect(mp); first = false; }
			else out.expand(mp);
		}
	}
	out.expand_x(0.05);
	out.expand_y(0.05);
	return out;
}

void
TaskNodeDeformBitmap::set_coords_sub_tasks()
{
	if (!is_valid_coords() || !sub_task(0) || sub_task(0)->target_surface)
		return;
	const Rect sb = sub_task(0)->get_bounds();
	Rect req = (sb.is_valid() && !sb.is_nan_or_inf()) ? sb : source_rect;
	const Vector upp = get_units_per_pixel();
	if (std::fabs(upp[0]) <= 1e-12 || std::fabs(upp[1]) <= 1e-12) {
		sub_task(0)->trunc_to_zero();
		return;
	}
	const int w = std::max(2, std::min(4096, static_cast<int>(std::ceil(std::fabs((req.maxx - req.minx) / upp[0])))));
	const int h = std::max(2, std::min(4096, static_cast<int>(std::ceil(std::fabs((req.maxy - req.miny) / upp[1])))));
	sub_task(0)->set_coords(req, VectorInt(w, h));
}

SYNFIG_EXPORT rendering::Task::Token TaskNodeDeformBitmap::token(
	DescAbstract<TaskNodeDeformBitmap>("LullabyNodeDeformBitmap") );

class TaskNodeDeformBitmapSW : public TaskNodeDeformBitmap, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeDeformBitmapSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		if (!target_rect.valid() || !sub_task(0) || !deform)
			return true;
		LockWrite ldst(this);
		if (!ldst) return false;
		LockRead lsrc(sub_task(0));
		if (!lsrc) return false;

		Surface& dst = ldst->get_surface();
		const Surface& src = lsrc->get_surface();
		const Vector upp = get_units_per_pixel();
		const rendering::Task::Handle child = sub_task(0);
		if (!child->target_rect.valid() || !child->source_rect.valid())
			return true;
		const Vector c_upp = child->get_units_per_pixel();
		if (std::fabs(c_upp[0]) <= 1e-12 || std::fabs(c_upp[1]) <= 1e-12)
			return true;

		const bool has_inv_pre = pre_matrix.is_invertible();
		const Matrix inv_pre = has_inv_pre ? Matrix(pre_matrix).invert() : Matrix();

		for (int y = target_rect.miny; y < target_rect.maxy; ++y) {
			const Real wy = source_rect.miny + (y - target_rect.miny + 0.5) * upp[1];
			Color* d = &dst[y][target_rect.minx];
			for (int x = target_rect.minx; x < target_rect.maxx; ++x, ++d) {
				const Real wx = source_rect.minx + (x - target_rect.minx + 0.5) * upp[0];
				const Vector rest_pt = deform->inverse_map(Vector(wx, wy));
				const Point src_pt = has_inv_pre ? inv_pre.get_transformed(rest_pt) : rest_pt;
				const float fx = static_cast<float>(child->target_rect.minx + (src_pt[0] - child->source_rect.minx) / c_upp[0]) - 0.5f;
				const float fy = static_cast<float>(child->target_rect.miny + (src_pt[1] - child->source_rect.miny) / c_upp[1]) - 0.5f;
				*d = sample_surface_bilinear_deform(src, fx, fy);
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeDeformBitmapSW::token(
	DescReal<TaskNodeDeformBitmapSW, TaskNodeDeformBitmap>("LullabyNodeDeformBitmapSW") );
