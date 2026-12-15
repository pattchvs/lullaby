/* === L U L L A B Y ======================================================= */
/*!	\file test/app_lighttable_artlayers_t74.cpp
**	\brief Tests for T7.4 Light Table and Art Layer Manager (merge, clone, clear,
**	       preview isolation, Line+Colour preview, display-only Light Table washout)
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#include <cmath>
#include <iostream>

#include <synfig/canvas.h>
#include <synfig/color.h>
#include <synfig/context.h>
#include <synfig/filesystem_path.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/software/surfacesw.h>
#include <synfig/rendering/surface.h>
#include <synfig/rendering/task.h>
#include <synfig/surface.h>

#include <synfigapp/artlayers.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/nodeviewmodel.h>

using namespace synfig;
using namespace synfigapp;

static int failures = 0;

#define CHECK(cond, msg) do { \
	if (!(cond)) { \
		std::cerr << "FAIL [" << __LINE__ << "]: " << (msg) << "\n"; \
		++failures; \
	} \
} while (0)

static String exe_root_path(const char* argv0)
{
	String s = argv0 ? String(argv0) : String();
#ifdef _WIN32
	return filesystem::Path::absolute_path(s + "/../../");
#else
	return filesystem::Path::absolute_path(s + "/../../../");
#endif
}

static Surface render_canvas(const Canvas::Handle& canvas, const Layer::Handle& preview_selected, bool with_preview_guard)
{
	const int w = 160, h = 160;
	rendering::Renderer::Handle renderer = rendering::Renderer::get_renderer("software");
	if (!renderer)
		renderer = rendering::Renderer::get_renderer("");
	rendering::Task::Handle task;
	if (with_preview_guard) {
		ArtLayers::ScopedPreviewGuard guard(canvas, preview_selected);
		task = canvas->get_context(ContextParams()).build_rendering_task();
	} else {
		task = canvas->get_context(ContextParams()).build_rendering_task();
	}
	rendering::SurfaceResource::Handle sr = new rendering::SurfaceResource();
	sr->create(w, h);
	task->target_surface = sr;
	task->target_rect = RectInt(0, 0, w, h);
	task->source_rect = Rect(canvas->rend_desc().get_tl(), canvas->rend_desc().get_br());
	rendering::Task::List list;
	list.push_back(task);
	renderer->run(list);
	rendering::SurfaceResource::LockRead<rendering::SurfaceSW> lock(sr);
	return lock ? lock->get_surface() : Surface();
}

static Color sample_world(const Surface& surf, const RendDesc& desc, const Point& p)
{
	const Rect r(desc.get_tl(), desc.get_br());
	const int x = static_cast<int>(std::floor((p[0] - r.minx) / (r.maxx - r.minx) * surf.get_w()));
	const int y = static_cast<int>(std::floor((p[1] - r.miny) / (r.maxy - r.miny) * surf.get_h()));
	if (x < 0 || y < 0 || x >= surf.get_w() || y >= surf.get_h())
		return Color::alpha();
	return surf[y][x];
}

static Layer::Handle add_box_in_art(
	CanvasInterface& ci,
	const Layer::Handle& drawing,
	ArtLayers::Art art,
	const Point& p1,
	const Point& p2,
	const Color& color)
{
	ArtLayers::set_current(art);
	Layer::Handle box = ci.add_drawn_layer("rectangle", drawing->get_canvas(), drawing->get_depth());
	ArtLayers::set_current(ArtLayers::AUTO);
	box->set_param("point1", ValueBase(p1));
	box->set_param("point2", ValueBase(p2));
	box->set_param("color", ValueBase(color));
	return box;
}

static void test_art_layer_manager_ops()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-3.0, 3.0));
	canvas->rend_desc().set_br(Point(3.0, -3.0));
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	model.create_node_graph_layer("Rig");
	Layer::Handle hero = model.find_layer_for_node(model.add_node("drawing", "Hero", 0.0, 0.0));

	add_box_in_art(*ci, hero, ArtLayers::OVERLAY,   Point(-2.5, 1.5),  Point(-1.5, 2.5),  Color(0, 1, 0, 1));
	add_box_in_art(*ci, hero, ArtLayers::LINE_ART,  Point(-0.5, 1.5),  Point(0.5, 2.5),   Color(0, 0, 1, 1));
	add_box_in_art(*ci, hero, ArtLayers::COLOR_ART, Point(1.5, 1.5),   Point(2.5, 2.5),   Color(1, 0, 0, 1));

	ArtLayers::ArtLayerStats st = ArtLayers::get_stats(hero);
	CHECK(st.overlay_count == 1 && st.line_count == 1 && st.color_count == 1 && st.underlay_count == 0,
		"initial art layer counts match");

	// 1. Clone LineArt -> Underlay
	CHECK(ArtLayers::clone_art_layer(*ci, hero, ArtLayers::LINE_ART, ArtLayers::UNDERLAY) == 1,
		"clone_art_layer copied 1 layer from LineArt to Underlay");
	st = ArtLayers::get_stats(hero);
	CHECK(st.line_count == 1 && st.underlay_count == 1, "clone kept source and populated Underlay");

	// 2. Merge Overlay -> ColorArt (keep_source = false empties Overlay)
	CHECK(ArtLayers::merge_art_layers(*ci, hero, ArtLayers::OVERLAY, ArtLayers::COLOR_ART, false) == 1,
		"merge_art_layers merged Overlay into ColorArt");
	st = ArtLayers::get_stats(hero);
	CHECK(st.overlay_count == 0 && st.color_count == 2, "merge moved artwork and emptied Overlay");

	// 3. Undo merge restores Overlay and ColorArt counts
	CHECK(instance->undo(), "undo merge succeeded");
	st = ArtLayers::get_stats(hero);
	CHECK(st.overlay_count == 1 && st.color_count == 1, "undo restored Overlay and ColorArt");

	// 4. Clear Underlay + undo
	CHECK(ArtLayers::clear_art_layer(*ci, hero, ArtLayers::UNDERLAY) == 1, "clear_art_layer emptied Underlay");
	CHECK(ArtLayers::get_stats(hero).underlay_count == 0, "Underlay is empty after clear");
	CHECK(instance->undo(), "undo clear restored Underlay");
	CHECK(ArtLayers::get_stats(hero).underlay_count == 1, "Underlay restored after undo");

	// 5. Toggle art layer enabled + undo
	CHECK(ArtLayers::set_art_layer_enabled(*ci, hero, ArtLayers::OVERLAY, false), "disabled Overlay art layer");
	CHECK(!ArtLayers::get_stats(hero).overlay_enabled, "Overlay reported disabled");
	CHECK(instance->undo(), "undo re-enabled Overlay");
	CHECK(ArtLayers::get_stats(hero).overlay_enabled, "Overlay re-enabled after undo");
}

static void test_art_layer_preview_and_light_table_pixels()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-3.0, 3.0));
	canvas->rend_desc().set_br(Point(3.0, -3.0));
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	model.create_node_graph_layer("Rig");

	Layer::Handle rough = model.find_layer_for_node(model.add_node("drawing", "RoughChar", 0.0, 0.0));
	Layer::Handle breakdown = model.find_layer_for_node(model.add_node("drawing", "Breakdown", 0.0, 0.0));

	// Place non-overlapping boxes in each art layer of `breakdown`
	const Point p_overlay(-2.0, 2.0);
	const Point p_line(-2.0, 0.0);
	const Point p_color(-2.0, -2.0);
	const Point p_underlay(0.0, -2.0);
	const Point p_rough(2.0, 0.0);

	add_box_in_art(*ci, breakdown, ArtLayers::OVERLAY,   p_overlay  - Vector(0.4, 0.4), p_overlay  + Vector(0.4, 0.4), Color(0, 1, 0, 1));
	add_box_in_art(*ci, breakdown, ArtLayers::LINE_ART,  p_line     - Vector(0.4, 0.4), p_line     + Vector(0.4, 0.4), Color(0, 0, 1, 1));
	add_box_in_art(*ci, breakdown, ArtLayers::COLOR_ART, p_color    - Vector(0.4, 0.4), p_color    + Vector(0.4, 0.4), Color(1, 0, 0, 1));
	add_box_in_art(*ci, breakdown, ArtLayers::UNDERLAY,  p_underlay - Vector(0.4, 0.4), p_underlay + Vector(0.4, 0.4), Color(1, 1, 0, 1));
	add_box_in_art(*ci, rough,     ArtLayers::LINE_ART,  p_rough    - Vector(0.5, 0.5), p_rough    + Vector(0.5, 0.5), Color(0, 1, 1, 1));

	int display_signal_count = 0;
	sigc::connection conn = ArtLayers::signal_display_changed().connect([&]() { ++display_signal_count; });

	// 1. Switch to Colour Art + Isolate Active Art Layer (PREVIEW_ACTIVE_ONLY)
	ArtLayers::LightTableConfig lt;
	lt.enabled = false;
	lt.breakdown_trace_mode = false;
	ArtLayers::set_light_table_config(lt);
	ArtLayers::switch_to(ArtLayers::COLOR_ART);
	ArtLayers::set_preview_mode(ArtLayers::PREVIEW_ACTIVE_ONLY);
	CHECK(display_signal_count >= 2, "display_changed signal emitted on art switch and preview mode change");
	{
		Surface s = render_canvas(canvas, breakdown, true);
		CHECK(sample_world(s, canvas->rend_desc(), p_color).get_r() > 0.9f && sample_world(s, canvas->rend_desc(), p_color).get_a() > 0.9f,
			"Colour Art visible in PREVIEW_ACTIVE_ONLY");
		CHECK(sample_world(s, canvas->rend_desc(), p_line).get_a() < 0.05f, "Line Art isolated/hidden in Colour Art only preview");
		CHECK(sample_world(s, canvas->rend_desc(), p_overlay).get_a() < 0.05f, "Overlay hidden in Colour Art only preview");
		CHECK(sample_world(s, canvas->rend_desc(), p_underlay).get_a() < 0.05f, "Underlay hidden in Colour Art only preview");
	}

	// 2. Preview Line Art and Colour Art (PREVIEW_LINE_AND_COLOR)
	ArtLayers::set_preview_mode(ArtLayers::PREVIEW_LINE_AND_COLOR);
	{
		Surface s = render_canvas(canvas, breakdown, true);
		CHECK(sample_world(s, canvas->rend_desc(), p_color).get_a() > 0.9f, "Colour Art visible in PREVIEW_LINE_AND_COLOR");
		CHECK(sample_world(s, canvas->rend_desc(), p_line).get_a() > 0.9f, "Line Art visible in PREVIEW_LINE_AND_COLOR");
		CHECK(sample_world(s, canvas->rend_desc(), p_overlay).get_a() < 0.05f, "Overlay hidden in PREVIEW_LINE_AND_COLOR");
		CHECK(sample_world(s, canvas->rend_desc(), p_underlay).get_a() < 0.05f, "Underlay hidden in PREVIEW_LINE_AND_COLOR");
	}

	// 3. Active Art Layer + Light Table washout (PREVIEW_ACTIVE_WITH_LIGHT_TABLE)
	lt.art_layer_opacity = 0.25f;
	ArtLayers::set_light_table_config(lt);
	ArtLayers::set_preview_mode(ArtLayers::PREVIEW_ACTIVE_WITH_LIGHT_TABLE);
	{
		Surface s = render_canvas(canvas, breakdown, true);
		const float a_color = sample_world(s, canvas->rend_desc(), p_color).get_a();
		const float a_line = sample_world(s, canvas->rend_desc(), p_line).get_a();
		CHECK(a_color > 0.95f, "active Colour Art at 100% opacity");
		CHECK(a_line > 0.15f && a_line < 0.38f, "non-active Line Art dimmed to ~0.25 by Art Layer Light Table");
	}

	// 4. Light Table & Breakdown Character Tracing: dim RoughChar (non-selected) while Breakdown stays 100%
	ArtLayers::set_preview_mode(ArtLayers::PREVIEW_ALL);
	lt.enabled = true;
	lt.breakdown_trace_mode = true;
	lt.other_layers_opacity = 0.30f;
	ArtLayers::set_light_table_config(lt);
	{
		Surface s_preview = render_canvas(canvas, breakdown, true);
		const float a_breakdown = sample_world(s_preview, canvas->rend_desc(), p_line).get_a();
		const float a_rough = sample_world(s_preview, canvas->rend_desc(), p_rough).get_a();
		CHECK(a_breakdown > 0.95f, "selected Breakdown drawing stays 100% opaque under Light Table");
		CHECK(a_rough > 0.20f && a_rough < 0.42f, "unselected RoughChar reference dimmed to ~0.30 for tracing");
	}

	// 5. Final render (without ScopedPreviewGuard) is 100% UNAFFECTED — non-destructive guarantee!
	{
		Surface s_final = render_canvas(canvas, breakdown, false);
		CHECK(sample_world(s_final, canvas->rend_desc(), p_rough).get_a() > 0.95f,
			"final render unaffected by Light Table (RoughChar stays 100% opaque)");
		CHECK(sample_world(s_final, canvas->rend_desc(), p_overlay).get_a() > 0.95f,
			"final render unaffected by Art Layer Preview (Overlay stays 100% opaque)");
	}

	// Reset global display state cleanly
	conn.disconnect();
	ArtLayers::set_preview_mode(ArtLayers::PREVIEW_ALL);
	ArtLayers::set_light_table_config(ArtLayers::LightTableConfig());
	ArtLayers::set_current(ArtLayers::AUTO);
}

int main(int argc, char* argv[])
{
	const String root = exe_root_path(argc > 0 ? argv[0] : nullptr);
	synfigapp::Main main_app(root);

	test_art_layer_manager_ops();
	test_art_layer_preview_and_light_table_pixels();

	if (failures > 0) {
		std::cerr << "T7.4 Light Table & Art Layers tests FAILED with " << failures << " failure(s).\n";
		return 1;
	}
	std::cout << "All T7.4 Light Table & Art Layers tests PASSED.\n";
	return 0;
}
