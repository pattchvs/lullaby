/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/motionspline.h
**	\brief Motion along a spline: control points shape the path, keys only time it (T8.2)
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

#ifndef __SYNFIG_APP_MOTIONSPLINE_H
#define __SYNFIG_APP_MOTIONSPLINE_H

#include <utility>
#include <vector>

#include <synfig/handle.h>
#include <synfig/time.h>
#include <synfig/valuenode.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/vector.h>

#include "value_desc.h"
#include "waypointease.h"

namespace synfigapp {

class CanvasInterface;

/*!	A position that runs along a spline: Synfig's own BLine Vertex converter, with an animated amount.
**	Keys that sit on a vertex stay on it when the shape changes; a vertex without a key is a control point.
**	Every edit is one undo step. */
namespace MotionSpline {

//! The spline belongs to this value alone, is open and is not animated itself
bool is_spline(const synfig::ValueNode::Handle& node);

//! The curve that moves along the spline, from 0 to 1 of its length
synfig::ValueNode_Animated::Handle amount(const synfig::ValueNode::Handle& node);

//! Turn an animated position into a spline through its keys; times and eases stay.
bool convert(etl::handle<CanvasInterface> ci, const ValueDesc& value);

//! Index and position of the vertices without a key
std::vector<std::pair<int, synfig::Vector>> control_points(const synfig::ValueNode::Handle& node);

//! The vertex under the key at \a time, or -1
int key_vertex(const synfig::ValueNode::Handle& node, const synfig::Time& time);

//! New control point on the path, next to \a position: the shape stays. Returns its index, or -1.
int add_point(etl::handle<CanvasInterface> ci, const ValueDesc& value, const synfig::Vector& position);

bool move_point(etl::handle<CanvasInterface> ci, const ValueDesc& value, int index, const synfig::Vector& position);
bool set_point_mode(etl::handle<CanvasInterface> ci, const ValueDesc& value, int index, WaypointEase::HandleMode mode);

//! Remove a control point; a vertex with a key stays.
bool remove_point(etl::handle<CanvasInterface> ci, const ValueDesc& value, int index);

//! Move the key at \a time: it gets a vertex of its own when it has none.
bool move_key(etl::handle<CanvasInterface> ci, const ValueDesc& value, const synfig::Time& time, const synfig::Vector& position);

//! How the path passes through the key at \a time
bool set_key_mode(etl::handle<CanvasInterface> ci, const ValueDesc& value, const synfig::Time& time, WaypointEase::HandleMode mode);

}; // END of namespace MotionSpline

}; // END of namespace synfigapp

#endif
