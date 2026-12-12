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

#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>
#include <vector>

#include <synfig/blinepoint.h>
#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfig/filesystem_path.h>
#include <synfig/layer.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/surface.h>

#include <synfigapp/action.h>
#include <synfigapp/artlayers.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfig/filesystemnative.h>
#include <synfig/loadcanvas.h>
#include <synfig/savecanvas.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_const.h>
#include <synfigapp/nodeviewmodel.h>
#include <synfigapp/paintbucket.h>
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

//! T5.1: nodes added in the Node View come with their layers, ready to draw and to animate.
static void test_nodes_create_and_keep_their_layers()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-2.0, 2.0));
	canvas->rend_desc().set_br(Point(2.0, -2.0));
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	Layer::Handle glayer = model.create_node_graph_layer("Rig");
	Canvas::Handle sub = Layer_PasteCanvas::Handle::cast_dynamic(glayer)->get_sub_canvas();
	auto inside = [](const Layer::Handle& layer) {
		return Layer_PasteCanvas::Handle::cast_dynamic(layer)->get_sub_canvas();
	};
	auto has_link = [&](const String& from, const String& to, const String& kind) {
		for (const LullabyGraphLink& l : model.graph().links)
			if (l.from == from && l.to == to && l.kind == kind)
				return true;
		return false;
	};

	// A Drawing has one exposure with the four art layers and already shows in the composite.
	const String arm = model.add_node("drawing", "Arm", 0.0, 0.0);
	Layer::Handle arm_layer = model.find_layer_for_node(arm);
	CHECK(arm_layer && arm_layer->get_name() == "switch", "Drawing created its Switch layer");
	if (!arm_layer)
		return;
	Layer::Handle exposure = *inside(arm_layer)->begin();
	CHECK(exposure->get_description() == "1" && inside(exposure)->size() == 4, "exposure 1 has four art layers");
	CHECK(has_link(arm, "Composite", "image"), "Drawing wired to the main Composite");

	// A Peg added with the Drawing selected takes it in, layers included.
	const String peg = model.add_node("peg", "Peg", 0.0, 0.0, "", "", arm);
	Layer::Handle peg_layer = model.find_layer_for_node(peg);
	CHECK(peg == "Arm-P" && has_link(peg, arm, "transform"), "Peg added above the selected Drawing");
	CHECK(peg_layer && arm_layer->get_canvas() == inside(peg_layer), "Drawing layer moved into the Peg layer");

	// Draw in the Color Art and move the Peg.
	Layer::Handle paint = Layer::create("rectangle");
	paint->set_param("point1", Point(-0.3, -0.3));
	paint->set_param("point2", Point(0.3, 0.3));
	paint->set_param("color", Color(1.0f, 0.0f, 0.0f, 1.0f));
	for (const Layer::Handle& art : *inside(exposure))
		if (art->get_description() == "ColorArt")
			inside(art)->push_back(paint);
	Transformation transformation;
	transformation.offset = Vector(1.0, 0.0);
	ci->change_value(ValueDesc(peg_layer, "transformation"), ValueBase(transformation));
	std::vector<Color> img = render_canvas(canvas, 96, 96);
	CHECK(sample_world(img, 96, 96, canvas->rend_desc(), Point(1.0, 0.0)).get_r() > 0.9f, "Peg moves the new Drawing");
	CHECK(sample_world(img, 96, 96, canvas->rend_desc(), Point(0.0, 0.0)).get_a() < 0.1f, "Drawing is moved only once");

	// A second Drawing under the same Peg, then Pegs of Pegs wired by hand, both ways around.
	const String hand = model.add_node("drawing", "Arm", 0.0, 0.0, "", "", peg);
	Layer::Handle hand_layer = model.find_layer_for_node(hand);
	CHECK(hand != arm && hand_layer && hand_layer != arm_layer, "equal names get their own layer");
	CHECK(hand_layer->get_canvas() == inside(peg_layer), "Drawing added under the selected Peg");
	const String body = model.add_node("peg", "Body-P", 0.0, 0.0);
	Layer::Handle body_layer = model.find_layer_for_node(body);
	CHECK(model.connect_ports(body, 0, peg, 0, "transform"), "connected Peg to Peg");
	CHECK(peg_layer->get_canvas() == inside(body_layer), "child Peg layer nested");
	CHECK(model.disconnect_link({ body, 0, peg, 0, "transform" }), "disconnected Peg");
	CHECK(peg_layer->get_canvas() == sub, "layer left the Peg with its wire");
	CHECK(model.connect_ports(peg, 0, body, 0, "transform"), "connected the other way around");
	CHECK(body_layer->get_canvas() == inside(peg_layer) && peg_layer->get_canvas() == sub, "nesting inverted");
	CHECK(instance->undo() && body_layer->get_canvas() == sub, "one undo reverts wire and nesting");
	model.reload();
	CHECK(!has_link(peg, body, "transform"), "undo removed the wire");

	// Renaming works from both sides and never breaks the binding.
	CHECK(model.rename_node(arm, "Forearm") && arm_layer->get_description() == "Forearm", "node rename renames the layer");
	CHECK(model.find_layer_for_node(arm) == arm_layer, "renamed node keeps its layer");
	auto rename_layer = [&](const Layer::Handle& layer, const String& desc) {
		Action::Handle action = Action::create("LayerSetDesc");
		action->set_param("canvas", layer->get_canvas());
		action->set_param("canvas_interface", etl::loose_handle<CanvasInterface>(ci));
		action->set_param("layer", layer);
		action->set_param("new_description", desc);
		const bool ok = instance->perform_action(action);
		model.reload();
		return ok;
	};
	CHECK(rename_layer(arm_layer, "Sleeve"), "layer renamed in the Layers panel");
	CHECK(model.find_layer_for_node(arm) == arm_layer && model.graph().find_node(arm)->name == "Sleeve",
	      "node follows the layer name");
	CHECK(!rename_layer(arm_layer, hand_layer->get_description()), "a name in use is refused");
	CHECK(arm_layer->get_description() == "Sleeve" && model.find_layer_for_node(arm) == arm_layer, "refused rename changes nothing");
	CHECK(instance->undo(), "undo layer rename");
	model.reload();
	CHECK(arm_layer->get_description() == "Forearm" && model.find_layer_for_node(arm) == arm_layer, "undo restores both names");

	// Removing the Peg keeps its drawings. Undo brings everything back.
	CHECK(model.remove_nodes({ peg }), "removed Peg");
	CHECK(arm_layer->get_canvas() == sub && hand_layer->get_canvas() == sub, "drawings left the removed Peg");
	CHECK(std::find(sub->begin(), sub->end(), peg_layer) == sub->end(), "layer of the Peg removed");
	CHECK(instance->undo(), "undo removal");
	model.reload();
	CHECK(model.find_layer_for_node(peg) == peg_layer && arm_layer->get_canvas() == inside(peg_layer), "undo restores Peg and nesting");
	CHECK(model.remove_nodes({ peg, arm, hand }), "removed Peg and drawings together");
	CHECK(sub->size() == 1, "no layers left behind");
	CHECK(instance->undo(), "undo removal of three nodes");
	model.reload();
	CHECK(model.find_layer_for_node(hand) == hand_layer, "undo restores the drawings");
}

//! T5.2: tools draw inside the selected Drawing, in the chosen art layer.
static void test_drawing_tools_use_art_layers()
{
	Canvas::Handle canvas = Canvas::create();
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	model.create_node_graph_layer("Rig");
	Layer::Handle mouth = model.find_layer_for_node(model.add_node("drawing", "Mouth", 0.0, 0.0));
	auto parent_name = [](const Layer::Handle& layer) {
		Layer::Handle parent(layer->get_parent_paste_canvas_layer());
		return parent ? parent->get_description() : String();
	};
	// What a tool does: draw beside the selected layer.
	auto draw = [&](const String& type, const Layer::Handle& selected) {
		return ci->add_drawn_layer(type, selected->get_canvas(), selected->get_depth());
	};

	ArtLayers::set_current(ArtLayers::AUTO);
	Layer::Handle line = draw("outline", mouth);
	CHECK(parent_name(line) == "LineArt", "Auto puts lines in Line Art");
	Layer::Handle fill = draw("region", line);
	CHECK(parent_name(fill) == "ColorArt", "Auto puts fills in Color Art");
	ArtLayers::set_current(ArtLayers::OVERLAY);
	CHECK(parent_name(draw("outline", fill)) == "Overlay", "chosen art layer wins");
	ArtLayers::set_current(ArtLayers::AUTO);

	// A missing art group comes back in its place, with the stroke, in one undo step.
	Layer::Handle color_art(fill->get_parent_paste_canvas_layer());
	Canvas::Handle exposure = color_art->get_canvas();
	const int depth = color_art->get_depth();
	exposure->erase(std::find(exposure->begin(), exposure->end(), color_art));
	fill = draw("region", line);
	CHECK(parent_name(fill) == "ColorArt" && Layer::Handle(fill->get_parent_paste_canvas_layer())->get_depth() == depth,
	      "missing Color Art created behind Line Art");
	CHECK(instance->undo() && exposure->size() == 3, "undo removes the stroke and the group");

	// Plain scenes keep working as before, whatever the names.
	Layer::Handle plain = ci->add_layer_to("group", canvas);
	plain->set_description("Overlay");
	Layer::Handle inside = ci->add_layer_to("circle", Layer_PasteCanvas::Handle::cast_dynamic(plain)->get_sub_canvas());
	CHECK(parent_name(draw("region", inside)) == "Overlay", "no art layers outside a Node Graph");

	// A second drawing for the same node, exposed from frame 12.
	XsheetModel xsheet(ci);
	xsheet.refresh();
	CHECK(xsheet.column_count() == 1 && xsheet.add_drawing(0, 12) == "2", "added drawing 2");
	CHECK(xsheet.cell_at(0, 11).drawing == "1" && xsheet.cell_at(0, 12).drawing == "2", "drawing 2 shows from frame 12");
	canvas->set_time(xsheet.time_of_frame(12));
	line = draw("outline", mouth);
	Layer::Handle art(line->get_parent_paste_canvas_layer());
	CHECK(art->get_description() == "LineArt" && parent_name(art) == "2", "tools draw in the exposed drawing");
}

//! T5.3: a deformer created over a drawing, under a moved Peg.
static void test_create_deformer()
{
	Canvas::Handle canvas = Canvas::create();
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	Layer::Handle graph_layer = model.create_node_graph_layer("Rig");
	const String arm_id = model.add_node("drawing", "Arm", 0.0, 0.0);
	const String peg_id = model.add_node("peg", "Peg", 0.0, 0.0, "", "", arm_id);
	Layer::Handle arm = model.find_layer_for_node(arm_id);
	Layer::Handle peg = model.find_layer_for_node(peg_id);
	Transformation moved;
	moved.offset = Vector(1.0, 0.0);
	CHECK(ci->change_value(ValueDesc(peg, "transformation"), ValueBase(moved)), "moved the Peg");
	canvas->set_time(Time(1.0)); // layers read animated values when the time is set
	auto parent_of = [&](const String& id) {
		const std::vector<LullabyGraphLink> links = model.graph().incoming_links(id, "transform");
		return links.empty() ? String() : links.front().from;
	};
	auto curve_of = [](const Layer::Handle& layer, const String& param) {
		return (*layer->dynamic_param_list().find(param)->second)(Time(1.0)).get_list_of(BLinePoint());
	};

	std::vector<Point> points = { Point(1.0, 0.0), Point(2.0, 0.0), Point(3.0, 0.0) };
	CHECK(model.add_deformer(graph_layer, points).empty(), "no deformer without a drawing");
	const String id = model.add_deformer(arm, points);
	Layer::Handle deformer = model.find_layer_for_node(id);
	CHECK(deformer && deformer->get_canvas() == arm->get_canvas(), "deformer is beside the drawing");
	CHECK(parent_of(arm_id) == id && parent_of(id) == peg_id, "deformer is between the drawing and the Peg");
	std::vector<BLinePoint> rest = curve_of(deformer, "rest_bline"), pose = curve_of(deformer, "deform_bline");
	CHECK(rest.size() == 3 && pose.size() == 3 && (rest[1].get_vertex() - Point(1.0, 0.0)).mag() < 1e-6,
	      "points are stored in the space of the Peg");
	CHECK((NodeViewModel::get_rest_points(deformer)[1] - points[1]).mag() < 1e-6, "rest points read back in scene space");

	CHECK(model.move_rest_point(deformer, 1, Point(2.0, 0.5)), "moved the elbow at rest");
	CHECK((curve_of(deformer, "deform_bline")[1].get_vertex() - Point(1.0, 0.5)).mag() < 1e-6, "pose follows the rest while equal");
	CHECK(instance->undo() && (curve_of(deformer, "rest_bline")[1].get_vertex() - Point(1.0, 0.0)).mag() < 1e-6
	      && (curve_of(deformer, "deform_bline")[1].get_vertex() - Point(1.0, 0.0)).mag() < 1e-6, "one undo restores both");

	const String second = model.add_deformer(arm, points);
	CHECK(parent_of(arm_id) == id && parent_of(id) == second && parent_of(second) == peg_id, "a second deformer goes under the Peg");
	const std::vector<Layer::Handle> chain = NodeViewModel::find_deformers(graph_layer)[arm];
	CHECK(chain.size() == 2 && chain[0] == deformer, "closest deformer first");
	CHECK(model.remove_nodes(std::vector<String>(1, id)) && parent_of(arm_id) == second, "removing a deformer keeps the chain");
	CHECK(model.remove_nodes(std::vector<String>(1, second)) && parent_of(arm_id) == peg_id && arm->get_canvas() != graph_layer->get_canvas(),
	      "the drawing goes back to its Peg");
	CHECK(instance->undo() && instance->undo() && instance->undo() && instance->undo(), "undo back to before the first deformer");
	model.reload();
	CHECK(parent_of(arm_id) == peg_id && !model.graph().find_node(id) && arm->get_canvas()->size() == 1, "undo removes node and layer");
}

//! T5.6: a hand at the end of a deformer follows the wrist without bending.
static void test_attached_drawing_follows_the_tip()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-3.0, 3.0));
	canvas->rend_desc().set_br(Point(3.0, -3.0));
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	Layer::Handle graph_layer = model.create_node_graph_layer("Rig");
	const String arm = model.add_node("drawing", "Arm", 0.0, 0.0);
	const String bend = model.add_deformer(model.find_layer_for_node(arm), { Point(-2.0, 0.0), Point(-1.0, 0.0), Point(0.0, 0.0) });
	canvas->set_time(Time(1.0));
	const size_t nodes = model.graph().nodes.size();
	CHECK(model.attach_drawing(arm).empty(), "only deformers hold drawings");
	const String hand = model.attach_drawing(bend);
	CHECK(!hand.empty() && instance->undo(), "attached a drawing and undid it");
	model.reload();
	CHECK(model.graph().nodes.size() == nodes && instance->redo(), "one undo removes the Peg and the drawing");
	model.reload();
	canvas->set_time(Time(2.0));

	// A hand from x = 0 to 1, in the space of its Peg, which starts at the wrist.
	Layer::Handle hand_layer = model.find_layer_for_node(hand);
	Layer::Handle box = ci->add_drawn_layer("rectangle", hand_layer->get_canvas(), hand_layer->get_depth());
	box->set_param("point1", ValueBase(Point(0.0, -0.2)));
	box->set_param("point2", ValueBase(Point(1.0, 0.2)));
	box->set_param("color", ValueBase(Color(1, 0, 0, 1)));
	const int W = 120, H = 120;
	auto red_at = [&](const Point& p) {
		return sample_world(render_canvas(canvas, W, H), W, H, canvas->rend_desc(), p).get_r() > 0.9f;
	};
	CHECK(red_at(Point(0.9, 0.0)) && !red_at(Point(0.9, 0.3)), "the hand starts at the wrist");

	// Straight up from the elbow, so the hand points up from (-1, 1).
	Layer::Handle deformer = model.find_layer_for_node(bend);
	std::vector<BLinePoint> pose(2);
	pose[0].set_vertex(Point(-1.0, 0.0));
	pose[1].set_vertex(Point(-1.0, 1.0));
	std::vector<BLinePoint> start(1);
	start[0].set_vertex(Point(-2.0, 0.0));
	pose.insert(pose.begin(), start.begin(), start.end());
	deformer->disconnect_dynamic_param("deform_bline");
	deformer->set_param("deform_bline", ValueBase(pose));
	CHECK(red_at(Point(-1.0, 1.9)) && red_at(Point(-1.15, 1.5)) && !red_at(Point(0.9, 0.0)), "the hand follows and turns with the wrist");
	CHECK(!red_at(Point(-1.3, 1.5)) && !red_at(Point(-1.0, 2.1)), "the hand keeps its shape");
	const Point tip = NodeViewModel::get_tip_matrix(deformer).get_transformed(Point(1.0, 0.0));
	CHECK((tip - Point(-1.0, 2.0)).mag() < 1e-6, "handles use the same move");

	// A deformer clicked over the moved hand lands in its space.
	const String fingers = model.add_deformer(hand_layer, { Point(-1.0, 1.0), Point(-1.0, 2.0) });
	const std::vector<Point> points = NodeViewModel::get_rest_points(model.find_layer_for_node(fingers));
	CHECK(points.size() == 2 && (points[1] - Point(-1.0, 2.0)).mag() < 1e-6, "rest points read back in scene space");
	CHECK(red_at(Point(-1.0, 1.9)), "an unbent deformer changes nothing");
}

//! T5.7: one click paints an area closed by lines, with gaps, up to the middle of the lines.
static void test_paint_bucket()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-3.0, 3.0));
	canvas->rend_desc().set_br(Point(3.0, -3.0));
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	model.create_node_graph_layer("Rig");
	Layer::Handle face = model.find_layer_for_node(model.add_node("drawing", "Face", 0.0, 0.0));
	ArtLayers::set_current(ArtLayers::AUTO);

	// A round stroke, from one angle to another, made of short straight pieces.
	auto add_arc = [&](const Point& center, Real radius, Real from, Real to) {
		std::vector<BLinePoint> points;
		for (int i = 0; i <= 48; ++i) {
			const Angle a = Angle::deg(from + (to - from)*i/48);
			BLinePoint p;
			p.set_vertex(center + Vector(Angle::cos(a).get(), Angle::sin(a).get())*radius);
			p.set_width(1.0);
			p.set_tangent(Vector(0.0, 0.0));
			points.push_back(p);
		}
		Layer::Handle line = ci->add_drawn_layer("outline", face->get_canvas(), face->get_depth());
		line->disconnect_dynamic_param("bline"); // new outlines come with a default curve
		line->disconnect_dynamic_param("width");
		line->set_param("bline", ValueBase(points));
		line->set_param("width", ValueBase(Real(0.1)));
		line->set_param("color", ValueBase(Color(0, 0, 0, 1)));
	};
	add_arc(Point(0.0, 0.0), 2.0, 5.0, 178.0); // two strokes with gaps of up to 0.2
	add_arc(Point(0.0, 0.0), 2.0, 182.0, 360.0);
	add_arc(Point(0.5, 0.5), 0.5, 0.0, 360.0); // an eye
	canvas->set_time(Time(1.0));

	const Color red(1, 0, 0, 1), green(0, 1, 0, 1);
	const int W = 240, H = 240;
	auto at = [&](const Point& p) { return sample_world(render_canvas(canvas, W, H), W, H, canvas->rend_desc(), p); };
	auto count = [&](const Color& color) {
		int n = 0;
		for (const Color& c : render_canvas(canvas, W, H))
			n += c.get_a() > 0.9f && std::fabs(c.get_r() - color.get_r()) < 0.1f && std::fabs(c.get_g() - color.get_g()) < 0.1f;
		return n;
	};

	CHECK(PaintBucket::fill(*ci, face, Point(-1.0, 0.0), 0.02, red) == PaintBucket::OPEN, "a wide gap leaves the area open");
	CHECK(PaintBucket::fill(*ci, face, Point(2.5, 2.5), 0.3, red) == PaintBucket::OPEN, "outside is open");
	CHECK(PaintBucket::fill(*ci, face, Point(-1.0, 0.0), 0.3, red) == PaintBucket::PAINTED, "painted the face");
	CHECK(at(Point(-1.0, 0.0)).get_r() > 0.9f && at(Point(0.0, -1.9)).get_r() > 0.9f, "the face is red up to the line");
	CHECK(at(Point(0.5, 0.5)).get_a() < 0.1f && at(Point(2.3, 0.1)).get_a() < 0.1f, "the eye and the outside stay empty");
	for (int i = 0; i < 72; ++i) {
		const Angle a = Angle::deg(i*5.0);
		const Vector d(Angle::cos(a).get(), Angle::sin(a).get());
		CHECK(at(d*1.93).get_a() > 0.95f && at(Point(0.5, 0.5) + d*0.57).get_a() > 0.95f, "no light border beside the lines");
	}
	// Ring of radius 1.95 without the eye of radius 0.55, in pixels of 0.025.
	const Real expected = 3.14159265*(1.95*1.95 - 0.55*0.55)/(0.025*0.025);
	CHECK(std::fabs(count(red) - expected) < expected*0.03, "painted area has the right size");

	CHECK(PaintBucket::fill(*ci, face, Point(0.5, 0.5), 0.3, green) == PaintBucket::PAINTED && at(Point(0.5, 0.5)).get_g() > 0.9f, "painted the eye");
	CHECK(PaintBucket::fill(*ci, face, Point(-1.0, 0.0), 0.3, green) == PaintBucket::RECOLORED, "painting again changes the color");
	canvas->set_time(Time(2.0));
	CHECK(count(red) == 0, "the face is green");
	CHECK(instance->undo() && instance->undo() && instance->undo(), "undo");
	CHECK(count(red) == 0 && count(green) == 0, "undo removes the paint");
}

//! T6.1: copies of a limb, mirrored or sharing its drawings.
static void test_copy_nodes()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-3.0, 3.0));
	canvas->rend_desc().set_br(Point(3.0, -3.0));
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	Layer::Handle graph_layer = model.create_node_graph_layer("Rig");
	Canvas::Handle sub = Layer_PasteCanvas::Handle::cast_dynamic(graph_layer)->get_sub_canvas();
	ArtLayers::set_current(ArtLayers::AUTO);
	auto add_box = [&](const String& node, const Point& a, const Point& b, const Color& color) {
		Layer::Handle drawing = model.find_layer_for_node(node);
		Layer::Handle box = ci->add_drawn_layer("rectangle", drawing->get_canvas(), drawing->get_depth());
		box->set_param("point1", ValueBase(a));
		box->set_param("point2", ValueBase(b));
		box->set_param("color", ValueBase(color));
		return box;
	};
	const int W = 120, H = 120;
	auto at = [&](const Point& p) { return sample_world(render_canvas(canvas, W, H), W, H, canvas->rend_desc(), p); };
	auto move = [&](const String& node, const Vector& offset) {
		Transformation t;
		t.offset = offset;
		Layer::Handle layer = model.find_layer_for_node(node);
		layer->disconnect_dynamic_param("transformation");
		layer->set_param("transformation", ValueBase(t));
	};

	// Body Peg at x = 0.5 with an arm (own Peg, deformer, hand at the tip) that goes left to right.
	const Color red(1, 0, 0, 1), green(0, 1, 0, 1);
	const String body = model.add_node("peg", "Body", 0.0, 0.0);
	const String arm = model.add_node("drawing", "Arm", 0.0, 0.0, String(), String(), body);
	const String arm_peg = model.add_node("peg", "Arm-P", 0.0, 0.0, String(), String(), arm);
	move(body, Vector(0.5, 0.0));
	Layer::Handle arm_box = add_box(arm, Point(0.5, -0.2), Point(1.5, 0.2), red);
	canvas->set_time(Time(1.0));
	const String bend = model.add_deformer(model.find_layer_for_node(arm), { Point(1.0, 0.0), Point(2.0, 0.0) });
	const String hand = model.attach_drawing(bend);
	const String hand_peg = model.graph().incoming_links(hand, "transform").front().from;
	add_box(hand, Point(0.0, -0.1), Point(0.4, 0.1), green);
	CHECK(at(Point(1.5, 0.0)).get_r() > 0.9f && at(Point(2.2, 0.0)).get_g() > 0.9f, "arm and hand");

	const size_t nodes = model.graph().nodes.size(), layers = sub->size();
	const std::vector<String> limb = { arm_peg, bend, arm, hand_peg, hand };
	const std::vector<String> mirrored = model.copy_items(limb, NodeViewModel::COPY_MIRROR);
	CHECK(mirrored.size() == 6 && model.graph().nodes.size() == nodes + 6, "mirrored the limb below one new Peg");
	canvas->set_time(Time(2.0));
	// Flipped around the body Peg, at x = 0.5.
	CHECK(at(Point(-0.5, 0.0)).get_r() > 0.9f && at(Point(-1.2, 0.0)).get_g() > 0.9f, "the copy is on the other side");
	CHECK(at(Point(1.5, 0.0)).get_r() > 0.9f && at(Point(2.2, 0.0)).get_g() > 0.9f, "the original stays");
	Layer::Handle new_arm = model.find_layer_for_node(arm + "_1");
	CHECK(new_arm && new_arm != model.find_layer_for_node(arm) && new_arm->get_canvas() ==
	      Layer_PasteCanvas::Handle::cast_dynamic(model.find_layer_for_node(arm_peg + "_1"))->get_sub_canvas(), "new layers, nested in the new Peg");
	arm_box->set_param("color", ValueBase(Color(0, 0, 1, 1)));
	CHECK(at(Point(1.5, 0.0)).get_b() > 0.9f && at(Point(-0.5, 0.0)).get_r() > 0.9f, "a duplicate has its own drawings");
	CHECK(instance->undo(), "undo the mirror");
	model.reload();
	CHECK(model.graph().nodes.size() == nodes && sub->size() == layers && at(Point(-0.5, 0.0)).get_a() < 0.1f, "one undo removes the copy");

	// Only the arm, without the hand that hangs from it.
	CHECK(model.copy_items({ arm_peg, bend, arm }, NodeViewModel::COPY_DUPLICATE).size() == 3, "duplicated a part");
	CHECK(Layer_PasteCanvas::Handle::cast_dynamic(model.find_layer_for_node(arm_peg + "_1"))->get_sub_canvas()->size() == 2, "the hand was left out");
	CHECK(instance->undo(), "undo the duplicate");
	model.reload();

	// A clone shows the same drawing in another place.
	CHECK(model.copy_items({ arm_peg, bend, arm }, NodeViewModel::COPY_CLONE).size() == 3, "pasted a clone");
	move(arm_peg + "_1", Vector(0.0, -2.0));
	CHECK(model.find_layer_for_node(arm + "_1") == model.find_layer_for_node(arm), "the clone uses the same drawing");
	CHECK(at(Point(1.5, -2.0)).get_b() > 0.9f && at(Point(1.5, 0.0)).get_b() > 0.9f, "both show up");
	CHECK(model.remove_nodes({ arm_peg, bend, arm }), "removed the original");
	CHECK(at(Point(1.5, -2.0)).get_b() > 0.9f && at(Point(1.5, 0.0)).get_b() < 0.1f, "the clone keeps the drawing");
	CHECK(model.find_layer_for_node(arm + "_1")->get_canvas() ==
	      Layer_PasteCanvas::Handle::cast_dynamic(model.find_layer_for_node(arm_peg + "_1"))->get_sub_canvas(), "and takes its layer");
	CHECK(instance->undo() && at(Point(1.5, 0.0)).get_b() > 0.9f, "undo the removal");
	model.reload();

	// A group box is copied with everything inside.
	CHECK(instance->undo(), "undo the clone");
	model.reload();
	CHECK(model.group_selection(limb, "Limb"), "grouped");
	const std::vector<String> box = model.copy_items({ "__grp__:Limb" }, NodeViewModel::COPY_DUPLICATE);
	CHECK(box.size() == 1 && box[0] == "__grp__:Limb_1" && model.nodes_of_items(box).size() == 5, "copied the group");
	CHECK(model.remove_nodes(model.nodes_of_items(box)) && !model.graph().find_group_pos("Limb_1") && sub->size() == layers, "removed the copied group");
}

//! T6.1: nodes go in and out of wires.
static void test_rewire_nodes()
{
	Canvas::Handle canvas = Canvas::create();
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	model.create_node_graph_layer("Rig");
	const String a = model.add_node("drawing", "A", 0.0, 0.0);
	const String b = model.add_node("drawing", "B", 200.0, 0.0);
	const String c = model.add_node("drawing", "C", 400.0, 0.0);
	const String composite = model.graph().outgoing_links(a, "image").front().to;
	auto inputs = [&](const String& id, const String& kind) {
		String list;
		for (const LullabyGraphLink& l : model.graph().incoming_links(id, kind))
			list += l.from + " ";
		return list;
	};
	CHECK(inputs(composite, "image") == "A B C ", "three drawings");

	LullabyGraphLink wire = model.graph().outgoing_links(b, "image").front();
	const String blur = model.add_node_on_link("effect", "Blur", 200.0, 50.0, "blur", wire);
	CHECK(inputs(composite, "image") == "A Blur C " && inputs(blur, "image") == "B ", "the effect went into the wire, at the same port");
	CHECK(model.add_node_on_link("peg", "P", 0.0, 0.0, "", wire).empty(), "a Peg does not fit in an image wire");
	wire = model.graph().outgoing_links(c, "image").front();
	CHECK(!model.can_insert(blur, model.graph().outgoing_links(b, "image").front()) && model.can_insert(blur, wire), "not into its own wire");
	CHECK(model.rewire_node(blur, Point(400.0, 50.0), &wire), "moved to another wire");
	CHECK(inputs(composite, "image") == "A B Blur " && inputs(blur, "image") == "C ", "the old wire closed");
	CHECK(instance->undo(), "undo the move");
	model.reload();
	CHECK(inputs(composite, "image") == "A Blur C ", "one undo");
	CHECK(model.rewire_node(blur, Point(600.0, 50.0)) && inputs(composite, "image") == "A B C " && inputs(blur, "image").empty(), "detached");
	CHECK(instance->undo(), "undo the detach");
	model.reload();
	CHECK(model.remove_nodes({ blur }) && inputs(composite, "image") == "A B C ", "removing closes the wire");

	const String joined = model.add_composite({ a, b });
	CHECK(inputs(composite, "image") == joined + " C " && inputs(joined, "image") == "A B ", "a new Composite takes the place of its drawings");
	CHECK(model.remove_nodes({ joined }) && inputs(composite, "image") == "A B C ", "and gives it back");

	const std::vector<LullabyGraphLink> all = model.graph().incoming_links(composite, "image");
	CHECK(model.disconnect_links(all) && inputs(composite, "image").empty() && instance->undo(), "cut three wires in one step");
	model.reload();
	CHECK(inputs(composite, "image") == "A B C ", "undo the cut");

	const String top = model.add_node("peg", "Top", 0.0, -200.0);
	CHECK(model.connect_links({ { top, 0, a, 0, "transform" }, { top, 0, b, 0, "transform" } }), "one Peg for two drawings");
	wire = model.graph().outgoing_links(top, "transform").front();
	const String middle = model.add_node_on_link("peg", "Middle", 0.0, -100.0, "", wire);
	CHECK(inputs(a, "transform") == "Middle " && inputs(middle, "transform") == "Top ", "a Peg went into the wire");
	CHECK(model.find_layer_for_node(a)->get_canvas() ==
	      Layer_PasteCanvas::Handle::cast_dynamic(model.find_layer_for_node(middle))->get_sub_canvas(), "with the layer of the drawing");
	CHECK(model.remove_nodes({ middle }) && inputs(a, "transform") == "Top ", "removing a Peg keeps the chain");
}

//! T6.2: effects keep their parameters in a layer, where they can be animated.
static void test_node_properties()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-3.0, 3.0));
	canvas->rend_desc().set_br(Point(3.0, -3.0));
	canvas->add_value_node(ValueNode_Const::create(Color(0.2f, 0.6f, 0.1f, 1.0f)), "leaf");
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	Layer::Handle graph_layer = model.create_node_graph_layer("Rig");
	ArtLayers::set_current(ArtLayers::AUTO);
	const String drawing = model.add_node("drawing", "Box", 0.0, 0.0);
	Layer::Handle box_drawing = model.find_layer_for_node(drawing);
	Layer::Handle box = ci->add_drawn_layer("rectangle", box_drawing->get_canvas(), box_drawing->get_depth());
	for (const char* param : { "point1", "point2", "color" })
		box->disconnect_dynamic_param(param);
	box->set_param("point1", ValueBase(Point(-1.0, -1.0)));
	box->set_param("point2", ValueBase(Point(1.0, 1.0)));
	box->set_param("color", ValueBase(Color(1, 0, 0, 1)));
	const int W = 62, H = 62; // with 60, a shadow at 0.15 is half a pixel away and rounding decides where it goes
	const LullabyNodeGraph plain = model.graph();
	const LullabyGraphLink wire = plain.outgoing_links(drawing, "image").front();

	// Nodes of older scenes, without a layer, look the same after they get one.
	struct Old { String type, effect; std::map<String, String> params; Real opacity; bool inverted; };
	const std::vector<Old> olds = {
		{ "effect", "blur", {}, 1.0, false },
		{ "effect", "blur", { { "radius", "0.3" } }, 1.0, false },
		{ "effect", "opacity", {}, 0.4, false },
		{ "effect", "glow", {}, 1.0, false },
		{ "effect", "glow", { { "color", "#40FF20" }, { "intensity", "0.5" }, { "glow_only", "true" } }, 1.0, false },
		{ "effect", "drop_shadow", {}, 1.0, false },
		{ "effect", "drop_shadow", { { "color", "leaf" }, { "offset_x", "0.6" }, { "shadow_only", "1" } }, 0.8, false },
		{ "effect", "tone", {}, 1.0, false },
		{ "effect", "highlight", { { "opacity", "0.9" } }, 1.0, true },
		{ "effect", "colour_override", { { "overrides", "#FF0000:#00FF00" } }, 1.0, false },
		{ "cutter", "", {}, 1.0, true },
	};
	for (const Old& old : olds) {
		LullabyNodeGraph g = plain;
		LullabyGraphNode n;
		n.id = n.name = "Old";
		n.type = old.type;
		n.effect_type = old.effect;
		n.params = old.params;
		n.opacity = old.opacity;
		n.inverted = old.inverted;
		g.add_node(n);
		g.remove_link(wire.from, wire.from_port, wire.to, wire.to_port, wire.kind);
		g.add_link({ drawing, 0, "Old", 0, "image" });
		g.add_link({ "Old", 0, wire.to, 0, "image" });
		graph_layer->set_param("graph_xml", ValueBase(g.to_xml()));
		model.reload();
		const std::vector<Color> before = render_canvas(canvas, W, H);
		Layer::Handle layer = model.open_properties("Old");
		CHECK(layer && layer == model.open_properties("Old") && layer == model.find_layer_for_node("Old"), "one layer per node: " + old.effect);
		const std::vector<Color> after = render_canvas(canvas, W, H);
		auto difference = [&before](const std::vector<Color>& image) {
			Real most = 0.0;
			for (size_t i = 0; i < before.size(); ++i)
				most = std::max(most, Real(std::max(
					std::fabs(before[i].get_a() - image[i].get_a()), std::fabs(before[i].get_g()*before[i].get_a() - image[i].get_g()*image[i].get_a()))));
			return most;
		};
		CHECK(difference(after) < 1e-5, "same look with the layer: " + old.type + " " + old.effect);
		{
			const String file = "test_node_properties_tmp.sif";
			String errors, warnings;
			const FileSystem::Identifier identifier = FileSystemNative::instance()->get_identifier(file);
			CHECK(save_canvas(identifier, canvas, false), "save the scene");
			Canvas::Handle loaded = open_canvas_as(identifier, file, errors, warnings);
			CHECK(loaded && errors.empty() && warnings.empty(), "open the scene: " + errors + warnings);
			if (loaded) {
				loaded->rend_desc() = canvas->rend_desc(); // the file does not keep which sizes are linked
				CHECK(difference(render_canvas(loaded, W, H)) < 1e-3, "same look after saving: " + old.type + " " + old.effect);
			}
			FileSystemNative::instance()->file_remove(file);
		}
		CHECK(instance->undo() && model.reload() && !model.find_layer_for_node("Old"), "undo the properties");
	}
	graph_layer->set_param("graph_xml", ValueBase(plain.to_xml()));
	model.reload();

	// New effects have the layer from the start. It can be animated, disabled, copied and removed.
	const String fade = model.add_node_on_link("effect", "Fade", 0.0, 50.0, "opacity", wire);
	Layer::Handle layer = model.find_layer_for_node(fade);
	CHECK(layer && layer->get_name() == "lullaby_node_params", "a new effect has its layer");
	ValueNode_Animated::Handle keys = ValueNode_Animated::create(type_real);
	keys->new_waypoint(Time(0.0), ValueBase(Real(1.0)));
	keys->new_waypoint(Time(1.0), ValueBase(Real(0.0)));
	for (Waypoint& w : keys->editable_waypoint_list()) {
		w.set_before(INTERPOLATION_LINEAR);
		w.set_after(INTERPOLATION_LINEAR);
	}
	layer->connect_dynamic_param("opacity", ValueNode::LooseHandle(keys));
	auto alpha = [&](Real time) { return render_canvas(canvas, W, H, Time(time))[(H/2)*W + W/2].get_a(); };
	CHECK(std::fabs(alpha(0.0) - 1.0) < 0.01 && std::fabs(alpha(0.25) - 0.75) < 0.01 && alpha(1.0) < 0.01, "the keyframes drive the opacity");
	CHECK(model.copy_items({ fade }, NodeViewModel::COPY_DUPLICATE).size() == 1 && model.find_layer_for_node(fade + "_1")
	      && model.find_layer_for_node(fade + "_1") != layer, "a duplicated effect has its own layer");
	CHECK(instance->undo() && model.reload(), "undo the copy");
	layer->set_param("enabled", ValueBase(false));
	CHECK(std::fabs(alpha(1.0) - 1.0) < 0.01, "a disabled effect lets the image through");
	const int layers = layer->get_canvas()->size();
	CHECK(model.remove_nodes({ fade }) && Layer_PasteCanvas::Handle::cast_dynamic(graph_layer)->get_sub_canvas()->size() == layers - 1, "the layer goes with the node");
}

//! T5.4: the lines of two pieces disappear where they meet, in any pose.
static void test_quick_joint()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-3.0, 3.0));
	canvas->rend_desc().set_br(Point(3.0, -3.0));
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	model.create_node_graph_layer("Rig");
	ArtLayers::set_current(ArtLayers::AUTO);

	// A red limb with a black line at the end that meets the other one.
	auto add_box = [&](const Layer::Handle& drawing, ArtLayers::Art art, const Point& p1, const Point& p2, const Color& color) {
		ArtLayers::set_current(art);
		Layer::Handle box = ci->add_drawn_layer("rectangle", drawing->get_canvas(), drawing->get_depth());
		box->set_param("point1", ValueBase(p1));
		box->set_param("point2", ValueBase(p2));
		box->set_param("color", ValueBase(color));
		ArtLayers::set_current(ArtLayers::AUTO);
	};
	const Color red(1, 0, 0, 1), black(0, 0, 0, 1);
	const String upper = model.add_node("drawing", "Upper", 0.0, 0.0);
	const String lower = model.add_node("drawing", "Lower", 130.0, 0.0);
	Layer::Handle upper_layer = model.find_layer_for_node(upper), lower_layer = model.find_layer_for_node(lower);
	add_box(upper_layer, ArtLayers::COLOR_ART, Point(-2.0, -0.6), Point(0.6, 0.6), red);
	add_box(upper_layer, ArtLayers::LINE_ART, Point(0.4, -0.6), Point(0.6, 0.6), black);
	add_box(lower_layer, ArtLayers::COLOR_ART, Point(-0.5, -0.6), Point(2.0, 0.6), red);
	add_box(lower_layer, ArtLayers::LINE_ART, Point(-0.5, -0.6), Point(-0.3, 0.6), black);
	add_box(lower_layer, ArtLayers::LINE_ART, Point(1.8, -0.6), Point(2.0, 0.6), black);

	const int W = 120, H = 120;
	auto red_at = [&](const Point& p) {
		return sample_world(render_canvas(canvas, W, H), W, H, canvas->rend_desc(), p).get_r() > 0.9f;
	};
	CHECK(!red_at(Point(-0.4, 0.0)), "the line shows before the joint");
	CHECK(model.add_quick_joint(std::vector<String>(2, upper)).empty(), "a joint needs two drawings");
	const String patch = model.add_quick_joint({ lower, upper });
	CHECK(!patch.empty() && red_at(Point(-0.4, 0.0)) && red_at(Point(0.5, 0.0)), "no line at the joint");
	CHECK(!red_at(Point(1.9, 0.0)), "lines away from the joint stay");

	Transformation bent;
	bent.angle = Angle::deg(90.0);
	CHECK(ci->change_value(ValueDesc(lower_layer, "transformation"), ValueBase(bent)), "bent the limb");
	canvas->set_time(Time(1.0));
	CHECK(red_at(Point(0.0, -0.4)), "no line at the joint when bent");
	CHECK(!red_at(Point(0.0, 1.9)), "the far line followed the limb");

	const String third = model.add_node("drawing", "Hand", 260.0, 0.0);
	CHECK(!model.add_quick_joint({ lower, third }).empty(), "a drawing can have two joints");
	CHECK(instance->undo() && instance->undo() && instance->undo() && instance->undo(), "undo");
	model.reload();
	CHECK(!model.graph().find_node(patch) && !red_at(Point(-0.4, 0.0)), "one undo removes the joint");
}

static void test_stage_selection()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-4.0, 4.0));
	canvas->rend_desc().set_br(Point(4.0, -4.0));
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	model.create_node_graph_layer();

	auto add_box = [&](const String& drawing, const Point& p1, const Point& p2) {
		ArtLayers::set_current(ArtLayers::COLOR_ART);
		Layer::Handle layer = model.find_layer_for_node(drawing);
		Layer::Handle box = ci->add_drawn_layer("rectangle", layer->get_canvas(), layer->get_depth());
		box->set_param("point1", ValueBase(p1));
		box->set_param("point2", ValueBase(p2));
		ArtLayers::set_current(ArtLayers::AUTO);
	};
	auto layer_of = [&](const String& id) { return model.find_layer_for_node(id); };
	auto hit = [&](const Point& p) { return canvas->find_layer(ContextParams(), p); };

	// ArmPeg > Arm and HandPeg > Hand
	const String arm_peg = model.add_node("peg", "ArmPeg", 0.0, -100.0);
	const String arm = model.add_node("drawing", "Arm", -50.0, 0.0, "", "", arm_peg);
	const String hand_peg = model.add_node("peg", "HandPeg", 50.0, -50.0);
	CHECK(model.connect_ports(arm_peg, 0, hand_peg, 0, "transform"), "the hand follows the arm");
	const String hand = model.add_node("drawing", "Hand", 50.0, 0.0, "", "", hand_peg);
	add_box(arm, Point(-1.0, -0.5), Point(1.0, 0.5));
	add_box(hand, Point(0.5, -0.5), Point(2.0, 0.5));

	CHECK(hit(Point(0.0, 0.0)) == layer_of(arm), "a click gives the drawing");
	CHECK(hit(Point(1.8, 0.0)) == layer_of(hand), "a click on the other drawing");
	const Layer::Handle front = hit(Point(0.8, 0.0));
	const String composite = model.graph().outgoing_links(arm, "image").front().to;
	CHECK(model.reorder_composite_input(composite, 0, 1), "changed the order");
	CHECK(front && hit(Point(0.8, 0.0)) && hit(Point(0.8, 0.0)) != front, "a click follows the order of the Composite");
	CHECK(!hit(Point(3.0, 3.0)), "nothing there");

	typedef NodeViewModel M;
	auto go = [&](const String& from, M::Relation relation, bool skip = true) {
		const M::LayerList found = M::find_related({ layer_of(from) }, relation, skip);
		return found.empty() ? Layer::Handle() : found.front();
	};
	CHECK(go(hand, M::RELATION_PARENT) == layer_of(hand_peg), "parent of a drawing");
	CHECK(go(hand_peg, M::RELATION_PARENT) == layer_of(arm_peg), "parent of a Peg");
	CHECK(!go(arm_peg, M::RELATION_PARENT), "the top has no parent");
	CHECK(go(arm_peg, M::RELATION_CHILD) == layer_of(arm), "the child on the left");
	CHECK(go(arm, M::RELATION_NEXT) == layer_of(hand_peg) && go(hand_peg, M::RELATION_NEXT) == layer_of(arm), "siblings go around");
	CHECK(M::find_related({ layer_of(arm), layer_of(hand) }, M::RELATION_PARENT).size() == 2, "parents of several drawings");

	// Two Pegs that are not related turn together around the dragged one.
	const String hat_peg = model.add_node("peg", "HatPeg", 200.0, -100.0);
	model.add_node("drawing", "Hat", 200.0, 0.0, "", "", hat_peg);
	Transformation away;
	away.offset = Vector(2.0, 0.0);
	CHECK(ci->change_value(ValueDesc(layer_of(hat_peg), "transformation"), ValueBase(away)), "moved the hat");
	canvas->set_time(Time(0.0));
	auto read = [&](const String& id) { return ValueDesc(layer_of(id), "transformation").get_value(Time(0.0)).get(Transformation()); };
	Transformation turned;
	turned.angle = Angle::deg(90.0);
	CHECK(!M::transform_together(*ci, layer_of(arm_peg), turned, { layer_of(arm_peg) }), "a Peg alone takes the usual path");
	CHECK(M::transform_together(*ci, layer_of(arm_peg), turned, { layer_of(arm_peg), layer_of(hat_peg), layer_of(hand_peg) }), "turned together");
	CHECK((read(hat_peg).offset - Vector(0.0, 2.0)).mag() < 1e-5 && std::fabs(Angle::deg(read(hat_peg).angle).get() - 90.0) < 1e-3, "the hat went around");
	CHECK(std::fabs(Angle::deg(read(arm_peg).angle).get() - 90.0) < 1e-3, "the dragged Peg turned");
	CHECK(read(hand_peg).is_identity(), "a selected child only follows");
	CHECK(instance->undo() && read(hat_peg).offset[0] > 1.9 && read(arm_peg).is_identity(), "one undo");
	canvas->set_time(Time(0.0));

	// Harmony rigs hang Pegs on drawings, here a mirrored one.
	const String mirror = model.add_node("drawing", "Mirror", 400.0, -200.0);
	const String hung_peg = model.add_node("peg", "HungPeg", 400.0, -100.0);
	CHECK(model.connect_ports(mirror, 0, hung_peg, 0, "transform"), "hung a Peg on a drawing");
	Transformation flip;
	flip.scale = Vector(-1.0, 1.0);
	CHECK(ci->change_value(ValueDesc(layer_of(mirror), "transformation"), ValueBase(flip))
	   && ci->change_value(ValueDesc(layer_of(hung_peg), "transformation"), ValueBase(away)), "mirrored");
	canvas->set_time(Time(0.0));
	CHECK(M::transform_together(*ci, layer_of(arm_peg), turned, { layer_of(arm_peg), layer_of(hung_peg) }), "turned a mirrored Peg");
	CHECK((read(hung_peg).offset - Vector(0.0, -2.0)).mag() < 1e-5 && std::fabs(Angle::deg(read(hung_peg).angle).get() + 90.0) < 1e-3, "angles are mirrored too");
	CHECK(instance->undo(), "undo");
	canvas->set_time(Time(0.0));

	// Clicks go through a Selection Lock, until it is turned off.
	const LullabyGraphLink wire = model.graph().outgoing_links(hand, "image").front();
	const String lock = model.add_node_on_link("effect", "Lock", 50.0, 50.0, "selection_lock", wire);
	CHECK(!lock.empty() && hit(Point(0.8, 0.0)) == layer_of(arm) && !hit(Point(1.8, 0.0)), "locked");
	CHECK(sample_world(render_canvas(canvas, 80, 80), 80, 80, canvas->rend_desc(), Point(1.8, 0.0)).get_a() > 0.9f, "still visible");
	CHECK(model.toggle_node_enabled(lock) && hit(Point(1.8, 0.0)) == layer_of(hand), "unlocked");

	// A click does not hit what a Cutter hides.
	const String mask = model.add_node("drawing", "Mask", 300.0, 0.0);
	add_box(mask, Point(1.5, -1.0), Point(3.0, 1.0));
	CHECK(model.disconnect_link(model.graph().outgoing_links(mask, "image").front()), "the mask is not in the picture");
	const String cutter = model.add_node_on_link("cutter", "Cutter", 50.0, 80.0, "", model.graph().outgoing_links(lock, "image").front());
	CHECK(!cutter.empty() && model.connect_ports(mask, 0, cutter, 1, "image"), "added a Cutter");
	CHECK(!hit(Point(1.8, 0.0)) && hit(Point(1.2, 0.0)) == layer_of(hand), "only the part that shows");
}

static void test_groups_and_ports()
{
	Canvas::Handle canvas = Canvas::create();
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	model.create_node_graph_layer("Rig");
	const String root = model.add_node("peg", "Master", 0.0, -300.0);
	const String other = model.add_node("peg", "Other", 300.0, -300.0);
	const String peg = model.add_node("peg", "ArmPeg", 0.0, -200.0);
	const String arm = model.add_node("drawing", "Arm", 0.0, -100.0, "", "", peg);
	const String hand = model.add_node("drawing", "Hand", 120.0, -100.0, "", "", peg);
	model.connect_ports(root, 0, peg, 0, "transform");
	const String comp = model.add_composite({ arm, hand });
	const LullabyGraphNode* first = model.graph().find_node(comp);
	CHECK(first != nullptr, "composite of the arm");
	const std::vector<LullabyGraphLink> outs = model.graph().outgoing_links(comp, "image");
	CHECK(outs.size() == 1, "the arm goes to the main Composite");
	if (!first || outs.size() != 1)
		return;
	const String main_comp = outs.front().to;

	auto ports = [&](const String& path) { return model.graph().ports_of_group(path); };
	auto fed_by = [&](const String& from, const String& to) {
		for (const LullabyGraphLink& l : model.graph().links)
			if (l.from == from && l.to == to)
				return true;
		return false;
	};
	auto wire_between = [&](const String& a, const String& b) {
		for (const NodeViewWire& w : model.build_scene().wires)
			if (w.src_item_id == a && w.dst_item_id == b)
				return w;
		return NodeViewWire();
	};

	// A new group has a port for each thing that crosses its border.
	CHECK(model.group_selection({ peg, arm, hand, comp }, "Arm-G"), "grouped");
	const String box = "__grp__:Arm-G";
	CHECK(ports("Arm-G").size() == 2 && !ports("Arm-G")[0].is_output && ports("Arm-G")[0].kind == "transform"
	   && ports("Arm-G")[1].is_output && ports("Arm-G")[1].has_anchor(comp), "one input and one output");
	CHECK(model.graph().ports.empty(), "nothing is stored before it is needed");
	CHECK(model.rename_port("Arm-G", 0, "Shoulder") && ports("Arm-G")[0].name == "Shoulder", "named a port");

	// Wires of the closed box
	CHECK(model.disconnect_wires({ wire_between(root, box) }) && !fed_by(root, peg), "disconnected");
	CHECK(ports("Arm-G").size() == 2 && ports("Arm-G")[0].name == "Shoulder", "the port stays");
	CHECK(model.connect_items(other, 0, box, 0, "transform") && fed_by(other, peg), "connected to the port");
	CHECK(model.connect_items(root, 0, box, 0, "transform") && fed_by(root, peg) && !fed_by(other, peg), "a port takes one wire");
	CHECK(!model.connect_items(root, 0, box, 1, "transform"), "an output is not an input");
	CHECK(instance->undo() && instance->undo(), "undo");
	model.reload();
	CHECK(!fed_by(root, peg) && !fed_by(other, peg) && ports("Arm-G").size() == 2, "undo keeps the port");
	CHECK(instance->redo() && instance->redo() && model.reload() && fed_by(root, peg), "redo");

	// An effect put in the wire outside, or inside, keeps the port.
	CHECK(model.rename_port("Arm-G", 1, "Image"), "named the output");
	const String blur = model.add_node_on_link("effect", "Blur", 0.0, 50.0, "blur", wire_between(box, main_comp).orig_link);
	CHECK(fed_by(comp, blur) && fed_by(blur, main_comp) && ports("Arm-G").size() == 2, "effect outside");
	model.enter_group("Arm-G");
	const String glow = model.add_node_on_link("effect", "Glow", 0.0, 0.0, "glow", wire_between(comp, "__multi_out__").orig_link);
	CHECK(fed_by(comp, glow) && fed_by(glow, blur), "effect inside");
	CHECK(ports("Arm-G").size() == 2 && ports("Arm-G")[1].name == "Image" && ports("Arm-G")[1].has_anchor(glow), "the output follows the effect");
	CHECK(model.remove_nodes({ glow }) && ports("Arm-G").size() == 2 && ports("Arm-G")[1].has_anchor(comp)
	   && ports("Arm-G")[1].name == "Image", "and goes back");

	// Ports made inside, with the bars
	CHECK(model.connect_items(hand, 0, "__multi_out__", -1, "image") && ports("Arm-G").size() == 3, "new output from inside");
	CHECK(wire_between(hand, "__multi_out__").kind == "image", "seen before it is used");
	CHECK(model.disconnect_wires({ wire_between(hand, "__multi_out__") }) && ports("Arm-G").size() == 2, "removed from inside");
	model.exit_group();

	// Ports made outside: the choices are the nodes that can take the wire.
	const std::vector< std::vector<String> > choices = model.port_choices("Arm-G", false, "image");
	CHECK(choices.size() == 1 && choices.front() == std::vector<String>(1, comp), "the Composite takes images");
	const String extra = model.add_node("drawing", "Glove", 400.0, 0.0);
	CHECK(model.connect_items(extra, 0, box, -1, "image", choices.front()) && fed_by(extra, comp), "new input of a closed group");
	const std::vector<LullabyGraphPort> three = ports("Arm-G");
	CHECK(three.size() == 3 && three[1].name == "Image" && !three[2].is_output, "the new port is the last");
	CHECK(model.disconnect_wires({ wire_between(extra, box) }) && !fed_by(extra, comp) && ports("Arm-G").size() == 3, "free again");
	CHECK(model.connect_items(extra, 0, box, 2, "image") && fed_by(extra, comp), "back in the Composite");
	CHECK(model.move_port("Arm-G", 2, -1) == false, "no other image input to change places with");
	CHECK(model.remove_port("Arm-G", 2) && !fed_by(extra, comp) && ports("Arm-G").size() == 2, "removed the port");

	// Groups in groups, names, copies
	CHECK(model.group_selection({ box, root }, "Body-G"), "grouped a box");
	CHECK(model.graph().find_node(peg)->group == "Body-G/Arm-G" && ports("Body-G/Arm-G").size() == 2
	   && ports("Body-G/Arm-G")[0].name == "Shoulder", "the box keeps its ports");
	CHECK(ports("Body-G").size() == 1 && ports("Body-G")[0].has_anchor(comp), "the outer group has its own");
	CHECK(!model.rename_group("Body-G", "A/B") && model.rename_group("Body-G", "Torso"), "renamed a group");
	CHECK(model.graph().find_node(peg)->group == "Torso/Arm-G" && ports("Torso/Arm-G")[0].name == "Shoulder", "all paths change");
	const std::vector<String> copies = model.copy_items({ "__grp__:Torso" }, NodeViewModel::COPY_DUPLICATE);
	CHECK(copies.size() == 1 && ports(copies.front().substr(8) + "/Arm-G").size() == 2
	   && ports(copies.front().substr(8) + "/Arm-G")[0].name == "Shoulder", "copies keep the names");
	CHECK(model.ungroup("Torso") && ports("Arm-G").size() == 2 && ports("Arm-G")[1].name == "Image", "ungrouped");

	// Colors, bend points and backdrops
	CHECK(model.set_color({ box, root }, "#E596C4") && model.build_scene().find_item(box)->color == "#E596C4"
	   && model.graph().find_node(root)->color == "#E596C4", "colors");
	const Point at_root(model.graph().find_node(root)->x, model.graph().find_node(root)->y);
	const Point at_box(model.build_scene().find_item(box)->x, model.build_scene().find_item(box)->y);
	CHECK(model.set_bends(wire_between(root, box), { Point(10.0, -250.5), Point(20.0, -240.0) }), "bent a wire");
	NodeViewBackdrop bd;
	bd.title = "ARM";
	bd.x = std::min(at_root[0], at_box[0]) - 50.0;
	bd.y = std::min(at_root[1], at_box[1]) - 50.0;
	bd.width = std::fabs(at_root[0] - at_box[0]) + 100.0;
	bd.height = std::fabs(at_root[1] - at_box[1]) + 100.0;
	const int index = model.add_backdrop(bd);
	const std::vector<String> on = model.items_on_backdrop(index);
	CHECK(index >= 0 && std::count(on.begin(), on.end(), box) && std::count(on.begin(), on.end(), root), "backdrop with nodes");
	CHECK(model.move_backdrop(index, Vector(100.0, 5.0)), "moved");
	CHECK((Point(model.graph().find_node(root)->x, model.graph().find_node(root)->y) - at_root - Vector(100.0, 5.0)).mag() < 1e-3
	   && std::fabs(model.build_scene().find_item(box)->x - at_box[0] - 100.0) < 1e-3, "nodes and boxes move with it");
	const std::vector<Point> bends = wire_between(root, box).bends;
	CHECK(bends.size() == 2 && (bends[0] - Point(110.0, -245.5)).mag() < 1e-3, "bend points move with it");

	// All of it is saved, and nothing is written for a graph that does not use it.
	LullabyNodeGraph read;
	CHECK(LullabyNodeGraph::parse_xml(model.graph().to_xml(), read) && read.to_xml() == model.graph().to_xml(), "saved and read");
	CHECK(read.ports.size() == model.graph().ports.size() && read.ports_of_group("Arm-G")[0].name == "Shoulder", "ports are saved");
	CHECK(model.remove_backdrop(index) && model.graph().find_node(root), "deleted the backdrop only");
}

//! T8.2: the Timeline can leave out effects and layers of nodes that reach no output.
static void test_timeline_filters()
{
	Canvas::Handle canvas = Canvas::create();
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	NodeViewModel model(instance->find_canvas_interface(canvas));
	model.create_node_graph_layer("Rig");
	const String first = model.add_node("drawing", "First", 0, 0);
	const String second = model.add_node("drawing", "Second", 100, 0);
	const Layer::Handle first_layer = model.find_layer_for_node(first), second_layer = model.find_layer_for_node(second);
	CHECK(first_layer && second_layer, "drawings have layers");
	CHECK(model.get_unconnected_layers().empty(), "new drawings reach the output");

	std::vector<LullabyGraphLink> links;
	for (const LullabyGraphLink& link : model.graph().links)
		if (link.from == second)
			links.push_back(link);
	CHECK(!links.empty() && model.disconnect_links(links), "disconnect the second drawing");
	const std::vector<Layer::Handle> loose = model.get_unconnected_layers();
	CHECK(loose.size() == 1 && loose.front() == second_layer, "only the loose drawing is unconnected");
	CHECK(instance->undo() && model.reload() && model.get_unconnected_layers().empty(), "undo connects it again");

	CHECK(!NodeViewModel::is_effect_layer(first_layer), "a drawing is not an effect");
	CHECK(!NodeViewModel::is_effect_layer(Layer::Handle()), "no layer is not an effect");
	CHECK(!NodeViewModel::is_effect_layer(Layer::create("sound")), "sound is not an effect");
	CHECK(NodeViewModel::is_effect_layer(Layer::create("translate")), "a transformation layer is an effect");
}

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfigapp::Main main_app(root_path);

	test_nodes_create_and_keep_their_layers();
	test_drawing_tools_use_art_layers();
	test_create_deformer();
	test_stage_selection();
	test_groups_and_ports();
	test_quick_joint();
	test_timeline_filters();
	test_node_properties();
	test_copy_nodes();
	test_rewire_nodes();
	test_paint_bucket();
	test_attached_drawing_follows_the_tip();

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
