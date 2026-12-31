/* === L U L L A B Y ======================================================= */
/*!	\file test/lullaby_node_graph.cpp
**	\brief Tests for LullabyNodeGraph XML I/O and Cobra DAG evaluator (T4.1 + T4.2).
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

#include <synfig/blinepoint.h>
#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfig/filesystemnative.h>
#include <synfig/layer.h>
#include <synfig/loadcanvas.h>
#include <synfig/lullaby_node_graph.h>
#include <synfig/main.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/primitive/transformationaffine.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/software/surfacesw.h>
#include <synfig/savecanvas.h>
#include <synfig/string_helper.h>
#include <synfig/surface.h>
#include <synfig/transformation.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_const.h>

using namespace synfig;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			std::cerr << "FAIL at line " << __LINE__ << ": " #cond << std::endl; \
			return 1; \
		} \
	} while (0)

namespace {

int test_graph_xml_roundtrip_and_cycle_detection()
{
	LullabyNodeGraph g;
	g.output_node_id = "Display";

	LullabyGraphNode peg;
	peg.id = "Root-P";
	peg.type = "peg";
	peg.name = "Root-P";
	peg.layer = "Root-P";
	peg.x = 120.5;
	peg.y = -45.0;
	g.nodes.push_back(peg);

	LullabyGraphNode dwg;
	dwg.id = "Eye";
	dwg.type = "drawing";
	dwg.name = "Eye";
	dwg.layer = "Eye";
	dwg.read_line_art = false;
	dwg.read_color_art = false;
	dwg.x = 120.5;
	dwg.y = 40.0;
	g.nodes.push_back(dwg);

	LullabyGraphNode cut;
	cut.id = "CutEye";
	cut.type = "cutter";
	cut.name = "CutEye";
	cut.inverted = true;
	cut.x = 240.0;
	cut.y = 120.0;
	g.nodes.push_back(cut);

	LullabyGraphNode comp;
	comp.id = "Comp";
	comp.type = "composite";
	comp.name = "Comp";
	comp.mode = "bitmap";
	g.nodes.push_back(comp);

	LullabyGraphNode disp;
	disp.id = "Display";
	disp.type = "display";
	disp.name = "Display";
	g.nodes.push_back(disp);

	g.links.emplace_back("Root-P", 0, "Eye", 0, "transform");
	g.links.emplace_back("Eye", 0, "Comp", 0, "image");
	g.links.emplace_back("Eye", 0, "CutEye", 1, "image"); // Multi-output!
	g.links.emplace_back("CutEye", 0, "Comp", 1, "image");
	g.links.emplace_back("Comp", 0, "Display", 0, "image");
	g.set_group_pos("Hero-G", 88.0, -149.0);
	{
		LullabyGraphBackdrop bd;
		bd.group = "Hero-G";
		bd.title = "OLHOS";
		bd.description = "PALPEBRAS SEPARADAS";
		bd.color = "#DCAA32FF";
		bd.x = -2696.0;
		bd.y = -4907.0;
		bd.w = 1917.0;
		bd.h = 1297.0;
		g.backdrops.push_back(bd);
	}

	CHECK(!g.has_cycle());

	const String xml = g.to_xml();
	LullabyNodeGraph parsed;
	String err;
	CHECK(LullabyNodeGraph::parse_xml(xml, parsed, &err));
	CHECK(parsed.output_node_id == "Display");
	CHECK(parsed.nodes.size() == 5);
	CHECK(parsed.links.size() == 5);
	CHECK(parsed.find_group_pos("Hero-G") != nullptr);
	CHECK(std::fabs(parsed.find_group_pos("Hero-G")->x - 88.0) < 1e-4);
	CHECK(std::fabs(parsed.find_group_pos("Hero-G")->y - (-149.0)) < 1e-4);
	CHECK(parsed.backdrops.size() == 1);
	CHECK(parsed.backdrops[0].group == "Hero-G");
	CHECK(parsed.backdrops[0].title == "OLHOS");
	CHECK(parsed.backdrops[0].description == "PALPEBRAS SEPARADAS");
	CHECK(parsed.backdrops[0].color == "#DCAA32FF");
	CHECK(std::fabs(parsed.backdrops[0].w - 1917.0) < 1e-4);
	CHECK(parsed.find_node("Eye")->read_line_art == false);
	CHECK(parsed.find_node("Eye")->read_overlay == true);
	CHECK(parsed.find_node("CutEye")->inverted == true);
	CHECK(parsed.find_node("Comp")->mode == "bitmap");
	CHECK(std::fabs(parsed.find_node("Root-P")->x - 120.5) < 1e-4);
	CHECK(parsed.outgoing_links("Eye", "image").size() == 2);

	// Adding a back-edge creates a cycle.
	parsed.links.emplace_back("Comp", 0, "Eye", 0, "image");
	CHECK(parsed.has_cycle());

	return 0;
}

Layer::Handle make_circle_group(Canvas::Handle parent_canvas, const String& desc, Real radius, const Color& col, const Vector& origin = Vector(0, 0))
{
	Canvas::Handle sub = Canvas::create_inline(parent_canvas);
	Layer::Handle circ = Layer::create("circle");
	circ->set_param("radius", ValueBase(radius));
	circ->set_param("color", ValueBase(col));
	circ->set_param("origin", ValueBase(origin));
	sub->push_back(circ);

	Layer::Handle grp = Layer::create("group");
	grp->set_description(desc);
	grp->set_param("canvas", ValueBase(sub));
	return grp;
}

Surface render_canvas_to_surface(Canvas::Handle canvas, int w, int h, bool preview_mode = false, Time t = Time(0))
{
	RendDesc rd = canvas->rend_desc();
	rd.set_w(w);
	rd.set_h(h);
	rd.set_tl(Point(-4.0, 2.25));
	rd.set_br(Point(4.0, -2.25));

	canvas->set_time(t);
	ContextParams cp(preview_mode);
	rendering::Task::Handle task = canvas->build_rendering_task(cp);

	rendering::SurfaceResource::Handle surface(new rendering::SurfaceResource());
	surface->create(w, h);

	if (task) {
		Vector p0 = rd.get_tl();
		Vector p1 = rd.get_br();
		if (p0[0] > p1[0] || p0[1] > p1[1]) {
			Matrix m;
			if (p0[0] > p1[0]) { m.m00 = -1.0; m.m20 = p0[0] + p1[0]; std::swap(p0[0], p1[0]); }
			if (p0[1] > p1[1]) { m.m11 = -1.0; m.m21 = p0[1] + p1[1]; std::swap(p0[1], p1[1]); }
			rendering::TaskTransformationAffine::Handle t(new rendering::TaskTransformationAffine());
			t->transformation->matrix = m;
			t->sub_task() = task;
			task = t;
		}
		task->target_surface = surface;
		task->target_rect = RectInt(VectorInt(), surface->get_size());
		task->source_rect = Rect(p0, p1);

		rendering::Renderer::Handle renderer = rendering::Renderer::get_renderer(preview_mode ? "software-preview" : "software");
		rendering::Task::List list;
		list.push_back(task);
		renderer->run(list);
	}

	rendering::SurfaceResource::LockRead<rendering::SurfaceSW> lock(surface);
	return lock->get_surface();
}

int test_cobra_dag_cutter_multioutput_autopatch_and_peg()
{
	Canvas::Handle root = Canvas::create();
	root->rend_desc().set_w(160);
	root->rend_desc().set_h(90);
	root->rend_desc().set_tl(Point(-4.0, 2.25));
	root->rend_desc().set_br(Point(4.0, -2.25));

	Canvas::Handle sub = Canvas::create_inline(root);

	// 1. Peg shifting everything right by +1.0 in X.
	Layer::Handle peg_layer = Layer::create("group");
	peg_layer->set_description("Hero-P");
	peg_layer->set_param("canvas", ValueBase(Canvas::create_inline(sub)));
	Transformation tr;
	tr.offset = Vector(1.0, 0.0);
	peg_layer->set_param("transformation", ValueBase(tr));
	sub->push_back(peg_layer);

	// 2. Drawing "Eye": Switch with frame "1" containing ColorArt (white circle r=1.0) and Overlay (blue circle r=0.3).
	Canvas::Handle eye_frame_canvas = Canvas::create_inline(sub);
	eye_frame_canvas->push_back(make_circle_group(eye_frame_canvas, "ColorArt", 1.0, Color(1.0f, 1.0f, 1.0f, 1.0f)));
	eye_frame_canvas->push_back(make_circle_group(eye_frame_canvas, "LineArt", 0.4, Color(0.0f, 0.0f, 0.0f, 1.0f)));
	eye_frame_canvas->push_back(make_circle_group(eye_frame_canvas, "Overlay", 0.25, Color(0.0f, 0.0f, 1.0f, 1.0f)));
	Layer::Handle eye_frame = Layer::create("group");
	eye_frame->set_description("1");
	eye_frame->set_param("canvas", ValueBase(eye_frame_canvas));

	Canvas::Handle eye_sw_canvas = Canvas::create_inline(sub);
	eye_sw_canvas->push_back(eye_frame);
	Layer::Handle eye_sw = Layer::create("switch");
	eye_sw->set_description("Eye");
	eye_sw->set_param("canvas", ValueBase(eye_sw_canvas));
	eye_sw->set_param("layer_name", ValueBase(String("1")));
	sub->push_back(eye_sw);

	// 3. Drawing "Lid": giant red circle (r=2.0) that MUST be clipped inside "Eye" by inverted Cutter!
	Canvas::Handle lid_frame_canvas = Canvas::create_inline(sub);
	lid_frame_canvas->push_back(make_circle_group(lid_frame_canvas, "ColorArt", 2.0, Color(1.0f, 0.0f, 0.0f, 1.0f)));
	Layer::Handle lid_frame = Layer::create("group");
	lid_frame->set_description("1");
	lid_frame->set_param("canvas", ValueBase(lid_frame_canvas));

	Canvas::Handle lid_sw_canvas = Canvas::create_inline(sub);
	lid_sw_canvas->push_back(lid_frame);
	Layer::Handle lid_sw = Layer::create("switch");
	lid_sw->set_description("Lid");
	lid_sw->set_param("canvas", ValueBase(lid_sw_canvas));
	lid_sw->set_param("layer_name", ValueBase(String("1")));
	sub->push_back(lid_sw);

	// Build Harmony-style DAG:
	//   Hero-P --(transform)--> Eye, Lid
	//   Eye (multi-output!) -> Comp port 0 (white base)
	//   Eye (multi-output!) -> CutLid port 1 (matte!)
	//   Lid -> CutLid port 0 (oversized red clipped to Eye!) -> Comp port 1
	//   Eye -> OverlayEye (art=overlay: blue center) -> Comp port 2 (ON TOP of red lid!)
	LullabyNodeGraph g;
	g.output_node_id = "Display";

	auto add_node = [&](const String& id, const String& type) -> LullabyGraphNode& {
		LullabyGraphNode n;
		n.id = id;
		n.type = type;
		n.name = id;
		n.layer = id;
		g.nodes.push_back(n);
		return g.nodes.back();
	};

	add_node("Hero-P", "peg");
	{
		auto& e = add_node("Eye", "drawing");
		e.read_line_art = false;
		e.read_overlay = false; // Base eye shows ColorArt only; Overlay routed on top via OverlayEye!
	}
	add_node("Lid", "drawing");
	{
		auto& c = add_node("CutLid", "cutter");
		c.inverted = true;
	}
	{
		auto& ov = add_node("OverlayEye", "art_layer");
		ov.art = "overlay";
	}
	add_node("Comp", "composite");
	add_node("Display", "display");

	g.links.emplace_back("Hero-P", 0, "Eye", 0, "transform");
	g.links.emplace_back("Hero-P", 0, "Lid", 0, "transform");
	g.links.emplace_back("Eye", 0, "Comp", 0, "image");
	g.links.emplace_back("Lid", 0, "CutLid", 0, "image");
	g.links.emplace_back("Eye", 0, "CutLid", 1, "image");
	g.links.emplace_back("CutLid", 0, "Comp", 1, "image");
	g.links.emplace_back("Eye", 0, "OverlayEye", 0, "image");
	g.links.emplace_back("OverlayEye", 0, "Comp", 2, "image");
	g.links.emplace_back("Comp", 0, "Display", 0, "image");

	Layer::Handle graph_layer = Layer::create("lullaby_node_graph");
	CHECK(graph_layer);
	graph_layer->set_description("HarmonyScene");
	graph_layer->set_param("canvas", ValueBase(sub));
	graph_layer->set_param("graph_xml", ValueBase(g.to_xml()));
	root->push_back(graph_layer);

	// Render and verify pixels!
	// Canvas view-box is [-4, 4] x [-2.25, 2.25] at 160x90 => 20 px/unit, center (80, 45).
	// Peg shifted everything by +1.0 in X => Eye center is at x = 1.0 => pixel (100, 45).
	Surface s1 = render_canvas_to_surface(root, 160, 90);
	Surface s2 = render_canvas_to_surface(root, 160, 90);

	// 1. Center of Eye (x=1.0, y=0.0 => px 100, 45): OverlayEye (blue!) must be ON TOP of red Lid!
	const Color c_center = s1[45][100];
	CHECK(c_center.get_a() > 0.9f);
	CHECK(c_center.get_b() > 0.9f);
	CHECK(c_center.get_r() < 0.1f);

	// 2. Inside Eye (r=0.6 from center => x=1.6, y=0.0 => px 112, 45): Clipped red Lid!
	const Color c_mid = s1[45][112];
	CHECK(c_mid.get_a() > 0.9f);
	CHECK(c_mid.get_r() > 0.9f);
	CHECK(c_mid.get_g() < 0.1f);
	CHECK(c_mid.get_b() < 0.1f);

	// 3. Outside Eye (r=1.5 from center => x=2.5, y=0.0 => px 130, 45):
	//    Oversized Lid (r=2.0) MUST be completely clipped away by CutLid (alpha == 0)!
	const Color c_out = s1[45][130];
	CHECK(c_out.get_a() < 0.01f);

	// 4. Determinism: rendering twice yields bit-identical surfaces!
	for (int y = 0; y < 90; ++y) {
		for (int x = 0; x < 160; ++x) {
			CHECK(s1[y][x] == s2[y][x]);
		}
	}

	// 5. Save/reload .sif round-trip preserves Layer_LullabyNodeGraph and renders identically!
	const String tmp_file = "lullaby_node_graph_test.sif";
	CHECK(save_canvas(FileSystemNative::instance()->get_identifier(tmp_file), root));
	String errors, warnings;
	Canvas::Handle loaded = open_canvas_as(FileSystemNative::instance()->get_identifier(tmp_file), tmp_file, errors, warnings);
	CHECK(loaded);
	CHECK(errors.empty());
	Surface s3 = render_canvas_to_surface(loaded, 160, 90);
	for (int y = 0; y < 90; ++y) {
		for (int x = 0; x < 160; ++x) {
			CHECK(s1[y][x] == s3[y][x]);
		}
	}
	std::remove(tmp_file.c_str());

	return 0;
}

int test_nested_mirrored_peg_transform_order_and_autopatch()
{
	Canvas::Handle root = Canvas::create();
	root->rend_desc().set_w(160);
	root->rend_desc().set_h(90);
	root->rend_desc().set_tl(Point(-4.0, 2.25));
	root->rend_desc().set_br(Point(4.0, -2.25));

	Canvas::Handle sub = Canvas::create_inline(root);

	// Parent Peg: mirror X (-1, 1) and translate +1.0 in X.
	Canvas::Handle parent_sub = Canvas::create_inline(sub);
	Layer::Handle parent_peg = Layer::create("group");
	parent_peg->set_description("Parent-P");
	parent_peg->set_param("canvas", ValueBase(parent_sub));
	Transformation ptr;
	ptr.offset = Vector(1.0, 0.0);
	ptr.scale = Vector(-1.0, 1.0);
	parent_peg->set_param("transformation", ValueBase(ptr));

	// Child Peg nested inside Parent-P (verifies recursive index_layers + parent_m * local_m!).
	Canvas::Handle child_sub = Canvas::create_inline(parent_sub);
	Layer::Handle child_peg = Layer::create("group");
	child_peg->set_description("Child-P");
	child_peg->set_param("canvas", ValueBase(child_sub));
	Transformation ctr;
	ctr.offset = Vector(1.0, 0.0);
	child_peg->set_param("transformation", ValueBase(ctr));

	// Drawing with ColorArt (green r=0.8) and LineArt (black r=0.35) at origin.
	// Auto-Patch outputs ColorArt minus LineArt -> green ring with transparent hole in center!
	Layer::Handle color_grp = make_circle_group(sub, "ColorArt", 0.8, Color(0.0f, 1.0f, 0.0f, 1.0f));
	Layer::Handle line_grp = make_circle_group(sub, "LineArt", 0.35, Color(0.0f, 0.0f, 0.0f, 1.0f));
	Canvas::Handle dwg_sub = Canvas::create_inline(child_sub);
	dwg_sub->push_back(line_grp);
	dwg_sub->push_back(color_grp);
	Layer::Handle dwg_layer = Layer::create("group");
	dwg_layer->set_description("Limb");
	dwg_layer->set_param("canvas", ValueBase(dwg_sub));

	// Nest Child-P and Limb inside Parent-P (Harmony Timeline Peg hierarchy!).
	child_sub->push_back(dwg_layer);
	parent_sub->push_back(child_peg);
	sub->push_back(parent_peg);

	LullabyNodeGraph g;
	g.output_node_id = "Display";
	LullabyGraphNode n_p; n_p.id = "Parent-P"; n_p.type = "peg"; n_p.name = "Parent-P"; n_p.layer = "Parent-P";
	LullabyGraphNode n_c; n_c.id = "Child-P";  n_c.type = "peg"; n_c.name = "Child-P";  n_c.layer = "Child-P";
	LullabyGraphNode n_d; n_d.id = "Limb";     n_d.type = "drawing"; n_d.name = "Limb"; n_d.layer = "Limb";
	LullabyGraphNode n_ap; n_ap.id = "AP";     n_ap.type = "auto_patch"; n_ap.name = "AP";
	LullabyGraphNode n_disp; n_disp.id = "Display"; n_disp.type = "display"; n_disp.name = "Display";
	g.nodes = {n_p, n_c, n_d, n_ap, n_disp};
	g.links = {
		{"Parent-P", 0, "Child-P", 0, "transform"},
		{"Child-P",  0, "Limb",    0, "transform"},
		{"Limb",     0, "AP",      0, "image"},
		{"AP",       0, "Display", 0, "image"},
	};

	Layer::Handle ng = Layer::create("lullaby_node_graph");
	CHECK(ng);
	ng->set_param("canvas", ValueBase(sub));
	ng->set_param("graph_xml", ValueBase(g.to_xml()));
	root->push_back(ng);

	// Parent(offset=+1, scale=-1) * Child(offset=+1) maps (0,0) -> +1 + (-1)*(+1) = (0,0) => px (80, 45).
	Surface s = render_canvas_to_surface(root, 160, 90);
	// Center of Auto-Patch at (0,0) => px (80, 45) MUST be punched transparent by LineArt!
	CHECK(s[45][80].get_a() < 0.01f);
	// Ring at r=0.55 => x=0.55 => px (91, 45) MUST be opaque green!
	CHECK(s[45][91].get_a() > 0.9f);
	CHECK(s[45][91].get_g() > 0.9f);
	CHECK(s[45][91].get_r() < 0.1f);
	// Wrong order (local * parent) would have landed at x=2.0 => px (120, 45); MUST be transparent!
	CHECK(s[45][120].get_a() < 0.01f);

	return 0;
}

int test_preview_sprite_cache_invalidation_rotated_cutter_and_lazy_set_time()
{
	// 1. ValueNode::is_time_dependent() + change_serial basics
	ValueNode_Const::Handle const_col = ValueNode_Const::Handle::cast_dynamic(
		ValueNode_Const::create(Color(1.0f, 0.0f, 0.0f, 1.0f)));
	CHECK(const_col);
	CHECK(!const_col->is_time_dependent());
	const uint64_t s0 = const_col->get_change_serial();

	ValueNode_Animated::Handle anim_vec = ValueNode_Animated::create(Vector(0.0, 0.0), Time(0));
	anim_vec->new_waypoint(Time(1), Vector(2.0, 0.0));
	CHECK(anim_vec->is_time_dependent());

	// 2. Build a Node Graph with a rotated Peg (25 deg) driving a large Lid (r=2.0)
	//    connected to const_col and cut (inverted Cutter = BLEND_ALPHA) by a small Eye matte (r=0.8).
	Canvas::Handle root = Canvas::create();
	root->rend_desc().set_w(160);
	root->rend_desc().set_h(90);
	root->rend_desc().set_tl(Point(-4.0, 2.25));
	root->rend_desc().set_br(Point(4.0, -2.25));

	Canvas::Handle sub = Canvas::create_inline(root);

	Layer::Handle peg_layer = Layer::create("group");
	peg_layer->set_description("Rot-P");
	peg_layer->set_param("canvas", ValueBase(Canvas::create_inline(sub)));
	Transformation tr;
	tr.angle = Angle::deg(25.0);
	peg_layer->set_param("transformation", ValueBase(tr));
	sub->push_back(peg_layer);

	// Eye matte drawing (r=0.8 white)
	Canvas::Handle eye_frame_canvas = Canvas::create_inline(sub);
	eye_frame_canvas->push_back(make_circle_group(eye_frame_canvas, "ColorArt", 0.8, Color(1.0f, 1.0f, 1.0f, 1.0f)));
	Layer::Handle eye_frame = Layer::create("group");
	eye_frame->set_description("1");
	eye_frame->set_param("canvas", ValueBase(eye_frame_canvas));

	Canvas::Handle eye_sw_canvas = Canvas::create_inline(sub);
	eye_sw_canvas->push_back(eye_frame);
	Layer::Handle eye_sw = Layer::create("switch");
	eye_sw->set_description("Eye");
	eye_sw->set_param("canvas", ValueBase(eye_sw_canvas));
	eye_sw->set_param("layer_name", ValueBase(String("1")));
	sub->push_back(eye_sw);

	// Lid drawing (r=2.0) with dynamic ValueNode_Const color + second Switch frame with animated origin
	Canvas::Handle lid_c_sub = Canvas::create_inline(sub);
	Layer::Handle lid_circ = Layer::create("circle");
	lid_circ->set_param("radius", ValueBase(Real(2.0)));
	lid_circ->connect_dynamic_param("color", ValueNode::Handle(const_col));
	lid_c_sub->push_back(lid_circ);
	Layer::Handle lid_colorart = Layer::create("group");
	lid_colorart->set_description("ColorArt");
	lid_colorart->set_param("canvas", ValueBase(lid_c_sub));

	Canvas::Handle lid_f1_canvas = Canvas::create_inline(sub);
	lid_f1_canvas->push_back(lid_colorart);
	Layer::Handle lid_f1 = Layer::create("group");
	lid_f1->set_description("1");
	lid_f1->set_param("canvas", ValueBase(lid_f1_canvas));

	// Second switch frame "2": animated blue circle moving from (0,0) to (2,0) at t=1s
	Canvas::Handle lid_f2_c = Canvas::create_inline(sub);
	Layer::Handle lid_circ2 = Layer::create("circle");
	lid_circ2->set_param("radius", ValueBase(Real(0.5)));
	lid_circ2->set_param("color", ValueBase(Color(0.0f, 0.0f, 1.0f, 1.0f)));
	lid_circ2->connect_dynamic_param("origin", ValueNode::Handle(anim_vec));
	lid_f2_c->push_back(lid_circ2);
	Layer::Handle lid_f2 = Layer::create("group");
	lid_f2->set_description("2");
	lid_f2->set_param("canvas", ValueBase(lid_f2_c));

	Canvas::Handle lid_sw_canvas = Canvas::create_inline(sub);
	lid_sw_canvas->push_back(lid_f1);
	lid_sw_canvas->push_back(lid_f2);
	Layer::Handle lid_sw = Layer::create("switch");
	lid_sw->set_description("Lid");
	lid_sw->set_param("canvas", ValueBase(lid_sw_canvas));
	lid_sw->set_param("layer_name", ValueBase(String("1")));
	sub->push_back(lid_sw);

	LullabyNodeGraph g;
	g.output_node_id = "Display";
	auto add_node = [&](const String& id, const String& type, bool inverted = false) {
		LullabyGraphNode n;
		n.id = id; n.name = id; n.layer = id; n.type = type; n.inverted = inverted;
		g.nodes.push_back(n);
	};
	add_node("Rot-P", "peg");
	add_node("Eye", "drawing");
	add_node("Lid", "drawing");
	add_node("CutLid", "cutter", true); // inverted Cutter -> BLEND_ALPHA!
	add_node("Comp", "composite");
	add_node("Display", "display");

	g.links.emplace_back("Rot-P", 0, "Eye", 0, "transform");
	g.links.emplace_back("Rot-P", 0, "Lid", 0, "transform");
	g.links.emplace_back("Lid", 0, "CutLid", 0, "image");
	g.links.emplace_back("Eye", 0, "CutLid", 1, "image");
	g.links.emplace_back("CutLid", 0, "Comp", 0, "image");
	g.links.emplace_back("Comp", 0, "Display", 0, "image");

	Layer::Handle ng = Layer::create("lullaby_node_graph");
	CHECK(ng);
	ng->set_param("canvas", ValueBase(sub));
	ng->set_param("graph_xml", ValueBase(g.to_xml()));
	root->push_back(ng);

	// Render twice in Preview mode (first populates DrawingSpriteCache, second hits cache).
	Surface prev0 = render_canvas_to_surface(root, 160, 90, true, Time(0));
	Surface prev1 = render_canvas_to_surface(root, 160, 90, true, Time(1.0 / 24.0));

	// Center (0, 0) -> (80, 45) must be opaque red inside the Eye matte.
	const Color c_in = prev1[45][80];
	CHECK(c_in.get_a() > 0.9f && c_in.get_r() > 0.9f && c_in.get_g() < 0.1f);

	// Outside Eye (r=0.8) but INSIDE Lid (r=2.0), e.g. x=+1.35 -> px 80 + 27 = 107, y=45:
	// MUST be 100% transparent (tests straight BLEND_ALPHA clipping outside rotated sprite bounds!).
	const Color c_out = prev1[45][107];
	CHECK(c_out.get_a() < 0.02f);

	// Mutate shared static ValueNode_Const color (red -> green) and verify both
	// Layer::set_time() static stamp AND DrawingSpriteCache invalidate immediately!
	const_col->set_value(Color(0.0f, 1.0f, 0.0f, 1.0f));
	CHECK(const_col->get_change_serial() > s0);

	Surface prev_green = render_canvas_to_surface(root, 160, 90, true, Time(2.0 / 24.0));
	const Color c_green = prev_green[45][80];
	CHECK(c_green.get_a() > 0.9f && c_green.get_g() > 0.9f && c_green.get_r() < 0.1f);

	// 3. Test Layer_Switch lazy set_time when switching to frame "2" with animated origin at t=1s
	lid_sw->set_param("layer_name", ValueBase(String("2")));
	root->set_time(Time(1.0));
	const Vector moved = lid_circ2->get_param("origin").get(Vector());
	CHECK(std::fabs(moved[0] - 2.0) < 1e-4);

	return 0;
}

int test_curve_deformer_bends_drawing_in_final_and_preview()
{
	Canvas::Handle root = Canvas::create();
	root->rend_desc().set_tl(Point(-4.0, 2.25));
	root->rend_desc().set_br(Point(4.0, -2.25));
	Canvas::Handle sub = Canvas::create_inline(root);

	// A horizontal bar from x = -1.4 to 1.4, 0.4 tall.
	Canvas::Handle frame_canvas = Canvas::create_inline(sub);
	Layer::Handle bar = Layer::create("rectangle");
	CHECK(bar);
	bar->set_param("point1", ValueBase(Point(-1.4, -0.2)));
	bar->set_param("point2", ValueBase(Point(1.4, 0.2)));
	bar->set_param("color", ValueBase(Color(1.0f, 0.0f, 0.0f, 1.0f)));
	frame_canvas->push_back(bar);
	Layer::Handle frame = Layer::create("group");
	frame->set_description("1");
	frame->set_param("canvas", ValueBase(frame_canvas));
	Canvas::Handle switch_canvas = Canvas::create_inline(sub);
	switch_canvas->push_back(frame);
	Layer::Handle drawing = Layer::create("switch");
	drawing->set_description("Arm");
	drawing->set_param("canvas", ValueBase(switch_canvas));
	drawing->set_param("layer_name", ValueBase(String("1")));
	sub->push_back(drawing);

	auto straight = [](const Point& a, const Point& b) {
		std::vector<BLinePoint> points(2);
		points[0].set_vertex(a);
		points[1].set_vertex(b);
		for (BLinePoint& p : points) {
			p.set_split_tangent_both(true);
			p.set_tangent1(b - a);
			p.set_tangent2(b - a);
		}
		return points;
	};
	Layer::Handle curve = Layer::create("lullaby_curve_deform");
	CHECK(curve);
	curve->set_description("Arm curve");
	const std::vector<BLinePoint> rest = straight(Point(-1.0, 0.0), Point(1.0, 0.0));
	CHECK(curve->set_param("rest_bline", ValueBase(rest)));
	CHECK(curve->set_param("deform_bline", ValueBase(rest)));
	sub->push_back(curve);

	LullabyNodeGraph g;
	g.output_node_id = "Display";
	LullabyGraphNode n_c; n_c.id = "Curve"; n_c.type = "deformer"; n_c.name = "Curve"; n_c.layer = "Arm curve";
	LullabyGraphNode n_d; n_d.id = "Arm"; n_d.type = "drawing"; n_d.name = "Arm"; n_d.layer = "Arm";
	LullabyGraphNode n_o; n_o.id = "Display"; n_o.type = "display"; n_o.name = "Display";
	g.nodes = {n_c, n_d, n_o};
	g.links = {{"Curve", 0, "Arm", 0, "transform"}, {"Arm", 0, "Display", 0, "image"}};
	Layer::Handle ng = Layer::create("lullaby_node_graph");
	ng->set_param("canvas", ValueBase(sub));
	ng->set_param("graph_xml", ValueBase(g.to_xml()));
	root->push_back(ng);

	for (bool preview : {false, true}) {
		curve->set_param("deform_bline", ValueBase(rest));
		Surface s = render_canvas_to_surface(root, 160, 90, preview);
		CHECK(s[45][104].get_a() > 0.9f); // x = 1.2, past the end of the curve
		CHECK(s[25][80].get_a() < 0.1f);

		// Turn the curve upright: the bar follows, and nothing stays from the cached sprite.
		curve->set_param("deform_bline", ValueBase(straight(Point(0.0, -1.0), Point(0.0, 1.0))));
		s = render_canvas_to_surface(root, 160, 90, preview);
		CHECK(s[45][104].get_a() < 0.1f);
		CHECK(s[45][80].get_a() > 0.9f);
		CHECK(s[21][80].get_a() > 0.9f); // y = 1.2
		CHECK(s[69][80].get_a() > 0.9f); // y = -1.2
		CHECK(s[25][87].get_a() < 0.1f); // keeps its thickness
	}
	return 0;
}

int test_auto_patch_keeps_each_drawing_depth()
{
	Canvas::Handle root = Canvas::create();
	root->rend_desc().set_tl(Point(-4.0, 2.25));
	root->rend_desc().set_br(Point(4.0, -2.25));
	Canvas::Handle sub = Canvas::create_inline(root);

	LullabyNodeGraph g;
	g.output_node_id = "Display";
	auto add_node = [&](const String& id, const String& type) {
		LullabyGraphNode n; n.id = id; n.name = id; n.layer = id; n.type = type;
		g.nodes.push_back(n);
	};
	auto add_drawing = [&](const String& name, Real z, Real color_radius, const Color& color, Real line_radius) {
		Canvas::Handle canvas = Canvas::create_inline(sub);
		canvas->push_back(make_circle_group(canvas, "ColorArt", color_radius, color));
		if (line_radius > 0.0)
			canvas->push_back(make_circle_group(canvas, "LineArt", line_radius, Color(0.0f, 0.0f, 1.0f, 1.0f)));
		Layer::Handle layer = Layer::create("group");
		layer->set_description(name);
		layer->set_param("canvas", ValueBase(canvas));
		layer->set_param("z_depth", ValueBase(z));
		sub->push_back(layer);
		add_node(name, "drawing");
	};
	// Synfig depth: smaller is in front.
	add_drawing("Near", -0.2, 0.3, Color(0.0f, 1.0f, 0.0f, 1.0f), 0.0);
	add_drawing("Hand", -0.1, 0.8, Color(1.0f, 0.0f, 0.0f, 1.0f), 0.0);
	add_drawing("Arm", 0.0, 1.2, Color(0.0f, 1.0f, 0.0f, 1.0f), 0.2);
	add_node("Patch", "auto_patch");
	add_node("Comp", "composite");
	add_node("Display", "display");
	g.links = {
		{"Near", 0, "Patch", 0, "image"},
		{"Arm", 0, "Patch", 1, "image"},
		{"Patch", 0, "Comp", 0, "image"},
		{"Hand", 0, "Comp", 1, "image"},
		{"Comp", 0, "Display", 0, "image"},
	};
	Layer::Handle ng = Layer::create("lullaby_node_graph");
	ng->set_param("canvas", ValueBase(sub));
	ng->set_param("graph_xml", ValueBase(g.to_xml()));
	root->push_back(ng);

	const Surface s = render_canvas_to_surface(root, 160, 90);
	CHECK(s[45][80].get_g() > 0.9f && s[45][80].get_r() < 0.1f); // Near is not cut by the line of Arm
	CHECK(s[45][92].get_r() > 0.9f && s[45][92].get_g() < 0.1f); // Hand stays over the patch of Arm
	CHECK(s[45][100].get_g() > 0.9f);

	// A patch is color, so extracting the Overlay from it gives nothing.
	LullabyGraphNode overlay; overlay.id = overlay.name = "Overlay"; overlay.type = "art_layer"; overlay.art = "overlay";
	g.nodes.push_back(overlay);
	g.links = { {"Arm", 0, "Patch", 0, "image"}, {"Patch", 0, "Overlay", 0, "image"}, {"Overlay", 0, "Display", 0, "image"} };
	ng->set_param("graph_xml", ValueBase(g.to_xml()));
	CHECK(render_canvas_to_surface(root, 160, 90)[45][100].get_a() < 0.1f);

	// After a bitmap Composite there is one patch: a hand painted in the Line Art stays over the arm.
	add_drawing("Skin", 0.0, 0.01, Color(0.0f, 0.0f, 1.0f, 1.0f), 0.8);
	LullabyGraphNode joined; joined.id = joined.name = "Joined"; joined.type = "composite"; joined.mode = "bitmap";
	g.nodes.push_back(joined);
	g.links = {
		{"Arm", 0, "Joined", 0, "image"},
		{"Skin", 0, "Joined", 1, "image"},
		{"Joined", 0, "Comp", 0, "image"},
		{"Joined", 0, "Patch", 0, "image"},
		{"Patch", 0, "Comp", 1, "image"},
		{"Comp", 0, "Display", 0, "image"},
	};
	ng->set_param("graph_xml", ValueBase(g.to_xml()));
	const Surface hand = render_canvas_to_surface(root, 160, 90);
	CHECK(hand[45][92].get_b() > 0.9f && hand[45][92].get_g() < 0.1f);
	CHECK(hand[45][100].get_g() > 0.9f);
	return 0;
}

int test_auto_layout_keeps_cards_apart_and_backdrops_around_their_nodes()
{
	// A rig in miniature: a root peg, a peg for each of 30 drawings, one composite, a display
	LullabyNodeGraph g;
	auto add = [&](const String& id, const String& type, Real x) {
		LullabyGraphNode n;
		n.id = id; n.type = type; n.name = id; n.x = x; n.y = 0;
		g.add_node(n);
	};
	add("Root-P", "peg", -50);
	add("Comp", "composite", 0);
	add("Display", "display", 0);
	const int count = 30;
	for (int i = 0; i < count; ++i) {
		add(strprintf("P%d", i), "peg", i * 10.0);
		add(strprintf("D%d", i), "drawing", i * 10.0 + 5);
		g.add_link({ "Root-P", 0, strprintf("P%d", i), 0, "transform" });
		g.add_link({ strprintf("P%d", i), 0, strprintf("D%d", i), 0, "transform" });
		g.add_link({ strprintf("D%d", i), 0, "Comp", i, "image" });
	}
	g.add_link({ "Comp", 0, "Display", 0, "image" });
	LullabyGraphBackdrop bd; // holds P0 to P4 and their drawings
	bd.x = -1; bd.y = -1; bd.w = 47; bd.h = 2;
	g.backdrops.push_back(bd);

	LullabyNodeGraph::LayoutSizes sizes;
	sizes.size = [](const LullabyGraphNode& n, Real& across, Real& along) {
		across = n.type == "drawing" ? 100 : 60;
		along = n.type == "drawing" ? 50 : 20;
	};
	LullabyNodeGraph again = g;
	g.auto_layout("", false, sizes);
	again.auto_layout("", false, sizes);
	CHECK(g.to_xml() == again.to_xml()); // the same graph always gets the same places

	for (size_t i = 0; i < g.nodes.size(); ++i)
		for (size_t j = i + 1; j < g.nodes.size(); ++j) {
			const LullabyGraphNode& a = g.nodes[i];
			const LullabyGraphNode& b = g.nodes[j];
			Real aw, ah, bw, bh;
			sizes.size(a, aw, ah); sizes.size(b, bw, bh);
			const bool apart = std::fabs(a.x - b.x) >= (aw + bw) / 2 + sizes.gap_across - 1e-6
			                || std::fabs(a.y - b.y) >= (ah + bh) / 2 + sizes.gap_along - 1e-6;
			CHECK(apart);
		}
	// The flow goes one way, and each peg sits right before its drawing
	const Real root = g.find_node("Root-P")->y, comp = g.find_node("Comp")->y;
	for (int i = 0; i < count; ++i) {
		const LullabyGraphNode* peg = g.find_node(strprintf("P%d", i));
		const LullabyGraphNode* drawing = g.find_node(strprintf("D%d", i));
		CHECK(root < peg->y && peg->y < drawing->y && drawing->y < comp);
	}
	CHECK(comp < g.find_node("Display")->y);
	// The backdrop is fitted around what it held
	const LullabyGraphBackdrop& b = g.backdrops[0];
	for (int i = 0; i < 5; ++i)
		for (const String& id : { strprintf("P%d", i), strprintf("D%d", i) }) {
			const LullabyGraphNode* n = g.find_node(id);
			CHECK(n->x > b.x && n->x < b.x + b.w && n->y > b.y && n->y < b.y + b.h);
		}
	return 0;
}

} // anonymous namespace

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfig::Main synfig_main(root_path);

	if (test_graph_xml_roundtrip_and_cycle_detection() != 0)
		return 1;
	if (test_curve_deformer_bends_drawing_in_final_and_preview() != 0)
		return 1;
	if (test_auto_patch_keeps_each_drawing_depth() != 0)
		return 1;
	if (test_cobra_dag_cutter_multioutput_autopatch_and_peg() != 0)
		return 1;
	if (test_nested_mirrored_peg_transform_order_and_autopatch() != 0)
		return 1;
	if (test_preview_sprite_cache_invalidation_rotated_cutter_and_lazy_set_time() != 0)
		return 1;
	if (test_auto_layout_keeps_cards_apart_and_backdrops_around_their_nodes() != 0)
		return 1;

	std::cout << "test_lullaby_node_graph: ALL PASSED" << std::endl;
	return 0;
}
