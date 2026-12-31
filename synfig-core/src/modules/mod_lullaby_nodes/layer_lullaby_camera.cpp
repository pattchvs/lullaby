/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_nodes/layer_lullaby_camera.cpp
**	\brief T3.2 Native Core Camera Layer implementation.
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

#include "layer_lullaby_camera.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <vector>

#include <synfig/context.h>
#include <synfig/localization.h>
#include <synfig/paramdesc.h>
#include <synfig/layers/layer_composite_fork.h>
#include <synfig/rendering/common/task/taskblend.h>
#include <synfig/rendering/common/task/taskblur.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/transform.h>
#include <synfig/valuenode.h>

#endif

using namespace synfig;

SYNFIG_LAYER_INIT(Layer_LullabyCamera);
SYNFIG_LAYER_SET_NAME(Layer_LullabyCamera, "lullaby_camera");
SYNFIG_LAYER_SET_LOCAL_NAME(Layer_LullabyCamera, N_("Camera"));
SYNFIG_LAYER_SET_CATEGORY(Layer_LullabyCamera, N_("Transform"));
SYNFIG_LAYER_SET_VERSION(Layer_LullabyCamera, "1.0");

namespace {

static const double kPi = 3.14159265358979323846;
static const double kDefaultFovDeg = 41.11209; // Harmony standard 12-field vertical FOV
static const double kDefaultBaseDist = 12.0;

} // anonymous namespace

Layer_LullabyCamera::Layer_LullabyCamera():
	param_position(ValueBase(Vector(0.0, 0.0))),
	param_z_pos(ValueBase(Real(0.0))),
	param_angle(ValueBase(Angle::zero())),
	param_zoom(ValueBase(Real(1.0))),
	param_camera_type(ValueBase(int(0))), // 0 = Perspective, 1 = Orthographic
	param_override_scene_fov(ValueBase(false)),
	param_fov_deg(ValueBase(Real(kDefaultFovDeg))),
	param_scene_fov_deg(ValueBase(Real(kDefaultFovDeg))),
	param_line_thickness_preview(ValueBase(false)),
	param_active_camera(ValueBase(true)),
	param_peg_position(ValueBase(Vector(0.0, 0.0))),
	param_peg_z_pos(ValueBase(Real(0.0))),
	param_peg_angle(ValueBase(Angle::zero())),
	param_peg_scale(ValueBase(Real(1.0))),
	param_depth_of_field(ValueBase(false)),
	param_focus_z(ValueBase(Real(0.0))),
	param_aperture(ValueBase(Real(5.6)))
{
	set_z_depth(-10000.0f); // Always sort in front of scene layers in Canvas::get_context()
	SET_INTERPOLATION_DEFAULTS();
	SET_STATIC_DEFAULTS();
}

Real
Layer_LullabyCamera::base_distance_for_fov(Real fov_deg)
{
	const double clamped = std::max(5.0, std::min(150.0, double(fov_deg)));
	const double ref_tan = std::tan(kDefaultFovDeg * 0.5 * kPi / 180.0);
	const double cur_tan = std::tan(clamped * 0.5 * kPi / 180.0);
	return Real(kDefaultBaseDist * (ref_tan / std::max(1e-4, cur_tan)));
}

Real
Layer_LullabyCamera::perspective_scale(Real cam_z, Real layer_z, Real zoom, Real fov_deg, bool orthographic)
{
	const Real safe_zoom = std::max(Real(0.01), zoom);
	if (orthographic)
		return safe_zoom;
	const Real base_d = base_distance_for_fov(fov_deg);
	// Synfig z_depth increases going further into background (0 = foreground, +12 = far background)
	const Real dist = std::max(Real(0.25), base_d + (layer_z - cam_z));
	return safe_zoom * (base_d / dist);
}

void
Layer_LullabyCamera::effective_pose(
	Vector& out_pos,
	Real& out_z,
	Angle& out_angle,
	Real& out_zoom,
	Real& out_fov_deg,
	int& out_type) const
{
	const Vector peg_p = param_peg_position.get(Vector());
	const Real peg_z = param_peg_z_pos.get(Real());
	const Angle peg_a = param_peg_angle.get(Angle());
	const Real peg_s = std::max(Real(0.01), param_peg_scale.get(Real()));

	const Vector loc_p = param_position.get(Vector());
	const double rad = double(Angle::rad(peg_a).get());
	const double c = std::cos(rad), s = std::sin(rad);
	const Vector rot_loc(
		(loc_p[0] * c - loc_p[1] * s) * peg_s,
		(loc_p[0] * s + loc_p[1] * c) * peg_s);

	out_pos = peg_p + rot_loc;
	out_z = peg_z + param_z_pos.get(Real());
	out_angle = peg_a + param_angle.get(Angle());
	out_zoom = std::max(Real(0.01), param_zoom.get(Real()) / peg_s);
	out_type = param_camera_type.get(int());
	const bool override_fov = param_override_scene_fov.get(bool());
	out_fov_deg = override_fov ? param_fov_deg.get(Real()) : param_scene_fov_deg.get(Real());
}

Matrix
Layer_LullabyCamera::layer_view_matrix(Real layer_z) const
{
	Vector pos;
	Real cz = 0.0, zoom = 1.0, fov = kDefaultFovDeg;
	Angle ang = Angle::zero();
	int cam_type = 0;
	effective_pose(pos, cz, ang, zoom, fov, cam_type);

	const Real sc = perspective_scale(cz, layer_z, zoom, fov, cam_type == 1);
	// Synfig Matrix multiplies row-vectors v' = v * M:
	// First translate by -pos, then rotate by -ang, then scale by sc!
	return Matrix().set_translate(-pos)
		 * Matrix().set_rotate(-ang)
		 * Matrix().set_scale(sc, sc);
}

String
Layer_LullabyCamera::get_local_name() const
{
	return _("Camera");
}

bool
Layer_LullabyCamera::set_param(const String& param, const ValueBase& value)
{
	IMPORT_VALUE(param_position);
	IMPORT_VALUE(param_z_pos);
	IMPORT_VALUE(param_angle);
	IMPORT_VALUE(param_zoom);
	IMPORT_VALUE(param_camera_type);
	IMPORT_VALUE(param_override_scene_fov);
	IMPORT_VALUE(param_fov_deg);
	IMPORT_VALUE(param_scene_fov_deg);
	IMPORT_VALUE(param_line_thickness_preview);
	IMPORT_VALUE(param_active_camera);
	IMPORT_VALUE(param_peg_position);
	IMPORT_VALUE(param_peg_z_pos);
	IMPORT_VALUE(param_peg_angle);
	IMPORT_VALUE(param_peg_scale);
	IMPORT_VALUE(param_depth_of_field);
	IMPORT_VALUE(param_focus_z);
	IMPORT_VALUE_PLUS(param_aperture, { if (param_aperture.get(Real()) < 0.5) param_aperture.set(Real(0.5)); });
	return Layer::set_param(param, value);
}

ValueBase
Layer_LullabyCamera::get_param(const String& param) const
{
	EXPORT_VALUE(param_position);
	EXPORT_VALUE(param_z_pos);
	EXPORT_VALUE(param_angle);
	EXPORT_VALUE(param_zoom);
	EXPORT_VALUE(param_camera_type);
	EXPORT_VALUE(param_override_scene_fov);
	EXPORT_VALUE(param_fov_deg);
	EXPORT_VALUE(param_scene_fov_deg);
	EXPORT_VALUE(param_line_thickness_preview);
	EXPORT_VALUE(param_active_camera);
	EXPORT_VALUE(param_peg_position);
	EXPORT_VALUE(param_peg_z_pos);
	EXPORT_VALUE(param_peg_angle);
	EXPORT_VALUE(param_peg_scale);
	EXPORT_VALUE(param_depth_of_field);
	EXPORT_VALUE(param_focus_z);
	EXPORT_VALUE(param_aperture);
	EXPORT_NAME();
	EXPORT_VERSION();
	return Layer::get_param(param);
}

Layer::Vocab
Layer_LullabyCamera::get_param_vocab() const
{
	Layer::Vocab ret = Layer::get_param_vocab();
	ret.push_back(ParamDesc("position").set_local_name(_("Position")).set_description(_("Camera XY position")));
	ret.push_back(ParamDesc("z_pos").set_local_name(_("Z Position")).set_description(_("Camera Z depth (Truck In / Truck Out)")));
	ret.push_back(ParamDesc("angle").set_local_name(_("Angle")).set_description(_("Camera roll rotation")));
	ret.push_back(ParamDesc("zoom").set_local_name(_("Zoom")).set_description(_("Camera zoom factor")));
	ret.push_back(ParamDesc("camera_type")
		.set_local_name(_("Camera Type"))
		.set_description(_("Perspective (multiplane Z parallax) or Orthographic"))
		.set_hint("enum")
		.add_enum_value(0, "perspective", _("Perspective"))
		.add_enum_value(1, "orthographic", _("Orthographic")));
	ret.push_back(ParamDesc("override_scene_fov").set_local_name(_("Override Scene FOV")).set_description(_("Use custom animatable FOV instead of scene FOV")));
	ret.push_back(ParamDesc("fov_deg").set_local_name(_("FOV (deg)")).set_description(_("Animatable vertical field of view in degrees")));
	ret.push_back(ParamDesc("scene_fov_deg").set_local_name(_("Scene FOV (deg)")).set_description(_("Default scene field of view in degrees")));
	ret.push_back(ParamDesc("line_thickness_preview").set_local_name(_("Camera Line Thickness Preview")).set_description(_("Scale vector line thickness with camera zoom/depth")));
	ret.push_back(ParamDesc("active_camera").set_local_name(_("Active Camera")).set_description(_("When enabled, renders the scene through this camera")));
	ret.push_back(ParamDesc("peg_position").set_local_name(_("Peg Position")).set_description(_("Parent peg XY offset")));
	ret.push_back(ParamDesc("peg_z_pos").set_local_name(_("Peg Z")).set_description(_("Parent peg Z offset")));
	ret.push_back(ParamDesc("peg_angle").set_local_name(_("Peg Angle")).set_description(_("Parent peg rotation")));
	ret.push_back(ParamDesc("peg_scale").set_local_name(_("Peg Scale")).set_description(_("Parent peg uniform scale")));
	ret.push_back(ParamDesc("depth_of_field").set_local_name(_("Blur Out of Focus")).set_description(_("Blur the layers that are far from the focus Z")));
	ret.push_back(ParamDesc("focus_z").set_local_name(_("Focus Z")).set_description(_("The Z depth that stays sharp")));
	ret.push_back(ParamDesc("aperture").set_local_name(_("Aperture")).set_description(_("f-number: a smaller number blurs more")));
	return ret;
}

namespace synfig {

class LullabyCamera_Trans : public Transform
{
	etl::handle<const Layer_LullabyCamera> layer;
public:
	explicit LullabyCamera_Trans(const Layer_LullabyCamera* x): Transform(x->get_guid()), layer(x) {}

	Vector perform(const Vector& x) const override
	{
		if (!layer->param_active_camera.get(bool()))
			return x;
		return layer->layer_view_matrix(0.0).get_transformed(x);
	}

	Vector unperform(const Vector& x) const override
	{
		if (!layer->param_active_camera.get(bool()))
			return x;
		Matrix m = layer->layer_view_matrix(0.0);
		return m.is_invertible() ? m.get_inverted().get_transformed(x) : x;
	}

	String get_string() const override { return "lullaby_camera"; }
};

} // namespace synfig

etl::handle<Transform>
Layer_LullabyCamera::get_transform() const
{
	return new LullabyCamera_Trans(this);
}

Layer::Handle
Layer_LullabyCamera::hit_check(Context context, const Point& pos) const
{
	if (!param_active_camera.get(bool()))
		return context.hit_check(pos);
	Matrix m = layer_view_matrix(0.0);
	const Point world_pt = m.is_invertible() ? m.get_inverted().get_transformed(pos) : pos;
	return context.hit_check(world_pt);
}

Color
Layer_LullabyCamera::get_color(Context context, const Point& pos) const
{
	if (!param_active_camera.get(bool()))
		return context.get_color(pos);
	Matrix m = layer_view_matrix(0.0);
	const Point world_pt = m.is_invertible() ? m.get_inverted().get_transformed(pos) : pos;
	return context.get_color(world_pt);
}

Rect
Layer_LullabyCamera::get_full_bounding_rect(Context context) const
{
	const Rect r = context.get_full_bounding_rect();
	if (!param_active_camera.get(bool()) || !r.is_valid())
		return r;
	const Matrix m = layer_view_matrix(0.0);
	Rect out(m.get_transformed(Point(r.minx, r.miny)));
	out.expand(m.get_transformed(Point(r.maxx, r.miny)));
	out.expand(m.get_transformed(Point(r.maxx, r.maxy)));
	out.expand(m.get_transformed(Point(r.minx, r.maxy)));
	return out;
}

namespace {

//! Stands for "what is already composed below" so that an effect layer can be built over it
class Layer_ComposedBelow : public Layer
{
public:
	explicit Layer_ComposedBelow(rendering::Task::Handle task): task_(task) { }
	Rect get_full_bounding_rect(Context) const override { return Rect::full_plane(); }
	Color get_color(Context, const Point&) const override { return Color::alpha(); }
protected:
	rendering::Task::Handle build_rendering_task_vfunc(Context) const override
		{ return task_ ? task_->clone_recursive() : rendering::Task::Handle(); }
private:
	rendering::Task::Handle task_;
};

//! Layers that change what is below them (filters, tints, blends other than Composite) act
//! on the scene as the camera sees it, instead of being placed on their own Z plane
bool acts_on_below(const Layer::Handle& l)
{
	static const std::set<String> filters = {
		"colorcorrect", "clamp", "lumakey", "chromakey", "rotate", "translate", "zoom", "warp",
		"super_sample", "timeloop", "freetime", "stroboscope", "skeleton_deformation" };
	if (filters.count(l->get_name())) return true;
	if (dynamic_cast<const Layer_CompositeFork*>(l.get())) return true;
	if (const Layer_Composite* c = dynamic_cast<const Layer_Composite*>(l.get()))
		return c->get_blend_method() != Color::BLEND_COMPOSITE;
	return false;
}

} // namespace

Real
Layer_LullabyCamera::depth_blur_size(Real layer_z, Real focus_z, Real aperture)
{
	// At f/5.6 a layer three units away from the focus blurs about a quarter unit (15 px at 60 px a unit)
	const Real kStrength = 0.5;
	return kStrength * std::fabs(layer_z - focus_z) / std::max(Real(0.5), aperture);
}

rendering::Task::Handle
Layer_LullabyCamera::build_rendering_task_vfunc(Context context) const
{
	if (!param_active_camera.get(bool()))
		return context.build_rendering_task();

	Vector pos;
	Real cz = 0.0, zoom = 1.0, fov = kDefaultFovDeg;
	Angle ang = Angle::zero();
	int cam_type = 0;
	effective_pose(pos, cz, ang, zoom, fov, cam_type);

	// Orthographic camera: single affine transform over the whole scene below
	if (cam_type == 1) {
		rendering::Task::Handle sub = context.build_rendering_task();
		if (!sub) return sub;
		rendering::TaskTransformationAffine::Handle xf = new rendering::TaskTransformationAffine();
		xf->transformation->matrix = layer_view_matrix(0.0);
		xf->sub_task() = sub;
		return xf;
	}

	// Perspective multiplane camera: collect active sibling layers below this camera
	// and apply each layer's own Z-depth perspective scale + camera pose!
	std::vector<Layer::Handle> layers;
	for (Context it = context; *it; ++it) {
		Layer::Handle l = *it;
		if (!l || !l->active())
			continue;
		if (l->get_name() == "lullaby_camera")
			continue; // never recurse into inactive/other camera layers
		layers.push_back(l);
	}
	if (layers.empty())
		return rendering::Task::Handle();

	// Empty sentinel list so each layer builds in isolation without re-rendering layers below it
	CanvasBase empty_list;
	empty_list.push_back(Layer::Handle());

	rendering::Task::Handle acc;
	// Composite back-to-front (layers.back() is furthest down the stack)
	for (size_t i = layers.size(); i > 0; --i) {
		Layer::Handle l = layers[i - 1];
		if (acts_on_below(l)) {
			// The effect over everything composed so far, in the frame of the camera
			CanvasBase over;
			over.push_back(l);
			over.push_back(new Layer_ComposedBelow(acc));
			over.push_back(Layer::Handle());
			Context over_ctx(over.begin(), context.get_params());
			if (rendering::Task::Handle t = over_ctx.build_rendering_task()) acc = t;
			continue;
		}
		CanvasBase single;
		single.push_back(l);
		single.push_back(Layer::Handle());
		Context single_ctx(single.begin(), context.get_params());
		rendering::Task::Handle ltask = single_ctx.build_rendering_task();
		if (!ltask)
			continue;

		const Real lz = l->get_z_depth();
		rendering::TaskTransformationAffine::Handle xf = new rendering::TaskTransformationAffine();
		xf->transformation->matrix = layer_view_matrix(lz);
		xf->sub_task() = ltask;
		rendering::Task::Handle placed = xf;
		if (param_depth_of_field.get(bool())) {
			// Out of focus: a Gaussian blur after the layer is placed, so it is the same on every machine
			const Real size = depth_blur_size(lz, param_focus_z.get(Real()), param_aperture.get(Real()));
			if (size > 1e-4) {
				rendering::TaskBlur::Handle blur = new rendering::TaskBlur();
				blur->blur.size = Vector(size, size);
				blur->blur.type = rendering::Blur::GAUSSIAN;
				blur->sub_task() = xf;
				placed = blur;
			}
		}

		if (!acc) {
			acc = placed;
		} else {
			rendering::TaskBlend::Handle blend = new rendering::TaskBlend();
			blend->amount = 1.0;
			blend->blend_method = Color::BLEND_COMPOSITE;
			blend->sub_task_a() = acc;
			blend->sub_task_b() = placed;
			acc = blend;
		}
	}
	return acc;
}
