/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/xsheetmodel.cpp
**	\brief Exposure sheet (Xsheet) data model and undo-backed edit controller.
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

#include "xsheetmodel.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <sstream>
#include <unordered_map>

#include <synfig/layers/layer_bitmap.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/layers/layer_switch.h>
#include <synfig/renddesc.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_const.h>

#include "action.h"
#include "action_system.h"
#include "artlayers.h"
#include "canvasinterface.h"
#include "instance.h"
#include "pivots.h"
#include "localization.h"

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

String trim_ws(const String& s)
{
	const size_t start = s.find_first_not_of(" \t\r\n");
	if (start == String::npos)
		return String();
	const size_t end = s.find_last_not_of(" \t\r\n");
	return s.substr(start, end - start + 1);
}

struct CollectedColumn
{
	std::vector<String> path;
	Layer::Handle layer;
	String exposure_param;
	bool is_raster_anim;
};

void collect_columns(
	const Canvas::ConstHandle& canvas,
	const std::vector<String>& prefix,
	std::set<const Canvas*>& visited,
	std::vector<CollectedColumn>& out)
{
	if (!canvas || !visited.insert(canvas.get()).second)
		return;

	for (auto it = canvas->begin(); it != canvas->end(); ++it) {
		Layer::Handle layer = *it;
		if (!layer)
			continue;

		std::vector<String> path = prefix;
		path.push_back(layer->get_description());

		if (auto sw = etl::handle<Layer_Switch>::cast_dynamic(layer)) {
			out.push_back({path, Layer::Handle(sw), "layer_name", false});
		} else if (auto bmp = Layer_Bitmap::Handle::cast_dynamic(layer)) {
			if (bmp->is_animated_raster()) {
				out.push_back({path, Layer::Handle(bmp), "drawing", true});
			}
		}

		if (auto pc = etl::handle<Layer_PasteCanvas>::cast_dynamic(layer)) {
			Canvas::ConstHandle sub = pc->get_sub_canvas();
			if (sub)
				collect_columns(sub, path, visited, out);
		}
	}
}

String join_path(const std::vector<String>& parts)
{
	String res;
	for (size_t i = 0; i < parts.size(); ++i) {
		if (i > 0)
			res += "/";
		res += parts[i];
	}
	return res;
}

std::vector<String> collect_column_drawings(const Layer::Handle& layer, bool is_raster_anim)
{
	std::vector<String> names;
	if (!layer)
		return names;
	if (is_raster_anim) {
		if (auto bmp = Layer_Bitmap::Handle::cast_dynamic(layer))
			return bmp->list_cel_names();
		return names;
	}
	auto sw = etl::handle<Layer_Switch>::cast_dynamic(layer);
	if (!sw)
		return names;
	Canvas::ConstHandle sub = sw->get_sub_canvas();
	if (!sub)
		return names;
	std::set<String> seen;
	for (auto it = sub->begin(); it != sub->end(); ++it) {
		if (!*it)
			continue;
		const String desc = (*it)->get_description();
		if (!desc.empty() && seen.insert(desc).second)
			names.push_back(desc);
	}
	return names;
}

ValueNode_Animated::Handle get_animated_param(const Layer::Handle& layer, const String& param_name)
{
	if (!layer)
		return ValueNode_Animated::Handle();
	const auto& dyn = layer->dynamic_param_list();
	auto it = dyn.find(param_name);
	if (it == dyn.end() || !it->second)
		return ValueNode_Animated::Handle();
	return ValueNode_Animated::Handle::cast_dynamic(it->second);
}

String eval_param_at(const Layer::Handle& layer, const String& param_name, const Time& t)
{
	if (!layer)
		return String();
	const auto& dyn = layer->dynamic_param_list();
	auto it = dyn.find(param_name);
	if (it != dyn.end() && it->second) {
		ValueBase v = (*it->second)(t);
		if (v.get_type() == type_string)
			return v.get(String());
	}
	ValueBase v = layer->get_param(param_name);
	if (v.get_type() == type_string)
		return v.get(String());
	return String();
}

} // anonymous namespace

String
XsheetClipboard::to_tsv() const
{
	std::ostringstream os;
	for (int r = 0; r < rows; ++r) {
		if (r > 0)
			os << '\n';
		for (int c = 0; c < cols; ++c) {
			if (c > 0)
				os << '\t';
			const XsheetClipboardCell& cell = cells[static_cast<size_t>(r * cols + c)];
			if (cell.is_key)
				os << (cell.drawing.empty() ? "-" : cell.drawing);
		}
	}
	return os.str();
}

XsheetClipboard
XsheetClipboard::from_tsv(const String& text)
{
	XsheetClipboard clip;
	if (text.empty())
		return clip;

	std::vector<std::vector<String>> raw_rows;
	std::istringstream is(text);
	String line;
	int max_cols = 0;
	while (std::getline(is, line)) {
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		std::vector<String> row;
		size_t pos = 0;
		while (true) {
			size_t tab = line.find('\t', pos);
			if (tab == String::npos) {
				row.push_back(trim_ws(line.substr(pos)));
				break;
			}
			row.push_back(trim_ws(line.substr(pos, tab - pos)));
			pos = tab + 1;
		}
		max_cols = std::max(max_cols, static_cast<int>(row.size()));
		raw_rows.push_back(std::move(row));
	}

	if (raw_rows.empty() || max_cols <= 0)
		return clip;

	clip.rows = static_cast<int>(raw_rows.size());
	clip.cols = max_cols;
	clip.cells.resize(static_cast<size_t>(clip.rows * clip.cols));
	for (int r = 0; r < clip.rows; ++r) {
		for (int c = 0; c < clip.cols; ++c) {
			XsheetClipboardCell& out = clip.cells[static_cast<size_t>(r * clip.cols + c)];
			if (c < static_cast<int>(raw_rows[r].size()) && !raw_rows[r][c].empty()) {
				out.is_key = true;
				out.drawing = raw_rows[r][c];
			} else {
				out.is_key = false;
				out.drawing.clear();
			}
		}
	}
	return clip;
}

XsheetModel::XsheetModel(etl::loose_handle<CanvasInterface> canvas_interface)
{
	set_canvas_interface(canvas_interface);
}

void
XsheetModel::set_canvas_interface(etl::loose_handle<CanvasInterface> canvas_interface)
{
	canvas_interface_ = canvas_interface;
	refresh();
}

Time
XsheetModel::time_of_frame(int frame) const
{
	const double rate = fps_ > 0.0f ? static_cast<double>(fps_) : 24.0;
	return Time(static_cast<double>(frame) / rate);
}

int
XsheetModel::frame_of_time(const Time& t) const
{
	const double rate = fps_ > 0.0f ? static_cast<double>(fps_) : 24.0;
	return static_cast<int>(std::llround(static_cast<double>(t) * rate));
}

void
XsheetModel::refresh()
{
	columns_.clear();
	fps_ = 24.0f;
	first_frame_ = 0;
	last_frame_ = 0;

	if (!canvas_interface_)
		return;
	Canvas::Handle canvas = canvas_interface_->get_canvas();
	if (!canvas)
		return;

	const RendDesc& rd = canvas->rend_desc();
	fps_ = rd.get_frame_rate() > 0.0f ? rd.get_frame_rate() : 24.0f;
	first_frame_ = frame_of_time(rd.get_time_start());
	last_frame_ = std::max(first_frame_, frame_of_time(rd.get_time_end()));

	std::vector<CollectedColumn> entries;
	std::set<const Canvas*> visited;
	collect_columns(canvas, {}, visited, entries);

	// Match T1.4 switch_columns() naming: unique short name, else full path, else Switch_N/Raster_N,
	// with #2/#3 suffix if still colliding.
	std::unordered_map<String, int> short_counts;
	for (const auto& e : entries)
		short_counts[e.path.back()]++;

	std::unordered_map<String, int> seen_names;
	columns_.reserve(entries.size());
	for (const auto& e : entries) {
		const String& short_name = e.path.back();
		const String full_path = join_path(e.path);
		String base = (!short_name.empty() && short_counts[short_name] == 1)
			? short_name
			: full_path;
		if (base.empty())
			base = (e.is_raster_anim ? "Raster_" : "Switch_") + std::to_string(columns_.size() + 1);
		const int count = ++seen_names[base];
		const String final_name = (count == 1) ? base : (base + "#" + std::to_string(count));

		XsheetColumn col;
		col.name = final_name;
		col.path = full_path;
		col.layer = e.layer;
		col.exposure_param = e.exposure_param;
		col.is_raster_anim = e.is_raster_anim;
		col.available_drawings = collect_column_drawings(e.layer, e.is_raster_anim);
		columns_.push_back(std::move(col));

		// Expand last_frame_ if existing waypoints go beyond scene end.
		if (auto anim = get_animated_param(e.layer, e.exposure_param)) {
			for (const auto& wp : anim->waypoint_list()) {
				last_frame_ = std::max(last_frame_, frame_of_time(wp.get_time()));
			}
		}
	}
}

XsheetCell
XsheetModel::cell_at(int col_index, int frame) const
{
	XsheetCell cell;
	if (col_index < 0 || col_index >= static_cast<int>(columns_.size()))
		return cell;

	const XsheetColumn& col = columns_[col_index];
	if (!col.layer)
		return cell;

	if (auto anim = get_animated_param(col.layer, col.exposure_param)) {
		const auto& wps = anim->waypoint_list();
		if (wps.empty()) {
			cell.drawing = eval_param_at(col.layer, col.exposure_param, time_of_frame(frame));
			cell.is_key = (frame == first_frame_);
			return cell;
		}

		// Map waypoints by frame (sorted ascending).
		std::map<int, String> by_frame;
		for (const auto& wp : wps) {
			const int f = frame_of_time(wp.get_time());
			const ValueBase v = wp.get_value(wp.get_time());
			by_frame[f] = (v.get_type() == type_string) ? v.get(String()) : String();
		}

		auto exact = by_frame.find(frame);
		if (exact != by_frame.end()) {
			cell.is_key = true;
			cell.drawing = exact->second;
			return cell;
		}

		// Find most recent waypoint strictly before `frame`.
		auto upper = by_frame.upper_bound(frame);
		if (upper != by_frame.begin()) {
			--upper;
			cell.is_key = false;
			cell.drawing = upper->second;
		} else {
			// Before the first waypoint, Synfig holds the first waypoint's value.
			cell.is_key = false;
			cell.drawing = by_frame.begin()->second;
		}
		return cell;
	}

	cell.drawing = eval_param_at(col.layer, col.exposure_param, time_of_frame(frame));
	cell.is_key = (frame == first_frame_);
	return cell;
}

String
XsheetModel::normalize_drawing_input(int col_index, const String& raw) const
{
	const String trimmed = trim_ws(raw);
	if (trimmed != "-")
		return trimmed;
	if (col_index >= 0 && col_index < static_cast<int>(columns_.size())) {
		const auto& avail = columns_[col_index].available_drawings;
		if (std::find(avail.begin(), avail.end(), String("-")) != avail.end())
			return trimmed;
	}
	return String();
}

ValueNode_Animated::Handle
XsheetModel::ensure_animated_param(const Layer::Handle& layer, const String& param_name, int seed_frame)
{
	if (!layer || !canvas_interface_)
		return ValueNode_Animated::Handle();

	if (auto existing = get_animated_param(layer, param_name))
		return existing;

	auto instance = canvas_interface_->get_instance();
	Canvas::Handle canvas = canvas_interface_->get_canvas();
	if (!instance || !canvas)
		return ValueNode_Animated::Handle();

	const String initial_val = eval_param_at(layer, param_name, time_of_frame(seed_frame));
	ValueNode_Animated::Handle anim = ValueNode_Animated::create(type_string);
	if (!anim)
		return ValueNode_Animated::Handle();

	Waypoint seed_wp(ValueBase(initial_val), time_of_frame(seed_frame));
	seed_wp.set_before(INTERPOLATION_CONSTANT);
	seed_wp.set_after(INTERPOLATION_CONSTANT);
	anim->add(seed_wp);

	Action::Handle action = Action::create("LayerParamConnect");
	if (!action)
		return ValueNode_Animated::Handle();

	action->set_param("canvas", canvas);
	action->set_param("canvas_interface", canvas_interface_);
	action->set_param("layer", layer);
	action->set_param("param", param_name);
	action->set_param("value_node", ValueNode::Handle(anim));
	if (!action->is_ready() || !instance->perform_action(action))
		return ValueNode_Animated::Handle();

	return anim;
}

bool
XsheetModel::set_waypoint_at_frame(
	const ValueNode_Animated::Handle& anim,
	int frame,
	const String& drawing)
{
	if (!anim || !canvas_interface_)
		return false;
	auto instance = canvas_interface_->get_instance();
	Canvas::Handle canvas = canvas_interface_->get_canvas();
	if (!instance || !canvas)
		return false;

	const Time t = time_of_frame(frame);

	// Check if a waypoint already exists on this exact frame.
	for (const auto& existing : anim->waypoint_list()) {
		if (frame_of_time(existing.get_time()) == frame) {
			Waypoint updated(existing);
			updated.set_time(t);
			updated.set_value(ValueBase(drawing));
			updated.set_before(INTERPOLATION_CONSTANT);
			updated.set_after(INTERPOLATION_CONSTANT);

			Action::Handle action = Action::create("WaypointSet");
			if (!action)
				return false;
			action->set_param("canvas", canvas);
			action->set_param("canvas_interface", canvas_interface_);
			action->set_param("value_node", ValueNode::Handle(anim));
			action->set_param("waypoint", updated);
			return action->is_ready() && instance->perform_action(action);
		}
	}

	Waypoint wp(ValueBase(drawing), t);
	wp.set_before(INTERPOLATION_CONSTANT);
	wp.set_after(INTERPOLATION_CONSTANT);

	Action::Handle action = Action::create("WaypointAdd");
	if (!action)
		return false;
	action->set_param("canvas", canvas);
	action->set_param("canvas_interface", canvas_interface_);
	action->set_param("value_node", ValueNode::Handle(anim));
	action->set_param("waypoint", wp);
	return action->is_ready() && instance->perform_action(action);
}

bool
XsheetModel::remove_waypoint_at_frame(
	const ValueNode_Animated::Handle& anim,
	int frame,
	bool allow_blank_fallback)
{
	if (!anim || !canvas_interface_)
		return false;
	auto instance = canvas_interface_->get_instance();
	Canvas::Handle canvas = canvas_interface_->get_canvas();
	if (!instance || !canvas)
		return false;

	for (const auto& existing : anim->waypoint_list()) {
		if (frame_of_time(existing.get_time()) == frame) {
			if (anim->waypoint_list().size() <= 1) {
				if (!allow_blank_fallback)
					return true;
				return set_waypoint_at_frame(anim, frame, String());
			}
			Action::Handle action = Action::create("WaypointRemove");
			if (!action)
				return false;
			action->set_param("canvas", canvas);
			action->set_param("canvas_interface", canvas_interface_);
			action->set_param("value_node", ValueNode::Handle(anim));
			action->set_param("waypoint", existing);
			return action->is_ready() && instance->perform_action(action);
		}
	}
	return true;
}

void
XsheetModel::notify_column_changed(const Layer::Handle& layer, const String& param_name)
{
	if (!canvas_interface_ || !layer)
		return;
	// Re-apply current scene time so the canvas immediately renders the updated drawing.
	Canvas::Handle canvas = canvas_interface_->get_canvas();
	if (canvas)
		canvas->set_time(canvas_interface_->get_time());
	canvas_interface_->signal_layer_param_changed()(layer, param_name);
	canvas_interface_->signal_dirty_preview()();
}

bool
XsheetModel::set_cell(int col_index, int frame, const String& raw_drawing)
{
	if (!canvas_interface_ || col_index < 0 || col_index >= static_cast<int>(columns_.size()))
		return false;
	auto instance = canvas_interface_->get_instance();
	if (!instance)
		return false;

	const XsheetColumn& col = columns_[col_index];
	if (!col.layer)
		return false;

	const String drawing = normalize_drawing_input(col_index, raw_drawing);
	Action::PassiveGrouper group(instance.get(), _("Set Xsheet Exposure"));

	ValueNode_Animated::Handle anim = ensure_animated_param(col.layer, col.exposure_param, first_frame_);
	if (!anim) {
		group.cancel();
		return false;
	}
	if (!set_waypoint_at_frame(anim, frame, drawing)) {
		group.cancel();
		return false;
	}

	if (frame > last_frame_)
		last_frame_ = frame;
	notify_column_changed(col.layer, col.exposure_param);
	return true;
}

String
XsheetModel::add_drawing(int col_index, int frame)
{
	if (!canvas_interface_ || col_index < 0 || col_index >= column_count())
		return String();
	const Layer::Handle column_layer = columns_[col_index].layer;
	etl::handle<Layer_Switch> layer = etl::handle<Layer_Switch>::cast_dynamic(column_layer);
	Canvas::Handle canvas = layer ? layer->get_sub_canvas() : Canvas::Handle();
	if (!canvas)
		return String();

	// Next number, and the same structure as the drawings already there.
	int number = 1;
	bool has_art_layers = canvas->empty();
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		const String desc = (*it)->get_description();
		if (!desc.empty() && desc.size() < 7 && desc.find_first_not_of("0123456789") == String::npos)
			number = std::max(number, std::stoi(desc) + 1);
		Layer_PasteCanvas::Handle exposure = Layer_PasteCanvas::Handle::cast_dynamic(*it);
		has_art_layers = has_art_layers || (exposure && ArtLayers::is_exposure(exposure->get_sub_canvas()));
	}
	const String name = std::to_string(number);

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("New Drawing"));
	Layer::Handle exposure = canvas_interface_->layer_create("group", canvas);
	exposure->set_description(name);
	if (has_art_layers)
		ArtLayers::fill_exposure(exposure);
	if (!canvas_interface_->layer_add_action(exposure)) {
		group.cancel();
		return String();
	}
	refresh();
	for (int i = 0; i < column_count(); ++i)
		if (columns_[i].layer == column_layer && set_cell(i, frame, name))
			return name;
	group.cancel();
	return String();
}

int
XsheetModel::find_column(const Layer::Handle& layer) const
{
	for (Layer::Handle l = layer; l; l = Layer::Handle(l->get_parent_paste_canvas_layer()))
		for (int i = 0; i < column_count(); ++i)
			if (columns_[i].layer == l)
				return i;
	return -1;
}

std::vector<int>
XsheetModel::find_columns_inside(const Layer::Handle& layer) const
{
	std::vector<int> found;
	for (int i = 0; layer && i < column_count(); ++i)
		for (Layer::Handle l = columns_[i].layer; l; l = Layer::Handle(l->get_parent_paste_canvas_layer()))
			if (l == layer) {
				found.push_back(i);
				break;
			}
	return found;
}

std::vector<String>
XsheetModel::sorted_drawings(int col_index) const
{
	std::vector<String> names;
	if (col_index < 0 || col_index >= column_count())
		return names;
	names = columns_[col_index].available_drawings;
	auto is_digit = [](char c) { return c >= '0' && c <= '9'; };
	std::stable_sort(names.begin(), names.end(), [&](const String& a, const String& b) {
		size_t i = 0, j = 0;
		while (i < a.size() && j < b.size()) {
			if (is_digit(a[i]) && is_digit(b[j])) {
				while (i < a.size() && a[i] == '0') ++i;
				while (j < b.size() && b[j] == '0') ++j;
				size_t m = i, n = j;
				while (m < a.size() && is_digit(a[m])) ++m;
				while (n < b.size() && is_digit(b[n])) ++n;
				if (m - i != n - j)
					return m - i < n - j;
				const int order = a.compare(i, m - i, b, j, n - j);
				if (order)
					return order < 0;
				i = m;
				j = n;
			} else {
				if (a[i] != b[j])
					return (unsigned char)a[i] < (unsigned char)b[j];
				++i;
				++j;
			}
		}
		return a.size() - i < b.size() - j;
	});
	return names;
}

bool
XsheetModel::swap_drawing(int col_index, int frame, const String& drawing, bool create_key)
{
	if (!canvas_interface_ || col_index < 0 || col_index >= column_count())
		return false;
	const XsheetCell cell = cell_at(col_index, frame);
	const bool joins = !create_key && frame > first_frame_ && cell_at(col_index, frame - 1).drawing == drawing;
	if (!joins)
		return (cell.is_key && cell.drawing == drawing) || (!create_key && cell.drawing == drawing)
			|| set_cell(col_index, frame, drawing);
	return !cell.is_key || clear_cell(col_index, frame);
}

String
XsheetModel::step_drawing(int col_index, int frame, int step, bool create_key)
{
	const std::vector<String> names = sorted_drawings(col_index);
	if (names.empty())
		return String();
	const int count = int(names.size());
	const auto found = std::find(names.begin(), names.end(), cell_at(col_index, frame).drawing);
	// From an empty cell, the first step shows the first or the last drawing.
	const int current = found != names.end() ? int(found - names.begin()) : step > 0 ? -1 : 0;
	const String& name = names[((current + step)%count + count)%count];
	return swap_drawing(col_index, frame, name, create_key) ? name : String();
}

String
XsheetModel::duplicate_drawing(int col_index, int frame)
{
	if (!canvas_interface_ || col_index < 0 || col_index >= column_count())
		return String();
	const Layer::Handle column_layer = columns_[col_index].layer;
	const String source = cell_at(col_index, frame).drawing;
	etl::handle<Layer_Switch> layer = etl::handle<Layer_Switch>::cast_dynamic(column_layer);
	Canvas::Handle canvas = layer ? layer->get_sub_canvas() : Canvas::Handle();
	if (!canvas || source.empty())
		return String();
	Layer::Handle original;
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end() && !original; ++it)
		if ((*it)->get_description() == source)
			original = *it;
	if (!original)
		return String();

	const std::vector<String>& names = columns_[col_index].available_drawings;
	String name;
	for (int i = 1; name.empty() || std::find(names.begin(), names.end(), name) != names.end(); ++i)
		name = source + "_" + std::to_string(i);

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Duplicate Drawing"));
	Layer::Handle copy = original->clone(canvas, GUID());
	copy->set_description(name);
	copy->set_canvas(canvas);
	if (canvas_interface_->layer_add_action(copy)) {
		Pivots::Map pivots = Pivots::get_drawing_pivots(column_layer);
		if (pivots.count(source)) {
			pivots[name] = pivots[source];
			Pivots::set_drawing_pivots(*canvas_interface_, column_layer, pivots, Pivots::get_use(column_layer));
		}
		refresh();
		for (int i = 0; i < column_count(); ++i)
			if (columns_[i].layer == column_layer && set_cell(i, frame, name))
				return name;
	}
	group.cancel();
	return String();
}

bool
XsheetModel::rename_drawing(int col_index, const String& name, const String& raw_name)
{
	if (!canvas_interface_ || col_index < 0 || col_index >= column_count())
		return false;
	const String new_name = trim_ws(raw_name);
	const XsheetColumn column = columns_[col_index];
	etl::handle<Layer_Switch> layer = etl::handle<Layer_Switch>::cast_dynamic(column.layer);
	Canvas::Handle canvas = layer ? layer->get_sub_canvas() : Canvas::Handle();
	const std::vector<String>& names = column.available_drawings;
	if (!canvas || name.empty() || new_name.empty() || new_name == "-" || new_name == name
	 || std::find(names.begin(), names.end(), new_name) != names.end())
		return false;
	const ValueNode_Animated::Handle anim = get_animated_param(layer, column.exposure_param);
	if (!anim && layer->dynamic_param_list().count(column.exposure_param))
		return false; // chosen by something that cannot be changed here

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Rename Drawing"));
	bool ok = false;
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		if ((*it)->get_description() != name)
			continue;
		Action::Handle action = Action::create("LayerSetDesc");
		action->set_param("canvas", canvas_interface_->get_canvas());
		action->set_param("canvas_interface", canvas_interface_);
		action->set_param("layer", Layer::Handle(*it));
		action->set_param("new_description", new_name);
		ok = action->is_ready() && canvas_interface_->get_instance()->perform_action(action);
		break;
	}
	if (ok && anim) {
		const ValueNode_Animated::WaypointList waypoints = anim->waypoint_list();
		for (const Waypoint& waypoint : waypoints) {
			if (waypoint.is_static() ? waypoint.get_value().get(String()) != name : waypoint.get_value(waypoint.get_time()).get(String()) != name)
				continue;
			Waypoint updated(waypoint);
			updated.set_value(ValueBase(new_name));
			Action::Handle action = Action::create("WaypointSet");
			action->set_param("canvas", canvas_interface_->get_canvas());
			action->set_param("canvas_interface", canvas_interface_);
			action->set_param("value_node", ValueNode::Handle(anim));
			action->set_param("waypoint", updated);
			ok = action->is_ready() && canvas_interface_->get_instance()->perform_action(action) && ok;
		}
	} else if (ok && eval_param_at(layer, column.exposure_param, Time(0)) == name) {
		Action::Handle action = Action::create("LayerParamSet");
		action->set_param("canvas", canvas_interface_->get_canvas());
		action->set_param("canvas_interface", canvas_interface_);
		action->set_param("layer", column.layer);
		action->set_param("param", column.exposure_param);
		action->set_param("new_value", ValueBase(new_name));
		ok = action->is_ready() && canvas_interface_->get_instance()->perform_action(action);
	}
	Pivots::Map pivots = Pivots::get_drawing_pivots(column.layer);
	if (ok && pivots.count(name)) {
		pivots[new_name] = pivots[name];
		pivots.erase(name);
		ok = Pivots::set_drawing_pivots(*canvas_interface_, column.layer, pivots, Pivots::get_use(column.layer));
	}
	if (!ok) {
		group.cancel();
		return false;
	}
	refresh();
	notify_column_changed(column.layer, column.exposure_param);
	return true;
}

bool
XsheetModel::clear_cell(int col_index, int frame)
{
	return clear_block(col_index, col_index, frame, frame);
}

bool
XsheetModel::clear_block(int col0, int col1, int frame0, int frame1)
{
	if (!canvas_interface_ || columns_.empty())
		return false;
	auto instance = canvas_interface_->get_instance();
	if (!instance)
		return false;

	if (col0 > col1) std::swap(col0, col1);
	if (frame0 > frame1) std::swap(frame0, frame1);
	col0 = std::max(0, col0);
	col1 = std::min(static_cast<int>(columns_.size()) - 1, col1);
	if (col0 > col1)
		return false;

	Action::PassiveGrouper group(instance.get(), _("Clear Xsheet Exposure"));
	bool any_changed = false;

	for (int c = col0; c <= col1; ++c) {
		const XsheetColumn& col = columns_[c];
		if (!col.layer)
			continue;
		auto anim = get_animated_param(col.layer, col.exposure_param);
		if (!anim) {
			// Static layer: if the user clears the first frame, convert to animated blank.
			if (frame0 <= first_frame_ && frame1 >= first_frame_) {
				anim = ensure_animated_param(col.layer, col.exposure_param, first_frame_);
				if (anim && set_waypoint_at_frame(anim, first_frame_, String())) {
					notify_column_changed(col.layer, col.exposure_param);
					any_changed = true;
				}
			}
			continue;
		}

		// Collect frames in range that actually have waypoints first (avoid mutating while iterating).
		std::vector<int> frames_to_remove;
		for (const auto& wp : anim->waypoint_list()) {
			const int f = frame_of_time(wp.get_time());
			if (f >= frame0 && f <= frame1)
				frames_to_remove.push_back(f);
		}
		if (frames_to_remove.empty())
			continue;

		std::sort(frames_to_remove.begin(), frames_to_remove.end());
		frames_to_remove.erase(std::unique(frames_to_remove.begin(), frames_to_remove.end()), frames_to_remove.end());

		for (int f : frames_to_remove) {
			if (!remove_waypoint_at_frame(anim, f, true)) {
				group.cancel();
				return false;
			}
		}
		notify_column_changed(col.layer, col.exposure_param);
		any_changed = true;
	}

	if (!any_changed)
		group.cancel();
	return any_changed;
}

bool
XsheetModel::extend_hold(int col_index, int from_frame, int to_frame)
{
	if (!canvas_interface_ || col_index < 0 || col_index >= static_cast<int>(columns_.size()))
		return false;
	if (to_frame <= from_frame)
		return false;
	auto instance = canvas_interface_->get_instance();
	if (!instance)
		return false;

	const XsheetColumn& col = columns_[col_index];
	if (!col.layer)
		return false;

	const XsheetCell start_cell = cell_at(col_index, from_frame);
	const bool has_after = (to_frame < last_frame_);
	const XsheetCell after_cell = has_after ? cell_at(col_index, to_frame + 1) : XsheetCell();

	Action::PassiveGrouper group(instance.get(), _("Extend Xsheet Hold"));

	ValueNode_Animated::Handle anim = ensure_animated_param(col.layer, col.exposure_param, first_frame_);
	if (!anim) {
		group.cancel();
		return false;
	}

	// Ensure the held drawing starts cleanly at from_frame if not already a key.
	if (!start_cell.is_key) {
		if (!set_waypoint_at_frame(anim, from_frame, start_cell.drawing)) {
			group.cancel();
			return false;
		}
	}

	// Remove any intervening waypoints in (from_frame, to_frame].
	std::vector<int> intervening;
	for (const auto& wp : anim->waypoint_list()) {
		const int f = frame_of_time(wp.get_time());
		if (f > from_frame && f <= to_frame)
			intervening.push_back(f);
	}
	std::sort(intervening.begin(), intervening.end());
	intervening.erase(std::unique(intervening.begin(), intervening.end()), intervening.end());
	for (int f : intervening) {
		if (!remove_waypoint_at_frame(anim, f, false)) {
			group.cancel();
			return false;
		}
	}

	// Preserve whatever drawing was exposed at to_frame + 1 so later timing isn't clobbered.
	if (has_after && after_cell.drawing != start_cell.drawing) {
		if (!set_waypoint_at_frame(anim, to_frame + 1, after_cell.drawing)) {
			group.cancel();
			return false;
		}
	}

	if (to_frame > last_frame_)
		last_frame_ = to_frame;
	notify_column_changed(col.layer, col.exposure_param);
	return true;
}

bool
XsheetModel::fill_block(int col0, int col1, int frame0, int frame1, const String& raw_drawing)
{
	if (!canvas_interface_ || columns_.empty())
		return false;
	auto instance = canvas_interface_->get_instance();
	if (!instance)
		return false;

	if (col0 > col1) std::swap(col0, col1);
	if (frame0 > frame1) std::swap(frame0, frame1);
	col0 = std::max(0, col0);
	col1 = std::min(static_cast<int>(columns_.size()) - 1, col1);
	if (col0 > col1)
		return false;

	Action::PassiveGrouper group(instance.get(), _("Fill Xsheet Exposure"));

	for (int c = col0; c <= col1; ++c) {
		const XsheetColumn& col = columns_[c];
		if (!col.layer)
			continue;

		const String drawing = normalize_drawing_input(c, raw_drawing);
		const bool has_after = (frame1 < last_frame_);
		const XsheetCell after_cell = has_after ? cell_at(c, frame1 + 1) : XsheetCell();

		ValueNode_Animated::Handle anim = ensure_animated_param(col.layer, col.exposure_param, first_frame_);
		if (!anim) {
			group.cancel();
			return false;
		}

		if (!set_waypoint_at_frame(anim, frame0, drawing)) {
			group.cancel();
			return false;
		}

		std::vector<int> intervening;
		for (const auto& wp : anim->waypoint_list()) {
			const int f = frame_of_time(wp.get_time());
			if (f > frame0 && f <= frame1)
				intervening.push_back(f);
		}
		std::sort(intervening.begin(), intervening.end());
		intervening.erase(std::unique(intervening.begin(), intervening.end()), intervening.end());
		for (int f : intervening) {
			if (!remove_waypoint_at_frame(anim, f, false)) {
				group.cancel();
				return false;
			}
		}

		if (has_after && after_cell.drawing != drawing) {
			if (!set_waypoint_at_frame(anim, frame1 + 1, after_cell.drawing)) {
				group.cancel();
				return false;
			}
		}
		notify_column_changed(col.layer, col.exposure_param);
	}

	if (frame1 > last_frame_)
		last_frame_ = frame1;
	return true;
}

XsheetClipboard
XsheetModel::copy_block(int col0, int col1, int frame0, int frame1) const
{
	XsheetClipboard clip;
	if (columns_.empty())
		return clip;

	if (col0 > col1) std::swap(col0, col1);
	if (frame0 > frame1) std::swap(frame0, frame1);
	col0 = std::max(0, col0);
	col1 = std::min(static_cast<int>(columns_.size()) - 1, col1);
	if (col0 > col1)
		return clip;

	clip.rows = frame1 - frame0 + 1;
	clip.cols = col1 - col0 + 1;
	clip.cells.resize(static_cast<size_t>(clip.rows * clip.cols));

	for (int r = 0; r < clip.rows; ++r) {
		const int frame = frame0 + r;
		for (int c = 0; c < clip.cols; ++c) {
			const XsheetCell cell = cell_at(col0 + c, frame);
			XsheetClipboardCell& out = clip.cells[static_cast<size_t>(r * clip.cols + c)];
			// Always preserve the top row's active exposure as a key so pasting a
			// hold slice preserves the exposed drawing cleanly!
			if (r == 0 || cell.is_key) {
				out.is_key = true;
				out.drawing = cell.drawing;
			} else {
				out.is_key = false;
				out.drawing.clear();
			}
		}
	}
	return clip;
}

bool
XsheetModel::paste_block(int dest_col, int dest_frame, const XsheetClipboard& clip)
{
	if (!canvas_interface_ || clip.empty() || columns_.empty())
		return false;
	if (dest_col < 0 || dest_col >= static_cast<int>(columns_.size()))
		return false;

	auto instance = canvas_interface_->get_instance();
	if (!instance)
		return false;

	const int max_cols = std::min(clip.cols, static_cast<int>(columns_.size()) - dest_col);
	const int end_frame = dest_frame + clip.rows - 1;

	Action::PassiveGrouper group(instance.get(), _("Paste Xsheet Cells"));

	for (int c = 0; c < max_cols; ++c) {
		const int col_idx = dest_col + c;
		const XsheetColumn& col = columns_[col_idx];
		if (!col.layer)
			continue;

		const bool has_after = (end_frame < last_frame_);
		const XsheetCell after_cell = has_after ? cell_at(col_idx, end_frame + 1) : XsheetCell();

		ValueNode_Animated::Handle anim = ensure_animated_param(col.layer, col.exposure_param, first_frame_);
		if (!anim) {
			group.cancel();
			return false;
		}

		// Apply keys and clear non-key hold cells inside [dest_frame..end_frame].
		// Pass 1: set all key cells first so WaypointRemove never hits the 1-waypoint floor
		// when replacing an existing key on another row.
		for (int r = 0; r < clip.rows; ++r) {
			const XsheetClipboardCell& cell = clip.cells[static_cast<size_t>(r * clip.cols + c)];
			if (cell.is_key) {
				const String norm = normalize_drawing_input(col_idx, cell.drawing);
				if (!set_waypoint_at_frame(anim, dest_frame + r, norm)) {
					group.cancel();
					return false;
				}
			}
		}

		// Pass 2: remove any leftover waypoints on hold (non-key) rows inside the pasted block.
		for (int r = 0; r < clip.rows; ++r) {
			const XsheetClipboardCell& cell = clip.cells[static_cast<size_t>(r * clip.cols + c)];
			if (!cell.is_key) {
				if (!remove_waypoint_at_frame(anim, dest_frame + r, false)) {
					group.cancel();
					return false;
				}
			}
		}

		// Pass 3: restore what was exposed right after the pasted block.
		if (has_after) {
			const XsheetCell at_end = cell_at(col_idx, end_frame);
			if (at_end.drawing != after_cell.drawing) {
				if (!set_waypoint_at_frame(anim, end_frame + 1, after_cell.drawing)) {
					group.cancel();
					return false;
				}
			}
		}

		notify_column_changed(col.layer, col.exposure_param);
	}

	if (end_frame > last_frame_)
		last_frame_ = end_frame;
	return true;
}

String
XsheetModel::prepare_raster_frame_for_paint(
	const etl::loose_handle<CanvasInterface>& canvas_interface,
	const Layer_Bitmap::Handle& layer,
	const Time& time)
{
	if (!canvas_interface || !layer || !layer->is_animated_raster())
		return String();

	Canvas::Handle canvas = canvas_interface->get_canvas();
	if (!canvas)
		return String();

	XsheetModel model(canvas_interface);
	model.refresh();

	int col_index = -1;
	for (int i = 0; i < model.column_count(); ++i) {
		if (model.columns()[i].layer == Layer::Handle(layer)) {
			col_index = i;
			break;
		}
	}

	const int frame = model.frame_of_time(time);
	const int w = std::max(1, canvas->rend_desc().get_w());
	const int h = std::max(1, canvas->rend_desc().get_h());

	// Check if there is already an explicit key with a non-empty cel at this frame
	if (col_index >= 0) {
		const XsheetCell cell = model.cell_at(col_index, frame);
		if (cell.is_key && !cell.drawing.empty()) {
			layer->ensure_cel_surface(cell.drawing, w, h);
			return cell.drawing;
		}
	}

	// Blank frame or holding an earlier cel -> allocate a fresh blank cel at this frame!
	const String new_cel = layer->allocate_next_cel_name();
	if (!layer->ensure_cel_surface(new_cel, w, h))
		return String();

	if (col_index >= 0) {
		// If painting on a frame > first_frame with no waypoints yet, seed first_frame as blank
		// so earlier frames remain empty instead of showing the new drawing retroactively.
		const bool had_anim = bool(get_animated_param(Layer::Handle(layer), "drawing"));
		if (!had_anim && frame > model.first_frame()) {
			// Reset static param to blank before connecting animated ValueNode
			layer->set_param("drawing", ValueBase(String()));
			model.set_cell(col_index, model.first_frame(), String());
		}
		model.set_cell(col_index, frame, new_cel);
	}

	// Ensure canvas time matches the painted frame and active surface points to new_cel
	canvas->set_time(time);
	layer->ensure_cel_surface(new_cel, w, h);
	return new_cel;
}
