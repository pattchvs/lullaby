/* === L U L L A B Y ======================================================= */
/*!	\file lullaby_node_graph.cpp
**	\brief Implementation of LullabyNodeGraph model and XML serialization.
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

#include "lullaby_node_graph.h"

#include <algorithm>
#include <cstdlib>
#include <iomanip>
#include <set>
#include <sstream>
#include <unordered_map>

#include <libxml++/libxml++.h>

#endif

using namespace synfig;

namespace {

String xml_escape(const String& input)
{
	String out;
	out.reserve(input.size() + 16);
	for (char c : input) {
		switch (c) {
		case '&':  out += "&amp;";  break;
		case '<':  out += "&lt;";   break;
		case '>':  out += "&gt;";   break;
		case '"':  out += "&quot;"; break;
		case '\'': out += "&apos;"; break;
		default:   out.push_back(c); break;
		}
	}
	return out;
}

String get_attr(const xmlpp::Element* el, const char* name, const String& fallback = String())
{
	if (!el)
		return fallback;
	const xmlpp::Attribute* attr = el->get_attribute(name);
	return attr ? String(attr->get_value()) : fallback;
}

bool get_bool_attr(const xmlpp::Element* el, const char* name, bool fallback)
{
	const String v = get_attr(el, name);
	if (v.empty())
		return fallback;
	return v == "true" || v == "1" || v == "yes";
}

int get_int_attr(const xmlpp::Element* el, const char* name, int fallback)
{
	const String v = get_attr(el, name);
	if (v.empty())
		return fallback;
	return std::atoi(v.c_str());
}

Real get_real_attr(const xmlpp::Element* el, const char* name, Real fallback)
{
	const String v = get_attr(el, name);
	if (v.empty())
		return fallback;
	std::istringstream iss(v);
	iss.imbue(std::locale::classic());
	double parsed = fallback;
	if (iss >> parsed)
		return Real(parsed);
	return fallback;
}

String format_real(Real v)
{
	std::ostringstream oss;
	oss.imbue(std::locale::classic());
	oss << std::setprecision(7) << double(v);
	return oss.str();
}

} // anonymous namespace

void
LullabyNodeGraph::clear()
{
	version = 1;
	output_node_id.clear();
	nodes.clear();
	links.clear();
	group_positions.clear();
	backdrops.clear();
}

const LullabyGraphNode*
LullabyNodeGraph::find_node(const String& id) const
{
	for (const auto& n : nodes) {
		if (n.id == id)
			return &n;
	}
	return nullptr;
}

LullabyGraphNode*
LullabyNodeGraph::find_node(const String& id)
{
	for (auto& n : nodes) {
		if (n.id == id)
			return &n;
	}
	return nullptr;
}

const LullabyGraphGroupPos*
LullabyNodeGraph::find_group_pos(const String& path) const
{
	for (const auto& gp : group_positions) {
		if (gp.path == path)
			return &gp;
	}
	return nullptr;
}

void
LullabyNodeGraph::set_group_pos(const String& path, Real x, Real y)
{
	if (path.empty())
		return;
	for (auto& gp : group_positions) {
		if (gp.path == path) {
			gp.x = x;
			gp.y = y;
			return;
		}
	}
	group_positions.push_back(LullabyGraphGroupPos(path, x, y));
}

std::vector<LullabyGraphLink>
LullabyNodeGraph::incoming_links(const String& node_id, const String& kind) const
{
	std::vector<LullabyGraphLink> result;
	for (const auto& l : links) {
		if (l.to == node_id && (kind.empty() || l.kind == kind))
			result.push_back(l);
	}
	std::stable_sort(result.begin(), result.end(),
		[](const LullabyGraphLink& a, const LullabyGraphLink& b) {
			return a.to_port < b.to_port;
		});
	return result;
}

std::vector<LullabyGraphLink>
LullabyNodeGraph::outgoing_links(const String& node_id, const String& kind) const
{
	std::vector<LullabyGraphLink> result;
	for (const auto& l : links) {
		if (l.from == node_id && (kind.empty() || l.kind == kind))
			result.push_back(l);
	}
	return result;
}

bool
LullabyNodeGraph::has_cycle() const
{
	// Check cycles independently for transform and image link kinds.
	for (const char* kind : {"transform", "image"}) {
		std::unordered_map<String, std::vector<String>> adj;
		for (const auto& l : links) {
			if (l.kind == kind)
				adj[l.from].push_back(l.to);
		}
		// 0 = unvisited, 1 = visiting, 2 = done
		std::unordered_map<String, int> state;
		std::vector<std::pair<String, size_t>> stack;
		for (const auto& n : nodes) {
			if (state[n.id] != 0)
				continue;
			state[n.id] = 1;
			stack.emplace_back(n.id, 0);
			while (!stack.empty()) {
				const String& cur = stack.back().first;
				size_t& idx = stack.back().second;
				const auto it = adj.find(cur);
				if (it == adj.end() || idx >= it->second.size()) {
					state[cur] = 2;
					stack.pop_back();
					continue;
				}
				const String& nxt = it->second[idx++];
				const int st = state[nxt];
				if (st == 1)
					return true;
				if (st == 0) {
					state[nxt] = 1;
					stack.emplace_back(nxt, 0);
				}
			}
		}
	}
	return false;
}

namespace {

void compact_composite_ports(LullabyNodeGraph& g, const String& node_id)
{
	const LullabyGraphNode* node = g.find_node(node_id);
	if (!node || node->type != "composite")
		return;
	std::vector<size_t> indices;
	for (size_t i = 0; i < g.links.size(); ++i) {
		if (g.links[i].to == node_id && g.links[i].kind == "image")
			indices.push_back(i);
	}
	std::stable_sort(indices.begin(), indices.end(),
		[&](size_t a, size_t b) { return g.links[a].to_port < g.links[b].to_port; });
	for (size_t k = 0; k < indices.size(); ++k)
		g.links[indices[k]].to_port = static_cast<int>(k);
}

} // anonymous namespace

String
LullabyNodeGraph::make_unique_id(const String& base) const
{
	const String root = base.empty() ? "Node" : base;
	if (!find_node(root))
		return root;
	for (int i = 1; i < 100000; ++i) {
		String candidate = root + "_" + std::to_string(i);
		if (!find_node(candidate))
			return candidate;
	}
	return root + "_new";
}

bool
LullabyNodeGraph::add_node(const LullabyGraphNode& node)
{
	if (node.id.empty() || find_node(node.id) != nullptr)
		return false;
	nodes.push_back(node);
	return true;
}

bool
LullabyNodeGraph::remove_node(const String& node_id)
{
	auto it = std::find_if(nodes.begin(), nodes.end(),
		[&](const LullabyGraphNode& n) { return n.id == node_id; });
	if (it == nodes.end())
		return false;
	nodes.erase(it);

	std::set<String> affected_composites;
	links.erase(
		std::remove_if(links.begin(), links.end(),
			[&](const LullabyGraphLink& l) {
				if (l.from == node_id || l.to == node_id) {
					if (l.to != node_id && l.kind == "image")
						affected_composites.insert(l.to);
					return true;
				}
				return false;
			}),
		links.end());

	for (const auto& cid : affected_composites)
		compact_composite_ports(*this, cid);

	if (output_node_id == node_id)
		output_node_id.clear();
	return true;
}

bool
LullabyNodeGraph::add_link(const LullabyGraphLink& raw_link)
{
	if (raw_link.from.empty() || raw_link.to.empty() || raw_link.from == raw_link.to)
		return false;
	const LullabyGraphNode* src = find_node(raw_link.from);
	const LullabyGraphNode* dst = find_node(raw_link.to);
	if (!src || !dst)
		return false;

	LullabyGraphLink link = raw_link;
	if (link.kind.empty())
		link.kind = "image";

	const std::vector<LullabyGraphLink> backup = links;

	if (link.kind == "transform") {
		link.from_port = 0;
		link.to_port = 0;
		// Each node has a single transform parent; replace any previous parent link.
		links.erase(
			std::remove_if(links.begin(), links.end(),
				[&](const LullabyGraphLink& l) {
					return l.to == link.to && l.kind == "transform";
				}),
			links.end());
	} else if (dst->type == "composite") {
		// Prevent duplicate link from the same source into the same composite.
		for (const auto& l : links) {
			if (l.from == link.from && l.from_port == link.from_port && l.to == link.to && l.kind == "image")
				return false;
		}
		if (link.to_port < 0) {
			int max_port = -1;
			for (const auto& l : links) {
				if (l.to == link.to && l.kind == "image" && l.to_port > max_port)
					max_port = l.to_port;
			}
			link.to_port = max_port + 1;
		} else {
			// Shift existing links at >= to_port up by 1 so inserting at a specific slot works cleanly.
			for (auto& l : links) {
				if (l.to == link.to && l.kind == "image" && l.to_port >= link.to_port)
					l.to_port += 1;
			}
		}
	} else {
		// Single-input port (Cutter port 0/1, Auto-Patch, ArtLayer, Effect, Display): replace existing on that port.
		links.erase(
			std::remove_if(links.begin(), links.end(),
				[&](const LullabyGraphLink& l) {
					return l.to == link.to && l.to_port == link.to_port && l.kind == link.kind;
				}),
			links.end());
	}

	links.push_back(link);
	if (has_cycle()) {
		links = backup;
		return false;
	}
	if (dst->type == "composite" && link.kind == "image")
		compact_composite_ports(*this, dst->id);
	return true;
}

bool
LullabyNodeGraph::remove_link(const String& from, int from_port, const String& to, int to_port, const String& kind)
{
	auto it = std::find_if(links.begin(), links.end(),
		[&](const LullabyGraphLink& l) {
			return l.from == from && l.from_port == from_port
				&& l.to == to && l.to_port == to_port && l.kind == kind;
		});
	if (it == links.end())
		return false;
	links.erase(it);
	if (kind == "image")
		compact_composite_ports(*this, to);
	return true;
}

bool
LullabyNodeGraph::reorder_composite_port(const String& composite_id, int from_index, int to_index)
{
	const LullabyGraphNode* node = find_node(composite_id);
	if (!node || node->type != "composite")
		return false;
	std::vector<size_t> indices;
	for (size_t i = 0; i < links.size(); ++i) {
		if (links[i].to == composite_id && links[i].kind == "image")
			indices.push_back(i);
	}
	std::stable_sort(indices.begin(), indices.end(),
		[&](size_t a, size_t b) { return links[a].to_port < links[b].to_port; });

	const int count = static_cast<int>(indices.size());
	if (from_index < 0 || from_index >= count || to_index < 0 || to_index >= count || from_index == to_index)
		return false;

	const size_t moved = indices[from_index];
	indices.erase(indices.begin() + from_index);
	indices.insert(indices.begin() + to_index, moved);
	for (int k = 0; k < count; ++k)
		links[indices[k]].to_port = k;
	return true;
}

std::vector<String>
LullabyNodeGraph::list_groups() const
{
	std::set<String> uniq;
	for (const auto& n : nodes) {
		if (!n.group.empty())
			uniq.insert(n.group);
	}
	return std::vector<String>(uniq.begin(), uniq.end());
}

bool
LullabyNodeGraph::group_nodes(const std::vector<String>& node_ids, const String& group_path)
{
	if (node_ids.empty() || group_path.empty())
		return false;

	std::set<String> id_set(node_ids.begin(), node_ids.end());
	bool changed = false;

	// Determine parent prefix of group_path (e.g. "A/B" -> "A", "B" -> "")
	String parent_prefix;
	const size_t slash = group_path.rfind('/');
	if (slash != String::npos)
		parent_prefix = group_path.substr(0, slash);

	Real sum_x = 0.0, sum_y = 0.0;
	int moved_count = 0;

	for (auto& n : nodes) {
		if (id_set.find(n.id) == id_set.end())
			continue;
		if (n.group == parent_prefix) {
			n.group = group_path;
			sum_x += n.x;
			sum_y += n.y;
			++moved_count;
			changed = true;
		} else if (!parent_prefix.empty()
		        && n.group.size() > parent_prefix.size()
		        && n.group.compare(0, parent_prefix.size(), parent_prefix) == 0
		        && n.group[parent_prefix.size()] == '/') {
			n.group = group_path + n.group.substr(parent_prefix.size());
			sum_x += n.x;
			sum_y += n.y;
			++moved_count;
			changed = true;
		} else if (parent_prefix.empty() && !n.group.empty()) {
			n.group = group_path + "/" + n.group;
			sum_x += n.x;
			sum_y += n.y;
			++moved_count;
			changed = true;
		}
	}
	if (changed && moved_count > 0 && !find_group_pos(group_path))
		set_group_pos(group_path, sum_x / Real(moved_count), sum_y / Real(moved_count));
	return changed;
}

bool
LullabyNodeGraph::ungroup_nodes(const String& group_path)
{
	if (group_path.empty())
		return false;

	String parent_prefix;
	const size_t slash = group_path.rfind('/');
	if (slash != String::npos)
		parent_prefix = group_path.substr(0, slash);

	const String prefix_slash = group_path + "/";
	bool changed = false;

	for (auto& n : nodes) {
		if (n.group == group_path) {
			n.group = parent_prefix;
			changed = true;
		} else if (n.group.size() > prefix_slash.size()
		        && n.group.compare(0, prefix_slash.size(), prefix_slash) == 0) {
			const String suffix = n.group.substr(prefix_slash.size());
			n.group = parent_prefix.empty() ? suffix : (parent_prefix + "/" + suffix);
			changed = true;
		}
	}
	if (changed) {
		// Drop the ungrouped box position and remap nested group positions & backdrops up one level.
		group_positions.erase(
			std::remove_if(group_positions.begin(), group_positions.end(),
				[&](const LullabyGraphGroupPos& gp) { return gp.path == group_path; }),
			group_positions.end());
		for (auto& gp : group_positions) {
			if (gp.path.size() > prefix_slash.size()
			 && gp.path.compare(0, prefix_slash.size(), prefix_slash) == 0) {
				const String suffix = gp.path.substr(prefix_slash.size());
				gp.path = parent_prefix.empty() ? suffix : (parent_prefix + "/" + suffix);
			}
		}
		for (auto& bd : backdrops) {
			if (bd.group == group_path) {
				bd.group = parent_prefix;
			} else if (bd.group.size() > prefix_slash.size()
			        && bd.group.compare(0, prefix_slash.size(), prefix_slash) == 0) {
				const String suffix = bd.group.substr(prefix_slash.size());
				bd.group = parent_prefix.empty() ? suffix : (parent_prefix + "/" + suffix);
			}
		}
	}
	return changed;
}

void
LullabyNodeGraph::auto_layout(const String& scope_group, bool all_groups)
{
	std::vector<size_t> scoped;
	std::unordered_map<String, size_t> id_to_scoped_idx;
	for (size_t i = 0; i < nodes.size(); ++i) {
		if (!all_groups && nodes[i].group != scope_group)
			continue;
		id_to_scoped_idx[nodes[i].id] = scoped.size();
		scoped.push_back(i);
	}
	if (scoped.empty())
		return;

	const size_t ncount = scoped.size();
	std::vector< std::vector<size_t> > adj(ncount);
	std::vector<int> indeg(ncount, 0);

	for (size_t i = 0; i < links.size(); ++i) {
		const auto it_from = id_to_scoped_idx.find(links[i].from);
		const auto it_to = id_to_scoped_idx.find(links[i].to);
		if (it_from == id_to_scoped_idx.end() || it_to == id_to_scoped_idx.end())
			continue;
		if (it_from->second == it_to->second)
			continue;
		adj[it_from->second].push_back(it_to->second);
		indeg[it_to->second] += 1;
	}

	// Longest-path topological layering (top-to-bottom: Pegs -> Drawings -> Effects -> Composite -> Display)
	std::vector<int> layer(ncount, 0);
	std::vector<size_t> q;
	for (size_t i = 0; i < ncount; ++i) {
		if (indeg[i] == 0)
			q.push_back(i);
	}
	size_t head = 0;
	while (head < q.size()) {
		const size_t u = q[head++];
		for (size_t k = 0; k < adj[u].size(); ++k) {
			const size_t v = adj[u][k];
			if (layer[v] < layer[u] + 1)
				layer[v] = layer[u] + 1;
			if (--indeg[v] == 0)
				q.push_back(v);
		}
	}

	int max_layer = 0;
	for (size_t i = 0; i < ncount; ++i) {
		if (layer[i] > max_layer)
			max_layer = layer[i];
	}

	std::vector< std::vector<size_t> > rows(static_cast<size_t>(max_layer + 1));
	for (size_t i = 0; i < ncount; ++i)
		rows[static_cast<size_t>(layer[i])].push_back(i);

	// 2-pass barycenter horizontal ordering to minimize cable crossings
	std::vector<double> order_x(ncount, 0.0);
	for (size_t r = 0; r < rows.size(); ++r) {
		for (size_t c = 0; c < rows[r].size(); ++c)
			order_x[rows[r][c]] = static_cast<double>(c);
	}
	std::vector< std::vector<size_t> > rev_adj(ncount);
	for (size_t u = 0; u < ncount; ++u)
		for (size_t k = 0; k < adj[u].size(); ++k)
			rev_adj[adj[u][k]].push_back(u);

	for (int pass = 0; pass < 2; ++pass) {
		for (size_t r = 1; r < rows.size(); ++r) {
			std::vector< std::pair<double, size_t> > scored;
			for (size_t c = 0; c < rows[r].size(); ++c) {
				const size_t u = rows[r][c];
				double sum = 0.0;
				if (!rev_adj[u].empty()) {
					for (size_t k = 0; k < rev_adj[u].size(); ++k)
						sum += order_x[rev_adj[u][k]];
					sum /= static_cast<double>(rev_adj[u].size());
				} else {
					sum = order_x[u];
				}
				scored.push_back(std::make_pair(sum, u));
			}
			std::stable_sort(scored.begin(), scored.end(),
				[](const std::pair<double, size_t>& a, const std::pair<double, size_t>& b) {
					return a.first < b.first;
				});
			for (size_t c = 0; c < scored.size(); ++c) {
				rows[r][c] = scored[c].second;
				order_x[scored[c].second] = static_cast<double>(c);
			}
		}
	}

	const Real kSpacingX = 148.0;
	const Real kSpacingY = 66.0;
	for (size_t r = 0; r < rows.size(); ++r) {
		const size_t count = rows[r].size();
		const Real start_x = -0.5 * static_cast<Real>(count > 0 ? count - 1 : 0) * kSpacingX;
		for (size_t c = 0; c < count; ++c) {
			LullabyGraphNode& node = nodes[scoped[rows[r][c]]];
			node.x = start_x + static_cast<Real>(c) * kSpacingX;
			node.y = static_cast<Real>(r) * kSpacingY;
		}
	}
}

String
LullabyNodeGraph::to_xml() const
{
	std::ostringstream out;
	out.imbue(std::locale::classic());
	out << "<lullaby_graph version=\"" << version << "\"";
	if (!output_node_id.empty())
		out << " output=\"" << xml_escape(output_node_id) << "\"";
	out << ">\n";

	for (const auto& n : nodes) {
		out << "  <node id=\"" << xml_escape(n.id) << "\""
		    << " type=\"" << xml_escape(n.type) << "\""
		    << " name=\"" << xml_escape(n.name) << "\"";
		if (!n.layer.empty())
			out << " layer=\"" << xml_escape(n.layer) << "\"";
		if (!n.group.empty())
			out << " group=\"" << xml_escape(n.group) << "\"";
		if (n.type == "composite" && !n.mode.empty())
			out << " mode=\"" << xml_escape(n.mode) << "\"";
		if (n.type == "art_layer" && !n.art.empty())
			out << " art=\"" << xml_escape(n.art) << "\"";
		if (n.type == "effect" && !n.effect_type.empty())
			out << " effect_type=\"" << xml_escape(n.effect_type) << "\"";
		if (n.type == "cutter")
			out << " inverted=\"" << (n.inverted ? "true" : "false") << "\"";
		if (!n.enabled)
			out << " enabled=\"false\"";
		if (n.type == "drawing") {
			if (!n.read_underlay)  out << " underlay=\"false\"";
			if (!n.read_color_art) out << " color_art=\"false\"";
			if (!n.read_line_art)  out << " line_art=\"false\"";
			if (!n.read_overlay)   out << " overlay=\"false\"";
		}
		if (n.opacity < Real(0.999999))
			out << " opacity=\"" << format_real(n.opacity) << "\"";
		out << " x=\"" << format_real(n.x) << "\" y=\"" << format_real(n.y) << "\"";
		if (n.params.empty()) {
			out << "/>\n";
		} else {
			out << ">\n";
			for (const auto& kv : n.params) {
				out << "    <param key=\"" << xml_escape(kv.first)
				    << "\" value=\"" << xml_escape(kv.second) << "\"/>\n";
			}
			out << "  </node>\n";
		}
	}

	for (const auto& l : links) {
		out << "  <link from=\"" << xml_escape(l.from) << "\""
		    << " from_port=\"" << l.from_port << "\""
		    << " to=\"" << xml_escape(l.to) << "\""
		    << " to_port=\"" << l.to_port << "\""
		    << " kind=\"" << xml_escape(l.kind) << "\"/>\n";
	}

	for (const auto& gp : group_positions) {
		if (gp.path.empty())
			continue;
		out << "  <group_pos path=\"" << xml_escape(gp.path) << "\""
		    << " x=\"" << format_real(gp.x) << "\""
		    << " y=\"" << format_real(gp.y) << "\"/>\n";
	}

	for (const auto& bd : backdrops) {
		if (bd.w <= 0.0 || bd.h <= 0.0)
			continue;
		out << "  <backdrop";
		if (!bd.group.empty())
			out << " group=\"" << xml_escape(bd.group) << "\"";
		if (!bd.title.empty())
			out << " title=\"" << xml_escape(bd.title) << "\"";
		if (!bd.description.empty())
			out << " description=\"" << xml_escape(bd.description) << "\"";
		if (!bd.color.empty())
			out << " color=\"" << xml_escape(bd.color) << "\"";
		out << " x=\"" << format_real(bd.x) << "\""
		    << " y=\"" << format_real(bd.y) << "\""
		    << " w=\"" << format_real(bd.w) << "\""
		    << " h=\"" << format_real(bd.h) << "\"/>\n";
	}

	out << "</lullaby_graph>\n";
	return out.str();
}

bool
LullabyNodeGraph::parse_xml(const String& xml_text, LullabyNodeGraph& out_graph, String* out_error)
{
	out_graph.clear();
	if (xml_text.empty())
		return true;

	try {
		xmlpp::DomParser parser;
		parser.parse_memory(xml_text);
		if (!parser) {
			if (out_error) *out_error = "failed to parse lullaby_graph XML";
			return false;
		}
		const xmlpp::Element* root = parser.get_document()->get_root_node();
		if (!root || root->get_name() != "lullaby_graph") {
			if (out_error) *out_error = "root element must be <lullaby_graph>";
			return false;
		}

		out_graph.version = get_int_attr(root, "version", 1);
		out_graph.output_node_id = get_attr(root, "output");

		for (const auto* child_node : root->get_children()) {
			const auto* el = dynamic_cast<const xmlpp::Element*>(child_node);
			if (!el)
				continue;
			const String tag = el->get_name();
			if (tag == "node") {
				LullabyGraphNode n;
				n.id = get_attr(el, "id");
				if (n.id.empty())
					continue;
				n.type = get_attr(el, "type", "drawing");
				n.name = get_attr(el, "name", n.id);
				n.layer = get_attr(el, "layer");
				n.group = get_attr(el, "group");
				n.mode = get_attr(el, "mode", "passthrough");
				n.art = get_attr(el, "art");
				n.effect_type = get_attr(el, "effect_type");
				n.inverted = get_bool_attr(el, "inverted", false);
				n.enabled = get_bool_attr(el, "enabled", true);
				n.read_underlay = get_bool_attr(el, "underlay", true);
				n.read_color_art = get_bool_attr(el, "color_art", true);
				n.read_line_art = get_bool_attr(el, "line_art", true);
				n.read_overlay = get_bool_attr(el, "overlay", true);
				n.x = get_real_attr(el, "x", 0.0);
				n.y = get_real_attr(el, "y", 0.0);
				n.opacity = get_real_attr(el, "opacity", 1.0);

				for (const auto* pnode : el->get_children()) {
					const auto* pel = dynamic_cast<const xmlpp::Element*>(pnode);
					if (pel && pel->get_name() == "param") {
						const String k = get_attr(pel, "key");
						if (!k.empty())
							n.params[k] = get_attr(pel, "value");
					}
				}
				out_graph.nodes.push_back(n);
			} else if (tag == "link") {
				LullabyGraphLink l;
				l.from = get_attr(el, "from");
				l.to = get_attr(el, "to");
				if (l.from.empty() || l.to.empty())
					continue;
				l.from_port = get_int_attr(el, "from_port", 0);
				l.to_port = get_int_attr(el, "to_port", 0);
				l.kind = get_attr(el, "kind", "image");
				out_graph.links.push_back(l);
			} else if (tag == "group_pos") {
				const String path = get_attr(el, "path");
				if (!path.empty()) {
					out_graph.set_group_pos(
						path,
						get_real_attr(el, "x", 0.0),
						get_real_attr(el, "y", 0.0) );
				}
			} else if (tag == "backdrop") {
				LullabyGraphBackdrop bd;
				bd.group = get_attr(el, "group");
				bd.title = get_attr(el, "title");
				bd.description = get_attr(el, "description");
				bd.color = get_attr(el, "color", "#3C4654FF");
				bd.x = get_real_attr(el, "x", 0.0);
				bd.y = get_real_attr(el, "y", 0.0);
				bd.w = get_real_attr(el, "w", 0.0);
				bd.h = get_real_attr(el, "h", 0.0);
				if (bd.w > 0.0 && bd.h > 0.0)
					out_graph.backdrops.push_back(bd);
			}
		}
		return true;
	} catch (const std::exception& e) {
		if (out_error)
			*out_error = e.what();
		out_graph.clear();
		return false;
	}
}
