/* === L U L L A B Y ======================================================= */
/*!	\file test/app_functions.cpp
**	\brief Functions tests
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
#include <synfig/filesystem_path.h>
#include <synfig/layer.h>
#include <synfig/transformation.h>
#include <synfig/valuenode_registry.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_composite.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/functions.h>
#include <synfigapp/main.h>
#include <synfigapp/value_desc.h>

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
	canvas->rend_desc().set_frame_rate(24);
	canvas->rend_desc().set_time_end(Time(2));
	Layer::Handle a = Layer::create("circle"), b = Layer::create("circle");
	a->set_param("radius", ValueBase(Real(1.0)));
	b->set_param("radius", ValueBase(Real(5.0)));
	canvas->push_back(a);
	canvas->push_back(b);

	auto instance = Instance::create(canvas, nullptr);
	auto ci = instance->find_canvas_interface(canvas);
	CHECK(ci);
	const ValueDesc radius(a, "radius"), other(b, "radius"), origin(a, "origin");

	// Each kind fits its types
	CHECK(Functions::can_create(radius, Functions::EASE) && Functions::can_create(radius, Functions::BEZIER));
	CHECK(!Functions::can_create(radius, Functions::PATH));
	CHECK(Functions::can_create(origin, Functions::PATH) && !Functions::can_create(origin, Functions::EASE));
	CHECK(!Functions::can_create(ValueDesc(a, "color"), Functions::BEZIER));

	// One undo step: a named function with the value it had
	const ValueNode::Handle ease = Functions::create(ci, radius, Time(0), Functions::EASE);
	CHECK(ease && ease->get_id() == "ease_1" && Functions::kind(ease) == Functions::EASE);
	CHECK(Functions::is_connected(ease));
	CHECK(radius.get_value(Time(0)).get(Real()) == 1.0);
	CHECK(instance->undo());
	CHECK(!radius.is_value_node() && canvas->value_node_list().empty());
	CHECK(instance->redo());
	CHECK(canvas->value_node_list().count("ease_1"));
	CHECK(!Functions::can_create(radius, Functions::EASE));

	// The next keys are ease keys too
	ci->set_mode(MODE_ANIMATE);
	Action::Handle action = Action::create("ValueDescSet");
	action->set_param("canvas", ci->get_canvas());
	action->set_param("canvas_interface", ci);
	action->set_param("time", Time(1));
	action->set_param("value_desc", radius);
	action->set_param("new_value", ValueBase(Real(3.0)));
	CHECK(action->is_ready() && instance->perform_action(action));
	ci->set_mode(MODE_NORMAL);
	const auto animated = ValueNode_Animated::Handle::cast_dynamic(radius.get_value_node());
	CHECK(animated && animated->waypoint_list().size() == 2);
	for (const Waypoint& w : animated->waypoint_list())
		CHECK(w.get_before() == INTERPOLATION_HALT && w.get_after() == INTERPOLATION_HALT);

	// Shared: the other layer follows the same curve
	CHECK(Functions::candidates(canvas, origin).empty());
	CHECK(Functions::candidates(canvas, radius).empty());
	const auto candidates = Functions::candidates(canvas, other);
	CHECK(candidates.size() == 1 && candidates.front()->get_id() == "ease_1");
	CHECK(Functions::connect(ci, other, candidates.front()));
	CHECK(other.get_value(Time(1)).get(Real()) == 3.0);
	CHECK(instance->undo());
	CHECK(other.get_value(Time(1)).get(Real()) == 5.0);

	// Keys of its own stay, and a second function gets another name
	ValueNode_Animated::Handle own = ValueNode_Animated::create(type_real);
	own->new_waypoint(Time(0), ValueBase(Real(2.0)));
	own->new_waypoint(Time(1), ValueBase(Real(4.0)));
	for (Waypoint& w : own->editable_waypoint_list()) {
		w.set_before(INTERPOLATION_LINEAR);
		w.set_after(INTERPOLATION_CONSTANT);
	}
	b->connect_dynamic_param("radius", ValueNode::LooseHandle(own));
	const ValueNode::Handle second = Functions::create(ci, other, Time(0), Functions::EASE);
	CHECK(second && second->get_id() == "ease_2");
	const auto keys = ValueNode_Animated::Handle::cast_dynamic(second)->waypoint_list();
	CHECK(keys.size() == 2 && keys.back().get_value().get(Real()) == 4.0);
	CHECK(keys.front().get_before() == INTERPOLATION_HALT && keys.front().get_after() == INTERPOLATION_CONSTANT);

	const ValueNode::Handle path = Functions::create(ci, origin, Time(0), Functions::PATH);
	CHECK(path && Functions::kind(path) == Functions::PATH && path->get_id() == "path_1");
	CHECK(Functions::kind(ValueNode_Const::create(ValueBase(Real(1.0)))) == Functions::OTHER);
	CHECK(Functions::kind(ValueNodeRegistry::create("sine", ValueBase(Real(1.0)))) == Functions::CONVERTED);

	// An expression keeps the animation that it replaces as its base, in one undo step
	const ValueDesc feather(a, "feather");
	ValueNode_Animated::Handle soft = ValueNode_Animated::create(type_real);
	soft->new_waypoint(Time(0), ValueBase(Real(1.0)));
	soft->new_waypoint(Time(1), ValueBase(Real(1.0)));
	a->connect_dynamic_param("feather", ValueNode::LooseHandle(soft));
	CHECK(Functions::can_have_expression(feather) && !Functions::get_expression(feather));
	CHECK(!Functions::can_have_expression(ValueDesc(a, "color")) && !Functions::can_have_expression(other));
	const ValueNode::Handle formula = Functions::set_expression(ci, feather, "base + currentFrame");
	const LinkableValueNode::Handle linkable = LinkableValueNode::Handle::cast_dynamic(formula);
	CHECK(formula && formula->get_id() == "expression_1" && Functions::kind(formula) == Functions::EXPRESSION);
	CHECK(std::fabs(feather.get_value(Time(1)).get(Real()) - 25.0) < 1e-6);
	CHECK(Functions::get_expression(feather) == formula && Functions::can_have_expression(feather));
	CHECK(instance->undo());
	CHECK(feather.get_value_node() == ValueNode::Handle(soft) && !canvas->value_node_list().count("expression_1"));
	CHECK(instance->redo());

	// Editing the text, also in Animate mode and from the row of the text, does not key it
	ci->set_mode(MODE_ANIMATE);
	CHECK(Functions::set_expression(ci, ValueDesc(linkable, 0), "value(\"ease_1\", 24) + base") == formula);
	ci->set_mode(MODE_NORMAL);
	CHECK(Functions::get_expression(feather)->get_link("expression")->get_times().empty());
	CHECK(std::fabs(feather.get_value(Time(0)).get(Real()) - 4.0) < 1e-6);
	CHECK(instance->undo() && instance->undo()); // the change of mode is a step too
	CHECK(std::fabs(feather.get_value(Time(0)).get(Real()) - 1.0) < 1e-6);
	CHECK(instance->redo() && instance->redo());

	// The formula follows a rename, and the undo of it
	action = Action::create("ValueNodeRename");
	action->set_param("canvas", ci->get_canvas());
	action->set_param("canvas_interface", ci);
	action->set_param("value_node", ease);
	action->set_param("name", String("slow"));
	CHECK(action->is_ready() && instance->perform_action(action));
	CHECK(Functions::get_expression(feather)->get_error(Time(0)).empty());
	CHECK(std::fabs(feather.get_value(Time(0)).get(Real()) - 4.0) < 1e-6);
	CHECK(instance->undo());
	CHECK(std::fabs(feather.get_value(Time(0)).get(Real()) - 4.0) < 1e-6);
	// A value is not offered to something that it reads
	for (const ValueNode::Handle& node : Functions::candidates(canvas, ValueDesc(linkable, 1)))
		CHECK(node != formula);

	std::cout << "test_app_functions: all checks passed" << std::endl;
	return 0;
}
