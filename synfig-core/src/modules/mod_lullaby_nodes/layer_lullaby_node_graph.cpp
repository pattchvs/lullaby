/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_nodes/layer_lullaby_node_graph.cpp
**	\brief Cobra DAG evaluator for Layer_LullabyNodeGraph (Harmony-style compositing).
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

#include "layer_lullaby_node_graph.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <set>
#include <unordered_map>
#include <vector>

#include <synfig/context.h>
#include <synfig/general.h>
#include <synfig/layers/layer_switch.h>
#include <synfig/localization.h>
#include <synfig/rendering/common/task/taskblend.h>
#include <synfig/rendering/common/task/taskblur.h>
#include <synfig/rendering/common/task/taskpixelprocessor.h>
#include <synfig/rendering/common/task/tasktransformation.h>

#endif

using namespace synfig;

SYNFIG_LAYER_INIT(Layer_LullabyNodeGraph);
SYNFIG_LAYER_SET_NAME(Layer_LullabyNodeGraph, "lullaby_node_graph");
SYNFIG_LAYER_SET_LOCAL_NAME(Layer_LullabyNodeGraph, N_("Node Graph"));
SYNFIG_LAYER_SET_CATEGORY(Layer_LullabyNodeGraph, N_("Other"));
SYNFIG_LAYER_SET_VERSION(Layer_LullabyNodeGraph, "1.0");

namespace {

enum ArtFilter
{
	ART_DEFAULT = 0, // Use the drawing node's read_* flags
	ART_UNDERLAY = 1,
	ART_COLOR_ART = 2,
	ART_LINE_ART = 3,
	ART_OVERLAY = 4
};

struct TransformResult
{
	Matrix matrix;
	Real z_depth;
	bool valid;

	TransformResult():
		z_depth(0.0),
		valid(false)
	{}
};

struct CompositeItem
{
	rendering::Task::Handle task;
	Real z_depth;
	std::vector<int> port_path;
	size_t stable_order;
};

struct GraphEvalContext
{
	const LullabyNodeGraph& graph;
	ContextParams context_params;
	std::unordered_map<String, Layer::Handle> layers_by_desc;
	std::unordered_map<String, TransformResult> transform_cache;
	std::set<String> transform_visiting;
	// Keyed by node_id + "#" + art_filter
	std::unordered_map<String, std::vector<CompositeItem>> image_cache;
	std::set<String> image_visiting;
	size_t next_order;

	GraphEvalContext(const LullabyNodeGraph& g, const ContextParams& cp, Canvas::ConstHandle sub_canvas):
		graph(g),
		context_params(cp),
		next_order(0)
	{
		if (sub_canvas)
			index_layers(sub_canvas);
	}

	void index_layers(Canvas::ConstHandle canvas)
	{
		if (!canvas)
			return;
		for (auto it = canvas->begin(); it != canvas->end(); ++it) {
			Layer::Handle layer = *it;
			if (!layer)
				continue;
			const String desc = layer->get_description();
			if (!desc.empty() && layers_by_desc.find(desc) == layers_by_desc.end())
				layers_by_desc[desc] = layer;
			// Recurse into organizational/Peg Group layers (but NOT into Switch drawing frames).
			if (!etl::handle<Layer_Switch>::cast_dynamic(layer)) {
				if (auto pc = etl::handle<Layer_PasteCanvas>::cast_dynamic(layer)) {
					if (pc->get_sub_canvas())
						index_layers(pc->get_sub_canvas());
				}
			}
		}
	}

	static rendering::Task::Handle clone_task(const rendering::Task::Handle& t)
	{
		return t ? t->clone_recursive() : rendering::Task::Handle();
	}

	static std::vector<CompositeItem> clone_items(const std::vector<CompositeItem>& items)
	{
		std::vector<CompositeItem> out;
		out.reserve(items.size());
		for (const auto& item : items) {
			CompositeItem copy;
			copy.task = clone_task(item.task);
			copy.z_depth = item.z_depth;
			copy.port_path = item.port_path;
			copy.stable_order = item.stable_order;
			out.push_back(copy);
		}
		return out;
	}

	static rendering::Task::Handle blend_pair(
		const rendering::Task::Handle& bottom,
		const rendering::Task::Handle& top,
		Color::BlendMethod method,
		Real amount = 1.0)
	{
		if (!top)
			return (method == Color::BLEND_ALPHA) ? rendering::Task::Handle() : bottom;
		if (!bottom && method == Color::BLEND_COMPOSITE && std::fabs(amount - Real(1.0)) < 1e-6)
			return top;

		rendering::TaskBlend::Handle tb(new rendering::TaskBlend());
		tb->blend_method = method;
		tb->amount = amount;
		tb->sub_task_a() = bottom;
		tb->sub_task_b() = top;
		return tb;
	}

	static rendering::Task::Handle flatten_items(std::vector<CompositeItem> items)
	{
		if (items.empty())
			return rendering::Task::Handle();

		// Back-to-front sort: higher z_depth = further back (Synfig convention),
		// tie-break by Composite port_path ascending (Harmony port 0 = backmost).
		std::stable_sort(items.begin(), items.end(),
			[](const CompositeItem& a, const CompositeItem& b) {
				const Real dz = a.z_depth - b.z_depth;
				if (std::fabs(dz) > Real(1e-7))
					return dz > 0.0;
				if (a.port_path != b.port_path)
					return a.port_path < b.port_path;
				return a.stable_order < b.stable_order;
			});

		rendering::Task::Handle acc;
		for (const auto& item : items) {
			if (!item.task)
				continue;
			if (!acc)
				acc = item.task;
			else
				acc = blend_pair(acc, item.task, Color::BLEND_COMPOSITE, 1.0);
		}
		return acc;
	}

	Layer::Handle find_layer(const LullabyGraphNode& node) const
	{
		const String key = !node.layer.empty() ? node.layer : node.id;
		auto it = layers_by_desc.find(key);
		if (it != layers_by_desc.end())
			return it->second;
		if (!node.name.empty()) {
			auto it2 = layers_by_desc.find(node.name);
			if (it2 != layers_by_desc.end())
				return it2->second;
		}
		return Layer::Handle();
	}

	TransformResult eval_transform(const String& node_id)
	{
		auto cached = transform_cache.find(node_id);
		if (cached != transform_cache.end())
			return cached->second;

		TransformResult result;
		result.valid = true;
		if (transform_visiting.count(node_id))
			return result; // Cycle guard

		const LullabyGraphNode* node = graph.find_node(node_id);
		if (!node)
			return result;

		transform_visiting.insert(node_id);

		// Compose upstream parent transform (first incoming transform link).
		const auto tlinks = graph.incoming_links(node_id, "transform");
		Matrix parent_m;
		Real parent_z = 0.0;
		if (!tlinks.empty()) {
			TransformResult parent_tr = eval_transform(tlinks.front().from);
			parent_m = parent_tr.matrix;
			parent_z = parent_tr.z_depth;
		}

		Matrix local_m;
		Real local_z = 0.0;
		if (node->enabled && (node->type == "peg" || node->type == "drawing")) {
			Layer::Handle layer = find_layer(*node);
			if (layer && (node->type != "peg" || layer->active())) {
				if (auto pc = etl::handle<Layer_PasteCanvas>::cast_dynamic(layer)) {
					local_m = pc->get_summary_transformation().get_matrix();
				}
				local_z = layer->get_z_depth();
			}
		}

		// Synfig Matrix3::operator*(rhs) computes row_i = (*this).get_transformed(rhs.row_i),
		// so (parent_m * local_m).get_transformed(v) == parent_m.get_transformed(local_m.get_transformed(v)):
		// child local transform applies first, then parent transform!
		result.matrix = parent_m * local_m;
		result.z_depth = parent_z + local_z;

		transform_visiting.erase(node_id);
		transform_cache[node_id] = result;
		return result;
	}

	rendering::Task::Handle build_canvas_task(Canvas::Handle canvas) const
	{
		if (!canvas)
			return rendering::Task::Handle();
		CanvasBase queue;
		Context ctx = canvas->get_context_sorted(context_params, queue);
		return ctx.build_rendering_task();
	}

	rendering::Task::Handle build_drawing_art_task(const LullabyGraphNode& node, Layer::Handle layer, ArtFilter filter) const
	{
		if (!layer || !layer->active() || !node.enabled)
			return rendering::Task::Handle();

		Layer::Handle active_frame;
		if (auto sw = etl::handle<Layer_Switch>::cast_dynamic(layer)) {
			active_frame = sw->get_current_layer();
			if (!active_frame || !active_frame->active())
				return rendering::Task::Handle();
		} else {
			active_frame = layer;
		}

		// Check if active_frame is a PasteCanvas containing Harmony's 4 art-layer sub-groups
		// ("Underlay", "ColorArt", "LineArt", "Overlay").
		rendering::Task::Handle content_task;
		if (auto frame_pc = etl::handle<Layer_PasteCanvas>::cast_dynamic(active_frame)) {
			Canvas::Handle frame_canvas = frame_pc->get_sub_canvas();
			if (frame_canvas) {
				std::unordered_map<String, Layer::Handle> art_groups;
				for (auto it = frame_canvas->begin(); it != frame_canvas->end(); ++it) {
					Layer::Handle child = *it;
					if (!child || !child->active())
						continue;
					const String d = child->get_description();
					if (d == "Underlay" || d == "ColorArt" || d == "LineArt" || d == "Overlay")
						art_groups[d] = child;
				}

				if (!art_groups.empty()) {
					auto want = [&](const char* art_name) -> bool {
						switch (filter) {
						case ART_UNDERLAY:  return String(art_name) == "Underlay";
						case ART_COLOR_ART: return String(art_name) == "ColorArt";
						case ART_LINE_ART:  return String(art_name) == "LineArt";
						case ART_OVERLAY:   return String(art_name) == "Overlay";
						case ART_DEFAULT:
						default:
							if (String(art_name) == "Underlay") return node.read_underlay;
							if (String(art_name) == "ColorArt") return node.read_color_art;
							if (String(art_name) == "LineArt")  return node.read_line_art;
							if (String(art_name) == "Overlay")  return node.read_overlay;
							return true;
						}
					};

					// Composite enabled art layers in Harmony's exact back-to-front order.
					for (const char* art_name : {"Underlay", "ColorArt", "LineArt", "Overlay"}) {
						if (!want(art_name))
							continue;
						auto it = art_groups.find(art_name);
						if (it == art_groups.end())
							continue;
						if (auto art_pc = etl::handle<Layer_PasteCanvas>::cast_dynamic(it->second)) {
							rendering::Task::Handle art_task = build_canvas_task(art_pc->get_sub_canvas());
							if (art_task) {
								const Matrix art_m = art_pc->get_summary_transformation().get_matrix();
								if (!art_m.is_identity()) {
									rendering::TaskTransformationAffine::Handle txf(new rendering::TaskTransformationAffine());
									txf->transformation->matrix = art_m;
									txf->sub_task() = art_task;
									art_task = txf;
								}
								content_task = content_task
									? blend_pair(content_task, art_task, Color::BLEND_COMPOSITE, art_pc->get_amount())
									: (std::fabs(art_pc->get_amount() - Real(1.0)) < 1e-6
										? art_task
										: blend_pair(rendering::Task::Handle(), art_task, Color::BLEND_COMPOSITE, art_pc->get_amount()));
							}
						}
					}
				} else {
					// Plain non-art-layer drawing: render whole frame for default/color_art/line_art.
					if (filter == ART_DEFAULT || filter == ART_COLOR_ART || filter == ART_LINE_ART)
						content_task = build_canvas_task(frame_canvas);
				}

				// Apply active_frame's own local transform if any.
				if (content_task) {
					const Matrix frame_m = frame_pc->get_summary_transformation().get_matrix();
					if (!frame_m.is_identity()) {
						rendering::TaskTransformationAffine::Handle txf(new rendering::TaskTransformationAffine());
						txf->transformation->matrix = frame_m;
						txf->sub_task() = content_task;
						content_task = txf;
					}
				}
			}
		} else {
			// Single leaf layer (e.g. image import inside Switch).
			if (filter == ART_DEFAULT || filter == ART_COLOR_ART) {
				CanvasBase q;
				q.push_back(active_frame);
				q.push_back(Layer::Handle());
				Context single_ctx(q.begin(), context_params);
				content_task = single_ctx.build_rendering_task();
			}
		}

		if (!content_task)
			return rendering::Task::Handle();

		// Apply drawing opacity (Layer_Composite::get_amount()).
		Real amount = node.opacity;
		if (auto comp = etl::handle<Layer_Composite>::cast_dynamic(layer))
			amount *= comp->get_amount();
		if (amount <= Real(1e-6))
			return rendering::Task::Handle();
		if (amount < Real(1.0) - Real(1e-6))
			content_task = blend_pair(rendering::Task::Handle(), content_task, Color::BLEND_COMPOSITE, amount);

		return content_task;
	}

	std::vector<CompositeItem> eval_image(const String& node_id, ArtFilter filter)
	{
		const String cache_key = node_id + "#" + std::to_string(static_cast<int>(filter));
		auto cached = image_cache.find(cache_key);
		if (cached != image_cache.end())
			return clone_items(cached->second);

		if (image_visiting.count(cache_key))
			return {}; // Cycle guard

		const LullabyGraphNode* node = graph.find_node(node_id);
		if (!node)
			return {};
		if (!node->enabled) {
			// In Harmony, disabling a Cutter or Effect bypasses it (passes port 0 through);
			// disabling a Drawing or Composite hides its output.
			if (node->type == "cutter" || node->type == "effect") {
				image_visiting.insert(cache_key);
				std::vector<CompositeItem> pass;
				const auto in_links = graph.incoming_links(node_id, "image");
				for (const auto& l : in_links) {
					if (l.to_port == 0) {
						auto sub = eval_image(l.from, filter);
						pass.insert(pass.end(), sub.begin(), sub.end());
					}
				}
				image_visiting.erase(cache_key);
				image_cache[cache_key] = clone_items(pass);
				return pass;
			}
			return {};
		}

		image_visiting.insert(cache_key);
		std::vector<CompositeItem> result;

		if (node->type == "drawing") {
			Layer::Handle layer = find_layer(*node);
			rendering::Task::Handle task = build_drawing_art_task(*node, layer, filter);
			if (task) {
				const TransformResult tr = eval_transform(node_id);
				if (!tr.matrix.is_identity()) {
					rendering::TaskTransformationAffine::Handle txf(new rendering::TaskTransformationAffine());
					txf->transformation->matrix = tr.matrix;
					txf->sub_task() = task;
					task = txf;
				}
				CompositeItem item;
				item.task = task;
				item.z_depth = tr.z_depth;
				item.stable_order = next_order++;
				result.push_back(item);
			}
		} else if (node->type == "art_layer") {
			ArtFilter sub_filter = ART_DEFAULT;
			if (node->art == "underlay")       sub_filter = ART_UNDERLAY;
			else if (node->art == "color_art") sub_filter = ART_COLOR_ART;
			else if (node->art == "line_art")  sub_filter = ART_LINE_ART;
			else if (node->art == "overlay")   sub_filter = ART_OVERLAY;

			const auto in_links = graph.incoming_links(node_id, "image");
			for (const auto& l : in_links) {
				auto sub = eval_image(l.from, sub_filter);
				result.insert(result.end(), sub.begin(), sub.end());
			}
		} else if (node->type == "auto_patch") {
			// Harmony Auto-Patch: ColorArt cut (normal / inverted=false) by LineArt!
			const auto in_links = graph.incoming_links(node_id, "image");
			std::vector<CompositeItem> color_items;
			std::vector<CompositeItem> line_items;
			for (const auto& l : in_links) {
				auto ci = eval_image(l.from, ART_COLOR_ART);
				auto li = eval_image(l.from, ART_LINE_ART);
				color_items.insert(color_items.end(), ci.begin(), ci.end());
				line_items.insert(line_items.end(), li.begin(), li.end());
			}
			if (!color_items.empty()) {
				Real z = color_items.front().z_depth;
				for (const auto& ci : color_items)
					z = std::min(z, ci.z_depth);
				rendering::Task::Handle color_task = flatten_items(color_items);
				rendering::Task::Handle line_task = flatten_items(line_items);
				rendering::Task::Handle patched = line_task
					? blend_pair(color_task, line_task, Color::BLEND_ALPHA_OVER, 1.0)
					: color_task;
				if (patched) {
					CompositeItem item;
					item.task = patched;
					item.z_depth = z;
					item.stable_order = next_order++;
					result.push_back(item);
				}
			}
		} else if (node->type == "cutter") {
			// Harmony Cutter: to_port 0 = image being cut, to_port 1 = matte.
			const auto in_links = graph.incoming_links(node_id, "image");
			std::vector<CompositeItem> img_items;
			std::vector<CompositeItem> matte_items;
			for (const auto& l : in_links) {
				if (l.to_port == 0) {
					auto sub = eval_image(l.from, filter);
					img_items.insert(img_items.end(), sub.begin(), sub.end());
				} else if (l.to_port == 1) {
					auto sub = eval_image(l.from, ART_DEFAULT);
					matte_items.insert(matte_items.end(), sub.begin(), sub.end());
				}
			}
			if (!img_items.empty()) {
				Real z = img_items.front().z_depth;
				for (const auto& it : img_items)
					z = std::min(z, it.z_depth);

				rendering::Task::Handle img_task = flatten_items(img_items);
				rendering::Task::Handle matte_task = flatten_items(matte_items);
				rendering::Task::Handle cut_task;
				if (!matte_task) {
					// Inverted cutter with empty matte -> nothing passes through;
					// Normal cutter with empty matte -> image passes through untouched.
					if (!node->inverted)
						cut_task = img_task;
				} else {
					const Color::BlendMethod method = node->inverted
						? Color::BLEND_ALPHA
						: Color::BLEND_ALPHA_OVER;
					cut_task = blend_pair(img_task, matte_task, method, 1.0);
				}
				if (cut_task) {
					CompositeItem item;
					item.task = cut_task;
					item.z_depth = z;
					item.stable_order = next_order++;
					result.push_back(item);
				}
			}
		} else if (node->type == "composite") {
			const auto in_links = graph.incoming_links(node_id, "image");
			std::vector<CompositeItem> collected;
			for (const auto& l : in_links) {
				auto sub = eval_image(l.from, filter);
				for (auto& item : sub) {
					item.port_path.insert(item.port_path.begin(), l.to_port);
					collected.push_back(item);
				}
			}
			if (node->mode == "bitmap") {
				if (!collected.empty()) {
					Real z = collected.front().z_depth;
					for (const auto& it : collected)
						z = std::min(z, it.z_depth);
					rendering::Task::Handle flat = flatten_items(collected);
					if (flat) {
						CompositeItem item;
						item.task = flat;
						item.z_depth = z;
						item.stable_order = next_order++;
						result.push_back(item);
					}
				}
			} else {
				// Pass-Through Composite: preserve individual (z_depth, port_path) items!
				result = collected;
			}
		} else if (node->type == "effect") {
			const auto in_links = graph.incoming_links(node_id, "image");
			std::vector<CompositeItem> sub_items;
			for (const auto& l : in_links) {
				auto sub = eval_image(l.from, filter);
				sub_items.insert(sub_items.end(), sub.begin(), sub.end());
			}
			if (!sub_items.empty()) {
				Real z = sub_items.front().z_depth;
				for (const auto& it : sub_items)
					z = std::min(z, it.z_depth);
				rendering::Task::Handle flat = flatten_items(sub_items);
				if (flat) {
					if (node->effect_type == "blur") {
						Real radius = 0.05;
						auto it = node->params.find("radius");
						if (it != node->params.end())
							radius = std::max(Real(0.0), Real(std::atof(it->second.c_str())));
						if (radius > Real(1e-5)) {
							rendering::TaskBlur::Handle blur(new rendering::TaskBlur());
							blur->blur.size = Vector(radius, radius);
							blur->blur.type = rendering::Blur::GAUSSIAN;
							blur->sub_task() = flat;
							flat = blur;
						}
					} else if (node->effect_type == "opacity" || node->effect_type == "transparency" || node->effect_type == "fade") {
						if (node->opacity <= Real(1e-6))
							flat = rendering::Task::Handle();
						else if (node->opacity < Real(1.0) - Real(1e-6))
							flat = blend_pair(rendering::Task::Handle(), flat, Color::BLEND_COMPOSITE, node->opacity);
					}
					if (flat) {
						CompositeItem item;
						item.task = flat;
						item.z_depth = z;
						item.stable_order = next_order++;
						result.push_back(item);
					}
				}
			}
		} else if (node->type == "display") {
			const auto in_links = graph.incoming_links(node_id, "image");
			for (const auto& l : in_links) {
				auto sub = eval_image(l.from, filter);
				for (auto& item : sub) {
					item.port_path.insert(item.port_path.begin(), l.to_port);
					result.push_back(item);
				}
			}
		}

		image_visiting.erase(cache_key);
		image_cache[cache_key] = clone_items(result);
		return result;
	}
};

} // anonymous namespace

Layer_LullabyNodeGraph::Layer_LullabyNodeGraph():
	param_graph_xml(ValueBase(String()))
{
	SET_INTERPOLATION_DEFAULTS();
	SET_STATIC_DEFAULTS();
}

Layer_LullabyNodeGraph::~Layer_LullabyNodeGraph()
{
}

String
Layer_LullabyNodeGraph::get_local_name() const
{
	return _("Node Graph");
}

const LullabyNodeGraph&
Layer_LullabyNodeGraph::get_parsed_graph() const
{
	const String xml = param_graph_xml.get(String());
	if (xml != cached_graph_xml_) {
		cached_graph_xml_ = xml;
		String err;
		if (!LullabyNodeGraph::parse_xml(xml, cached_graph_, &err)) {
			synfig::warning("Layer_LullabyNodeGraph: invalid graph_xml: %s", err.c_str());
			cached_graph_.clear();
		}
	}
	return cached_graph_;
}

bool
Layer_LullabyNodeGraph::set_param(const String& param, const ValueBase& value)
{
	if (param == "graph_xml" && value.same_type_as(String())) {
		param_graph_xml = value;
		return true;
	}
	return Layer_PasteCanvas::set_param(param, value);
}

ValueBase
Layer_LullabyNodeGraph::get_param(const String& param) const
{
	EXPORT_VALUE(param_graph_xml);
	EXPORT_NAME();
	EXPORT_VERSION();
	return Layer_PasteCanvas::get_param(param);
}

Layer::Vocab
Layer_LullabyNodeGraph::get_param_vocab() const
{
	Layer::Vocab ret(Layer_PasteCanvas::get_param_vocab());
	ret.push_back(ParamDesc("graph_xml")
		.set_local_name(_("Node Graph"))
		.set_description(_("Harmony-style compositing and transform node graph definition"))
		.set_static(true)
	);
	return ret;
}

Rect
Layer_LullabyNodeGraph::get_full_bounding_rect(Context context) const
{
	if (is_disabled() || Color::is_onto(get_blend_method()) || !get_sub_canvas())
		return context.get_full_bounding_rect();
	const LullabyNodeGraph& graph = get_parsed_graph();
	if (graph.empty())
		return Layer_PasteCanvas::get_full_bounding_rect(context);
	// Graphs may apply arbitrary Peg transforms; return infinite so Cobra never clips transformed drawings.
	return Rect::infinite();
}

rendering::Task::Handle
Layer_LullabyNodeGraph::build_rendering_task_vfunc(Context context) const
{
	const LullabyNodeGraph& graph = get_parsed_graph();
	if (graph.empty() || !get_sub_canvas())
		return Layer_PasteCanvas::build_rendering_task_vfunc(context);

	String output_id = graph.output_node_id;
	if (output_id.empty()) {
		for (const auto& n : graph.nodes) {
			if (n.type == "display") {
				output_id = n.id;
				break;
			}
		}
	}
	if (output_id.empty()) {
		for (const auto& n : graph.nodes) {
			if (n.type == "composite")
				output_id = n.id;
		}
	}
	if (output_id.empty())
		return context.build_rendering_task();

	ContextParams sub_params(context.get_params());
	apply_z_range_to_params(sub_params);

	GraphEvalContext eval(graph, sub_params, get_sub_canvas());
	std::vector<CompositeItem> items = eval.eval_image(output_id, ART_DEFAULT);
	rendering::Task::Handle sub_task = GraphEvalContext::flatten_items(items);

	if (sub_task) {
		const Matrix m = get_summary_transformation().get_matrix();
		if (!m.is_identity()) {
			rendering::TaskTransformationAffine::Handle txf(new rendering::TaskTransformationAffine());
			txf->transformation->matrix = m;
			txf->sub_task() = sub_task;
			sub_task = txf;
		}

		if (get_canvas() && get_sub_canvas()->get_root() != get_canvas()->get_root()) {
			rendering::TaskPixelGamma::Handle task_gamma(new rendering::TaskPixelGamma());
			task_gamma->gamma = get_canvas()->get_root()->rend_desc().get_gamma()
			                  / get_sub_canvas()->get_root()->rend_desc().get_gamma();
			task_gamma->sub_task() = sub_task;
			if (!task_gamma->is_transparent())
				sub_task = task_gamma;
		}
	}

	rendering::TaskBlend::Handle task_blend(new rendering::TaskBlend());
	task_blend->amount = get_amount() * Context::z_depth_visibility(context.get_params(), *this);
	task_blend->blend_method = get_blend_method();
	task_blend->sub_task_a() = context.build_rendering_task();
	task_blend->sub_task_b() = sub_task;
	return task_blend;
}
