/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/lineshapes.h
**	\brief Harmony-parity Line, Shape, Contour Editor, Centerline Editor,
**	       Perspective, Gradient-in-Shape, Z-Order, Tool Colour Swatches,
**	       and Text Properties engine (T8.7).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_APP_LINESHAPES_H
#define __SYNFIG_APP_LINESHAPES_H

#include <set>
#include <vector>

#include <synfig/blinepoint.h>
#include <synfig/canvas.h>
#include <synfig/color.h>
#include <synfig/gradient.h>
#include <synfig/layer.h>
#include <synfig/real.h>
#include <synfig/string.h>
#include <synfig/vector.h>

#include <synfigapp/canvasinterface.h>

namespace synfigapp {

enum ToolSwatchSlot {
	SWATCH_BRUSH = 0,
	SWATCH_PAINT = 1,
	SWATCH_PENCIL = 2
};

enum LineToolMode {
	LINE_MODE_POLYLINE = 0,
	LINE_MODE_STRAIGHT = 1,
	LINE_MODE_CURVED = 2,
	LINE_MODE_S_CURVE = 3
};

enum CapTipStyle {
	CAP_ROUND = 1,
	CAP_SQUARED = 2,
	CAP_PEAK = 3,
	CAP_FLAT = 4
};

enum JoinCornerStyle {
	JOIN_ROUND = 0,
	JOIN_BEVEL = 1,
	JOIN_MITER = 2
};

enum ZOrderOperation {
	ZORDER_BRING_TO_FRONT = 0,
	ZORDER_BRING_FORWARD = 1,
	ZORDER_SEND_BACKWARD = 2,
	ZORDER_SEND_TO_BACK = 3
};

enum StepTransformOp {
	STEP_FLIP_HORIZONTAL = 0,
	STEP_FLIP_VERTICAL = 1,
	STEP_ROTATE_90_CW = 2,
	STEP_ROTATE_90_CCW = 3,
	STEP_ROTATE_180 = 4
};

//! Per-tool colour swatches (Brush, Paint, Pencil) with Link/Unlink mode
class ToolColorSwatches {
public:
	static ToolColorSwatches& instance();

	bool is_linked() const { return linked_; }
	void set_linked(bool linked);

	ToolSwatchSlot active_tool() const { return active_tool_; }
	void set_active_tool(ToolSwatchSlot slot, bool sync_main = true);

	synfig::Color get_outline_color(ToolSwatchSlot slot) const;
	synfig::Color get_fill_color(ToolSwatchSlot slot) const;
	void set_outline_color(ToolSwatchSlot slot, const synfig::Color& c, bool sync_main = true);
	void set_fill_color(ToolSwatchSlot slot, const synfig::Color& c, bool sync_main = true);

	void reset_defaults();

private:
	ToolColorSwatches();

	bool linked_;
	ToolSwatchSlot active_tool_;
	synfig::Color outline_[3];
	synfig::Color fill_[3];
};

struct ContourSnapResult {
	bool snapped;
	synfig::Point point;
	double distance;
	synfig::Layer::Handle layer;
	bool aligned_x;
	bool aligned_y;

	ContourSnapResult(): snapped(false), point(0, 0), distance(1e9), aligned_x(false), aligned_y(false) {}
};

//! Snap to Contour, Snap & Align, Alt-connect stroke ends, Auto-Close Gap
class ContourSnapper {
public:
	static ContourSnapResult find_nearest_contour_point(
		const synfig::Canvas::Handle& canvas,
		const synfig::Point& query,
		double max_radius,
		const synfig::Layer::Handle& exclude = synfig::Layer::Handle(),
		const synfig::Time& t = synfig::Time(0));

	static ContourSnapResult snap_and_align(
		const synfig::Canvas::Handle& canvas,
		const synfig::Point& query,
		double snap_radius,
		const synfig::Layer::Handle& exclude = synfig::Layer::Handle(),
		const synfig::Time& t = synfig::Time(0));

	//! Connect stroke start/end endpoints to nearest nearby artwork (Alt-connect / Auto-Close Gap)
	static bool connect_stroke_ends(
		const synfig::Canvas::Handle& canvas,
		std::vector<synfig::BLinePoint>& stroke,
		double snap_radius,
		bool auto_close_gap = false,
		const synfig::Layer::Handle& exclude = synfig::Layer::Handle(),
		const synfig::Time& t = synfig::Time(0));
};

//! Line (Straight, Curved, S Curve), Ellipse, Polyline modifiers, Cap/Join, Auto-Flatten
class ShapeBuilder {
public:
	static std::vector<synfig::BLinePoint> build_straight_line(
		const synfig::Point& p0, const synfig::Point& p1);

	static std::vector<synfig::BLinePoint> build_curved_line(
		const synfig::Point& p0, const synfig::Point& p1, const synfig::Point& control);

	static std::vector<synfig::BLinePoint> build_s_curve_line(
		const synfig::Point& p0, const synfig::Point& p1,
		const synfig::Point& ctrl1, const synfig::Point& ctrl2);

	static std::vector<synfig::BLinePoint> build_ellipse(
		const synfig::Point& center, double rx, double ry, double rotation_rad = 0.0);

	//! Shift locks Polyline tangent handle to 15-degree increments
	static synfig::Vector quantize_handle_15deg(const synfig::Vector& handle);

	//! Alt moves only the outer handle (splits tangent lock automatically)
	static void move_outer_handle_only(synfig::BLinePoint& pt, const synfig::Vector& outer_t2);

	//! Apply Start Tip, End Tip, and Join style to outline / advanced_outline
	static void apply_cap_and_join(
		const synfig::Layer::Handle& layer,
		CapTipStyle start_tip,
		CapTipStyle end_tip,
		JoinCornerStyle join_style);

	//! Create an outline/region shape layer with optional pencil preset, cap/join, and Auto-Flatten
	static synfig::Layer::Handle create_line_or_shape(
		const etl::handle<CanvasInterface>& ci,
		const std::vector<synfig::BLinePoint>& bline,
		bool loop,
		double width,
		bool make_region,
		bool make_outline,
		CapTipStyle start_tip = CAP_ROUND,
		CapTipStyle end_tip = CAP_ROUND,
		JoinCornerStyle join_style = JOIN_ROUND,
		bool auto_flatten = false,
		const synfig::String& description = "Shape");
};

struct TextStyleParams {
	bool set_family;
	synfig::String family;
	bool set_bold;
	bool bold;
	bool set_italic;
	bool italic;
	bool set_alignment;
	int alignment; // 0=Left, 1=Center, 2=Right
	bool set_kerning;
	double kerning;
	bool set_auto_kern;
	bool auto_kern;
	bool set_indent;
	double indent;
	bool set_line_spacing;
	double line_spacing;

	TextStyleParams():
		set_family(false),
		set_bold(false), bold(false),
		set_italic(false), italic(false),
		set_alignment(false), alignment(1),
		set_kerning(false), kerning(0.0),
		set_auto_kern(false), auto_kern(true),
		set_indent(false), indent(0.0),
		set_line_spacing(false), line_spacing(1.0) {}
};

//! Contour Editor, Centerline Editor, Asymmetric Pencil Editor, Perspective,
//! Gradient-in-Shape, Z-Order, Multi-Stroke Smooth, Step Flip/Rotate, Text Style
class VectorEditTools {
public:
	//! Point-in-polygon lasso test for Contour Editor multi-point selection
	static bool point_in_polygon(const synfig::Point& p, const std::vector<synfig::Point>& poly);

	static std::set<int> select_points_in_lasso(
		const std::vector<synfig::BLinePoint>& bline,
		const synfig::Point& origin,
		const std::vector<synfig::Point>& lasso_poly,
		const std::set<int>& existing_selection = std::set<int>(),
		bool additive_shift = false);

	//! Contour Editor Control Box: scale, rotate, and translate ONLY selected vertices
	static bool transform_selected_points(
		const etl::handle<CanvasInterface>& ci,
		const synfig::Layer::Handle& layer,
		const std::set<int>& selected_indices,
		const synfig::Point& pivot,
		double scale_x,
		double scale_y,
		double angle_deg,
		const synfig::Vector& translate = synfig::Vector(0, 0));

	//! Centerline Editor: convert a closed brush contour polygon/region into an editable centerline spline
	static synfig::Layer::Handle convert_contour_to_centerline(
		const etl::handle<CanvasInterface>& ci,
		const synfig::Layer::Handle& contour_layer);

	//! Pencil Editor: Ctrl+click adds a width point at normalized position [0..1]
	static bool add_width_point(
		const etl::handle<CanvasInterface>& ci,
		const synfig::Layer::Handle& layer,
		double norm_pos,
		double width);

	//! Pencil Editor: move one side independently or both sides together when Shift is held
	static bool adjust_width_sides(
		const etl::handle<CanvasInterface>& ci,
		const synfig::Layer::Handle& layer,
		int point_index,
		double delta_left,
		double delta_right,
		bool symmetric_shift);

	//! Perspective Tool: projectively distort vertices & tangents of multiple vector layers
	static int apply_perspective_to_layers(
		const etl::handle<CanvasInterface>& ci,
		const std::vector<synfig::Layer::Handle>& layers,
		const synfig::Point src_quad[4],
		const synfig::Point dst_quad[4]);

	//! Edit Gradient/Texture inside a shape via an Onto-blended gradient layer
	static synfig::Layer::Handle edit_shape_gradient(
		const etl::handle<CanvasInterface>& ci,
		const synfig::Layer::Handle& shape_layer,
		const synfig::Point& p1,
		const synfig::Point& p2,
		bool radial,
		const synfig::Gradient& gradient);

	//! Bring to Front, Bring Forward, Send Backward, Send to Back
	static bool reorder_layers(
		const etl::handle<CanvasInterface>& ci,
		const std::vector<synfig::Layer::Handle>& layers,
		ZOrderOperation op);

	//! Smooth Selected Strokes across multiple spline layers in one Undo step
	static int smooth_selected_strokes(
		const etl::handle<CanvasInterface>& ci,
		const std::vector<synfig::Layer::Handle>& layers,
		double strength = 50.0);

	//! Flip Horizontal/Vertical and Rotate 90 CW / 90 CCW / 180 on vector layers
	static int step_transform_layers(
		const etl::handle<CanvasInterface>& ci,
		const std::vector<synfig::Layer::Handle>& layers,
		StepTransformOp op);

	//! Apply Harmony Text Selection / Text Properties to one or more text layers
	static int apply_text_style_to_layers(
		const etl::handle<CanvasInterface>& ci,
		const std::vector<synfig::Layer::Handle>& layers,
		const TextStyleParams& style);
};

} // namespace synfigapp

#endif // __SYNFIG_APP_LINESHAPES_H
