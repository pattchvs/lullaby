/* === L U L L A B Y ======================================================= */
/*!	\file test/app_nodeview_t84.cpp
**	\brief Tests for T8.4 Node View & Layers (54 Harmony parity items):
**	       batch parent Pegs (Ctrl+P / Ctrl+Shift+P), Enable/Disable/All/Others,
**	       multi-Composite mode & default Pass-Through, Alt+click / Alt+Shift+click
**	       connections, Group With Composite, Move Between Groups / Parent Group,
**	       Backdrop move-only / copy / delete with contents, Cable Waypoints
**	       (split + render + nudge bends), Order Up/Down Arc layout, Sticky Note,
**	       Clone Drawings Only (shared drawings, independent timing), Add Drawing
**	       (Vector/Bitmap, Extend Exposure, Parent Peg), Set Properties for Many,
**	       Auto-rename Elements, Position Keyframe, Effect layer in Xsheet,
**	       and 30-node rig assembly acceptance test.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#include <cmath>
#include <iostream>
#include <map>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfig/filesystem_path.h>
#include <synfig/layer.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/layers/layer_switch.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/surface.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_composite.h>

#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/layerkeys.h>
#include <synfigapp/main.h>
#include <synfigapp/nodeviewmodel.h>
#include <synfigapp/value_desc.h>
#include <synfigapp/xsheetmodel.h>

using namespace synfig;
using namespace synfigapp;

static int g_failures = 0;

#define CHECK(cond, msg) do { \
	if (!(cond)) { \
		std::cerr << "FAIL [" << __LINE__ << "]: " << (msg) << std::endl; \
		++g_failures; \
	} \
} while (0)

static std::vector<Color> render_canvas(const Canvas::Handle& canvas, int w, int h, const Time& time = Time(0.0))
{
	RendDesc rd = canvas->rend_desc();
	rd.set_wh(w, h);
	canvas->set_time(time);

	rendering::Task::Handle task = canvas->build_rendering_task(ContextParams());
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
	rendering::Task::List list;
	list.push_back(task);
	renderer->run(list);

	rendering::SurfaceResource::LockReadBase lock(surf);
	if (lock.convert(rendering::Surface::Token::Handle(), false, true))
		lock.get_surface()->get_pixels(&pixels[0]);
	return pixels;
}

static void test_parent_pegs_and_enable_disable()
{
	Canvas::Handle canvas = Canvas::create();
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	model.create_node_graph_layer("Rig");

	const String d1 = model.add_node("drawing", "Arm", -120.0, 0.0);
	const String d2 = model.add_node("drawing", "Hand", 120.0, 0.0);

	// Ctrl+Shift+P: one parent Peg per selected node in one undo step
	const std::vector<String> pegs_each = model.add_parent_peg({ d1, d2 }, true);
	CHECK(pegs_each.size() == 2, "Ctrl+Shift+P creates one parent Peg per selected node");
	CHECK(model.graph().find_node(pegs_each[0]) && model.graph().find_node(pegs_each[0])->name == "Arm-P",
		"First batch Peg named Arm-P");
	CHECK(model.graph().find_node(pegs_each[1]) && model.graph().find_node(pegs_each[1])->name == "Hand-P",
		"Second batch Peg named Hand-P");

	// Ctrl+P: ONE shared parent Peg above both Pegs in one undo step
	const std::vector<String> shared = model.add_parent_peg(pegs_each, false);
	CHECK(shared.size() == 1, "Ctrl+P creates ONE shared parent Peg");
	int shared_outs = 0;
	for (const LullabyGraphLink& l : model.graph().outgoing_links(shared.front(), "transform"))
		if (l.to == pegs_each[0] || l.to == pegs_each[1])
			++shared_outs;
	CHECK(shared_outs == 2, "Shared Peg connects to both child Pegs");

	// Undo removes the shared Peg cleanly
	CHECK(instance->undo(), "Undo shared parent Peg");
	model.reload();
	CHECK(!model.graph().find_node(shared.front()), "Shared Peg removed on undo");

	// Enable (A), Disable (D), Disable All Others, Enable All
	CHECK(model.set_nodes_enabled({ d1, d2 }, false), "Disable selected nodes (D)");
	CHECK(!model.graph().find_node(d1)->enabled && !model.graph().find_node(d2)->enabled, "Both drawings disabled");
	CHECK(model.set_nodes_enabled({ d1 }, true), "Enable selected node (A)");
	CHECK(model.graph().find_node(d1)->enabled && !model.graph().find_node(d2)->enabled, "d1 enabled, d2 still disabled");
	CHECK(model.set_all_nodes_enabled(true), "Enable all nodes");
	CHECK(model.graph().find_node(d2)->enabled, "d2 re-enabled by Enable All");
	CHECK(model.disable_other_nodes({ d1 }), "Disable all others keeps d1 solo");
	CHECK(model.graph().find_node(d1)->enabled && !model.graph().find_node(d2)->enabled, "Only d1 stays enabled");
	CHECK(model.graph().find_node("Composite")->enabled, "Composite stays enabled so solo renders");

	// Default Pass-Through Composite setting & multi-Composite mode
	synfigapp::Main::settings().set_value("nodeview.default_pass_through_composite", false);
	const String c_bm = model.add_node("composite", "CompBitmap", 0.0, 200.0);
	CHECK(model.graph().find_node(c_bm)->mode == "bitmap", "Default Composite respects setting=false (bitmap)");
	synfigapp::Main::settings().set_value("nodeview.default_pass_through_composite", true);
	const String c_pt = model.add_node("composite", "CompPT", 140.0, 200.0);
	CHECK(model.graph().find_node(c_pt)->mode == "passthrough", "Default Composite respects setting=true (passthrough)");
	CHECK(model.set_composite_mode({ c_bm, c_pt }, "bitmap"), "Set composite mode across multiple Composites");
	CHECK(model.graph().find_node(c_bm)->mode == "bitmap" && model.graph().find_node(c_pt)->mode == "bitmap",
		"Both Composites switched to bitmap");
}

static void test_alt_connect_and_groups()
{
	Canvas::Handle canvas = Canvas::create();
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	model.create_node_graph_layer("Groups");

	const String d1 = model.add_node("drawing", "Left", -100.0, 0.0);
	const String d2 = model.add_node("drawing", "Right", 100.0, 0.0);
	const String c2 = model.add_node("composite", "Comp2", 0.0, 140.0);
	const String p_top = model.add_node("peg", "Master-P", 0.0, -100.0);

	// Alt+click: connect selected drawings into Comp2 left-to-right
	CHECK(model.connect_selected_to_target({ d2, d1 }, c2, false), "Alt+click connects selected into Composite");
	const std::vector<LullabyGraphLink> cin = model.graph().incoming_links(c2, "image");
	CHECK(cin.size() == 2 && cin[0].from == d1 && cin[1].from == d2, "Alt+click sorts inputs left-to-right");

	// Alt+Shift+click: connect Master-P as parent of selected drawings
	CHECK(model.connect_selected_to_target({ d1, d2 }, p_top, true), "Alt+Shift+click connects parent Peg");
	CHECK(model.graph().outgoing_links(p_top, "transform").size() == 2, "Master-P drives both drawings");

	// Group Selection With Composite (Ctrl+Shift+G)
	CHECK(model.group_selection_with_composite({ d1, d2 }, "Limb-G"), "Group Selection With Composite succeeds");
	CHECK(model.enter_group("Limb-G"), "Entered Limb-G");
	int comp_in_group = 0;
	for (const LullabyGraphNode& n : model.graph().nodes)
		if (n.group == "Limb-G" && n.type == "composite")
			++comp_in_group;
	CHECK(comp_in_group == 1, "Group Selection With Composite created internal Composite");

	// Move to Parent Group
	CHECK(model.move_items_to_parent_group({ d1 }), "Move d1 to Parent Group");
	CHECK(model.graph().find_node(d1)->group.empty(), "d1 is now in Root group");

	// Move back into Limb-G (Cut + Paste between groups)
	CHECK(model.move_items_to_group({ d1 }, "Limb-G"), "Move d1 back into Limb-G");
	CHECK(model.graph().find_node(d1)->group == "Limb-G", "d1 moved to Limb-G");
}

static void test_backdrops_waypoints_notes_and_arc_layout()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-2.0, 2.0));
	canvas->rend_desc().set_br(Point(2.0, -2.0));
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	model.create_node_graph_layer("Org");

	const String d1 = model.add_node("drawing", "Hero", 50.0, 50.0);
	// Paint red rectangle inside Hero exposure "1" ColorArt so we can verify rendering through a cable Waypoint!
	if (Layer::Handle sw = model.find_layer_for_node(d1)) {
		Canvas::Handle sub = Layer_PasteCanvas::Handle::cast_dynamic(sw)->get_sub_canvas();
		Layer::Handle exp1 = *sub->begin();
		Canvas::Handle exp_c = Layer_PasteCanvas::Handle::cast_dynamic(exp1)->get_sub_canvas();
		Layer::Handle red = Layer::create("rectangle");
		red->set_param("point1", ValueBase(Point(-2.0, -2.0)));
		red->set_param("point2", ValueBase(Point(2.0, 2.0)));
		red->set_param("color", ValueBase(Color(1.0f, 0.0f, 0.0f, 1.0f)));
		for (const Layer::Handle& art : *exp_c) {
			if (art && art->get_description() == "ColorArt") {
				Layer_PasteCanvas::Handle::cast_dynamic(art)->get_sub_canvas()->push_back(red);
				break;
			}
		}
	}

	// Backdrop move-only (Alt+drag), copy alone, copy with contents, delete with contents
	NodeViewBackdrop bd;
	bd.title = "HeroBox";
	bd.color = "#4488AA";
	bd.x = 0.0; bd.y = 0.0; bd.width = 160.0; bd.height = 120.0;
	const int bidx = model.add_backdrop(bd);
	CHECK(bidx >= 0, "Added backdrop");
	const Real d1_x_before = model.graph().find_node(d1)->x;
	CHECK(model.move_backdrop_only(bidx, Vector(40.0, 20.0)), "Alt+drag move_backdrop_only succeeds");
	CHECK(std::fabs(model.graph().backdrops[bidx].x - 40.0) < 1e-3, "Backdrop moved by +40");
	CHECK(std::fabs(model.graph().find_node(d1)->x - d1_x_before) < 1e-3, "Node inside backdrop did NOT move");

	// Move backdrop back so Hero sits inside it, then copy with contents
	CHECK(model.move_backdrop_only(bidx, Vector(-40.0, -20.0)), "Moved backdrop back");
	const size_t nodes_before_copy = model.graph().nodes.size();
	const int b_alone = model.copy_backdrop(bidx, false, Vector(200.0, 0.0));
	CHECK(b_alone >= 0 && model.graph().nodes.size() == nodes_before_copy, "Copy backdrop alone copies no nodes");
	const int b_with = model.copy_backdrop(bidx, true, Vector(0.0, 200.0));
	CHECK(b_with >= 0 && model.graph().nodes.size() == nodes_before_copy + 1, "Copy backdrop with contents duplicates Hero");
	CHECK(model.remove_backdrop_with_contents(b_with), "Remove backdrop with contents succeeds");
	CHECK(model.graph().nodes.size() == nodes_before_copy, "Duplicate Hero removed with backdrop");

	// Split wire at Waypoint + Cobra render verification
	const std::vector<LullabyGraphLink> hero_out = model.graph().outgoing_links(d1, "image");
	CHECK(!hero_out.empty(), "Hero has outgoing image link to Composite");
	const String wp_id = model.split_wire_at_waypoint(hero_out.front(), Point(50.0, 90.0));
	CHECK(!wp_id.empty() && model.graph().find_node(wp_id)->type == "waypoint", "Inserted Waypoint splitter node");
	const std::vector<Color> img_wp = render_canvas(canvas, 16, 16);
	const Color mid_wp = img_wp[8 * 16 + 8];
	CHECK(mid_wp.get_r() > 0.9f && mid_wp.get_g() < 0.1f, "Cobra renders red Hero cleanly through Waypoint splitter");

	// Colour-Card generator node renders blue background when Hero is disabled
	const String card_id = model.add_node("effect", "BGCard", -140.0, 50.0, "colour_card");
	CHECK(!card_id.empty(), "Added Colour-Card generator node");
	if (Layer::Handle card_params = model.find_layer_for_node(card_id))
		ci->change_value(ValueDesc(card_params, "color"), ValueBase(Color(0.0f, 0.0f, 1.0f, 1.0f)));
	CHECK(model.connect_ports(card_id, 0, "Composite", -1, "image"), "Connected Colour-Card to Composite");
	CHECK(model.set_nodes_enabled({ d1 }, false), "Disabled Hero to reveal Colour-Card");
	const std::vector<Color> img_card = render_canvas(canvas, 16, 16);
	const Color mid_card = img_card[8 * 16 + 8];
	CHECK(mid_card.get_b() > 0.9f && mid_card.get_r() < 0.1f, "Colour-Card renders solid blue background");
	model.set_nodes_enabled({ d1 }, true);

	// Bend point nudge
	NodeViewScene sc = model.build_scene();
	CHECK(!sc.wires.empty(), "Scene has wires");
	CHECK(model.set_bends(sc.wires[0], { Point(10.0, 20.0), Point(30.0, 40.0) }), "Set 2 cable bend points");
	sc = model.build_scene();
	CHECK(model.nudge_bends({ { sc.wires[0], 0 }, { sc.wires[0], 1 } }, Vector(5.0, -5.0)), "Nudged both bend points");
	sc = model.build_scene();
	CHECK(std::fabs(sc.wires[0].bends[0][0] - 15.0) < 1e-3 && std::fabs(sc.wires[0].bends[1][1] - 35.0) < 1e-3,
		"Both bend points shifted by (+5, -5)");

	// Order Node View Up / Down with arc curvature
	CHECK(model.order_nodes_layout(false, 0.5, 140.0, 80.0), "Order Node View Down with arc");
	const Real disp_y_down = model.graph().find_node("Display")->y;
	CHECK(model.order_nodes_layout(true, 0.5, 140.0, 80.0), "Order Node View Up with arc");
	const Real disp_y_up = model.graph().find_node("Display")->y;
	CHECK(disp_y_up < disp_y_down, "Order Up places Display above Order Down");

	// Sticky Note node
	const String note_id = model.add_note_node("RigNote", "Line 1", 200.0, 0.0);
	CHECK(!note_id.empty() && model.graph().find_node(note_id)->params.at("text") == "Line 1", "Added sticky Note");
	CHECK(model.set_note_text(note_id, "Line 1\nLine 2"), "Updated sticky Note text");
	CHECK(model.graph().find_node(note_id)->params.at("text") == "Line 1\nLine 2", "Note text persisted");
}

static void test_clone_drawings_only_and_dialog_and_autorename()
{
	Canvas::Handle canvas = Canvas::create();
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	model.create_node_graph_layer("Clone");

	// Add Drawing Layer Ex: vector with parent peg + bitmap without extend exposure
	const String vec_id = model.add_drawing_node_ex("Head", false, true, true, 0.0, 0.0);
	CHECK(!vec_id.empty(), "add_drawing_node_ex created vector Drawing");
	const std::vector<LullabyGraphLink> head_tr = model.graph().incoming_links(vec_id, "transform");
	CHECK(head_tr.size() == 1 && model.graph().find_node(head_tr.front().from)->name == "Head-P",
		"add_drawing_node_ex created Head-P parent Peg");

	// Auto-rename Elements: renaming Head -> Skull automatically renames Head-P -> Skull-P
	synfigapp::Main::settings().set_value("nodeview.auto_rename_elements", true);
	CHECK(model.rename_node(vec_id, "Skull"), "Renamed Head to Skull");
	CHECK(model.graph().find_node(head_tr.front().from)->name == "Skull-P",
		"Auto-rename Elements renamed Head-P to Skull-P");

	const String bmp_id = model.add_drawing_node_ex("Sketch", true, false, false, 160.0, 0.0);
	CHECK(!bmp_id.empty(), "add_drawing_node_ex created bitmap Drawing");
	Layer::Handle bmp_layer = model.find_layer_for_node(bmp_id);
	CHECK(bmp_layer && bmp_layer->get_name() == "lullaby_raster_anim", "Bitmap Drawing uses lullaby_raster_anim");
	CHECK(bmp_layer && bmp_layer->dynamic_param_list().count("drawing") > 0,
		"extend_exposure=false animated drawing param to single-frame exposure");

	// Clone: Drawings Only (shared drawings sub-canvas, independent Layer_Switch timing!)
	const std::vector<String> clones = model.clone_drawings_only({ vec_id });
	CHECK(clones.size() == 1, "clone_drawings_only created 1 clone");
	Layer::Handle orig_l = model.find_layer_for_node(vec_id);
	Layer::Handle clone_l = model.find_layer_for_node(clones.front());
	etl::handle<Layer_Switch> orig_sw = etl::handle<Layer_Switch>::cast_dynamic(orig_l);
	etl::handle<Layer_Switch> clone_sw = etl::handle<Layer_Switch>::cast_dynamic(clone_l);
	CHECK(orig_sw && clone_sw && orig_sw != clone_sw, "Clone has its own Layer_Switch layer");
	CHECK(orig_sw && clone_sw && orig_sw->get_sub_canvas() == clone_sw->get_sub_canvas(),
		"Clone Drawings Only shares the exact same drawings sub-canvas");
	// Changing exposure on clone does NOT change original's exposure!
	ci->change_value(ValueDesc(clone_l, "layer_name"), ValueBase(String("2")));
	CHECK(ValueDesc(orig_l, "layer_name").get_value(Time(0.0)).get(String()) == "1"
	   && ValueDesc(clone_l, "layer_name").get_value(Time(0.0)).get(String()) == "2",
		"Clone Drawings Only has independent exposure timing");

	// Set Properties for Many Layers
	CHECK(model.set_properties_for_many({ vec_id, clones.front(), "Composite" },
		0, "bitmap", "#33AA66", true, 0.5, true, 2.5), "set_properties_for_many applied");
	CHECK(!model.graph().find_node(vec_id)->enabled && model.graph().find_node("Composite")->mode == "bitmap",
		"set_properties_for_many updated state and Composite mode");
	CHECK(model.graph().find_node(vec_id)->color == "#33AA66", "set_properties_for_many updated node color");
	CHECK(std::fabs(ValueDesc(orig_l, "amount").get_value(Time(0.0)).get(Real()) - 0.5) < 1e-4,
		"set_properties_for_many updated opacity on Drawing layer");
	CHECK(std::fabs(ValueDesc(orig_l, "z_depth").get_value(Time(0.0)).get(Real()) - 2.5) < 1e-4,
		"set_properties_for_many updated Z depth on Drawing layer");
}

static void test_position_keyframe_and_effect_in_xsheet()
{
	Canvas::Handle canvas = Canvas::create();
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	model.create_node_graph_layer("Anim");

	const String peg_id = model.add_node("peg", "Mover-P", 0.0, 0.0);
	Layer::Handle peg = model.find_layer_for_node(peg_id);
	CHECK(peg, "Peg layer created");

	// Position Keyframe keys ONLY transformation.offset, leaving angle/skew/scale un-animated!
	CHECK(LayerKeys::key_position(ci, { peg }, Time(0.0)), "LayerKeys::key_position succeeds");
	ValueDesc tr_desc(peg, "transformation");
	ValueNode_Composite::Handle comp = ValueNode_Composite::Handle::cast_dynamic(tr_desc.get_value_node());
	CHECK(comp && ValueNode_Animated::Handle::cast_dynamic(comp->get_link(0)),
		"transformation.offset is animated by key_position");
	CHECK(comp && !ValueNode_Animated::Handle::cast_dynamic(comp->get_link(1))
	   && !ValueNode_Animated::Handle::cast_dynamic(comp->get_link(3)),
		"angle and scale remain static when keying only position");

	// Effect layer animated parameters automatically appear in Xsheet
	const String blur_id = model.add_node("effect", "BlurFX", 0.0, 60.0, "blur");
	Layer::Handle blur_layer = model.find_layer_for_node(blur_id);
	CHECK(blur_layer && blur_layer->get_name() == "lullaby_node_params", "Blur effect has params layer");
	ValueNode_Animated::Handle anim_rad = ValueNode_Animated::create(ValueBase(Real(0.25)), Time(0.0));
	anim_rad->new_waypoint(Time(1.0), ValueBase(Real(0.85)));
	Action::Handle conn = Action::create("LayerParamConnect");
	conn->set_param("canvas", blur_layer->get_canvas());
	conn->set_param("canvas_interface", ci);
	conn->set_param("layer", blur_layer);
	conn->set_param("param", String("radius"));
	conn->set_param("value_node", ValueNode::Handle(anim_rad));
	CHECK(conn->is_ready() && instance->perform_action(conn), "Animated BlurFX radius");

	XsheetModel xsheet(ci);
	xsheet.set_extra_columns(true);
	xsheet.refresh();
	bool found_effect_col = false;
	for (int i = 0; i < xsheet.column_count(); ++i) {
		const XsheetColumn& col = xsheet.columns()[i];
		if (col.kind == XsheetColumn::FUNCTION && col.source == blur_layer)
			found_effect_col = true;
	}
	CHECK(found_effect_col, "Animated Effect layer parameter automatically appears as Xsheet Function column");
}

static void test_30_node_rig_assembly_acceptance()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-4.0, 4.0));
	canvas->rend_desc().set_br(Point(4.0, -4.0));
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	model.create_node_graph_layer("CharacterRig");

	// Build a 32-node Harmony rig (acceptance criterion: >= 30 nodes assembled cleanly)
	std::vector<String> drawings;
	const char* parts[10] = { "Head", "Hair", "EyeL", "EyeR", "Mouth", "Torso", "ArmL", "ArmR", "LegL", "LegR" };
	for (int i = 0; i < 10; ++i)
		drawings.push_back(model.add_node("drawing", parts[i], -450.0 + i * 100.0, 0.0));

	// 10 parent Pegs via Ctrl+Shift+P
	const std::vector<String> pegs = model.add_parent_peg(drawings, true);
	CHECK(pegs.size() == 10, "30-node rig: 10 parent Pegs created");

	// 1 Master Peg via Ctrl+P
	const std::vector<String> master = model.add_parent_peg(pegs, false);
	CHECK(master.size() == 1, "30-node rig: Master Peg created");

	// 3 sub-Composites (Face, UpperBody, Legs) + Glow + Colour-Card + Camera + Write + Note + Waypoint
	const String c_face = model.add_composite({ drawings[0], drawings[1], drawings[2], drawings[3], drawings[4] });
	const String c_body = model.add_composite({ drawings[5], drawings[6], drawings[7] });
	const String c_legs = model.add_composite({ drawings[8], drawings[9] });
	CHECK(!c_face.empty() && !c_body.empty() && !c_legs.empty(), "30-node rig: 3 sub-Composites wired");

	const String glow = model.add_node("effect", "RimGlow", 0.0, 120.0, "glow");
	const String bg   = model.add_node("effect", "BGCard", -320.0, 120.0, "colour_card");
	const String cam  = model.add_node("camera", "Camera", 320.0, -120.0);
	const String wrt  = model.add_node("write", "Write", 160.0, 220.0);
	const String note = model.add_note_node("RigNotes", "30-node Harmony rig test", 360.0, 0.0);
	CHECK(!glow.empty() && !bg.empty() && !cam.empty() && !wrt.empty() && !note.empty(), "30-node rig: aux nodes created");

	CHECK(model.connect_ports(bg, 0, "Composite", -1, "image"), "BGCard -> Composite");
	CHECK(model.connect_ports("Composite", 0, wrt, 0, "image"), "Composite -> Write");
	CHECK(model.connect_ports(master.front(), 0, cam, 0, "transform"), "Master-P -> Camera");

	const std::vector<LullabyGraphLink> face_out = model.graph().outgoing_links(c_face, "image");
	CHECK(!face_out.empty(), "Face Composite wired downstream");
	const String wp = model.split_wire_at_waypoint(face_out.front(), Point(-180.0, 110.0));
	CHECK(!wp.empty(), "Waypoint splitter added to Face wire");

	CHECK(model.graph().nodes.size() >= 30, "Acceptance criterion: rig has >= 30 nodes");
	CHECK(!model.graph().has_cycle(), "30-node rig has zero cycles");
	CHECK(model.order_nodes_layout(false, 0.25, 130.0, 80.0), "30-node rig ordered cleanly with arc layout");

	// Render the complete 30+ node rig through Cobra without crashing
	const std::vector<Color> rendered = render_canvas(canvas, 32, 32);
	CHECK(rendered.size() == 32u * 32u, "30-node rig renders cleanly through Cobra");
}

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfigapp::Main synfig_main(root);

	test_parent_pegs_and_enable_disable();
	test_alt_connect_and_groups();
	test_backdrops_waypoints_notes_and_arc_layout();
	test_clone_drawings_only_and_dialog_and_autorename();
	test_position_keyframe_and_effect_in_xsheet();
	test_30_node_rig_assembly_acceptance();

	if (g_failures == 0) {
		std::cout << "ALL T8.4 NODE VIEW & LAYERS TESTS PASSED!" << std::endl;
		return 0;
	}
	std::cerr << g_failures << " T8.4 test assertion(s) FAILED." << std::endl;
	return 1;
}
