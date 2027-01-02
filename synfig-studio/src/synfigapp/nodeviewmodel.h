/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/nodeviewmodel.h
**	\brief Undoable Harmony-style Node View model and group-scoped projection (T4.3).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_APP_NODEVIEWMODEL_H
#define __SYNFIG_APP_NODEVIEWMODEL_H

#include <list>
#include <map>
#include <vector>

#include <synfig/handle.h>
#include <synfig/canvas.h>
#include <synfig/layer.h>
#include <synfig/lullaby_node_graph.h>
#include <synfig/real.h>
#include <synfig/string.h>
#include <synfig/transformation.h>

#include <synfigapp/canvasinterface.h>

namespace synfigapp {

//! Port of a group box or of a Multi-Port bar.
struct NodeViewPort
{
	bool is_output;              //!< Output of the group: below its box, and an input of Multi-Port-Out
	synfig::String kind;
	synfig::String name;
	synfig::String tip;          //!< Nodes on both sides
	int index;                   //!< Index in LullabyNodeGraph::ports_of_group()
};

struct NodeViewItem
{
	synfig::String id;           //!< Real node ID, group path (for group box), or "__multi_in__" / "__multi_out__"
	synfig::String label;        //!< Display label
	synfig::String type;         //!< "peg", "deformer", "drawing", "composite", "cutter", "effect", "art_layer", "auto_patch", "display", "retime_transform", "loop_transform", "waypoint", "note", "camera", "write", "group", "multi_in", "multi_out"
	synfig::String sublabel;     //!< Secondary badge (e.g. "Pass-Through", "Bitmap", "Inverted", "Blur", "3 nodes")
	synfig::String group_path;   //!< Full group path for group boxes
	synfig::Real x;
	synfig::Real y;
	synfig::Real width;
	synfig::Real height;
	bool enabled;
	bool is_group_box;
	bool is_port_bar;
	bool is_output;
	bool has_transform_in;
	bool has_transform_out;
	int image_in_count;          //!< Number of visible image input slots (Composite: connected + 1 drop slot; Cutter/Effects: 2; Drawing: 1 matte; others: 0 or 1)
	bool has_image_out;
	bool has_z_in;               //!< Composite / Drawing Z-depth override input port
	bool has_z_out;              //!< Composite Output Z port (from_port == 1, kind == "z")
	bool is_inverted;            //!< Matte inversion indicator on Cutter, Effects, and Drawing
	int member_count;            //!< For group boxes
	synfig::String color;        //!< "#RRGGBB", or empty
	std::vector<NodeViewPort> ports; //!< For group boxes and Multi-Port bars

	NodeViewItem():
		x(0.0), y(0.0), width(112.0), height(22.0),
		enabled(true), is_group_box(false), is_port_bar(false), is_output(false),
		has_transform_in(false), has_transform_out(false),
		image_in_count(0), has_image_out(false),
		has_z_in(false), has_z_out(false), is_inverted(false), member_count(0)
	{ }
};

struct NodeViewBackdrop
{
	synfig::String title;
	synfig::String description;
	synfig::String color;
	synfig::Real x;
	synfig::Real y;
	synfig::Real width;
	synfig::Real height;
	int index;                   //!< Index in LullabyNodeGraph::backdrops

	NodeViewBackdrop():
		color("#3C4654FF"), x(0.0), y(0.0), width(0.0), height(0.0), index(-1)
	{ }
};

struct NodeSearchHit
{
	synfig::String id;
	synfig::String label;
	synfig::String type;
	synfig::String group;
	synfig::Real x;
	synfig::Real y;

	NodeSearchHit():
		x(0.0), y(0.0)
	{ }
};

struct NodeViewWire
{
	synfig::String src_item_id;  //!< Visible item ID (node ID, group box ID, or "__multi_in__")
	int src_port;
	synfig::String dst_item_id;  //!< Visible item ID (node ID, group box ID, or "__multi_out__")
	int dst_port;
	synfig::String kind;         //!< "transform" or "image"
	synfig::LullabyGraphLink orig_link;            //!< First of `links`, or empty inside a group when its port has no wire outside
	std::vector<synfig::LullabyGraphLink> links;   //!< A port can join several, all from the same node
	std::vector<synfig::Point> bends;
	bool crosses_group_boundary;

	NodeViewWire():
		src_port(0), dst_port(0), crosses_group_boundary(false)
	{ }
};

struct NodeViewScene
{
	synfig::String current_group;
	std::vector<NodeViewBackdrop> backdrops;
	std::vector<NodeViewItem> items;
	std::vector<NodeViewWire> wires;

	const NodeViewItem* find_item(const synfig::String& id) const;
};

struct NodeCatalogEntry
{
	synfig::String type;
	synfig::String effect_type;
	synfig::String label;
	synfig::String category;
	synfig::String default_name;
	synfig::String description;
};

/*!	\class NodeViewModel
**	\brief Headless controller/model for the Harmony-style Node View dock.
**
**	All graph mutations commit through CanvasInterface::change_value() inside
**	an undoable Action::PassiveGrouper so Ctrl+Z / Ctrl+Y undo/redo and live
**	Cobra canvas redraws stay 100% synchronized.
*/
class NodeViewModel
{
private:
	etl::loose_handle<CanvasInterface> canvas_interface_;
	synfig::Layer::Handle active_layer_;
	synfig::LullabyNodeGraph graph_;
	synfig::String current_group_;

	//! Move nodes and boxes of the current group, with the bend points between them.
	bool move_items(synfig::LullabyNodeGraph& graph, const std::map<synfig::String, synfig::Point>& new_positions) const;
	bool commit_graph(const synfig::LullabyNodeGraph& updated, const synfig::String& action_label);

	//! Canvas inside the active layer, created when missing.
	synfig::Canvas::Handle get_layers_canvas();
	//! Create the layer of a new Peg or Drawing node. A Drawing starts with one exposure and its four art layers.
	synfig::Layer::Handle create_node_layer(const synfig::String& type, const synfig::String& description);
	//! Create the `lullaby_node_params` layer of an effect, a Cutter or a Retime, with the values that the node has now.
	synfig::Layer::Handle create_params_layer(const synfig::LullabyGraphNode& node);
	bool move_layer(const synfig::Layer::Handle& layer, const synfig::Canvas::Handle& dest);
	//! Put the layer of a node inside the layer of its Peg, so canvas handles follow the Peg.
	void nest_node_layer(const synfig::LullabyNodeGraph& graph, const synfig::String& node_id);

public:
	NodeViewModel();
	explicit NodeViewModel(etl::loose_handle<CanvasInterface> ci);

	void set_canvas_interface(etl::loose_handle<CanvasInterface> ci);
	etl::loose_handle<CanvasInterface> get_canvas_interface() const { return canvas_interface_; }

	//! Find all `lullaby_node_graph` layers in the active canvas tree.
	std::vector<synfig::Layer::Handle> find_node_graph_layers() const;

	//! Set or auto-select the active `lullaby_node_graph` layer and reload its XML.
	void set_active_layer(synfig::Layer::Handle layer);
	synfig::Layer::Handle get_active_layer() const { return active_layer_; }

	//! Create a new `lullaby_node_graph` layer with a starter Composite -> Display network.
	synfig::Layer::Handle create_node_graph_layer(const synfig::String& description = "Node Graph");

	//! Convert the current canvas's classic layer stack into a Node View graph preserving visual output (T4.5).
	synfig::Layer::Handle convert_stack_to_node_graph(const synfig::String& description = "Node Graph");

	//! Flatten the active `lullaby_node_graph` layer back into classic stack layers on its parent canvas (T4.5).
	bool flatten_node_graph_to_stack();

	//! Reload `graph_` from the active layer's `graph_xml` parameter.
	bool reload();

	const synfig::LullabyNodeGraph& graph() const { return graph_; }

	// Group navigation
	const synfig::String& current_group() const { return current_group_; }
	void set_current_group(const synfig::String& group_path);
	bool enter_group(const synfig::String& group_path);
	bool exit_group();
	std::vector<synfig::String> breadcrumbs() const;

	//! Build group-scoped visual projection (nodes, collapsed group boxes, Multi-Port-In/Out, wires).
	NodeViewScene build_scene() const;

	//! Return the catalog of Harmony-style node types for Quick Insert search.
	static std::vector<NodeCatalogEntry> node_catalog();

	//! Check if connecting `from_id` -> `to_id` with `kind` is structurally valid.
	bool can_connect(const synfig::String& from_id, const synfig::String& to_id, const synfig::String& kind) const;

	// Undoable graph editing operations (all commit via CanvasInterface::change_value)
	//! Peg and Drawing nodes also get a new layer, unless `layer_desc` names an existing one.
	//! They are wired next to `selected_id`: a Drawing goes under a Peg, a Peg goes above its target.
	synfig::String add_node(
		const synfig::String& type,
		const synfig::String& name,
		synfig::Real x,
		synfig::Real y,
		const synfig::String& effect_type = synfig::String(),
		const synfig::String& layer_desc = synfig::String(),
		const synfig::String& selected_id = synfig::String() );

	//! Create a curve deformer for the drawing that is, or holds, `layer`. `points` are in scene space, as clicked
	//! over the drawing. The rest and the pose start equal. It goes between the Peg and older deformers.
	//! Returns the node ID, or an empty string when there is no drawing. Makes the Node Graph of `layer` active.
	//! Create a deformer (Curve/Bone/Envelope/Game Bone/Free Form/Shape Aware) for the drawing that is, or holds, `layer`.
	synfig::String add_deformer(
		const synfig::Layer::Handle& layer,
		const std::vector<synfig::Point>& points,
		int deform_mode = 0,
		bool create_group = false,
		synfig::Real joint_radius = 0.5,
		const std::vector<synfig::Vector>* custom_tangents = nullptr );

	//! Put a Retime after the node that uses \a layer: after the image of a drawing, after the movement of a Peg or a deformer.
	//! Returns the layer with its timing curve ("source_time"), the one that is there already when there is one, or null.
	synfig::Layer::Handle insert_retime(const synfig::Layer::Handle& layer);

	//! Hide the lines where drawings meet: adds an Auto-Patch of them right above the front one.
	//! They must be linked to the same Composite. Returns the Auto-Patch ID, or an empty string.
	synfig::String add_quick_joint(const std::vector<synfig::String>& node_ids);

	//! Add a drawing with its Peg at the end of a deformer, such as a hand at the wrist. It follows without bending.
	//! Returns the ID of the drawing, or an empty string.
	synfig::String attach_drawing(const synfig::String& deformer_id);

	//! Deformers above each "drawing" (they bend it) or each "peg" (it follows the end of the curve)
	//! of a Node Graph layer, the closest first.
	typedef std::map<synfig::Layer::Handle, std::vector<synfig::Layer::Handle> > DeformerMap;
	static DeformerMap find_deformers(const synfig::Layer::Handle& graph_layer, const synfig::String& type = "drawing");
	//! Drawings that carry each Peg, deformer or drawing: those above it, up to the next Peg, the closest first.
	//! The layer is not inside them, so its handles need their transformations too.
	static DeformerMap find_parent_drawings(const synfig::Layer::Handle& graph_layer);
	//! Rigid move of the end of a deformer, from the rest to the pose.
	static synfig::Matrix get_tip_matrix(const synfig::Layer::Handle& deformer);

	//! The Node Graph layer that holds `layer`, or null.
	static synfig::Layer::Handle find_graph_layer_of(const synfig::Layer::Handle& layer);
	//! The drawing of a Node Graph that is, or holds, `layer`, or null.
	//! From the space around a layer to the stage, at the current time.
	static synfig::Matrix get_parent_matrix(const synfig::Layer::Handle& layer);
	static synfig::Layer::Handle find_drawing_of(const synfig::Layer::Handle& layer);

	//! Points of the rest curve in scene space. Empty when `deformer` is not a curve deformer of a Node Graph.
	static std::vector<synfig::Point> get_rest_points(const synfig::Layer::Handle& deformer);
	//! Move one point of the rest curve. The pose follows while it is still equal to the rest.
	bool move_rest_point(const synfig::Layer::Handle& deformer, int index, const synfig::Point& point);

	enum CopyMode {
		COPY_CLONE,     //!< Drawings share the layer of the original. Pegs and deformers are new.
		COPY_DUPLICATE, //!< Everything is new.
		COPY_MIRROR     //!< A duplicate, with its deformers, below a Peg that flips it around the Peg of the original.
	};
	//! Node IDs behind Node View items. A group box gives all the nodes inside it.
	std::vector<synfig::String> nodes_of_items(const std::vector<synfig::String>& item_ids) const;
	//! Copy items into the current group, linked to the same Pegs and Composites, right in front of the originals.
	//! Returns the new items.
	std::vector<synfig::String> copy_items(const std::vector<synfig::String>& item_ids, CopyMode mode);

	//! Paste Special in Node View: copy items as clone, independent new columns (COPY_DUPLICATE), or mirrored,
	//! optionally stripping animation keyframes from the newly created columns in one undo step.
	std::vector<synfig::String> paste_special_items(
		const std::vector<synfig::String>& item_ids, CopyMode mode, bool keep_keyframes = true );

	//! Check if a node can go in the middle of a wire.
	bool can_insert(const synfig::String& node_id, const synfig::LullabyGraphLink& link) const;
	//! Take a node out of its wires, which close behind it, and move it. With `link`, put it in the middle of that wire.
	bool rewire_node(const synfig::String& node_id, const synfig::Point& position, const synfig::LullabyGraphLink* link = nullptr);
	//! Add a node in the middle of a wire. Returns an empty string when it does not fit there.
	synfig::String add_node_on_link(
		const synfig::String& type, const synfig::String& name, synfig::Real x, synfig::Real y,
		const synfig::String& effect_type, const synfig::LullabyGraphLink& link );
	//! Join images in a new Composite. It takes their place when they all go to the same one.
	synfig::String add_composite(const std::vector<synfig::String>& node_ids);

	//! The wires close behind the removed nodes. Also removes the layers that only these nodes use. Layers inside a removed Peg are kept.
	bool remove_nodes(const std::vector<synfig::String>& node_ids);
	bool move_nodes(const std::map<synfig::String, synfig::Point>& new_positions);

	bool connect_ports(
		const synfig::String& from_id,
		int from_port,
		const synfig::String& to_id,
		int to_port,
		const synfig::String& kind );

	//! Add several wires in one undo step.
	bool connect_links(const std::vector<synfig::LullabyGraphLink>& links);

	//! Connect what is seen in the Node View: nodes, ports of group boxes and ports of the Multi-Port bars.
	//! A port of -1 on a box or bar makes a new one. On a box it goes to `nodes`, taken from port_choices().
	bool connect_items(
		const synfig::String& src_item, int src_port, const synfig::String& dst_item, int dst_port,
		const synfig::String& kind, const std::vector<synfig::String>& nodes = std::vector<synfig::String>() );
	//! What a new port of a closed group can connect to, the best first. An input can go to several nodes.
	std::vector< std::vector<synfig::String> > port_choices(
		const synfig::String& group_path, bool is_output, const synfig::String& kind ) const;
	bool add_port(const synfig::String& group_path, bool is_output, const synfig::String& kind, const std::vector<synfig::String>& nodes);
	bool rename_port(const synfig::String& group_path, int index, const synfig::String& name);
	//! Change places with the next (1) or the previous (-1) port of the same side and kind.
	bool move_port(const synfig::String& group_path, int index, int step);
	//! Also removes its wires.
	bool remove_port(const synfig::String& group_path, int index);
	//! A wire between a node and a Multi-Port bar takes the node out of the port.
	bool disconnect_wires(const std::vector<NodeViewWire>& wires);
	//! Bend points in the current group, from the output to the input.
	bool set_bends(const NodeViewWire& wire, const std::vector<synfig::Point>& points);

	bool disconnect_link(const synfig::LullabyGraphLink& link) { return disconnect_links({ link }); }
	bool disconnect_links(std::vector<synfig::LullabyGraphLink> links);

	bool reorder_composite_input(
		const synfig::String& composite_id,
		int from_index,
		int to_index );

	bool toggle_node_enabled(const synfig::String& node_id);
	bool set_nodes_enabled(const std::vector<synfig::String>& item_ids, bool enabled);
	bool set_all_nodes_enabled(bool enabled);
	bool disable_other_nodes(const std::vector<synfig::String>& keep_item_ids);
	bool toggle_composite_mode(const synfig::String& node_id);
	bool set_composite_mode(const std::vector<synfig::String>& item_ids, const synfig::String& mode);
	bool toggle_cutter_inverted(const synfig::String& node_id);
	//! Bind a Drawing layer name to an Effect or Cutter node's Timeline `matte_layer` parameter.
	bool set_effect_matte_layer(const synfig::String& node_id, const synfig::String& layer_desc);
	bool set_output_node(const synfig::String& node_id);
	bool rename_node(const synfig::String& node_id, const synfig::String& new_name);
	bool bind_node_layer(const synfig::String& node_id, const synfig::String& layer_desc);

	//! Add a shared parent Peg (Ctrl+P) or one parent Peg per selected node (Ctrl+Shift+P).
	std::vector<synfig::String> add_parent_peg(const std::vector<synfig::String>& item_ids, bool one_per_node);

	//! Connect selected items to target node (Alt+click: into Composite/child; Alt+Shift+click: under parent Peg).
	bool connect_selected_to_target(const std::vector<synfig::String>& item_ids, const synfig::String& target_id, bool as_parent);

	//! Group selected items and automatically join their image outputs through a Composite inside the group (Ctrl+Shift+G).
	bool group_selection_with_composite(const std::vector<synfig::String>& item_ids, const synfig::String& group_name);

	//! Move selected items into \a target_group (for Cut+Paste between groups) or one level up to parent group.
	bool move_items_to_group(const std::vector<synfig::String>& item_ids, const synfig::String& target_group);
	bool move_items_to_parent_group(const std::vector<synfig::String>& item_ids);

	//! Move a backdrop box WITHOUT moving the nodes inside it (Alt+drag).
	bool move_backdrop_only(int index, const synfig::Vector& offset);
	//! Remove a backdrop AND every node/group box currently sitting on it.
	bool remove_backdrop_with_contents(int index);
	//! Duplicate a backdrop (and optionally all nodes inside it) at \a offset. Returns new backdrop index or -1.
	int copy_backdrop(int index, bool with_contents, const synfig::Vector& offset = synfig::Vector(36.0, 36.0));

	//! Split a wire by inserting a Waypoint/Junction node that can branch into multiple outputs.
	synfig::String split_wire_at_waypoint(const synfig::LullabyGraphLink& link, const synfig::Point& pos);
	//! Move/nudge multiple cable bend points by \a delta in one undo step.
	bool nudge_bends(const std::vector<std::pair<NodeViewWire, int>>& bends, const synfig::Vector& delta);

	//! Order Node View layout Up or Down with optional arc curvature and spacing.
	bool order_nodes_layout(bool up_direction, synfig::Real arc_curvature = 0.0, synfig::Real h_spacing = 140.0, synfig::Real v_spacing = 84.0);

	//! Add a free-form sticky Note node or edit its text.
	synfig::String add_note_node(const synfig::String& title, const synfig::String& text, synfig::Real x, synfig::Real y);
	bool set_note_text(const synfig::String& node_id, const synfig::String& text);

	//! Clone selected Drawing nodes sharing their drawings but with independent timing (Drawings Only).
	std::vector<synfig::String> clone_drawings_only(const std::vector<synfig::String>& item_ids);
	/*!	Harmony's Clone: Drawings and Timing. The copies share the drawings and the timing of the originals
	**	(a synced column) but have their own position, angle, scale and Z, like the Local parameters of Harmony.
	*/
	std::vector<synfig::String> clone_drawings_and_timing(const std::vector<synfig::String>& item_ids);

	//! Add a Drawing node with dialog options (vector/bitmap, extend exposure, optional parent Peg).
	synfig::String add_drawing_node_ex(
		const synfig::String& name, bool bitmap, bool extend_exposure, bool add_parent_peg,
		synfig::Real x, synfig::Real y );

	//! Set common properties (enabled, composite mode, color, opacity, Z depth) across many selected nodes/layers in one undo step.
	//! enabled_state: -1=unchanged, 0=disabled, 1=enabled. Empty composite_mode/color leaves unchanged.
	bool set_properties_for_many(
		const std::vector<synfig::String>& item_ids,
		int enabled_state,
		const synfig::String& composite_mode,
		const synfig::String& color,
		bool apply_opacity, synfig::Real opacity,
		bool apply_z, synfig::Real z_depth );

	//! Color of nodes and group boxes ("#RRGGBB"). Empty goes back to the color of the type.
	bool set_color(const std::vector<synfig::String>& item_ids, const synfig::String& color);

	/*!	Add a new layer and its node beside another node, with the same Peg, and in front of it.
	**	Both get a name that is not used yet. Returns the id of the node.
	*/
	synfig::String add_node_like(const synfig::String& node_id, const synfig::Layer::Handle& layer, const synfig::String& name);

	//! Nodes of the whole graph that use one of these layers. Clones share a layer.
	std::vector<synfig::String> nodes_using_layers(const std::vector<synfig::Layer::Handle>& layers) const;
	//! Color of the node of each layer that has one.
	std::map<synfig::Layer::Handle, synfig::String> get_layer_colors() const;
	//! Layers that only nodes without a way to the output of the graph use. Empty when the graph has no output.
	std::vector<synfig::Layer::Handle> get_unconnected_layers() const;
	//! Blurs, distortions, colour filters and the like: layers that change what is under them
	static bool is_effect_layer(const synfig::Layer::Handle& layer);
	//! Like set_color(), for nodes in any group.
	bool set_node_colors(const std::vector<synfig::String>& node_ids, const synfig::String& color);
	/*!	Harmony's "Animate Using Animation Tools". Off, an edit of the node with the animation tools changes its
	**	whole animation and adds no keyframe, even when Record Keyframes is on: for the sockets of a rig or the
	**	back of a mouth. Kept in the node as params["animate"] = "off".
	*/
	bool set_animate_with_tools(const std::vector<synfig::String>& node_ids, bool on);
	bool animates_with_tools(const synfig::String& node_id) const;
	//! False when `layer` is the layer of a Node Graph node that the animation tools do not animate.
	static bool layer_animates_with_tools(const synfig::Layer::Handle& layer);
	//! A backdrop of the current group. Returns its index, or -1.
	int add_backdrop(const NodeViewBackdrop& backdrop);
	bool edit_backdrop(int index, const NodeViewBackdrop& backdrop);
	//! Move a backdrop with the nodes, boxes and backdrops that are on it.
	bool move_backdrop(int index, const synfig::Vector& offset);
	//! Nodes and boxes with their center on a backdrop.
	std::vector<synfig::String> items_on_backdrop(int index) const;
	//! The nodes on it stay.
	bool remove_backdrop(int index);

	//! Change the last part of a group path.
	bool rename_group(const synfig::String& group_path, const synfig::String& new_name);
	//! `node_ids` can have group boxes too.
	bool group_selection(const std::vector<synfig::String>& node_ids, const synfig::String& group_name);
	bool ungroup(const synfig::String& group_path);
	bool auto_layout_current_group(const synfig::LullabyNodeGraph::LayoutSizes& sizes = synfig::LullabyNodeGraph::LayoutSizes());

	// Studio selection sync & search helpers
	//! Layer with the parameters of a node. Effects and Cutters of older scenes get one. Null for other nodes without a layer.
	synfig::Layer::Handle open_properties(const synfig::String& node_id);
	synfig::Layer::Handle find_layer_for_node(const synfig::String& node_id) const;
	std::vector<synfig::String> available_child_layers() const;

	typedef std::list<synfig::Layer::Handle> LayerList;
	enum Relation { RELATION_PARENT, RELATION_CHILD, RELATION_NEXT, RELATION_PREVIOUS, RELATION_ALL_CHILDREN };
	//! Layers of the nodes next to the nodes of `layers`, such as the Peg of a drawing. Siblings go from left to right
	//! in the Node View. With `skip_effects` only Pegs and drawings count. Empty when there is nothing there.
	static LayerList find_related(const LayerList& layers, Relation relation, bool skip_effects = true);
	//! Nodes of the active graph that own these layers, or hold them.
	std::vector<synfig::String> nodes_of_layers(const LayerList& layers) const;

	//! Move, turn or scale the selected Pegs and drawings with `dragged`, around its pivot. A selected child
	//! only follows its parent. `now` is the new transformation of `dragged`. Returns false when nothing was
	//! changed, because `dragged` is alone or the change is not one that all can follow.
	static bool transform_together(
		CanvasInterface& canvas_interface, const synfig::Layer::Handle& dragged, const synfig::Transformation& now,
		const LayerList& selected, bool lock_animation = false );

	//! When `layer` belongs to a Node Graph node, point that node at `new_desc`. Used by LayerSetDesc.
	//! Returns the Node Graph layer and fills its new XML, or returns null when nothing is bound.
	//! Throws a String when the new name cannot identify the layer.
	static synfig::Layer::Handle relink_renamed_layer(
		const synfig::Layer::Handle& layer,
		const synfig::String& new_desc,
		synfig::String& out_xml );
	std::vector<NodeSearchHit> search_nodes(const synfig::String& query) const;

	// T6.6 Effects Library helpers (Colour-Override/Fade editor, Apply Texture to Drawing,
	// Animated Matte point editing, and Drawing rendering properties).
	bool set_colour_overrides(
		const synfig::String& node_id,
		const synfig::String& overrides_spec,
		const synfig::String& palette_overrides_spec,
		int override_mode,
		synfig::Real fade = -1.0 );
	bool get_colour_overrides(
		const synfig::String& node_id,
		synfig::String& overrides_spec,
		synfig::String& palette_overrides_spec,
		int& override_mode,
		synfig::Real& fade ) const;

	//! Build a Harmony texture-to-drawing chain: texture -> Colour-Curves -> Cutter (matte=drawing) -> Blending (Multiply) -> Composite.
	synfig::String apply_texture_to_drawing(
		const synfig::String& drawing_id,
		const synfig::String& texture_id );

	//! Animated Matte vertex editing (Define Matte Point / Add Matte Point / Remove Matte Point / Feathered inner/outer).
	bool add_matte_point(
		const synfig::String& node_id,
		synfig::Real x, synfig::Real y,
		synfig::Real feather = 0.0,
		int insert_index = -1 );
	bool remove_matte_point(const synfig::String& node_id, int point_index);
	bool move_matte_point(
		const synfig::String& node_id,
		int point_index,
		synfig::Real x, synfig::Real y,
		synfig::Real feather = 0.0,
		synfig::Real frame = -1.0 );
	bool set_matte_feather(const synfig::String& node_id, synfig::Real inner_feather, synfig::Real outer_feather);

	//! Drawing rendering properties: Turn Before Alignment (0/90/180/270), Flip H/V, AA Quality/Exponent, Texture Filter.
	bool set_drawing_render_props(
		const synfig::String& node_id,
		int turn_deg, bool flip_h, bool flip_v,
		int aa_quality, synfig::Real aa_exponent,
		int texture_filter );
	bool get_drawing_render_props(
		const synfig::String& node_id,
		int& turn_deg, bool& flip_h, bool& flip_v,
		int& aa_quality, synfig::Real& aa_exponent,
		int& texture_filter ) const;

	// T6.7 Transform Nodes helpers
	//! Create/locate Camera node and insert a Camera Quake (or Shake) transform node above it.
	synfig::String add_camera_shake(bool use_shake = false);
	//! Cycle active_port on a Transformation Switch node.
	bool cycle_transform_switch_port(const synfig::String& node_id);
	//! Reset Quadmap 4 corners to the default [-2..2] square.
	bool reset_quadmap_corners(const synfig::String& node_id);

	// T6.8 Complete Deformers helpers
	//! Insert a midpoint articulation into an existing deformer curve/bone chain (Alt+click).
	bool add_bone_articulation(const synfig::Layer::Handle& deformer, int segment_index, synfig::Real t = 0.5);
	//! Insert a Kinematic Output (or Point Kinematic Output) node wired from \a deformer_id (Node View or Timeline).
	synfig::String insert_kinematic_output(const synfig::String& deformer_id, bool point_mode = false, synfig::Real curve_t = 1.0);
	//! Insert a Kinematic Output directly from a deformer layer (used by Timeline Insert menu).
	synfig::String insert_kinematic_output_for_layer(const synfig::Layer::Handle& deformer_layer, bool point_mode = false);
	//! Show only the selected deformation chain (hiding other deformer layers) or show all chains.
	bool set_deformer_chain_visibility(const synfig::String& selected_deformer_id, bool show_all);
	//! Move a rest point with optional Curve Handle Modifier (offset_following shifts downstream points by delta).
	bool move_rest_point_ex(const synfig::Layer::Handle& deformer, int index, const synfig::Point& point, bool offset_following);

	// T8.15 IK & Skeleton helpers
	//! Add a Skeleton Controller node bound to \a skeleton_layer_desc (or first skeleton layer in canvas).
	synfig::String add_skeleton_controller(const synfig::String& skeleton_layer_desc = synfig::String(), synfig::Real x = 0.0, synfig::Real y = 0.0);
	//! Batch-bind rig nodes to skeleton bones through a Skeleton Controller in one undoable step.
	bool bind_nodes_to_skeleton(const synfig::String& controller_id, const std::vector<std::pair<synfig::String, synfig::String>>& node_to_bone);
	//! Update existing bone bindings on a Skeleton Controller (keeping unrelated bindings intact).
	bool update_skeleton_bindings(const synfig::String& controller_id, const std::vector<std::pair<synfig::String, synfig::String>>& updates);
	//! Delete bone bindings for \a node_ids and unwire them from the Skeleton Controller.
	bool delete_skeleton_bindings(const synfig::String& controller_id, const std::vector<synfig::String>& node_ids);
	//! Return current node_id -> bone_name bindings stored on a Skeleton Controller.
	std::map<synfig::String, synfig::String> get_skeleton_bindings(const synfig::String& controller_id) const;
	//! Insert an IK Nail node above \a target_node_id locking its world position to \a nail_world_pos.
	synfig::String insert_ik_nail(const synfig::String& target_node_id, const synfig::Point& nail_world_pos, bool lock_rotation = false);
	//! Toggle Edit Skeleton Rest-Pose mode on a skeleton_controller or skeleton_bone node (and its chain).
	bool set_skeleton_rest_pose_mode(const synfig::String& node_id, bool enabled);
	//! Snapshot live bone pose into Rest-Pose on a skeleton_bone node.
	bool apply_current_as_rest_pose(const synfig::String& bone_node_id);
	//! Reset live bone pose back to Rest-Pose on a skeleton_bone node.
	bool reset_to_rest_pose(const synfig::String& bone_node_id);

	// T6.9 Master Controllers inside the rig
	//! Create a Master Controller node (widget_type: 0=Slider, 1=Point2D, 2=Checkbox, 3=Line2D;
	//! interp_mode: 0=Slider, 1=Grid2D, 2=MultiPoint, 3=Timeline, 4=SetValue).
	synfig::String add_master_controller(
		int widget_type, int interp_mode,
		const synfig::String& name = synfig::String(),
		synfig::Real x = 0.0, synfig::Real y = 0.0,
		const synfig::String& group = synfig::String());
	//! Configure Slider Wizard options (Horizontal/Vertical, Invert, range, label).
	bool mc_configure_slider(
		const synfig::String& mc_id, bool horizontal, bool invert,
		synfig::Real min_val = 0.0, synfig::Real max_val = 1.0,
		const synfig::String& label = synfig::String());
	//! Configure Grid Wizard options (cols×rows, center, cell size, Show Grid Lines, Interpolate Grid, label).
	bool mc_configure_grid(
		const synfig::String& mc_id, int cols, int rows,
		const synfig::Vector& center, const synfig::Vector& cell_size,
		bool show_grid_lines, bool interpolate_grid,
		const synfig::String& label = synfig::String());
	//! Configure Function Wizard: Set Value (checkbox / slider / point2d -> target paths & attribute).
	bool mc_configure_function_set_value(
		const synfig::String& mc_id, int widget_type,
		const std::vector<synfig::String>& target_node_ids,
		const synfig::String& attribute);
	//! Learn poses from timeline frames into \a mc_id, filtering out unchanged targets when \a filter_attributes is true.
	bool mc_learn_poses_from_timeline(
		const synfig::String& mc_id,
		const std::vector<synfig::String>& target_node_ids,
		const std::vector<std::pair<synfig::Real, synfig::Point>>& frame_to_pos,
		bool filter_attributes = true);
	//! Apply current stage pose to \a mc_id (Auto-Create Position and/or Train Nearest).
	bool mc_apply_to_controller(
		const synfig::String& mc_id,
		const std::vector<synfig::String>& target_node_ids,
		bool auto_create_position = true,
		bool train_nearest = true);
	//! Toggle Setup Mode on a Master Controller node.
	bool mc_set_setup_mode(const synfig::String& mc_id, bool enabled);
	//! Duplicate a character rig Group (including any internal Master Controllers) preserving relative rig paths.
	synfig::String duplicate_rig_group(const synfig::String& group_path, const synfig::String& new_group_name, synfig::Real offset_x = 180.0);

	// T6.10 Outputs, Multi-Display, Write / Multi-Layer Write, Scale-Output, Cache & Performance Report
	struct NodePerfEntry {
		synfig::String id;
		synfig::String name;
		synfig::String type;
		long long microseconds = 0;
		bool cache_hit = false;
	};
	struct WriteRenderReport {
		bool ok = false;
		int files_written = 0;
		std::vector<synfig::String> output_files;
		synfig::String manifest_path;
	};
	//! Add a new Display node (supports multiple Displays per scene).
	synfig::String add_display_node(const synfig::String& name = synfig::String(), synfig::Real x = 0.0, synfig::Real y = 240.0);
	//! Return all Display nodes in the active Node Graph as (id, name) pairs.
	std::vector<std::pair<synfig::String, synfig::String>> list_display_nodes() const;
	//! Switch Global Display (use "__ALL__" for Display All, or a Display/Write node ID).
	bool set_active_display(const synfig::String& display_id);
	synfig::String get_active_display() const;
	//! Add a Write or Multi-Layer Write node with output folder, filename prefix and format.
	synfig::String add_write_node(
		const synfig::String& name,
		const synfig::String& output_folder,
		const synfig::String& filename_prefix,
		int file_format = 0,
		synfig::Real x = 0.0, synfig::Real y = 240.0,
		bool multi_layer = false);
	//! Render all enabled Write & Multi-Layer Write nodes in one command.
	//! mode: 0 = Local sequence, 1 = Chunks (renders + writes chunk manifest), 2 = Farm job descriptor JSON.
	WriteRenderReport render_write_nodes(
		int mode = 0,
		int start_frame = 0,
		int end_frame = -1,
		int chunk_count = 1,
		const synfig::String& base_dir_override = synfig::String());
	//! Configure Preview Resolution (1, 2, 4, 8, 16, 32), Composite preview cache, and Progressive Render Preview.
	bool set_preview_resolution(int divisor);
	bool set_composite_preview_cache(bool enabled);
	bool flush_composite_preview_cache();
	bool set_progressive_preview(bool enabled);
	//! Run/read per-node Camera View Performance Report (microseconds + cache hit per node).
	std::vector<NodePerfEntry> get_performance_report(bool trigger_eval = true);
};

} // namespace synfigapp

#endif
