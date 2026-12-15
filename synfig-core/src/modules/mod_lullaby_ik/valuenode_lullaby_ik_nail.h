/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_ik/valuenode_lullaby_ik_nail.h
**	\brief World-space IK Nail converter ("lullaby_ik_nail") to pin any bone or piece in place.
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

#ifndef __SYNFIG_VALUENODE_LULLABY_IK_NAIL_H
#define __SYNFIG_VALUENODE_LULLABY_IK_NAIL_H

#include <synfig/valuenode.h>
#include <synfig/vector.h>

namespace synfig {

class ValueNode_LullabyIKNail : public LinkableValueNode
{
private:
	ValueNode::RHandle free_position_;
	ValueNode::RHandle nail_position_;
	ValueNode::RHandle nailed_;
	ValueNode::RHandle nail_weight_;
	ValueNode::RHandle parent_bone_;

	ValueNode_LullabyIKNail(const ValueBase& value);

public:
	typedef etl::handle<ValueNode_LullabyIKNail> Handle;
	typedef etl::handle<const ValueNode_LullabyIKNail> ConstHandle;

	static ValueNode_LullabyIKNail* create(const ValueBase& value = ValueBase(), etl::loose_handle<Canvas> canvas = nullptr);
	virtual ~ValueNode_LullabyIKNail();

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
