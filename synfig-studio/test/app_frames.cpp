/* === L U L L A B Y ======================================================= */
/*!	\file test/app_frames.cpp
**	\brief Tests for synfigapp::Frames (insert and remove frames in every layer, with Undo/Redo).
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

#include <iostream>
#include <set>

#include <synfig/canvas.h>
#include <synfig/filesystem_path.h>
#include <synfig/keyframe.h>
#include <synfig/layer.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_const.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/frames.h>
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

namespace {

const float fps = 24.0f;

ValueNode_Animated::Handle
animate(Layer::Handle layer, const char* param, const std::vector<int>& frames)
{
	ValueBase value = layer->get_param(param);
	ValueNode_Animated::Handle node = ValueNode_Animated::create(value.get_type());
	for (int f : frames)
		node->new_waypoint(Time(f) / fps, value);
	layer->connect_dynamic_param(param, ValueNode::Handle(node));
	return node;
}

//! Waypoint frames of a node, sorted
std::vector<int>
frames_of(ValueNode_Animated::Handle node)
{
	std::vector<int> out;
	for (const Waypoint& w : node->waypoint_list())
		out.push_back((int)std::round(w.get_time() * fps));
	std::sort(out.begin(), out.end());
	return out;
}

std::vector<int>
keyframes_of(Canvas::Handle canvas, bool only_active = false)
{
	std::vector<int> out;
	for (const Keyframe& k : canvas->keyframe_list())
		if (!only_active || k.active())
			out.push_back((int)std::round(k.get_time() * fps));
	std::sort(out.begin(), out.end());
	return out;
}

int
end_frame(Canvas::Handle canvas)
{
	return (int)std::round(canvas->rend_desc().get_time_end() * fps);
}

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
	canvas->rend_desc().set_time_start(Time(0.0));
	canvas->rend_desc().set_time_end(Time(48) / fps);

	// A circle at the top level, animated at 0, 10 and 20
	Layer::Handle circle = Layer::create("circle");
	canvas->push_back(circle);
	ValueNode_Animated::Handle origin = animate(circle, "origin", {0, 10, 20});

	// A circle inside a group, animated at 12
	Layer::Handle group = Layer::create("group");
	Canvas::Handle inner = Canvas::create_inline(canvas);
	group->set_param("canvas", ValueBase(inner));
	Layer::Handle inner_circle = Layer::create("circle");
	inner->push_back(inner_circle);
	ValueNode_Animated::Handle radius = animate(inner_circle, "radius", {12});
	canvas->push_back(group);

	// Keyframes at 10 (active) and 20 (disabled)
	canvas->keyframe_list().add(Keyframe(Time(10) / fps));
	Keyframe k20(Time(20) / fps);
	k20.set_active(false);
	canvas->keyframe_list().add(k20);

	auto instance = Instance::create(canvas, nullptr);
	auto ci = instance->find_canvas_interface(canvas);
	CHECK(ci);

	const std::vector<int> origin0 = {0, 10, 20};

	// 1. Insert 5 frames before frame 10: everything from 10 on moves right
	CHECK(Frames::insert(ci, 10, 5));
	CHECK((frames_of(origin) == std::vector<int>{0, 15, 25}));
	CHECK((frames_of(radius) == std::vector<int>{17}));
	CHECK((keyframes_of(canvas) == std::vector<int>{15, 25}));
	CHECK((keyframes_of(canvas, true) == std::vector<int>{15}));
	CHECK(end_frame(canvas) == 53);

	// One undo step brings everything back
	CHECK(instance->undo());
	CHECK(frames_of(origin) == origin0);
	CHECK((frames_of(radius) == std::vector<int>{12}));
	CHECK((keyframes_of(canvas) == std::vector<int>{10, 20}));
	CHECK((keyframes_of(canvas, true) == std::vector<int>{10}));
	CHECK(end_frame(canvas) == 48);

	CHECK(instance->redo());
	CHECK((frames_of(origin) == std::vector<int>{0, 15, 25}));
	CHECK(end_frame(canvas) == 53);
	CHECK(instance->undo());

	// 2. Insert at the end: nothing moves, the scene gets longer
	CHECK(Frames::insert(ci, 49, 2));
	CHECK(frames_of(origin) == origin0);
	CHECK(end_frame(canvas) == 50);
	CHECK(instance->undo());

	// 3. Remove frames 8..11: the waypoint and the keyframe at 10 go away, later ones move left
	CHECK(Frames::remove(ci, 8, 4));
	CHECK((frames_of(origin) == std::vector<int>{0, 16}));
	CHECK((frames_of(radius) == std::vector<int>{8}));
	CHECK((keyframes_of(canvas) == std::vector<int>{16}));
	CHECK((keyframes_of(canvas, true).empty()));
	CHECK(end_frame(canvas) == 44);

	CHECK(instance->undo());
	CHECK(frames_of(origin) == origin0);
	CHECK((frames_of(radius) == std::vector<int>{12}));
	CHECK((keyframes_of(canvas) == std::vector<int>{10, 20}));
	CHECK((keyframes_of(canvas, true) == std::vector<int>{10}));
	CHECK(end_frame(canvas) == 48);

	// 4. Removing past the end keeps at least the first frame
	CHECK(Frames::remove(ci, 40, 100));
	CHECK(end_frame(canvas) == 40);
	CHECK(frames_of(origin) == origin0);
	CHECK(instance->undo());

	// 5. Nothing to do
	CHECK(!Frames::insert(ci, 10, 0));
	CHECK(!Frames::remove(ci, 48, 3));

	// 6. Sounds from the edited frame on move with the animation, also inside groups and in Animate mode
	{
		auto sound = [](Canvas::Handle where, int frame) {
			Layer::Handle layer = Layer::create("sound");
			layer->set_param("delay", ValueBase(Time(frame) / fps));
			where->push_back(layer);
			return layer;
		};
		auto start = [](Layer::Handle layer) { return (int)std::round(layer->get_param("delay").get(Time()) * fps); };
		Layer::Handle music = sound(canvas, 0), voice = sound(canvas, 12), step = sound(inner, 30);
		for (int animate_mode = 0; animate_mode < 2; ++animate_mode) {
			if (animate_mode)
				ci->set_mode(ci->get_mode() | MODE_ANIMATE);
			CHECK(Frames::insert(ci, 10, 5));
			CHECK(start(music) == 0 && start(voice) == 17 && start(step) == 35);
			CHECK(instance->undo());
			CHECK(start(music) == 0 && start(voice) == 12 && start(step) == 30);
			CHECK(Frames::remove(ci, 4, 3));
			CHECK(start(music) == 0 && start(voice) == 9 && start(step) == 27);
			CHECK(instance->undo());
			CHECK(start(voice) == 12 && start(step) == 30);
			CHECK(voice->dynamic_param_list().empty());
		}
		// An exported delay shared by two sounds moves once
		ValueNode::Handle shared = ValueNode_Const::create(ValueBase(Time(20) / fps));
		CHECK(voice->connect_dynamic_param("delay", shared) && step->connect_dynamic_param("delay", shared));
		CHECK(Frames::insert(ci, 10, 5));
		CHECK((int)std::round((*shared)(Time()).get(Time()) * fps) == 25);
		CHECK(instance->undo());
		CHECK((int)std::round((*shared)(Time()).get(Time()) * fps) == 20);
	}

	std::cout << "test_app_frames: all checks passed" << std::endl;
	return 0;
}
