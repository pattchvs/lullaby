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
