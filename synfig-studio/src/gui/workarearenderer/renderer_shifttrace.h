/* === L U L L A B Y ======================================================= */
/*!	\file renderer_shifttrace.h
**	\brief Interactive WorkArea overlay renderer for Shift & Trace handles.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**
**	This file is part of Lullaby (derived from Synfig Studio).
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

#ifndef __SYNFIG_RENDERER_SHIFTTRACE_H
#define __SYNFIG_RENDERER_SHIFTTRACE_H

#include <synfig/angle.h>
#include <synfig/vector.h>

#include "workarearenderer.h"

namespace studio {

class Renderer_ShiftTrace : public studio::WorkAreaRenderer
{
private:
	enum DragKind {
		DRAG_NONE = 0,
		DRAG_MOVE,
		DRAG_ROTATE,
		DRAG_PIVOT
	};

	DragKind drag_kind_;
	int drag_frame_;
	synfig::Point drag_start_comp_;
	synfig::Vector start_offset_;
	synfig::Angle start_angle_;
	double start_pointer_rad_;
	synfig::Point start_pivot_;
	bool hover_rotate_;
	bool hover_center_;

	void compute_handle_screen_positions(
		const synfig::Point& pivot_comp,
		const synfig::Vector& offset_comp,
		const synfig::Angle& angle,
		synfig::Point& out_center_scr,
		synfig::Point& out_rot_scr ) const;

public:
	Renderer_ShiftTrace();
	virtual ~Renderer_ShiftTrace();

	virtual void render_vfunc(
		const Glib::RefPtr<Gdk::Window>& drawable,
		const Gdk::Rectangle& expose_area );

	virtual bool event_vfunc(GdkEvent* event);

protected:
	virtual bool get_enabled_vfunc() const;
};

} // namespace studio

#endif // __SYNFIG_RENDERER_SHIFTTRACE_H
