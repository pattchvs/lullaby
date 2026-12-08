/* === L U L L A B Y ======================================================= */
/*!	\file test/app_valuegraph.cpp
**	\brief Unit tests for T2.6 ValueNode Graph Model, DAG layout (50+ links),
**	       path highlighting, and undoable connect/disconnect/convert actions.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**
**	This file is part of Lullaby (derived from Synfig Studio).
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
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/layer.h>
#include <synfig/valuenodes/valuenode_add.h>
#include <synfig/valuenodes/valuenode_const.h>
#include <synfig/valuenodes/valuenode_scale.h>
#include <synfig/vector.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/valuegraphmodel.h>

using namespace synfig;
using namespace synfigapp;

static int g_failures = 0;

#define CHECK(cond, msg) do { \
	if (!(cond)) { \
		std::cerr << "FAIL [" << __LINE__ << "]: " << (msg) << std::endl; \
		++g_failures; \
	} \
} while (0)

static bool has_converter(const std::vector<ConverterChoice>& list, const std::string& name)
{
	for (size_t i = 0; i < list.size(); ++i)
		if (list[i].name == name)
			return true;
	return false;
}

static void test_converter_discovery()
{
	const std::vector<ConverterChoice> real_convs = ValueGraphModel::list_compatible_converters(type_real);
	CHECK(has_converter(real_convs, "add"), "real supports 'add' converter");
	CHECK(has_converter(real_convs, "scale"), "real supports 'scale' converter");
	CHECK(has_converter(real_convs, "linear"), "real supports 'linear' converter");

	const std::vector<ConverterChoice> vec_convs = ValueGraphModel::list_compatible_converters(type_vector);
	CHECK(has_converter(vec_convs, "composite"), "vector supports 'composite' converter");
	CHECK(has_converter(vec_convs, "add"), "vector supports 'add' converter");
}

static void test_live_wiring_convert_disconnect_undo_and_highlight()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->set_id("ValueGraphTest");
	canvas->rend_desc().set_frame_rate(24.0f);

	Layer::Handle arm = Layer::create("circle");
	Layer::Handle hand = Layer::create("circle");
	CHECK(bool(arm) && bool(hand), "circle layers created");
	if (!arm || !hand) return;

	arm->set_description("Arm");
	arm->set_param("radius", Real(2.0));
	hand->set_description("Hand");
	hand->set_param("radius", Real(1.0));
	canvas->push_back(arm);
	canvas->push_back(hand);

	etl::handle<Instance> instance = Instance::create(canvas, nullptr);
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	CHECK(bool(ci), "CanvasInterface created");

	// 1. Convert Arm.radius to 'scale' via ValueGraphModel::convert
	const ValueDesc arm_radius(arm, "radius");
	CHECK(ValueGraphModel::convert(ci, arm_radius, "scale", Time(0.0)), "convert Arm.radius to scale");

	LinkableValueNode::Handle arm_scale = LinkableValueNode::Handle::cast_dynamic(
		arm->dynamic_param_list().at("radius"));
	CHECK(bool(arm_scale) && arm_scale->get_name() == "scale", "Arm.radius is now ValueNode_Scale");

	// 2. Convert Arm.radius -> link (index 0) to 'add' to create a 2-stage converter chain
	const ValueDesc scale_link(arm_scale, 0);
	CHECK(ValueGraphModel::convert(ci, scale_link, "add", Time(0.0)), "convert scale.link to add");
	LinkableValueNode::Handle arm_add = LinkableValueNode::Handle::cast_dynamic(arm_scale->get_link(0));
	CHECK(bool(arm_add) && arm_add->get_name() == "add", "scale.link is now ValueNode_Add");

	// 3. Export a shared control ValueNode and wire it into BOTH arm_add.lhs AND Hand.radius
	const ValueDesc add_lhs(arm_add, 0);
	CHECK(ValueGraphModel::export_value(ci, add_lhs, "master_ctrl"), "export master_ctrl");

	ValueNode::Handle master_vn = canvas->find_value_node("master_ctrl", false);
	CHECK(bool(master_vn) && master_vn->is_exported(), "master_ctrl found in canvas library");

	const ValueDesc hand_radius(hand, "radius");
	CHECK(ValueGraphModel::can_connect(master_vn, hand_radius), "master_ctrl compatible with Hand.radius");
	CHECK(ValueGraphModel::connect(ci, hand_radius, master_vn), "connect master_ctrl -> Hand.radius");
	CHECK(hand->dynamic_param_list().count("radius") == 1
	   && hand->dynamic_param_list().at("radius") == master_vn,
	   "Hand.radius is directly driven by master_ctrl");

	// 4. Cycle detection: connecting arm_scale into its own child arm_add must be rejected!
	CHECK(!ValueGraphModel::can_connect(arm_scale, ValueDesc(arm_add, 1)),
		"cycle connection arm_scale -> arm_add.rhs rejected");
	CHECK(!ValueGraphModel::connect(ci, ValueDesc(arm_add, 1), arm_scale),
		"connect() refuses cyclic wire");

	// Also add an unrelated exported value driving Arm.origin to verify selective highlighting
	const ValueDesc arm_origin(arm, "origin");
	CHECK(ValueGraphModel::export_value(ci, arm_origin, "unrelated_pos"), "export unrelated_pos");

	// 5. Build graph and verify shared node + exact path highlighting to Arm.radius
	ValueGraphModel model;
	std::vector<Layer::Handle> layers;
	layers.push_back(arm);
	layers.push_back(hand);
	model.build(canvas, layers, arm_radius, Time(0.0), ValueGraphModel::SCOPE_SELECTED_LAYERS, false, true);

	CHECK(model.has_highlight(), "highlight active for Arm.radius");
	CHECK(model.verify_no_overlaps(), "no node overlaps in live scene graph");

	const int master_nid = model.find_node_by_valuenode(master_vn);
	const int scale_nid  = model.find_node_by_valuenode(arm_scale);
	const int add_nid    = model.find_node_by_valuenode(arm_add);
	ValueNode::Handle unrelated_vn = canvas->find_value_node("unrelated_pos", false);
	const int unrelated_nid = model.find_node_by_valuenode(unrelated_vn);

	CHECK(master_nid >= 0 && scale_nid >= 0 && add_nid >= 0 && unrelated_nid >= 0,
		"all ValueNodes present in graph");
	CHECK(model.find_node(master_nid)->on_highlighted_path, "master_ctrl highlighted on Arm.radius path");
	CHECK(model.find_node(scale_nid)->on_highlighted_path, "arm_scale highlighted on Arm.radius path");
	CHECK(model.find_node(add_nid)->on_highlighted_path, "arm_add highlighted on Arm.radius path");
	CHECK(!model.find_node(unrelated_nid)->on_highlighted_path, "unrelated_pos NOT highlighted on Arm.radius path");

	// Count outgoing edges from master_ctrl: must be 2 (one to arm_add, one to Hand.radius)
	int master_out = 0;
	for (size_t i = 0; i < model.edges().size(); ++i)
		if (model.edges()[i].src_node_id == master_nid)
			++master_out;
	CHECK(master_out == 2, "shared exported ValueNode has 2 outgoing wires from a single node");

	// 6. Disconnect Hand.radius and verify Undo restores the exact wire!
	CHECK(ValueGraphModel::disconnect(ci, hand_radius, Time(0.0)), "disconnect Hand.radius");
	CHECK(hand->dynamic_param_list().count("radius") == 0, "Hand.radius disconnected from scene");

	CHECK(instance->undo(), "Undo restores disconnected wire");
	CHECK(hand->dynamic_param_list().count("radius") == 1
	   && hand->dynamic_param_list().at("radius") == master_vn,
	   "Undo restored Hand.radius -> master_ctrl connection");
}

static void test_fifty_link_rig_readability()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->set_id("Rig50Links");
	canvas->rend_desc().set_frame_rate(24.0f);

	// Create 10 exported control ValueNodes
	std::vector<ValueNode::Handle> controls;
	for (int i = 0; i < 10; ++i) {
		ValueNode::Handle ctrl = ValueNode_Const::create(Real(1.0 + 0.1 * i));
		char id[32];
		std::snprintf(id, sizeof(id), "rig_ctrl_%02d", i);
		canvas->add_value_node(ctrl, id);
		controls.push_back(ctrl);
	}

	// Stage 1: 15 Scale converters driven by controls (30 links: link + scalar)
	std::vector<LinkableValueNode::Handle> stage1;
	for (int i = 0; i < 15; ++i) {
		LinkableValueNode::Handle sc = ValueNode_Scale::create(Real(1.0));
		sc->set_link("link", controls[i % 10]);
		sc->set_link("scalar", controls[(i + 3) % 10]);
		stage1.push_back(sc);
	}

	// Stage 2: 10 Add converters combining pairs of Stage 1 converters (20 links)
	std::vector<LinkableValueNode::Handle> stage2;
	for (int i = 0; i < 10; ++i) {
		LinkableValueNode::Handle add = ValueNode_Add::create(Real(1.0));
		add->set_link("lhs", stage1[i % 15]);
		add->set_link("rhs", stage1[(i + 5) % 15]);
		stage2.push_back(add);
	}

	// Stage 3: 10 Layers consuming Stage 2 converters + controls (20 links -> 70 total links!)
	std::vector<Layer::Handle> layers;
	for (int i = 0; i < 10; ++i) {
		Layer::Handle layer = Layer::create("circle");
		char desc[32];
		std::snprintf(desc, sizeof(desc), "BonePart_%02d", i);
		layer->set_description(desc);
		layer->connect_dynamic_param("radius", ValueNode::Handle(stage2[i]));
		layer->connect_dynamic_param("feather", controls[i]);
		canvas->push_back(layer);
		layers.push_back(layer);
	}

	ValueGraphModel model;
	model.build(
		canvas,
		layers,
		ValueDesc(layers[0], "radius"),
		Time(0.0),
		ValueGraphModel::SCOPE_WHOLE_CANVAS,
		false,
		true );

	std::cout << "50+ link rig graph: " << model.nodes().size()
	          << " nodes, " << model.edges().size() << " links" << std::endl;

	CHECK(model.edges().size() >= 50, "rig graph contains at least 50 links");
	CHECK(model.nodes().size() == 45, "10 controls + 15 stage1 + 10 stage2 + 10 layers = 45 nodes");
	CHECK(model.verify_no_overlaps(), "50+ link rig layout has ZERO overlapping nodes");

	// Verify strict left-to-right flow (src.x < dst.x) for every single wire
	bool all_left_to_right = true;
	for (size_t i = 0; i < model.edges().size(); ++i) {
		const ValueGraphNode* src = model.find_node(model.edges()[i].src_node_id);
		const ValueGraphNode* dst = model.find_node(model.edges()[i].dst_node_id);
		if (!src || !dst || !(src->x + src->width < dst->x)) {
			all_left_to_right = false;
			break;
		}
	}
	CHECK(all_left_to_right, "all 70 wires flow cleanly left-to-right with gap between columns");

	// Verify highlighted path isolates BonePart_00.radius lineage without highlighting unrelated layers
	CHECK(model.has_highlight(), "BonePart_00.radius path highlighted");
	int highlighted_nodes = 0;
	for (size_t i = 0; i < model.nodes().size(); ++i)
		if (model.nodes()[i].on_highlighted_path)
			++highlighted_nodes;
	CHECK(highlighted_nodes >= 4 && highlighted_nodes < 15,
		"path highlight isolates target lineage instead of lighting up entire rig");

	// Verify manual drag + reset_layout restores overlap-free layout
	model.set_node_position(0, 999.0, 999.0);
	CHECK(std::fabs(model.nodes()[0].x - 999.0) < 1e-6, "manual drag updates position");
	model.reset_layout();
	CHECK(model.verify_no_overlaps(), "reset_layout restores overlap-free layout");
}

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfigapp::Main main_app(root_path);

	test_converter_discovery();
	test_live_wiring_convert_disconnect_undo_and_highlight();
	test_fifty_link_rig_readability();

	if (g_failures == 0) {
		std::cout << "ALL T2.6 Value Graph tests passed!" << std::endl;
		return 0;
	}
	std::cerr << g_failures << " test(s) FAILED." << std::endl;
	return 1;
}
