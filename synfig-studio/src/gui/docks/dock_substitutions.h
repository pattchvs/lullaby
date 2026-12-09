/* === L U L L A B Y ======================================================= */
/*!	\file dock_substitutions.h
**	\brief Panel with the drawings of the selected piece
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_STUDIO_DOCK_SUBSTITUTIONS_H
#define __SYNFIG_STUDIO_DOCK_SUBSTITUTIONS_H

#include <gui/docks/dock_canvasspecific.h>

namespace studio {

class Dock_Substitutions : public Dock_CanvasSpecific
{
protected:
	void init_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view) override;
	void changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view) override;

public:
	Dock_Substitutions();

	//! Setting: swapping to the drawing of the previous frame still starts a new exposure.
	static bool get_create_key();
	//! Show the next (1) or previous (-1) drawing of the selected pieces at the current frame.
	static void step_selected(CanvasView& canvas_view, int step);
	//! New or duplicated drawing at the current frame of the selected pieces.
	static void new_drawing_selected(CanvasView& canvas_view, bool duplicate);
	//! Go to the previous or next exposure of the selected pieces.
	static void seek_exposure(CanvasView& canvas_view, int step);
};

} // namespace studio

#endif
