/* === L U L L A B Y ======================================================= */
/*!	\file app_lines_shapes_t87.cpp
**	\brief Deterministic test suite for T8.7 Line & Shape Tools parity (25 items).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <set>
#include <vector>

#include <synfig/bezier.h>
#include <synfig/blinepoint.h>
#include <synfig/canvas.h>
#include <synfig/color.h>
#include <synfig/gradient.h>
#include <synfig/layer.h>
#include <synfig/main.h>
#include <synfig/time.h>
#include <synfig/widthpoint.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/lineshapes.h>
#include <synfigapp/main.h>

using namespace synfig;
using namespace synfigapp;

#define CHECK(x) do { \
	if (!(x)) { \
		std::cerr << "FAILED line " << __LINE__ << ": " #x << std::endl; \
		return EXIT_FAILURE; \
	} \
} while (0)

namespace {

static String exe_root_path(const char* argv0)
{
	String s(argv0 ? argv0 : "");
#ifdef _WIN32
	return filesystem::Path::absolute_path(s + "/../../");
#else
	return filesystem::Path::absolute_path(s + "/../../../");
#endif
}

static std::vector<BLinePoint> get_layer_bline(const Layer::Handle& l)
{
	ValueBase vb = l->dynamic_param_list().count("bline")
		? (*l->dynamic_param_list().at("bline"))(Time(0))
		: l->get_param("bline");
	return vb.get_list_of(BLinePoint());
}

} // anonymous namespace

int main(int argc, char* argv[])
{
	(void)argc;
	synfigapp::Main synfigapp_main(exe_root_path(argv[0]));

	// 1. Tool Colour Swatches (Brush, Paint, Pencil) + Link/Unlink
	{
		ToolColorSwatches& sw = ToolColorSwatches::instance();
		sw.reset_defaults();
		CHECK(sw.is_linked());
		sw.set_outline_color(SWATCH_BRUSH, Color(1, 0, 0, 1));
		CHECK(sw.get_outline_color(SWATCH_PENCIL).get_r() > 0.99f);

		sw.set_linked(false);
		sw.set_outline_color(SWATCH_PENCIL, Color(0, 0, 1, 1));
		sw.set_fill_color(SWATCH_PAINT, Color(0, 1, 0, 1));
		CHECK(sw.get_outline_color(SWATCH_BRUSH).get_r() > 0.99f);
		CHECK(sw.get_outline_color(SWATCH_PENCIL).get_b() > 0.99f);
		CHECK(sw.get_fill_color(SWATCH_PAINT).get_g() > 0.99f);

		sw.set_active_tool(SWATCH_PENCIL, true);
		CHECK(synfigapp::Main::get_outline_color().get_b() > 0.99f);
		sw.set_active_tool(SWATCH_BRUSH, true);
		CHECK(synfigapp::Main::get_outline_color().get_r() > 0.99f);
	}

	// 2. ShapeBuilder: Straight, Curved, S Curve, Ellipse, 15deg Shift lock, Alt outer handle
	{
		std::vector<BLinePoint> straight = ShapeBuilder::build_straight_line(Point(-2, 0), Point(2, 0));
		CHECK(straight.size() == 2);
		CHECK((straight[0].get_vertex() - Point(-2, 0)).mag() < 1e-6);
		CHECK((straight[1].get_vertex() - Point(2, 0)).mag() < 1e-6);

		std::vector<BLinePoint> curved = ShapeBuilder::build_curved_line(Point(-2, 0), Point(2, 0), Point(0, 2));
		hermite<Vector> ch(curved[0].get_vertex(), curved[1].get_vertex(), curved[0].get_tangent2(), curved[1].get_tangent1());
		CHECK(ch(0.5f)[1] > 0.8); // midpoint bows upward cleanly

		std::vector<BLinePoint> scurve = ShapeBuilder::build_s_curve_line(Point(-2, 0), Point(2, 0), Point(-1, 2), Point(1, -2));
		hermite<Vector> sh(scurve[0].get_vertex(), scurve[1].get_vertex(), scurve[0].get_tangent2(), scurve[1].get_tangent1());
		CHECK(sh(0.25f)[1] > 0.3 && sh(0.75f)[1] < -0.3);

		// True Bezier Ellipse rx=3, ry=1.5
		std::vector<BLinePoint> ell = ShapeBuilder::build_ellipse(Point(0, 0), 3.0, 1.5, 0.0);
		CHECK(ell.size() == 4);
		hermite<Vector> eh(ell[0].get_vertex(), ell[1].get_vertex(), ell[0].get_tangent2(), ell[1].get_tangent1());
		Point mid = eh(0.5f);
		const double ell_eq = (mid[0] * mid[0]) / 9.0 + (mid[1] * mid[1]) / 2.25;
		CHECK(std::fabs(ell_eq - 1.0) < 0.01);

		// Shift 15-degree handle lock
		const double deg22 = 22.0 * 3.14159265358979323846 / 180.0;
		Vector q = ShapeBuilder::quantize_handle_15deg(Vector(std::cos(deg22) * 2.0, std::sin(deg22) * 2.0));
		const double qdeg = std::atan2(q[1], q[0]) * 180.0 / 3.14159265358979323846;
		CHECK(std::fabs(qdeg - 15.0) < 1e-3);

		// Alt moves outer handle only (splits tangent, keeps t1 intact)
		BLinePoint bp;
		bp.set_tangent(Vector(1.0, 0.0));
		ShapeBuilder::move_outer_handle_only(bp, Vector(0.0, 2.0));
		CHECK(bp.get_split_tangent_both());
		CHECK((bp.get_tangent1() - Vector(1.0, 0.0)).mag() < 1e-6);
		CHECK((bp.get_tangent2() - Vector(0.0, 2.0)).mag() < 1e-6);
	}

	// 3. Canvas-backed tests: Snap to Contour, Snap & Align, Alt-connect, Auto-Flatten,
	//    Contour Lasso + Control Box, Centerline Editor, Asymmetric Pencil Editor,
	//    Perspective, Edit Gradient Inside Shape, Z-Order, Smooth, Step Flip/Rotate, Text Style!
	{
		Canvas::Handle canvas = Canvas::create();
		etl::handle<Instance> inst = Instance::create(canvas, nullptr);
		etl::handle<CanvasInterface> ci = inst->find_canvas_interface(canvas);
		CHECK(ci);

		synfigapp::Main::set_outline_color(Color(0, 0, 0, 1));
		synfigapp::Main::set_fill_color(Color(0.2f, 0.6f, 0.9f, 1.0f));

		// Create first straight line + test Auto-Flatten on connected second line
		std::vector<BLinePoint> seg1 = ShapeBuilder::build_straight_line(Point(-2, 0), Point(0, 0));
		Layer::Handle l1 = ShapeBuilder::create_line_or_shape(
			ci, seg1, false, 0.15, false, true, CAP_ROUND, CAP_FLAT, JOIN_BEVEL, false, "Line1");
		CHECK(l1);
		CHECK(l1->get_param("start_tip").get(int()) == CAP_ROUND);
		CHECK(l1->get_param("end_tip").get(int()) == CAP_FLAT);

		// Snap to Contour & Snap and Align
		ContourSnapResult snap = ContourSnapper::find_nearest_contour_point(canvas, Point(0.05, 0.06), 0.3);
		CHECK(snap.snapped && (snap.point - Point(0, 0)).mag() < 1e-4);

		ContourSnapResult align = ContourSnapper::snap_and_align(canvas, Point(-1.95, 2.0), 0.2);
		CHECK(align.snapped && align.aligned_x && std::fabs(align.point[0] - (-2.0)) < 1e-4);

		// Alt-connect stroke ends to nearby artwork + Auto-Flatten merges into l1
		std::vector<BLinePoint> seg2 = ShapeBuilder::build_straight_line(Point(0.08, 0.05), Point(2.0, 0.0));
		CHECK(ContourSnapper::connect_stroke_ends(canvas, seg2, 0.25, false));
		CHECK((seg2.front().get_vertex() - Point(0, 0)).mag() < 1e-4);

		const size_t count_before_flat = canvas->size();
		Layer::Handle flattened = ShapeBuilder::create_line_or_shape(
			ci, seg2, false, 0.15, false, true, CAP_ROUND, CAP_ROUND, JOIN_ROUND, true, "Line2");
		CHECK(flattened == l1);
		CHECK(canvas->size() == count_before_flat);
		CHECK(get_layer_bline(l1).size() == 3);

		// Contour Editor: Lasso multi-point selection + Shift additive + Control Box Scale/Rotate
		std::vector<BLinePoint> l1_pts = get_layer_bline(l1);
		std::vector<Point> lasso1 = { Point(-2.5, -1), Point(-1.5, -1), Point(-1.5, 1), Point(-2.5, 1) };
		std::set<int> sel1 = VectorEditTools::select_points_in_lasso(l1_pts, Point(0, 0), lasso1);
		CHECK(sel1.size() == 1 && sel1.count(0) == 1);

		std::vector<Point> lasso2 = { Point(1.5, -1), Point(2.5, -1), Point(2.5, 1), Point(1.5, 1) };
		std::set<int> sel_both = VectorEditTools::select_points_in_lasso(l1_pts, Point(0, 0), lasso2, sel1, true);
		CHECK(sel_both.size() == 2 && sel_both.count(0) == 1 && sel_both.count(2) == 1);

		// Transform ONLY selected points (0 and 2) around origin; point 1 must stay untouched
		Point p1_before = l1_pts[1].get_vertex();
		CHECK(VectorEditTools::transform_selected_points(ci, l1, sel_both, Point(0, 0), 1.5, 1.0, 0.0));
		std::vector<BLinePoint> l1_after = get_layer_bline(l1);
		CHECK(std::fabs(l1_after[0].get_vertex()[0] - (-3.0)) < 1e-4);
		CHECK(std::fabs(l1_after[2].get_vertex()[0] - (3.0)) < 1e-4);
		CHECK((l1_after[1].get_vertex() - p1_before).mag() < 1e-6);

		// Centerline Editor: convert a closed thick contour polygon into editable centerline
		std::vector<BLinePoint> thick_poly(6);
		thick_poly[0].set_vertex(Point(-2, 0.3));
		thick_poly[1].set_vertex(Point(0, 0.5));
		thick_poly[2].set_vertex(Point(2, 0.2));
		thick_poly[3].set_vertex(Point(2, -0.2));
		thick_poly[4].set_vertex(Point(0, -0.5));
		thick_poly[5].set_vertex(Point(-2, -0.3));
		Layer::Handle contour_reg = ShapeBuilder::create_line_or_shape(
			ci, thick_poly, true, 0.1, true, false, CAP_ROUND, CAP_ROUND, JOIN_ROUND, false, "BrushContour");
		CHECK(contour_reg);
		Layer::Handle centerline = VectorEditTools::convert_contour_to_centerline(ci, contour_reg);
		CHECK(centerline && centerline->get_name() == "advanced_outline");
		std::vector<BLinePoint> cl_pts = get_layer_bline(centerline);
		CHECK(cl_pts.size() == 3);
		CHECK(std::fabs(cl_pts[1].get_vertex()[1]) < 1e-4); // medial axis lies on Y=0
		CHECK(cl_pts[1].get_width() > cl_pts[2].get_width()); // thicker in middle than at tip!

		// Pencil Editor: add width point (Ctrl) + asymmetric & symmetric (Shift) side movement
		CHECK(VectorEditTools::add_width_point(ci, centerline, 0.5, 1.8));
		{
			std::vector<WidthPoint> wps = centerline->get_param("wplist").get_list_of(WidthPoint());
			bool found = false;
			for (size_t i = 0; i < wps.size(); ++i)
				if (std::fabs(wps[i].get_position() - 0.5) < 1e-3 && std::fabs(wps[i].get_width() - 1.8) < 1e-3)
					found = true;
			CHECK(found);
		}
		Point v1_before = get_layer_bline(centerline)[1].get_vertex();
		float w1_before = get_layer_bline(centerline)[1].get_width();
		// Asymmetric: left +0.4, right 0.0 -> vertex shifts along normal & width grows by 0.4
		CHECK(VectorEditTools::adjust_width_sides(ci, centerline, 1, 0.4, 0.0, false));
		CHECK((get_layer_bline(centerline)[1].get_vertex() - v1_before).mag() > 0.05);
		CHECK(std::fabs(get_layer_bline(centerline)[1].get_width() - (w1_before + 0.4f)) < 1e-3);
		// Shift-symmetric: vertex stays put, width grows by 2*0.2 = 0.4
		Point v1_mid = get_layer_bline(centerline)[1].get_vertex();
		float w1_mid = get_layer_bline(centerline)[1].get_width();
		CHECK(VectorEditTools::adjust_width_sides(ci, centerline, 1, 0.2, 0.0, true));
		CHECK((get_layer_bline(centerline)[1].get_vertex() - v1_mid).mag() < 1e-6);
		CHECK(std::fabs(get_layer_bline(centerline)[1].get_width() - (w1_mid + 0.4f)) < 1e-3);

		// Perspective Tool on vector points
		Point psrc[4] = { Point(-3, 2), Point(3, 2), Point(3, -2), Point(-3, -2) };
		Point pdst[4] = { Point(-2, 2.5), Point(2, 2.5), Point(3.5, -2), Point(-3.5, -2) };
		std::vector<Layer::Handle> persp_layers;
		persp_layers.push_back(l1);
		Point l1_v0_before = get_layer_bline(l1)[0].get_vertex();
		CHECK(VectorEditTools::apply_perspective_to_layers(ci, persp_layers, psrc, pdst) == 1);
		CHECK((get_layer_bline(l1)[0].get_vertex() - l1_v0_before).mag() > 0.05);

		// Edit Gradient Inside Shape (Onto-clipped linear & radial gradient)
		Gradient grad(Color(1, 0, 0, 1), Color(0, 0, 1, 1));
		Layer::Handle g1 = VectorEditTools::edit_shape_gradient(ci, contour_reg, Point(-1, 0), Point(1, 0), false, grad);
		CHECK(g1 && g1->get_name() == "linear_gradient");
		CHECK(g1->get_param("blend_method").get(int()) == Color::BLEND_ONTO);
		// Re-editing reuses the same Onto gradient layer instead of duplicating!
		Layer::Handle g2 = VectorEditTools::edit_shape_gradient(ci, contour_reg, Point(-2, 0), Point(2, 0), false, grad);
		CHECK(g2 == g1);

		// Z-Order: Bring to Front, Send Backward, Send to Back, Bring Forward
		std::vector<Layer::Handle> ztarget;
		ztarget.push_back(l1);
		CHECK(VectorEditTools::reorder_layers(ci, ztarget, ZORDER_BRING_TO_FRONT));
		CHECK(l1->get_depth() == 0);
		CHECK(VectorEditTools::reorder_layers(ci, ztarget, ZORDER_SEND_BACKWARD));
		CHECK(l1->get_depth() == 1);
		CHECK(VectorEditTools::reorder_layers(ci, ztarget, ZORDER_SEND_TO_BACK));
		CHECK(l1->get_depth() == static_cast<int>(canvas->size()) - 1);
		CHECK(VectorEditTools::reorder_layers(ci, ztarget, ZORDER_BRING_FORWARD));
		CHECK(l1->get_depth() == static_cast<int>(canvas->size()) - 2);

		// Smooth Selected Strokes (multi-stroke)
		std::vector<Layer::Handle> smooth_list;
		smooth_list.push_back(l1);
		smooth_list.push_back(centerline);
		CHECK(VectorEditTools::smooth_selected_strokes(ci, smooth_list, 60.0) == 2);

		// Fixed-step Flip H / Flip V / Rotate 90 CW / 90 CCW / 180
		std::vector<Layer::Handle> xform_list;
		xform_list.push_back(l1);
		const Point orig_v0 = get_layer_bline(l1)[0].get_vertex();
		for (int k = 0; k < 4; ++k)
			CHECK(VectorEditTools::step_transform_layers(ci, xform_list, STEP_ROTATE_90_CW) == 1);
		CHECK((get_layer_bline(l1)[0].get_vertex() - orig_v0).mag() < 1e-4);
		CHECK(VectorEditTools::step_transform_layers(ci, xform_list, STEP_ROTATE_90_CCW) == 1);
		CHECK(VectorEditTools::step_transform_layers(ci, xform_list, STEP_ROTATE_90_CW) == 1);
		CHECK((get_layer_bline(l1)[0].get_vertex() - orig_v0).mag() < 1e-4);
		CHECK(VectorEditTools::step_transform_layers(ci, xform_list, STEP_ROTATE_180) == 1);
		CHECK(VectorEditTools::step_transform_layers(ci, xform_list, STEP_ROTATE_180) == 1);
		CHECK((get_layer_bline(l1)[0].get_vertex() - orig_v0).mag() < 1e-4);
		CHECK(VectorEditTools::step_transform_layers(ci, xform_list, STEP_FLIP_HORIZONTAL) == 1);
		CHECK(VectorEditTools::step_transform_layers(ci, xform_list, STEP_FLIP_HORIZONTAL) == 1);
		CHECK((get_layer_bline(l1)[0].get_vertex() - orig_v0).mag() < 1e-4);
		CHECK(VectorEditTools::step_transform_layers(ci, xform_list, STEP_FLIP_VERTICAL) == 1);
		CHECK(VectorEditTools::step_transform_layers(ci, xform_list, STEP_FLIP_VERTICAL) == 1);
		CHECK((get_layer_bline(l1)[0].get_vertex() - orig_v0).mag() < 1e-4);

		// Text Selection & Text Properties (Font, Bold, Italic, Alignment, Kerning, Auto Kern, Indent, Line Spacing)
		Layer::Handle txt = ci->add_layer_to("text", canvas, 0);
		CHECK(txt);
		txt->set_param("text", ValueBase(String("Lullaby Harmony Parity")));
		TextStyleParams tp;
		tp.set_family = true; tp.family = "Sans Serif";
		tp.set_bold = true; tp.bold = true;
		tp.set_italic = true; tp.italic = true;
		tp.set_alignment = true; tp.alignment = 0; // Left
		tp.set_kerning = true; tp.kerning = 0.15;
		tp.set_auto_kern = true; tp.auto_kern = true;
		tp.set_indent = true; tp.indent = 0.5;
		tp.set_line_spacing = true; tp.line_spacing = 1.35;
		std::vector<Layer::Handle> txt_layers;
		txt_layers.push_back(txt);
		CHECK(VectorEditTools::apply_text_style_to_layers(ci, txt_layers, tp) == 1);
		CHECK(txt->get_param("weight").get(int()) == 700);
		CHECK(txt->get_param("style").get(int()) == 2);
		CHECK(std::fabs(txt->get_param("orient").get(Vector())[0] - 0.0) < 1e-4);
		CHECK(std::fabs(txt->get_param("kerning").get(Real()) - 0.15) < 1e-4);
		CHECK(txt->get_param("use_kerning").get(bool()) == true);
		CHECK(std::fabs(txt->get_param("indent").get(Real()) - 0.5) < 1e-4);
		CHECK(std::fabs(txt->get_param("vcompress").get(Real()) - 1.35) < 1e-4);
	}

	std::cout << "test_app_lines_shapes_t87: ALL PASSED" << std::endl;
	return EXIT_SUCCESS;
}
