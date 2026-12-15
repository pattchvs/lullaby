/* === L U L L A B Y ======================================================= */
/*!	\file test/app_advanced_paint_t78.cpp
**	\brief Tests for T7.8 Advanced Paint (Paint Modes, Close Gap, Close Gaps auto,
**	       Create Colour Art from Line Art, Recolour Drawings, Bitmap Fill Options)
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

#include <synfig/angle.h>
#include <synfig/blinepoint.h>
#include <synfig/canvas.h>
#include <synfig/color.h>
#include <synfig/context.h>
#include <synfig/filesystem_path.h>
#include <synfig/layers/layer_pastecanvas.h>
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
#include <synfigapp/paintbucket.h>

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

static Surface render_canvas(const Canvas::Handle& canvas, int w, int h)
{
	rendering::Renderer::Handle renderer = rendering::Renderer::get_renderer("software");
	if (!renderer)
		renderer = rendering::Renderer::get_renderer("");
	rendering::Task::Handle task = canvas->get_context(ContextParams()).build_rendering_task();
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
	const int x = static_cast<int>(std::floor((p[0] - desc.get_tl()[0]) / (desc.get_br()[0] - desc.get_tl()[0]) * surf.get_w()));
	const int y = static_cast<int>(std::floor((p[1] - desc.get_tl()[1]) / (desc.get_br()[1] - desc.get_tl()[1]) * surf.get_h()));
	if (x < 0 || y < 0 || x >= surf.get_w() || y >= surf.get_h())
		return Color::alpha();
	return surf[y][x];
}

static Layer::Handle add_arc_outline(
	CanvasInterface& ci,
	const Layer::Handle& drawing,
	const Point& center,
	Real radius,
	Real from_deg,
	Real to_deg,
	const Color& color = Color(0, 0, 0, 1))
{
	std::vector<BLinePoint> pts;
	for (int i = 0; i <= 40; ++i) {
		const Angle a = Angle::deg(from_deg + (to_deg - from_deg) * i / 40.0);
		BLinePoint bp;
		bp.set_vertex(center + Vector(Angle::cos(a).get(), Angle::sin(a).get()) * radius);
		bp.set_width(1.0);
		bp.set_tangent(Vector(0, 0));
		pts.push_back(bp);
	}
	ArtLayers::set_current(ArtLayers::LINE_ART);
	Layer::Handle line = ci.add_drawn_layer("outline", drawing->get_canvas(), drawing->get_depth());
	ArtLayers::set_current(ArtLayers::AUTO);
	line->disconnect_dynamic_param("bline");
	line->disconnect_dynamic_param("width");
	line->set_param("bline", ValueBase(pts));
	line->set_param("width", ValueBase(Real(0.12)));
	line->set_param("color", ValueBase(color));
	return line;
}

static void test_paint_modes_and_pencil_lines()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-3.0, 3.0));
	canvas->rend_desc().set_br(Point(3.0, -3.0));
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	model.create_node_graph_layer("Rig");
	Layer::Handle face = model.find_layer_for_node(model.add_node("drawing", "Face", 0.0, 0.0));

	// Two closed rings: left (-1.2, 0) and right (1.2, 0)
	Layer::Handle left_line = add_arc_outline(*ci, face, Point(-1.2, 0.0), 0.9, 0.0, 360.0, Color(0, 0, 0, 1));
	add_arc_outline(*ci, face, Point(1.2, 0.0), 0.9, 0.0, 360.0, Color(0, 0, 0, 1));
	canvas->set_time(Time(0.0));

	const Color red(1, 0, 0, 1), green(0, 1, 0, 1), blue(0, 0, 1, 1), yellow(1, 1, 0, 1);

	// 1. Repaint on unpainted area MUST be ignored!
	CHECK(PaintBucket::fill_advanced(*ci, face, Point(-1.2, 0.0), 0.1, red, PaintBucket::MODE_REPAINT, false, true)
		== PaintBucket::IGNORED, "Repaint ignores unpainted zone");

	// 2. Paint Unpainted paints an unpainted zone
	CHECK(PaintBucket::fill_advanced(*ci, face, Point(-1.2, 0.0), 0.1, red, PaintBucket::MODE_PAINT_UNPAINTED, false, true)
		== PaintBucket::PAINTED, "Paint Unpainted paints unpainted zone");

	// 3. Paint Unpainted on ALREADY painted zone MUST be ignored!
	CHECK(PaintBucket::fill_advanced(*ci, face, Point(-1.2, 0.0), 0.1, green, PaintBucket::MODE_PAINT_UNPAINTED, false, true)
		== PaintBucket::IGNORED, "Paint Unpainted refuses to overwrite already-painted zone");
	{
		Surface s = render_canvas(canvas, 160, 160);
		CHECK(sample_world(s, canvas->rend_desc(), Point(-1.2, 0.0)).get_r() > 0.9f, "zone remained red after Paint Unpainted");
	}

	// 4. Repaint on already painted zone succeeds and changes color!
	CHECK(PaintBucket::fill_advanced(*ci, face, Point(-1.2, 0.0), 0.1, green, PaintBucket::MODE_REPAINT, false, true)
		== PaintBucket::RECOLORED, "Repaint recolors already-painted zone");
	{
		Surface s = render_canvas(canvas, 160, 160);
		CHECK(sample_world(s, canvas->rend_desc(), Point(-1.2, 0.0)).get_g() > 0.9f, "zone became green after Repaint");
	}

	// 5. Paint tool directly paints a pencil / outline stroke on click!
	CHECK(PaintBucket::fill_advanced(*ci, face, Point(-1.2 + 0.9, 0.0), 0.1, blue, PaintBucket::MODE_PAINT, true, true)
		== PaintBucket::LINE_PAINTED, "Paint tool paints pencil line directly");
	CHECK(left_line->get_param("color").get(Color()).get_b() > 0.9f, "pencil line color changed to blue");

	// 6. Unpaint mode (keep_unpainted_zone = true): clears alpha to 0 while keeping shape boundary, then Repaint/Paint Unpainted works!
	CHECK(PaintBucket::fill_advanced(*ci, face, Point(-1.2, 0.0), 0.1, red, PaintBucket::MODE_UNPAINT, false, true)
		== PaintBucket::UNPAINTED, "Unpaint clears painted zone while keeping boundary");
	{
		Surface s = render_canvas(canvas, 160, 160);
		CHECK(sample_world(s, canvas->rend_desc(), Point(-1.2, 0.0)).get_a() < 0.05f, "unpainted zone is transparent");
	}
	// Clicking Unpainted zone with Repaint should ignore it (it's unpainted now!)
	CHECK(PaintBucket::fill_advanced(*ci, face, Point(-1.2, 0.0), 0.1, yellow, PaintBucket::MODE_REPAINT, false, true)
		== PaintBucket::IGNORED, "Repaint ignores zone after Unpaint");
	// Clicking Unpainted zone with Paint Unpainted fills the preserved zone right back!
	CHECK(PaintBucket::fill_advanced(*ci, face, Point(-1.2, 0.0), 0.1, yellow, PaintBucket::MODE_PAINT_UNPAINTED, false, true)
		== PaintBucket::RECOLORED, "Paint Unpainted re-fills preserved unpainted zone");
	{
		Surface s = render_canvas(canvas, 160, 160);
		Color c = sample_world(s, canvas->rend_desc(), Point(-1.2, 0.0));
		CHECK(c.get_r() > 0.9f && c.get_g() > 0.9f && c.get_a() > 0.9f, "preserved zone restored as yellow");
	}

	// 7. Unpaint mode (keep_unpainted_zone = false): removes the zone layer completely
	CHECK(PaintBucket::fill_advanced(*ci, face, Point(-1.2, 0.0), 0.1, red, PaintBucket::MODE_UNPAINT, false, false)
		== PaintBucket::UNPAINTED, "Unpaint removes painted zone layer");
	CHECK(PaintBucket::fill_advanced(*ci, face, Point(-1.2, 0.0), 0.1, red, PaintBucket::MODE_UNPAINT, false, false)
		== PaintBucket::IGNORED, "Unpaint on empty area returns IGNORED");
}

static void test_close_gap_and_auto_close_gaps()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-3.0, 3.0));
	canvas->rend_desc().set_br(Point(3.0, -3.0));
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	model.create_node_graph_layer("Rig");
	Layer::Handle cup = model.find_layer_for_node(model.add_node("drawing", "Cup", 0.0, 0.0));

	// Big open gap (from 30 deg to 330 deg -> gap of 60 deg on right side, chord ~ 1.5 units!)
	add_arc_outline(*ci, cup, Point(0.0, 0.0), 1.5, 30.0, 330.0, Color(0, 0, 0, 1));
	canvas->set_time(Time(0.0));

	const Color red(1, 0, 0, 1);
	// With tiny max_gap=0.05, this open shape cannot be filled
	CHECK(PaintBucket::fill_advanced(*ci, cup, Point(0.0, 0.0), 0.05, red, PaintBucket::MODE_PAINT, false, true)
		== PaintBucket::OPEN, "open cup cannot be filled with tiny gap tolerance");

	// Close Gap tool: draw an invisible closing stroke across the mouth of the cup
	const Point p0(1.5 * std::cos(30.0 * 3.14159265 / 180.0), 1.5 * std::sin(30.0 * 3.14159265 / 180.0));
	const Point p1(1.5 * std::cos(330.0 * 3.14159265 / 180.0), 1.5 * std::sin(330.0 * 3.14159265 / 180.0));
	Layer::Handle gap_stroke = PaintBucket::close_gap_stroke(*ci, cup, p0, p1);
	CHECK(bool(gap_stroke), "close_gap_stroke inserted invisible boundary stroke");
	CHECK(gap_stroke->get_param("amount").get(Real()) < 0.01, "gap stroke is invisible (amount == 0)");

	// Now with tiny max_gap=0.05, the cup IS closed by the invisible stroke and fills!
	CHECK(PaintBucket::fill_advanced(*ci, cup, Point(0.0, 0.0), 0.05, red, PaintBucket::MODE_PAINT, false, true)
		== PaintBucket::PAINTED, "invisible Close Gap stroke seals area for Paint Bucket");
	{
		Surface s = render_canvas(canvas, 160, 160);
		CHECK(sample_world(s, canvas->rend_desc(), Point(0.0, 0.0)).get_r() > 0.9f, "cup interior is painted red");
		CHECK(sample_world(s, canvas->rend_desc(), Point(2.5, 2.5)).get_a() < 0.05f, "outside remains transparent");
	}

	// Test Close Gaps dialog (batch auto-close) on a second drawing with a 0.35 gap
	Layer::Handle ring = model.find_layer_for_node(model.add_node("drawing", "AutoGap", 0.0, 0.0));
	add_arc_outline(*ci, ring, Point(0.0, 0.0), 1.0, 10.0, 350.0, Color(0, 0, 0, 1));
	CHECK(PaintBucket::fill_advanced(*ci, ring, Point(0.0, 0.0), 0.02, red, PaintBucket::MODE_PAINT, false, true)
		== PaintBucket::OPEN, "AutoGap drawing is initially open");
	const int closed = PaintBucket::close_gaps_auto(*ci, ring, 0.5);
	CHECK(closed >= 1, "close_gaps_auto closed the open gap");
	CHECK(PaintBucket::fill_advanced(*ci, ring, Point(0.0, 0.0), 0.02, red, PaintBucket::MODE_PAINT, false, true)
		== PaintBucket::PAINTED, "AutoGap drawing fills with zero gap tolerance after close_gaps_auto");
}

static void test_create_colour_art_from_line_art_and_recolour()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-3.0, 3.0));
	canvas->rend_desc().set_br(Point(3.0, -3.0));
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	NodeViewModel model(ci);
	model.create_node_graph_layer("Rig");
	Layer::Handle body = model.find_layer_for_node(model.add_node("drawing", "Body", 0.0, 0.0));
	Layer::Handle arm = model.find_layer_for_node(model.add_node("drawing", "Arm", 0.0, 0.0));

	add_arc_outline(*ci, body, Point(-1.0, 0.0), 0.9, 0.0, 360.0, Color(0, 0, 0, 1));
	add_arc_outline(*ci, arm, Point(1.0, 0.0), 0.9, 0.0, 360.0, Color(0, 0, 0, 1));
	canvas->set_time(Time(0.0));

	// 1. Create Colour Art from Line Art
	const int generated = PaintBucket::create_colour_art_from_line_art(*ci, body);
	CHECK(generated >= 1, "create_colour_art_from_line_art generated invisible strokes in ColorArt");

	// Disable LineArt on Body: ColorArt's invisible strokes alone must STILL seal the Paint Bucket!
	const std::vector<Layer::Handle> path = ArtLayers::path_to_exposure(body);
	CHECK(!path.empty(), "body exposure path valid");
	Canvas::Handle exposure = Layer_PasteCanvas::Handle::cast_dynamic(path.back())->get_sub_canvas();
	for (Canvas::const_iterator it = exposure->begin(); it != exposure->end(); ++it) {
		if ((*it)->get_description() == "LineArt")
			(*it)->disable();
	}
	const Color red(1, 0, 0, 1), cyan(0, 1, 1, 1);
	CHECK(PaintBucket::fill_advanced(*ci, body, Point(-1.0, 0.0), 0.05, red, PaintBucket::MODE_PAINT, false, true)
		== PaintBucket::PAINTED, "ColorArt invisible boundary seals fill even with LineArt disabled");

	// Paint Arm red as well, then Recolour Drawings batch replaces red -> cyan ONLY on selected [body] first!
	CHECK(PaintBucket::fill_advanced(*ci, arm, Point(1.0, 0.0), 0.05, red, PaintBucket::MODE_PAINT, false, true)
		== PaintBucket::PAINTED, "arm painted red");

	std::vector<Layer::Handle> only_body;
	only_body.push_back(body);
	const int recolored_body = PaintBucket::recolour_drawings(*ci, only_body, red, cyan, 0.05, false);
	CHECK(recolored_body >= 1, "recolour_drawings recolored body");
	{
		Surface s = render_canvas(canvas, 160, 160);
		Color c_body = sample_world(s, canvas->rend_desc(), Point(-1.0, 0.0));
		Color c_arm = sample_world(s, canvas->rend_desc(), Point(1.0, 0.0));
		CHECK(c_body.get_g() > 0.9f && c_body.get_b() > 0.9f && c_body.get_r() < 0.1f, "body recolored to cyan");
		CHECK(c_arm.get_r() > 0.9f && c_arm.get_g() < 0.1f, "unselected arm remained red");
	}
}

static void test_bitmap_fill_options()
{
	// 1. Source = Current Layer vs All Visible, Alpha Threshold, Max Overlap, Smooth
	Surface target(64, 64);
	target.clear();
	Surface line_ref(64, 64);
	line_ref.clear();

	const Color black(0, 0, 0, 1);
	const Color soft_wall(0, 0, 0, 0.25f); // alpha 0.25 (below 0.5 threshold, above 0.15 threshold)
	const Color blue(0, 0, 1, 1);
	const Color green(0, 1, 0, 1);

	// Draw a 30x30 square box (x=16..46, y=16..46) on line_ref ONLY (target is blank!)
	for (int x = 16; x <= 46; ++x) {
		line_ref[16][x] = black;
		line_ref[46][x] = black;
	}
	for (int y = 16; y <= 46; ++y) {
		line_ref[y][16] = black;
		line_ref[y][46] = black;
	}
	// Draw a semi-transparent divider at x=31 inside the square
	for (int y = 17; y < 46; ++y)
		line_ref[y][31] = soft_wall;

	// Case A: alpha_threshold = 0.15 -> divider blocks! Only left half (x=17..30) fills on target using line_ref
	PaintBucket::BitmapFillOptions opts;
	opts.source = PaintBucket::BITMAP_SRC_ALL_VISIBLE;
	opts.alpha_threshold = 0.15f;
	opts.colour_tolerance = 0.1f;
	opts.max_overlap_px = 0;
	opts.smooth_edges = false;
	const int filled_left = PaintBucket::fill_bitmap_surface(target, &line_ref, 22, 30, blue, opts, PaintBucket::MODE_PAINT);
	CHECK(filled_left > 200 && filled_left < 600, "bitmap fill bounded by All Visible ref + low alpha threshold");
	CHECK(target[30][22].get_b() > 0.9f, "left half filled blue");
	CHECK(target[30][38].get_a() < 0.05f, "right half blocked by alpha=0.25 wall");

	// Case B: alpha_threshold = 0.50 -> alpha=0.25 divider does NOT block! Whole square fills + Max Overlap 1px bleeds under line!
	target.clear();
	opts.alpha_threshold = 0.50f;
	opts.max_overlap_px = 1;
	opts.smooth_edges = true;
	const int filled_all = PaintBucket::fill_bitmap_surface(target, &line_ref, 22, 30, blue, opts, PaintBucket::MODE_PAINT);
	CHECK(filled_all > 800, "higher alpha threshold crosses soft divider");
	CHECK(target[30][38].get_b() > 0.9f, "right half also filled when threshold > 0.25");
	CHECK(target[16][30].get_b() > 0.5f && target[16][30].get_a() > 0.2f, "max_overlap=1 extends fill under boundary pixel");
	CHECK(target[5][5].get_a() < 0.05f, "exterior remains unfilled");

	// Case C: Colour Tolerance + Repaint + Unpaint on target (Current Layer)
	// Slightly perturb a pixel inside the blue region
	target[30][25] = Color(0.05f, 0.05f, 0.95f, 1.0f);
	opts.source = PaintBucket::BITMAP_SRC_CURRENT_LAYER;
	opts.colour_tolerance = 0.20f;
	opts.max_overlap_px = 0;
	opts.smooth_edges = false;
	// Paint Unpainted must skip already-painted blue pixel
	CHECK(PaintBucket::fill_bitmap_surface(target, nullptr, 22, 30, green, opts, PaintBucket::MODE_PAINT_UNPAINTED) == 0,
		"bitmap Paint Unpainted skips painted region");
	// Repaint recolors blue + close-tolerance pixel to green
	const int repainted = PaintBucket::fill_bitmap_surface(target, nullptr, 22, 30, green, opts, PaintBucket::MODE_REPAINT);
	CHECK(repainted > 700, "bitmap Repaint recolors painted region within colour tolerance");
	CHECK(target[30][25].get_g() > 0.9f, "colour tolerance included nearby-color pixel");
	// Unpaint clears painted pixels back to transparent
	const int unpainted = PaintBucket::fill_bitmap_surface(target, nullptr, 22, 30, green, opts, PaintBucket::MODE_UNPAINT);
	CHECK(unpainted > 700, "bitmap Unpaint clears painted region");
	CHECK(target[30][22].get_a() < 0.05f, "unpainted bitmap pixel is transparent");
}

int main(int argc, char* argv[])
{
	const String root = exe_root_path(argc > 0 ? argv[0] : nullptr);
	synfigapp::Main main_app(root);

	test_paint_modes_and_pencil_lines();
	test_close_gap_and_auto_close_gaps();
	test_create_colour_art_from_line_art_and_recolour();
	test_bitmap_fill_options();

	if (failures > 0) {
		std::cerr << "T7.8 Advanced Paint tests FAILED with " << failures << " failure(s).\n";
		return 1;
	}
	std::cout << "All T7.8 Advanced Paint tests PASSED.\n";
	return 0;
}
