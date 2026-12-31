/* === L U L L A B Y ======================================================= */
/*!	\file lullaby_node_graph.h
**	\brief Harmony-style compositing and transform node graph model and XML I/O.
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

#ifndef __SYNFIG_LULLABY_NODE_GRAPH_H
#define __SYNFIG_LULLABY_NODE_GRAPH_H

#include <functional>
#include <map>
#include <vector>

#include <synfig/real.h>
#include <synfig/string.h>

namespace synfig {

//! One node in a Harmony-style compositing and transform node graph.
struct LullabyGraphNode
{
	String id;             //!< Unique node identifier (e.g. "Combinho-G/Composite_37")
	String type;           //!< "peg", "deformer", "drawing", "composite", "cutter", "art_layer", "auto_patch", "display", "effect", "retime_transform", "group"
	String name;           //!< Display label in Node View
	String layer;          //!< Referenced layer description inside Layer_LullabyNodeGraph::sub_canvas (for peg/drawing)
	String group;          //!< Parent group path in Node View (empty for root)
	String mode;           //!< Composite mode: "passthrough" (default) or "bitmap"
	String art;            //!< For art_layer node: "underlay", "color_art", "line_art", "overlay"
	String effect_type;    //!< For effect node: "opacity", "visibility", "blur", "glow", "drop_shadow", "colour_override"
	bool inverted;         //!< For cutter node: true = clip inside matte (BLEND_ALPHA), false = punch hole (BLEND_ALPHA_OVER)
	bool enabled;          //!< Disabled nodes are bypassed (peg) or hidden (drawing/effect)
	bool read_underlay;    //!< For drawing node: include Underlay art layer
	bool read_color_art;   //!< For drawing node: include ColorArt art layer
	bool read_line_art;    //!< For drawing node: include LineArt art layer
	bool read_overlay;     //!< For drawing node: include Overlay art layer
	Real x;                //!< Node View horizontal coordinate
	Real y;                //!< Node View vertical coordinate
	Real opacity;          //!< Effect opacity (0..1)
	String color;          //!< Node View color ("#RRGGBB"), empty for the color of the type
	std::map<String, String> params; //!< Extra key/value parameters (blur radius, shadow offset, color overrides, etc.)

	LullabyGraphNode():
		mode("passthrough"),
		inverted(false),
		enabled(true),
		read_underlay(true),
		read_color_art(true),
		read_line_art(true),
		read_overlay(true),
		x(0.0),
		y(0.0),
		opacity(1.0)
	{}
};

//! One directed wire connecting a typed output port to an ordered input port.
struct LullabyGraphLink
{
	String from;      //!< Source node ID
	int from_port;    //!< Source output port index (default 0)
	String to;        //!< Target node ID
	int to_port;      //!< Target input port index (Composite: 0 = backmost, higher = frontmost; Cutter: 0 = image, 1 = matte)
	String kind;      //!< "transform" (top green port) or "image" (bottom blue port)
	std::map<String, String> bends; //!< Group path where the wire is seen -> bend points ("x,y x,y"), from the output to the input

	LullabyGraphLink():
		from_port(0),
		to_port(0),
		kind("image")
	{}

	LullabyGraphLink(const String& f, int fp, const String& t, int tp, const String& k):
		from(f), from_port(fp), to(t), to_port(tp), kind(k)
	{}
};

//! Explicit Node View position for a collapsed group box (e.g. Harmony <group pos="x,y,z">).
struct LullabyGraphGroupPos
{
	String path;      //!< Full group path (e.g. "Combinho-G" or "Char/Arm")
	Real x;           //!< Collapsed box horizontal coordinate
	Real y;           //!< Collapsed box vertical coordinate
	String color;     //!< Node View color ("#RRGGBB"), empty for the usual one

	LullabyGraphGroupPos():
		x(0.0),
		y(0.0)
	{}

	LullabyGraphGroupPos(const String& p, Real px, Real py):
		path(p), x(px), y(py)
	{}
};

//! Port of a group box. Links always join real nodes: a port is the name and the place of the ones that cross the
//! border of the group. Only ports that were named, created or disconnected are stored, the others come from the links.
struct LullabyGraphPort
{
	struct Anchor
	{
		String node; //!< Node inside the group
		int port;    //!< Its input port. In a Composite it is only the place to go back to.
	};

	String group;     //!< Full group path
	bool is_output;
	String kind;      //!< "transform" or "image"
	String name;      //!< Label, may be empty
	String from;      //!< Inputs only: the node linked to the port, to tell apart ports that go to the same Composite
	std::vector<Anchor> anchors; //!< An output has one, an input can feed many

	// Filled by LullabyNodeGraph::ports_of_group(), not saved.
	std::vector<size_t> links; //!< Indices in LullabyNodeGraph::links
	bool is_stored;

	LullabyGraphPort():
		is_output(false), is_stored(false)
	{}

	bool has_anchor(const String& node) const;
};

struct LullabyGraphNode;

//! How much room a node takes in LullabyNodeGraph::auto_layout, in model units: across its layer (x)
//! and along the flow (y).
struct LullabyLayoutSizes
{
	std::function<void(const LullabyGraphNode&, Real& across, Real& along)> size;
	Real gap_across; //!< free space between siblings
	Real gap_along;  //!< free space between layers, for the wires
	LullabyLayoutSizes(): gap_across(36.0), gap_along(30.0) {}
};

//! Visual backdrop panel organizing nodes inside a group (Harmony <backdrop>).
struct LullabyGraphBackdrop
{
	String group;       //!< Owning group path (empty for root)
	String title;       //!< Header label (e.g. "BRACOS", "OLHOS")
	String description; //!< Optional subtitle/note inside the backdrop
	String color;       //!< Hex color ("#RRGGBB" or "#RRGGBBAA")
	Real x;             //!< Top-left X in Node View coordinates
	Real y;             //!< Top-left Y in Node View coordinates
	Real w;             //!< Width in Node View coordinates
	Real h;             //!< Height in Node View coordinates

	LullabyGraphBackdrop():
		color("#3C4654FF"),
		x(0.0),
		y(0.0),
		w(0.0),
		h(0.0)
	{}
};

//! Serializable Harmony-style compositing & transform DAG.
class LullabyNodeGraph
{
public:
	int version;
	String output_node_id;
	std::vector<LullabyGraphNode> nodes;
	std::vector<LullabyGraphLink> links;
	std::vector<LullabyGraphGroupPos> group_positions;
	std::vector<LullabyGraphBackdrop> backdrops;
	std::vector<LullabyGraphPort> ports;

	LullabyNodeGraph():
		version(1)
	{}

	void clear();
	bool empty() const { return nodes.empty(); }

	const LullabyGraphNode* find_node(const String& id) const;
	LullabyGraphNode* find_node(const String& id);

	const LullabyGraphGroupPos* find_group_pos(const String& path) const;
	void set_group_pos(const String& path, Real x, Real y);

	//! Return incoming links to `node_id` matching `kind` (or all if `kind` is empty), sorted by `to_port` ascending.
	std::vector<LullabyGraphLink> incoming_links(const String& node_id, const String& kind = String()) const;

	//! Return outgoing links from `node_id` matching `kind` (or all if `kind` is empty).
	std::vector<LullabyGraphLink> outgoing_links(const String& node_id, const String& kind = String()) const;

	//! Detect whether the graph contains any directed cycle in transform or image links.
	bool has_cycle() const;

	//! Generate a unique node ID starting from `base` (e.g. "Composite", "Composite_1", ...).
	String make_unique_id(const String& base) const;

	//! Add a node (fails if id is empty or already exists).
	bool add_node(const LullabyGraphNode& node);

	//! Remove a node and all links referencing it, compacting any affected composite ports.
	bool remove_node(const String& node_id);

	//! Add a link (rejects cycles and self-links; auto-appends composite port when to_port < 0).
	bool add_link(const LullabyGraphLink& link);

	//! Remove a specific link and compact composite ports if applicable.
	bool remove_link(const String& from, int from_port, const String& to, int to_port, const String& kind);

	//! Reorder an incoming image link on a composite node (from_index -> to_index in port order).
	bool reorder_composite_port(const String& composite_id, int from_index, int to_index);

	//! Return sorted unique non-empty group paths present in this graph.
	std::vector<String> list_groups() const;

	//! Move selected nodes into `group_path` (preserving relative sub-group nesting).
	bool group_nodes(const std::vector<String>& node_ids, const String& group_path);

	//! Ungroup all nodes inside `group_path` up one level to its parent group.
	bool ungroup_nodes(const String& group_path);

	//! Move a group with its boxes, ports, backdrops and bend points to another path, such as "Arm" to "Body/Arm".
	//! Fails when the new path is in use.
	bool move_group(const String& old_path, const String& new_path);

	//! True when `group` is `path` or is inside it. Everything is inside the root.
	static bool is_inside(const String& group, const String& path);

	//! Ports of a group box, transforms first. Stored ones keep their order.
	std::vector<LullabyGraphPort> ports_of_group(const String& path) const;
	//! Store all the ports of a group, in the order they have now.
	std::vector<LullabyGraphPort*> store_ports(const String& path);
	//! Add a port for nodes inside a group, and to the groups between them. Returns its index in ports_of_group().
	int add_port(const String& path, bool is_output, const String& kind, const std::vector<LullabyGraphPort::Anchor>& anchors);
	//! Store the ports that a wire goes through, so they stay when it is removed.
	void store_crossed_ports(const LullabyGraphLink& link);
	//! Call after changing the links of `old`: stored outputs follow a node put in their wire, and ports of removed nodes go away.
	void update_ports(const LullabyNodeGraph& old);

	typedef LullabyLayoutSizes LayoutSizes;


	//! Assign clean top-to-bottom layered coordinates to nodes in `scope_group` (or all nodes if `all_groups` is true).
	//! Siblings keep the gaps of `sizes` (112 x 36 units each by default), wires cross as little as it can
	//! manage, and the backdrops of the group are fitted again around the nodes they held.
	void auto_layout(const String& scope_group = String(), bool all_groups = false, const LayoutSizes& sizes = LayoutSizes());

	//! Serialize this graph into canonical `<lullaby_graph version="1">...</lullaby_graph>` XML.
	String to_xml() const;

	//! Parse `<lullaby_graph>` XML into `out_graph`. Returns false on malformed XML.
	static bool parse_xml(const String& xml_text, LullabyNodeGraph& out_graph, String* out_error = nullptr);
};

} // END of namespace synfig

#endif
