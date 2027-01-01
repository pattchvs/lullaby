/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/contourink.h
**	\brief Contour ink: a pencil stroke drawn as an outline with a fill inside it
**
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**
**	This file is part of Lullaby (a fork of Synfig).
**
**	Lullaby is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 2 of the License, or
**	(at your option) any later version.
**
**	Lullaby is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with Lullaby.  If not, see <https://www.gnu.org/licenses/>.
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_APP_CONTOURINK_H
#define __SYNFIG_APP_CONTOURINK_H

#include <synfig/canvas.h>
#include <synfig/color.h>
#include <synfig/layer.h>

namespace synfigapp {

class CanvasInterface;

/*!	Each stroke is two advanced outlines on the same spline: the outer one in the outline colour,
**	the inner one in the fill colour and narrower by twice the contour thickness, so the outline
**	shows around it and closes at the tips.
**
**	Connected strokes share a "Contour Ink" group: every fill sits above every outline, so where
**	two strokes cross their fills join. Unconnected strokes are a pair each, the fill above its own
**	outline, so the later stroke's outline crosses the one under it.
**
**	Plain Synfig layers and sets ("contour:lines" and "contour:fills" mark the two inner groups),
**	so the scene still opens in Synfig 1.4.
*/
namespace ContourInk {

struct Target {
	synfig::Canvas::Handle lines; //!< where the outer stroke goes
	int lines_depth = 0;
	synfig::Canvas::Handle fills; //!< where the fill goes
	int fills_depth = 0;
};

/*!	Where the next stroke's two layers go, drawing at \a depth of \a canvas (the selected layer's place).
**	Connected: the Contour Ink group holding \a near (the selected layer or the one at \a depth), else
**	a new one at \a depth. Unconnected: both at \a depth, the fill above.
*/
bool target(etl::handle<CanvasInterface> ci, const synfig::Canvas::Handle& canvas, int depth,
	const synfig::Layer::Handle& near, bool connected, Target& out);

/*!	Adds the fill of the outer stroke \a outline: same spline and widths (linked, so editing one
**	edits both), \a color, width narrower by 2 * \a thickness (units), same tips, blend and opacity.
*/
synfig::Layer::Handle add_fill(etl::handle<CanvasInterface> ci, const synfig::Layer::Handle& outline,
	const Target& target, const synfig::Color& color, synfig::Real thickness);

//! The Contour Ink group a layer belongs to (or is), else null
synfig::Layer::Handle group_of(const synfig::Layer::Handle& layer);

} // namespace ContourInk
} // namespace synfigapp

#endif
