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
#include <random>
#include <set>
#include <locale>
#include <sstream>
#include <unordered_map>

#include <synfig/distance.h>
#include <synfig/layers/layer_bitmap.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/layers/layer_lullaby_drawing_clone.h>
#include <synfig/layers/layer_switch.h>
#include <synfig/renddesc.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_composite.h>
#include <synfig/valuenodes/valuenode_const.h>

#include "action.h"
#include "action_system.h"
#include "artlayers.h"
#include "canvasinterface.h"
#include "instance.h"
#include "main.h"
#include "nodeviewmodel.h"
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
			if (sub && !pc->is_sub_canvas_shared())
				collect_columns(sub, path, visited, out);
		}
	}
}

//! The canvas with the drawings of a Switch. Null for other layers.
Canvas::Handle drawings_of(const Layer::Handle& layer)
{
	const etl::handle<Layer_Switch> found = etl::handle<Layer_Switch>::cast_dynamic(layer);
	return found ? found->get_sub_canvas() : Canvas::Handle();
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
	const std::vector<XsheetColumn> old_columns(std::move(columns_));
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
		col.kind = e.is_raster_anim ? XsheetColumn::BITMAP : XsheetColumn::DRAWING;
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

	NodeViewModel nodes(canvas_interface_);
	for (const Layer::Handle& graph : nodes.find_node_graph_layers()) {
		nodes.set_active_layer(graph);
		const std::map<Layer::Handle, String> colors = nodes.get_layer_colors();
		for (XsheetColumn& column : columns_)
			if (NodeViewModel::find_graph_layer_of(column.layer) == graph) {
				column.in_graph = true;
				const auto found = colors.find(column.layer);
				if (found != colors.end())
					column.color = found->second;
			}
	}

	std::map<String, int> paths;
	for (XsheetColumn& column : columns_) {
		const int count = ++paths[column.path];
		column.id = count == 1 ? column.path : column.path + "#" + std::to_string(count);
	}
	follow_renamed(old_columns);
	const XsheetData data = get_data();
	for (XsheetColumn& column : columns_)
		if (!column.in_graph && data.colors.count(column.id))
			column.color = data.colors.at(column.id);
	if (extra_columns_)
		add_extra_columns();
}

namespace {

const char data_key[] = "lullaby_xsheet";
const char hidden_key[] = "lullaby_xsheet_hidden";

String escape(const String& text)
{
	String result;
	for (char c : text)
		if (c == '\\' || c == '\t' || c == '\n' || c == '\r') {
			result += '\\';
			result += c == '\t' ? 't' : c == '\n' ? 'n' : c == '\r' ? 'r' : '\\';
		} else
			result += c;
	return result;
}

//! Parts of a line, without the escapes.
std::vector<String> split_line(const String& line)
{
	std::vector<String> parts(1);
	for (size_t i = 0; i < line.size(); ++i)
		if (line[i] == '\t')
			parts.push_back(String());
		else if (line[i] == '\\' && i + 1 < line.size()) {
			const char c = line[++i];
			parts.back() += c == 't' ? '\t' : c == 'n' ? '\n' : c == 'r' ? '\r' : c;
		} else
			parts.back() += line[i];
	return parts;
}

struct FunctionParam
{
	String name;
	ValueNode_Animated::Handle node;
	bool in_pixels;
};

//! `is_place` is for the axes of a vector in scene units.
void collect_functions(const String& name, const String& link, bool is_place, const ValueNode::Handle& node, std::set<const ValueNode*>& visited, std::vector<FunctionParam>& out)
{
	if (!node || !visited.insert(node.get()).second)
		return;
	if (const ValueNode_Animated::Handle animated = ValueNode_Animated::Handle::cast_dynamic(node)) {
		const Type& type = animated->get_type();
		if (type == type_real || type == type_angle || type == type_integer || type == type_bool || type == type_vector)
			out.push_back({ name, animated, type == type_vector ? link != "scale" : is_place && type == type_real });
	} else if (const LinkableValueNode::Handle linkable = LinkableValueNode::Handle::cast_dynamic(node)) {
		const bool is_vector = linkable->get_name() == "composite" && linkable->get_type() == type_vector && link != "scale";
		for (int i = 0; i < linkable->link_count(); ++i)
			collect_functions(name + "/" + linkable->link_local_name(i), linkable->link_name(i), is_vector, linkable->get_link(i), visited, out);
	}
}

void collect_sounds(const Canvas::Handle& canvas, const String& prefix, std::set<const Canvas*>& visited, std::vector<std::pair<String, Layer::Handle> >& out)
{
	if (!canvas || !visited.insert(canvas.get()).second)
		return;
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		const String path = prefix + (*it)->get_description();
		if ((*it)->get_name() == "sound")
			out.push_back(std::make_pair(path, Layer::Handle(*it)));
		else if (Layer_PasteCanvas::Handle group = Layer_PasteCanvas::Handle::cast_dynamic(*it))
			collect_sounds(group->get_sub_canvas(), path + "/", visited, out);
	}
}

void collect_effect_layers(const Canvas::Handle& canvas, std::set<const Canvas*>& visited, std::vector<Layer::Handle>& out)
{
	if (!canvas || !visited.insert(canvas.get()).second)
		return;
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		Layer::Handle layer(*it);
		if (!layer)
			continue;
		if (NodeViewModel::is_effect_layer(layer) && !layer->dynamic_param_list().empty())
			out.push_back(layer);
		if (Layer_PasteCanvas::Handle group = Layer_PasteCanvas::Handle::cast_dynamic(layer))
			collect_effect_layers(group->get_sub_canvas(), visited, out);
	}
}

} // anonymous namespace

String
XsheetData::to_string() const
{
	String text;
	for (const auto& item : colors)
		text += "color\t" + escape(item.first) + "\t" + escape(item.second) + "\n";
	for (const auto& item : notes) {
		const String number = std::to_string(item.first);
		text += "notes\t" + number + "\t" + escape(item.second.name) + "\n";
		for (const auto& cell : item.second.text)
			text += "note\t" + number + "\t" + std::to_string(cell.first) + "\t" + escape(cell.second) + "\n";
	}
	return text;
}

XsheetData
XsheetData::from_string(const String& text)
{
	XsheetData data;
	std::istringstream stream(text);
	for (String line; std::getline(stream, line);) {
		const std::vector<String> parts = split_line(line);
		if (parts.size() >= 3 && parts[0] == "color")
			data.colors[parts[1]] = parts[2];
		else if (parts.size() >= 3 && parts[0] == "notes")
			data.notes[std::atoi(parts[1].c_str())].name = parts[2];
		else if (parts.size() >= 4 && parts[0] == "note")
			data.notes[std::atoi(parts[1].c_str())].text[std::atoi(parts[2].c_str())] = parts[3];
	}
	return data;
}

XsheetData
XsheetModel::get_data() const
{
	return canvas_interface_ ? XsheetData::from_string(canvas_interface_->get_canvas()->get_meta_data(data_key)) : XsheetData();
}

bool
XsheetModel::set_meta_data(const String& key, const String& text, const String& name)
{
	if (!canvas_interface_ || text == canvas_interface_->get_canvas()->get_meta_data(key))
		return false;
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), name);
	Action::Handle action = Action::create(text.empty() ? "CanvasMetadataErase" : "CanvasMetadataSet");
	action->set_param("canvas", canvas_interface_->get_canvas());
	action->set_param("canvas_interface", canvas_interface_);
	action->set_param("key", key);
	if (!text.empty())
		action->set_param("value", text);
	return action->is_ready() && canvas_interface_->get_instance()->perform_action(action);
}

bool
XsheetModel::set_data(const XsheetData& data, const String& name)
{
	return set_meta_data(data_key, data.to_string(), name);
}

std::set<String>
XsheetModel::get_hidden() const
{
	std::set<String> ids;
	if (canvas_interface_) {
		std::istringstream stream(canvas_interface_->get_canvas()->get_meta_data(hidden_key));
		for (String line; std::getline(stream, line);)
			ids.insert(split_line(line).front());
	}
	return ids;
}

static String join_ids(const std::set<String>& ids)
{
	String text;
	for (const String& id : ids)
		text += escape(id) + "\n";
	return text;
}

void
XsheetModel::set_hidden(const std::set<String>& ids)
{
	set_meta_data(hidden_key, join_ids(ids), _("Show or Hide Columns"));
}

//! Layers have no number in the file, so the data goes by their names. When one changes, the data changes too.
void
XsheetModel::follow_renamed(const std::vector<XsheetColumn>& old)
{
	std::map<String, String> renamed;
	for (const XsheetColumn& before : old)
		for (const XsheetColumn& column : columns_)
			if (before.layer && before.layer == column.layer && before.id != column.id)
				renamed[before.id] = column.id;
	if (renamed.empty())
		return;
	auto new_id = [&](const String& id) { return renamed.count(id) ? renamed[id] : id; };
	XsheetData data = get_data();
	std::map<String, String> colors;
	for (const auto& item : data.colors)
		colors[new_id(item.first)] = item.second;
	if (colors != data.colors) {
		data.colors = colors;
		canvas_interface_->get_canvas()->set_meta_data(data_key, data.to_string());
	}
	std::set<String> hidden;
	for (const String& id : get_hidden())
		hidden.insert(new_id(id));
	// Without an undo step: the undo of the new name brings it here again.
	if (hidden != get_hidden())
		canvas_interface_->get_canvas()->set_meta_data(hidden_key, join_ids(hidden));
}

void
XsheetModel::add_extra_columns()
{
	for (const auto& item : get_data().notes) {
		XsheetColumn column;
		column.kind = XsheetColumn::ANNOTATION;
		column.name = column.path = item.second.name;
		column.note = item.first;
		column.id = "note:" + std::to_string(item.first);
		columns_.push_back(column);
	}
	std::vector<std::pair<String, Layer::Handle> > sounds;
	std::set<const Canvas*> canvases;
	collect_sounds(canvas_interface_->get_canvas(), String(), canvases, sounds);
	for (const auto& item : sounds) {
		XsheetColumn column;
		column.kind = XsheetColumn::SOUND;
		column.name = item.second->get_description().empty() ? String(_("Sound")) : item.second->get_description();
		column.path = item.first;
		column.id = "sound:" + item.first;
		column.source = item.second;
		columns_.push_back(column);
	}
	std::vector<Layer::Handle> all_func_layers = function_layers_;
	{
		std::set<const Canvas*> eff_canvases;
		std::vector<Layer::Handle> eff_layers;
		collect_effect_layers(canvas_interface_->get_canvas(), eff_canvases, eff_layers);
		for (size_t i = 0; i < eff_layers.size(); ++i) {
			if (std::find(all_func_layers.begin(), all_func_layers.end(), eff_layers[i]) == all_func_layers.end())
				all_func_layers.push_back(eff_layers[i]);
		}
	}
	for (const Layer::Handle& layer : all_func_layers) {
		if (!layer || !layer->get_canvas())
			continue;
		std::vector<FunctionParam> functions;
		std::set<const ValueNode*> visited;
		for (const auto& param : layer->dynamic_param_list())
			collect_functions(layer->get_param_local_name(param.first), param.first, false, ValueNode::Handle(param.second), visited, functions);
		for (const FunctionParam& function : functions) {
			XsheetColumn column;
			column.kind = XsheetColumn::FUNCTION;
			// The columns are narrow: "Offset/X-Axis" and not "Transformation/Offset/X-Axis"
			column.name = function.name.substr(function.name.find('/') + 1);
			column.path = layer->get_description() + "/" + function.name;
			column.id = "function:" + column.path;
			column.source = layer;
			column.function = function.node;
			column.in_pixels = function.in_pixels;
			columns_.push_back(column);
		}
	}
}

String
XsheetModel::function_text(const XsheetColumn& column, const ValueBase& value) const
{
	const Type& type = value.get_type();
	if (type == type_integer)
		return std::to_string(value.get(int()));
	if (type == type_bool)
		return value.get(bool()) ? "1" : "0";
	std::ostringstream out;
	out.imbue(std::locale::classic());
	auto add = [&out](Real x) { out << std::round(x*100.0)/100.0 + 0.0; }; // no -0
	const RendDesc& desc = canvas_interface_->get_canvas()->rend_desc();
	auto shown = [&](Real x) { return column.in_pixels ? Distance(x, Distance::SYSTEM_UNITS).get(Distance::SYSTEM_PIXELS, desc) : x; };
	if (type == type_real)
		add(shown(value.get(Real())));
	else if (type == type_angle)
		add(Angle::deg(value.get(Angle())).get());
	else if (type == type_vector) {
		const Vector v = value.get(Vector());
		for (int i = 0; i < 2; ++i) {
			if (i)
				out << ' ';
			add(shown(v[i]));
		}
	}
	return out.str();
}

bool
XsheetModel::set_function_cell(const XsheetColumn& column, int frame, const String& text)
{
	String clean(text);
	std::replace(clean.begin(), clean.end(), ',', '.');
	std::istringstream in(clean);
	in.imbue(std::locale::classic());
	Real x = 0.0, y = 0.0;
	if (!(in >> x))
		return false;
	const RendDesc& desc = canvas_interface_->get_canvas()->rend_desc();
	auto stored = [&](Real x) { return column.in_pixels ? Distance(x, Distance::SYSTEM_PIXELS).get(Distance::SYSTEM_UNITS, desc) : x; };
	const Type& type = column.function->get_type();
	ValueBase value;
	if (type == type_integer)
		value = ValueBase(int(std::lround(x)));
	else if (type == type_bool)
		value = ValueBase(x != 0.0);
	else if (type == type_real)
		value = ValueBase(stored(x));
	else if (type == type_angle)
		value = ValueBase(Angle(Angle::deg(x)));
	else if (in >> y)
		value = ValueBase(Vector(stored(x), stored(y)));
	else
		return false;

	const Time time = time_of_frame(frame);
	Waypoint waypoint(value, time);
	const char* name = "WaypointAdd";
	for (const Waypoint& existing : column.function->waypoint_list())
		if (frame_of_time(existing.get_time()) == frame) {
			waypoint = existing;
			waypoint.set_value(value);
			name = "WaypointSet";
		}
	if (String(name) == "WaypointAdd") {
		waypoint.set_before(Main::get_interpolation());
		waypoint.set_after(Main::get_interpolation());
	}
	Action::Handle action = Action::create(name);
	action->set_param("canvas", canvas_interface_->get_canvas());
	action->set_param("canvas_interface", canvas_interface_);
	action->set_param("value_node", ValueNode::Handle(column.function));
	action->set_param("waypoint", waypoint);
	return action->is_ready() && canvas_interface_->get_instance()->perform_action(action);
}

bool
XsheetModel::clear_extra_cells(const XsheetColumn& column, int frame0, int frame1)
{
	if (column.kind == XsheetColumn::ANNOTATION) {
		XsheetData data = get_data();
		std::map<int, String>& text = data.notes[column.note].text;
		text.erase(text.lower_bound(frame0), text.upper_bound(frame1));
		return set_data(data, _("Edit Annotation"));
	}
	if (!column.function)
		return false;
	std::vector<int> frames;
	for (const Waypoint& waypoint : column.function->waypoint_list()) {
		const int frame = frame_of_time(waypoint.get_time());
		if (frame >= frame0 && frame <= frame1)
			frames.push_back(frame);
	}
	bool changed = false;
	for (int frame : frames) // the last key stays
		if (column.function->waypoint_list().size() > 1)
			changed = remove_waypoint_at_frame(column.function, frame, false) || changed;
	return changed;
}

XsheetCell
XsheetModel::cell_at(int col_index, int frame) const
{
	XsheetCell cell;
	if (col_index < 0 || col_index >= static_cast<int>(columns_.size()))
		return cell;

	const XsheetColumn& col = columns_[col_index];
	if (col.kind == XsheetColumn::ANNOTATION) {
		const XsheetData data = get_data();
		const auto note = data.notes.find(col.note);
		if (note != data.notes.end() && note->second.text.count(frame)) {
			cell.drawing = note->second.text.at(frame);
			cell.is_key = true;
		}
		return cell;
	}
	if (col.function) {
		cell.drawing = function_text(col, (*col.function)(time_of_frame(frame)));
		for (const Waypoint& waypoint : col.function->waypoint_list())
			cell.is_key = cell.is_key || frame_of_time(waypoint.get_time()) == frame;
		return cell;
	}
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
	if (col.kind == XsheetColumn::ANNOTATION) {
		if (trim_ws(raw_drawing).empty())
			return clear_extra_cells(col, frame, frame);
		XsheetData data = get_data();
		data.notes[col.note].text[frame] = raw_drawing;
		return set_data(data, _("Edit Annotation"));
	}
	if (col.function)
		return set_function_cell(col, frame, raw_drawing);
	if (!col.layer)
		return false;

	const String drawing = normalize_drawing_input(col_index, raw_drawing);
	const XsheetCell old = cell_at(col_index, frame);
	if (old.is_key && old.drawing == drawing && get_animated_param(col.layer, col.exposure_param))
		return true; // no empty undo step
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

bool XsheetModel::extend_previous_drawing = false;

XsheetCells
XsheetModel::read_cells(int col_index) const
{
	XsheetCells cells;
	if (col_index < 0 || col_index >= column_count() || !columns_[col_index].layer)
		return cells;
	const XsheetColumn& column = columns_[col_index];
	cells.resize(std::max(1, frame_count()));
	const ValueNode_Animated::Handle anim = get_animated_param(column.layer, column.exposure_param);
	if (!anim || anim->waypoint_list().empty()) {
		for (XsheetCell& cell : cells)
			cell.drawing = eval_param_at(column.layer, column.exposure_param, time_of_frame(first_frame_));
	} else {
		std::map<int, String> keys;
		for (const Waypoint& waypoint : anim->waypoint_list())
			keys[frame_of_time(waypoint.get_time())] = waypoint.get_value(waypoint.get_time()).get(String());
		String drawing = keys.begin()->second;
		std::map<int, String>::const_iterator next = keys.begin();
		for (int i = 0; i < int(cells.size()); ++i) {
			for (; next != keys.end() && next->first <= first_frame_ + i; ++next) {
				drawing = next->second;
				cells[i].is_key = next->first == first_frame_ + i;
			}
			cells[i].drawing = drawing;
		}
	}
	cells.front().is_key = true;
	return cells;
}

bool
XsheetModel::write_cells(const std::map<int, XsheetCells>& columns, const String& name)
{
	if (!canvas_interface_)
		return false;
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), name);
	bool changed = false;
	for (const auto& item : columns) {
		if (item.first < 0 || item.first >= column_count() || item.second.empty())
			continue;
		const XsheetColumn column = columns_[item.first];
		const XsheetCells old = read_cells(item.first);
		std::vector<int> set, remove;
		for (int i = 0; i < int(std::max(old.size(), item.second.size())); ++i) {
			const bool was_key = i < int(old.size()) && old[i].is_key;
			const bool is_key = i < int(item.second.size()) && (i == 0 || item.second[i].is_key);
			if (is_key && !(was_key && old[i].drawing == item.second[i].drawing))
				set.push_back(i);
			else if (!is_key && was_key)
				remove.push_back(i);
		}
		if (set.empty() && remove.empty())
			continue;
		const ValueNode_Animated::Handle anim = ensure_animated_param(column.layer, column.exposure_param, first_frame_);
		bool ok = bool(anim);
		for (int i : set)
			ok = ok && set_waypoint_at_frame(anim, first_frame_ + i, item.second[i].drawing);
		for (int i : remove)
			ok = ok && remove_waypoint_at_frame(anim, first_frame_ + i, false);
		if (!ok) {
			group.cancel();
			return false;
		}
		notify_column_changed(column.layer, column.exposure_param);
		changed = true;
	}
	if (changed)
		refresh();
	return changed;
}

namespace {

//! A cell with another drawing than the one before it starts an exposure.
void mark_change(XsheetCells& cells, int i)
{
	if (i > 0 && i < int(cells.size()) && cells[i].drawing != cells[i - 1].drawing)
		cells[i].is_key = true;
}

int exposure_start(const XsheetCells& cells, int i)
{
	while (i > 0 && !cells[i].is_key)
		--i;
	return i;
}

int exposure_end(const XsheetCells& cells, int i)
{
	while (i + 1 < int(cells.size()) && !cells[i + 1].is_key)
		++i;
	return i;
}

void insert_cells(XsheetCells& cells, int i, int count, const XsheetCell& cell)
{
	cells.insert(cells.begin() + i, count, cell);
	mark_change(cells, i + count);
}

void erase_cells(XsheetCells& cells, int first, int last)
{
	const String drawing = cells.back().drawing;
	cells.erase(cells.begin() + first, cells.begin() + last + 1);
	if (cells.empty()) {
		cells.resize(1);
		cells.front().drawing = drawing;
	}
	mark_change(cells, first);
}

//! First cells of the exposures that touch a range, from the last to the first.
std::vector<int> exposures_in(const XsheetCells& cells, int first, int last)
{
	std::vector<int> starts;
	for (int i = last; i >= first; i = starts.back() - 1)
		starts.push_back(exposure_start(cells, i));
	return starts;
}

void resize_exposure(XsheetCells& cells, int start, int length)
{
	const int end = exposure_end(cells, start);
	const int old = end - start + 1;
	XsheetCell hold;
	hold.drawing = cells[start].drawing;
	// The last drawing already holds to the end.
	if (end + 1 == int(cells.size()) && length > 0)
		return;
	if (length > old)
		insert_cells(cells, end + 1, length - old, hold);
	else if (length < old)
		erase_cells(cells, start + std::max(0, length), end);
}

//! The number of a name such as "12", or -1.
int number_of(const String& name)
{
	return !name.empty() && name.size() < 7 && name.find_first_not_of("0123456789") == String::npos ? std::stoi(name) : -1;
}

} // anonymous namespace

bool
XsheetModel::edit_block(const XsheetBlock& block, const String& name, const CellEdit& edit)
{
	std::map<int, XsheetCells> columns;
	for (int column : skip_synced(block.columns)) {
		XsheetCells cells = read_cells(column);
		const int first = block.frame0 - first_frame_;
		const int last = std::min(block.frame1 - first_frame_, int(cells.size()) - 1);
		if (cells.empty() || first < 0 || first > last)
			continue;
		const size_t size = cells.size();
		edit(cells, first, last, column);
		// Do not make the scene longer only to hold the last drawing.
		while (cells.size() > size && !cells.back().is_key)
			cells.pop_back();
		columns[column] = cells;
	}
	return write_cells(columns, name);
}

bool
XsheetModel::insert_blank(const XsheetBlock& block)
{
	return edit_block(block, _("Insert Blank Cells"), [](XsheetCells& cells, int first, int last, int) {
		XsheetCell blank;
		insert_cells(cells, first, last - first + 1, blank);
		mark_change(cells, first);
	});
}

bool
XsheetModel::clear_and_pull(const XsheetBlock& block)
{
	return edit_block(block, _("Clear Exposure and Pull"), [](XsheetCells& cells, int first, int last, int) {
		erase_cells(cells, first, last);
	});
}

bool
XsheetModel::clear_exposures(const XsheetBlock& block)
{
	return edit_block(block, _("Clear Exposure"), [](XsheetCells& cells, int first, int last, int) {
		const int end = exposure_end(cells, last);
		for (int i = exposure_start(cells, first); i <= end; ++i) {
			cells[i].drawing.clear();
			cells[i].is_key = i > 0 && !cells[i - 1].drawing.empty();
		}
	});
}

bool
XsheetModel::change_exposure(const XsheetBlock& block, int delta)
{
	return edit_block(block, delta > 0 ? _("Increase Exposure") : _("Decrease Exposure"), [delta](XsheetCells& cells, int first, int last, int) {
		for (int start : exposures_in(cells, first, last))
			resize_exposure(cells, start, exposure_end(cells, start) - start + 1 + delta);
	});
}

bool
XsheetModel::set_exposure(const XsheetBlock& block, int length)
{
	return length > 0 && edit_block(block, _("Set Exposure"), [length](XsheetCells& cells, int first, int last, int) {
		for (int start : exposures_in(cells, first, last))
			resize_exposure(cells, start, length);
	});
}

bool
XsheetModel::move_exposure_end(int col_index, int frame, int new_end, bool ripple)
{
	XsheetBlock block;
	block.columns.assign(1, col_index);
	block.frame0 = block.frame1 = frame;
	const int to = new_end - first_frame_;
	return edit_block(block, _("Set Exposure"), [to, ripple](XsheetCells& cells, int first, int, int) {
		const int start = exposure_start(cells, first), end = exposure_end(cells, start);
		if (to < start || to == end || end + 1 >= int(cells.size()))
			return;
		if (ripple) {
			resize_exposure(cells, start, to - start + 1);
			return;
		}
		const XsheetCell next = cells[end + 1];
		XsheetCell hold;
		if (to > end) {
			hold.drawing = cells[start].drawing;
			// What was there goes on after the new end.
			if (to + 1 < int(cells.size()))
				cells[to + 1].is_key = true;
			for (int i = end + 1; i <= to && i < int(cells.size()); ++i)
				cells[i] = hold;
		} else {
			hold.drawing = next.drawing;
			for (int i = to + 1; i <= end + 1; ++i)
				cells[i] = hold;
			cells[to + 1].is_key = true;
		}
	});
}

std::vector<XsheetModel::Drawing>
XsheetModel::find_unused_drawings() const
{
	std::vector<Drawing> unused;
	std::set<const Canvas*> done;
	for (int i = 0; i < column_count(); ++i) {
		const Canvas::Handle canvas = drawings_of(columns_[i].layer);
		if (!canvas || !done.insert(canvas.get()).second)
			continue;
		std::vector<int> columns = cloned_columns(i);
		columns.push_back(i);
		std::set<String> used;
		bool known = true;
		for (int column : columns) {
			const Layer::Handle& layer = columns_[column].layer;
			const ValueNode_Animated::Handle anim = get_animated_param(layer, "layer_name");
			// Something else picks the drawing, such as a controller, or the place in the list does.
			known = known && (anim || !layer->dynamic_param_list().count("layer_name"))
				&& !layer->dynamic_param_list().count("layer_depth") && layer->get_param("layer_depth").get(int()) < 0;
			if (!known)
				break;
			if (!anim)
				used.insert(layer->get_param("layer_name").get(String()));
			else
				for (const Waypoint& waypoint : anim->waypoint_list())
					used.insert(waypoint.get_value(waypoint.get_time()).get(String()));
		}
		if (known)
			for (const String& name : sorted_drawings(i))
				if (!used.count(name))
					unused.push_back(Drawing(columns_[i].layer, name));
	}
	return unused;
}

bool
XsheetModel::delete_unused_drawings(const std::vector<Drawing>& drawings)
{
	if (!canvas_interface_ || drawings.empty())
		return false;
	const std::vector<Drawing> unused = find_unused_drawings();
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Delete Unused Drawings"));
	bool changed = false;
	for (const Drawing& drawing : drawings) {
		const Canvas::Handle canvas = drawings_of(drawing.first);
		if (!canvas || std::find(unused.begin(), unused.end(), drawing) == unused.end())
			continue;
		std::vector<Layer::Handle> layers;
		for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it)
			if ((*it)->get_description() == drawing.second)
				layers.push_back(*it);
		for (const Layer::Handle& layer : layers) {
			Action::Handle action = Action::create("LayerRemove");
			action->set_param("canvas", layer->get_canvas());
			action->set_param("canvas_interface", canvas_interface_);
			action->set_param("layer", layer);
			if (!action->is_ready() || !canvas_interface_->get_instance()->perform_action(action)) {
				group.cancel();
				refresh();
				return false;
			}
			changed = true;
		}
		std::vector<int> columns = cloned_columns(index_of(drawing.first));
		columns.push_back(index_of(drawing.first));
		for (int column : columns) {
			const Layer::Handle layer = columns_[column].layer;
			Pivots::Map pivots = Pivots::get_drawing_pivots(layer);
			if (pivots.erase(drawing.second))
				Pivots::set_drawing_pivots(*canvas_interface_, layer, pivots, Pivots::get_use(layer));
		}
	}
	refresh();
	return changed;
}

bool
XsheetModel::extend_exposure(const XsheetBlock& block, int to_frame, bool insert)
{
	const int to = to_frame - first_frame_;
	return edit_block(block, _("Extend Exposure"), [to, insert](XsheetCells& cells, int first, int, int) {
		XsheetCell hold;
		hold.drawing = cells[first].drawing;
		if (insert) {
			const int end = exposure_end(cells, first);
			if (to > end && end + 1 < int(cells.size()))
				insert_cells(cells, end + 1, to - end, hold);
			return;
		}
		for (int i = first + 1; i <= to && i < int(cells.size()); ++i)
			cells[i] = hold;
		mark_change(cells, to + 1);
	});
}

bool
XsheetModel::fill_block_with(const XsheetBlock& block, const XsheetFill& options, const Filler& filler, const String& name)
{
	return edit_block(block, name, [&](XsheetCells& cells, int first, int last, int column) {
		if (options.insert)
			insert_cells(cells, first, last - first + 1, XsheetCell());
		const int hold = std::max(1, options.hold);
		XsheetCell cell;
		int end = last;
		for (int i = first; i <= last; ++i) {
			const String before = cell.drawing;
			if ((i - first)%hold == 0 && !filler(column, (i - first)/hold, cell.drawing)) {
				end = i - 1;
				break;
			}
			cell.is_key = i == first || cell.drawing != before;
			cells[i] = cell;
		}
		if (end < first)
			return;
		mark_change(cells, end + 1);
		if (options.key_after && end + 1 < int(cells.size()))
			cells[end + 1].is_key = true;
	});
}

bool
XsheetModel::fill(const XsheetBlock& block, const String& raw_drawing, const XsheetFill& options)
{
	return fill_block_with(block, options, [&](int column, int, String& drawing) {
		drawing = normalize_drawing_input(column, raw_drawing);
		return true;
	}, _("Fill Selection"));
}

bool
XsheetModel::fill_sequence(const XsheetBlock& block, const XsheetSequence& options)
{
	if (!canvas_interface_)
		return false;
	auto get_name = [&](int column, int step, String& drawing) {
		if (options.cycle > 0)
			step %= options.cycle;
		const int start = number_of(options.start);
		if (start >= 0) {
			const int number = start + step*options.increment;
			if (number < 0)
				return false;
			drawing = std::to_string(number);
			if (int(drawing.size()) < options.padding)
				drawing.insert(0, options.padding - drawing.size(), '0');
			return true;
		}
		const std::vector<String> names = sorted_drawings(column);
		const std::vector<String>::const_iterator it = std::find(names.begin(), names.end(), options.start);
		const int index = int(it - names.begin()) + step*options.increment;
		if (it == names.end() || index < 0 || index >= int(names.size()))
			return false;
		drawing = names[index];
		return true;
	};

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Sequence Fill"));
	if (options.create_missing) {
		const int steps = (block.frame1 - block.frame0)/std::max(1, options.hold) + 1;
		for (int column : block.columns) {
			std::set<String> missing;
			String drawing;
			for (int step = 0; step < steps && get_name(column, step, drawing); ++step)
				missing.insert(drawing);
			for (const String& name : columns_[column].available_drawings)
				missing.erase(name);
			if (columns_[column].is_raster_anim)
				continue;
			for (const String& name : missing)
				if (!create_drawing(column, name)) {
					group.cancel();
					return false;
				}
		}
		refresh();
	}
	return fill_block_with(block, options, get_name, _("Sequence Fill"));
}

bool
XsheetModel::fill_random(const XsheetBlock& block, const String& first, const String& last, const XsheetFill& options)
{
	std::mt19937 random((std::random_device())());
	std::map<int, std::vector<String> > choices;
	for (int column : block.columns) {
		const std::vector<String> names = sorted_drawings(column);
		std::vector<String>::const_iterator a = first.empty() ? names.begin() : std::find(names.begin(), names.end(), first);
		std::vector<String>::const_iterator b = last.empty() ? names.end() : std::find(names.begin(), names.end(), last);
		if (!last.empty() && b != names.end())
			++b;
		if (a < b)
			choices[column].assign(a, b);
	}
	return fill_block_with(block, options, [&](int column, int, String& drawing) {
		const std::vector<String>& names = choices[column];
		if (names.empty())
			return false;
		// The same drawing twice would look like a longer hold.
		const std::vector<String>::const_iterator current = std::find(names.begin(), names.end(), drawing);
		const bool skip = current != names.end() && names.size() > 1;
		size_t i = std::uniform_int_distribution<size_t>(0, names.size() - (skip ? 2 : 1))(random);
		if (skip && i >= size_t(current - names.begin()))
			++i;
		drawing = names[i];
		return true;
	}, _("Fill Cells Randomly"));
}

bool
XsheetModel::fill_empty(const XsheetBlock& block)
{
	return edit_block(block, _("Fill Empty Cells"), [](XsheetCells& cells, int first, int last, int) {
		for (int i = std::max(1, first); i <= last; ++i)
			if (cells[i].drawing.empty() && !cells[i - 1].drawing.empty()) {
				cells[i].drawing = cells[i - 1].drawing;
				cells[i].is_key = false;
			}
		mark_change(cells, last + 1);
	});
}

bool
XsheetModel::add_keys(const XsheetBlock& block)
{
	return edit_block(block, _("Add Key Exposure"), [](XsheetCells& cells, int first, int last, int) {
		for (int i = first; i <= last; ++i)
			cells[i].is_key = true;
	});
}

bool
XsheetModel::remove_keys(const XsheetBlock& block)
{
	return edit_block(block, _("Remove Key Exposure"), [](XsheetCells& cells, int first, int last, int) {
		for (int i = std::max(1, first); i <= last; ++i)
			cells[i].is_key = cells[i].drawing != cells[i - 1].drawing;
	});
}

bool
XsheetModel::move_cells(const XsheetBlock& block, const std::vector<int>& columns, int to_frame, bool insert, bool copy)
{
	const int first = block.frame0 - first_frame_;
	const int count = block.frame1 - block.frame0 + 1;
	const int to = std::max(0, to_frame - first_frame_);
	if (first < 0 || count < 1 || block.frame1 > last_frame_ || (!copy && to == first && columns == block.columns))
		return false;
	std::map<int, XsheetCells> edited, taken;
	for (int column : block.columns) {
		XsheetCells& cells = edited[column] = read_cells(column);
		if (cells.empty())
			return false;
		taken[column].assign(cells.begin() + first, cells.begin() + first + count);
		taken[column].front().is_key = true;
		if (copy)
			continue;
		if (insert) {
			erase_cells(cells, first, first + count - 1);
		} else {
			for (int i = first; i < first + count; ++i)
				cells[i] = XsheetCell();
			mark_change(cells, first);
			mark_change(cells, first + count);
		}
	}
	for (size_t c = 0; c < block.columns.size() && c < columns.size(); ++c) {
		if (columns[c] < 0 || columns[c] >= column_count() || !columns_[columns[c]].layer)
			continue;
		if (!edited.count(columns[c]))
			edited[columns[c]] = read_cells(columns[c]);
		XsheetCells& cells = edited[columns[c]];
		const XsheetCells& block_cells = taken[block.columns[c]];
		const size_t size = std::max(cells.size(), size_t(frame_count()));
		XsheetCell hold;
		hold.drawing = cells.back().drawing;
		if (int(cells.size()) < to + (insert ? 0 : count))
			cells.resize(to + (insert ? 0 : count), hold);
		if (insert)
			cells.insert(cells.begin() + to, block_cells.begin(), block_cells.end());
		else
			std::copy(block_cells.begin(), block_cells.end(), cells.begin() + to);
		mark_change(cells, to + count);
		while (cells.size() > size && !cells.back().is_key)
			cells.pop_back();
	}
	return write_cells(edited, copy ? _("Copy Cells") : _("Move Cells"));
}

bool
XsheetModel::step_block(const XsheetBlock& block, int step)
{
	if (!canvas_interface_)
		return false;
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Swap Drawing"));
	bool changed = false;
	for (int column : skip_synced(block.columns)) {
		const std::vector<String> names = sorted_drawings(column);
		if (names.empty())
			continue;
		const int count = int(names.size());
		const std::vector<String>::const_iterator found = std::find(names.begin(), names.end(), cell_at(column, block.frame0).drawing);
		const int current = found != names.end() ? int(found - names.begin()) : step > 0 ? -1 : 0;
		XsheetBlock one(block);
		one.columns.assign(1, column);
		if (block.frame0 == block.frame1) {
			const XsheetCells cells = read_cells(column);
			one.frame1 = first_frame_ + exposure_end(cells, std::max(0, std::min(int(cells.size()) - 1, block.frame0 - first_frame_)));
		}
		changed = fill(one, names[((current + step)%count + count)%count], XsheetFill()) || changed;
	}
	return changed;
}

int
XsheetModel::find_exposure(int col_index, int frame, int step) const
{
	const XsheetCells cells = read_cells(col_index);
	int i = frame - first_frame_;
	if (i < 0 || i >= int(cells.size()) || !step)
		return -1;
	if (step < 0) {
		// From the middle of an exposure, go to its start first.
		i = exposure_start(cells, i);
		if (i == frame - first_frame_)
			i = i > 0 ? exposure_start(cells, i - 1) : -1;
	} else {
		i = exposure_end(cells, i) + 1;
		if (i >= int(cells.size()))
			i = -1;
	}
	return i < 0 ? -1 : first_frame_ + i;
}

bool
XsheetModel::delete_drawings(const XsheetBlock& block)
{
	if (!canvas_interface_)
		return false;
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Delete Drawings"));
	bool changed = false;
	for (int column : skip_synced(block.columns)) {
		if (column < 0 || column >= column_count())
			continue;
		etl::handle<Layer_Switch> layer = etl::handle<Layer_Switch>::cast_dynamic(columns_[column].layer);
		if (!layer || !layer->get_sub_canvas())
			continue;
		XsheetCells cells = read_cells(column);
		std::set<String> names;
		for (int i = std::max(0, block.frame0 - first_frame_); i <= block.frame1 - first_frame_ && i < int(cells.size()); ++i)
			names.insert(cells[i].drawing);
		names.erase(String());
		std::vector<Layer::Handle> drawings;
		for (Canvas::const_iterator it = layer->get_sub_canvas()->begin(); it != layer->get_sub_canvas()->end(); ++it)
			if (names.count((*it)->get_description()))
				drawings.push_back(*it);
		std::vector<Layer::Handle> column_layers(1, columns_[column].layer);
		std::set<const Canvas*> done;
		done.insert(layer->get_sub_canvas().get());
		std::vector<int> timings(1, column);
		for (int other : related_columns(column)) {
			timings.push_back(other);
			column_layers.push_back(columns_[other].layer);
			const Canvas::Handle canvas = drawings_of(columns_[other].layer);
			if (!canvas || !done.insert(canvas.get()).second)
				continue;
			for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it)
				if (names.count((*it)->get_description()))
					drawings.push_back(*it);
		}
		if (drawings.empty())
			continue;
		// First the cells: a Switch that loses its drawing would show another one.
		std::map<int, XsheetCells> edited;
		for (int timing : skip_synced(timings)) {
			cells = read_cells(timing);
			for (int i = 0; i < int(cells.size()); ++i)
				if (names.count(cells[i].drawing)) {
					cells[i].drawing.clear();
					cells[i].is_key = i == 0 || !cells[i - 1].drawing.empty();
				}
			edited[timing] = cells;
		}
		write_cells(edited, _("Delete Drawings"));
		for (const Layer::Handle& drawing : drawings) {
			Action::Handle action = Action::create("LayerRemove");
			action->set_param("canvas", drawing->get_canvas());
			action->set_param("canvas_interface", canvas_interface_);
			action->set_param("layer", drawing);
			if (!action->is_ready() || !canvas_interface_->get_instance()->perform_action(action)) {
				group.cancel();
				refresh();
				return false;
			}
		}
		for (const Layer::Handle& column_layer : column_layers) {
			Pivots::Map pivots = Pivots::get_drawing_pivots(column_layer);
			size_t removed = 0;
			for (const String& name : names)
				removed += pivots.erase(name);
			if (removed)
				Pivots::set_drawing_pivots(*canvas_interface_, column_layer, pivots, Pivots::get_use(column_layer));
		}
		changed = true;
	}
	refresh();
	return changed;
}

namespace {

//! A waypoint in everything that is animated in a node, with the value it already has.
void add_waypoints(CanvasInterface& ci, const ValueNode::Handle& node, const Time& time)
{
	if (ValueNode_Animated::Handle anim = ValueNode_Animated::Handle::cast_dynamic(node)) {
		for (const Waypoint& waypoint : anim->waypoint_list())
			if (waypoint.get_time().is_equal(time))
				return;
		Action::Handle action = Action::create("WaypointAdd");
		action->set_param("canvas", ci.get_canvas());
		action->set_param("canvas_interface", etl::loose_handle<CanvasInterface>(&ci));
		action->set_param("value_node", node);
		action->set_param("waypoint", anim->new_waypoint_at_time(time));
		if (action->is_ready())
			ci.get_instance()->perform_action(action);
	} else if (LinkableValueNode::Handle linkable = LinkableValueNode::Handle::cast_dynamic(node)) {
		for (int i = 0; i < linkable->link_count(); ++i)
			if (linkable->get_link(i)->get_type() != type_string)
				add_waypoints(ci, linkable->get_link(i), time);
	}
}

void add_pose_key(CanvasInterface& ci, const Layer::Handle& layer, const Time& time)
{
	if (!layer || layer->get_param("transformation").get_type() != type_transformation)
		return;
	const Layer::DynamicParamList::const_iterator it = layer->dynamic_param_list().find("transformation");
	if (it != layer->dynamic_param_list().end()) {
		add_waypoints(ci, it->second, time);
		return;
	}
	ValueNode_Composite::Handle composite = ValueNode_Composite::create(layer->get_param("transformation"));
	for (int i = 0; i < composite->link_count(); ++i) {
		const ValueBase value = (*composite->get_link(i))(time);
		ValueNode_Animated::Handle anim = ValueNode_Animated::create(value.get_type());
		anim->new_waypoint(time, value);
		composite->set_link(i, anim);
	}
	Action::Handle action = Action::create("LayerParamConnect");
	action->set_param("canvas", ci.get_canvas());
	action->set_param("canvas_interface", etl::loose_handle<CanvasInterface>(&ci));
	action->set_param("layer", layer);
	action->set_param("param", String("transformation"));
	action->set_param("value_node", ValueNode::Handle(composite));
	if (action->is_ready())
		ci.get_instance()->perform_action(action);
}

} // anonymous namespace

bool
XsheetModel::duplicate_drawings(const XsheetBlock& block, bool add_pose_keys)
{
	if (!canvas_interface_)
		return false;
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Duplicate Drawings"));
	bool changed = false;
	for (int column : skip_synced(block.columns)) {
		std::map<String, String> copies;
		for (int frame = block.frame0; frame <= block.frame1; ++frame) {
			const XsheetCell cell = cell_at(column, frame);
			if ((frame != block.frame0 && !cell.is_key) || cell.drawing.empty())
				continue;
			if (copies.count(cell.drawing)) {
				set_cell(column, frame, copies[cell.drawing]);
				continue;
			}
			const String copy = duplicate_drawing(column, frame);
			if (copy.empty())
				break;
			copies[cell.drawing] = copy;
			changed = true;
		}
		if (add_pose_keys && !copies.empty()) {
			add_pose_key(*canvas_interface_, columns_[column].layer, time_of_frame(block.frame0));
			add_pose_key(*canvas_interface_, Pivots::get_peg(columns_[column].layer), time_of_frame(block.frame0));
		}
	}
	return changed;
}

bool
XsheetModel::prefix_drawings(const XsheetBlock& block, const String& prefix)
{
	if (!canvas_interface_ || trim_ws(prefix).empty())
		return false;
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Rename Drawings"));
	bool changed = false;
	for (int column : skip_synced(block.columns)) {
		std::set<String> names;
		for (int frame = block.frame0; frame <= block.frame1; ++frame)
			names.insert(cell_at(column, frame).drawing);
		for (const String& name : names)
			changed = rename_drawing(column, name, prefix + name) || changed;
	}
	return changed;
}

bool
XsheetModel::rename_drawings_by_frame(const XsheetBlock& block)
{
	if (!canvas_interface_)
		return false;
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Rename Drawings"));
	for (int column : skip_synced(block.columns)) {
		if (column < 0 || column >= column_count())
			continue;
		std::map<String, int> frames;
		for (int frame = block.frame0; frame <= block.frame1; ++frame)
			frames.insert(std::make_pair(cell_at(column, frame).drawing, frame));
		frames.erase(String());
		// A drawing out of the block may already have one of the numbers.
		for (const String& name : columns_[column].available_drawings)
			for (const auto& item : frames)
				if (name == std::to_string(item.second) && !frames.count(name)) {
					group.cancel();
					return false;
				}
		// In two steps, because the drawings may exchange their names.
		for (int step = 0; step < 2; ++step)
			for (const auto& item : frames) {
				const String number = std::to_string(item.second), temporary = "~" + number;
				if (item.first != number && !rename_drawing(column, step ? temporary : item.first, step ? number : temporary)) {
					group.cancel();
					refresh();
					return false;
				}
			}
	}
	return true;
}

bool
XsheetModel::create_drawing(int col_index, const String& name)
{
	std::set<const Canvas*> done;
	done.insert(drawings_of(columns_[col_index].layer).get());
	for (int other : synced_columns(col_index)) {
		const std::vector<String>& names = columns_[other].available_drawings;
		if (done.insert(drawings_of(columns_[other].layer).get()).second
		 && std::find(names.begin(), names.end(), name) == names.end() && !create_drawing_in(columns_[other].layer, name))
			return false;
	}
	return create_drawing_in(columns_[col_index].layer, name);
}

bool
XsheetModel::create_drawing_in(const Layer::Handle& column_layer, const String& name)
{
	etl::handle<Layer_Switch> layer = etl::handle<Layer_Switch>::cast_dynamic(column_layer);
	Canvas::Handle canvas = layer ? layer->get_sub_canvas() : Canvas::Handle();
	if (!canvas)
		return false;
	// The same structure as the drawings already there.
	bool has_art_layers = canvas->empty();
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		Layer_PasteCanvas::Handle exposure = Layer_PasteCanvas::Handle::cast_dynamic(*it);
		has_art_layers = has_art_layers || (exposure && ArtLayers::is_exposure(exposure->get_sub_canvas()));
	}
	// The drawings of a clone are in an exported canvas, which has its own canvas interface
	etl::handle<CanvasInterface> owner = canvas_interface_;
	if (!canvas->is_inline() && canvas != canvas_interface_->get_canvas())
		if (etl::handle<CanvasInterface> found = canvas_interface_->get_instance()->find_canvas_interface(canvas))
			owner = found;
	Layer::Handle exposure = owner->layer_create("group", canvas);
	if (!exposure)
		return false;
	exposure->set_description(name);
	if (has_art_layers)
		ArtLayers::fill_exposure(exposure);
	return canvas_interface_->layer_add_action(exposure);
}

void
XsheetModel::fill_gap_before(int col_index, int frame)
{
	if (!extend_previous_drawing || !cell_at(col_index, frame).drawing.empty())
		return;
	XsheetBlock gap;
	gap.columns.assign(1, col_index);
	gap.frame1 = frame - 1;
	for (gap.frame0 = frame; gap.frame0 > first_frame_ && cell_at(col_index, gap.frame0 - 1).drawing.empty();)
		--gap.frame0;
	// After the last drawing only: a blank start of the scene stays blank.
	if (gap.frame0 > first_frame_ && gap.frame0 < frame)
		fill_empty(gap);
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

	int number = 1;
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it)
		number = std::max(number, number_of((*it)->get_description()) + 1);
	for (int other : synced_columns(col_index))
		for (const String& used : columns_[other].available_drawings)
			number = std::max(number, number_of(used) + 1);
	const String name = std::to_string(number);

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("New Drawing"));
	fill_gap_before(col_index, frame);
	if (!create_drawing(col_index, name)) {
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

	std::vector<String> names = columns_[col_index].available_drawings;
	std::vector<Layer::Handle> column_layers(1, column_layer), originals(1, original);
	std::set<const Canvas*> done;
	done.insert(canvas.get());
	for (int other : related_columns(col_index)) {
		names.insert(names.end(), columns_[other].available_drawings.begin(), columns_[other].available_drawings.end());
		const Canvas::Handle drawings = drawings_of(columns_[other].layer);
		if (!drawings)
			continue;
		if (!done.insert(drawings.get()).second) {
			column_layers.push_back(columns_[other].layer); // only for its pivots
			originals.push_back(Layer::Handle());
			continue;
		}
		for (Canvas::const_iterator it = drawings->begin(); it != drawings->end(); ++it)
			if ((*it)->get_description() == source) {
				column_layers.push_back(columns_[other].layer);
				originals.push_back(*it);
				break;
			}
	}
	String name;
	for (int i = 1; name.empty() || std::find(names.begin(), names.end(), name) != names.end(); ++i)
		name = source + "_" + std::to_string(i);

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Duplicate Drawing"));
	bool ok = true;
	for (size_t i = 0; i < originals.size() && ok; ++i) {
		if (originals[i]) {
			const Canvas::Handle drawings = originals[i]->get_canvas();
			Layer::Handle copy = originals[i]->clone(drawings, GUID());
			copy->set_description(name);
			copy->set_canvas(drawings);
			ok = canvas_interface_->layer_add_action(copy);
		}
		Pivots::Map pivots = Pivots::get_drawing_pivots(column_layers[i]);
		if (ok && pivots.count(source)) {
			pivots[name] = pivots[source];
			Pivots::set_drawing_pivots(*canvas_interface_, column_layers[i], pivots, Pivots::get_use(column_layers[i]));
		}
	}
	if (ok) {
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
	std::vector<Layer::Handle> column_layers(1, column.layer);
	for (int other : related_columns(col_index)) {
		const std::vector<String>& used = columns_[other].available_drawings;
		if (std::find(used.begin(), used.end(), new_name) != used.end())
			return false;
		if (std::find(used.begin(), used.end(), name) != used.end())
			column_layers.push_back(columns_[other].layer);
	}
	for (const Layer::Handle& column_layer : column_layers)
		if (column_layer->dynamic_param_list().count("layer_name") && !get_animated_param(column_layer, "layer_name"))
			return false; // chosen by something that cannot be changed here

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Rename Drawing"));
	bool ok = true;
	std::set<const Canvas*> done;
	for (const Layer::Handle& column_layer : column_layers) {
		const Canvas::Handle drawings = drawings_of(column_layer);
		if (!done.insert(drawings.get()).second)
			continue;
		Layer::Handle drawing;
		for (Canvas::const_iterator it = drawings->begin(); it != drawings->end() && !drawing; ++it)
			if ((*it)->get_description() == name)
				drawing = *it;
		Action::Handle action = Action::create("LayerSetDesc");
		action->set_param("canvas", canvas_interface_->get_canvas());
		action->set_param("canvas_interface", canvas_interface_);
		action->set_param("layer", drawing);
		action->set_param("new_description", new_name);
		ok = ok && drawing && action->is_ready() && canvas_interface_->get_instance()->perform_action(action);
	}
	std::set<ValueNode_Animated::Handle> timings;
	for (const Layer::Handle& column_layer : column_layers) {
		const ValueNode_Animated::Handle anim = get_animated_param(column_layer, "layer_name");
		if (!ok || (anim && !timings.insert(anim).second))
			continue;
		if (!anim) {
			if (eval_param_at(column_layer, "layer_name", Time(0)) != name)
				continue;
			Action::Handle action = Action::create("LayerParamSet");
			action->set_param("canvas", canvas_interface_->get_canvas());
			action->set_param("canvas_interface", canvas_interface_);
			action->set_param("layer", column_layer);
			action->set_param("param", String("layer_name"));
			action->set_param("new_value", ValueBase(new_name));
			ok = action->is_ready() && canvas_interface_->get_instance()->perform_action(action);
			continue;
		}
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
	}
	for (const Layer::Handle& column_layer : column_layers) {
		Pivots::Map pivots = Pivots::get_drawing_pivots(column_layer);
		if (ok && pivots.count(name)) {
			pivots[new_name] = pivots[name];
			pivots.erase(name);
			ok = Pivots::set_drawing_pivots(*canvas_interface_, column_layer, pivots, Pivots::get_use(column_layer));
		}
	}
	if (!ok) {
		group.cancel();
		return false;
	}
	refresh();
	for (const Layer::Handle& column_layer : column_layers)
		notify_column_changed(column_layer, "layer_name");
	return true;
}

int
XsheetModel::index_of(const Layer::Handle& column_layer) const
{
	for (int i = 0; i < column_count(); ++i)
		if (columns_[i].layer == column_layer)
			return i;
	return -1;
}

std::vector<int>
XsheetModel::synced_columns(int col_index) const
{
	std::vector<int> found;
	if (col_index < 0 || col_index >= column_count() || columns_[col_index].is_raster_anim)
		return found;
	const ValueNode_Animated::Handle timing = get_animated_param(columns_[col_index].layer, columns_[col_index].exposure_param);
	for (int i = 0; timing && i < column_count(); ++i)
		if (i != col_index && columns_[i].kind == XsheetColumn::DRAWING && get_animated_param(columns_[i].layer, columns_[i].exposure_param) == timing)
			found.push_back(i);
	return found;
}

std::vector<int>
XsheetModel::cloned_columns(int col_index) const
{
	std::vector<int> found;
	const Canvas::Handle drawings = col_index >= 0 && col_index < column_count() ? drawings_of(columns_[col_index].layer) : Canvas::Handle();
	for (int i = 0; drawings && i < column_count(); ++i)
		if (i != col_index && drawings_of(columns_[i].layer) == drawings)
			found.push_back(i);
	return found;
}

std::vector<int>
XsheetModel::related_columns(int col_index) const
{
	std::vector<int> found(1, col_index);
	for (size_t i = 0; i < found.size(); ++i)
		for (const std::vector<int>& others : { synced_columns(found[i]), cloned_columns(found[i]) })
			for (int other : others)
				if (std::find(found.begin(), found.end(), other) == found.end())
					found.push_back(other);
	found.erase(found.begin());
	return found;
}

Layer::Handle
XsheetModel::clone_column(int col_index, const String& raw_name, bool synced, bool blank)
{
	if (!canvas_interface_ || col_index < 0 || col_index >= column_count() || !drawings_of(columns_[col_index].layer))
		return Layer::Handle();
	const Layer::Handle original = columns_[col_index].layer;
	const String name = trim_ws(raw_name).empty() ? original->get_description() : trim_ws(raw_name);
	const Canvas::Handle canvas = original->get_canvas();

	Layer::Handle layer = Layer::create("lullaby_drawing_clone");
	const bool is_shared = Layer_PasteCanvas::Handle::cast_dynamic(original)->is_sub_canvas_shared();
	layer->set_canvas(canvas);
	layer->set_param("source", is_shared ? original->get_param("source") : ValueBase(Layer_LullabyDrawingClone::get_path(original.get())));
	// The same place and look, with its own values.
	GUID guid;
	guid.make_unique();
	for (const ParamDesc& desc : layer->get_param_vocab()) {
		const String& param = desc.get_name();
		if (param == "source")
			continue;
		const auto found = original->dynamic_param_list().find(param);
		if (found == original->dynamic_param_list().end())
			layer->set_param(param, original->get_param(param));
		else
			layer->connect_dynamic_param(param, found->second->is_exported() && param != "layer_name"
				? ValueNode::LooseHandle(found->second) : ValueNode::LooseHandle(found->second->clone(canvas, guid)));
	}

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Clone Column"));
	bool ok;
	NodeViewModel nodes(canvas_interface_);
	nodes.set_active_layer(NodeViewModel::find_graph_layer_of(original));
	const std::vector<String> ids = nodes.get_active_layer() ? nodes.nodes_using_layers(std::vector<Layer::Handle>(1, original)) : std::vector<String>();
	if (!ids.empty()) {
		ok = !nodes.add_node_like(ids.front(), layer, name).empty();
	} else {
		layer->set_description(name);
		ok = canvas_interface_->layer_add_action(layer);
		// One place above the original, which the new layer already moved down
		if (ok && original->get_depth() > 1)
			canvas_interface_->layer_move_action(layer, original->get_depth() - 1);
	}
	refresh();
	const int added = index_of(layer);
	ok = ok && added >= 0 && drawings_of(layer);
	if (ok && synced)
		ok = sync_column(added, index_of(original));
	else if (ok && blank) {
		XsheetCells cells(read_cells(added).size());
		std::map<int, XsheetCells> edited;
		edited[added] = cells;
		write_cells(edited, _("Clone Column"));
	}
	if (!ok) {
		group.cancel();
		refresh();
		return Layer::Handle();
	}
	return layer;
}

std::vector<int>
XsheetModel::skip_synced(const std::vector<int>& columns) const
{
	std::vector<int> result;
	std::set<int> skip;
	for (int column : columns)
		if (!skip.count(column)) {
			result.push_back(column);
			const std::vector<int> synced = synced_columns(column);
			skip.insert(synced.begin(), synced.end());
		}
	return result;
}

bool
XsheetModel::connect_timing(const Layer::Handle& column_layer, const ValueNode::Handle& node)
{
	// The pivots follow the old value, so they are made again for the new one.
	const Pivots::Map pivots = Pivots::get_drawing_pivots(column_layer);
	const Pivots::Use use = Pivots::get_use(column_layer);
	if (!pivots.empty() && !Pivots::set_drawing_pivots(*canvas_interface_, column_layer, Pivots::Map(), use))
		return false;
	Action::Handle action = Action::create("LayerParamConnect");
	action->set_param("canvas", canvas_interface_->get_canvas());
	action->set_param("canvas_interface", canvas_interface_);
	action->set_param("layer", column_layer);
	action->set_param("param", String("layer_name"));
	action->set_param("value_node", node);
	return action->is_ready() && canvas_interface_->get_instance()->perform_action(action)
		&& (pivots.empty() || Pivots::set_drawing_pivots(*canvas_interface_, column_layer, pivots, use));
}

bool
XsheetModel::sync_column(int col_index, int parent)
{
	if (!canvas_interface_ || col_index == parent || col_index < 0 || parent < 0 || col_index >= column_count() || parent >= column_count()
	 || columns_[col_index].kind != XsheetColumn::DRAWING || columns_[parent].kind != XsheetColumn::DRAWING)
		return false;
	const std::vector<int> synced = synced_columns(parent);
	if (std::find(synced.begin(), synced.end(), col_index) != synced.end())
		return false;

	const Layer::Handle layer = columns_[col_index].layer, parent_layer = columns_[parent].layer;
	const std::vector<String> names = columns_[col_index].available_drawings;
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Sync Layers"));
	std::set<String> missing;
	const bool same_drawings = drawings_of(layer) == drawings_of(parent_layer);
	for (const XsheetCell& cell : read_cells(parent))
		if (!same_drawings && !cell.drawing.empty() && std::find(names.begin(), names.end(), cell.drawing) == names.end())
			missing.insert(cell.drawing);
	const ValueNode_Animated::Handle timing = ensure_animated_param(parent_layer, "layer_name", first_frame_);
	bool ok = timing && connect_timing(layer, timing);
	for (const String& name : missing)
		ok = ok && create_drawing_in(layer, name);
	if (!ok)
		group.cancel();
	refresh();
	notify_column_changed(layer, "layer_name");
	return ok;
}

bool
XsheetModel::unsync_columns(const std::vector<int>& columns)
{
	if (!canvas_interface_)
		return false;
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Unsync Layers"));
	bool changed = false;
	for (int column : columns) {
		if (synced_columns(column).empty())
			continue;
		const Layer::Handle layer = columns_[column].layer;
		const ValueNode_Animated::Handle timing = get_animated_param(layer, "layer_name");
		ValueNode_Animated::Handle copy = ValueNode_Animated::create(type_string);
		for (const Waypoint& waypoint : timing->waypoint_list()) {
			Waypoint own(waypoint.get_value(), waypoint.get_time());
			own.set_before(INTERPOLATION_CONSTANT);
			own.set_after(INTERPOLATION_CONSTANT);
			copy->add(own);
		}
		if (!connect_timing(layer, copy)) {
			group.cancel();
			refresh();
			return false;
		}
		notify_column_changed(layer, "layer_name");
		changed = true;
	}
	return changed;
}

Layer::Handle
XsheetModel::add_column(const String& raw_name, int near_column, bool whole_scene, bool synced, bool in_front_of_near)
{
	if (!canvas_interface_)
		return Layer::Handle();
	const bool has_near = near_column >= 0 && near_column < column_count() && columns_[near_column].layer;
	const Layer::Handle near_layer = has_near ? columns_[near_column].layer : Layer::Handle();
	const String name = trim_ws(raw_name).empty() ? String(_("Drawing")) : trim_ws(raw_name);

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Add Column"));
	Layer::Handle layer;
	NodeViewModel nodes(canvas_interface_);
	if (has_near)
		nodes.set_active_layer(NodeViewModel::find_graph_layer_of(near_layer));
	if (nodes.get_active_layer()) {
		const std::vector<String> ids = nodes.nodes_using_layers(std::vector<Layer::Handle>(1, near_layer));
		const LullabyGraphNode* node = ids.empty() ? nullptr : nodes.graph().find_node(ids.front());
		const Real x = node ? node->x + 160.0 : 0.0, y = node ? node->y : 0.0;
		if (node)
			nodes.enter_group(String(node->group));
		const String near_id = node ? node->id : String();
		const String id = nodes.add_node("drawing", name, x, y);
		layer = nodes.find_layer_for_node(id);
		if (layer && in_front_of_near && !near_id.empty()) {
			// In a Composite the last image is in front.
			const LullabyNodeGraph& graph = nodes.graph();
			String composite;
			int added_port = -1, near_port = -1;
			for (const LullabyGraphLink& link : graph.links)
				if (link.kind == "image" && link.from == id) {
					composite = link.to;
					added_port = link.to_port;
				}
			for (const LullabyGraphLink& link : graph.links)
				if (link.kind == "image" && link.from == near_id && link.to == composite)
					near_port = link.to_port;
			if (near_port >= 0 && added_port > near_port + 1)
				nodes.reorder_composite_input(composite, added_port, near_port + 1);
		}
	} else {
		const Canvas::Handle canvas = has_near ? Canvas::Handle(near_layer->get_canvas()) : canvas_interface_->get_canvas();
		layer = canvas_interface_->layer_create("switch", canvas);
		if (layer) {
			const Canvas::Handle drawings = Layer_PasteCanvas::Handle::cast_dynamic(layer)->get_sub_canvas();
			Layer::Handle drawing = canvas_interface_->layer_create("group", drawings);
			drawing->set_description("1");
			ArtLayers::fill_exposure(drawing);
			drawings->push_back(drawing);
			layer->set_description(name);
			layer->set_param("layer_name", ValueBase(String("1")));
			if (!canvas_interface_->layer_add_action(layer))
				layer.reset();
			else if (in_front_of_near && has_near)
				canvas_interface_->layer_move_action(layer, near_layer->get_depth() - 1);
		}
	}
	if (!layer) {
		group.cancel();
		return Layer::Handle();
	}
	refresh();
	const int added = index_of(layer);
	bool ok = added >= 0;
	if (ok && synced && has_near)
		ok = sync_column(added, index_of(near_layer));
	else if (ok && !whole_scene && first_frame_ < last_frame_)
		ok = set_cell(added, first_frame_ + 1, String());
	if (!ok) {
		group.cancel();
		refresh();
		return Layer::Handle();
	}
	return layer;
}

Layer::Handle
XsheetModel::add_bitmap_column(const String& name)
{
	if (!canvas_interface_)
		return Layer::Handle();
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Add Column"));
	Layer::Handle layer = canvas_interface_->layer_create("lullaby_raster_anim", canvas_interface_->get_canvas());
	if (!layer)
		return Layer::Handle();
	layer->set_description(trim_ws(name).empty() ? String(_("Bitmap")) : trim_ws(name));
	if (!canvas_interface_->layer_add_action(layer)) {
		group.cancel();
		return Layer::Handle();
	}
	refresh();
	return layer;
}

bool
XsheetModel::add_note_column(const String& name)
{
	XsheetData data = get_data();
	const int number = data.notes.empty() ? 1 : data.notes.rbegin()->first + 1;
	data.notes[number].name = trim_ws(name).empty() ? String(_("Annotation")) : trim_ws(name);
	const bool ok = set_data(data, _("Add Column"));
	refresh();
	return ok;
}

bool
XsheetModel::remove_columns(const std::vector<int>& columns)
{
	if (!canvas_interface_)
		return false;
	std::vector<Layer::Handle> layers, sounds;
	XsheetData data = get_data();
	for (int column : columns)
		if (column >= 0 && column < column_count()) {
			if (columns_[column].layer)
				layers.push_back(columns_[column].layer);
			else if (columns_[column].kind == XsheetColumn::SOUND)
				sounds.push_back(columns_[column].source);
			else if (columns_[column].kind == XsheetColumn::ANNOTATION)
				data.notes.erase(columns_[column].note);
		}
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Delete Columns"));
	bool changed = set_data(data, _("Delete Columns")), ok = true;
	NodeViewModel nodes(canvas_interface_);
	for (const Layer::Handle& graph : nodes.find_node_graph_layers()) {
		nodes.set_active_layer(graph);
		const std::vector<String> ids = nodes.nodes_using_layers(layers);
		changed = (!ids.empty() && nodes.remove_nodes(ids)) || changed;
	}
	refresh();
	for (const Layer::Handle& layer : layers) {
		// Gone with its node, or inside another column that was removed
		if (index_of(layer) >= 0)
			sounds.push_back(layer);
	}
	for (const Layer::Handle& layer : sounds) {
		if (!layer->get_canvas() || (index_of(layer) < 0 && layer->get_name() != "sound"))
			continue;
		Action::Handle action = Action::create("LayerRemove");
		action->set_param("canvas", Canvas::Handle(layer->get_canvas()));
		action->set_param("canvas_interface", canvas_interface_);
		action->set_param("layer", layer);
		ok = ok && action->is_ready() && canvas_interface_->get_instance()->perform_action(action);
		changed = changed || ok;
		refresh();
	}
	if (!ok) {
		group.cancel();
		refresh();
	}
	return ok && changed;
}

bool
XsheetModel::rename_column(int col_index, const String& raw_name)
{
	const String name = trim_ws(raw_name);
	if (!canvas_interface_ || col_index < 0 || col_index >= column_count() || name.empty())
		return false;
	const XsheetColumn column = columns_[col_index];
	if (column.kind == XsheetColumn::ANNOTATION) {
		XsheetData data = get_data();
		data.notes[column.note].name = name;
		const bool ok = set_data(data, _("Rename Column"));
		refresh();
		return ok;
	}
	const Layer::Handle layer = column.kind == XsheetColumn::SOUND ? column.source : column.layer;
	if (!layer || layer->get_description() == name)
		return false;
	Action::Handle action = Action::create("LayerSetDesc");
	action->set_param("canvas", canvas_interface_->get_canvas());
	action->set_param("canvas_interface", canvas_interface_);
	action->set_param("layer", layer);
	action->set_param("new_description", name);
	const bool ok = action->is_ready() && canvas_interface_->get_instance()->perform_action(action);
	refresh();
	return ok;
}

bool
XsheetModel::set_column_color(const std::vector<int>& columns, const String& color)
{
	if (!canvas_interface_)
		return false;
	std::vector<Layer::Handle> layers;
	XsheetData data = get_data();
	for (int column : columns)
		if (column >= 0 && column < column_count() && columns_[column].layer) {
			if (columns_[column].in_graph)
				layers.push_back(columns_[column].layer);
			else if (color.empty())
				data.colors.erase(columns_[column].id);
			else
				data.colors[columns_[column].id] = color;
		}
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Set Column Color"));
	bool changed = set_data(data, _("Set Column Color"));
	NodeViewModel nodes(canvas_interface_);
	for (const Layer::Handle& graph : nodes.find_node_graph_layers()) {
		nodes.set_active_layer(graph);
		changed = nodes.set_node_colors(nodes.nodes_using_layers(layers), color) || changed;
	}
	if (changed)
		refresh();
	return changed;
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
		if (!col.layer) {
			any_changed = clear_extra_cells(col, frame0, frame1) || any_changed;
			continue;
		}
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
		if (!col.layer) {
			for (int r = 0; r < clip.rows; ++r) {
				const XsheetClipboardCell& cell = clip.cells[static_cast<size_t>(r * clip.cols + c)];
				if (cell.is_key && !cell.drawing.empty())
					set_cell(col_idx, dest_frame + r, cell.drawing);
			}
			continue;
		}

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

XsheetClipboard
XsheetModel::expand_cycle(const XsheetClipboard& clip, int num_cycles, int cycle_mode)
{
	XsheetClipboard out;
	if (clip.empty() || num_cycles < 1)
		return out;

	// Materialize dense drawing names per (row, col) so reversing preserves exact hold lengths
	std::vector<String> dense(static_cast<size_t>(clip.rows * clip.cols));
	for (int c = 0; c < clip.cols; ++c) {
		String held;
		for (int r = 0; r < clip.rows; ++r) {
			const XsheetClipboardCell& src = clip.cells[static_cast<size_t>(r * clip.cols + c)];
			if (src.is_key)
				held = src.drawing;
			dense[static_cast<size_t>(r * clip.cols + c)] = held;
		}
	}

	out.rows = clip.rows * num_cycles;
	out.cols = clip.cols;
	out.cells.resize(static_cast<size_t>(out.rows * out.cols));

	for (int c = 0; c < clip.cols; ++c) {
		String prev_out;
		for (int cyc = 0; cyc < num_cycles; ++cyc) {
			bool rev = false;
			switch (cycle_mode) {
			case 1: rev = true; break;
			case 2: rev = (cyc % 2) == 1; break;
			case 3: rev = (cyc % 2) == 0; break;
			case 0:
			default: rev = false; break;
			}
			for (int r = 0; r < clip.rows; ++r) {
				const int src_r = rev ? (clip.rows - 1 - r) : r;
				const int dst_r = cyc * clip.rows + r;
				const String& val = dense[static_cast<size_t>(src_r * clip.cols + c)];
				XsheetClipboardCell& cell = out.cells[static_cast<size_t>(dst_r * out.cols + c)];
				if (dst_r == 0 || val != prev_out) {
					cell.is_key = true;
					cell.drawing = val;
					prev_out = val;
				} else {
					cell.is_key = false;
				}
			}
		}
	}
	return out;
}

bool
XsheetModel::paste_cycle(int dest_col, int dest_frame, const XsheetClipboard& clip, int num_cycles, int cycle_mode)
{
	if (!canvas_interface_ || clip.empty() || num_cycles < 1)
		return false;
	const XsheetClipboard expanded = expand_cycle(clip, num_cycles, cycle_mode);
	if (expanded.empty())
		return false;
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Paste Cycle"));
	return paste_block(dest_col, dest_frame, expanded);
}

bool
XsheetModel::create_cycle(const XsheetBlock& block, int num_cycles, int cycle_mode)
{
	if (!canvas_interface_ || block.columns.empty() || block.frame1 < block.frame0 || num_cycles < 1)
		return false;
	auto instance = canvas_interface_->get_instance();
	if (!instance)
		return false;

	Action::PassiveGrouper group(instance.get(), _("Create Cycle"));
	bool changed = false;
	const int dest_frame = block.frame1 + 1;
	for (int col_idx : skip_synced(block.columns)) {
		if (col_idx < 0 || col_idx >= static_cast<int>(columns_.size()))
			continue;
		const XsheetClipboard clip = copy_block(col_idx, col_idx, block.frame0, block.frame1);
		if (clip.empty())
			continue;
		const XsheetClipboard expanded = expand_cycle(clip, num_cycles, cycle_mode);
		if (paste_block(col_idx, dest_frame, expanded))
			changed = true;
	}
	if (!changed)
		group.cancel();
	return changed;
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
		Action::PassiveGrouper group(canvas_interface->get_instance().get(), _("Set Xsheet Exposure"));
		model.fill_gap_before(col_index, frame);
		model.set_cell(col_index, frame, new_cel);
	}

	// Ensure canvas time matches the painted frame and active surface points to new_cel
	canvas->set_time(time);
	layer->ensure_cel_surface(new_cel, w, h);
	return new_cel;
}

bool
XsheetModel::shift_annotations(int frame, int delta)
{
	XsheetData data = get_data();
	bool changed = false;
	for (auto& note : data.notes) {
		std::map<int, String> text;
		for (const auto& cell : note.second.text) {
			int f = cell.first;
			if (f >= frame) {
				changed = true;
				// Text in removed frames goes away
				if (delta < 0 && f < frame - delta)
					continue;
				f += delta;
			}
			text[f] = cell.second;
		}
		note.second.text = text;
	}
	return !changed || set_data(data, _("Edit Annotation"));
}
