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

enum Result {
	FAILED,
	OPEN,      //!< no closed area around the point
	PAINTED,   //!< new shape in Color Art
	RECOLORED  //!< the area already had a shape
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

} // namespace PaintBucket
} // namespace synfigapp

#endif
