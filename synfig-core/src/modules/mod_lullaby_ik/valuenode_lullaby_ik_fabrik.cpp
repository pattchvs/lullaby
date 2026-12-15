/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_ik/valuenode_lullaby_ik_fabrik.cpp
**	\brief Implementation of N-bone constrained FABRIK IK converter ("lullaby_ik_fabrik").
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

#include "valuenode_lullaby_ik_fabrik.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <sstream>

#include <synfig/general.h>
#include <synfig/localization.h>
#include <synfig/matrix.h>
#include <synfig/valuenode_registry.h>
#include <synfig/valuenodes/valuenode_bone.h>
#include <synfig/valuenodes/valuenode_const.h>

#endif

using namespace synfig;

REGISTER_VALUENODE(ValueNode_LullabyIKFabrik, RELEASE_VERSION_1_4_0, "lullaby_ik_fabrik", N_("IK FABRIK Chain"))

namespace {

constexpr Real FABRIK_EPS = 1e-7;
constexpr Real FABRIK_PI = 3.14159265358979323846;
constexpr Real FABRIK_DEG2RAD = FABRIK_PI / 180.0;

inline Real wrap_pi(Real r)
{
	return std::atan2(std::sin(r), std::cos(r));
}

inline Real clamp_angle_rad(Real r, Real lo, Real hi)
{
	if (lo > hi)
		std::swap(lo, hi);
	if (hi - lo >= Real(2.0) * FABRIK_PI - Real(1e-5))
		return r;
	const Real mid = Real(0.5) * (lo + hi);
	const Real rel = wrap_pi(r - mid);
	const Real shifted = mid + rel;
	if (shifted < lo)
		return lo;
	if (shifted > hi)
		return hi;
	return shifted;
}

inline Angle blend_angle_shortest(const Angle& from, const Angle& to, Real weight)
{
	const Real w = std::max(Real(0.0), std::min(Real(1.0), weight));
	if (w >= Real(1.0) - FABRIK_EPS)
		return to;
	if (w <= FABRIK_EPS)
		return from;
	const Real raw = Angle::rad(to - from).get();
	const Real shortest = std::atan2(std::sin(raw), std::cos(raw));
	return from + Angle::rad(shortest * w);
}

std::vector<Real> parse_real_list(const String& spec)
{
	std::vector<Real> out;
	if (spec.empty())
		return out;
	String cur;
	for (size_t i = 0; i <= spec.size(); ++i) {
		const char ch = (i < spec.size()) ? spec[i] : ';';
		if (ch == ';' || ch == ',' || ch == ' ' || ch == '\t') {
			if (!cur.empty()) {
				char* endp = nullptr;
				const double v = std::strtod(cur.c_str(), &endp);
				if (endp && endp != cur.c_str() && std::isfinite(v))
					out.push_back(static_cast<Real>(v));
				cur.clear();
			}
		} else {
			cur.push_back(ch);
		}
	}
	return out;
}

// Format: "joint_idx:x,y[,weight];joint_idx:x,y[,weight]"
std::vector<LullabyFabrikNail> parse_nail_spec(const String& spec)
{
	std::vector<LullabyFabrikNail> out;
	if (spec.empty())
		return out;
	std::istringstream ss(spec);
	String token;
	while (std::getline(ss, token, ';')) {
		if (token.empty())
			continue;
		const size_t colon = token.find(':');
		if (colon == String::npos)
			continue;
		const int idx = std::atoi(token.substr(0, colon).c_str());
		const std::vector<Real> coords = parse_real_list(token.substr(colon + 1));
		if (coords.size() >= 2) {
			const Real w = (coords.size() >= 3)
				? std::max(Real(0.0), std::min(Real(1.0), coords[2]))
				: Real(1.0);
			out.push_back(LullabyFabrikNail(idx, Vector(coords[0], coords[1]), w));
		}
	}
	return out;
}

} // anonymous namespace

LullabyFabrikSolution
synfig::solve_lullaby_fabrik(const LullabyFabrikInput& input)
{
	LullabyFabrikSolution sol;
	const size_t n = std::min<size_t>(input.lengths.size(), 32);
	if (n == 0)
		return sol;

	std::vector<Real> lengths(n, Real(1.0));
	std::vector<Real> rest(n, Real(0.0));
	std::vector<Real> min_a(n, -FABRIK_PI);
	std::vector<Real> max_a(n, FABRIK_PI);

	for (size_t i = 0; i < n; ++i) {
		lengths[i] = std::max(std::fabs(input.lengths[i]), Real(1e-4));
		if (i < input.rest_angles_rad.size() && std::isfinite(input.rest_angles_rad[i]))
			rest[i] = input.rest_angles_rad[i];
		if (i < input.min_angles_rad.size() && std::isfinite(input.min_angles_rad[i]))
			min_a[i] = input.min_angles_rad[i];
		if (i < input.max_angles_rad.size() && std::isfinite(input.max_angles_rad[i]))
			max_a[i] = input.max_angles_rad[i];
		if (min_a[i] > max_a[i])
			std::swap(min_a[i], max_a[i]);
	}

	const Real cw = input.apply_constraints
		? std::max(Real(0.0), std::min(Real(1.0), input.constraint_weight))
		: Real(0.0);
	const int max_iters = std::max(1, std::min(128, input.iterations));
	const Real tol = std::max(Real(1e-6), input.tolerance);

	// Build initial joint positions from rest pose, nudging any interior joint slightly
	// into its allowed bend range so collinear rest chains never stall on a straight line.
	std::vector<Vector> p(n + 1);
	p[0] = input.origin;
	Real world_angle = Real(0.0);
	for (size_t i = 0; i < n; ++i) {
		Real rel = rest[i];
		if (i > 0 && std::fabs(rel) < Real(1e-3)) {
			// Pick a gentle bias inside [min_a[i], max_a[i]] so knees/elbows fold cleanly
			const Real mid = Real(0.5) * (min_a[i] + max_a[i]);
			if (std::fabs(mid) > Real(1e-3))
				rel = (mid > 0.0) ? Real(0.08) : Real(-0.08);
			else
				rel = Real(0.04);
		}
		if (cw > FABRIK_EPS) {
			const Real clamped = clamp_angle_rad(rel, min_a[i], max_a[i]);
			rel = rel + (clamped - rel) * cw;
		}
		world_angle += rel;
		p[i + 1] = p[i] + Vector(std::cos(world_angle) * lengths[i], std::sin(world_angle) * lengths[i]);
	}

	// Build per-joint nail lookup (if multiple nails target same joint, last wins).
	std::vector<bool> has_nail(n + 1, false);
	std::vector<Vector> nail_pos(n + 1, Vector(0.0, 0.0));
	std::vector<Real> nail_w(n + 1, Real(0.0));
	for (size_t k = 0; k < input.nails.size(); ++k) {
		const int idx = input.nails[k].joint_index;
		if (idx >= 0 && idx <= static_cast<int>(n)) {
			const Real w = std::max(Real(0.0), std::min(Real(1.0), input.nails[k].weight));
			if (w > FABRIK_EPS) {
				has_nail[idx] = true;
				nail_pos[idx] = input.nails[k].position;
				nail_w[idx] = w;
			}
		}
	}

	const Vector root_anchor = has_nail[0]
		? (input.origin + (nail_pos[0] - input.origin) * nail_w[0])
		: input.origin;
	const Vector end_goal = has_nail[n]
		? (input.target + (nail_pos[n] - input.target) * nail_w[n])
		: input.target;

	std::vector<Real> rel_angles(n, Real(0.0));
	int iter_used = 0;
	bool converged = false;

	for (int iter = 0; iter < max_iters; ++iter) {
		iter_used = iter + 1;

		// --- Backward pass (end effector -> root) ---
		p[n] = end_goal;
		for (int i = static_cast<int>(n) - 1; i >= 0; --i) {
			Vector dir = p[i] - p[i + 1];
			Real dist = dir.mag();
			if (dist <= FABRIK_EPS) {
				// Degenerate overlap: fall back along negative rest direction
				dir = Vector(-std::cos(rest[i]), -std::sin(rest[i]));
				dist = Real(1.0);
			}
			Vector next_p = p[i + 1] + dir * (lengths[i] / dist);
			if (i > 0 && has_nail[i]) {
				next_p = next_p + (nail_pos[i] - next_p) * nail_w[i];
			}
			p[i] = next_p;
		}

		// --- Forward pass (root -> end effector) with Min/Max angle constraints ---
		p[0] = root_anchor;
		Real prev_world = Real(0.0);
		for (size_t i = 0; i < n; ++i) {
			// If joint i+1 is an intermediate nail, pull toward it before projecting length/angle
			Vector aim_pt = p[i + 1];
			if (i + 1 < n && has_nail[i + 1]) {
				aim_pt = aim_pt + (nail_pos[i + 1] - aim_pt) * nail_w[i + 1];
			}
			const Vector seg = aim_pt - p[i];
			Real desired_world = (seg.mag() > FABRIK_EPS)
				? std::atan2(seg[1], seg[0])
				: (prev_world + rest[i]);
			Real rel = wrap_pi(desired_world - prev_world);

			if (cw > FABRIK_EPS) {
				const Real clamped = clamp_angle_rad(rel, min_a[i], max_a[i]);
				rel = wrap_pi(rel + wrap_pi(clamped - rel) * cw);
				desired_world = prev_world + rel;
			}

			rel_angles[i] = rel;
			p[i + 1] = p[i] + Vector(std::cos(desired_world) * lengths[i], std::sin(desired_world) * lengths[i]);
			prev_world = desired_world;
		}

		// Check convergence on end effector and intermediate nails
		bool ok = ((p[n] - end_goal).mag() <= tol);
		if (ok) {
			for (size_t j = 1; j < n; ++j) {
				if (has_nail[j] && nail_w[j] > Real(0.99) && (p[j] - nail_pos[j]).mag() > tol * Real(10.0)) {
					ok = false;
					break;
				}
			}
		}
		if (ok) {
			converged = true;
			break;
		}
	}

	// Final deterministic FK pass from rel_angles so returned positions and angles agree to machine precision.
	sol.local_angles.resize(n);
	sol.positions.resize(n + 1);
	sol.positions[0] = root_anchor;
	Real accum = Real(0.0);
	for (size_t i = 0; i < n; ++i) {
		Real rel = rel_angles[i];
		if (cw >= Real(1.0) - Real(1e-6)) {
			rel = clamp_angle_rad(rel, min_a[i], max_a[i]);
		}
		sol.local_angles[i] = Angle::rad(rel);
		accum += rel;
		sol.positions[i + 1] = sol.positions[i] + Vector(std::cos(accum) * lengths[i], std::sin(accum) * lengths[i]);
	}
	sol.iterations_used = iter_used;
	sol.converged = converged;
	return sol;
}

ValueNode_LullabyIKFabrik::ValueNode_LullabyIKFabrik(const ValueBase& value):
	LinkableValueNode(value.get_type())
{
	init_children_vocab();
	if (value.get_type() == type_angle) {
		set_link("origin", ValueNode_Const::create(Vector(0.0, 0.0)));
		set_link("target", ValueNode_Const::create(Vector(3.0, 0.0)));
		set_link("lengths", ValueNode_Const::create(String("1.0;1.0;1.0")));
		set_link("rest_angles", ValueNode_Const::create(String("0;10;10")));
		set_link("min_angles", ValueNode_Const::create(String("-180;-180;-180")));
		set_link("max_angles", ValueNode_Const::create(String("180;180;180")));
		set_link("apply_constraints", ValueNode_Const::create(true));
		set_link("constraint_weight", ValueNode_Const::create(Real(1.0)));

		ValueBase joint_vb(static_cast<int>(0));
		joint_vb.set_static(true);
		set_link("joint", ValueNode_Const::create(joint_vb));

		set_link("parent_bone", ValueNode_Const::create(ValueNode_Bone::get_root_bone()));
		set_link("weight", ValueNode_Const::create(Real(1.0)));
		set_link("fk_angle", ValueNode_Const::create(value.get(Angle())));
		set_link("iterations", ValueNode_Const::create(static_cast<int>(24)));
		set_link("nail_spec", ValueNode_Const::create(String("")));
	} else {
		throw Exception::BadType(value.get_type().description.local_name);
	}
}

LinkableValueNode*
ValueNode_LullabyIKFabrik::create_new() const
{
	return new ValueNode_LullabyIKFabrik(get_type());
}

ValueNode_LullabyIKFabrik*
ValueNode_LullabyIKFabrik::create(const ValueBase& value, etl::loose_handle<Canvas>)
{
	return new ValueNode_LullabyIKFabrik(value);
}

ValueNode_LullabyIKFabrik::~ValueNode_LullabyIKFabrik()
{
	unlink_all();
}

ValueBase
ValueNode_LullabyIKFabrik::operator()(Time t) const
{
	const Vector origin = (*origin_)(t).get(Vector());
	const Vector target = (*target_)(t).get(Vector());
	const String lengths_str = (*lengths_)(t).get(String());
	const String rest_str = (*rest_angles_)(t).get(String());
	const String min_str = (*min_angles_)(t).get(String());
	const String max_str = (*max_angles_)(t).get(String());
	const bool apply_constraints = (*apply_constraints_)(t).get(bool());
	const Real constraint_weight = (*constraint_weight_)(t).get(Real());
	const int joint = (*joint_)(t).get(int());
	const Real weight = (*weight_)(t).get(Real());
	const Angle fk_angle = (*fk_angle_)(t).get(Angle());
	const int iterations = (*iterations_)(t).get(int());
	const String nail_str = nail_spec_ ? (*nail_spec_)(t).get(String()) : String();

	ValueNode_Bone::ConstHandle parent_bone;
	if (parent_bone_)
		parent_bone = (*parent_bone_)(t).get(ValueNode_Bone::Handle());

	Matrix inv_parent;
	bool has_inv_parent = false;
	Vector local_origin(0.0, 0.0);
	Vector local_target = target - origin;
	if (parent_bone && !parent_bone->is_root()) {
		const Bone pb = (*parent_bone)(t).get(Bone());
		Matrix parent_matrix = pb.get_animated_matrix()
			* Matrix().set_translate(origin[0] * pb.get_scalelx(), origin[1]);
		if (parent_matrix.is_invertible()) {
			inv_parent = parent_matrix.get_inverted();
			has_inv_parent = true;
			local_target = inv_parent.get_transformed(target);
		} else {
			Vector world_origin = parent_matrix.get_transformed(Vector(0.0, 0.0));
			local_target = target - world_origin;
		}
	}

	LullabyFabrikInput in;
	in.origin = local_origin;
	in.target = local_target;
	in.lengths = parse_real_list(lengths_str);
	if (in.lengths.empty())
		return fk_angle;

	const std::vector<Real> rest_deg = parse_real_list(rest_str);
	const std::vector<Real> min_deg = parse_real_list(min_str);
	const std::vector<Real> max_deg = parse_real_list(max_str);
	in.rest_angles_rad.resize(in.lengths.size(), Real(0.0));
	in.min_angles_rad.resize(in.lengths.size(), -FABRIK_PI);
	in.max_angles_rad.resize(in.lengths.size(), FABRIK_PI);
	for (size_t i = 0; i < in.lengths.size(); ++i) {
		if (i < rest_deg.size())
			in.rest_angles_rad[i] = rest_deg[i] * FABRIK_DEG2RAD;
		if (i < min_deg.size())
			in.min_angles_rad[i] = min_deg[i] * FABRIK_DEG2RAD;
		if (i < max_deg.size())
			in.max_angles_rad[i] = max_deg[i] * FABRIK_DEG2RAD;
	}

	in.apply_constraints = apply_constraints;
	in.constraint_weight = constraint_weight;
	in.iterations = iterations;
	in.nails = parse_nail_spec(nail_str);
	for (size_t k = 0; k < in.nails.size(); ++k) {
		if (has_inv_parent)
			in.nails[k].position = inv_parent.get_transformed(in.nails[k].position);
		else
			in.nails[k].position = in.nails[k].position - origin;
	}

	const LullabyFabrikSolution sol = solve_lullaby_fabrik(in);
	if (joint < 0 || static_cast<size_t>(joint) >= sol.local_angles.size())
		return fk_angle;

	return blend_angle_shortest(fk_angle, sol.local_angles[static_cast<size_t>(joint)], weight);
}

bool
ValueNode_LullabyIKFabrik::check_type(Type& type)
{
	return type == type_angle;
}

bool
ValueNode_LullabyIKFabrik::set_link_vfunc(int i, ValueNode::Handle value)
{
	assert(i >= 0 && i < link_count());
	switch (i) {
	case 0:  CHECK_TYPE_AND_SET_VALUE(origin_, type_vector);
	case 1:  CHECK_TYPE_AND_SET_VALUE(target_, type_vector);
	case 2:  CHECK_TYPE_AND_SET_VALUE(lengths_, type_string);
	case 3:  CHECK_TYPE_AND_SET_VALUE(rest_angles_, type_string);
	case 4:  CHECK_TYPE_AND_SET_VALUE(min_angles_, type_string);
	case 5:  CHECK_TYPE_AND_SET_VALUE(max_angles_, type_string);
	case 6:  CHECK_TYPE_AND_SET_VALUE(apply_constraints_, type_bool);
	case 7:  CHECK_TYPE_AND_SET_VALUE(constraint_weight_, type_real);
	case 8:  CHECK_TYPE_AND_SET_VALUE(joint_, type_integer);
	case 9:  CHECK_TYPE_AND_SET_VALUE(parent_bone_, type_bone_valuenode);
	case 10: CHECK_TYPE_AND_SET_VALUE(weight_, type_real);
	case 11: CHECK_TYPE_AND_SET_VALUE(fk_angle_, type_angle);
	case 12: CHECK_TYPE_AND_SET_VALUE(iterations_, type_integer);
	case 13: CHECK_TYPE_AND_SET_VALUE(nail_spec_, type_string);
	}
	return false;
}

ValueNode::LooseHandle
ValueNode_LullabyIKFabrik::get_link_vfunc(int i) const
{
	assert(i >= 0 && i < link_count());
	switch (i) {
	case 0:  return origin_;
	case 1:  return target_;
	case 2:  return lengths_;
	case 3:  return rest_angles_;
	case 4:  return min_angles_;
	case 5:  return max_angles_;
	case 6:  return apply_constraints_;
	case 7:  return constraint_weight_;
	case 8:  return joint_;
	case 9:  return parent_bone_;
	case 10: return weight_;
	case 11: return fk_angle_;
	case 12: return iterations_;
	case 13: return nail_spec_;
	}
	return nullptr;
}

LinkableValueNode::Vocab
ValueNode_LullabyIKFabrik::get_children_vocab_vfunc() const
{
	LinkableValueNode::Vocab ret;

	ret.push_back(ParamDesc("origin")
		.set_local_name(_("Origin"))
		.set_description(_("Root joint position in parent bone space"))
	);
	ret.push_back(ParamDesc("target")
		.set_local_name(_("Target"))
		.set_description(_("World-space IK end-effector target position"))
	);
	ret.push_back(ParamDesc("lengths")
		.set_local_name(_("Bone Lengths"))
		.set_description(_("Semicolon-separated bone lengths along the chain"))
	);
	ret.push_back(ParamDesc("rest_angles")
		.set_local_name(_("Rest Angles"))
		.set_description(_("Semicolon-separated rest angles in degrees"))
	);
	ret.push_back(ParamDesc("min_angles")
		.set_local_name(_("Min Angles"))
		.set_description(_("Semicolon-separated minimum relative angles in degrees"))
	);
	ret.push_back(ParamDesc("max_angles")
		.set_local_name(_("Max Angles"))
		.set_description(_("Semicolon-separated maximum relative angles in degrees"))
	);
	ret.push_back(ParamDesc("apply_constraints")
		.set_local_name(_("Apply IK Constraints"))
		.set_description(_("Enable Min/Max angle constraints on chain joints"))
	);
	ret.push_back(ParamDesc("constraint_weight")
		.set_local_name(_("Constraint Weight"))
		.set_description(_("Strength of Min/Max angle limits (0 = free, 1 = strict)"))
	);
	ret.push_back(ParamDesc("joint")
		.set_local_name(_("Joint Index"))
		.set_description(_("Zero-based index of the bone in the chain"))
	);
	ret.push_back(ParamDesc("parent_bone")
		.set_local_name(_("Parent Bone"))
		.set_description(_("Optional parent bone of the chain root"))
	);
	ret.push_back(ParamDesc("weight")
		.set_local_name(_("IK Weight"))
		.set_description(_("Blend between FK Angle (0) and IK (1)"))
	);
	ret.push_back(ParamDesc("fk_angle")
		.set_local_name(_("FK Angle"))
		.set_description(_("Fallback FK angle used when IK Weight < 1"))
	);
	ret.push_back(ParamDesc("iterations")
		.set_local_name(_("FABRIK Iterations"))
		.set_description(_("Maximum number of FABRIK solver passes"))
	);
	ret.push_back(ParamDesc("nail_spec")
		.set_local_name(_("IK Nails"))
		.set_description(_("Optional pinned intermediate joints as joint:x,y,weight;..."))
	);

	return ret;
}
