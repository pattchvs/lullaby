/* === L U L L A B Y ======================================================= */
/*!	\file test/app_retime.cpp
**	\brief Tests for synfigapp::Retime: one curve changes the timing of whole layers.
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
#include <synfigapp/frames.h>
#include <synfigapp/layerkeys.h>
#include <synfigapp/retime.h>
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

Vector position_at(Canvas::Handle root, Layer::Handle circle, int f)
{
	root->set_time(frame(f));
	return circle->get_param("origin").get(Vector());
}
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
	// 10 units in 40 frames, starting from another value so that frame 0 gets a key
	circle->set_param("origin", ValueBase(Vector(-1, 0)));
	ci->set_mode(ci->get_mode() | MODE_ANIMATE);
	for (int f : { 0, 40 }) {
		CHECK(ci->change_value_at_time(ValueDesc(circle, "origin"), ValueBase(Vector(f * 0.25, 0)), frame(f)));
		Waypoint w = *animated(circle, "origin")->find(frame(f));
		w.set_before(INTERPOLATION_LINEAR);
		w.set_after(INTERPOLATION_LINEAR);
		*animated(circle, "origin")->find(frame(f)) = w;
	}
	animated(circle, "origin")->changed();
	CHECK(near(position_at(canvas, circle, 20), Vector(5, 0)));
	CHECK(!Retime::is_retimed(circle));

	// Twice as fast: the 40 frames play in 20, then hold. The circle goes into a group.
	const Layer::Handle group = Retime::apply(ci, { circle }, 0, 20, 0, 40);
	CHECK(group && group != circle && group->get_canvas() == canvas && Retime::is_retimed(group));
	CHECK(circle->get_canvas() != canvas);
	CHECK(near(position_at(canvas, circle, 0), Vector(0, 0)));
	CHECK(near(position_at(canvas, circle, 10), Vector(5, 0)));
	CHECK(near(position_at(canvas, circle, 20), Vector(10, 0)));
	CHECK(near(position_at(canvas, circle, 30), Vector(10, 0)));

	// Its waypoints stay as they were, and a key in the curve changes the rhythm
	CHECK(animated(circle, "origin")->waypoint_list().size() == 2);
	CHECK(ci->change_value_at_time(ValueDesc(group, "time_offset"), ValueBase(frame(8)), frame(10)));
	CHECK(near(position_at(canvas, circle, 10), Vector(2, 0)));
	CHECK(instance->undo());

	// Frames inserted in the scene move the curve, not what is inside
	canvas->set_time(frame(40));
	CHECK(Frames::insert(ci, 0, 5));
	CHECK(near(position_at(canvas, circle, 15), Vector(5, 0)));
	CHECK(near(position_at(canvas, circle, 25), Vector(10, 0)));
	CHECK(animated(circle, "origin")->waypoint_list().back().get_time().is_equal(frame(40)));
	CHECK(instance->undo());

	// Again on the same group: only the curve changes. Backwards this time.
	CHECK(Retime::apply(ci, { group }, 0, 40, 40, 0) == group);
	CHECK(near(position_at(canvas, circle, 10), Vector(7.5, 0)));
	CHECK(instance->undo());
	CHECK(near(position_at(canvas, circle, 10), Vector(5, 0)));

	// One undo step takes it all away
	CHECK(instance->undo());
	CHECK(near(position_at(canvas, circle, 20), Vector(5, 0)) && circle->get_canvas() == canvas);

	// Nothing to do
	CHECK(!Retime::apply(ci, {}, 0, 20, 0, 40));
	CHECK(!Retime::apply(ci, { circle }, 20, 20, 0, 40));

	std::cout << "OK" << std::endl;
	return 0;
}
