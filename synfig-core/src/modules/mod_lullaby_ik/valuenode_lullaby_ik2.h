/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_ik/valuenode_lullaby_ik2.h
**	\brief Header file for the 2-bone analytical IK converter ("lullaby_ik2").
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

#ifndef __SYNFIG_VALUENODE_LULLABY_IK2_H
#define __SYNFIG_VALUENODE_LULLABY_IK2_H

#include <synfig/valuenode.h>
#include <synfig/angle.h>
#include <synfig/vector.h>

namespace synfig {

struct LullabyIK2Solution
{
	Angle upper_angle;
	Angle lower_angle;
};

//! Solve 2-bone planar analytical IK via the Law of Cosines.
//! \param delta Target vector relative to the root joint in the parent bone's local frame.
//! \param length1 Length of bone 1 (must be > 0).
//! \param length2 Length of bone 2 (must be > 0).
//! \param bend_positive True for positive (CCW) elbow bend, false for negative (CW) bend.
//! \return Upper bone angle (local to parent) and lower bone angle (relative to upper bone).
LullabyIK2Solution solve_lullaby_ik2(
	const Vector& delta,
	Real length1,
	Real length2,
	bool bend_positive);

class ValueNode_LullabyIK2 : public LinkableValueNode
{
public:
	enum Joint
	{
		JOINT_UPPER = 0,
		JOINT_LOWER = 1
	};

private:
	ValueNode::RHandle origin_;
	ValueNode::RHandle target_;
	ValueNode::RHandle length1_;
	ValueNode::RHandle length2_;
	ValueNode::RHandle bend_positive_;
	ValueNode::RHandle joint_;
	ValueNode::RHandle parent_bone_;
	ValueNode::RHandle weight_;
	ValueNode::RHandle fk_angle_;

	ValueNode_LullabyIK2(const ValueBase& value);

public:
	typedef etl::handle<ValueNode_LullabyIK2> Handle;
	typedef etl::handle<const ValueNode_LullabyIK2> ConstHandle;

	static ValueNode_LullabyIK2* create(const ValueBase& value = ValueBase(), etl::loose_handle<Canvas> canvas = nullptr);
	virtual ~ValueNode_LullabyIK2();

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
