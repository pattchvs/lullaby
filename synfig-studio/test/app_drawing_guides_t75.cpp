/* === L U L L A B Y ======================================================= */
/*!	\file test/app_drawing_guides_t75.cpp
**	\brief Tests for T7.5 Drawing Guides (Ruler, Rotatable Square Grid, Symmetry
**	       V/H/Dual, Alignment Guides, Rename/Reorder/Delete, Lock, Align with
**	       Guide, Live Mirroring, Point-Edit Mirroring, Undoable Scene Save).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#include <cmath>
#include <iostream>
#include <list>
#include <vector>

#include <synfig/blinepoint.h>
#include <synfig/canvas.h>
#include <synfig/filesystem_path.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/drawingguides.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>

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

static void test_ruler_and_square_grid_constraints()
{
	DrawingGuides& dg = DrawingGuides::instance();
	dg.clear_all();

	// 1. Ruler guide rotated 45 deg constrains a wiggly freehand stroke strictly onto a 45 deg line!
	const String ruler_id = dg.add_guide(GUIDE_RULER, "DiagRuler", Point(0.0, 0.0), 45.0);
	CHECK(!ruler_id.empty() && dg.guides().size() == 1, "added ruler guide");
	dg.set_enabled(true);
	dg.set_align_with_guide(true);

	std::vector<Point> stroke;
	stroke.push_back(Point(0.0, 0.0));
	stroke.push_back(Point(1.2, 0.8)); // wiggly off-axis point
	stroke.push_back(Point(2.0, 2.3)); // wiggly off-axis point
	CHECK(dg.constrain_stroke_vec(stroke), "ruler guide constrained stroke");
	for (size_t i = 0; i < stroke.size(); ++i)
		CHECK(std::fabs(stroke[i][0] - stroke[i][1]) < 1e-6, "constrained point lies strictly on 45-deg ruler line");

	// Disabling guides (Shift+G) stops constraining strokes
	CHECK(!dg.toggle_enabled(), "toggle_enabled disabled guides");
	std::vector<Point> free_stroke;
	free_stroke.push_back(Point(0.0, 0.0));
	free_stroke.push_back(Point(1.5, 0.2));
	CHECK(!dg.constrain_stroke_vec(free_stroke), "disabled guides do not constrain stroke");
	dg.toggle_enabled();

	// 2. Rotatable Square Grid (rotated 30 deg): picks the closer rotated axis (30 deg vs 120 deg)
	const String grid_id = dg.add_guide(GUIDE_SQUARE_GRID, "IsoSquare", Point(0.0, 0.0), 30.0, 0.5);
	CHECK(dg.active_guide()->id == grid_id, "Square Grid became active");
	std::vector<Point> perp_stroke;
	perp_stroke.push_back(Point(0.0, 0.0));
	perp_stroke.push_back(Point(-0.4, 0.9)); // close to 120 deg (-0.5, +0.866)
	CHECK(dg.constrain_stroke_vec(perp_stroke), "rotatable square grid constrained perpendicular stroke");
	const double rad120 = 120.0 * 3.14159265358979323846 / 180.0;
	const Vector ax120(std::cos(rad120), std::sin(rad120));
	const double cross = perp_stroke[1][0] * ax120[1] - perp_stroke[1][1] * ax120[0];
	CHECK(std::fabs(cross) < 1e-6, "stroke locked strictly onto 120-deg rotated grid axis");
}

static void test_symmetry_mirroring_strokes_and_point_edits()
{
	DrawingGuides& dg = DrawingGuides::instance();
	dg.clear_all();

	// 1. Vertical Symmetry Guide at x = 0: mirrors (1.5, 2.0) -> (-1.5, 2.0)
	dg.add_symmetry_guide(GUIDE_SYMMETRY_VERTICAL, Point(0.0, 0.0), 0.0);
	CHECK(dg.has_active_symmetry(), "vertical symmetry active");
	std::list<BLinePoint> bline;
	BLinePoint p0, p1;
	p0.set_vertex(Point(1.0, 0.5)); p0.set_tangent(Vector(0.3, 0.2));
	p1.set_vertex(Point(2.0, 1.5)); p1.set_tangent(Vector(0.1, 0.4));
	bline.push_back(p0); bline.push_back(p1);

	const std::vector<std::list<BLinePoint> > m_vert = dg.mirror_bline(bline);
	CHECK(m_vert.size() == 1 && m_vert[0].size() == 2, "vertical symmetry produces 1 mirrored stroke");
	CHECK(std::fabs(m_vert[0].front().get_vertex()[0] - (-1.0)) < 1e-6
	   && std::fabs(m_vert[0].front().get_vertex()[1] - 0.5) < 1e-6,
		"vertical mirror flips X and preserves Y");
	CHECK(std::fabs(m_vert[0].front().get_tangent1()[0] - (-0.3)) < 1e-6
	   && std::fabs(m_vert[0].front().get_tangent1()[1] - 0.2) < 1e-6,
		"vertical mirror reflects tangent X accurately");

	// 2. Horizontal Symmetry Guide at y = 0: mirrors (1.0, 0.5) -> (1.0, -0.5)
	dg.add_symmetry_guide(GUIDE_SYMMETRY_HORIZONTAL, Point(0.0, 0.0), 0.0);
	const std::vector<std::list<BLinePoint> > m_horiz = dg.mirror_bline(bline);
	CHECK(m_horiz.size() == 1, "horizontal symmetry produces 1 mirrored stroke");
	CHECK(std::fabs(m_horiz[0].front().get_vertex()[0] - 1.0) < 1e-6
	   && std::fabs(m_horiz[0].front().get_vertex()[1] - (-0.5)) < 1e-6,
		"horizontal mirror preserves X and flips Y");

	// 3. Dual-Axis Symmetry Guide at (0, 0): produces 3 mirrored strokes (4-quadrant live symmetry!)
	dg.add_symmetry_guide(GUIDE_SYMMETRY_DUAL, Point(0.0, 0.0), 0.0);
	const std::vector<std::list<BLinePoint> > m_dual = dg.mirror_bline(bline);
	CHECK(m_dual.size() == 3, "dual-axis symmetry produces 3 mirrored strokes");
	CHECK(std::fabs(m_dual[2].front().get_vertex()[0] - (-1.0)) < 1e-6
	   && std::fabs(m_dual[2].front().get_vertex()[1] - (-0.5)) < 1e-6,
		"dual-axis 3rd copy mirrors both X and Y");

	// 4. Symmetry mirroring while editing points
	dg.add_symmetry_guide(GUIDE_SYMMETRY_VERTICAL, Point(0.0, 0.0), 0.0);
	std::vector<BLinePoint> sym_curve(2);
	sym_curve[0].set_vertex(Point(1.0, 1.0));
	sym_curve[1].set_vertex(Point(-1.0, 1.0));
	BLinePoint moved = sym_curve[0];
	moved.set_vertex(Point(1.8, 1.4));
	const int partner = dg.mirror_point_edit(sym_curve, 0, moved, 0.2);
	CHECK(partner == 1, "mirror_point_edit matched symmetric partner vertex");
	CHECK(std::fabs(sym_curve[1].get_vertex()[0] - (-1.8)) < 1e-6
	   && std::fabs(sym_curve[1].get_vertex()[1] - 1.4) < 1e-6,
		"partner vertex mirrored live during point edit");
}

static void test_management_lock_alignment_and_undoable_scene_save()
{
	Canvas::Handle canvas = Canvas::create();
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);

	DrawingGuides& dg = DrawingGuides::instance();
	dg.clear_all();

	const String g1 = dg.add_guide(GUIDE_RULER, "First", Point(0.0, 0.0), 10.0);
	const String g2 = dg.add_alignment_guide(true, 1.5);
	const String g3 = dg.add_alignment_guide(false, -0.5);
	CHECK(dg.guides().size() == 3, "created 3 guides");

	// Rename & Reorder
	CHECK(dg.rename_guide(g1, "HorizonRuler") && dg.find_guide(g1)->name == "HorizonRuler", "renamed guide");
	CHECK(dg.move_guide_up(g3) && dg.guides()[1].id == g3, "moved guide up");
	CHECK(dg.move_guide_down(g3) && dg.guides()[2].id == g3, "moved guide down");

	// Lock Guides blocks move/rotate/delete/clear_alignment
	dg.set_lock_guides(true);
	CHECK(!dg.rotate_guide(g1, 45.0), "Lock Guides prevents rotation");
	CHECK(!dg.delete_guide(g1), "Lock Guides prevents deletion");
	CHECK(dg.clear_alignment_guides() == 0, "Lock Guides prevents clearing alignment guides");
	dg.set_lock_guides(false);

	// Save state to canvas metadata (undoable!)
	dg.save_to_canvas(*ci);
	CHECK(!canvas->get_meta_data(DrawingGuides::metadata_key()).empty(), "guides saved to canvas metadata");

	// Clear alignment guides & save again
	CHECK(dg.clear_alignment_guides() == 2 && dg.guides().size() == 1, "clear_alignment_guides removed H and V alignment guides only");
	dg.save_to_canvas(*ci);

	// Undo restores the previous metadata containing all 3 guides!
	CHECK(instance->undo(), "undo canvas metadata update");
	CHECK(dg.load_from_canvas(canvas) && dg.guides().size() == 3, "undo restored all 3 guides from scene metadata");
	CHECK(dg.find_guide(g1) && dg.find_guide(g1)->name == "HorizonRuler", "renamed guide persisted across save/load/undo");

	// Delete guide works when unlocked
	CHECK(dg.delete_guide(g1) && dg.guides().size() == 2, "delete_guide removed guide when unlocked");
	dg.clear_all();
}

int main(int argc, char* argv[])
{
	const String root = exe_root_path(argc > 0 ? argv[0] : nullptr);
	synfigapp::Main main_app(root);

	test_ruler_and_square_grid_constraints();
	test_symmetry_mirroring_strokes_and_point_edits();
	test_management_lock_alignment_and_undoable_scene_save();

	if (failures > 0) {
		std::cerr << "T7.5 Drawing Guides tests FAILED with " << failures << " failure(s).\n";
		return 1;
	}
	std::cout << "All T7.5 Drawing Guides tests PASSED.\n";
	return 0;
}
