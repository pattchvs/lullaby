/* === L U L L A B Y ======================================================= */
/*!	\file test/lullaby_node_effects.cpp
**	\brief Tests for T4.4 Node View Compositing & Effects Library:
**	       Drop Shadow, Glow, Tone, Highlight, Colour-Override (integrated
**	       with T1.1 exported canvas palettes), Apply-Peg-Transformation,
**	       Cutter, and bit-identical render-farm determinism.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#include <cmath>
#include <iostream>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfig/filesystem_path.h>
#include <synfig/layer.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/lullaby_node_graph.h>
#include <synfig/main.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/surface.h>
#include <synfig/valuenodes/valuenode_const.h>

using namespace synfig;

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

static Canvas::Handle make_character_scene(int w, int h, Layer::Handle& out_graph_layer)
{
	Canvas::Handle root = Canvas::create();
	RendDesc rd;
	rd.set_wh(w, h);
	rd.set_tl(Point(-3.0, 2.25));
	rd.set_br(Point(3.0, -2.25));
	rd.set_frame_rate(24.0f);
	root->rend_desc() = rd;

	// Export T1.1-style palette ValueNodes on root canvas
	ValueNode::Handle pal_shirt = ValueNode_Const::create(Color(0.85f, 0.20f, 0.20f, 1.0f));
	ValueNode::Handle pal_night = ValueNode_Const::create(Color(0.15f, 0.75f, 0.85f, 1.0f));
	root->add_value_node(pal_shirt, "pal_shirt");
	root->add_value_node(pal_night, "pal_night_shirt");

	Layer::Handle glayer = Layer::create("lullaby_node_graph");
	if (!glayer)
		return Canvas::Handle();

	Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(glayer);
	Canvas::Handle sub = Canvas::create_inline(root);

	// Character body square [-1, 1] x [-1, 1] in pal_shirt red
	Layer::Handle body = Layer::create("rectangle");
	body->set_description("CharBody");
	body->set_param("point1", Point(-1.0, -1.0));
	body->set_param("point2", Point(1.0, 1.0));
	body->set_param("color", Color(0.85f, 0.20f, 0.20f, 1.0f));

	// Right-half matte [0, 1.5] x [-1.5, 1.5] for Tone
	Layer::Handle tone_matte = Layer::create("rectangle");
	tone_matte->set_description("ToneMatte");
	tone_matte->set_param("point1", Point(0.0, -1.5));
	tone_matte->set_param("point2", Point(1.5, 1.5));
	tone_matte->set_param("color", Color(1.0f, 1.0f, 1.0f, 1.0f));

	// Left-top rim matte [-1.5, -0.4] x [-1.5, 1.5] for Highlight
	Layer::Handle hl_matte = Layer::create("rectangle");
	hl_matte->set_description("HighlightMatte");
	hl_matte->set_param("point1", Point(-1.5, -1.5));
	hl_matte->set_param("point2", Point(-0.4, 1.5));
	hl_matte->set_param("color", Color(1.0f, 1.0f, 1.0f, 1.0f));

	// Center small cutter matte [-0.25, 0.25]
	Layer::Handle cut_matte = Layer::create("rectangle");
	cut_matte->set_description("CutMatte");
	cut_matte->set_param("point1", Point(-0.25, -0.25));
	cut_matte->set_param("point2", Point(0.25, 0.25));
	cut_matte->set_param("color", Color(1.0f, 1.0f, 1.0f, 1.0f));

	// Peg that shifts the entire composited result by (+1.0, 0.0)
	Layer::Handle move_peg = Layer::create("translate");
	move_peg->set_description("ShiftPeg");
	move_peg->set_param("origin", Vector(1.0, 0.0));

	sub->push_back(body);
	sub->push_back(tone_matte);
	sub->push_back(hl_matte);
	sub->push_back(cut_matte);
	sub->push_back(move_peg);
	pc->set_sub_canvas(sub);

	root->push_back(glayer);
	out_graph_layer = glayer;
	return root;
}

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfig::Main synfig_main(root_path);

	const int W = 192, H = 144;
	Layer::Handle glayer;
	Canvas::Handle scene = make_character_scene(W, H, glayer);
	CHECK(bool(scene) && bool(glayer), "character scene with T1.1 palettes created");
	if (!scene || !glayer)
		return 1;

	const RendDesc& rd = scene->rend_desc();

	// 1. Full character compositing chain:
	//    CharBody -> Colour-Override (pal_shirt -> pal_night_shirt)
	//             -> Tone (right half) -> Highlight (left rim)
	//             -> Cutter (center hole) -> Drop Shadow (+0.45, -0.45) -> Display
	{
		LullabyNodeGraph g;

		LullabyGraphNode n_body;
		n_body.id = "Body"; n_body.type = "drawing"; n_body.layer = "CharBody";
		g.add_node(n_body);

		LullabyGraphNode n_cov;
		n_cov.id = "ColOv"; n_cov.type = "effect"; n_cov.effect_type = "colour_override";
		n_cov.params["palette_overrides"] = "pal_shirt:pal_night_shirt";
		n_cov.params["tolerance"] = "0.10";
		g.add_node(n_cov);

		LullabyGraphNode n_tmatte;
		n_tmatte.id = "TMatte"; n_tmatte.type = "drawing"; n_tmatte.layer = "ToneMatte";
		g.add_node(n_tmatte);

		LullabyGraphNode n_tone;
		n_tone.id = "Tone"; n_tone.type = "effect"; n_tone.effect_type = "tone";
		n_tone.params["color"] = "#0A1020";
		n_tone.params["radius"] = "0.02";
		n_tone.opacity = 0.65;
		g.add_node(n_tone);

		LullabyGraphNode n_hmatte;
		n_hmatte.id = "HMatte"; n_hmatte.type = "drawing"; n_hmatte.layer = "HighlightMatte";
		g.add_node(n_hmatte);

		LullabyGraphNode n_hl;
		n_hl.id = "HL"; n_hl.type = "effect"; n_hl.effect_type = "highlight";
		n_hl.params["color"] = "#FFFFFF";
		n_hl.params["radius"] = "0.02";
		n_hl.opacity = 0.70;
		g.add_node(n_hl);

		LullabyGraphNode n_cmatte;
		n_cmatte.id = "CMatte"; n_cmatte.type = "drawing"; n_cmatte.layer = "CutMatte";
		g.add_node(n_cmatte);

		LullabyGraphNode n_cut;
		n_cut.id = "Cutter"; n_cut.type = "cutter"; n_cut.inverted = false;
		g.add_node(n_cut);

		LullabyGraphNode n_shadow;
		n_shadow.id = "Shadow"; n_shadow.type = "effect"; n_shadow.effect_type = "drop_shadow";
		n_shadow.params["offset_x"] = "0.45";
		n_shadow.params["offset_y"] = "-0.45";
		n_shadow.params["radius"] = "0.04";
		n_shadow.params["color"] = "#000000";
		n_shadow.opacity = 0.70;
		g.add_node(n_shadow);

		LullabyGraphNode n_disp;
		n_disp.id = "Display"; n_disp.type = "display";
		g.add_node(n_disp);

		g.add_link({ "Body",   0, "ColOv",   0, "image" });
		g.add_link({ "ColOv",  0, "Tone",    0, "image" });
		g.add_link({ "TMatte", 0, "Tone",    1, "image" });
		g.add_link({ "Tone",   0, "HL",      0, "image" });
		g.add_link({ "HMatte", 0, "HL",      1, "image" });
		g.add_link({ "HL",     0, "Cutter",  0, "image" });
		g.add_link({ "CMatte", 0, "Cutter",  1, "image" });
		g.add_link({ "Cutter", 0, "Shadow",  0, "image" });
		g.add_link({ "Shadow", 0, "Display", 0, "image" });
		g.output_node_id = "Display";

		glayer->set_param("graph_xml", ValueBase(g.to_xml()));

		const std::vector<Color> img1 = render_canvas(scene, W, H);
		const std::vector<Color> img2 = render_canvas(scene, W, H);

		// Colour-Override swapped red shirt -> cyan at neutral point (-0.2, 0.6)
		const Color c_base = sample_world(img1, W, H, rd, Point(-0.15, 0.65));
		CHECK(c_base.get_a() > 0.9f && c_base.get_b() > 0.7f && c_base.get_r() < 0.35f,
		      "Colour-Override swapped T1.1 pal_shirt red to pal_night_shirt cyan");

		// Tone darkened right side (+0.6, 0.6) relative to neutral (-0.15, 0.65)
		const Color c_tone = sample_world(img1, W, H, rd, Point(0.6, 0.6));
		CHECK(c_tone.get_a() > 0.9f && c_tone.get_b() < c_base.get_b() - 0.25f,
		      "Tone cel-shaded right side darker than base");

		// Tone must NOT bleed outside character right edge (+1.3, 0.6)!
		const Color c_outside_right = sample_world(img1, W, H, rd, Point(1.3, 0.6));
		CHECK(c_outside_right.get_a() < 0.05f, "Tone does not bleed outside character silhouette");

		// Highlight brightened left rim (-0.75, 0.6) relative to neutral (-0.15, 0.65)
		const Color c_hl = sample_world(img1, W, H, rd, Point(-0.75, 0.6));
		CHECK(c_hl.get_a() > 0.9f && c_hl.get_r() > c_base.get_r() + 0.35f,
		      "Highlight brightened left rim inside character");

		// Highlight must NOT bleed outside character left edge (-1.3, 0.6)!
		const Color c_outside_left = sample_world(img1, W, H, rd, Point(-1.3, 0.6));
		CHECK(c_outside_left.get_a() < 0.05f, "Highlight does not bleed outside character silhouette");

		// Drop Shadow casts visible dark shadow at (+1.25, -1.25) outside character body!
		const Color c_shadow = sample_world(img1, W, H, rd, Point(1.25, -1.25));
		CHECK(c_shadow.get_a() > 0.4f && c_shadow.get_r() < 0.1f && c_shadow.get_b() < 0.1f,
		      "Drop Shadow casts dark shadow behind character at (+1.25,-1.25)");

		// Cutter punched hole at (0,0) (only subtle shadow or transparent, NOT opaque cyan!)
		const Color c_hole = sample_world(img1, W, H, rd, Point(0.0, 0.0));
		CHECK(c_hole.get_b() < 0.2f, "Cutter punched hole at center (0,0)");

		// 100% bit-identical determinism (workarea / render-farm parity)
		bool identical = (img1.size() == img2.size());
		for (size_t i = 0; identical && i < img1.size(); ++i) {
			if (img1[i].get_r() != img2[i].get_r()
			 || img1[i].get_g() != img2[i].get_g()
			 || img1[i].get_b() != img2[i].get_b()
			 || img1[i].get_a() != img2[i].get_a())
				identical = false;
		}
		CHECK(identical, "Full T4.4 character effects chain is 100% bit-identical deterministic");
	}

	// 2. Glow + Apply-Peg-Transformation: shift body by (+1.0, 0) and add soft yellow halo
	{
		LullabyNodeGraph g;
		LullabyGraphNode n_body;
		n_body.id = "Body"; n_body.type = "drawing"; n_body.layer = "CharBody";
		g.add_node(n_body);

		LullabyGraphNode n_peg;
		n_peg.id = "Peg"; n_peg.type = "peg"; n_peg.layer = "ShiftPeg";
		g.add_node(n_peg);

		LullabyGraphNode n_apply;
		n_apply.id = "ApplyPeg"; n_apply.type = "apply_peg";
		g.add_node(n_apply);

		LullabyGraphNode n_glow;
		n_glow.id = "Glow"; n_glow.type = "effect"; n_glow.effect_type = "glow";
		n_glow.params["radius"] = "0.55";
		n_glow.params["intensity"] = "0.95";
		n_glow.params["color"] = "#FFEE44";
		g.add_node(n_glow);

		LullabyGraphNode n_disp;
		n_disp.id = "Display"; n_disp.type = "display";
		g.add_node(n_disp);

		g.add_link({ "Peg",      0, "ApplyPeg", 0, "transform" });
		g.add_link({ "Body",     0, "ApplyPeg", 0, "image" });
		g.add_link({ "ApplyPeg", 0, "Glow",     0, "image" });
		g.add_link({ "Glow",     0, "Display",  0, "image" });
		g.output_node_id = "Display";

		glayer->set_param("graph_xml", ValueBase(g.to_xml()));
		const std::vector<Color> img = render_canvas(scene, W, H);

		// Shifted body now occupies [0.0, 2.0] x [-1.0, 1.0]: (-0.6, 0) is empty, (+1.5, 0) is opaque!
		const Color c_old = sample_world(img, W, H, rd, Point(-0.7, 0.0));
		const Color c_new = sample_world(img, W, H, rd, Point(1.5, 0.0));
		const Color c_halo = sample_world(img, W, H, rd, Point(2.08, 0.0));
		CHECK(c_old.get_a() < 0.05f, "Apply-Peg-Transformation moved body away from (-0.7,0)");
		CHECK(c_new.get_a() > 0.9f && c_new.get_r() > 0.8f, "Apply-Peg-Transformation placed body at (+1.5,0)");
		CHECK(c_halo.get_a() > 0.05f && c_halo.get_g() > 0.4f, "Glow produced soft yellow halo outside edge (+2.08,0)");
	}

	if (g_failures > 0) {
		std::cerr << g_failures << " test(s) FAILED." << std::endl;
		return 1;
	}
	std::cout << "ALL T4.4 Node Effects Library tests passed!" << std::endl;
	return 0;
}
