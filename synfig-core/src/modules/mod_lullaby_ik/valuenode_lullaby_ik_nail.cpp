/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_ik/valuenode_lullaby_ik_nail.cpp
**	\brief Implementation of the world-space IK Nail converter ("lullaby_ik_nail").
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

#include "valuenode_lullaby_ik_nail.h"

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

REGISTER_VALUENODE(ValueNode_LullabyIKNail, RELEASE_VERSION_1_4_0, "lullaby_ik_nail", N_("IK Nail (Lock Position)"))

ValueNode_LullabyIKNail::ValueNode_LullabyIKNail(const ValueBase& value):
	LinkableValueNode(value.get_type())
{
	init_children_vocab();
	if (value.get_type() == type_vector) {
		const Vector v = value.get(Vector());
		set_link("free_position", ValueNode_Const::create(v));
		set_link("nail_position", ValueNode_Const::create(v));
		set_link("nailed", ValueNode_Const::create(true));
		set_link("nail_weight", ValueNode_Const::create(Real(1.0)));
		set_link("parent_bone", ValueNode_Const::create(ValueNode_Bone::get_root_bone()));
	} else {
		throw Exception::BadType(value.get_type().description.local_name);
	}
}

LinkableValueNode*
ValueNode_LullabyIKNail::create_new() const
{
	return new ValueNode_LullabyIKNail(get_type());
}

ValueNode_LullabyIKNail*
ValueNode_LullabyIKNail::create(const ValueBase& value, etl::loose_handle<Canvas>)
{
	return new ValueNode_LullabyIKNail(value);
}

ValueNode_LullabyIKNail::~ValueNode_LullabyIKNail()
{
	unlink_all();
}

ValueBase
ValueNode_LullabyIKNail::operator()(Time t) const
{
	const Vector free_pos = (*free_position_)(t).get(Vector());
	const bool nailed = (*nailed_)(t).get(bool());
	const Real w = std::max(Real(0.0), std::min(Real(1.0), (*nail_weight_)(t).get(Real())));
	if (!nailed || w <= Real(1e-7))
		return free_pos;

	const Vector nail_world = (*nail_position_)(t).get(Vector());
	Vector pinned_local = nail_world;

	ValueNode_Bone::ConstHandle parent_bone;
	if (parent_bone_)
		parent_bone = (*parent_bone_)(t).get(ValueNode_Bone::Handle());

	if (parent_bone && !parent_bone->is_root()) {
		const Bone pb = (*parent_bone)(t).get(Bone());
		Matrix m = pb.get_animated_matrix();
		if (m.is_invertible()) {
			Vector inv = m.get_inverted().get_transformed(nail_world);
			const Real slx = pb.get_scalelx();
			if (std::fabs(slx) > Real(1e-7))
				inv[0] /= slx;
			pinned_local = inv;
		}
	}

	if (w >= Real(1.0) - Real(1e-7))
		return pinned_local;
	return free_pos + (pinned_local - free_pos) * w;
}

bool
ValueNode_LullabyIKNail::check_type(Type& type)
{
	return type == type_vector;
}

bool
ValueNode_LullabyIKNail::set_link_vfunc(int i, ValueNode::Handle value)
{
	assert(i >= 0 && i < link_count());
	switch (i) {
	case 0: CHECK_TYPE_AND_SET_VALUE(free_position_, type_vector);
	case 1: CHECK_TYPE_AND_SET_VALUE(nail_position_, type_vector);
	case 2: CHECK_TYPE_AND_SET_VALUE(nailed_, type_bool);
	case 3: CHECK_TYPE_AND_SET_VALUE(nail_weight_, type_real);
	case 4: CHECK_TYPE_AND_SET_VALUE(parent_bone_, type_bone_valuenode);
	}
	return false;
}

ValueNode::LooseHandle
ValueNode_LullabyIKNail::get_link_vfunc(int i) const
{
	assert(i >= 0 && i < link_count());
	switch (i) {
	case 0: return free_position_;
	case 1: return nail_position_;
	case 2: return nailed_;
	case 3: return nail_weight_;
	case 4: return parent_bone_;
	}
	return nullptr;
}

LinkableValueNode::Vocab
ValueNode_LullabyIKNail::get_children_vocab_vfunc() const
{
	LinkableValueNode::Vocab ret;

	ret.push_back(ParamDesc("free_position")
		.set_local_name(_("Free Position"))
		.set_description(_("Unlocked position used when the IK Nail is disabled"))
	);
	ret.push_back(ParamDesc("nail_position")
		.set_local_name(_("Nail Position"))
		.set_description(_("Locked world-space position pinned by the IK Nail"))
	);
	ret.push_back(ParamDesc("nailed")
		.set_local_name(_("Nail Active"))
		.set_description(_("Pin this piece to Nail Position in world space"))
	);
	ret.push_back(ParamDesc("nail_weight")
		.set_local_name(_("Nail Weight"))
		.set_description(_("Blend between Free Position (0) and locked Nail Position (1)"))
	);
	ret.push_back(ParamDesc("parent_bone")
		.set_local_name(_("Parent Bone"))
		.set_description(_("Optional parent bone whose transform is counteracted to hold world position"))
	);

	return ret;
}
