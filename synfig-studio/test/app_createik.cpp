/* === L U L L A B Y ======================================================= */
/*!	\file test/app_createik.cpp
**	\brief Tests for synfigapp::Action::ValueDescCreateIK (Create IK + Undo/Redo).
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
#include <iostream>

#include <synfig/canvas.h>
#include <synfig/layer.h>
#include <synfig/valuenodes/valuenode_bone.h>
#include <synfig/valuenodes/valuenode_const.h>
#include <synfig/valuenodes/valuenode_staticlist.h>

#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>

using namespace synfig;
using namespace synfigapp;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			std::cerr << "FAIL at line " << __LINE__ << ": " #cond << std::endl; \
			return 1; \
		} \
	} while (0)

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfigapp::Main main_app(root_path);

	Canvas::Handle canvas = Canvas::create();
	canvas->set_id("IKTestCanvas");
	auto instance = Instance::create(canvas, nullptr);
	auto canvas_interface = instance->find_canvas_interface(canvas);
	CHECK(canvas_interface);

	Layer::Handle skel = Layer::create("skeleton");
	CHECK(skel);
	canvas->push_back(skel);

	ValueNode_Bone::Handle upper = ValueNode_Bone::create(Bone("UpperArm", Point(0.0, 0.0), Angle::deg(20.0), 1.5), canvas);
	ValueNode_Bone::Handle lower = ValueNode_Bone::create(Bone("Forearm", Point(1.5, 0.0), Angle::deg(45.0), 1.0), canvas);
	lower->set_link("parent", ValueNode_Const::create(ValueNode_Bone::Handle(upper)));

	ValueNode_StaticList::Handle bone_list = ValueNode_StaticList::create_on_canvas(type_bone_object, canvas);
	CHECK(bone_list);
	bone_list->add(upper);
	bone_list->add(lower);
	skel->connect_dynamic_param("bones", ValueNode::Handle(bone_list));

	const Point initial_tip = (*lower)(Time(0)).get(Bone()).get_shape().p1;
	CHECK(canvas->size() == 1);

	// Candidate check + execute ValueDescCreateIK using the two selected bones.
	ValueDesc vd_upper(upper, upper->get_link_index_from_name("origin"));
	ValueDesc vd_lower(lower, lower->get_link_index_from_name("origin"));

	Action::ParamList params;
	params.add("canvas", canvas);
	params.add("canvas_interface", canvas_interface);
	params.add("value_desc", vd_lower);
	params.add("selected_value_desc", vd_upper);
	params.add("time", Time(0));

	CHECK(Action::book().count("ValueDescCreateIK") == 1);
	Action::BookEntry entry = Action::book().at("ValueDescCreateIK");
	CHECK(entry.is_candidate(params));

	Action::Handle action = Action::create("ValueDescCreateIK");
	action->set_param_list(params);
	CHECK(action->is_ready());
	CHECK(instance->perform_action(action));

	// 1. Target layer created (excluded from rendering), both bones wired to lullaby_ik2, zero jump!
	CHECK(canvas->size() == 2);
	Layer::Handle target_layer = canvas->front();
	CHECK(target_layer != skel);
	CHECK(target_layer->get_exclude_from_rendering());
	CHECK(upper->get_link("angle")->get_name() == "lullaby_ik2");
	CHECK(lower->get_link("angle")->get_name() == "lullaby_ik2");

	const Point tip_after_create = (*lower)(Time(0)).get(Bone()).get_shape().p1;
	CHECK((tip_after_create - initial_tip).mag() < 1e-4);

	// 2. Moving the Target layer's origin moves the arm to the new target!
	auto target_origin_vn = ValueNode_Const::Handle::cast_dynamic(target_layer->dynamic_param_list().at("origin"));
	CHECK(target_origin_vn);
	const Point new_target(0.8, 1.8);
	target_origin_vn->set_value(ValueBase(new_target));
	const Point tip_moved = (*lower)(Time(0)).get(Bone()).get_shape().p1;
	CHECK((tip_moved - new_target).mag() < 1e-4);

	// 3. Single Undo cleanly restores original bone angles and removes the IK Target layer!
	CHECK(instance->undo());
	CHECK(canvas->size() == 1);
	CHECK(upper->get_link("angle")->get_name() == "constant");
	CHECK(lower->get_link("angle")->get_name() == "constant");
	const Point tip_undone = (*lower)(Time(0)).get(Bone()).get_shape().p1;
	CHECK((tip_undone - initial_tip).mag() < 1e-4);

	std::cout << "test_app_createik: ALL PASSED" << std::endl;
	return 0;
}
