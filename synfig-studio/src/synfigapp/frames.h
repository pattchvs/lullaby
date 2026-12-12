/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/frames.h
**	\brief Insert and remove frames in every layer of a scene.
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

#ifndef __SYNFIG_APP_FRAMES_H
#define __SYNFIG_APP_FRAMES_H

#include <synfig/handle.h>
#include <synfig/time.h>

namespace synfigapp {

class CanvasInterface;

/*!	Frame editing over the whole scene, like Harmony's Add Frames and
**	Remove Frames: every waypoint, activepoint, Xsheet exposure and keyframe
**	of the canvas (inside groups too) moves, and the scene gets longer or
**	shorter. Sounds that start at the edited frame or later move too, to stay
**	in sync. Each call is a single undo step.
*/
namespace Frames {

//! Insert \a count blank frames before \a frame: what was at \a frame and later moves right.
bool insert(etl::handle<CanvasInterface> canvas_interface, int frame, int count);

//! Remove \a count frames starting at \a frame: their timepoints and keyframes go away and what was later moves left.
bool remove(etl::handle<CanvasInterface> canvas_interface, int frame, int count);

}; // END of namespace Frames

}; // END of namespace synfigapp

#endif
