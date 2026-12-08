/* === L U L L A B Y ======================================================= */
/*!	\file valuegraphmodel.h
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

#ifndef __SYNFIG_APP_VALUEGRAPHMODEL_H
#define __SYNFIG_APP_VALUEGRAPHMODEL_H

#include <map>
#include <string>
#include <utility>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/layer.h>
#include <synfig/time.h>
#include <synfig/type.h>
#include <synfig/valuenode.h>
#include <synfig/valuenodes/valuenode_const.h>
#include <synfig/valuenodes/valuenode_animated.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/value_desc.h>

namespace synfigapp {

struct ValueGraphPort
{
	int index;                      //!< Port index on its owning node
	std::string name;               //!< Internal name (param name or link name)
	std::string label;              //!< Localized display label
	std::string value_preview;      //!< Compact preview of current value (e.g. "0.50")
	synfig::Type* value_type;       //!< Synfig value type pointer
	ValueDesc value_desc;           //!< Exact ValueDesc editable via Synfig actions
	bool is_connected;              //!< True when driven by another node in the graph
	bool is_selected_target;        //!< True when this port is the active selected target
	bool on_highlighted_path;       //!< True when part of the active highlighted path

	ValueGraphPort():
		index(0), value_type(&synfig::type_nil),
		is_connected(false), is_selected_target(false), on_highlighted_path(false) { }
};

enum ValueGraphNodeKind
{
	VG_NODE_LAYER = 0,     //!< Layer sink node (parameters as input ports)
	VG_NODE_CONVERTER,     //!< LinkableValueNode converter (inputs + 1 output)
	VG_NODE_ANIMATED,      //!< ValueNode_Animated leaf (1 output)
	VG_NODE_EXPORTED_CONST //!< Exported ValueNode_Const in canvas library (1 output)
};

struct ValueGraphNode
{
	int id;
	std::string key;                //!< Stable identifier across rebuilds (for position memory)
	ValueGraphNodeKind kind;
	std::string title;              //!< Node header title (layer desc, converter local name, etc.)
	std::string subtitle;           //!< Type / converter internal name / export ID
	std::string export_id;          //!< Non-empty when ValueNode is exported
	bool is_exported;

	synfig::Layer::Handle layer;
	synfig::ValueNode::Handle value_node;
	ValueDesc primary_value_desc;   //!< ValueDesc representing this node (for single-node actions)

	synfig::Type* output_type;      //!< Non-nil for nodes with an output port
	bool has_output;
	std::vector<ValueGraphPort> inputs;

	// Layout geometry (in graph space, pixels at 100% zoom)
	int column;
	double x;
	double y;
	double width;
	double height;

	// Highlight / selection state
	bool is_selected_target;
	bool on_highlighted_path;

	ValueGraphNode():
		id(-1), kind(VG_NODE_CONVERTER), is_exported(false),
		output_type(&synfig::type_nil), has_output(false),
		column(0), x(0.0), y(0.0), width(210.0), height(64.0),
		is_selected_target(false), on_highlighted_path(false) { }

	//! Output port center position in graph coordinates
	void output_port_pos(double& ox, double& oy) const;
	//! Input port center position in graph coordinates
	void input_port_pos(int port_index, double& ix, double& iy) const;
};

struct ValueGraphEdge
{
	int id;
	int src_node_id;                //!< Producer node (output port)
	int dst_node_id;                //!< Consumer node
	int dst_input_index;            //!< Input port index on consumer node
	synfig::Type* value_type;
	bool on_highlighted_path;

	ValueGraphEdge():
		id(-1), src_node_id(-1), dst_node_id(-1), dst_input_index(-1),
		value_type(&synfig::type_nil), on_highlighted_path(false) { }
};

struct ConverterChoice
{
	std::string name;       //!< Registry internal name (e.g. "add", "scale", "lullaby_ik2")
	std::string local_name; //!< Localized user-facing name
};

/*!	\class ValueGraphModel
**	\brief Builds, lays out, highlights, and edits a Synfig ValueNode DAG.
*/
class ValueGraphModel
{
public:
	enum ScopeMode
	{
		SCOPE_SELECTED_LAYERS = 0, //!< Selected layer(s) + canvas exported ValueNodes
		SCOPE_SELECTED_PARAM,      //!< Focused on the single selected ValueDesc
		SCOPE_WHOLE_CANVAS         //!< All layers with dynamic ValueNodes + exported ValueNodes
	};

	static const double kHeaderHeight;
	static const double kPortRowHeight;
	static const double kFooterPadding;
	static const double kNodeWidth;
	static const double kColumnGap;
	static const double kRowGap;

private:
	std::vector<ValueGraphNode> nodes_;
	std::vector<ValueGraphEdge> edges_;
	std::map<std::string, std::pair<double, double> > manual_positions_;
	bool has_highlight_;

	// Temporary lookup tables cleared after build()
	std::map<const synfig::ValueNode*, int> vn_to_node_id_;
	std::map<const synfig::Layer*, int> layer_to_node_id_;

	int ensure_valuenode_node(
		const synfig::ValueNode::Handle& vn,
		const synfig::Time& time,
		bool force_const_node );

	void collect_layer(
		const synfig::Layer::Handle& layer,
		const synfig::Time& time,
		bool include_unconnected_params,
		const ValueDesc& focus_param );

	void compute_layout();
	void compute_highlight(const ValueDesc& selected_vd, const synfig::ValueNode::Handle& selected_vn);

public:
	ValueGraphModel();

	//! Rebuilds the graph from the current canvas, selected layers, and selected parameter.
	void build(
		const synfig::Canvas::Handle& canvas,
		const std::vector<synfig::Layer::Handle>& selected_layers,
		const ValueDesc& selected_param,
		const synfig::Time& time,
		ScopeMode scope = SCOPE_SELECTED_LAYERS,
		bool show_all_params = false,
		bool show_canvas_exports = true );

	const std::vector<ValueGraphNode>& nodes() const { return nodes_; }
	const std::vector<ValueGraphEdge>& edges() const { return edges_; }
	bool has_highlight() const { return has_highlight_; }

	const ValueGraphNode* find_node(int id) const;
	const ValueGraphEdge* find_edge(int id) const;
	int find_node_by_valuenode(const synfig::ValueNode::Handle& vn) const;

	//! Updates manual position for a dragged node (preserved across rebuilds).
	void set_node_position(int node_id, double x, double y);
	//! Clears manual overrides and re-runs layered DAG auto-layout.
	void reset_layout();

	//! Computes overall bounding box of all nodes (returns false if empty).
	bool compute_bounds(double& min_x, double& min_y, double& max_x, double& max_y) const;

	//! Returns true if no two nodes' bounding boxes overlap.
	bool verify_no_overlaps() const;

	//! Formats a concise human-readable preview of a ValueBase.
	static std::string format_value_preview(const synfig::ValueBase& v);

	//! Lists all registered LinkableValueNode converters compatible with `type`.
	static std::vector<ConverterChoice> list_compatible_converters(synfig::Type& type);

	//! Returns true if `src` can be safely connected to `dest` (same type, no cycle).
	static bool can_connect(const synfig::ValueNode::Handle& src, const ValueDesc& dest);

	//! Connects `src` ValueNode to `dest` ValueDesc via Action::ValueDescConnect (undoable).
	static bool connect(
		const etl::handle<CanvasInterface>& ci,
		const ValueDesc& dest,
		const synfig::ValueNode::Handle& src );

	//! Disconnects `dest` ValueDesc via Action::ValueDescDisconnect (undoable).
	static bool disconnect(
		const etl::handle<CanvasInterface>& ci,
		const ValueDesc& dest,
		const synfig::Time& time );

	//! Converts `dest` ValueDesc to converter `converter_name` via Action::ValueDescConvert (undoable).
	static bool convert(
		const etl::handle<CanvasInterface>& ci,
		const ValueDesc& dest,
		const std::string& converter_name,
		const synfig::Time& time );

	//! Exports `dest` ValueDesc under `export_id` via Action::ValueDescExport (undoable).
	static bool export_value(
		const etl::handle<CanvasInterface>& ci,
		const ValueDesc& dest,
		const std::string& export_id );
};

} // namespace synfigapp

#endif // __SYNFIG_APP_VALUEGRAPHMODEL_H
