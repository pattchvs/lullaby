/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/nodeviewmodel.cpp
**	\brief Undoable Harmony-style Node View model and group-scoped projection (T4.3).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "nodeviewmodel.h"
#include "xsheetmodel.h"

#include "artlayers.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iomanip>
#include <locale>
#include <set>
#include <sstream>

#include <synfig/blinepoint.h>
#include <synfig/context.h>
#include <synfig/filesystemnative.h>
#include <synfig/guid.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/layers/layer_switch.h>
#include <synfig/localization.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/surface.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_bline.h>
#include <synfig/valuenodes/valuenode_const.h>
#include <synfigapp/action.h>
#include <synfigapp/instance.h>
#include <synfigapp/layerkeys.h>
#include <synfigapp/main.h>
#include <synfigapp/previewcache.h>
#include <synfigapp/value_desc.h>

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

static void collect_node_graph_layers(const Canvas::Handle& canvas, std::vector<Layer::Handle>& out)
{
	if (!canvas)
		return;
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		Layer::Handle layer = *it;
		if (!layer)
			continue;
		if (layer->get_name() == "lullaby_node_graph")
			out.push_back(layer);
		Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(layer);
		if (pc && pc->get_sub_canvas())
			collect_node_graph_layers(pc->get_sub_canvas(), out);
	}
}

typedef std::map<String, Layer::Handle> LayerIndex;

//! Layers that nodes can use, by description. Keep the same rules as GraphEvalContext::index_layers().
static void index_layers(const Canvas::Handle& canvas, LayerIndex& index, std::vector<String>* order = nullptr)
{
	if (!canvas)
		return;
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		Layer::Handle layer = *it;
		if (!layer)
			continue;
		const String desc = layer->get_description();
		if (!desc.empty() && index.insert(std::make_pair(desc, layer)).second && order)
			order->push_back(desc);
		Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(layer);
		if (pc && !etl::handle<Layer_Switch>::cast_dynamic(layer))
			index_layers(pc->get_sub_canvas(), index, order);
	}
}

static LayerIndex index_layers_of(const Layer::Handle& graph_layer, std::vector<String>* order = nullptr)
{
	LayerIndex index;
	if (Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(graph_layer))
		index_layers(pc->get_sub_canvas(), index, order);
	return index;
}

static bool uses_layer(const LullabyGraphNode& n)
{
	return n.type == "peg" || n.type == "deformer" || n.type == "drawing";
}

static bool is_t67_transform_node(const String& t)
{
	return t == "offset" || t == "static_transform" || t == "quake" || t == "shake"
	    || t == "quadmap" || t == "constraint_1pt" || t == "constraint_2pt"
	    || t == "constraint_multi" || t == "transform_limit" || t == "transform_switch"
	    || t == "transform_gate" || t == "dynamic_spring"
	    || t == "kinematic_output" || t == "bone_deformer" || t == "deformation_switch"
	    || t == "weighted_deform" || t == "glue"
	    || t == "skeleton_bone" || t == "ik_nail" || t == "skeleton_controller"
	    || t == "master_controller";
}

//! Nodes that pass a movement on
static bool has_transform(const LullabyGraphNode& n)
{
	return uses_layer(n) || n.type == "retime_transform" || n.type == "loop_transform"
	    || n.type == "waypoint" || is_t67_transform_node(n.type);
}

//! Effects, Cutters, Retimes, Loops and T6.7 Transform nodes can keep their parameters in a layer.
static bool has_params(const LullabyGraphNode& n)
{
	return n.type == "effect" || n.type == "cutter" || n.type == "retime_transform"
	    || n.type == "loop_transform" || is_t67_transform_node(n.type)
	    || n.type == "write" || n.type == "multi_layer_write" || n.type == "scale_output";
}

static Layer::Handle find_node_layer(const LayerIndex& index, const LullabyGraphNode& n)
{
	if (has_params(n)) {
		LayerIndex::const_iterator it = n.layer.empty() ? index.end() : index.find(n.layer);
		return it != index.end() && it->second->get_name() == "lullaby_node_params" ? it->second : Layer::Handle();
	}
	if (!uses_layer(n))
		return Layer::Handle();
	LayerIndex::const_iterator it = index.find(n.layer.empty() ? n.id : n.layer);
	if (it == index.end())
		it = index.find(n.name);
	return it == index.end() ? Layer::Handle() : it->second;
}

//! Canvas where a Peg keeps the layers it moves, or null for other layers.
static Canvas::Handle peg_canvas(const Layer::Handle& layer)
{
	Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(layer);
	return pc && !etl::handle<Layer_Switch>::cast_dynamic(layer) ? pc->get_sub_canvas() : Canvas::Handle();
}

static bool canvas_contains(const Canvas::Handle& canvas, const Layer::Handle& layer)
{
	if (!canvas)
		return false;
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		if (*it == layer)
			return true;
		Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(*it);
		if (pc && canvas_contains(pc->get_sub_canvas(), layer))
			return true;
	}
	return false;
}

static String transform_parent(const LullabyNodeGraph& graph, const String& node_id)
{
	const std::vector<LullabyGraphLink> links = graph.incoming_links(node_id, "transform");
	return links.empty() ? String() : links.front().from;
}

//! Close the image wires around a node that is about to leave.
static void bypass_image(LullabyNodeGraph& graph, const String& node_id)
{
	const LullabyGraphNode* n = graph.find_node(node_id);
	// Without an Art Layer or an Auto-Patch, the whole drawing would show up where only a part was wanted.
	if (!n || (n->type != "composite" && n->type != "cutter" && n->type != "effect" && n->type != "apply_peg"))
		return;
	std::vector<LullabyGraphLink> sources;
	for (const LullabyGraphLink& l : graph.incoming_links(node_id, "image"))
		if (n->type == "composite" || l.to_port == 0)
			sources.push_back(l);
	for (const LullabyGraphLink& out : graph.outgoing_links(node_id, "image")) {
		const LullabyGraphNode* dst = graph.find_node(out.to);
		const bool many = dst && dst->type == "composite";
		if (sources.empty() || (!many && sources.size() > 1))
			continue;
		graph.remove_link(out.from, out.from_port, out.to, out.to_port, "image");
		int port = out.to_port;
		for (const LullabyGraphLink& in : sources)
			if (graph.add_link({ in.from, in.from_port, out.to, port, "image" }))
				++port;
	}
}

//! Give what hangs from a node to its parent. Returns these nodes.
static std::vector<String> bypass_transform(LullabyNodeGraph& graph, const String& node_id)
{
	const String parent = transform_parent(graph, node_id);
	std::vector<String> children;
	for (const LullabyGraphLink& l : graph.outgoing_links(node_id, "transform"))
		children.push_back(l.to);
	if (!parent.empty())
		for (const String& child : children)
			graph.add_link({ parent, 0, child, 0, "transform" });
	return children;
}

//! Move a node to the right until it covers no other one.
static void find_free_place(LullabyNodeGraph& graph, const String& node_id)
{
	LullabyGraphNode* n = graph.find_node(node_id);
	for (size_t i = 0; i < graph.nodes.size(); ++i)
		for (const LullabyGraphNode& other : graph.nodes)
			if (other.id != n->id && other.group == n->group
			 && std::fabs(other.x - n->x) < 120.0 && std::fabs(other.y - n->y) < 30.0)
				n->x = other.x + 130.0;
}

//! Composite where a new drawing shows up: one of the current group, else the one before the output.
static String find_main_composite(const LullabyNodeGraph& graph, const String& group)
{
	String main_id;
	std::set<String> visited;
	String id = graph.output_node_id;
	while (!id.empty() && visited.insert(id).second) {
		const LullabyGraphNode* n = graph.find_node(id);
		if (n && n->type == "composite") {
			main_id = id;
			break;
		}
		const std::vector<LullabyGraphLink> links = graph.incoming_links(id, "image");
		id = links.empty() ? String() : links.front().from;
	}
	const LullabyGraphNode* main = graph.find_node(main_id);
	if (main && main->group == group)
		return main_id;
	// The last composite of a chain shows everything in the group.
	for (const LullabyGraphNode& n : graph.nodes) {
		if (n.type != "composite" || n.group != group)
			continue;
		bool last = true;
		for (const LullabyGraphLink& l : graph.links) {
			const LullabyGraphNode* dst = l.from == n.id ? graph.find_node(l.to) : nullptr;
			if (dst && dst->group == group)
				last = false;
		}
		if (last)
			return n.id;
	}
	return main_id;
}

static bool is_inside_group(const String& node_group, const String& scope)
{
	if (scope.empty())
		return true;
	if (node_group == scope)
		return true;
	if (node_group.size() > scope.size()
	 && node_group.compare(0, scope.size(), scope) == 0
	 && node_group[scope.size()] == '/')
		return true;
	return false;
}

// Given `node_group` inside `scope`, returns the immediate child group path
// (e.g. scope="" and node_group="Char/Arm" -> "Char";
//  scope="Char" and node_group="Char/Arm/Hand" -> "Char/Arm").
// Returns empty string if `node_group == scope`.
static String immediate_child_group(const String& node_group, const String& scope)
{
	if (node_group == scope)
		return String();
	if (scope.empty()) {
		const size_t slash = node_group.find('/');
		return (slash == String::npos) ? node_group : node_group.substr(0, slash);
	}
	if (node_group.size() <= scope.size() + 1)
		return String();
	const size_t start = scope.size() + 1;
	const size_t slash = node_group.find('/', start);
	return (slash == String::npos) ? node_group : node_group.substr(0, slash);
}

static std::vector<Point> parse_points(const String& text)
{
	std::vector<Point> points;
	std::istringstream in(text);
	in.imbue(std::locale::classic());
	char comma;
	for (Point p; in >> p[0] >> comma >> p[1]; )
		points.push_back(p);
	return points;
}

static String format_points(const std::vector<Point>& points)
{
	std::ostringstream out;
	out.imbue(std::locale::classic());
	for (const Point& p : points)
		out << (&p == &points.front() ? "" : " ") << std::round(p[0]*10.0)/10.0 << "," << std::round(p[1]*10.0)/10.0;
	return out.str();
}

static String group_leaf_name(const String& path)
{
	const size_t slash = path.rfind('/');
	return (slash == String::npos) ? path : path.substr(slash + 1);
}

static void configure_port_capabilities(const LullabyGraphNode& n, NodeViewItem& item, int connected_img_in)
{
	item.has_transform_in = false;
	item.has_transform_out = false;
	item.image_in_count = 0;
	item.has_image_out = false;
	item.has_z_in = false;
	item.has_z_out = false;
	item.is_inverted = n.inverted;
	item.width = 112.0;
	item.height = 22.0;

	if (n.type == "peg") {
		item.has_transform_in = true;
		item.has_transform_out = true;
		item.sublabel = (!n.layer.empty() && n.layer != n.name) ? n.layer : "Peg";
	} else if (n.type == "deformer") {
		item.has_transform_in = true;
		item.has_transform_out = true;
		item.sublabel = (!n.layer.empty() && n.layer != n.name) ? n.layer : "Curve Deformer";
	} else if (n.type == "retime_transform") {
		item.has_transform_in = true;
		item.has_transform_out = true;
		item.sublabel = "Retime-Transformation";
	} else if (n.type == "loop_transform") {
		item.has_transform_in = true;
		item.has_transform_out = true;
		item.sublabel = "Loop-Transformation";
	} else if (n.type == "drawing") {
		item.has_transform_in = true;
		item.has_transform_out = true;
		item.image_in_count = 1; // Matte port directly on Drawing node
		item.has_image_out = true;
		item.has_z_in = true;
		item.sublabel = (!n.layer.empty() && n.layer != n.name) ? n.layer : "Drawing";
	} else if (n.type == "composite") {
		item.image_in_count = std::max(2, connected_img_in + 1);
		item.has_image_out = true;
		item.has_z_in = true;
		item.has_z_out = true;
		item.width = std::max(Real(96.0), std::min(Real(220.0), Real(80.0 + item.image_in_count * 10.0)));
		item.height = 16.0;
		item.sublabel = (n.mode == "seamless_bitmap") ? "Seamless Bitmap" : ((n.mode == "bitmap") ? "Bitmap" : "Pass-Through");
	} else if (n.type == "cutter") {
		item.image_in_count = 2; // port 0 = image, port 1 = matte
		item.has_image_out = true;
		item.sublabel = n.inverted ? "Inverted Matte" : "Cut Out";
	} else if (n.type == "apply_peg" || n.type == "apply_image_transformation") {
		item.has_transform_in = true;
		item.image_in_count = 1;
		item.has_image_out = true;
		item.sublabel = (n.type == "apply_image_transformation") ? "Apply Image Transform" : "Apply Peg";
	} else if (n.type == "quadmap") {
		item.has_transform_in = true;
		item.has_transform_out = true;
		item.image_in_count = 1;
		item.has_image_out = true;
		item.sublabel = "Quadmap";
	} else if (is_t67_transform_node(n.type)) {
		item.has_transform_in = true;
		item.has_transform_out = true;
		item.image_in_count = 0;
		item.has_image_out = false;
		if (n.type == "offset")                item.sublabel = "Offset";
		else if (n.type == "static_transform") item.sublabel = "Static Transform";
		else if (n.type == "quake")            item.sublabel = "Quake";
		else if (n.type == "shake")            item.sublabel = "Shake";
		else if (n.type == "constraint_1pt")   item.sublabel = "1-Pt Constraint";
		else if (n.type == "constraint_2pt")   item.sublabel = "2-Pt Constraint";
		else if (n.type == "constraint_multi") item.sublabel = "Multi Constraint";
		else if (n.type == "transform_limit")  item.sublabel = "Transform Limit";
		else if (n.type == "transform_switch") item.sublabel = "Transform Switch";
		else if (n.type == "transform_gate")   item.sublabel = "Transform Gate";
		else if (n.type == "dynamic_spring")   item.sublabel = "Dynamic Spring";
		else if (n.type == "kinematic_output") item.sublabel = "Kinematic Output";
		else if (n.type == "bone_deformer")    item.sublabel = "Bone";
		else if (n.type == "deformation_switch") item.sublabel = "Deformation Switch";
		else if (n.type == "weighted_deform")  item.sublabel = "Weighted Deform";
		else if (n.type == "glue")             item.sublabel = "Glue";
		else if (n.type == "skeleton_bone")    item.sublabel = "Skeleton Bone";
		else if (n.type == "ik_nail")          item.sublabel = "IK Nail";
		else if (n.type == "skeleton_controller") item.sublabel = "Skeleton Controller";
		else if (n.type == "master_controller")   item.sublabel = "Master Controller";
		else                                   item.sublabel = n.type;
	} else if (n.type == "effect") {
		const bool is_gen = (n.effect_type == "colour_card" || n.effect_type == "gradient"
		                  || n.effect_type == "grid" || n.effect_type == "turbulent_noise");
		if (is_gen) {
			item.image_in_count = 0;
			item.has_image_out = true;
			item.sublabel = n.effect_type == "colour_card" ? "Colour-Card"
			              : n.effect_type == "gradient" ? "Gradient"
			              : n.effect_type == "grid" ? "Grid" : "Turbulent Noise";
		} else if (n.effect_type == "animated_matte") {
			item.image_in_count = 1;
			item.has_image_out = true;
			item.sublabel = "Animated Matte";
		} else if (n.effect_type == "cross_dissolve") {
			item.image_in_count = 2;
			item.has_image_out = true;
			item.sublabel = "Cross Dissolve";
		} else {
			if (n.effect_type == "motion_blur")
				item.has_transform_in = true;
			const bool no_matte = (n.effect_type == "visibility" || n.effect_type == "retime"
			                    || n.effect_type == "loop" || n.effect_type == "selection_lock"
			                    || n.effect_type == "port_filter");
			item.image_in_count = no_matte ? 1 : 2; // Universal Matte port (port 1) on effects
			item.has_image_out = true;
			item.sublabel = n.effect_type.empty() ? "Effect" : n.effect_type;
		}
	} else if (n.type == "art_layer") {
		item.image_in_count = 1;
		item.has_image_out = true;
		item.sublabel = n.art.empty() ? "Line Art" : n.art;
	} else if (n.type == "auto_patch") {
		item.image_in_count = 1;
		item.has_image_out = true;
		item.sublabel = "Auto-Patch";
	} else if (n.type == "display") {
		item.image_in_count = 1;
		item.has_image_out = false;
		item.width = 96.0;
		item.height = 20.0;
		item.sublabel = "Output";
	} else if (n.type == "write") {
		item.image_in_count = 1;
		item.has_image_out = true;
		item.width = 96.0;
		item.height = 20.0;
		item.sublabel = "Write";
	} else if (n.type == "multi_layer_write") {
		item.image_in_count = std::max(2, connected_img_in + 1);
		item.has_image_out = true;
		item.width = 128.0;
		item.height = 22.0;
		item.sublabel = "Multi-Layer Write";
	} else if (n.type == "scale_output") {
		item.image_in_count = 1;
		item.has_image_out = true;
		item.width = 116.0;
		item.height = 22.0;
		item.sublabel = "Scale-Output";
	} else if (n.type == "camera") {
		item.has_transform_in = true;
		item.has_transform_out = false;
		item.width = 104.0;
		item.height = 22.0;
		item.sublabel = "Camera";
	} else if (n.type == "waypoint") {
		item.has_transform_in = true;
		item.has_transform_out = true;
		item.image_in_count = 1;
		item.has_image_out = true;
		item.width = 24.0;
		item.height = 18.0;
		item.sublabel = "Waypoint";
	} else if (n.type == "note") {
		item.has_transform_in = false;
		item.has_transform_out = false;
		item.image_in_count = 0;
		item.has_image_out = false;
		item.width = 156.0;
		item.height = 62.0;
		auto it = n.params.find("text");
		item.sublabel = (it != n.params.end() && !it->second.empty()) ? it->second : _("Double-click to edit note");
	} else {
		item.has_transform_in = true;
		item.has_transform_out = true;
		item.image_in_count = 1;
		item.has_image_out = true;
	}
}

static bool node_accepts_transform_out(const LullabyGraphNode& n)
{
	return has_transform(n) || n.type == "group";
}

static bool node_accepts_transform_in(const LullabyGraphNode& n)
{
	return has_transform(n) || n.type == "apply_peg" || n.type == "apply_image_transformation"
	    || n.type == "camera" || n.type == "group"
	    || (n.type == "effect" && n.effect_type == "motion_blur");
}

static bool node_accepts_image_out(const LullabyGraphNode& n)
{
	if (is_t67_transform_node(n.type) && n.type != "quadmap")
		return false;
	return n.type != "peg" && n.type != "deformer" && n.type != "retime_transform" && n.type != "loop_transform" && n.type != "display" && n.type != "camera" && n.type != "note";
}

static bool node_accepts_image_in(const LullabyGraphNode& n)
{
	if (n.type == "effect" && (n.effect_type == "colour_card" || n.effect_type == "gradient"
	                        || n.effect_type == "grid" || n.effect_type == "turbulent_noise"))
		return false;
	return n.type == "composite" || n.type == "cutter" || n.type == "effect"
	    || n.type == "drawing" || n.type == "apply_peg" || n.type == "apply_image_transformation"
	    || n.type == "quadmap" || n.type == "art_layer"
	    || n.type == "auto_patch" || n.type == "display" || n.type == "write"
	    || n.type == "multi_layer_write" || n.type == "scale_output"
	    || n.type == "waypoint" || n.type == "group";
}

static bool node_accepts_z_out(const LullabyGraphNode& n)
{
	return n.type == "composite";
}

static bool node_accepts_z_in(const LullabyGraphNode& n)
{
	return n.type == "composite" || n.type == "drawing";
}

} // anonymous namespace

const NodeViewItem*
NodeViewScene::find_item(const String& id) const
{
	for (size_t i = 0; i < items.size(); ++i) {
		if (items[i].id == id)
			return &items[i];
	}
	return nullptr;
}

NodeViewModel::NodeViewModel()
{
}

NodeViewModel::NodeViewModel(etl::loose_handle<CanvasInterface> ci):
	canvas_interface_(ci)
{
	std::vector<Layer::Handle> layers = find_node_graph_layers();
	if (!layers.empty())
		set_active_layer(layers.front());
}

void
NodeViewModel::set_canvas_interface(etl::loose_handle<CanvasInterface> ci)
{
	canvas_interface_ = ci;
	active_layer_.reset();
	graph_.clear();
	current_group_.clear();

	std::vector<Layer::Handle> layers = find_node_graph_layers();
	if (!layers.empty())
		set_active_layer(layers.front());
}

std::vector<Layer::Handle>
NodeViewModel::find_node_graph_layers() const
{
	std::vector<Layer::Handle> layers;
	if (!canvas_interface_ || !canvas_interface_->get_canvas())
		return layers;
	collect_node_graph_layers(canvas_interface_->get_canvas(), layers);
	return layers;
}

void
NodeViewModel::set_active_layer(Layer::Handle layer)
{
	active_layer_ = layer;
	current_group_.clear();
	reload();
}

Layer::Handle
NodeViewModel::create_node_graph_layer(const String& description)
{
	if (!canvas_interface_ || !canvas_interface_->get_canvas())
		return Layer::Handle();

	Action::PassiveGrouper group(
		canvas_interface_->get_instance().get(),
		_("Create Node Graph") );

	Layer::Handle layer = canvas_interface_->add_layer_to(
		"lullaby_node_graph",
		canvas_interface_->get_canvas(),
		0 );
	if (!layer) {
		group.cancel();
		return Layer::Handle();
	}

	if (!description.empty()) {
		layer->set_description(description);
		canvas_interface_->signal_layer_new_description()(layer, description);
	}

	// Build clean starter graph: Composite -> Display
	LullabyNodeGraph starter;
	LullabyGraphNode comp;
	comp.id = "Composite";
	comp.type = "composite";
	comp.name = "Composite";
	comp.mode = "passthrough";
	comp.x = 0.0;
	comp.y = 0.0;
	starter.add_node(comp);

	LullabyGraphNode disp;
	disp.id = "Display";
	disp.type = "display";
	disp.name = "Display";
	disp.x = 0.0;
	disp.y = 110.0;
	starter.add_node(disp);

	LullabyGraphLink link;
	link.from = "Composite";
	link.from_port = 0;
	link.to = "Display";
	link.to_port = 0;
	link.kind = "image";
	starter.add_link(link);
	starter.output_node_id = "Display";

	canvas_interface_->change_value(ValueDesc(layer, "graph_xml"), ValueBase(starter.to_xml()));
	set_active_layer(layer);
	return layer;
}

Layer::Handle
NodeViewModel::convert_stack_to_node_graph(const String& description)
{
	if (!canvas_interface_ || !canvas_interface_->get_canvas())
		return Layer::Handle();

	Canvas::Handle canvas = canvas_interface_->get_canvas();
	std::vector<Layer::Handle> root_layers;
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		if (*it)
			root_layers.push_back(*it);
	}
	if (root_layers.empty())
		return create_node_graph_layer(description);

	// Already converted if single root layer is lullaby_node_graph
	if (root_layers.size() == 1 && root_layers[0]->get_name() == "lullaby_node_graph") {
		set_active_layer(root_layers[0]);
		return root_layers[0];
	}

	Action::PassiveGrouper group(
		canvas_interface_->get_instance().get(),
		_("Convert Stack to Node View") );

	// Check single-root-group unwrap (e.g. character rig wrapped in one top-level Group like Sita):
	// if it has children all using BLEND_COMPOSITE, expose all child limbs as individual Drawing nodes!
	Layer_PasteCanvas::Handle unwrap_grp;
	std::vector<Layer::Handle> layers_to_move = root_layers;
	bool preserve_root_as_peg = false;

	if (root_layers.size() == 1
	 && root_layers[0]->get_name() != "lullaby_node_graph"
	 && !etl::handle<Layer_Switch>::cast_dynamic(root_layers[0]))
	{
		Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(root_layers[0]);
		if (pc && pc->get_sub_canvas() && !pc->get_sub_canvas()->empty()
		 && pc->get_blend_method() == Color::BLEND_COMPOSITE
		 && std::fabs(pc->get_amount() - Real(1.0)) < 1e-5)
		{
			bool all_composite = true;
			std::vector<Layer::Handle> kids;
			Canvas::Handle sc = pc->get_sub_canvas();
			for (Canvas::const_iterator it = sc->begin(); it != sc->end(); ++it) {
				Layer::Handle ch = *it;
				if (!ch)
					continue;
				if (etl::handle<Layer_Composite> lc = etl::handle<Layer_Composite>::cast_dynamic(ch)) {
					if (lc->get_blend_method() != Color::BLEND_COMPOSITE)
						all_composite = false;
				}
				kids.push_back(ch);
			}
			if (all_composite && !kids.empty()) {
				unwrap_grp = pc;
				layers_to_move = kids;
				const Layer::DynamicParamList& dp = pc->dynamic_param_list();
				if (dp.count("transformation") || dp.count("origin") || dp.count("z_depth"))
					preserve_root_as_peg = true;
			}
		}
	}

	Layer::Handle glayer = canvas_interface_->add_layer_to("lullaby_node_graph", canvas, 0);
	if (!glayer) {
		group.cancel();
		return Layer::Handle();
	}

	const String gdesc = description.empty() ? String("Node Graph") : description;
	glayer->set_description(gdesc);
	canvas_interface_->signal_layer_new_description()(glayer, gdesc);
	canvas_interface_->change_value(ValueDesc(glayer, "blend_method"), ValueBase(int(Color::BLEND_COMPOSITE)));
	canvas_interface_->change_value(ValueDesc(glayer, "amount"), ValueBase(Real(1.0)));

	Canvas::Handle sub_canvas = Canvas::create_inline(canvas);
	if (!canvas_interface_->change_value(ValueDesc(glayer, "canvas"), ValueBase(sub_canvas))) {
		group.cancel();
		return Layer::Handle();
	}

	// Copy static root group transform onto the lullaby_node_graph Layer_PasteCanvas when unwrapping
	if (unwrap_grp && !preserve_root_as_peg) {
		canvas_interface_->change_value(ValueDesc(glayer, "origin"), unwrap_grp->get_param("origin"));
		canvas_interface_->change_value(ValueDesc(glayer, "transformation"), unwrap_grp->get_param("transformation"));
		canvas_interface_->change_value(ValueDesc(glayer, "z_depth"), unwrap_grp->get_param("z_depth"));
		canvas_interface_->change_value(ValueDesc(glayer, "time_dilation"), unwrap_grp->get_param("time_dilation"));
		canvas_interface_->change_value(ValueDesc(glayer, "time_offset"), unwrap_grp->get_param("time_offset"));
	}

	auto move_layer_to = [&](Layer::Handle lyr, Canvas::Handle dst_c, int idx) -> bool {
		Action::Handle act = Action::create("LayerMove");
		if (!act)
			return false;
		act->set_param("canvas", canvas);
		act->set_param("canvas_interface", canvas_interface_);
		act->set_param("layer", lyr);
		act->set_param("dest_canvas", dst_c);
		act->set_param("new_index", idx);
		return canvas_interface_->get_instance()->perform_action(act);
	};

	for (size_t i = 0; i < layers_to_move.size(); ++i) {
		if (!move_layer_to(layers_to_move[i], sub_canvas, static_cast<int>(i))) {
			group.cancel();
			return Layer::Handle();
		}
	}

	String root_peg_desc;
	if (unwrap_grp) {
		if (preserve_root_as_peg) {
			root_peg_desc = unwrap_grp->get_description().empty() ? String("RootPeg") : unwrap_grp->get_description();
			if (!move_layer_to(unwrap_grp, sub_canvas, static_cast<int>(layers_to_move.size()))) {
				group.cancel();
				return Layer::Handle();
			}
		} else {
			Action::Handle rm = Action::create("LayerRemove");
			if (rm) {
				rm->set_param("canvas", canvas);
				rm->set_param("canvas_interface", canvas_interface_);
				rm->set_param("layer", Layer::Handle(unwrap_grp));
				canvas_interface_->get_instance()->perform_action(rm);
			}
		}
	}

	// Ensure every moved layer has a unique description so Node View bindings are 100% unambiguous
	std::set<String> used_descs;
	if (!root_peg_desc.empty())
		used_descs.insert(root_peg_desc);

	std::vector<String> unique_descs(layers_to_move.size());
	for (size_t i = 0; i < layers_to_move.size(); ++i) {
		String base = layers_to_move[i]->get_description();
		if (base.empty())
			base = layers_to_move[i]->get_name();
		String cand = base;
		int suffix = 2;
		while (used_descs.count(cand))
			cand = base + "_" + std::to_string(suffix++);
		used_descs.insert(cand);
		unique_descs[i] = cand;
		if (layers_to_move[i]->get_description() != cand) {
			Action::Handle sd = Action::create("LayerSetDesc");
			if (sd) {
				sd->set_param("canvas", sub_canvas);
				sd->set_param("canvas_interface", canvas_interface_);
				sd->set_param("layer", layers_to_move[i]);
				sd->set_param("new_description", cand);
				canvas_interface_->get_instance()->perform_action(sd);
			} else {
				layers_to_move[i]->set_description(cand);
			}
		}
	}

	// Build LullabyNodeGraph preserving exact back-to-front Synfig painter order
	LullabyNodeGraph g;
	String cur_comp_id = g.make_unique_id("Composite");
	{
		LullabyGraphNode comp;
		comp.id = cur_comp_id;
		comp.type = "composite";
		comp.name = cur_comp_id;
		comp.mode = "passthrough";
		g.add_node(comp);
	}

	int cur_comp_inputs = 0;
	for (int i = static_cast<int>(layers_to_move.size()) - 1; i >= 0; --i) {
		Layer::Handle lyr = layers_to_move[static_cast<size_t>(i)];
		const String& desc = unique_descs[static_cast<size_t>(i)];
		const String lname = lyr->get_name();

		if (lname == "blur" && cur_comp_inputs > 0) {
			LullabyGraphNode blur_n;
			blur_n.id = g.make_unique_id(desc);
			blur_n.type = "effect";
			blur_n.name = desc;
			blur_n.effect_type = "blur";
			blur_n.enabled = lyr->active();
			const Vector sz = lyr->get_param("size").get(Vector());
			const Real rad = 0.5 * (std::fabs(sz[0]) + std::fabs(sz[1]));
			std::ostringstream oss;
			oss << rad;
			blur_n.params["radius"] = oss.str();
			g.add_node(blur_n);
			g.add_link({ cur_comp_id, 0, blur_n.id, 0, "image" });

			String next_comp = g.make_unique_id("Composite");
			LullabyGraphNode nc;
			nc.id = next_comp;
			nc.type = "composite";
			nc.name = next_comp;
			nc.mode = "passthrough";
			g.add_node(nc);
			g.add_link({ blur_n.id, 0, next_comp, -1, "image" });
			cur_comp_id = next_comp;
			cur_comp_inputs = 1;
		} else if (lname == "translate" && cur_comp_inputs > 0) {
			LullabyGraphNode peg_n;
			peg_n.id = g.make_unique_id(desc);
			peg_n.type = "peg";
			peg_n.name = desc;
			peg_n.layer = desc;
			peg_n.enabled = lyr->active();
			g.add_node(peg_n);

			LullabyGraphNode apply_n;
			apply_n.id = g.make_unique_id("ApplyPeg");
			apply_n.type = "apply_peg";
			apply_n.name = "Apply_" + desc;
			apply_n.enabled = lyr->active();
			g.add_node(apply_n);
			g.add_link({ peg_n.id, 0, apply_n.id, 0, "transform" });
			g.add_link({ cur_comp_id, 0, apply_n.id, 0, "image" });

			String next_comp = g.make_unique_id("Composite");
			LullabyGraphNode nc;
			nc.id = next_comp;
			nc.type = "composite";
			nc.name = next_comp;
			nc.mode = "passthrough";
			g.add_node(nc);
			g.add_link({ apply_n.id, 0, next_comp, -1, "image" });
			cur_comp_id = next_comp;
			cur_comp_inputs = 1;
		} else {
			LullabyGraphNode dn;
			dn.id = g.make_unique_id(desc);
			dn.type = "drawing";
			dn.name = desc;
			dn.layer = desc;
			dn.enabled = lyr->active();
			g.add_node(dn);
			g.add_link({ dn.id, 0, cur_comp_id, -1, "image" });
			++cur_comp_inputs;
		}
	}

	String final_src = cur_comp_id;
	if (preserve_root_as_peg && !root_peg_desc.empty()) {
		LullabyGraphNode rpeg;
		rpeg.id = g.make_unique_id(root_peg_desc);
		rpeg.type = "peg";
		rpeg.name = root_peg_desc;
		rpeg.layer = root_peg_desc;
		g.add_node(rpeg);

		LullabyGraphNode rapply;
		rapply.id = g.make_unique_id("RootApplyPeg");
		rapply.type = "apply_peg";
		rapply.name = "RootTransform";
		g.add_node(rapply);
		g.add_link({ rpeg.id, 0, rapply.id, 0, "transform" });
		g.add_link({ final_src, 0, rapply.id, 0, "image" });
		final_src = rapply.id;
	}

	LullabyGraphNode disp;
	disp.id = g.make_unique_id("Display");
	disp.type = "display";
	disp.name = "Display";
	g.add_node(disp);
	g.add_link({ final_src, 0, disp.id, 0, "image" });
	g.output_node_id = disp.id;

	g.auto_layout("", true);

	if (!canvas_interface_->change_value(ValueDesc(glayer, "graph_xml"), ValueBase(g.to_xml()))) {
		group.cancel();
		return Layer::Handle();
	}

	set_active_layer(glayer);
	return glayer;
}

bool
NodeViewModel::flatten_node_graph_to_stack()
{
	if (!canvas_interface_ || !active_layer_)
		return false;

	Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(active_layer_);
	if (!pc || !pc->get_sub_canvas())
		return false;

	Canvas::Handle parent_canvas = active_layer_->get_canvas();
	Canvas::Handle sub_canvas = pc->get_sub_canvas();
	if (!parent_canvas)
		return false;

	Action::PassiveGrouper group(
		canvas_interface_->get_instance().get(),
		_("Flatten Node View to Stack") );

	// A stack has no use for the parameters of the nodes, not even for the ones inside of a Peg
	for (const auto& entry : index_layers_of(active_layer_)) {
		const Layer::Handle& layer = entry.second;
		if (layer->get_name() != "lullaby_node_params" || layer->get_canvas() == sub_canvas)
			continue;
		Action::Handle action = Action::create("LayerRemove");
		action->set_param("canvas", layer->get_canvas());
		action->set_param("canvas_interface", canvas_interface_);
		action->set_param("layer", layer);
		canvas_interface_->get_instance()->perform_action(action);
	}

	// Determine front-to-back order using Composite port order if available, then append any remaining child layers
	std::vector<Layer::Handle> ordered;
	std::set<Layer::Handle> seen;
	std::map<String, Layer::Handle> by_desc;
	for (Canvas::const_iterator it = sub_canvas->begin(); it != sub_canvas->end(); ++it) {
		if (*it && !(*it)->get_description().empty())
			by_desc[(*it)->get_description()] = *it;
	}

	// Collect Composite inputs front-to-back (highest to_port first -> depth 0 in Synfig stack)
	for (size_t i = 0; i < graph_.nodes.size(); ++i) {
		if (graph_.nodes[i].type != "composite")
			continue;
		const std::vector<LullabyGraphLink> inc = graph_.incoming_links(graph_.nodes[i].id, "image");
		for (int k = static_cast<int>(inc.size()) - 1; k >= 0; --k) {
			const LullabyGraphNode* src_n = graph_.find_node(inc[static_cast<size_t>(k)].from);
			if (!src_n || src_n->layer.empty() || has_params(*src_n))
				continue;
			auto lit = by_desc.find(src_n->layer);
			if (lit != by_desc.end() && !seen.count(lit->second)) {
				seen.insert(lit->second);
				ordered.push_back(lit->second);
			}
		}
	}
	for (Canvas::const_iterator it = sub_canvas->begin(); it != sub_canvas->end(); ++it) {
		if (*it && !seen.count(*it) && (*it)->get_name() != "lullaby_node_params") {
			seen.insert(*it);
			ordered.push_back(*it);
		}
	}

	const int base_depth = active_layer_->get_depth();
	for (size_t i = 0; i < ordered.size(); ++i) {
		Action::Handle mv = Action::create("LayerMove");
		if (!mv) {
			group.cancel();
			return false;
		}
		mv->set_param("canvas", parent_canvas);
		mv->set_param("canvas_interface", canvas_interface_);
		mv->set_param("layer", ordered[i]);
		mv->set_param("dest_canvas", parent_canvas);
		mv->set_param("new_index", base_depth + static_cast<int>(i));
		if (!canvas_interface_->get_instance()->perform_action(mv)) {
			group.cancel();
			return false;
		}
	}

	Action::Handle rm = Action::create("LayerRemove");
	if (rm) {
		rm->set_param("canvas", parent_canvas);
		rm->set_param("canvas_interface", canvas_interface_);
		rm->set_param("layer", active_layer_);
		canvas_interface_->get_instance()->perform_action(rm);
	}

	active_layer_.reset();
	graph_.clear();
	current_group_.clear();
	return true;
}

bool
NodeViewModel::reload()
{
	graph_.clear();
	if (!active_layer_)
		return false;

	const ValueBase vb = active_layer_->get_param("graph_xml");
	if (vb.get_type() != type_string)
		return false;

	const String xml = vb.get(String());
	if (xml.empty())
		return true;

	LullabyNodeGraph parsed;
	if (!LullabyNodeGraph::parse_xml(xml, parsed))
		return false;

	graph_ = parsed;

	// If current_group_ no longer exists, step back to root
	if (!current_group_.empty()) {
		bool exists = false;
		for (size_t i = 0; i < graph_.nodes.size(); ++i) {
			if (is_inside_group(graph_.nodes[i].group, current_group_)) {
				exists = true;
				break;
			}
		}
		if (!exists)
			current_group_.clear();
	}
	return true;
}

bool
NodeViewModel::commit_graph(const LullabyNodeGraph& updated, const String& action_label)
{
	if (!canvas_interface_ || !active_layer_)
		return false;

	LullabyNodeGraph next = updated;
	next.update_ports(graph_);

	Action::PassiveGrouper group(
		canvas_interface_->get_instance().get(),
		action_label );

	const bool ok = canvas_interface_->change_value(
		ValueDesc(active_layer_, "graph_xml"),
		ValueBase(next.to_xml()) );
	if (ok)
		graph_ = next;
	else
		group.cancel();
	return ok;
}

void
NodeViewModel::set_current_group(const String& group_path)
{
	current_group_ = group_path;
}

bool
NodeViewModel::enter_group(const String& group_path)
{
	if (group_path.empty()) {
		current_group_.clear();
		return true;
	}
	for (size_t i = 0; i < graph_.nodes.size(); ++i) {
		if (is_inside_group(graph_.nodes[i].group, group_path)) {
			current_group_ = group_path;
			return true;
		}
	}
	return false;
}

bool
NodeViewModel::exit_group()
{
	if (current_group_.empty())
		return false;
	const size_t slash = current_group_.rfind('/');
	if (slash == String::npos)
		current_group_.clear();
	else
		current_group_ = current_group_.substr(0, slash);
	return true;
}

std::vector<String>
NodeViewModel::breadcrumbs() const
{
	std::vector<String> out;
	out.push_back(String()); // Root
	if (current_group_.empty())
		return out;

	size_t pos = 0;
	while (pos < current_group_.size()) {
		const size_t slash = current_group_.find('/', pos);
		if (slash == String::npos) {
			out.push_back(current_group_);
			break;
		}
		out.push_back(current_group_.substr(0, slash));
		pos = slash + 1;
	}
	return out;
}

NodeViewScene
NodeViewModel::build_scene() const
{
	NodeViewScene scene;
	scene.current_group = current_group_;

	// Count incoming image links per node for Composite sizing
	std::map<String, int> img_in_counts;
	for (size_t i = 0; i < graph_.links.size(); ++i) {
		if (graph_.links[i].kind == "image")
			img_in_counts[graph_.links[i].to] += 1;
	}

	// Track which real node ID maps to which visible item ID in `current_group_`
	std::map<String, String> node_to_visible;
	std::map<String, std::vector<const LullabyGraphNode*> > child_groups;

	Real min_y =  1e9;
	Real max_y = -1e9;
	Real sum_x = 0.0;
	int visible_count = 0;

	for (size_t i = 0; i < graph_.nodes.size(); ++i) {
		const LullabyGraphNode& n = graph_.nodes[i];
		if (!is_inside_group(n.group, current_group_))
			continue;

		const String child_g = immediate_child_group(n.group, current_group_);
		if (child_g.empty()) {
			NodeViewItem item;
			item.id = n.id;
			item.label = n.name.empty() ? n.id : n.name;
			item.type = n.type;
			item.x = n.x;
			item.y = n.y;
			item.enabled = n.enabled;
			item.color = n.color;
			item.is_output = (!graph_.output_node_id.empty() && graph_.output_node_id == n.id);
			const int inc = img_in_counts.count(n.id) ? img_in_counts[n.id] : 0;
			configure_port_capabilities(n, item, inc);
			scene.items.push_back(item);
			node_to_visible[n.id] = n.id;

			if (n.y < min_y) min_y = n.y;
			if (n.y > max_y) max_y = n.y;
			sum_x += n.x;
			++visible_count;
		} else {
			child_groups[child_g].push_back(&n);
			node_to_visible[n.id] = "__grp__:" + child_g;
		}
	}

	// Collect backdrops belonging to the current group, sorted largest-area-first so outer backdrops render behind inner ones.
	for (size_t i = 0; i < graph_.backdrops.size(); ++i) {
		const LullabyGraphBackdrop& b = graph_.backdrops[i];
		if (b.group != current_group_ || b.w <= 0.0 || b.h <= 0.0)
			continue;
		NodeViewBackdrop vbd;
		vbd.title = b.title;
		vbd.description = b.description;
		vbd.color = b.color;
		vbd.x = b.x;
		vbd.y = b.y;
		vbd.width = b.w;
		vbd.height = b.h;
		vbd.index = static_cast<int>(i);
		scene.backdrops.push_back(vbd);
	}
	std::stable_sort(scene.backdrops.begin(), scene.backdrops.end(),
		[](const NodeViewBackdrop& a, const NodeViewBackdrop& b) {
			return (a.width * a.height) > (b.width * b.height);
		});

	// Ports of the boxes and of the Multi-Port bars, and which one each link goes through.
	std::map< std::pair<String, size_t>, int> port_of_link;
	std::map<String, std::vector<LullabyGraphPort> > group_ports;
	auto add_ports = [&](const String& path, NodeViewItem& item, Real min_width) {
		if (!group_ports.count(path)) {
			group_ports[path] = graph_.ports_of_group(path);
			for (size_t k = 0; k < group_ports[path].size(); ++k)
				for (size_t i : group_ports[path][k].links)
					port_of_link[std::make_pair(path, i)] = static_cast<int>(k);
		}
		auto name_of = [&](const String& id) {
			const LullabyGraphNode* n = graph_.find_node(id);
			return n && !n->name.empty() ? n->name : id;
		};
		int count[] = { 0, 0 };
		for (size_t k = 0; k < group_ports[path].size(); ++k) {
			const LullabyGraphPort& p = group_ports[path][k];
			if (item.is_port_bar && p.is_output != (item.type == "multi_out"))
				continue;
			String inner, outer;
			for (const LullabyGraphPort::Anchor& a : p.anchors)
				inner += (inner.empty() ? "" : ", ") + name_of(a.node);
			for (size_t i : p.links) {
				const String other = name_of(p.is_output ? graph_.links[i].to : graph_.links[i].from);
				if (outer.find(other) == String::npos)
					outer += (outer.empty() ? "" : ", ") + other;
			}
			if (outer.empty())
				outer = "-";
			item.ports.push_back({ p.is_output, p.kind, p.name, p.is_output ? inner + " → " + outer : outer + " → " + inner, static_cast<int>(k) });
			++count[p.is_output];
		}
		item.width = std::max(min_width, 24.0 + 14.0*std::max(count[0], count[1]));
	};
	auto port_index = [&](const String& item_id, size_t link) {
		const String path = item_id.compare(0, 8, "__grp__:") == 0 ? item_id.substr(8) : current_group_;
		const auto found = port_of_link.find(std::make_pair(path, link));
		return found == port_of_link.end() ? 0 : found->second;
	};

	// Build collapsed child group boxes using explicit Harmony <group pos> if present, falling back to member centroid.
	for (auto it = child_groups.begin(); it != child_groups.end(); ++it) {
		const String& gpath = it->first;
		const std::vector<const LullabyGraphNode*>& members = it->second;
		Real gx = 0.0, gy = 0.0;
		NodeViewItem gitem;
		if (const LullabyGraphGroupPos* explicit_pos = graph_.find_group_pos(gpath)) {
			gx = explicit_pos->x;
			gy = explicit_pos->y;
			gitem.color = explicit_pos->color;
		} else {
			for (size_t k = 0; k < members.size(); ++k) {
				gx += members[k]->x;
				gy += members[k]->y;
			}
			if (!members.empty()) {
				gx /= static_cast<Real>(members.size());
				gy /= static_cast<Real>(members.size());
			}
		}

		gitem.id = "__grp__:" + gpath;
		gitem.label = group_leaf_name(gpath);
		gitem.type = "group";
		gitem.group_path = gpath;
		gitem.member_count = static_cast<int>(members.size());
		gitem.sublabel = std::to_string(gitem.member_count) + " nodes";
		gitem.x = gx;
		gitem.y = gy;
		gitem.height = 24.0;
		gitem.enabled = true;
		gitem.is_group_box = true;
		add_ports(gpath, gitem, 128.0);
		scene.items.push_back(gitem);

		if (gy < min_y) min_y = gy;
		if (gy > max_y) max_y = gy;
		sum_x += gx;
		++visible_count;
	}

	// When inside a group, synthesize Multi-Port-In (top) and Multi-Port-Out (bottom) clear of nodes and backdrops.
	const bool in_subgroup = !current_group_.empty();
	const Real center_x = (visible_count > 0) ? (sum_x / static_cast<Real>(visible_count)) : 0.0;
	for (size_t i = 0; i < scene.backdrops.size(); ++i) {
		if (scene.backdrops[i].y < min_y)
			min_y = scene.backdrops[i].y;
		if (scene.backdrops[i].y + scene.backdrops[i].height > max_y)
			max_y = scene.backdrops[i].y + scene.backdrops[i].height;
	}
	if (min_y > max_y) {
		min_y = 0.0;
		max_y = 0.0;
	}

	if (in_subgroup) {
		NodeViewItem min_bar;
		min_bar.id = "__multi_in__";
		min_bar.label = "Multi-Port-In";
		min_bar.type = "multi_in";
		min_bar.sublabel = group_leaf_name(current_group_);
		min_bar.x = center_x;
		min_bar.y = min_y - 68.0;
		min_bar.height = 22.0;
		min_bar.is_port_bar = true;
		add_ports(current_group_, min_bar, 176.0);
		scene.items.push_back(min_bar);

		NodeViewItem mout_bar;
		mout_bar.id = "__multi_out__";
		mout_bar.label = "Multi-Port-Out";
		mout_bar.type = "multi_out";
		mout_bar.sublabel = group_leaf_name(current_group_);
		mout_bar.x = center_x;
		mout_bar.y = max_y + 68.0;
		mout_bar.height = 22.0;
		mout_bar.is_port_bar = true;
		add_ports(current_group_, mout_bar, 176.0);
		scene.items.push_back(mout_bar);
	}

	// Project links into visible wires. Links of the same node through the same port are one wire.
	auto is_box = [](const String& id) { return id.compare(0, 8, "__grp__:") == 0; };
	std::map<String, size_t> wire_index;
	for (size_t i = 0; i < graph_.links.size(); ++i) {
		const LullabyGraphLink& l = graph_.links[i];
		const auto it_src = node_to_visible.find(l.from);
		const auto it_dst = node_to_visible.find(l.to);
		const bool src_in = (it_src != node_to_visible.end());
		const bool dst_in = (it_dst != node_to_visible.end());
		// Skip what is outside, or inside a single collapsed child group
		if ((!src_in && !dst_in) || ((!src_in || !dst_in) && !in_subgroup) || (src_in && dst_in && it_src->second == it_dst->second))
			continue;

		NodeViewWire w;
		w.src_item_id = src_in ? it_src->second : "__multi_in__";
		w.dst_item_id = dst_in ? it_dst->second : "__multi_out__";
		w.src_port = !src_in || is_box(w.src_item_id) ? port_index(w.src_item_id, i) : l.from_port;
		w.dst_port = !dst_in || is_box(w.dst_item_id) ? port_index(w.dst_item_id, i) : l.to_port;
		w.kind = l.kind.empty() ? "image" : l.kind;
		w.orig_link = l;
		w.crosses_group_boundary = !src_in || !dst_in || is_box(w.src_item_id) || is_box(w.dst_item_id);
		const String key = l.from + "\n" + w.kind + "\n" + w.src_item_id + "\n" + std::to_string(w.src_port)
		                 + "\n" + w.dst_item_id + "\n" + std::to_string(w.dst_port);
		const auto added = wire_index.insert(std::make_pair(key, scene.wires.size()));
		if (added.second) {
			const auto bends = l.bends.find(current_group_);
			if (bends != l.bends.end())
				w.bends = parse_points(bends->second);
			scene.wires.push_back(w);
		}
		scene.wires[added.first->second].links.push_back(l);
	}

	// Ports of this group without a wire outside
	if (in_subgroup)
		for (size_t k = 0; k < group_ports[current_group_].size(); ++k) {
			const LullabyGraphPort& p = group_ports[current_group_][k];
			if (!p.links.empty())
				continue;
			std::set< std::pair<String, int> > done;
			for (const LullabyGraphPort::Anchor& a : p.anchors) {
				const String item = node_to_visible[a.node];
				int port = a.port;
				if (is_box(item)) {
					const std::vector<LullabyGraphPort>& inner = group_ports[item.substr(8)];
					for (size_t n = 0; n < inner.size(); ++n)
						if (inner[n].is_output == p.is_output && inner[n].kind == p.kind && inner[n].has_anchor(a.node)) {
							port = static_cast<int>(n);
							break;
						}
				}
				if (!done.insert(std::make_pair(item, port)).second)
					continue;
				NodeViewWire w;
				w.src_item_id = p.is_output ? item : "__multi_in__";
				w.src_port = p.is_output ? port : static_cast<int>(k);
				w.dst_item_id = p.is_output ? "__multi_out__" : item;
				w.dst_port = p.is_output ? static_cast<int>(k) : port;
				w.kind = p.kind;
				w.crosses_group_boundary = true;
				scene.wires.push_back(w);
			}
		}

	return scene;
}

std::vector<NodeCatalogEntry>
NodeViewModel::node_catalog()
{
	std::vector<NodeCatalogEntry> cat;
	// Move / Transformation
	cat.push_back({ "peg",                        "", _("Peg"),                        _("Move"), "Peg",                  _("Transform hierarchy parent for position, rotation, scale and skew") });
	cat.push_back({ "offset",                     "", _("Offset"),                     _("Move"), "Offset",               _("Dedicated local offset transform for deformer roots and rig branches") });
	cat.push_back({ "apply_peg",                  "", _("Apply-Peg-Transformation"),   _("Move"), "ApplyPeg",             _("Apply a Peg transformation directly to an image stream") });
	cat.push_back({ "apply_image_transformation", "", _("Apply-Image-Transformation"), _("Move"), "ApplyImageTransform",  _("Apply an upstream transform to an image stream without clipping") });
	cat.push_back({ "quadmap",                    "", _("Quadmap"),                    _("Move"), "Quadmap",              _("4-corner animatable perspective warp and transform node") });
	cat.push_back({ "quake",                      "", _("Quake (Camera Quake)"),       _("Move"), "Quake",                _("Procedural camera or peg quake with Hold Time, Interpolate, X/Y/Z and Rotation amplitude") });
	cat.push_back({ "shake",                      "", _("Shake"),                      _("Move"), "Shake",                _("Multi-octave noise shake with Frequency, Octaves, Steps, per-axis position/rotation amplitude and Pivot") });
	cat.push_back({ "constraint_1pt",             "", _("1-Point Constraint"),         _("Move"), "OnePointConstraint",   _("Follow a driver Peg with animatable Active Weight and channel filters") });
	cat.push_back({ "constraint_2pt",             "", _("2-Point Constraint"),         _("Move"), "TwoPointConstraint",   _("Position and aim between two driver Pegs with animatable Weight") });
	cat.push_back({ "constraint_multi",           "", _("Multi-Point Constraint"),     _("Move"), "MultiPointConstraint", _("Weighted average position, rotation and scale across multiple driver Pegs") });
	cat.push_back({ "static_transform",           "", _("Static Transformation"),      _("Move"), "StaticTransform",      _("Bake or apply a fixed non-animated transformation in the rig") });
	cat.push_back({ "transform_limit",            "", _("Transformation Limit"),       _("Move"), "TransformLimit",       _("Clamp position, rotation or scale and optionally ignore parent scale/rotation/skew") });
	cat.push_back({ "transform_switch",           "", _("Transformation Switch"),      _("Move"), "TransformSwitch",      _("Switch dynamically between multiple incoming transform parents by Active Input Port") });
	cat.push_back({ "transform_gate",             "", _("Transformation Gate"),        _("Move"), "TransformGate",        _("Fade or selectively gate translate, rotate, scale and skew from upstream parent") });
	cat.push_back({ "dynamic_spring",             "", _("Dynamic Spring"),             _("Move"), "DynamicSpring",        _("Order-independent deterministic damped spring physics for hair, ears and tails") });
	cat.push_back({ "camera",                     "", _("Camera"),                     _("Move"), "Camera",               _("Scene camera node driven by a Peg, Quake or Shake") });
	// Deformation (T6.8 Complete Deformers)
	cat.push_back({ "deformer",           "curve",       _("Curve Deformer"),          _("Deformation"), "CurveDeformer",    _("Bézier curve deformer with Region of Influence and Quality controls") });
	cat.push_back({ "deformer",           "envelope",    _("Envelope Deformer"),       _("Deformation"), "EnvelopeDeformer", _("Closed Bézier cage deformer (Mean Value Coordinates) with sharp vector lines") });
	cat.push_back({ "deformer",           "free_form",   _("Free Form Deformer"),      _("Deformation"), "FreeFormDeformer", _("Free-form point/pin deformer (Moving Least Squares)") });
	cat.push_back({ "deformer",           "shape_aware", _("Shape Aware Deformer"),    _("Deformation"), "ShapeAwareDeformer", _("Unified Shape-Aware deformer combining bones, pins and region of influence") });
	cat.push_back({ "bone_deformer",      "",            _("Bone Deformer"),           _("Deformation"), "Bone",             _("Articulated bone deformer with Rest/Deform offset, radius, angle, bias, length and ROI") });
	cat.push_back({ "bone_deformer",      "game_bone",   _("Game Bone Deformer"),      _("Deformation"), "GameBone",         _("Rigid game-ready bone deformer with per-joint radius") });
	cat.push_back({ "weighted_deform",    "",            _("Weighted Deform"),         _("Deformation"), "WeightedDeform",   _("Blend multiple deformer chains smoothly by proximity and Region of Influence") });
	cat.push_back({ "deformation_switch", "",            _("Deformation Switch"),      _("Deformation"), "DeformationSwitch",_("Switch between multiple deformation chains per pose") });
	cat.push_back({ "kinematic_output",   "",            _("Kinematic Output"),        _("Deformation"), "KinematicOutput",  _("Follow position, rotation and scale at any normalized point t along a deformer") });
	cat.push_back({ "kinematic_output",   "point",       _("Point Kinematic Output"),  _("Deformation"), "PointKinematic",   _("Follow any free rest-space point through single or chained deformers") });
	cat.push_back({ "glue",               "",            _("Glue"),                    _("Deformation"), "Glue",             _("Control articulation joint style (Curve, Line, Corner) and tension between deformers") });
	// IK & Skeleton (T8.15)
	cat.push_back({ "skeleton_controller","",            _("Skeleton Controller"),     _("Deformation"), "SkeletonController", _("Bind skeleton bones to multiple rig nodes in batch with Rest-Pose and IK constraints") });
	cat.push_back({ "skeleton_bone",      "",            _("Skeleton Bone"),           _("Deformation"), "SkeletonBone",     _("Rig bone with Angle, Length, Local Skew, Scale, Rest-Pose, Chain to Parent, Min/Max Angle and IK Nail") });
	cat.push_back({ "ik_nail",            "",            _("IK Nail"),                 _("Deformation"), "IKNail",           _("Lock any bone, peg or rig piece at a world-space pin position") });
	// Master Controllers (T6.9)
	cat.push_back({ "master_controller",  "slider",      _("Master Controller (Slider)"),   _("Deformation"), "MC_Slider",     _("1D Slider Master Controller with additive pose interpolation, Invert and Horizontal options") });
	cat.push_back({ "master_controller",  "point2d",     _("Master Controller (2D Point)"), _("Deformation"), "MC_Point2D",    _("2D Point / Multi-Point Blend joystick controller inside the rig") });
	cat.push_back({ "master_controller",  "grid",        _("Master Controller (Grid 2D)"),  _("Deformation"), "MC_Grid2D",     _("N×M bilinear Grid 2D Interpolator controller with presets, center and cell size") });
	cat.push_back({ "master_controller",  "checkbox",    _("Master Controller (Checkbox)"), _("Deformation"), "MC_Checkbox",   _("Checkbox Function Wizard controller toggling rig attributes") });
	cat.push_back({ "master_controller",  "line2d",      _("Master Controller (2D Line)"),  _("Deformation"), "MC_Line2D",     _("2D Line Display controller inside the rig") });
	// Output (T6.10)
	cat.push_back({ "display",            "",            _("Display"),                    _("Output"),      "Display",       _("Scene display output node (switchable via Global Display toolbar)") });
	cat.push_back({ "write",              "",            _("Write"),                      _("Output"),      "Write",         _("Render an image sequence pass from this branch") });
	cat.push_back({ "multi_layer_write",  "",            _("Multi-Layer Write"),          _("Output"),      "MultiLayerWrite", _("Render multiple connected passes separately in one command") });
	cat.push_back({ "scale_output",       "",            _("Scale-Output"),               _("Output"),      "ScaleOutput",   _("Scale output resolution by preset (HDTV 1080p, 720p, 4K, 2K, NTSC, PAL) or custom size") });
	// Drawings / Generator
	cat.push_back({ "drawing",   "",                _("Read / Drawing"),          _("Generator"),   "Drawing",        _("Drawing layer with 4 art layers and substitutions") });
	cat.push_back({ "effect",    "colour_card",     _("Colour-Card"),             _("Generator"),   "ColourCard",     _("Solid background colour generator card") });
	cat.push_back({ "effect",    "gradient",        _("Gradient"),                _("Generator"),   "Gradient",       _("Linear or radial two-colour gradient generator") });
	cat.push_back({ "effect",    "grid",            _("Grid"),                    _("Generator"),   "Grid",           _("Renderable procedural grid generator") });
	cat.push_back({ "effect",    "turbulent_noise", _("Turbulent Noise"),         _("Generator"),   "TurbulentNoise", _("Procedural 2D noise texture generator (Perlin, Simplex, Sinusoidal, Sub Scaling, Rocky, Small Bumps)") });
	// Combine / Compositing
	cat.push_back({ "composite", "",                _("Composite"),               _("Combine"),     "Composite",      _("Combine multiple image streams in Pass-Through, Bitmap, or Seamless Bitmap mode") });
	cat.push_back({ "effect",    "blending",        _("Blending"),                _("Combine"),     "Blending",       _("Blend incoming artwork using Multiply, Screen, Overlay, Soft Light, HSL, Erase, Invert, or Replace") });
	cat.push_back({ "effect",    "port_filter",     _("Port Filter"),             _("Combine"),     "PortFilter",     _("Keep or exclude upstream drawings by matching layer name") });
	cat.push_back({ "effect",    "cross_dissolve",  _("Cross Dissolve"),          _("Combine"),     "CrossDissolve",  _("Cross dissolve or fade between two image streams (or dip to colour)") });
	cat.push_back({ "cutter",    "",                _("Cutter / Mask"),           _("Matte"),       "Cutter",         _("Cut or mask an image using a matte input") });
	cat.push_back({ "effect",    "animated_matte",  _("Animated Matte"),          _("Matte"),       "AnimatedMatte",  _("Animated polygonal matte with inner/outer feathered contour gradient") });
	cat.push_back({ "effect",    "matte_blur",      _("Matte Blur"),              _("Matte"),       "MatteBlur",      _("Soften a matte or alpha silhouette with Gaussian blur") });
	cat.push_back({ "effect",    "matte_resize",    _("Matte Resize"),            _("Matte"),       "MatteResize",    _("Expand (positive) or shrink (negative) a matte silhouette") });
	cat.push_back({ "art_layer", "",                _("Art Layer Selector"),      _("Filter"),      "LineArt",        _("Extract Overlay, Line Art, Colour Art or Underlay from a Drawing") });
	cat.push_back({ "auto_patch","",                _("Auto-Patch"),              _("Filter"),      "AutoPatch",      _("Seamless joint patch hiding seam lines between connected limbs") });
	// Filter / Blur / Distortion / Motion
	cat.push_back({ "effect",    "blur",            _("Blur (Gaussian)"),         _("Filter"),      "Blur",           _("Gaussian blur with independent horizontal and vertical blurriness and optional matte") });
	cat.push_back({ "effect",    "blur_box",        _("Blur-Box"),                _("Filter"),      "BlurBox",        _("Fast box blur with horizontal and vertical blurriness") });
	cat.push_back({ "effect",    "blur_directional",_("Blur-Directional"),        _("Filter"),      "BlurDirectional",_("Directional blur with angle presets and falloff") });
	cat.push_back({ "effect",    "radial_zoom_blur",_("Blur-Radial-Zoom"),        _("Filter"),      "RadialZoomBlur", _("Radial zoom blur around an animatable focal point") });
	cat.push_back({ "effect",    "bloom",           _("Bloom"),                   _("Filter"),      "Bloom",          _("Luminance-threshold luminous bloom with gamma and greyscale output") });
	cat.push_back({ "effect",    "glow",            _("Glow"),                    _("Filter"),      "Glow",           _("Additive luminous glow with source or custom colour") });
	cat.push_back({ "effect",    "turbulence",      _("Turbulence"),              _("Filter"),      "Turbulence",     _("Procedural noise distortion (Perlin, Simplex, Sinusoidal, Sub Scaling, Rocky, Small Bumps)") });
	cat.push_back({ "effect",    "grain",           _("Grain"),                   _("Filter"),      "Grain",          _("Film grain with Noise, Smooth, Seed, and Random at Each Frame") });
	cat.push_back({ "effect",    "motion_blur",     _("Motion Blur"),             _("Filter"),      "MotionBlur",     _("Temporal motion blur with Duration, Samples per Frame, Fall-off Rate, and Preroll") });
	cat.push_back({ "effect",    "motion_blur_legacy", _("Motion-Blur-Legacy"),   _("Filter"),      "MotionBlurLegacy", _("Legacy trail motion blur with Frames in Trail, Samples, Fall-off, and Mirror Edges") });
	cat.push_back({ "effect",    "transparency",    _("Transparency"),            _("Filter"),      "Transparency",   _("Fade or animate opacity of an image stream with optional matte") });
	cat.push_back({ "effect",    "visibility",      _("Visibility"),              _("Filter"),      "Visibility",     _("Toggle OpenGL preview and Soft Render visibility independently") });
	// Color Adjustment & Grading
	cat.push_back({ "effect",    "colour_override", _("Colour-Override"),         _("Color"),       "ColourOverride", _("Override palette or individual colours (New RGBA, RGB Only, Alpha Only, Render Selected, Not Visible)") });
	cat.push_back({ "effect",    "colour_fade",     _("Colour Fade"),             _("Color"),       "ColourFade",     _("Animated fade between original colours and palette or individual colour overrides") });
	cat.push_back({ "effect",    "colour_scale",    _("Colour-Scale"),            _("Color"),       "ColourScale",    _("Per-channel Red, Green, Blue, and Alpha scale and offset multipliers") });
	cat.push_back({ "effect",    "colour_curves",   _("Colour-Curves"),           _("Color"),       "ColourCurves",   _("Tone curve and RGB channel response adjustment") });
	cat.push_back({ "effect",    "colour_levels",   _("Colour-Levels"),           _("Color"),       "ColourLevels",   _("Input/output black, white, and midtone levels adjustment") });
	cat.push_back({ "effect",    "brightness_contrast", _("Brightness-Contrast"), _("Color"),       "BrightnessContrast", _("Adjust image brightness and contrast") });
	cat.push_back({ "effect",    "contrast",        _("Contrast"),                _("Color"),       "Contrast",       _("Adjust image contrast around a mid-point") });
	cat.push_back({ "effect",    "gamma",           _("Gamma"),                   _("Color"),       "Gamma",          _("RGB, Red, Green, Blue, and Alpha gamma correction") });
	cat.push_back({ "effect",    "greyscale",       _("Greyscale"),               _("Color"),       "Greyscale",      _("Desaturate image to Rec.709 luminance greyscale") });
	cat.push_back({ "effect",    "hue_saturation",  _("Hue-Saturation"),          _("Color"),       "HueSaturation",  _("Adjust Hue, Saturation, Lightness, or Colorize") });
	// Shading & Volume Light
	cat.push_back({ "effect",    "drop_shadow",     _("Drop Shadow"),             _("Shading"),     "DropShadow",     _("Offset blurred shadow with optional Multiplicative mode and Use Source Colour") });
	cat.push_back({ "effect",    "tone",            _("Tone"),                    _("Shading"),     "Tone",           _("Shading with Radial/Directional blur, Directional Falloff, Multiplicative, and Use Matte Colour") });
	cat.push_back({ "effect",    "highlight",       _("Highlight"),               _("Shading"),     "Highlight",      _("Additive highlight with Radial/Directional blur, Invert Matte, and Use Matte Colour") });
	cat.push_back({ "effect",    "light_shading",   _("Light Shading"),           _("Shading"),     "LightShading",   _("2D volume bevel light shading from drawing silhouette") });
	// Misc / Rigging
	cat.push_back({ "effect",    "selection_lock",  _("Selection Lock"),          _("Misc"),        "SelectionLock", _("Prevent stage clicks from selecting drawings behind this node") });
	cat.push_back({ "waypoint",  "",                _("Waypoint"),                _("Misc"),        "Waypoint",   _("Cable junction point to split or route a wire into multiple branches") });
	cat.push_back({ "note",      "",                _("Note"),                    _("Misc"),        "Note",       _("Free-form text note inside the Node View") });
	// Timing
	cat.push_back({ "effect",    "retime",          _("Retime"),                  _("Timing"),      "Retime",     _("Remap frame timing of an incoming image stream") });
	cat.push_back({ "retime_transform", "",         _("Retime-Transformation"),   _("Timing"),      "RetimeTransformation", _("Remap frame timing of upstream Pegs and deformers") });
	cat.push_back({ "effect",    "loop",            _("Loop"),                    _("Timing"),      "Loop",       _("Repeat or ping-pong an image range continuously") });
	cat.push_back({ "loop_transform", "",           _("Loop-Transformation"),     _("Timing"),      "LoopTransformation", _("Repeat, ping-pong, or accumulate offset on upstream transforms") });
	// Output
	cat.push_back({ "display",   "",                _("Display"),                 _("Output"),      "Display",    _("Stage preview output node") });
	cat.push_back({ "write",     "",                _("Write"),                   _("Output"),      "Write",      _("Render output node for exporting frames or movies") });
	return cat;
}

bool
NodeViewModel::can_connect(const String& from_id, const String& to_id, const String& kind) const
{
	if (from_id.empty() || to_id.empty() || from_id == to_id)
		return false;
	const LullabyGraphNode* src = graph_.find_node(from_id);
	const LullabyGraphNode* dst = graph_.find_node(to_id);
	if (!src || !dst)
		return false;

	if (kind == "transform") {
		if (!node_accepts_transform_out(*src) || !node_accepts_transform_in(*dst))
			return false;
	} else if (kind == "z") {
		if (!node_accepts_z_out(*src) || !node_accepts_z_in(*dst))
			return false;
	} else {
		if (!node_accepts_image_out(*src) || !node_accepts_image_in(*dst))
			return false;
	}

	// Test cycle rejection on a temporary copy
	LullabyNodeGraph probe = graph_;
	LullabyGraphLink link;
	link.from = from_id;
	link.from_port = 0;
	link.to = to_id;
	link.to_port = (dst->type == "composite") ? -1 : 0;
	link.kind = kind.empty() ? "image" : kind;
	return probe.add_link(link);
}

Canvas::Handle
NodeViewModel::get_layers_canvas()
{
	Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(active_layer_);
	if (!pc || !canvas_interface_)
		return Canvas::Handle();
	if (!pc->get_sub_canvas())
		canvas_interface_->change_value(
			ValueDesc(active_layer_, "canvas"),
			ValueBase(Canvas::create_inline(active_layer_->get_canvas())) );
	return pc->get_sub_canvas();
}

Layer::Handle
NodeViewModel::create_node_layer(const String& type, const String& description)
{
	Canvas::Handle canvas = get_layers_canvas();
	if (!canvas)
		return Layer::Handle();

	Layer::Handle layer = canvas_interface_->layer_create(type == "drawing" ? "switch" : "group", canvas);
	if (!layer)
		return Layer::Handle();
	layer->set_description(description);

	if (type == "drawing") {
		Canvas::Handle exposures = Layer_PasteCanvas::Handle::cast_dynamic(layer)->get_sub_canvas();
		Layer::Handle exposure = canvas_interface_->layer_create("group", exposures);
		exposure->set_description("1");
		ArtLayers::fill_exposure(exposure);
		exposures->push_back(exposure);
		layer->set_param("layer_name", ValueBase(String("1")));
	}

	return canvas_interface_->layer_add_action(layer) ? layer : Layer::Handle();
}

Layer::Handle
NodeViewModel::create_params_layer(const LullabyGraphNode& node)
{
	Canvas::Handle canvas = get_layers_canvas();
	Layer::Handle layer = canvas ? canvas_interface_->layer_create("lullaby_node_params", canvas) : Layer::Handle();
	if (!layer)
		return Layer::Handle();

	const String effect = node.type == "effect" ? node.effect_type : node.type;
	const bool glow = effect == "glow", highlight = effect == "highlight", shade = effect == "tone" || highlight;
	auto real = [&](const String& key, Real fallback) {
		std::map<String, String>::const_iterator it = node.params.find(key);
		return it == node.params.end() || it->second.empty() ? fallback : Real(std::atof(it->second.c_str()));
	};
	auto flag = [&](const String& key) {
		std::map<String, String>::const_iterator it = node.params.find(key);
		return it != node.params.end() && (it->second == "1" || it->second == "true" || it->second == "TRUE" || it->second == "yes");
	};
	// The same values that the Node Graph layer uses when a node does not set them.
	const bool own_opacity = node.opacity < 0.999 || (!shade && effect != "drop_shadow" && effect != "shadow");
	layer->set_description(node.layer);
	layer->set_param("effect", ValueBase(effect));
	layer->set_param("inverted", ValueBase(node.inverted));
	layer->set_param("radius", ValueBase(real("radius", glow ? 0.25 : effect == "blur" || shade ? 0.05 : 0.18)));
	layer->set_param("intensity", ValueBase(real("intensity", 0.8)));
	layer->set_param("opacity", ValueBase(own_opacity && !node.params.count("opacity")
		? node.opacity : real("opacity", effect == "tone" ? 0.45 : 0.55)));
	layer->set_param("displacement", ValueBase(Vector(
		real("offset_x", effect == "tone" ? -0.16 : highlight ? 0.16 : 0.15),
		real("offset_y", effect == "tone" ? 0.16 : highlight ? -0.16 : -0.15) )));
	layer->set_param("tolerance", ValueBase(real("tolerance", 0.08)));
	layer->set_param("glow_only", ValueBase(flag("glow_only")));
	layer->set_param("shadow_only", ValueBase(flag("shadow_only")));

	// A hex color or the name of a palette color, which stays linked.
	Color color = effect == "tone" ? Color(0.10f, 0.14f, 0.25f, 1.0f) : highlight ? Color(1.0f, 0.97f, 0.85f, 1.0f) : Color::black();
	std::map<String, String>::const_iterator it = node.params.find("color");
	String token = it == node.params.end() ? String() : it->second;
	const String hex = !token.empty() && token[0] == '#' ? token.substr(1) : token;
	ValueNode::Handle palette;
	if ((hex.size() == 6 || hex.size() == 8) && hex.find_first_not_of("0123456789abcdefABCDEF") == String::npos) {
		auto byte = [&](size_t i) { return std::strtoul(hex.substr(i, 2).c_str(), nullptr, 16)/255.0f; };
		color = Color(byte(0), byte(2), byte(4), hex.size() == 8 ? byte(6) : 1.0f);
	} else if (!token.empty() && token != "source") {
		try {
			palette = active_layer_->get_canvas()->get_root()->find_value_node(token, false);
		} catch (...) {
			// The name is not exported in this scene.
		}
		if (palette && palette->get_type() != type_color)
			palette.reset();
	}
	layer->set_param("use_source_color", ValueBase(glow && (token.empty() || token == "source")));
	layer->disconnect_dynamic_param("color");
	layer->set_param("color", ValueBase(color));
	if (palette)
		layer->connect_dynamic_param("color", ValueNode::LooseHandle(palette));
	if (effect == "retime" || effect == "retime_transform") {
		// Every frame in its place, ready to be changed
		ValueNode_Animated::Handle curve = ValueNode_Animated::create(type_time);
		const RendDesc& desc = canvas_interface_->get_canvas()->rend_desc();
		for (const Time& time : std::set<Time> { desc.get_time_start(), desc.get_time_end() }) {
			ValueNode_Animated::WaypointList::iterator waypoint = curve->new_waypoint(time, ValueBase(time));
			waypoint->set_before(INTERPOLATION_LINEAR);
			waypoint->set_after(INTERPOLATION_LINEAR);
		}
		layer->connect_dynamic_param("source_time", ValueNode::LooseHandle(curve));
	}
	if (effect == "loop" || effect == "loop_transform") {
		const RendDesc& desc = canvas_interface_->get_canvas()->rend_desc();
		layer->set_param("loop_start", ValueBase(desc.get_time_start()));
		layer->set_param("loop_end", ValueBase(desc.get_time_end()));
		layer->set_param("loop_type", ValueBase(int(0)));
	}
	if (effect == "blending") {
		auto bit = node.params.find("blend_mode");
		const int bmode = (bit != node.params.end() && !bit->second.empty()) ? std::atoi(bit->second.c_str()) : 1;
		layer->set_param("blend_mode", ValueBase(bmode));
	}
	if (effect == "visibility") {
		layer->set_param("display_in_ogl", ValueBase(node.params.count("display_in_ogl") ? flag("display_in_ogl") : true));
		layer->set_param("softrender", ValueBase(node.params.count("softrender") ? flag("softrender") : (node.opacity > Real(1e-6))));
	}
	if (effect == "drop_shadow" || effect == "shadow" || effect == "tone") {
		layer->set_param("multiplicative", ValueBase(flag("multiplicative")));
	}
	if (effect == "port_filter") {
		auto pit = node.params.find("filter_pattern");
		if (pit != node.params.end())
			layer->set_param("filter_pattern", ValueBase(pit->second));
	}
	if (node.params.count("matte_layer"))
		layer->set_param("matte_layer", ValueBase(node.params.at("matte_layer")));
	// T6.6 defaults synchronized from node.params into Layer_LullabyNodeParams
	auto set_real_if = [&](const String& key, Real def_val) {
		layer->set_param(key, ValueBase(real(key, def_val)));
	};
	auto set_int_if = [&](const String& key, int def_val) {
		std::map<String, String>::const_iterator iit = node.params.find(key);
		const int v = (iit != node.params.end() && !iit->second.empty()) ? std::atoi(iit->second.c_str()) : def_val;
		layer->set_param(key, ValueBase(v));
	};
	if (effect == "blur" || effect == "blur_gaussian" || effect == "blur_box") {
		if (node.params.count("radius_y"))
			set_real_if("radius_y", -1.0);
	} else if (effect == "blur_directional") {
		set_real_if("radius", 0.15);
		set_int_if("blur_direction", 0);
		set_real_if("blur_angle", 0.0);
		set_real_if("falloff", 0.5);
	} else if (effect == "turbulence" || effect == "turbulent_noise") {
		set_int_if("noise_type", 0);
		set_real_if("amount", 0.12);
		set_real_if("frequency", effect == "turbulent_noise" ? 2.5 : 2.0);
		set_int_if("seed", 1);
		set_real_if("evolution", 0.0);
		set_int_if("complexity", effect == "turbulent_noise" ? 4 : 3);
		set_real_if("gain", 0.5);
		set_real_if("sub_scaling", 2.0);
		layer->set_param("random_per_frame", ValueBase(flag("random_per_frame")));
	} else if (effect == "bloom") {
		set_real_if("radius", 0.25);
		set_real_if("intensity", 0.85);
		set_real_if("threshold", 0.6);
		set_real_if("gamma_rgb", 1.0);
		layer->set_param("greyscale_output", ValueBase(flag("greyscale_output")));
	} else if (effect == "colour_override" || effect == "color_override" || effect == "colour_fade" || effect == "color_fade") {
		set_int_if("override_mode", 0);
		set_real_if("fade", 1.0);
	} else if (effect == "colour_scale" || effect == "color_scale") {
		set_real_if("scale_r", 1.0); set_real_if("scale_g", 1.0); set_real_if("scale_b", 1.0); set_real_if("scale_a", 1.0);
		set_real_if("offset_r", 0.0); set_real_if("offset_g", 0.0); set_real_if("offset_b", 0.0); set_real_if("offset_a", 0.0);
	} else if (effect == "contrast" || effect == "brightness_contrast") {
		set_real_if("brightness", 0.0);
		set_real_if("contrast", 0.0);
		set_real_if("mid_point", 0.5);
	} else if (effect == "gamma") {
		set_real_if("gamma_rgb", 1.0); set_real_if("gamma_r", 1.0); set_real_if("gamma_g", 1.0); set_real_if("gamma_b", 1.0); set_real_if("gamma_a", 1.0);
	} else if (effect == "greyscale" || effect == "grayscale") {
		set_real_if("amount", 1.0);
	} else if (effect == "hue_saturation") {
		set_real_if("hue", 0.0); set_real_if("saturation", 0.0); set_real_if("lightness", 0.0);
		layer->set_param("colorize", ValueBase(flag("colorize")));
	} else if (effect == "colour_curves" || effect == "color_curves" || effect == "colour_levels" || effect == "color_levels") {
		set_real_if("in_black", 0.0); set_real_if("in_white", 1.0); set_real_if("mid_point", 0.5);
		set_real_if("out_black", 0.0); set_real_if("out_white", 1.0);
		set_real_if("gamma_r", 1.0); set_real_if("gamma_g", 1.0); set_real_if("gamma_b", 1.0);
	} else if (effect == "grain") {
		set_real_if("amount", 0.15); set_real_if("smooth", 0.0); set_int_if("seed", 1);
		layer->set_param("random_per_frame", ValueBase(flag("random_per_frame")));
	} else if (effect == "motion_blur_legacy") {
		set_real_if("trail_frames", 3.0); set_int_if("samples", 5); set_real_if("falloff", 0.5);
		layer->set_param("mirror_edges", ValueBase(flag("mirror_edges")));
	} else if (effect == "motion_blur") {
		set_real_if("duration", 1.0); set_int_if("samples", 5); set_real_if("falloff", 0.5);
		layer->set_param("preroll", ValueBase(node.params.count("preroll") ? flag("preroll") : true));
	} else if (effect == "gradient") {
		set_int_if("gradient_type", 0);
		layer->set_param("displacement", ValueBase(Vector(real("offset_x", -2.0), real("offset_y", 0.0))));
		layer->set_param("displacement_b", ValueBase(Vector(real("offset_bx", 2.0), real("offset_by", 0.0))));
		layer->set_param("color_b", ValueBase(Color::white()));
	} else if (effect == "grid") {
		set_real_if("grid_size", 0.5); set_real_if("line_width", 0.02); set_int_if("subdivisions", 1);
		layer->set_param("color_b", ValueBase(Color::alpha()));
	} else if (effect == "cross_dissolve") {
		set_real_if("mix", 0.5); set_int_if("fade_mode", 0);
	} else if (effect == "animated_matte") {
		set_real_if("feather_inner", 0.0); set_real_if("feather_outer", 0.15);
		layer->set_param("color", ValueBase(Color::white()));
		auto cit = node.params.find("matte_contour");
		layer->set_param("matte_contour", ValueBase(cit != node.params.end() && !cit->second.empty()
			? cit->second : String("-1,-1,0;1,-1,0;1,1,0;-1,1,0")));
		auto kit = node.params.find("matte_keyframes");
		if (kit != node.params.end())
			layer->set_param("matte_keyframes", ValueBase(kit->second));
	} else if (effect == "light_shading") {
		set_real_if("radius", 0.15); set_real_if("intensity", 0.75); set_real_if("elevation", 0.5);
		layer->set_param("displacement", ValueBase(Vector(real("offset_x", 1.5), real("offset_y", 1.5))));
		layer->set_param("color", ValueBase(Color(1.0f, 0.96f, 0.88f, 1.0f)));
	} else if (effect == "tone" || effect == "highlight") {
		set_int_if("blur_type", 0);
		set_real_if("blur_angle", 0.0);
		set_real_if("falloff", 0.5);
		layer->set_param("use_matte_color", ValueBase(flag("use_matte_color")));
	} else if (effect == "colour_card") {
		set_real_if("z_offset", 1000.0);
	} else if (effect == "constraint_2pt") {
		set_real_if("weight", 0.5);
		layer->set_param("pass_scale", ValueBase(false));
	} else if (effect == "quadmap") {
		layer->set_param("pt_tl", ValueBase(Vector(-2.0,  2.0)));
		layer->set_param("pt_tr", ValueBase(Vector( 2.0,  2.0)));
		layer->set_param("pt_bl", ValueBase(Vector(-2.0, -2.0)));
		layer->set_param("pt_br", ValueBase(Vector( 2.0, -2.0)));
	} else if (effect == "offset" || effect == "static_transform") {
		layer->set_param("displacement", ValueBase(Vector(real("offset_x", 0.0), real("offset_y", 0.0))));
		set_real_if("z_offset", 0.0);
		set_real_if("angle_deg", 0.0);
		set_real_if("scale_x", 1.0);
		set_real_if("scale_y", 1.0);
	} else if (effect == "dynamic_spring") {
		set_real_if("stiffness", 18.0);
		set_real_if("damping", 0.35);
		set_real_if("weight", 1.0);
		set_int_if("lookback_frames", 48);
	} else if (effect == "kinematic_output") {
		set_int_if("kinematic_mode", node.effect_type == "point" ? 1 : 0);
		set_real_if("curve_t", 1.0);
		layer->set_param("follow_angle", ValueBase(true));
		layer->set_param("follow_scale", ValueBase(node.effect_type == "point"));
	} else if (effect == "bone_deformer") {
		layer->set_param("game_bone", ValueBase(node.effect_type == "game_bone" || flag("game_bone")));
		set_real_if("rest_length", 1.0);
		set_real_if("bone_length", 1.0);
		set_real_if("rest_radius", 0.5);
		set_real_if("bone_radius", 0.5);
		set_real_if("bias", 0.5);
	} else if (effect == "glue") {
		set_int_if("glue_mode", 0);
		set_real_if("glue_tension", 0.5);
	}
	return canvas_interface_->layer_add_action(layer) ? layer : Layer::Handle();
}

Layer::Handle
NodeViewModel::open_properties(const String& node_id)
{
	const LullabyGraphNode* n = graph_.find_node(node_id);
	Layer::Handle layer = find_layer_for_node(node_id);
	if (!n || layer || !has_params(*n))
		return layer;

	const LayerIndex index = index_layers_of(active_layer_);
	LullabyNodeGraph updated = graph_;
	LullabyGraphNode* node = updated.find_node(node_id);
	node->layer = node->id;
	for (int i = 1; index.count(node->layer); ++i)
		node->layer = node->id + "_" + std::to_string(i);
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Node Properties"));
	layer = create_params_layer(*node);
	if (!layer || !commit_graph(updated, _("Node Properties"))) {
		group.cancel();
		reload();
		return Layer::Handle();
	}
	return layer;
}

bool
NodeViewModel::move_layer(const Layer::Handle& layer, const Canvas::Handle& dest)
{
	Action::Handle action = Action::create("LayerMove");
	if (!action)
		return false;
	action->set_param("canvas", active_layer_->get_canvas());
	action->set_param("canvas_interface", canvas_interface_);
	action->set_param("layer", layer);
	action->set_param("dest_canvas", dest);
	action->set_param("new_index", 0);
	return canvas_interface_->get_instance()->perform_action(action);
}

void
NodeViewModel::nest_node_layer(const LullabyNodeGraph& graph, const String& node_id)
{
	const LayerIndex index = index_layers_of(active_layer_);
	Canvas::Handle root = get_layers_canvas();

	std::set<Layer::Handle> pegs;
	for (const LullabyGraphNode& n : graph.nodes)
		if (n.type == "peg")
			if (Layer::Handle layer = find_node_layer(index, n))
				pegs.insert(layer);

	// Clones share a layer. It stays with the first node.
	std::map<Layer::Handle, String> owners;
	for (const LullabyGraphNode& n : graph.nodes)
		if (Layer::Handle layer = find_node_layer(index, n))
			owners.insert(std::make_pair(layer, n.id));

	auto place = [&](const String& id) {
		const LullabyGraphNode* n = graph.find_node(id);
		Layer::Handle layer = n ? find_node_layer(index, *n) : Layer::Handle();
		if (!layer || owners[layer] != id)
			return;
		const LullabyGraphNode* parent = graph.find_node(transform_parent(graph, id));
		Layer::Handle parent_layer = parent ? find_node_layer(index, *parent) : Layer::Handle();
		Canvas::Handle dest;
		if (parent_layer) {
			// Deformers and drawings keep what they move beside them.
			dest = parent->type == "peg" ? peg_canvas(parent_layer) : Canvas::Handle(parent_layer->get_canvas());
		} else if (!parent) {
			// A node without a Peg must not stay inside the layer of another one.
			for (const Layer::Handle& peg : pegs)
				if (peg != layer && canvas_contains(peg_canvas(peg), layer))
					dest = root;
		}
		if (!dest || dest == layer->get_canvas())
			return;
		Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(layer);
		if (pc && (pc->get_sub_canvas() == dest || (parent_layer && canvas_contains(pc->get_sub_canvas(), parent_layer))))
			return;
		move_layer(layer, dest);
	};

	// From the top Peg down, so a layer never has to enter itself.
	std::vector<String> chain;
	std::set<String> visited;
	for (String id = node_id; !id.empty() && visited.insert(id).second; id = transform_parent(graph, id))
		chain.push_back(id);
	for (std::vector<String>::const_reverse_iterator it = chain.rbegin(); it != chain.rend(); ++it)
		place(*it);

	// What hangs from a deformer or a drawing is beside it, not inside, so it has to follow.
	std::vector<String> pending(1, node_id);
	while (!pending.empty()) {
		const String id = pending.back();
		pending.pop_back();
		for (const LullabyGraphLink& l : graph.links)
			if (l.kind == "transform" && l.from == id && visited.insert(l.to).second) {
				place(l.to);
				pending.push_back(l.to);
			}
	}
}

String
NodeViewModel::add_node(
	const String& type,
	const String& name,
	Real x,
	Real y,
	const String& effect_type,
	const String& layer_desc,
	const String& selected_id )
{
	if (!active_layer_ || !canvas_interface_)
		return String();

	LullabyNodeGraph updated = graph_;
	LullabyGraphNode node;
	node.type = type;
	const bool creates_layer = layer_desc.empty() && (type == "peg" || type == "drawing" || type == "deformer");
	const LullabyGraphNode* selected = creates_layer ? graph_.find_node(selected_id) : nullptr;

	String base_name = name.empty() ? type : name;
	if (selected && type == "peg" && selected->type == "drawing")
		base_name = selected->name + "-P"; // the Harmony name for the Peg of a drawing
	node.id = updated.make_unique_id(base_name);
	const bool creates_params = (type == "effect" || type == "retime_transform" || type == "loop_transform"
	    || is_t67_transform_node(type) || type == "write" || type == "multi_layer_write" || type == "scale_output") && layer_desc.empty();
	if (creates_layer || creates_params) {
		// Nodes find their layer by name, so it has to be new in both places.
		const LayerIndex index = index_layers_of(active_layer_);
		for (int i = 1; index.count(node.id) || updated.find_node(node.id); ++i)
			node.id = base_name + "_" + std::to_string(i);
	}
	node.name = node.id;
	node.group = current_group_;
	node.effect_type = effect_type;
	node.layer = layer_desc;
	node.x = x;
	node.y = y;

	if (type == "composite")
		node.mode = synfigapp::Main::settings().get_value("nodeview.default_pass_through_composite", true) ? "passthrough" : "bitmap";
	else if (type == "art_layer")
		node.art = "line_art";
	else if (type == "effect" && effect_type == "blur")
		node.params["radius"] = "0.25";
	else if (type == "effect" && effect_type == "glow") {
		node.params["radius"] = "0.35";
		node.params["intensity"] = "0.75";
	} else if (type == "effect" && effect_type == "drop_shadow") {
		node.params["offset_x"] = "0.15";
		node.params["offset_y"] = "-0.15";
		node.params["radius"] = "0.18";
		node.params["color"] = "#000000";
		node.opacity = 0.55;
	} else if (type == "effect" && effect_type == "tone") {
		node.params["color"] = "#1A2440";
		node.params["radius"] = "0.06";
		node.params["offset_x"] = "-0.16";
		node.params["offset_y"] = "0.16";
		node.opacity = 0.45;
	} else if (type == "effect" && effect_type == "highlight") {
		node.params["color"] = "#FFF8D8";
		node.params["radius"] = "0.05";
		node.params["offset_x"] = "0.16";
		node.params["offset_y"] = "-0.16";
		node.opacity = 0.55;
	} else if (type == "effect" && effect_type == "colour_card") {
		node.params["color"] = "#FFFFFF";
		node.params["z_offset"] = "1000.0";
		node.opacity = 1.0;
	} else if (type == "effect" && effect_type == "transparency") {
		node.opacity = 0.5;
	} else if (type == "effect" && effect_type == "blending") {
		node.params["blend_mode"] = "1"; // Multiply
		node.opacity = 1.0;
	} else if (type == "effect" && effect_type == "visibility") {
		node.params["display_in_ogl"] = "true";
		node.params["softrender"] = "true";
	} else if (type == "effect" && effect_type == "matte_blur") {
		node.params["radius"] = "0.12";
	} else if (type == "effect" && effect_type == "matte_resize") {
		node.params["radius"] = "0.05";
	} else if (type == "effect" && effect_type == "radial_zoom_blur") {
		node.params["radius"] = "0.25";
	} else if (type == "effect" && effect_type == "blur_box") {
		node.params["radius"] = "0.10";
	} else if (type == "effect" && effect_type == "blur_directional") {
		node.params["radius"] = "0.15";
		node.params["blur_angle"] = "0";
		node.params["falloff"] = "0.5";
	} else if (type == "effect" && effect_type == "bloom") {
		node.params["radius"] = "0.25";
		node.params["intensity"] = "0.85";
		node.params["threshold"] = "0.6";
	} else if (type == "effect" && effect_type == "turbulence") {
		node.params["amount"] = "0.12";
		node.params["frequency"] = "2.0";
		node.params["complexity"] = "3";
	} else if (type == "effect" && effect_type == "turbulent_noise") {
		node.params["frequency"] = "2.5";
		node.params["complexity"] = "4";
		node.params["color"] = "#000000";
		node.params["color_b"] = "#FFFFFF";
	} else if (type == "effect" && effect_type == "grain") {
		node.params["amount"] = "0.15";
		node.params["seed"] = "1";
	} else if (type == "effect" && effect_type == "colour_fade") {
		node.params["fade"] = "1.0";
	} else if (type == "effect" && effect_type == "greyscale") {
		node.params["amount"] = "1.0";
	} else if (type == "effect" && effect_type == "gradient") {
		node.params["color"] = "#000000";
		node.params["color_b"] = "#FFFFFF";
		node.params["offset_x"] = "-2.0";
		node.params["offset_bx"] = "2.0";
	} else if (type == "effect" && effect_type == "grid") {
		node.params["grid_size"] = "0.5";
		node.params["line_width"] = "0.02";
		node.params["color"] = "#333333";
	} else if (type == "effect" && effect_type == "animated_matte") {
		node.params["matte_contour"] = "-1,-1,0;1,-1,0;1,1,0;-1,1,0";
		node.params["feather_inner"] = "0.0";
		node.params["feather_outer"] = "0.15";
		node.params["color"] = "#FFFFFF";
	} else if (type == "effect" && effect_type == "cross_dissolve") {
		node.params["mix"] = "0.5";
	} else if (type == "effect" && effect_type == "light_shading") {
		node.params["radius"] = "0.15";
		node.params["intensity"] = "0.75";
		node.params["offset_x"] = "1.5";
		node.params["offset_y"] = "1.5";
	} else if (type == "note") {
		node.color = "#E8D578";
	}

	if (creates_layer || creates_params)
		node.layer = node.id;

	if (!updated.add_node(node))
		return String();

	if (updated.output_node_id.empty() && (type == "display" || type == "composite"))
		updated.output_node_id = node.id;

	if (!creates_layer) {
		find_free_place(updated, node.id);
		Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Add Node"));
		if ((creates_params && !create_params_layer(node)) || !commit_graph(updated, _("Add Node"))) {
			group.cancel();
			return String();
		}
		return node.id;
	}

	if (type == "deformer") {
		// Create a `lullaby_curve_deform` layer directly when added from Node Library!
		Canvas::Handle canvas = get_layers_canvas();
		Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Add Deformer"));
		Layer::Handle dl = canvas ? canvas_interface_->layer_create("lullaby_curve_deform", canvas) : Layer::Handle();
		if (!dl) {
			group.cancel();
			return String();
		}
		dl->set_description(node.layer);
		int mode = 0;
		if (effect_type == "bone") mode = 1;
		else if (effect_type == "envelope") mode = 2;
		else if (effect_type == "game_bone") mode = 3;
		else if (effect_type == "free_form") mode = 4;
		else if (effect_type == "shape_aware") mode = 5;
		dl->set_param("deform_mode", ValueBase(mode));
		if (mode == 2) {
			// Default 4-point closed envelope cage [-1.5..1.5]
			std::vector<BLinePoint> cage(4);
			const Point pts[4] = { Point(-1.5, -1.5), Point(1.5, -1.5), Point(1.5, 1.5), Point(-1.5, 1.5) };
			for (int i = 0; i < 4; ++i) {
				cage[i].set_vertex(pts[i]);
				const Vector next_d = pts[(i + 1) % 4] - pts[i];
				const Vector prev_d = pts[i] - pts[(i + 3) % 4];
				cage[i].set_split_tangent_both(true);
				cage[i].set_tangent1(prev_d * 0.5);
				cage[i].set_tangent2(next_d * 0.5);
				cage[i].set_width(1.0f);
			}
			ValueBase vb;
			vb.set_list_of(cage);
			dl->set_param("rest_bline", vb);
			dl->set_param("deform_bline", vb);
		}
		find_free_place(updated, node.id);
		if (!canvas_interface_->layer_add_action(dl) || !commit_graph(updated, _("Add Deformer"))) {
			group.cancel();
			return String();
		}
		return node.id;
	}

	LullabyGraphNode* added = updated.find_node(node.id);
	if (type == "drawing") {
		const String composite = find_main_composite(updated, current_group_);
		if (!composite.empty()) {
			updated.add_link({ node.id, 0, composite, -1, "image" });
			// Networks read from top to bottom.
			added->y = std::min(added->y, updated.find_node(composite)->y - 80.0);
		}
		if (selected && selected->type == "peg") {
			updated.add_link({ selected->id, 0, node.id, 0, "transform" });
			added->x = selected->x;
			added->y = selected->y + 60.0;
		}
	} else if (selected && has_transform(*selected)) {
		// The Peg goes above the deformers of the drawing.
		const LullabyGraphNode* target = selected;
		for (const LullabyGraphNode* up = graph_.find_node(transform_parent(graph_, target->id));
		     up && up->type == "deformer";
		     up = graph_.find_node(transform_parent(graph_, target->id)))
			target = up;
		const String parent = transform_parent(graph_, target->id);
		updated.add_link({ node.id, 0, target->id, 0, "transform" });
		if (!parent.empty())
			updated.add_link({ parent, 0, node.id, 0, "transform" });
		added->x = target->x;
		added->y = target->y - 60.0;
	}
	find_free_place(updated, node.id);

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Add Node"));
	if (!create_node_layer(type, node.id) || !commit_graph(updated, _("Add Node"))) {
		group.cancel();
		return String();
	}
	nest_node_layer(updated, node.id);
	return node.id;
}

String
NodeViewModel::add_node_like(const String& node_id, const Layer::Handle& layer, const String& name)
{
	const LullabyGraphNode* original = graph_.find_node(node_id);
	if (!original || !layer || !canvas_interface_)
		return String();
	LullabyNodeGraph updated = graph_;
	LullabyGraphNode node(*original);
	const LayerIndex index = index_layers_of(active_layer_);
	node.id = name;
	for (int i = 1; index.count(node.id) || updated.find_node(node.id); ++i)
		node.id = name + "_" + std::to_string(i);
	node.name = node.layer = node.id;
	node.x += 160.0;
	if (!updated.add_node(node))
		return String();
	for (const LullabyGraphLink& link : graph_.links) {
		LullabyGraphLink copy(link);
		if (link.to == node_id) {
			copy.to = node.id;
		} else if (link.from == node_id && link.kind == "image") {
			const LullabyGraphNode* target = graph_.find_node(link.to);
			if (!target || target->type != "composite")
				continue;
			copy.from = node.id;
			// Another link of the same node may have moved the ports already.
			for (const LullabyGraphLink& now : updated.incoming_links(link.to, "image"))
				if (now.from == node_id)
					copy.to_port = now.to_port + 1;
		} else {
			continue;
		}
		updated.add_link(copy);
	}
	find_free_place(updated, node.id);
	layer->set_description(node.id);
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Add Node"));
	if (!canvas_interface_->layer_add_action(layer) || !commit_graph(updated, _("Add Node"))) {
		group.cancel();
		return String();
	}
	return node.id;
}

namespace {

//! Smooth curve through the points. The ends have no tangent, so that dragging
//! one of them bends the limb instead of twisting it into an S.
std::vector<BLinePoint> make_deformer_curve(const std::vector<Point>& points)
{
	std::vector<BLinePoint> curve(points.size());
	for (size_t i = 0; i < points.size(); ++i) {
		curve[i].set_vertex(points[i]);
		curve[i].set_width(1.0);
		curve[i].set_split_tangent_radius(true);
		curve[i].set_split_tangent_angle(false);
		Vector t1, t2;
		if (i > 0 && i + 1 < points.size()) {
			const Vector along = points[i + 1] - points[i - 1];
			if (along.mag() > 1e-8) {
				t1 = along/along.mag()*((points[i] - points[i - 1]).mag()*0.6);
				t2 = along/along.mag()*((points[i + 1] - points[i]).mag()*0.6);
			}
		}
		curve[i].set_tangents(t1, t2);
	}
	return curve;
}

ValueNode::Handle make_curve_node(const std::vector<BLinePoint>& curve, const Canvas::Handle& canvas)
{
	ValueBase value;
	value.set_list_of(curve);
	return ValueNode::Handle(ValueNode_BLine::create(value, canvas));
}

bool same_curve(const std::vector<BLinePoint>& a, const std::vector<BLinePoint>& b)
{
	if (a.size() != b.size())
		return false;
	for (size_t i = 0; i < a.size(); ++i)
		if ((a[i].get_vertex() - b[i].get_vertex()).mag() > 1e-6
		 || (a[i].get_tangent1() - b[i].get_tangent1()).mag() > 1e-6
		 || (a[i].get_tangent2() - b[i].get_tangent2()).mag() > 1e-6)
			return false;
	return true;
}

//! Read from the value node: the layer itself only learns new values when the time is set.
std::vector<BLinePoint> read_curve(const Layer::Handle& layer, const String& param)
{
	Layer::DynamicParamList::const_iterator it = layer->dynamic_param_list().find(param);
	const ValueBase value = it != layer->dynamic_param_list().end()
	                      ? (*it->second)(layer->get_canvas()->get_root()->get_time())
	                      : layer->get_param(param);
	return value.get_list_of(BLinePoint());
}

bool is_animated(const Layer::Handle& layer, const String& param)
{
	Layer::DynamicParamList::const_iterator it = layer->dynamic_param_list().find(param);
	return it != layer->dynamic_param_list().end() && !it->second->get_times().empty();
}

//! From the parent of `layer` to the scene: the groups that hold it and what its node follows.
Matrix scene_matrix(const Layer::Handle& layer)
{
	const NodeViewModel::DeformerMap followers =
		NodeViewModel::find_deformers(NodeViewModel::find_graph_layer_of(layer), "peg");
	const NodeViewModel::DeformerMap drawings =
		NodeViewModel::find_parent_drawings(NodeViewModel::find_graph_layer_of(layer));
	Matrix matrix;
	for (Layer::Handle l = layer; l; l = Layer::Handle(l->get_parent_paste_canvas_layer())) {
		Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(l);
		if (pc && l != layer)
			matrix = pc->get_summary_transformation().get_matrix()*matrix;
		NodeViewModel::DeformerMap::const_iterator it = followers.find(l);
		if (it != followers.end() && !it->second.empty())
			matrix = NodeViewModel::get_tip_matrix(it->second.front())*matrix;
		it = drawings.find(l);
		if (it != drawings.end())
			for (const Layer::Handle& drawing : it->second)
				matrix = Layer_PasteCanvas::Handle::cast_dynamic(drawing)->get_summary_transformation().get_matrix()*matrix;
	}
	return matrix;
}

//! End of a curve and the direction in which it leaves.
bool find_tip(const std::vector<BLinePoint>& curve, Point& tip, Vector& direction)
{
	if (curve.size() < 2)
		return false;
	const BLinePoint& a = curve[curve.size() - 2];
	const BLinePoint& b = curve.back();
	tip = b.get_vertex();
	direction = b.get_tangent1();
	if (direction.mag() < 1e-8)
		direction = tip - a.get_vertex() - a.get_tangent2()/3.0;
	if (direction.mag() < 1e-8)
		direction = tip - a.get_vertex();
	return direction.mag() >= 1e-8;
}

} // namespace

Layer::Handle
NodeViewModel::find_graph_layer_of(const Layer::Handle& layer)
{
	for (Layer::Handle l = layer; l; l = Layer::Handle(l->get_parent_paste_canvas_layer()))
		if (l->get_name() == "lullaby_node_graph")
			return l;
	return Layer::Handle();
}

NodeViewModel::DeformerMap
NodeViewModel::find_deformers(const Layer::Handle& graph_layer, const String& type)
{
	DeformerMap result;
	LullabyNodeGraph graph;
	if (!graph_layer || !LullabyNodeGraph::parse_xml(graph_layer->get_param("graph_xml").get(String()), graph))
		return result;
	const LayerIndex index = index_layers_of(graph_layer);
	for (const LullabyGraphNode& n : graph.nodes) {
		Layer::Handle drawing = n.type == type ? find_node_layer(index, n) : Layer::Handle();
		if (!drawing || result.count(drawing)) // the handles of a clone are on the first node
			continue;
		std::vector<Layer::Handle>& deformers = result[drawing];
		std::set<String> visited;
		for (const LullabyGraphNode* up = graph.find_node(transform_parent(graph, n.id));
		     up && up->type == "deformer" && visited.insert(up->id).second;
		     up = graph.find_node(transform_parent(graph, up->id)))
			if (Layer::Handle layer = up->enabled ? find_node_layer(index, *up) : Layer::Handle())
				deformers.push_back(layer);
	}
	return result;
}

Matrix
NodeViewModel::get_parent_matrix(const Layer::Handle& layer)
{
	return scene_matrix(layer);
}

Layer::Handle
NodeViewModel::find_drawing_of(const Layer::Handle& layer)
{
	const DeformerMap drawings = find_deformers(find_graph_layer_of(layer));
	for (Layer::Handle l = layer; l && !drawings.empty(); l = Layer::Handle(l->get_parent_paste_canvas_layer()))
		if (drawings.count(l))
			return l;
	return Layer::Handle();
}

String
NodeViewModel::add_deformer(
	const Layer::Handle& layer,
	const std::vector<Point>& points,
	int deform_mode,
	bool create_group,
	Real joint_radius,
	const std::vector<Vector>* custom_tangents )
{
	Layer::Handle drawing = find_drawing_of(layer);
	if (!canvas_interface_ || !drawing || points.size() < 2)
		return String();
	const Matrix matrix = scene_matrix(drawing);
	if (!matrix.is_invertible())
		return String();
	set_active_layer(find_graph_layer_of(drawing));

	const LayerIndex index = index_layers_of(active_layer_);
	LullabyNodeGraph updated = graph_;
	const LullabyGraphNode* target = nullptr;
	for (const LullabyGraphNode& n : graph_.nodes)
		if (n.type == "drawing" && find_node_layer(index, n) == drawing) {
			target = &n;
			break;
		}
	if (!target)
		return String();

	LullabyGraphNode node;
	node.type = "deformer";
	node.group = create_group
		? (target->group.empty() ? ("Deformation-" + target->name) : (target->group + "/Deformation-" + target->name))
		: target->group;
	const String base_name = target->name + "-Deformer";
	node.id = updated.make_unique_id(base_name);
	for (int i = 1; index.count(node.id) || updated.find_node(node.id); ++i)
		node.id = base_name + "_" + std::to_string(i);
	node.name = node.layer = node.id;

	// The points were clicked over what older deformers already bent, so the new one comes after them.
	std::set<String> visited;
	for (const LullabyGraphNode* up = graph_.find_node(transform_parent(graph_, target->id));
	     up && up->type == "deformer" && visited.insert(up->id).second;
	     up = graph_.find_node(transform_parent(graph_, up->id)))
		target = up;
	const String parent = transform_parent(graph_, target->id);
	node.x = target->x;
	node.y = target->y - 50.0;

	// Make room for the new node.
	visited.clear();
	Real top = node.y;
	for (String id = parent; !id.empty() && visited.insert(id).second; id = transform_parent(graph_, id)) {
		LullabyGraphNode* up = updated.find_node(id);
		if (!up || up->group != node.group || up->y <= top - 50.0)
			break;
		top = up->y = top - 50.0;
	}

	if (!updated.add_node(node))
		return String();
	updated.add_link({ node.id, 0, target->id, 0, "transform" });
	if (!parent.empty())
		updated.add_link({ parent, 0, node.id, 0, "transform" });

	const Matrix inverse = matrix.get_inverted();
	std::vector<Point> local;
	Real length = 0.0;
	for (const Point& p : points) {
		local.push_back(inverse.get_transformed(p));
		if (local.size() > 1)
			length += (local.back() - local[local.size() - 2]).mag();
	}
	if (length < 1e-6)
		return String();

	Canvas::Handle canvas = drawing->get_canvas();
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Add Deformer"));
	Layer::Handle deformer = canvas_interface_->layer_create("lullaby_curve_deform", canvas);
	if (!deformer)
		return String();
	deformer->set_description(node.id);
	std::vector<BLinePoint> curve = make_deformer_curve(local);
	for (size_t i = 0; i < curve.size(); ++i) {
		curve[i].set_width(static_cast<float>(std::max(Real(0.05), joint_radius)));
		if (custom_tangents && i < custom_tangents->size() && (*custom_tangents)[i].mag_squared() > 1e-8) {
			const Vector t_local = inverse.get_transformed((*custom_tangents)[i], false);
			curve[i].set_tangent(t_local);
		}
	}
	deformer->connect_dynamic_param("rest_bline", ValueNode::LooseHandle(make_curve_node(curve, canvas)));
	deformer->connect_dynamic_param("deform_bline", ValueNode::LooseHandle(make_curve_node(curve, canvas)));
	deformer->set_param("width", ValueBase(Real(length * 0.5)));
	deformer->set_param("deform_mode", ValueBase(std::max(0, std::min(5, deform_mode))));
	const int depth = drawing->get_depth();
	if (!canvas_interface_->layer_add_action(deformer)
	 || (depth > 0 && !canvas_interface_->layer_move_action(deformer, depth))
	 || !commit_graph(updated, _("Add Deformer"))) {
		group.cancel();
		return String();
	}
	return node.id;
}

Matrix
NodeViewModel::get_tip_matrix(const Layer::Handle& deformer)
{
	Point from, to;
	Vector from_direction, to_direction;
	if (!deformer || !deformer->active()
	 || !find_tip(read_curve(deformer, "rest_bline"), from, from_direction)
	 || !find_tip(read_curve(deformer, "deform_bline"), to, to_direction))
		return Matrix();
	return Matrix().set_translate(to)
	     * Matrix().set_rotate(to_direction.angle() - from_direction.angle())
	     * Matrix().set_translate(-from);
}

String
NodeViewModel::attach_drawing(const String& deformer_id)
{
	const LullabyGraphNode* deformer = graph_.find_node(deformer_id);
	Layer::Handle deformer_layer = deformer && deformer->type == "deformer" ? find_layer_for_node(deformer_id) : Layer::Handle();
	Point tip;
	Vector direction;
	if (!canvas_interface_ || !deformer_layer || !find_tip(read_curve(deformer_layer, "rest_bline"), tip, direction))
		return String();
	const Real x = deformer->x + 130.0, y = deformer->y;

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Attach Drawing"));
	const String peg_id = add_node("peg", "Attached-P", x, y);
	Transformation place;
	place.offset = tip; // turns around the joint
	if (peg_id.empty()
	 || !connect_ports(deformer_id, 0, peg_id, 0, "transform")
	 || !canvas_interface_->change_value(ValueDesc(find_layer_for_node(peg_id), "transformation"), ValueBase(place))) {
		group.cancel();
		reload();
		return String();
	}
	return add_node("drawing", "Attached", x, y, String(), String(), peg_id);
}

Layer::Handle
NodeViewModel::insert_retime(const Layer::Handle& layer)
{
	const Layer::Handle graph_layer = find_graph_layer_of(layer);
	if (!graph_layer || !canvas_interface_)
		return Layer::Handle();
	if (graph_layer != active_layer_)
		set_active_layer(graph_layer);
	const LayerIndex index = index_layers_of(graph_layer);
	const LullabyGraphNode* source = nullptr;
	for (const LullabyGraphNode& n : graph_.nodes)
		if (!source && uses_layer(n) && find_node_layer(index, n) == layer)
			source = &n;
	if (!source)
		return Layer::Handle();

	const bool image = source->type == "drawing";
	const String source_id = source->id, kind = image ? "image" : "transform", name = source->name + "-R";
	const Point place(source->x, source->y + 60.0);
	const std::vector<LullabyGraphLink> links = graph_.outgoing_links(source_id, kind);
	if (links.size() == 1) {
		const LullabyGraphNode* next = graph_.find_node(links.front().to);
		if (next && (image ? next->effect_type == "retime" : next->type == "retime_transform"))
			return open_properties(next->id);
	}

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Insert Node"));
	current_group_ = source->group;
	const String id = add_node(image ? "effect" : "retime_transform", name, place[0], place[1], image ? "retime" : "");
	LullabyNodeGraph updated = graph_;
	std::vector<String> moved;
	for (LullabyGraphLink& link : updated.links)
		if (!id.empty() && link.from == source_id && link.kind == kind) {
			link.from = id;
			link.from_port = 0;
			link.bends.clear();
			moved.push_back(link.to);
		}
	if (id.empty() || !updated.add_link({ source_id, 0, id, 0, kind }) || !commit_graph(updated, _("Insert Node"))) {
		group.cancel();
		reload();
		return Layer::Handle();
	}
	if (!image) {
		nest_node_layer(updated, id);
		for (const String& child : moved)
			nest_node_layer(updated, child);
	}
	return find_layer_for_node(id);
}

String
NodeViewModel::add_quick_joint(const std::vector<String>& node_ids)
{
	if (!active_layer_)
		return String();

	// The drawings, from back to front, and the Composite that all of them share.
	std::map<String, std::map<int, String> > by_composite;
	std::set<String> drawings;
	for (const String& id : node_ids) {
		const LullabyGraphNode* n = graph_.find_node(id);
		if (!n || n->type != "drawing" || !drawings.insert(id).second)
			continue;
		for (const LullabyGraphLink& l : graph_.links) {
			const LullabyGraphNode* dst = l.kind == "image" && l.from == id ? graph_.find_node(l.to) : nullptr;
			if (dst && dst->type == "composite")
				by_composite[l.to][l.to_port] = id;
		}
	}
	// A drawing also feeds the Composites of its other joints, which show nothing by themselves.
	String composite;
	for (const auto& entry : by_composite) {
		bool is_joint = false;
		for (const LullabyGraphLink& l : graph_.links) {
			const LullabyGraphNode* dst = l.kind == "image" && l.from == entry.first ? graph_.find_node(l.to) : nullptr;
			is_joint = is_joint || (dst && dst->type == "auto_patch");
		}
		if (!is_joint && entry.second.size() == drawings.size())
			composite = entry.first;
	}
	if (drawings.size() < 2 || composite.empty())
		return String();

	const std::map<int, String>& ordered = by_composite[composite];
	const LullabyGraphNode* front = graph_.find_node(ordered.rbegin()->second);
	LullabyNodeGraph updated = graph_;

	LullabyGraphNode joint;
	joint.type = "composite";
	joint.mode = "passthrough";
	joint.id = joint.name = updated.make_unique_id("Joint");
	joint.group = front->group;
	joint.x = front->x + 130.0;
	joint.y = front->y;
	if (!updated.add_node(joint))
		return String();
	find_free_place(updated, joint.id);

	LullabyGraphNode patch;
	patch.type = "auto_patch";
	patch.id = patch.name = updated.make_unique_id("AutoPatch");
	patch.group = front->group;
	patch.x = updated.find_node(joint.id)->x;
	patch.y = joint.y + 40.0;
	if (!updated.add_node(patch))
		return String();
	find_free_place(updated, patch.id);

	for (const auto& entry : ordered)
		updated.add_link({ entry.second, 0, joint.id, -1, "image" });
	updated.add_link({ joint.id, 0, patch.id, 0, "image" });
	updated.add_link({ patch.id, 0, composite, ordered.rbegin()->first + 1, "image" });
	return commit_graph(updated, _("Quick Joint")) ? patch.id : String();
}

std::vector<Point>
NodeViewModel::get_rest_points(const Layer::Handle& deformer)
{
	std::vector<Point> points;
	if (!deformer || deformer->get_name() != "lullaby_curve_deform" || !find_graph_layer_of(deformer))
		return points;
	const Matrix matrix = scene_matrix(deformer);
	for (const BLinePoint& p : read_curve(deformer, "rest_bline"))
		points.push_back(matrix.get_transformed(p.get_vertex()));
	return points;
}

bool
NodeViewModel::move_rest_point(const Layer::Handle& deformer, int index, const Point& point)
{
	std::vector<Point> points = get_rest_points(deformer);
	if (!canvas_interface_ || index < 0 || index >= (int)points.size() || is_animated(deformer, "rest_bline"))
		return false;
	const Matrix matrix = scene_matrix(deformer);
	if (!matrix.is_invertible())
		return false;

	const std::vector<BLinePoint> rest = read_curve(deformer, "rest_bline");
	const std::vector<BLinePoint> pose = read_curve(deformer, "deform_bline");
	std::vector<Point> vertices;
	for (const BLinePoint& p : rest)
		vertices.push_back(p.get_vertex());
	const bool automatic = same_curve(rest, make_deformer_curve(vertices));
	vertices[index] = matrix.get_inverted().get_transformed(point);
	std::vector<BLinePoint> moved = rest;
	moved[index].set_vertex(vertices[index]);
	if (automatic) // keep tangents edited by hand or imported
		moved = make_deformer_curve(vertices);

	std::vector<String> params(1, "rest_bline");
	if (same_curve(rest, pose) && !is_animated(deformer, "deform_bline"))
		params.push_back("deform_bline");

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Move Rest Point"));
	for (const String& param : params) {
		Action::Handle action = Action::create("LayerParamConnect");
		if (!action)
			return false;
		action->set_param("canvas", deformer->get_canvas());
		action->set_param("canvas_interface", canvas_interface_);
		action->set_param("layer", deformer);
		action->set_param("param", param);
		action->set_param("value_node", make_curve_node(moved, deformer->get_canvas()));
		if (!action->is_ready() || !canvas_interface_->get_instance()->perform_action(action)) {
			group.cancel();
			return false;
		}
	}
	return true;
}

bool
NodeViewModel::remove_nodes(const std::vector<String>& node_ids)
{
	if (!active_layer_ || node_ids.empty())
		return false;

	const LayerIndex index = index_layers_of(active_layer_);
	LullabyNodeGraph updated = graph_;
	std::set<Layer::Handle> unused;
	std::vector<String> orphans;
	std::set<String> groups;
	bool removed_any = false;
	for (size_t i = 0; i < node_ids.size(); ++i) {
		const LullabyGraphNode* n = updated.find_node(node_ids[i]);
		if (!n)
			continue;
		if (Layer::Handle layer = find_node_layer(index, *n))
			unused.insert(layer);
		groups.insert(n->group);
		for (const LullabyGraphLink& l : std::vector<LullabyGraphLink>(updated.links))
			if (l.from == node_ids[i] || l.to == node_ids[i])
				updated.store_crossed_ports(l);
		bypass_image(updated, node_ids[i]);
		const std::vector<String> children = bypass_transform(updated, node_ids[i]);
		orphans.insert(orphans.end(), children.begin(), children.end());
		if (updated.remove_node(node_ids[i]))
			removed_any = true;
	}
	if (!removed_any)
		return false;

	// The box and the backdrops of an empty group go too.
	for (String group : groups)
		for (; !group.empty() && !is_inside_group(current_group_, group);
		     group = group.find('/') == String::npos ? String() : group.substr(0, group.rfind('/'))) {
			bool empty = true;
			for (const LullabyGraphNode& n : updated.nodes)
				empty = empty && !is_inside_group(n.group, group);
			if (!empty)
				break;
			updated.group_positions.erase(
				std::remove_if(updated.group_positions.begin(), updated.group_positions.end(),
					[&](const LullabyGraphGroupPos& p) { return p.path == group; }),
				updated.group_positions.end() );
			updated.backdrops.erase(
				std::remove_if(updated.backdrops.begin(), updated.backdrops.end(),
					[&](const LullabyGraphBackdrop& b) { return b.group == group; }),
				updated.backdrops.end() );
		}

	std::set<Layer::Handle> used;
	for (const LullabyGraphNode& n : updated.nodes)
		if (Layer::Handle layer = find_node_layer(index, n)) {
			used.insert(layer);
			if (unused.count(layer))
				orphans.push_back(n.id); // a clone of a removed node
		}

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Delete Node(s)"));
	if (!commit_graph(updated, _("Delete Node(s)"))) {
		group.cancel();
		return false;
	}
	for (const String& id : orphans)
		if (updated.find_node(id))
			nest_node_layer(updated, id);

	// First take out of the removed layers everything that stays.
	for (const Layer::Handle& layer : unused) {
		if (used.count(layer))
			continue;
		Canvas::Handle inside = peg_canvas(layer);
		if (!inside)
			continue;
		const std::vector<Layer::Handle> children(inside->begin(), inside->end());
		for (const Layer::Handle& child : children) {
			bool keep = used.count(child);
			Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(child);
			for (const Layer::Handle& other : used)
				keep = keep || (pc && canvas_contains(pc->get_sub_canvas(), other));
			if (keep)
				move_layer(child, get_layers_canvas());
		}
	}
	for (const Layer::Handle& layer : unused) {
		// A removed Peg may already have taken this layer with it.
		if (used.count(layer) || !canvas_contains(get_layers_canvas(), layer))
			continue;
		Action::Handle action = Action::create("LayerRemove");
		if (!action)
			continue;
		action->set_param("canvas", layer->get_canvas());
		action->set_param("canvas_interface", canvas_interface_);
		action->set_param("layer", layer);
		canvas_interface_->get_instance()->perform_action(action);
	}
	return true;
}

bool
NodeViewModel::move_items(LullabyNodeGraph& graph, const std::map<String, Point>& new_positions) const
{
	bool moved_any = false;
	std::map<String, Vector> offsets;
	for (const auto& entry : new_positions) {
		const bool box = entry.first.compare(0, 8, "__grp__:") == 0;
		LullabyGraphNode* n = box ? nullptr : graph.find_node(entry.first);
		const LullabyGraphGroupPos* pos = box ? graph.find_group_pos(entry.first.substr(8)) : nullptr;
		if (!box && !n)
			continue;
		if (n || pos) {
			offsets[entry.first] = entry.second - (n ? Point(n->x, n->y) : Point(pos->x, pos->y));
			if (offsets[entry.first].mag() < 1e-4)
				continue;
		}
		if (n) {
			n->x = entry.second[0];
			n->y = entry.second[1];
		} else {
			graph.set_group_pos(entry.first.substr(8), entry.second[0], entry.second[1]);
		}
		moved_any = true;
	}

	// A wire between two moved items goes with them.
	auto offset_of = [&](const String& id) {
		const LullabyGraphNode* n = graph.find_node(id);
		if (!n || !is_inside_group(n->group, current_group_))
			return offsets.end();
		const String box = immediate_child_group(n->group, current_group_);
		return offsets.find(box.empty() ? id : "__grp__:" + box);
	};
	for (LullabyGraphLink& l : graph.links) {
		const auto bends = l.bends.find(current_group_);
		if (bends == l.bends.end())
			continue;
		const auto from = offset_of(l.from), to = offset_of(l.to);
		if (from == offsets.end() || to == offsets.end() || (from->second - to->second).mag() > 1e-3)
			continue;
		std::vector<Point> points = parse_points(bends->second);
		for (Point& p : points)
			p += from->second;
		bends->second = format_points(points);
	}
	return moved_any;
}

bool
NodeViewModel::move_nodes(const std::map<String, Point>& new_positions)
{
	LullabyNodeGraph updated = graph_;
	return active_layer_ && move_items(updated, new_positions) && commit_graph(updated, _("Move Node(s)"));
}

bool
NodeViewModel::connect_ports(
	const String& from_id,
	int from_port,
	const String& to_id,
	int to_port,
	const String& kind )
{
	if (!active_layer_)
		return false;

	const LullabyGraphNode* src = graph_.find_node(from_id);
	const LullabyGraphNode* dst = graph_.find_node(to_id);
	if (!src || !dst)
		return false;

	const String norm_kind = kind.empty() ? "image" : kind;
	if (norm_kind == "transform") {
		if (!node_accepts_transform_out(*src) || !node_accepts_transform_in(*dst))
			return false;
	} else if (norm_kind == "z") {
		if (!node_accepts_z_out(*src) || !node_accepts_z_in(*dst))
			return false;
	} else {
		if (!node_accepts_image_out(*src) || !node_accepts_image_in(*dst))
			return false;
	}

	LullabyNodeGraph updated = graph_;
	LullabyGraphLink link;
	link.from = from_id;
	link.from_port = from_port;
	link.to = to_id;
	link.to_port = to_port;
	link.kind = norm_kind;

	if (!updated.add_link(link))
		return false;

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Connect Nodes"));
	if (!commit_graph(updated, _("Connect Nodes"))) {
		group.cancel();
		return false;
	}
	if (norm_kind == "transform")
		nest_node_layer(updated, to_id);
	return true;
}

bool
NodeViewModel::connect_links(const std::vector<LullabyGraphLink>& links)
{
	if (!active_layer_)
		return false;
	LullabyNodeGraph updated = graph_;
	std::vector<String> moved;
	bool changed = false;
	for (const LullabyGraphLink& l : links) {
		if (!can_connect(l.from, l.to, l.kind) || !updated.add_link(l))
			continue;
		changed = true;
		if (l.kind == "transform")
			moved.push_back(l.to);
	}
	if (!changed)
		return false;

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Connect Nodes"));
	if (!commit_graph(updated, _("Connect Nodes"))) {
		group.cancel();
		return false;
	}
	for (const String& id : moved)
		nest_node_layer(updated, id);
	return true;
}

std::vector< std::vector<String> >
NodeViewModel::port_choices(const String& group_path, bool is_output, const String& kind) const
{
	struct Choice { const LullabyGraphNode* node; int rank; };
	std::vector<Choice> found;
	const bool transform = kind == "transform";
	for (const LullabyGraphNode& n : graph_.nodes) {
		if (group_path.empty() || !is_inside_group(n.group, group_path))
			continue;
		bool free = true;
		if (is_output && transform) {
			if (node_accepts_transform_out(n))
				found.push_back({ &n, n.type == "peg" ? 0 : n.type == "deformer" ? 1 : 2 });
			continue;
		}
		for (const LullabyGraphLink& l : graph_.links) {
			if (l.kind != kind || (is_output ? l.from : l.to) != n.id)
				continue;
			const LullabyGraphNode* other = graph_.find_node(is_output ? l.to : l.from);
			if (is_output ? other && is_inside_group(other->group, group_path) : n.type != "composite" && l.to_port == 0)
				free = false;
		}
		if (free && (transform ? node_accepts_transform_in(n) : is_output ? node_accepts_image_out(n) : (node_accepts_image_in(n) && n.type != "drawing")))
			found.push_back({ &n, n.type == (transform ? "peg" : "composite") ? 0 : 1 });
	}
	// The last Composite, or the first Peg, is what the group is about.
	std::stable_sort(found.begin(), found.end(), [&](const Choice& a, const Choice& b) {
		if (a.rank != b.rank)
			return a.rank < b.rank;
		return transform ? a.node->y < b.node->y : a.node->y > b.node->y;
	});

	std::vector< std::vector<String> > choices;
	if (!is_output && transform && found.size() > 1) {
		choices.push_back(std::vector<String>());
		for (const Choice& c : found)
			choices.back().push_back(c.node->id);
	}
	for (const Choice& c : found)
		choices.push_back(std::vector<String>(1, c.node->id));
	return choices;
}

bool
NodeViewModel::connect_items(
	const String& src_item, int src_port, const String& dst_item, int dst_port,
	const String& kind, const std::vector<String>& nodes )
{
	typedef LullabyGraphPort::Anchor Anchor;
	if (!active_layer_ || src_item == dst_item)
		return false;
	const bool from_box = src_item.compare(0, 8, "__grp__:") == 0, to_box = dst_item.compare(0, 8, "__grp__:") == 0;
	const bool from_bar = src_item == "__multi_in__", to_bar = dst_item == "__multi_out__";
	if (!from_box && !to_box && !from_bar && !to_bar)
		return connect_ports(src_item, src_port, dst_item, dst_port, kind);
	if ((from_bar && to_bar) || ((from_bar || to_bar) && current_group_.empty()))
		return false;

	LullabyNodeGraph updated = graph_;
	std::vector<String> moved;
	auto check_port = [&](const String& path, int index, bool is_output) {
		const std::vector<LullabyGraphPort> ports = updated.ports_of_group(path);
		return index >= 0 && index < static_cast<int>(ports.size()) && ports[index].is_output == is_output && ports[index].kind == kind;
	};
	auto link_to = [&](const String& from, const Anchor& a) {
		const LullabyGraphNode* src = updated.find_node(from);
		const LullabyGraphNode* dst = updated.find_node(a.node);
		if (!src || !dst || !(kind == "transform"
		  ? node_accepts_transform_out(*src) && node_accepts_transform_in(*dst)
		  : node_accepts_image_out(*src) && node_accepts_image_in(*dst)))
			return false;
		int port = a.port;
		if (dst->type == "composite" && port > static_cast<int>(updated.incoming_links(a.node, "image").size()))
			port = -1;
		if (!updated.add_link({ from, 0, a.node, port, kind }))
			return false;
		if (kind == "transform")
			moved.push_back(a.node);
		return true;
	};
	auto commit = [&]() {
		Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Connect Nodes"));
		if (!commit_graph(updated, _("Connect Nodes"))) {
			group.cancel();
			return false;
		}
		for (const String& id : moved)
			nest_node_layer(updated, id);
		return true;
	};

	// 1. The real node that the wire comes from
	String from = src_item;
	if (from_box) {
		const String path = src_item.substr(8);
		if (src_port < 0 && nodes.size() == 1)
			src_port = updated.add_port(path, true, kind, { { nodes.front(), 0 } });
		if (!check_port(path, src_port, true))
			return false;
		from = updated.ports_of_group(path)[src_port].anchors.front().node;
	}
	if (!from_bar) {
		const LullabyGraphNode* n = updated.find_node(from);
		if (!n || !(kind == "transform" ? node_accepts_transform_out(*n) : node_accepts_image_out(*n)))
			return false;
	}

	if (to_bar) {
		for (const LullabyGraphPort& p : updated.ports_of_group(current_group_))
			if (p.is_output && p.kind == kind && p.has_anchor(from))
				return false;
		if (dst_port < 0)
			return updated.add_port(current_group_, true, kind, { { from, 0 } }) >= 0 && commit();
		// The wires of the port now come from this node.
		if (!check_port(current_group_, dst_port, true))
			return false;
		LullabyGraphPort& port = *updated.store_ports(current_group_)[dst_port];
		for (size_t i : port.links) {
			LullabyGraphLink& l = updated.links[i];
			for (const LullabyGraphLink& other : graph_.links)
				if (other.from == from && other.to == l.to && other.kind == kind)
					return false;
			l.from = from;
			l.from_port = 0;
			if (kind == "transform")
				moved.push_back(l.to);
		}
		port.anchors.front().node = from;
		return !updated.has_cycle() && commit();
	}

	// 2. The real inputs that the wire goes to
	std::vector<Anchor> targets(1, Anchor{ dst_item, dst_port });
	const String box = to_box ? dst_item.substr(8) : String();
	if (to_box) {
		if (dst_port < 0) {
			targets.clear();
			for (const String& id : nodes)
				targets.push_back({ id, static_cast<int>(updated.find_node(id) && updated.find_node(id)->type == "composite"
					? updated.incoming_links(id, "image").size() : 0) });
			dst_port = updated.add_port(box, false, kind, targets);
		}
		if (!check_port(box, dst_port, false))
			return false;
		targets = updated.ports_of_group(box)[dst_port].anchors;
	}

	if (from_bar) {
		if (src_port < 0) {
			const size_t before = updated.ports_of_group(current_group_).size();
			return updated.add_port(current_group_, false, kind, targets) >= 0
			    && updated.ports_of_group(current_group_).size() > before && commit();
		}
		if (!check_port(current_group_, src_port, false))
			return false;
		const std::vector<LullabyGraphPort*> ports = updated.store_ports(current_group_);
		const String outside = ports[src_port]->links.empty() ? String() : ports[src_port]->from;
		bool changed = false;
		for (const Anchor& a : targets) {
			if (ports[src_port]->has_anchor(a.node) && kind == "transform")
				continue;
			// Only a Composite can be in more than one port.
			if (updated.find_node(a.node)->type != "composite")
				for (LullabyGraphPort* p : ports)
					if (!p->is_output && p->kind == kind)
						p->anchors.erase(
							std::remove_if(p->anchors.begin(), p->anchors.end(),
								[&](const Anchor& b) { return b.node == a.node && b.port == a.port; }),
							p->anchors.end() );
			ports[src_port]->anchors.push_back(a);
			if (!outside.empty() && !link_to(outside, a))
				return false;
			changed = true;
		}
		return changed && commit();
	}

	if (to_box) {
		// A port takes one wire.
		LullabyGraphPort& port = *updated.store_ports(box)[dst_port];
		std::vector<LullabyGraphLink> old;
		for (size_t i : port.links) {
			if (updated.links[i].from == from)
				return false;
			old.push_back(updated.links[i]);
		}
		port.from = from;
		std::sort(old.begin(), old.end(),
			[](const LullabyGraphLink& a, const LullabyGraphLink& b) { return a.to_port > b.to_port; });
		for (const LullabyGraphLink& l : old) {
			updated.store_crossed_ports(l);
			updated.remove_link(l.from, l.from_port, l.to, l.to_port, l.kind);
		}
	}
	bool changed = false;
	for (const Anchor& a : targets)
		changed = link_to(from, a) || changed;
	return changed && commit();
}

bool
NodeViewModel::add_port(const String& group_path, bool is_output, const String& kind, const std::vector<String>& nodes)
{
	LullabyNodeGraph updated = graph_;
	std::vector<LullabyGraphPort::Anchor> anchors;
	for (const String& id : nodes)
		anchors.push_back({ id, !is_output && graph_.find_node(id) && graph_.find_node(id)->type == "composite"
			? static_cast<int>(graph_.incoming_links(id, "image").size()) : 0 });
	const size_t before = graph_.ports_of_group(group_path).size();
	return active_layer_ && updated.add_port(group_path, is_output, kind, anchors) >= 0
	    && updated.ports_of_group(group_path).size() > before
	    && commit_graph(updated, _("Add Port"));
}

bool
NodeViewModel::rename_port(const String& group_path, int index, const String& name)
{
	LullabyNodeGraph updated = graph_;
	const std::vector<LullabyGraphPort*> ports = updated.store_ports(group_path);
	if (!active_layer_ || index < 0 || index >= static_cast<int>(ports.size()) || ports[index]->name == name)
		return false;
	ports[index]->name = name;
	return commit_graph(updated, _("Rename Port"));
}

bool
NodeViewModel::move_port(const String& group_path, int index, int step)
{
	LullabyNodeGraph updated = graph_;
	const std::vector<LullabyGraphPort*> ports = updated.store_ports(group_path);
	if (!active_layer_ || step == 0 || index < 0 || index >= static_cast<int>(ports.size()))
		return false;
	for (int i = index + step; i >= 0 && i < static_cast<int>(ports.size()); i += step)
		if (ports[i]->is_output == ports[index]->is_output && ports[i]->kind == ports[index]->kind) {
			std::swap(*ports[i], *ports[index]);
			return commit_graph(updated, _("Move Port"));
		}
	return false;
}

bool
NodeViewModel::remove_port(const String& group_path, int index)
{
	LullabyNodeGraph updated = graph_;
	const std::vector<LullabyGraphPort*> ports = updated.store_ports(group_path);
	if (!active_layer_ || index < 0 || index >= static_cast<int>(ports.size()))
		return false;
	std::vector<LullabyGraphLink> old;
	for (size_t i : ports[index]->links)
		old.push_back(updated.links[i]);
	ports[index]->anchors.clear(); // dropped by update_ports()
	std::sort(old.begin(), old.end(),
		[](const LullabyGraphLink& a, const LullabyGraphLink& b) { return a.to_port > b.to_port; });
	for (const LullabyGraphLink& l : old)
		updated.remove_link(l.from, l.from_port, l.to, l.to_port, l.kind);

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Remove Port"));
	if (!commit_graph(updated, _("Remove Port"))) {
		group.cancel();
		return false;
	}
	for (const LullabyGraphLink& l : old)
		if (l.kind == "transform")
			nest_node_layer(updated, l.to);
	return true;
}

bool
NodeViewModel::disconnect_wires(const std::vector<NodeViewWire>& wires)
{
	if (!active_layer_ || wires.empty())
		return false;
	LullabyNodeGraph updated = graph_;
	std::vector<LullabyGraphLink> links;
	for (const NodeViewWire& w : wires)
		links.insert(links.end(), w.links.begin(), w.links.end());
	for (const LullabyGraphLink& l : links)
		updated.store_crossed_ports(l);

	const std::vector<LullabyGraphPort*> ports = updated.store_ports(current_group_);
	bool changed = !links.empty();
	for (const NodeViewWire& w : wires) {
		const bool is_output = w.dst_item_id == "__multi_out__";
		if (!is_output && w.src_item_id != "__multi_in__")
			continue;
		const String& item = is_output ? w.src_item_id : w.dst_item_id;
		const int index = is_output ? w.dst_port : w.src_port;
		if (index < 0 || index >= static_cast<int>(ports.size()))
			continue;
		const std::vector<String> nodes = nodes_of_items(std::vector<String>(1, item));
		std::vector<LullabyGraphPort::Anchor> keep;
		for (const LullabyGraphPort::Anchor& a : ports[index]->anchors)
			if (std::find(nodes.begin(), nodes.end(), a.node) == nodes.end()
			 // A node can have more than one input in the port.
			 || (!is_output && item == a.node && a.port != w.dst_port && graph_.find_node(a.node)->type != "composite"))
				keep.push_back(a);
		ports[index]->anchors = keep;
		changed = true;
	}
	if (!changed)
		return false;

	std::sort(links.begin(), links.end(),
		[](const LullabyGraphLink& a, const LullabyGraphLink& b) { return a.to_port > b.to_port; });
	std::vector<String> moved;
	for (const LullabyGraphLink& l : links)
		if (updated.remove_link(l.from, l.from_port, l.to, l.to_port, l.kind) && l.kind == "transform")
			moved.push_back(l.to);

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Disconnect Wire"));
	if (!commit_graph(updated, _("Disconnect Wire"))) {
		group.cancel();
		return false;
	}
	for (const String& id : moved)
		nest_node_layer(updated, id);
	return true;
}

bool
NodeViewModel::set_bends(const NodeViewWire& wire, const std::vector<Point>& points)
{
	if (!active_layer_)
		return false;
	LullabyNodeGraph updated = graph_;
	bool changed = false;
	for (const LullabyGraphLink& w : wire.links)
		for (LullabyGraphLink& l : updated.links) {
			if (l.from != w.from || l.to != w.to || l.to_port != w.to_port || l.kind != w.kind)
				continue;
			if (points.empty())
				l.bends.erase(current_group_);
			else
				l.bends[current_group_] = format_points(points);
			changed = true;
		}
	return changed && commit_graph(updated, _("Bend Wire"));
}

bool
NodeViewModel::set_color(const std::vector<String>& item_ids, const String& color)
{
	if (!active_layer_)
		return false;
	LullabyNodeGraph updated = graph_;
	const NodeViewScene scene = build_scene();
	bool changed = false;
	for (const String& id : item_ids) {
		const NodeViewItem* item = scene.find_item(id);
		if (!item || item->is_port_bar || item->color == color)
			continue;
		changed = true;
		if (!item->is_group_box) {
			updated.find_node(id)->color = color;
			continue;
		}
		updated.set_group_pos(item->group_path, item->x, item->y);
		for (LullabyGraphGroupPos& p : updated.group_positions)
			if (p.path == item->group_path)
				p.color = color;
	}
	return changed && commit_graph(updated, _("Set Node Color"));
}

std::vector<String>
NodeViewModel::nodes_using_layers(const std::vector<Layer::Handle>& layers) const
{
	std::vector<String> ids;
	if (!active_layer_)
		return ids;
	const LayerIndex index = index_layers_of(active_layer_);
	for (const LullabyGraphNode& n : graph_.nodes)
		if (Layer::Handle layer = find_node_layer(index, n))
			if (std::find(layers.begin(), layers.end(), layer) != layers.end())
				ids.push_back(n.id);
	return ids;
}

std::map<Layer::Handle, String>
NodeViewModel::get_layer_colors() const
{
	std::map<Layer::Handle, String> colors;
	if (!active_layer_)
		return colors;
	const LayerIndex index = index_layers_of(active_layer_);
	for (const LullabyGraphNode& n : graph_.nodes)
		if (!n.color.empty())
			if (Layer::Handle layer = find_node_layer(index, n))
				colors.insert(std::make_pair(layer, n.color));
	return colors;
}

std::vector<Layer::Handle>
NodeViewModel::get_unconnected_layers() const
{
	std::vector<Layer::Handle> layers;
	if (!active_layer_ || !graph_.find_node(graph_.output_node_id))
		return layers;
	std::map<String, std::vector<String> > sources;
	for (const LullabyGraphLink& link : graph_.links)
		sources[link.to].push_back(link.from);
	std::set<String> reached = { graph_.output_node_id };
	std::vector<String> queue = { graph_.output_node_id };
	while (!queue.empty()) {
		const String id = queue.back();
		queue.pop_back();
		for (const String& from : sources[id])
			if (reached.insert(from).second)
				queue.push_back(from);
	}
	const LayerIndex index = index_layers_of(active_layer_);
	std::set<Layer::Handle> connected;
	for (const LullabyGraphNode& n : graph_.nodes)
		if (reached.count(n.id))
			if (Layer::Handle layer = find_node_layer(index, n))
				connected.insert(layer);
	for (const LullabyGraphNode& n : graph_.nodes)
		if (!reached.count(n.id))
			if (Layer::Handle layer = find_node_layer(index, n))
				if (connected.insert(layer).second) // once, when two loose nodes share it
					layers.push_back(layer);
	return layers;
}

bool
NodeViewModel::is_effect_layer(const Layer::Handle& layer)
{
	if (!layer)
		return false;
	if (layer->get_name() == "lullaby_node_params")
		return true;
	const Layer::Book::const_iterator entry = Layer::book().find(layer->get_name());
	if (entry == Layer::book().end())
		return false;
	for (const char* category : { "Blurs", "Distortions", "Filters", "Stylize", "Time", "Transform" })
		if (entry->second.category == category)
			return true;
	return false;
}

bool
NodeViewModel::set_node_colors(const std::vector<String>& node_ids, const String& color)
{
	if (!active_layer_)
		return false;
	LullabyNodeGraph updated = graph_;
	bool changed = false;
	for (const String& id : node_ids)
		if (LullabyGraphNode* node = updated.find_node(id)) {
			changed = changed || node->color != color;
			node->color = color;
		}
	return changed && commit_graph(updated, _("Set Node Color"));
}

bool
NodeViewModel::set_animate_with_tools(const std::vector<String>& node_ids, bool on)
{
	if (!active_layer_)
		return false;
	LullabyNodeGraph updated = graph_;
	bool changed = false;
	for (const String& id : node_ids)
		if (LullabyGraphNode* node = updated.find_node(id)) {
			const bool was_on = !node->params.count("animate") || node->params["animate"] != "off";
			if (was_on == on)
				continue;
			if (on)
				node->params.erase("animate");
			else
				node->params["animate"] = "off";
			changed = true;
		}
	return changed && commit_graph(updated, on ? _("Animate Using Animation Tools") : _("Do Not Animate Using Animation Tools"));
}

bool
NodeViewModel::animates_with_tools(const String& node_id) const
{
	const LullabyGraphNode* node = graph_.find_node(node_id);
	if (!node)
		return true;
	const auto it = node->params.find("animate");
	return it == node->params.end() || it->second != "off";
}

bool
NodeViewModel::layer_animates_with_tools(const Layer::Handle& layer)
{
	const Layer::Handle graph_layer = find_graph_layer_of(layer);
	if (!graph_layer || graph_layer == layer)
		return true;
	const String xml = graph_layer->get_param("graph_xml").get(String());
	// Most graphs have no locked node: skip the parse
	if (xml.find("animate") == String::npos)
		return true;
	LullabyNodeGraph graph;
	if (!LullabyNodeGraph::parse_xml(xml, graph))
		return true;
	const LayerIndex index = index_layers_of(graph_layer);
	for (const LullabyGraphNode& n : graph.nodes) {
		const auto it = n.params.find("animate");
		if (it != n.params.end() && it->second == "off" && find_node_layer(index, n) == layer)
			return false;
	}
	return true;
}

int
NodeViewModel::add_backdrop(const NodeViewBackdrop& backdrop)
{
	if (!active_layer_ || backdrop.width <= 0.0 || backdrop.height <= 0.0)
		return -1;
	LullabyNodeGraph updated = graph_;
	LullabyGraphBackdrop b;
	b.group = current_group_;
	b.title = backdrop.title;
	b.description = backdrop.description;
	b.color = backdrop.color;
	b.x = backdrop.x;
	b.y = backdrop.y;
	b.w = backdrop.width;
	b.h = backdrop.height;
	updated.backdrops.push_back(b);
	return commit_graph(updated, _("Add Backdrop")) ? static_cast<int>(graph_.backdrops.size()) - 1 : -1;
}

bool
NodeViewModel::edit_backdrop(int index, const NodeViewBackdrop& backdrop)
{
	if (!active_layer_ || index < 0 || index >= static_cast<int>(graph_.backdrops.size())
	 || backdrop.width <= 0.0 || backdrop.height <= 0.0)
		return false;
	LullabyNodeGraph updated = graph_;
	LullabyGraphBackdrop& b = updated.backdrops[index];
	b.title = backdrop.title;
	b.description = backdrop.description;
	b.color = backdrop.color;
	b.x = backdrop.x;
	b.y = backdrop.y;
	b.w = backdrop.width;
	b.h = backdrop.height;
	return commit_graph(updated, _("Edit Backdrop"));
}

std::vector<String>
NodeViewModel::items_on_backdrop(int index) const
{
	std::vector<String> ids;
	if (index < 0 || index >= static_cast<int>(graph_.backdrops.size()))
		return ids;
	const LullabyGraphBackdrop& b = graph_.backdrops[index];
	for (const NodeViewItem& item : build_scene().items)
		if (!item.is_port_bar && item.x >= b.x && item.x <= b.x + b.w && item.y >= b.y && item.y <= b.y + b.h)
			ids.push_back(item.id);
	return ids;
}

bool
NodeViewModel::move_backdrop(int index, const Vector& offset)
{
	if (!active_layer_ || index < 0 || index >= static_cast<int>(graph_.backdrops.size()) || offset.mag() < 1e-4)
		return false;
	LullabyNodeGraph updated = graph_;
	const LullabyGraphBackdrop outer = graph_.backdrops[index];
	for (LullabyGraphBackdrop& b : updated.backdrops)
		if (b.group == outer.group && b.x >= outer.x && b.y >= outer.y
		 && b.x + b.w <= outer.x + outer.w && b.y + b.h <= outer.y + outer.h) {
			b.x += offset[0];
			b.y += offset[1];
		}
	const NodeViewScene scene = build_scene();
	std::map<String, Point> places;
	for (const String& id : items_on_backdrop(index)) {
		const NodeViewItem* item = scene.find_item(id);
		if (item->is_group_box)
			updated.set_group_pos(item->group_path, item->x, item->y);
		places[id] = Point(item->x, item->y) + offset;
	}
	move_items(updated, places);
	return commit_graph(updated, _("Move Backdrop"));
}

bool
NodeViewModel::remove_backdrop(int index)
{
	if (!active_layer_ || index < 0 || index >= static_cast<int>(graph_.backdrops.size()))
		return false;
	LullabyNodeGraph updated = graph_;
	updated.backdrops.erase(updated.backdrops.begin() + index);
	return commit_graph(updated, _("Delete Backdrop"));
}

bool
NodeViewModel::disconnect_links(std::vector<LullabyGraphLink> links)
{
	if (!active_layer_)
		return false;

	// From the last port down, because a Composite closes the empty ones.
	std::sort(links.begin(), links.end(),
		[](const LullabyGraphLink& a, const LullabyGraphLink& b) { return a.to_port > b.to_port; });
	LullabyNodeGraph updated = graph_;
	std::vector<String> moved;
	bool changed = false;
	for (const LullabyGraphLink& l : links) {
		updated.store_crossed_ports(l);
		if (!updated.remove_link(l.from, l.from_port, l.to, l.to_port, l.kind))
			continue;
		changed = true;
		if (l.kind == "transform")
			moved.push_back(l.to);
	}
	if (!changed)
		return false;

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Disconnect Wire"));
	if (!commit_graph(updated, _("Disconnect Wire"))) {
		group.cancel();
		return false;
	}
	for (const String& id : moved)
		nest_node_layer(updated, id);
	return true;
}

bool
NodeViewModel::can_insert(const String& node_id, const LullabyGraphLink& link) const
{
	const LullabyGraphNode* n = graph_.find_node(node_id);
	if (!n || link.from == node_id || link.to == node_id)
		return false;
	if (link.kind == "transform")
		return n->type == "peg" || n->type == "deformer" || n->type == "retime_transform" || n->type == "loop_transform";
	if (n->type == "composite" || n->type == "auto_patch")
		return graph_.outgoing_links(node_id, "image").empty();
	return n->type == "cutter" || n->type == "effect" || n->type == "apply_peg" || n->type == "art_layer";
}

bool
NodeViewModel::rewire_node(const String& node_id, const Point& position, const LullabyGraphLink* link)
{
	const LullabyGraphNode* n = graph_.find_node(node_id);
	if (!active_layer_ || !n || (link && !can_insert(node_id, *link)))
		return false;

	LullabyNodeGraph updated = graph_;
	const String type = n->type;
	const bool image = type == "cutter" || type == "effect" || type == "apply_peg" || type == "art_layer";
	std::vector<String> moved;
	std::vector<LullabyGraphLink> same_wire;
	if (link)
		for (const NodeViewWire& w : build_scene().wires)
			for (const LullabyGraphLink& l : w.links)
				if (l.from == link->from && l.to == link->to && l.to_port == link->to_port && l.kind == link->kind)
					same_wire = w.links;
	if (image || has_transform(*n)) {
		// The matte and the Peg of an Apply-Peg stay with the node.
		bypass_image(updated, node_id);
		if (has_transform(*n)) {
			moved = bypass_transform(updated, node_id);
			moved.push_back(node_id);
		}
		const std::vector<LullabyGraphLink> links = updated.links;
		for (std::vector<LullabyGraphLink>::const_reverse_iterator l = links.rbegin(); l != links.rend(); ++l)
			if ((l->to == node_id && l->to_port == 0 && (l->kind == "image") == image)
			 || l->from == node_id) {
				// Look again, because a Composite may have moved its ports.
				for (const LullabyGraphLink& now : updated.incoming_links(l->to, l->kind))
					if (now.from == l->from && (l->from == node_id || now.to_port == 0)) {
						updated.remove_link(now.from, now.from_port, now.to, now.to_port, now.kind);
						break;
					}
			}
	}

	if (link) {
		LullabyGraphLink* target = nullptr;
		for (LullabyGraphLink& l : updated.links)
			if (l.from == link->from && l.to == link->to && l.kind == link->kind
			 && (!target || l.to_port == link->to_port))
				target = &l;
		if (!target)
			return false;
		target->from = node_id;
		target->from_port = 0;
		target->bends.clear();
		// The other links of the same port go through the node too.
		for (const LullabyGraphLink& l : same_wire)
			for (LullabyGraphLink& other : updated.links)
				if ((l.to != link->to || l.to_port != link->to_port)
				 && other.from == l.from && other.to == l.to && other.kind == l.kind) {
					other.from = node_id;
					other.bends.clear();
					if (other.kind == "transform")
						moved.push_back(other.to);
				}
		if (!updated.add_link({ link->from, link->from_port, node_id, type == "composite" ? -1 : 0, link->kind }))
			return false;
		if (link->kind == "transform")
			moved.push_back(link->to);
	}
	LullabyGraphNode* changed = updated.find_node(node_id);
	changed->x = position[0];
	changed->y = position[1];

	const String label = link ? _("Insert Node") : _("Detach Node");
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), label);
	if (!commit_graph(updated, label)) {
		group.cancel();
		return false;
	}
	for (const String& id : moved)
		nest_node_layer(updated, id);
	return true;
}

String
NodeViewModel::add_node_on_link(
	const String& type, const String& name, Real x, Real y, const String& effect_type, const LullabyGraphLink& link )
{
	if (!canvas_interface_ || type == "drawing" || type == "display" || (type == "peg" || type == "retime_transform" || type == "loop_transform") != (link.kind == "transform"))
		return String();
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Insert Node"));
	const String id = add_node(type, name, x, y, effect_type);
	const LullabyGraphNode* n = graph_.find_node(id);
	if (!n || !rewire_node(id, Point(n->x, n->y), &link)) {
		group.cancel();
		reload();
		return String();
	}
	return id;
}

String
NodeViewModel::add_composite(const std::vector<String>& node_ids)
{
	if (!active_layer_)
		return String();
	std::vector<const LullabyGraphNode*> sources;
	for (const String& id : node_ids)
		if (const LullabyGraphNode* n = graph_.find_node(id))
			if (node_accepts_image_out(*n))
				sources.push_back(n);
	if (sources.empty())
		return String();

	// Composite that all of them go to. The ones of a joint show nothing by themselves.
	String shared;
	for (const LullabyGraphLink& l : graph_.outgoing_links(sources.front()->id, "image")) {
		const LullabyGraphNode* dst = graph_.find_node(l.to);
		bool good = dst && dst->type == "composite";
		for (const LullabyGraphLink& out : graph_.outgoing_links(l.to, "image")) {
			const LullabyGraphNode* next = graph_.find_node(out.to);
			good = good && !(next && next->type == "auto_patch");
		}
		for (const LullabyGraphNode* n : sources) {
			bool linked = false;
			for (const LullabyGraphLink& out : graph_.outgoing_links(n->id, "image"))
				linked = linked || out.to == l.to;
			good = good && linked && n->id != l.to;
		}
		if (good) {
			shared = l.to;
			break;
		}
	}

	LullabyNodeGraph updated = graph_;
	LullabyGraphNode node;
	node.type = "composite";
	node.mode = synfigapp::Main::settings().get_value("nodeview.default_pass_through_composite", true) ? "passthrough" : "bitmap";
	node.id = node.name = updated.make_unique_id("Composite");
	node.group = current_group_;
	std::sort(sources.begin(), sources.end(),
		[](const LullabyGraphNode* a, const LullabyGraphNode* b) { return a->x < b->x; });
	node.y = sources.front()->y;
	for (const LullabyGraphNode* n : sources) {
		node.x += n->x/Real(sources.size());
		node.y = std::max(node.y, n->y + 60.0);
	}
	if (!updated.add_node(node))
		return String();
	find_free_place(updated, node.id);

	if (shared.empty()) {
		for (const LullabyGraphNode* n : sources)
			updated.add_link({ n->id, 0, node.id, -1, "image" });
	} else {
		std::set<String> ids;
		for (const LullabyGraphNode* n : sources)
			ids.insert(n->id);
		int port = 0;
		std::vector<LullabyGraphLink> old;
		for (const LullabyGraphLink& l : graph_.incoming_links(shared, "image"))
			if (ids.count(l.from)) {
				updated.add_link({ l.from, l.from_port, node.id, -1, "image" });
				old.push_back(l);
				port = l.to_port + 1;
			}
		updated.add_link({ node.id, 0, shared, port, "image" });
		for (std::vector<LullabyGraphLink>::const_reverse_iterator l = old.rbegin(); l != old.rend(); ++l)
			updated.remove_link(l->from, l->from_port, l->to, l->to_port, l->kind);
	}
	return commit_graph(updated, _("Add Composite")) ? node.id : String();
}

std::vector<String>
NodeViewModel::nodes_of_items(const std::vector<String>& item_ids) const
{
	std::vector<String> ids;
	std::set<String> seen;
	for (const String& item : item_ids) {
		const bool box = item.compare(0, 8, "__grp__:") == 0;
		for (const LullabyGraphNode& n : graph_.nodes)
			if ((box ? is_inside_group(n.group, item.substr(8)) : n.id == item) && seen.insert(n.id).second)
				ids.push_back(n.id);
	}
	return ids;
}

std::vector<String>
NodeViewModel::copy_items(const std::vector<String>& item_ids, CopyMode mode)
{
	std::vector<String> items;
	if (!active_layer_ || !canvas_interface_)
		return items;

	// 1. What to copy, and the new name of each group box.
	std::set<String> chosen;
	for (const String& id : nodes_of_items(item_ids)) {
		if (graph_.find_node(id)->type == "display")
			continue;
		chosen.insert(id);
		if (mode == COPY_MIRROR)
			for (const LullabyGraphNode* up = graph_.find_node(transform_parent(graph_, id));
			     up && up->type == "deformer" && chosen.insert(up->id).second;
			     up = graph_.find_node(transform_parent(graph_, up->id)));
	}
	if (chosen.empty())
		return items;

	std::map<String, String> new_groups;
	std::vector<String> taken = graph_.list_groups();
	for (const String& item : item_ids) {
		if (item.compare(0, 8, "__grp__:") != 0)
			continue;
		const String path = item.substr(8);
		const String base = (current_group_.empty() ? String() : current_group_ + "/") + group_leaf_name(path);
		String name;
		for (int i = 1; name.empty() || std::find(taken.begin(), taken.end(), name) != taken.end(); ++i)
			name = base + "_" + std::to_string(i);
		taken.push_back(name);
		new_groups[path] = name;
	}
	auto group_of = [&](const String& group, bool& in_box) {
		for (const auto& entry : new_groups)
			if (is_inside_group(group, entry.first)) {
				in_box = true;
				return entry.second + group.substr(entry.first.size());
			}
		in_box = false;
		return current_group_;
	};

	// 2. Nodes. All of them get the same number.
	const LayerIndex index = index_layers_of(active_layer_);
	String suffix;
	for (int i = 1; suffix.empty(); ++i) {
		suffix = "_" + std::to_string(i);
		for (const String& id : chosen)
			if (graph_.find_node(id + suffix) || index.count(id + suffix)) {
				suffix.clear();
				break;
			}
	}
	LullabyNodeGraph updated = graph_;
	std::map<Layer::Handle, String> new_layers;
	std::set<Layer::Handle> node_layers;
	std::vector<String> outside; // copies that are not inside a box
	for (const LullabyGraphNode& n : graph_.nodes) {
		Layer::Handle layer = find_node_layer(index, n);
		if (layer)
			node_layers.insert(layer);
		if (!chosen.count(n.id))
			continue;
		LullabyGraphNode copy = n;
		copy.id += suffix;
		copy.name += suffix;
		bool in_box = false;
		copy.group = group_of(n.group, in_box);
		if (layer) {
			if (mode == COPY_CLONE && n.type == "drawing")
				copy.layer = layer->get_description();
			else
				copy.layer = new_layers.insert(std::make_pair(layer, copy.id)).first->second;
		}
		updated.nodes.push_back(copy);
		if (!in_box) {
			outside.push_back(copy.id);
			items.push_back(copy.id);
		}
	}
	for (const LullabyGraphBackdrop& b : graph_.backdrops) {
		bool in_box = false;
		LullabyGraphBackdrop copy = b;
		copy.group = group_of(b.group, in_box);
		if (in_box)
			updated.backdrops.push_back(copy);
	}

	for (const LullabyGraphPort& p : graph_.ports) {
		bool in_box = false;
		LullabyGraphPort copy = p;
		copy.group = group_of(p.group, in_box);
		for (LullabyGraphPort::Anchor& a : copy.anchors)
			a.node += suffix;
		if (chosen.count(p.from))
			copy.from += suffix;
		if (in_box)
			updated.ports.push_back(copy);
	}

	// 3. Place the copies beside the originals.
	std::map<String, Point> boxes;
	for (const auto& entry : new_groups) {
		Point center;
		int count = 0;
		for (const LullabyGraphNode& n : graph_.nodes)
			if (is_inside_group(n.group, entry.first)) {
				center += Point(n.x, n.y);
				++count;
			}
		const LullabyGraphGroupPos* pos = graph_.find_group_pos(entry.first);
		boxes[entry.second] = pos ? Point(pos->x, pos->y) : center/Real(std::max(1, count));
		items.push_back("__grp__:" + entry.second);
	}
	for (const LullabyGraphGroupPos& p : graph_.group_positions) {
		bool in_box = false;
		const String path = group_of(p.path, in_box);
		if (in_box && !boxes.count(path))
			updated.set_group_pos(path, p.x, p.y);
	}
	std::vector<Point> places, others;
	for (const String& id : outside)
		places.push_back(Point(updated.find_node(id)->x, updated.find_node(id)->y));
	for (const auto& entry : boxes)
		places.push_back(entry.second);
	for (const LullabyGraphNode& n : graph_.nodes)
		if (n.group == current_group_)
			others.push_back(Point(n.x, n.y));
	for (const LullabyGraphGroupPos& p : graph_.group_positions)
		others.push_back(Point(p.x, p.y));
	Real shift = 0.0;
	for (bool covers = true; covers; ) {
		shift += 130.0;
		covers = false;
		for (const Point& a : places)
			for (const Point& b : others)
				covers = covers || (std::fabs(a[0] + shift - b[0]) < 120.0 && std::fabs(a[1] - b[1]) < 30.0);
	}
	for (const String& id : outside)
		updated.find_node(id)->x += shift;
	for (const auto& entry : boxes)
		updated.set_group_pos(entry.first, entry.second[0] + shift, entry.second[1]);

	// 4. Wires. Copies keep the Pegs and mattes of the originals and go to the same Composites, right in front.
	std::map<String, std::vector<String> > flipped; // parent -> copies that hang from it
	for (const LullabyGraphLink& l : graph_.links) {
		const bool from = chosen.count(l.from), to = chosen.count(l.to);
		if (from && to) {
			updated.links.push_back({ l.from + suffix, l.from_port, l.to + suffix, l.to_port, l.kind });
			for (const auto& b : l.bends) {
				bool in_box = false;
				const String path = group_of(b.first, in_box);
				if (in_box)
					updated.links.back().bends[path] = b.second;
			}
		}
		else if (to && (l.kind == "transform" || l.to_port == 1) && graph_.find_node(l.to)->type != "composite")
			updated.links.push_back({ l.from, l.from_port, l.to + suffix, l.to_port, l.kind });
	}
	for (const LullabyGraphNode& n : graph_.nodes) {
		if (n.type != "composite" || chosen.count(n.id))
			continue;
		std::vector<String> sources;
		int port = 0;
		for (const LullabyGraphLink& l : graph_.incoming_links(n.id, "image"))
			if (chosen.count(l.from)) {
				sources.push_back(l.from + suffix);
				port = l.to_port + 1;
			}
		for (const String& id : sources)
			updated.add_link({ id, 0, n.id, port++, "image" });
	}

	std::vector<String> pegs;
	if (mode == COPY_MIRROR) {
		for (const String& id : chosen) {
			const String parent = transform_parent(graph_, id);
			if (has_transform(*graph_.find_node(id)) && !chosen.count(parent))
				flipped[parent].push_back(id + suffix);
		}
		for (const auto& entry : flipped) {
			const LullabyGraphNode* first = updated.find_node(entry.second.front());
			LullabyGraphNode peg;
			peg.type = "peg";
			for (int i = 1; peg.id.empty() || updated.find_node(peg.id) || index.count(peg.id); ++i)
				peg.id = "Mirror-P_" + std::to_string(i);
			peg.name = peg.layer = peg.id;
			peg.group = first->group;
			peg.x = first->x;
			peg.y = first->y - 60.0;
			updated.nodes.push_back(peg);
			find_free_place(updated, peg.id);
			for (const String& id : entry.second)
				updated.add_link({ peg.id, 0, id, 0, "transform" });
			if (!entry.first.empty())
				updated.add_link({ entry.first, 0, peg.id, 0, "transform" });
			pegs.push_back(peg.id);
			if (peg.group == current_group_)
				items.push_back(peg.id);
		}
	}

	// 5. Layers. A Peg takes along only what is copied too.
	std::vector<Layer::Handle> pending, copies;
	std::function<void(const Canvas::Handle&)> find_tops = [&](const Canvas::Handle& canvas) {
		if (!canvas)
			return;
		for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
			if (new_layers.count(*it))
				pending.push_back(*it);
			else
				find_tops(peg_canvas(*it));
		}
	};
	const GUID guid; // the same for all, so that values linked between the copies stay linked
	std::function<bool(const Layer::Handle&, const Layer::Handle&)> finish = [&](const Layer::Handle& layer, const Layer::Handle& copy) {
		std::map<Layer::Handle, String>::const_iterator found = new_layers.find(layer);
		if (found != new_layers.end())
			copy->set_description(found->second);
		Canvas::Handle from = peg_canvas(layer), to = peg_canvas(copy);
		if (!from || !to || from == to)
			return true;
		const std::vector<Layer::Handle> a(from->begin(), from->end()), b(to->begin(), to->end());
		if (a.size() != b.size())
			return false;
		for (size_t i = 0; i < a.size(); ++i) {
			if (node_layers.count(a[i]) && !new_layers.count(a[i])) {
				to->erase(std::find(to->begin(), to->end(), b[i]));
				find_tops(peg_canvas(a[i]));
			} else if (!finish(a[i], b[i])) {
				return false;
			}
		}
		return true;
	};
	find_tops(get_layers_canvas());
	for (size_t i = 0; i < pending.size(); ++i) {
		const Layer::Handle layer = pending[i];
		Layer::Handle copy = layer->clone(layer->get_canvas(), guid);
		if (!copy || !finish(layer, copy))
			return std::vector<String>();
		copy->set_canvas(layer->get_canvas());
		copies.push_back(copy);
	}

	const String label = mode == COPY_CLONE ? _("Paste Nodes") : mode == COPY_MIRROR ? _("Duplicate Mirrored") : _("Duplicate Nodes");
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), label);
	bool ok = true;
	for (const Layer::Handle& copy : copies)
		ok = ok && canvas_interface_->layer_add_action(copy);
	Transformation flip;
	flip.scale = Vector(-1.0, 1.0);
	for (const String& id : pegs) {
		Layer::Handle layer = ok ? create_node_layer("peg", id) : Layer::Handle();
		ok = layer && canvas_interface_->change_value(ValueDesc(layer, "transformation"), ValueBase(flip));
	}
	if (!ok || updated.has_cycle() || !commit_graph(updated, label)) {
		group.cancel();
		reload();
		return std::vector<String>();
	}
	for (const String& id : pegs)
		nest_node_layer(updated, id);
	for (const String& id : chosen)
		if (has_transform(*graph_.find_node(id + suffix)))
			nest_node_layer(updated, id + suffix);
	return items;
}

std::vector<String>
NodeViewModel::paste_special_items(const std::vector<String>& item_ids, CopyMode mode, bool keep_keyframes)
{
	if (!canvas_interface_ || item_ids.empty())
		return std::vector<String>();
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Paste Special in Node View"));
	const std::vector<String> created = copy_items(item_ids, mode);
	if (created.empty()) {
		group.cancel();
		return created;
	}
	if (!keep_keyframes) {
		LayerKeys::LayerList layers;
		for (const String& node_id : nodes_of_items(created)) {
			if (Layer::Handle l = find_layer_for_node(node_id))
				layers.push_back(l);
		}
		if (!layers.empty())
			LayerKeys::clear_values(canvas_interface_, layers, canvas_interface_->get_time());
	}
	return created;
}

bool
NodeViewModel::reorder_composite_input(
	const String& composite_id,
	int from_index,
	int to_index )
{
	if (!active_layer_)
		return false;

	LullabyNodeGraph updated = graph_;
	if (!updated.reorder_composite_port(composite_id, from_index, to_index))
		return false;

	return commit_graph(updated, _("Reorder Composite Ports"));
}

bool
NodeViewModel::toggle_node_enabled(const String& node_id)
{
	if (!active_layer_)
		return false;

	LullabyNodeGraph updated = graph_;
	LullabyGraphNode* n = updated.find_node(node_id);
	if (!n)
		return false;
	n->enabled = !n->enabled;
	return commit_graph(updated, _("Toggle Node Enabled"));
}

bool
NodeViewModel::set_nodes_enabled(const std::vector<String>& item_ids, bool enabled)
{
	if (!active_layer_ || item_ids.empty())
		return false;

	LullabyNodeGraph updated = graph_;
	bool changed = false;
	const std::vector<String> ids = nodes_of_items(item_ids);
	for (size_t i = 0; i < ids.size(); ++i) {
		LullabyGraphNode* n = updated.find_node(ids[i]);
		if (!n || n->type == "display")
			continue;
		if (n->enabled != enabled) {
			n->enabled = enabled;
			changed = true;
		}
	}
	return changed && commit_graph(updated, enabled ? _("Enable Node(s)") : _("Disable Node(s)"));
}

bool
NodeViewModel::set_all_nodes_enabled(bool enabled)
{
	if (!active_layer_)
		return false;

	LullabyNodeGraph updated = graph_;
	bool changed = false;
	for (size_t i = 0; i < updated.nodes.size(); ++i) {
		LullabyGraphNode& n = updated.nodes[i];
		if (n.type == "display")
			continue;
		if (n.enabled != enabled) {
			n.enabled = enabled;
			changed = true;
		}
	}
	return changed && commit_graph(updated, enabled ? _("Enable All Nodes") : _("Disable All Nodes"));
}

bool
NodeViewModel::disable_other_nodes(const std::vector<String>& keep_item_ids)
{
	if (!active_layer_ || keep_item_ids.empty())
		return false;

	const std::vector<String> keep_vec = nodes_of_items(keep_item_ids);
	std::set<String> keep(keep_vec.begin(), keep_vec.end());
	if (keep.empty())
		return false;

	LullabyNodeGraph updated = graph_;
	bool changed = false;
	for (size_t i = 0; i < updated.nodes.size(); ++i) {
		LullabyGraphNode& n = updated.nodes[i];
		if (n.type == "display" || n.type == "write" || n.type == "composite"
		 || n.type == "waypoint" || n.type == "note" || n.type == "camera")
			continue;
		const bool want = keep.count(n.id) > 0;
		if (n.enabled != want) {
			n.enabled = want;
			changed = true;
		}
	}
	return changed && commit_graph(updated, _("Disable All Other Nodes"));
}

bool
NodeViewModel::toggle_composite_mode(const String& node_id)
{
	if (!active_layer_)
		return false;

	LullabyNodeGraph updated = graph_;
	LullabyGraphNode* n = updated.find_node(node_id);
	if (!n || n->type != "composite")
		return false;
	if (n->mode == "passthrough" || n->mode.empty())
		n->mode = "bitmap";
	else if (n->mode == "bitmap")
		n->mode = "seamless_bitmap";
	else
		n->mode = "passthrough";
	return commit_graph(updated, _("Toggle Composite Mode"));
}

bool
NodeViewModel::set_composite_mode(const std::vector<String>& item_ids, const String& mode)
{
	if (!active_layer_ || item_ids.empty())
		return false;
	if (mode != "passthrough" && mode != "bitmap" && mode != "seamless_bitmap")
		return false;

	LullabyNodeGraph updated = graph_;
	bool changed = false;
	const std::vector<String> ids = nodes_of_items(item_ids);
	for (size_t i = 0; i < ids.size(); ++i) {
		LullabyGraphNode* n = updated.find_node(ids[i]);
		if (!n || n->type != "composite")
			continue;
		if (n->mode != mode) {
			n->mode = mode;
			changed = true;
		}
	}
	return changed && commit_graph(updated, _("Set Composite Mode"));
}

std::vector<String>
NodeViewModel::add_parent_peg(const std::vector<String>& item_ids, bool one_per_node)
{
	std::vector<String> created;
	if (!active_layer_ || !canvas_interface_)
		return created;

	std::vector<String> targets;
	const std::vector<String> ids = nodes_of_items(item_ids);
	for (size_t i = 0; i < ids.size(); ++i) {
		const LullabyGraphNode* n = graph_.find_node(ids[i]);
		if (n && has_transform(*n) && n->type != "waypoint")
			targets.push_back(n->id);
	}
	if (targets.empty())
		return created;

	Action::PassiveGrouper group(
		canvas_interface_->get_instance().get(),
		one_per_node ? _("Add Parent Peg to Each") : _("Add Parent Peg") );

	if (one_per_node || targets.size() == 1) {
		for (size_t i = 0; i < targets.size(); ++i) {
			const LullabyGraphNode* n = graph_.find_node(targets[i]);
			if (!n)
				continue;
			const String peg_name = n->name + "-P";
			const String peg_id = add_node("peg", peg_name, n->x, n->y - 60.0, String(), String(), n->id);
			if (!peg_id.empty())
				created.push_back(peg_id);
		}
		if (created.empty())
			group.cancel();
		return created;
	}

	// Shared parent Peg above all selected transformable nodes (Ctrl+P).
	std::vector<String> top_targets;
	std::set<String> seen_top;
	for (size_t i = 0; i < targets.size(); ++i) {
		const LullabyGraphNode* target = graph_.find_node(targets[i]);
		if (!target)
			continue;
		for (const LullabyGraphNode* up = graph_.find_node(transform_parent(graph_, target->id));
		     up && up->type == "deformer";
		     up = graph_.find_node(transform_parent(graph_, target->id)))
			target = up;
		if (seen_top.insert(target->id).second)
			top_targets.push_back(target->id);
	}
	if (top_targets.empty()) {
		group.cancel();
		return created;
	}

	String common_parent = transform_parent(graph_, top_targets.front());
	for (size_t i = 1; i < top_targets.size() && !common_parent.empty(); ++i) {
		if (transform_parent(graph_, top_targets[i]) != common_parent)
			common_parent.clear();
	}

	LullabyNodeGraph updated = graph_;
	LullabyGraphNode peg;
	peg.type = "peg";
	const String base_name = "Peg";
	peg.id = updated.make_unique_id(base_name);
	const LayerIndex index = index_layers_of(active_layer_);
	for (int k = 1; index.count(peg.id) || updated.find_node(peg.id); ++k)
		peg.id = base_name + "_" + std::to_string(k);
	peg.name = peg.layer = peg.id;
	peg.group = current_group_;

	Real sum_x = 0.0;
	Real min_y = 1e9;
	for (size_t i = 0; i < top_targets.size(); ++i) {
		const LullabyGraphNode* n = updated.find_node(top_targets[i]);
		if (!n)
			continue;
		sum_x += n->x;
		if (n->y < min_y)
			min_y = n->y;
	}
	peg.x = sum_x / static_cast<Real>(top_targets.size());
	peg.y = min_y - 64.0;

	if (!updated.add_node(peg)) {
		group.cancel();
		return created;
	}
	find_free_place(updated, peg.id);

	for (size_t i = 0; i < top_targets.size(); ++i) {
		const std::vector<LullabyGraphLink> inc = updated.incoming_links(top_targets[i], "transform");
		for (size_t k = 0; k < inc.size(); ++k)
			updated.remove_link(inc[k].from, inc[k].from_port, inc[k].to, inc[k].to_port, inc[k].kind);
		updated.add_link({ peg.id, 0, top_targets[i], 0, "transform" });
	}
	if (!common_parent.empty())
		updated.add_link({ common_parent, 0, peg.id, 0, "transform" });

	if (updated.has_cycle() || !create_node_layer("peg", peg.id) || !commit_graph(updated, _("Add Parent Peg"))) {
		group.cancel();
		reload();
		return created;
	}
	nest_node_layer(updated, peg.id);
	for (size_t i = 0; i < top_targets.size(); ++i)
		nest_node_layer(updated, top_targets[i]);
	created.push_back(peg.id);
	return created;
}

bool
NodeViewModel::connect_selected_to_target(const std::vector<String>& item_ids, const String& target_id, bool as_parent)
{
	if (!active_layer_ || item_ids.empty() || target_id.empty())
		return false;
	const LullabyGraphNode* target = graph_.find_node(target_id);
	if (!target)
		return false;

	std::vector<const LullabyGraphNode*> sources;
	const std::vector<String> ids = nodes_of_items(item_ids);
	for (size_t i = 0; i < ids.size(); ++i) {
		if (ids[i] == target_id)
			continue;
		if (const LullabyGraphNode* n = graph_.find_node(ids[i]))
			sources.push_back(n);
	}
	if (sources.empty())
		return false;

	std::stable_sort(sources.begin(), sources.end(),
		[](const LullabyGraphNode* a, const LullabyGraphNode* b) { return a->x < b->x; });

	std::vector<LullabyGraphLink> links;
	if (as_parent) {
		if (!node_accepts_transform_out(*target))
			return false;
		for (size_t i = 0; i < sources.size(); ++i) {
			if (node_accepts_transform_in(*sources[i]))
				links.push_back({ target_id, 0, sources[i]->id, 0, "transform" });
		}
	} else if (node_accepts_image_in(*target)) {
		const int to_port = (target->type == "composite") ? -1 : 0;
		for (size_t i = 0; i < sources.size(); ++i) {
			if (node_accepts_image_out(*sources[i])) {
				links.push_back({ sources[i]->id, 0, target_id, to_port, "image" });
				if (target->type != "composite")
					break;
			}
		}
	} else if (node_accepts_transform_in(*target)) {
		for (size_t i = 0; i < sources.size(); ++i) {
			if (node_accepts_transform_out(*sources[i])) {
				links.push_back({ sources[i]->id, 0, target_id, 0, "transform" });
				break;
			}
		}
	}
	return !links.empty() && connect_links(links);
}

bool
NodeViewModel::group_selection_with_composite(const std::vector<String>& item_ids, const String& group_name)
{
	if (!active_layer_ || !canvas_interface_ || item_ids.empty())
		return false;

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Group Selection With Composite"));
	std::vector<String> image_nodes;
	for (size_t i = 0; i < item_ids.size(); ++i) {
		if (item_ids[i].compare(0, 8, "__grp__:") == 0)
			continue;
		const LullabyGraphNode* n = graph_.find_node(item_ids[i]);
		if (n && node_accepts_image_out(*n))
			image_nodes.push_back(n->id);
	}

	std::vector<String> all_items = item_ids;
	if (!image_nodes.empty()) {
		const bool already_single_comp = (image_nodes.size() == 1
			&& graph_.find_node(image_nodes.front())
			&& graph_.find_node(image_nodes.front())->type == "composite");
		if (!already_single_comp) {
			const String comp_id = add_composite(image_nodes);
			if (!comp_id.empty())
				all_items.push_back(comp_id);
		}
	}

	if (!group_selection(all_items, group_name)) {
		group.cancel();
		reload();
		return false;
	}
	return true;
}

bool
NodeViewModel::move_items_to_group(const std::vector<String>& item_ids, const String& target_group)
{
	if (!active_layer_ || item_ids.empty())
		return false;

	LullabyNodeGraph updated = graph_;
	bool changed = false;
	std::set<String> moved_nodes;
	std::map<String, String> old_group_of;

	for (size_t i = 0; i < item_ids.size(); ++i) {
		const String& id = item_ids[i];
		if (id.compare(0, 8, "__grp__:") == 0) {
			const String path = id.substr(8);
			if (is_inside_group(target_group, path))
				continue; // cannot move a group into itself or its descendant
			const String new_path = target_group.empty()
				? group_leaf_name(path)
				: (target_group + "/" + group_leaf_name(path));
			if (new_path == path)
				continue;
			if (updated.move_group(path, new_path)) {
				changed = true;
				for (size_t k = 0; k < updated.nodes.size(); ++k) {
					if (is_inside_group(updated.nodes[k].group, new_path))
						moved_nodes.insert(updated.nodes[k].id);
				}
			}
		} else {
			LullabyGraphNode* n = updated.find_node(id);
			if (!n || n->group == target_group || n->type == "display")
				continue;
			old_group_of[n->id] = n->group;
			n->group = target_group;
			moved_nodes.insert(n->id);
			changed = true;
		}
	}
	if (!changed)
		return false;

	for (size_t i = 0; i < updated.links.size(); ++i) {
		LullabyGraphLink& l = updated.links[i];
		if (moved_nodes.count(l.from) && moved_nodes.count(l.to)) {
			const std::map<String, String>::const_iterator og = old_group_of.find(l.from);
			if (og != old_group_of.end()) {
				std::map<String, String>::iterator bit = l.bends.find(og->second);
				if (bit != l.bends.end()) {
					l.bends[target_group] = bit->second;
					l.bends.erase(bit);
				}
			}
		}
	}

	return commit_graph(updated, _("Move Nodes Between Groups"));
}

bool
NodeViewModel::move_items_to_parent_group(const std::vector<String>& item_ids)
{
	if (current_group_.empty())
		return false;
	const size_t slash = current_group_.rfind('/');
	const String parent = (slash == String::npos) ? String() : current_group_.substr(0, slash);
	return move_items_to_group(item_ids, parent);
}

bool
NodeViewModel::move_backdrop_only(int index, const Vector& offset)
{
	if (!active_layer_ || index < 0 || index >= static_cast<int>(graph_.backdrops.size()) || offset.mag() < 1e-4)
		return false;
	LullabyNodeGraph updated = graph_;
	updated.backdrops[index].x += offset[0];
	updated.backdrops[index].y += offset[1];
	return commit_graph(updated, _("Move Backdrop"));
}

bool
NodeViewModel::remove_backdrop_with_contents(int index)
{
	if (!active_layer_ || !canvas_interface_ || index < 0 || index >= static_cast<int>(graph_.backdrops.size()))
		return false;

	const std::vector<String> contents = nodes_of_items(items_on_backdrop(index));
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Delete Backdrop and Contents"));
	if (!remove_backdrop(index)) {
		group.cancel();
		return false;
	}
	if (!contents.empty())
		remove_nodes(contents);
	return true;
}

int
NodeViewModel::copy_backdrop(int index, bool with_contents, const Vector& offset)
{
	if (!active_layer_ || !canvas_interface_ || index < 0 || index >= static_cast<int>(graph_.backdrops.size()))
		return -1;

	const LullabyGraphBackdrop orig = graph_.backdrops[index];
	const std::vector<String> items = with_contents ? items_on_backdrop(index) : std::vector<String>();
	const NodeViewScene before_scene = build_scene();

	Real orig_min_x = 1e9, orig_min_y = 1e9;
	for (size_t i = 0; i < items.size(); ++i) {
		if (const NodeViewItem* it = before_scene.find_item(items[i])) {
			if (it->x < orig_min_x) orig_min_x = it->x;
			if (it->y < orig_min_y) orig_min_y = it->y;
		}
	}

	Action::PassiveGrouper group(
		canvas_interface_->get_instance().get(),
		with_contents ? _("Copy Backdrop with Contents") : _("Copy Backdrop") );

	if (with_contents && !items.empty()) {
		const std::vector<String> created = copy_items(items, COPY_DUPLICATE);
		if (!created.empty()) {
			const NodeViewScene after_scene = build_scene();
			Real new_min_x = 1e9, new_min_y = 1e9;
			for (size_t i = 0; i < created.size(); ++i) {
				if (const NodeViewItem* it = after_scene.find_item(created[i])) {
					if (it->x < new_min_x) new_min_x = it->x;
					if (it->y < new_min_y) new_min_y = it->y;
				}
			}
			if (orig_min_x < 1e8 && new_min_x < 1e8) {
				const Vector shift((orig_min_x + offset[0]) - new_min_x, (orig_min_y + offset[1]) - new_min_y);
				if (shift.mag() > 1e-4) {
					std::map<String, Point> places;
					for (size_t i = 0; i < created.size(); ++i) {
						if (const NodeViewItem* it = after_scene.find_item(created[i]))
							places[created[i]] = Point(it->x, it->y) + shift;
					}
					move_nodes(places);
				}
			}
		}
	}

	NodeViewBackdrop bd;
	bd.title = orig.title;
	bd.description = orig.description;
	bd.color = orig.color;
	bd.x = orig.x + offset[0];
	bd.y = orig.y + offset[1];
	bd.width = orig.w;
	bd.height = orig.h;
	const int new_idx = add_backdrop(bd);
	if (new_idx < 0)
		group.cancel();
	return new_idx;
}

String
NodeViewModel::split_wire_at_waypoint(const LullabyGraphLink& link, const Point& pos)
{
	if (!active_layer_)
		return String();

	LullabyNodeGraph updated = graph_;
	LullabyGraphLink* target = nullptr;
	for (size_t i = 0; i < updated.links.size(); ++i) {
		LullabyGraphLink& l = updated.links[i];
		if (l.from == link.from && l.from_port == link.from_port
		 && l.to == link.to && l.to_port == link.to_port && l.kind == link.kind) {
			target = &l;
			break;
		}
	}
	if (!target)
		return String();

	LullabyGraphNode wp;
	wp.type = "waypoint";
	wp.id = wp.name = updated.make_unique_id("Waypoint");
	wp.group = current_group_;
	wp.x = pos[0];
	wp.y = pos[1];
	if (!updated.add_node(wp))
		return String();

	const String orig_from = target->from;
	const int orig_from_port = target->from_port;
	const String orig_kind = target->kind;
	target->from = wp.id;
	target->from_port = 0;
	target->bends.clear();

	if (!updated.add_link({ orig_from, orig_from_port, wp.id, 0, orig_kind }))
		return String();

	return commit_graph(updated, _("Insert Cable Waypoint")) ? wp.id : String();
}

bool
NodeViewModel::nudge_bends(const std::vector<std::pair<NodeViewWire, int> >& bends, const Vector& delta)
{
	if (!active_layer_ || bends.empty() || delta.mag() < 1e-4)
		return false;

	LullabyNodeGraph updated = graph_;
	std::set<std::pair<size_t, int> > done;
	bool changed = false;
	for (size_t bi = 0; bi < bends.size(); ++bi) {
		const NodeViewWire& wire = bends[bi].first;
		const int bend_idx = bends[bi].second;
		if (bend_idx < 0)
			continue;
		for (size_t wi = 0; wi < wire.links.size(); ++wi) {
			const LullabyGraphLink& w = wire.links[wi];
			for (size_t li = 0; li < updated.links.size(); ++li) {
				LullabyGraphLink& l = updated.links[li];
				if (l.from != w.from || l.to != w.to || l.to_port != w.to_port || l.kind != w.kind)
					continue;
				if (!done.insert(std::make_pair(li, bend_idx)).second)
					continue;
				std::map<String, String>::iterator it = l.bends.find(current_group_);
				if (it == l.bends.end())
					continue;
				std::vector<Point> pts = parse_points(it->second);
				if (bend_idx >= static_cast<int>(pts.size()))
					continue;
				pts[bend_idx] += delta;
				it->second = format_points(pts);
				changed = true;
			}
		}
	}
	return changed && commit_graph(updated, _("Nudge Cable Waypoints"));
}

bool
NodeViewModel::order_nodes_layout(bool up_direction, Real arc_curvature, Real h_spacing, Real v_spacing)
{
	if (!active_layer_)
		return false;

	h_spacing = std::max(Real(48.0), h_spacing);
	v_spacing = std::max(Real(36.0), v_spacing);

	LullabyNodeGraph updated = graph_;
	updated.auto_layout(current_group_, false);

	// Group nodes in current_group_ into rows by their auto_layout y coordinate.
	std::vector<LullabyGraphNode*> local;
	for (size_t i = 0; i < updated.nodes.size(); ++i) {
		if (updated.nodes[i].group == current_group_)
			local.push_back(&updated.nodes[i]);
	}
	if (local.empty())
		return false;

	std::stable_sort(local.begin(), local.end(),
		[](const LullabyGraphNode* a, const LullabyGraphNode* b) {
			if (std::fabs(a->y - b->y) > 2.0)
				return a->y < b->y;
			return a->x < b->x;
		});

	std::vector<std::vector<LullabyGraphNode*> > rows;
	for (size_t i = 0; i < local.size(); ++i) {
		if (rows.empty() || std::fabs(local[i]->y - rows.back().front()->y) > 2.0)
			rows.push_back(std::vector<LullabyGraphNode*>(1, local[i]));
		else
			rows.back().push_back(local[i]);
	}

	for (size_t r = 0; r < rows.size(); ++r) {
		std::vector<LullabyGraphNode*>& row = rows[r];
		const Real base_y = up_direction
			? -static_cast<Real>(r) * v_spacing
			:  static_cast<Real>(r) * v_spacing;
		const size_t m = row.size();
		for (size_t k = 0; k < m; ++k) {
			const Real x = (static_cast<Real>(k) - static_cast<Real>(m - 1) * 0.5) * h_spacing;
			const Real u = (m > 1) ? ((2.0 * static_cast<Real>(k) / static_cast<Real>(m - 1)) - 1.0) : 0.0;
			const Real arc_y = arc_curvature * (1.0 - u * u) * 60.0 * (up_direction ? -1.0 : 1.0);
			row[k]->x = x;
			row[k]->y = base_y + arc_y;
		}
	}

	for (size_t i = 0; i < updated.links.size(); ++i)
		updated.links[i].bends.erase(current_group_);

	return commit_graph(updated, up_direction ? _("Order Node View Up") : _("Order Node View Down"));
}

String
NodeViewModel::add_note_node(const String& title, const String& text, Real x, Real y)
{
	if (!active_layer_)
		return String();
	LullabyNodeGraph updated = graph_;
	LullabyGraphNode node;
	node.type = "note";
	const String base = title.empty() ? "Note" : title;
	node.id = updated.make_unique_id(base);
	node.name = title.empty() ? node.id : title;
	node.group = current_group_;
	node.x = x;
	node.y = y;
	node.color = "#E8D578";
	node.params["text"] = text;
	if (!updated.add_node(node))
		return String();
	find_free_place(updated, node.id);
	return commit_graph(updated, _("Add Note")) ? node.id : String();
}

bool
NodeViewModel::set_note_text(const String& node_id, const String& text)
{
	if (!active_layer_)
		return false;
	LullabyNodeGraph updated = graph_;
	LullabyGraphNode* n = updated.find_node(node_id);
	if (!n || n->type != "note")
		return false;
	if (n->params["text"] == text)
		return false;
	n->params["text"] = text;
	return commit_graph(updated, _("Edit Note"));
}

std::vector<String>
NodeViewModel::clone_drawings_only(const std::vector<String>& item_ids)
{
	std::vector<String> result;
	if (!active_layer_ || !canvas_interface_ || item_ids.empty())
		return result;

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Clone: Drawings Only"));

	// Export each selected Drawing's inline sub-canvas to a shared root child canvas so that
	// COPY_DUPLICATE creates independent Layer_Switch layers (independent timing) referencing
	// the exact same shared drawing sub-canvas.
	Canvas::Handle root = active_layer_->get_canvas()->get_root();
	const LayerIndex index = index_layers_of(active_layer_);
	const std::vector<String> ids = nodes_of_items(item_ids);
	for (size_t i = 0; i < ids.size(); ++i) {
		const LullabyGraphNode* n = graph_.find_node(ids[i]);
		if (!n || n->type != "drawing")
			continue;
		Layer::Handle layer = find_node_layer(index, *n);
		etl::handle<Layer_Switch> sw = etl::handle<Layer_Switch>::cast_dynamic(layer);
		if (!sw)
			continue;
		Canvas::Handle sub = sw->get_sub_canvas();
		if (!sub || !sub->is_inline())
			continue;

		// Build a valid, unique Synfig child canvas ID.
		String base;
		for (size_t c = 0; c < n->name.size(); ++c) {
			const unsigned char ch = static_cast<unsigned char>(n->name[c]);
			if (std::isalnum(ch) || ch == '_')
				base.push_back(static_cast<char>(ch));
			else
				base.push_back('_');
		}
		if (base.empty() || !std::isalpha(static_cast<unsigned char>(base[0])))
			base = "Drawing_" + base;
		base += "_drawings";
		String export_id = base;
		for (int k = 1; ; ++k) {
			bool taken = false;
			for (Canvas::Children::const_iterator it = root->children().begin(); it != root->children().end(); ++it) {
				if ((*it) && (*it)->get_id() == export_id) {
					taken = true;
					break;
				}
			}
			if (!taken)
				break;
			export_id = base + "_" + std::to_string(k);
		}

		Action::Handle act = Action::create("ValueDescExport");
		if (act) {
			act->set_param("canvas", root);
			act->set_param("canvas_interface", canvas_interface_);
			act->set_param("value_desc", ValueDesc(layer, "canvas"));
			act->set_param("name", export_id);
			if (act->is_ready())
				canvas_interface_->get_instance()->perform_action(act);
		}
	}

	result = copy_items(item_ids, COPY_DUPLICATE);
	if (result.empty())
		group.cancel();
	return result;
}

std::vector<String>
NodeViewModel::clone_drawings_and_timing(const std::vector<String>& item_ids)
{
	std::vector<String> result;
	if (!active_layer_ || !canvas_interface_ || item_ids.empty())
		return result;
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Clone: Drawings and Timing"));
	std::vector<Layer::Handle> originals;
	{
		const LayerIndex index = index_layers_of(active_layer_);
		for (const String& id : nodes_of_items(item_ids))
			if (const LullabyGraphNode* n = graph_.find_node(id))
				if (n->type == "drawing")
					if (Layer::Handle layer = find_node_layer(index, *n))
						originals.push_back(layer);
	}
	result = clone_drawings_only(item_ids);
	if (result.empty()) {
		group.cancel();
		return result;
	}
	// A copy and its original show the same drawings: the copy takes the timing of the original
	XsheetModel xsheet(canvas_interface_);
	xsheet.refresh();
	const LayerIndex index = index_layers_of(active_layer_);
	for (const String& id : nodes_of_items(result)) {
		const LullabyGraphNode* n = graph_.find_node(id);
		etl::handle<Layer_Switch> copy = n && n->type == "drawing"
			? etl::handle<Layer_Switch>::cast_dynamic(find_node_layer(index, *n)) : etl::handle<Layer_Switch>();
		if (!copy)
			continue;
		for (const Layer::Handle& original : originals) {
			etl::handle<Layer_Switch> sw = etl::handle<Layer_Switch>::cast_dynamic(original);
			if (!sw || sw == copy || sw->get_sub_canvas() != copy->get_sub_canvas())
				continue;
			const int column = xsheet.find_column(copy), parent = xsheet.find_column(sw);
			if (column >= 0 && parent >= 0)
				xsheet.sync_column(column, parent);
			break;
		}
	}
	return result;
}

String
NodeViewModel::add_drawing_node_ex(
	const String& name, bool bitmap, bool extend_exposure, bool add_peg, Real x, Real y )
{
	if (!active_layer_ || !canvas_interface_)
		return String();

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Add Drawing Layer"));
	String node_id;

	if (!bitmap) {
		node_id = add_node("drawing", name.empty() ? "Drawing" : name, x, y);
		if (node_id.empty()) {
			group.cancel();
			return String();
		}
	} else {
		Canvas::Handle canvas = get_layers_canvas();
		if (!canvas) {
			group.cancel();
			return String();
		}
		LullabyNodeGraph updated = graph_;
		LullabyGraphNode node;
		node.type = "drawing";
		const String base_name = name.empty() ? "Bitmap" : name;
		node.id = updated.make_unique_id(base_name);
		const LayerIndex index = index_layers_of(active_layer_);
		for (int i = 1; index.count(node.id) || updated.find_node(node.id); ++i)
			node.id = base_name + "_" + std::to_string(i);
		node.name = node.layer = node.id;
		node.group = current_group_;
		node.x = x;
		node.y = y;

		Layer::Handle layer = canvas_interface_->layer_create("lullaby_raster_anim", canvas);
		if (!layer) {
			group.cancel();
			return String();
		}
		layer->set_description(node.id);
		layer->set_param("drawing", ValueBase(String("1")));

		if (!updated.add_node(node)) {
			group.cancel();
			return String();
		}
		const String composite = find_main_composite(updated, current_group_);
		if (!composite.empty()) {
			updated.add_link({ node.id, 0, composite, -1, "image" });
			if (LullabyGraphNode* added = updated.find_node(node.id))
				added->y = std::min(added->y, updated.find_node(composite)->y - 80.0);
		}
		find_free_place(updated, node.id);

		if (!canvas_interface_->layer_add_action(layer) || !commit_graph(updated, _("Add Drawing Layer"))) {
			group.cancel();
			reload();
			return String();
		}
		node_id = node.id;
	}

	// When Extend Exposure is unchecked, expose drawing "1" only on the current frame and clear on the next frame.
	if (!extend_exposure) {
		Layer::Handle layer = find_layer_for_node(node_id);
		if (layer) {
			const String param_name = bitmap ? "drawing" : "layer_name";
			const RendDesc& desc = canvas_interface_->get_canvas()->rend_desc();
			const float fps = desc.get_frame_rate() > 0.0f ? desc.get_frame_rate() : 24.0f;
			const Time t = canvas_interface_->get_time();
			const Time next_t = t + Time(1.0 / static_cast<double>(fps));
			ValueNode_Animated::Handle anim = ValueNode_Animated::create(type_string);
			if (anim) {
				ValueNode_Animated::WaypointList::iterator wp1 = anim->new_waypoint(t, ValueBase(String("1")));
				wp1->set_before(INTERPOLATION_CONSTANT);
				wp1->set_after(INTERPOLATION_CONSTANT);
				if (next_t <= desc.get_time_end() + Time(1e-4)) {
					ValueNode_Animated::WaypointList::iterator wp2 = anim->new_waypoint(next_t, ValueBase(String()));
					wp2->set_before(INTERPOLATION_CONSTANT);
					wp2->set_after(INTERPOLATION_CONSTANT);
				}
				Action::Handle connect = Action::create("LayerParamConnect");
				if (connect) {
					connect->set_param("canvas", layer->get_canvas());
					connect->set_param("canvas_interface", canvas_interface_);
					connect->set_param("layer", layer);
					connect->set_param("param", param_name);
					connect->set_param("value_node", ValueNode::Handle(anim));
					if (connect->is_ready())
						canvas_interface_->get_instance()->perform_action(connect);
				}
			}
		}
	}

	if (add_peg)
		add_parent_peg(std::vector<String>(1, node_id), false);

	return node_id;
}

bool
NodeViewModel::set_properties_for_many(
	const std::vector<String>& item_ids,
	int enabled_state,
	const String& composite_mode,
	const String& color,
	bool apply_opacity, Real opacity,
	bool apply_z, Real z_depth )
{
	if (!active_layer_ || !canvas_interface_ || item_ids.empty())
		return false;

	const std::vector<String> ids = nodes_of_items(item_ids);
	if (ids.empty())
		return false;

	LullabyNodeGraph updated = graph_;
	bool graph_changed = false;
	for (size_t i = 0; i < ids.size(); ++i) {
		LullabyGraphNode* n = updated.find_node(ids[i]);
		if (!n)
			continue;
		if (enabled_state >= 0 && n->type != "display") {
			const bool want = (enabled_state != 0);
			if (n->enabled != want) {
				n->enabled = want;
				graph_changed = true;
			}
		}
		if (!composite_mode.empty() && n->type == "composite"
		 && (composite_mode == "passthrough" || composite_mode == "bitmap" || composite_mode == "seamless_bitmap")
		 && n->mode != composite_mode) {
			n->mode = composite_mode;
			graph_changed = true;
		}
		if (!color.empty()) {
			const String val = (color == "default") ? String() : color;
			if (n->color != val) {
				n->color = val;
				graph_changed = true;
			}
		}
		if (apply_opacity && (n->type == "effect" || n->type == "cutter")) {
			n->opacity = opacity;
			graph_changed = true;
		}
	}

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Set Properties for Many Layers"));
	bool any_changed = false;
	if (graph_changed) {
		if (!commit_graph(updated, _("Set Properties for Many Layers"))) {
			group.cancel();
			return false;
		}
		any_changed = true;
	}

	if (apply_opacity || apply_z) {
		const LayerIndex index = index_layers_of(active_layer_);
		for (size_t i = 0; i < ids.size(); ++i) {
			const LullabyGraphNode* n = graph_.find_node(ids[i]);
			if (!n)
				continue;
			Layer::Handle layer = find_node_layer(index, *n);
			if (!layer)
				continue;
			if (apply_opacity) {
				if (layer->get_name() == "lullaby_node_params") {
					if (canvas_interface_->change_value(ValueDesc(layer, "opacity"), ValueBase(opacity)))
						any_changed = true;
				} else if (layer->get_param("amount").is_valid()) {
					if (canvas_interface_->change_value(ValueDesc(layer, "amount"), ValueBase(opacity)))
						any_changed = true;
				}
			}
			if (apply_z && layer->get_param("z_depth").is_valid()) {
				if (canvas_interface_->change_value(ValueDesc(layer, "z_depth"), ValueBase(z_depth)))
					any_changed = true;
			}
		}
	}

	if (!any_changed)
		group.cancel();
	return any_changed;
}

bool
NodeViewModel::toggle_cutter_inverted(const String& node_id)
{
	if (!active_layer_)
		return false;

	LullabyNodeGraph updated = graph_;
	LullabyGraphNode* n = updated.find_node(node_id);
	if (!n || (n->type != "cutter" && n->type != "effect" && n->type != "drawing"))
		return false;

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Toggle Inverted Matte"));
	bool next_inv = !n->inverted;
	if ((n->type == "cutter" || n->type == "effect")) {
		if (Layer::Handle layer = find_layer_for_node(node_id)) {
			const ValueDesc desc(layer, "inverted");
			next_inv = !desc.get_value(canvas_interface_->get_time()).get(bool());
			canvas_interface_->change_value(desc, ValueBase(next_inv));
		}
	}
	n->inverted = next_inv;
	return commit_graph(updated, _("Toggle Inverted Matte"));
}

bool
NodeViewModel::set_effect_matte_layer(const String& node_id, const String& layer_desc)
{
	if (!active_layer_ || !canvas_interface_)
		return false;
	const LullabyGraphNode* n = graph_.find_node(node_id);
	if (!n || (n->type != "effect" && n->type != "cutter"))
		return false;

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Set Matte Layer"));
	Layer::Handle params = open_properties(node_id);
	if (params && params->get_name() == "lullaby_node_params")
		canvas_interface_->change_value(ValueDesc(params, "matte_layer"), ValueBase(layer_desc));

	LullabyNodeGraph updated = graph_;
	if (LullabyGraphNode* un = updated.find_node(node_id)) {
		if (layer_desc.empty())
			un->params.erase("matte_layer");
		else
			un->params["matte_layer"] = layer_desc;
		return commit_graph(updated, _("Set Matte Layer"));
	}
	return false;
}

bool
NodeViewModel::set_output_node(const String& node_id)
{
	if (!active_layer_ || !graph_.find_node(node_id))
		return false;

	LullabyNodeGraph updated = graph_;
	updated.output_node_id = node_id;
	return commit_graph(updated, _("Set Graph Output"));
}

bool
NodeViewModel::rename_node(const String& node_id, const String& new_name)
{
	if (!active_layer_ || new_name.empty())
		return false;

	const LullabyGraphNode* old = graph_.find_node(node_id);
	if (!old || old->name == new_name)
		return false;

	const String old_name = old->name;
	const String old_type = old->type;
	const String parent_peg_id = (old_type == "drawing") ? transform_parent(graph_, node_id) : String();

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Rename Node"));
	const LayerIndex index = index_layers_of(active_layer_);
	Layer::Handle layer = find_node_layer(index, *old);
	if (layer && layer->get_description() != new_name) {
		String desc = new_name;
		for (int i = 1; index.count(desc); ++i)
			desc = new_name + "_" + std::to_string(i);
		Action::Handle action = Action::create("LayerSetDesc");
		if (action) {
			action->set_param("canvas", layer->get_canvas());
			action->set_param("canvas_interface", canvas_interface_);
			action->set_param("layer", layer);
			action->set_param("new_description", desc);
			canvas_interface_->get_instance()->perform_action(action);
			reload(); // the action points the node at the new layer name
		}
	}

	LullabyNodeGraph updated = graph_;
	LullabyGraphNode* n = updated.find_node(node_id);
	if (!n)
		return false;
	if (n->name != new_name) {
		n->name = new_name;
		if (!commit_graph(updated, _("Rename Node")))
			return false;
	}

	// Auto-rename Elements: if a Drawing's direct parent Peg followed "<OldName>-P", rename it to "<NewName>-P".
	if (old_type == "drawing" && !parent_peg_id.empty()
	 && synfigapp::Main::settings().get_value("nodeview.auto_rename_elements", true)) {
		const LullabyGraphNode* peg = graph_.find_node(parent_peg_id);
		if (peg && peg->type == "peg" && peg->name == old_name + "-P")
			rename_node(parent_peg_id, new_name + "-P");
	}
	return true;
}

bool
NodeViewModel::bind_node_layer(const String& node_id, const String& layer_desc)
{
	if (!active_layer_)
		return false;

	LullabyNodeGraph updated = graph_;
	LullabyGraphNode* n = updated.find_node(node_id);
	if (!n || n->layer == layer_desc)
		return false;
	n->layer = layer_desc;
	return commit_graph(updated, _("Bind Node Layer"));
}

bool
NodeViewModel::group_selection(const std::vector<String>& node_ids, const String& group_name)
{
	if (!active_layer_ || node_ids.empty())
		return false;

	const String clean_name = group_name.empty() ? "Group" : group_name;
	const String full_path = current_group_.empty() ? clean_name : (current_group_ + "/" + clean_name);

	LullabyNodeGraph updated = graph_;
	std::vector<String> ids;
	Point center;
	int boxes = 0;
	const NodeViewScene scene = build_scene();
	for (const String& id : node_ids) {
		if (id.compare(0, 8, "__grp__:") != 0) {
			ids.push_back(id);
			continue;
		}
		const String path = id.substr(8);
		if (!updated.move_group(path, full_path + "/" + group_leaf_name(path)))
			return false;
		if (const NodeViewItem* item = scene.find_item(id)) {
			// The box keeps its place, even when it never had one.
			updated.set_group_pos(full_path + "/" + group_leaf_name(path), item->x, item->y);
			center += Point(item->x, item->y);
			++boxes;
		}
	}
	if (!updated.group_nodes(ids, full_path) && boxes == 0)
		return false;
	if (boxes > 0 && !updated.find_group_pos(full_path))
		updated.set_group_pos(full_path, center[0]/boxes, center[1]/boxes);
	for (LullabyGraphLink& l : updated.links) {
		const auto bends = l.bends.find(current_group_);
		const LullabyGraphNode* from = updated.find_node(l.from);
		const LullabyGraphNode* to = updated.find_node(l.to);
		if (bends == l.bends.end() || !from || !to || !is_inside_group(from->group, full_path) || !is_inside_group(to->group, full_path))
			continue;
		l.bends[full_path] = bends->second;
		l.bends.erase(current_group_);
	}
	return commit_graph(updated, _("Group Nodes"));
}

bool
NodeViewModel::rename_group(const String& group_path, const String& new_name)
{
	if (!active_layer_ || group_path.empty() || new_name.empty() || new_name.find('/') != String::npos)
		return false;
	const size_t slash = group_path.rfind('/');
	const String new_path = (slash == String::npos ? String() : group_path.substr(0, slash + 1)) + new_name;
	LullabyNodeGraph updated = graph_;
	if (!updated.move_group(group_path, new_path) || !commit_graph(updated, _("Rename Group")))
		return false;
	if (!current_group_.empty() && is_inside_group(current_group_, group_path))
		current_group_ = new_path + current_group_.substr(group_path.size());
	return true;
}

bool
NodeViewModel::ungroup(const String& group_path)
{
	if (!active_layer_ || group_path.empty())
		return false;

	LullabyNodeGraph updated = graph_;
	if (!updated.ungroup_nodes(group_path))
		return false;

	if (current_group_ == group_path)
		exit_group();

	return commit_graph(updated, _("Ungroup Nodes"));
}

bool
NodeViewModel::auto_layout_current_group(const LullabyNodeGraph::LayoutSizes& sizes)
{
	if (!active_layer_)
		return false;

	LullabyNodeGraph updated = graph_;
	updated.auto_layout(current_group_, false, sizes);
	for (LullabyGraphLink& l : updated.links)
		l.bends.erase(current_group_);
	return commit_graph(updated, _("Auto Layout Node View"));
}

Layer::Handle
NodeViewModel::find_layer_for_node(const String& node_id) const
{
	if (!active_layer_)
		return Layer::Handle();
	const LullabyGraphNode* n = graph_.find_node(node_id);
	if (!n)
		return Layer::Handle();

	return find_node_layer(index_layers_of(active_layer_), *n);
}

std::vector<String>
NodeViewModel::available_child_layers() const
{
	std::vector<String> out;
	const LayerIndex index = index_layers_of(active_layer_, &out);
	out.erase(std::remove_if(out.begin(), out.end(), [&](const String& desc) {
		return index.find(desc)->second->get_name() == "lullaby_node_params";
	}), out.end());
	return out;
}

Layer::Handle
NodeViewModel::relink_renamed_layer(const Layer::Handle& layer, const String& new_desc, String& out_xml)
{
	if (!layer || !layer->get_canvas() || layer->get_description() == new_desc)
		return Layer::Handle();

	std::vector<Layer::Handle> graph_layers;
	collect_node_graph_layers(layer->get_canvas()->get_root(), graph_layers);
	for (const Layer::Handle& graph_layer : graph_layers) {
		const LayerIndex index = index_layers_of(graph_layer);
		const LayerIndex::const_iterator found = index.find(layer->get_description());
		if (found == index.end() || found->second != layer || graph_layer->dynamic_param_list().count("graph_xml"))
			continue;

		LullabyNodeGraph graph;
		if (!LullabyNodeGraph::parse_xml(graph_layer->get_param("graph_xml").get(String()), graph))
			continue;
		bool bound = false;
		for (LullabyGraphNode& n : graph.nodes) {
			if (find_node_layer(index, n) != layer)
				continue;
			if (n.name == layer->get_description())
				n.name = new_desc;
			n.layer = new_desc;
			bound = true;
		}
		if (!bound)
			continue;
		if (new_desc.empty())
			throw String(_("A layer used by the Node View needs a name."));
		if (index.count(new_desc))
			throw String(_("Another layer of this Node Graph already has this name."));
		out_xml = graph.to_xml();
		return graph_layer;
	}
	return Layer::Handle();
}

std::vector<NodeSearchHit>
NodeViewModel::search_nodes(const String& query) const
{
	std::vector<NodeSearchHit> results;
	String q = query;
	for (size_t i = 0; i < q.size(); ++i)
		q[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(q[i])));
	if (q.empty())
		return results;

	for (size_t i = 0; i < graph_.nodes.size(); ++i) {
		const LullabyGraphNode& n = graph_.nodes[i];
		String hay = n.name + " " + n.id + " " + n.type + " " + n.layer + " " + n.group;
		for (size_t k = 0; k < hay.size(); ++k)
			hay[k] = static_cast<char>(std::tolower(static_cast<unsigned char>(hay[k])));
		if (hay.find(q) == String::npos)
			continue;
		NodeSearchHit hit;
		hit.id = n.id;
		hit.label = n.name.empty() ? n.id : n.name;
		hit.type = n.type;
		hit.group = n.group;
		hit.x = n.x;
		hit.y = n.y;
		results.push_back(hit);
	}

	const String cur_grp = current_group_;
	std::stable_sort(results.begin(), results.end(),
		[&](const NodeSearchHit& a, const NodeSearchHit& b) {
			const bool a_here = (a.group == cur_grp);
			const bool b_here = (b.group == cur_grp);
			if (a_here != b_here)
				return a_here;
			return a.label < b.label;
		});
	return results;
}

namespace {

//! The closest nodes above or below that have a layer, skipping the others.
void find_next_nodes(
	const LullabyNodeGraph& graph, const LayerIndex& index, const String& id, bool down, bool skip_effects,
	std::set<String>& visited, std::vector<const LullabyGraphNode*>& found )
{
	std::vector<String> next;
	if (down) {
		for (const LullabyGraphLink& l : graph.outgoing_links(id, "transform"))
			next.push_back(l.to);
		if (!skip_effects)
			for (const LullabyGraphLink& l : graph.outgoing_links(id, "image"))
				next.push_back(l.to);
	} else {
		const String parent = transform_parent(graph, id);
		if (!parent.empty())
			next.push_back(parent);
		else
			for (const LullabyGraphLink& l : graph.incoming_links(id, "image"))
				if (l.to_port == 0 && next.empty())
					next.push_back(l.from);
	}
	for (const String& next_id : next) {
		const LullabyGraphNode* n = graph.find_node(next_id);
		if (!n || !visited.insert(next_id).second)
			continue;
		if (find_node_layer(index, *n) && (!skip_effects || n->type == "peg" || n->type == "drawing"))
			found.push_back(n);
		else
			find_next_nodes(graph, index, next_id, down, skip_effects, visited, found);
	}
}

std::vector<const LullabyGraphNode*> find_next_nodes(
	const LullabyNodeGraph& graph, const LayerIndex& index, const String& id, bool down, bool skip_effects )
{
	std::set<String> visited { id };
	std::vector<const LullabyGraphNode*> found;
	find_next_nodes(graph, index, id, down, skip_effects, visited, found);
	std::stable_sort(found.begin(), found.end(),
		[](const LullabyGraphNode* a, const LullabyGraphNode* b) { return a->x < b->x; });
	return found;
}

//! The first node that uses `layer`, or a layer that holds it.
const LullabyGraphNode* find_node_of_layer(const LullabyNodeGraph& graph, const LayerIndex& index, const Layer::Handle& layer)
{
	for (Layer::Handle l = layer; l && l->get_name() != "lullaby_node_graph"; l = Layer::Handle(l->get_parent_paste_canvas_layer()))
		for (const LullabyGraphNode& n : graph.nodes)
			if (find_node_layer(index, n) == l)
				return &n;
	return nullptr;
}

bool is_inside(const Layer::Handle& layer, const Layer::Handle& parent)
{
	for (Layer::Handle l(layer->get_parent_paste_canvas_layer()); l; l = Layer::Handle(l->get_parent_paste_canvas_layer()))
		if (l == parent)
			return true;
	return false;
}

} // anonymous namespace

NodeViewModel::DeformerMap
NodeViewModel::find_parent_drawings(const Layer::Handle& graph_layer)
{
	DeformerMap result;
	LullabyNodeGraph graph;
	if (!graph_layer || !LullabyNodeGraph::parse_xml(graph_layer->get_param("graph_xml").get(String()), graph))
		return result;
	const LayerIndex index = index_layers_of(graph_layer);
	std::set<Layer::Handle> done; // the handles of a clone are on the first node
	for (const LullabyGraphNode& n : graph.nodes) {
		Layer::Handle layer = uses_layer(n) ? find_node_layer(index, n) : Layer::Handle();
		if (!layer || !done.insert(layer).second)
			continue;
		std::set<String> visited;
		for (const LullabyGraphNode* up = graph.find_node(transform_parent(graph, n.id));
		     up && up->type != "peg" && visited.insert(up->id).second;
		     up = graph.find_node(transform_parent(graph, up->id)))
			if (up->type == "drawing" && up->enabled)
				if (Layer::Handle drawing = find_node_layer(index, *up))
					if (Layer_PasteCanvas::Handle::cast_dynamic(drawing))
						result[layer].push_back(drawing);
	}
	return result;
}

NodeViewModel::LayerList
NodeViewModel::find_related(const LayerList& layers, Relation relation, bool skip_effects)
{
	LayerList result;
	Layer::Handle graph_layer;
	LullabyNodeGraph graph;
	LayerIndex index;
	for (const Layer::Handle& layer : layers) {
		Layer::Handle owner = find_graph_layer_of(layer);
		if (!owner || owner == layer) {
			// Fallback for classic layer stacks when selecting all children of a group layer.
			if (relation == RELATION_ALL_CHILDREN) {
				std::function<void(const Canvas::Handle&)> collect_sub = [&](const Canvas::Handle& sub) {
					if (!sub)
						return;
					for (Canvas::const_iterator it = sub->begin(); it != sub->end(); ++it) {
						if (!*it)
							continue;
						if (std::find(result.begin(), result.end(), *it) == result.end())
							result.push_back(*it);
						if (Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(*it))
							collect_sub(pc->get_sub_canvas());
					}
				};
				if (Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(layer))
					collect_sub(pc->get_sub_canvas());
			}
			continue;
		}
		if (owner != graph_layer) {
			graph_layer = owner;
			graph.clear();
			if (!LullabyNodeGraph::parse_xml(owner->get_param("graph_xml").get(String()), graph))
				graph.clear();
			index = index_layers_of(owner);
		}
		const LullabyGraphNode* node = find_node_of_layer(graph, index, layer);
		if (!node)
			continue;

		if (relation == RELATION_ALL_CHILDREN) {
			std::set<String> visited;
			std::vector<String> queue;
			visited.insert(node->id);
			queue.push_back(node->id);
			for (size_t qi = 0; qi < queue.size(); ++qi) {
				const std::vector<const LullabyGraphNode*> kids = find_next_nodes(graph, index, queue[qi], true, skip_effects);
				for (const LullabyGraphNode* kid : kids) {
					if (!kid || !visited.insert(kid->id).second)
						continue;
					queue.push_back(kid->id);
					if (Layer::Handle found = find_node_layer(index, *kid)) {
						if (std::find(result.begin(), result.end(), found) == result.end())
							result.push_back(found);
					}
				}
			}
			continue;
		}

		const LullabyGraphNode* target = nullptr;
		const std::vector<const LullabyGraphNode*> parents = find_next_nodes(graph, index, node->id, false, skip_effects);
		if (relation == RELATION_PARENT) {
			target = parents.empty() ? nullptr : parents.front();
		} else if (relation == RELATION_CHILD) {
			const std::vector<const LullabyGraphNode*> children = find_next_nodes(graph, index, node->id, true, skip_effects);
			target = children.empty() ? nullptr : children.front();
		} else {
			std::vector<const LullabyGraphNode*> siblings;
			if (!parents.empty()) {
				siblings = find_next_nodes(graph, index, parents.front()->id, true, skip_effects);
			} else {
				for (const LullabyGraphNode& n : graph.nodes)
					if (uses_layer(n) && (!skip_effects || n.type != "deformer") && find_node_layer(index, n)
					 && find_next_nodes(graph, index, n.id, false, skip_effects).empty())
						siblings.push_back(&n);
				std::stable_sort(siblings.begin(), siblings.end(),
					[](const LullabyGraphNode* a, const LullabyGraphNode* b) { return a->x < b->x; });
			}
			const std::vector<const LullabyGraphNode*>::iterator it = std::find(siblings.begin(), siblings.end(), node);
			if (it != siblings.end() && siblings.size() > 1) {
				const size_t step = relation == RELATION_NEXT ? 1 : siblings.size() - 1;
				target = siblings[(it - siblings.begin() + step) % siblings.size()];
			}
		}
		Layer::Handle found = target ? find_node_layer(index, *target) : Layer::Handle();
		if (found && std::find(result.begin(), result.end(), found) == result.end())
			result.push_back(found);
	}
	return result;
}

std::vector<String>
NodeViewModel::nodes_of_layers(const LayerList& layers) const
{
	std::vector<String> ids;
	const LayerIndex index = index_layers_of(active_layer_);
	for (const Layer::Handle& layer : layers)
		if (find_graph_layer_of(layer) == active_layer_)
			if (const LullabyGraphNode* n = find_node_of_layer(graph_, index, layer))
				if (std::find(ids.begin(), ids.end(), n->id) == ids.end())
					ids.push_back(n->id);
	return ids;
}

bool
NodeViewModel::transform_together(
	CanvasInterface& canvas_interface, const Layer::Handle& dragged, const Transformation& now,
	const LayerList& selected, bool lock_animation )
{
	Layer::Handle graph_layer = find_graph_layer_of(dragged);
	if (!graph_layer || graph_layer == dragged)
		return false;
	const DeformerMap pegs = find_deformers(graph_layer, "peg");
	const DeformerMap drawings = find_deformers(graph_layer);
	auto can_move = [&](const Layer::Handle& layer) {
		// A drawing under a deformer moves before it bends, so it cannot follow the others.
		DeformerMap::const_iterator it = drawings.find(layer);
		return pegs.count(layer) || (it != drawings.end() && it->second.empty() && Layer_PasteCanvas::Handle::cast_dynamic(layer));
	};
	LayerList top;
	for (const Layer::Handle& layer : selected)
		if (can_move(layer) && std::none_of(selected.begin(), selected.end(),
				[&](const Layer::Handle& other) { return can_move(other) && is_inside(layer, other); }))
			top.push_back(layer);
	if (!can_move(dragged) || std::find(selected.begin(), selected.end(), dragged) == selected.end()
	 || (top.size() == 1 && top.front() == dragged))
		return false;

	auto read = [&](const Layer::Handle& layer) {
		return ValueDesc(layer, "transformation").get_value(canvas_interface.get_time()).get(Transformation());
	};
	// Inside a mirrored Peg, angles go the other way.
	auto side = [](const Matrix& m) { return m.m00*m.m11 - m.m01*m.m10 < 0.0 ? -1.0 : 1.0; };

	const Transformation before = read(dragged);
	const Matrix dragged_matrix = scene_matrix(dragged);
	if (!approximate_equal(Angle::rad(now.skew_angle).get(), Angle::rad(before.skew_angle).get())
	 || approximate_zero(before.scale[0]) || approximate_zero(before.scale[1]))
		return false;
	const Real factor = now.scale[0]/before.scale[0];
	if (std::fabs(factor - now.scale[1]/before.scale[1]) > 1e-4)
		return false;
	const Angle turn = (now.angle - before.angle)*side(dragged_matrix);
	const Point from = dragged_matrix.get_transformed(before.offset);
	const Matrix move = Matrix().set_translate(dragged_matrix.get_transformed(now.offset))
		*Matrix().set_rotate(turn)*Matrix().set_scale(factor, factor)*Matrix().set_translate(-from);

	std::vector<std::pair<Layer::Handle, Transformation> > changes;
	for (const Layer::Handle& layer : top) {
		const Matrix matrix = scene_matrix(layer);
		if (!matrix.is_invertible())
			return false;
		Transformation t = read(layer);
		t.offset = matrix.get_inverted().get_transformed(move.get_transformed(matrix.get_transformed(t.offset)));
		t.angle += turn*side(matrix);
		t.scale *= factor;
		changes.push_back(std::make_pair(layer, layer == dragged ? now : t));
	}
	Action::PassiveGrouper group(canvas_interface.get_instance().get(), _("Transform Nodes"));
	for (const std::pair<Layer::Handle, Transformation>& change : changes)
		if (!canvas_interface.change_value(ValueDesc(change.first, "transformation"), change.second, lock_animation)) {
			group.cancel();
			return false;
		}
	return true;
}

// =========================================================================
// T6.6 Effects Library Model Helpers
// =========================================================================

namespace {

struct MattePt {
	Real x;
	Real y;
	Real feather;
};

static std::vector<MattePt> parse_matte_contour_str(const String& spec)
{
	std::vector<MattePt> out;
	size_t pos = 0;
	while (pos < spec.size()) {
		size_t semi = spec.find(';', pos);
		if (semi == String::npos) semi = spec.size();
		const String tok = spec.substr(pos, semi - pos);
		const size_t c1 = tok.find(',');
		if (c1 != String::npos) {
			const size_t c2 = tok.find(',', c1 + 1);
			MattePt p;
			p.x = std::atof(tok.substr(0, c1).c_str());
			p.y = std::atof((c2 == String::npos ? tok.substr(c1 + 1) : tok.substr(c1 + 1, c2 - c1 - 1)).c_str());
			p.feather = (c2 != String::npos) ? std::atof(tok.substr(c2 + 1).c_str()) : 0.0;
			out.push_back(p);
		}
		pos = semi + 1;
	}
	if (out.size() < 3) {
		out.clear();
		out.push_back({ -1.0, -1.0, 0.0 });
		out.push_back({  1.0, -1.0, 0.0 });
		out.push_back({  1.0,  1.0, 0.0 });
		out.push_back({ -1.0,  1.0, 0.0 });
	}
	return out;
}

static String format_matte_contour_str(const std::vector<MattePt>& pts)
{
	std::ostringstream os;
	for (size_t i = 0; i < pts.size(); ++i) {
		if (i > 0) os << ';';
		os << pts[i].x << ',' << pts[i].y << ',' << pts[i].feather;
	}
	return os.str();
}

static std::vector<std::pair<Real, std::vector<MattePt> > > parse_matte_kf_str(const String& spec)
{
	std::vector<std::pair<Real, std::vector<MattePt> > > out;
	size_t pos = 0;
	while (pos < spec.size()) {
		size_t bar = spec.find('|', pos);
		if (bar == String::npos) bar = spec.size();
		const String entry = spec.substr(pos, bar - pos);
		const size_t colon = entry.find(':');
		if (colon != String::npos) {
			const Real fr = std::atof(entry.substr(0, colon).c_str());
			out.push_back(std::make_pair(fr, parse_matte_contour_str(entry.substr(colon + 1))));
		}
		pos = bar + 1;
	}
	std::sort(out.begin(), out.end(),
		[](const std::pair<Real, std::vector<MattePt> >& a,
		   const std::pair<Real, std::vector<MattePt> >& b) { return a.first < b.first; });
	return out;
}

static String format_matte_kf_str(const std::vector<std::pair<Real, std::vector<MattePt> > >& kfs)
{
	std::ostringstream os;
	for (size_t i = 0; i < kfs.size(); ++i) {
		if (i > 0) os << '|';
		os << kfs[i].first << ':' << format_matte_contour_str(kfs[i].second);
	}
	return os.str();
}

} // anonymous namespace

bool
NodeViewModel::set_colour_overrides(
	const String& node_id,
	const String& overrides_spec,
	const String& palette_overrides_spec,
	int override_mode,
	Real fade )
{
	if (!active_layer_ || !canvas_interface_)
		return false;
	LullabyNodeGraph updated = graph_;
	LullabyGraphNode* n = updated.find_node(node_id);
	if (!n || n->type != "effect")
		return false;

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Edit Colour-Override"));
	n->params["overrides"] = overrides_spec;
	n->params["palette_overrides"] = palette_overrides_spec;
	n->params["override_mode"] = std::to_string(override_mode);
	if (fade >= 0.0)
		n->params["fade"] = std::to_string(fade);

	if (Layer::Handle params_layer = find_layer_for_node(node_id)) {
		canvas_interface_->change_value(ValueDesc(params_layer, "override_mode"), ValueBase(override_mode));
		if (fade >= 0.0)
			canvas_interface_->change_value(ValueDesc(params_layer, "fade"), ValueBase(fade));
	}
	return commit_graph(updated, _("Edit Colour-Override"));
}

bool
NodeViewModel::get_colour_overrides(
	const String& node_id,
	String& overrides_spec,
	String& palette_overrides_spec,
	int& override_mode,
	Real& fade ) const
{
	const LullabyGraphNode* n = graph_.find_node(node_id);
	if (!n)
		return false;
	auto it_ov = n->params.find("overrides");
	overrides_spec = (it_ov != n->params.end()) ? it_ov->second : String();
	auto it_pal = n->params.find("palette_overrides");
	palette_overrides_spec = (it_pal != n->params.end()) ? it_pal->second : String();
	auto it_m = n->params.find("override_mode");
	override_mode = (it_m != n->params.end() && !it_m->second.empty()) ? std::atoi(it_m->second.c_str()) : 0;
	auto it_f = n->params.find("fade");
	fade = (it_f != n->params.end() && !it_f->second.empty()) ? Real(std::atof(it_f->second.c_str())) : Real(1.0);
	if (Layer::Handle params_layer = find_layer_for_node(node_id)) {
		ValueBase mv = params_layer->get_param("override_mode");
		if (mv.get_type() == type_integer) override_mode = mv.get(int());
		ValueBase fv = params_layer->get_param("fade");
		if (fv.get_type() == type_real) fade = fv.get(Real());
	}
	return true;
}

String
NodeViewModel::apply_texture_to_drawing(
	const String& drawing_id,
	const String& texture_id )
{
	if (!active_layer_ || !canvas_interface_)
		return String();
	const LullabyGraphNode* drw = graph_.find_node(drawing_id);
	const LullabyGraphNode* tex = graph_.find_node(texture_id);
	if (!drw || !tex || drawing_id == texture_id)
		return String();

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Apply Texture to Drawing"));
	const Real bx = drw->x + 140.0;
	const Real by = drw->y;
	const String drw_name = drw->name;
	const String drw_group = drw->group;

	const String curves_id = add_node("effect", drw_name + "_TexCurves", bx, by + 40.0, "colour_curves");
	const String cutter_id = add_node("cutter", drw_name + "_TexCutter", bx, by + 95.0);
	const String blend_id  = add_node("effect", drw_name + "_TexBlend",  bx, by + 150.0, "blending");
	if (curves_id.empty() || cutter_id.empty() || blend_id.empty()) {
		group.cancel();
		return String();
	}

	// Invert Cutter so texture shows INSIDE the Drawing silhouette (Harmony Cutter + Invert Matte)
	LullabyNodeGraph updated = graph_;
	if (LullabyGraphNode* cn = updated.find_node(cutter_id))
		cn->inverted = true;
	updated.add_link({ texture_id, 0, curves_id, 0, "image" });
	updated.add_link({ curves_id,  0, cutter_id, 0, "image" });
	updated.add_link({ drawing_id, 0, cutter_id, 1, "image" });
	updated.add_link({ cutter_id,  0, blend_id,  0, "image" });

	// Wire Blending (Multiply) into the same downstream Composite(s) as the Drawing, right on top of it.
	const std::vector<LullabyGraphLink> outs = graph_.outgoing_links(drawing_id, "image");
	bool wired_out = false;
	for (size_t i = 0; i < outs.size(); ++i) {
		const LullabyGraphNode* dst = updated.find_node(outs[i].to);
		if (dst && dst->type == "composite") {
			updated.add_link({ blend_id, 0, dst->id, -1, "image" });
			wired_out = true;
		}
	}
	if (!wired_out) {
		const String main_comp = find_main_composite(updated, drw_group);
		if (!main_comp.empty())
			updated.add_link({ blend_id, 0, main_comp, -1, "image" });
	}
	if (!commit_graph(updated, _("Apply Texture to Drawing"))) {
		group.cancel();
		return String();
	}
	return blend_id;
}

bool
NodeViewModel::add_matte_point(
	const String& node_id,
	Real x, Real y,
	Real feather,
	int insert_index )
{
	if (!active_layer_ || !canvas_interface_)
		return false;
	LullabyNodeGraph updated = graph_;
	LullabyGraphNode* n = updated.find_node(node_id);
	if (!n || n->type != "effect" || n->effect_type != "animated_matte")
		return false;

	Layer::Handle pl = find_layer_for_node(node_id);
	String contour_str = pl ? pl->get_param("matte_contour").get(String()) : n->params["matte_contour"];
	String kf_str = pl ? pl->get_param("matte_keyframes").get(String()) : n->params["matte_keyframes"];

	std::vector<MattePt> pts = parse_matte_contour_str(contour_str);
	size_t idx = (insert_index >= 0 && insert_index <= static_cast<int>(pts.size()))
		? static_cast<size_t>(insert_index) : pts.size();
	pts.insert(pts.begin() + idx, { x, y, feather });
	const String new_contour = format_matte_contour_str(pts);

	// Propagate vertex insertion across every keyframe so vertex topology stays consistent across animation!
	String new_kf = kf_str;
	if (!kf_str.empty()) {
		auto kfs = parse_matte_kf_str(kf_str);
		for (size_t k = 0; k < kfs.size(); ++k) {
			auto& kv = kfs[k].second;
			const size_t kidx = std::min(idx, kv.size());
			MattePt ins = { x, y, feather };
			if (!kv.empty()) {
				const MattePt& prev = kv[(kidx == 0 ? kv.size() : kidx) - 1];
				const MattePt& next = kv[kidx % kv.size()];
				ins = { 0.5 * (prev.x + next.x), 0.5 * (prev.y + next.y), 0.5 * (prev.feather + next.feather) };
			}
			kv.insert(kv.begin() + kidx, ins);
		}
		new_kf = format_matte_kf_str(kfs);
	}

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Add Matte Point"));
	n->params["matte_contour"] = new_contour;
	if (!new_kf.empty()) n->params["matte_keyframes"] = new_kf;
	if (pl) {
		canvas_interface_->change_value(ValueDesc(pl, "matte_contour"), ValueBase(new_contour));
		if (!new_kf.empty())
			canvas_interface_->change_value(ValueDesc(pl, "matte_keyframes"), ValueBase(new_kf));
	}
	return commit_graph(updated, _("Add Matte Point"));
}

bool
NodeViewModel::remove_matte_point(const String& node_id, int point_index)
{
	if (!active_layer_ || !canvas_interface_)
		return false;
	LullabyNodeGraph updated = graph_;
	LullabyGraphNode* n = updated.find_node(node_id);
	if (!n || n->type != "effect" || n->effect_type != "animated_matte")
		return false;

	Layer::Handle pl = find_layer_for_node(node_id);
	String contour_str = pl ? pl->get_param("matte_contour").get(String()) : n->params["matte_contour"];
	String kf_str = pl ? pl->get_param("matte_keyframes").get(String()) : n->params["matte_keyframes"];

	std::vector<MattePt> pts = parse_matte_contour_str(contour_str);
	if (pts.size() <= 3 || point_index < 0 || point_index >= static_cast<int>(pts.size()))
		return false;
	pts.erase(pts.begin() + point_index);
	const String new_contour = format_matte_contour_str(pts);

	String new_kf = kf_str;
	if (!kf_str.empty()) {
		auto kfs = parse_matte_kf_str(kf_str);
		for (size_t k = 0; k < kfs.size(); ++k) {
			auto& kv = kfs[k].second;
			if (kv.size() > 3 && point_index < static_cast<int>(kv.size()))
				kv.erase(kv.begin() + point_index);
		}
		new_kf = format_matte_kf_str(kfs);
	}

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Remove Matte Point"));
	n->params["matte_contour"] = new_contour;
	if (!new_kf.empty()) n->params["matte_keyframes"] = new_kf;
	if (pl) {
		canvas_interface_->change_value(ValueDesc(pl, "matte_contour"), ValueBase(new_contour));
		if (!new_kf.empty())
			canvas_interface_->change_value(ValueDesc(pl, "matte_keyframes"), ValueBase(new_kf));
	}
	return commit_graph(updated, _("Remove Matte Point"));
}

bool
NodeViewModel::move_matte_point(
	const String& node_id,
	int point_index,
	Real x, Real y,
	Real feather,
	Real frame )
{
	if (!active_layer_ || !canvas_interface_)
		return false;
	LullabyNodeGraph updated = graph_;
	LullabyGraphNode* n = updated.find_node(node_id);
	if (!n || n->type != "effect" || n->effect_type != "animated_matte")
		return false;

	Layer::Handle pl = find_layer_for_node(node_id);
	String contour_str = pl ? pl->get_param("matte_contour").get(String()) : n->params["matte_contour"];
	String kf_str = pl ? pl->get_param("matte_keyframes").get(String()) : n->params["matte_keyframes"];

	std::vector<MattePt> pts = parse_matte_contour_str(contour_str);
	if (point_index < 0 || point_index >= static_cast<int>(pts.size()))
		return false;
	pts[point_index] = { x, y, feather };
	const String new_contour = format_matte_contour_str(pts);

	String new_kf = kf_str;
	if (frame >= 0.0) {
		auto kfs = parse_matte_kf_str(kf_str);
		bool replaced = false;
		for (size_t k = 0; k < kfs.size(); ++k) {
			if (std::fabs(kfs[k].first - frame) < 1e-4) {
				if (point_index < static_cast<int>(kfs[k].second.size()))
					kfs[k].second[point_index] = { x, y, feather };
				else
					kfs[k].second = pts;
				replaced = true;
				break;
			}
		}
		if (!replaced)
			kfs.push_back(std::make_pair(frame, pts));
		std::sort(kfs.begin(), kfs.end(),
			[](const std::pair<Real, std::vector<MattePt> >& a,
			   const std::pair<Real, std::vector<MattePt> >& b) { return a.first < b.first; });
		new_kf = format_matte_kf_str(kfs);
	}

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Move Matte Point"));
	n->params["matte_contour"] = new_contour;
	if (!new_kf.empty()) n->params["matte_keyframes"] = new_kf;
	if (pl) {
		canvas_interface_->change_value(ValueDesc(pl, "matte_contour"), ValueBase(new_contour));
		if (!new_kf.empty())
			canvas_interface_->change_value(ValueDesc(pl, "matte_keyframes"), ValueBase(new_kf));
	}
	return commit_graph(updated, _("Move Matte Point"));
}

bool
NodeViewModel::set_matte_feather(const String& node_id, Real inner_feather, Real outer_feather)
{
	if (!active_layer_ || !canvas_interface_)
		return false;
	LullabyNodeGraph updated = graph_;
	LullabyGraphNode* n = updated.find_node(node_id);
	if (!n || n->type != "effect" || n->effect_type != "animated_matte")
		return false;

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Set Matte Feather"));
	n->params["feather_inner"] = std::to_string(inner_feather);
	n->params["feather_outer"] = std::to_string(outer_feather);
	if (Layer::Handle pl = find_layer_for_node(node_id)) {
		canvas_interface_->change_value(ValueDesc(pl, "feather_inner"), ValueBase(inner_feather));
		canvas_interface_->change_value(ValueDesc(pl, "feather_outer"), ValueBase(outer_feather));
	}
	return commit_graph(updated, _("Set Matte Feather"));
}

bool
NodeViewModel::set_drawing_render_props(
	const String& node_id,
	int turn_deg, bool flip_h, bool flip_v,
	int aa_quality, Real aa_exponent,
	int texture_filter )
{
	if (!active_layer_ || !canvas_interface_)
		return false;
	LullabyNodeGraph updated = graph_;
	LullabyGraphNode* n = updated.find_node(node_id);
	if (!n || n->type != "drawing")
		return false;

	n->params["turn_before_alignment"] = std::to_string(turn_deg);
	n->params["flip_horizontal"] = flip_h ? "true" : "false";
	n->params["flip_vertical"] = flip_v ? "true" : "false";
	n->params["aa_quality"] = std::to_string(std::max(0, std::min(3, aa_quality)));
	n->params["aa_exponent"] = std::to_string(std::max(Real(0.05), std::min(Real(10.0), aa_exponent)));
	n->params["texture_filter"] = std::to_string(std::max(0, std::min(2, texture_filter)));
	return commit_graph(updated, _("Drawing Render Properties"));
}

bool
NodeViewModel::get_drawing_render_props(
	const String& node_id,
	int& turn_deg, bool& flip_h, bool& flip_v,
	int& aa_quality, Real& aa_exponent,
	int& texture_filter ) const
{
	const LullabyGraphNode* n = graph_.find_node(node_id);
	if (!n || n->type != "drawing")
		return false;
	auto get_int = [&](const String& k, int fb) -> int {
		auto it = n->params.find(k);
		return (it != n->params.end() && !it->second.empty()) ? std::atoi(it->second.c_str()) : fb;
	};
	auto get_bool = [&](const String& k) -> bool {
		auto it = n->params.find(k);
		return it != n->params.end() && (it->second == "1" || it->second == "true" || it->second == "TRUE");
	};
	auto get_real = [&](const String& k, Real fb) -> Real {
		auto it = n->params.find(k);
		return (it != n->params.end() && !it->second.empty()) ? Real(std::atof(it->second.c_str())) : fb;
	};
	turn_deg = get_int("turn_before_alignment", 0);
	flip_h = get_bool("flip_horizontal");
	flip_v = get_bool("flip_vertical");
	aa_quality = get_int("aa_quality", 2);
	aa_exponent = get_real("aa_exponent", 1.0);
	texture_filter = get_int("texture_filter", 0);
	return true;
}

// =========================================================================
// T6.7 Transform Nodes Model Helpers
// =========================================================================

String
NodeViewModel::add_camera_shake(bool use_shake)
{
	if (!active_layer_ || !canvas_interface_)
		return String();

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(),
		use_shake ? _("Add Camera Shake") : _("Add Camera Quake"));

	String cam_id;
	Real cam_x = 0.0, cam_y = -200.0;
	for (size_t i = 0; i < graph_.nodes.size(); ++i) {
		if (graph_.nodes[i].type == "camera") {
			cam_id = graph_.nodes[i].id;
			cam_x = graph_.nodes[i].x;
			cam_y = graph_.nodes[i].y;
			break;
		}
	}
	if (cam_id.empty()) {
		cam_id = add_node("camera", "Camera", cam_x, cam_y);
		if (cam_id.empty()) {
			group.cancel();
			return String();
		}
	}

	const String prev_parent = transform_parent(graph_, cam_id);
	const String node_type = use_shake ? "shake" : "quake";
	const String node_name = use_shake ? "CameraShake" : "CameraQuake";
	const String qid = add_node(node_type, node_name, cam_x, cam_y - 75.0);
	if (qid.empty()) {
		group.cancel();
		return String();
	}

	LullabyNodeGraph updated = graph_;
	if (!prev_parent.empty())
		updated.add_link({ prev_parent, 0, qid, 0, "transform" });
	updated.add_link({ qid, 0, cam_id, 0, "transform" });
	if (!commit_graph(updated, use_shake ? _("Add Camera Shake") : _("Add Camera Quake"))) {
		group.cancel();
		return String();
	}
	return qid;
}

bool
NodeViewModel::cycle_transform_switch_port(const String& node_id)
{
	if (!active_layer_ || !canvas_interface_)
		return false;
	const LullabyGraphNode* n = graph_.find_node(node_id);
	if (!n || n->type != "transform_switch")
		return false;
	const auto tlinks = graph_.incoming_links(node_id, "transform");
	if (tlinks.empty())
		return false;
	Layer::Handle pl = find_layer_for_node(node_id);
	if (!pl)
		pl = open_properties(node_id);
	if (!pl)
		return false;
	const int cur = pl->get_param("active_port").get(int());
	int next_port = tlinks.front().to_port;
	for (size_t i = 0; i < tlinks.size(); ++i) {
		if (tlinks[i].to_port == cur) {
			next_port = tlinks[(i + 1) % tlinks.size()].to_port;
			break;
		}
	}
	return canvas_interface_->change_value(ValueDesc(pl, "active_port"), ValueBase(next_port));
}

bool
NodeViewModel::reset_quadmap_corners(const String& node_id)
{
	if (!active_layer_ || !canvas_interface_)
		return false;
	const LullabyGraphNode* n = graph_.find_node(node_id);
	if (!n || n->type != "quadmap")
		return false;
	Layer::Handle pl = find_layer_for_node(node_id);
	if (!pl)
		pl = open_properties(node_id);
	if (!pl)
		return false;
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Reset Quadmap Corners"));
	canvas_interface_->change_value(ValueDesc(pl, "pt_tl"), ValueBase(Vector(-2.0,  2.0)));
	canvas_interface_->change_value(ValueDesc(pl, "pt_tr"), ValueBase(Vector( 2.0,  2.0)));
	canvas_interface_->change_value(ValueDesc(pl, "pt_bl"), ValueBase(Vector(-2.0, -2.0)));
	canvas_interface_->change_value(ValueDesc(pl, "pt_br"), ValueBase(Vector( 2.0, -2.0)));
	return true;
}

// =========================================================================
// T6.8 Complete Deformers Model Helpers
// =========================================================================

bool
NodeViewModel::add_bone_articulation(const Layer::Handle& deformer, int segment_index, Real t)
{
	if (!canvas_interface_ || !deformer || deformer->get_name() != "lullaby_curve_deform")
		return false;
	const ValueBase rvb = deformer->get_param("rest_bline");
	const ValueBase dvb = deformer->get_param("deform_bline");
	if (rvb.get_type() != type_list || dvb.get_type() != type_list)
		return false;
	std::vector<BLinePoint> rest = rvb.get_list_of(BLinePoint());
	std::vector<BLinePoint> def = dvb.get_list_of(BLinePoint());
	if (rest.size() < 2 || rest.size() != def.size())
		return false;
	const int seg = std::max(0, std::min(static_cast<int>(rest.size()) - 2, segment_index));
	const Real u = std::max(Real(0.05), std::min(Real(0.95), t));

	auto split_into = [&](std::vector<BLinePoint>& pts) {
		const BLinePoint& a = pts[seg];
		const BLinePoint& b = pts[seg + 1];
		BLinePoint mid;
		mid.set_vertex(a.get_vertex() * (1.0 - u) + b.get_vertex() * u);
		const Vector dir = b.get_vertex() - a.get_vertex();
		mid.set_tangent(dir * 0.5);
		mid.set_width(a.get_width() * static_cast<float>(1.0 - u) + b.get_width() * static_cast<float>(u));
		pts.insert(pts.begin() + seg + 1, mid);
	};
	split_into(rest);
	split_into(def);

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Add Bone Articulation"));
	Canvas::Handle canvas = deformer->get_canvas();
	deformer->disconnect_dynamic_param("rest_bline");
	deformer->disconnect_dynamic_param("deform_bline");
	ValueBase nr, nd;
	nr.set_list_of(rest);
	nd.set_list_of(def);
	deformer->connect_dynamic_param("rest_bline", ValueNode::LooseHandle(ValueNode_BLine::create(nr, canvas)));
	deformer->connect_dynamic_param("deform_bline", ValueNode::LooseHandle(ValueNode_BLine::create(nd, canvas)));
	return true;
}

String
NodeViewModel::insert_kinematic_output(const String& deformer_id, bool point_mode, Real curve_t)
{
	if (!active_layer_ || !canvas_interface_)
		return String();
	const String def_id = deformer_id; // copy by value before add_node() reallocates graph_.nodes
	const LullabyGraphNode* def = graph_.find_node(def_id);
	if (!def || (def->type != "deformer" && def->type != "bone_deformer"
	          && def->type != "weighted_deform" && def->type != "deformation_switch"))
		return String();
	const Real x = def->x + 130.0;
	const Real y = def->y + 40.0;
	const String base = def->name + (point_mode ? "-PointKinematic" : "-Kinematic");

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Insert Kinematic Output"));
	const String kid = add_node("kinematic_output", base, x, y, point_mode ? "point" : "");
	if (kid.empty()) {
		group.cancel();
		return String();
	}
	if (!connect_ports(def_id, 0, kid, 0, "transform")) {
		group.cancel();
		return String();
	}
	if (Layer::Handle pl = find_layer_for_node(kid)) {
		canvas_interface_->change_value(ValueDesc(pl, "kinematic_mode"), ValueBase(point_mode ? 1 : 0));
		canvas_interface_->change_value(ValueDesc(pl, "curve_t"), ValueBase(curve_t));
	}
	return kid;
}

String
NodeViewModel::insert_kinematic_output_for_layer(const Layer::Handle& deformer_layer, bool point_mode)
{
	if (!deformer_layer || !canvas_interface_)
		return String();
	Layer::Handle gl = find_graph_layer_of(deformer_layer);
	if (!gl)
		return String();
	set_active_layer(gl);
	const LayerIndex idx = index_layers_of(active_layer_);
	for (size_t i = 0; i < graph_.nodes.size(); ++i) {
		const LullabyGraphNode& n = graph_.nodes[i];
		if ((n.type == "deformer" || n.type == "bone_deformer") && find_node_layer(idx, n) == deformer_layer) {
			const String found_id = n.id;
			return insert_kinematic_output(found_id, point_mode, 1.0);
		}
	}
	return String();
}

bool
NodeViewModel::set_deformer_chain_visibility(const String& selected_deformer_id, bool show_all)
{
	if (!active_layer_ || !canvas_interface_)
		return false;
	const LayerIndex idx = index_layers_of(active_layer_);
	std::set<String> keep;
	if (!show_all && !selected_deformer_id.empty()) {
		keep.insert(selected_deformer_id);
		// Keep all deformers connected up or down in the same chain
		String up = transform_parent(graph_, selected_deformer_id);
		while (!up.empty() && keep.insert(up).second) {
			const LullabyGraphNode* n = graph_.find_node(up);
			if (!n || (n->type != "deformer" && n->type != "bone_deformer" && n->type != "glue"))
				break;
			up = transform_parent(graph_, up);
		}
		std::vector<String> q(1, selected_deformer_id);
		for (size_t qi = 0; qi < q.size(); ++qi) {
			const auto outs = graph_.outgoing_links(q[qi], "transform");
			for (size_t k = 0; k < outs.size(); ++k) {
				const LullabyGraphNode* n = graph_.find_node(outs[k].to);
				if (n && (n->type == "deformer" || n->type == "bone_deformer" || n->type == "glue")
				 && keep.insert(n->id).second)
					q.push_back(n->id);
			}
		}
	}

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(),
		show_all ? _("Show All Deformation Chains") : _("Show Selected Deformation Chain"));
	bool changed = false;
	for (size_t i = 0; i < graph_.nodes.size(); ++i) {
		const LullabyGraphNode& n = graph_.nodes[i];
		if (n.type != "deformer")
			continue;
		Layer::Handle dl = find_node_layer(idx, n);
		if (!dl) continue;
		const bool want_active = show_all || keep.count(n.id) > 0;
		if (dl->active() != want_active) {
			Action::Handle action(Action::create("LayerActivate"));
			if (action) {
				action->set_param("canvas", dl->get_canvas());
				action->set_param("canvas_interface", canvas_interface_);
				action->set_param("layer", dl);
				action->set_param("new_status", want_active);
				if (canvas_interface_->get_instance()->perform_action(action))
					changed = true;
			}
		}
	}
	return changed || show_all;
}

bool
NodeViewModel::move_rest_point_ex(const Layer::Handle& deformer, int index, const Point& point, bool offset_following)
{
	if (!offset_following)
		return move_rest_point(deformer, index, point);
	const std::vector<Point> pts = get_rest_points(deformer);
	if (index < 0 || index >= static_cast<int>(pts.size()))
		return false;
	const Vector delta = point - pts[index];
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Offset Following Deformer Points"));
	bool ok = true;
	for (int i = index; i < static_cast<int>(pts.size()); ++i)
		ok = move_rest_point(deformer, i, pts[i] + delta) && ok;
	return ok;
}

namespace {

std::map<String, String> parse_skeleton_bindings_str(const String& spec)
{
	std::map<String, String> out;
	size_t pos = 0;
	while (pos < spec.size()) {
		size_t semi = spec.find(';', pos);
		if (semi == String::npos) semi = spec.size();
		const String entry = spec.substr(pos, semi - pos);
		const size_t eq = entry.find('=');
		if (eq != String::npos && eq > 0) {
			const String k = entry.substr(0, eq);
			const String v = entry.substr(eq + 1);
			if (!k.empty() && !v.empty())
				out[k] = v;
		}
		pos = semi + 1;
	}
	return out;
}

String serialize_skeleton_bindings_map(const std::map<String, String>& m)
{
	String out;
	for (auto it = m.begin(); it != m.end(); ++it) {
		if (!out.empty()) out.push_back(';');
		out += it->first;
		out.push_back('=');
		out += it->second;
	}
	return out;
}

} // anonymous namespace

String
NodeViewModel::add_skeleton_controller(const String& skeleton_layer_desc, Real x, Real y)
{
	if (!canvas_interface_ || !canvas_interface_->get_canvas())
		return String();
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Add Skeleton Controller"));
	const String cid = add_node("skeleton_controller", _("SkeletonController"), x, y);
	if (cid.empty())
		return String();

	String skel_name = skeleton_layer_desc;
	if (skel_name.empty()) {
		Canvas::Handle c = canvas_interface_->get_canvas();
		for (auto it = c->begin(); it != c->end(); ++it) {
			if (*it && (*it)->get_name() == "skeleton") {
				skel_name = (*it)->get_description();
				break;
			}
		}
	}
	if (!skel_name.empty()) {
		Layer::Handle pl = find_layer_for_node(cid);
		if (pl)
			pl->set_param("skeleton_layer", ValueBase(skel_name));
		if (LullabyGraphNode* n = graph_.find_node(cid)) {
			n->params["skeleton_layer"] = skel_name;
			commit_graph(graph_, _("Configure Skeleton Controller"));
		}
	}
	return cid;
}

std::map<String, String>
NodeViewModel::get_skeleton_bindings(const String& controller_id) const
{
	const LullabyGraphNode* ctrl = graph_.find_node(controller_id);
	if (!ctrl || ctrl->type != "skeleton_controller")
		return std::map<String, String>();
	Layer::Handle pl = find_layer_for_node(controller_id);
	String spec;
	if (pl) {
		const ValueBase vb = pl->get_param("bindings");
		if (vb.get_type() == type_string)
			spec = vb.get(String());
	}
	if (spec.empty()) {
		auto it = ctrl->params.find("bindings");
		if (it != ctrl->params.end())
			spec = it->second;
	}
	return parse_skeleton_bindings_str(spec);
}

bool
NodeViewModel::bind_nodes_to_skeleton(
	const String& controller_id,
	const std::vector<std::pair<String, String>>& node_to_bone)
{
	if (!canvas_interface_ || node_to_bone.empty())
		return false;
	const LullabyGraphNode* ctrl = graph_.find_node(controller_id);
	if (!ctrl || ctrl->type != "skeleton_controller")
		return false;

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Bind Bones to Rig"));
	std::map<String, String> bindings = get_skeleton_bindings(controller_id);
	bool any = false;
	for (size_t i = 0; i < node_to_bone.size(); ++i) {
		const String& nid = node_to_bone[i].first;
		const String& bname = node_to_bone[i].second;
		if (nid.empty() || bname.empty() || !graph_.find_node(nid))
			continue;
		bindings[nid] = bname;
		// Wire transform link controller -> nid if not already connected
		bool has_link = false;
		for (size_t k = 0; k < graph_.links.size(); ++k) {
			if (graph_.links[k].from == controller_id && graph_.links[k].to == nid && graph_.links[k].kind == "transform") {
				has_link = true;
				break;
			}
		}
		if (!has_link) {
			LullabyGraphLink link;
			link.from = controller_id;
			link.to = nid;
			link.kind = "transform";
			graph_.add_link(link);
		}
		any = true;
	}
	if (!any)
		return false;

	const String serialized = serialize_skeleton_bindings_map(bindings);
	if (Layer::Handle pl = find_layer_for_node(controller_id))
		pl->set_param("bindings", ValueBase(serialized));
	if (LullabyGraphNode* cn = graph_.find_node(controller_id))
		cn->params["bindings"] = serialized;
	return commit_graph(graph_, _("Bind Bones to Rig"));
}

bool
NodeViewModel::update_skeleton_bindings(
	const String& controller_id,
	const std::vector<std::pair<String, String>>& updates)
{
	return bind_nodes_to_skeleton(controller_id, updates);
}

bool
NodeViewModel::delete_skeleton_bindings(
	const String& controller_id,
	const std::vector<String>& node_ids)
{
	if (!canvas_interface_ || node_ids.empty())
		return false;
	const LullabyGraphNode* ctrl = graph_.find_node(controller_id);
	if (!ctrl || ctrl->type != "skeleton_controller")
		return false;

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Delete Bone Bindings"));
	std::map<String, String> bindings = get_skeleton_bindings(controller_id);
	bool changed = false;
	for (size_t i = 0; i < node_ids.size(); ++i) {
		const String& nid = node_ids[i];
		if (bindings.erase(nid) > 0)
			changed = true;
		for (size_t k = graph_.links.size(); k > 0; --k) {
			const LullabyGraphLink& l = graph_.links[k - 1];
			if (l.from == controller_id && l.to == nid && l.kind == "transform") {
				graph_.links.erase(graph_.links.begin() + static_cast<ptrdiff_t>(k - 1));
				changed = true;
			}
		}
	}
	if (!changed)
		return false;

	const String serialized = serialize_skeleton_bindings_map(bindings);
	if (Layer::Handle pl = find_layer_for_node(controller_id))
		pl->set_param("bindings", ValueBase(serialized));
	if (LullabyGraphNode* cn = graph_.find_node(controller_id))
		cn->params["bindings"] = serialized;
	return commit_graph(graph_, _("Delete Bone Bindings"));
}

String
NodeViewModel::insert_ik_nail(const String& target_node_id, const Point& nail_world_pos, bool lock_rotation)
{
	if (!canvas_interface_)
		return String();
	const String target_id = target_node_id; // copy by value before add_node() reallocates graph_.nodes
	const LullabyGraphNode* target = graph_.find_node(target_id);
	if (!target)
		return String();

	// Copy target metadata by value BEFORE add_node() reallocates graph_.nodes!
	const String target_name = target->name;
	const String target_group = target->group;
	const Real nx = target->x;
	const Real ny = target->y - 96.0;
	std::vector<String> old_parents;
	for (size_t i = 0; i < graph_.links.size(); ++i) {
		if (graph_.links[i].to == target_id && graph_.links[i].kind == "transform")
			old_parents.push_back(graph_.links[i].from);
	}

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Insert IK Nail"));
	const String nail_id = add_node("ik_nail", target_name + "_Nail", nx, ny);
	if (nail_id.empty())
		return String();

	if (LullabyGraphNode* nn = graph_.find_node(nail_id)) {
		nn->group = target_group;
		nn->params["nailed"] = "1";
		nn->params["lock_rotation"] = lock_rotation ? "1" : "0";
	}
	if (Layer::Handle pl = find_layer_for_node(nail_id)) {
		pl->set_param("nailed", ValueBase(true));
		pl->set_param("nail_pos", ValueBase(Vector(nail_world_pos[0], nail_world_pos[1])));
		pl->set_param("weight", ValueBase(Real(1.0)));
		pl->set_param("lock_rotation", ValueBase(lock_rotation));
	}

	// Rewire existing upstream transform parent -> nail -> target
	for (size_t i = 0; i < old_parents.size(); ++i) {
		LullabyGraphLink up;
		up.from = old_parents[i];
		up.to = nail_id;
		up.kind = "transform";
		graph_.add_link(up);
	}
	LullabyGraphLink down;
	down.from = nail_id;
	down.to = target_id;
	down.kind = "transform";
	graph_.add_link(down);

	commit_graph(graph_, _("Insert IK Nail"));
	return nail_id;
}

bool
NodeViewModel::set_skeleton_rest_pose_mode(const String& node_id, bool enabled)
{
	if (!canvas_interface_)
		return false;
	const LullabyGraphNode* root = graph_.find_node(node_id);
	if (!root)
		return false;

	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Edit Skeleton Rest-Pose"));
	std::vector<String> targets;
	targets.push_back(node_id);
	// If toggling a skeleton_bone, propagate along connected skeleton_bone chain
	if (root->type == "skeleton_bone") {
		std::set<String> seen;
		seen.insert(node_id);
		for (size_t qi = 0; qi < targets.size(); ++qi) {
			const String cur = targets[qi];
			for (size_t i = 0; i < graph_.links.size(); ++i) {
				const LullabyGraphLink& l = graph_.links[i];
				if (l.kind != "transform") continue;
				const String other = (l.from == cur) ? l.to : (l.to == cur ? l.from : String());
				if (other.empty() || seen.count(other)) continue;
				const LullabyGraphNode* on = graph_.find_node(other);
				if (on && on->type == "skeleton_bone") {
					seen.insert(other);
					targets.push_back(other);
				}
			}
		}
	}

	bool changed = false;
	for (size_t i = 0; i < targets.size(); ++i) {
		if (Layer::Handle pl = find_layer_for_node(targets[i])) {
			pl->set_param("rest_pose_mode", ValueBase(enabled));
			changed = true;
		}
		if (LullabyGraphNode* n = graph_.find_node(targets[i])) {
			n->params["rest_pose_mode"] = enabled ? "1" : "0";
			changed = true;
		}
	}
	if (changed)
		commit_graph(graph_, _("Edit Skeleton Rest-Pose"));
	return changed;
}

bool
NodeViewModel::apply_current_as_rest_pose(const String& bone_node_id)
{
	if (!canvas_interface_)
		return false;
	const LullabyGraphNode* bn = graph_.find_node(bone_node_id);
	if (!bn || bn->type != "skeleton_bone")
		return false;
	Layer::Handle pl = find_layer_for_node(bone_node_id);
	if (!pl)
		return false;
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Apply Current Pose as Rest-Pose"));
	pl->set_param("rest_offset", pl->get_param("displacement"));
	pl->set_param("rest_angle", pl->get_param("angle_deg"));
	pl->set_param("rest_length", pl->get_param("bone_length"));
	return true;
}

bool
NodeViewModel::reset_to_rest_pose(const String& bone_node_id)
{
	if (!canvas_interface_)
		return false;
	const LullabyGraphNode* bn = graph_.find_node(bone_node_id);
	if (!bn || bn->type != "skeleton_bone")
		return false;
	Layer::Handle pl = find_layer_for_node(bone_node_id);
	if (!pl)
		return false;
	Action::PassiveGrouper group(canvas_interface_->get_instance().get(), _("Reset Bone to Rest-Pose"));
	pl->set_param("displacement", pl->get_param("rest_offset"));
	pl->set_param("angle_deg", pl->get_param("rest_angle"));
	pl->set_param("bone_length", pl->get_param("rest_length"));
	return true;
}

namespace {

struct MCDDelta
{
	Real dx = 0.0, dy = 0.0, ang = 0.0, dsx = 0.0, dsy = 0.0, dopa = 0.0;
};

struct MCDPose
{
	Point pos;
	std::map<String, MCDDelta> targets;
};

std::vector<MCDPose> parse_mc_poses(const String& spec)
{
	std::vector<MCDPose> out;
	size_t pos = 0;
	while (pos < spec.size()) {
		size_t bar = spec.find('|', pos);
		if (bar == String::npos) bar = spec.size();
		const String ent = spec.substr(pos, bar - pos);
		const size_t at = ent.find('@');
		if (at != String::npos) {
			const String pstr = ent.substr(0, at);
			const size_t comma = pstr.find(',');
			if (comma != String::npos) {
				MCDPose pose;
				pose.pos = Point(std::atof(pstr.substr(0, comma).c_str()),
				                 std::atof(pstr.substr(comma + 1).c_str()));
				const String tstr = ent.substr(at + 1);
				size_t tp = 0;
				while (tp < tstr.size()) {
					size_t semi = tstr.find(';', tp);
					if (semi == String::npos) semi = tstr.size();
					const String item = tstr.substr(tp, semi - tp);
					const size_t col = item.find(':');
					if (col != String::npos && col > 0) {
						const String key = item.substr(0, col);
						const String vals = item.substr(col + 1);
						double nums[6] = { 0, 0, 0, 0, 0, 0 };
						int ni = 0;
						size_t vp = 0;
						while (vp < vals.size() && ni < 6) {
							size_t vc = vals.find(',', vp);
							if (vc == String::npos) vc = vals.size();
							nums[ni++] = std::atof(vals.substr(vp, vc - vp).c_str());
							vp = vc + 1;
						}
						MCDDelta d;
						d.dx = nums[0]; d.dy = nums[1]; d.ang = nums[2];
						d.dsx = nums[3]; d.dsy = nums[4]; d.dopa = nums[5];
						pose.targets[key] = d;
					}
					tp = semi + 1;
				}
				out.push_back(pose);
			}
		}
		pos = bar + 1;
	}
	return out;
}

String serialize_mc_poses(const std::vector<MCDPose>& poses)
{
	std::ostringstream oss;
	oss.imbue(std::locale::classic());
	oss << std::setprecision(6);
	for (size_t i = 0; i < poses.size(); ++i) {
		if (i > 0) oss << '|';
		oss << poses[i].pos[0] << ',' << poses[i].pos[1] << '@';
		bool first = true;
		for (auto it = poses[i].targets.begin(); it != poses[i].targets.end(); ++it) {
			if (!first) oss << ';';
			first = false;
			const MCDDelta& d = it->second;
			oss << it->first << ':'
			    << d.dx << ',' << d.dy << ',' << d.ang << ','
			    << d.dsx << ',' << d.dsy << ',' << d.dopa;
		}
	}
	return oss.str();
}

String mc_relative_target_key(const LullabyGraphNode& mc_node, const LullabyGraphNode& target_node)
{
	if (!mc_node.group.empty() && target_node.group == mc_node.group)
		return String("./") + target_node.name;
	if (!target_node.group.empty())
		return target_node.group + "/" + target_node.name;
	return target_node.name.empty() ? target_node.id : target_node.name;
}

MCDDelta sample_layer_transform_delta(const Layer::Handle& layer)
{
	MCDDelta d;
	if (!layer)
		return d;
	if (auto pc = Layer_PasteCanvas::Handle::cast_dynamic(layer)) {
		const Transformation tr = pc->get_summary_transformation();
		d.dx = tr.offset[0];
		d.dy = tr.offset[1];
		d.ang = Angle::deg(tr.angle).get();
		d.dsx = tr.scale[0] - Real(1.0);
		d.dsy = tr.scale[1] - Real(1.0);
	} else if (layer->get_name() == "translate") {
		const Vector v = layer->get_param("origin").get(Vector());
		d.dx = v[0];
		d.dy = v[1];
	}
	return d;
}

} // anonymous namespace

String
NodeViewModel::add_master_controller(
	int widget_type, int interp_mode,
	const String& name, Real x, Real y, const String& group)
{
	if (!canvas_interface_)
		return String();
	const String label = name.empty() ? String(_("MasterController")) : name;
	const String preset = (widget_type == 1 && interp_mode == 1) ? "grid"
	                    : (widget_type == 1) ? "point2d"
	                    : (widget_type == 2) ? "checkbox"
	                    : (widget_type == 3) ? "line2d" : "slider";
	Action::PassiveGrouper g(canvas_interface_->get_instance().get(), _("Add Master Controller"));
	const String mcid = add_node("master_controller", label, x, y, preset);
	if (mcid.empty())
		return String();
	if (Layer::Handle pl = find_layer_for_node(mcid)) {
		pl->set_param("widget_type", ValueBase(widget_type));
		pl->set_param("interp_mode", ValueBase(interp_mode));
		pl->set_param("additive", ValueBase(true));
		pl->set_param("mc_label", ValueBase(label));
	}
	if (LullabyGraphNode* n = graph_.find_node(mcid)) {
		if (!group.empty())
			n->group = group;
		n->params["widget_type"] = strprintf("%d", widget_type);
		n->params["interp_mode"] = strprintf("%d", interp_mode);
		n->params["mc_label"] = label;
		commit_graph(graph_, _("Configure Master Controller"));
	}
	return mcid;
}

bool
NodeViewModel::mc_configure_slider(
	const String& mc_id, bool horizontal, bool invert,
	Real min_val, Real max_val, const String& label)
{
	if (!canvas_interface_)
		return false;
	const String id = mc_id;
	Layer::Handle pl = find_layer_for_node(id);
	if (!pl)
		return false;
	Action::PassiveGrouper g(canvas_interface_->get_instance().get(), _("Configure Slider Master Controller"));
	pl->set_param("widget_type", ValueBase(0));
	pl->set_param("horizontal", ValueBase(horizontal));
	pl->set_param("invert", ValueBase(invert));
	pl->set_param("min_x", ValueBase(min_val));
	pl->set_param("max_x", ValueBase(max_val));
	if (!label.empty())
		pl->set_param("mc_label", ValueBase(label));
	return true;
}

bool
NodeViewModel::mc_configure_grid(
	const String& mc_id, int cols, int rows,
	const Vector& center, const Vector& cell_size,
	bool show_grid_lines, bool interpolate_grid, const String& label)
{
	if (!canvas_interface_)
		return false;
	const String id = mc_id;
	Layer::Handle pl = find_layer_for_node(id);
	if (!pl)
		return false;
	Action::PassiveGrouper g(canvas_interface_->get_instance().get(), _("Configure Grid Master Controller"));
	pl->set_param("widget_type", ValueBase(1));
	pl->set_param("interp_mode", ValueBase(1));
	pl->set_param("grid_cols", ValueBase(std::max(2, cols)));
	pl->set_param("grid_rows", ValueBase(std::max(2, rows)));
	pl->set_param("grid_center", ValueBase(center));
	pl->set_param("cell_size", ValueBase(cell_size));
	pl->set_param("show_grid_lines", ValueBase(show_grid_lines));
	pl->set_param("interpolate_grid", ValueBase(interpolate_grid));
	if (!label.empty())
		pl->set_param("mc_label", ValueBase(label));
	return true;
}

bool
NodeViewModel::mc_configure_function_set_value(
	const String& mc_id, int widget_type,
	const std::vector<String>& target_node_ids,
	const String& attribute)
{
	if (!canvas_interface_ || target_node_ids.empty())
		return false;
	const String id = mc_id;
	const LullabyGraphNode* mc = graph_.find_node(id);
	Layer::Handle pl = find_layer_for_node(id);
	if (!mc || !pl)
		return false;
	String paths;
	for (size_t i = 0; i < target_node_ids.size(); ++i) {
		const LullabyGraphNode* tn = graph_.find_node(target_node_ids[i]);
		if (!tn) continue;
		if (!paths.empty()) paths.push_back(';');
		paths += mc_relative_target_key(*mc, *tn);
	}
	if (paths.empty())
		return false;
	Action::PassiveGrouper g(canvas_interface_->get_instance().get(), _("Configure Function Master Controller"));
	pl->set_param("widget_type", ValueBase(widget_type));
	pl->set_param("interp_mode", ValueBase(4)); // MC_INTERP_SET_VALUE
	pl->set_param("target_paths", ValueBase(paths));
	pl->set_param("target_attribute", ValueBase(attribute.empty() ? String("pos") : attribute));
	return true;
}

bool
NodeViewModel::mc_learn_poses_from_timeline(
	const String& mc_id,
	const std::vector<String>& target_node_ids,
	const std::vector<std::pair<Real, Point>>& frame_to_pos,
	bool filter_attributes)
{
	if (!canvas_interface_ || !canvas_interface_->get_canvas() || target_node_ids.empty() || frame_to_pos.empty())
		return false;
	const String id = mc_id;
	const LullabyGraphNode* mc = graph_.find_node(id);
	Layer::Handle pl = find_layer_for_node(id);
	if (!mc || !pl)
		return false;

	Canvas::Handle canvas = canvas_interface_->get_canvas();
	const Real fps = std::max(Real(1.0), Real(canvas->rend_desc().get_frame_rate()));
	const Time saved_time = canvas->get_time();

	// Collect target keys & layer handles
	std::vector<std::pair<String, Layer::Handle>> targets;
	for (size_t i = 0; i < target_node_ids.size(); ++i) {
		const LullabyGraphNode* tn = graph_.find_node(target_node_ids[i]);
		if (!tn) continue;
		Layer::Handle tl = find_layer_for_node(tn->id);
		if (!tl) continue;
		targets.push_back(std::make_pair(mc_relative_target_key(*mc, *tn), tl));
	}
	if (targets.empty())
		return false;

	std::vector<MCDPose> poses;
	for (size_t fi = 0; fi < frame_to_pos.size(); ++fi) {
		const Time t(frame_to_pos[fi].first / fps);
		canvas->set_time(t);
		MCDPose pose;
		pose.pos = frame_to_pos[fi].second;
		for (size_t ti = 0; ti < targets.size(); ++ti)
			pose.targets[targets[ti].first] = sample_layer_transform_delta(targets[ti].second);
		poses.push_back(pose);
	}
	canvas->set_time(saved_time);

	// Filter Attributes: drop targets that never change across sampled frames
	if (filter_attributes && poses.size() >= 2) {
		std::set<String> static_keys;
		for (size_t ti = 0; ti < targets.size(); ++ti) {
			const String& key = targets[ti].first;
			const MCDDelta& ref = poses[0].targets[key];
			bool varies = false;
			for (size_t pi = 1; pi < poses.size(); ++pi) {
				const MCDDelta& cur = poses[pi].targets[key];
				if (std::fabs(cur.dx - ref.dx) > 1e-5 || std::fabs(cur.dy - ref.dy) > 1e-5
				 || std::fabs(cur.ang - ref.ang) > 1e-5 || std::fabs(cur.dsx - ref.dsx) > 1e-5
				 || std::fabs(cur.dsy - ref.dsy) > 1e-5 || std::fabs(cur.dopa - ref.dopa) > 1e-5) {
					varies = true;
					break;
				}
			}
			if (!varies)
				static_keys.insert(key);
		}
		for (size_t pi = 0; pi < poses.size(); ++pi)
			for (auto sit = static_keys.begin(); sit != static_keys.end(); ++sit)
				poses[pi].targets.erase(*sit);
	}

	const String bank = serialize_mc_poses(poses);
	Action::PassiveGrouper g(canvas_interface_->get_instance().get(), _("Learn Poses into Master Controller"));
	pl->set_param("pose_bank", ValueBase(bank));
	if (LullabyGraphNode* mn = graph_.find_node(id)) {
		mn->params["pose_bank"] = bank;
		commit_graph(graph_, _("Learn Poses into Master Controller"));
	}
	return true;
}

bool
NodeViewModel::mc_apply_to_controller(
	const String& mc_id,
	const std::vector<String>& target_node_ids,
	bool auto_create_position,
	bool train_nearest)
{
	if (!canvas_interface_ || target_node_ids.empty())
		return false;
	const String id = mc_id;
	const LullabyGraphNode* mc = graph_.find_node(id);
	Layer::Handle pl = find_layer_for_node(id);
	if (!mc || !pl)
		return false;

	const Point cur_pos(pl->get_param("value_x").get(Real()), pl->get_param("value_y").get(Real()));
	std::map<String, MCDDelta> snap;
	for (size_t i = 0; i < target_node_ids.size(); ++i) {
		const LullabyGraphNode* tn = graph_.find_node(target_node_ids[i]);
		if (!tn) continue;
		if (Layer::Handle tl = find_layer_for_node(tn->id))
			snap[mc_relative_target_key(*mc, *tn)] = sample_layer_transform_delta(tl);
	}
	if (snap.empty())
		return false;

	std::vector<MCDPose> poses = parse_mc_poses(pl->get_param("pose_bank").get(String()));
	if (train_nearest && !poses.empty()) {
		size_t best = 0;
		Real best_d2 = (poses[0].pos - cur_pos).mag_squared();
		for (size_t i = 1; i < poses.size(); ++i) {
			const Real d2 = (poses[i].pos - cur_pos).mag_squared();
			if (d2 < best_d2) { best_d2 = d2; best = i; }
		}
		if (!auto_create_position || best_d2 <= Real(0.25)) {
			poses[best].targets = snap;
		} else {
			MCDPose np;
			np.pos = cur_pos;
			np.targets = snap;
			poses.push_back(np);
		}
	} else if (auto_create_position || poses.empty()) {
		MCDPose np;
		np.pos = cur_pos;
		np.targets = snap;
		poses.push_back(np);
	}

	const String bank = serialize_mc_poses(poses);
	Action::PassiveGrouper g(canvas_interface_->get_instance().get(), _("Apply Pose to Master Controller"));
	pl->set_param("pose_bank", ValueBase(bank));
	if (LullabyGraphNode* mn = graph_.find_node(id)) {
		mn->params["pose_bank"] = bank;
		commit_graph(graph_, _("Apply Pose to Master Controller"));
	}
	return true;
}

bool
NodeViewModel::mc_set_setup_mode(const String& mc_id, bool enabled)
{
	if (!canvas_interface_)
		return false;
	const String id = mc_id;
	Layer::Handle pl = find_layer_for_node(id);
	if (!pl)
		return false;
	Action::PassiveGrouper g(canvas_interface_->get_instance().get(), _("Toggle Master Controller Setup Mode"));
	pl->set_param("setup_mode", ValueBase(enabled));
	if (LullabyGraphNode* mn = graph_.find_node(id)) {
		mn->params["setup_mode"] = enabled ? "1" : "0";
		commit_graph(graph_, _("Toggle Master Controller Setup Mode"));
	}
	return true;
}

String
NodeViewModel::duplicate_rig_group(const String& group_path, const String& new_group_name, Real offset_x)
{
	if (!canvas_interface_ || group_path.empty() || new_group_name.empty())
		return String();
	// Collect all nodes inside group_path
	std::vector<LullabyGraphNode> src_nodes;
	for (size_t i = 0; i < graph_.nodes.size(); ++i) {
		const LullabyGraphNode& n = graph_.nodes[i];
		if (n.group == group_path
		 || (n.group.size() > group_path.size() + 1
		  && n.group.compare(0, group_path.size(), group_path) == 0
		  && n.group[group_path.size()] == '/')) {
			src_nodes.push_back(n);
		}
	}
	if (src_nodes.empty())
		return String();

	const String dst_prefix = new_group_name;
	Action::PassiveGrouper g(canvas_interface_->get_instance().get(), _("Duplicate Rig Group"));
	std::map<String, String> id_map;
	for (size_t i = 0; i < src_nodes.size(); ++i) {
		const LullabyGraphNode& sn = src_nodes[i];
		const String new_id = add_node(sn.type, sn.name, sn.x + offset_x, sn.y, sn.effect_type);
		if (new_id.empty())
			continue;
		id_map[sn.id] = new_id;
		const String suffix = (sn.group.size() > group_path.size()) ? sn.group.substr(group_path.size()) : String();
		const String new_grp = dst_prefix + suffix;
		if (LullabyGraphNode* dn = graph_.find_node(new_id)) {
			dn->name = sn.name; // preserve exact relative name inside the new group!
			dn->group = new_grp;
			dn->params = sn.params;
		}
		// Copy layer params (e.g. pose_bank, widget_type, interp_mode, value_x, value_y)
		Layer::Handle sl = find_layer_for_node(sn.id);
		Layer::Handle dl = find_layer_for_node(new_id);
		if (sl && dl && sl->get_name() == "lullaby_node_params" && dl->get_name() == "lullaby_node_params") {
			const Layer::ParamList plist = sl->get_param_list();
			for (auto pit = plist.begin(); pit != plist.end(); ++pit)
				dl->set_param(pit->first, pit->second);
		}
	}
	// Duplicate internal links within the group
	const std::vector<LullabyGraphLink> orig_links = graph_.links;
	for (size_t i = 0; i < orig_links.size(); ++i) {
		auto fit = id_map.find(orig_links[i].from);
		auto tit = id_map.find(orig_links[i].to);
		if (fit != id_map.end() && tit != id_map.end()) {
			LullabyGraphLink nl = orig_links[i];
			nl.from = fit->second;
			nl.to = tit->second;
			graph_.add_link(nl);
		}
	}
	commit_graph(graph_, _("Duplicate Rig Group"));
	return dst_prefix;
}

namespace {

std::vector<Color> render_canvas_software_rgba(const Canvas::Handle& canvas, int w, int h, Time t)
{
	std::vector<Color> pixels(static_cast<size_t>(w) * h, Color(0, 0, 0, 0));
	if (!canvas || w <= 0 || h <= 0)
		return pixels;
	RendDesc rd = canvas->rend_desc();
	rd.set_wh(w, h);
	canvas->set_time(t);

	ContextParams cp;
	cp.render_excluded_contexts = false;
	rendering::Task::Handle task = canvas->build_rendering_task(cp);
	if (!task)
		return pixels;

	Vector p0 = rd.get_tl();
	Vector p1 = rd.get_br();
	if (p0[0] > p1[0] || p0[1] > p1[1]) {
		Matrix m;
		if (p0[0] > p1[0]) { m.m00 = -1.0; m.m20 = p0[0] + p1[0]; std::swap(p0[0], p1[0]); }
		if (p0[1] > p1[1]) { m.m11 = -1.0; m.m21 = p0[1] + p1[1]; std::swap(p0[1], p1[1]); }
		rendering::TaskTransformationAffine::Handle tr(new rendering::TaskTransformationAffine());
		tr->transformation->matrix = m;
		tr->sub_task() = task;
		task = tr;
	}

	rendering::SurfaceResource::Handle surf = new rendering::SurfaceResource();
	surf->create(w, h);
	task->target_surface = surf;
	task->target_rect = RectInt(0, 0, w, h);
	task->source_rect = Rect(p0, p1);

	rendering::Renderer::Handle renderer = rendering::Renderer::get_renderer("software");
	if (renderer)
		renderer->run(rendering::Task::List(1, task));

	rendering::SurfaceResource::LockReadBase lock(surf);
	if (lock.convert(rendering::Surface::Token::Handle(), false, true))
		lock.get_surface()->get_pixels(&pixels[0]);
	return pixels;
}

String pad_frame_num(int frame, int width)
{
	std::ostringstream oss;
	oss << std::setw(std::max(1, width)) << std::setfill('0') << std::max(0, frame);
	return oss.str();
}

} // anonymous namespace

String
NodeViewModel::add_display_node(const String& name, Real x, Real y)
{
	if (!canvas_interface_)
		return String();
	const String label = name.empty() ? String(_("Display")) : name;
	return add_node("display", label, x, y);
}

std::vector<std::pair<String, String>>
NodeViewModel::list_display_nodes() const
{
	std::vector<std::pair<String, String>> out;
	for (size_t i = 0; i < graph_.nodes.size(); ++i) {
		const LullabyGraphNode& n = graph_.nodes[i];
		if (n.type == "display")
			out.push_back(std::make_pair(n.id, n.name.empty() ? n.id : n.name));
	}
	return out;
}

bool
NodeViewModel::set_active_display(const String& display_id)
{
	if (!active_layer_)
		return false;
	active_layer_->set_param("active_display", ValueBase(display_id));
	if (!display_id.empty() && display_id != "__ALL__" && graph_.find_node(display_id)) {
		graph_.output_node_id = display_id;
		commit_graph(graph_, _("Switch Active Display"));
	}
	return true;
}

String
NodeViewModel::get_active_display() const
{
	if (!active_layer_)
		return String();
	const String s = active_layer_->get_param("active_display").get(String());
	return s.empty() ? graph_.output_node_id : s;
}

String
NodeViewModel::add_write_node(
	const String& name,
	const String& output_folder,
	const String& filename_prefix,
	int file_format,
	Real x, Real y,
	bool multi_layer)
{
	if (!canvas_interface_)
		return String();
	const String ntype = multi_layer ? String("multi_layer_write") : String("write");
	const String label = name.empty() ? (multi_layer ? String(_("MultiLayerWrite")) : String(_("Write"))) : name;
	Action::PassiveGrouper g(canvas_interface_->get_instance().get(), _("Add Write Node"));
	const String wid = add_node(ntype, label, x, y);
	if (wid.empty())
		return String();
	if (Layer::Handle pl = find_layer_for_node(wid)) {
		pl->set_param("write_enabled", ValueBase(true));
		if (!output_folder.empty()) pl->set_param("output_folder", ValueBase(output_folder));
		if (!filename_prefix.empty()) pl->set_param("filename_prefix", ValueBase(filename_prefix));
		pl->set_param("file_format", ValueBase(file_format));
	}
	return wid;
}

NodeViewModel::WriteRenderReport
NodeViewModel::render_write_nodes(
	int mode,
	int start_frame,
	int end_frame,
	int chunk_count,
	const String& base_dir_override)
{
	WriteRenderReport rep;
	if (!active_layer_ || !canvas_interface_ || !canvas_interface_->get_canvas())
		return rep;
	Canvas::Handle canvas = canvas_interface_->get_canvas();
	const Real fps = std::max(Real(1.0), Real(canvas->rend_desc().get_frame_rate()));
	const int scene_end = static_cast<int>(std::floor(double(canvas->rend_desc().get_time_end()) * fps + 0.5));
	const int f_start = std::max(0, start_frame);
	const int f_end = (end_frame < 0) ? std::max(f_start, scene_end) : std::max(f_start, end_frame);
	const int w = std::max(1, canvas->rend_desc().get_w());
	const int h = std::max(1, canvas->rend_desc().get_h());

	const String saved_display = active_layer_->get_param("active_display").get(String());
	const bool saved_preview = active_layer_->get_param("preview_mode").get(bool());
	const Time saved_time = canvas->get_time();

	// Always disable preview cache during Write node final export!
	active_layer_->set_param("preview_mode", ValueBase(false));

	struct PassJob {
		String node_id;
		String display_selector;
		String pass_name;
		String folder;
		String prefix;
		int leading_zeros;
		int f0, f1;
	};
	std::vector<PassJob> jobs;
	for (size_t i = 0; i < graph_.nodes.size(); ++i) {
		const LullabyGraphNode& n = graph_.nodes[i];
		if (!n.enabled || (n.type != "write" && n.type != "multi_layer_write"))
			continue;
		Layer::Handle pl = find_layer_for_node(n.id);
		if (pl && !pl->get_param("write_enabled").get(bool()))
			continue;
		String folder = pl ? pl->get_param("output_folder").get(String()) : String("frames");
		if (!base_dir_override.empty())
			folder = base_dir_override + "/" + folder;
		const String prefix = pl ? pl->get_param("filename_prefix").get(String()) : (n.name + "_");
		const int lz = pl ? std::max(1, pl->get_param("leading_zeros").get(int())) : 4;
		const int nf0 = pl ? std::max(f_start, pl->get_param("start_frame").get(int())) : f_start;
		const int raw_end = pl ? pl->get_param("end_frame").get(int()) : -1;
		const int nf1 = (raw_end < 0) ? f_end : std::min(f_end, raw_end);
		if (nf1 < nf0) continue;

		if (n.type == "write") {
			jobs.push_back({ n.id, n.id, n.name, folder, prefix, lz, nf0, nf1 });
		} else {
			// Multi-Layer Write: render each connected input port as its own pass!
			std::vector<String> pnames;
			const String pspec = pl ? pl->get_param("pass_names").get(String()) : String();
			size_t pos = 0;
			while (pos < pspec.size()) {
				size_t sc = pspec.find(';', pos);
				if (sc == String::npos) sc = pspec.size();
				pnames.push_back(pspec.substr(pos, sc - pos));
				pos = sc + 1;
			}
			const auto in_links = graph_.incoming_links(n.id, "image");
			for (size_t pi = 0; pi < in_links.size(); ++pi) {
				const int port = in_links[pi].to_port;
				const String pname = (port >= 0 && static_cast<size_t>(port) < pnames.size() && !pnames[port].empty())
					? pnames[port]
					: strprintf("pass%d", port);
				jobs.push_back({ n.id, n.id + "#" + std::to_string(port), pname, folder, prefix + pname + "_", lz, nf0, nf1 });
			}
		}
	}

	if (jobs.empty()) {
		active_layer_->set_param("active_display", ValueBase(saved_display));
		active_layer_->set_param("preview_mode", ValueBase(saved_preview));
		return rep;
	}

	// Render frames locally for mode 0 (Local) and mode 1 (Chunks)
	if (mode == 0 || mode == 1) {
		for (size_t ji = 0; ji < jobs.size(); ++ji) {
			const PassJob& jb = jobs[ji];
			FileSystemNative::instance()->directory_create_recursive(jb.folder);
			active_layer_->set_param("active_display", ValueBase(jb.display_selector));
			for (int fr = jb.f0; fr <= jb.f1; ++fr) {
				const std::vector<Color> rgba = render_canvas_software_rgba(canvas, w, h, Time(Real(fr) / fps));
				const String out_path = jb.folder + "/" + jb.prefix + pad_frame_num(fr, jb.leading_zeros) + ".png";
				if (PreviewCacheManager::write_rgba_png(out_path, w, h, rgba)) {
					rep.output_files.push_back(out_path);
					++rep.files_written;
				}
			}
		}
	}

	// Emit Chunk / Farm job manifest JSON for mode 1 (Chunks) or mode 2 (Farm)
	if (mode == 1 || mode == 2) {
		const String mdir = base_dir_override.empty() ? jobs.front().folder : base_dir_override;
		FileSystemNative::instance()->directory_create_recursive(mdir);
		const String mpath = mdir + (mode == 2 ? "/lullaby_farm_job.json" : "/lullaby_chunks_manifest.json");
		const int nchunks = std::max(1, chunk_count);
		std::ofstream ofs(mpath.c_str());
		if (ofs.is_open()) {
			ofs << "{\n  \"mode\": \"" << (mode == 2 ? "farm" : "chunks") << "\",\n";
			ofs << "  \"chunks\": " << nchunks << ",\n";
			ofs << "  \"start_frame\": " << f_start << ",\n";
			ofs << "  \"end_frame\": " << f_end << ",\n";
			ofs << "  \"passes\": [\n";
			for (size_t ji = 0; ji < jobs.size(); ++ji) {
				ofs << "    {\"node\": \"" << jobs[ji].node_id << "\", \"pass\": \"" << jobs[ji].pass_name
				    << "\", \"folder\": \"" << jobs[ji].folder << "\", \"prefix\": \"" << jobs[ji].prefix
				    << "\", \"start\": " << jobs[ji].f0 << ", \"end\": " << jobs[ji].f1 << "}"
				    << (ji + 1 < jobs.size() ? "," : "") << "\n";
			}
			ofs << "  ]\n}\n";
			rep.manifest_path = mpath;
		}
	}

	active_layer_->set_param("active_display", ValueBase(saved_display));
	active_layer_->set_param("preview_mode", ValueBase(saved_preview));
	canvas->set_time(saved_time);
	rep.ok = (mode == 2) ? !rep.manifest_path.empty() : (rep.files_written > 0);
	return rep;
}

bool
NodeViewModel::set_preview_resolution(int divisor)
{
	PreviewCacheManager::instance().set_preview_resolution(divisor);
	if (active_layer_)
		active_layer_->set_param("preview_resolution", ValueBase(PreviewCacheManager::instance().preview_resolution()));
	return true;
}

bool
NodeViewModel::set_composite_preview_cache(bool enabled)
{
	if (!active_layer_)
		return false;
	return active_layer_->set_param("composite_cache", ValueBase(enabled));
}

bool
NodeViewModel::flush_composite_preview_cache()
{
	PreviewCacheManager::instance().clear_all();
	if (active_layer_)
		active_layer_->set_param("flush_composite_cache", ValueBase(true));
	return true;
}

bool
NodeViewModel::set_progressive_preview(bool enabled)
{
	PreviewCacheManager::instance().set_progressive_preview(enabled);
	if (active_layer_)
		active_layer_->set_param("progressive_preview", ValueBase(enabled));
	return true;
}

std::vector<NodeViewModel::NodePerfEntry>
NodeViewModel::get_performance_report(bool trigger_eval)
{
	std::vector<NodePerfEntry> out;
	if (!active_layer_ || !canvas_interface_ || !canvas_interface_->get_canvas())
		return out;
	if (trigger_eval) {
		active_layer_->set_param("profile_enabled", ValueBase(true));
		Canvas::Handle canvas = canvas_interface_->get_canvas();
		ContextParams cp;
		cp.render_excluded_contexts = false;
		canvas->build_rendering_task(cp);
	}
	const String raw = active_layer_->get_param("last_perf_report").get(String());
	size_t pos = 0;
	while (pos < raw.size()) {
		size_t semi = raw.find(';', pos);
		if (semi == String::npos) semi = raw.size();
		const String ent = raw.substr(pos, semi - pos);
		std::vector<String> cols;
		size_t cp = 0;
		while (cp <= ent.size()) {
			size_t bar = ent.find('|', cp);
			if (bar == String::npos) bar = ent.size();
			cols.push_back(ent.substr(cp, bar - cp));
			if (bar == ent.size()) break;
			cp = bar + 1;
		}
		if (cols.size() >= 5) {
			NodePerfEntry e;
			e.id = cols[0];
			e.name = cols[1];
			e.type = cols[2];
			e.microseconds = std::atoll(cols[3].c_str());
			e.cache_hit = (cols[4] == "1");
			out.push_back(e);
		}
		pos = semi + 1;
	}
	return out;
}
