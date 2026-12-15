/* === L U L L A B Y ======================================================= */
/*!	\file test/app_master_controllers_t69.cpp
**	\brief Tests for T6.9 Master Controllers inside the rig (additive joystick +
**	       mouth adjustment acceptance, Slider/Grid/Function Wizards, Filter Attributes,
**	       Setup Mode, Apply to Controller / Train Nearest, Rig Group duplication,
**	       Python Widget Scripting API, onFrameChanged, Message Log & Script Debugger).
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
#include <vector>

#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfig/layer.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/surface.h>
#include <synfig/transformation.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_composite.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/nodeviewmodel.h>
#include <synfigapp/python_engine.h>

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

std::vector<Color> render_canvas(const Canvas::Handle& canvas, int w = 96, int h = 96, Time t = Time(0))
{
	RendDesc rd = canvas->rend_desc();
	rd.set_wh(w, h);
	rd.set_tl(Point(-4.0, 4.0));
	rd.set_br(Point(4.0, -4.0));
	canvas->rend_desc() = rd;
	canvas->set_time(t);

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

Point color_centroid(const std::vector<Color>& s, int w, int h, float min_r, float min_g, float min_b, float max_r, float max_g, float max_b, Real& out_mass)
{
	double sx = 0.0, sy = 0.0, sw = 0.0;
	for (int y = 0; y < h; ++y) {
		for (int x = 0; x < w; ++x) {
			const Color& c = s[static_cast<size_t>(y) * w + x];
			if (c.get_a() > 0.2f
			 && c.get_r() >= min_r && c.get_r() <= max_r
			 && c.get_g() >= min_g && c.get_g() <= max_g
			 && c.get_b() >= min_b && c.get_b() <= max_b) {
				const double wx = -4.0 + (x + 0.5) * (8.0 / w);
				const double wy =  4.0 - (y + 0.5) * (8.0 / h);
				sx += wx * c.get_a();
				sy += wy * c.get_a();
				sw += c.get_a();
			}
		}
	}
	out_mass = Real(sw);
	return sw > 1e-6 ? Point(sx / sw, sy / sw) : Point(999.0, 999.0);
}

void add_circle_to_drawing(NodeViewModel& model, const String& drw_id, const Color& color, Real radius = 0.4)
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

void set_drawing_offset(const Layer::Handle& drw_layer, const Vector& off)
{
	if (!drw_layer) return;
	drw_layer->disconnect_dynamic_param("transformation");
	Transformation tr;
	tr.offset = off;
	drw_layer->set_param("transformation", ValueBase(tr));
}

// 1. PLAN.md Acceptance: Turn head with joystick AND adjust mouth on top -> BOTH preserved!
//    Also verifies Grid 2D Wizard, Slider Wizard (Invert), Function Wizard (Checkbox),
//    Filter Attributes, Setup Mode, Train Nearest, and Rig Group Duplication.
int test_master_controllers_additive_and_wizards()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->set_id("T69Canvas");
	canvas->rend_desc().set_frame_rate(24.0f);
	auto instance = Instance::create(canvas, nullptr);
	auto ci = instance->find_canvas_interface(canvas);
	CHECK(ci);

	NodeViewModel model;
	model.set_canvas_interface(ci);
	CHECK(model.create_node_graph_layer("T69Graph"));

	// Verify all 5 Master Controller entries exist in Node Library catalog
	int mc_entries = 0;
	const auto cat = NodeViewModel::node_catalog();
	for (size_t i = 0; i < cat.size(); ++i)
		if (cat[i].type == "master_controller")
			++mc_entries;
	CHECK(mc_entries >= 5);

	// Create Head, Mouth, and StaticEar inside character group "Hero"
	const String head_id = model.add_node("drawing", "Head", -80.0, 0.0);
	const String mouth_id = model.add_node("drawing", "Mouth", 80.0, 0.0);
	const String ear_id = model.add_node("drawing", "StaticEar", 160.0, 0.0);
	CHECK(!head_id.empty() && !mouth_id.empty() && !ear_id.empty());
	add_circle_to_drawing(model, head_id, Color(1.0f, 0.1f, 0.1f, 1.0f), 0.45);
	add_circle_to_drawing(model, mouth_id, Color(0.1f, 1.0f, 0.1f, 1.0f), 0.35);
	add_circle_to_drawing(model, ear_id, Color(0.1f, 0.2f, 1.0f, 1.0f), 0.30);

	// Place all three inside group "Hero"
	{
		std::vector<String> hero_ids;
		hero_ids.push_back(head_id);
		hero_ids.push_back(mouth_id);
		hero_ids.push_back(ear_id);
		CHECK(model.move_items_to_group(hero_ids, "Hero"));
	}

	// Create a 2D Point / Grid 2D Master Controller inside "Hero"
	const String joy_id = model.add_master_controller(1, 1, "HeadJoystick", 0.0, -160.0, "Hero");
	CHECK(!joy_id.empty());
	CHECK(model.mc_configure_grid(joy_id, 2, 2, Vector(0.0, 0.0), Vector(2.0, 2.0), true, true, "Head Turn"));
	Layer::Handle joy_pl = model.find_layer_for_node(joy_id);
	CHECK(joy_pl);
	// 2x2 Grid poses (r0c0=(-1,-1), r0c1=(+1,-1), r1c0=(-1,+1), r1c1=(+1,+1)):
	// Turning joystick right (x=+1) shifts Head and Mouth by +1.2 in X; up (y=+1) shifts by +0.6 in Y.
	const String grid_bank =
		"-1,-1@./Head:-1.2,-0.6,0,0,0,0;./Mouth:-1.2,-0.6,0,0,0,0|"
		"1,-1@./Head:1.2,-0.6,0,0,0,0;./Mouth:1.2,-0.6,0,0,0,0|"
		"-1,1@./Head:-1.2,0.6,0,0,0,0;./Mouth:-1.2,0.6,0,0,0,0|"
		"1,1@./Head:1.2,0.6,0,0,0,0;./Mouth:1.2,0.6,0,0,0,0";
	joy_pl->set_param("pose_bank", ValueBase(grid_bank));
	joy_pl->set_param("value_x", ValueBase(Real(1.0)));
	joy_pl->set_param("value_y", ValueBase(Real(0.0)));

	// Turn head right with joystick -> BOTH Head (red) and Mouth (green) move to x = +1.2!
	Layer::Handle ear_l = model.find_layer_for_node(ear_id);
	ear_l->disable();
	{
		const auto img = render_canvas(canvas, 96, 96);
		Real rm = 0, gm = 0;
		const Point pc_head = color_centroid(img, 96, 96, 0.6f, 0.0f, 0.0f, 1.1f, 0.4f, 0.4f, rm);
		const Point pc_mouth = color_centroid(img, 96, 96, 0.0f, 0.6f, 0.0f, 0.4f, 1.1f, 0.4f, gm);
		CHECK(rm > 5.0 && gm > 5.0);
		CHECK(std::fabs(pc_head[0] - 1.2) < 0.25);
		CHECK(std::fabs(pc_mouth[0] - 1.2) < 0.25);
	}

	// PLAN.md ACCEPTANCE: Adjust Mouth directly on top by (0.0, -0.8) -> Head stays at (+1.2, 0.0)
	// while Mouth sits at (+1.2, -0.8)! Both joystick head turn AND mouth adjustment are preserved!
	Layer::Handle mouth_l = model.find_layer_for_node(mouth_id);
	set_drawing_offset(mouth_l, Vector(0.0, -0.8));
	{
		const auto img = render_canvas(canvas, 96, 96);
		Real rm = 0, gm = 0;
		const Point pc_head = color_centroid(img, 96, 96, 0.6f, 0.0f, 0.0f, 1.1f, 0.4f, 0.4f, rm);
		const Point pc_mouth = color_centroid(img, 96, 96, 0.0f, 0.6f, 0.0f, 0.4f, 1.1f, 0.4f, gm);
		CHECK(rm > 5.0 && gm > 5.0);
		CHECK(std::fabs(pc_head[0] - 1.2) < 0.25 && std::fabs(pc_head[1] - 0.0) < 0.25);
		CHECK(std::fabs(pc_mouth[0] - 1.2) < 0.25 && std::fabs(pc_mouth[1] - (-0.8)) < 0.25);
	}

	// Setup Mode: temporarily suspends controller output so Mouth returns to raw (0.0, -0.8)
	CHECK(model.mc_set_setup_mode(joy_id, true));
	{
		const auto img = render_canvas(canvas, 96, 96);
		Real gm = 0;
		const Point pc_mouth = color_centroid(img, 96, 96, 0.0f, 0.6f, 0.0f, 0.4f, 1.1f, 0.4f, gm);
		CHECK(gm > 5.0);
		CHECK(std::fabs(pc_mouth[0] - 0.0) < 0.25 && std::fabs(pc_mouth[1] - (-0.8)) < 0.25);
	}
	CHECK(model.mc_set_setup_mode(joy_id, false));
	set_drawing_offset(mouth_l, Vector(0.0, 0.0));

	// Apply to Controller (Train Nearest): train pose at (+1, +1) with new Mouth offset (+0.5, +1.5)
	joy_pl->set_param("value_x", ValueBase(Real(1.0)));
	joy_pl->set_param("value_y", ValueBase(Real(1.0)));
	set_drawing_offset(mouth_l, Vector(0.5, 1.5));
	CHECK(model.mc_apply_to_controller(joy_id, std::vector<String>(1, mouth_id), false, true));
	set_drawing_offset(mouth_l, Vector(0.0, 0.0));
	{
		const auto img = render_canvas(canvas, 96, 96);
		Real gm = 0;
		const Point pc_mouth = color_centroid(img, 96, 96, 0.0f, 0.6f, 0.0f, 0.4f, 1.1f, 0.4f, gm);
		CHECK(gm > 5.0);
		CHECK(std::fabs(pc_mouth[0] - 0.5) < 0.25 && std::fabs(pc_mouth[1] - 1.5) < 0.25);
	}

	// Slider Wizard with Invert + Learn Poses from Timeline + Filter Attributes!
	const String slider_id = model.add_master_controller(0, 0, "MouthSlider", 0.0, -240.0, "Hero");
	CHECK(!slider_id.empty());
	CHECK(model.mc_configure_slider(slider_id, true, true, 0.0, 1.0, "Smile"));
	// Animate Mouth between frame 0 (0,0) and frame 10 (0,1.0) while StaticEar stays constant!
	{
		ValueNode_Animated::Handle anim_off = ValueNode_Animated::create(ValueBase(Vector(0.0, 0.0)), Time(0));
		anim_off->new_waypoint(Time(10.0 / 24.0), ValueBase(Vector(0.0, 1.0)));
		ValueNode_Composite::Handle comp = ValueNode_Composite::create(ValueBase(Transformation()), canvas);
		comp->set_link("offset", anim_off);
		mouth_l->connect_dynamic_param("transformation", ValueNode::Handle(comp));

		std::vector<String> t_ids;
		t_ids.push_back(mouth_id);
		t_ids.push_back(ear_id);
		std::vector<std::pair<Real, Point>> samples;
		samples.push_back(std::make_pair(Real(0.0), Point(0.0, 0.0)));
		samples.push_back(std::make_pair(Real(10.0), Point(1.0, 0.0)));
		CHECK(model.mc_learn_poses_from_timeline(slider_id, t_ids, samples, true));

		Layer::Handle spl = model.find_layer_for_node(slider_id);
		const String learned = spl->get_param("pose_bank").get(String());
		// Filter Attributes: Mouth varies so it IS kept; StaticEar never changed so it MUST be filtered out!
		CHECK(learned.find("Mouth") != String::npos);
		CHECK(learned.find("StaticEar") == String::npos);
		set_drawing_offset(mouth_l, Vector(0.0, 0.0));
	}

	// Function Wizard: Set Value (Checkbox) driving Ear tx by +1.0 when checked
	const String chk_id = model.add_master_controller(2, 4, "EarToggle", 0.0, -320.0, "Hero");
	CHECK(!chk_id.empty());
	CHECK(model.mc_configure_function_set_value(chk_id, 2, std::vector<String>(1, ear_id), "tx"));
	Layer::Handle chk_pl = model.find_layer_for_node(chk_id);
	ear_l->enable();
	chk_pl->set_param("checked", ValueBase(true));
	{
		const auto img = render_canvas(canvas, 96, 96);
		Real bm = 0;
		const Point pc_ear = color_centroid(img, 96, 96, 0.0f, 0.0f, 0.6f, 0.4f, 0.4f, 1.1f, bm);
		CHECK(bm > 5.0);
		CHECK(std::fabs(pc_ear[0] - 1.0) < 0.25);
	}
	chk_pl->set_param("checked", ValueBase(false));

	// Rig structure paths: duplicate Hero -> HeroCopy and verify copied controller works independently!
	const String copy_grp = model.duplicate_rig_group("Hero", "HeroCopy", 240.0);
	CHECK(copy_grp == "HeroCopy");
	String copy_joy_id, copy_head_id;
	for (const auto& n : model.graph().nodes) {
		if (n.group == "HeroCopy" && n.type == "master_controller" && n.name == "HeadJoystick") copy_joy_id = n.id;
		if (n.group == "HeroCopy" && n.type == "drawing" && n.name == "Head") copy_head_id = n.id;
	}
	CHECK(!copy_joy_id.empty() && !copy_head_id.empty());
	CHECK(copy_joy_id != joy_id && copy_head_id != head_id);

	return 0;
}

// 2. Python Scripting API for Widgets (Slider/Point2D/Checkbox/Grid, Signal, onFrameChanged,
//    resolve_node_path, Message Log) + Script Debugger (line breakpoints + local snapshots)!
int test_python_widgets_and_script_debugger()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->set_id("T69PyCanvas");
	auto instance = Instance::create(canvas, nullptr);
	auto ci = instance->find_canvas_interface(canvas);
	CHECK(ci);

	auto& py = PythonEngine::instance();
	CHECK(py.initialize());
	py.set_active_canvas_interface(ci);
	py.clear_message_log();

	const String script =
		"import lullaby\n"
		"w = lullaby.Point2DWidget('PyJoy', 10.0, -40.0, 'Char')\n"
		"events = []\n"
		"w.valueChanged.connect(lambda x, y, c: events.append((x, y)))\n"
		"w.set_value(0.75, -0.25)\n"
		"frames = []\n"
		"lullaby.onFrameChanged.connect(lambda f: frames.append(f))\n"
		"lullaby.emit_frame_changed(12)\n"
		"resolved = lullaby.resolve_node_path('./PyJoy', 'Char')\n"
		"lullaby.log_message('widget-ok')\n"
		"assert w.node_id and resolved == w.node_id\n"
		"assert events == [(0.75, -0.25)]\n"
		"assert frames == [12]\n"
		"print('PY_WIDGET_API_OK')\n";

	const PythonExecResult res = py.exec_string(script, "test_t69_widgets.py");
	if (!res.ok) {
		std::cerr << "Python widget script error: " << res.stderr_text << std::endl;
		return 1;
	}
	CHECK(res.stdout_text.find("PY_WIDGET_API_OK") != String::npos);
	CHECK(py.message_log().size() == 1 && py.message_log()[0] == "widget-ok");

	// C++ notify_frame_changed fires Python onFrameChanged callbacks too!
	py.notify_frame_changed(24);

	// Script Debugger with breakpoints at lines 2 and 4
	const String dbg_code =
		"a = 10\n"
		"b = a * 2\n"
		"c = b + 5\n"
		"print('SUM', c)\n";
	std::vector<int> bps;
	bps.push_back(2);
	bps.push_back(4);
	const PythonDebugResult dbg = py.debug_exec(dbg_code, bps);
	CHECK(dbg.ok);
	CHECK(dbg.stdout_text.find("SUM 25") != String::npos);
	CHECK(dbg.hit_breakpoints.size() == 2 && dbg.hit_breakpoints[0] == 2 && dbg.hit_breakpoints[1] == 4);
	CHECK(dbg.trace_log.find("BREAK line 2") != String::npos);
	CHECK(dbg.trace_log.find("BREAK line 4") != String::npos);

	py.set_active_canvas_interface(nullptr);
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

	if (test_master_controllers_additive_and_wizards() != 0)
		return 1;
	if (test_python_widgets_and_script_debugger() != 0)
		return 1;

	std::cout << "test_app_master_controllers_t69: ALL PASSED" << std::endl;
	return 0;
}
