/* === L U L L A B Y ======================================================= */
/*!	\file states/state_pivot.h
**	\brief Pivot tool for layers, Pegs and drawings
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_STUDIO_STATE_PIVOT_H
#define __SYNFIG_STUDIO_STATE_PIVOT_H

#include "smach.h"

namespace studio {

class StatePivot_Context;

class StatePivot : public Smach::state<StatePivot_Context>
{
public:
	StatePivot();
	virtual void* enter_state(studio::CanvasView* machine_context) const;
};

extern StatePivot state_pivot;

} // namespace studio

#endif
