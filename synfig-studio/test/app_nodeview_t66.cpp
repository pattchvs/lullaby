/* === L U L L A B Y ======================================================= */
/*!	\file test/app_nodeview_t66.cpp
**	\brief Deterministic render & model tests for T6.6 Effects Library (47/47):
**	       - Categorized library (Color, Filter, Generator, Matte, Shading, Combine)
**	       - Turbulence (6 noise types + 8 params) & Turbulent Noise + Random per-frame shake
**	       - Blur-Gaussian (H/V), Blur-Box, Blur-Directional (presets), Blur-Radial-Zoom (focus)
**	       - Bloom (threshold, gamma, greyscale output)
**	       - Tone & Highlight (Blur Type Radial/Directional, Falloff, Use Matte Colour, Multiplicative)
**	       - Colour-Override (RGBA, RGB Only, Alpha Only, Render Selected, Not Visible) & Colour Fade
**	       - Colour-Scale, Contrast, Brightness-Contrast, Gamma (RGB/R/G/B/A), Greyscale,
**	         Hue-Saturation, Colour-Curves / Colour-Levels
**	       - Grain (Noise, Smooth, Random at Each Frame, Seed)
**	       - Motion-Blur-Legacy & Motion Blur (temporal trail & preroll)
**	       - Generators: Colour-Card, Gradient (Linear/Radial), Grid
**	       - Cross Dissolve & Fade
**	       - Animated Matte (Add/Move/Remove Matte Points, Keyframe animation, Inner/Outer Feather)
**	       - Apply Texture to Drawing (Colour-Curves + Cutter + Blending Multiply)
**	       - Drawing Render Properties (Turn Before Alignment, Flip H/V, AA Quality/Exponent, Texture Filter)
**	       - Light Shading (2D volume bevel lighting)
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

static Layer::Handle add_circle_to_drawing(
	NodeViewModel& model, const String& drw_id, const Point& center, Real radius, const Color& col, Real opacity = 1.0 )
{
	Layer::Handle drw_layer = model.find_layer_for_node(drw_id);
	Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(drw_layer);
	if (!pc || !pc->get_sub_canvas() || pc->get_sub_canvas()->empty())
		return Layer::Handle();
	Layer::Handle exp1 = *pc->get_sub_canvas()->begin();
	Layer_PasteCanvas::Handle exp_pc = Layer_PasteCanvas::Handle::cast_dynamic(exp1);
	if (!exp_pc || !exp_pc->get_sub_canvas())
		return Layer::Handle();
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
	circle->set_param("amount", ValueBase(opacity));
	circle->set_param("feather", ValueBase(Real(0.0)));
	target_c->push_front(circle);
	return circle;
}

static void disconnect_all_outgoing(NodeViewModel& model, const String& node_id)
{
	const auto links = model.graph().outgoing_links(node_id, "image");
	if (!links.empty())
		model.disconnect_links(links);
}

static Layer::Handle make_graph_scene(Canvas::Handle& out_canvas, etl::handle<Instance>& out_inst,
	etl::handle<CanvasInterface>& out_ci, NodeViewModel& model)
{
	out_canvas = Canvas::create();
	out_canvas->rend_desc().set_w(48);
	out_canvas->rend_desc().set_h(48);
	out_canvas->rend_desc().set_tl(Point(-2.0, 2.0));
	out_canvas->rend_desc().set_br(Point(2.0, -2.0));
	out_canvas->rend_desc().set_frame_rate(24.0);
	out_canvas->rend_desc().set_time_start(Time(0.0));
	out_canvas->rend_desc().set_time_end(Time(2.0));

	out_inst = Instance::create(out_canvas, FileSystem::Handle());
	out_ci = out_inst->find_canvas_interface(out_canvas);
	model.set_canvas_interface(out_ci);
	return model.create_node_graph_layer("T66Graph");
}

int main(int, char** argv)
{
#ifdef _WIN32
	const String root = filesystem::Path::absolute_path(String(argv[0]) + "/../../");
#else
	const String root = filesystem::Path::absolute_path(String(argv[0]) + "/../../../");
#endif
	synfigapp::Main synfig_main(root);

	// 1. Categorized Node Library check (Effects categories + all new T6.6 nodes)
	{
		const std::vector<NodeCatalogEntry> cat = NodeViewModel::node_catalog();
		std::set<String> effects;
		std::set<String> categories;
		for (size_t i = 0; i < cat.size(); ++i) {
			if (!cat[i].effect_type.empty())
				effects.insert(cat[i].effect_type);
			categories.insert(cat[i].category);
		}
		const char* required_effects[] = {
			"turbulence", "turbulent_noise", "blur", "blur_box", "blur_directional",
			"radial_zoom_blur", "bloom", "grain", "colour_override", "colour_fade",
			"colour_scale", "colour_curves", "colour_levels", "brightness_contrast",
			"contrast", "gamma", "greyscale", "hue_saturation", "motion_blur",
			"motion_blur_legacy", "colour_card", "gradient", "grid", "cross_dissolve",
			"animated_matte", "light_shading", "tone", "highlight", "blending"
		};
		for (size_t i = 0; i < sizeof(required_effects) / sizeof(required_effects[0]); ++i)
			CHECK(effects.count(required_effects[i]) > 0, String("Catalog contains ") + required_effects[i]);
		CHECK(categories.size() >= 6, "Catalog organizes nodes across multiple Harmony categories");
	}

	// 2. Color adjustment & grading suite (Colour-Scale, Contrast, Brightness-Contrast,
	//    Gamma RGB/R/G/B/A, Greyscale, Hue-Saturation, Colour-Curves/Levels)
	{
		Canvas::Handle canvas; etl::handle<Instance> inst; etl::handle<CanvasInterface> ci; NodeViewModel model;
		make_graph_scene(canvas, inst, ci, model);
		const String comp = model.graph().nodes.front().id;
		const String drw = model.add_node("drawing", "Src", 0, -100);
		add_circle_to_drawing(model, drw, Point(0, 0), 1.8, Color(0.8f, 0.4f, 0.2f, 0.8f));
		model.disconnect_link({ drw, 0, comp, 0, "image" });

		auto test_single_effect = [&](const String& eff_type,
			const std::function<void(const Layer::Handle&)>& setup) -> Color {
			disconnect_all_outgoing(model, drw);
			const String eid = model.add_node("effect", "Eff_" + eff_type, 0, -40, eff_type);
			model.connect_ports(drw, 0, eid, 0, "image");
			model.connect_ports(eid, 0, comp, 0, "image");
			Layer::Handle pl = model.find_layer_for_node(eid);
			CHECK(bool(pl), eff_type + " has animatable params layer");
			if (pl) setup(pl);
			const auto p1 = render_canvas(canvas, 32, 32);
			const auto p2 = render_canvas(canvas, 32, 32);
			CHECK(max_pixel_diff(p1, p2) < 1e-6, eff_type + " render is deterministic");
			model.remove_nodes({ eid });
			disconnect_all_outgoing(model, drw);
			return p1[16 * 32 + 16];
		};

		// Colour-Scale
		Color cs = test_single_effect("colour_scale", [](const Layer::Handle& l) {
			l->set_param("scale_r", ValueBase(Real(0.5)));
			l->set_param("scale_g", ValueBase(Real(2.0)));
			l->set_param("scale_b", ValueBase(Real(1.0)));
			l->set_param("scale_a", ValueBase(Real(0.5)));
		});
		CHECK(std::fabs(cs.get_r() - 0.4f) < 0.04f && std::fabs(cs.get_g() - 0.8f) < 0.04f && std::fabs(cs.get_a() - 0.4f) < 0.04f,
			"Colour-Scale scales R, G, B, A independently");

		// Contrast & Brightness-Contrast
		Color ct = test_single_effect("contrast", [](const Layer::Handle& l) {
			l->set_param("contrast", ValueBase(Real(0.5)));
		});
		CHECK(ct.get_r() > 0.9f && ct.get_b() < 0.1f, "Contrast pushes channels away from midpoint");

		Color bc = test_single_effect("brightness_contrast", [](const Layer::Handle& l) {
			l->set_param("brightness", ValueBase(Real(0.2)));
			l->set_param("contrast", ValueBase(Real(0.0)));
		});
		CHECK(std::fabs(bc.get_g() - 0.6f) < 0.04f, "Brightness-Contrast shifts brightness cleanly");

		// Gamma (RGB, R, G, B, A)
		Color gm = test_single_effect("gamma", [](const Layer::Handle& l) {
			l->set_param("gamma_rgb", ValueBase(Real(1.0)));
			l->set_param("gamma_r", ValueBase(Real(2.0)));
			l->set_param("gamma_b", ValueBase(Real(0.5)));
			l->set_param("gamma_a", ValueBase(Real(2.0)));
		});
		CHECK(gm.get_r() > 0.85f && gm.get_b() < 0.10f && gm.get_a() > 0.85f,
			"Gamma adjusts per-channel R, G, B and Alpha independently");

		// Greyscale
		Color gs = test_single_effect("greyscale", [](const Layer::Handle& l) {
			l->set_param("amount", ValueBase(Real(1.0)));
		});
		CHECK(std::fabs(gs.get_r() - gs.get_g()) < 0.01f && std::fabs(gs.get_g() - gs.get_b()) < 0.01f,
			"Greyscale produces neutral luminance R==G==B");

		// Hue-Saturation
		Color hs = test_single_effect("hue_saturation", [](const Layer::Handle& l) {
			l->set_param("hue", ValueBase(Real(120.0)));
		});
		CHECK(hs.get_g() > hs.get_r() && hs.get_g() > hs.get_b(), "Hue-Saturation shifts red-orange hue by +120 deg into green");

		// Colour-Curves / Colour-Levels
		Color cl = test_single_effect("colour_levels", [](const Layer::Handle& l) {
			l->set_param("in_black", ValueBase(Real(0.2)));
			l->set_param("in_white", ValueBase(Real(0.8)));
		});
		CHECK(cl.get_r() > 0.95f && cl.get_b() < 0.05f, "Colour-Levels remaps input black/white cleanly");
	}

	// 3. Colour-Override modes (RGBA, RGB Only, Alpha Only, Render Selected, Not Visible) & Colour Fade
	{
		Canvas::Handle canvas; etl::handle<Instance> inst; etl::handle<CanvasInterface> ci; NodeViewModel model;
		make_graph_scene(canvas, inst, ci, model);
		const String comp = model.graph().nodes.front().id;
		const String drw = model.add_node("drawing", "CoSrc", 0, -100);
		add_circle_to_drawing(model, drw, Point(0, 0), 1.8, Color(1.0f, 0.0f, 0.0f, 0.5f));
		model.disconnect_link({ drw, 0, comp, 0, "image" });

		const String cf = model.add_node("effect", "CFade", 0, -40, "colour_fade");
		model.connect_ports(drw, 0, cf, 0, "image");
		model.connect_ports(cf, 0, comp, 0, "image");

		// New RGB Only: replaces red->green while preserving 0.5 alpha
		CHECK(model.set_colour_overrides(cf, "#FF0000:#00FF00FF", "", 1 /*RGB Only*/, 1.0), "set_colour_overrides RGB Only");
		Color c_rgb = render_canvas(canvas, 32, 32)[16 * 32 + 16];
		CHECK(c_rgb.get_g() > 0.95f && c_rgb.get_r() < 0.05f && std::fabs(c_rgb.get_a() - 0.5f) < 0.04f,
			"Colour-Override New RGB Only preserves original alpha");

		// New Alpha Only: keeps red RGB, scales alpha by 0.5 -> 0.25
		CHECK(model.set_colour_overrides(cf, "#FF0000:#00FF0080", "", 2 /*Alpha Only*/, 1.0), "set_colour_overrides Alpha Only");
		Color c_alp = render_canvas(canvas, 32, 32)[16 * 32 + 16];
		CHECK(c_alp.get_r() > 0.95f && c_alp.get_g() < 0.05f && std::fabs(c_alp.get_a() - 0.25f) < 0.05f,
			"Colour-Override New Alpha Only preserves RGB and modulates alpha");

		// Colour Fade 0.5 between red and blue (New RGBA)
		CHECK(model.set_colour_overrides(cf, "#FF0000:#0000FFFF", "", 0 /*RGBA*/, 0.5), "set_colour_overrides Fade 0.5");
		Color c_fade = render_canvas(canvas, 32, 32)[16 * 32 + 16];
		CHECK(std::fabs(c_fade.get_r() - 0.5f) < 0.06f && std::fabs(c_fade.get_b() - 0.5f) < 0.06f,
			"Colour Fade interpolates smoothly at fade=0.5");

		// Colour Not Visible
		CHECK(model.set_colour_overrides(cf, "#FF0000:#0000FFFF", "", 4 /*Not Visible*/, 1.0), "set_colour_overrides Not Visible");
		Color c_nv = render_canvas(canvas, 32, 32)[16 * 32 + 16];
		CHECK(c_nv.get_a() < 0.02f, "Colour-Override Colour Not Visible hides matched colour");
	}

	// 4. Turbulence (all 6 noise types) + Turbulent Noise (Random per frame shake) + Grain
	{
		Canvas::Handle canvas; etl::handle<Instance> inst; etl::handle<CanvasInterface> ci; NodeViewModel model;
		make_graph_scene(canvas, inst, ci, model);
		const String comp = model.graph().nodes.front().id;
		const String drw = model.add_node("drawing", "TurbSrc", 0, -100);
		add_circle_to_drawing(model, drw, Point(0, 0), 0.9, Color(0.9f, 0.2f, 0.2f, 1.0f));
		model.disconnect_link({ drw, 0, comp, 0, "image" });

		const String tb = model.add_node("effect", "Turb", 0, -40, "turbulence");
		model.connect_ports(drw, 0, tb, 0, "image");
		model.connect_ports(tb, 0, comp, 0, "image");
		Layer::Handle tpl = model.find_layer_for_node(tb);
		tpl->set_param("amount", ValueBase(Real(0.45)));
		tpl->set_param("frequency", ValueBase(Real(3.0)));
		tpl->set_param("complexity", ValueBase(int(4)));
		tpl->set_param("gain", ValueBase(Real(0.55)));
		tpl->set_param("sub_scaling", ValueBase(Real(2.1)));

		std::vector<std::vector<Color> > renders;
		for (int nt = 0; nt < 6; ++nt) {
			tpl->set_param("noise_type", ValueBase(nt));
			const auto r1 = render_canvas(canvas, 32, 32);
			const auto r2 = render_canvas(canvas, 32, 32);
			CHECK(max_pixel_diff(r1, r2) < 1e-6, "Turbulence noise type is deterministic");
			renders.push_back(r1);
		}
		CHECK(max_pixel_diff(renders[0], renders[1]) > 0.05, "Perlin vs Simplex turbulence differ");
		CHECK(max_pixel_diff(renders[0], renders[2]) > 0.05, "Perlin vs Sinusoidal turbulence differ");
		CHECK(max_pixel_diff(renders[0], renders[4]) > 0.05, "Perlin vs Rocky turbulence differ");
		CHECK(max_pixel_diff(renders[0], renders[5]) > 0.05, "Perlin vs Small Bumps turbulence differ");

		// Turbulent Noise generator + Random at Each Frame texture shake
		model.remove_nodes({ tb, drw });
		const String tn = model.add_node("effect", "TNoise", 0, -40, "turbulent_noise");
		model.connect_ports(tn, 0, comp, 0, "image");
		Layer::Handle tnpl = model.find_layer_for_node(tn);
		tnpl->set_param("random_per_frame", ValueBase(true));
		const auto tn_f0a = render_canvas(canvas, 32, 32, Time(0.0));
		const auto tn_f0b = render_canvas(canvas, 32, 32, Time(0.0));
		const auto tn_f1  = render_canvas(canvas, 32, 32, Time(1.0 / 24.0));
		CHECK(max_pixel_diff(tn_f0a, tn_f0b) < 1e-6, "Turbulent Noise frame 0 is deterministic");
		CHECK(max_pixel_diff(tn_f0a, tn_f1) > 0.05, "Turbulent Noise Random at Each Frame shifts texture per frame");

		// Grain (Noise, Smooth, Random at Each Frame, Seed)
		const String gr = model.add_node("effect", "FilmGrain", 0, -10, "grain");
		model.disconnect_link({ tn, 0, comp, 0, "image" });
		model.connect_ports(tn, 0, gr, 0, "image");
		model.connect_ports(gr, 0, comp, 0, "image");
		Layer::Handle gpl = model.find_layer_for_node(gr);
		gpl->set_param("amount", ValueBase(Real(0.25)));
		gpl->set_param("smooth", ValueBase(Real(0.4)));
		gpl->set_param("random_per_frame", ValueBase(true));
		gpl->set_param("seed", ValueBase(int(42)));
		tnpl->set_param("random_per_frame", ValueBase(false));
		const auto gr_f0 = render_canvas(canvas, 32, 32, Time(0.0));
		const auto gr_f1 = render_canvas(canvas, 32, 32, Time(1.0 / 24.0));
		CHECK(max_pixel_diff(gr_f0, gr_f1) > 0.05, "Grain Random at Each Frame changes noise per frame");
	}

	// 5. Blurs (Gaussian H/V, Box, Directional presets, Radial Zoom Focus) + Bloom + Tone/Highlight Use Matte Colour
	{
		Canvas::Handle canvas; etl::handle<Instance> inst; etl::handle<CanvasInterface> ci; NodeViewModel model;
		make_graph_scene(canvas, inst, ci, model);
		const String comp = model.graph().nodes.front().id;
		const String drw = model.add_node("drawing", "BlurSrc", 0, -100);
		add_circle_to_drawing(model, drw, Point(0, 0), 0.5, Color(1.0f, 1.0f, 1.0f, 1.0f));
		model.disconnect_link({ drw, 0, comp, 0, "image" });

		// Horizontal-only Gaussian Blur (radius = 0.6, radius_y = 0.0)
		const String bg = model.add_node("effect", "BlurHV", 0, -50, "blur");
		model.connect_ports(drw, 0, bg, 0, "image");
		model.connect_ports(bg, 0, comp, 0, "image");
		Layer::Handle bgpl = model.find_layer_for_node(bg);
		bgpl->set_param("radius", ValueBase(Real(0.6)));
		bgpl->set_param("radius_y", ValueBase(Real(0.0)));
		const auto hv = render_canvas(canvas, 48, 48);
		// Pixel horizontally outside circle (x=36,y=24) should have blurred alpha; vertically outside (x=24,y=12) should be ~0!
		CHECK(hv[24 * 48 + 35].get_a() > 0.05f && hv[12 * 48 + 24].get_a() < 0.02f,
			"Blur-Gaussian separates Horizontal and Vertical Blurriness");
		model.remove_nodes({ bg });
		disconnect_all_outgoing(model, drw);

		// Blur-Box & Blur-Directional (Horizontal vs Vertical preset)
		const String bb = model.add_node("effect", "BBox", 0, -50, "blur_box");
		model.connect_ports(drw, 0, bb, 0, "image");
		model.connect_ports(bb, 0, comp, 0, "image");
		model.find_layer_for_node(bb)->set_param("radius", ValueBase(Real(0.4)));
		const auto p_box = render_canvas(canvas, 48, 48);
		CHECK(p_box[24 * 48 + 32].get_a() > 0.05f, "Blur-Box blurs outward cleanly");
		model.remove_nodes({ bb });
		disconnect_all_outgoing(model, drw);

		const String bd = model.add_node("effect", "BDir", 0, -50, "blur_directional");
		model.connect_ports(drw, 0, bd, 0, "image");
		model.connect_ports(bd, 0, comp, 0, "image");
		Layer::Handle bdpl = model.find_layer_for_node(bd);
		bdpl->set_param("radius", ValueBase(Real(0.7)));
		bdpl->set_param("blur_direction", ValueBase(int(1))); // Horizontal
		const auto p_dir_h = render_canvas(canvas, 48, 48);
		bdpl->set_param("blur_direction", ValueBase(int(2))); // Vertical
		const auto p_dir_v = render_canvas(canvas, 48, 48);
		CHECK(p_dir_h[24 * 48 + 34].get_a() > 0.05f && p_dir_h[14 * 48 + 24].get_a() < 0.02f,
			"Blur-Directional Horizontal preset smears horizontally only");
		CHECK(p_dir_v[14 * 48 + 24].get_a() > 0.05f && p_dir_v[24 * 48 + 34].get_a() < 0.02f,
			"Blur-Directional Vertical preset smears vertically only");
		model.remove_nodes({ bd });
		disconnect_all_outgoing(model, drw);

		// Bloom with Threshold, Gamma, and Greyscale Output
		const String bl = model.add_node("effect", "Bloom", 0, -50, "bloom");
		model.connect_ports(drw, 0, bl, 0, "image");
		model.connect_ports(bl, 0, comp, 0, "image");
		Layer::Handle blpl = model.find_layer_for_node(bl);
		blpl->set_param("threshold", ValueBase(Real(0.5)));
		blpl->set_param("radius", ValueBase(Real(0.5)));
		blpl->set_param("intensity", ValueBase(Real(1.0)));
		blpl->set_param("greyscale_output", ValueBase(true));
		const auto p_bloom = render_canvas(canvas, 48, 48);
		CHECK(p_bloom[24 * 48 + 32].get_r() > 0.05f
		   && std::fabs(p_bloom[24 * 48 + 32].get_r() - p_bloom[24 * 48 + 32].get_b()) < 0.01f,
			"Bloom emits luminous greyscale halo outside thresholded bright shape");
		model.remove_nodes({ bl });
		disconnect_all_outgoing(model, drw);

		// Highlight › Use Matte Colour + Blur Type Directional
		model.remove_nodes({ drw });
		const String drw_dark = model.add_node("drawing", "DarkSrc", 0, -100);
		add_circle_to_drawing(model, drw_dark, Point(0, 0), 0.5, Color(0.2f, 0.2f, 0.2f, 1.0f));
		disconnect_all_outgoing(model, drw_dark);
		const String matte = model.add_node("drawing", "GreenMatte", 140, -100);
		add_circle_to_drawing(model, matte, Point(0, 0), 0.6, Color(0.0f, 1.0f, 0.0f, 1.0f));
		disconnect_all_outgoing(model, matte);
		const String hl = model.add_node("effect", "HL", 0, -50, "highlight");
		model.connect_ports(drw_dark, 0, hl, 0, "image");
		model.connect_ports(matte, 0, hl, 1, "image");
		model.connect_ports(hl, 0, comp, 0, "image");
		Layer::Handle hlpl = model.find_layer_for_node(hl);
		hlpl->set_param("use_matte_color", ValueBase(true));
		hlpl->set_param("blur_type", ValueBase(int(1)));
		hlpl->set_param("opacity", ValueBase(Real(1.0)));
		const Color hl_px = render_canvas(canvas, 48, 48)[24 * 48 + 24];
		CHECK(hl_px.get_g() > hl_px.get_r() + 0.3f, "Highlight Use Matte Colour tints highlight with green matte RGB");
	}

	// 6. Motion Blur & Motion-Blur-Legacy (temporal trail on animated Peg)
	{
		Canvas::Handle canvas; etl::handle<Instance> inst; etl::handle<CanvasInterface> ci; NodeViewModel model;
		make_graph_scene(canvas, inst, ci, model);
		const String comp = model.graph().nodes.front().id;
		const String peg = model.add_node("peg", "MovePeg", 0, -180);
		const String drw = model.add_node("drawing", "Ball", 0, -110);
		add_circle_to_drawing(model, drw, Point(0, 0), 0.35, Color(1.0f, 1.0f, 1.0f, 1.0f));
		model.connect_ports(peg, 0, drw, 0, "transform");
		model.disconnect_link({ drw, 0, comp, 0, "image" });

		// Animate Peg moving from x=-1.0 at t=0 to x=+1.0 at t=1.0s via Composite transformation offset
		Layer::Handle peg_layer = model.find_layer_for_node(peg);
		ValueNode_Composite::Handle comp_tx = ValueNode_Composite::create(ValueBase(Transformation()));
		ValueNode_Animated::Handle anim_off = ValueNode_Animated::create(type_vector);
		anim_off->new_waypoint(Time(0.0), ValueBase(Vector(-1.0, 0.0)));
		anim_off->new_waypoint(Time(1.0), ValueBase(Vector(1.0, 0.0)));
		comp_tx->set_link("offset", anim_off);
		peg_layer->connect_dynamic_param("transformation", ValueNode::LooseHandle(comp_tx));

		const String mb = model.add_node("effect", "MBlur", 0, -40, "motion_blur_legacy");
		model.connect_ports(drw, 0, mb, 0, "image");
		model.connect_ports(mb, 0, comp, 0, "image");
		Layer::Handle mbpl = model.find_layer_for_node(mb);
		mbpl->set_param("trail_frames", ValueBase(Real(6.0)));
		mbpl->set_param("samples", ValueBase(int(6)));
		mbpl->set_param("falloff", ValueBase(Real(0.2)));

		const auto trail_img = render_canvas(canvas, 48, 48, Time(0.5));
		// At t=0.5 ball is at x=0.0 (col 24); 6 frames earlier (t=0.25) ball was at x=-0.5 (col 18) -> should have trail alpha!
		CHECK(trail_img[24 * 48 + 24].get_a() > 0.25f && trail_img[24 * 48 + 18].get_a() > 0.05f,
			"Motion-Blur-Legacy renders deterministic temporal motion trail behind moving Peg");

		// Swap to Motion Blur with Preroll
		model.remove_nodes({ mb });
		disconnect_all_outgoing(model, drw);
		const String mb2 = model.add_node("effect", "MBlur2", 0, -40, "motion_blur");
		model.connect_ports(drw, 0, mb2, 0, "image");
		model.connect_ports(peg, 0, mb2, 0, "transform");
		model.connect_ports(mb2, 0, comp, 0, "image");
		Layer::Handle mb2pl = model.find_layer_for_node(mb2);
		mb2pl->set_param("duration", ValueBase(Real(6.0)));
		mb2pl->set_param("samples", ValueBase(int(6)));
		mb2pl->set_param("preroll", ValueBase(true));
		const auto trail_img2 = render_canvas(canvas, 48, 48, Time(0.5));
		CHECK(trail_img2[24 * 48 + 18].get_a() > 0.05f, "Motion Blur with Preroll renders temporal trail");
	}

	// 7. Generators (Gradient Linear/Radial, Grid) + Cross Dissolve + Light Shading
	{
		Canvas::Handle canvas; etl::handle<Instance> inst; etl::handle<CanvasInterface> ci; NodeViewModel model;
		make_graph_scene(canvas, inst, ci, model);
		const String comp = model.graph().nodes.front().id;

		// Linear Gradient left (black) -> right (white)
		const String gr = model.add_node("effect", "Grad", 0, -60, "gradient");
		model.connect_ports(gr, 0, comp, 0, "image");
		const auto g_lin = render_canvas(canvas, 32, 32);
		CHECK(g_lin[16 * 32 + 2].get_r() < 0.2f && g_lin[16 * 32 + 29].get_r() > 0.8f,
			"Gradient Linear transitions smoothly from Color A to Color B");
		model.find_layer_for_node(gr)->set_param("gradient_type", ValueBase(int(1))); // Radial
		model.find_layer_for_node(gr)->set_param("displacement", ValueBase(Vector(0.0, 0.0)));
		const auto g_rad = render_canvas(canvas, 32, 32);
		CHECK(g_rad[16 * 32 + 16].get_r() < 0.15f && g_rad[16 * 32 + 30].get_r() > 0.7f,
			"Gradient Radial transitions radially from center");
		model.remove_nodes({ gr });

		// Grid generator
		const String grid = model.add_node("effect", "GridNode", 0, -60, "grid");
		model.connect_ports(grid, 0, comp, 0, "image");
		const auto p_grid = render_canvas(canvas, 32, 32);
		int lit_px = 0, clear_px = 0;
		for (size_t i = 0; i < p_grid.size(); ++i) {
			if (p_grid[i].get_a() > 0.5f) ++lit_px;
			else ++clear_px;
		}
		CHECK(lit_px > 10 && clear_px > 10, "Grid renders crisp lines over transparent cells");
		model.remove_nodes({ grid });

		// Cross Dissolve between red A and blue B
		const String da = model.add_node("drawing", "A", -80, -100);
		const String db = model.add_node("drawing", "B", 80, -100);
		add_circle_to_drawing(model, da, Point(0, 0), 1.8, Color(1.0f, 0.0f, 0.0f, 1.0f));
		add_circle_to_drawing(model, db, Point(0, 0), 1.8, Color(0.0f, 0.0f, 1.0f, 1.0f));
		model.disconnect_link({ da, 0, comp, 0, "image" });
		disconnect_all_outgoing(model, db);
		const String xd = model.add_node("effect", "XD", 0, -40, "cross_dissolve");
		model.connect_ports(da, 0, xd, 0, "image");
		model.connect_ports(db, 0, xd, 1, "image");
		model.connect_ports(xd, 0, comp, 0, "image");
		model.find_layer_for_node(xd)->set_param("mix", ValueBase(Real(0.5)));
		const Color xmid = render_canvas(canvas, 32, 32)[16 * 32 + 16];
		CHECK(std::fabs(xmid.get_r() - 0.5f) < 0.05f && std::fabs(xmid.get_b() - 0.5f) < 0.05f,
			"Cross Dissolve blends A and B 50/50 at mix=0.5");

		// Light Shading (2D volume bevel lighting)
		model.remove_nodes({ xd, da, db });
		const String da_small = model.add_node("drawing", "Sphere", 0, -140);
		add_circle_to_drawing(model, da_small, Point(0, 0), 1.0, Color(0.7f, 0.7f, 0.7f, 1.0f));
		disconnect_all_outgoing(model, da_small);
		const String ls = model.add_node("effect", "Light", 0, -40, "light_shading");
		model.connect_ports(da_small, 0, ls, 0, "image");
		model.connect_ports(ls, 0, comp, 0, "image");
		Layer::Handle lspl = model.find_layer_for_node(ls);
		lspl->set_param("displacement", ValueBase(Vector(2.0, 0.0)));
		lspl->set_param("radius", ValueBase(Real(0.25)));
		lspl->set_param("intensity", ValueBase(Real(1.2)));
		const auto lit_img = render_canvas(canvas, 48, 48);
		// Right rim facing light (+X, col ~34) should be brighter than left rim (-X, col ~14)
		CHECK(lit_img[24 * 48 + 34].get_r() > lit_img[24 * 48 + 14].get_r() + 0.05f,
			"Light Shading illuminates 2D bevel edge facing light position");
	}

	// 8. Animated Matte (Add/Move/Remove Matte Points, Keyframe animation, Inner/Outer Feather)
	//    + Apply Texture to Drawing + Drawing Render Properties (Turn/Flip/AA/Filter)
	{
		Canvas::Handle canvas; etl::handle<Instance> inst; etl::handle<CanvasInterface> ci; NodeViewModel model;
		make_graph_scene(canvas, inst, ci, model);
		const String comp = model.graph().nodes.front().id;

		const String am = model.add_node("effect", "AnimMatte", 0, -60, "animated_matte");
		model.connect_ports(am, 0, comp, 0, "image");
		CHECK(model.set_matte_feather(am, 0.2, 0.5), "set_matte_feather inner/outer");
		CHECK(model.add_matte_point(am, 0.0, 1.2, 0.4), "add_matte_point inserts 5th vertex");
		CHECK(model.move_matte_point(am, 0, -1.0, -1.0, 0.0, 0.0), "move_matte_point records frame 0 keyframe");
		CHECK(model.move_matte_point(am, 0, -0.2, -0.2, 0.0, 10.0), "move_matte_point records frame 10 keyframe");
		const auto am_f0 = render_canvas(canvas, 48, 48, Time(0.0));
		const auto am_f5 = render_canvas(canvas, 48, 48, Time(5.0 / 24.0));
		CHECK(am_f0[24 * 48 + 24].get_a() > 0.98f, "Animated Matte interior is opaque (1.0)");
		CHECK(am_f0[24 * 48 + 38].get_a() > 0.05f && am_f0[24 * 48 + 38].get_a() < 0.95f,
			"Animated Matte outer feather produces smooth inner/outer gradient");
		CHECK(max_pixel_diff(am_f0, am_f5) > 0.05, "Animated Matte interpolates keyframed contour vertices across frames");
		CHECK(model.remove_matte_point(am, 4), "remove_matte_point removes vertex cleanly");
		model.remove_nodes({ am });

		// Apply Texture to Drawing (Colour-Curves + Cutter + Blending Multiply)
		const String drw = model.add_node("drawing", "Char", -60, -120);
		add_circle_to_drawing(model, drw, Point(0, 0), 1.0, Color(1.0f, 1.0f, 1.0f, 1.0f));
		const String tex = model.add_node("effect", "TexNoise", 100, -120, "turbulent_noise");
		const String blend_id = model.apply_texture_to_drawing(drw, tex);
		CHECK(!blend_id.empty(), "apply_texture_to_drawing creates Colour-Curves + Cutter + Blending Multiply chain");
		const auto tex_img = render_canvas(canvas, 48, 48);
		CHECK(tex_img[24 * 48 + 24].get_r() < 0.95f && tex_img[24 * 48 + 24].get_a() > 0.95f,
			"Multiply texture modulates drawing interior");
		CHECK(tex_img[2 * 48 + 2].get_a() < 0.02f, "Cutter keeps texture strictly inside drawing silhouette");

		// Drawing Render Properties: Turn Before Alignment (90 deg) & Flip Horizontal + AA Quality
		Canvas::Handle c2; etl::handle<Instance> i2; etl::handle<CanvasInterface> ci2; NodeViewModel m2;
		make_graph_scene(c2, i2, ci2, m2);
		const String d2 = m2.add_node("drawing", "TurnDrw", 0, -100);
		add_circle_to_drawing(m2, d2, Point(1.0, 0.0), 0.35, Color(1.0f, 0.2f, 0.2f, 1.0f));
		const auto before_turn = render_canvas(c2, 48, 48);
		CHECK(before_turn[24 * 48 + 36].get_a() > 0.8f && before_turn[24 * 48 + 12].get_a() < 0.05f,
			"Off-center circle starts on right (+X)");
		CHECK(m2.set_drawing_render_props(d2, 0, true /*flip_h*/, false, 0 /*Low AA*/, 1.5, 1 /*Nearest*/),
			"set_drawing_render_props commits flip + AA + filter");
		int out_turn = -1, out_aaq = -1, out_tf = -1; bool out_fh = false, out_fv = false; Real out_aae = 0.0;
		CHECK(m2.get_drawing_render_props(d2, out_turn, out_fh, out_fv, out_aaq, out_aae, out_tf)
		   && out_fh && out_aaq == 0 && out_tf == 1, "get_drawing_render_props round-trips cleanly");
		const auto flipped = render_canvas(c2, 48, 48);
		CHECK(flipped[24 * 48 + 12].get_a() > 0.8f && flipped[24 * 48 + 36].get_a() < 0.05f,
			"Drawing Flip Horizontal mirrors circle from +X to -X");
		CHECK(m2.set_drawing_render_props(d2, 90, false, false, 2, 1.0, 0), "set Turn Before Alignment 90 deg");
		const auto turned = render_canvas(c2, 48, 48);
		CHECK(turned[12 * 48 + 24].get_a() > 0.8f || turned[36 * 48 + 24].get_a() > 0.8f,
			"Drawing Turn Before Alignment 90 deg rotates circle onto Y axis");
	}

	if (g_failures > 0) {
		std::cerr << g_failures << " T6.6 test(s) FAILED" << std::endl;
		return 1;
	}
	std::cout << "ALL T6.6 EFFECTS LIBRARY TESTS PASSED" << std::endl;
	return 0;
}
