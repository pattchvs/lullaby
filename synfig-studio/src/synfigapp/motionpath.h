/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/motionpath.h
**	\brief The path that the position of a layer follows (T8.2)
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

#ifndef __SYNFIG_APP_MOTIONPATH_H
#define __SYNFIG_APP_MOTIONPATH_H

#include <vector>

#include <synfig/handle.h>
#include <synfig/layer.h>
#include <synfig/time.h>
#include <synfig/vector.h>

#include "value_desc.h"
#include "waypointease.h"

namespace synfigapp {

class CanvasInterface;

//! The animated position of a layer as a path with a key at each waypoint. Every edit is one undo step.
namespace MotionPath {

//! The animated value that holds the position of \a layer: part of its transformation, or its origin. Invalid when it does not move.
ValueDesc position_value(const synfig::Layer::Handle& layer);

//! Position at \a time, in the coordinates of the canvas of the layer
synfig::Vector position(const ValueDesc& value, const synfig::Time& time);

//! Times of the keys, in order
std::vector<synfig::Time> keys(const ValueDesc& value);

//! Put the key at \a time in \a position; its time, ease and handles stay.
bool move_key(etl::handle<CanvasInterface> ci, const ValueDesc& value, const synfig::Time& time, const synfig::Vector& position);

//! Set how the path passes through the key: HANDLE_STRAIGHT is Harmony's Linear Motion.
bool set_handle_mode(etl::handle<CanvasInterface> ci, const ValueDesc& value, const synfig::Time& time, WaypointEase::HandleMode mode);

//! Remove the key at \a time, but not the last one
bool remove_key(etl::handle<CanvasInterface> ci, const ValueDesc& value, const synfig::Time& time);

}; // END of namespace MotionPath

}; // END of namespace synfigapp

#endif
