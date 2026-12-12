/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_nodes/layer_lullaby_node_params.h
**	\brief Animated parameters of a Node Graph node (T6.2)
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

#ifndef __SYNFIG_LAYER_LULLABY_NODE_PARAMS_H
#define __SYNFIG_LAYER_LULLABY_NODE_PARAMS_H

#include <map>

#include <synfig/layer.h>

namespace synfig {

/*!	Holds the parameters of an effect, a Cutter or a Retime of a Node Graph, so they can be animated like any other layer.
**	It lives inside the Node Graph layer and draws nothing. `effect` says which parameters the node has.
*/
class Layer_LullabyNodeParams : public Layer
{
	SYNFIG_LAYER_MODULE_EXT

private:
	std::map<String, ValueBase> values;

public:
	Layer_LullabyNodeParams();

	String get_local_name() const override;
	bool set_param(const String& param, const ValueBase& value) override;
	ValueBase get_param(const String& param) const override;
	Vocab get_param_vocab() const override;

	Rect get_bounding_rect() const override;
	Rect get_full_bounding_rect(Context context) const override;
	Color get_color(Context context, const Point& pos) const override;
	Layer::Handle hit_check(Context context, const Point& point) const override;

protected:
	rendering::Task::Handle build_rendering_task_vfunc(Context context) const override;
};

} // END of namespace synfig

#endif
