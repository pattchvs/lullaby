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
	ports.clear();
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
	if (!node || (node->type != "composite" && node->type != "multi_layer_write"))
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
		const bool multi_tx = (dst->type == "constraint_1pt" || dst->type == "constraint_2pt"
		                    || dst->type == "constraint_multi" || dst->type == "transform_switch"
		                    || dst->type == "deformation_switch" || dst->type == "weighted_deform"
		                    || dst->type == "skeleton_controller");
		if (multi_tx) {
			if (link.to_port < 0) {
				int max_port = -1;
				for (const auto& l : links) {
					if (l.to == link.to && l.kind == "transform" && l.to_port > max_port)
						max_port = l.to_port;
				}
				link.to_port = max_port + 1;
			} else {
				links.erase(
					std::remove_if(links.begin(), links.end(),
						[&](const LullabyGraphLink& l) {
							return l.to == link.to && l.to_port == link.to_port && l.kind == "transform";
						}),
					links.end());
			}
		} else {
			link.to_port = 0;
			// Single transform parent; replace any previous parent link.
			links.erase(
				std::remove_if(links.begin(), links.end(),
					[&](const LullabyGraphLink& l) {
						return l.to == link.to && l.kind == "transform";
					}),
				links.end());
		}
	} else if ((dst->type == "composite" || dst->type == "multi_layer_write") && link.kind == "image") {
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
	if ((dst->type == "composite" || dst->type == "multi_layer_write") && link.kind == "image")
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
		ports.erase(
			std::remove_if(ports.begin(), ports.end(),
				[&](const LullabyGraphPort& p) { return p.group == group_path; }),
			ports.end());
		for (auto& p : ports)
			if (is_inside(p.group, group_path))
				p.group = (parent_prefix.empty() ? String() : parent_prefix + "/") + p.group.substr(prefix_slash.size());
		for (auto& l : links) {
			std::map<String, String> bends;
			for (const auto& b : l.bends)
				if (!is_inside(b.first, group_path))
					bends.insert(b);
				else if (b.first != group_path)
					bends[(parent_prefix.empty() ? String() : parent_prefix + "/") + b.first.substr(prefix_slash.size())] = b.second;
				else if (find_node(l.from) && find_node(l.to)
				      && is_inside(find_node(l.from)->group, parent_prefix) && is_inside(find_node(l.to)->group, parent_prefix))
					bends.insert(std::make_pair(parent_prefix, b.second));
			l.bends.swap(bends);
		}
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

bool
LullabyNodeGraph::is_inside(const String& group, const String& path)
{
	return path.empty() || group == path
	    || (group.size() > path.size() && group[path.size()] == '/' && group.compare(0, path.size(), path) == 0);
}

bool
LullabyNodeGraph::move_group(const String& old_path, const String& new_path)
{
	if (old_path.empty() || new_path.empty() || is_inside(new_path, old_path))
		return false;
	bool found = false;
	for (const auto& n : nodes) {
		if (is_inside(n.group, new_path))
			return false;
		found = found || is_inside(n.group, old_path);
	}
	if (!found)
		return false;

	// Nothing is left of an old group with the new name.
	group_positions.erase(
		std::remove_if(group_positions.begin(), group_positions.end(),
			[&](const LullabyGraphGroupPos& p) { return is_inside(p.path, new_path); }),
		group_positions.end());
	auto move = [&](String& path) {
		if (is_inside(path, old_path))
			path = new_path + path.substr(old_path.size());
	};
	for (auto& n : nodes)
		move(n.group);
	for (auto& p : group_positions)
		move(p.path);
	for (auto& b : backdrops)
		move(b.group);
	for (auto& p : ports)
		move(p.group);
	for (auto& l : links) {
		std::map<String, String> bends;
		for (const auto& b : l.bends) {
			String path = b.first;
			move(path);
			bends[path] = b.second;
		}
		l.bends.swap(bends);
	}
	return true;
}

bool
LullabyGraphPort::has_anchor(const String& node) const
{
	for (const Anchor& a : anchors)
		if (a.node == node)
			return true;
	return false;
}

std::vector<LullabyGraphPort>
LullabyNodeGraph::ports_of_group(const String& path) const
{
	std::vector<LullabyGraphPort> result;
	if (path.empty())
		return result;

	std::unordered_map<String, const LullabyGraphNode*> inside;
	for (const auto& n : nodes)
		if (is_inside(n.group, path))
			inside[n.id] = &n;

	for (const auto& p : ports) {
		if (p.group != path)
			continue;
		LullabyGraphPort port = p;
		port.links.clear();
		port.is_stored = true;
		port.anchors.erase(
			std::remove_if(port.anchors.begin(), port.anchors.end(),
				[&](const LullabyGraphPort::Anchor& a) { return !inside.count(a.node); }),
			port.anchors.end());
		if (!port.anchors.empty())
			result.push_back(port);
	}

	// Wires of stored ports. The ones of a Composite are known by the other end, or else take a free port.
	std::vector<size_t> left;
	for (size_t i = 0; i < links.size(); ++i) {
		const LullabyGraphLink& l = links[i];
		const bool is_output = inside.count(l.from);
		if (is_output == bool(inside.count(l.to)) || !(is_output ? find_node(l.to) : find_node(l.from)))
			continue;
		LullabyGraphPort* found = nullptr;
		for (auto& p : result) {
			if (found || p.is_output != is_output || p.kind != l.kind)
				continue;
			if (is_output) {
				if (p.has_anchor(l.from))
					found = &p;
			} else if (inside[l.to]->type != "composite" || p.from == l.from) {
				for (const auto& a : p.anchors)
					if (a.node == l.to && (inside[l.to]->type == "composite" || a.port == l.to_port))
						found = &p;
			}
		}
		if (found)
			found->links.push_back(i);
		else
			left.push_back(i);
	}
	const size_t stored = result.size();
	for (size_t i : left) {
		const LullabyGraphLink& l = links[i];
		const bool is_output = inside.count(l.from);
		const String& node = is_output ? l.from : l.to;
		LullabyGraphPort* found = nullptr;
		for (size_t k = 0; k < result.size() && !found; ++k) {
			LullabyGraphPort& p = result[k];
			if (p.is_output != is_output || p.kind != l.kind)
				continue;
			if (k < stored ? !is_output && p.links.empty() && p.has_anchor(node) && inside[node]->type == "composite"
			               : (is_output ? p.has_anchor(node) : p.from == l.from))
				found = &p;
		}
		if (!found) {
			LullabyGraphPort port;
			port.group = path;
			port.is_output = is_output;
			port.kind = l.kind;
			result.push_back(port);
			found = &result.back();
		}
		if (!is_output)
			found->from = l.from;
		if (!found->is_stored && (!is_output || found->anchors.empty()))
			found->anchors.push_back({ node, is_output ? 0 : l.to_port });
		found->links.push_back(i);
	}
	std::stable_sort(result.begin() + stored, result.end(),
		[&](const LullabyGraphPort& a, const LullabyGraphPort& b) {
			return inside[a.anchors.front().node]->x < inside[b.anchors.front().node]->x;
		});
	std::stable_sort(result.begin(), result.end(),
		[](const LullabyGraphPort& a, const LullabyGraphPort& b) { return a.kind == "transform" && b.kind != "transform"; });
	return result;
}

std::vector<LullabyGraphPort*>
LullabyNodeGraph::store_ports(const String& path)
{
	const std::vector<LullabyGraphPort> all = ports_of_group(path);
	ports.erase(
		std::remove_if(ports.begin(), ports.end(), [&](const LullabyGraphPort& p) { return p.group == path; }),
		ports.end());
	const size_t first = ports.size();
	ports.insert(ports.end(), all.begin(), all.end());
	std::vector<LullabyGraphPort*> result;
	for (size_t i = first; i < ports.size(); ++i)
		result.push_back(&ports[i]);
	return result;
}

int
LullabyNodeGraph::add_port(const String& path, bool is_output, const String& kind, const std::vector<LullabyGraphPort::Anchor>& anchors)
{
	LullabyGraphPort port;
	port.group = path;
	port.is_output = is_output;
	port.kind = kind;
	std::set<String> inner;
	for (const auto& a : anchors) {
		const LullabyGraphNode* n = find_node(a.node);
		if (!n || path.empty() || !is_inside(n->group, path))
			continue;
		port.anchors.push_back(a);
		for (String group = n->group; group != path; group = group.substr(0, group.rfind('/')))
			inner.insert(group);
	}
	if (port.anchors.empty() || (is_output && port.anchors.size() > 1))
		return -1;

	auto find_port = [&](const std::vector<LullabyGraphPort>& list, const LullabyGraphPort& p) {
		for (size_t i = 0; i < list.size(); ++i) {
			if (list[i].is_output != is_output || list[i].kind != kind)
				continue;
			// Only Composites can be fed by more than one port.
			for (const auto& a : p.anchors)
				for (const auto& b : list[i].anchors)
					if (a.node == b.node && (is_output || (a.port == b.port && find_node(a.node)->type != "composite")))
						return int(i);
		}
		return -1;
	};
	for (const String& group : inner) {
		LullabyGraphPort p = port;
		p.group = group;
		p.anchors.clear();
		for (const auto& a : port.anchors)
			if (is_inside(find_node(a.node)->group, group))
				p.anchors.push_back(a);
		if (find_port(ports_of_group(group), p) >= 0)
			continue;
		store_ports(group);
		ports.push_back(p);
	}

	const int found = find_port(ports_of_group(path), port);
	if (found >= 0)
		return found;
	store_ports(path);
	ports.push_back(port);
	// Transforms go before the images.
	int index = -1;
	for (const auto& p : ports)
		if (p.group == path && (p.kind == "transform" || kind != "transform"))
			++index;
	return index;
}

void
LullabyNodeGraph::store_crossed_ports(const LullabyGraphLink& link)
{
	const LullabyGraphNode* from = find_node(link.from);
	const LullabyGraphNode* to = find_node(link.to);
	if (!from || !to)
		return;
	const String ends[] = { from->group, to->group };
	for (int i = 0; i < 2; ++i)
		for (String path = ends[i]; !path.empty() && !is_inside(ends[1 - i], path); ) {
			store_ports(path);
			const size_t slash = path.rfind('/');
			path = slash == String::npos ? String() : path.substr(0, slash);
		}
}

void
LullabyNodeGraph::update_ports(const LullabyNodeGraph& old)
{
	std::set<String> groups;
	for (const auto& p : ports)
		groups.insert(p.group);
	for (const String& path : groups) {
		const std::vector<LullabyGraphPort> before = old.ports_of_group(path);
		auto has_port = [&](const std::vector<LullabyGraphPort>& list, const String& node, const String& kind) {
			for (const auto& p : list)
				if (p.group == path && p.is_output && p.kind == kind && p.has_anchor(node))
					return true;
			return false;
		};
		for (auto& p : ports) {
			if (p.group != path || !p.is_output || p.anchors.empty())
				continue;
			String& anchor = p.anchors.front().node;
			String next;
			bool linked = false;
			for (const auto& b : before) {
				if (!b.is_output || b.kind != p.kind || !b.has_anchor(anchor))
					continue;
				for (size_t i : b.links)
					for (const auto& l : links) {
						const LullabyGraphLink& was = old.links[i];
						const LullabyGraphNode* n = find_node(l.from);
						if (l.to != was.to || l.kind != was.kind || !n)
							continue;
						if (l.from == anchor)
							linked = true;
						else if (l.to_port == was.to_port && is_inside(n->group, path))
							next = l.from;
					}
			}
			if (!linked && !next.empty() && !has_port(before, next, p.kind) && !has_port(ports, next, p.kind))
				anchor = next;
		}

		// Remember the other end, and drop the ports of removed nodes.
		const std::vector<LullabyGraphPort> now = ports_of_group(path);
		ports.erase(
			std::remove_if(ports.begin(), ports.end(), [&](const LullabyGraphPort& p) { return p.group == path; }),
			ports.end());
		for (LullabyGraphPort p : now) {
			if (!p.is_stored)
				continue;
			if (!p.is_output)
				p.from = p.links.empty() ? String() : links[p.links.front()].from;
			for (size_t i : p.links)
				for (auto& a : p.anchors)
					if (!p.is_output && a.node == links[i].to && links[i].from == p.from && find_node(a.node)->type == "composite")
						a.port = links[i].to_port;
			ports.push_back(p);
		}
	}
}

void
LullabyNodeGraph::auto_layout(const String& scope_group, bool all_groups, const LayoutSizes& sizes)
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
	std::vector< std::vector<size_t> > adj(ncount), rev(ncount);
	for (size_t i = 0; i < links.size(); ++i) {
		const auto it_from = id_to_scoped_idx.find(links[i].from);
		const auto it_to = id_to_scoped_idx.find(links[i].to);
		if (it_from == id_to_scoped_idx.end() || it_to == id_to_scoped_idx.end() || it_from->second == it_to->second)
			continue;
		adj[it_from->second].push_back(it_to->second);
		rev[it_to->second].push_back(it_from->second);
	}

	// The room each node takes, and which nodes each backdrop of the group holds now
	std::vector<Real> across(ncount, 112.0), along(ncount, 36.0);
	if (sizes.size)
		for (size_t u = 0; u < ncount; ++u)
			sizes.size(nodes[scoped[u]], across[u], along[u]);
	std::vector< std::vector<size_t> > held(backdrops.size());
	for (size_t k = 0; k < backdrops.size(); ++k) {
		const LullabyGraphBackdrop& bd = backdrops[k];
		if (!all_groups && bd.group != scope_group)
			continue;
		for (size_t u = 0; u < ncount; ++u) {
			const LullabyGraphNode& n = nodes[scoped[u]];
			if (n.group == bd.group && n.x >= bd.x && n.x <= bd.x + bd.w && n.y >= bd.y && n.y <= bd.y + bd.h)
				held[k].push_back(u);
		}
	}

	// Topological order (nodes left in a cycle go last, in file order)
	std::vector<size_t> order;
	{
		std::vector<int> indeg(ncount, 0);
		for (size_t u = 0; u < ncount; ++u)
			indeg[u] = int(rev[u].size());
		for (size_t u = 0; u < ncount; ++u)
			if (indeg[u] == 0)
				order.push_back(u);
		for (size_t head = 0; head < order.size(); ++head)
			for (size_t v : adj[order[head]])
				if (--indeg[v] == 0)
					order.push_back(v);
		std::vector<bool> placed(ncount, false);
		for (size_t u : order)
			placed[u] = true;
		for (size_t u = 0; u < ncount; ++u)
			if (!placed[u])
				order.push_back(u);
	}

	// Layers: longest path from the sources, then each node moves next to its nearest
	// consumer, so a peg sits beside its drawing instead of in the first column
	std::vector<int> layer(ncount, 0);
	for (size_t u : order)
		for (size_t v : adj[u])
			layer[v] = std::max(layer[v], layer[u] + 1);
	for (size_t i = order.size(); i-- > 0; ) {
		const size_t u = order[i];
		int nearest = -1;
		for (size_t v : adj[u])
			if (layer[v] > layer[u] && (nearest < 0 || layer[v] < nearest))
				nearest = layer[v];
		if (nearest > 0)
			layer[u] = std::max(layer[u], nearest - 1);
	}
	int max_layer = 0;
	for (size_t u = 0; u < ncount; ++u)
		max_layer = std::max(max_layer, layer[u]);
	std::vector< std::vector<size_t> > rows(size_t(max_layer + 1));
	for (size_t u : order)
		rows[size_t(layer[u])].push_back(u);

	// Order inside the layers: barycenter sweeps both ways, then swaps of neighbours
	// while a swap removes crossings
	std::vector<double> pos(ncount, 0.0);
	auto renumber = [&](const std::vector<size_t>& row) {
		for (size_t k = 0; k < row.size(); ++k)
			pos[row[k]] = double(k);
	};
	for (const auto& row : rows)
		renumber(row);
	auto sweep = [&](size_t r, const std::vector< std::vector<size_t> >& nb) {
		std::vector< std::pair<double, size_t> > keyed;
		for (size_t u : rows[r]) {
			double sum = 0.0;
			int count = 0;
			for (size_t v : nb[u])
				if (layer[v] != layer[u]) { sum += pos[v]; ++count; }
			keyed.push_back(std::make_pair(count ? sum / count : pos[u], u));
		}
		std::stable_sort(keyed.begin(), keyed.end(),
			[](const std::pair<double, size_t>& a, const std::pair<double, size_t>& b) { return a.first < b.first; });
		for (size_t k = 0; k < keyed.size(); ++k)
			rows[r][k] = keyed[k].second;
		renumber(rows[r]);
	};
	auto crossings = [&](size_t u, size_t v) { // wires of u and v that cross while u is above v
		int count = 0;
		for (const auto* nb : { &rev, &adj })
			for (size_t a : (*nb)[u])
				for (size_t b : (*nb)[v])
					if (layer[a] == layer[b] && pos[a] > pos[b])
						++count;
		return count;
	};
	for (int pass = 0; pass < 8; ++pass) {
		for (size_t r = 1; r < rows.size(); ++r)
			sweep(r, rev);
		for (size_t r = rows.size() - 1; r-- > 0; )
			sweep(r, adj);
		for (bool improved = true; improved; ) {
			improved = false;
			for (auto& row : rows)
				for (size_t k = 0; k + 1 < row.size(); ++k)
					if (crossings(row[k], row[k + 1]) > crossings(row[k + 1], row[k])) {
						std::swap(row[k], row[k + 1]);
						std::swap(pos[row[k]], pos[row[k + 1]]);
						improved = true;
					}
		}
	}

	// Across: each node goes where its neighbours are, as far as the gaps allow
	std::vector<Real> x(ncount, 0.0);
	for (const auto& row : rows) {
		Real acc = 0.0;
		for (size_t u : row) { x[u] = acc + across[u] / 2; acc += across[u] + sizes.gap_across; }
		for (size_t u : row) x[u] -= acc / 2;
	}
	auto push_down = [&](const std::vector<size_t>& row) {
		for (size_t k = 1; k < row.size(); ++k) {
			const Real least = x[row[k - 1]] + (across[row[k - 1]] + across[row[k]]) / 2 + sizes.gap_across;
			if (x[row[k]] < least) x[row[k]] = least;
		}
	};
	auto push_up = [&](const std::vector<size_t>& row) {
		for (size_t k = row.size() - 1; k-- > 0; ) {
			const Real most = x[row[k + 1]] - (across[row[k]] + across[row[k + 1]]) / 2 - sizes.gap_across;
			if (x[row[k]] > most) x[row[k]] = most;
		}
	};
	for (int pass = 0; pass < 12; ++pass) {
		const bool forward = pass % 2 == 0;
		for (size_t i = 0; i + 1 < rows.size(); ++i) {
			const std::vector<size_t>& row = rows[forward ? i + 1 : rows.size() - 2 - i];
			const auto& nb = forward ? rev : adj;
			std::vector<Real> want(row.size());
			for (size_t k = 0; k < row.size(); ++k) {
				const size_t u = row[k];
				Real sum = 0.0;
				int count = 0;
				for (size_t v : nb[u]) { sum += x[v]; ++count; }
				if (!count)
					for (const auto* other : { &adj, &rev })
						for (size_t v : (*other)[u]) { sum += x[v]; ++count; }
				want[k] = count ? sum / count : x[u];
			}
			// Pack from both ends and meet halfway, so the row stays near where it wants to be
			for (size_t k = 0; k < row.size(); ++k) x[row[k]] = want[k];
			push_down(row);
			std::vector<Real> down(row.size());
			for (size_t k = 0; k < row.size(); ++k) { down[k] = x[row[k]]; x[row[k]] = want[k]; }
			push_up(row);
			for (size_t k = 0; k < row.size(); ++k) x[row[k]] = (down[k] + x[row[k]]) / 2;
			push_down(row);
		}
	}

	// Along: each layer as deep as its longest node, with room for the wires
	Real y = 0.0;
	for (const auto& row : rows) {
		Real depth = 0.0;
		for (size_t u : row) depth = std::max(depth, along[u]);
		for (size_t u : row) {
			nodes[scoped[u]].x = x[u];
			nodes[scoped[u]].y = y + depth / 2;
		}
		y += depth + sizes.gap_along;
	}

	// Backdrops hug the nodes they held
	for (size_t k = 0; k < backdrops.size(); ++k) {
		if (held[k].empty())
			continue;
		Real x0 = 0, y0 = 0, x1 = 0, y1 = 0;
		for (size_t i = 0; i < held[k].size(); ++i) {
			const size_t u = held[k][i];
			const LullabyGraphNode& n = nodes[scoped[u]];
			const Real a = n.x - across[u] / 2 - sizes.gap_across / 2, b = n.x + across[u] / 2 + sizes.gap_across / 2;
			const Real c = n.y - along[u] / 2 - sizes.gap_along / 2, d = n.y + along[u] / 2 + sizes.gap_along / 2;
			if (i == 0) { x0 = a; x1 = b; y0 = c; y1 = d; }
			else { x0 = std::min(x0, a); x1 = std::max(x1, b); y0 = std::min(y0, c); y1 = std::max(y1, d); }
		}
		backdrops[k].x = x0; backdrops[k].y = y0;
		backdrops[k].w = x1 - x0; backdrops[k].h = y1 - y0;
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
		if (n.type == "cutter" || n.inverted)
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
		if (!n.color.empty())
			out << " color=\"" << xml_escape(n.color) << "\"";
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
		    << " kind=\"" << xml_escape(l.kind) << "\"";
		if (l.bends.empty()) {
			out << "/>\n";
			continue;
		}
		out << ">\n";
		for (const auto& b : l.bends)
			out << "    <bends group=\"" << xml_escape(b.first) << "\" points=\"" << xml_escape(b.second) << "\"/>\n";
		out << "  </link>\n";
	}

	for (const auto& gp : group_positions) {
		if (gp.path.empty())
			continue;
		out << "  <group_pos path=\"" << xml_escape(gp.path) << "\""
		    << " x=\"" << format_real(gp.x) << "\""
		    << " y=\"" << format_real(gp.y) << "\"";
		if (!gp.color.empty())
			out << " color=\"" << xml_escape(gp.color) << "\"";
		out << "/>\n";
	}

	for (const auto& p : ports) {
		out << "  <group_port group=\"" << xml_escape(p.group) << "\""
		    << " side=\"" << (p.is_output ? "out" : "in") << "\""
		    << " kind=\"" << xml_escape(p.kind) << "\"";
		if (!p.name.empty())
			out << " name=\"" << xml_escape(p.name) << "\"";
		if (!p.from.empty())
			out << " from=\"" << xml_escape(p.from) << "\"";
		out << ">\n";
		for (const auto& a : p.anchors)
			out << "    <anchor node=\"" << xml_escape(a.node) << "\" port=\"" << a.port << "\"/>\n";
		out << "  </group_port>\n";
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
				n.color = get_attr(el, "color");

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
				for (const auto* bnode : el->get_children()) {
					const auto* bel = dynamic_cast<const xmlpp::Element*>(bnode);
					if (bel && bel->get_name() == "bends")
						l.bends[get_attr(bel, "group")] = get_attr(bel, "points");
				}
				out_graph.links.push_back(l);
			} else if (tag == "group_pos") {
				const String path = get_attr(el, "path");
				if (!path.empty()) {
					out_graph.set_group_pos(
						path,
						get_real_attr(el, "x", 0.0),
						get_real_attr(el, "y", 0.0) );
					for (auto& gp : out_graph.group_positions)
						if (gp.path == path)
							gp.color = get_attr(el, "color");
				}
			} else if (tag == "group_port") {
				LullabyGraphPort p;
				p.group = get_attr(el, "group");
				p.is_output = get_attr(el, "side") == "out";
				p.kind = get_attr(el, "kind", "image");
				p.name = get_attr(el, "name");
				p.from = get_attr(el, "from");
				for (const auto* anode : el->get_children()) {
					const auto* ael = dynamic_cast<const xmlpp::Element*>(anode);
					if (ael && ael->get_name() == "anchor")
						p.anchors.push_back({ get_attr(ael, "node"), get_int_attr(ael, "port", 0) });
				}
				if (!p.group.empty() && !p.anchors.empty())
					out_graph.ports.push_back(p);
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
