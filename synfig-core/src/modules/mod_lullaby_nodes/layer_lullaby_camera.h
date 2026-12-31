/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_nodes/layer_lullaby_camera.h
**	\brief T3.2 Native Core Camera Layer (Perspective multiplane Z parallax,
**	       Orthographic, animatable Position/Z/Angle/Zoom/FOV, Parent Peg
**	       composition, multi-camera selection, Line Thickness preview).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_LAYER_LULLABY_CAMERA_H
#define __SYNFIG_LAYER_LULLABY_CAMERA_H

#include <synfig/angle.h>
#include <synfig/layer.h>
#include <synfig/matrix.h>
#include <synfig/vector.h>

namespace synfig {

class Layer_LullabyCamera : public Layer
{
	SYNFIG_LAYER_MODULE_EXT

private:
	ValueBase param_position;
	ValueBase param_z_pos;
	ValueBase param_angle;
	ValueBase param_zoom;
	ValueBase param_camera_type;          //!< 0 = Perspective, 1 = Orthographic
	ValueBase param_override_scene_fov;
	ValueBase param_fov_deg;
	ValueBase param_scene_fov_deg;
	ValueBase param_line_thickness_preview;
	ValueBase param_active_camera;
	ValueBase param_peg_position;
	ValueBase param_peg_z_pos;
	ValueBase param_peg_angle;
	ValueBase param_peg_scale;
	ValueBase param_depth_of_field;       //!< blur the layers away from the focus
	ValueBase param_focus_z;              //!< the Z that stays sharp
	ValueBase param_aperture;             //!< f-number: smaller opens more and blurs more

	friend class LullabyCamera_Trans;

	void effective_pose(
		Vector& out_pos,
		Real& out_z,
		Angle& out_angle,
		Real& out_zoom,
		Real& out_fov_deg,
		int& out_type) const;

	Matrix layer_view_matrix(Real layer_z) const;

public:
	Layer_LullabyCamera();

	static Real base_distance_for_fov(Real fov_deg);
	static Real perspective_scale(Real cam_z, Real layer_z, Real zoom, Real fov_deg, bool orthographic);

	virtual String get_local_name() const override;
	virtual bool set_param(const String& param, const ValueBase& value) override;
	virtual ValueBase get_param(const String& param) const override;
	virtual Vocab get_param_vocab() const override;

	//! Blur size (scene units) of a layer at Z \a layer_z: none at the focus, more far from it and with a wide aperture
	static Real depth_blur_size(Real layer_z, Real focus_z, Real aperture);

	virtual Layer::Handle hit_check(Context context, const Point& pos) const override;
	virtual Color get_color(Context context, const Point& pos) const override;
	virtual etl::handle<Transform> get_transform() const override;
	virtual Rect get_full_bounding_rect(Context context) const override;

protected:
	virtual rendering::Task::Handle build_rendering_task_vfunc(Context context) const override;
};

} // END of namespace synfig

#endif // __SYNFIG_LAYER_LULLABY_CAMERA_H
