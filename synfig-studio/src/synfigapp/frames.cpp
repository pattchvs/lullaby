/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/frames.cpp
**	\brief Insert and remove frames in every layer of a scene.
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

#include "frames.h"

#include <set>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/keyframe.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/renddesc.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_const.h>

#include "action.h"
#include "action_system.h"
#include "canvasinterface.h"
#include "instance.h"
#include "localization.h"
#include "retime.h"
#include "xsheetmodel.h"

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

//! Some actions read the canvas in set_param, so it goes first
Action::Handle
make(etl::handle<CanvasInterface> ci, const char* name)
{
	Action::Handle action = Action::create(name);
	action->set_param("canvas", ci->get_canvas());
	action->set_param("canvas_interface", ci);
	return action;
}

bool
perform(etl::handle<CanvasInterface> ci, Action::Handle action)
{
	if (!action->is_ready())
		return false;
	return ci->get_instance()->perform_action(action);
}

//! Move a keyframe without stretching the waypoints next to it: the waypoints move on their own.
bool
move_keyframe(etl::handle<CanvasInterface> ci, Keyframe keyframe, const Time& time)
{
	const bool active = keyframe.active();
	keyframe.set_time(time);
	// An inactive keyframe does not touch the waypoints around it
	keyframe.set_active(false);
	Action::Handle action = make(ci, "KeyframeSet");
	action->set_param("keyframe", keyframe);
	if (!perform(ci, action))
		return false;
	if (!active)
		return true;
	keyframe.set_active(true);
	action = make(ci, "KeyframeSet");
	action->set_param("keyframe", keyframe);
	return perform(ci, action);
}

bool
remove_keyframe(etl::handle<CanvasInterface> ci, Keyframe keyframe)
{
	if (keyframe.active()) {
		// Disable it first, so removing it does not touch the waypoints around it
		keyframe.set_active(false);
		Action::Handle action = make(ci, "KeyframeSet");
		action->set_param("keyframe", keyframe);
		if (!perform(ci, action))
			return false;
	}
	Action::Handle action = make(ci, "KeyframeRemove");
	action->set_param("keyframe", keyframe);
	return perform(ci, action);
}

//! Times of every waypoint and activepoint of the canvas in [from, to), in canvas time.
std::set<Time>
gather_times(Canvas::Handle canvas, const Time& from, const Time& to)
{
	std::set<Time> times;
	const Time half_frame = 0.5 / canvas->rend_desc().get_frame_rate();
	for (const TimePoint& point : canvas->get_times()) {
		const Time& t = point.get_time();
		if (t >= from - half_frame && t < to - half_frame)
			times.insert(t);
	}
	return times;
}

bool
timepoints_action(etl::handle<CanvasInterface> ci, const char* name, const std::set<Time>& times, const Time* delta)
{
	if (times.empty())
		return true;
	Action::Handle action = make(ci, name);
	action->set_param("addcanvas", ci->get_canvas());
	for (const Time& t : times)
		action->set_param("addtime", t);
	if (delta)
		action->set_param("deltatime", *delta);
	return perform(ci, action);
}

bool
set_end_time(etl::handle<CanvasInterface> ci, const Time& end)
{
	RendDesc rend_desc = ci->get_canvas()->rend_desc();
	if (rend_desc.get_time_end() == end)
		return true;
	rend_desc.set_time_end(end);
	Action::Handle action = make(ci, "CanvasRendDescSet");
	action->set_param("rend_desc", rend_desc);
	return perform(ci, action);
}

//! Sound layers of the canvas and of the groups inside it
void
gather_sounds(Canvas::Handle canvas, std::vector<Layer::Handle>& sounds)
{
	for (const Layer::Handle& layer : *canvas) {
		if (layer->get_name() == "sound")
			sounds.push_back(layer);
		else if (Layer_PasteCanvas::Handle group = Layer_PasteCanvas::Handle::cast_dynamic(layer))
			if (group->get_sub_canvas() && group->get_sub_canvas()->is_inline())
				gather_sounds(group->get_sub_canvas(), sounds);
	}
}

//! Move the sounds that start at \a from or later, so they stay in sync with the animation.
bool
move_sounds(etl::handle<CanvasInterface> ci, const Time& from, const Time& delta)
{
	const Time half_frame = 0.5 / ci->get_canvas()->rend_desc().get_frame_rate();
	std::vector<Layer::Handle> sounds;
	gather_sounds(ci->get_canvas(), sounds);
	std::set<ValueNode::Handle> shared; // an exported delay moves once
	for (const Layer::Handle& sound : sounds) {
		// Not through change_value(): in Animate mode it could start an animation of the delay
		ValueBase delay = sound->get_param("delay");
		ValueNode_Const::Handle node;
		const Layer::DynamicParamList::const_iterator dynamic = sound->dynamic_param_list().find("delay");
		if (dynamic != sound->dynamic_param_list().end()) {
			node = ValueNode_Const::Handle::cast_dynamic(ValueNode::Handle(dynamic->second));
			if (!node || !shared.insert(node).second)
				continue;
			delay = node->get_value();
		}
		const Time start = delay.get(Time());
		if (start < from - half_frame)
			continue;
		delay.set(start + delta); // keeps the static flag
		Action::Handle action = make(ci, node ? "ValueNodeConstSet" : "LayerParamSet");
		if (node) {
			action->set_param("value_node", ValueNode::Handle(node));
		} else {
			action->set_param("layer", sound);
			action->set_param("param", String("delay"));
		}
		action->set_param("new_value", delay);
		if (!perform(ci, action))
			return false;
	}
	return true;
}

//! The curve of a Retime node gives frames of what comes into it, and those move too: at \a from or later by
//! \a delta, which can be negative for removed frames. Times are the ones of \a canvas.
bool
move_source_times(etl::handle<CanvasInterface> ci, Canvas::Handle canvas, const Time& from, const Time& delta, std::set<ValueNode::Handle>& done)
{
	const Time half_frame = 0.5 / ci->get_canvas()->rend_desc().get_frame_rate();
	const auto move = [&](const Time& time) {
		return time < from - half_frame ? time : std::max(from, time + delta);
	};
	for (const Layer::Handle& layer : *canvas) {
		if (const Layer_PasteCanvas::Handle group = Layer_PasteCanvas::Handle::cast_dynamic(layer)) {
			// What a timing group holds stays as it is
			if (!group->get_sub_canvas() || !group->get_sub_canvas()->is_inline() || Retime::is_retimed(layer))
				continue;
			const Time offset = layer->get_param("time_offset").get(Time());
			if (!move_source_times(ci, group->get_sub_canvas(), from + offset, delta, done))
				return false;
			continue;
		}
		if (Retime::get_curve_param(layer) != "source_time")
			continue;
		const Layer::DynamicParamList::const_iterator dynamic = layer->dynamic_param_list().find("source_time");
		Action::Handle action;
		if (dynamic == layer->dynamic_param_list().end()) {
			const ValueBase value = layer->get_param("source_time");
			const Time moved = move(value.get(Time()));
			if (moved.is_equal(value.get(Time())))
				continue;
			action = make(ci, "LayerParamSet");
			action->set_param("layer", layer);
			action->set_param("param", String("source_time"));
			action->set_param("new_value", ValueBase(moved));
		} else {
			const ValueNode_Animated::Handle curve = ValueNode_Animated::Handle::cast_dynamic(ValueNode::Handle(dynamic->second));
			if (!curve || !done.insert(curve).second)
				continue;
			bool changed = false;
			action = make(ci, "WaypointSet");
			action->set_param("value_node", ValueNode::Handle(curve));
			for (Waypoint waypoint : curve->waypoint_list()) {
				const Time time = waypoint.get_value().get(Time()), moved = move(time);
				if (moved.is_equal(time))
					continue;
				waypoint.set_value(ValueBase(moved));
				action->set_param("waypoint", waypoint);
				changed = true;
			}
			if (!changed)
				continue;
		}
		if (!perform(ci, action))
			return false;
	}
	return true;
}

bool
move_source_times(etl::handle<CanvasInterface> ci, const Time& from, const Time& delta)
{
	std::set<ValueNode::Handle> done; // an exported curve moves once
	return move_source_times(ci, ci->get_canvas(), from, delta, done);
}

} // END of anonymous namespace

bool
Frames::insert(etl::handle<CanvasInterface> ci, int frame, int count)
{
	if (!ci || !ci->get_canvas() || count <= 0)
		return false;
	Canvas::Handle canvas = ci->get_canvas();
	const float fps = canvas->rend_desc().get_frame_rate();
	if (fps <= 0)
		return false;
	const Time at = Time(frame) / fps;
	const Time delta = Time(count) / fps;
	const Time half_frame = 0.5 / fps;

	Action::PassiveGrouper group(ci->get_instance().get(), _("Insert Frames"));

	// Keyframes from the last one, so no two share a time on the way
	std::vector<Keyframe> keyframes;
	for (const Keyframe& k : canvas->keyframe_list())
		if (k.get_time() >= at - half_frame)
			keyframes.push_back(k);
	for (auto k = keyframes.rbegin(); k != keyframes.rend(); ++k)
		if (!move_keyframe(ci, *k, k->get_time() + delta)) {
			group.cancel();
			return false;
		}

	const std::set<Time> times = gather_times(canvas, at, Time::end());
	if (!timepoints_action(ci, "TimepointsMove", times, &delta)
	 || !move_source_times(ci, at, delta)
	 || !move_sounds(ci, at, delta)
	 || !XsheetModel(ci).shift_annotations(frame, count)
	 || !set_end_time(ci, canvas->rend_desc().get_time_end() + delta)) {
		group.cancel();
		return false;
	}
	return true;
}

bool
Frames::remove(etl::handle<CanvasInterface> ci, int frame, int count)
{
	if (!ci || !ci->get_canvas() || count <= 0)
		return false;
	Canvas::Handle canvas = ci->get_canvas();
	const RendDesc& rend_desc = canvas->rend_desc();
	const float fps = rend_desc.get_frame_rate();
	if (fps <= 0)
		return false;
	// Keep at least one frame in the scene
	const int first = (int)std::round(rend_desc.get_time_start() * fps);
	const int last = (int)std::round(rend_desc.get_time_end() * fps);
	frame = std::max(frame, first);
	count = std::min(count, last - frame);
	if (count <= 0)
		return false;

	const Time from = Time(frame) / fps;
	const Time to = Time(frame + count) / fps;
	const Time delta = Time(count) / fps;
	const Time minus_delta = -delta;
	const Time half_frame = 0.5 / fps;

	Action::PassiveGrouper group(ci->get_instance().get(), _("Remove Frames"));

	std::vector<Keyframe> removed, moved;
	for (const Keyframe& k : canvas->keyframe_list()) {
		if (k.get_time() < from - half_frame)
			continue;
		if (k.get_time() < to - half_frame)
			removed.push_back(k);
		else
			moved.push_back(k);
	}
	for (const Keyframe& k : removed)
		if (!remove_keyframe(ci, k)) {
			group.cancel();
			return false;
		}
	// From the first one, so no two share a time on the way
	for (const Keyframe& k : moved)
		if (!move_keyframe(ci, k, k.get_time() - delta)) {
			group.cancel();
			return false;
		}

	const std::set<Time> gone = gather_times(canvas, from, to);
	const std::set<Time> later = gather_times(canvas, to, Time::end());
	if (!timepoints_action(ci, "TimepointsDelete", gone, nullptr)
	 || !timepoints_action(ci, "TimepointsMove", later, &minus_delta)
	 || !move_source_times(ci, from, minus_delta)
	 || !move_sounds(ci, from, minus_delta)
	 || !XsheetModel(ci).shift_annotations(frame, -count)
	 || !set_end_time(ci, rend_desc.get_time_end() - delta)) {
		group.cancel();
		return false;
	}
	return true;
}
