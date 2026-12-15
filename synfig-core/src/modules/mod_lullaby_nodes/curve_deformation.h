/* === L U L L A B Y ======================================================= */
/*!	\file curve_deformation.h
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

#ifndef __LULLABY_CURVE_DEFORMATION_H
#define __LULLABY_CURVE_DEFORMATION_H

#include <cstdint>
#include <memory>
#include <vector>

#include <synfig/blinepoint.h>
#include <synfig/matrix.h>
#include <synfig/rendering/primitive/contour.h>
#include <synfig/rendering/task.h>

namespace synfig {

enum LullabyDeformMode {
	LULLABY_DEFORM_CURVE       = 0,
	LULLABY_DEFORM_BONE        = 1,
	LULLABY_DEFORM_ENVELOPE    = 2,
	LULLABY_DEFORM_GAME_BONE   = 3,
	LULLABY_DEFORM_FREE_FORM   = 4,
	LULLABY_DEFORM_SHAPE_AWARE = 5,
	LULLABY_DEFORM_WEIGHTED    = 6
};

enum LullabyInfluenceMode {
	LULLABY_ROI_INFINITE = 0,
	LULLABY_ROI_ELLIPTIC = 1,
	LULLABY_ROI_SHAPED   = 2
};

enum LullabyGlueMode {
	LULLABY_GLUE_CURVE  = 0,
	LULLABY_GLUE_LINE   = 1,
	LULLABY_GLUE_CORNER = 2
};

struct DeformConfig {
	int mode;                   //!< LullabyDeformMode
	int influence_mode;         //!< LullabyInfluenceMode
	Real influence_radius;      //!< Transversal radius (width)
	Real influence_longitudinal;//!< Longitudinal margin (0 = auto)
	Real influence_fade;        //!< Influence Fade Radius
	int quality;                //!< 0=Low, 1=Medium, 2=High, 3=Very High, 4=Extreme
	int glue_mode;              //!< LullabyGlueMode
	Real glue_tension;          //!< 0..1
	Real bias;                  //!< 0..1 bone articulation bias

	DeformConfig():
		mode(LULLABY_DEFORM_CURVE),
		influence_mode(LULLABY_ROI_INFINITE),
		influence_radius(1.5),
		influence_longitudinal(0.0),
		influence_fade(0.5),
		quality(2),
		glue_mode(LULLABY_GLUE_CURVE),
		glue_tension(0.5),
		bias(0.5) {}
};

struct KinematicPose {
	Point position;
	Vector direction; //!< unit tangent / X-axis direction
	Real scale;
	bool valid;

	KinematicPose(): position(0.0, 0.0), direction(1.0, 0.0), scale(1.0), valid(false) {}
};

//! Unified deformation field supporting Curve, Bone, Game Bone, Envelope (MVC),
//! Free Form (MLS), Shape Aware, and Weighted Deform for both vectors and bitmaps.
class CurveDeformation
{
public:
	CurveDeformation(): length(0.0), active(false) {}

	CurveDeformation(
		const std::vector<BLinePoint>& rest,
		const std::vector<BLinePoint>& deformed,
		const DeformConfig& cfg = DeformConfig() );

	//! Build a Weighted Deform combining multiple deformer fields by proximity & Region of Influence.
	static CurveDeformation make_weighted(const std::vector<CurveDeformation>& sources);

	//! False when the deformer cannot deform anything or rest == deformed.
	bool is_active() const { return active; }

	const DeformConfig& get_config() const { return config; }

	//! Mix the curves & config into a cache key.
	void mix_hash(uint64_t& hash) const;

	//! Region-of-influence weight in [0, 1] at rest-space point p.
	Real influence_weight(const Vector& p) const;

	//! Forward map a rest-space point to deformed space.
	Vector map(const Vector& p) const;

	//! Inverse map a deformed-space point back to rest space (damped Newton/fixed-point iteration).
	Vector inverse_map(const Vector& deformed_p) const;

	//! End of a curve and the unit direction in which it leaves.
	static bool find_tip(const std::vector<BLinePoint>& points, Vector& tip, Vector& direction);

	//! Rest point & tangent at normalized parameter t in [0, 1] along this deformer.
	bool rest_at_t(Real t, Point& out_pt, Vector& out_dir) const;

	//! Evaluate exact kinematic pose at normalized curve parameter t in [0, 1].
	KinematicPose eval_kinematic_at_t(Real t) const;

	//! Evaluate exact kinematic pose at any free rest-space point (Point Kinematic Output).
	KinematicPose eval_kinematic_at_point(const Point& rest_pt) const;

	//! Carry a point and a unit direction along with the deformer.
	void carry(Vector& p, Vector& direction) const;

	//! Exact sequential point map through a chain of deformers (two or more in sequence).
	static Vector map_chain(const std::vector<CurveDeformation>& chain, const Vector& p);

	//! Exact sequential kinematic pose through a chain of deformers.
	static KinematicPose eval_chain_kinematic(
		const std::vector<CurveDeformation>& chain,
		const Point& rest_pt,
		const Vector& rest_dir );

	//! Deform `src` contour, after placing it with `matrix`.
	rendering::Contour::Handle map(const rendering::Contour& src, const Matrix& matrix) const;

	//! Rebuild a drawing's task tree with deformed contours AND warped bitmaps.
	rendering::Task::Handle map(const rendering::Task::Handle& task, const Matrix& matrix) const;

private:
	struct Segment {
		Vector p[4]; // cubic Bezier
		Vector point(Real t) const;
		Vector tangent(Real t) const; // unit length
	};

	struct BoneSeg {
		Point rest_a, rest_b;
		Point def_a, def_b;
		Real radius_a, radius_b;
		Real rest_len;
		Vector rest_dir;
		Vector def_dir;
		Real def_len;
	};

	struct PinPoint {
		Point rest_p;
		Point def_p;
		Real radius;
	};

	DeformConfig config;
	std::vector<Segment> rest;
	std::vector<Segment> deformed;
	std::vector<Vector> samples;
	std::vector<BoneSeg> bones;
	std::vector<PinPoint> pins;
	std::vector<Point> cage_rest;
	std::vector<Point> cage_def;
	std::vector<CurveDeformation> weighted_children;
	Real length;
	bool active;

	static std::vector<Segment> make_segments(const std::vector<BLinePoint>& points, bool closed = false);
	Vector map_curve_raw(const Vector& p) const;
	Vector map_bone_raw(const Vector& p) const;
	Vector map_envelope_raw(const Vector& p) const;
	Vector map_freeform_raw(const Vector& p) const;
	Vector map_raw(const Vector& p) const;
	Vector map_direction(const Vector& p, const Vector& direction) const;
	void add_cubic(rendering::Contour& dst, const Vector& p0, const Vector& c0, const Vector& c1, const Vector& p1) const;
};

//! Cobra software task that warps any bitmap / raster sub-task through a CurveDeformation field.
class TaskNodeDeformBitmap : public rendering::Task
{
public:
	typedef etl::handle<TaskNodeDeformBitmap> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	std::shared_ptr<CurveDeformation> deform;
	Matrix pre_matrix;

	Rect calc_bounds() const override;
	void set_coords_sub_tasks() override;
};

} // namespace synfig

#endif
