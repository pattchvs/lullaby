/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_nodes/layer_lullaby_node_params.cpp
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

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "layer_lullaby_node_params.h"

#include <synfig/context.h>
#include <synfig/localization.h>

#endif

using namespace synfig;

SYNFIG_LAYER_INIT(Layer_LullabyNodeParams);
SYNFIG_LAYER_SET_NAME(Layer_LullabyNodeParams, "lullaby_node_params");
SYNFIG_LAYER_SET_LOCAL_NAME(Layer_LullabyNodeParams, N_("Node Properties"));
SYNFIG_LAYER_SET_CATEGORY(Layer_LullabyNodeParams, CATEGORY_DO_NOT_USE);
SYNFIG_LAYER_SET_VERSION(Layer_LullabyNodeParams, "1.0");

Layer_LullabyNodeParams::Layer_LullabyNodeParams()
{
	values["effect"] = ValueBase(String());
	values["enabled"] = ValueBase(true);
	values["radius"] = ValueBase(Real(0.0));
	values["intensity"] = ValueBase(Real(1.0));
	values["opacity"] = ValueBase(Real(1.0));
	values["displacement"] = ValueBase(Vector(0.0, 0.0));
	values["color"] = ValueBase(Color::black());
	values["use_source_color"] = ValueBase(false);
	values["glow_only"] = ValueBase(false);
	values["shadow_only"] = ValueBase(false);
	values["inverted"] = ValueBase(false);
	values["tolerance"] = ValueBase(Real(0.08));
	values["source_time"] = ValueBase(Time(0.0));
	values["loop_start"] = ValueBase(Time(0.0));
	values["loop_end"] = ValueBase(Time(1.0));
	values["loop_type"] = ValueBase(int(0));
	SET_INTERPOLATION_DEFAULTS();
	SET_STATIC_DEFAULTS();
}

String
Layer_LullabyNodeParams::get_local_name() const
{
	return _("Node Properties");
}

bool
Layer_LullabyNodeParams::set_param(const String& param, const ValueBase& value)
{
	std::map<String, ValueBase>::iterator it = values.find(param);
	if (it != values.end()) {
		if (it->second.get_type() != value.get_type())
			return false;
		it->second = value;
		return true;
	}
	return Layer::set_param(param, value);
}

ValueBase
Layer_LullabyNodeParams::get_param(const String& param) const
{
	std::map<String, ValueBase>::const_iterator it = values.find(param);
	if (it != values.end())
		return it->second;
	EXPORT_NAME();
	EXPORT_VERSION();
	return Layer::get_param(param);
}

Layer::Vocab
Layer_LullabyNodeParams::get_param_vocab() const
{
	const String effect = values.find("effect")->second.get(String());
	const bool glow = effect == "glow";
	const bool shadow = effect == "drop_shadow" || effect == "shadow";
	const bool shade = effect == "tone" || effect == "highlight";

	Layer::Vocab ret(Layer::get_param_vocab());
	ret.push_back(ParamDesc("effect")
		.set_local_name(_("Effect"))
		.set_static(true)
		.hidden()
	);
	ret.push_back(ParamDesc("enabled")
		.set_local_name(_("Enabled"))
		.set_description(_("When disabled, the image goes through unchanged"))
	);
	if (effect == "blur" || glow || shadow || shade)
		ret.push_back(ParamDesc("radius")
			.set_local_name(_("Radius"))
			.set_description(_("Size of the blur"))
			.set_is_distance()
		);
	if (glow)
		ret.push_back(ParamDesc("intensity")
			.set_local_name(_("Intensity"))
		);
	if (shadow || shade)
		ret.push_back(ParamDesc("displacement") // The file loader renames "offset" to "origin"
			.set_local_name(_("Offset"))
			.set_is_distance()
		);
	if (glow)
		ret.push_back(ParamDesc("use_source_color")
			.set_local_name(_("Use Source Color"))
			.set_description(_("Glow with the colors of the image"))
		);
	if (glow || shadow || shade || effect == "colour_card")
		ret.push_back(ParamDesc("color")
			.set_local_name(_("Color"))
		);
	if (shadow || shade || effect == "opacity" || effect == "transparency" || effect == "fade" || effect == "colour_card")
		ret.push_back(ParamDesc("opacity")
			.set_local_name(_("Opacity"))
		);
	if (glow)
		ret.push_back(ParamDesc("glow_only")
			.set_local_name(_("Glow Only"))
		);
	if (shadow)
		ret.push_back(ParamDesc("shadow_only")
			.set_local_name(_("Shadow Only"))
		);
	if (shade || effect == "cutter")
		ret.push_back(ParamDesc("inverted")
			.set_local_name(_("Inverted"))
			.set_description(_("Invert the matte"))
		);
	if (effect == "retime" || effect == "retime_transform")
		ret.push_back(ParamDesc("source_time")
			.set_local_name(_("Source Time"))
			.set_description(_("Frame of what comes into the node that shows now. Its keyframes are the timing curve"))
		);
	if (effect == "loop" || effect == "loop_transform") {
		ret.push_back(ParamDesc("loop_start")
			.set_local_name(_("Loop Start"))
			.set_description(_("Start time of the looped range"))
		);
		ret.push_back(ParamDesc("loop_end")
			.set_local_name(_("Loop End"))
			.set_description(_("End time of the looped range"))
		);
		ret.push_back(ParamDesc("loop_type")
			.set_local_name(_("Loop Type"))
			.set_description(_("How the range repeats"))
			.set_hint("enum")
			.add_enum_value(0, "repeat", _("Repeat"))
			.add_enum_value(1, "ping_pong", _("Ping-Pong"))
			.add_enum_value(2, "repeat_offset", _("Repeat and Offset"))
		);
	}
	if (effect == "colour_override" || effect == "color_override")
		ret.push_back(ParamDesc("tolerance")
			.set_local_name(_("Tolerance"))
			.set_description(_("How different a color can be and still be replaced"))
		);
	return ret;
}

Rect
Layer_LullabyNodeParams::get_bounding_rect() const
{
	return Rect::zero();
}

Rect
Layer_LullabyNodeParams::get_full_bounding_rect(Context context) const
{
	return context.get_full_bounding_rect();
}

Color
Layer_LullabyNodeParams::get_color(Context context, const Point& pos) const
{
	return context.get_color(pos);
}

Layer::Handle
Layer_LullabyNodeParams::hit_check(Context context, const Point& point) const
{
	return context.hit_check(point);
}

rendering::Task::Handle
Layer_LullabyNodeParams::build_rendering_task_vfunc(Context context) const
{
	return context.build_rendering_task();
}
