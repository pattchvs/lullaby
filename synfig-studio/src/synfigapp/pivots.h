/* === L U L L A B Y ======================================================= */
/*!	\file pivots.h
**	\brief Pivots of layers, Pegs and drawings
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_APP_PIVOTS_H
#define __SYNFIG_APP_PIVOTS_H

#include <map>

#include <synfig/layer.h>
#include <synfig/string.h>
#include <synfig/time.h>
#include <synfig/vector.h>

namespace synfigapp {

class CanvasInterface;

/*!	The pivot of a group or a Peg is its origin, and Transformation > Offset has it too.
**
**	A drawing pivot belongs to one drawing of a Switch. The origin and the offset of the Switch, or of
**	its parent Peg, go through a "lullaby_drawing_pivot" value that adds the pivot of the exposed drawing.
**	Scenes without drawing pivots do not have this value.
**
**	All points are in the space inside the layer, unless it says stage. All changes are undoable.
*/
namespace Pivots {

enum Use { ON_DRAWING, ON_PEG };
typedef std::map<synfig::String, synfig::Point> Map;

//! Groups, Pegs and Switches have a pivot.
bool has_pivot(const synfig::Layer::Handle& layer);
//! Where the pivot is now, on the stage.
synfig::Point get_on_stage(const synfig::Layer::Handle& layer);
//! Point of a layer that is at this place of the stage now.
synfig::Point from_stage(const synfig::Layer::Handle& layer, const synfig::Point& point);

/*!	Move the pivot of a group for good.
**	With keep_poses the offset changes so that every key looks the same. Between keys it turns around the new pivot.
*/
bool set_layer_pivot(CanvasInterface& canvas_interface, const synfig::Layer::Handle& layer, const synfig::Point& pivot, bool keep_poses);

//! Peg of a Switch. Null if it has none.
synfig::Layer::Handle get_peg(const synfig::Layer::Handle& drawing_layer);
//! Pivots of the drawings of a Switch. Those that were never set are not there.
Map get_drawing_pivots(const synfig::Layer::Handle& drawing_layer);
Use get_use(const synfig::Layer::Handle& drawing_layer);
//! Replace the pivots of the drawings. With an empty map the scene goes back to ordinary values.
bool set_drawing_pivots(CanvasInterface& canvas_interface, const synfig::Layer::Handle& drawing_layer, const Map& pivots, Use use);

} // namespace Pivots
} // namespace synfigapp

#endif
