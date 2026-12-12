/* === L U L L A B Y ======================================================= */
/*!	\file test/app_ease.cpp
**	\brief Tests for synfigapp::LayerKeys (Animation menu: keys, reset, flip, clear).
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

Real tension_at(ValueNode_Animated::Handle node, int f)
{
	for (const Waypoint& w : node->waypoint_list())
		if (w.get_time().is_equal(frame(f)))
			return w.get_temporal_tension();
	return -1;
}

Real tension_in_at(ValueNode_Animated::Handle node, int f)
{
	for (const Waypoint& w : node->waypoint_list())
		if (w.get_time().is_equal(frame(f)))
			return w.get_temporal_tension_in();
	return -1;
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
	canvas->rend_desc().set_time_end(frame(120));

	Layer::Handle circle = Layer::create("circle");
	canvas->push_back(circle);
	Layer::Handle other = Layer::create("circle");
	canvas->push_back(other);

	auto instance = Instance::create(canvas, nullptr);
	auto ci = instance->find_canvas_interface(canvas);
	CHECK(ci);
	const LayerKeys::LayerList both = { circle, other };

	for (int f : { 5, 24, 48, 120 })
		CHECK(LayerKeys::key_all(ci, both, frame(f)));
	auto node = animated(circle, "origin");
	CHECK(node && node->waypoint_list().size() == 4);

	// Presets map to fixed tensions
	CHECK(WaypointEase::tension_of(WaypointEase::NONE) == 0.0);
	CHECK(WaypointEase::tension_of(WaypointEase::FAST) < WaypointEase::tension_of(WaypointEase::MEDIUM));
	CHECK(WaypointEase::tension_of(WaypointEase::MEDIUM) < WaypointEase::tension_of(WaypointEase::SLOW));

	// Whole animation, many layers, one undo step
	CHECK(WaypointEase::apply(ci, both, WaypointEase::MEDIUM) == 8);
	for (int f : { 5, 24, 48, 120 }) {
		CHECK(std::fabs(tension_at(node, f) - 0.6) < 1e-9);
		CHECK(std::fabs(tension_at(animated(other, "origin"), f) - 0.6) < 1e-9);
	}
	// Same preset again: nothing to change
	CHECK(WaypointEase::apply(ci, both, WaypointEase::MEDIUM) == 0);
	CHECK(instance->undo());
	for (int f : { 5, 24, 48, 120 })
		CHECK(std::fabs(tension_at(node, f)) < 1e-9);
	CHECK(instance->redo());
	CHECK(std::fabs(tension_at(node, 24) - 0.6) < 1e-9);

	// A time range only touches the waypoints inside it, other layers stay
	CHECK(WaypointEase::apply(ci, { circle }, WaypointEase::SLOW, frame(20), frame(50)) == 2);
	CHECK(std::fabs(tension_at(node, 5) - 0.6) < 1e-9);
	CHECK(std::fabs(tension_at(node, 24) - 1.0) < 1e-9);
	CHECK(std::fabs(tension_at(node, 48) - 1.0) < 1e-9);
	CHECK(std::fabs(tension_at(node, 120) - 0.6) < 1e-9);
	CHECK(std::fabs(tension_at(animated(other, "origin"), 24) - 0.6) < 1e-9);

	// One side only: the other side keeps its strength, one undo step
	CHECK(WaypointEase::apply(ci, { circle }, WaypointEase::FAST, Time::begin(), Time::end(), WaypointEase::EASE_IN) == 4);
	CHECK(std::fabs(tension_in_at(node, 24) - 0.3) < 1e-9);
	CHECK(std::fabs(tension_at(node, 24) - 1.0) < 1e-9);
	CHECK(instance->undo());
	CHECK(std::fabs(tension_in_at(node, 24) - 1.0) < 1e-9);
	CHECK(WaypointEase::apply(ci, { circle }, WaypointEase::NONE, Time::begin(), Time::end(), WaypointEase::EASE_OUT) == 4);
	CHECK(std::fabs(tension_in_at(node, 24) - 1.0) < 1e-9);
	CHECK(std::fabs(tension_at(node, 24)) < 1e-9);
	CHECK(instance->undo());

	// A free strength for each side
	CHECK(WaypointEase::apply_strength(ci, { circle }, 0.25, 0.75, frame(20), frame(30)) == 1);
	CHECK(WaypointEase::apply_strength(ci, { circle }, 0.25, 0.75, frame(20), frame(30)) == 0);
	Real ease_in = -1, ease_out = -1;
	CHECK(WaypointEase::first_strength({ circle }, frame(20), frame(30), ease_in, ease_out));
	CHECK(std::fabs(ease_in - 0.25) < 1e-9 && std::fabs(ease_out - 0.75) < 1e-9);
	CHECK(!WaypointEase::first_strength({ circle }, frame(25), frame(30), ease_in, ease_out));
	CHECK(instance->undo());

	// Curve handles and ease in frames, on keys of several values at once
	{
		const std::vector<WaypointEase::Key> keys = {
			{ ValueNode::Handle(node), frame(24) }, { ValueNode::Handle(node), frame(24) }, { ValueNode::Handle(animated(other, "origin")), frame(48) } };
		CHECK(WaypointEase::set_handle_mode(ci, keys, WaypointEase::HANDLE_STRAIGHT) == 2);
		CHECK(node->find(frame(24))->get_before() == INTERPOLATION_LINEAR && node->find(frame(24))->get_after() == INTERPOLATION_LINEAR);
		CHECK(WaypointEase::set_handle_mode(ci, keys, WaypointEase::HANDLE_CORNER) == 2);
		CHECK(node->find(frame(24))->get_before() == INTERPOLATION_TCB && node->find(frame(24))->get_continuity() == -1);
		CHECK(WaypointEase::set_handle_mode(ci, keys, WaypointEase::HANDLE_SMOOTH) == 2);
		CHECK(node->find(frame(24))->get_continuity() == 0);
		CHECK(WaypointEase::set_handle_mode(ci, keys, WaypointEase::HANDLE_SMOOTH) == 0);

		// Keys at 5, 24, 48 and 120: the ease goes at most half the way
		CHECK(std::fabs(WaypointEase::max_ease_frames(keys[0], WaypointEase::EASE_IN, fps) - 9.5) < 1e-4);
		CHECK(std::fabs(WaypointEase::max_ease_frames(keys[0], WaypointEase::EASE_OUT, fps) - 12) < 1e-4);
		CHECK(WaypointEase::max_ease_frames({ ValueNode::Handle(node), frame(5) }, WaypointEase::EASE_IN, fps) == 0);
		CHECK(WaypointEase::max_ease_frames({ ValueNode::Handle(node), frame(6) }, WaypointEase::EASE_OUT, fps) == 0);
		CHECK(WaypointEase::set_ease_frames(ci, keys, 6, WaypointEase::EASE_OUT) == 2);
		CHECK(std::fabs(tension_at(node, 24) - 0.5) < 1e-6);
		CHECK(std::fabs(tension_in_at(node, 24) - 1.0) < 1e-9);
		CHECK(std::fabs(WaypointEase::ease_frames(keys[0], WaypointEase::EASE_OUT, fps) - 6) < 1e-4);
		CHECK(std::fabs(WaypointEase::ease_frames(keys[2], WaypointEase::EASE_OUT, fps) - 6) < 1e-4);
		CHECK(WaypointEase::set_ease_frames(ci, keys, 1000, WaypointEase::EASE_OUT) == 2);
		CHECK(tension_at(node, 24) == 1.0);
		for (int i = 0; i < 5; ++i)
			CHECK(instance->undo());
		CHECK(std::fabs(tension_at(node, 24) - 1.0) < 1e-9);
		CHECK(std::fabs(tension_at(animated(other, "origin"), 48) - 0.6) < 1e-9);
	}

	// Stop motion: every waypoint of the layer holds its value, the other layer is untouched
	CHECK(WaypointEase::stop_motion(ci, { circle }, Time::begin(), Time::end()) == 4);
	for (const Waypoint& w : node->waypoint_list())
		CHECK(w.get_before() == INTERPOLATION_CONSTANT && w.get_after() == INTERPOLATION_CONSTANT);
	for (const Waypoint& w : animated(other, "origin")->waypoint_list())
		CHECK(w.get_after() != INTERPOLATION_CONSTANT);
	CHECK(WaypointEase::stop_motion(ci, { circle }, Time::begin(), Time::end()) == 0);
	CHECK(instance->undo());
	for (const Waypoint& w : node->waypoint_list())
		CHECK(w.get_after() != INTERPOLATION_CONSTANT);

	// Motion keys: held waypoints move again
	CHECK(WaypointEase::stop_motion(ci, { circle }, Time::begin(), Time::end()) == 4);
	CHECK(WaypointEase::motion(ci, { circle }, Time::begin(), Time::end()) == 4);
	for (const Waypoint& w : node->waypoint_list())
		CHECK(w.get_before() != INTERPOLATION_CONSTANT && w.get_after() != INTERPOLATION_CONSTANT);
	CHECK(WaypointEase::motion(ci, { circle }, Time::begin(), Time::end()) == 0);
	CHECK(instance->undo());
	CHECK(instance->undo());

	// Steps On twos: a held key every 2 frames between the existing keys, one undo step
	CHECK(WaypointEase::steps_on(ci, { circle }, 0, Time::begin(), Time::end()) == 0);
	CHECK(WaypointEase::steps_on(ci, { circle }, 2, Time::begin(), Time::end()) > 0);
	CHECK(node->waypoint_list().size() == 4 + 9 + 11 + 35);
	for (const Waypoint& w : node->waypoint_list())
		CHECK(w.get_after() == INTERPOLATION_CONSTANT);
	CHECK(instance->undo());
	CHECK(node->waypoint_list().size() == 4);

	// Separate Position: X and Y get their own curves with the same keys
	{
		const Vector before = (*animated(other, "origin"))(frame(30)).get(Vector());
		CHECK(LayerKeys::set_position_type(ci, { other }, frame(0), LayerKeys::PAIR_SEPARATE));
		auto it = other->dynamic_param_list().find("origin");
		CHECK(it != other->dynamic_param_list().end());
		auto composite = ValueNode_Composite::Handle::cast_dynamic(it->second);
		CHECK(composite);
		auto x = ValueNode_Animated::Handle::cast_dynamic(composite->get_link(0));
		CHECK(x && x->waypoint_list().size() == 4);
		CHECK(((*it->second)(frame(30)).get(Vector()) - before).mag() < 1e-6);
		CHECK(!LayerKeys::set_position_type(ci, { other }, frame(0), LayerKeys::PAIR_SEPARATE));
		CHECK(instance->undo());
		CHECK(animated(other, "origin"));
	}

	// Default TCB preferences reach the waypoints made by Add Keyframe
	synfigapp::Main::settings().set_value("pref.default_tcb_tension", 0.5);
	synfigapp::Main::settings().set_value("pref.default_tcb_temporal", 0.25);
	CHECK(LayerKeys::key_all(ci, { circle }, frame(30)));
	bool found = false;
	for (const Waypoint& w : node->waypoint_list())
		if (w.get_time().is_equal(frame(30))) {
			found = true;
			CHECK(std::fabs(w.get_tension() - 0.5) < 1e-9);
			CHECK(std::fabs(w.get_temporal_tension() - 0.25) < 1e-9);
		}
	CHECK(found);
	synfigapp::Main::settings().set_value("pref.default_tcb_tension", 0.0);
	synfigapp::Main::settings().set_value("pref.default_tcb_temporal", 0.0);

	std::cout << "OK" << std::endl;
	return 0;
}
