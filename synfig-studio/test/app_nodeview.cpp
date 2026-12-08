/* === L U L L A B Y ======================================================= */
/*!	\file test/app_nodeview.cpp
**	\brief Tests for T4.3 Visual Node View model (NodeViewModel):
**	       adding/moving/wiring Peg, Drawing, Cutter & Composite nodes,
**	       cycle rejection, Composite port reordering, Group/Ungroup +
**	       Multi-Port-In/Out projection, Auto Layout, Studio layer selection
**	       sync, full Ctrl+Z Undo / Ctrl+Y Redo, and live Cobra render updates.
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
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/surface.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/nodeviewmodel.h>

using namespace synfig;
using namespace synfigapp;

static int g_failures = 0;

#define CHECK(cond, msg) do { \
	if (!(cond)) { \
		std::cerr << "FAIL [" << __LINE__ << "]: " << (msg) << std::endl; \
		++g_failures; \
	} \
} while (0)

static std::vector<Color> render_canvas(const Canvas::Handle& canvas, int w, int h)
{
	RendDesc rd = canvas->rend_desc();
	rd.set_wh(w, h);
	canvas->set_time(Time(0.0));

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
	if (lock.convert(rendering::Surface::Token::Handle(), false, true)) {
		lock.get_surface()->get_pixels(&pixels[0]);
	}
	return pixels;
}

static Color sample_world(const std::vector<Color>& img, int w, int h, const RendDesc& rd, const Point& p)
{
	const Real tlx = rd.get_tl()[0], tly = rd.get_tl()[1];
	const Real brx = rd.get_br()[0], bry = rd.get_br()[1];
	const int ix = std::max(0, std::min(w - 1, static_cast<int>((p[0] - tlx) / (brx - tlx) * w)));
	const int iy = std::max(0, std::min(h - 1, static_cast<int>((p[1] - tly) / (bry - tly) * h)));
	return img[static_cast<size_t>(iy) * w + ix];
}

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfigapp::Main main_app(root_path);

	const int W = 96, H = 96;
	Canvas::Handle canvas = Canvas::create();
	RendDesc rd;
	rd.set_wh(W, H);
	rd.set_tl(Point(-2.0, 2.0));
	rd.set_br(Point(2.0, -2.0));
	rd.set_frame_rate(24.0f);
	canvas->rend_desc() = rd;

	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	CHECK(bool(instance) && bool(ci), "Instance and CanvasInterface created");
	if (!instance || !ci)
		return 1;

	NodeViewModel model(ci);
	CHECK(!model.get_active_layer(), "starts with no node graph layer");

	// 1. Create starter Node Graph layer (Composite -> Display)
	Layer::Handle glayer = model.create_node_graph_layer("CharacterGraph");
	CHECK(bool(glayer), "create_node_graph_layer created lullaby_node_graph");
	if (!glayer)
		return 1;
	CHECK(model.graph().nodes.size() == 2, "starter graph has Composite and Display");
	CHECK(model.graph().links.size() == 1, "starter graph links Composite -> Display");

	// Populate child sub-canvas with artwork + transform peg layers
	Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(glayer);
	Canvas::Handle sub = Canvas::create_inline(canvas);
	Layer::Handle body_layer = Layer::create("rectangle");
	body_layer->set_description("Body");
	body_layer->set_param("point1", Point(-1.4, -1.4));
	body_layer->set_param("point2", Point(1.4, 1.4));
	body_layer->set_param("color", Color(0.9f, 0.2f, 0.2f, 1.0f)); // Red body

	Layer::Handle mask_layer = Layer::create("rectangle");
	mask_layer->set_description("Mask");
	mask_layer->set_param("point1", Point(-0.5, -0.5));
	mask_layer->set_param("point2", Point(0.5, 0.5));
	mask_layer->set_param("color", Color(0.2f, 0.9f, 0.2f, 1.0f)); // Center matte

	Layer::Handle badge_layer = Layer::create("rectangle");
	badge_layer->set_description("Badge");
	badge_layer->set_param("point1", Point(-1.0, -1.0));
	badge_layer->set_param("point2", Point(1.0, 1.0));
	badge_layer->set_param("color", Color(0.2f, 0.4f, 0.95f, 1.0f)); // Blue square

	Layer::Handle peg_layer = Layer::create("translate");
	peg_layer->set_description("RigPeg");
	peg_layer->set_param("origin", Vector(0.0, 0.0));

	sub->push_back(body_layer);
	sub->push_back(mask_layer);
	sub->push_back(badge_layer);
	sub->push_back(peg_layer);
	pc->set_sub_canvas(sub);

	CHECK(model.available_child_layers().size() == 4, "available_child_layers lists all 4 child layers");

	// 2. Build rig via NodeViewModel: Peg -> Body -> Cutter(matte=Mask) -> Composite -> Display
	const String peg_id    = model.add_node("peg",     "RigPeg", -150.0, -240.0, "", "RigPeg");
	const String body_id   = model.add_node("drawing", "Body",   -150.0, -140.0, "", "Body");
	const String mask_id   = model.add_node("drawing", "Mask",     80.0, -140.0, "", "Mask");
	const String badge_id  = model.add_node("drawing", "Badge",   240.0, -140.0, "", "Badge");
	const String cutter_id = model.add_node("cutter",  "Cutter",  -40.0,  -60.0);

	CHECK(!peg_id.empty() && !body_id.empty() && !mask_id.empty() && !cutter_id.empty(),
	      "added Peg, Drawings, and Cutter nodes");
	CHECK(model.find_layer_for_node(body_id) == body_layer,
	      "Studio selection sync maps Drawing node to its child Layer");

	// Wire transform & image ports
	CHECK(model.connect_ports(peg_id, 0, body_id, 0, "transform"), "connected Peg -> Body (transform)");
	CHECK(model.connect_ports(body_id, 0, cutter_id, 0, "image"),  "connected Body -> Cutter image port 0");
	CHECK(model.connect_ports(mask_id, 0, cutter_id, 1, "image"),  "connected Mask -> Cutter matte port 1");
	CHECK(model.connect_ports(cutter_id, 0, "Composite", -1, "image"), "connected Cutter -> Composite");

	// Reject cycles & incompatible port kinds
	CHECK(!model.can_connect("Composite", body_id, "image"), "cycle Composite -> Body rejected");
	CHECK(!model.connect_ports("Composite", 0, body_id, 0, "image"), "connect_ports rejects cycle");
	CHECK(!model.connect_ports(peg_id, 0, "Composite", 0, "image"), "Peg cannot connect to image port");

	// 3. Live Cobra render verification: Cutter punches hole at (0,0), keeps red at (1.0, 0)
	{
		const std::vector<Color> img = render_canvas(canvas, W, H);
		const Color c_center = sample_world(img, W, H, rd, Point(0.0, 0.0));
		const Color c_outer  = sample_world(img, W, H, rd, Point(1.0, 0.0));
		CHECK(c_center.get_a() < 0.05f, "normal Cutter punches transparent hole at (0,0)");
		CHECK(c_outer.get_a() > 0.8f && c_outer.get_r() > 0.7f, "normal Cutter preserves red body at (1.0,0)");
	}

	// Toggle Cutter inverted -> center becomes red, outer becomes transparent!
	CHECK(model.toggle_cutter_inverted(cutter_id), "toggle_cutter_inverted succeeded");
	{
		const std::vector<Color> img = render_canvas(canvas, W, H);
		const Color c_center = sample_world(img, W, H, rd, Point(0.0, 0.0));
		const Color c_outer  = sample_world(img, W, H, rd, Point(1.0, 0.0));
		CHECK(c_center.get_a() > 0.8f && c_center.get_r() > 0.7f, "inverted Cutter keeps red inside matte (0,0)");
		CHECK(c_outer.get_a() < 0.05f, "inverted Cutter clips outside matte (1.0,0)");
	}

	// Undo (Ctrl+Z) reverts Cutter back to normal hole punch!
	CHECK(instance->undo(), "Ctrl+Z Undo reverted Cutter inversion");
	model.reload();
	{
		const std::vector<Color> img = render_canvas(canvas, W, H);
		const Color c_center = sample_world(img, W, H, rd, Point(0.0, 0.0));
		const Color c_outer  = sample_world(img, W, H, rd, Point(1.0, 0.0));
		CHECK(c_center.get_a() < 0.05f && c_outer.get_r() > 0.7f,
		      "after Ctrl+Z Undo, live Cobra render matches pre-inversion Cutter");
	}

	// 4. Composite port ordering: connect Badge in front of Cutter, then reorder behind!
	CHECK(model.connect_ports(badge_id, 0, "Composite", -1, "image"), "connected Badge -> Composite port 1");
	{
		const std::vector<Color> img = render_canvas(canvas, W, H);
		const Color c_mid = sample_world(img, W, H, rd, Point(0.8, 0.0));
		CHECK(c_mid.get_b() > 0.7f && c_mid.get_r() < 0.4f, "Badge (port 1) renders in front of red Body (port 0)");
	}
	CHECK(model.reorder_composite_input("Composite", 1, 0), "reordered Badge behind Cutter");
	{
		const std::vector<Color> img = render_canvas(canvas, W, H);
		const Color c_mid = sample_world(img, W, H, rd, Point(0.8, 0.0));
		CHECK(c_mid.get_r() > 0.7f && c_mid.get_b() < 0.4f, "after reorder, red Body renders in front of Badge");
	}

	// 5. Group & Navigate Inside/Outside (Multi-Port-In / Multi-Port-Out) + Undo!
	std::vector<String> to_group;
	to_group.push_back(peg_id);
	to_group.push_back(body_id);
	CHECK(model.group_selection(to_group, "Body-G"), "grouped Peg + Body into Body-G");

	const NodeViewScene root_scene = model.build_scene();
	const NodeViewItem* grp_item = root_scene.find_item("__grp__:Body-G");
	CHECK(grp_item != nullptr, "root scene shows collapsed Body-G group box");
	CHECK(root_scene.find_item(body_id) == nullptr, "grouped Body node is hidden inside Body-G at root");

	// Moving collapsed group box updates explicit group_pos without shifting internal member coords!
	{
		const Real member_x_before = model.graph().find_node(body_id)->x;
		std::map<String, Point> grp_move;
		grp_move["__grp__:Body-G"] = Point(88.0, -149.0);
		CHECK(model.move_nodes(grp_move), "move_nodes moved collapsed group box");
		const NodeViewScene moved_root = model.build_scene();
		const NodeViewItem* moved_grp = moved_root.find_item("__grp__:Body-G");
		CHECK(moved_grp && std::fabs(moved_grp->x - 88.0) < 1e-3 && std::fabs(moved_grp->y - (-149.0)) < 1e-3,
		      "collapsed group box uses explicit group_pos (88, -149)");
		CHECK(std::fabs(model.graph().find_node(body_id)->x - member_x_before) < 1e-3,
		      "moving collapsed group box preserves internal node coordinates");
	}

	// Cross-group node search finds Body inside Body-G even while viewing Root!
	{
		const std::vector<NodeSearchHit> hits = model.search_nodes("Body");
		bool found_body = false;
		for (size_t i = 0; i < hits.size(); ++i) {
			if (hits[i].id == body_id && hits[i].group == "Body-G")
				found_body = true;
		}
		CHECK(found_body, "search_nodes locates Body inside Body-G from Root");
	}

	CHECK(model.enter_group("Body-G"), "entered group Body-G");
	CHECK(model.breadcrumbs().size() == 2, "breadcrumbs show Root -> Body-G");
	const NodeViewScene sub_scene = model.build_scene();
	CHECK(sub_scene.find_item("__multi_in__") != nullptr && sub_scene.find_item("__multi_out__") != nullptr,
	      "inside group synthesizes Multi-Port-In and Multi-Port-Out");
	CHECK(sub_scene.find_item(peg_id) != nullptr && sub_scene.find_item(body_id) != nullptr,
	      "inside group shows Peg and Body nodes");

	bool found_out_wire = false;
	for (size_t i = 0; i < sub_scene.wires.size(); ++i) {
		if (sub_scene.wires[i].src_item_id == body_id && sub_scene.wires[i].dst_item_id == "__multi_out__")
			found_out_wire = true;
	}
	CHECK(found_out_wire, "wire leaving group connects Body -> Multi-Port-Out");

	CHECK(model.exit_group() && model.current_group().empty(), "exit_group returns to Root");
	CHECK(model.ungroup("Body-G"), "ungroup restores Peg and Body to Root");
	CHECK(model.build_scene().find_item(body_id) != nullptr, "Body visible at Root after ungroup");

	// Undo ungroup -> Body-G returns, Redo -> ungrouped again!
	CHECK(instance->undo(), "Undo ungroup succeeded");
	model.reload();
	CHECK(model.build_scene().find_item("__grp__:Body-G") != nullptr, "Undo restored Body-G group box");
	CHECK(instance->redo(), "Redo ungroup succeeded");
	model.reload();
	CHECK(model.build_scene().find_item(body_id) != nullptr, "Redo restored ungrouped Body at Root");

	// 6. Auto Layout + Move Nodes + Toggle Composite Mode
	CHECK(model.toggle_composite_mode("Composite"), "toggled Composite to Bitmap mode");
	CHECK(model.auto_layout_current_group(), "auto_layout_current_group succeeded");
	const NodeViewScene laid_out = model.build_scene();
	const NodeViewItem* i_peg = laid_out.find_item(peg_id);
	const NodeViewItem* i_body = laid_out.find_item(body_id);
	const NodeViewItem* i_disp = laid_out.find_item("Display");
	CHECK(i_peg && i_body && i_disp && i_peg->y < i_body->y && i_body->y < i_disp->y,
	      "Auto Layout places Peg above Body above Display top-to-bottom");

	if (g_failures > 0) {
		std::cerr << g_failures << " test(s) FAILED." << std::endl;
		return 1;
	}
	std::cout << "ALL T4.3 Node View tests passed!" << std::endl;
	return 0;
}
