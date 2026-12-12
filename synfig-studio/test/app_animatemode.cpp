/* === L U L L A B Y ======================================================= */
/*!	\file test/app_animatemode.cpp
**	\brief Tests for the Animate mode: onion skin range, first-frame keyframe and Constant Z.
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
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_composite.h>
#include <synfig/valuenodes/valuenode_composite.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/layerkeys.h>
#include <synfigapp/waypointease.h>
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

namespace {
const float fps = 24.0f;
Time frame(int f) { return Time(f) / fps; }

ValueNode_Animated::Handle
animated(Layer::Handle layer, const char* param)
{
	auto it = layer->dynamic_param_list().find(param);
	return it == layer->dynamic_param_list().end() ? nullptr : ValueNode_Animated::Handle::cast_dynamic(it->second);
}

Vector value_at(ValueNode_Animated::Handle node, int f) { return (*node)(frame(f)).get(Vector()); }
bool near(const Vector& a, const Vector& b) { return (a - b).mag() < 1e-6; }
} // END of anonymous namespace

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfigapp::Main main_app(root_path);

	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_frame_rate(fps);
	canvas->rend_desc().set_time_end(frame(120));

	Layer::Handle circle = Layer::create("circle");
	canvas->push_back(circle);

	auto instance = Instance::create(canvas, nullptr);
	auto ci = instance->find_canvas_interface(canvas);
	CHECK(ci);
	synfigapp::Main::settings().set_value("pref.key_first_frame", false);
	synfigapp::Main::settings().set_value("pref.constant_z", false);
	ci->set_mode(ci->get_mode() | MODE_ANIMATE);

	// Four keys on a straight line, at 10, 20, 30 and 40
	for (int f : { 10, 20, 30, 40 })
		CHECK(ci->change_value_at_time(ValueDesc(circle, "origin"), ValueBase(Vector(f, 0)), frame(f)));
	ValueNode_Animated::Handle origin = animated(circle, "origin");
	CHECK(origin && origin->waypoint_list().size() == 4);

	// Current frame only
	CHECK(ci->change_value_at_time(ValueDesc(circle, "origin"), ValueBase(Vector(20, 5)), frame(20)));
	CHECK(near(value_at(origin, 10), Vector(10, 0)) && near(value_at(origin, 30), Vector(30, 0)));
	CHECK(instance->undo());

	// With a range, the keys inside it move by the same difference, in one undo step
	ci->set_animate_range([](const Time& t) { return std::make_pair(t - frame(10), t + frame(10)); });
	CHECK(ci->change_value_at_time(ValueDesc(circle, "origin"), ValueBase(Vector(21, 5)), frame(20)));
	CHECK(near(value_at(origin, 10), Vector(11, 5)));
	CHECK(near(value_at(origin, 20), Vector(21, 5)));
	CHECK(near(value_at(origin, 30), Vector(31, 5)));
	CHECK(near(value_at(origin, 40), Vector(40, 0)));
	CHECK(origin->waypoint_list().size() == 4);
	CHECK(instance->undo());
	for (int f : { 10, 20, 30, 40 })
		CHECK(near(value_at(origin, f), Vector(f, 0)));

	// Without a key at the current frame, one is added too
	const Vector between = value_at(origin, 25);
	CHECK(ci->change_value_at_time(ValueDesc(circle, "origin"), ValueBase(between + Vector(0, 2)), frame(25)));
	CHECK(origin->waypoint_list().size() == 5);
	CHECK(near(value_at(origin, 20), Vector(20, 2)) && near(value_at(origin, 30), Vector(30, 2)));
	CHECK(near(value_at(origin, 10), Vector(10, 0)) && near(value_at(origin, 40), Vector(40, 0)));
	CHECK(instance->undo());
	CHECK(origin->waypoint_list().size() == 4);
	ci->set_animate_range(CanvasInterface::AnimateRange());

	// The first change keys the first frame only with the preference on
	CHECK(ci->change_value_at_time(ValueDesc(circle, "radius"), ValueBase(Real(3)), frame(12)));
	CHECK(animated(circle, "radius")->waypoint_list().size() == 1);
	CHECK(instance->undo());
	CHECK(!animated(circle, "radius"));
	const Real radius = circle->get_param("radius").get(Real());
	synfigapp::Main::settings().set_value("pref.key_first_frame", true);
	CHECK(ci->change_value_at_time(ValueDesc(circle, "radius"), ValueBase(Real(3)), frame(12)));
	ValueNode_Animated::Handle animated_radius = animated(circle, "radius");
	CHECK(animated_radius && animated_radius->waypoint_list().size() == 2);
	CHECK(animated_radius->waypoint_list().front().get_time().is_equal(frame(0)));
	CHECK(std::fabs((*animated_radius)(frame(0)).get(Real()) - radius) < 1e-9);
	CHECK(std::fabs((*animated_radius)(frame(12)).get(Real()) - 3) < 1e-9);
	// Not again for the next ones
	CHECK(ci->change_value_at_time(ValueDesc(circle, "radius"), ValueBase(Real(4)), frame(24)));
	CHECK(animated_radius->waypoint_list().size() == 3);
	CHECK(instance->undo() && instance->undo());
	CHECK(!animated(circle, "radius"));

	// Constant Z: every new key of Z Depth holds, with the first-frame one
	synfigapp::Main::settings().set_value("pref.constant_z", true);
	CHECK(ci->change_value_at_time(ValueDesc(circle, "z_depth"), ValueBase(Real(2)), frame(12)));
	CHECK(ci->change_value_at_time(ValueDesc(circle, "z_depth"), ValueBase(Real(5)), frame(24)));
	ValueNode_Animated::Handle z = animated(circle, "z_depth");
	CHECK(z && z->waypoint_list().size() == 3);
	for (const Waypoint& w : z->waypoint_list())
		CHECK(w.get_before() == INTERPOLATION_CONSTANT && w.get_after() == INTERPOLATION_CONSTANT);
	CHECK(std::fabs((*z)(frame(23)).get(Real()) - 2) < 1e-9);
	// Also the ones made by Add Keyframe, but not those of other values
	CHECK(LayerKeys::key_all(ci, { circle }, frame(36)));
	CHECK(z->find(frame(36))->get_after() == INTERPOLATION_CONSTANT);
	CHECK(origin->find(frame(36))->get_after() != INTERPOLATION_CONSTANT);

	synfigapp::Main::settings().set_value("pref.key_first_frame", false);
	synfigapp::Main::settings().set_value("pref.constant_z", false);
	std::cout << "OK" << std::endl;
	return 0;
}
