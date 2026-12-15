/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/cameramanager.h
**	\brief T3.2 Studio Camera Manager (Add Camera, Parent Peg, Perspective /
**	       Orthographic, Truck Z, Animatable FOV, Maintain Size, Top/Side
**	       Multiplane Views, Render from Chosen Camera, Line Thickness Preview).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIGAPP_CAMERAMANAGER_H
#define __SYNFIGAPP_CAMERAMANAGER_H

#include <vector>

#include <synfig/angle.h>
#include <synfig/canvas.h>
#include <synfig/layer.h>
#include <synfig/rect.h>
#include <synfig/string.h>
#include <synfig/surface.h>
#include <synfig/time.h>
#include <synfig/vector.h>

namespace synfigapp {

class CanvasInterface;

struct MultiplaneItem {
	synfig::String name;
	synfig::Layer::Handle layer;
	synfig::Point center;
	synfig::Real z_depth;
	synfig::Real apparent_scale;
	synfig::Rect bounds;

	MultiplaneItem(): center(0, 0), z_depth(0), apparent_scale(1) {}
};

struct CameraFrustum2D {
	synfig::Point apex;      //!< Camera position in (X,Z) for Top View or (Y,Z) for Side View
	synfig::Point near_left;
	synfig::Point near_right;
	synfig::Point far_left;
	synfig::Point far_right;
};

struct MultiplaneLayout {
	bool is_top_view; //!< true = Top View (X vs Z), false = Side View (Y vs Z)
	CameraFrustum2D frustum;
	std::vector<MultiplaneItem> items;

	MultiplaneLayout(): is_top_view(true) {}
};

namespace CameraManager {

//! Compute Harmony-calibrated base distance for a vertical FOV in degrees (default 41.11 deg -> 12.0).
synfig::Real base_distance_for_fov(synfig::Real fov_deg);

//! Perspective or Orthographic apparent scale for a layer at `layer_z` seen from camera at `cam_z`.
synfig::Real perspective_scale(
	synfig::Real cam_z,
	synfig::Real layer_z,
	synfig::Real zoom,
	synfig::Real fov_deg,
	bool orthographic);

//! Maintain Size multiplier when moving a layer from `old_z` to `new_z` so apparent camera size stays constant.
synfig::Real maintain_size_factor(
	synfig::Real old_z,
	synfig::Real new_z,
	synfig::Real cam_z,
	synfig::Real fov_deg);

//! Add a native `lullaby_camera` layer to the scene (undoable).
//! When `with_parent_peg` is true, also creates a `Camera-P` peg descriptor linked to the camera's peg params.
synfig::Layer::Handle add_camera(
	CanvasInterface& ci,
	const synfig::String& name = "Camera",
	bool with_parent_peg = false,
	bool orthographic = false,
	bool make_active = true);

//! List all `lullaby_camera` layers in `canvas`.
std::vector<synfig::Layer::Handle> list_cameras(const synfig::Canvas::Handle& canvas);

//! Return the currently active `lullaby_camera` layer in `canvas` (or null).
synfig::Layer::Handle get_active_camera(const synfig::Canvas::Handle& canvas);

//! Make `chosen_camera` the active camera in `canvas` (deactivating other cameras, undoable).
bool set_active_camera(CanvasInterface& ci, const synfig::Layer::Handle& chosen_camera);

//! Set camera numeric properties (Position X/Y, Z, Angle, Zoom) undoably.
bool set_camera_pose(
	CanvasInterface& ci,
	const synfig::Layer::Handle& cam,
	const synfig::Vector& position,
	synfig::Real z_pos,
	const synfig::Angle& angle,
	synfig::Real zoom);

//! Truck camera in/out along Z by `delta_z` undoably.
bool truck_camera(CanvasInterface& ci, const synfig::Layer::Handle& cam, synfig::Real delta_z);

//! Switch between Perspective (false) and Orthographic (true) undoably.
bool set_camera_orthographic(CanvasInterface& ci, const synfig::Layer::Handle& cam, bool orthographic);

//! Set Override Scene FOV & custom FOV degrees undoably.
bool set_camera_fov(
	CanvasInterface& ci,
	const synfig::Layer::Handle& cam,
	bool override_scene_fov,
	synfig::Real fov_deg);

//! Toggle Camera Line Thickness Preview undoably.
bool set_line_thickness_preview(CanvasInterface& ci, const synfig::Layer::Handle& cam, bool enabled);

//! Drive the camera through its Parent Peg parameters (undoable).
bool set_camera_peg_pose(
	CanvasInterface& ci,
	const synfig::Layer::Handle& cam,
	const synfig::Vector& peg_pos,
	synfig::Real peg_z,
	const synfig::Angle& peg_angle,
	synfig::Real peg_scale);

//! Keyframe camera animation (Position, Z, Angle, Zoom, FOV) at time `t` via ValueNode_Animated.
bool animate_camera_key(
	CanvasInterface& ci,
	const synfig::Layer::Handle& cam,
	synfig::Time t,
	const synfig::Vector& position,
	synfig::Real z_pos,
	const synfig::Angle& angle,
	synfig::Real zoom,
	synfig::Real fov_deg);

//! Maintain Size tool: move `layer` to `new_z` (z_depth) while scaling it to preserve apparent size in `cam`.
//! Works on group/PasteCanvas layers (`transformation.scale`) and shapes/zoom layers. Undoable.
synfig::Real apply_maintain_size(
	CanvasInterface& ci,
	const synfig::Layer::Handle& layer,
	synfig::Real new_z,
	const synfig::Layer::Handle& cam);

//! Compute Top View (X, Z) or Side View (Y, Z) multiplane layout and camera frustum.
MultiplaneLayout compute_multiplane_layout(
	const synfig::Canvas::Handle& canvas,
	const synfig::Layer::Handle& cam,
	bool top_view);

//! Render `canvas` from `chosen_camera` cleanly without permanently mutating which camera is active.
synfig::Surface render_from_camera(
	const synfig::Canvas::Handle& canvas,
	const synfig::Layer::Handle& chosen_camera,
	int width,
	int height,
	synfig::Time t);

} // namespace CameraManager
} // namespace synfigapp

#endif // __SYNFIGAPP_CAMERAMANAGER_H
