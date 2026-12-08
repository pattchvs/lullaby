/* === L U L L A B Y ======================================================= */
/*!	\file valuegraphmodel.cpp
**	\brief Headless ValueNode graph model, layered DAG auto-layout, path
**	       highlighting, and undo-safe wiring/converter actions (T2.6).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**
**	This file is part of Lullaby (derived from Synfig Studio).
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

#include "valuegraphmodel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <queue>
#include <set>
#include <sstream>

#include <synfig/angle.h>
#include <synfig/color.h>
#include <synfig/general.h>
#include <synfig/paramdesc.h>
#include <synfig/valuenode_registry.h>
#include <synfig/vector.h>

#include <synfigapp/action.h>
#include <synfigapp/action_system.h>
#include <synfigapp/instance.h>
#include <synfigapp/localization.h>

#endif

using namespace synfig;

namespace synfigapp {

const double ValueGraphModel::kHeaderHeight  = 34.0;
const double ValueGraphModel::kPortRowHeight = 22.0;
const double ValueGraphModel::kFooterPadding = 10.0;
const double ValueGraphModel::kNodeWidth     = 220.0;
const double ValueGraphModel::kColumnGap     = 96.0;
const double ValueGraphModel::kRowGap        = 24.0;

namespace {

static std::string ptr_key(const char* prefix, const void* ptr)
{
	char buf[48];
	std::snprintf(buf, sizeof(buf), "%s:%p", prefix, ptr);
	return std::string(buf);
}

static bool value_descs_match(const ValueDesc& a, const ValueDesc& b)
{
	if (!a.is_valid() || !b.is_valid())
		return false;
	if (a.parent_is_layer() && b.parent_is_layer()) {
		return a.get_layer() == b.get_layer() && a.get_param_name() == b.get_param_name();
	}
	if (a.parent_is_value_node() && b.parent_is_value_node()) {
		return a.get_parent_value_node() == b.get_parent_value_node()
			&& a.get_index() == b.get_index();
	}
	if (a.parent_is_canvas() && b.parent_is_canvas()) {
		return a.get_value_node() == b.get_value_node();
	}
	return false;
}

static double calc_node_height(const ValueGraphNode& n)
{
	const size_t rows = std::max<size_t>(1, n.inputs.size());
	return ValueGraphModel::kHeaderHeight
		+ static_cast<double>(rows) * ValueGraphModel::kPortRowHeight
		+ ValueGraphModel::kFooterPadding;
}

} // anonymous namespace

/* === ValueGraphNode ====================================================== */

void
ValueGraphNode::output_port_pos(double& ox, double& oy) const
{
	ox = x + width;
	oy = y + ValueGraphModel::kHeaderHeight * 0.5;
}

void
ValueGraphNode::input_port_pos(int port_index, double& ix, double& iy) const
{
	ix = x;
	const int clamped = std::max(0, port_index);
	iy = y + ValueGraphModel::kHeaderHeight
		+ (static_cast<double>(clamped) + 0.5) * ValueGraphModel::kPortRowHeight;
}

/* === ValueGraphModel ===================================================== */

ValueGraphModel::ValueGraphModel():
	has_highlight_(false)
{
}

std::string
ValueGraphModel::format_value_preview(const ValueBase& v)
{
	Type& t = v.get_type();
	char buf[96];
	if (t == type_real) {
		std::snprintf(buf, sizeof(buf), "%.3g", static_cast<double>(v.get(Real())));
		return buf;
	}
	if (t == type_integer) {
		std::snprintf(buf, sizeof(buf), "%d", v.get(int()));
		return buf;
	}
	if (t == type_bool) {
		return v.get(bool()) ? "true" : "false";
	}
	if (t == type_angle) {
		std::snprintf(buf, sizeof(buf), "%.1f°", static_cast<double>(Angle::deg(v.get(Angle())).get()));
		return buf;
	}
	if (t == type_vector) {
		const Vector vec = v.get(Vector());
		std::snprintf(buf, sizeof(buf), "(%.2g, %.2g)", static_cast<double>(vec[0]), static_cast<double>(vec[1]));
		return buf;
	}
	if (t == type_color) {
		const Color c = v.get(Color());
		std::snprintf(buf, sizeof(buf), "#%02X%02X%02X",
			std::max(0, std::min(255, static_cast<int>(c.get_r() * 255.0f + 0.5f))),
			std::max(0, std::min(255, static_cast<int>(c.get_g() * 255.0f + 0.5f))),
			std::max(0, std::min(255, static_cast<int>(c.get_b() * 255.0f + 0.5f))));
		return buf;
	}
	if (t == type_string) {
		std::string s = v.get(String());
		if (s.size() > 14)
			s = s.substr(0, 12) + "..";
		return "\"" + s + "\"";
	}
	if (t == type_time) {
		return v.get(Time()).get_string();
	}
	return t.description.local_name;
}

int
ValueGraphModel::ensure_valuenode_node(
	const ValueNode::Handle& vn,
	const Time& time,
	bool force_const_node )
{
	if (!vn)
		return -1;

	std::map<const ValueNode*, int>::const_iterator existing = vn_to_node_id_.find(vn.get());
	if (existing != vn_to_node_id_.end())
		return existing->second;

	LinkableValueNode::Handle linkable = LinkableValueNode::Handle::cast_dynamic(vn);
	ValueNode_Animated::Handle animated = ValueNode_Animated::Handle::cast_dynamic(vn);
	ValueNode_Const::Handle constant = ValueNode_Const::Handle::cast_dynamic(vn);

	const bool exported = vn->is_exported();
	// Non-exported ValueNode_Const stays inline on the consumer's port row unless forced
	// (keeps 50-link rigs clean and compact without cluttering the canvas with constant boxes).
	if (constant && !exported && !force_const_node)
		return -1;

	const int node_id = static_cast<int>(nodes_.size());
	vn_to_node_id_[vn.get()] = node_id;

	ValueGraphNode node;
	node.id = node_id;
	node.key = exported ? ("exp:" + vn->get_id()) : ptr_key("vn", vn.get());
	node.value_node = vn;
	node.output_type = &vn->get_type();
	node.has_output = true;
	node.is_exported = exported;
	if (exported)
		node.export_id = vn->get_id();
	if (exported && vn->get_parent_canvas() && !vn->get_id().empty())
		node.primary_value_desc = ValueDesc(vn->get_parent_canvas(), vn->get_id());

	if (linkable) {
		node.kind = VG_NODE_CONVERTER;
		node.title = linkable->get_local_name();
		node.subtitle = exported
			? ("★ " + vn->get_id() + "  (" + vn->get_type().description.local_name + ")")
			: (linkable->get_name() + "  ·  " + vn->get_type().description.local_name);
	} else if (animated) {
		node.kind = VG_NODE_ANIMATED;
		const size_t wp_count = animated->waypoint_list().size();
		node.title = exported ? ("★ " + vn->get_id()) : _("Animated");
		char sub[96];
		std::snprintf(sub, sizeof(sub), "%s  ·  %zu kf",
			vn->get_type().description.local_name.c_str(), wp_count);
		node.subtitle = sub;
	} else {
		node.kind = VG_NODE_EXPORTED_CONST;
		node.title = exported ? ("★ " + vn->get_id()) : _("Constant");
		node.subtitle = vn->get_type().description.local_name + "  =  "
			+ format_value_preview((*vn)(time));
	}

	nodes_.push_back(node);

	// Recursively populate inputs for LinkableValueNode converters
	if (linkable) {
		const int count = linkable->link_count();
		for (int i = 0; i < count; ++i) {
			ValueNode::Handle child_vn = linkable->get_link(i);
			ValueGraphPort port;
			port.index = i;
			port.name = linkable->link_name(i);
			port.label = linkable->link_local_name(i);
			port.value_desc = ValueDesc(linkable, i);
			port.value_type = child_vn ? &child_vn->get_type() : &type_nil;
			if (child_vn) {
				try {
					port.value_preview = format_value_preview((*child_vn)(time));
				} catch (...) {
					port.value_preview = "";
				}
			}

			int child_node_id = -1;
			if (child_vn) {
				child_node_id = ensure_valuenode_node(child_vn, time, false);
			}
			port.is_connected = (child_node_id >= 0);

			// Re-index nodes_[node_id] safely because recursion may reallocate nodes_
			nodes_[node_id].inputs.push_back(port);

			if (child_node_id >= 0) {
				ValueGraphEdge edge;
				edge.id = static_cast<int>(edges_.size());
				edge.src_node_id = child_node_id;
				edge.dst_node_id = node_id;
				edge.dst_input_index = i;
				edge.value_type = port.value_type;
				edges_.push_back(edge);
			}
		}
	}

	nodes_[node_id].width = kNodeWidth;
	nodes_[node_id].height = calc_node_height(nodes_[node_id]);
	return node_id;
}

void
ValueGraphModel::collect_layer(
	const Layer::Handle& layer,
	const Time& time,
	bool include_unconnected_params,
	const ValueDesc& focus_param )
{
	if (!layer)
		return;
	if (layer_to_node_id_.count(layer.get()))
		return;

	const Layer::DynamicParamList& dyn_params = layer->dynamic_param_list();
	const Layer::Vocab vocab = layer->get_param_vocab();

	// Collect parameters to display on this layer node
	struct ParamItem {
		std::string name;
		std::string label;
		ValueNode::Handle dyn_vn;
		bool is_focus;
	};
	std::vector<ParamItem> items;

	for (Layer::Vocab::const_iterator it = vocab.begin(); it != vocab.end(); ++it) {
		const std::string& pname = it->get_name();
		Layer::DynamicParamList::const_iterator dit = dyn_params.find(pname);
		ValueNode::Handle dyn_vn;
		if (dit != dyn_params.end())
			dyn_vn = dit->second;
		const ValueDesc vd(layer, pname);
		const bool is_focus = value_descs_match(vd, focus_param);

		if (include_unconnected_params || dyn_vn || is_focus) {
			ParamItem pi;
			pi.name = pname;
			pi.label = it->get_local_name().empty() ? pname : it->get_local_name();
			pi.dyn_vn = dyn_vn;
			pi.is_focus = is_focus;
			items.push_back(pi);
		}
	}

	if (items.empty() && !include_unconnected_params)
		return;

	const int node_id = static_cast<int>(nodes_.size());
	layer_to_node_id_[layer.get()] = node_id;

	ValueGraphNode node;
	node.id = node_id;
	node.key = ptr_key("layer", layer.get());
	node.kind = VG_NODE_LAYER;
	node.layer = layer;
	node.title = layer->get_non_empty_description();
	node.subtitle = layer->get_local_name();
	node.has_output = false;
	node.output_type = &type_nil;
	nodes_.push_back(node);

	for (size_t i = 0; i < items.size(); ++i) {
		const ParamItem& pi = items[i];
		const ValueDesc vd(layer, pi.name);
		ValueGraphPort port;
		port.index = static_cast<int>(i);
		port.name = pi.name;
		port.label = pi.label;
		port.value_desc = vd;
		port.value_type = &vd.get_value_type();
		try {
			port.value_preview = format_value_preview(vd.get_value(time));
		} catch (...) {
			port.value_preview = "";
		}

		int src_id = -1;
		if (pi.dyn_vn) {
			src_id = ensure_valuenode_node(pi.dyn_vn, time, pi.dyn_vn->is_exported());
		}
		port.is_connected = (src_id >= 0);

		nodes_[node_id].inputs.push_back(port);

		if (src_id >= 0) {
			ValueGraphEdge edge;
			edge.id = static_cast<int>(edges_.size());
			edge.src_node_id = src_id;
			edge.dst_node_id = node_id;
			edge.dst_input_index = static_cast<int>(i);
			edge.value_type = port.value_type;
			edges_.push_back(edge);
		}
	}

	nodes_[node_id].width = kNodeWidth;
	nodes_[node_id].height = calc_node_height(nodes_[node_id]);
}

void
ValueGraphModel::build(
	const Canvas::Handle& canvas,
	const std::vector<Layer::Handle>& selected_layers,
	const ValueDesc& selected_param,
	const Time& time,
	ScopeMode scope,
	bool show_all_params,
	bool show_canvas_exports )
{
	nodes_.clear();
	edges_.clear();
	vn_to_node_id_.clear();
	layer_to_node_id_.clear();
	has_highlight_ = false;

	if (!canvas)
		return;

	if (scope == SCOPE_SELECTED_PARAM && selected_param.is_valid()) {
		if (selected_param.parent_is_layer()) {
			collect_layer(selected_param.get_layer(), time, show_all_params, selected_param);
		} else if (selected_param.is_value_node() && selected_param.get_value_node()) {
			ensure_valuenode_node(selected_param.get_value_node(), time, true);
		} else if (selected_param.parent_is_value_node() && selected_param.get_parent_value_node()) {
			ensure_valuenode_node(selected_param.get_parent_value_node(), time, true);
		}
	} else if (scope == SCOPE_WHOLE_CANVAS) {
		for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
			collect_layer(*it, time, show_all_params, selected_param);
		}
	} else {
		// SCOPE_SELECTED_LAYERS
		if (!selected_layers.empty()) {
			for (size_t i = 0; i < selected_layers.size(); ++i) {
				collect_layer(selected_layers[i], time, show_all_params, selected_param);
			}
		} else if (selected_param.is_valid() && selected_param.parent_is_layer()) {
			collect_layer(selected_param.get_layer(), time, show_all_params, selected_param);
		} else {
			// Fallback: show layers that already have dynamic ValueNodes so the graph isn't blank
			for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
				if ((*it) && !(*it)->dynamic_param_list().empty())
					collect_layer(*it, time, false, selected_param);
			}
		}
	}

	// Include canvas exported ValueNodes (Library) so the rigger can wire from them directly
	if (show_canvas_exports) {
		const ValueNodeList& vnl = canvas->value_node_list();
		for (ValueNodeList::const_iterator it = vnl.begin(); it != vnl.end(); ++it) {
			if (*it && (*it)->is_exported()) {
				ensure_valuenode_node(*it, time, true);
			}
		}
	}

	// Compute highlight path to selected parameter / ValueNode
	ValueNode::Handle selected_vn;
	if (selected_param.is_valid() && selected_param.is_value_node())
		selected_vn = selected_param.get_value_node();
	compute_highlight(selected_param, selected_vn);

	// Layered DAG auto-layout (preserving manual positions where available)
	compute_layout();
}

void
ValueGraphModel::compute_highlight(const ValueDesc& selected_vd, const ValueNode::Handle& selected_vn)
{
	if (!selected_vd.is_valid() && !selected_vn)
		return;

	std::set<int> upstream_nodes;
	std::set<int> downstream_nodes;
	std::set<int> active_edges;

	// Locate matching port or node
	for (size_t ni = 0; ni < nodes_.size(); ++ni) {
		ValueGraphNode& node = nodes_[ni];
		if (selected_vn && node.value_node == selected_vn) {
			node.is_selected_target = true;
			node.on_highlighted_path = true;
			upstream_nodes.insert(node.id);
			downstream_nodes.insert(node.id);
			has_highlight_ = true;
		}
		for (size_t pi = 0; pi < node.inputs.size(); ++pi) {
			if (value_descs_match(node.inputs[pi].value_desc, selected_vd)) {
				node.inputs[pi].is_selected_target = true;
				node.inputs[pi].on_highlighted_path = true;
				node.is_selected_target = true;
				node.on_highlighted_path = true;
				has_highlight_ = true;

				// Seed upstream walk from edges entering this exact port
				for (size_t ei = 0; ei < edges_.size(); ++ei) {
					if (edges_[ei].dst_node_id == node.id
					 && edges_[ei].dst_input_index == static_cast<int>(pi))
					{
						active_edges.insert(edges_[ei].id);
						upstream_nodes.insert(edges_[ei].src_node_id);
					}
				}
			}
		}
	}

	if (!has_highlight_)
		return;

	// BFS upstream (all sources feeding into the target)
	{
		std::queue<int> q;
		for (std::set<int>::const_iterator it = upstream_nodes.begin(); it != upstream_nodes.end(); ++it)
			q.push(*it);
		while (!q.empty()) {
			const int cur = q.front();
			q.pop();
			nodes_[cur].on_highlighted_path = true;
			for (size_t ei = 0; ei < edges_.size(); ++ei) {
				if (edges_[ei].dst_node_id == cur) {
					active_edges.insert(edges_[ei].id);
					const int pi = edges_[ei].dst_input_index;
					if (pi >= 0 && static_cast<size_t>(pi) < nodes_[cur].inputs.size())
						nodes_[cur].inputs[pi].on_highlighted_path = true;
					if (!upstream_nodes.count(edges_[ei].src_node_id)) {
						upstream_nodes.insert(edges_[ei].src_node_id);
						q.push(edges_[ei].src_node_id);
					}
				}
			}
		}
	}

	// BFS downstream (if an exported/intermediate node was selected, highlight consumers too)
	{
		std::queue<int> q;
		for (std::set<int>::const_iterator it = downstream_nodes.begin(); it != downstream_nodes.end(); ++it)
			q.push(*it);
		while (!q.empty()) {
			const int cur = q.front();
			q.pop();
			nodes_[cur].on_highlighted_path = true;
			for (size_t ei = 0; ei < edges_.size(); ++ei) {
				if (edges_[ei].src_node_id == cur) {
					active_edges.insert(edges_[ei].id);
					const int dst = edges_[ei].dst_node_id;
					const int pi = edges_[ei].dst_input_index;
					if (pi >= 0 && static_cast<size_t>(pi) < nodes_[dst].inputs.size())
						nodes_[dst].inputs[pi].on_highlighted_path = true;
					if (!downstream_nodes.count(dst)) {
						downstream_nodes.insert(dst);
						q.push(dst);
					}
				}
			}
		}
	}

	for (size_t ei = 0; ei < edges_.size(); ++ei) {
		if (active_edges.count(edges_[ei].id))
			edges_[ei].on_highlighted_path = true;
	}
}

void
ValueGraphModel::compute_layout()
{
	const size_t n = nodes_.size();
	if (n == 0)
		return;

	// Build adjacency lists (src -> dst)
	std::vector<std::vector<int> > out_adj(n), in_adj(n);
	std::vector<int> in_degree(n, 0);
	for (size_t ei = 0; ei < edges_.size(); ++ei) {
		const int s = edges_[ei].src_node_id;
		const int d = edges_[ei].dst_node_id;
		if (s >= 0 && d >= 0 && s < static_cast<int>(n) && d < static_cast<int>(n) && s != d) {
			out_adj[s].push_back(d);
			in_adj[d].push_back(s);
			++in_degree[d];
		}
	}

	// 1. Topological longest-path column assignment (Left -> Right)
	std::vector<int> col(n, 0);
	std::queue<int> q;
	for (size_t i = 0; i < n; ++i) {
		if (in_degree[i] == 0)
			q.push(static_cast<int>(i));
	}

	int max_col = 0;
	while (!q.empty()) {
		const int u = q.front();
		q.pop();
		for (size_t k = 0; k < out_adj[u].size(); ++k) {
			const int v = out_adj[u][k];
			if (col[v] < col[u] + 1)
				col[v] = col[u] + 1;
			if (col[v] > max_col)
				max_col = col[v];
			if (--in_degree[v] == 0)
				q.push(v);
		}
	}

	// Align all layer sink nodes cleanly to the rightmost column so outputs line up
	for (size_t i = 0; i < n; ++i) {
		if (nodes_[i].kind == VG_NODE_LAYER && max_col > 0) {
			col[i] = max_col;
		}
	}

	std::vector<std::vector<int> > columns(static_cast<size_t>(max_col) + 1);
	for (size_t i = 0; i < n; ++i) {
		nodes_[i].column = col[i];
		columns[col[i]].push_back(static_cast<int>(i));
	}

	// 2. Barycenter crossing-minimization sweeps (4 iterations)
	std::vector<double> rank(n, 0.0);
	for (size_t c = 0; c < columns.size(); ++c) {
		for (size_t r = 0; r < columns[c].size(); ++r)
			rank[columns[c][r]] = static_cast<double>(r);
	}

	for (int iter = 0; iter < 4; ++iter) {
		// Left -> Right sweep
		for (size_t c = 1; c < columns.size(); ++c) {
			std::vector<std::pair<double, int> > scored;
			scored.reserve(columns[c].size());
			for (size_t r = 0; r < columns[c].size(); ++r) {
				const int u = columns[c][r];
				double sum = 0.0;
				int cnt = 0;
				for (size_t k = 0; k < in_adj[u].size(); ++k) {
					sum += rank[in_adj[u][k]];
					++cnt;
				}
				const double score = (cnt > 0) ? (sum / cnt) : rank[u];
				scored.push_back(std::make_pair(score, u));
			}
			std::stable_sort(scored.begin(), scored.end());
			for (size_t r = 0; r < scored.size(); ++r) {
				columns[c][r] = scored[r].second;
				rank[scored[r].second] = static_cast<double>(r);
			}
		}

		// Right -> Left sweep
		for (int c = static_cast<int>(columns.size()) - 2; c >= 0; --c) {
			std::vector<std::pair<double, int> > scored;
			scored.reserve(columns[c].size());
			for (size_t r = 0; r < columns[c].size(); ++r) {
				const int u = columns[c][r];
				double sum = 0.0;
				int cnt = 0;
				for (size_t k = 0; k < out_adj[u].size(); ++k) {
					sum += rank[out_adj[u][k]];
					++cnt;
				}
				const double score = (cnt > 0) ? (sum / cnt) : rank[u];
				scored.push_back(std::make_pair(score, u));
			}
			std::stable_sort(scored.begin(), scored.end());
			for (size_t r = 0; r < scored.size(); ++r) {
				columns[c][r] = scored[r].second;
				rank[scored[r].second] = static_cast<double>(r);
			}
		}
	}

	// 3. Assign non-overlapping (x, y) coordinates, vertically centered per column
	std::vector<double> col_heights(columns.size(), 0.0);
	double max_col_height = 0.0;
	for (size_t c = 0; c < columns.size(); ++c) {
		double h = 0.0;
		for (size_t r = 0; r < columns[c].size(); ++r) {
			h += nodes_[columns[c][r]].height;
			if (r + 1 < columns[c].size())
				h += kRowGap;
		}
		col_heights[c] = h;
		if (h > max_col_height)
			max_col_height = h;
	}

	for (size_t c = 0; c < columns.size(); ++c) {
		const double col_x = 32.0 + static_cast<double>(c) * (kNodeWidth + kColumnGap);
		double cur_y = 32.0 + (max_col_height - col_heights[c]) * 0.5;
		for (size_t r = 0; r < columns[c].size(); ++r) {
			ValueGraphNode& node = nodes_[columns[c][r]];
			std::map<std::string, std::pair<double, double> >::const_iterator mp =
				manual_positions_.find(node.key);
			if (mp != manual_positions_.end()) {
				node.x = mp->second.first;
				node.y = mp->second.second;
			} else {
				node.x = col_x;
				node.y = cur_y;
			}
			cur_y += node.height + kRowGap;
		}
	}
}

const ValueGraphNode*
ValueGraphModel::find_node(int id) const
{
	if (id < 0 || static_cast<size_t>(id) >= nodes_.size())
		return nullptr;
	return &nodes_[id];
}

const ValueGraphEdge*
ValueGraphModel::find_edge(int id) const
{
	if (id < 0 || static_cast<size_t>(id) >= edges_.size())
		return nullptr;
	return &edges_[id];
}

int
ValueGraphModel::find_node_by_valuenode(const ValueNode::Handle& vn) const
{
	if (!vn)
		return -1;
	for (size_t i = 0; i < nodes_.size(); ++i) {
		if (nodes_[i].value_node == vn)
			return nodes_[i].id;
	}
	return -1;
}

void
ValueGraphModel::set_node_position(int node_id, double x, double y)
{
	if (node_id < 0 || static_cast<size_t>(node_id) >= nodes_.size())
		return;
	nodes_[node_id].x = x;
	nodes_[node_id].y = y;
	manual_positions_[nodes_[node_id].key] = std::make_pair(x, y);
}

void
ValueGraphModel::reset_layout()
{
	manual_positions_.clear();
	compute_layout();
}

bool
ValueGraphModel::compute_bounds(double& min_x, double& min_y, double& max_x, double& max_y) const
{
	if (nodes_.empty())
		return false;
	min_x = nodes_[0].x;
	min_y = nodes_[0].y;
	max_x = nodes_[0].x + nodes_[0].width;
	max_y = nodes_[0].y + nodes_[0].height;
	for (size_t i = 1; i < nodes_.size(); ++i) {
		min_x = std::min(min_x, nodes_[i].x);
		min_y = std::min(min_y, nodes_[i].y);
		max_x = std::max(max_x, nodes_[i].x + nodes_[i].width);
		max_y = std::max(max_y, nodes_[i].y + nodes_[i].height);
	}
	return true;
}

bool
ValueGraphModel::verify_no_overlaps() const
{
	for (size_t i = 0; i < nodes_.size(); ++i) {
		const ValueGraphNode& a = nodes_[i];
		for (size_t j = i + 1; j < nodes_.size(); ++j) {
			const ValueGraphNode& b = nodes_[j];
			const bool overlap_x = (a.x < b.x + b.width) && (a.x + a.width > b.x);
			const bool overlap_y = (a.y < b.y + b.height) && (a.y + a.height > b.y);
			if (overlap_x && overlap_y)
				return false;
		}
	}
	return true;
}

std::vector<ConverterChoice>
ValueGraphModel::list_compatible_converters(Type& type)
{
	std::vector<ConverterChoice> result;
	const ValueNodeRegistry::Book& book = ValueNodeRegistry::book();
	for (ValueNodeRegistry::Book::const_iterator it = book.begin(); it != book.end(); ++it) {
		if (it->second.check_type && it->second.check_type(type)) {
			ConverterChoice c;
			c.name = it->first;
			c.local_name = it->second.get_local_name();
			result.push_back(c);
		}
	}
	std::sort(result.begin(), result.end(),
		[](const ConverterChoice& a, const ConverterChoice& b) {
			return a.local_name < b.local_name;
		});
	return result;
}

bool
ValueGraphModel::can_connect(const ValueNode::Handle& src, const ValueDesc& dest)
{
	if (!src || !dest.is_valid())
		return false;
	if (dest.get_value_type() != src->get_type())
		return false;
	if (dest.parent_is_layer()
	 && dest.get_layer()
	 && dest.get_layer()->get_name() == "duplicate"
	 && dest.get_param_name() == "index")
		return false;
	if (dest.parent_is_value_node() && dest.get_parent_value_node()) {
		if (src->is_ancestor_of(dest.get_parent_value_node()))
			return false;
	}
	return true;
}

bool
ValueGraphModel::connect(
	const etl::handle<CanvasInterface>& ci,
	const ValueDesc& dest,
	const ValueNode::Handle& src )
{
	if (!ci || !ci->get_instance() || !can_connect(src, dest))
		return false;

	Action::Handle action = Action::create("ValueDescConnect");
	if (!action)
		return false;
	action->set_param("canvas", ci->get_canvas());
	action->set_param("canvas_interface", ci);
	action->set_param("dest", dest);
	action->set_param("src", src);
	if (!action->is_ready())
		return false;
	return ci->get_instance()->perform_action(action);
}

bool
ValueGraphModel::disconnect(
	const etl::handle<CanvasInterface>& ci,
	const ValueDesc& dest,
	const Time& time )
{
	if (!ci || !ci->get_instance() || !dest.is_valid())
		return false;

	Action::Handle action = Action::create("ValueDescDisconnect");
	if (!action)
		return false;
	action->set_param("canvas", ci->get_canvas());
	action->set_param("canvas_interface", ci);
	action->set_param("value_desc", dest);
	action->set_param("time", time);
	if (!action->is_ready())
		return false;
	return ci->get_instance()->perform_action(action);
}

bool
ValueGraphModel::convert(
	const etl::handle<CanvasInterface>& ci,
	const ValueDesc& dest,
	const std::string& converter_name,
	const Time& time )
{
	if (!ci || !ci->get_instance() || !dest.is_valid() || converter_name.empty())
		return false;

	Action::Handle action = Action::create("ValueDescConvert");
	if (!action)
		return false;
	action->set_param("canvas", ci->get_canvas());
	action->set_param("canvas_interface", ci);
	action->set_param("value_desc", dest);
	action->set_param("type", converter_name);
	action->set_param("time", time);
	if (!action->is_ready())
		return false;
	return ci->get_instance()->perform_action(action);
}

bool
ValueGraphModel::export_value(
	const etl::handle<CanvasInterface>& ci,
	const ValueDesc& dest,
	const std::string& export_id )
{
	if (!ci || !ci->get_instance() || !dest.is_valid() || export_id.empty())
		return false;

	Action::Handle action = Action::create("ValueDescExport");
	if (!action)
		return false;
	action->set_param("canvas", ci->get_canvas());
	action->set_param("canvas_interface", ci);
	action->set_param("value_desc", dest);
	action->set_param("name", export_id);
	if (!action->is_ready())
		return false;
	return ci->get_instance()->perform_action(action);
}

} // namespace synfigapp
