/* === L U L L A B Y ======================================================= */
/*!	\file test/app_animatelock.cpp
**	\brief Tests for the Node View's Animate Using Animation Tools (Harmony's animate lock) and Local clones.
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

#include <algorithm>
#include <iostream>

#include <synfig/canvas.h>
#include <synfig/filesystem_path.h>
#include <synfig/layer.h>
#include <synfig/layers/layer_switch.h>
#include <synfig/transformation.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_composite.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/layerkeys.h>
#include <synfigapp/main.h>
#include <synfigapp/nodeviewmodel.h>
#include <synfigapp/value_desc.h>
#include <synfigapp/xsheetmodel.h>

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

Time frame(int f) { return Time(f) / 24.0; }

size_t
key_count(const Layer::Handle& layer)
{
	size_t n = 0;
	for (const ValueDesc& v : LayerKeys::animated_values(layer))
		if (auto a = ValueNode_Animated::Handle::cast_dynamic(v.get_value_node()))
			n += a->waypoint_list().size();
	return n;
}

Vector
offset_at(const Layer::Handle& layer, int f)
{
	ValueDesc desc(layer, "transformation");
	return desc.get_value(frame(f)).get(Transformation()).offset;
}

} // END of anonymous namespace

int main(int, char** argv)
{
#ifdef _WIN32
	const String root = filesystem::Path::absolute_path(String(argv[0]) + "/../../");
#else
	const String root = filesystem::Path::absolute_path(String(argv[0]) + "/../../../");
#endif
	synfigapp::Main synfig_main(root);

	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_frame_rate(24.0);
	canvas->rend_desc().set_time_end(Time(2.0));
	auto instance = Instance::create(canvas, nullptr);
	auto ci = instance->find_canvas_interface(canvas);
	CHECK(ci);
	NodeViewModel model;
	model.set_canvas_interface(ci);
	CHECK(model.create_node_graph_layer("LockGraph"));

	const String socket = model.add_node("peg", "Socket", 0, -100);
	const String arm = model.add_node("peg", "Arm", 100, -100);
	const Layer::Handle socket_layer = model.find_layer_for_node(socket);
	const Layer::Handle arm_layer = model.find_layer_for_node(arm);
	CHECK(socket_layer && arm_layer);

	// On by default
	CHECK(model.animates_with_tools(socket));
	CHECK(NodeViewModel::layer_animates_with_tools(socket_layer));

	CHECK(model.set_animate_with_tools({ socket }, false));
	CHECK(!model.animates_with_tools(socket));
	CHECK(model.animates_with_tools(arm));
	CHECK(!NodeViewModel::layer_animates_with_tools(socket_layer));
	CHECK(NodeViewModel::layer_animates_with_tools(arm_layer));
	// Again: nothing changes
	CHECK(!model.set_animate_with_tools({ socket }, false));
	// One undo step, kept in the graph
	CHECK(instance->undo());
	model.reload();
	CHECK(model.animates_with_tools(socket));
	CHECK(instance->redo());
	model.reload();
	CHECK(!model.animates_with_tools(socket));

	// Record Keyframes on: the arm gets a keyframe, the socket moves as a whole
	ci->set_mode(MODE_ANIMATE);
	Transformation moved;
	moved.offset = Vector(1.0, 0.0);
	CHECK(ci->change_value(ValueDesc(arm_layer, "transformation"), ValueBase(moved), false));
	CHECK(ci->change_value(ValueDesc(socket_layer, "transformation"), ValueBase(moved), false));
	CHECK(key_count(arm_layer) > 0);
	CHECK(key_count(socket_layer) == 0);
	CHECK((offset_at(socket_layer, 0) - Vector(1.0, 0.0)).mag() < 1e-9);
	CHECK((offset_at(socket_layer, 40) - Vector(1.0, 0.0)).mag() < 1e-9);

	// Turned on again, the animation tools key the socket
	CHECK(model.set_animate_with_tools({ socket }, true));
	CHECK(NodeViewModel::layer_animates_with_tools(socket_layer));
	moved.offset = Vector(0.0, 1.0);
	CHECK(ci->change_value(ValueDesc(socket_layer, "transformation"), ValueBase(moved), false));
	CHECK(key_count(socket_layer) > 0);

	// Clone: Drawings and Timing. Same drawings and timing, own position (Harmony's Local parameters)
	{
		ci->set_mode(MODE_NORMAL);
		const String head = model.add_drawing_node_ex("Head", false, true, false, 0.0, 200.0);
		CHECK(!head.empty());
		const std::vector<String> clones = model.clone_drawings_and_timing({ head });
		CHECK(clones.size() == 1);
		etl::handle<Layer_Switch> orig = etl::handle<Layer_Switch>::cast_dynamic(model.find_layer_for_node(head));
		etl::handle<Layer_Switch> copy = etl::handle<Layer_Switch>::cast_dynamic(model.find_layer_for_node(clones.front()));
		CHECK(orig && copy && orig != copy);
		CHECK(orig->get_sub_canvas() == copy->get_sub_canvas());
		XsheetModel xsheet(ci);
		xsheet.refresh();
		const int c_orig = xsheet.find_column(orig), c_copy = xsheet.find_column(copy);
		CHECK(c_orig >= 0 && c_copy >= 0);
		const std::vector<int> synced = xsheet.synced_columns(c_orig);
		CHECK(std::find(synced.begin(), synced.end(), c_copy) != synced.end());
		// A new drawing on the original shows in the copy at the same frame
		const String added = xsheet.add_drawing(c_orig, 10);
		CHECK(!added.empty());
		xsheet.refresh();
		CHECK(xsheet.cell_at(xsheet.find_column(copy), 10).drawing == added);
		// Moving the copy leaves the original where it is
		Transformation moved;
		moved.offset = Vector(2.0, 0.0);
		CHECK(ci->change_value(ValueDesc(Layer::Handle(copy), "transformation"), ValueBase(moved), false));
		CHECK((offset_at(copy, 0) - Vector(2.0, 0.0)).mag() < 1e-9);
		CHECK(offset_at(orig, 0).mag() < 1e-9);
	}

	std::cout << "test_app_animatelock: OK" << std::endl;
	return 0;
}
