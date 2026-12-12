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

#include <algorithm>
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
#include <synfigapp/motionspline.h>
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

	// Control points: the same motion over a spline
	Layer::Handle other = Layer::create("circle");
	canvas->push_back(other);
	ValueNode_Animated::Handle moves = ValueNode_Animated::create(type_vector);
	const Vector corners[] = { Vector(0, 0), Vector(4, 3), Vector(8, 0) };
	for (int i = 0; i < 3; ++i) {
		moves->new_waypoint(frame(10*i), ValueBase(corners[i]));
		Waypoint& w = *moves->find(frame(10*i));
		w.set_before(INTERPOLATION_TCB);
		w.set_after(INTERPOLATION_TCB);
	}
	other->connect_dynamic_param("origin", ValueNode::Handle(moves));
	const ValueDesc curve = MotionPath::position_value(other);
	std::vector<Vector> old_path;
	for (int f = 0; f <= 20; ++f)
		old_path.push_back(MotionPath::position(curve, frame(f)));
	const auto at = [&curve](int f) { return MotionPath::position(curve, frame(f)); };
	const auto close = [](const Vector& a, const Vector& b) { return (a - b).mag() < 0.01; };

	CHECK(MotionSpline::convert(ci, curve) && !MotionSpline::convert(ci, curve));
	CHECK(MotionPath::position_value(other).is_valid() && MotionPath::keys(curve).size() == 3);
	CHECK(MotionSpline::control_points(curve.get_value_node()).empty());
	for (int f : { 0, 10, 20 })
		CHECK(close(at(f), old_path[f]));
	// Between the keys it passes near the old path
	for (int f = 0; f <= 20; ++f) {
		Real best = 1e9;
		for (int i = 0; i < 20; ++i)
			for (int j = 0; j <= 20; ++j)
				best = std::min(best, (old_path[i] + (old_path[i + 1] - old_path[i])*(j/20.0) - at(f)).mag());
		CHECK(best < 0.15);
	}

	// A control point has no time: the keys and the shape stay
	const Vector quarter = at(5);
	const int added = MotionSpline::add_point(ci, curve, quarter + Vector(0.1, -0.1));
	CHECK(added == 1 && MotionPath::keys(curve).size() == 3);
	CHECK(MotionSpline::control_points(curve.get_value_node()).size() == 1);
	CHECK((at(5) - quarter).mag() < 0.05);
	for (int f : { 0, 10, 20 })
		CHECK(close(at(f), old_path[f]));

	// Moving it bends the path, not the keys
	CHECK(MotionSpline::move_point(ci, curve, added, Vector(0, 5)));
	CHECK(close(MotionSpline::control_points(curve.get_value_node()).front().second, Vector(0, 5)));
	for (int f : { 0, 10, 20 })
		CHECK(close(at(f), old_path[f]));
	Real highest = 0;
	for (int f = 0; f <= 10; ++f)
		highest = std::max(highest, at(f)[1]);
	CHECK(highest > 4);
	CHECK(instance->undo());
	CHECK((at(5) - quarter).mag() < 0.05);
	CHECK(instance->redo());

	// A key moves its vertex; the others stay
	CHECK(MotionPath::move_key(ci, curve, frame(10), Vector(5, 2)));
	CHECK(close(at(10), Vector(5, 2)) && close(at(0), old_path[0]) && close(at(20), old_path[20]));
	CHECK(MotionPath::set_handle_mode(ci, curve, frame(10), WaypointEase::HANDLE_SMOOTH));
	CHECK(close(at(10), Vector(5, 2)));

	// Without its key, the vertex is a control point that can go; the one with a key cannot
	CHECK(!MotionSpline::remove_point(ci, curve, MotionSpline::key_vertex(curve.get_value_node(), frame(10))));
	CHECK(MotionPath::remove_key(ci, curve, frame(10)));
	CHECK(MotionSpline::control_points(curve.get_value_node()).size() == 2);
	CHECK(MotionSpline::remove_point(ci, curve, 1) && MotionSpline::remove_point(ci, curve, 1));
	CHECK(close(at(0), old_path[0]) && close(at(20), old_path[20]));

	// Back to one animated vector
	CHECK(LayerKeys::set_position_type(ci, { other }, frame(0), LayerKeys::PAIR_TOGETHER));
	CHECK(animated(other, "origin") && animated(other, "origin")->waypoint_list().size() == 2);
	CHECK(close(at(20), old_path[20]));

	std::cout << "OK" << std::endl;
	return 0;
}
