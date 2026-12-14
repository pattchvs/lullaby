/* === L U L L A B Y ======================================================= */
/*!	\file gui/transform_prefs.h
**	\brief Shared preferences for Transform, Nudge, Selection, BBox and Paste (T8.3).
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

#ifndef __SYNFIG_STUDIO_TRANSFORM_PREFS_H
#define __SYNFIG_STUDIO_TRANSFORM_PREFS_H

#include <algorithm>
#include <cmath>

#include <synfig/real.h>
#include <synfig/string.h>
#include <synfigapp/main.h>

namespace studio {

namespace TransformPrefs {

enum ToolMode {
	MODE_TRANSFORM = 0,
	MODE_TRANSLATE = 1,
	MODE_ROTATE = 2,
	MODE_SCALE = 3,
	MODE_SKEW = 4,
	MODE_MAINTAIN_SIZE = 5
};

enum BBoxStyle {
	BBOX_SOLID = 0,
	BBOX_DASHED = 1,
	BBOX_CORNERS = 2,
	BBOX_OFF = 3
};

enum SelectDragStyle {
	SELECT_MARQUEE = 0,
	SELECT_LASSO = 1
};

enum SelectLayerScope {
	SCOPE_SELECTED = 0,
	SCOPE_ALL_VISIBLE = 1,
	SCOPE_SYNCED = 2
};

enum PasteBehaviour {
	PASTE_NORMAL = 0,
	PASTE_CENTER_IF_OUTSIDE = 1,
	PASTE_ALWAYS_CENTER = 2
};

inline synfig::Real get_nudge_factor()
{
	const double v = synfigapp::Main::settings().get_value("transform.nudge_factor", 1.0);
	return std::isfinite(v) ? std::max(0.1, std::min(100.0, v)) : 1.0;
}

inline void set_nudge_factor(synfig::Real factor)
{
	const double clamped = std::max(0.1, std::min(100.0, double(factor)));
	synfigapp::Main::settings().set_value("transform.nudge_factor", clamped);
}

inline synfig::Real get_z_nudge_step()
{
	const double v = synfigapp::Main::settings().get_value("transform.z_nudge_step", 0.1);
	return std::isfinite(v) ? std::max(0.01, std::min(10.0, v)) : 0.1;
}

inline void set_z_nudge_step(synfig::Real step)
{
	const double clamped = std::max(0.01, std::min(10.0, double(step)));
	synfigapp::Main::settings().set_value("transform.z_nudge_step", clamped);
}

inline bool get_rotation_lever()
{
	return synfigapp::Main::settings().get_value("transform.rotation_lever", false);
}

inline void set_rotation_lever(bool enabled)
{
	synfigapp::Main::settings().set_value("transform.rotation_lever", enabled);
}

inline ToolMode get_tool_mode()
{
	const int v = synfigapp::Main::settings().get_value("transform.tool_mode", 0);
	if (v >= MODE_TRANSFORM && v <= MODE_MAINTAIN_SIZE)
		return static_cast<ToolMode>(v);
	return MODE_TRANSFORM;
}

inline void set_tool_mode(ToolMode mode)
{
	synfigapp::Main::settings().set_value("transform.tool_mode", int(mode));
}

inline bool get_alt_arrows_nudge_z()
{
	const ToolMode m = get_tool_mode();
	if (m == MODE_TRANSLATE || m == MODE_MAINTAIN_SIZE)
		return true;
	return synfigapp::Main::settings().get_value("transform.alt_arrows_nudge_z", false);
}

inline void set_alt_arrows_nudge_z(bool enabled)
{
	synfigapp::Main::settings().set_value("transform.alt_arrows_nudge_z", enabled);
}

inline bool get_peg_selection_mode()
{
	return synfigapp::Main::settings().get_value("transform.peg_selection_mode", false);
}

inline void set_peg_selection_mode(bool enabled)
{
	synfigapp::Main::settings().set_value("transform.peg_selection_mode", enabled);
}

inline SelectDragStyle get_select_drag_style()
{
	return synfigapp::Main::settings().get_value("transform.select_drag_style", 0) == 1
		? SELECT_LASSO
		: SELECT_MARQUEE;
}

inline void set_select_drag_style(SelectDragStyle style)
{
	synfigapp::Main::settings().set_value("transform.select_drag_style", int(style));
}

inline bool get_easy_drag()
{
	return synfigapp::Main::settings().get_value("transform.easy_drag", false);
}

inline void set_easy_drag(bool enabled)
{
	synfigapp::Main::settings().set_value("transform.easy_drag", enabled);
}

inline bool get_mixed_manipulation()
{
	return synfigapp::Main::settings().get_value("transform.mixed_manipulation", true);
}

inline void set_mixed_manipulation(bool enabled)
{
	synfigapp::Main::settings().set_value("transform.mixed_manipulation", enabled);
}

inline bool get_control_selection_mode()
{
	return synfigapp::Main::settings().get_value("transform.control_selection_mode", false);
}

inline void set_control_selection_mode(bool enabled)
{
	synfigapp::Main::settings().set_value("transform.control_selection_mode", enabled);
}

inline SelectLayerScope get_select_layer_scope()
{
	const int v = synfigapp::Main::settings().get_value("transform.select_layer_scope", 0);
	if (v >= SCOPE_SELECTED && v <= SCOPE_SYNCED)
		return static_cast<SelectLayerScope>(v);
	return SCOPE_SELECTED;
}

inline void set_select_layer_scope(SelectLayerScope scope)
{
	synfigapp::Main::settings().set_value("transform.select_layer_scope", int(scope));
}

inline BBoxStyle get_bbox_style()
{
	const int v = synfigapp::Main::settings().get_value("transform.bbox_style", 0);
	if (v >= BBOX_SOLID && v <= BBOX_OFF)
		return static_cast<BBoxStyle>(v);
	return BBOX_SOLID;
}

inline void set_bbox_style(BBoxStyle style)
{
	synfigapp::Main::settings().set_value("transform.bbox_style", int(style));
}

inline PasteBehaviour get_paste_behaviour()
{
	const int v = synfigapp::Main::settings().get_value("edit.paste_behaviour", 0);
	if (v >= PASTE_NORMAL && v <= PASTE_ALWAYS_CENTER)
		return static_cast<PasteBehaviour>(v);
	return PASTE_NORMAL;
}

inline void set_paste_behaviour(PasteBehaviour behaviour)
{
	synfigapp::Main::settings().set_value("edit.paste_behaviour", int(behaviour));
}

} // namespace TransformPrefs

} // namespace studio

#endif
