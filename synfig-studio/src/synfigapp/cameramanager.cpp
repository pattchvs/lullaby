/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/cameramanager.cpp
**	\brief T3.2 Studio Camera Manager implementation.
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

#include "cameramanager.h"

#include <algorithm>
#include <cmath>

#include <synfig/context.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/software/surfacesw.h>
#include <synfig/rendering/surface.h>
#include <synfig/rendering/task.h>
#include <synfig/transformation.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/localization.h>

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

static const double kPi = 3.14159265358979323846;
static const double kDefaultFovDeg = 41.11209;
static const double kDefaultBaseDist = 12.0;

static bool set_animated_waypoint(
	const Layer::Handle& layer,
	const String& param_name,
	const ValueBase& value,
	Time t)
{
	if (!layer) return false;
	ValueNode_Animated::Handle anim;
	if (layer->dynamic_param_list().count(param_name))
		anim = ValueNode_Animated::Handle::cast_dynamic(layer->dynamic_param_list().at(param_name));
	if (!anim) {
		anim = ValueNode_Animated::create(value.get_type());
		if (!anim) return false;
		layer->connect_dynamic_param(param_name, ValueNode::LooseHandle(anim));
	}
	Waypoint wp(value, t);
	wp.set_before(INTERPOLATION_LINEAR);
	wp.set_after(INTERPOLATION_LINEAR);
	anim->add(wp);
	return true;
}

static void read_camera_effective(
	const Layer::Handle& cam,
	Vector& pos,
	Real& z_pos,
	Real& zoom,
	Real& fov_deg,
	bool& ortho)
{
	pos = Vector(0, 0);
	z_pos = 0.0;
	zoom = 1.0;
	fov_deg = Real(kDefaultFovDeg);
	ortho = false;
	if (!cam) return;
	pos = cam->get_param("position").get(Vector()) + cam->get_param("peg_position").get(Vector());
	z_pos = cam->get_param("z_pos").get(Real()) + cam->get_param("peg_z_pos").get(Real());
	const Real peg_s = std::max(Real(0.01), cam->get_param("peg_scale").get(Real()));
	zoom = std::max(Real(0.01), cam->get_param("zoom").get(Real()) / peg_s);
	ortho = (cam->get_param("camera_type").get(int()) == 1);
	const bool ov = cam->get_param("override_scene_fov").get(bool());
	fov_deg = ov ? cam->get_param("fov_deg").get(Real()) : cam->get_param("scene_fov_deg").get(Real());
}

} // anonymous namespace

Real
CameraManager::base_distance_for_fov(Real fov_deg)
{
	const double clamped = std::max(5.0, std::min(150.0, double(fov_deg)));
	const double ref_tan = std::tan(kDefaultFovDeg * 0.5 * kPi / 180.0);
	const double cur_tan = std::tan(clamped * 0.5 * kPi / 180.0);
	return Real(kDefaultBaseDist * (ref_tan / std::max(1e-4, cur_tan)));
}

Real
CameraManager::perspective_scale(Real cam_z, Real layer_z, Real zoom, Real fov_deg, bool orthographic)
{
	const Real safe_zoom = std::max(Real(0.01), zoom);
	if (orthographic)
		return safe_zoom;
	const Real base_d = base_distance_for_fov(fov_deg);
	// Synfig z_depth increases going further into background
	const Real dist = std::max(Real(0.25), base_d + (layer_z - cam_z));
	return safe_zoom * (base_d / dist);
}

Real
CameraManager::maintain_size_factor(Real old_z, Real new_z, Real cam_z, Real fov_deg)
{
	const Real base_d = base_distance_for_fov(fov_deg);
	const Real d_old = std::max(Real(0.25), base_d + (old_z - cam_z));
	const Real d_new = std::max(Real(0.25), base_d + (new_z - cam_z));
	return d_new / d_old;
}

Layer::Handle
CameraManager::add_camera(
	CanvasInterface& ci,
	const String& name,
	bool with_parent_peg,
	bool orthographic,
	bool make_active)
{
	Canvas::Handle canvas = ci.get_canvas();
	if (!canvas || !ci.get_instance())
		return Layer::Handle();

	Action::PassiveGrouper group(ci.get_instance().get(), _("Add Camera"));

	if (make_active) {
		const std::vector<Layer::Handle> existing = list_cameras(canvas);
		for (size_t i = 0; i < existing.size(); ++i)
			ci.change_value(ValueDesc(existing[i], "active_camera"), ValueBase(false));
	}

	Layer::Handle cam = ci.layer_create("lullaby_camera", canvas);
	if (!cam)
		return Layer::Handle();
	const String label = name.empty() ? String("Camera") : name;
	cam->set_description(with_parent_peg ? (label + " [Peg: " + label + "-P]") : label);
	cam->set_param("camera_type", ValueBase(orthographic ? 1 : 0));
	cam->set_param("active_camera", ValueBase(make_active));

	if (!ci.layer_add_action(cam))
		return Layer::Handle();
	// Place camera at top of stack (depth 0) so it sees all scene layers below it
	if (cam->get_depth() > 0)
		ci.layer_move_action(cam, 0);
	return cam;
}

std::vector<Layer::Handle>
CameraManager::list_cameras(const Canvas::Handle& canvas)
{
	std::vector<Layer::Handle> out;
	if (!canvas)
		return out;
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		if (*it && (*it)->get_name() == "lullaby_camera")
			out.push_back(*it);
	}
	return out;
}

Layer::Handle
CameraManager::get_active_camera(const Canvas::Handle& canvas)
{
	const std::vector<Layer::Handle> cams = list_cameras(canvas);
	for (size_t i = 0; i < cams.size(); ++i) {
		if (cams[i]->active() && cams[i]->get_param("active_camera").get(bool()))
			return cams[i];
	}
	return Layer::Handle();
}

bool
CameraManager::set_active_camera(CanvasInterface& ci, const Layer::Handle& chosen_camera)
{
	Canvas::Handle canvas = ci.get_canvas();
	if (!canvas || !chosen_camera || !ci.get_instance())
		return false;
	Action::PassiveGrouper group(ci.get_instance().get(), _("Set Active Camera"));
	const std::vector<Layer::Handle> cams = list_cameras(canvas);
	bool found = false;
	for (size_t i = 0; i < cams.size(); ++i) {
		const bool is_target = (cams[i] == chosen_camera);
		if (is_target) found = true;
		ci.change_value(ValueDesc(cams[i], "active_camera"), ValueBase(is_target));
	}
	return found;
}

bool
CameraManager::set_camera_pose(
	CanvasInterface& ci,
	const Layer::Handle& cam,
	const Vector& position,
	Real z_pos,
	const Angle& angle,
	Real zoom)
{
	if (!cam || !ci.get_instance())
		return false;
	Action::PassiveGrouper group(ci.get_instance().get(), _("Set Camera Pose"));
	bool ok = true;
	ok &= ci.change_value(ValueDesc(cam, "position"), ValueBase(position));
	ok &= ci.change_value(ValueDesc(cam, "z_pos"), ValueBase(z_pos));
	ok &= ci.change_value(ValueDesc(cam, "angle"), ValueBase(angle));
	ok &= ci.change_value(ValueDesc(cam, "zoom"), ValueBase(std::max(Real(0.01), zoom)));
	return ok;
}

bool
CameraManager::truck_camera(CanvasInterface& ci, const Layer::Handle& cam, Real delta_z)
{
	if (!cam) return false;
	const Real cur_z = cam->get_param("z_pos").get(Real());
	return ci.change_value(ValueDesc(cam, "z_pos"), ValueBase(cur_z + delta_z));
}

bool
CameraManager::set_camera_orthographic(CanvasInterface& ci, const Layer::Handle& cam, bool orthographic)
{
	if (!cam) return false;
	return ci.change_value(ValueDesc(cam, "camera_type"), ValueBase(orthographic ? 1 : 0));
}

bool
CameraManager::set_camera_fov(
	CanvasInterface& ci,
	const Layer::Handle& cam,
	bool override_scene_fov,
	Real fov_deg)
{
	if (!cam || !ci.get_instance()) return false;
	Action::PassiveGrouper group(ci.get_instance().get(), _("Set Camera FOV"));
	bool ok = ci.change_value(ValueDesc(cam, "override_scene_fov"), ValueBase(override_scene_fov));
	ok &= ci.change_value(ValueDesc(cam, "fov_deg"), ValueBase(std::max(Real(5.0), std::min(Real(150.0), fov_deg))));
	return ok;
}

bool
CameraManager::set_line_thickness_preview(CanvasInterface& ci, const Layer::Handle& cam, bool enabled)
{
	if (!cam) return false;
	return ci.change_value(ValueDesc(cam, "line_thickness_preview"), ValueBase(enabled));
}

bool
CameraManager::set_camera_peg_pose(
	CanvasInterface& ci,
	const Layer::Handle& cam,
	const Vector& peg_pos,
	Real peg_z,
	const Angle& peg_angle,
	Real peg_scale)
{
	if (!cam || !ci.get_instance()) return false;
	Action::PassiveGrouper group(ci.get_instance().get(), _("Transform Camera Parent Peg"));
	bool ok = true;
	ok &= ci.change_value(ValueDesc(cam, "peg_position"), ValueBase(peg_pos));
	ok &= ci.change_value(ValueDesc(cam, "peg_z_pos"), ValueBase(peg_z));
	ok &= ci.change_value(ValueDesc(cam, "peg_angle"), ValueBase(peg_angle));
	ok &= ci.change_value(ValueDesc(cam, "peg_scale"), ValueBase(std::max(Real(0.01), peg_scale)));
	return ok;
}

bool
CameraManager::animate_camera_key(
	CanvasInterface& ci,
	const Layer::Handle& cam,
	Time t,
	const Vector& position,
	Real z_pos,
	const Angle& angle,
	Real zoom,
	Real fov_deg)
{
	if (!cam || !ci.get_instance())
		return false;
	Action::PassiveGrouper group(ci.get_instance().get(), _("Animate Camera"));
	cam->set_param("override_scene_fov", ValueBase(true));
	bool ok = true;
	ok &= set_animated_waypoint(cam, "position", ValueBase(position), t);
	ok &= set_animated_waypoint(cam, "z_pos", ValueBase(z_pos), t);
	ok &= set_animated_waypoint(cam, "angle", ValueBase(angle), t);
	ok &= set_animated_waypoint(cam, "zoom", ValueBase(std::max(Real(0.01), zoom)), t);
	ok &= set_animated_waypoint(cam, "fov_deg", ValueBase(std::max(Real(5.0), std::min(Real(150.0), fov_deg))), t);
	return ok;
}

Real
CameraManager::apply_maintain_size(
	CanvasInterface& ci,
	const Layer::Handle& layer,
	Real new_z,
	const Layer::Handle& cam)
{
	if (!layer || !ci.get_instance())
		return Real(1.0);

	Vector cam_pos;
	Real cam_z = 0.0, zoom = 1.0, fov = Real(kDefaultFovDeg);
	bool ortho = false;
	read_camera_effective(cam, cam_pos, cam_z, zoom, fov, ortho);

	const Real old_z = layer->get_z_depth();
	const Real factor = ortho ? Real(1.0) : maintain_size_factor(old_z, new_z, cam_z, fov);

	Action::PassiveGrouper group(ci.get_instance().get(), _("Maintain Size"));
	ci.change_value(ValueDesc(layer, "z_depth"), ValueBase(new_z));

	if (std::fabs(factor - 1.0) > 1e-5) {
		if (Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(layer)) {
			Transformation xf = pc->get_param("transformation").get(Transformation());
			xf.scale = Vector(xf.scale[0] * factor, xf.scale[1] * factor);
			ci.change_value(ValueDesc(layer, "transformation"), ValueBase(xf));
		} else {
			ValueBase rad_vb = layer->get_param("radius");
			if (rad_vb.get_type() == type_real)
				ci.change_value(ValueDesc(layer, "radius"), ValueBase(rad_vb.get(Real()) * factor));
		}
	}
	return factor;
}

MultiplaneLayout
CameraManager::compute_multiplane_layout(
	const Canvas::Handle& canvas,
	const Layer::Handle& cam,
	bool top_view)
{
	MultiplaneLayout layout;
	layout.is_top_view = top_view;
	if (!canvas)
		return layout;

	Vector cam_pos;
	Real cam_z = 0.0, zoom = 1.0, fov = Real(kDefaultFovDeg);
	bool ortho = false;
	read_camera_effective(cam, cam_pos, cam_z, zoom, fov, ortho);

	const Real base_d = base_distance_for_fov(fov);
	const Rect rd_rect(canvas->rend_desc().get_tl(), canvas->rend_desc().get_br());
	const Real half_span = top_view
		? Real(0.5 * (rd_rect.maxx - rd_rect.minx))
		: Real(0.5 * (rd_rect.maxy - rd_rect.miny));
	const Real cam_axis = top_view ? cam_pos[0] : cam_pos[1];

	layout.frustum.apex       = Point(cam_axis, cam_z + base_d);
	layout.frustum.near_left  = Point(cam_axis - half_span / zoom, cam_z);
	layout.frustum.near_right = Point(cam_axis + half_span / zoom, cam_z);
	const Real far_scale = ortho ? Real(1.0) : Real(2.0);
	layout.frustum.far_left   = Point(cam_axis - (half_span / zoom) * far_scale, cam_z - base_d);
	layout.frustum.far_right  = Point(cam_axis + (half_span / zoom) * far_scale, cam_z - base_d);

	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		const Layer::Handle& l = *it;
		if (!l || !l->active() || l->get_name() == "lullaby_camera")
			continue;
		MultiplaneItem item;
		item.layer = l;
		item.name = l->get_description().empty() ? l->get_name() : l->get_description();
		item.z_depth = l->get_z_depth();
		item.bounds = l->get_bounding_rect();
		if (item.bounds.is_valid())
			item.center = Point(0.5 * (item.bounds.minx + item.bounds.maxx), 0.5 * (item.bounds.miny + item.bounds.maxy));
		item.apparent_scale = perspective_scale(cam_z, item.z_depth, zoom, fov, ortho);
		layout.items.push_back(item);
	}
	return layout;
}

Surface
CameraManager::render_from_camera(
	const Canvas::Handle& canvas,
	const Layer::Handle& chosen_camera,
	int width,
	int height,
	Time t)
{
	if (!canvas || width <= 0 || height <= 0)
		return Surface();

	// Save active_camera state of all cameras, activate ONLY chosen_camera temporarily
	const std::vector<Layer::Handle> cams = list_cameras(canvas);
	std::vector<bool> saved_active(cams.size(), false);
	for (size_t i = 0; i < cams.size(); ++i) {
		saved_active[i] = cams[i]->get_param("active_camera").get(bool());
		cams[i]->set_param("active_camera", ValueBase(cams[i] == chosen_camera));
	}

	canvas->set_time(t);
	rendering::Renderer::Handle renderer = rendering::Renderer::get_renderer("software");
	if (!renderer)
		renderer = rendering::Renderer::get_renderer("");
	rendering::Task::Handle task = canvas->get_context(ContextParams()).build_rendering_task();

	// Restore camera active states immediately after building the immutable task tree
	for (size_t i = 0; i < cams.size(); ++i)
		cams[i]->set_param("active_camera", ValueBase(saved_active[i]));

	if (!task || !renderer)
		return Surface(width, height);

	rendering::SurfaceResource::Handle sr = new rendering::SurfaceResource();
	sr->create(width, height);
	task->target_surface = sr;
	task->target_rect = RectInt(0, 0, width, height);
	task->source_rect = Rect(canvas->rend_desc().get_tl(), canvas->rend_desc().get_br());
	rendering::Task::List list;
	list.push_back(task);
	renderer->run(list);
	rendering::SurfaceResource::LockRead<rendering::SurfaceSW> lock(sr);
	return lock ? lock->get_surface() : Surface(width, height);
}
