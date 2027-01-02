/* === L U L L A B Y ======================================================= */
/*!	\file test/app_harmonykeys.cpp
**	\brief Tests for the Harmony key commands: F7 (delete keyframe), + and - (frames in the selection) and Ctrl+L (tween).
**
**	\legal
**	Copyright (c) 2027 Lullaby Contributors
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
#include <vector>

#include <synfig/canvas.h>
#include <synfig/filesystem_path.h>
#include <synfig/layer.h>
#include <synfig/valuenodes/valuenode_animated.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/layerkeys.h>
#include <synfigapp/main.h>
#include <synfigapp/waypointease.h>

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

//! Frames of the waypoints of a value
std::vector<int>
key_frames(ValueNode_Animated::Handle node)
{
	std::vector<int> out;
	if (node)
		for (const Waypoint& w : node->waypoint_list())
			out.push_back(int(std::round(w.get_time() * fps)));
	return out;
}

const Waypoint*
key_at(ValueNode_Animated::Handle node, int f)
{
	for (const Waypoint& w : node->waypoint_list())
		if (w.get_time().is_equal(frame(f)))
			return &w;
	return nullptr;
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
	canvas->rend_desc().set_time_end(frame(48));

	Layer::Handle circle = Layer::create("circle");
	canvas->push_back(circle);
	Layer::Handle other = Layer::create("circle");
	canvas->push_back(other);

	auto instance = Instance::create(canvas, nullptr);
	auto ci = instance->find_canvas_interface(canvas);
	CHECK(ci);
	const LayerKeys::LayerList selection = { circle };

	for (int f : { 0, 10, 20 })
		CHECK(LayerKeys::key_all(ci, { circle, other }, frame(f)));
	auto node = animated(circle, "origin");
	auto node_other = animated(other, "origin");
	CHECK(key_frames(node) == std::vector<int>({ 0, 10, 20 }));

	// 1. F7: the key of the current frame goes, only in the selection
	CHECK(LayerKeys::remove_keys(ci, selection, frame(10)));
	CHECK(key_frames(node) == std::vector<int>({ 0, 20 }));
	CHECK(key_frames(node_other) == std::vector<int>({ 0, 10, 20 }));
	// No key here: nothing to do
	CHECK(!LayerKeys::remove_keys(ci, selection, frame(10)));
	CHECK(instance->undo());
	CHECK(key_frames(node) == std::vector<int>({ 0, 10, 20 }));

	// 2. +: the keys from the current frame on move one frame later, only in the selection
	CHECK(LayerKeys::shift_keys(ci, selection, frame(10), 1));
	CHECK(key_frames(node) == std::vector<int>({ 0, 11, 21 }));
	CHECK(key_frames(node_other) == std::vector<int>({ 0, 10, 20 }));
	CHECK(LayerKeys::shift_keys(ci, selection, frame(10), 1));
	CHECK(key_frames(node) == std::vector<int>({ 0, 12, 22 }));
	// 3. -: the frame goes with its key, the next keys come back
	CHECK(LayerKeys::shift_keys(ci, selection, frame(12), -1));
	CHECK(key_frames(node) == std::vector<int>({ 0, 21 }));
	CHECK(instance->undo());
	CHECK(key_frames(node) == std::vector<int>({ 0, 12, 22 }));
	CHECK(LayerKeys::shift_keys(ci, selection, frame(10), -2));
	CHECK(key_frames(node) == std::vector<int>({ 0, 10, 20 }));
	// Nothing after the last key
	CHECK(!LayerKeys::shift_keys(ci, selection, frame(30), 1));

	// 4. Ctrl+L: the segment of the playhead holds, then moves again
	CHECK(WaypointEase::toggle_tween(ci, selection, frame(5)) > 0);
	CHECK(key_at(node, 0)->get_after() == INTERPOLATION_CONSTANT);
	CHECK(key_at(node, 10)->get_before() == INTERPOLATION_CONSTANT);
	// The next segment still moves
	CHECK(key_at(node, 10)->get_after() != INTERPOLATION_CONSTANT);
	CHECK(key_at(node, 20)->get_before() != INTERPOLATION_CONSTANT);
	// The other layer is not selected
	CHECK(key_at(node_other, 0)->get_after() != INTERPOLATION_CONSTANT);
	CHECK(WaypointEase::toggle_tween(ci, selection, frame(5)) > 0);
	CHECK(key_at(node, 0)->get_after() != INTERPOLATION_CONSTANT);
	CHECK(key_at(node, 10)->get_before() != INTERPOLATION_CONSTANT);
	// On a key, the segment after it
	CHECK(WaypointEase::toggle_tween(ci, selection, frame(10)) > 0);
	CHECK(key_at(node, 10)->get_after() == INTERPOLATION_CONSTANT);
	CHECK(key_at(node, 0)->get_after() != INTERPOLATION_CONSTANT);
	// After the last key there is no tween
	CHECK(WaypointEase::toggle_tween(ci, selection, frame(30)) == 0);

	std::cout << "test_app_harmonykeys: OK" << std::endl;
	return 0;
}
