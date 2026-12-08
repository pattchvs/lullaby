/* === L U L L A B Y ======================================================= */
/*!	\file docks/dock_valuegraph.h
**	\brief Interactive ValueNode Graph dock panel for riggers (T2.6).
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

#ifndef __SYNFIG_STUDIO_DOCK_VALUEGRAPH_H
#define __SYNFIG_STUDIO_DOCK_VALUEGRAPH_H

#include <gui/docks/dock_canvasspecific.h>

namespace studio {

class ValueGraphPanelWidget;

/*!	\class Dock_ValueGraph
**	\brief Dockable ValueNode graph panel displaying converters, exported
**	       values, and layer parameter links as interactive nodes and wires.
*/
class Dock_ValueGraph : public Dock_CanvasSpecific
{
protected:
	void init_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view) override;
	void changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view) override;

public:
	Dock_ValueGraph();
	~Dock_ValueGraph() override;
};

} // namespace studio

#endif // __SYNFIG_STUDIO_DOCK_VALUEGRAPH_H
