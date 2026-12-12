/* === L U L L A B Y ======================================================= */
/*!	\file test/app_motionpath.cpp
**	\brief Tests for synfigapp::MotionPath: the path of a layer on the stage.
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
#include <synfigapp/motionpath.h>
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
	CHECK(!MotionPath::position_value(circle).is_valid());
	CHECK(MotionPath::keys(MotionPath::position_value(circle)).empty());

	// An animated origin, not in Animate mode
	ValueNode_Animated::Handle origin = ValueNode_Animated::create(type_vector);
	for (int f : { 0, 10, 20 })
		origin->new_waypoint(frame(f), ValueBase(Vector(f, 0)));
	circle->connect_dynamic_param("origin", ValueNode::Handle(origin));
	const ValueDesc path = MotionPath::position_value(circle);
	CHECK(path.is_valid() && path.get_param_name() == "origin");
	CHECK(MotionPath::keys(path).size() == 3 && MotionPath::keys(path)[1].is_equal(frame(10)));

	CHECK(MotionPath::move_key(ci, path, frame(10), Vector(10, 4)));
	CHECK(near(MotionPath::position(path, frame(10)), Vector(10, 4)));
	CHECK(near(MotionPath::position(path, frame(0)), Vector(0, 0)) && near(MotionPath::position(path, frame(20)), Vector(20, 0)));

	// Linear Motion: the path is straight on both sides of the key
	CHECK(MotionPath::set_handle_mode(ci, path, frame(10), WaypointEase::HANDLE_STRAIGHT));
	CHECK(origin->find(frame(10))->get_before() == INTERPOLATION_LINEAR && origin->find(frame(10))->get_after() == INTERPOLATION_LINEAR);

	CHECK(MotionPath::remove_key(ci, path, frame(10)));
	CHECK(origin->waypoint_list().size() == 2);
	CHECK(instance->undo() && origin->waypoint_list().size() == 3);
	CHECK(instance->undo() && instance->undo());
	CHECK(near(MotionPath::position(path, frame(10)), Vector(10, 0)));

	// Position split in X and Y: only what changed gets a key, in one undo step
	CHECK(LayerKeys::set_position_type(ci, { circle }, frame(0), LayerKeys::PAIR_SEPARATE));
	const ValueDesc split = MotionPath::position_value(circle);
	CHECK(split.is_valid() && MotionPath::keys(split).size() == 3);
	CHECK(MotionPath::move_key(ci, split, frame(10), Vector(12, 3)));
	CHECK(near(MotionPath::position(split, frame(10)), Vector(12, 3)));
	CHECK(near(MotionPath::position(split, frame(20)), Vector(20, 0)));
	CHECK(instance->undo());
	CHECK(near(MotionPath::position(split, frame(10)), Vector(10, 0)));

	// A group moves by the offset of its transformation
	Layer::Handle parts = Layer::create("group");
	canvas->push_back(parts);
	LinkableValueNode::Handle composite = ValueNode_Composite::create(ValueBase(Transformation()));
	ValueNode_Animated::Handle offset = ValueNode_Animated::create(type_vector);
	for (int f : { 0, 10 })
		offset->new_waypoint(frame(f), ValueBase(Vector(f, 2)));
	composite->set_link("offset", ValueNode::Handle(offset));
	parts->connect_dynamic_param("transformation", ValueNode::Handle(composite));
	CHECK(near(MotionPath::position(MotionPath::position_value(parts), frame(10)), Vector(10, 2)));
	// The last key stays
	CHECK(MotionPath::remove_key(ci, MotionPath::position_value(parts), frame(0)));
	CHECK(!MotionPath::remove_key(ci, MotionPath::position_value(parts), frame(10)));

	std::cout << "OK" << std::endl;
	return 0;
}
