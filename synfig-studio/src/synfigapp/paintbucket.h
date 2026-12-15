/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/paintbucket.h
**	\brief Paint areas closed by the lines of a Node View drawing
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_APP_PAINTBUCKET_H
#define __SYNFIG_APP_PAINTBUCKET_H

#include <vector>

#include <synfig/blinepoint.h>
#include <synfig/color.h>
#include <synfig/layer.h>
#include <synfig/surface.h>
#include <synfig/vector.h>

namespace synfigapp {

class CanvasInterface;

namespace PaintBucket {

typedef std::vector<synfig::Vector> Points;

//! Closed outlines of the pixels that are not zero. Holes turn the other way. In pixels, without their steps.
std::vector<Points> trace_mask(const std::vector<unsigned char>& mask, int w, int h);
//! Curves along closed or open points that are about one pixel apart. Off by less than a pixel.
std::vector<synfig::BLinePoint> fit_closed(const Points& points);
std::vector<synfig::BLinePoint> fit_open(const Points& points);
//! Join other loops to the first one with double edges, which add no area.
void join_loops(std::vector<synfig::BLinePoint>& outline, std::vector<std::vector<synfig::BLinePoint> > loops);

enum PaintMode {
	MODE_PAINT = 0,            //!< paint unpainted areas, recolor painted areas, and paint pencil lines
	MODE_PAINT_UNPAINTED = 1,  //!< paint only unpainted areas (never overwrite painted zones)
	MODE_REPAINT = 2,          //!< recolor only already-painted zones
	MODE_UNPAINT = 3,          //!< remove paint from a painted zone (optionally keeping its boundary)
	MODE_CLOSE_GAP = 4         //!< draw an invisible gap-closing stroke between two points
};

enum BitmapFillSource {
	BITMAP_SRC_CURRENT_LAYER = 0,
	BITMAP_SRC_ALL_VISIBLE = 1
};

struct BitmapFillOptions {
	BitmapFillSource source;
	float alpha_threshold;   //!< 0..1: pixels with alpha >= threshold block empty-area fill
	float colour_tolerance;  //!< 0..1: max RGB distance to consider matching region
	int max_overlap_px;      //!< 0..16: dilate fill mask under line edges
	bool smooth_edges;       //!< anti-alias fill perimeter

	BitmapFillOptions():
		source(BITMAP_SRC_CURRENT_LAYER),
		alpha_threshold(0.3f),
		colour_tolerance(0.15f),
		max_overlap_px(1),
		smooth_edges(true) {}
};

enum Result {
	FAILED,
	OPEN,          //!< no closed area around the point
	PAINTED,       //!< new shape in Color Art
	RECOLORED,     //!< the area already had a shape
	UNPAINTED,     //!< removed fill from painted zone
	LINE_PAINTED,  //!< painted a pencil / outline stroke directly
	IGNORED        //!< mode precondition not met (e.g. Repaint on unpainted, Paint Unpainted on painted)
};

/*!	Outline of the area around a pixel. `walls` has w*h values, not zero on the lines.
**	Gaps up to `max_gap` pixels count as closed. The outline runs along the middle of the lines, in pixels.
**	Holes are joined to it by double edges. Empty when the area is open.
**	\param out_area when given, gets 1 for each pixel of the area
*/
std::vector<synfig::BLinePoint> trace_area(
	const std::vector<unsigned char>& walls, int w, int h, int x, int y, synfig::Real max_gap,
	std::vector<unsigned char>* out_area = nullptr );

/*!	Paint the current exposure of a Node Graph drawing. Undoable.
**	\param point in the space of the exposure
**	\param max_gap in canvas units
*/
Result fill(
	CanvasInterface& canvas_interface, const synfig::Layer::Handle& drawing,
	const synfig::Point& point, synfig::Real max_gap, const synfig::Color& color );

//! Advanced Paint Tool supporting Paint, Paint Unpainted, Repaint, Unpaint, and pencil-line painting.
Result fill_advanced(
	CanvasInterface& canvas_interface,
	const synfig::Layer::Handle& drawing,
	const synfig::Point& point,
	synfig::Real max_gap,
	const synfig::Color& color,
	PaintMode mode,
	bool paint_pencil_lines = true,
	bool keep_unpainted_zone = true);

//! Close Gap tool: insert an invisible closing stroke in Color Art between p0 and p1. Undoable.
synfig::Layer::Handle close_gap_stroke(
	CanvasInterface& canvas_interface,
	const synfig::Layer::Handle& drawing,
	const synfig::Point& p0,
	const synfig::Point& p1);

//! Close Gaps dialog: automatically close open Line Art gaps up to max_gap with invisible strokes. Undoable.
int close_gaps_auto(
	CanvasInterface& canvas_interface,
	const synfig::Layer::Handle& drawing,
	synfig::Real max_gap);

//! Create Colour Art from Line Art: generate invisible boundary strokes in Color Art from Line Art. Undoable.
int create_colour_art_from_line_art(
	CanvasInterface& canvas_interface,
	const synfig::Layer::Handle& drawing);

//! Recolour Drawings: replace matching color across chosen drawings/layers in one undoable batch.
int recolour_drawings(
	CanvasInterface& canvas_interface,
	const std::vector<synfig::Layer::Handle>& targets,
	const synfig::Color& from_color,
	const synfig::Color& to_color,
	double tolerance = 0.03,
	bool include_lines = true);

//! Bitmap flood fill with Harmony Bitmap Options (Source, Alpha Threshold, Colour Tolerance, Max Overlap, Smooth).
int fill_bitmap_surface(
	synfig::Surface& target,
	const synfig::Surface* reference_source,
	int seed_x,
	int seed_y,
	const synfig::Color& fill_color,
	const BitmapFillOptions& opts,
	PaintMode mode = MODE_PAINT);

} // namespace PaintBucket
} // namespace synfigapp

#endif
