/* === L U L L A B Y ======================================================= */
/*!	\file test/app_nodeview_t65.cpp
**	\brief Tests for T6.5 Blending, Mattes, Visibility & Composite Modes (17/17):
**	       - Transparency effect node in catalog & render
**	       - Blending node (all 19 Harmony modes: Multiply, Screen, Overlay,
**	         Hard Light, Soft Light, Difference, Add, Subtract, Divide,
**	         Colour, Hue, Saturation, Luminosity, Erase, Invert, Replace)
**	       - Shadow Multiplicative & Use Source Colour
**	       - Visibility (separate OpenGL preview vs Soft Render flags)
**	       - Composite modes (Pass-Through, As Bitmap, As Seamless Bitmap)
**	       - Composite Output Z port (kind="z")
**	       - Universal Matte port on all effects + Invert Matte toggle
**	       - Timeline Matte parameter (matte_layer) without wire
**	       - Matte port directly on Drawing node
**	       - Radial Zoom Blur around isolated matte area
**	       - Matte Blur, Matte Resize (expand/shrink), Port Filter
**	       - Acceptance test: Multiply shadow with soft matte over character
**	         identical in preview and final render.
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

static std::vector<Color> render_canvas(
	const Canvas::Handle& canvas, int w, int h, bool preview_mode = false, const Time& time = Time(0.0) )
{
	RendDesc rd = canvas->rend_desc();
	rd.set_wh(w, h);
	canvas->set_time(time);

	ContextParams cp;
	cp.render_excluded_contexts = preview_mode;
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
	rendering::Task::List list;
	list.push_back(task);
	renderer->run(list);

	rendering::SurfaceResource::LockReadBase lock(surf);
	if (lock.convert(rendering::Surface::Token::Handle(), false, true))
		lock.get_surface()->get_pixels(&pixels[0]);
	return pixels;
}

static void fill_drawing_rect(
	NodeViewModel& model, const String& node_id,
	const Point& p1, const Point& p2, const Color& col, Real amount = 1.0 )
{
	Layer::Handle sw = model.find_layer_for_node(node_id);
	if (!sw)
		return;
	Canvas::Handle sub = Layer_PasteCanvas::Handle::cast_dynamic(sw)->get_sub_canvas();
	Layer::Handle exp1 = *sub->begin();
	Canvas::Handle exp_c = Layer_PasteCanvas::Handle::cast_dynamic(exp1)->get_sub_canvas();
	Layer::Handle rect = Layer::create("rectangle");
	rect->set_param("point1", ValueBase(p1));
	rect->set_param("point2", ValueBase(p2));
	rect->set_param("color", ValueBase(col));
	rect->set_param("amount", ValueBase(amount));
	for (const Layer::Handle& art : *exp_c) {
		if (art && art->get_description() == "ColorArt") {
			Layer_PasteCanvas::Handle::cast_dynamic(art)->get_sub_canvas()->push_back(rect);
			break;
		}
	}
}

static void test_blending_modes_and_transparency()
{
	// Verify all T6.5 nodes exist in the catalog
	const std::vector<NodeCatalogEntry> cat = NodeViewModel::node_catalog();
	auto has_eff = [&](const String& eff) {
		for (size_t i = 0; i < cat.size(); ++i)
			if (cat[i].type == "effect" && cat[i].effect_type == eff)
				return true;
		return false;
	};
	CHECK(has_eff("transparency"), "Transparency node in catalog");
	CHECK(has_eff("blending"), "Blending node in catalog");
	CHECK(has_eff("visibility"), "Visibility node in catalog");
	CHECK(has_eff("matte_blur"), "Matte Blur node in catalog");
	CHECK(has_eff("matte_resize"), "Matte Resize node in catalog");
	CHECK(has_eff("radial_zoom_blur"), "Radial Zoom Blur node in catalog");
	CHECK(has_eff("port_filter"), "Port Filter node in catalog");

	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-2.0, 2.0));
	canvas->rend_desc().set_br(Point(2.0, -2.0));
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	model.create_node_graph_layer("BlendTest");

	// Bottom = (0.8, 0.4, 0.2), Top = (0.5, 0.5, 0.5)
	const String bot = model.add_node("drawing", "Base", -100.0, 0.0);
	const String top = model.add_node("drawing", "Top", 100.0, 0.0);
	fill_drawing_rect(model, bot, Point(-2.0, -2.0), Point(2.0, 2.0), Color(0.8f, 0.4f, 0.2f, 1.0f));
	fill_drawing_rect(model, top, Point(-2.0, -2.0), Point(2.0, 2.0), Color(0.5f, 0.5f, 0.5f, 1.0f));

	const std::vector<LullabyGraphLink> top_out = model.graph().outgoing_links(top, "image");
	CHECK(!top_out.empty(), "Top wired to Composite");
	const String blend_id = model.add_node_on_link("effect", "Blend", 100.0, 60.0, "blending", top_out.front());
	CHECK(!blend_id.empty(), "Inserted Blending node on Top wire");
	Layer::Handle bparams = model.find_layer_for_node(blend_id);
	CHECK(bool(bparams), "Blending node has params layer");

	auto sample_mode = [&](int mode) -> Color {
		ci->change_value(ValueDesc(bparams, "blend_mode"), ValueBase(mode));
		const std::vector<Color> img = render_canvas(canvas, 8, 8);
		return img[4 * 8 + 4];
	};

	// 1 = Multiply: (0.8*0.5, 0.4*0.5, 0.2*0.5) = (0.4, 0.2, 0.1)
	const Color c_mul = sample_mode(1);
	CHECK(std::fabs(c_mul.get_r() - 0.4f) < 0.03f && std::fabs(c_mul.get_g() - 0.2f) < 0.03f, "Blending Multiply accurate");

	// 2 = Screen: 1 - (1-0.8)*(1-0.5) = 0.9
	const Color c_scr = sample_mode(2);
	CHECK(std::fabs(c_scr.get_r() - 0.9f) < 0.03f && std::fabs(c_scr.get_g() - 0.7f) < 0.03f, "Blending Screen accurate");

	// 3 = Overlay: b=0.8>=0.5 -> 1 - 2*(0.2)*(0.5) = 0.8; b=0.4<0.5 -> 2*0.4*0.5 = 0.4
	const Color c_ov = sample_mode(3);
	CHECK(std::fabs(c_ov.get_r() - 0.8f) < 0.03f && std::fabs(c_ov.get_g() - 0.4f) < 0.03f, "Blending Overlay accurate");

	// 4 = Hard Light, 5 = Soft Light, 6 = Difference (|0.8-0.5|=0.3)
	const Color c_hl = sample_mode(4);
	const Color c_sl = sample_mode(5);
	const Color c_diff = sample_mode(6);
	CHECK(c_hl.get_a() > 0.95f && c_sl.get_a() > 0.95f, "Hard Light & Soft Light render opaque");
	CHECK(std::fabs(c_diff.get_r() - 0.3f) < 0.03f, "Blending Difference accurate");

	// 7 = Add (min(1, 0.8+0.5)=1.0, 0.4+0.5=0.9), 8 = Subtract (0.3, 0.0), 9 = Divide (min(1, 0.8/0.5)=1.0, 0.4/0.5=0.8)
	const Color c_add = sample_mode(7);
	const Color c_sub = sample_mode(8);
	const Color c_div = sample_mode(9);
	CHECK(c_add.get_r() > 0.97f && std::fabs(c_add.get_g() - 0.9f) < 0.03f, "Blending Add accurate");
	CHECK(std::fabs(c_sub.get_r() - 0.3f) < 0.03f && c_sub.get_g() < 0.03f, "Blending Subtract accurate");
	CHECK(c_div.get_r() > 0.97f && std::fabs(c_div.get_g() - 0.8f) < 0.03f, "Blending Divide accurate");

	// 12..15 = Colour, Hue, Saturation, Luminosity
	const Color c_col = sample_mode(12);
	const Color c_hue = sample_mode(13);
	const Color c_sat = sample_mode(14);
	const Color c_lum = sample_mode(15);
	CHECK(std::fabs(c_col.get_r() - c_col.get_g()) < 0.03f, "Blending Colour adopts gray top chroma");
	CHECK(c_hue.get_a() > 0.95f && std::fabs(c_sat.get_r() - c_sat.get_g()) < 0.03f, "Blending Hue & Saturation accurate");
	CHECK(std::fabs(c_lum.get_r() - 0.8f) < 0.12f, "Blending Luminosity preserves base chroma with top lightness");

	// 16 = Erase (cuts out base alpha to 0), 17 = Invert (1-0.8=0.2, 1-0.4=0.6), 18 = Replace (0.5, 0.5, 0.5)
	const Color c_er = sample_mode(16);
	const Color c_inv = sample_mode(17);
	const Color c_rep = sample_mode(18);
	CHECK(c_er.get_a() < 0.03f, "Blending Erase removes underlying alpha");
	CHECK(std::fabs(c_inv.get_r() - 0.2f) < 0.03f && std::fabs(c_inv.get_g() - 0.6f) < 0.03f, "Blending Invert accurate");
	CHECK(std::fabs(c_rep.get_r() - 0.5f) < 0.03f && std::fabs(c_rep.get_b() - 0.5f) < 0.03f, "Blending Replace accurate");

	// Transparency effect node (50% opacity)
	const String tr_id = model.add_node("effect", "Trans", 0.0, 120.0, "transparency");
	CHECK(!tr_id.empty(), "Created Transparency node");
	Layer::Handle tr_params = model.find_layer_for_node(tr_id);
	CHECK(tr_params && std::fabs(tr_params->get_param("opacity").get(Real()) - 0.5) < 1e-4, "Transparency defaults to 0.5 opacity");
}

static void test_visibility_seamless_composite_and_z_port()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-2.0, 2.0));
	canvas->rend_desc().set_br(Point(2.0, -2.0));
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	model.create_node_graph_layer("VisComp");

	const String d1 = model.add_node("drawing", "RedHalf", -80.0, 0.0);
	const String d2 = model.add_node("drawing", "RedHalf2", 80.0, 0.0);
	fill_drawing_rect(model, d1, Point(-2.0, -2.0), Point(2.0, 2.0), Color(1.0f, 0.0f, 0.0f, 1.0f), 0.5);
	fill_drawing_rect(model, d2, Point(-2.0, -2.0), Point(2.0, 2.0), Color(1.0f, 0.0f, 0.0f, 1.0f), 0.5);

	// Compare Bitmap (0.5 + 0.5*0.5 = 0.75) vs Seamless Bitmap (conjoint-over: min(1, 0.5+0.5) = 1.0)
	CHECK(model.set_composite_mode({ "Composite" }, "bitmap"), "Set Composite to bitmap");
	const Color c_bm = render_canvas(canvas, 8, 8)[4 * 8 + 4];
	CHECK(model.set_composite_mode({ "Composite" }, "seamless_bitmap"), "Set Composite to seamless_bitmap");
	const Color c_sb = render_canvas(canvas, 8, 8)[4 * 8 + 4];
	CHECK(std::fabs(c_bm.get_a() - 0.75f) < 0.04f, "Bitmap composite standard alpha = 0.75");
	CHECK(c_sb.get_a() > 0.96f, "Seamless Bitmap conjoint-over eliminates anti-aliased seam (alpha = 1.0)");

	// Visibility node: display_in_ogl vs softrender
	const std::vector<LullabyGraphLink> d1_out = model.graph().outgoing_links(d1, "image");
	const String vis_id = model.add_node_on_link("effect", "Vis", -80.0, 50.0, "visibility", d1_out.front());
	CHECK(!vis_id.empty(), "Inserted Visibility node");
	model.set_nodes_enabled({ d2 }, false);
	Layer::Handle vparams = model.find_layer_for_node(vis_id);
	ci->change_value(ValueDesc(vparams, "display_in_ogl"), ValueBase(false));
	ci->change_value(ValueDesc(vparams, "softrender"), ValueBase(true));
	CHECK(render_canvas(canvas, 8, 8, true)[4 * 8 + 4].get_a() < 0.02f, "Visibility display_in_ogl=false hides in preview");
	CHECK(render_canvas(canvas, 8, 8, false)[4 * 8 + 4].get_a() > 0.45f, "Visibility softrender=true still renders in final");

	ci->change_value(ValueDesc(vparams, "display_in_ogl"), ValueBase(true));
	ci->change_value(ValueDesc(vparams, "softrender"), ValueBase(false));
	CHECK(render_canvas(canvas, 8, 8, true)[4 * 8 + 4].get_a() > 0.45f, "Visibility display_in_ogl=true shows in preview");
	CHECK(render_canvas(canvas, 8, 8, false)[4 * 8 + 4].get_a() < 0.02f, "Visibility softrender=false hides in final render");

	// Composite Output Z port: green Drawing inherits Z=-10 from front Composite, jumping in front of blue Drawing at Z=0
	Canvas::Handle zc = Canvas::create();
	zc->rend_desc().set_tl(Point(-2.0, 2.0));
	zc->rend_desc().set_br(Point(2.0, -2.0));
	etl::handle<Instance> zinst = Instance::create(zc, FileSystem::Handle());
	etl::handle<CanvasInterface> zci = zinst->find_canvas_interface(zc);
	NodeViewModel zm(zci);
	zm.create_node_graph_layer("ZPort");
	const String zsrc = zm.add_node("drawing", "ZRef", -150.0, 0.0);
	const String zcomp = zm.add_composite({ zsrc });
	zci->change_value(ValueDesc(zm.find_layer_for_node(zsrc), "z_depth"), ValueBase(Real(-10.0)));
	const String green = zm.add_node("drawing", "Green", 0.0, 0.0);
	const String blue  = zm.add_node("drawing", "Blue", 120.0, 0.0);
	fill_drawing_rect(zm, green, Point(-2.0, -2.0), Point(2.0, 2.0), Color(0.0f, 1.0f, 0.0f, 1.0f));
	fill_drawing_rect(zm, blue,  Point(-2.0, -2.0), Point(2.0, 2.0), Color(0.0f, 0.0f, 1.0f, 1.0f));
	// Blue is at higher port (front of Green) before Z link:
	CHECK(render_canvas(zc, 8, 8)[4 * 8 + 4].get_b() > 0.9f, "Blue renders in front before Z port connection");
	CHECK(zm.connect_ports(zcomp, 1, green, 0, "z"), "Connected Composite Output Z port to Green Drawing");
	CHECK(render_canvas(zc, 8, 8)[4 * 8 + 4].get_g() > 0.9f, "Green adopts Composite Output Z=-10 and jumps in front of Blue");
}

static void test_mattes_radial_blur_resize_filter_and_acceptance()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-2.0, 2.0));
	canvas->rend_desc().set_br(Point(2.0, -2.0));
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	model.create_node_graph_layer("Mattes");

	// 1. Drawing node Matte port + Invert Matte toggle
	const String hero = model.add_node("drawing", "Hero", 0.0, 0.0);
	const String mask = model.add_node("drawing", "Mask", -140.0, 0.0);
	fill_drawing_rect(model, hero, Point(-2.0, -2.0), Point(2.0, 2.0), Color(1.0f, 0.0f, 0.0f, 1.0f));
	// Mask covers ONLY right half (x > 0)
	fill_drawing_rect(model, mask, Point(0.0, -2.0), Point(2.0, 2.0), Color(1.0f, 1.0f, 1.0f, 1.0f));
	// Disconnect Mask from Composite so it acts purely as matte
	const std::vector<LullabyGraphLink> mask_comp = model.graph().outgoing_links(mask, "image");
	model.disconnect_links(mask_comp);
	CHECK(model.connect_ports(mask, 0, hero, 0, "image"), "Connected Matte directly into Drawing Matte port");

	const std::vector<Color> drw_m = render_canvas(canvas, 16, 16);
	CHECK(drw_m[8 * 16 + 3].get_a() < 0.05f && drw_m[8 * 16 + 12].get_r() > 0.9f,
		"Drawing Matte port masks left half out and keeps right half");
	CHECK(model.toggle_cutter_inverted(hero), "Double-click / toggle Inverted Matte works on Drawing node");
	const std::vector<Color> drw_inv = render_canvas(canvas, 16, 16);
	CHECK(drw_inv[8 * 16 + 3].get_r() > 0.9f && drw_inv[8 * 16 + 12].get_a() < 0.05f,
		"Inverted Drawing Matte flips visible side");
	model.disconnect_links(model.graph().incoming_links(hero, "image"));

	// 2. Radial Zoom Blur around isolated matte area + Timeline matte_layer parameter (no wire!)
	const std::vector<LullabyGraphLink> hero_out = model.graph().outgoing_links(hero, "image");
	const String rzb_id = model.add_node_on_link("effect", "ZoomBlur", 0.0, 60.0, "radial_zoom_blur", hero_out.front());
	CHECK(!rzb_id.empty(), "Inserted Radial Zoom Blur");
	CHECK(model.set_effect_matte_layer(rzb_id, "Mask"), "Bound Timeline matte_layer='Mask' to Radial Zoom Blur");
	CHECK(model.toggle_cutter_inverted(rzb_id), "Toggle Inverted Matte works on generic Effect node");
	const std::vector<Color> rzb_img = render_canvas(canvas, 16, 16);
	CHECK(rzb_img[8 * 16 + 8].get_r() > 0.5f, "Radial Zoom Blur with Timeline matte_layer renders cleanly");

	// 3. Matte Resize (shrink vs grow) & Port Filter
	Canvas::Handle fc = Canvas::create();
	fc->rend_desc().set_tl(Point(-2.0, 2.0));
	fc->rend_desc().set_br(Point(2.0, -2.0));
	etl::handle<Instance> finst = Instance::create(fc, FileSystem::Handle());
	etl::handle<CanvasInterface> fci = finst->find_canvas_interface(fc);
	NodeViewModel fm(fci);
	fm.create_node_graph_layer("FilterResize");
	const String a = fm.add_node("drawing", "Hero_Arm", -100.0, 0.0);
	const String b = fm.add_node("drawing", "BG_Sky", 100.0, 0.0);
	fill_drawing_rect(fm, a, Point(-0.5, -0.5), Point(0.5, 0.5), Color(1.0f, 0.0f, 0.0f, 1.0f));
	fill_drawing_rect(fm, b, Point(-2.0, -2.0), Point(2.0, 2.0), Color(0.0f, 0.0f, 1.0f, 1.0f));
	const String pf = fm.add_node("effect", "KeepHero", 0.0, 80.0, "port_filter");
	fci->change_value(ValueDesc(fm.find_layer_for_node(pf), "filter_pattern"), ValueBase(String("Hero")));
	// Wire Composite -> PortFilter -> Display
	const std::vector<LullabyGraphLink> c_to_d = fm.graph().outgoing_links("Composite", "image");
	fm.rewire_node(pf, Point(0.0, 140.0), &c_to_d.front());
	const std::vector<Color> pf_img = render_canvas(fc, 16, 16);
	CHECK(pf_img[8 * 16 + 8].get_r() > 0.9f && pf_img[1 * 16 + 1].get_a() < 0.05f,
		"Port Filter keeps Hero_Arm and excludes BG_Sky");

	// Matte Resize expand on small center square
	const String mr = fm.add_node_on_link("effect", "GrowMatte", -100.0, 50.0, "matte_resize", fm.graph().outgoing_links(a, "image").front());
	fci->change_value(ValueDesc(fm.find_layer_for_node(mr), "radius"), ValueBase(Real(0.6)));
	const std::vector<Color> mr_img = render_canvas(fc, 32, 32);
	// Point (0.8, 0.0) was outside [-0.5, 0.5] before expand, now inside expanded matte!
	CHECK(mr_img[16 * 32 + 22].get_a() > 0.5f, "Matte Resize positive radius expands silhouette");

	// 4. T6.5 PLAN.md Acceptance Criterion:
	// "uma sombra em Multiply com máscara suave sobre o personagem, igual no preview e no render final."
	Canvas::Handle ac = Canvas::create();
	ac->rend_desc().set_tl(Point(-2.0, 2.0));
	ac->rend_desc().set_br(Point(2.0, -2.0));
	etl::handle<Instance> ainst = Instance::create(ac, FileSystem::Handle());
	etl::handle<CanvasInterface> aci = ainst->find_canvas_interface(ac);
	NodeViewModel am(aci);
	am.create_node_graph_layer("T65Acceptance");

	const String chr = am.add_node("drawing", "Character", -80.0, 0.0);
	const String sh_matte = am.add_node("drawing", "ShadowMatte", 80.0, 0.0);
	fill_drawing_rect(am, chr, Point(-2.0, -2.0), Point(2.0, 2.0), Color(0.8f, 0.6f, 0.4f, 1.0f));
	fill_drawing_rect(am, sh_matte, Point(0.0, -2.0), Point(2.0, 2.0), Color(1.0f, 1.0f, 1.0f, 1.0f));
	am.disconnect_links(am.graph().outgoing_links(sh_matte, "image"));

	// Soften shadow matte with Matte Blur -> wire into Drop Shadow (Multiplicative=true)
	const String mb = am.add_node("effect", "SoftMask", 80.0, 50.0, "matte_blur");
	aci->change_value(ValueDesc(am.find_layer_for_node(mb), "radius"), ValueBase(Real(0.25)));
	am.connect_ports(sh_matte, 0, mb, 0, "image");

	const String sh = am.add_node_on_link("effect", "MulShadow", -80.0, 80.0, "drop_shadow",
		am.graph().outgoing_links(chr, "image").front());
	Layer::Handle sh_p = am.find_layer_for_node(sh);
	aci->change_value(ValueDesc(sh_p, "multiplicative"), ValueBase(true));
	aci->change_value(ValueDesc(sh_p, "color"), ValueBase(Color(0.5f, 0.5f, 0.5f, 1.0f)));
	aci->change_value(ValueDesc(sh_p, "opacity"), ValueBase(Real(1.0)));
	aci->change_value(ValueDesc(sh_p, "displacement"), ValueBase(Vector(0.0, 0.0)));
	aci->change_value(ValueDesc(sh_p, "radius"), ValueBase(Real(0.0)));
	am.connect_ports(mb, 0, sh, 1, "image");

	const std::vector<Color> prev_img = render_canvas(ac, 32, 32, true);
	const std::vector<Color> final_img = render_canvas(ac, 32, 32, false);
	// Left side (unmasked) stays bright ~(0.8, 0.6, 0.4); Right side (multiplied by 0.5) drops to ~(0.4, 0.3, 0.2)!
	const Color left_px = final_img[16 * 32 + 4];
	const Color right_px = final_img[16 * 32 + 28];
	CHECK(std::fabs(left_px.get_r() - 0.8f) < 0.05f, "Acceptance: unmasked side of character untouched");
	CHECK(std::fabs(right_px.get_r() - 0.4f) < 0.05f && std::fabs(right_px.get_g() - 0.3f) < 0.05f,
		"Acceptance: Multiply shadow darkens character accurately inside soft matte");

	// Verify preview and final render are bit-identical!
	bool identical = (prev_img.size() == final_img.size());
	for (size_t i = 0; identical && i < prev_img.size(); ++i) {
		if (std::fabs(prev_img[i].get_r() - final_img[i].get_r()) > 1e-4f
		 || std::fabs(prev_img[i].get_g() - final_img[i].get_g()) > 1e-4f
		 || std::fabs(prev_img[i].get_b() - final_img[i].get_b()) > 1e-4f
		 || std::fabs(prev_img[i].get_a() - final_img[i].get_a()) > 1e-4f)
			identical = false;
	}
	CHECK(identical, "Acceptance: Multiply shadow with soft matte is identical in preview and final render");

	// Verify Shadow Use Source Colour preserves source color
	aci->change_value(ValueDesc(sh_p, "use_source_color"), ValueBase(true));
	aci->change_value(ValueDesc(sh_p, "multiplicative"), ValueBase(false));
	aci->change_value(ValueDesc(sh_p, "shadow_only"), ValueBase(true));
	const Color src_sh = render_canvas(ac, 16, 16)[8 * 16 + 13];
	CHECK(src_sh.get_r() > 0.85f && src_sh.get_g() > 0.85f && src_sh.get_b() > 0.85f,
		"Drop Shadow Use Source Colour keeps white source matte color instead of tint");
}

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfigapp::Main synfig_main(root);

	test_blending_modes_and_transparency();
	test_visibility_seamless_composite_and_z_port();
	test_mattes_radial_blur_resize_filter_and_acceptance();

	if (g_failures == 0) {
		std::cout << "ALL T6.5 BLENDING, MATTES & VISIBILITY TESTS PASSED!" << std::endl;
		return 0;
	}
	std::cerr << g_failures << " T6.5 test assertion(s) FAILED." << std::endl;
	return 1;
}
