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
	values["blend_mode"] = ValueBase(int(1)); // Multiply default for Blending node
	values["display_in_ogl"] = ValueBase(true);
	values["softrender"] = ValueBase(true);
	values["multiplicative"] = ValueBase(false);
	values["matte_layer"] = ValueBase(String());
	values["filter_pattern"] = ValueBase(String());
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
	const bool blending = effect == "blending";
	const bool visibility = effect == "visibility";
	const bool matte_blur = effect == "matte_blur";
	const bool matte_resize = effect == "matte_resize";
	const bool radial_blur = effect == "radial_zoom_blur";
	const bool port_filter = effect == "port_filter";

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
	if (effect == "blur" || glow || shadow || shade || matte_blur || matte_resize || radial_blur)
		ret.push_back(ParamDesc("radius")
			.set_local_name(matte_resize ? _("Radius (Grow / Shrink)") : _("Radius"))
			.set_description(matte_resize
				? _("Positive values expand the matte, negative values shrink it")
				: _("Size of the blur"))
			.set_is_distance()
		);
	if (glow)
		ret.push_back(ParamDesc("intensity")
			.set_local_name(_("Intensity"))
		);
	if (shadow || shade || radial_blur)
		ret.push_back(ParamDesc("displacement") // The file loader renames "offset" to "origin"
			.set_local_name(radial_blur ? _("Focal Point") : _("Offset"))
			.set_is_distance()
		);
	if (glow || shadow)
		ret.push_back(ParamDesc("use_source_color")
			.set_local_name(_("Use Source Color"))
			.set_description(_("Use the colors of the source image instead of a solid tint"))
		);
	if (shadow || effect == "tone")
		ret.push_back(ParamDesc("multiplicative")
			.set_local_name(_("Multiplicative"))
			.set_description(_("Multiply the shadow onto the underlying image instead of normal alpha-over"))
		);
	if (glow || shadow || shade || effect == "colour_card")
		ret.push_back(ParamDesc("color")
			.set_local_name(_("Color"))
		);
	if (shadow || shade || blending || effect == "opacity" || effect == "transparency" || effect == "fade" || effect == "colour_card")
		ret.push_back(ParamDesc("opacity")
			.set_local_name(_("Opacity"))
		);
	if (blending)
		ret.push_back(ParamDesc("blend_mode")
			.set_local_name(_("Blend Mode"))
			.set_description(_("How the incoming image blends over layers behind it"))
			.set_hint("enum")
			.add_enum_value(0,  "normal",     _("Normal"))
			.add_enum_value(1,  "multiply",   _("Multiply"))
			.add_enum_value(2,  "screen",     _("Screen"))
			.add_enum_value(3,  "overlay",    _("Overlay"))
			.add_enum_value(4,  "hard_light", _("Hard Light"))
			.add_enum_value(5,  "soft_light", _("Soft Light"))
			.add_enum_value(6,  "difference", _("Difference"))
			.add_enum_value(7,  "add",        _("Add"))
			.add_enum_value(8,  "subtract",   _("Subtract"))
			.add_enum_value(9,  "divide",     _("Divide"))
			.add_enum_value(10, "darken",     _("Darken"))
			.add_enum_value(11, "lighten",    _("Lighten"))
			.add_enum_value(12, "color",      _("Colour"))
			.add_enum_value(13, "hue",        _("Hue"))
			.add_enum_value(14, "saturation", _("Saturation"))
			.add_enum_value(15, "luminosity", _("Luminosity"))
			.add_enum_value(16, "erase",      _("Erase"))
			.add_enum_value(17, "invert",     _("Invert"))
			.add_enum_value(18, "replace",    _("Replace"))
		);
	if (visibility) {
		ret.push_back(ParamDesc("display_in_ogl")
			.set_local_name(_("Display in OpenGL View"))
			.set_description(_("Show upstream artwork in interactive viewport preview"))
		);
		ret.push_back(ParamDesc("softrender")
			.set_local_name(_("Soft Render"))
			.set_description(_("Include upstream artwork in final software/GPU render"))
		);
	}
	if (glow)
		ret.push_back(ParamDesc("glow_only")
			.set_local_name(_("Glow Only"))
		);
	if (shadow)
		ret.push_back(ParamDesc("shadow_only")
			.set_local_name(_("Shadow Only"))
		);
	if (port_filter)
		ret.push_back(ParamDesc("filter_pattern")
			.set_local_name(_("Name Filter"))
			.set_description(_("Keep (or exclude when Inverted) drawings whose name matches this text"))
		);
	if (effect != "colour_card" && effect != "retime" && effect != "retime_transform"
	 && effect != "loop" && effect != "loop_transform" && !visibility) {
		ret.push_back(ParamDesc("inverted")
			.set_local_name(_("Invert Matte"))
			.set_description(_("Invert the matte mask"))
		);
		if (!port_filter)
			ret.push_back(ParamDesc("matte_layer")
				.set_local_name(_("Matte"))
				.set_description(_("Optional drawing layer name used as matte when no Matte wire is connected"))
			);
	}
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
