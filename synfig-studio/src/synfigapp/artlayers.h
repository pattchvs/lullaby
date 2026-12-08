/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/artlayers.h
**	\brief Harmony art layers (Underlay, Color, Line, Overlay) of vector drawings.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIGAPP_ARTLAYERS_H
#define __SYNFIGAPP_ARTLAYERS_H

#include <vector>

#include <synfig/canvas.h>
#include <synfig/layer.h>

namespace synfigapp {

class CanvasInterface;

/*!	A drawing is a Switch (or a group) whose exposures hold up to four groups, one for each
**	art layer. Drawing tools create their layers through get_target(), so that new artwork
**	goes into the drawing instead of beside it.
*/
namespace ArtLayers {

enum Art {
	AUTO,     //!< lines in Line Art, everything else in Color Art
	UNDERLAY,
	COLOR_ART,
	LINE_ART,
	OVERLAY
};

//! The art layer chosen by the user for new artwork.
Art get_current();
void set_current(Art art);

//! Add the four empty art layers to a new exposure, without undo.
void fill_exposure(const synfig::Layer::Handle& exposure);

//! True when `canvas` holds art layer groups.
bool is_exposure(const synfig::Canvas::Handle& canvas);

//! Layers to go through from a selected drawing down to its current exposure, starting with
//! `layer` itself. Empty when `layer` is not a drawing or is already inside its exposure.
std::vector<synfig::Layer::Handle> path_to_exposure(const synfig::Layer::Handle& layer);

//! Where a tool must create a `type` layer, given the place beside the selected layer.
//! Changes `canvas` and `depth` only inside drawings. Creates the art group when missing (undoable).
void get_target(CanvasInterface& canvas_interface, const synfig::String& type, synfig::Canvas::Handle& canvas, int& depth);

} // namespace ArtLayers
} // namespace synfigapp

#endif
