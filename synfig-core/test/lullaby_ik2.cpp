/* === L U L L A B Y ======================================================= */
/*!	\file test/lullaby_ik2.cpp
**	\brief Unit tests for the 2-bone IK module ("lullaby_ik2") and Synfig fallback.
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

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>

#include <synfig/canvas.h>
#include <synfig/filesystemnative.h>
#include <synfig/layers/layer_skeleton.h>
#include <synfig/loadcanvas.h>
#include <synfig/main.h>
#include <synfig/savecanvas.h>
#include <synfig/valuenode_registry.h>
#include <synfig/valuenodes/valuenode_bone.h>
#include <synfig/valuenodes/valuenode_const.h>
#include <synfig/valuenodes/valuenode_staticlist.h>

using namespace synfig;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			std::cerr << "FAIL at line " << __LINE__ << ": " #cond << std::endl; \
			return 1; \
		} \
	} while (0)

namespace {

Real angle_diff_deg(const Angle& a, const Angle& b)
{
	const Real d = Angle::rad(a - b).get();
	return std::fabs(std::atan2(std::sin(d), std::cos(d))) * Real(180.0 / 3.14159265358979323846);
}

Vector fk_tip(const Vector& origin, Real l1, Real l2, const Angle& a1, const Angle& a2_rel)
{
	const Real r1 = Angle::rad(a1).get();
	const Real r2 = r1 + Angle::rad(a2_rel).get();
	return Vector(
		origin[0] + l1 * std::cos(r1) + l2 * std::cos(r2),
		origin[1] + l1 * std::sin(r1) + l2 * std::sin(r2));
}

bool solve_via_valuenode(
	const Vector& origin,
	const Vector& target,
	Real l1,
	Real l2,
	bool bend_pos,
	Angle& out_upper,
	Angle& out_lower)
{
	LinkableValueNode::Handle ik_u = ValueNodeRegistry::create("lullaby_ik2", ValueBase(Angle::zero()));
	LinkableValueNode::Handle ik_l = ValueNodeRegistry::create("lullaby_ik2", ValueBase(Angle::zero()));
	if (!ik_u || !ik_l)
		return false;

	ValueNode::Handle orig_vn = ValueNode_Const::create(origin);
	ValueNode::Handle targ_vn = ValueNode_Const::create(target);
	ValueNode::Handle l1_vn = ValueNode_Const::create(l1);
	ValueNode::Handle l2_vn = ValueNode_Const::create(l2);
	ValueNode::Handle bend_vn = ValueNode_Const::create(bend_pos);

	for (int j = 0; j < 2; ++j) {
		LinkableValueNode::Handle ik = (j == 0) ? ik_u : ik_l;
		if (!ik->set_link("origin", orig_vn)) return false;
		if (!ik->set_link("target", targ_vn)) return false;
		if (!ik->set_link("length1", l1_vn)) return false;
		if (!ik->set_link("length2", l2_vn)) return false;
		if (!ik->set_link("bend_positive", bend_vn)) return false;
		if (!ik->set_link("joint", ValueNode_Const::create(j))) return false;
	}

	out_upper = (*ik_u)(Time(0)).get(Angle());
	out_lower = (*ik_l)(Time(0)).get(Angle());
	return true;
}

int test_reachable_and_jitter_free()
{
	CHECK(ValueNodeRegistry::book().count("lullaby_ik2") == 1);

	const Vector origin(0.5, -0.25);
	const Real l1 = 1.6;
	const Real l2 = 1.1;

	for (bool bend_pos : {true, false}) {
		Angle prev_a1, prev_a2;
		bool has_prev = false;

		// Sweep a smooth circle inside the reachable annulus [|l1-l2|, l1+l2].
		const int steps = 72;
		const Real radius = 1.8;
		for (int i = 0; i < steps; ++i) {
			const Real theta = (Real(i) / Real(steps)) * Real(2.0 * 3.14159265358979323846);
			const Vector target(origin[0] + radius * std::cos(theta), origin[1] + radius * std::sin(theta));

			Angle a1, a2;
			CHECK(solve_via_valuenode(origin, target, l1, l2, bend_pos, a1, a2));
			CHECK(std::isfinite(Angle::rad(a1).get()));
			CHECK(std::isfinite(Angle::rad(a2).get()));

			const Vector tip = fk_tip(origin, l1, l2, a1, a2);
			CHECK((tip - target).mag() < 1e-5);

			const Real sin2 = Angle::sin(a2).get();
			if (bend_pos)
				CHECK(sin2 > 0.0);
			else
				CHECK(sin2 < 0.0);

			if (has_prev) {
				CHECK(angle_diff_deg(a1, prev_a1) < 12.0);
				CHECK(angle_diff_deg(a2, prev_a2) < 12.0);
			}
			prev_a1 = a1;
			prev_a2 = a2;
			has_prev = true;
		}
	}
	return 0;
}

int test_out_of_reach_and_deadzone()
{
	const Real l1 = 1.5;
	const Real l2 = 1.0;

	// Out of reach: stretches straight toward target ray.
	{
		Angle a1, a2;
		CHECK(solve_via_valuenode(Vector(0, 0), Vector(4.0, 3.0), l1, l2, true, a1, a2));
		CHECK(std::fabs(Angle::deg(a2).get()) < 1e-5);
		const Real expected_deg = std::atan2(3.0, 4.0) * 180.0 / 3.14159265358979323846;
		CHECK(angle_diff_deg(a1, Angle::deg(expected_deg)) < 1e-4);
		const Vector tip = fk_tip(Vector(0, 0), l1, l2, a1, a2);
		CHECK(std::fabs(tip.mag() - (l1 + l2)) < 1e-5);
	}

	// Inner deadzone (0 < d < |l1 - l2|): folds cleanly without NaN.
	{
		Angle a1, a2;
		CHECK(solve_via_valuenode(Vector(0, 0), Vector(0.1, 0.1), l1, l2, false, a1, a2));
		CHECK(std::isfinite(Angle::rad(a1).get()));
		CHECK(std::isfinite(Angle::rad(a2).get()));
		CHECK(std::fabs(std::fabs(Angle::deg(a2).get()) - 180.0) < 1e-4);
	}

	// Coincident origin (d == 0): finite, no NaN.
	{
		Angle a1, a2;
		CHECK(solve_via_valuenode(Vector(0, 0), Vector(0, 0), l1, l2, true, a1, a2));
		CHECK(std::isfinite(Angle::rad(a1).get()));
		CHECK(std::isfinite(Angle::rad(a2).get()));
	}
	return 0;
}

int test_parent_bone_and_ik_fk_blend()
{
	ValueNode_Bone::Handle torso = ValueNode_Bone::create(Bone("Torso", Point(0.2, 0.3), Angle::deg(35.0), 1.0));
	ValueNode_Bone::Handle upper = ValueNode_Bone::create(Bone("Upper", Point(1.0, 0.0), Angle::zero(), 1.2));
	upper->set_link("parent", ValueNode_Const::create(ValueNode_Bone::Handle(torso)));
	ValueNode_Bone::Handle lower = ValueNode_Bone::create(Bone("Lower", Point(1.2, 0.0), Angle::zero(), 0.9));
	lower->set_link("parent", ValueNode_Const::create(ValueNode_Bone::Handle(upper)));

	const Point world_target(2.1, 1.4);
	ValueNode::Handle target_vn = ValueNode_Const::create(world_target);
	ValueNode::Handle weight_vn = ValueNode_Const::create(Real(1.0));

	LinkableValueNode::Handle ik_u = ValueNodeRegistry::create("lullaby_ik2", ValueBase(Angle::deg(10.0)));
	LinkableValueNode::Handle ik_l = ValueNodeRegistry::create("lullaby_ik2", ValueBase(Angle::deg(20.0)));
	CHECK(ik_u && ik_l);

	for (int j = 0; j < 2; ++j) {
		LinkableValueNode::Handle ik = (j == 0) ? ik_u : ik_l;
		CHECK(ik->set_link("origin", upper->get_link("origin")));
		CHECK(ik->set_link("target", target_vn));
		CHECK(ik->set_link("length1", ValueNode_Const::create(Real(1.2))));
		CHECK(ik->set_link("length2", ValueNode_Const::create(Real(0.9))));
		CHECK(ik->set_link("bend_positive", ValueNode_Const::create(true)));
		CHECK(ik->set_link("joint", ValueNode_Const::create(j)));
		CHECK(ik->set_link("parent_bone", upper->get_link("parent")));
		CHECK(ik->set_link("weight", weight_vn));
	}

	upper->set_link("angle", ik_u);
	lower->set_link("angle", ik_l);

	const Point tip_world = (*lower)(Time(0)).get(Bone()).get_shape().p1;
	CHECK((tip_world - world_target).mag() < 1e-4);

	// IK/FK blend: weight = 0 returns FK angle; weight = 0.5 returns shortest-arc midpoint.
	const Angle full_ik = (*ik_u)(Time(0)).get(Angle());
	CHECK(ik_u->set_link("weight", ValueNode_Const::create(Real(0.0))));
	const Angle fk_out = (*ik_u)(Time(0)).get(Angle());
	CHECK(angle_diff_deg(fk_out, Angle::deg(10.0)) < 1e-4);

	CHECK(ik_u->set_link("weight", ValueNode_Const::create(Real(0.5))));
	const Angle mid_out = (*ik_u)(Time(0)).get(Angle());
	CHECK(std::fabs(angle_diff_deg(mid_out, fk_out) - angle_diff_deg(mid_out, full_ik)) < 1e-3);

	return 0;
}

int test_save_reload_and_official_synfig_fallback()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_w(320);
	canvas->rend_desc().set_h(180);
	canvas->rend_desc().set_frame_rate(24.0f);
	canvas->rend_desc().set_time_start(Time(0));
	canvas->rend_desc().set_time_end(Time(1));
	canvas->set_time(Time(0));

	Layer::Handle skel = Layer::create("skeleton");
	CHECK(skel);
	canvas->push_back(skel);

	ValueNode_Bone::Handle upper = ValueNode_Bone::create(Bone("ArmUpper", Point(0.0, 0.0), Angle::zero(), 1.5), canvas);
	ValueNode_Bone::Handle lower = ValueNode_Bone::create(Bone("ArmLower", Point(1.5, 0.0), Angle::zero(), 1.0), canvas);
	lower->set_link("parent", ValueNode_Const::create(ValueNode_Bone::Handle(upper)));

	const Point saved_target(1.2, 1.5);
	ValueNode::Handle target_vn = ValueNode_Const::create(saved_target);

	LinkableValueNode::Handle ik_u = ValueNodeRegistry::create("lullaby_ik2", ValueBase(Angle::zero()));
	LinkableValueNode::Handle ik_l = ValueNodeRegistry::create("lullaby_ik2", ValueBase(Angle::zero()));
	for (int j = 0; j < 2; ++j) {
		LinkableValueNode::Handle ik = (j == 0) ? ik_u : ik_l;
		CHECK(ik->set_link("origin", upper->get_link("origin")));
		CHECK(ik->set_link("target", target_vn));
		CHECK(ik->set_link("length1", ValueNode_Const::create(Real(1.5))));
		CHECK(ik->set_link("length2", ValueNode_Const::create(Real(1.0))));
		CHECK(ik->set_link("bend_positive", ValueNode_Const::create(true)));
		CHECK(ik->set_link("joint", ValueNode_Const::create(j)));
	}
	upper->set_link("angle", ik_u);
	lower->set_link("angle", ik_l);

	ValueNode_StaticList::Handle bone_list = ValueNode_StaticList::create_on_canvas(type_bone_object, canvas);
	CHECK(bone_list);
	bone_list->add(upper);
	bone_list->add(lower);
	skel->connect_dynamic_param("bones", ValueNode::Handle(bone_list));

	const Angle expected_upper = (*upper->get_link("angle"))(Time(0)).get(Angle());
	const Angle expected_lower = (*lower->get_link("angle"))(Time(0)).get(Angle());
	const Point expected_tip = (*lower)(Time(0)).get(Bone()).get_shape().p1;
	CHECK((expected_tip - saved_target).mag() < 1e-4);

	const String tmp_file = "lullaby_ik2_roundtrip_test.sif";
	CHECK(save_canvas(FileSystemNative::instance()->get_identifier(tmp_file), canvas));

	// 1. Reload in Lullaby (with lullaby_ik2 registered): live IK valuenodes are preserved!
	{
		String errors, warnings;
		Canvas::Handle loaded = open_canvas_as(FileSystemNative::instance()->get_identifier(tmp_file), tmp_file, errors, warnings);
		CHECK(loaded);
		CHECK(errors.empty());

		ValueNode_Bone::LooseHandle u2 = ValueNode_Bone::find("ArmUpper", loaded);
		ValueNode_Bone::LooseHandle l2 = ValueNode_Bone::find("ArmLower", loaded);
		CHECK(u2 && l2);
		CHECK(u2->get_link("angle")->get_name() == "lullaby_ik2");
		CHECK(l2->get_link("angle")->get_name() == "lullaby_ik2");

		const Point tip2 = (*l2)(Time(0)).get(Bone()).get_shape().p1;
		CHECK((tip2 - saved_target).mag() < 1e-4);

		// Moving target dynamically updates the loaded IK pose!
		const Point moved_target(-1.0, 1.4);
		auto ik_u2 = LinkableValueNode::Handle::cast_dynamic(u2->get_link("angle"));
		auto ik_l2 = LinkableValueNode::Handle::cast_dynamic(l2->get_link("angle"));
		ValueNode::Handle moved_vn = ValueNode_Const::create(moved_target);
		CHECK(ik_u2->set_link("target", moved_vn));
		CHECK(ik_l2->set_link("target", moved_vn));
		const Point tip_moved = (*l2)(Time(0)).get(Bone()).get_shape().p1;
		CHECK((tip_moved - moved_target).mag() < 1e-4);
	}

	// 2. Simulate official Synfig (lullaby_ik2 absent from ValueNodeRegistry):
	//    Must open with ZERO errors and show the exact last saved pose!
	{
		auto& book = ValueNodeRegistry::book();
		auto it = book.find("lullaby_ik2");
		CHECK(it != book.end());
		ValueNodeRegistry::BookEntry saved_entry = it->second;
		book.erase(it);

		String errors, warnings;
		Canvas::Handle loaded_compat = open_canvas_as(FileSystemNative::instance()->get_identifier(tmp_file), tmp_file, errors, warnings);

		// Restore registry immediately before assertions.
		book.emplace("lullaby_ik2", saved_entry);

		CHECK(loaded_compat);
		CHECK(errors.empty());

		ValueNode_Bone::LooseHandle u_compat = ValueNode_Bone::find("ArmUpper", loaded_compat);
		ValueNode_Bone::LooseHandle l_compat = ValueNode_Bone::find("ArmLower", loaded_compat);
		CHECK(u_compat && l_compat);
		CHECK(u_compat->get_link("angle")->get_name() == "constant");
		CHECK(l_compat->get_link("angle")->get_name() == "constant");

		const Angle compat_u = (*u_compat->get_link("angle"))(Time(0)).get(Angle());
		const Angle compat_l = (*l_compat->get_link("angle"))(Time(0)).get(Angle());
		CHECK(angle_diff_deg(compat_u, expected_upper) < 1e-3);
		CHECK(angle_diff_deg(compat_l, expected_lower) < 1e-3);

		const Point tip_compat = (*l_compat)(Time(0)).get(Bone()).get_shape().p1;
		CHECK((tip_compat - saved_target).mag() < 1e-3);
	}

	std::remove(tmp_file.c_str());
	return 0;
}

} // anonymous namespace

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfig::Main synfig_main(root_path);

	if (test_reachable_and_jitter_free() != 0)
		return 1;
	if (test_out_of_reach_and_deadzone() != 0)
		return 1;
	if (test_parent_bone_and_ik_fk_blend() != 0)
		return 1;
	if (test_save_reload_and_official_synfig_fallback() != 0)
		return 1;

	std::cout << "test_lullaby_ik2: ALL PASSED" << std::endl;
	return 0;
}
