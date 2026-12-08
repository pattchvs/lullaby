/* === L U L L A B Y ======================================================= */
/*!	\file docks/dock_nodeview.h
**	\brief Interactive Harmony-style Node View dock panel (T4.3).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_STUDIO_DOCK_NODEVIEW_H
#define __SYNFIG_STUDIO_DOCK_NODEVIEW_H

#include <gui/docks/dock_canvasspecific.h>

namespace studio {

class NodeViewPanelWidget;

/*!	\class Dock_NodeView
**	\brief Dockable Harmony-style Node View editor for rigging and compositing.
*/
class Dock_NodeView : public Dock_CanvasSpecific
{
protected:
	void init_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view) override;
	void changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view) override;

public:
	Dock_NodeView();
	~Dock_NodeView() override;
};

} // namespace studio

#endif // __SYNFIG_STUDIO_DOCK_NODEVIEW_H
