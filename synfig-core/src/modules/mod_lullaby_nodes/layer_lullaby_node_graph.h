/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_nodes/layer_lullaby_node_graph.h
**	\brief Layer_LullabyNodeGraph: Harmony-style compositing node graph layer for Cobra.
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

#ifndef __SYNFIG_LAYER_LULLABY_NODE_GRAPH_H
#define __SYNFIG_LAYER_LULLABY_NODE_GRAPH_H

#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/lullaby_node_graph.h>

namespace synfig {

class Layer_LullabyNodeGraph : public Layer_PasteCanvas
{
	SYNFIG_LAYER_MODULE_EXT

private:
	ValueBase param_graph_xml;
	ValueBase param_active_display;
	ValueBase param_preview_resolution;
	ValueBase param_composite_cache;
	ValueBase param_preview_mode;
	ValueBase param_progressive_preview;
	ValueBase param_profile_enabled;

	mutable String cached_graph_xml_;
	mutable LullabyNodeGraph cached_graph_;
	mutable String last_perf_report_;

	const LullabyNodeGraph& get_parsed_graph() const;

public:
	Layer_LullabyNodeGraph();
	virtual ~Layer_LullabyNodeGraph();

	virtual String get_local_name() const override;

	virtual bool set_param(const String& param, const ValueBase& value) override;
	virtual ValueBase get_param(const String& param) const override;
	virtual Vocab get_param_vocab() const override;

	virtual Rect get_full_bounding_rect(Context context) const override;

	//! Gives the drawing seen at a point, in the order and with the cuts of the graph.
	virtual Layer::Handle hit_check(Context context, const Point& point) const override;

	//! Clear process-wide Composite preview cache (used by Preview Manager / cache flush).
	static void clear_composite_preview_cache();

protected:
	virtual rendering::Task::Handle build_rendering_task_vfunc(Context context) const override;
};

} // END of namespace synfig

#endif
