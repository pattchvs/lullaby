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
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/transformation.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_composite.h>
#include <synfig/valuenodes/valuenode_composite.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/frames.h>
#include <synfigapp/layerkeys.h>
#include <synfigapp/nodeviewmodel.h>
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

	// In a Node Graph, a drawing with keys of its own gets a Retime node
	NodeViewModel model(ci);
	CHECK(model.create_node_graph_layer());
	const String drawing = model.add_node("drawing", "Arm", 0, 0);
	const String peg = model.add_node("peg", "", 0, 0, "", "", drawing);
	const Layer::Handle arm = model.find_layer_for_node(drawing), peg_layer = model.find_layer_for_node(peg);
	CHECK(arm && peg_layer && arm->get_canvas() == Layer_PasteCanvas::Handle::cast_dynamic(peg_layer)->get_sub_canvas());
	ValueNode_Animated::Handle fade = ValueNode_Animated::create(type_real);
	fade->new_waypoint(frame(0), ValueBase(Real(0)));
	fade->new_waypoint(frame(24), ValueBase(Real(1)));
	arm->connect_dynamic_param("amount", ValueNode::LooseHandle(fade));
	const size_t nodes = model.graph().nodes.size();

	const Layer::Handle timing = Retime::apply(ci, { arm }, 0, 20, 0, 40);
	CHECK(timing && timing->get_name() == "lullaby_node_params" && Retime::is_retimed(timing));
	CHECK(Retime::get_curve_param(timing) == "source_time" && Retime::get_curve_param(group) == "time_offset");
	CHECK(model.reload() && model.graph().nodes.size() == nodes + 1);
	const std::vector<LullabyGraphLink> image = model.graph().outgoing_links(drawing, "image");
	CHECK(image.size() == 1);
	const LullabyGraphNode* retime = model.graph().find_node(image.front().to);
	CHECK(retime && retime->type == "effect" && retime->effect_type == "retime" && !model.graph().outgoing_links(retime->id, "image").empty());
	CHECK((*animated(timing, "source_time"))(frame(10)).get(Time()).is_equal(frame(20)));
	// Again: the same node
	CHECK(Retime::apply(ci, { arm }, 0, 40, 0, 40) == timing);
	CHECK(instance->undo());

	// The frames that the curve asks for move with what comes into the node
	CHECK(Frames::insert(ci, 30, 5));
	CHECK(animated(timing, "source_time")->waypoint_list().back().get_value().get(Time()).is_equal(frame(45)));
	CHECK(animated(timing, "source_time")->waypoint_list().back().get_time().is_equal(frame(20)));
	CHECK(Frames::remove(ci, 30, 5));
	CHECK(animated(timing, "source_time")->waypoint_list().back().get_value().get(Time()).is_equal(frame(40)));
	CHECK(Frames::remove(ci, 38, 10));
	CHECK(animated(timing, "source_time")->waypoint_list().back().get_value().get(Time()).is_equal(frame(38)));
	CHECK(instance->undo() && instance->undo() && instance->undo());

	// A Peg gets one for its movement, between it and the drawing
	LinkableValueNode::Handle placement = ValueNode_Composite::create(peg_layer->get_param("transformation"));
	ValueNode_Animated::Handle path = ValueNode_Animated::create(type_vector);
	path->new_waypoint(frame(0), ValueBase(Vector(0, 0)));
	path->new_waypoint(frame(24), ValueBase(Vector(1, 0)));
	placement->set_link("offset", path);
	peg_layer->connect_dynamic_param("transformation", ValueNode::LooseHandle(placement));
	const Layer::Handle movement = Retime::apply(ci, { peg_layer }, 0, 20, 0, 40);
	CHECK(movement && movement != timing && model.reload());
	const std::vector<LullabyGraphLink> down = model.graph().outgoing_links(peg, "transform");
	CHECK(down.size() == 1 && model.graph().find_node(down.front().to)->type == "retime_transform");
	const std::vector<LullabyGraphLink> up = model.graph().incoming_links(drawing, "transform");
	CHECK(up.size() == 1 && up.front().from == down.front().to);
	CHECK(arm->get_canvas() == Layer_PasteCanvas::Handle::cast_dynamic(peg_layer)->get_sub_canvas());

	// Removing it gives the drawing back to the Peg; from the menu it starts with every frame in its place
	CHECK(model.remove_nodes({ down.front().to }));
	CHECK(model.graph().incoming_links(drawing, "transform").front().from == peg);
	const String plain = model.add_node_on_link("retime_transform", "", 0, 0, "", model.graph().incoming_links(drawing, "transform").front());
	CHECK(!plain.empty() && model.graph().incoming_links(plain, "transform").front().from == peg);
	const ValueNode_Animated::Handle curve = animated(model.find_layer_for_node(plain), "source_time");
	CHECK(curve && curve->waypoint_list().size() == 2 && (*curve)(frame(50)).get(Time()).is_equal(frame(50)));
	CHECK(model.can_connect(peg, plain, "transform") && !model.can_connect(plain, drawing, "image"));

	// Copies have their own curve
	const std::vector<String> copies = model.copy_items({ drawing, plain }, NodeViewModel::COPY_DUPLICATE);
	CHECK(copies.size() == 2);

	// A classic stack keeps no node parameters
	CHECK(model.flatten_node_graph_to_stack());
	CHECK(!arm->get_canvas()->empty());
	for (const Layer::Handle& layer : *arm->get_canvas())
		CHECK(layer->get_name() != "lullaby_node_params");

	std::cout << "OK" << std::endl;
	return 0;
}
