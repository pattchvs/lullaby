/* === L U L L A B Y ======================================================= */
/*!	\file states/state_cut.h
**	\brief Eraser and Cutter tools for vector artwork
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_STUDIO_STATE_CUT_H
#define __SYNFIG_STUDIO_STATE_CUT_H

#include "smach.h"

namespace studio {

class StateEraser_Context;
class StateCutter_Context;

class StateEraser : public Smach::state<StateEraser_Context>
{
public:
	StateEraser();
	virtual void* enter_state(studio::CanvasView* machine_context) const;
};

class StateCutter : public Smach::state<StateCutter_Context>
{
public:
	StateCutter();
	virtual void* enter_state(studio::CanvasView* machine_context) const;
};

extern StateEraser state_eraser;
extern StateCutter state_cutter;

} // namespace studio

#endif
