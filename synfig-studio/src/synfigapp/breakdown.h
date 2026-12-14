/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/breakdown.h
**	\brief Live Breakdown Assistant engine: pose blending, overshoot, selection modes (T8.3).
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

#ifndef __SYNFIG_APP_BREAKDOWN_H
#define __SYNFIG_APP_BREAKDOWN_H

#include <vector>

#include <synfig/layer.h>
#include <synfig/string.h>
#include <synfig/time.h>
#include <synfig/value.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/waypoint.h>

#include <synfigapp/canvasinterface.h>

namespace synfigapp {

enum BreakdownSelectionMode {
	BREAKDOWN_AUTO = 0,
	BREAKDOWN_TIMELINE = 1,
	BREAKDOWN_NODE = 2
};

struct BreakdownResult {
	int updated_params = 0;
	int affected_layers = 0;
	synfig::String message;
};

/*!	Blends animated parameters between the previous and next keyframes around a target time.
**	Supports overshoot percentages (e.g. -125% to +125%) and Timeline / Node / Auto selection modes. */
class Breakdown
{
public:
	//! Blend two values by \a percent (0 = prev, 100 = next, <0 = anticipation, >100 = overshoot).
	static bool blend_value(
		const synfig::ValueBase& prev,
		const synfig::ValueBase& next,
		double percent,
		synfig::ValueBase& out );

	//! Find the closest waypoints strictly before and strictly after \a time.
	static bool bracketing_waypoints(
		const synfig::ValueNode_Animated::Handle& node,
		const synfig::Time& time,
		synfig::Waypoint* out_prev = nullptr,
		synfig::Waypoint* out_next = nullptr );

	//! Resolve target layers according to \a mode (Auto, Timeline, or Node).
	static std::vector<synfig::Layer::Handle> resolve_layers(
		etl::handle<CanvasInterface> ci,
		BreakdownSelectionMode mode,
		const std::vector<synfig::Layer::Handle>& node_layers = {} );

	//! Count how many animated parameters on \a layers have bracketing keyframes around \a time.
	static int count_ready_params(
		const std::vector<synfig::Layer::Handle>& layers,
		const synfig::Time& time );

	//! Apply a breakdown pose at \a time for \a percent across all ready animated parameters in one undo step.
	static BreakdownResult apply(
		etl::handle<CanvasInterface> ci,
		const std::vector<synfig::Layer::Handle>& layers,
		const synfig::Time& time,
		double percent,
		const synfig::String& action_label = synfig::String() );
};

} // namespace synfigapp

#endif
