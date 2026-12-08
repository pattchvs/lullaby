/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/vectorcut.h
**	\brief Erase, cut and trim vector artwork. What is left stays vector.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_APP_VECTORCUT_H
#define __SYNFIG_APP_VECTORCUT_H

#include <functional>
#include <list>
#include <vector>

#include <synfig/blinepoint.h>
#include <synfig/canvas.h>
#include <synfig/layer.h>
#include <synfig/matrix.h>
#include <synfig/vector.h>
#include <synfig/widthpoint.h>

#include "artlayers.h"

namespace synfigapp {

class CanvasInterface;

/*!	Lines (Outline, Advanced Outline, Textured Outline) are cut where their middle enters the shape.
**	Painted areas (Region, Polygon, Circle, Rectangle) lose exactly the area of the shape.
*/
namespace VectorCut {

typedef std::vector<synfig::Point> Points;

//! Closed loops around an area. Holes turn the other way.
struct Shape {
	std::vector<Points> loops;
	synfig::Real pixel; //!< precision
	Shape(): pixel(0.001) { }
	bool empty() const { return loops.empty(); }
};

Shape rectangle(const synfig::Point& a, const synfig::Point& b, synfig::Real pixel);
//! The area inside a free line, closed from its end to its start.
Shape lasso(const Points& points, synfig::Real pixel);
//! The area under a round brush. One radius for each point.
Shape brush(const Points& points, const std::vector<synfig::Real>& radii, synfig::Real pixel);
//! The same shape in another space, which may be bent by a deformer.
Shape transform(const Shape& shape, const std::function<synfig::Point(const synfig::Point&)>& convert);

//! Artwork, and the way from its space to the space of the shape.
struct Target {
	synfig::Layer::Handle layer;
	synfig::Matrix matrix;
};
typedef std::vector<Target> TargetList;

/*!	Artwork of a Node View drawing. The shape is in the space of the current exposure.
**	\param art only this art layer, or all of them with AUTO
*/
TargetList targets_of_drawing(const synfig::Layer::Handle& drawing, ArtLayers::Art art, bool all_drawings);
//! Artwork in plain layers and groups. The shape is in the space of `canvas`, which has the layers at any depth.
TargetList targets_of_layers(const std::list<synfig::Layer::Handle>& layers, const synfig::Canvas::Handle& canvas);
//! Copies right above the originals. Undoable.
TargetList duplicate(CanvasInterface& canvas_interface, const TargetList& targets);

enum Mode {
	ERASE_INSIDE,
	ERASE_OUTSIDE,
	SPLIT //!< both parts stay, as separate layers
};

struct Result {
	int changed;
	int animated; //!< layers left as they were, because their points are animated
	TargetList inside; //!< what is inside the shape now, for SPLIT and ERASE_OUTSIDE
	Result(): changed(0), animated(0) { }
};

//! Undoable.
Result cut(CanvasInterface& canvas_interface, const TargetList& targets, const Shape& shape, Mode mode);

//! Remove the part of each line crossed by `gesture`, up to the lines it meets. Undoable.
Result trim(CanvasInterface& canvas_interface, const TargetList& targets, const Points& gesture);

//! Move, turn or scale artwork by changing its points. The matrix is in the space of the shape. Undoable.
//! \return the targets, with new layers for circles, rectangles and polygons
TargetList move(CanvasInterface& canvas_interface, const TargetList& targets, const synfig::Matrix& matrix);

//! Undoable.
void remove(CanvasInterface& canvas_interface, const TargetList& targets);

/*!	When a line crosses itself, remove what is left over at both ends and close it.
**	\param align smooth curve instead of a corner where it closes
**	\return false when it does not cross itself
*/
bool trim_loop(std::vector<synfig::BLinePoint>& points, std::vector<synfig::WidthPoint>& widths, bool align);

} // namespace VectorCut
} // namespace synfigapp

#endif
