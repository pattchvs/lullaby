/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/waypointease.cpp
**	\brief Ease presets for the waypoints of the selected layers.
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

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "waypointease.h"

#include <cmath>

#include <synfig/valuenodes/valuenode_animated.h>

#include "action.h"
#include "action_system.h"
#include "canvasinterface.h"
#include "instance.h"
#include "layerkeys.h"
#include "localization.h"

#endif

using namespace synfig;
using namespace synfigapp;

Real
WaypointEase::tension_of(Preset preset)
{
	switch (preset) {
	case FAST:   return 0.3;
	case MEDIUM: return 0.6;
	case SLOW:   return 1.0;
	default:     return 0.0;
	}
}

int
WaypointEase::apply(etl::handle<CanvasInterface> ci, const std::vector<Layer::Handle>& layers, Preset preset, const Time& from, const Time& to)
{
	if (!ci)
		return 0;
	const Real tension = tension_of(preset);
	Action::PassiveGrouper group(ci->get_instance().get(), _("Set Ease"));
	int changed = 0;
	for (const Layer::Handle& layer : layers) {
		if (!layer)
			continue;
		for (const ValueDesc& value_desc : LayerKeys::animated_values(layer)) {
			ValueNode_Animated::Handle node = ValueNode_Animated::Handle::cast_dynamic(value_desc.get_value_node());
			for (Waypoint waypoint : node->waypoint_list()) {
				const Time& t = waypoint.get_time();
				if ((t < from && !t.is_equal(from)) || (t > to && !t.is_equal(to)))
					continue;
				if (std::fabs(waypoint.get_temporal_tension() - tension) < 1e-9)
					continue;
				waypoint.set_temporal_tension(tension);
				Action::Handle action = Action::create("WaypointSet");
				action->set_param("canvas", ci->get_canvas());
				action->set_param("canvas_interface", ci);
				action->set_param("value_node", ValueNode::Handle(node));
				action->set_param("waypoint", waypoint);
				if (!action->is_ready() || !ci->get_instance()->perform_action(action)) {
					group.cancel();
					return 0;
				}
				++changed;
			}
		}
	}
	if (!changed)
		group.cancel();
	return changed;
}

int
WaypointEase::apply(etl::handle<CanvasInterface> ci, const std::vector<Layer::Handle>& layers, Preset preset)
{
	return apply(ci, layers, preset, Time::begin(), Time::end());
}
