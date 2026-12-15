/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_ik/valuenode_lullaby_ik2.cpp
**	\brief Implementation of the 2-bone analytical IK converter ("lullaby_ik2").
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**
**	This file is part of Lullaby (a fork of Synfig).
**
**	Lullaby is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 2 of the License, or
**	(at your option) any later version.
**
**	Lullaby is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with Lullaby.  If not, see <https://www.gnu.org/licenses/>.
**	\endlegal
*/
/* ========================================================================= */

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "valuenode_lullaby_ik2.h"

#include <algorithm>
#include <cmath>

#include <synfig/general.h>
#include <synfig/localization.h>
#include <synfig/matrix.h>
#include <synfig/valuenode_registry.h>
#include <synfig/valuenodes/valuenode_bone.h>
#include <synfig/valuenodes/valuenode_const.h>

#endif

using namespace synfig;

REGISTER_VALUENODE(ValueNode_LullabyIK2, RELEASE_VERSION_1_4_0, "lullaby_ik2", N_("IK 2-Bone"))

namespace {

constexpr Real IK_EPSILON = 1e-7;
constexpr Real IK_PI = 3.14159265358979323846;

inline Real clamp_unit(Real v)
{
	return std::max(Real(-1.0), std::min(Real(1.0), v));
}

inline Real wrap_pi(Real r)
{
	return std::atan2(std::sin(r), std::cos(r));
}

inline Angle blend_angle_shortest(const Angle& from, const Angle& to, Real weight)
{
	const Real w = std::max(Real(0.0), std::min(Real(1.0), weight));
	if (w >= Real(1.0) - IK_EPSILON)
		return to;
	if (w <= IK_EPSILON)
		return from;
	const Real raw = Angle::rad(to - from).get();
	const Real shortest = std::atan2(std::sin(raw), std::cos(raw));
	return from + Angle::rad(shortest * w);
}

inline Real clamp_angle_rad(Real r, Real lo, Real hi)
{
	if (lo > hi)
		std::swap(lo, hi);
	if (hi - lo >= Real(2.0) * IK_PI - Real(1e-5))
		return r;
	// Shift r by multiples of 2*pi to be closest to interval center
	const Real mid = Real(0.5) * (lo + hi);
	const Real rel = wrap_pi(r - mid);
	const Real shifted = mid + rel;
	if (shifted < lo)
		return lo;
	if (shifted > hi)
		return hi;
	return shifted;
}

} // anonymous namespace

LullabyIK2Solution
synfig::solve_lullaby_ik2(
	const Vector& delta,
	Real length1,
	Real length2,
	bool bend_positive)
{
	LullabyIK2Solution sol;
	const Real l1 = std::max(std::fabs(length1), IK_EPSILON);
	const Real l2 = std::max(std::fabs(length2), IK_EPSILON);
	const Real d = delta.mag();
	const Real sign = bend_positive ? Real(1.0) : Real(-1.0);

	if (d <= IK_EPSILON) {
		sol.upper_angle = Angle::zero();
		sol.lower_angle = Angle::rad(sign * IK_PI);
		return sol;
	}

	const Real alpha = std::atan2(delta[1], delta[0]);
	const Real max_reach = l1 + l2;
	const Real min_reach = std::fabs(l1 - l2);

	if (d >= max_reach - IK_EPSILON) {
		// Out of reach: stretch in a straight line toward the target.
		sol.upper_angle = Angle::rad(alpha);
		sol.lower_angle = Angle::zero();
		return sol;
	}

	if (d <= min_reach + IK_EPSILON) {
		// Inside inner reach boundary: fold smoothly without NaN.
		sol.upper_angle = Angle::rad(l1 >= l2 ? alpha : (alpha + IK_PI));
		sol.lower_angle = Angle::rad(sign * IK_PI);
		return sol;
	}

	// Reachable triangle: apply Law of Cosines.
	const Real cos_phi1 = clamp_unit((d * d + l1 * l1 - l2 * l2) / (Real(2.0) * d * l1));
	const Real cos_beta = clamp_unit((l1 * l1 + l2 * l2 - d * d) / (Real(2.0) * l1 * l2));

	const Real phi1 = std::acos(cos_phi1);
	const Real beta = std::acos(cos_beta); // interior angle at the elbow in (0, pi)

	sol.upper_angle = Angle::rad(alpha - sign * phi1);
	sol.lower_angle = Angle::rad(sign * (IK_PI - beta));
	return sol;
}

LullabyIK2Solution
synfig::solve_lullaby_ik2_constrained(
	const Vector& delta,
	Real length1,
	Real length2,
	bool bend_positive,
	const LullabyIK2Constraints& c)
{
	const LullabyIK2Solution raw = solve_lullaby_ik2(delta, length1, length2, bend_positive);
	if (!c.enabled)
		return raw;
	const Real cw = std::max(Real(0.0), std::min(Real(1.0), c.weight));
	if (cw <= IK_EPSILON)
		return raw;

	const Real l1 = std::max(std::fabs(length1), IK_EPSILON);
	const Real l2 = std::max(std::fabs(length2), IK_EPSILON);

	const Real raw_lower = Angle::rad(raw.lower_angle).get();
	const Real clamped_lower = clamp_angle_rad(
		raw_lower,
		Angle::rad(c.min_lower).get(),
		Angle::rad(c.max_lower).get());

	// When the lower joint is clamped, re-aim the upper joint so the tip aligns with the target ray.
	Real aimed_upper = Angle::rad(raw.upper_angle).get();
	if (std::fabs(wrap_pi(clamped_lower - raw_lower)) > Real(1e-6) && delta.mag() > IK_EPSILON) {
		const Real alpha = std::atan2(delta[1], delta[0]);
		const Real eff_x = l1 + l2 * std::cos(clamped_lower);
		const Real eff_y = l2 * std::sin(clamped_lower);
		const Real eff_angle = std::atan2(eff_y, eff_x);
		aimed_upper = wrap_pi(alpha - eff_angle);
	}

	const Real clamped_upper = clamp_angle_rad(
		aimed_upper,
		Angle::rad(c.min_upper).get(),
		Angle::rad(c.max_upper).get());

	LullabyIK2Solution out;
	out.upper_angle = blend_angle_shortest(raw.upper_angle, Angle::rad(clamped_upper), cw);
	out.lower_angle = blend_angle_shortest(raw.lower_angle, Angle::rad(clamped_lower), cw);
	return out;
}

ValueNode_LullabyIK2::ValueNode_LullabyIK2(const ValueBase& value):
	LinkableValueNode(value.get_type())
{
	init_children_vocab();
	if (value.get_type() == type_angle) {
		set_link("origin", ValueNode_Const::create(Vector(0.0, 0.0)));
		set_link("target", ValueNode_Const::create(Vector(2.0, 0.0)));
		set_link("length1", ValueNode_Const::create(Real(1.0)));
		set_link("length2", ValueNode_Const::create(Real(1.0)));
		set_link("bend_positive", ValueNode_Const::create(true));

		ValueBase joint_vb(static_cast<int>(JOINT_UPPER));
		joint_vb.set_static(true);
		set_link("joint", ValueNode_Const::create(joint_vb));

		set_link("parent_bone", ValueNode_Const::create(ValueNode_Bone::get_root_bone()));
		set_link("weight", ValueNode_Const::create(Real(1.0)));
		set_link("fk_angle", ValueNode_Const::create(value.get(Angle())));
		set_link("apply_constraints", ValueNode_Const::create(false));
		set_link("min_angle_upper", ValueNode_Const::create(Angle::deg(-180.0)));
		set_link("max_angle_upper", ValueNode_Const::create(Angle::deg(180.0)));
		set_link("min_angle_lower", ValueNode_Const::create(Angle::deg(-180.0)));
		set_link("max_angle_lower", ValueNode_Const::create(Angle::deg(180.0)));
		set_link("constraint_weight", ValueNode_Const::create(Real(1.0)));
	} else {
		throw Exception::BadType(value.get_type().description.local_name);
	}
}

LinkableValueNode*
ValueNode_LullabyIK2::create_new() const
{
	return new ValueNode_LullabyIK2(get_type());
}

ValueNode_LullabyIK2*
ValueNode_LullabyIK2::create(const ValueBase& value, etl::loose_handle<Canvas>)
{
	return new ValueNode_LullabyIK2(value);
}

ValueNode_LullabyIK2::~ValueNode_LullabyIK2()
{
	unlink_all();
}

ValueBase
ValueNode_LullabyIK2::operator()(Time t) const
{
	const Vector origin = (*origin_)(t).get(Vector());
	const Vector target = (*target_)(t).get(Vector());
	const Real length1 = (*length1_)(t).get(Real());
	const Real length2 = (*length2_)(t).get(Real());
	const bool bend_positive = (*bend_positive_)(t).get(bool());
	const int joint = (*joint_)(t).get(int());
	const Real weight = (*weight_)(t).get(Real());
	const Angle fk_angle = (*fk_angle_)(t).get(Angle());

	LullabyIK2Constraints constraints;
	if (apply_constraints_)
		constraints.enabled = (*apply_constraints_)(t).get(bool());
	if (min_angle_upper_)
		constraints.min_upper = (*min_angle_upper_)(t).get(Angle());
	if (max_angle_upper_)
		constraints.max_upper = (*max_angle_upper_)(t).get(Angle());
	if (min_angle_lower_)
		constraints.min_lower = (*min_angle_lower_)(t).get(Angle());
	if (max_angle_lower_)
		constraints.max_lower = (*max_angle_lower_)(t).get(Angle());
	if (constraint_weight_)
		constraints.weight = (*constraint_weight_)(t).get(Real());

	ValueNode_Bone::ConstHandle parent_bone;
	if (parent_bone_)
		parent_bone = (*parent_bone_)(t).get(ValueNode_Bone::Handle());

	Vector delta = target - origin;
	if (parent_bone && !parent_bone->is_root()) {
		const Bone pb = (*parent_bone)(t).get(Bone());
		Matrix parent_matrix = pb.get_animated_matrix()
			* Matrix().set_translate(origin[0] * pb.get_scalelx(), origin[1]);
		if (parent_matrix.is_invertible()) {
			delta = parent_matrix.get_inverted().get_transformed(target);
		} else {
			Vector world_origin = parent_matrix.get_transformed(Vector(0.0, 0.0));
			delta = target - world_origin;
		}
	}

	const LullabyIK2Solution sol = solve_lullaby_ik2_constrained(delta, length1, length2, bend_positive, constraints);
	const Angle ik_angle = (joint == JOINT_LOWER) ? sol.lower_angle : sol.upper_angle;
	return blend_angle_shortest(fk_angle, ik_angle, weight);
}

bool
ValueNode_LullabyIK2::check_type(Type& type)
{
	return type == type_angle;
}

bool
ValueNode_LullabyIK2::set_link_vfunc(int i, ValueNode::Handle value)
{
	assert(i >= 0 && i < link_count());
	switch (i) {
	case 0:  CHECK_TYPE_AND_SET_VALUE(origin_, type_vector);
	case 1:  CHECK_TYPE_AND_SET_VALUE(target_, type_vector);
	case 2:  CHECK_TYPE_AND_SET_VALUE(length1_, type_real);
	case 3:  CHECK_TYPE_AND_SET_VALUE(length2_, type_real);
	case 4:  CHECK_TYPE_AND_SET_VALUE(bend_positive_, type_bool);
	case 5:  CHECK_TYPE_AND_SET_VALUE(joint_, type_integer);
	case 6:  CHECK_TYPE_AND_SET_VALUE(parent_bone_, type_bone_valuenode);
	case 7:  CHECK_TYPE_AND_SET_VALUE(weight_, type_real);
	case 8:  CHECK_TYPE_AND_SET_VALUE(fk_angle_, type_angle);
	case 9:  CHECK_TYPE_AND_SET_VALUE(apply_constraints_, type_bool);
	case 10: CHECK_TYPE_AND_SET_VALUE(min_angle_upper_, type_angle);
	case 11: CHECK_TYPE_AND_SET_VALUE(max_angle_upper_, type_angle);
	case 12: CHECK_TYPE_AND_SET_VALUE(min_angle_lower_, type_angle);
	case 13: CHECK_TYPE_AND_SET_VALUE(max_angle_lower_, type_angle);
	case 14: CHECK_TYPE_AND_SET_VALUE(constraint_weight_, type_real);
	}
	return false;
}

ValueNode::LooseHandle
ValueNode_LullabyIK2::get_link_vfunc(int i) const
{
	assert(i >= 0 && i < link_count());
	switch (i) {
	case 0:  return origin_;
	case 1:  return target_;
	case 2:  return length1_;
	case 3:  return length2_;
	case 4:  return bend_positive_;
	case 5:  return joint_;
	case 6:  return parent_bone_;
	case 7:  return weight_;
	case 8:  return fk_angle_;
	case 9:  return apply_constraints_;
	case 10: return min_angle_upper_;
	case 11: return max_angle_upper_;
	case 12: return min_angle_lower_;
	case 13: return max_angle_lower_;
	case 14: return constraint_weight_;
	}
	return nullptr;
}

LinkableValueNode::Vocab
ValueNode_LullabyIK2::get_children_vocab_vfunc() const
{
	LinkableValueNode::Vocab ret;

	ret.push_back(ParamDesc("origin")
		.set_local_name(_("Origin"))
		.set_description(_("Root joint position in parent bone space"))
	);
	ret.push_back(ParamDesc("target")
		.set_local_name(_("Target"))
		.set_description(_("World-space IK target position"))
	);
	ret.push_back(ParamDesc("length1")
		.set_local_name(_("Length 1"))
		.set_description(_("Length of the upper bone"))
	);
	ret.push_back(ParamDesc("length2")
		.set_local_name(_("Length 2"))
		.set_description(_("Length of the lower bone"))
	);
	ret.push_back(ParamDesc("bend_positive")
		.set_local_name(_("Bend Positive"))
		.set_description(_("Direction of elbow/knee bend (flip to invert)"))
	);
	ret.push_back(ParamDesc("joint")
		.set_local_name(_("Joint"))
		.set_description(_("Output joint angle (0 = Upper, 1 = Lower)"))
		.set_hint("enum")
		.add_enum_value(JOINT_UPPER, "upper", _("Upper Bone"))
		.add_enum_value(JOINT_LOWER, "lower", _("Lower Bone"))
	);
	ret.push_back(ParamDesc("parent_bone")
		.set_local_name(_("Parent Bone"))
		.set_description(_("Optional parent bone of the upper bone"))
	);
	ret.push_back(ParamDesc("weight")
		.set_local_name(_("IK Weight"))
		.set_description(_("Blend between FK Angle (0) and IK (1)"))
	);
	ret.push_back(ParamDesc("fk_angle")
		.set_local_name(_("FK Angle"))
		.set_description(_("Fallback FK angle used when IK Weight < 1"))
	);
	ret.push_back(ParamDesc("apply_constraints")
		.set_local_name(_("Apply IK Constraints"))
		.set_description(_("Enforce Min/Max angle limits on both joints"))
	);
	ret.push_back(ParamDesc("min_angle_upper")
		.set_local_name(_("Min Angle (Upper)"))
		.set_description(_("Minimum allowed angle for the upper bone"))
	);
	ret.push_back(ParamDesc("max_angle_upper")
		.set_local_name(_("Max Angle (Upper)"))
		.set_description(_("Maximum allowed angle for the upper bone"))
	);
	ret.push_back(ParamDesc("min_angle_lower")
		.set_local_name(_("Min Angle (Lower)"))
		.set_description(_("Minimum allowed bend angle for the lower bone (prevents knee inversion)"))
	);
	ret.push_back(ParamDesc("max_angle_lower")
		.set_local_name(_("Max Angle (Lower)"))
		.set_description(_("Maximum allowed bend angle for the lower bone"))
	);
	ret.push_back(ParamDesc("constraint_weight")
		.set_local_name(_("Constraint Weight"))
		.set_description(_("Strength of Min/Max angle constraints (0 = free, 1 = hard limit)"))
	);

	return ret;
}
