/* === L U L L A B Y ======================================================= */
/*!	\file test/app_breakdown.cpp
**	\brief Tests for synfigapp::Breakdown (T8.3 live Breakdown Assistant engine).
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

#include <synfig/angle.h>
#include <synfig/canvas.h>
#include <synfig/color.h>
#include <synfig/filesystem_path.h>
#include <synfig/layer.h>
#include <synfig/transformation.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_composite.h>

#include <synfigapp/action.h>
#include <synfigapp/breakdown.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/selectionmanager.h>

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

bool approx(double a, double b, double eps = 1e-4)
{
	return std::fabs(a - b) <= eps;
}

class StubSelectionManager : public SelectionManager
{
public:
	LayerList selected_layers;
	int get_selected_layer_count() const override { return int(selected_layers.size()); }
	LayerList get_selected_layers() const override { return selected_layers; }
	Layer::Handle get_selected_layer() const override { return selected_layers.empty() ? Layer::Handle() : selected_layers.front(); }
	void set_selected_layers(const LayerList& l) override { selected_layers = l; }
	void set_selected_layer(const Layer::Handle& l) override { selected_layers.clear(); if (l) selected_layers.push_back(l); }
	void clear_selected_layers() override { selected_layers.clear(); }
	ChildrenList get_selected_children() const override { return {}; }
	int get_selected_children_count() const override { return 0; }
	ChildrenList::value_type get_selected_child() const override { return ChildrenList::value_type(); }
	void set_selected_children(const ChildrenList&) override {}
	void set_selected_child(const ChildrenList::value_type&) override {}
	void clear_selected_children() override {}
	LayerParamList get_selected_layer_parameters() const override { return {}; }
	int get_selected_layer_parameter_count() const override { return 0; }
	LayerParam get_selected_layer_parameter() const override { return LayerParam(); }
	void set_selected_layer_parameters(const LayerParamList&) override {}
	void set_selected_layer_param(const LayerParam&) override {}
	void clear_selected_layer_parameters() override {}
};

} // anonymous namespace

int main(int argc, char** argv)
{
#ifdef _WIN32
	const std::string rootpath = synfig::filesystem::Path::absolute_path(std::string(argc > 0 ? argv[0] : "") + "/../../");
#else
	const std::string rootpath = synfig::filesystem::Path::absolute_path(std::string(argc > 0 ? argv[0] : "") + "/../../../");
#endif
	synfigapp::Main app_main(rootpath);

	// 1. Unit-test value blending across types including overshoot & shortest-arc angle
	{
		ValueBase out;
		CHECK(Breakdown::blend_value(ValueBase(Real(1.0)), ValueBase(Real(5.0)), 50.0, out));
		CHECK(approx(out.get(Real()), 3.0));
		CHECK(Breakdown::blend_value(ValueBase(Real(1.0)), ValueBase(Real(5.0)), 125.0, out));
		CHECK(approx(out.get(Real()), 6.0));
		CHECK(Breakdown::blend_value(ValueBase(Real(1.0)), ValueBase(Real(5.0)), -25.0, out));
		CHECK(approx(out.get(Real()), 0.0));

		CHECK(Breakdown::blend_value(ValueBase(Vector(0.0, 0.0)), ValueBase(Vector(2.0, -4.0)), 75.0, out));
		CHECK(approx(out.get(Vector())[0], 1.5) && approx(out.get(Vector())[1], -3.0));

		// Shortest arc across 350 deg -> 10 deg (+20 deg delta): 50% = 360, 125% = 375
		CHECK(Breakdown::blend_value(ValueBase(Angle::deg(350.0)), ValueBase(Angle::deg(10.0)), 50.0, out));
		CHECK(approx(Angle::deg(out.get(Angle())).get(), 360.0));
		CHECK(Breakdown::blend_value(ValueBase(Angle::deg(350.0)), ValueBase(Angle::deg(10.0)), 125.0, out));
		CHECK(approx(Angle::deg(out.get(Angle())).get(), 375.0));

		// Color clamps cleanly on overshoot
		CHECK(Breakdown::blend_value(ValueBase(Color(0.2f, 0.4f, 0.6f, 1.0f)), ValueBase(Color(0.8f, 0.8f, 0.2f, 1.0f)), 150.0, out));
		CHECK(approx(out.get(Color()).get_r(), 1.0) && approx(out.get(Color()).get_b(), 0.0));

		// Transformation blends offset, shortest-arc angle, skew_angle, scale
		Transformation ta(Vector(0.0, 0.0), Angle::deg(350.0), Angle::deg(0.0), Vector(1.0, 1.0));
		Transformation tb(Vector(4.0, 2.0), Angle::deg(10.0), Angle::deg(20.0), Vector(3.0, 1.0));
		CHECK(Breakdown::blend_value(ValueBase(ta), ValueBase(tb), 25.0, out));
		const Transformation tr = out.get(Transformation());
		CHECK(approx(tr.offset[0], 1.0) && approx(tr.offset[1], 0.5));
		CHECK(approx(Angle::deg(tr.angle).get(), 355.0));
		CHECK(approx(Angle::deg(tr.skew_angle).get(), 5.0));
		CHECK(approx(tr.scale[0], 1.5) && approx(tr.scale[1], 1.0));
	}

	// 2. Live scene breakdown, repeated scrubbing at the same frame, overshoot, and single-step Undo/Redo
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_frame_rate(fps);
	canvas->rend_desc().set_time_start(frame(0));
	canvas->rend_desc().set_time_end(frame(48));

	Layer::Handle group_a = Layer::create("group");
	group_a->set_description("Arm-P");
	group_a->set_param("canvas", ValueBase(Canvas::create_inline(canvas)));
	canvas->push_back(group_a);

	Layer::Handle group_b = Layer::create("group");
	group_b->set_description("Hand-P");
	group_b->set_param("canvas", ValueBase(Canvas::create_inline(canvas)));
	canvas->push_back(group_b);

	etl::handle<Instance> instance = Instance::create(canvas, nullptr);
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	etl::handle<StubSelectionManager> sel(new StubSelectionManager());
	ci->set_selection_manager(sel);

	// Animate group_a transformation via Composite (how Synfig animates Peg/Group transforms: offset + angle)
	ValueNode_Composite::Handle comp_a = ValueNode_Composite::create(
		ValueBase(Transformation(Vector(0.0, 0.0), Angle::deg(0.0), Angle::deg(0.0), Vector(1.0, 1.0))) );
	ValueNode_Animated::Handle anim_off = ValueNode_Animated::create(ValueBase(Vector(0.0, 0.0)), frame(0));
	anim_off->new_waypoint(frame(24), ValueBase(Vector(10.0, 0.0)));
	ValueNode_Animated::Handle anim_ang = ValueNode_Animated::create(ValueBase(Angle::deg(0.0)), frame(0));
	anim_ang->new_waypoint(frame(24), ValueBase(Angle::deg(80.0)));
	comp_a->set_link("offset", ValueNode::LooseHandle(anim_off));
	comp_a->set_link("angle", ValueNode::LooseHandle(anim_ang));
	group_a->connect_dynamic_param("transformation", ValueNode::LooseHandle(comp_a));

	// Animate group_b amount at f=0 and f=24
	ValueNode_Animated::Handle anim_b = ValueNode_Animated::create(ValueBase(Real(0.0)), frame(0));
	anim_b->new_waypoint(frame(24), ValueBase(Real(1.0)));
	group_b->connect_dynamic_param("amount", ValueNode::LooseHandle(anim_b));

	// Selection modes: Timeline, Node, Auto
	sel->set_selected_layer(group_a);
	std::vector<Layer::Handle> node_sel = { group_b };

	const auto res_tl = Breakdown::resolve_layers(ci, BREAKDOWN_TIMELINE, node_sel);
	CHECK(res_tl.size() == 1 && res_tl[0] == group_a);
	const auto res_node = Breakdown::resolve_layers(ci, BREAKDOWN_NODE, node_sel);
	CHECK(res_node.size() == 1 && res_node[0] == group_b);
	const auto res_auto_node = Breakdown::resolve_layers(ci, BREAKDOWN_AUTO, node_sel);
	CHECK(res_auto_node.size() == 1 && res_auto_node[0] == group_b);
	const auto res_auto_tl = Breakdown::resolve_layers(ci, BREAKDOWN_AUTO, {});
	CHECK(res_auto_tl.size() == 1 && res_auto_tl[0] == group_a);

	// Frame 30 is outside [0, 24] -> 0 params ready; frame 12 -> 3 params (offset, angle, amount)
	CHECK(Breakdown::count_ready_params({ group_a, group_b }, frame(30)) == 0);
	CHECK(Breakdown::count_ready_params({ group_a, group_b }, frame(12)) == 3);

	// Apply 75% breakdown at frame 12 across both layers in ONE undo step
	const BreakdownResult r75 = Breakdown::apply(ci, { group_a, group_b }, frame(12), 75.0);
	CHECK(r75.updated_params == 3 && r75.affected_layers == 2);
	CHECK(approx((*anim_off)(frame(12)).get(Vector())[0], 7.5));
	CHECK(approx(Angle::deg((*anim_ang)(frame(12)).get(Angle())).get(), 60.0));
	CHECK(approx((*anim_b)(frame(12)).get(Real()), 0.75));

	// Repeated scrub at the SAME frame 12 to -25% anticipation & +125% overshoot must blend original f=0 and f=24!
	const BreakdownResult r_neg = Breakdown::apply(ci, { group_a, group_b }, frame(12), -25.0);
	CHECK(r_neg.updated_params == 3);
	CHECK(approx((*anim_off)(frame(12)).get(Vector())[0], -2.5));
	CHECK(approx(Angle::deg((*anim_ang)(frame(12)).get(Angle())).get(), -20.0));

	const BreakdownResult r_over = Breakdown::apply(ci, { group_a, group_b }, frame(12), 125.0);
	CHECK(r_over.updated_params == 3);
	CHECK(approx((*anim_off)(frame(12)).get(Vector())[0], 12.5));
	CHECK(approx(Angle::deg((*anim_ang)(frame(12)).get(Angle())).get(), 100.0));
	CHECK(anim_off->waypoint_list().size() == 3); // still only f=0, f=12, f=24!

	// Single Ctrl+Z reverts +125% back to -25%, another to 75%, another removes f=12!
	CHECK(instance->undo());
	CHECK(approx((*anim_off)(frame(12)).get(Vector())[0], -2.5));
	CHECK(instance->undo());
	CHECK(approx((*anim_off)(frame(12)).get(Vector())[0], 7.5));
	CHECK(instance->undo());
	CHECK(anim_off->waypoint_list().size() == 2);
	CHECK(anim_ang->waypoint_list().size() == 2);
	CHECK(anim_b->waypoint_list().size() == 2);

	std::cout << "ALL T8.3 Breakdown Assistant tests passed!" << std::endl;
	return 0;
}
