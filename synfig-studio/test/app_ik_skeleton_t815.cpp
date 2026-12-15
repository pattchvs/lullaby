/* === L U L L A B Y ======================================================= */
/*!	\file test/app_ik_skeleton_t815.cpp
**	\brief Tests for T8.15 IK & Skeleton (FABRIK long chain, IK Nail, Min/Max Angle
**	       constraints & Constraint Weight, Skeleton Bone properties, Skeleton Controller
**	       batch bindings, Edit Skeleton Rest-Pose, and walk-cycle pinned-feet acceptance).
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
#include <cstdio>
#include <iostream>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfig/filesystemnative.h>
#include <synfig/layer.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/layers/layer_skeleton.h>
#include <synfig/loadcanvas.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/surface.h>
#include <synfig/savecanvas.h>
#include <synfig/valuenode_registry.h>
#include <synfig/valuenodes/valuenode_bone.h>
#include <synfig/valuenodes/valuenode_const.h>
#include <synfig/valuenodes/valuenode_staticlist.h>

#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/nodeviewmodel.h>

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

std::vector<Color> render_canvas(const Canvas::Handle& canvas, int w = 96, int h = 96)
{
	RendDesc rd = canvas->rend_desc();
	rd.set_wh(w, h);
	rd.set_tl(Point(-4.0, 4.0));
	rd.set_br(Point(4.0, -4.0));
	canvas->rend_desc() = rd;
	canvas->set_time(Time(0));

	ContextParams cp;
	cp.render_excluded_contexts = false;
	rendering::Task::Handle task = canvas->build_rendering_task(cp);
	std::vector<Color> pixels(static_cast<size_t>(w) * h, Color(0, 0, 0, 0));
	if (!task)
		return pixels;

	Vector p0 = rd.get_tl();
	Vector p1 = rd.get_br();
	if (p0[0] > p1[0] || p0[1] > p1[1]) {
		Matrix m;
		if (p0[0] > p1[0]) { m.m00 = -1.0; m.m20 = p0[0] + p1[0]; std::swap(p0[0], p1[0]); }
		if (p0[1] > p1[1]) { m.m11 = -1.0; m.m21 = p0[1] + p1[1]; std::swap(p0[1], p1[1]); }
		rendering::TaskTransformationAffine::Handle tr(new rendering::TaskTransformationAffine());
		tr->transformation->matrix = m;
		tr->sub_task() = task;
		task = tr;
	}

	rendering::SurfaceResource::Handle surf = new rendering::SurfaceResource();
	surf->create(w, h);
	task->target_surface = surf;
	task->target_rect = RectInt(0, 0, w, h);
	task->source_rect = Rect(p0, p1);

	rendering::Renderer::Handle renderer = rendering::Renderer::get_renderer("software");
	if (renderer)
		renderer->run(rendering::Task::List(1, task));

	rendering::SurfaceResource::LockReadBase lock(surf);
	if (lock.convert(rendering::Surface::Token::Handle(), false, true))
		lock.get_surface()->get_pixels(&pixels[0]);
	return pixels;
}

Point centroid_alpha(const std::vector<Color>& s, int w, int h, Real& out_mass)
{
	double sx = 0.0, sy = 0.0, sw = 0.0;
	for (int y = 0; y < h; ++y) {
		for (int x = 0; x < w; ++x) {
			const float a = s[static_cast<size_t>(y) * w + x].get_a();
			if (a > 0.05f) {
				const double wx = -4.0 + (x + 0.5) * (8.0 / w);
				const double wy =  4.0 - (y + 0.5) * (8.0 / h);
				sx += wx * a;
				sy += wy * a;
				sw += a;
			}
		}
	}
	out_mass = Real(sw);
	if (sw <= 1e-6)
		return Point(0.0, 0.0);
	return Point(sx / sw, sy / sw);
}

void add_circle_to_drawing(NodeViewModel& model, const String& drw_id, const Color& color, Real radius = 0.45)
{
	Layer::Handle drw_layer = model.find_layer_for_node(drw_id);
	Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(drw_layer);
	if (!pc || !pc->get_sub_canvas() || pc->get_sub_canvas()->empty())
		return;
	Layer::Handle exp1 = *pc->get_sub_canvas()->begin();
	Layer_PasteCanvas::Handle exp_pc = Layer_PasteCanvas::Handle::cast_dynamic(exp1);
	if (!exp_pc || !exp_pc->get_sub_canvas())
		return;
	Canvas::Handle target_c = exp_pc->get_sub_canvas();
	for (const Layer::Handle& art : *target_c) {
		if (art && art->get_description() == "ColorArt") {
			if (Layer_PasteCanvas::Handle apc = Layer_PasteCanvas::Handle::cast_dynamic(art))
				if (apc->get_sub_canvas()) {
					target_c = apc->get_sub_canvas();
					break;
				}
		}
	}
	Layer::Handle circle = Layer::create("circle");
	circle->set_param("radius", ValueBase(radius));
	circle->set_param("color", ValueBase(color));
	circle->set_param("origin", ValueBase(Point(0.0, 0.0)));
	circle->set_param("feather", ValueBase(Real(0.0)));
	target_c->push_front(circle);
}

// 1. Walk-cycle acceptance test: character walks with pinned foot, knee NEVER bends backwards,
//    and Constraint Weight smoothly interpolates between free (0) and strict (1).
int test_walk_cycle_pinned_foot_and_constraint_weight()
{
	CHECK(ValueNodeRegistry::book().count("lullaby_ik2") == 1);

	Canvas::Handle canvas = Canvas::create();
	ValueNode_Bone::Handle hip = ValueNode_Bone::create(Bone("Hip", Point(0.0, 0.0), Angle::zero(), 0.2), canvas);
	ValueNode_Bone::Handle thigh = ValueNode_Bone::create(Bone("Thigh", Point(0.0, 0.0), Angle::deg(-80.0), 1.2), canvas);
	thigh->set_link("parent", ValueNode_Const::create(ValueNode_Bone::Handle(hip)));
	ValueNode_Bone::Handle shin = ValueNode_Bone::create(Bone("Shin", Point(1.2, 0.0), Angle::deg(30.0), 1.1), canvas);
	shin->set_link("parent", ValueNode_Const::create(ValueNode_Bone::Handle(thigh)));

	const Point pinned_foot(0.0, -2.0);
	ValueNode::Handle foot_target_vn = ValueNode_Const::create(pinned_foot);
	ValueNode::Handle cw_vn = ValueNode_Const::create(Real(1.0));
	ValueNode::Handle apply_c_vn = ValueNode_Const::create(true);

	LinkableValueNode::Handle ik_u = ValueNodeRegistry::create("lullaby_ik2", ValueBase(Angle::deg(-80.0)));
	LinkableValueNode::Handle ik_l = ValueNodeRegistry::create("lullaby_ik2", ValueBase(Angle::deg(30.0)));
	CHECK(ik_u && ik_l);

	for (int j = 0; j < 2; ++j) {
		LinkableValueNode::Handle ik = (j == 0) ? ik_u : ik_l;
		CHECK(ik->set_link("origin", thigh->get_link("origin")));
		CHECK(ik->set_link("target", foot_target_vn));
		CHECK(ik->set_link("length1", ValueNode_Const::create(Real(1.2))));
		CHECK(ik->set_link("length2", ValueNode_Const::create(Real(1.1))));
		CHECK(ik->set_link("bend_positive", ValueNode_Const::create(true)));
		CHECK(ik->set_link("joint", ValueNode_Const::create(j)));
		CHECK(ik->set_link("parent_bone", thigh->get_link("parent")));
		CHECK(ik->set_link("apply_constraints", apply_c_vn));
		CHECK(ik->set_link("min_angle_lower", ValueNode_Const::create(Angle::deg(5.0))));
		CHECK(ik->set_link("max_angle_lower", ValueNode_Const::create(Angle::deg(145.0))));
		CHECK(ik->set_link("constraint_weight", cw_vn));
	}
	thigh->set_link("angle", ik_u);
	shin->set_link("angle", ik_l);

	// Walk hip across 24 steps: foot stays nailed at (0, -2) when reachable, knee NEVER bends backwards!
	auto hip_origin_vn = ValueNode_Const::Handle::cast_dynamic(hip->get_link("origin"));
	CHECK(hip_origin_vn);
	for (int step = 0; step < 24; ++step) {
		const Real u = Real(step) / Real(23);
		const Real hx = -0.8 + u * 1.6;
		const Real hy = 0.05 + 0.15 * std::sin(u * 3.14159265358979323846);
		hip_origin_vn->set_value(ValueBase(Point(hx, hy)));

		const Angle knee = (*shin->get_link("angle"))(Time(0)).get(Angle());
		const Real knee_deg = Angle::deg(knee).get();
		CHECK(knee_deg >= 5.0 - 1e-3);
		CHECK(knee_deg <= 145.0 + 1e-3);

		const Point foot_tip = (*shin)(Time(0)).get(Bone()).get_shape().p1;
		const Real hip_to_foot = (pinned_foot - Point(hx, hy)).mag();
		// When comfortably inside reach (and not hitting the 5° minimum bend clamp), foot is locked to ground!
		if (hip_to_foot < 2.25) {
			CHECK((foot_tip - pinned_foot).mag() < 1e-3);
		}
	}

	// Constraint Weight test: pull target to force hyperextension (d = 2.5 > 2.3 -> raw lower = 0°, clamped = 5°)
	hip_origin_vn->set_value(ValueBase(Point(0.0, 0.5)));
	auto cw_const = ValueNode_Const::Handle::cast_dynamic(cw_vn);
	CHECK(cw_const);

	cw_const->set_value(ValueBase(Real(0.0)));
	const Real deg_free = Angle::deg((*ik_l)(Time(0)).get(Angle())).get();
	CHECK(std::fabs(deg_free) < 1e-3);

	cw_const->set_value(ValueBase(Real(0.5)));
	const Real deg_half = Angle::deg((*ik_l)(Time(0)).get(Angle())).get();
	CHECK(std::fabs(deg_half - 2.5) < 0.05);

	cw_const->set_value(ValueBase(Real(1.0)));
	const Real deg_hard = Angle::deg((*ik_l)(Time(0)).get(Angle())).get();
	CHECK(std::fabs(deg_hard - 5.0) < 1e-3);

	return 0;
}

// 2. Long-chain FABRIK (4 bones via ValueDescCreateIK) + Min/Max Angle Constraints + Undo + Synfig fallback
int test_fabrik_long_chain_and_synfig_fallback()
{
	CHECK(ValueNodeRegistry::book().count("lullaby_ik_fabrik") == 1);

	Canvas::Handle canvas = Canvas::create();
	canvas->set_id("FabrikCanvas");
	auto instance = Instance::create(canvas, nullptr);
	auto ci = instance->find_canvas_interface(canvas);
	CHECK(ci);

	Layer::Handle skel = Layer::create("skeleton");
	CHECK(skel);
	canvas->push_back(skel);

	ValueNode_Bone::Handle b0 = ValueNode_Bone::create(Bone("Spine0", Point(0.0, 0.0), Angle::deg(10.0), 1.0), canvas);
	ValueNode_Bone::Handle b1 = ValueNode_Bone::create(Bone("Spine1", Point(1.0, 0.0), Angle::deg(15.0), 1.0), canvas);
	ValueNode_Bone::Handle b2 = ValueNode_Bone::create(Bone("Spine2", Point(1.0, 0.0), Angle::deg(15.0), 1.0), canvas);
	ValueNode_Bone::Handle b3 = ValueNode_Bone::create(Bone("Spine3", Point(1.0, 0.0), Angle::deg(15.0), 1.0), canvas);
	b1->set_link("parent", ValueNode_Const::create(ValueNode_Bone::Handle(b0)));
	b2->set_link("parent", ValueNode_Const::create(ValueNode_Bone::Handle(b1)));
	b3->set_link("parent", ValueNode_Const::create(ValueNode_Bone::Handle(b2)));

	ValueNode_StaticList::Handle blist = ValueNode_StaticList::create_on_canvas(type_bone_object, canvas);
	blist->add(b0); blist->add(b1); blist->add(b2); blist->add(b3);
	skel->connect_dynamic_param("bones", ValueNode::Handle(blist));

	const Point initial_tip = (*b3)(Time(0)).get(Bone()).get_shape().p1;

	Action::ParamList params;
	params.add("canvas", canvas);
	params.add("canvas_interface", ci);
	params.add("value_desc", ValueDesc(b3, b3->get_link_index_from_name("origin")));
	params.add("selected_value_desc", ValueDesc(b2, b2->get_link_index_from_name("origin")));
	params.add("selected_value_desc", ValueDesc(b1, b1->get_link_index_from_name("origin")));
	params.add("selected_value_desc", ValueDesc(b0, b0->get_link_index_from_name("origin")));
	params.add("time", Time(0));
	params.add("apply_constraints", true);
	params.add("constraint_weight", Real(1.0));
	params.add("min_angles", String("-180;0;0;0"));
	params.add("max_angles", String("180;90;90;90"));

	CHECK(Action::book().at("ValueDescCreateIK").is_candidate(params));
	Action::Handle act = Action::create("ValueDescCreateIK");
	act->set_param_list(params);
	CHECK(act->is_ready());
	CHECK(instance->perform_action(act));

	CHECK(b0->get_link("angle")->get_name() == "lullaby_ik_fabrik");
	CHECK(b1->get_link("angle")->get_name() == "lullaby_ik_fabrik");
	CHECK(b2->get_link("angle")->get_name() == "lullaby_ik_fabrik");
	CHECK(b3->get_link("angle")->get_name() == "lullaby_ik_fabrik");

	// Move IK target across reachable arc: tip reaches target AND every interior joint respects [0°, 90°]!
	Layer::Handle target_layer = canvas->front();
	auto target_vn = ValueNode_Const::Handle::cast_dynamic(target_layer->dynamic_param_list().at("origin"));
	CHECK(target_vn);
	const Point new_target(1.8, 2.2);
	target_vn->set_value(ValueBase(new_target));

	const Point solved_tip = (*b3)(Time(0)).get(Bone()).get_shape().p1;
	CHECK((solved_tip - new_target).mag() < 1e-2);
	for (ValueNode_Bone::Handle b : {b1, b2, b3}) {
		const Real deg = Angle::deg((*b->get_link("angle"))(Time(0)).get(Angle())).get();
		CHECK(deg >= -1e-2 && deg <= 90.0 + 1e-2);
	}

	// Save & reload with simulated official Synfig fallback (lullaby_ik_fabrik removed)
	const String tmp_file = "lullaby_ik_fabrik_t815_test.sif";
	CHECK(save_canvas(FileSystemNative::instance()->get_identifier(tmp_file), canvas));
	{
		auto& book = ValueNodeRegistry::book();
		auto it = book.find("lullaby_ik_fabrik");
		CHECK(it != book.end());
		ValueNodeRegistry::BookEntry saved = it->second;
		book.erase(it);

		String errors, warnings;
		Canvas::Handle compat = open_canvas_as(FileSystemNative::instance()->get_identifier(tmp_file), tmp_file, errors, warnings);
		book.emplace("lullaby_ik_fabrik", saved);

		CHECK(compat);
		CHECK(errors.empty());
		ValueNode_Bone::LooseHandle c3 = ValueNode_Bone::find("Spine3", compat);
		CHECK(c3);
		const Point compat_tip = (*c3)(Time(0)).get(Bone()).get_shape().p1;
		CHECK((compat_tip - solved_tip).mag() < 1e-2);
	}
	std::remove(tmp_file.c_str());

	// Single Undo restores all 4 bones & removes target layer
	CHECK(instance->undo());
	CHECK(canvas->size() == 1);
	CHECK(b0->get_link("angle")->get_name() == "constant");
	CHECK(b3->get_link("angle")->get_name() == "constant");
	const Point undone_tip = (*b3)(Time(0)).get(Bone()).get_shape().p1;
	CHECK((undone_tip - initial_tip).mag() < 1e-4);

	return 0;
}

// 3. IK Nail ("lullaby_ik_nail") pins any child piece in world space while parent moves & rotates
int test_ik_nail_valuenode()
{
	CHECK(ValueNodeRegistry::book().count("lullaby_ik_nail") == 1);

	Canvas::Handle canvas = Canvas::create();
	ValueNode_Bone::Handle torso = ValueNode_Bone::create(Bone("Torso", Point(0.0, 0.0), Angle::deg(0.0), 1.5), canvas);
	ValueNode_Bone::Handle prop = ValueNode_Bone::create(Bone("Prop", Point(1.5, 0.0), Angle::deg(0.0), 0.5), canvas);
	prop->set_link("parent", ValueNode_Const::create(ValueNode_Bone::Handle(torso)));

	const Point pin_world(2.5, -1.0);
	LinkableValueNode::Handle nail = ValueNodeRegistry::create("lullaby_ik_nail", ValueBase(Vector(1.5, 0.0)));
	CHECK(nail);
	CHECK(nail->set_link("free_position", ValueNode_Const::create(Vector(1.5, 0.0))));
	CHECK(nail->set_link("nail_position", ValueNode_Const::create(Vector(pin_world))));
	CHECK(nail->set_link("nailed", ValueNode_Const::create(true)));
	CHECK(nail->set_link("nail_weight", ValueNode_Const::create(Real(1.0))));
	CHECK(nail->set_link("parent_bone", prop->get_link("parent")));
	prop->set_link("origin", nail);

	// Move and rotate Torso across 5 very different poses: nailed Prop MUST stay at pin_world!
	auto torso_o = ValueNode_Const::Handle::cast_dynamic(torso->get_link("origin"));
	auto torso_a = ValueNode_Const::Handle::cast_dynamic(torso->get_link("angle"));
	const Point origins[5] = { Point(0,0), Point(1.2, 0.8), Point(-1.5, 2.0), Point(0.4, -1.7), Point(3.0, 1.0) };
	const Real angles[5] = { 0.0, 35.0, -55.0, 110.0, -140.0 };
	for (int i = 0; i < 5; ++i) {
		torso_o->set_value(ValueBase(origins[i]));
		torso_a->set_value(ValueBase(Angle::deg(angles[i])));
		const Point prop_world = (*prop)(Time(0)).get(Bone()).get_shape().p0;
		CHECK((prop_world - pin_world).mag() < 1e-3);
	}

	// Un-nail: returns to moving with parent
	CHECK(nail->set_link("nailed", ValueNode_Const::create(false)));
	const Point unnailed_world = (*prop)(Time(0)).get(Bone()).get_shape().p0;
	CHECK((unnailed_world - pin_world).mag() > 0.5);

	return 0;
}

// 4. Node View T8.15: Skeleton Bone (Local Skew, Chain to Parent, Rest-Pose), IK Nail node,
//    and Skeleton Controller batch Bind / Update / Delete bindings!
int test_nodeview_skeleton_controller_bone_and_nail()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->set_id("T815NodeView");
	auto instance = Instance::create(canvas, nullptr);
	auto ci = instance->find_canvas_interface(canvas);
	CHECK(ci);

	// Add a Skeleton layer with Thigh and Shin bones
	Layer::Handle skel = Layer::create("skeleton");
	skel->set_description("CharSkeleton");
	canvas->push_back(skel);
	ValueNode_Bone::Handle thigh = ValueNode_Bone::create(Bone("Thigh", Point(-1.5, 0.5), Angle::deg(0.0), 1.5), canvas);
	ValueNode_Bone::Handle shin = ValueNode_Bone::create(Bone("Shin", Point(1.5, 0.0), Angle::deg(0.0), 1.2), canvas);
	shin->set_link("parent", ValueNode_Const::create(ValueNode_Bone::Handle(thigh)));
	ValueNode_StaticList::Handle blist = ValueNode_StaticList::create_on_canvas(type_bone_object, canvas);
	blist->add(thigh);
	blist->add(shin);
	skel->connect_dynamic_param("bones", ValueNode::Handle(blist));

	NodeViewModel model;
	model.set_canvas_interface(ci);
	CHECK(model.create_node_graph_layer("T815Graph"));

	const String id_a = model.add_node("drawing", "LegUpper", -80.0, 0.0);
	const String id_b = model.add_node("drawing", "LegLower",  80.0, 0.0);
	CHECK(!id_a.empty() && !id_b.empty());
	add_circle_to_drawing(model, id_a, Color(1.0f, 0.2f, 0.2f, 1.0f));
	add_circle_to_drawing(model, id_b, Color(0.2f, 0.8f, 0.2f, 1.0f));
	Layer::Handle drw_a = model.find_layer_for_node(id_a);
	Layer::Handle drw_b = model.find_layer_for_node(id_b);
	CHECK(drw_a && drw_b);

	// Verify T8.15 nodes exist in Node Library catalog
	bool has_ctrl = false, has_sbone = false, has_nail = false;
	const auto cat = NodeViewModel::node_catalog();
	for (size_t i = 0; i < cat.size(); ++i) {
		if (cat[i].type == "skeleton_controller") has_ctrl = true;
		if (cat[i].type == "skeleton_bone") has_sbone = true;
		if (cat[i].type == "ik_nail") has_nail = true;
	}
	CHECK(has_ctrl && has_sbone && has_nail);

	// 4a. Skeleton Controller batch Bind -> Update -> Delete
	const String ctrl_id = model.add_skeleton_controller("CharSkeleton", 0.0, -160.0);
	CHECK(!ctrl_id.empty());
	std::vector<std::pair<String, String>> batch;
	batch.push_back(std::make_pair(id_a, "Thigh"));
	batch.push_back(std::make_pair(id_b, "Shin"));
	CHECK(model.bind_nodes_to_skeleton(ctrl_id, batch));
	auto bmap = model.get_skeleton_bindings(ctrl_id);
	CHECK(bmap.size() == 2);
	CHECK(bmap[id_a] == "Thigh");
	CHECK(bmap[id_b] == "Shin");

	// Render: LegUpper should sit at Thigh (-1.5, 0.5) and LegLower at Shin tip (0.0, 0.5) -> midpoint ~ (-0.75, 0.5)!
	{
		Real mass = 0.0;
		const Point c = centroid_alpha(render_canvas(canvas, 96, 96), 96, 96, mass);
		CHECK(mass > 10.0);
		CHECK(std::fabs(c[0] - (-0.75)) < 0.25);
		CHECK(std::fabs(c[1] - 0.5) < 0.25);
	}

	// Update binding: rebind LegLower -> Thigh, then Delete LegLower binding
	std::vector<std::pair<String, String>> upd(1, std::make_pair(id_b, "Thigh"));
	CHECK(model.update_skeleton_bindings(ctrl_id, upd));
	CHECK(model.get_skeleton_bindings(ctrl_id)[id_b] == "Thigh");

	std::vector<String> del(1, id_b);
	CHECK(model.delete_skeleton_bindings(ctrl_id, del));
	bmap = model.get_skeleton_bindings(ctrl_id);
	CHECK(bmap.size() == 1 && bmap.count(id_a) == 1 && bmap.count(id_b) == 0);

	// 4b. IK Nail node in Node View: lock LegUpper to (2.0, -1.5) overriding Skeleton Controller!
	const String nail_id = model.insert_ik_nail(id_a, Point(2.0, -1.5), false);
	CHECK(!nail_id.empty());
	{
		drw_b->disable();
		Real mass = 0.0;
		const Point c = centroid_alpha(render_canvas(canvas, 96, 96), 96, 96, mass);
		CHECK(mass > 5.0);
		CHECK(std::fabs(c[0] - 2.0) < 0.25);
		CHECK(std::fabs(c[1] - (-1.5)) < 0.25);
		drw_b->enable();
	}

	// 4c. Skeleton Bone node: Chain to Parent, Local Skew, Rest-Pose Mode & Apply/Reset Rest-Pose
	const String sb1 = model.add_node("skeleton_bone", "BoneParent", -100.0, -240.0);
	const String sb2 = model.add_node("skeleton_bone", "BoneChild", -100.0, -120.0);
	CHECK(!sb1.empty() && !sb2.empty());
	Layer::Handle pl1 = model.find_layer_for_node(sb1);
	Layer::Handle pl2 = model.find_layer_for_node(sb2);
	CHECK(pl1 && pl2);

	pl1->set_param("bone_length", ValueBase(Real(2.0)));
	pl1->set_param("rest_length", ValueBase(Real(1.0)));
	pl2->set_param("chain_to_parent", ValueBase(true));
	pl2->set_param("local_skew", ValueBase(Real(0.0)));
	pl2->set_param("displacement", ValueBase(Vector(0.0, 0.0)));
	pl2->set_param("rest_offset", ValueBase(Vector(-2.0, 0.0)));

	// Wire sb1 -> sb2 -> LegLower (and disable LegUpper to isolate LegLower)
	CHECK(model.connect_ports(sb1, 0, sb2, 0, "transform"));
	CHECK(model.connect_ports(sb2, 0, id_b, 0, "transform"));
	drw_a->disable();

	// With chain_to_parent=true and sb1.bone_length=2.0 -> LegLower renders at x = +2.0!
	{
		Real mass = 0.0;
		const Point c = centroid_alpha(render_canvas(canvas, 96, 96), 96, 96, mass);
		CHECK(mass > 5.0);
		CHECK(std::fabs(c[0] - 2.0) < 0.25);
	}

	// Toggle chain_to_parent=false -> LegLower returns to x = 0.0!
	pl2->set_param("chain_to_parent", ValueBase(false));
	{
		Real mass = 0.0;
		const Point c = centroid_alpha(render_canvas(canvas, 96, 96), 96, 96, mass);
		CHECK(mass > 5.0);
		CHECK(std::fabs(c[0] - 0.0) < 0.25);
	}

	// Local Skew: compare renders with skew=0 vs skew=35°
	pl2->set_param("displacement", ValueBase(Vector(0.0, 1.0)));
	const std::vector<Color> img_noskew = render_canvas(canvas, 96, 96);
	pl2->set_param("local_skew", ValueBase(Real(35.0)));
	const std::vector<Color> img_skewed = render_canvas(canvas, 96, 96);
	int diff_px = 0;
	for (size_t i = 0; i < img_noskew.size(); ++i)
		if (std::fabs(img_noskew[i].get_a() - img_skewed[i].get_a()) > 0.1f)
			++diff_px;
	CHECK(diff_px > 5);

	// Edit Skeleton Rest-Pose: enabling rest_pose_mode switches sb2 to rest_offset (-2.0, 0.0)!
	pl2->set_param("local_skew", ValueBase(Real(0.0)));
	CHECK(model.set_skeleton_rest_pose_mode(sb2, true));
	{
		Real mass = 0.0;
		const Point c = centroid_alpha(render_canvas(canvas, 96, 96), 96, 96, mass);
		CHECK(mass > 5.0);
		CHECK(std::fabs(c[0] - (-2.0)) < 0.25);
	}
	CHECK(model.set_skeleton_rest_pose_mode(sb2, false));
	CHECK(model.reset_to_rest_pose(sb2));
	CHECK((pl2->get_param("displacement").get(Vector()) - Vector(-2.0, 0.0)).mag() < 1e-4);

	pl2->set_param("displacement", ValueBase(Vector(0.5, -0.5)));
	CHECK(model.apply_current_as_rest_pose(sb2));
	CHECK((pl2->get_param("rest_offset").get(Vector()) - Vector(0.5, -0.5)).mag() < 1e-4);

	return 0;
}

} // anonymous namespace

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const String root = filesystem::Path::absolute_path(String(argv[0]) + "/../../");
#else
	const String root = filesystem::Path::absolute_path(String(argv[0]) + "/../../../");
#endif
	synfigapp::Main main_app(root);

	if (test_walk_cycle_pinned_foot_and_constraint_weight() != 0)
		return 1;
	if (test_fabrik_long_chain_and_synfig_fallback() != 0)
		return 1;
	if (test_ik_nail_valuenode() != 0)
		return 1;
	if (test_nodeview_skeleton_controller_bone_and_nail() != 0)
		return 1;

	std::cout << "test_app_ik_skeleton_t815: ALL PASSED" << std::endl;
	return 0;
}
