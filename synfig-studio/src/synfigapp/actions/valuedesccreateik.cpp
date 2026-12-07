/* === L U L L A B Y ======================================================= */
/*!	\file valuedesccreateik.cpp
**	\brief Action to wire two connected bones to the 2-bone IK converter ("Create IK").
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

#include <cmath>
#include <set>

#include <synfig/general.h>
#include <synfig/layer.h>
#include <synfig/matrix.h>
#include <synfig/valuenode_registry.h>
#include <synfig/valuenodes/valuenode_bone.h>
#include <synfig/valuenodes/valuenode_const.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/localization.h>

#include "layeradd.h"
#include "layerparamconnect.h"
#include "valuedesccreateik.h"
#include "valuenodelinkconnect.h"

#endif

using namespace synfig;
using namespace synfigapp;
using namespace Action;

ACTION_INIT(Action::ValueDescCreateIK);
ACTION_SET_NAME(Action::ValueDescCreateIK, "ValueDescCreateIK");
ACTION_SET_LOCAL_NAME(Action::ValueDescCreateIK, N_("Create IK"));
ACTION_SET_TASK(Action::ValueDescCreateIK, "create_ik");
ACTION_SET_CATEGORY(Action::ValueDescCreateIK, Action::CATEGORY_VALUEDESC);
ACTION_SET_PRIORITY(Action::ValueDescCreateIK, 0);
ACTION_SET_VERSION(Action::ValueDescCreateIK, "0.0");

namespace {

ValueNode_Bone::Handle extract_bone_from_value_desc(const ValueDesc& vd)
{
	if (!vd.is_valid())
		return nullptr;
	if (vd.is_value_node()) {
		if (auto b = ValueNode_Bone::Handle::cast_dynamic(vd.get_value_node()))
			return b;
	}
	if (vd.parent_is_value_node()) {
		if (auto b = ValueNode_Bone::Handle::cast_dynamic(vd.get_parent_value_node()))
			return b;
	}
	return nullptr;
}

bool resolve_bone_pair(
	const ValueDesc& primary_vd,
	const std::list<ValueDesc>& extra_vds,
	Time t,
	ValueNode_Bone::Handle& out_upper,
	ValueNode_Bone::Handle& out_lower)
{
	std::set<ValueNode_Bone::Handle> bones;
	if (auto b = extract_bone_from_value_desc(primary_vd)) {
		if (!b->is_root())
			bones.insert(b);
	}
	for (const auto& vd : extra_vds) {
		if (auto b = extract_bone_from_value_desc(vd)) {
			if (!b->is_root())
				bones.insert(b);
		}
	}

	if (bones.size() == 2) {
		auto it = bones.begin();
		ValueNode_Bone::Handle a = *it++;
		ValueNode_Bone::Handle b = *it;
		ValueNode_Bone::Handle parent_a = (*a->get_link("parent"))(t).get(ValueNode_Bone::Handle());
		ValueNode_Bone::Handle parent_b = (*b->get_link("parent"))(t).get(ValueNode_Bone::Handle());
		if (parent_b == a) {
			out_upper = a;
			out_lower = b;
			return true;
		}
		if (parent_a == b) {
			out_upper = b;
			out_lower = a;
			return true;
		}
		return false;
	}

	// Single child bone selected: pair it with its non-root parent bone.
	if (bones.size() == 1) {
		ValueNode_Bone::Handle child = *bones.begin();
		ValueNode_Bone::Handle parent = (*child->get_link("parent"))(t).get(ValueNode_Bone::Handle());
		if (parent && !parent->is_root() && parent != child) {
			out_upper = parent;
			out_lower = child;
			return true;
		}
	}

	return false;
}

} // anonymous namespace

Action::ValueDescCreateIK::ValueDescCreateIK():
	time(0)
{
}

Action::ParamVocab
Action::ValueDescCreateIK::get_param_vocab()
{
	ParamVocab ret(Action::CanvasSpecific::get_param_vocab());

	ret.push_back(ParamDesc("value_desc", Param::TYPE_VALUEDESC)
		.set_local_name(_("Bone ValueDesc"))
	);
	ret.push_back(ParamDesc("selected_value_desc", Param::TYPE_VALUEDESC)
		.set_local_name(_("Selected Bone ValueDesc"))
		.set_supports_multiple()
		.set_optional()
	);
	ret.push_back(ParamDesc("time", Param::TYPE_TIME)
		.set_local_name(_("Time"))
		.set_optional()
	);

	return ret;
}

bool
Action::ValueDescCreateIK::is_candidate(const ParamList& x)
{
	if (!ValueNodeRegistry::book().count("lullaby_ik2"))
		return false;

	auto vd_iter = x.find("value_desc");
	if (vd_iter == x.end())
		return false;

	Time t(0);
	auto t_iter = x.find("time");
	if (t_iter != x.end())
		t = t_iter->second.get_time();

	std::list<ValueDesc> extras;
	auto range = x.equal_range("selected_value_desc");
	for (auto it = range.first; it != range.second; ++it)
		extras.push_back(it->second.get_value_desc());

	ValueNode_Bone::Handle upper, lower;
	return resolve_bone_pair(vd_iter->second.get_value_desc(), extras, t, upper, lower);
}

bool
Action::ValueDescCreateIK::set_param(const synfig::String& name, const Action::Param& param)
{
	if (name == "value_desc" && param.get_type() == Param::TYPE_VALUEDESC) {
		value_desc = param.get_value_desc();
		return true;
	}
	if (name == "selected_value_desc" && param.get_type() == Param::TYPE_VALUEDESC) {
		selected_value_descs.push_back(param.get_value_desc());
		return true;
	}
	if (name == "time" && param.get_type() == Param::TYPE_TIME) {
		time = param.get_time();
		return true;
	}
	return Action::CanvasSpecific::set_param(name, param);
}

bool
Action::ValueDescCreateIK::is_ready() const
{
	if (!value_desc.is_valid())
		return false;
	return Action::CanvasSpecific::is_ready();
}

void
Action::ValueDescCreateIK::prepare()
{
	if (!first_time())
		return;

	ValueNode_Bone::Handle upper_bone, lower_bone;
	if (!resolve_bone_pair(value_desc, selected_value_descs, time, upper_bone, lower_bone))
		throw Error(Error::TYPE_NOTREADY, _("Select two connected bones (parent and child) to create IK."));

	if (!ValueNodeRegistry::book().count("lullaby_ik2"))
		throw Error(Error::TYPE_BUG, _("IK converter 'lullaby_ik2' is not registered."));

	// Measure current bone geometry so enabling IK produces zero visual jump on the current frame.
	const Real upper_scalelx = (*upper_bone->get_link("scalelx"))(time).get(Real());
	const Real upper_length = (*upper_bone->get_link("length"))(time).get(Real());
	const Point lower_origin = (*lower_bone->get_link("origin"))(time).get(Point());
	const Real lower_scalelx = (*lower_bone->get_link("scalelx"))(time).get(Real());
	const Real lower_length = (*lower_bone->get_link("length"))(time).get(Real());

	const Vector lower_offset_scaled(lower_origin[0] * upper_scalelx, lower_origin[1]);
	const Real l1 = lower_offset_scaled.mag() > Real(1e-4)
		? lower_offset_scaled.mag()
		: std::max(std::fabs(upper_length * upper_scalelx), Real(1e-3));
	const Real l2 = std::max(std::fabs(lower_length * lower_scalelx), Real(1e-3));

	const Angle upper_angle_now = (*upper_bone->get_link("angle"))(time).get(Angle());
	const Angle lower_angle_now = (*lower_bone->get_link("angle"))(time).get(Angle());
	const bool bend_positive = Angle::sin(lower_angle_now).get() >= 0.0;

	// Current world position of the lower bone's tip.
	const Bone lower_bone_val = (*lower_bone)(time).get(Bone());
	const Point tip_world = lower_bone_val.get_shape().p1;

	// 1. Create a non-rendered draggable IK target control layer at the end effector tip.
	Layer::Handle target_layer = Layer::create("circle");
	if (!target_layer)
		throw Error(Error::TYPE_BUG, _("Unable to create IK target control layer."));

	const String lower_name = lower_bone->get_bone_name(time);
	target_layer->set_description(strprintf(_("IK Target (%s)"), lower_name.c_str()));
	target_layer->set_exclude_from_rendering(true);
	target_layer->set_param("radius", ValueBase(Real(0.12)));
	target_layer->set_param("color", ValueBase(Color(0.15f, 0.85f, 1.0f, 0.85f)));
	target_layer->set_param("origin", ValueBase(tip_world));

	{
		Action::Handle add_layer = Action::create("LayerAdd");
		add_layer->set_param("canvas", get_canvas());
		add_layer->set_param("canvas_interface", get_canvas_interface());
		add_layer->set_param("new", target_layer);
		assert(add_layer->is_ready());
		add_action(add_layer);
	}

	ValueNode::Handle target_origin_vn = ValueNode_Const::create(tip_world);
	{
		Action::Handle connect_origin = Action::create("LayerParamConnect");
		connect_origin->set_param("canvas", get_canvas());
		connect_origin->set_param("canvas_interface", get_canvas_interface());
		connect_origin->set_param("layer", target_layer);
		connect_origin->set_param("param", String("origin"));
		connect_origin->set_param("value_node", target_origin_vn);
		assert(connect_origin->is_ready());
		add_action(connect_origin);
	}

	// 2. Build shared parameters and both lullaby_ik2 valuenodes (joint 0 = upper, joint 1 = lower).
	ValueNode::Handle upper_origin_vn = upper_bone->get_link("origin");
	ValueNode::Handle upper_parent_vn = upper_bone->get_link("parent");
	ValueNode::Handle l1_vn = ValueNode_Const::create(l1);
	ValueNode::Handle l2_vn = ValueNode_Const::create(l2);
	ValueNode::Handle bend_vn = ValueNode_Const::create(bend_positive);
	ValueNode::Handle weight_vn = ValueNode_Const::create(Real(1.0));

	auto build_ik_node = [&](int joint_index, const Angle& fk_initial) -> LinkableValueNode::Handle {
		LinkableValueNode::Handle ik = ValueNodeRegistry::create("lullaby_ik2", ValueBase(fk_initial));
		if (!ik)
			throw Error(Error::TYPE_BUG, _("Failed to instantiate 'lullaby_ik2' valuenode."));
		ik->set_link("origin", upper_origin_vn);
		ik->set_link("target", target_origin_vn);
		ik->set_link("length1", l1_vn);
		ik->set_link("length2", l2_vn);
		ik->set_link("bend_positive", bend_vn);

		ValueBase joint_vb(joint_index);
		joint_vb.set_static(true);
		ik->set_link("joint", ValueNode_Const::create(joint_vb));

		if (upper_parent_vn)
			ik->set_link("parent_bone", upper_parent_vn);
		ik->set_link("weight", weight_vn);
		ik->set_link("fk_angle", ValueNode_Const::create(fk_initial));
		return ik;
	};

	LinkableValueNode::Handle ik_upper = build_ik_node(0, upper_angle_now);
	LinkableValueNode::Handle ik_lower = build_ik_node(1, lower_angle_now);

	// 3. Connect both bone angles via undoable ValueNodeLinkConnect actions.
	{
		Action::Handle conn_upper = Action::create("ValueNodeLinkConnect");
		conn_upper->set_param("canvas", get_canvas());
		conn_upper->set_param("canvas_interface", get_canvas_interface());
		conn_upper->set_param("parent_value_node", ValueNode::Handle(upper_bone));
		conn_upper->set_param("index", upper_bone->get_link_index_from_name("angle"));
		conn_upper->set_param("value_node", ValueNode::Handle(ik_upper));
		assert(conn_upper->is_ready());
		add_action(conn_upper);
	}
	{
		Action::Handle conn_lower = Action::create("ValueNodeLinkConnect");
		conn_lower->set_param("canvas", get_canvas());
		conn_lower->set_param("canvas_interface", get_canvas_interface());
		conn_lower->set_param("parent_value_node", ValueNode::Handle(lower_bone));
		conn_lower->set_param("index", lower_bone->get_link_index_from_name("angle"));
		conn_lower->set_param("value_node", ValueNode::Handle(ik_lower));
		assert(conn_lower->is_ready());
		add_action(conn_lower);
	}
}
