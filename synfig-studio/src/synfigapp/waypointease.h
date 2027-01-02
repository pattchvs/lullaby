/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/waypointease.h
**	\brief Ease presets for the waypoints of the selected layers.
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
#ifndef __SYNFIG_APP_WAYPOINTEASE_H
#define __SYNFIG_APP_WAYPOINTEASE_H

#include <synfig/handle.h>
#include <synfig/layer.h>
#include <synfig/time.h>
#include <synfig/valuenode.h>

#include <utility>
#include <vector>

namespace synfigapp {

class CanvasInterface;

//! Ease presets in batch: one temporal tension on many waypoints, one undo step.
namespace WaypointEase {

enum Preset {
	NONE,   //!< no ease: constant speed between waypoints
	FAST,   //!< short ease in and out
	MEDIUM,
	SLOW    //!< the speed drops to zero at each waypoint
};

//! Which side of each waypoint to change
enum Side {
	EASE_BOTH,
	EASE_IN,   //!< arriving at the waypoint
	EASE_OUT   //!< leaving the waypoint
};

//! The temporal tension saved in the scene for \a preset (0, 0.3, 0.6 or 1).
synfig::Real tension_of(Preset preset);

//! Set the ease of every waypoint of every animated value of \a layers whose time is in [\a from, \a to]. Returns how many waypoints changed.
int apply(etl::handle<CanvasInterface> ci, const std::vector<synfig::Layer::Handle>& layers, Preset preset, const synfig::Time& from, const synfig::Time& to, Side side = EASE_BOTH);

//! Same, with a free strength for each side (0 no ease, 1 stops at the waypoint).
int apply_strength(etl::handle<CanvasInterface> ci, const std::vector<synfig::Layer::Handle>& layers, synfig::Real ease_in, synfig::Real ease_out, const synfig::Time& from, const synfig::Time& to, Side side = EASE_BOTH);

//! Same, over the whole animation.
int apply(etl::handle<CanvasInterface> ci, const std::vector<synfig::Layer::Handle>& layers, Preset preset);

//! Read the strengths of the first waypoint of \a layers in [\a from, \a to]. Returns false, and changes nothing, when there is none.
bool first_strength(const std::vector<synfig::Layer::Handle>& layers, const synfig::Time& from, const synfig::Time& to, synfig::Real& ease_in, synfig::Real& ease_out);

/*!	Harmony's tween toggle (Ctrl+L): the segment that holds \a time, from the key at or before it to the next
**	key, holds its value in every animated value of \a layers; when all of them already hold, they move
**	again. Returns how many waypoints changed.
*/
int toggle_tween(etl::handle<CanvasInterface> ci, const std::vector<synfig::Layer::Handle>& layers, const synfig::Time& time);

//! Stop-motion keys: every waypoint in [\a from, \a to] holds its value until the next one. Returns how many changed.
int stop_motion(etl::handle<CanvasInterface> ci, const std::vector<synfig::Layer::Handle>& layers, const synfig::Time& from, const synfig::Time& to);

//! Steps On: bake the animation in [\a from, \a to] into a held value every \a step_frames frames. Returns how many waypoints were added or changed.
int steps_on(etl::handle<CanvasInterface> ci, const std::vector<synfig::Layer::Handle>& layers, int step_frames, const synfig::Time& from, const synfig::Time& to);

//! Motion keys: held waypoints in [\a from, \a to] move again, with the default interpolation. Returns how many changed.
int motion(etl::handle<CanvasInterface> ci, const std::vector<synfig::Layer::Handle>& layers, const synfig::Time& from, const synfig::Time& to);

//! How the curve passes through a waypoint
enum HandleMode {
	HANDLE_STRAIGHT, //!< linear on both sides
	HANDLE_CORNER,   //!< curved, each side aims at its own neighbour
	HANDLE_SMOOTH    //!< curved, same direction on both sides
};

//! A waypoint picked by its animated value and its time
typedef std::pair<synfig::ValueNode::Handle, synfig::Time> Key;

//! Set the handles of the waypoints \a keys, one undo step. Returns how many changed.
int set_handle_mode(etl::handle<CanvasInterface> ci, const std::vector<Key>& keys, HandleMode mode);

//! Longest ease of one side of \a key, in frames: half the way to the next waypoint on that side, 0 when there is none.
synfig::Real max_ease_frames(const Key& key, Side side, synfig::Real fps);

//! Ease of one side of \a key in frames (EASE_IN or EASE_OUT)
synfig::Real ease_frames(const Key& key, Side side, synfig::Real fps);

//! Set the ease of \a keys in frames, up to max_ease_frames() of each one, one undo step. Returns how many changed.
int set_ease_frames(etl::handle<CanvasInterface> ci, const std::vector<Key>& keys, synfig::Real frames, Side side);

}; // END of namespace WaypointEase

}; // END of namespace synfigapp

#endif
