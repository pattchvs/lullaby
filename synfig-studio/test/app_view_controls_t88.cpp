/* === L U L L A B Y ======================================================= */
/*!	\file test/app_view_controls_t88.cpp
**	\brief Tests for T8.8 View, Onion Skin, Shift & Trace, Field Charts, Safe
**	       Area, Matte / Show Strokes filters, Flipping / Mini Playback, and
**	       Reference / Rotoscoping Manager.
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
#include <synfig/color.h>
#include <synfig/filesystem_path.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/onion_shift_trace.h>
#include <synfigapp/viewcontrols.h>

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

static void test_view_rotation_zoom_fields_and_grids()
{
	ViewControls& vc = ViewControls::instance();
	vc.reset_defaults();

	// 1. Rotate View CW / CCW / Reset / Touch Rotate
	vc.transform().rotate_cw(15.0);
	CHECK(std::fabs(vc.transform().rotation_deg - 15.0) < 1e-6, "rotate_cw(+15)");
	vc.transform().rotate_ccw(30.0);
	CHECK(std::fabs(vc.transform().rotation_deg - (-15.0)) < 1e-6, "rotate_ccw(-30) -> -15");
	vc.transform().apply_touch_rotate(20.0);
	CHECK(std::fabs(vc.transform().rotation_deg - 5.0) < 1e-6, "touch rotate adds delta");
	vc.transform().reset_rotation();
	CHECK(std::fabs(vc.transform().rotation_deg) < 1e-6, "reset_rotation -> 0");

	// 2. Quick Close-up, Max Zoom, Default Zoom per view, Full Screen modes
	vc.transform().quick_closeup_factor = 3.0;
	vc.transform().max_zoom = 16.0;
	const double z1 = vc.transform().toggle_quick_closeup(2.0);
	CHECK(std::fabs(z1 - 6.0) < 1e-6 && vc.transform().quick_closeup_active, "quick close-up zooms by factor");
	const double z2 = vc.transform().toggle_quick_closeup(z1);
	CHECK(std::fabs(z2 - 2.0) < 1e-6 && !vc.transform().quick_closeup_active, "quick close-up restores previous zoom");
	CHECK(std::fabs(vc.transform().clamp_zoom(999.0) - 16.0) < 1e-6, "max_zoom clamps zoom");

	vc.transform().default_zoom_camera = 1.25;
	vc.transform().default_zoom_top = 0.75;
	vc.transform().default_zoom_side = 0.5;
	CHECK(std::fabs(vc.transform().default_zoom_for(VIEW_CAMERA) - 1.25) < 1e-6, "camera default zoom");
	CHECK(std::fabs(vc.transform().default_zoom_for(VIEW_TOP) - 0.75) < 1e-6, "top default zoom");
	CHECK(std::fabs(vc.transform().default_zoom_for(VIEW_SIDE) - 0.5) < 1e-6, "side default zoom");

	CHECK(vc.transform().cycle_fullscreen() == FULLSCREEN_CANVAS, "fullscreen canvas mode");
	CHECK(vc.transform().cycle_fullscreen() == FULLSCREEN_HIDE_DOCKS, "fullscreen hide docks mode");
	CHECK(vc.transform().cycle_fullscreen() == FULLSCREEN_OFF, "fullscreen off");

	// 3. Field Chart (12-Field / 16-Field), Field Units, Proportion Grid, Outline Only, Safe Area
	RendDesc desc;
	desc.set_tl(Point(-4.0, 3.0));
	desc.set_br(Point(4.0, -3.0));
	const Vector f_center = ViewTransformState::world_to_fields(Point(0.0, 0.0), desc, 12);
	CHECK(std::fabs(f_center[0]) < 1e-6 && std::fabs(f_center[1]) < 1e-6, "origin is 0E, 0N");
	const Vector f_tr = ViewTransformState::world_to_fields(Point(4.0, 3.0), desc, 12);
	CHECK(std::fabs(f_tr[0] - 6.0) < 1e-6 && std::fabs(f_tr[1] - 6.0) < 1e-6, "top-right is 6E, 6N in 12-field chart");
	CHECK(ViewTransformState::format_field_coords(Point(4.0, 3.0), desc, 12) == "6.00E, 6.00N", "field coordinate formatting");

	const std::vector<LineSegment2D> fc12_outline = GridOverlayConfig::build_field_chart_lines(desc, 12, true);
	const std::vector<LineSegment2D> fc12_full = GridOverlayConfig::build_field_chart_lines(desc, 12, false);
	const std::vector<LineSegment2D> fc16_full = GridOverlayConfig::build_field_chart_lines(desc, 16, false);
	CHECK(fc12_outline.size() == 4, "outline-only field chart has 4 border edges");
	CHECK(fc12_full.size() > 24 && fc16_full.size() > fc12_full.size(), "16-field chart has more divisions than 12-field chart");

	const std::vector<LineSegment2D> prop3 = GridOverlayConfig::build_proportion_grid_lines(desc, 3, false);
	CHECK(prop3.size() == 8, "3x3 proportion grid has 4 border + 4 interior lines");

	Rect action_safe, title_safe;
	GridOverlayConfig::build_safe_area_rects(desc, action_safe, title_safe);
	CHECK(std::fabs((action_safe.maxx - action_safe.minx) - 8.0 * 0.90) < 1e-6, "Action Safe is 90% width");
	CHECK(std::fabs((title_safe.maxx - title_safe.minx) - 8.0 * 0.80) < 1e-6, "Title Safe is 80% width");
}

static void test_render_modes_matte_strokes_and_autorender()
{
	ViewControls& vc = ViewControls::instance();
	vc.reset_defaults();

	// 1. Auto Render & Render Current Frame
	vc.set_auto_render(false);
	CHECK(!vc.auto_render() && !vc.consume_render_current_frame_request(), "auto_render off without manual trigger");
	vc.request_render_current_frame();
	CHECK(vc.consume_render_current_frame_request(), "Render Current Frame triggers one-shot render");
	CHECK(!vc.consume_render_current_frame_request(), "one-shot render request consumed");

	// 2. Matte View filter (ARGB32)
	const int W = 8, H = 8;
	std::vector<uint32_t> src(W * H, 0u);
	std::vector<uint32_t> dst(W * H, 0u);
	// Fill inner 4x4 square with opaque red (0xFFFF0000)
	for (int y = 2; y < 6; ++y)
		for (int x = 2; x < 6; ++x)
			src[static_cast<size_t>(y * W + x)] = 0xFFFF0000u;

	apply_matte_view_argb32(&dst[0], &src[0], W, H, W, W);
	CHECK(dst[0] == 0xFF000000u, "Matte View renders transparent pixel as opaque black");
	CHECK(dst[3 * W + 3] == 0xFFFFFFFFu, "Matte View renders opaque pixel as opaque white");

	// 3. Show Strokes & Show Strokes with Colour Wash
	apply_strokes_view_argb32(&dst[0], &src[0], W, H, W, W, false);
	CHECK(dst[2 * W + 2] == 0xFF0099FFu, "Show Strokes highlights contour boundary pixel");
	CHECK(dst[3 * W + 3] == 0u, "Show Strokes without wash leaves flat interior transparent");

	apply_strokes_view_argb32(&dst[0], &src[0], W, H, W, W, true);
	CHECK(dst[2 * W + 2] == 0xFF0099FFu, "Strokes + Colour Wash highlights contour");
	CHECK(((dst[3 * W + 3] >> 24) & 0xFFu) > 60 && ((dst[3 * W + 3] >> 24) & 0xFFu) < 120,
		"Strokes + Colour Wash tints interior with soft ~35% wash");
}

static void test_onion_skin_shift_trace_and_playback()
{
	ViewControls& vc = ViewControls::instance();
	vc.reset_defaults();

	// 1. Onion Skin Quick Count (0, 1, 2, 3), Timeline Handles & Per-Drawing Pick List
	vc.advanced_onion().set_quick_count(3);
	CHECK(vc.advanced_onion().timeline_handle_past == 3 && vc.advanced_onion().timeline_handle_future == 3,
		"Onion Skin quick count 3 updates past & future");
	vc.advanced_onion().include_frame(2);
	vc.advanced_onion().exclude_frame(9);
	std::vector<int> past, future;
	vc.advanced_onion().resolve_frames(10, 2, 2, 0, 24, past, future);
	// Past should contain 8 and custom 2 (frame 9 was excluded!)
	CHECK(past.size() == 2 && past[0] == 8 && past[1] == 2, "Advanced Onion Skin honors custom included & excluded drawings");
	CHECK(future.size() == 2 && future[0] == 11 && future[1] == 12, "future frames resolved closest-first");

	// 2. Shift & Trace preserve transforms on Disable/Re-enable, Custom Shortcuts, Scale, Pegs, Ctrl+Click Pick
	ShiftTraceTable table;
	table.set_enabled(true);
	table.set_offset(8, Vector(1.5, -0.5));
	table.set_angle(8, Angle::deg(12.0));
	table.set_enabled(false);
	CHECK(table.get_effective(8).is_identity(), "disabled Shift & Trace yields identity transform");
	table.set_enabled(true);
	CHECK(std::fabs(table.get_effective(8).offset[0] - 1.5) < 1e-6, "re-enabled Shift & Trace restores preserved offset");

	vc.shift_trace().set_scale(8, 1.35);
	CHECK(std::fabs(vc.shift_trace().get_scale(8) - 1.35) < 1e-6, "Shift & Trace per-frame scale");
	vc.shift_trace().set_shortcut("reset", "BackSpace");
	CHECK(vc.shift_trace().match_shortcut("BackSpace") == "reset", "customizable Shift & Trace shortcut");

	std::vector<std::pair<int, Point> > ref_centers;
	ref_centers.push_back(std::make_pair(8, Point(100.0, 100.0)));
	ref_centers.push_back(std::make_pair(12, Point(300.0, 100.0)));
	CHECK(ShiftTraceProperties::pick_reference_frame_at(Point(290.0, 105.0), ref_centers, 50.0) == 12,
		"Ctrl+Click picks nearest onion-skin reference frame");

	// 3. Mini Playback, Preview Selected Drawings, Jog, Shuttle, Flipping, Prev/Next Layer
	vc.playback().mini_playback_before = 4;
	vc.playback().mini_playback_after = 6;
	const std::pair<int, int> mp = vc.playback().compute_mini_playback_range(10, 0, 24);
	CHECK(mp.first == 6 && mp.second == 16, "Mini Playback range = [cur-4, cur+6]");

	std::vector<int> sel_rows;
	sel_rows.push_back(14); sel_rows.push_back(5); sel_rows.push_back(9);
	const std::pair<int, int> sel_r = PlaybackController::compute_selected_drawings_range(sel_rows);
	CHECK(sel_r.first == 5 && sel_r.second == 14, "Preview Selected Drawings range");

	CHECK(PlaybackController::jog_step(10, -1, 0, 24) == 9, "Jog -1");
	vc.playback().set_shuttle(2.0);
	CHECK(std::fabs(vc.playback().shuttle_speed - 2.0) < 1e-6, "Shuttle +2x");
	vc.playback().cancel_preview();
	CHECK(vc.playback().preview_cancelled && std::fabs(vc.playback().shuttle_speed) < 1e-6, "Preview Cancel stops shuttle");

	std::vector<int> drawings;
	drawings.push_back(0); drawings.push_back(4); drawings.push_back(9);
	CHECK(PlaybackController::flip_drawing(4, drawings, +1) == 9, "Flip next drawing");
	CHECK(PlaybackController::flip_drawing(9, drawings, +1) == 0, "Flip wraps to first drawing");
	CHECK(PlaybackController::flip_drawing(4, drawings, -1) == 0, "Flip prev drawing");
}

static void test_references_and_rotoscoping()
{
	Canvas::Handle canvas = Canvas::create();
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);

	Layer::Handle hero = ci->layer_create("rectangle", canvas);
	hero->set_description("Hero");
	ci->layer_add_action(hero);
	Layer::Handle bg = ci->layer_create("rectangle", canvas);
	bg->set_description("BG");
	ci->layer_add_action(bg);

	// Step Layer Prev / Next
	Layer::Handle nxt = PlaybackController::step_layer(canvas, *canvas->begin(), +1);
	CHECK(bool(nxt) && nxt != *canvas->begin(), "step_layer advances to next layer");

	ReferenceManager& rm = ViewControls::instance().references();
	rm.clear_registry();

	// 1. Import Reference (marked default & excluded from render)
	const String id1 = rm.import_reference(*ci, "/tmp/model_sheet.png", "ModelSheet", true, 0.5f);
	CHECK(!id1.empty() && rm.items().size() == 1, "import_reference created reference item");
	CHECK(rm.items()[0].layer->get_exclude_from_rendering(), "reference excluded from final render");

	// 2. Unload & Load Default References
	CHECK(rm.unload_reference(id1) && !rm.items()[0].loaded && !rm.items()[0].layer->active(), "unload_reference disables layer");
	CHECK(rm.load_default_references() == 1 && rm.items()[0].loaded && rm.items()[0].layer->active(), "load_default_references restores default");

	// 3. Use Current Drawing as Reference
	const String id2 = rm.use_current_drawing_as_reference(*ci, hero, 0.4f);
	CHECK(!id2.empty() && rm.items().size() == 2, "use_current_drawing_as_reference cloned drawing");

	// 4. Rotoscoping background layer placed at bottom of stack
	const String id3 = rm.setup_rotoscoping_layer(*ci, "/tmp/ref_video.mp4", 0.6f);
	CHECK(!id3.empty() && rm.items().back().is_rotoscope, "setup_rotoscoping_layer created rotoscope reference");
	CHECK(canvas->back() == rm.items().back().layer, "rotoscoping layer moved to bottom of stack");

	// 5. Delete Reference removes layer undoably
	const size_t before_del = canvas->size();
	CHECK(rm.delete_reference(*ci, id2) && canvas->size() == before_del - 1, "delete_reference removed layer");
	CHECK(instance->undo() && canvas->size() == before_del, "undo delete_reference restored layer");

	rm.clear_registry();
}

int main(int argc, char* argv[])
{
	const String root = exe_root_path(argc > 0 ? argv[0] : nullptr);
	synfigapp::Main main_app(root);

	test_view_rotation_zoom_fields_and_grids();
	test_render_modes_matte_strokes_and_autorender();
	test_onion_skin_shift_trace_and_playback();
	test_references_and_rotoscoping();

	if (failures > 0) {
		std::cerr << "T8.8 View Controls tests FAILED with " << failures << " failure(s).\n";
		return 1;
	}
	std::cout << "All T8.8 View, Onion Skin & Shift & Trace tests PASSED.\n";
	return 0;
}
