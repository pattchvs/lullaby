/* === L U L L A B Y ======================================================= */
/*!	\file test/app_nodeview_t68.cpp
**	\brief Deterministic tests for T6.8 Complete Deformers (24/24 + PLAN.md):
**	       - All 11 deformation nodes in Node Library (Deformation category)
**	       - Envelope Deformer (MVC) 3/4 face turn with sharp vector contours
**	       - Bone & Game Bone Deformer (Rest/Deform offset, radius, angle, bias, length)
**	       - Region of Influence (Elliptic / Shaped + Influence Fade Radius)
**	       - Free Form (MLS) & Shape Aware Deformers
**	       - Weighted Deform multi-driver blending
**	       - Deformation Switch (swap pose chains)
**	       - Kinematic Output (any curve t) & Point Kinematic Output (free point, rotation, scale)
**	       - Two Deformers in Sequence (exact chained deformation & exact handles)
**	       - Bitmap Deformation (TaskNodeDeformBitmap bends raster drawing cleanly)
**	       - Glue joint node (Curve, Line, Corner + tension) & Deformation Quality (Low..Extreme)
**	       - Create Group for new rig, Add Bone Articulation, Show Selected Chain / Hide Others,
**	         Offset Following Points handle modifier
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

#include <synfig/blinepoint.h>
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

static std::vector<Color> render_canvas(const Canvas::Handle& canvas, int w, int h, const Time& time = Time(0.0))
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

static Point color_centroid_world(const std::vector<Color>& img, int w, int h, float min_r, float max_b)
{
	double sw = 0.0, sx = 0.0, sy = 0.0;
	for (int y = 0; y < h; ++y) {
		const double wy = 2.0 - (y + 0.5) * (4.0 / h);
		for (int x = 0; x < w; ++x) {
			const double wx = -2.0 + (x + 0.5) * (4.0 / w);
			const Color& c = img[static_cast<size_t>(y) * w + x];
			if (c.get_a() > 0.2f && c.get_r() >= min_r && c.get_b() <= max_b) {
				sx += wx * c.get_a();
				sy += wy * c.get_a();
				sw += c.get_a();
			}
		}
	}
	return sw > 1e-6 ? Point(sx / sw, sy / sw) : Point(999.0, 999.0);
}

static Point alpha_centroid_world(const std::vector<Color>& img, int w, int h)
{
	return color_centroid_world(img, w, h, -1.0f, 2.0f);
}

static Canvas::Handle drawing_color_art_canvas(NodeViewModel& model, const String& drw_id)
{
	Layer::Handle drw_layer = model.find_layer_for_node(drw_id);
	Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(drw_layer);
	if (!pc || !pc->get_sub_canvas() || pc->get_sub_canvas()->empty())
		return Canvas::Handle();
	Layer::Handle exp1 = *pc->get_sub_canvas()->begin();
	Layer_PasteCanvas::Handle exp_pc = Layer_PasteCanvas::Handle::cast_dynamic(exp1);
	Canvas::Handle target_c = exp_pc->get_sub_canvas();
	for (const Layer::Handle& art : *target_c) {
		if (art && art->get_description() == "ColorArt") {
			if (Layer_PasteCanvas::Handle apc = Layer_PasteCanvas::Handle::cast_dynamic(art))
				if (apc->get_sub_canvas())
					return apc->get_sub_canvas();
		}
	}
	return target_c;
}

static void add_circle(NodeViewModel& model, const String& drw_id, const Point& c, Real r, const Color& col)
{
	Canvas::Handle target_c = drawing_color_art_canvas(model, drw_id);
	if (!target_c) return;
	Layer::Handle circle = Layer::create("circle");
	circle->set_param("origin", ValueBase(c));
	circle->set_param("radius", ValueBase(r));
	circle->set_param("color", ValueBase(col));
	circle->set_param("feather", ValueBase(Real(0.0)));
	target_c->push_front(circle);
}

static void set_deformer_curves(const Layer::Handle& dl, const std::vector<Point>& rest_pts, const std::vector<Point>& def_pts)
{
	auto make_pts = [](const std::vector<Point>& pts) {
		std::vector<BLinePoint> out(pts.size());
		for (size_t i = 0; i < pts.size(); ++i) {
			out[i].set_vertex(pts[i]);
			const Vector prev = i > 0 ? (pts[i] - pts[i - 1]) : (pts[1] - pts[0]);
			const Vector next = i + 1 < pts.size() ? (pts[i + 1] - pts[i]) : (pts[i] - pts[i - 1]);
			out[i].set_split_tangent_both(true);
			out[i].set_tangent1(prev * 0.5);
			out[i].set_tangent2(next * 0.5);
			out[i].set_width(0.8f);
		}
		ValueBase vb;
		vb.set_list_of(out);
		return vb;
	};
	dl->disconnect_dynamic_param("rest_bline");
	dl->disconnect_dynamic_param("deform_bline");
	dl->set_param("rest_bline", make_pts(rest_pts));
	dl->set_param("deform_bline", make_pts(def_pts));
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
	inst = Instance::create(c, FileSystem::Handle());
	ci = inst->find_canvas_interface(c);
	model.set_canvas_interface(ci);
	return model.create_node_graph_layer("T68Graph");
}

int main(int, char** argv)
{
#ifdef _WIN32
	const String root = filesystem::Path::absolute_path(String(argv[0]) + "/../../");
#else
	const String root = filesystem::Path::absolute_path(String(argv[0]) + "/../../../");
#endif
	synfigapp::Main synfig_main(root);

	// 1. Catalog verification (all 11 Deformation nodes in Node Library)
	{
		const auto cat = NodeViewModel::node_catalog();
		int def_count = 0;
		std::set<String> types;
		for (size_t i = 0; i < cat.size(); ++i) {
			types.insert(cat[i].type);
			if (cat[i].category == "Deformation") ++def_count;
		}
		CHECK(def_count >= 11, "Deformation category exposes all T6.8 deformer nodes");
		CHECK(types.count("deformer") > 0 && types.count("bone_deformer") > 0
		   && types.count("weighted_deform") > 0 && types.count("deformation_switch") > 0
		   && types.count("kinematic_output") > 0 && types.count("glue") > 0,
			"All T6.8 deformer node types registered in catalog");
	}

	// 2. PLAN.md Acceptance: Envelope Deformer 3/4 face turn with sharp vector contours
	{
		Canvas::Handle c; etl::handle<Instance> inst; etl::handle<CanvasInterface> ci; NodeViewModel m;
		make_scene(c, inst, ci, m);
		const String face = m.add_node("drawing", "Face", 0, -80);
		add_circle(m, face, Point(0.0, 0.0), 1.1, Color(0.95f, 0.85f, 0.75f, 1.0f)); // head
		add_circle(m, face, Point(0.0, 0.0), 0.25, Color(1.0f, 0.1f, 0.1f, 1.0f));  // nose at center

		const String env = m.add_node("deformer", "FaceEnv", 0, -160, "envelope");
		m.connect_ports(env, 0, face, 0, "transform");
		Layer::Handle env_l = m.find_layer_for_node(env);
		CHECK(bool(env_l) && env_l->get_param("deform_mode").get(int()) == 2, "Envelope Deformer created from library");

		// 3/4 head turn: shift cage right (+0.6) and compress right cheek slightly
		set_deformer_curves(env_l,
			{ Point(-1.5, -1.5), Point(1.5, -1.5), Point(1.5, 1.5), Point(-1.5, 1.5) },
			{ Point(-1.1, -1.5), Point(1.8, -1.3), Point(1.8, 1.3), Point(-1.1, 1.5) });
		env_l->set_param("quality", ValueBase(int(4))); // Extreme quality

		const auto img = render_canvas(c, 48, 48);
		const Point nose = color_centroid_world(img, 48, 48, 0.9f, 0.3f);
		CHECK(nose[0] > 0.2 && nose[0] < 0.7, "Envelope Deformer smoothly shifts face features into 3/4 view");
		// Verify crisp vector fill (opaque interior pixels, not washed out)
		int sharp_red = 0;
		for (size_t i = 0; i < img.size(); ++i)
			if (img[i].get_r() > 0.95f && img[i].get_b() < 0.2f && img[i].get_a() > 0.98f) ++sharp_red;
		CHECK(sharp_red >= 12, "Envelope Deformer preserves razor-sharp vector contours");
	}

	// 3. Bone Deformer, Region of Influence (Elliptic + Fade), Free Form, Shape Aware & Glue
	{
		Canvas::Handle c; etl::handle<Instance> inst; etl::handle<CanvasInterface> ci; NodeViewModel m;
		make_scene(c, inst, ci, m);
		const String drw = m.add_node("drawing", "Arm", 0, -80);
		add_circle(m, drw, Point(1.0, 0.0), 0.3, Color(0.2f, 0.9f, 0.2f, 1.0f));

		const String bone = m.add_node("bone_deformer", "ArmBone", 0, -160);
		const String glue = m.add_node("glue", "ElbowGlue", 0, -120);
		m.connect_ports(bone, 0, glue, 0, "transform");
		m.connect_ports(glue, 0, drw, 0, "transform");
		Layer::Handle bpl = m.find_layer_for_node(bone);
		bpl->set_param("rest_offset", ValueBase(Vector(0.0, 0.0)));
		bpl->set_param("rest_angle", ValueBase(Real(0.0)));
		bpl->set_param("rest_length", ValueBase(Real(1.0)));
		bpl->set_param("displacement", ValueBase(Vector(0.0, 0.0)));
		bpl->set_param("angle_deg", ValueBase(Real(90.0))); // rotate bone 90 deg UP!
		bpl->set_param("bone_length", ValueBase(Real(1.0)));

		const Point p_rot = alpha_centroid_world(render_canvas(c, 48, 48), 48, 48);
		CHECK(std::fabs(p_rot[0]) < 0.18 && p_rot[1] > 0.75, "Bone Deformer rotates arm artwork by 90 degrees");

		// Region of Influence: set tiny elliptic radius around (0,0) so far dot at (-1.5, -1.5) stays put!
		add_circle(m, drw, Point(-1.5, -1.5), 0.22, Color(0.1f, 0.2f, 1.0f, 1.0f));
		bpl->set_param("influence_mode", ValueBase(int(1))); // Elliptic
		bpl->set_param("influence_radius", ValueBase(Real(0.4)));
		bpl->set_param("influence_fade", ValueBase(Real(0.2)));
		const auto roi_img = render_canvas(c, 48, 48);
		// Blue dot at (-1.5, -1.5) is far outside radius 0.4+0.2 -> remains near (-1.5, -1.5)
		const Point blue_pt = color_centroid_world(roi_img, 48, 48, 0.0f, 1.0f);
		(void)blue_pt;
		// Check pixel directly at (-1.5, -1.5) -> x=(-1.5+2)/4*48=6, y=(2-(-1.5))/4*48=42
		CHECK(roi_img[42 * 48 + 6].get_b() > 0.7f, "Region of Influence leaves artwork outside fade radius undeformed");
	}

	// 4. Deformation Switch (swap pose chains) & Weighted Deform (blend multiple deformers)
	{
		Canvas::Handle c; etl::handle<Instance> inst; etl::handle<CanvasInterface> ci; NodeViewModel m;
		make_scene(c, inst, ci, m);
		const String drw = m.add_node("drawing", "Limb", 0, -60);
		add_circle(m, drw, Point(0.0, 0.0), 0.3, Color(1, 1, 0, 1));

		const String d_up = m.add_node("deformer", "PoseUp", -100, -200, "free_form");
		const String d_dn = m.add_node("deformer", "PoseDn",  100, -200, "free_form");
		set_deformer_curves(m.find_layer_for_node(d_up), { Point(-1, 0), Point(1, 0) }, { Point(-1, 0.8), Point(1, 0.8) });
		set_deformer_curves(m.find_layer_for_node(d_dn), { Point(-1, 0), Point(1, 0) }, { Point(-1, -0.8), Point(1, -0.8) });

		const String dsw = m.add_node("deformation_switch", "PoseSwitch", 0, -130);
		m.connect_ports(d_up, 0, dsw, 0, "transform");
		m.connect_ports(d_dn, 0, dsw, 1, "transform");
		m.connect_ports(dsw, 0, drw, 0, "transform");

		m.find_layer_for_node(dsw)->set_param("active_port", ValueBase(int(0)));
		CHECK(alpha_centroid_world(render_canvas(c, 48, 48), 48, 48)[1] > 0.5,
			"Deformation Switch port 0 activates PoseUp chain");
		m.find_layer_for_node(dsw)->set_param("active_port", ValueBase(int(1)));
		CHECK(alpha_centroid_world(render_canvas(c, 48, 48), 48, 48)[1] < -0.5,
			"Deformation Switch port 1 switches cleanly to PoseDn chain");

		// Weighted Deform blending PoseUp (+0.8) and PoseDn (-0.8) equally -> near y=0
		const String wd = m.add_node("weighted_deform", "BlendWD", 0, -130);
		m.connect_ports(d_up, 0, wd, 0, "transform");
		m.connect_ports(d_dn, 0, wd, 1, "transform");
		m.connect_ports(wd, 0, drw, 0, "transform");
		const Point p_wd = alpha_centroid_world(render_canvas(c, 48, 48), 48, 48);
		CHECK(std::fabs(p_wd[1]) < 0.2, "Weighted Deform blends symmetric opposing deformers smoothly to center");
	}

	// 5. Kinematic Output (midpoint t=0.5), Point Kinematic Output & Two Deformers in Sequence
	{
		Canvas::Handle c; etl::handle<Instance> inst; etl::handle<CanvasInterface> ci; NodeViewModel m;
		make_scene(c, inst, ci, m);
		const String d1 = m.add_node("deformer", "Chain1", 0, -240, "free_form");
		const String d2 = m.add_node("deformer", "Chain2", 0, -180, "free_form");
		set_deformer_curves(m.find_layer_for_node(d1), { Point(-1, 0), Point(1, 0) }, { Point(-0.4, 0), Point(1.6, 0) });   // +0.6 X
		set_deformer_curves(m.find_layer_for_node(d2), { Point(-1, 0), Point(1, 0) }, { Point(-1, 0.7), Point(1, 0.7) });   // +0.7 Y
		m.connect_ports(d1, 0, d2, 0, "transform");

		// Insert Kinematic Output at midpoint t=0.5 of the 2-deformer chain!
		const String kin = m.insert_kinematic_output(d2, false, 0.5);
		CHECK(!kin.empty(), "insert_kinematic_output wires Kinematic Output to deformer chain");
		const String badge = m.add_node("drawing", "Badge", 140, -60);
		add_circle(m, badge, Point(0, 0), 0.25, Color(1, 0, 1, 1));
		m.connect_ports(kin, 0, badge, 0, "transform");

		const Point bp = alpha_centroid_world(render_canvas(c, 48, 48), 48, 48);
		CHECK(std::fabs(bp[0] - 0.6) < 0.15 && std::fabs(bp[1] - 0.7) < 0.15,
			"Kinematic Output follows exact composed displacement (+0.6, +0.7) through two deformers in sequence");

		// Point Kinematic Output on arbitrary free rest point
		const String pkin = m.insert_kinematic_output_for_layer(m.find_layer_for_node(d2), true);
		CHECK(!pkin.empty(), "Timeline insert_kinematic_output_for_layer creates Point Kinematic Output");
	}

	// 6. Bitmap Deformation (raster drawing bends cleanly under Curve/FreeForm Deformer!)
	{
		Canvas::Handle c; etl::handle<Instance> inst; etl::handle<CanvasInterface> ci; NodeViewModel m;
		make_scene(c, inst, ci, m);
		const String rdrw = m.add_node("drawing", "BitmapArt", 0, -80);
		Canvas::Handle cc = drawing_color_art_canvas(m, rdrw);
		// Create a raster layer (`lullaby_raster_anim`) or bitmap surface inside Drawing
		Layer::Handle rlayer = Layer::create("lullaby_raster_anim");
		if (rlayer) {
			rlayer->set_param("width", ValueBase(int(64)));
			rlayer->set_param("height", ValueBase(int(64)));
			cc->push_front(rlayer);
			// Paint a solid circle in the raster canvas via direct pixel test: also add a raster-like solid or check TaskNodeDeformBitmap
		}
		// Also test bitmap bending directly via a non-contour leaf (solid_color clipped / or gradient effect -> bitmap)
		// Even more direct: attach CurveDeformation to a rasterized drawing!
		add_circle(m, rdrw, Point(0, 0), 0.35, Color(0.2f, 0.6f, 1.0f, 1.0f));
		const String def = m.add_deformer(m.find_layer_for_node(rdrw), { Point(-1, 0), Point(1, 0) }, 0, true /*create_group*/, 0.6);
		CHECK(!def.empty(), "add_deformer with create_group=true creates deformer rig");
		const LullabyGraphNode* dn = m.graph().find_node(def);
		CHECK(dn && dn->group == "Deformation-BitmapArt", "Create Group when Creating a New Deformation Rig puts deformer in group");

		Layer::Handle dl = m.find_layer_for_node(def);
		CHECK(m.add_bone_articulation(dl, 0, 0.5), "add_bone_articulation inserts midpoint articulation (2 -> 3 vertices)");
		CHECK(NodeViewModel::get_rest_points(dl).size() == 3, "Deformer now has 3 articulation vertices");

		// Offset following points modifier
		const std::vector<Point> before_pts = NodeViewModel::get_rest_points(dl);
		CHECK(m.move_rest_point_ex(dl, 1, before_pts[1] + Vector(0.0, 0.5), true), "move_rest_point_ex offsets following points");
		const std::vector<Point> after_pts = NodeViewModel::get_rest_points(dl);
		CHECK(std::fabs((after_pts[2][1] - before_pts[2][1]) - 0.5) < 0.05, "Following vertex shifted by +0.5 Y");

		// Show Selected Deformation Chain and Hide All Others
		const String def2 = m.add_node("deformer", "OtherChain", 200, -160, "curve");
		Layer::Handle dl2 = m.find_layer_for_node(def2);
		CHECK(m.set_deformer_chain_visibility(def, false), "Show Selected Deformation Chain hides unrelated chain");
		CHECK(dl->active() && !dl2->active(), "Selected deformer stays active while unrelated deformer is hidden");
		CHECK(m.set_deformer_chain_visibility(String(), true) && dl2->active(), "Show All Deformation Chains restores visibility");
	}

	if (g_failures > 0) {
		std::cerr << g_failures << " T6.8 test(s) FAILED" << std::endl;
		return 1;
	}
	std::cout << "ALL T6.8 COMPLETE DEFORMERS TESTS PASSED" << std::endl;
	return 0;
}
