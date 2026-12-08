/* === S Y N F I G ========================================================= */
/*!	\file smoothscroll.h
**	\brief Same two-finger scroll speed on every system
**
**	\legal
**	Copyright (c) 2026 Lullaby contributors
**
**	This file is part of Lullaby, based on Synfig.
**
**	Synfig is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 2 of the License, or
**	(at your option) any later version.
**
**	Synfig is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with Synfig.  If not, see <https://www.gnu.org/licenses/>.
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_STUDIO_SMOOTHSCROLL_H
#define __SYNFIG_STUDIO_SMOOTHSCROLL_H

namespace studio {

// The delta of GDK_SCROLL_SMOOTH is in pixels on macOS and in wheel steps on the other systems.

//! Distance to scroll, in pixels.
inline double smooth_scroll_pixels(double delta, double pixels_per_step)
{
#ifdef __APPLE__
	(void)pixels_per_step;
	return delta;
#else
	return delta * pixels_per_step;
#endif
}

//! Number of wheel steps, for zoom.
inline double smooth_scroll_steps(double delta)
{
#ifdef __APPLE__
	return delta / 15.0;
#else
	return delta;
#endif
}

} // namespace studio

#endif
