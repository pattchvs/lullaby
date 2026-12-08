/* === S Y N F I G ========================================================= */
/*!	\file states/state_deformer.h
**	\brief Tool to create curve deformers over Node View drawings
**
**	\legal
**	Copyright (c) 2026 Lullaby contributors
**
**	This file is part of Synfig.
**
**	Synfig is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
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

#ifndef __SYNFIG_STUDIO_STATE_DEFORMER_H
#define __SYNFIG_STUDIO_STATE_DEFORMER_H

#include "smach.h"

namespace studio {

class StateDeformer_Context;

class StateDeformer : public Smach::state<StateDeformer_Context>
{
public:
	StateDeformer();
	virtual void* enter_state(studio::CanvasView* machine_context) const;
};

extern StateDeformer state_deformer;

} // namespace studio

#endif
