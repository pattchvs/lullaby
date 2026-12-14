/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/pastespecial.cpp
**	\brief Headless Paste Special and Paste/Create Cycle engine (T7.6).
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

#include "pastespecial.h"

#include <algorithm>
#include <cmath>
#include <set>

#include <synfig/angle.h>
#include <synfig/canvas.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/layers/layer_switch.h>
#include <synfig/transformation.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_composite.h>
#include <synfig/valuenodes/valuenode_const.h>
#include <synfig/vector.h>

#include "action.h"
#include "action_system.h"
#include "canvasinterface.h"
#include "instance.h"
#include "layerkeys.h"
#include "localization.h"
#include "value_desc.h"

#endif

using namespace synfig;
using namespace synfigapp;
using namespace synfigapp::PasteSpecial;

namespace {

bool
has_param(const Layer::Handle& layer, const String& name)
{
	if (!layer)
		return false;
	for (const ParamDesc& p : layer->get_param_vocab())
		if (p.get_name() == name)
			return true;
	return false;
}

bool
perform(etl::handle<CanvasInterface> ci, Action::Handle action)
{
	return action && action->is_ready() && ci->get_instance()->perform_action(action);
}

int
frame_of(const Time& t, float fps)
{
	return static_cast<int>(std::llround(double(t) * double(fps)));
}

Time
time_of(int frame, float fps)
{
	return Time(double(frame) / double(fps > 0.0f ? fps : 24.0f));
}

ChannelKind
classify_channel(const Layer::Handle& layer, const String& key)
{
	if (key == "layer_name" || key == "drawing")
		return CHANNEL_EXPOSURE;
	if (layer) {
		const String lname = layer->get_name();
		if (lname == "lullaby_curve_deform" || lname == "skeleton" || lname == "skeleton_deformation") {
			if (key.find("deform") != String::npos || key.find("bline") != String::npos || key.find("bone") != String::npos)
				return CHANNEL_DEFORMATION;
		}
	}
	if (key.find("deform_bline") != String::npos || key.find("bone") != String::npos)
		return CHANNEL_DEFORMATION;
	if (key == "origin" || key == "transformation.offset" || key.find("transformation.offset.") == 0)
		return CHANNEL_POSITION;
	if (key == "angle" || key == "transformation.angle")
		return CHANNEL_ROTATION;
	if (key == "scale" || key == "transformation.scale" || key.find("transformation.scale.") == 0)
		return CHANNEL_SCALE;
	if (key == "skew_angle" || key == "transformation.skew_angle")
		return CHANNEL_SKEW;
	return CHANNEL_OTHER;
}

void
collect_animated_channels(
	const Layer::Handle& layer,
	const ValueDesc& vd,
	const String& prefix,
	std::set<ValueNode*>& visited,
	std::vector<std::pair<String, ValueDesc>>& out)
{
	if (!vd.is_valid())
		return;
	if (!vd.is_value_node())
		return;
	ValueNode::Handle vn = vd.get_value_node();
	if (!vn || !visited.insert(vn.get()).second)
		return;

	if (ValueNode_Animated::Handle::cast_dynamic(vn)) {
		out.push_back(std::make_pair(prefix, vd));
		return;
	}
	if (auto linkable = LinkableValueNode::Handle::cast_dynamic(vn)) {
		for (int i = 0; i < linkable->link_count(); ++i) {
			const String sub_name = linkable->link_name(i);
			const String sub_key = prefix.empty() ? sub_name : (prefix + "." + sub_name);
			collect_animated_channels(layer, ValueDesc(linkable, i, vd), sub_key, visited, out);
		}
	}
}

std::vector<String>
split_key(const String& key)
{
	std::vector<String> parts;
	size_t start = 0;
	while (start < key.size()) {
		size_t dot = key.find('.', start);
		if (dot == String::npos) {
			parts.push_back(key.substr(start));
			break;
		}
		parts.push_back(key.substr(start, dot - start));
		start = dot + 1;
	}
	return parts;
}

ValueDesc
resolve_or_create_channel(
	etl::handle<CanvasInterface> ci,
	const Layer::Handle& layer,
	const String& key,
	const Time& time)
{
	const std::vector<String> parts = split_key(key);
	if (parts.empty() || !has_param(layer, parts[0]))
		return ValueDesc();

	ValueDesc cur(layer, parts[0]);
	for (size_t i = 1; i < parts.size(); ++i) {
		if (!cur.is_value_node() || !LinkableValueNode::Handle::cast_dynamic(cur.get_value_node())) {
			// Convert transformation or vector to composite so sub-channels can be animated individually
			const Type& t = cur.get_value_type();
			if (t == type_transformation || t == type_vector) {
				Action::Handle conv = Action::create("ValueDescConvert");
				if (!conv)
					return ValueDesc();
				conv->set_param("canvas", Canvas::Handle(layer->get_canvas()));
				conv->set_param("canvas_interface", ci);
				conv->set_param("value_desc", cur);
				conv->set_param("type", String("composite"));
				conv->set_param("time", time);
				if (!perform(ci, conv))
					return ValueDesc();
				// Re-fetch after conversion
				if (i == 1)
					cur = ValueDesc(layer, parts[0]);
			} else {
				return ValueDesc();
			}
		}
		auto linkable = LinkableValueNode::Handle::cast_dynamic(cur.get_value_node());
		if (!linkable)
			return ValueDesc();
		int idx = -1;
		for (int k = 0; k < linkable->link_count(); ++k) {
			if (linkable->link_name(k) == parts[i]) {
				idx = k;
				break;
			}
		}
		if (idx < 0)
			return ValueDesc();
		cur = ValueDesc(linkable, idx, cur);
	}
	return cur;
}

ValueNode_Animated::Handle
ensure_animated_desc(etl::handle<CanvasInterface> ci, const Layer::Handle& layer, ValueDesc& desc, const Time& seed_time)
{
	if (!desc.is_valid())
		return ValueNode_Animated::Handle();
	if (desc.is_value_node()) {
		if (auto anim = ValueNode_Animated::Handle::cast_dynamic(desc.get_value_node()))
			return anim;
		if (!ValueNode_Const::Handle::cast_dynamic(desc.get_value_node()))
			return ValueNode_Animated::Handle();
	}

	const ValueBase current_val = desc.get_value(seed_time);
	ValueNode_Animated::Handle anim = ValueNode_Animated::create(current_val.get_type());
	if (!anim)
		return ValueNode_Animated::Handle();

	Action::Handle act;
	if (desc.parent_is_layer()) {
		act = Action::create("LayerParamConnect");
		if (!act)
			return ValueNode_Animated::Handle();
		act->set_param("canvas", Canvas::Handle(layer->get_canvas()));
		act->set_param("canvas_interface", ci);
		act->set_param("layer", layer);
		act->set_param("param", desc.get_param_name());
		act->set_param("value_node", ValueNode::Handle(anim));
	} else if (desc.parent_is_linkable_value_node()) {
		act = Action::create("ValueNodeLinkConnect");
		if (!act)
			return ValueNode_Animated::Handle();
		act->set_param("canvas", Canvas::Handle(layer->get_canvas()));
		act->set_param("canvas_interface", ci);
		act->set_param("parent_value_node", desc.get_parent_value_node());
		act->set_param("index", desc.get_index());
		act->set_param("value_node", ValueNode::Handle(anim));
	} else {
		return ValueNode_Animated::Handle();
	}

	if (!perform(ci, act))
		return ValueNode_Animated::Handle();

	return anim;
}

ValueBase
compute_additive_value(
	const ValueBase& base_pose,
	const ValueBase& first_val,
	const ValueBase& last_val,
	const ValueBase& sample_val,
	int cycle_index)
{
	const Type& t = sample_val.get_type();
	if (base_pose.get_type() != t || first_val.get_type() != t || last_val.get_type() != t)
		return sample_val;

	if (t == type_real) {
		const Real base = base_pose.get(Real());
		const Real f = first_val.get(Real());
		const Real l = last_val.get(Real());
		const Real s = sample_val.get(Real());
		return ValueBase(base + (l - f) * Real(cycle_index) + (s - f));
	}
	if (t == type_vector) {
		const Vector base = base_pose.get(Vector());
		const Vector f = first_val.get(Vector());
		const Vector l = last_val.get(Vector());
		const Vector s = sample_val.get(Vector());
		return ValueBase(base + (l - f) * Real(cycle_index) + (s - f));
	}
	if (t == type_angle) {
		const Real base = Angle::deg(base_pose.get(Angle())).get();
		const Real f = Angle::deg(first_val.get(Angle())).get();
		const Real l = Angle::deg(last_val.get(Angle())).get();
		const Real s = Angle::deg(sample_val.get(Angle())).get();
		return ValueBase(Angle::deg(base + (l - f) * Real(cycle_index) + (s - f)));
	}
	if (t == type_integer) {
		const int base = base_pose.get(int());
		const int f = first_val.get(int());
		const int l = last_val.get(int());
		const int s = sample_val.get(int());
		return ValueBase(base + (l - f) * cycle_index + (s - f));
	}
	return sample_val;
}

void
maybe_copy_missing_drawing(
	etl::handle<CanvasInterface> ci,
	const Layer::Handle& source_layer,
	const Layer::Handle& target_layer,
	const String& drawing_name)
{
	if (drawing_name.empty() || !source_layer || !target_layer)
		return;
	auto src_sw = etl::handle<Layer_Switch>::cast_dynamic(source_layer);
	auto dst_sw = etl::handle<Layer_Switch>::cast_dynamic(target_layer);
	if (!src_sw || !dst_sw || !src_sw->get_sub_canvas() || !dst_sw->get_sub_canvas())
		return;
	Canvas::Handle dst_sub = dst_sw->get_sub_canvas();
	for (auto it = dst_sub->begin(); it != dst_sub->end(); ++it) {
		if (*it && (*it)->get_description() == drawing_name)
			return; // already exists in destination Switch
	}
	Canvas::Handle src_sub = src_sw->get_sub_canvas();
	Layer::Handle found;
	for (auto it = src_sub->begin(); it != src_sub->end(); ++it) {
		if (*it && (*it)->get_description() == drawing_name) {
			found = *it;
			break;
		}
	}
	if (!found)
		return;
	synfig::GUID guid;
	Layer::Handle cloned = found->clone(dst_sub, guid);
	if (!cloned)
		return;
	cloned->set_description(drawing_name);
	Action::Handle add_act = Action::create("LayerAdd");
	if (!add_act)
		return;
	add_act->set_param("canvas", dst_sub);
	add_act->set_param("canvas_interface", ci);
	add_act->set_param("new", cloned);
	perform(ci, add_act);
}

} // namespace

Options
Options::resolved() const
{
	Options out = *this;
	switch (preset) {
	case PRESET_ALL_DRAWINGS_ATTR:
		out.paste_exposures = true;
		out.paste_position = true;
		out.paste_rotation = true;
		out.paste_scale = true;
		out.paste_skew = true;
		out.paste_deformation = true;
		out.paste_other = true;
		break;
	case PRESET_KEYFRAMES_ONLY:
		out.paste_exposures = false;
		out.paste_drawing_files = false;
		out.paste_position = true;
		out.paste_rotation = true;
		out.paste_scale = true;
		out.paste_skew = true;
		out.paste_deformation = true;
		out.paste_other = true;
		break;
	case PRESET_EXPOSURES_ONLY:
		out.paste_exposures = true;
		out.paste_position = false;
		out.paste_rotation = false;
		out.paste_scale = false;
		out.paste_skew = false;
		out.paste_deformation = false;
		out.paste_other = false;
		break;
	case PRESET_CUSTOM:
	default:
		break;
	}
	out.num_cycles = std::max(1, out.num_cycles);
	return out;
}

bool
Options::accepts(ChannelKind kind) const
{
	switch (kind) {
	case CHANNEL_EXPOSURE:    return paste_exposures;
	case CHANNEL_POSITION:    return paste_position;
	case CHANNEL_ROTATION:    return paste_rotation;
	case CHANNEL_SCALE:       return paste_scale;
	case CHANNEL_SKEW:        return paste_skew;
	case CHANNEL_DEFORMATION: return paste_deformation;
	case CHANNEL_OTHER:
	default:                  return paste_other;
	}
}

KeyframeClipboard&
synfigapp::PasteSpecial::shared_clipboard()
{
	static KeyframeClipboard instance;
	return instance;
}

KeyframeClipboard
synfigapp::PasteSpecial::copy_range(
	etl::handle<CanvasInterface> ci,
	const std::vector<Layer::Handle>& layers,
	int frame0,
	int frame1)
{
	KeyframeClipboard clip;
	if (!ci || !ci->get_canvas() || layers.empty())
		return clip;
	if (frame1 < frame0)
		std::swap(frame0, frame1);
	clip.frame0 = frame0;
	clip.frame1 = frame1;
	clip.fps = ci->get_canvas()->rend_desc().get_frame_rate();
	if (clip.fps <= 0.0f)
		clip.fps = 24.0f;

	for (const Layer::Handle& layer : layers) {
		if (!layer)
			continue;
		CopiedLayerTrack track;
		track.layer_desc = layer->get_description();
		track.layer_type = layer->get_name();
		track.source_layer = layer;

		std::set<ValueNode*> visited;
		std::vector<std::pair<String, ValueDesc>> descs;
		for (const ParamDesc& p : layer->get_param_vocab()) {
			const ValueDesc vd(layer, p.get_name());
			collect_animated_channels(layer, vd, p.get_name(), visited, descs);
		}

		for (const auto& pair : descs) {
			const String& key = pair.first;
			const ValueDesc& vd = pair.second;
			auto anim = ValueNode_Animated::Handle::cast_dynamic(vd.get_value_node());
			if (!anim)
				continue;

			CopiedChannel ch;
			ch.key = key;
			ch.kind = classify_channel(layer, key);

			for (const Waypoint& w : anim->waypoint_list()) {
				const int wf = frame_of(w.get_time(), clip.fps);
				if (wf < frame0 || wf > frame1)
					continue;
				CopiedWaypoint cw;
				cw.rel_frame = wf - frame0;
				cw.value = w.get_value();
				cw.before = w.get_before();
				cw.after = w.get_after();
				cw.tension = w.get_tension();
				cw.continuity = w.get_continuity();
				cw.bias = w.get_bias();
				cw.temporal_tension_in = w.get_temporal_tension_in();
				cw.temporal_tension_out = w.get_temporal_tension();
				ch.waypoints.push_back(cw);
			}

			// For exposures (Switch / RasterAnim), also capture the held drawing at frame0 if no explicit key lies on frame0
			if (ch.kind == CHANNEL_EXPOSURE) {
				bool has_start = false;
				for (const auto& cw : ch.waypoints)
					if (cw.rel_frame == 0) { has_start = true; break; }
				if (!has_start) {
					CopiedWaypoint cw;
					cw.rel_frame = 0;
					cw.value = (*anim)(time_of(frame0, clip.fps));
					cw.before = INTERPOLATION_CONSTANT;
					cw.after = INTERPOLATION_CONSTANT;
					ch.waypoints.push_back(cw);
				}
			}

			if (!ch.waypoints.empty()) {
				std::sort(ch.waypoints.begin(), ch.waypoints.end(),
					[](const CopiedWaypoint& a, const CopiedWaypoint& b) { return a.rel_frame < b.rel_frame; });
				track.channels.push_back(std::move(ch));
			}
		}

		// If Switch/RasterAnim has static layer_name/drawing, capture it as an exposure channel at rel_frame=0
		for (const char* exp_param : { "layer_name", "drawing" }) {
			if (!has_param(layer, exp_param))
				continue;
			bool already = false;
			for (const auto& ch : track.channels)
				if (ch.key == exp_param) { already = true; break; }
			if (!already) {
				CopiedChannel ch;
				ch.key = exp_param;
				ch.kind = CHANNEL_EXPOSURE;
				CopiedWaypoint cw;
				cw.rel_frame = 0;
				cw.value = layer->get_param(exp_param);
				cw.before = INTERPOLATION_CONSTANT;
				cw.after = INTERPOLATION_CONSTANT;
				ch.waypoints.push_back(cw);
				track.channels.push_back(std::move(ch));
			}
		}

		if (!track.channels.empty())
			clip.tracks.push_back(std::move(track));
	}

	return clip;
}

int
synfigapp::PasteSpecial::paste_special(
	etl::handle<CanvasInterface> ci,
	const std::vector<Layer::Handle>& target_layers,
	int dest_frame,
	const KeyframeClipboard& clip,
	const Options& raw_options)
{
	if (!ci || !ci->get_canvas() || !ci->get_instance() || target_layers.empty() || clip.empty())
		return 0;

	const Options opt = raw_options.resolved();
	const int span = std::max(1, clip.span_frames());
	const float fps = ci->get_canvas()->rend_desc().get_frame_rate() > 0.0f
		? ci->get_canvas()->rend_desc().get_frame_rate()
		: clip.fps;

	const String label = (opt.num_cycles > 1) ? _("Paste Cycle") : _("Paste Special");
	Action::PassiveGrouper group(ci->get_instance().get(), label);

	int written = 0;
	const size_t pair_count = std::min(target_layers.size(), clip.tracks.size());

	for (size_t ti = 0; ti < target_layers.size(); ++ti) {
		const Layer::Handle& target = target_layers[ti];
		if (!target || LayerKeys::is_effectively_locked(target))
			continue;
		// Map target i to track i (or broadcast track 0 when copying 1 track onto multiple targets)
		const CopiedLayerTrack& track = clip.tracks[ti < pair_count ? ti : 0];
		const Layer::Handle src_layer = Layer::Handle(track.source_layer);

		for (const CopiedChannel& ch : track.channels) {
			if (!opt.accepts(ch.kind) || ch.waypoints.empty())
				continue;

			const Time start_t = time_of(dest_frame, fps);
			ValueDesc dest_desc = resolve_or_create_channel(ci, target, ch.key, start_t);
			if (!dest_desc.is_valid())
				continue;

			// Capture destination base pose BEFORE mutating waypoints (used for additive paste / walk cycles)
			const ValueBase base_pose = dest_desc.get_value(start_t);
			const ValueBase first_val = ch.waypoints.front().value;
			const ValueBase last_val = ch.waypoints.back().value;

			ValueNode_Animated::Handle anim = ensure_animated_desc(ci, target, dest_desc, start_t);
			if (!anim)
				continue;

			// Optionally clear existing waypoints in the destination span
			const int total_end = dest_frame + opt.num_cycles * span - 1;
			if (opt.overwrite_range) {
				std::vector<Waypoint> to_remove;
				for (const Waypoint& existing : anim->waypoint_list()) {
					const int ef = frame_of(existing.get_time(), fps);
					if (ef >= dest_frame && ef <= total_end)
						to_remove.push_back(existing);
				}
				for (const Waypoint& rem : to_remove) {
					Action::Handle act = Action::create("WaypointRemove");
					if (!act)
						continue;
					act->set_param("canvas", Canvas::Handle(target->get_canvas()));
					act->set_param("canvas_interface", ci);
					act->set_param("value_node", ValueNode::Handle(anim));
					act->set_param("waypoint", rem);
					perform(ci, act);
				}
			}

			for (int cycle = 0; cycle < opt.num_cycles; ++cycle) {
				bool rev = false;
				switch (opt.cycle_mode) {
				case CYCLE_NORMAL:          rev = false; break;
				case CYCLE_REVERSE:         rev = true; break;
				case CYCLE_FORWARD_REVERSE: rev = (cycle % 2) == 1; break;
				case CYCLE_REVERSE_FORWARD: rev = (cycle % 2) == 0; break;
				}
				if (opt.paste_reversed)
					rev = !rev;

				for (const CopiedWaypoint& cw : ch.waypoints) {
					const int mapped_rel = rev ? (span - 1 - cw.rel_frame) : cw.rel_frame;
					const int out_frame = dest_frame + cycle * span + mapped_rel;
					const Time out_time = time_of(out_frame, fps);

					ValueBase out_val = cw.value;
					if (opt.paste_additive && ch.kind != CHANNEL_EXPOSURE)
						out_val = compute_additive_value(base_pose, first_val, last_val, cw.value, cycle);

					if (ch.kind == CHANNEL_EXPOSURE && opt.paste_drawing_files && out_val.get_type() == type_string)
						maybe_copy_missing_drawing(ci, src_layer, target, out_val.get(String()));

					Waypoint wp(out_val, out_time);
					wp.set_before(rev ? cw.after : cw.before);
					wp.set_after(rev ? cw.before : cw.after);
					wp.set_tension(cw.tension);
					wp.set_continuity(cw.continuity);
					wp.set_bias(cw.bias);
					wp.set_temporal_tension_in(rev ? cw.temporal_tension_out : cw.temporal_tension_in);
					wp.set_temporal_tension_out(rev ? cw.temporal_tension_in : cw.temporal_tension_out);

					Action::Handle act = Action::create("WaypointSetSmart");
					if (!act)
						continue;
					act->set_param("canvas", Canvas::Handle(target->get_canvas()));
					act->set_param("canvas_interface", ci);
					act->set_param("value_node", ValueNode::Handle(anim));
					act->set_param("waypoint", wp);
					if (perform(ci, act))
						++written;
				}
			}
		}
	}

	if (written == 0)
		group.cancel();
	return written;
}

int
synfigapp::PasteSpecial::create_cycle(
	etl::handle<CanvasInterface> ci,
	const std::vector<Layer::Handle>& layers,
	int frame0,
	int frame1,
	int num_cycles,
	CycleMode mode,
	bool additive,
	bool include_exposures,
	bool include_keyframes)
{
	if (!ci || layers.empty() || num_cycles < 1)
		return 0;
	if (frame1 < frame0)
		std::swap(frame0, frame1);

	const KeyframeClipboard clip = copy_range(ci, layers, frame0, frame1);
	if (clip.empty())
		return 0;

	Options opt;
	opt.preset = PRESET_CUSTOM;
	opt.paste_exposures = include_exposures;
	opt.paste_drawing_files = false;
	opt.paste_position = include_keyframes;
	opt.paste_rotation = include_keyframes;
	opt.paste_scale = include_keyframes;
	opt.paste_skew = include_keyframes;
	opt.paste_deformation = include_keyframes;
	opt.paste_other = include_keyframes;
	opt.paste_additive = additive;
	opt.num_cycles = num_cycles;
	opt.cycle_mode = mode;

	const int dest_frame = frame1 + 1;
	return paste_special(ci, layers, dest_frame, clip, opt);
}
