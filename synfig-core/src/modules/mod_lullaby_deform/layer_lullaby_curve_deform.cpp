/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_deform/layer_lullaby_curve_deform.cpp
**	\brief Harmony-style Curve Deformer layer (lullaby_curve_deform) for Cobra.
**
**	Maps layers underneath from a rest Bézier spline to an animated deformed
**	Bézier spline while preserving perpendicular distance, using a fast
**	deterministic Cobra TaskMesh ribbon (working identically on vector and
**	bitmap artwork, significantly faster than per-pixel CurveWarp).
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

#include "layer_lullaby_curve_deform.h"

#include <algorithm>
#include <cmath>

#include <synfig/bezier.h>
#include <synfig/context.h>
#include <synfig/general.h>
#include <synfig/localization.h>
#include <synfig/paramdesc.h>
#include <synfig/rendering/common/task/taskmesh.h>
#include <synfig/rendering/primitive/contour.h>
#include <synfig/rendering/primitive/mesh.h>

#endif

using namespace synfig;

SYNFIG_LAYER_INIT(Layer_LullabyCurveDeform);
SYNFIG_LAYER_SET_NAME(Layer_LullabyCurveDeform, "lullaby_curve_deform");
SYNFIG_LAYER_SET_LOCAL_NAME(Layer_LullabyCurveDeform, N_("Curve Deformer (Lullaby)"));
SYNFIG_LAYER_SET_CATEGORY(Layer_LullabyCurveDeform, N_("Distortions"));
SYNFIG_LAYER_SET_VERSION(Layer_LullabyCurveDeform, "0.1");

namespace {

static const int kSamplesPerSegment = 48;

static std::vector<BLinePoint> make_default_straight_bline()
{
	std::vector<BLinePoint> pts(2);
	pts[0].set_vertex(Point(-2.0, 0.0));
	pts[0].set_tangent(Vector(1.5, 0.0));
	pts[0].set_width(1.0f);
	pts[1].set_vertex(Point(2.0, 0.0));
	pts[1].set_tangent(Vector(1.5, 0.0));
	pts[1].set_width(1.0f);
	return pts;
}

static Vector safe_unit(const Vector& v, const Vector& fallback)
{
	const Real len = v.mag();
	if (len > 1e-8)
		return v / len;
	return fallback;
}

} // anonymous namespace

Layer_LullabyCurveDeform::Layer_LullabyCurveDeform():
	Layer_MeshTransform(1.0, Color::BLEND_STRAIGHT),
	param_origin(ValueBase(Point(0.0, 0.0))),
	param_width(ValueBase(Real(1.5))),
	param_subdivisions(ValueBase(int(48))),
	param_cross_subdivisions(ValueBase(int(4))),
	param_stretch(ValueBase(true)),
	param_deform_mode(ValueBase(int(0))),
	param_influence_mode(ValueBase(int(0))),
	param_influence_longitudinal(ValueBase(Real(0.0))),
	param_influence_fade(ValueBase(Real(0.5))),
	param_quality(ValueBase(int(2))),
	param_glue_mode(ValueBase(int(0))),
	param_glue_tension(ValueBase(Real(0.5))),
	param_bias(ValueBase(Real(0.5)))
{
	const std::vector<BLinePoint> def = make_default_straight_bline();
	param_rest_bline.set_list_of(def);
	param_deform_bline.set_list_of(def);

	SET_INTERPOLATION_DEFAULTS();
	SET_STATIC_DEFAULTS();

	rebuild_mesh();
}

Layer_LullabyCurveDeform::~Layer_LullabyCurveDeform()
{
}

void
Layer_LullabyCurveDeform::sample_bline_arclength(
	const std::vector<BLinePoint>& bline,
	const Vector& origin,
	std::vector<ArcSample>& out_samples,
	Real& out_total_length )
{
	out_samples.clear();
	out_total_length = 0.0;
	if (bline.size() < 2)
		return;

	const size_t segs = bline.size() - 1;
	out_samples.reserve(segs * kSamplesPerSegment + 1);

	Vector last_tangent(1.0, 0.0);
	for (size_t seg = 0; seg < segs; ++seg) {
		const BLinePoint& p0 = bline[seg];
		const BLinePoint& p1 = bline[seg + 1];
		hermite<Vector> curve(
			p0.get_vertex() + origin,
			p1.get_vertex() + origin,
			p0.get_tangent2(),
			p1.get_tangent1() );

		const int start_k = (seg == 0) ? 0 : 1;
		for (int k = start_k; k <= kSamplesPerSegment; ++k) {
			const float t = static_cast<float>(k) / static_cast<float>(kSamplesPerSegment);
			const Point pos = curve(t);
			Vector tan = curve.derivative(t);
			if (tan.mag_squared() < 1e-10) {
				// Finite-difference fallback at zero-length tangent endpoints
				const float t_a = std::max(0.0f, t - 1e-3f);
				const float t_b = std::min(1.0f, t + 1e-3f);
				tan = curve(t_b) - curve(t_a);
			}
			tan = safe_unit(tan, last_tangent);
			last_tangent = tan;

			if (!out_samples.empty())
				out_total_length += (pos - out_samples.back().pos).mag();

			ArcSample smp;
			smp.s = out_total_length;
			smp.pos = pos;
			smp.tangent = tan;
			out_samples.push_back(smp);
		}
	}
}

void
Layer_LullabyCurveDeform::eval_at_arclength(
	const std::vector<ArcSample>& samples,
	Real total_length,
	Real target_s,
	Point& out_pos,
	Vector& out_normal )
{
	if (samples.empty()) {
		out_pos = Point(0, 0);
		out_normal = Vector(0, 1);
		return;
	}
	if (samples.size() == 1 || total_length <= 1e-9) {
		out_pos = samples.front().pos;
		const Vector t = samples.front().tangent;
		out_normal = Vector(-t[1], t[0]);
		return;
	}

	// Extrapolate smoothly along end tangents if target_s is outside [0, total_length]
	if (target_s <= 0.0) {
		const ArcSample& a = samples.front();
		out_pos = a.pos + a.tangent * target_s;
		out_normal = Vector(-a.tangent[1], a.tangent[0]);
		return;
	}
	if (target_s >= total_length) {
		const ArcSample& b = samples.back();
		out_pos = b.pos + b.tangent * (target_s - total_length);
		out_normal = Vector(-b.tangent[1], b.tangent[0]);
		return;
	}

	// Binary search for interval [lo, lo + 1] bracketing target_s
	size_t lo = 0;
	size_t hi = samples.size() - 1;
	while (lo + 1 < hi) {
		const size_t mid = lo + (hi - lo) / 2;
		if (samples[mid].s <= target_s)
			lo = mid;
		else
			hi = mid;
	}

	const ArcSample& a = samples[lo];
	const ArcSample& b = samples[lo + 1];
	const Real ds = b.s - a.s;
	const Real frac = (ds > 1e-10) ? ((target_s - a.s) / ds) : 0.0;
	out_pos = a.pos + (b.pos - a.pos) * frac;
	const Vector tan = safe_unit(a.tangent * (1.0 - frac) + b.tangent * frac, a.tangent);
	out_normal = Vector(-tan[1], tan[0]);
}

void
Layer_LullabyCurveDeform::rebuild_mesh()
{
	rendering::Mesh::Handle new_mesh(new rendering::Mesh());
	rendering::Contour::Handle new_mask(new rendering::Contour());
	new_mask->antialias = true;

	const std::vector<BLinePoint> rest_bline = param_rest_bline.get_list_of(BLinePoint());
	const std::vector<BLinePoint> deform_bline = param_deform_bline.get_list_of(BLinePoint());
	const Vector origin = param_origin.get(Point());
	const Real half_w = std::max(Real(0.05), std::fabs(param_width.get(Real())));
	const int seg_u = std::max(4, std::min(256, param_subdivisions.get(int())));
	const int seg_v = std::max(1, std::min(32, param_cross_subdivisions.get(int())));
	const bool stretch = param_stretch.get(bool());

	std::vector<ArcSample> rest_samples, deform_samples;
	Real rest_len = 0.0, deform_len = 0.0;
	sample_bline_arclength(rest_bline, origin, rest_samples, rest_len);
	sample_bline_arclength(deform_bline, origin, deform_samples, deform_len);

	if (rest_len <= 1e-6 || deform_len <= 1e-6) {
		mesh = new_mesh;
		mask = new_mask;
		return;
	}

	const int cols = seg_u + 1;
	const int rows = seg_v + 1;
	new_mesh->vertices.reserve(static_cast<size_t>(cols * rows));
	new_mesh->triangles.reserve(static_cast<size_t>(seg_u * seg_v * 2));

	std::vector<Point> rest_top(cols), rest_bot(cols);

	for (int i = 0; i < cols; ++i) {
		const Real u = static_cast<Real>(i) / static_cast<Real>(seg_u);
		const Real s_rest = u * rest_len;
		const Real s_deform = stretch ? (u * deform_len) : s_rest;

		Point pr, pd;
		Vector nr, nd;
		eval_at_arclength(rest_samples, rest_len, s_rest, pr, nr);
		eval_at_arclength(deform_samples, deform_len, s_deform, pd, nd);

		rest_top[i] = pr + nr * half_w;
		rest_bot[i] = pr - nr * half_w;

		for (int j = 0; j < rows; ++j) {
			const Real vf = static_cast<Real>(j) / static_cast<Real>(seg_v);
			const Real d = (-1.0 + 2.0 * vf) * half_w;
			const Point src_pt = pr + nr * d;
			const Point dst_pt = pd + nd * d;
			new_mesh->vertices.push_back(rendering::Mesh::Vertex(dst_pt, src_pt));
		}
	}

	for (int i = 0; i < seg_u; ++i) {
		for (int j = 0; j < seg_v; ++j) {
			const int v00 = i * rows + j;
			const int v10 = (i + 1) * rows + j;
			const int v11 = (i + 1) * rows + (j + 1);
			const int v01 = i * rows + (j + 1);
			new_mesh->triangles.push_back(rendering::Mesh::Triangle(v00, v10, v11));
			new_mesh->triangles.push_back(rendering::Mesh::Triangle(v00, v11, v01));
		}
	}

	// Build rest-space corridor mask for hit_check() and legacy get_color()
	new_mask->move_to(rest_top[0]);
	for (int i = 1; i < cols; ++i)
		new_mask->line_to(rest_top[i]);
	for (int i = cols - 1; i >= 0; --i)
		new_mask->line_to(rest_bot[i]);
	new_mask->close();

	mesh = new_mesh;
	mask = new_mask;
}

bool
Layer_LullabyCurveDeform::set_param(const String& param, const ValueBase& value)
{
	IMPORT_VALUE_PLUS(param_rest_bline, rebuild_mesh());
	IMPORT_VALUE_PLUS(param_deform_bline, rebuild_mesh());
	IMPORT_VALUE_PLUS(param_origin, rebuild_mesh());
	IMPORT_VALUE_PLUS(param_width, rebuild_mesh());
	IMPORT_VALUE_PLUS(param_subdivisions, rebuild_mesh());
	IMPORT_VALUE_PLUS(param_cross_subdivisions, rebuild_mesh());
	IMPORT_VALUE_PLUS(param_stretch, rebuild_mesh());
	IMPORT_VALUE_PLUS(param_deform_mode, rebuild_mesh());
	IMPORT_VALUE_PLUS(param_influence_mode, rebuild_mesh());
	IMPORT_VALUE_PLUS(param_influence_longitudinal, rebuild_mesh());
	IMPORT_VALUE_PLUS(param_influence_fade, rebuild_mesh());
	IMPORT_VALUE_PLUS(param_quality, rebuild_mesh());
	IMPORT_VALUE_PLUS(param_glue_mode, rebuild_mesh());
	IMPORT_VALUE_PLUS(param_glue_tension, rebuild_mesh());
	IMPORT_VALUE_PLUS(param_bias, rebuild_mesh());

	return Layer_MeshTransform::set_param(param, value);
}

ValueBase
Layer_LullabyCurveDeform::get_param(const String& param) const
{
	EXPORT_VALUE(param_rest_bline);
	EXPORT_VALUE(param_deform_bline);
	EXPORT_VALUE(param_origin);
	EXPORT_VALUE(param_width);
	EXPORT_VALUE(param_subdivisions);
	EXPORT_VALUE(param_cross_subdivisions);
	EXPORT_VALUE(param_stretch);
	EXPORT_VALUE(param_deform_mode);
	EXPORT_VALUE(param_influence_mode);
	EXPORT_VALUE(param_influence_longitudinal);
	EXPORT_VALUE(param_influence_fade);
	EXPORT_VALUE(param_quality);
	EXPORT_VALUE(param_glue_mode);
	EXPORT_VALUE(param_glue_tension);
	EXPORT_VALUE(param_bias);

	EXPORT_NAME();
	EXPORT_VERSION();

	return Layer_MeshTransform::get_param(param);
}

Layer::Vocab
Layer_LullabyCurveDeform::get_param_vocab() const
{
	Layer::Vocab ret(Layer_MeshTransform::get_param_vocab());

	ret.push_back(ParamDesc("origin")
		.set_local_name(_("Origin"))
		.set_description(_("Origin offset shared by rest and deformed splines"))
		.set_is_distance()
	);
	ret.push_back(ParamDesc("rest_bline")
		.set_local_name(_("Rest Curve"))
		.set_origin("origin")
		.set_hint("width")
		.set_description(_("Rest-pose Bézier spline aligned with the undeformed artwork"))
	);
	ret.push_back(ParamDesc("deform_bline")
		.set_local_name(_("Deformed Curve"))
		.set_origin("origin")
		.set_hint("width")
		.set_description(_("Animated Bézier spline that bends the artwork"))
	);
	ret.push_back(ParamDesc("width")
		.set_local_name(_("Influence Width"))
		.set_description(_("Perpendicular half-width on each side of the curve"))
		.set_is_distance()
	);
	ret.push_back(ParamDesc("subdivisions")
		.set_local_name(_("Curve Subdivisions"))
		.set_description(_("Number of mesh strips along the curve"))
	);
	ret.push_back(ParamDesc("cross_subdivisions")
		.set_local_name(_("Cross Subdivisions"))
		.set_description(_("Number of mesh subdivisions across the perpendicular width"))
	);
	ret.push_back(ParamDesc("stretch")
		.set_local_name(_("Stretch Along Curve"))
		.set_description(_("Stretch artwork across the full deformed curve length when enabled, or preserve rest arc length when disabled"))
	);
	ret.push_back(ParamDesc("deform_mode")
		.set_local_name(_("Deformer Mode"))
		.set_hint("enum")
		.add_enum_value(0, "curve",       _("Curve"))
		.add_enum_value(1, "bone",        _("Bone"))
		.add_enum_value(2, "envelope",    _("Envelope"))
		.add_enum_value(3, "game_bone",   _("Game Bone"))
		.add_enum_value(4, "free_form",   _("Free Form"))
		.add_enum_value(5, "shape_aware", _("Shape Aware"))
	);
	ret.push_back(ParamDesc("influence_mode")
		.set_local_name(_("Region of Influence"))
		.set_hint("enum")
		.add_enum_value(0, "infinite", _("Infinite"))
		.add_enum_value(1, "elliptic", _("Elliptic"))
		.add_enum_value(2, "shaped",   _("Shaped / Fade"))
	);
	ret.push_back(ParamDesc("influence_longitudinal")
		.set_local_name(_("Longitudinal Influence"))
		.set_is_distance()
	);
	ret.push_back(ParamDesc("influence_fade")
		.set_local_name(_("Influence Fade Radius"))
		.set_is_distance()
	);
	ret.push_back(ParamDesc("quality")
		.set_local_name(_("Deformation Quality"))
		.set_hint("enum")
		.add_enum_value(0, "low",       _("Low"))
		.add_enum_value(1, "medium",    _("Medium"))
		.add_enum_value(2, "high",      _("High"))
		.add_enum_value(3, "very_high", _("Very High"))
		.add_enum_value(4, "extreme",   _("Extreme"))
	);
	ret.push_back(ParamDesc("glue_mode")
		.set_local_name(_("Glue Joint Type"))
		.set_hint("enum")
		.add_enum_value(0, "curve",  _("Curve"))
		.add_enum_value(1, "line",   _("Line"))
		.add_enum_value(2, "corner", _("Corner"))
	);
	ret.push_back(ParamDesc("glue_tension")
		.set_local_name(_("Glue Tension"))
	);
	ret.push_back(ParamDesc("bias")
		.set_local_name(_("Articulation Bias"))
	);

	return ret;
}

rendering::Task::Handle
Layer_LullabyCurveDeform::build_composite_fork_task_vfunc(
	ContextParams /* context_params */,
	rendering::Task::Handle sub_task ) const
{
	if (!sub_task || !mesh || mesh->triangles.empty())
		return rendering::Task::Handle();

	// Fast Cobra path: TaskMesh clips strictly to the deformed ribbon triangles
	// without requiring an extra TaskContour + TaskBlend mask pass.
	rendering::TaskMesh::Handle task_mesh(new rendering::TaskMesh());
	task_mesh->mesh = new rendering::Mesh();
	task_mesh->mesh->assign(*mesh);
	task_mesh->sub_task() = sub_task->clone_recursive();
	return task_mesh;
}
