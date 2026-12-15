/* === L U L L A B Y ======================================================= */
/*!	\file test/app_morphing_t77.cpp
**	\brief Tests for T7.7 Drawing Morphing (mismatched vertex counts, hint
**	       correspondence, Morphing Layers, velocity curve, Insert Morphing
**	       Key Drawing, Delete Morphing, and Transparent Holes / Flatten).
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
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/software/surfacesw.h>
#include <synfig/rendering/surface.h>
#include <synfig/rendering/task.h>
#include <synfig/surface.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/morphing.h>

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

static Surface render_canvas_at(const Canvas::Handle& canvas, Time t)
{
	canvas->set_time(t);
	const int w = 160, h = 160;
	rendering::Renderer::Handle renderer = rendering::Renderer::get_renderer("software");
	if (!renderer)
		renderer = rendering::Renderer::get_renderer("");
	rendering::Task::Handle task = canvas->get_context(ContextParams()).build_rendering_task();
	if (!task)
		return Surface(w, h);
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

static std::vector<BLinePoint> make_regular_polygon(const Point& center, double radius, int sides)
{
	std::vector<BLinePoint> pts;
	for (int i = 0; i < sides; ++i) {
		const double a = 2.0 * 3.14159265358979323846 * i / sides;
		BLinePoint bp;
		bp.set_vertex(center + Vector(std::cos(a) * radius, std::sin(a) * radius));
		bp.set_tangent(Vector(0, 0));
		bp.set_width(1.0f);
		pts.push_back(bp);
	}
	return pts;
}

static Layer::Handle create_region_layer(
	CanvasInterface& ci,
	const Canvas::Handle& canvas,
	const std::vector<BLinePoint>& pts,
	const Color& color,
	const String& name)
{
	Layer::Handle l = ci.layer_create("region", canvas);
	l->set_description(name);
	l->disconnect_dynamic_param("bline");
	l->set_param("color", ValueBase(color));
	ValueBase vb;
	vb.set_list_of(pts);
	vb.set_loop(true);
	l->set_param("bline", vb);
	return l;
}

static void test_mismatched_vertex_morph_and_velocity_curve()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-3.0, 3.0));
	canvas->rend_desc().set_br(Point(3.0, -3.0));
	canvas->rend_desc().set_frame_rate(24.0f);
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);

	MorphingEngine& eng = MorphingEngine::instance();
	eng.clear_registry();

	// Create a Morphing Layer group
	Layer::Handle morph_grp = eng.create_morph_layer(*ci, "Mouth");
	CHECK(bool(morph_grp), "created MorphLayer group");
	CHECK(MorphingEngine::list_morph_layers(canvas).size() == 1, "list_morph_layers found Mouth layer");

	// Source: 3-vertex RED triangle centered at (-1, 0); Target: 8-vertex BLUE octagon centered at (+1, 0)
	Layer::Handle tri = create_region_layer(*ci, canvas, make_regular_polygon(Point(-1.0, 0.0), 1.0, 3), Color(1, 0, 0, 1), "Triangle");
	Layer::Handle oct = create_region_layer(*ci, canvas, make_regular_polygon(Point(1.0, 0.0), 1.0, 8), Color(0, 0, 1, 1), "Octagon");

	MorphOptions opts;
	opts.start_frame = 0;
	opts.end_frame = 8;
	opts.velocity = MorphVelocityCurve::from_preset(MORPH_EASE_LINEAR);
	opts.target_morph_layer = morph_grp;

	const String seq_id = eng.create_morphing(*ci, tri, oct, opts);
	CHECK(!seq_id.empty(), "create_morphing succeeded across 3-vertex -> 8-vertex shapes");

	// Verify rendered pixels at frame 0 (red at -1,0), frame 4 (purple midpoint at 0,0!), frame 8 (blue at +1,0)!
	{
		Surface s0 = render_canvas_at(canvas, Time(0.0));
		Color c0 = sample_world(s0, canvas->rend_desc(), Point(-1.0, 0.0));
		CHECK(c0.get_r() > 0.9f && c0.get_b() < 0.1f && c0.get_a() > 0.9f, "frame 0 renders red triangle at (-1, 0)");

		Surface s4 = render_canvas_at(canvas, Time(4.0 / 24.0));
		Color c4 = sample_world(s4, canvas->rend_desc(), Point(0.0, 0.0));
		CHECK(c4.get_r() > 0.4f && c4.get_b() > 0.4f && c4.get_a() > 0.9f, "frame 4 renders purple morphed shape at (0, 0)");

		Surface s8 = render_canvas_at(canvas, Time(8.0 / 24.0));
		Color c8 = sample_world(s8, canvas->rend_desc(), Point(1.0, 0.0));
		CHECK(c8.get_b() > 0.9f && c8.get_r() < 0.1f && c8.get_a() > 0.9f, "frame 8 renders blue octagon at (+1, 0)");
	}

	// Update velocity curve to EASE_IN: at frame 2 (u = 0.25), progress must be slower (< 0.15)
	const MorphVelocityCurve ease_in = MorphVelocityCurve::from_preset(MORPH_EASE_IN);
	CHECK(ease_in.evaluate(0.25) < 0.15, "Ease In velocity curve starts slow");
	CHECK(eng.update_velocity_curve(*ci, seq_id, ease_in), "update_velocity_curve rebuilt sequence");
	{
		Surface s2 = render_canvas_at(canvas, Time(2.0 / 24.0));
		// With Ease In at u=0.25, morphed shape stays near (-1, 0) and mostly red!
		Color c_left = sample_world(s2, canvas->rend_desc(), Point(-0.85, 0.0));
		CHECK(c_left.get_r() > 0.7f && c_left.get_b() < 0.25f, "Ease In velocity visibly slowed frame 2 morph progress");
	}

	// Insert Morphing Key Drawing at frame 4 -> splits into 2 linked sequences [0..4] and [4..8] + key drawing layer!
	Layer::Handle key_layer;
	const std::pair<String, String> split = eng.insert_morphing_key_drawing(*ci, seq_id, 4, nullptr, &key_layer);
	CHECK(!split.first.empty() && !split.second.empty(), "insert_morphing_key_drawing split sequence into two halves");
	CHECK(bool(key_layer), "insert_morphing_key_drawing emitted standalone editable key drawing layer");
	CHECK(eng.find_sequence(split.first)->end_frame == 4 && eng.find_sequence(split.second)->start_frame == 4,
		"split sequence frame bounds match [0..4] and [4..8]");

	// Delete Morphing removes sequences cleanly with undo
	CHECK(eng.delete_morphing(*ci, split.first) && eng.delete_morphing(*ci, split.second), "delete_morphing removed both halves");
	CHECK(eng.sequences().empty(), "registry empty after deleting morph sequences");
}

static void test_hint_correspondence_and_transparent_holes_flatten()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-3.0, 3.0));
	canvas->rend_desc().set_br(Point(3.0, -3.0));
	canvas->rend_desc().set_frame_rate(24.0f);
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);

	MorphingEngine& eng = MorphingEngine::instance();
	eng.clear_registry();

	// Test Hint points mapping u=0.0 -> u=0.5 explicitly
	MorphShape src, dst;
	src.contour = make_regular_polygon(Point(0.0, 0.0), 2.0, 6);
	dst.contour = make_regular_polygon(Point(0.0, 0.0), 2.0, 10);
	src.color = Color(0, 1, 0, 1);
	dst.color = Color(0, 1, 0, 1);
	src.loop = true; dst.loop = true;

	std::vector<MorphHint> hints;
	hints.push_back(MorphHint(0.0, 0.5));
	hints.push_back(MorphHint(0.5, 0.0));
	std::vector<BLinePoint> as, ad;
	MorphingEngine::align_contours(src.contour, dst.contour, true, 16, hints, as, ad);
	CHECK(as.size() == ad.size() && !as.empty(), "hint-guided contour alignment matched vertex counts");
	// First point of src is at (+2, 0), first point of dst (u=0.5) must be at (-2, 0)!
	CHECK(as[0].get_vertex()[0] > 1.8 && ad[0].get_vertex()[0] < -1.8, "MorphHint pinned u=0.0 on source to u=0.5 on target");

	// Test Morphing Transparency: moving transparent inner hole flattened via join_loops!
	// Frame 0: donut hole at (-0.6, 0) radius 0.5; Frame 4: donut hole at (+0.6, 0) radius 0.5
	MorphingEngine::add_hole(src, make_regular_polygon(Point(-0.6, 0.0), 0.5, 12));
	MorphingEngine::add_hole(dst, make_regular_polygon(Point(0.6, 0.0), 0.5, 12));

	MorphOptions opts;
	opts.start_frame = 0;
	opts.end_frame = 4;
	opts.velocity = MorphVelocityCurve::from_preset(MORPH_EASE_LINEAR);
	opts.flatten_holes = true;

	const String hole_seq = eng.create_morphing_from_shapes(*ci, src, dst, opts, "DonutMorph");
	CHECK(!hole_seq.empty(), "created morph sequence with flattened transparent hole");

	// At frame 2 (midpoint), the transparent hole MUST be centered at (0, 0) while outer ring (1.5, 0) is opaque green!
	Surface s_mid = render_canvas_at(canvas, Time(2.0 / 24.0));
	Color c_hole = sample_world(s_mid, canvas->rend_desc(), Point(0.0, 0.0));
	Color c_ring = sample_world(s_mid, canvas->rend_desc(), Point(1.5, 0.0));
	CHECK(c_hole.get_a() < 0.05f, "transparent hole morphed smoothly to center (0, 0) and stayed transparent");
	CHECK(c_ring.get_g() > 0.9f && c_ring.get_a() > 0.9f, "outer donut body stayed opaque green around morphed hole");

	eng.clear_registry();
}

int main(int argc, char* argv[])
{
	const String root = exe_root_path(argc > 0 ? argv[0] : nullptr);
	synfigapp::Main main_app(root);

	test_mismatched_vertex_morph_and_velocity_curve();
	test_hint_correspondence_and_transparent_holes_flatten();

	if (failures > 0) {
		std::cerr << "T7.7 Morphing tests FAILED with " << failures << " failure(s).\n";
		return 1;
	}
	std::cout << "All T7.7 Drawing Morphing tests PASSED.\n";
	return 0;
}
