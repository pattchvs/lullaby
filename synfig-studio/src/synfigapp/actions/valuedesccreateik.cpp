/* === L U L L A B Y ======================================================= */
/*!	\file valuedesccreateik.cpp
**	\brief Action to wire 2-bone or N-bone connected chains to IK ("Create IK").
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
#include <iomanip>
#include <locale>
#include <set>
#include <sstream>
#include <vector>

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

//! Resolve an ordered parent->child chain of >= 2 connected bones.
bool resolve_bone_chain(
	const ValueDesc& primary_vd,
	const std::list<ValueDesc>& extra_vds,
	Time t,
	std::vector<ValueNode_Bone::Handle>& out_chain)
{
	out_chain.clear();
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

	if (bones.size() == 1) {
		// Single child bone selected: pair it with its non-root parent bone.
		ValueNode_Bone::Handle child = *bones.begin();
		ValueNode_Bone::Handle parent = (*child->get_link("parent"))(t).get(ValueNode_Bone::Handle());
		if (parent && !parent->is_root() && parent != child) {
			out_chain.push_back(parent);
			out_chain.push_back(child);
			return true;
		}
		return false;
	}

	if (bones.size() < 2)
		return false;

	// Find the single chain root (the bone whose parent is NOT in `bones`).
	ValueNode_Bone::Handle chain_root;
	for (const auto& b : bones) {
		ValueNode_Bone::Handle p = (*b->get_link("parent"))(t).get(ValueNode_Bone::Handle());
		if (!p || bones.count(p) == 0) {
			if (chain_root)
				return false; // disconnected branches
			chain_root = b;
		}
	}
	if (!chain_root)
		return false;

	// Walk uniquely from root to leaf.
	out_chain.push_back(chain_root);
	while (out_chain.size() < bones.size()) {
		ValueNode_Bone::Handle cur = out_chain.back();
		ValueNode_Bone::Handle next;
		for (const auto& b : bones) {
			if (b == cur)
				continue;
			ValueNode_Bone::Handle p = (*b->get_link("parent"))(t).get(ValueNode_Bone::Handle());
			if (p == cur) {
				if (next)
					return false; // branching inside selection
				next = b;
			}
		}
		if (!next)
			return false;
		out_chain.push_back(next);
	}
	return out_chain.size() >= 2;
}

String join_reals(const std::vector<Real>& vals)
{
	std::ostringstream oss;
	oss.imbue(std::locale::classic());
	oss << std::setprecision(6);
	for (size_t i = 0; i < vals.size(); ++i) {
		if (i > 0) oss << ';';
		oss << vals[i];
	}
	return oss.str();
}

} // anonymous namespace

Action::ValueDescCreateIK::ValueDescCreateIK():
	time(0),
	apply_constraints(false),
	constraint_weight(Real(1.0))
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
	ret.push_back(ParamDesc("apply_constraints", Param::TYPE_BOOL)
		.set_local_name(_("Apply IK Constraints"))
		.set_optional()
	);
	ret.push_back(ParamDesc("constraint_weight", Param::TYPE_REAL)
		.set_local_name(_("Constraint Weight"))
		.set_optional()
	);
	ret.push_back(ParamDesc("min_angles", Param::TYPE_STRING)
		.set_local_name(_("Min Angles"))
		.set_optional()
	);
	ret.push_back(ParamDesc("max_angles", Param::TYPE_STRING)
		.set_local_name(_("Max Angles"))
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

	std::vector<ValueNode_Bone::Handle> chain;
	if (!resolve_bone_chain(vd_iter->second.get_value_desc(), extras, t, chain))
		return false;
	if (chain.size() >= 3 && !ValueNodeRegistry::book().count("lullaby_ik_fabrik"))
		return false;
	return true;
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
	if (name == "apply_constraints" && param.get_type() == Param::TYPE_BOOL) {
		apply_constraints = param.get_bool();
		return true;
	}
	if (name == "constraint_weight" && param.get_type() == Param::TYPE_REAL) {
		constraint_weight = param.get_real();
		return true;
	}
	if (name == "min_angles" && param.get_type() == Param::TYPE_STRING) {
		min_angles_spec = param.get_string();
		return true;
	}
	if (name == "max_angles" && param.get_type() == Param::TYPE_STRING) {
		max_angles_spec = param.get_string();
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

	std::vector<ValueNode_Bone::Handle> chain;
	if (!resolve_bone_chain(value_desc, selected_value_descs, time, chain))
		throw Error(Error::TYPE_NOTREADY, _("Select two or more connected bones to create IK."));

	ValueNode_Bone::Handle root_bone = chain.front();
	ValueNode_Bone::Handle leaf_bone = chain.back();

	// Current world position of the leaf bone's tip.
	const Bone leaf_val = (*leaf_bone)(time).get(Bone());
	const Point tip_world = leaf_val.get_shape().p1;

	// 1. Create a non-rendered draggable IK target control layer at the end effector tip.
	Layer::Handle target_layer = Layer::create("circle");
	if (!target_layer)
		throw Error(Error::TYPE_BUG, _("Unable to create IK target control layer."));

	const String leaf_name = leaf_bone->get_bone_name(time);
	target_layer->set_description(strprintf(_("IK Target (%s)"), leaf_name.c_str()));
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

	ValueNode::Handle root_origin_vn = root_bone->get_link("origin");
	ValueNode::Handle root_parent_vn = root_bone->get_link("parent");
	ValueNode::Handle weight_vn = ValueNode_Const::create(Real(1.0));

	if (chain.size() == 2) {
		if (!ValueNodeRegistry::book().count("lullaby_ik2"))
			throw Error(Error::TYPE_BUG, _("IK converter 'lullaby_ik2' is not registered."));

		ValueNode_Bone::Handle upper_bone = chain[0];
		ValueNode_Bone::Handle lower_bone = chain[1];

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

		ValueNode::Handle l1_vn = ValueNode_Const::create(l1);
		ValueNode::Handle l2_vn = ValueNode_Const::create(l2);
		ValueNode::Handle bend_vn = ValueNode_Const::create(bend_positive);
		ValueNode::Handle apply_c_vn = ValueNode_Const::create(apply_constraints);
		ValueNode::Handle cw_vn = ValueNode_Const::create(constraint_weight);
		// Default knee/elbow protection when constraints are enabled: prevent reversing bend sign.
		const Angle default_min_lower = bend_positive ? Angle::deg(0.0) : Angle::deg(-165.0);
		const Angle default_max_lower = bend_positive ? Angle::deg(165.0) : Angle::deg(0.0);
		ValueNode::Handle min_l_vn = ValueNode_Const::create(default_min_lower);
		ValueNode::Handle max_l_vn = ValueNode_Const::create(default_max_lower);

		auto build_ik2_node = [&](int joint_index, const Angle& fk_initial) -> LinkableValueNode::Handle {
			LinkableValueNode::Handle ik = ValueNodeRegistry::create("lullaby_ik2", ValueBase(fk_initial));
			if (!ik)
				throw Error(Error::TYPE_BUG, _("Failed to instantiate 'lullaby_ik2' valuenode."));
			ik->set_link("origin", root_origin_vn);
			ik->set_link("target", target_origin_vn);
			ik->set_link("length1", l1_vn);
			ik->set_link("length2", l2_vn);
			ik->set_link("bend_positive", bend_vn);

			ValueBase joint_vb(joint_index);
			joint_vb.set_static(true);
			ik->set_link("joint", ValueNode_Const::create(joint_vb));

			if (root_parent_vn)
				ik->set_link("parent_bone", root_parent_vn);
			ik->set_link("weight", weight_vn);
			ik->set_link("fk_angle", ValueNode_Const::create(fk_initial));
			ik->set_link("apply_constraints", apply_c_vn);
			ik->set_link("min_angle_lower", min_l_vn);
			ik->set_link("max_angle_lower", max_l_vn);
			ik->set_link("constraint_weight", cw_vn);
			return ik;
		};

		LinkableValueNode::Handle ik_upper = build_ik2_node(0, upper_angle_now);
		LinkableValueNode::Handle ik_lower = build_ik2_node(1, lower_angle_now);

		for (int j = 0; j < 2; ++j) {
			Action::Handle conn = Action::create("ValueNodeLinkConnect");
			conn->set_param("canvas", get_canvas());
			conn->set_param("canvas_interface", get_canvas_interface());
			conn->set_param("parent_value_node", ValueNode::Handle(chain[j]));
			conn->set_param("index", chain[j]->get_link_index_from_name("angle"));
			conn->set_param("value_node", ValueNode::Handle(j == 0 ? ik_upper : ik_lower));
			assert(conn->is_ready());
			add_action(conn);
		}
		return;
	}

	// 3+ bones: wire N-bone FABRIK chain ("lullaby_ik_fabrik")!
	if (!ValueNodeRegistry::book().count("lullaby_ik_fabrik"))
		throw Error(Error::TYPE_BUG, _("IK converter 'lullaby_ik_fabrik' is not registered."));

	const size_t n = chain.size();
	std::vector<Real> lengths(n, Real(1.0));
	std::vector<Real> rest_deg(n, Real(0.0));
	std::vector<Real> min_deg(n, Real(-180.0));
	std::vector<Real> max_deg(n, Real(180.0));

	for (size_t i = 0; i < n; ++i) {
		const Real slx = (*chain[i]->get_link("scalelx"))(time).get(Real());
		const Real blen = (*chain[i]->get_link("length"))(time).get(Real());
		if (i + 1 < n) {
			const Point child_o = (*chain[i + 1]->get_link("origin"))(time).get(Point());
			const Vector scaled_o(child_o[0] * slx, child_o[1]);
			lengths[i] = (scaled_o.mag() > Real(1e-4))
				? scaled_o.mag()
				: std::max(std::fabs(blen * slx), Real(1e-3));
		} else {
			lengths[i] = std::max(std::fabs(blen * slx), Real(1e-3));
		}
		const Angle a = (*chain[i]->get_link("angle"))(time).get(Angle());
		rest_deg[i] = Angle::deg(a).get();
		if (i > 0 && apply_constraints && min_angles_spec.empty() && max_angles_spec.empty()) {
			const bool pos = Angle::sin(a).get() >= 0.0;
			min_deg[i] = pos ? Real(0.0) : Real(-165.0);
			max_deg[i] = pos ? Real(165.0) : Real(0.0);
		}
	}

	ValueNode::Handle lengths_vn = ValueNode_Const::create(join_reals(lengths));
	ValueNode::Handle rest_vn = ValueNode_Const::create(join_reals(rest_deg));
	ValueNode::Handle min_vn = ValueNode_Const::create(min_angles_spec.empty() ? join_reals(min_deg) : min_angles_spec);
	ValueNode::Handle max_vn = ValueNode_Const::create(max_angles_spec.empty() ? join_reals(max_deg) : max_angles_spec);
	ValueNode::Handle apply_c_vn = ValueNode_Const::create(apply_constraints);
	ValueNode::Handle cw_vn = ValueNode_Const::create(constraint_weight);
	ValueNode::Handle iters_vn = ValueNode_Const::create(static_cast<int>(24));
	ValueNode::Handle nail_vn = ValueNode_Const::create(String(""));

	for (size_t i = 0; i < n; ++i) {
		const Angle fk_initial = (*chain[i]->get_link("angle"))(time).get(Angle());
		LinkableValueNode::Handle ik = ValueNodeRegistry::create("lullaby_ik_fabrik", ValueBase(fk_initial));
		if (!ik)
			throw Error(Error::TYPE_BUG, _("Failed to instantiate 'lullaby_ik_fabrik' valuenode."));

		ik->set_link("origin", root_origin_vn);
		ik->set_link("target", target_origin_vn);
		ik->set_link("lengths", lengths_vn);
		ik->set_link("rest_angles", rest_vn);
		ik->set_link("min_angles", min_vn);
		ik->set_link("max_angles", max_vn);
		ik->set_link("apply_constraints", apply_c_vn);
		ik->set_link("constraint_weight", cw_vn);

		ValueBase joint_vb(static_cast<int>(i));
		joint_vb.set_static(true);
		ik->set_link("joint", ValueNode_Const::create(joint_vb));

		if (root_parent_vn)
			ik->set_link("parent_bone", root_parent_vn);
		ik->set_link("weight", weight_vn);
		ik->set_link("fk_angle", ValueNode_Const::create(fk_initial));
		ik->set_link("iterations", iters_vn);
		ik->set_link("nail_spec", nail_vn);

		Action::Handle conn = Action::create("ValueNodeLinkConnect");
		conn->set_param("canvas", get_canvas());
		conn->set_param("canvas_interface", get_canvas_interface());
		conn->set_param("parent_value_node", ValueNode::Handle(chain[i]));
		conn->set_param("index", chain[i]->get_link_index_from_name("angle"));
		conn->set_param("value_node", ValueNode::Handle(ik));
		assert(conn->is_ready());
		add_action(conn);
	}
}
