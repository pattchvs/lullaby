/* === L U L L A B Y ======================================================= */
/*!	\file docks/dock_timeline.h
**	\brief Timeline panel: layers, exposures and keyframes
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

#ifndef __SYNFIG_STUDIO_DOCK_TIMELINE_H
#define __SYNFIG_STUDIO_DOCK_TIMELINE_H

#include <gui/docks/dock_canvasspecific.h>

namespace studio {

/*!	\class Dock_Timeline
**	\brief Layers as rows and frames as columns, with the exposures of each drawing layer.
*/
class Dock_Timeline : public Dock_CanvasSpecific
{
protected:
	void init_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view) override;
	void changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view) override;

public:
	Dock_Timeline();
	~Dock_Timeline() override;
};

} // namespace studio

#endif
