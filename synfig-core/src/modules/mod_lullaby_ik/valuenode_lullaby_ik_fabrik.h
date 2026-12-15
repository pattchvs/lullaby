/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_ik/valuenode_lullaby_ik_fabrik.h
**	\brief N-bone FABRIK IK solver with Min/Max angle constraints, constraint weight, and IK Nails ("lullaby_ik_fabrik").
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

#ifndef __SYNFIG_VALUENODE_LULLABY_IK_FABRIK_H
#define __SYNFIG_VALUENODE_LULLABY_IK_FABRIK_H

#include <vector>

#include <synfig/angle.h>
#include <synfig/valuenode.h>
#include <synfig/vector.h>

namespace synfig {

struct LullabyFabrikNail
{
	int joint_index; //!< Joint index in [0..N] (0 = root, N = end effector)
	Vector position; //!< Target position in parent frame
	Real weight;     //!< 0..1 lock strength

	LullabyFabrikNail() : joint_index(0), position(0.0, 0.0), weight(Real(1.0)) {}
	LullabyFabrikNail(int idx, const Vector& pos, Real w = Real(1.0))
		: joint_index(idx), position(pos), weight(w) {}
};

struct LullabyFabrikInput
{
	Vector origin;
	Vector target;
	std::vector<Real> lengths;
	std::vector<Real> rest_angles_rad;
	std::vector<Real> min_angles_rad;
	std::vector<Real> max_angles_rad;
	bool apply_constraints;
	Real constraint_weight;
	int iterations;
	Real tolerance;
	std::vector<LullabyFabrikNail> nails;

	LullabyFabrikInput()
		: origin(0.0, 0.0)
		, target(1.0, 0.0)
		, apply_constraints(true)
		, constraint_weight(Real(1.0))
		, iterations(24)
		, tolerance(Real(1e-4))
	{}
};

struct LullabyFabrikSolution
{
	std::vector<Angle> local_angles; //!< Relative local angle per bone (size N)
	std::vector<Vector> positions;   //!< Solved joint positions in parent frame (size N+1)
	int iterations_used;
	bool converged;

	LullabyFabrikSolution() : iterations_used(0), converged(false) {}
};

//! Solve an N-bone planar IK chain using constrained FABRIK with optional joint nails.
LullabyFabrikSolution solve_lullaby_fabrik(const LullabyFabrikInput& input);

class ValueNode_LullabyIKFabrik : public LinkableValueNode
{
private:
	ValueNode::RHandle origin_;
	ValueNode::RHandle target_;
	ValueNode::RHandle lengths_;
	ValueNode::RHandle rest_angles_;
	ValueNode::RHandle min_angles_;
	ValueNode::RHandle max_angles_;
	ValueNode::RHandle apply_constraints_;
	ValueNode::RHandle constraint_weight_;
	ValueNode::RHandle joint_;
	ValueNode::RHandle parent_bone_;
	ValueNode::RHandle weight_;
	ValueNode::RHandle fk_angle_;
	ValueNode::RHandle iterations_;
	ValueNode::RHandle nail_spec_;

	ValueNode_LullabyIKFabrik(const ValueBase& value);

public:
	typedef etl::handle<ValueNode_LullabyIKFabrik> Handle;
	typedef etl::handle<const ValueNode_LullabyIKFabrik> ConstHandle;

	static ValueNode_LullabyIKFabrik* create(const ValueBase& value = ValueBase(), etl::loose_handle<Canvas> canvas = nullptr);
	virtual ~ValueNode_LullabyIKFabrik();

	virtual String get_name() const override;
	virtual String get_local_name() const override;
	static bool check_type(Type& type);

	virtual ValueBase operator()(Time t) const override;

protected:
	virtual LinkableValueNode* create_new() const override;

	virtual bool set_link_vfunc(int i, ValueNode::Handle x) override;
	virtual ValueNode::LooseHandle get_link_vfunc(int i) const override;

	virtual Vocab get_children_vocab_vfunc() const override;
};

} // END of namespace synfig

#endif
