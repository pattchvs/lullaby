/* === L U L L A B Y ======================================================= */
/*!	\file synfig/rendering/wgpu/task/taskwgpu.h
**	\brief TaskWGPU Mode Header
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**
**	This file is part of Lullaby (derived from Synfig Studio).
**
**	Lullaby is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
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

#ifndef __SYNFIG_RENDERING_TASKWGPU_H
#define __SYNFIG_RENDERING_TASKWGPU_H

#include "../../task.h"
#include "../surfacewgpu.h"
#include "../wgpucontext.h"

namespace synfig
{
namespace rendering
{

class TaskWGPU: public Mode
{
public:
	typedef SurfaceWGPU TargetSurface;
	typedef Task::LockReadGeneric<TargetSurface> LockRead;
	typedef Task::LockWriteGeneric<TargetSurface> LockWrite;

	SYNFIG_EXPORT static ModeToken mode_token;

	virtual Surface::Token::Handle get_mode_target_token() const
		{ return TargetSurface::token.handle(); }
	virtual bool get_mode_allow_multithreading() const
		{ return false; }
	virtual bool get_mode_allow_source_as_target() const
		{ return true; }
	virtual bool get_mode_allow_simultaneous_write() const
		{ return false; }
};

} /* end namespace rendering */
} /* end namespace synfig */

#endif /* __SYNFIG_RENDERING_TASKWGPU_H */
