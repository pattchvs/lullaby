/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_nodes/master_controller.h
**	\brief Native Master Controller engine (Slider, Grid 2D, Multi-Point Blend,
**	       Slider Timeline, Function Set Value, Train Nearest & Filter Attributes).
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

#ifndef __SYNFIG_LULLABY_MASTER_CONTROLLER_H
#define __SYNFIG_LULLABY_MASTER_CONTROLLER_H

#include <map>
#include <vector>

#include <synfig/real.h>
#include <synfig/string.h>
#include <synfig/vector.h>

namespace synfig {

enum MasterControllerWidgetType
{
	MC_WIDGET_SLIDER   = 0,
	MC_WIDGET_POINT2D  = 1,
	MC_WIDGET_CHECKBOX = 2,
	MC_WIDGET_LINE2D   = 3
};

enum MasterControllerInterpMode
{
	MC_INTERP_SLIDER     = 0,
	MC_INTERP_GRID2D     = 1,
	MC_INTERP_MULTIPOINT = 2,
	MC_INTERP_TIMELINE   = 3,
	MC_INTERP_SET_VALUE  = 4
};

struct MasterControllerDelta
{
	Real dx;
	Real dy;
	Real angle_deg;
	Real dsx;
	Real dsy;
	Real dopacity;

	MasterControllerDelta()
		: dx(0.0), dy(0.0), angle_deg(0.0), dsx(0.0), dsy(0.0), dopacity(0.0) {}

	bool is_zero(Real eps = Real(1e-6)) const;
	MasterControllerDelta scaled(Real w) const;
	void add_weighted(const MasterControllerDelta& other, Real w);
};

struct MasterControllerPose
{
	Point pos;
	std::map<String, MasterControllerDelta> targets; //!< target key (relative node name or path) -> delta
};

struct MasterControllerConfig
{
	int widget_type;
	int interp_mode;
	Real value_x;
	Real value_y;
	bool checked;
	bool additive;
	bool setup_mode;
	bool invert;
	bool horizontal;
	int grid_cols;
	int grid_rows;
	Vector grid_center;
	Vector cell_size;
	bool show_grid_lines;
	bool interpolate_grid;
	Real min_x;
	Real max_x;
	Real min_y;
	Real max_y;
	Real timeline_start;
	Real timeline_end;
	Real weight;
	String target_paths;
	String target_attribute;
	String pose_bank;

	MasterControllerConfig()
		: widget_type(MC_WIDGET_SLIDER)
		, interp_mode(MC_INTERP_SLIDER)
		, value_x(0.0), value_y(0.0)
		, checked(false)
		, additive(true)
		, setup_mode(false)
		, invert(false)
		, horizontal(true)
		, grid_cols(3), grid_rows(3)
		, grid_center(0.0, 0.0)
		, cell_size(1.0, 1.0)
		, show_grid_lines(true)
		, interpolate_grid(true)
		, min_x(-1.0), max_x(1.0)
		, min_y(-1.0), max_y(1.0)
		, timeline_start(0.0), timeline_end(24.0)
		, weight(1.0)
	{}
};

//! Parse serialized pose bank string ("px,py@target:dx,dy,ang,dsx,dsy,dopa;...|...").
std::vector<MasterControllerPose> mc_parse_pose_bank(const String& spec);

//! Serialize pose bank back to deterministic classic-locale string.
String mc_serialize_pose_bank(const std::vector<MasterControllerPose>& poses);

//! Evaluate a Master Controller and return target_key -> MasterControllerDelta.
std::map<String, MasterControllerDelta> mc_evaluate(const MasterControllerConfig& cfg);

//! Apply/train a pose at \a pos: either update nearest pose (train_nearest) or append new pose (auto_create).
void mc_train_pose(
	std::vector<MasterControllerPose>& poses,
	const Point& pos,
	const std::map<String, MasterControllerDelta>& snapshot,
	bool auto_create_position,
	bool train_nearest,
	Real nearest_threshold = Real(1e9));

//! Filter Attributes: remove target entries whose delta never varies across poses in \a poses.
void mc_filter_unchanged_targets(std::vector<MasterControllerPose>& poses, Real eps = Real(1e-5));

//! Resolve whether a controller target key matches a node (supports relative group paths like "./Mouth" or "Mouth").
bool mc_target_matches_node(
	const String& target_key,
	const String& mc_group,
	const String& node_id,
	const String& node_name,
	const String& node_group);

} // namespace synfig

#endif
