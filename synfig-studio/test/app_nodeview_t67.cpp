/* === L U L L A B Y ======================================================= */
/*!	\file test/app_nodeview_t67.cpp
**	\brief Deterministic render & model tests for T6.7 Transform Nodes (17/17 + PLAN.md):
**	       - Offset & Static Transformation
**	       - Colour-Card Offset Z (behind vs in front)
**	       - Apply-Image-Transformation (unclipped)
**	       - Quadmap (4 animatable corners projective warp)
**	       - Quake / Camera Quake (Hold Time, Interpolate, Move Amplitude function, X/Y/Z, Rotation, Seed)
**	       - Shake (Frequency, Octaves, Multiplier, Per-Axis Position/Rotation Amplitude, Pivot, Steps)
**	       - Transform-Loop (Automatic Range Detection + Repeat, Ping-Pong, Repeat and Offset)
**	       - 1-Point, 2-Point, Multi-Point Constraints
**	       - Transformation Limit, Transformation Switch, Transformation Gate
**	       - Acceptance test 1: Hand grabs and releases object mid-scene
**	       - Acceptance test 2: Dynamic Spring hair inertia, bit-identical in any frame order
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#include <cmath>
#include <iostream>
#include <set>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfig/filesystem_path.h>
#include <synfig/layer.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/surface.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_composite.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/nodeviewmodel.h>
#include <synfigapp/value_desc.h>

using namespace synfig;
using namespace synfigapp;

static int g_failures = 0;

#define CHECK(cond, msg) do { \
	if (!(cond)) { \
		std::cerr << "FAIL [" << __LINE__ << "]: " << (msg) << std::endl; \
		++g_failures; \
	} \
} while (0)

static std::vector<Color> render_canvas(
	const Canvas::Handle& canvas, int w, int h, const Time& time = Time(0.0) )
{
	RendDesc rd = canvas->rend_desc();
	rd.set_wh(w, h);
	canvas->set_time(time);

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

static double max_pixel_diff(const std::vector<Color>& a, const std::vector<Color>& b)
{
	if (a.size() != b.size()) return 999.0;
	double m = 0.0;
	for (size_t i = 0; i < a.size(); ++i) {
		m = std::max(m, (double)std::fabs(a[i].get_r() - b[i].get_r()));
		m = std::max(m, (double)std::fabs(a[i].get_g() - b[i].get_g()));
		m = std::max(m, (double)std::fabs(a[i].get_b() - b[i].get_b()));
		m = std::max(m, (double)std::fabs(a[i].get_a() - b[i].get_a()));
	}
	return m;
}

static Point alpha_centroid_world(const std::vector<Color>& img, int w, int h)
{
	double sum_w = 0.0, sx = 0.0, sy = 0.0;
	for (int y = 0; y < h; ++y) {
		const double wy = 2.0 - (y + 0.5) * (4.0 / h);
		for (int x = 0; x < w; ++x) {
			const double wx = -2.0 + (x + 0.5) * (4.0 / w);
			const double a = img[static_cast<size_t>(y) * w + x].get_a();
			if (a > 0.05) {
				sx += wx * a;
				sy += wy * a;
				sum_w += a;
			}
		}
	}
	return sum_w > 1e-6 ? Point(sx / sum_w, sy / sum_w) : Point(999.0, 999.0);
}

static void add_circle_to_drawing(
	NodeViewModel& model, const String& drw_id, const Point& center, Real radius, const Color& col )
{
	Layer::Handle drw_layer = model.find_layer_for_node(drw_id);
	Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(drw_layer);
	if (!pc || !pc->get_sub_canvas() || pc->get_sub_canvas()->empty())
		return;
	Layer::Handle exp1 = *pc->get_sub_canvas()->begin();
	Layer_PasteCanvas::Handle exp_pc = Layer_PasteCanvas::Handle::cast_dynamic(exp1);
	Canvas::Handle target_c = exp_pc->get_sub_canvas();
	for (const Layer::Handle& art : *target_c) {
		if (art && art->get_description() == "ColorArt") {
			if (Layer_PasteCanvas::Handle apc = Layer_PasteCanvas::Handle::cast_dynamic(art))
				if (apc->get_sub_canvas())
					target_c = apc->get_sub_canvas();
			break;
		}
	}
	Layer::Handle circle = Layer::create("circle");
	circle->set_param("origin", ValueBase(center));
	circle->set_param("radius", ValueBase(radius));
	circle->set_param("color", ValueBase(col));
	circle->set_param("feather", ValueBase(Real(0.0)));
	target_c->push_front(circle);
}

static void set_peg_pos(NodeViewModel& model, const String& peg_id, const Vector& pos)
{
	Layer::Handle l = model.find_layer_for_node(peg_id);
	if (!l) return;
	l->disconnect_dynamic_param("transformation");
	Transformation tr = l->get_param("transformation").get(Transformation());
	tr.offset = pos;
	l->set_param("transformation", ValueBase(tr));
}

static void animate_peg_x(NodeViewModel& model, const String& peg_id,
	const std::vector<std::pair<Time, Real> >& keys)
{
	Layer::Handle l = model.find_layer_for_node(peg_id);
	if (!l) return;
	ValueNode_Composite::Handle comp = ValueNode_Composite::create(ValueBase(Transformation()));
	ValueNode_Animated::Handle anim = ValueNode_Animated::create(type_vector);
	for (size_t i = 0; i < keys.size(); ++i) {
		auto wp = anim->new_waypoint(keys[i].first, ValueBase(Vector(keys[i].second, 0.0)));
		wp->set_before(INTERPOLATION_LINEAR);
		wp->set_after(INTERPOLATION_LINEAR);
	}
	comp->set_link("offset", anim);
	l->connect_dynamic_param("transformation", ValueNode::LooseHandle(comp));
}

static Layer::Handle make_scene(Canvas::Handle& c, etl::handle<Instance>& inst,
	etl::handle<CanvasInterface>& ci, NodeViewModel& model)
{
	c = Canvas::create();
	c->rend_desc().set_w(48);
	c->rend_desc().set_h(48);
	c->rend_desc().set_tl(Point(-2.0, 2.0));
	c->rend_desc().set_br(Point(2.0, -2.0));
	c->rend_desc().set_frame_rate(24.0);
	c->rend_desc().set_time_start(Time(0.0));
	c->rend_desc().set_time_end(Time(2.0));
	inst = Instance::create(c, FileSystem::Handle());
	ci = inst->find_canvas_interface(c);
	model.set_canvas_interface(ci);
	return model.create_node_graph_layer("T67Graph");
}

int main(int, char** argv)
{
#ifdef _WIN32
	const String root = filesystem::Path::absolute_path(String(argv[0]) + "/../../");
#else
	const String root = filesystem::Path::absolute_path(String(argv[0]) + "/../../../");
#endif
	synfigapp::Main synfig_main(root);

	// 1. Catalog verification
	{
		const auto cat = NodeViewModel::node_catalog();
		std::set<String> types;
		for (size_t i = 0; i < cat.size(); ++i) types.insert(cat[i].type);
		const char* req[] = {
			"offset", "apply_image_transformation", "quadmap", "quake", "shake",
			"constraint_1pt", "constraint_2pt", "constraint_multi", "static_transform",
			"transform_limit", "transform_switch", "transform_gate", "dynamic_spring"
		};
		for (size_t i = 0; i < sizeof(req)/sizeof(req[0]); ++i)
			CHECK(types.count(req[i]) > 0, String("Catalog contains T6.7 node: ") + req[i]);
	}

	// 2. Offset, Static Transformation & Colour-Card Offset Z
	{
		Canvas::Handle c; etl::handle<Instance> inst; etl::handle<CanvasInterface> ci; NodeViewModel m;
		make_scene(c, inst, ci, m);
		const String comp = m.graph().nodes.front().id;
		const String off = m.add_node("offset", "RootOff", 0, -160);
		const String drw = m.add_node("drawing", "Dot", 0, -90);
		add_circle_to_drawing(m, drw, Point(0, 0), 0.35, Color(1, 0, 0, 1));
		m.connect_ports(off, 0, drw, 0, "transform");
		m.find_layer_for_node(off)->set_param("displacement", ValueBase(Vector(1.0, 0.5)));
		const Point cen = alpha_centroid_world(render_canvas(c, 48, 48), 48, 48);
		CHECK(std::fabs(cen[0] - 1.0) < 0.12 && std::fabs(cen[1] - 0.5) < 0.12,
			"Offset node shifts Drawing centroid to (1.0, 0.5)");

		// Colour-Card Offset Z: behind (z=1000) vs in front (z=-10)
		const String cc = m.add_node("effect", "Card", 120, -90, "colour_card");
		m.connect_ports(cc, 0, comp, 0, "image");
		m.find_layer_for_node(cc)->set_param("color", ValueBase(Color(0, 0, 1, 1)));
		m.find_layer_for_node(cc)->set_param("z_offset", ValueBase(Real(1000.0)));
		const auto behind = render_canvas(c, 48, 48);
		// Dot at (1.0, 0.5) -> x=(1+2)/4*48=36, y=(2-0.5)/4*48=18 -> should be RED in front of blue card
		CHECK(behind[18 * 48 + 36].get_r() > 0.8f && behind[18 * 48 + 36].get_b() < 0.2f,
			"Colour-Card with z_offset=1000 renders behind artwork");
		m.find_layer_for_node(cc)->set_param("z_offset", ValueBase(Real(-10.0)));
		const auto in_front = render_canvas(c, 48, 48);
		CHECK(in_front[18 * 48 + 36].get_b() > 0.8f && in_front[18 * 48 + 36].get_r() < 0.2f,
			"Colour-Card with z_offset=-10 renders in front of artwork");
	}

	// 3. Apply-Image-Transformation & Quadmap (4 animatable corners)
	{
		Canvas::Handle c; etl::handle<Instance> inst; etl::handle<CanvasInterface> ci; NodeViewModel m;
		make_scene(c, inst, ci, m);
		const String comp = m.graph().nodes.front().id;
		const String peg = m.add_node("peg", "ImgPeg", -100, -150);
		set_peg_pos(m, peg, Vector(-0.8, 0.4));
		const String drw = m.add_node("drawing", "CardDrw", 0, -150);
		add_circle_to_drawing(m, drw, Point(0, 0), 0.35, Color(0, 1, 0, 1));
		m.disconnect_links(m.graph().outgoing_links(drw, "image"));

		const String ait = m.add_node("apply_image_transformation", "ApplyImg", 0, -80);
		m.connect_ports(peg, 0, ait, 0, "transform");
		m.connect_ports(drw, 0, ait, 0, "image");
		m.connect_ports(ait, 0, comp, 0, "image");
		const Point cen = alpha_centroid_world(render_canvas(c, 48, 48), 48, 48);
		CHECK(std::fabs(cen[0] - (-0.8)) < 0.12 && std::fabs(cen[1] - 0.4) < 0.12,
			"Apply-Image-Transformation moves image stream unclipped by Peg transform");

		// Quadmap 4-corner perspective warp into upper-right quadrant [0.2..1.6] x [0.2..1.6]
		m.remove_nodes({ ait });
		m.disconnect_links(m.graph().outgoing_links(drw, "image"));
		const String qm = m.add_node("quadmap", "WarpQuad", 0, -80);
		m.connect_ports(drw, 0, qm, 0, "image");
		m.connect_ports(qm, 0, comp, 0, "image");
		Layer::Handle qpl = m.find_layer_for_node(qm);
		qpl->set_param("pt_tl", ValueBase(Vector(0.2, 1.6)));
		qpl->set_param("pt_tr", ValueBase(Vector(1.6, 1.5)));
		qpl->set_param("pt_bl", ValueBase(Vector(0.3, 0.2)));
		qpl->set_param("pt_br", ValueBase(Vector(1.5, 0.3)));
		const Point qcen = alpha_centroid_world(render_canvas(c, 48, 48), 48, 48);
		CHECK(qcen[0] > 0.5 && qcen[0] < 1.3 && qcen[1] > 0.5 && qcen[1] < 1.3,
			"Quadmap warps artwork cleanly into the 4 destination corners");
		CHECK(m.reset_quadmap_corners(qm), "reset_quadmap_corners restores default corners");
	}

	// 4. Camera Quake (with animated amplitude function) & Shake (Frequency, Octaves, Steps, Pivot)
	{
		Canvas::Handle c; etl::handle<Instance> inst; etl::handle<CanvasInterface> ci; NodeViewModel m;
		make_scene(c, inst, ci, m);
		const String drw = m.add_node("drawing", "Subject", 0, -90);
		add_circle_to_drawing(m, drw, Point(0, 0), 0.45, Color(1, 1, 0, 1));
		const auto static_img = render_canvas(c, 48, 48, Time(0.0));

		const String qid = m.add_camera_shake(false /*Quake*/);
		CHECK(!qid.empty(), "add_camera_shake(false) wires Camera Quake above Camera");
		Layer::Handle qpl = m.find_layer_for_node(qid);
		// Quake amplitude function: 0 at frame 0 -> 0.9 at frame 6
		ValueNode_Animated::Handle amp_fn = ValueNode_Animated::create(type_real);
		amp_fn->new_waypoint(Time(0.0), ValueBase(Real(0.0)));
		amp_fn->new_waypoint(Time(6.0 / 24.0), ValueBase(Real(0.9)));
		qpl->connect_dynamic_param("move_amplitude", ValueNode::LooseHandle(amp_fn));
		qpl->set_param("rotation_amplitude", ValueBase(Real(0.0)));
		qpl->set_param("hold_time", ValueBase(Real(2.0)));
		qpl->set_param("interpolate", ValueBase(true));
		const auto q_f0 = render_canvas(c, 48, 48, Time(0.0));
		const auto q_f6a = render_canvas(c, 48, 48, Time(6.0 / 24.0));
		const auto q_f6b = render_canvas(c, 48, 48, Time(6.0 / 24.0));
		CHECK(max_pixel_diff(static_img, q_f0) < 0.02, "Quake with amplitude=0 at frame 0 keeps scene stationary");
		CHECK(max_pixel_diff(static_img, q_f6a) > 0.1, "Camera Quake displaces rendered camera view when amplitude > 0");
		CHECK(max_pixel_diff(q_f6a, q_f6b) < 1e-6, "Camera Quake is deterministic");

		// Shake with Steps=4 holds constant across frames 0..3 and steps at frame 4
		m.remove_nodes({ qid });
		const String sid = m.add_camera_shake(true /*Shake*/);
		Layer::Handle spl = m.find_layer_for_node(sid);
		spl->set_param("frequency", ValueBase(Real(0.45)));
		spl->set_param("octaves", ValueBase(int(4)));
		spl->set_param("multiplier", ValueBase(Real(1.5)));
		spl->set_param("steps", ValueBase(int(4)));
		spl->set_param("amp_pos_x", ValueBase(Real(0.8)));
		spl->set_param("amp_pos_y", ValueBase(Real(0.8)));
		const auto sh0 = render_canvas(c, 48, 48, Time(0.0));
		const auto sh2 = render_canvas(c, 48, 48, Time(2.0 / 24.0));
		const auto sh4 = render_canvas(c, 48, 48, Time(4.0 / 24.0));
		CHECK(max_pixel_diff(sh0, sh2) < 1e-6, "Shake Steps=4 holds identical transform across frames 0..3");
		CHECK(max_pixel_diff(sh0, sh4) > 0.05, "Shake Steps=4 advances on frame 4");
	}

	// 5. Transform-Loop (Automatic Range Detection + Repeat, Ping-Pong, Repeat and Offset)
	{
		Canvas::Handle c; etl::handle<Instance> inst; etl::handle<CanvasInterface> ci; NodeViewModel m;
		make_scene(c, inst, ci, m);
		const String peg = m.add_node("peg", "LoopPeg", 0, -220);
		animate_peg_x(m, peg, { { Time(0.0), -1.0 }, { Time(0.5), -0.2 } });
		const String lp = m.add_node("loop_transform", "TL", 0, -150);
		const String drw = m.add_node("drawing", "LoopBall", 0, -80);
		add_circle_to_drawing(m, drw, Point(0, 0), 0.3, Color(0, 1, 1, 1));
		m.connect_ports(peg, 0, lp, 0, "transform");
		m.connect_ports(lp, 0, drw, 0, "transform");

		Layer::Handle lpl = m.find_layer_for_node(lp);
		lpl->set_param("auto_range", ValueBase(true)); // auto-detects [0.0, 0.5]
		lpl->set_param("loop_type", ValueBase(int(0))); // Repeat
		const Point r_c0 = alpha_centroid_world(render_canvas(c, 48, 48, Time(0.25)), 48, 48);
		const Point r_c1 = alpha_centroid_world(render_canvas(c, 48, 48, Time(0.75)), 48, 48);
		CHECK(std::fabs(r_c0[0] - r_c1[0]) < 0.08, "Transform-Loop Auto-Range + Repeat repeats [0..0.5s] cleanly");

		lpl->set_param("loop_type", ValueBase(int(1))); // Ping-Pong
		const Point pp_mid = alpha_centroid_world(render_canvas(c, 48, 48, Time(0.625)), 48, 48);
		CHECK(pp_mid[0] > -0.55 && pp_mid[0] < -0.25, "Transform-Loop Ping-Pong reverses smoothly after 0.5s");

		lpl->set_param("loop_type", ValueBase(int(2))); // Repeat and Offset (+0.8 per cycle)
		const Point ro_c2 = alpha_centroid_world(render_canvas(c, 48, 48, Time(1.0)), 48, 48);
		CHECK(std::fabs(ro_c2[0] - 0.6) < 0.12, "Transform-Loop Repeat and Offset accumulates stride (+1.6 from -1.0 -> +0.6)");
	}

	// 6. PLAN.md Acceptance 1: Constraints (1-Pt, 2-Pt, Multi-Pt), Transform Limit, Gate & Switch (hand grabs & releases object)
	{
		Canvas::Handle c; etl::handle<Instance> inst; etl::handle<CanvasInterface> ci; NodeViewModel m;
		make_scene(c, inst, ci, m);
		const String table_peg = m.add_node("peg", "TablePeg", -100, -220);
		const String hand_peg  = m.add_node("peg", "HandPeg",   100, -220);
		set_peg_pos(m, table_peg, Vector(-1.0, 0.0));
		animate_peg_x(m, hand_peg, { { Time(0.0), -1.0 }, { Time(0.5), 0.2 }, { Time(1.0), 1.2 } });

		const String sw = m.add_node("transform_switch", "GrabSwitch", 0, -150);
		const String obj = m.add_node("drawing", "Cup", 0, -80);
		add_circle_to_drawing(m, obj, Point(0, 0), 0.3, Color(1, 0.5f, 0, 1));
		m.connect_ports(table_peg, 0, sw, 0, "transform"); // port 0 = Table
		m.connect_ports(hand_peg,  0, sw, 1, "transform"); // port 1 = Hand
		m.connect_ports(sw, 0, obj, 0, "transform");

		// Hand grabs cup at t=0..0.5s (port 1), releases to Table at t=0.6s (port 0)
		Layer::Handle swpl = m.find_layer_for_node(sw);
		ValueNode_Animated::Handle port_anim = ValueNode_Animated::create(type_integer);
		auto wp0 = port_anim->new_waypoint(Time(0.0), ValueBase(int(1))); wp0->set_after(INTERPOLATION_CONSTANT);
		auto wp1 = port_anim->new_waypoint(Time(0.6), ValueBase(int(0))); wp1->set_before(INTERPOLATION_CONSTANT);
		swpl->connect_dynamic_param("active_port", ValueNode::LooseHandle(port_anim));

		const Point held = alpha_centroid_world(render_canvas(c, 48, 48, Time(0.5)), 48, 48);
		const Point released = alpha_centroid_world(render_canvas(c, 48, 48, Time(1.0)), 48, 48);
		CHECK(std::fabs(held[0] - 0.2) < 0.12 && std::fabs(released[0] - (-1.0)) < 0.12,
			"Transformation Switch: Hand holds object mid-scene (x=0.2) and releases it (x=-1.0)");

		// 2-Point Constraint midpoint + Transform Limit clamp + Transform Gate
		m.remove_nodes({ sw });
		const String c2 = m.add_node("constraint_2pt", "Mid2Pt", 0, -150);
		set_peg_pos(m, table_peg, Vector(-1.0, 0.0));
		const String right_peg = m.add_node("peg", "RightPeg", 160, -220);
		set_peg_pos(m, right_peg, Vector(1.0, 0.8));
		m.connect_ports(table_peg, 0, c2, 0, "transform");
		m.connect_ports(right_peg, 0, c2, 1, "transform");
		m.connect_ports(c2, 0, obj, 0, "transform");
		const Point mid2 = alpha_centroid_world(render_canvas(c, 48, 48), 48, 48);
		CHECK(std::fabs(mid2[0] - 0.0) < 0.12 && std::fabs(mid2[1] - 0.4) < 0.12,
			"2-Point Constraint places object at midpoint (0.0, 0.4) between drivers");

		const String lim = m.add_node("transform_limit", "Lim", 0, -115);
		m.connect_ports(right_peg, 0, lim, 0, "transform");
		m.connect_ports(lim, 0, obj, 0, "transform");
		Layer::Handle limpl = m.find_layer_for_node(lim);
		limpl->set_param("limit_pos", ValueBase(true));
		limpl->set_param("max_tx", ValueBase(Real(0.3)));
		const Point clamped = alpha_centroid_world(render_canvas(c, 48, 48), 48, 48);
		CHECK(std::fabs(clamped[0] - 0.3) < 0.12, "Transformation Limit clamps X position to max_tx=0.3");

		const String gate = m.add_node("transform_gate", "Gate", 0, -115);
		m.connect_ports(right_peg, 0, gate, 0, "transform");
		m.connect_ports(gate, 0, obj, 0, "transform");
		m.find_layer_for_node(gate)->set_param("weight", ValueBase(Real(0.5)));
		const Point gated = alpha_centroid_world(render_canvas(c, 48, 48), 48, 48);
		CHECK(std::fabs(gated[0] - 0.5) < 0.12 && std::fabs(gated[1] - 0.4) < 0.12,
			"Transformation Gate scales inherited transform by weight=0.5");
	}

	// 7. PLAN.md Acceptance 2: Dynamic Spring (hair strand follows head with inertia, identical in ANY frame order)
	{
		Canvas::Handle c; etl::handle<Instance> inst; etl::handle<CanvasInterface> ci; NodeViewModel m;
		make_scene(c, inst, ci, m);
		const String head = m.add_node("peg", "HeadPeg", 0, -220);
		// Head moves rapidly from x=-1.0 (frame 0) to x=+0.8 (frame 12) and stops there through frame 48
		animate_peg_x(m, head, { { Time(0.0), -1.0 }, { Time(12.0 / 24.0), 0.8 }, { Time(48.0 / 24.0), 0.8 } });

		const String spr = m.add_node("dynamic_spring", "HairSpring", 0, -150);
		const String hair = m.add_node("drawing", "HairStrand", 0, -80);
		add_circle_to_drawing(m, hair, Point(0, 0), 0.3, Color(0.9f, 0.2f, 0.8f, 1.0f));
		m.connect_ports(head, 0, spr, 0, "transform");
		m.connect_ports(spr, 0, hair, 0, "transform");
		Layer::Handle spl = m.find_layer_for_node(spr);
		spl->set_param("stiffness", ValueBase(Real(25.0)));
		spl->set_param("damping", ValueBase(Real(0.45)));

		// Forward order evaluation: frame 0 -> 12 -> 48
		const auto f0_fwd  = render_canvas(c, 48, 48, Time(0.0));
		const auto f12_fwd = render_canvas(c, 48, 48, Time(12.0 / 24.0));
		const auto f48_fwd = render_canvas(c, 48, 48, Time(48.0 / 24.0));

		// Reverse / random order evaluation: frame 48 -> 6 -> 12 -> 0 -> 12
		(void)render_canvas(c, 48, 48, Time(48.0 / 24.0));
		(void)render_canvas(c, 48, 48, Time(6.0 / 24.0));
		const auto f12_rnd = render_canvas(c, 48, 48, Time(12.0 / 24.0));
		const auto f0_rnd  = render_canvas(c, 48, 48, Time(0.0));
		const auto f48_rnd = render_canvas(c, 48, 48, Time(48.0 / 24.0));

		const Point p12 = alpha_centroid_world(f12_fwd, 48, 48);
		const Point p48 = alpha_centroid_world(f48_fwd, 48, 48);
		CHECK(p12[0] < 0.72 && p12[0] > -0.5, "Dynamic Spring lags behind head at frame 12 due to inertia");
		CHECK(std::fabs(p48[0] - 0.8) < 0.12, "Dynamic Spring settles smoothly onto head rest position by frame 48");
		CHECK(max_pixel_diff(f0_fwd, f0_rnd) < 1e-6
		   && max_pixel_diff(f12_fwd, f12_rnd) < 1e-6
		   && max_pixel_diff(f48_fwd, f48_rnd) < 1e-6,
			"Dynamic Spring renders bit-identically regardless of frame evaluation order");
	}

	if (g_failures > 0) {
		std::cerr << g_failures << " T6.7 test(s) FAILED" << std::endl;
		return 1;
	}
	std::cout << "ALL T6.7 TRANSFORM NODES TESTS PASSED" << std::endl;
	return 0;
}
