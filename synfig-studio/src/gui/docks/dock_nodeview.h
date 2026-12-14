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

#include <vector>

#include <sigc++/signal.h>
#include <synfig/layer.h>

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

	//! Resolve currently selected Node View nodes (and group members) on \a canvas_view to their scene layers.
	static std::vector<synfig::Layer::Handle> selected_node_layers(etl::loose_handle<CanvasView> canvas_view);

	//! Emitted whenever the Node View node selection changes.
	static sigc::signal<void>& signal_node_selection_changed();
};

} // namespace studio

#endif // __SYNFIG_STUDIO_DOCK_NODEVIEW_H
