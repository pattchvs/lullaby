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
	// T6.6 Effects Library parameters
	values["radius_y"] = ValueBase(Real(-1.0));
	values["blur_type"] = ValueBase(int(0));
	values["blur_direction"] = ValueBase(int(0));
	values["blur_angle"] = ValueBase(Real(0.0));
	values["falloff"] = ValueBase(Real(0.5));
	values["use_matte_color"] = ValueBase(false);
	values["noise_type"] = ValueBase(int(0));
	values["amount"] = ValueBase(Real(0.15));
	values["frequency"] = ValueBase(Real(2.0));
	values["seed"] = ValueBase(int(1));
	values["evolution"] = ValueBase(Real(0.0));
	values["complexity"] = ValueBase(int(3));
	values["gain"] = ValueBase(Real(0.5));
	values["sub_scaling"] = ValueBase(Real(2.0));
	values["random_per_frame"] = ValueBase(false);
	values["smooth"] = ValueBase(Real(0.0));
	values["threshold"] = ValueBase(Real(0.6));
	values["greyscale_output"] = ValueBase(false);
	values["override_mode"] = ValueBase(int(0));
	values["fade"] = ValueBase(Real(1.0));
	values["scale_r"] = ValueBase(Real(1.0));
	values["scale_g"] = ValueBase(Real(1.0));
	values["scale_b"] = ValueBase(Real(1.0));
	values["scale_a"] = ValueBase(Real(1.0));
	values["offset_r"] = ValueBase(Real(0.0));
	values["offset_g"] = ValueBase(Real(0.0));
	values["offset_b"] = ValueBase(Real(0.0));
	values["offset_a"] = ValueBase(Real(0.0));
	values["brightness"] = ValueBase(Real(0.0));
	values["contrast"] = ValueBase(Real(0.0));
	values["mid_point"] = ValueBase(Real(0.5));
	values["gamma_rgb"] = ValueBase(Real(1.0));
	values["gamma_r"] = ValueBase(Real(1.0));
	values["gamma_g"] = ValueBase(Real(1.0));
	values["gamma_b"] = ValueBase(Real(1.0));
	values["gamma_a"] = ValueBase(Real(1.0));
	values["in_black"] = ValueBase(Real(0.0));
	values["in_white"] = ValueBase(Real(1.0));
	values["out_black"] = ValueBase(Real(0.0));
	values["out_white"] = ValueBase(Real(1.0));
	values["hue"] = ValueBase(Real(0.0));
	values["saturation"] = ValueBase(Real(0.0));
	values["lightness"] = ValueBase(Real(0.0));
	values["colorize"] = ValueBase(false);
	values["trail_frames"] = ValueBase(Real(3.0));
	values["duration"] = ValueBase(Real(1.0));
	values["samples"] = ValueBase(int(5));
	values["mirror_edges"] = ValueBase(false);
	values["preroll"] = ValueBase(true);
	values["color_b"] = ValueBase(Color::white());
	values["displacement_b"] = ValueBase(Vector(2.0, 0.0));
	values["gradient_type"] = ValueBase(int(0));
	values["grid_size"] = ValueBase(Real(0.5));
	values["line_width"] = ValueBase(Real(0.02));
	values["subdivisions"] = ValueBase(int(1));
	values["mix"] = ValueBase(Real(0.5));
	values["fade_mode"] = ValueBase(int(0));
	values["feather_inner"] = ValueBase(Real(0.0));
	values["feather_outer"] = ValueBase(Real(0.15));
	values["matte_contour"] = ValueBase(String());
	values["matte_keyframes"] = ValueBase(String());
	values["elevation"] = ValueBase(Real(0.5));
	// T6.7 Transform Nodes parameters
	values["z_offset"] = ValueBase(Real(0.0));
	values["angle_deg"] = ValueBase(Real(0.0));
	values["scale_x"] = ValueBase(Real(1.0));
	values["scale_y"] = ValueBase(Real(1.0));
	values["skew"] = ValueBase(Real(0.0));
	values["pivot"] = ValueBase(Vector(0.0, 0.0));
	values["hold_time"] = ValueBase(Real(1.0));
	values["interpolate"] = ValueBase(true);
	values["move_amplitude"] = ValueBase(Real(0.25));
	values["apply_x"] = ValueBase(true);
	values["apply_y"] = ValueBase(true);
	values["apply_z"] = ValueBase(false);
	values["rotation_amplitude"] = ValueBase(Real(5.0));
	values["octaves"] = ValueBase(int(3));
	values["multiplier"] = ValueBase(Real(1.0));
	values["steps"] = ValueBase(int(1));
	values["amp_pos_x"] = ValueBase(Real(0.25));
	values["amp_pos_y"] = ValueBase(Real(0.25));
	values["amp_pos_z"] = ValueBase(Real(0.0));
	values["amp_rot_x"] = ValueBase(Real(0.0));
	values["amp_rot_y"] = ValueBase(Real(0.0));
	values["amp_rot_z"] = ValueBase(Real(5.0));
	values["pt_tl"] = ValueBase(Vector(-2.0,  2.0));
	values["pt_tr"] = ValueBase(Vector( 2.0,  2.0));
	values["pt_bl"] = ValueBase(Vector(-2.0, -2.0));
	values["pt_br"] = ValueBase(Vector( 2.0, -2.0));
	values["quad_separate"] = ValueBase(false);
	values["auto_range"] = ValueBase(false);
	values["weight"] = ValueBase(Real(1.0));
	values["active_port"] = ValueBase(int(0));
	values["pass_translate"] = ValueBase(true);
	values["pass_rotate"] = ValueBase(true);
	values["pass_scale"] = ValueBase(true);
	values["pass_skew"] = ValueBase(true);
	values["limit_pos"] = ValueBase(false);
	values["min_tx"] = ValueBase(Real(-10.0));
	values["max_tx"] = ValueBase(Real(10.0));
	values["min_ty"] = ValueBase(Real(-10.0));
	values["max_ty"] = ValueBase(Real(10.0));
	values["limit_angle"] = ValueBase(false);
	values["min_angle"] = ValueBase(Real(-180.0));
	values["max_angle"] = ValueBase(Real(180.0));
	values["limit_scale"] = ValueBase(false);
	values["min_scale"] = ValueBase(Real(0.1));
	values["max_scale"] = ValueBase(Real(10.0));
	values["ignore_parent_scale"] = ValueBase(false);
	values["ignore_parent_rotation"] = ValueBase(false);
	values["ignore_parent_skew"] = ValueBase(false);
	values["stiffness"] = ValueBase(Real(18.0));
	values["damping"] = ValueBase(Real(0.35));
	values["gravity"] = ValueBase(Real(0.0));
	values["spring_length"] = ValueBase(Real(1.0));
	values["lookback_frames"] = ValueBase(int(48));
	// T6.8 Complete Deformers parameters
	values["kinematic_mode"] = ValueBase(int(0)); // 0=Curve Parameter t, 1=Free Point
	values["curve_t"] = ValueBase(Real(1.0));
	values["follow_angle"] = ValueBase(true);
	values["follow_scale"] = ValueBase(false);
	values["rest_offset"] = ValueBase(Vector(0.0, 0.0));
	values["rest_angle"] = ValueBase(Real(0.0));
	values["rest_length"] = ValueBase(Real(1.0));
	values["rest_radius"] = ValueBase(Real(0.5));
	values["bone_length"] = ValueBase(Real(1.0));
	values["bone_radius"] = ValueBase(Real(0.5));
	values["bias"] = ValueBase(Real(0.5));
	values["glue_mode"] = ValueBase(int(0));
	values["glue_tension"] = ValueBase(Real(0.5));
	values["influence_mode"] = ValueBase(int(0));
	values["influence_radius"] = ValueBase(Real(1.5));
	values["influence_fade"] = ValueBase(Real(0.5));
	values["game_bone"] = ValueBase(false);
	// T8.15 IK & Skeleton parameters
	values["local_skew"] = ValueBase(Real(0.0));
	values["chain_to_parent"] = ValueBase(true);
	values["rest_pose_mode"] = ValueBase(false);
	values["apply_constraints"] = ValueBase(true);
	values["constraint_weight"] = ValueBase(Real(1.0));
	values["nailed"] = ValueBase(false);
	values["nail_pos"] = ValueBase(Vector(0.0, 0.0));
	values["lock_rotation"] = ValueBase(false);
	values["nail_angle"] = ValueBase(Real(0.0));
	values["skeleton_layer"] = ValueBase(String(""));
	values["bindings"] = ValueBase(String(""));
	values["active_bone"] = ValueBase(String(""));
	// T6.9 Master Controller parameters
	values["widget_type"] = ValueBase(int(0));        // 0=Slider, 1=2D Point, 2=Checkbox, 3=2D Line
	values["interp_mode"] = ValueBase(int(0));        // 0=Slider, 1=Grid2D, 2=MultiPoint, 3=Timeline, 4=SetValue
	values["value_x"] = ValueBase(Real(0.0));
	values["value_y"] = ValueBase(Real(0.0));
	values["checked"] = ValueBase(false);
	values["additive"] = ValueBase(true);
	values["setup_mode"] = ValueBase(false);
	values["invert"] = ValueBase(false);
	values["horizontal"] = ValueBase(true);
	values["grid_cols"] = ValueBase(int(3));
	values["grid_rows"] = ValueBase(int(3));
	values["grid_center"] = ValueBase(Vector(0.0, 0.0));
	values["cell_size"] = ValueBase(Vector(1.0, 1.0));
	values["show_grid_lines"] = ValueBase(true);
	values["interpolate_grid"] = ValueBase(true);
	values["min_x"] = ValueBase(Real(-1.0));
	values["max_x"] = ValueBase(Real(1.0));
	values["min_y"] = ValueBase(Real(-1.0));
	values["max_y"] = ValueBase(Real(1.0));
	values["timeline_start"] = ValueBase(Real(0.0));
	values["timeline_end"] = ValueBase(Real(24.0));
	values["mc_label"] = ValueBase(String(""));
	values["target_paths"] = ValueBase(String(""));
	values["target_attribute"] = ValueBase(String("pos"));
	values["pose_bank"] = ValueBase(String(""));
	// T6.10 Outputs, Write, Multi-Layer Write & Scale-Output parameters
	values["output_folder"] = ValueBase(String("frames"));
	values["filename_prefix"] = ValueBase(String("render_"));
	values["file_format"] = ValueBase(int(0));       // 0=PNG, 1=EXR, 2=TGA, 3=JPEG
	values["leading_zeros"] = ValueBase(int(4));
	values["start_frame"] = ValueBase(int(0));
	values["end_frame"] = ValueBase(int(-1));        // -1 = scene end
	values["write_enabled"] = ValueBase(true);
	values["pass_names"] = ValueBase(String(""));
	values["resolution_name"] = ValueBase(int(0));   // 0=Scene, 1=1080p, 2=720p, 3=4K, 4=2K, 5=NTSC, 6=PAL, 7=Square1080, 8=Custom
	values["custom_width"] = ValueBase(int(1920));
	values["custom_height"] = ValueBase(int(1080));
	values["keep_aspect"] = ValueBase(true);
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
	const bool radial_blur = effect == "radial_zoom_blur" || effect == "blur_radial_zoom";
	const bool port_filter = effect == "port_filter";
	const bool blur_gauss = effect == "blur" || effect == "blur_gaussian";
	const bool blur_box = effect == "blur_box";
	const bool blur_dir = effect == "blur_directional";
	const bool bloom = effect == "bloom";
	const bool turb = effect == "turbulence";
	const bool turb_noise = effect == "turbulent_noise";
	const bool grain = effect == "grain";
	const bool cov = effect == "colour_override" || effect == "color_override";
	const bool cfade = effect == "colour_fade" || effect == "color_fade";
	const bool cscale = effect == "colour_scale" || effect == "color_scale";
	const bool bc = effect == "brightness_contrast";
	const bool contrast_only = effect == "contrast";
	const bool gamma_eff = effect == "gamma";
	const bool grey = effect == "greyscale" || effect == "grayscale";
	const bool huesat = effect == "hue_saturation";
	const bool curves = effect == "colour_curves" || effect == "color_curves" || effect == "colour_levels" || effect == "color_levels";
	const bool mblur_leg = effect == "motion_blur_legacy";
	const bool mblur = effect == "motion_blur";
	const bool grad = effect == "gradient";
	const bool grid = effect == "grid";
	const bool xdissolve = effect == "cross_dissolve";
	const bool anim_matte = effect == "animated_matte";
	const bool light_sh = effect == "light_shading";
	const bool tx_offset = effect == "offset" || effect == "static_transform";
	const bool tx_quake = effect == "quake";
	const bool tx_shake = effect == "shake";
	const bool tx_quad = effect == "quadmap";
	const bool tx_c1 = effect == "constraint_1pt";
	const bool tx_c2 = effect == "constraint_2pt";
	const bool tx_cm = effect == "constraint_multi";
	const bool tx_limit = effect == "transform_limit";
	const bool tx_switch = effect == "transform_switch";
	const bool tx_gate = effect == "transform_gate";
	const bool tx_spring = effect == "dynamic_spring";
	const bool def_kin = effect == "kinematic_output";
	const bool def_bone = effect == "bone_deformer";
	const bool def_sw = effect == "deformation_switch";
	const bool def_wd = effect == "weighted_deform";
	const bool def_glue = effect == "glue";
	const bool skel_bone = effect == "skeleton_bone";
	const bool skel_nail = effect == "ik_nail";
	const bool skel_ctrl = effect == "skeleton_controller";
	const bool mc_node = effect == "master_controller";
	const bool out_write = effect == "write";
	const bool out_mlwrite = effect == "multi_layer_write";
	const bool out_scale = effect == "scale_output";
	const bool is_tx_node = tx_offset || tx_quake || tx_shake || tx_quad || tx_c1 || tx_c2 || tx_cm
	                     || tx_limit || tx_switch || tx_gate || tx_spring
	                     || def_kin || def_bone || def_sw || def_wd || def_glue
	                     || skel_bone || skel_nail || skel_ctrl || mc_node
	                     || out_write || out_mlwrite || out_scale;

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
	if (blur_gauss || blur_box || blur_dir || glow || bloom || shadow || shade || matte_blur || matte_resize || radial_blur || light_sh)
		ret.push_back(ParamDesc("radius")
			.set_local_name(matte_resize ? _("Radius (Grow / Shrink)")
			               : (blur_gauss || blur_box) ? _("Horizontal Blurriness")
			               : light_sh ? _("Bevel Radius")
			               : _("Radius"))
			.set_description(matte_resize
				? _("Positive values expand the matte, negative values shrink it")
				: _("Size of the blur"))
			.set_is_distance()
		);
	if (blur_gauss || blur_box)
		ret.push_back(ParamDesc("radius_y")
			.set_local_name(_("Vertical Blurriness"))
			.set_description(_("Vertical blur size (negative uses Horizontal Blurriness)"))
			.set_is_distance()
		);
	if (blur_dir) {
		ret.push_back(ParamDesc("blur_direction")
			.set_local_name(_("Direction Preset"))
			.set_hint("enum")
			.add_enum_value(0, "custom",     _("Custom Angle"))
			.add_enum_value(1, "horizontal", _("Horizontal (0°)"))
			.add_enum_value(2, "vertical",   _("Vertical (90°)"))
			.add_enum_value(3, "diag_45",    _("Diagonal 45°"))
			.add_enum_value(4, "diag_m45",   _("Diagonal -45°"))
		);
	}
	if (shade) {
		ret.push_back(ParamDesc("blur_type")
			.set_local_name(_("Blur Type"))
			.set_hint("enum")
			.add_enum_value(0, "radial",      _("Radial"))
			.add_enum_value(1, "directional", _("Directional"))
		);
		ret.push_back(ParamDesc("use_matte_color")
			.set_local_name(_("Use Matte Colour"))
			.set_description(_("Tint the effect with the RGB colour of the matte input instead of a solid tint"))
		);
	}
	if (blur_dir || shade) {
		ret.push_back(ParamDesc("blur_angle")
			.set_local_name(_("Blur Angle"))
			.set_description(_("Angle in degrees for directional blur"))
		);
		ret.push_back(ParamDesc("falloff")
			.set_local_name(_("Directional Falloff"))
			.set_description(_("Fall-off rate along the blur direction (0 = uniform, 1 = soft taper)"))
		);
	}
	if (glow || bloom || light_sh)
		ret.push_back(ParamDesc("intensity")
			.set_local_name(_("Intensity"))
		);
	if (bloom) {
		ret.push_back(ParamDesc("threshold")
			.set_local_name(_("Luminance Threshold"))
			.set_description(_("Pixels brighter than this threshold emit bloom"))
		);
		ret.push_back(ParamDesc("gamma_rgb")
			.set_local_name(_("Bloom Gamma"))
		);
		ret.push_back(ParamDesc("greyscale_output")
			.set_local_name(_("Greyscale Output"))
			.set_description(_("Output the bloom luminance mask in greyscale"))
		);
	}
	if (shadow || shade || radial_blur || turb || turb_noise || grad || light_sh)
		ret.push_back(ParamDesc("displacement") // The file loader renames "offset" to "origin"
			.set_local_name(radial_blur ? _("Focal Point")
			               : grad ? _("Point A")
			               : light_sh ? _("Light Position")
			               : _("Offset"))
			.set_is_distance()
		);
	if (grad) {
		ret.push_back(ParamDesc("displacement_b")
			.set_local_name(_("Point B"))
			.set_is_distance()
		);
		ret.push_back(ParamDesc("gradient_type")
			.set_local_name(_("Gradient Type"))
			.set_hint("enum")
			.add_enum_value(0, "linear", _("Linear"))
			.add_enum_value(1, "radial", _("Radial"))
		);
	}
	if (light_sh)
		ret.push_back(ParamDesc("elevation")
			.set_local_name(_("Light Elevation"))
		);
	if (turb || turb_noise) {
		ret.push_back(ParamDesc("noise_type")
			.set_local_name(_("Noise Type"))
			.set_hint("enum")
			.add_enum_value(0, "perlin",      _("Perlin"))
			.add_enum_value(1, "simplex",     _("Simplex"))
			.add_enum_value(2, "sinusoidal",  _("Sinusoidal"))
			.add_enum_value(3, "sub_scaling", _("Sub Scaling"))
			.add_enum_value(4, "rocky",       _("Rocky"))
			.add_enum_value(5, "small_bumps", _("Small Bumps"))
		);
		if (turb)
			ret.push_back(ParamDesc("amount")
				.set_local_name(_("Amount"))
				.set_is_distance()
			);
		ret.push_back(ParamDesc("frequency")
			.set_local_name(_("Frequency"))
		);
		ret.push_back(ParamDesc("seed")
			.set_local_name(_("Seed"))
		);
		ret.push_back(ParamDesc("evolution")
			.set_local_name(_("Evolution"))
		);
		ret.push_back(ParamDesc("complexity")
			.set_local_name(_("Complexity"))
		);
		ret.push_back(ParamDesc("gain")
			.set_local_name(_("Gain"))
		);
		ret.push_back(ParamDesc("sub_scaling")
			.set_local_name(_("Sub Scaling"))
		);
		ret.push_back(ParamDesc("random_per_frame")
			.set_local_name(_("Random at Each Frame"))
			.set_description(_("Shift seed deterministically on every frame for texture shake"))
		);
	}
	if (grain) {
		ret.push_back(ParamDesc("amount")
			.set_local_name(_("Noise"))
		);
		ret.push_back(ParamDesc("smooth")
			.set_local_name(_("Smooth"))
		);
		ret.push_back(ParamDesc("random_per_frame")
			.set_local_name(_("Random at Each Frame"))
		);
		ret.push_back(ParamDesc("seed")
			.set_local_name(_("Seed Value"))
		);
	}
	if (cscale) {
		ret.push_back(ParamDesc("scale_r").set_local_name(_("Red Scale")));
		ret.push_back(ParamDesc("scale_g").set_local_name(_("Green Scale")));
		ret.push_back(ParamDesc("scale_b").set_local_name(_("Blue Scale")));
		ret.push_back(ParamDesc("scale_a").set_local_name(_("Alpha Scale")));
		ret.push_back(ParamDesc("offset_r").set_local_name(_("Red Offset")));
		ret.push_back(ParamDesc("offset_g").set_local_name(_("Green Offset")));
		ret.push_back(ParamDesc("offset_b").set_local_name(_("Blue Offset")));
		ret.push_back(ParamDesc("offset_a").set_local_name(_("Alpha Offset")));
	}
	if (bc)
		ret.push_back(ParamDesc("brightness").set_local_name(_("Brightness")));
	if (bc || contrast_only) {
		ret.push_back(ParamDesc("contrast").set_local_name(_("Contrast")));
		ret.push_back(ParamDesc("mid_point").set_local_name(_("Mid Point")));
	}
	if (gamma_eff) {
		ret.push_back(ParamDesc("gamma_rgb").set_local_name(_("RGB Gamma")));
		ret.push_back(ParamDesc("gamma_r").set_local_name(_("Red Gamma")));
		ret.push_back(ParamDesc("gamma_g").set_local_name(_("Green Gamma")));
		ret.push_back(ParamDesc("gamma_b").set_local_name(_("Blue Gamma")));
		ret.push_back(ParamDesc("gamma_a").set_local_name(_("Alpha Gamma")));
	}
	if (grey)
		ret.push_back(ParamDesc("amount").set_local_name(_("Amount")));
	if (huesat) {
		ret.push_back(ParamDesc("hue").set_local_name(_("Hue")));
		ret.push_back(ParamDesc("saturation").set_local_name(_("Saturation")));
		ret.push_back(ParamDesc("lightness").set_local_name(_("Lightness")));
		ret.push_back(ParamDesc("colorize").set_local_name(_("Colorize")));
	}
	if (curves) {
		ret.push_back(ParamDesc("in_black").set_local_name(_("Input Black")));
		ret.push_back(ParamDesc("in_white").set_local_name(_("Input White")));
		ret.push_back(ParamDesc("mid_point").set_local_name(_("Midtone")));
		ret.push_back(ParamDesc("out_black").set_local_name(_("Output Black")));
		ret.push_back(ParamDesc("out_white").set_local_name(_("Output White")));
		ret.push_back(ParamDesc("gamma_r").set_local_name(_("Red Curve")));
		ret.push_back(ParamDesc("gamma_g").set_local_name(_("Green Curve")));
		ret.push_back(ParamDesc("gamma_b").set_local_name(_("Blue Curve")));
	}
	if (mblur_leg) {
		ret.push_back(ParamDesc("trail_frames").set_local_name(_("Number of Frames in Trail")));
		ret.push_back(ParamDesc("samples").set_local_name(_("Samples")));
		ret.push_back(ParamDesc("falloff").set_local_name(_("Fall-off Rate")));
		ret.push_back(ParamDesc("mirror_edges").set_local_name(_("Use Mirror on Edges")));
	}
	if (mblur) {
		ret.push_back(ParamDesc("duration").set_local_name(_("Duration (Frames)")));
		ret.push_back(ParamDesc("samples").set_local_name(_("Samples per Frame")));
		ret.push_back(ParamDesc("falloff").set_local_name(_("Fall-off Rate")));
		ret.push_back(ParamDesc("preroll").set_local_name(_("Preroll Motion")));
	}
	if (grid) {
		ret.push_back(ParamDesc("grid_size").set_local_name(_("Grid Size")).set_is_distance());
		ret.push_back(ParamDesc("line_width").set_local_name(_("Line Width")).set_is_distance());
		ret.push_back(ParamDesc("subdivisions").set_local_name(_("Subdivisions")));
	}
	if (xdissolve) {
		ret.push_back(ParamDesc("mix").set_local_name(_("Mix")));
		ret.push_back(ParamDesc("fade_mode")
			.set_local_name(_("Transition Mode"))
			.set_hint("enum")
			.add_enum_value(0, "cross_dissolve", _("Cross Dissolve"))
			.add_enum_value(1, "fade_in",        _("Fade In"))
			.add_enum_value(2, "fade_out",       _("Fade Out"))
			.add_enum_value(3, "dip_to_color",   _("Dip to Color"))
		);
	}
	if (anim_matte) {
		ret.push_back(ParamDesc("feather_inner").set_local_name(_("Inner Feather")).set_is_distance());
		ret.push_back(ParamDesc("feather_outer").set_local_name(_("Outer Feather")).set_is_distance());
		ret.push_back(ParamDesc("matte_contour").set_local_name(_("Matte Contour")));
		ret.push_back(ParamDesc("matte_keyframes").set_local_name(_("Matte Keyframes")));
	}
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
	if (glow || shadow || shade || effect == "colour_card" || grad || grid || turb_noise || xdissolve || anim_matte || light_sh)
		ret.push_back(ParamDesc("color")
			.set_local_name(grad ? _("Color A") : grid ? _("Line Color") : turb_noise ? _("Dark Color") : _("Color"))
		);
	if (grad || grid || turb_noise)
		ret.push_back(ParamDesc("color_b")
			.set_local_name(grad ? _("Color B") : grid ? _("Background Color") : _("Light Color"))
		);
	if (shadow || shade || blending || effect == "opacity" || effect == "transparency" || effect == "fade"
	 || effect == "colour_card" || grad || grid || turb_noise || anim_matte || light_sh)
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
	if (glow || bloom)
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
	if (effect == "colour_card") {
		ret.push_back(ParamDesc("z_offset")
			.set_local_name(_("Offset Z"))
			.set_description(_("Depth order of the Colour-Card (positive = behind, negative = in front)"))
		);
	}
	if (tx_offset) {
		ret.push_back(ParamDesc("displacement").set_local_name(_("Position")).set_is_distance());
		ret.push_back(ParamDesc("z_offset").set_local_name(_("Offset Z")));
		ret.push_back(ParamDesc("angle_deg").set_local_name(_("Angle (Degrees)")));
		ret.push_back(ParamDesc("scale_x").set_local_name(_("Scale X")));
		ret.push_back(ParamDesc("scale_y").set_local_name(_("Scale Y")));
		ret.push_back(ParamDesc("skew").set_local_name(_("Skew")));
		ret.push_back(ParamDesc("pivot").set_local_name(_("Pivot")).set_is_distance());
	}
	if (tx_quake) {
		ret.push_back(ParamDesc("hold_time").set_local_name(_("Hold Time (Frames)")));
		ret.push_back(ParamDesc("interpolate").set_local_name(_("Interpolate")));
		ret.push_back(ParamDesc("move_amplitude").set_local_name(_("Move Amplitude")).set_is_distance());
		ret.push_back(ParamDesc("apply_x").set_local_name(_("Apply on X")));
		ret.push_back(ParamDesc("apply_y").set_local_name(_("Apply on Y")));
		ret.push_back(ParamDesc("apply_z").set_local_name(_("Apply on Z")));
		ret.push_back(ParamDesc("rotation_amplitude").set_local_name(_("Rotation Amplitude")));
		ret.push_back(ParamDesc("seed").set_local_name(_("Random Seed")));
		ret.push_back(ParamDesc("pivot").set_local_name(_("Pivot")).set_is_distance());
	}
	if (tx_shake) {
		ret.push_back(ParamDesc("frequency").set_local_name(_("Frequency")));
		ret.push_back(ParamDesc("octaves").set_local_name(_("Octaves")));
		ret.push_back(ParamDesc("multiplier").set_local_name(_("Multiplier")));
		ret.push_back(ParamDesc("steps").set_local_name(_("Steps")));
		ret.push_back(ParamDesc("seed").set_local_name(_("Random Seed")));
		ret.push_back(ParamDesc("amp_pos_x").set_local_name(_("Position X Amplitude")).set_is_distance());
		ret.push_back(ParamDesc("amp_pos_y").set_local_name(_("Position Y Amplitude")).set_is_distance());
		ret.push_back(ParamDesc("amp_pos_z").set_local_name(_("Position Z Amplitude")));
		ret.push_back(ParamDesc("amp_rot_x").set_local_name(_("Rotation X Amplitude")));
		ret.push_back(ParamDesc("amp_rot_y").set_local_name(_("Rotation Y Amplitude")));
		ret.push_back(ParamDesc("amp_rot_z").set_local_name(_("Rotation Z Amplitude")));
		ret.push_back(ParamDesc("pivot").set_local_name(_("Pivot")).set_is_distance());
	}
	if (tx_quad) {
		ret.push_back(ParamDesc("pt_tl").set_local_name(_("Top-Left Corner")).set_is_distance());
		ret.push_back(ParamDesc("pt_tr").set_local_name(_("Top-Right Corner")).set_is_distance());
		ret.push_back(ParamDesc("pt_bl").set_local_name(_("Bottom-Left Corner")).set_is_distance());
		ret.push_back(ParamDesc("pt_br").set_local_name(_("Bottom-Right Corner")).set_is_distance());
		ret.push_back(ParamDesc("quad_separate").set_local_name(_("Separate Coordinates")));
	}
	if (tx_c1 || tx_c2 || tx_cm || tx_gate) {
		ret.push_back(ParamDesc("weight").set_local_name(_("Active Weight")));
		ret.push_back(ParamDesc("pass_translate").set_local_name(_("Pass Translate")));
		ret.push_back(ParamDesc("pass_rotate").set_local_name(_("Pass Rotate")));
		ret.push_back(ParamDesc("pass_scale").set_local_name(_("Pass Scale")));
		if (tx_gate)
			ret.push_back(ParamDesc("pass_skew").set_local_name(_("Pass Skew")));
		if (tx_c2)
			ret.push_back(ParamDesc("angle_deg").set_local_name(_("Rest Angle")));
	}
	if (tx_switch)
		ret.push_back(ParamDesc("active_port").set_local_name(_("Active Input Port")));
	if (tx_limit) {
		ret.push_back(ParamDesc("limit_pos").set_local_name(_("Limit Position")));
		ret.push_back(ParamDesc("min_tx").set_local_name(_("Min X")).set_is_distance());
		ret.push_back(ParamDesc("max_tx").set_local_name(_("Max X")).set_is_distance());
		ret.push_back(ParamDesc("min_ty").set_local_name(_("Min Y")).set_is_distance());
		ret.push_back(ParamDesc("max_ty").set_local_name(_("Max Y")).set_is_distance());
		ret.push_back(ParamDesc("limit_angle").set_local_name(_("Limit Rotation")));
		ret.push_back(ParamDesc("min_angle").set_local_name(_("Min Angle")));
		ret.push_back(ParamDesc("max_angle").set_local_name(_("Max Angle")));
		ret.push_back(ParamDesc("limit_scale").set_local_name(_("Limit Scale")));
		ret.push_back(ParamDesc("min_scale").set_local_name(_("Min Scale")));
		ret.push_back(ParamDesc("max_scale").set_local_name(_("Max Scale")));
		ret.push_back(ParamDesc("ignore_parent_scale").set_local_name(_("Ignore Parent Scale")));
		ret.push_back(ParamDesc("ignore_parent_rotation").set_local_name(_("Ignore Parent Rotation")));
		ret.push_back(ParamDesc("ignore_parent_skew").set_local_name(_("Ignore Parent Skew")));
	}
	if (tx_spring) {
		ret.push_back(ParamDesc("stiffness").set_local_name(_("Tension / Stiffness")));
		ret.push_back(ParamDesc("damping").set_local_name(_("Inertia / Damping")));
		ret.push_back(ParamDesc("gravity").set_local_name(_("Gravity")));
		ret.push_back(ParamDesc("spring_length").set_local_name(_("Spring Arm Length")).set_is_distance());
		ret.push_back(ParamDesc("weight").set_local_name(_("Influence Weight")));
		ret.push_back(ParamDesc("lookback_frames").set_local_name(_("Simulation Lookback (Frames)")));
	}
	if (def_kin) {
		ret.push_back(ParamDesc("kinematic_mode")
			.set_local_name(_("Kinematic Mode"))
			.set_hint("enum")
			.add_enum_value(0, "curve_t",    _("Along Curve (t)"))
			.add_enum_value(1, "free_point", _("Point Kinematic Output"))
		);
		ret.push_back(ParamDesc("curve_t").set_local_name(_("Curve Position (0..1)")));
		ret.push_back(ParamDesc("displacement").set_local_name(_("Rest Point")).set_is_distance());
		ret.push_back(ParamDesc("follow_angle").set_local_name(_("Follow Rotation")));
		ret.push_back(ParamDesc("follow_scale").set_local_name(_("Follow Scale")));
	}
	if (def_bone) {
		ret.push_back(ParamDesc("game_bone").set_local_name(_("Game Bone Mode")));
		ret.push_back(ParamDesc("rest_offset").set_local_name(_("Rest Offset")).set_is_distance());
		ret.push_back(ParamDesc("rest_angle").set_local_name(_("Rest Angle")));
		ret.push_back(ParamDesc("rest_length").set_local_name(_("Rest Length")).set_is_distance());
		ret.push_back(ParamDesc("rest_radius").set_local_name(_("Rest Radius")).set_is_distance());
		ret.push_back(ParamDesc("displacement").set_local_name(_("Deform Offset")).set_is_distance());
		ret.push_back(ParamDesc("angle_deg").set_local_name(_("Deform Angle")));
		ret.push_back(ParamDesc("bone_length").set_local_name(_("Deform Length")).set_is_distance());
		ret.push_back(ParamDesc("bone_radius").set_local_name(_("Deform Radius")).set_is_distance());
		ret.push_back(ParamDesc("bias").set_local_name(_("Bias")));
		ret.push_back(ParamDesc("influence_mode")
			.set_local_name(_("Region of Influence"))
			.set_hint("enum")
			.add_enum_value(0, "infinite", _("Infinite"))
			.add_enum_value(1, "elliptic", _("Elliptic"))
			.add_enum_value(2, "shaped",   _("Shaped / Fade"))
		);
		ret.push_back(ParamDesc("influence_radius").set_local_name(_("Influence Radius")).set_is_distance());
		ret.push_back(ParamDesc("influence_fade").set_local_name(_("Influence Fade Radius")).set_is_distance());
	}
	if (def_sw)
		ret.push_back(ParamDesc("active_port").set_local_name(_("Active Deformation Chain")));
	if (def_wd)
		ret.push_back(ParamDesc("weight").set_local_name(_("Blend Weight")));
	if (def_glue) {
		ret.push_back(ParamDesc("glue_mode")
			.set_local_name(_("Glue Joint Type"))
			.set_hint("enum")
			.add_enum_value(0, "curve",  _("Curve"))
			.add_enum_value(1, "line",   _("Line"))
			.add_enum_value(2, "corner", _("Corner"))
		);
		ret.push_back(ParamDesc("glue_tension").set_local_name(_("Glue Tension")));
	}
	if (skel_bone) {
		ret.push_back(ParamDesc("displacement").set_local_name(_("Origin")).set_is_distance());
		ret.push_back(ParamDesc("angle_deg").set_local_name(_("Angle")));
		ret.push_back(ParamDesc("bone_length").set_local_name(_("Length")).set_is_distance());
		ret.push_back(ParamDesc("local_skew").set_local_name(_("Local Skew")));
		ret.push_back(ParamDesc("scale_x").set_local_name(_("Scale X")));
		ret.push_back(ParamDesc("scale_y").set_local_name(_("Scale Y")));
		ret.push_back(ParamDesc("chain_to_parent").set_local_name(_("Chain to Parent")));
		ret.push_back(ParamDesc("rest_pose_mode").set_local_name(_("Edit Skeleton Rest-Pose")));
		ret.push_back(ParamDesc("rest_offset").set_local_name(_("Rest Origin")).set_is_distance());
		ret.push_back(ParamDesc("rest_angle").set_local_name(_("Rest Angle")));
		ret.push_back(ParamDesc("rest_length").set_local_name(_("Rest Length")).set_is_distance());
		ret.push_back(ParamDesc("apply_constraints").set_local_name(_("Apply IK Constraints")));
		ret.push_back(ParamDesc("min_angle").set_local_name(_("Min Angle")));
		ret.push_back(ParamDesc("max_angle").set_local_name(_("Max Angle")));
		ret.push_back(ParamDesc("constraint_weight").set_local_name(_("Constraint Weight")));
		ret.push_back(ParamDesc("nailed").set_local_name(_("IK Nail")));
		ret.push_back(ParamDesc("nail_pos").set_local_name(_("Nail Position")).set_is_distance());
		ret.push_back(ParamDesc("weight").set_local_name(_("Nail Weight")));
	}
	if (skel_nail) {
		ret.push_back(ParamDesc("nailed").set_local_name(_("Nail Active")));
		ret.push_back(ParamDesc("nail_pos").set_local_name(_("Nail Position")).set_is_distance());
		ret.push_back(ParamDesc("weight").set_local_name(_("Nail Weight")));
		ret.push_back(ParamDesc("lock_rotation").set_local_name(_("Lock Rotation")));
		ret.push_back(ParamDesc("nail_angle").set_local_name(_("Nail Angle")));
	}
	if (skel_ctrl) {
		ret.push_back(ParamDesc("skeleton_layer").set_local_name(_("Skeleton Layer")));
		ret.push_back(ParamDesc("bindings").set_local_name(_("Bone Bindings")));
		ret.push_back(ParamDesc("active_bone").set_local_name(_("Active Bone")));
		ret.push_back(ParamDesc("rest_pose_mode").set_local_name(_("Edit Skeleton Rest-Pose")));
		ret.push_back(ParamDesc("apply_constraints").set_local_name(_("Apply IK Constraints")));
		ret.push_back(ParamDesc("constraint_weight").set_local_name(_("Constraint Weight")));
		ret.push_back(ParamDesc("local_skew").set_local_name(_("Local Skew")));
		ret.push_back(ParamDesc("chain_to_parent").set_local_name(_("Chain to Parent")));
	}
	if (mc_node) {
		ret.push_back(ParamDesc("widget_type")
			.set_local_name(_("Widget Type"))
			.set_hint("enum")
			.add_enum_value(0, "slider",   _("Slider"))
			.add_enum_value(1, "point2d",  _("2D Point"))
			.add_enum_value(2, "checkbox", _("Checkbox"))
			.add_enum_value(3, "line2d",   _("2D Line Display"))
		);
		ret.push_back(ParamDesc("interp_mode")
			.set_local_name(_("Interpolator Mode"))
			.set_hint("enum")
			.add_enum_value(0, "slider",      _("Slider Interpolator"))
			.add_enum_value(1, "grid2d",      _("Grid 2D Interpolator"))
			.add_enum_value(2, "multipoint",  _("Multi-Point Blend Interpolator"))
			.add_enum_value(3, "timeline",    _("Slider Timeline Interpolator"))
			.add_enum_value(4, "set_value",   _("Function: Set Value"))
		);
		ret.push_back(ParamDesc("value_x").set_local_name(_("Controller Value X")));
		ret.push_back(ParamDesc("value_y").set_local_name(_("Controller Value Y")));
		ret.push_back(ParamDesc("checked").set_local_name(_("Checked")));
		ret.push_back(ParamDesc("additive").set_local_name(_("Additive (Preserve Animation)")));
		ret.push_back(ParamDesc("setup_mode").set_local_name(_("Setup Mode")));
		ret.push_back(ParamDesc("invert").set_local_name(_("Invert")));
		ret.push_back(ParamDesc("horizontal").set_local_name(_("Horizontal")));
		ret.push_back(ParamDesc("grid_cols").set_local_name(_("Grid Columns")));
		ret.push_back(ParamDesc("grid_rows").set_local_name(_("Grid Rows")));
		ret.push_back(ParamDesc("grid_center").set_local_name(_("Grid Center")).set_is_distance());
		ret.push_back(ParamDesc("cell_size").set_local_name(_("Grid Cell Size")).set_is_distance());
		ret.push_back(ParamDesc("show_grid_lines").set_local_name(_("Show Grid Lines")));
		ret.push_back(ParamDesc("interpolate_grid").set_local_name(_("Interpolate Grid")));
		ret.push_back(ParamDesc("min_x").set_local_name(_("Min X")));
		ret.push_back(ParamDesc("max_x").set_local_name(_("Max X")));
		ret.push_back(ParamDesc("min_y").set_local_name(_("Min Y")));
		ret.push_back(ParamDesc("max_y").set_local_name(_("Max Y")));
		ret.push_back(ParamDesc("timeline_start").set_local_name(_("Timeline Start Frame")));
		ret.push_back(ParamDesc("timeline_end").set_local_name(_("Timeline End Frame")));
		ret.push_back(ParamDesc("mc_label").set_local_name(_("Widget Label")));
		ret.push_back(ParamDesc("target_paths").set_local_name(_("Target Node Paths")));
		ret.push_back(ParamDesc("target_attribute").set_local_name(_("Target Attribute")));
		ret.push_back(ParamDesc("pose_bank").set_local_name(_("Pose Bank")));
		ret.push_back(ParamDesc("weight").set_local_name(_("Controller Weight")));
	}
	if (out_write || out_mlwrite) {
		ret.push_back(ParamDesc("write_enabled").set_local_name(_("Write Enabled")));
		ret.push_back(ParamDesc("output_folder").set_local_name(_("Output Folder")));
		ret.push_back(ParamDesc("filename_prefix").set_local_name(_("Filename Prefix")));
		ret.push_back(ParamDesc("file_format")
			.set_local_name(_("File Format"))
			.set_hint("enum")
			.add_enum_value(0, "png",  _("PNG Sequence"))
			.add_enum_value(1, "exr",  _("OpenEXR"))
			.add_enum_value(2, "tga",  _("TGA Sequence"))
			.add_enum_value(3, "jpeg", _("JPEG Sequence"))
		);
		ret.push_back(ParamDesc("leading_zeros").set_local_name(_("Leading Zeros")));
		ret.push_back(ParamDesc("start_frame").set_local_name(_("Start Frame")));
		ret.push_back(ParamDesc("end_frame").set_local_name(_("End Frame (-1 = Scene End)")));
		if (out_mlwrite)
			ret.push_back(ParamDesc("pass_names").set_local_name(_("Pass Names (semicolon-separated)")));
	}
	if (out_scale) {
		ret.push_back(ParamDesc("resolution_name")
			.set_local_name(_("Resolution Name"))
			.set_hint("enum")
			.add_enum_value(0, "scene",       _("Scene Default"))
			.add_enum_value(1, "hdtv_1080p",  _("HDTV 1080p (1920x1080)"))
			.add_enum_value(2, "hdtv_720p",   _("HDTV 720p (1280x720)"))
			.add_enum_value(3, "uhd_4k",      _("4K UHD (3840x2160)"))
			.add_enum_value(4, "dci_2k",      _("2K DCI (2048x1080)"))
			.add_enum_value(5, "ntsc",        _("NTSC (720x480)"))
			.add_enum_value(6, "pal",         _("PAL (720x576)"))
			.add_enum_value(7, "square_1080", _("Square (1080x1080)"))
			.add_enum_value(8, "custom",      _("Custom Resolution"))
		);
		ret.push_back(ParamDesc("custom_width").set_local_name(_("Custom Width")));
		ret.push_back(ParamDesc("custom_height").set_local_name(_("Custom Height")));
		ret.push_back(ParamDesc("keep_aspect").set_local_name(_("Keep Aspect Ratio")));
	}
	if (effect != "colour_card" && effect != "retime" && effect != "retime_transform"
	 && effect != "loop" && effect != "loop_transform" && !visibility && !is_tx_node) {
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
		ret.push_back(ParamDesc("auto_range")
			.set_local_name(_("Automatic Range Detection"))
			.set_description(_("Detect Start and End range automatically from upstream keyframes"))
		);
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
	if (cov || cfade) {
		ret.push_back(ParamDesc("tolerance")
			.set_local_name(_("Tolerance"))
			.set_description(_("How different a color can be and still be replaced"))
		);
		ret.push_back(ParamDesc("override_mode")
			.set_local_name(_("Override Mode"))
			.set_hint("enum")
			.add_enum_value(0, "new_rgba",        _("New RGBA"))
			.add_enum_value(1, "new_rgb_only",    _("New RGB Only"))
			.add_enum_value(2, "new_alpha_only",  _("New Alpha Only"))
			.add_enum_value(3, "render_selected", _("Render Selected Only"))
			.add_enum_value(4, "not_visible",     _("Colour Not Visible"))
		);
	}
	if (cfade)
		ret.push_back(ParamDesc("fade")
			.set_local_name(_("Fade"))
			.set_description(_("Blend between original colours (0) and overridden colours (1)"))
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
