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

#include "curve_deformation.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <list>
#include <map>
#include <memory>
#include <mutex>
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
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/software/task/tasksw.h>
#include <synfig/valuenode.h>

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
	ART_OVERLAY = 4,
	ART_PATCH = 5 // Auto-Patch: each drawing's Color Art without its own Line Art
};

struct ColorOverrideRule
{
	Color src;
	Color dst;
	float tolerance;

	ColorOverrideRule(): tolerance(0.08f) {}
};

static bool parse_hex_color(const String& raw, Color& out)
{
	String s = raw;
	while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.erase(s.begin());
	while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.pop_back();
	if (s.empty())
		return false;
	if (s[0] == '#')
		s.erase(s.begin());
	if (s.size() != 6 && s.size() != 8)
		return false;

	auto hex_byte = [&](size_t pos, unsigned int& val) -> bool {
		char buf[3] = { s[pos], s[pos + 1], '\0' };
		char* endp = nullptr;
		val = static_cast<unsigned int>(std::strtoul(buf, &endp, 16));
		return endp == buf + 2;
	};
	unsigned int r = 0, g = 0, b = 0, a = 255;
	if (!hex_byte(0, r) || !hex_byte(2, g) || !hex_byte(4, b))
		return false;
	if (s.size() == 8 && !hex_byte(6, a))
		return false;
	out = Color(r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f);
	return true;
}

static bool resolve_color_or_palette(
	Canvas::ConstHandle root_canvas,
	const String& token,
	Color& out )
{
	String trimmed = token;
	while (!trimmed.empty() && (trimmed.front() == ' ' || trimmed.front() == '\t')) trimmed.erase(trimmed.begin());
	while (!trimmed.empty() && (trimmed.back() == ' ' || trimmed.back() == '\t')) trimmed.pop_back();
	if (trimmed.empty())
		return false;

	if (parse_hex_color(trimmed, out))
		return true;

	// Resolve T1.1 exported palette ValueNode color by ID on root canvas
	if (root_canvas) {
		try {
			ValueNode::ConstHandle vn = root_canvas->find_value_node(trimmed, false);
			if (vn && vn->get_type() == type_color) {
				out = (*vn)(root_canvas->get_time()).get(Color());
				return true;
			}
		} catch (...) {
			// Fall through if ID is not exported on this canvas
		}
	}
	return false;
}

static Real param_real(const LullabyGraphNode& node, const String& key, Real fallback)
{
	auto it = node.params.find(key);
	if (it == node.params.end() || it->second.empty())
		return fallback;
	return Real(std::atof(it->second.c_str()));
}

static bool param_bool(const LullabyGraphNode& node, const String& key, bool fallback)
{
	auto it = node.params.find(key);
	if (it == node.params.end() || it->second.empty())
		return fallback;
	const String& v = it->second;
	return v == "1" || v == "true" || v == "TRUE" || v == "yes";
}

//! Parameters of a node: from its `lullaby_node_params` layer, which can be animated, else from the graph.
struct NodeValues
{
	const LullabyGraphNode& node;
	Layer::Handle layer;

	Real real(const String& key, Real fallback) const
	{
		if (!layer)
			return param_real(node, key, fallback);
		if (key == "offset_x" || key == "offset_y")
			return layer->get_param("displacement").get(Vector())[key == "offset_x" ? 0 : 1];
		return layer->get_param(key).get(Real());
	}

	bool flag(const String& key, bool fallback) const
	{
		return layer ? layer->get_param(key).get(bool()) : param_bool(node, key, fallback);
	}

	bool inverted() const
		{ return layer ? layer->get_param("inverted").get(bool()) : node.inverted; }

	bool enabled() const
		{ return node.enabled && (!layer || (layer->active() && layer->get_param("enabled").get(bool()))); }

	//! False when the node has no color of its own.
	bool color(const Canvas::ConstHandle& root, Color& out) const
	{
		if (layer) {
			if (layer->get_param("use_source_color").get(bool()))
				return false;
			out = layer->get_param("color").get(Color());
			return true;
		}
		std::map<String, String>::const_iterator it = node.params.find("color");
		return it != node.params.end() && it->second != "source" && resolve_color_or_palette(root, it->second, out);
	}
};

class TaskNodeColorizeAlpha : public rendering::TaskPixelProcessor
{
public:
	typedef etl::handle<TaskNodeColorizeAlpha> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	Color tint;
	float alpha_scale;

	TaskNodeColorizeAlpha(): tint(Color::black()), alpha_scale(1.0f) {}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeColorizeAlpha::token(
	DescAbstract<TaskNodeColorizeAlpha>("LullabyNodeColorizeAlpha") );

class TaskNodeColorizeAlphaSW : public TaskNodeColorizeAlpha, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeColorizeAlphaSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		RectInt r = target_rect;
		if (!r.valid())
			return true;
		const VectorInt offset = get_offset();
		RectInt ra = sub_task()->target_rect + r.get_min() + offset;
		if (!ra.valid())
			return true;
		rect_set_intersect(ra, ra, r);
		if (!ra.valid())
			return true;

		LockWrite ldst(this);
		if (!ldst) return false;
		LockRead lsrc(sub_task());
		if (!lsrc) return false;

		const Surface& src = lsrc->get_surface();
		Surface& dst = ldst->get_surface();
		const float tr = tint.get_r();
		const float tg = tint.get_g();
		const float tb = tint.get_b();
		const float ta = tint.get_a() * alpha_scale;

		for (int y = ra.miny; y < ra.maxy; ++y) {
			const Color* s = &src[y - r.miny + offset[1]][ra.minx - r.minx + offset[0]];
			Color* d = &dst[y][ra.minx];
			for (int x = ra.minx; x < ra.maxx; ++x, ++s, ++d) {
				const float out_a = std::max(0.0f, std::min(1.0f, s->get_a() * ta));
				if (out_a > 1e-6f)
					*d = Color(tr, tg, tb, out_a);
				else
					*d = Color::alpha();
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeColorizeAlphaSW::token(
	DescReal<TaskNodeColorizeAlphaSW, TaskNodeColorizeAlpha>("LullabyNodeColorizeAlphaSW") );

class TaskNodeColourOverride : public rendering::TaskPixelProcessor
{
public:
	typedef etl::handle<TaskNodeColourOverride> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	std::vector<ColorOverrideRule> rules;
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeColourOverride::token(
	DescAbstract<TaskNodeColourOverride>("LullabyNodeColourOverride") );

class TaskNodeColourOverrideSW : public TaskNodeColourOverride, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeColourOverrideSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		RectInt r = target_rect;
		if (!r.valid())
			return true;
		const VectorInt offset = get_offset();
		RectInt ra = sub_task()->target_rect + r.get_min() + offset;
		if (!ra.valid())
			return true;
		rect_set_intersect(ra, ra, r);
		if (!ra.valid())
			return true;

		LockWrite ldst(this);
		if (!ldst) return false;
		LockRead lsrc(sub_task());
		if (!lsrc) return false;

		const Surface& src = lsrc->get_surface();
		Surface& dst = ldst->get_surface();

		for (int y = ra.miny; y < ra.maxy; ++y) {
			const Color* s = &src[y - r.miny + offset[1]][ra.minx - r.minx + offset[0]];
			Color* d = &dst[y][ra.minx];
			for (int x = ra.minx; x < ra.maxx; ++x, ++s, ++d) {
				Color out = *s;
				if (out.get_a() > 1e-4f) {
					for (size_t k = 0; k < rules.size(); ++k) {
						const ColorOverrideRule& rule = rules[k];
						const float dr = out.get_r() - rule.src.get_r();
						const float dg = out.get_g() - rule.src.get_g();
						const float db = out.get_b() - rule.src.get_b();
						const float dist2 = dr*dr + dg*dg + db*db;
						if (dist2 <= rule.tolerance * rule.tolerance) {
							out.set_r(rule.dst.get_r());
							out.set_g(rule.dst.get_g());
							out.set_b(rule.dst.get_b());
							out.set_a(out.get_a() * rule.dst.get_a());
							break;
						}
					}
				}
				*d = out;
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeColourOverrideSW::token(
	DescReal<TaskNodeColourOverrideSW, TaskNodeColourOverride>("LullabyNodeColourOverrideSW") );

struct TransformResult
{
	Matrix matrix;        // parent_matrix * local_matrix
	Matrix parent_matrix;
	Matrix local_matrix;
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
	Real amount;
	std::vector<int> port_path;
	size_t stable_order;

	// Only filled to find the drawing under a click.
	Layer::Handle drawing;
	std::shared_ptr<const std::vector<CompositeItem>> parts; // what a Cutter, an effect or a bitmap Composite joined
	Matrix matrix;                                           // of the drawing inside its parents, or of `parts`
	bool is_cut;
	bool is_locked;

	CompositeItem(): z_depth(0.0), amount(1.0), stable_order(0), is_cut(false), is_locked(false) {}
};

// Preview/WorkArea Drawing Sprite Cache (Harmony-style texture cache for cutout rigs):
// Static drawings inside a Node Graph are rasterized ONCE into tight uncompressed SurfaceSW
// sprites and re-used across playback/scrub frames so Peg animation composites sprites
// instead of re-tessellating hundreds of thousands of Bezier chunks every frame.
// Final renders (render_excluded_contexts == false) always bypass this cache for bit-identical vector output.
struct SpriteKey
{
	GUID frame_guid;
	int art_mask;
	uint64_t content_serial;

	bool operator<(const SpriteKey& o) const
	{
		if (art_mask != o.art_mask) return art_mask < o.art_mask;
		if (content_serial != o.content_serial) return content_serial < o.content_serial;
		return frame_guid < o.frame_guid;
	}
};

struct SpriteEntry
{
	SpriteKey key;
	rendering::SurfaceResource::Handle surface;
	Rect world_bounds;
	int width;
	int height;
	size_t bytes;
	bool empty;
};

class DrawingSpriteCache
{
private:
	static constexpr size_t MAX_BYTES = 128u * 1024u * 1024u;
	static constexpr size_t MAX_ITEMS = 1024u;
	std::mutex mutex_;
	std::list<SpriteEntry> lru_;
	std::map<SpriteKey, std::list<SpriteEntry>::iterator> index_;
	size_t total_bytes_;

	DrawingSpriteCache(): total_bytes_(0) {}

public:
	static DrawingSpriteCache& instance()
	{
		// Process-lifetime heap singleton avoids static-destruction-order issues on macOS/Windows.
		static DrawingSpriteCache* cache = new DrawingSpriteCache();
		return *cache;
	}

	bool lookup(const SpriteKey& key, SpriteEntry& out)
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = index_.find(key);
		if (it == index_.end())
			return false;
		lru_.splice(lru_.begin(), lru_, it->second);
		out = *it->second;
		return true;
	}

	void store(const SpriteEntry& entry)
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = index_.find(entry.key);
		if (it != index_.end()) {
			total_bytes_ -= it->second->bytes;
			lru_.erase(it->second);
			index_.erase(it);
		}
		lru_.push_front(entry);
		index_[entry.key] = lru_.begin();
		total_bytes_ += entry.bytes;
		while (lru_.size() > MAX_ITEMS || total_bytes_ > MAX_BYTES) {
			const SpriteEntry& back = lru_.back();
			total_bytes_ -= back.bytes;
			index_.erase(back.key);
			lru_.pop_back();
		}
	}
};

inline void fnv_mix(uint64_t& h, uint64_t v)
{
	h ^= v;
	h *= 1099511628211ULL;
}

inline int art_mask_for(const LullabyGraphNode& node, ArtFilter filter)
{
	switch (filter) {
	case ART_UNDERLAY:  return 1;
	case ART_COLOR_ART: return 2;
	case ART_LINE_ART:  return 4;
	case ART_OVERLAY:   return 8;
	case ART_PATCH:
	case ART_DEFAULT:
	default:
		return (node.read_underlay  ? 1 : 0)
		     | (node.read_color_art ? 2 : 0)
		     | (node.read_line_art  ? 4 : 0)
		     | (node.read_overlay   ? 8 : 0);
	}
}

inline int art_bit_for_name(const String& d)
{
	if (d == "Underlay") return 1;
	if (d == "ColorArt") return 2;
	if (d == "LineArt")  return 4;
	if (d == "Overlay")  return 8;
	return 0;
}

bool compute_drawing_fingerprint(const Layer::Handle& layer, int art_mask, uint64_t& h, int depth = 0)
{
	if (!layer)
		return true;
	fnv_mix(h, layer->get_change_serial());
	fnv_mix(h, layer->active() ? 1ULL : 0ULL);
	if (!layer->active())
		return true;

	for (const auto& kv : layer->dynamic_param_list()) {
		const ValueNode::Handle& vn = kv.second;
		if (!vn)
			continue;
		if (vn->is_time_dependent())
			return false; // Animated geometry/color inside drawing -> render live.
		fnv_mix(h, vn->get_change_serial());
	}

	if (auto pc = etl::handle<Layer_PasteCanvas>::cast_dynamic(layer)) {
		Canvas::Handle sub = pc->get_sub_canvas();
		if (sub) {
			bool has_art_groups = false;
			if (depth == 0) {
				for (auto it = sub->begin(); it != sub->end(); ++it) {
					if (*it && art_bit_for_name((*it)->get_description()) != 0) {
						has_art_groups = true;
						break;
					}
				}
			}
			for (auto it = sub->begin(); it != sub->end(); ++it) {
				Layer::Handle child = *it;
				if (!child)
					continue;
				if (has_art_groups) {
					const int bit = art_bit_for_name(child->get_description());
					if (bit != 0 && (art_mask & bit) == 0)
						continue;
				}
				if (!compute_drawing_fingerprint(child, art_mask, h, depth + 1))
					return false;
			}
		}
	}
	return true;
}

struct GraphEvalContext
{
	const LullabyNodeGraph& graph;
	ContextParams context_params;
	Canvas::ConstHandle layers_canvas;
	Canvas::ConstHandle root_canvas;
	std::unordered_map<String, Layer::Handle> layers_by_desc;
	std::unordered_map<String, TransformResult> transform_cache;
	std::set<String> transform_visiting;
	// Keyed by node_id + "#" + art_filter
	std::unordered_map<String, std::vector<CompositeItem>> image_cache;
	std::set<String> image_visiting;
	size_t next_order;
	bool picking = false; // keep in the items what find_drawing_at() needs

	GraphEvalContext(const LullabyNodeGraph& g, const ContextParams& cp, Canvas::ConstHandle sub_canvas, Canvas::ConstHandle root_c):
		graph(g),
		context_params(cp),
		layers_canvas(sub_canvas),
		root_canvas(root_c),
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
			copy.amount = item.amount;
			copy.port_path = item.port_path;
			copy.stable_order = item.stable_order;
			copy.drawing = item.drawing;
			copy.parts = item.parts;
			copy.matrix = item.matrix;
			copy.is_cut = item.is_cut;
			copy.is_locked = item.is_locked;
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

	static void sort_items(std::vector<CompositeItem>& items)
	{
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
	}

	//! Remember what was joined in an item, to look inside it on a click.
	void keep_parts(CompositeItem& item, const std::vector<CompositeItem>& parts) const
	{
		if (picking)
			item.parts = std::make_shared<std::vector<CompositeItem>>(clone_items(parts));
	}

	static bool is_visible_at(const rendering::Task::Handle& task, const Point& point)
	{
		rendering::Renderer::Handle renderer = rendering::Renderer::get_renderer("software");
		if (!task || !renderer)
			return false;
		// One pixel, with the size it has in a small preview, so thin lines can be clicked.
		const Vector half(1.0/240.0, 1.0/240.0);
		rendering::SurfaceResource::Handle surface(new rendering::SurfaceResource());
		surface->create(1, 1);
		rendering::Task::Handle pixel = task->clone_recursive();
		pixel->target_surface = surface;
		pixel->target_rect = RectInt(0, 0, 1, 1);
		pixel->source_rect = Rect(point - half, point + half);
		renderer->run(rendering::Task::List(1, pixel));
		rendering::SurfaceResource::LockRead<rendering::SurfaceSW> lock(surface);
		return lock && lock->get_surface()[0][0].get_a() >= 0.25f;
	}

	//! The drawing in front at a point, from items made with `picking`.
	static Layer::Handle find_drawing_at(std::vector<CompositeItem> items, const Point& point, const ContextParams& params)
	{
		sort_items(items);
		for (std::vector<CompositeItem>::const_reverse_iterator item = items.rbegin(); item != items.rend(); ++item) {
			if (item->amount <= 1e-6 || (item->is_locked && !params.ignore_hit_locked))
				continue;
			if ((item->is_cut || !item->parts) && !is_visible_at(item->task, point))
				continue;
			Matrix back = item->matrix;
			if (!back.is_invertible())
				continue;
			const Point inner = back.invert().get_transformed(point);
			if (item->parts) {
				if (Layer::Handle drawing = find_drawing_at(*item->parts, inner, params))
					return drawing;
				continue;
			}
			if (!item->drawing || (item->drawing->is_hit_locked() && !params.ignore_hit_locked))
				continue;
			// Layers that became nodes can still be opened with a click, as outside of a graph.
			if (!etl::handle<Layer_Switch>::cast_dynamic(item->drawing)) {
				CanvasBase queue;
				queue.push_back(item->drawing);
				queue.push_back(Layer::Handle());
				if (Layer::Handle layer = Context(queue.begin(), params).hit_check(inner))
					return layer;
			}
			return item->drawing;
		}
		return Layer::Handle();
	}

	static rendering::Task::Handle flatten_items(std::vector<CompositeItem> items)
	{
		if (items.empty())
			return rendering::Task::Handle();
		sort_items(items);

		rendering::Task::Handle acc;
		for (const auto& item : items) {
			if (!item.task)
				continue;
			if (!acc) {
				if (item.amount < Real(1.0) - Real(1e-6))
					acc = blend_pair(rendering::Task::Handle(), item.task, Color::BLEND_COMPOSITE, item.amount);
				else
					acc = item.task;
			} else {
				acc = blend_pair(acc, item.task, Color::BLEND_COMPOSITE, item.amount);
			}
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

	NodeValues values_of(const LullabyGraphNode& node) const
	{
		Layer::Handle layer;
		if ((node.type == "effect" || node.type == "cutter" || node.type == "retime_transform" || node.type == "loop_transform") && !node.layer.empty()) {
			auto it = layers_by_desc.find(node.layer);
			if (it != layers_by_desc.end() && it->second->get_name() == "lullaby_node_params")
				layer = it->second;
		}
		return NodeValues{ node, layer };
	}

	//! Evaluate \a evaluate with the graph layers temporarily set to \a source.
	template<typename F>
	void at_time(const LullabyGraphNode& node, const Time& source, const F& evaluate) const
	{
		const NodeValues values = values_of(node);
		const Time now = layers_canvas ? layers_canvas->get_time() : Time(0.0);

		// What is known about this frame is not valid in the other, except for the nodes that wait for this one
		GraphEvalContext other(graph, context_params, Canvas::ConstHandle(), root_canvas);
		other.layers_canvas = layers_canvas;
		other.layers_by_desc = layers_by_desc;
		other.transform_visiting = transform_visiting;
		other.image_visiting = image_visiting;
		other.picking = picking;

		if (!layers_canvas || !values.enabled() || source.is_equal(now)) {
			evaluate(other);
			return;
		}
		struct TimeGuard
		{
			const Canvas& canvas;
			const Time back;
			TimeGuard(const Canvas& canvas, const Time& time): canvas(canvas), back(canvas.get_time()) { go(time); }
			~TimeGuard() { go(back); }
			void go(const Time& time) const { canvas.set_time(time); canvas.load_resources(time); }
		} guard(*layers_canvas, source);
		evaluate(other);
	}

	//! Harmony Retime: run \a evaluate with the layers of the graph at the time that the node asks for.
	//! The tasks built there keep the values they were made with, so the layers can go back after it.
	template<typename F>
	void at_source_time(const LullabyGraphNode& node, const F& evaluate) const
	{
		const NodeValues values = values_of(node);
		const Time now = layers_canvas ? layers_canvas->get_time() : Time(0.0);
		const Time source = values.layer ? values.layer->get_param("source_time").get(Time()) : now;
		at_time(node, source, evaluate);
	}

	//! Compute wrapped source time and cycle index for a Loop / Loop-Transformation node.
	void resolve_loop_time(const LullabyGraphNode& node, Time& out_source, int& out_cycle, int& out_mode, Time& out_t0, Time& out_t1) const
	{
		const NodeValues values = values_of(node);
		const Time now = layers_canvas ? layers_canvas->get_time() : Time(0.0);
		out_source = now;
		out_cycle = 0;
		out_mode = 0;
		out_t0 = Time(0.0);
		out_t1 = Time(1.0);
		if (!values.layer || !values.enabled())
			return;

		out_t0 = values.layer->get_param("loop_start").get(Time());
		out_t1 = values.layer->get_param("loop_end").get(Time());
		out_mode = values.layer->get_param("loop_type").get(int());
		const double d0 = double(out_t0);
		const double d1 = double(out_t1);
		const double dur = d1 - d0;
		const double cur = double(now);
		if (dur <= 1e-6 || cur < d0)
			return;

		const double elapsed = cur - d0;
		const int cycle = static_cast<int>(std::floor(elapsed / dur + 1e-9));
		const double rem = std::max(0.0, elapsed - double(cycle) * dur);
		out_cycle = cycle;
		if (out_mode == 1) {
			// Ping-Pong
			out_source = (cycle % 2 == 1) ? Time(d1 - rem) : Time(d0 + rem);
		} else {
			// Repeat or Repeat and Offset
			out_source = Time(d0 + rem);
		}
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
			TransformResult parent_tr;
			if (node->type == "retime_transform") {
				at_source_time(*node, [&](GraphEvalContext& other) { parent_tr = other.eval_transform(tlinks.front().from); });
			} else if (node->type == "loop_transform") {
				Time src_t, t0, t1;
				int cycle = 0, mode = 0;
				resolve_loop_time(*node, src_t, cycle, mode, t0, t1);
				at_time(*node, src_t, [&](GraphEvalContext& other) { parent_tr = other.eval_transform(tlinks.front().from); });
				if (mode == 2 && cycle != 0) {
					TransformResult tr0, tr1;
					at_time(*node, t0, [&](GraphEvalContext& other) { tr0 = other.eval_transform(tlinks.front().from); });
					at_time(*node, t1, [&](GraphEvalContext& other) { tr1 = other.eval_transform(tlinks.front().from); });
					const Vector stride = tr1.matrix.get_transformed(Point(0, 0)) - tr0.matrix.get_transformed(Point(0, 0));
					const Real z_stride = tr1.z_depth - tr0.z_depth;
					parent_tr.matrix = Matrix().set_translate(stride * Real(cycle)) * parent_tr.matrix;
					parent_tr.z_depth += z_stride * Real(cycle);
				}
			} else {
				parent_tr = eval_transform(tlinks.front().from);
			}
			parent_m = parent_tr.matrix;
			parent_z = parent_tr.z_depth;
			// Drawings bend with a deformer. A Peg below it holds on to the end of the curve.
			if (node->type == "peg" || node->type == "apply_peg")
				parent_m = parent_m*find_tip_matrix(node_id);
		}

		Matrix local_m;
		Real local_z = 0.0;
		// Deformer nodes only carry the parent transform; they act on the drawing's contours.
		if (node->enabled && (node->type == "peg" || node->type == "drawing")) {
			Layer::Handle layer = find_layer(*node);
			if (layer && (node->type != "peg" || layer->active())) {
				if (auto pc = etl::handle<Layer_PasteCanvas>::cast_dynamic(layer)) {
					local_m = pc->get_summary_transformation().get_matrix();
				} else if (layer->get_name() == "translate") {
					const Vector tr_v = layer->get_param("origin").get(Vector());
					local_m.set_translate(tr_v);
				}
				local_z = layer->get_z_depth();
			}
		}

		// Synfig Matrix3::operator*(rhs) computes row_i = (*this).get_transformed(rhs.row_i),
		// so (parent_m * local_m).get_transformed(v) == parent_m.get_transformed(local_m.get_transformed(v)):
		// child local transform applies first, then parent transform!
		result.parent_matrix = parent_m;
		result.local_matrix = local_m;
		result.matrix = parent_m * local_m;
		result.z_depth = parent_z + local_z;

		transform_visiting.erase(node_id);
		transform_cache[node_id] = result;
		return result;
	}

	//! Rigid move of the end of the closest deformer above a node, from the rest to the pose.
	Matrix find_tip_matrix(const String& node_id) const
	{
		std::vector<BLinePoint> rest;
		const std::vector<CurveDeformation> deformations = find_deformations(node_id, &rest);
		Vector from, from_direction;
		if (deformations.empty() || !CurveDeformation::find_tip(rest, from, from_direction))
			return Matrix();
		Vector to = from, to_direction = from_direction;
		for (const CurveDeformation& deformation : deformations)
			deformation.carry(to, to_direction);
		const Angle turn = to_direction.angle() - from_direction.angle();
		return Matrix().set_translate(to)*Matrix().set_rotate(turn)*Matrix().set_translate(-from);
	}

	//! Curve deformers between a drawing and its Peg, the closest to the drawing first.
	//! `closest_rest` gets the rest curve of the closest one, even when it does not bend anything.
	std::vector<CurveDeformation> find_deformations(const String& drawing_id, std::vector<BLinePoint>* closest_rest = nullptr) const
	{
		std::vector<CurveDeformation> result;
		std::set<String> visited;
		String id = drawing_id;
		while (visited.insert(id).second) {
			const auto tlinks = graph.incoming_links(id, "transform");
			if (tlinks.empty())
				break;
			id = tlinks.front().from;
			const LullabyGraphNode* node = graph.find_node(id);
			if (node && (node->type == "retime_transform" || node->type == "loop_transform")) {
				// The deformers above it bend as in the looped/retimed frame
				std::vector<BLinePoint> rest;
				std::vector<CurveDeformation> above;
				// A loop of wires would come back here for ever
				if (!transform_visiting.count(id)) {
					auto run = [&](GraphEvalContext& other) {
						other.transform_visiting.insert(id);
						above = other.find_deformations(id, &rest);
					};
					if (node->type == "loop_transform") {
						Time src_t, t0, t1;
						int cycle = 0, mode = 0;
						resolve_loop_time(*node, src_t, cycle, mode, t0, t1);
						at_time(*node, src_t, run);
					} else {
						at_source_time(*node, run);
					}
				}
				result.insert(result.end(), above.begin(), above.end());
				if (closest_rest && closest_rest->empty())
					*closest_rest = rest;
				break;
			}
			if (!node || node->type != "deformer")
				break;
			Layer::Handle layer = node->enabled ? find_layer(*node) : Layer::Handle();
			if (!layer || !layer->active())
				continue;
			const ValueBase rest = layer->get_param("rest_bline");
			const ValueBase deformed = layer->get_param("deform_bline");
			if (rest.get_type() != type_list || deformed.get_type() != type_list)
				continue;
			if (closest_rest && closest_rest->empty())
				*closest_rest = rest.get_list_of(BLinePoint());
			CurveDeformation deformation(rest.get_list_of(BLinePoint()), deformed.get_list_of(BLinePoint()));
			if (deformation.is_active())
				result.push_back(deformation);
		}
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

	rendering::Task::Handle build_drawing_art_task(const LullabyGraphNode& node, Layer::Handle layer, ArtFilter filter,
		const std::vector<CurveDeformation>& deformations, const Matrix& local_matrix, bool* out_is_sprite = nullptr) const
	{
		if (out_is_sprite)
			*out_is_sprite = false;
		if (!layer || !layer->active() || !node.enabled)
			return rendering::Task::Handle();

		// Early opacity check before building any tasks or looking up cache.
		Real amount = node.opacity;
		if (auto comp = etl::handle<Layer_Composite>::cast_dynamic(layer))
			amount *= comp->get_amount();
		if (amount <= Real(1e-6))
			return rendering::Task::Handle();

		Layer::Handle active_frame;
		if (auto sw = etl::handle<Layer_Switch>::cast_dynamic(layer)) {
			active_frame = sw->get_current_layer();
			if (!active_frame || !active_frame->active())
				return rendering::Task::Handle();
		} else {
			active_frame = layer;
		}

		// In WorkArea preview (render_excluded_contexts == true), cache static vector drawings
		// as tight uncompressed SurfaceSW sprites so playback composites sprites instead of
		// re-rasterizing Bezier contours every frame. Final renders stay 100% vector.
		const bool use_sprite_cache = context_params.render_excluded_contexts
			&& static_cast<bool>(etl::handle<Layer_PasteCanvas>::cast_dynamic(active_frame));
		SpriteKey sprite_key;
		bool can_cache_sprite = false;
		if (use_sprite_cache) {
			const int amask = art_mask_for(node, filter);
			uint64_t serial = 14695981039346656037ULL;
			if (compute_drawing_fingerprint(active_frame, amask, serial, 0)) {
				if (!deformations.empty()) {
					// The sprite holds the deformed drawing, already placed by its own transform.
					for (const CurveDeformation& deformation : deformations)
						deformation.mix_hash(serial);
					for (int i = 0; i < 3; ++i)
						for (int j = 0; j < 2; ++j) {
							const double value = local_matrix.m[i][j];
							uint64_t bits;
							std::memcpy(&bits, &value, sizeof(bits));
							fnv_mix(serial, bits);
						}
				}
				sprite_key.frame_guid = active_frame->get_guid();
				sprite_key.art_mask = amask;
				sprite_key.content_serial = serial;
				can_cache_sprite = true;

				SpriteEntry hit;
				if (DrawingSpriteCache::instance().lookup(sprite_key, hit)) {
					if (hit.empty || !hit.surface)
						return rendering::Task::Handle();
					rendering::TaskSurface::Handle ts(new rendering::TaskSurface());
					ts->target_surface = hit.surface;
					ts->source_rect = hit.world_bounds;
					ts->target_rect = RectInt(0, 0, hit.width, hit.height);
					ts->use_source_bounds = true;
					if (out_is_sprite)
						*out_is_sprite = true;
					return ts;
				}
			}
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
						case ART_PATCH: // never asked here: eval_image() builds it from Color Art and Line Art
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

				// Apply active_frame's own local transform if it is a child inside a Switch
				// (when active_frame == layer, eval_transform(node_id) already applies layer's transform once).
				if (content_task && active_frame != layer) {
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

		if (!content_task) {
			if (can_cache_sprite) {
				SpriteEntry empty_entry;
				empty_entry.key = sprite_key;
				empty_entry.width = 0;
				empty_entry.height = 0;
				empty_entry.bytes = 0;
				empty_entry.empty = true;
				DrawingSpriteCache::instance().store(empty_entry);
			}
			return rendering::Task::Handle();
		}

		Matrix deform_matrix = local_matrix;
		for (const CurveDeformation& deformation : deformations) {
			content_task = deformation.map(content_task, deform_matrix);
			deform_matrix.set_identity();
		}

		// Populate sprite cache on miss in WorkArea preview mode.
		if (can_cache_sprite) {
			const Rect b = content_task->get_bounds();
			if (b.is_valid() && !b.is_full_infinite() && b.maxx > b.minx && b.maxy > b.miny) {
				const Real bw = b.maxx - b.minx;
				const Real bh = b.maxy - b.miny;
				Real ppu = 180.0; // ~1440x810 equivalent crispness on standard 8x4.5 stage
				const int max_dim = 768;
				const Real max_extent = std::max(bw, bh);
				if (max_extent * ppu + 4.0 > max_dim)
					ppu = std::max(Real(16.0), (max_dim - 4.0) / max_extent);

				const int w = std::max(4, std::min(max_dim, static_cast<int>(std::ceil(bw * ppu)) + 4));
				const int h = std::max(4, std::min(max_dim, static_cast<int>(std::ceil(bh * ppu)) + 4));
				const Real cx = 0.5 * (b.minx + b.maxx);
				const Real cy = 0.5 * (b.miny + b.maxy);
				const Real half_w = 0.5 * w / ppu;
				const Real half_h = 0.5 * h / ppu;
				const Rect padded(cx - half_w, cy - half_h, cx + half_w, cy + half_h);

				rendering::Renderer::Handle renderer = rendering::Renderer::get_renderer("software-preview");
				if (!renderer)
					renderer = rendering::Renderer::get_renderer("software");
				if (renderer) {
					rendering::SurfaceResource::Handle tmp_surf(new rendering::SurfaceResource());
					tmp_surf->create(w, h);
					rendering::Task::Handle bake_task = content_task->clone_recursive();
					bake_task->target_surface = tmp_surf;
					bake_task->target_rect = RectInt(0, 0, w, h);
					bake_task->source_rect = padded;

					rendering::Task::List bake_list;
					bake_list.push_back(bake_task);
					renderer->run(bake_list);

					if (tmp_surf->is_exists()) {
						SpriteEntry entry;
						entry.key = sprite_key;
						entry.surface = tmp_surf;
						entry.world_bounds = padded;
						entry.width = w;
						entry.height = h;
						entry.bytes = static_cast<size_t>(w) * static_cast<size_t>(h) * sizeof(Color);
						entry.empty = false;
						DrawingSpriteCache::instance().store(entry);

						rendering::TaskSurface::Handle ts(new rendering::TaskSurface());
						ts->target_surface = tmp_surf;
						ts->source_rect = padded;
						ts->target_rect = RectInt(0, 0, w, h);
						ts->use_source_bounds = true;
						if (out_is_sprite)
							*out_is_sprite = true;
						return ts;
					}
				}
			}
		}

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
		const NodeValues values = values_of(*node);
		if (!values.enabled()) {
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
			const TransformResult tr = eval_transform(node_id);
			const std::vector<CurveDeformation> deformations = find_deformations(node_id);
			// Deformed drawings come back already placed by their own transform.
			const Matrix& matrix = deformations.empty() ? tr.matrix : tr.parent_matrix;

			auto build = [&](ArtFilter art) -> rendering::Task::Handle {
				bool is_sprite = false;
				rendering::Task::Handle art_task =
					build_drawing_art_task(*node, layer, art, deformations, tr.local_matrix, &is_sprite);
				if (art_task && (is_sprite || !matrix.is_identity())) {
					rendering::TaskTransformationAffine::Handle txf(new rendering::TaskTransformationAffine());
					txf->transformation->matrix = matrix;
					if (is_sprite)
						txf->interpolation = Color::INTERPOLATION_LINEAR;
					txf->sub_task() = art_task;
					art_task = txf;
				}
				return art_task;
			};

			rendering::Task::Handle task;
			if (filter == ART_PATCH) {
				task = build(ART_COLOR_ART);
				if (task)
					if (rendering::Task::Handle line_task = build(ART_LINE_ART))
						task = blend_pair(task, line_task, Color::BLEND_ALPHA_OVER, 1.0);
			} else {
				task = build(filter);
			}
			if (task) {
				Real amount = node->opacity;
				if (auto pc_layer = etl::handle<Layer_PasteCanvas>::cast_dynamic(layer)) {
					amount *= pc_layer->get_amount();
				} else if (auto tb = rendering::TaskBlend::Handle::cast_dynamic(task)) {
					if (!tb->sub_task_a() && tb->blend_method == Color::BLEND_COMPOSITE && tb->sub_task_b()) {
						amount *= tb->amount;
						task = tb->sub_task_b();
					}
				}
				CompositeItem item;
				item.task = task;
				item.z_depth = tr.z_depth;
				item.amount = amount;
				item.stable_order = next_order++;
				item.drawing = layer;
				item.matrix = tr.parent_matrix;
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
			// Harmony Auto-Patch: every drawing gives its Color Art without its own Line Art.
			// Placed over the drawings, each patch hides the lines of the others at the joints.
			// Patches keep the depth of their drawing, so a limb never jumps over its neighbours.
			// A patch is color: asking for the Overlay, the Line Art or the Underlay does not bring it.
			const bool is_color = filter != ART_OVERLAY && filter != ART_LINE_ART && filter != ART_UNDERLAY;
			const auto in_links = graph.incoming_links(node_id, "image");
			for (const auto& l : in_links) {
				if (!is_color)
					break;
				auto sub = eval_image(l.from, ART_PATCH);
				result.insert(result.end(), sub.begin(), sub.end());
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
					if (!values.inverted())
						cut_task = img_task;
				} else {
					const Color::BlendMethod method = values.inverted()
						? Color::BLEND_ALPHA
						: Color::BLEND_ALPHA_OVER;
					cut_task = blend_pair(img_task, matte_task, method, 1.0);
				}
				if (cut_task) {
					CompositeItem item;
					item.task = cut_task;
					item.z_depth = z;
					item.is_cut = true;
					keep_parts(item, img_items);
					item.stable_order = next_order++;
					result.push_back(item);
				}
			}
		} else if (node->type == "composite" && node->mode == "bitmap" && filter == ART_PATCH) {
			// A bitmap Composite makes one picture that still has its art layers, so it has a single patch:
			// all the Color Art without all the Line Art. A hand painted in the Line Art is not
			// covered by the patch of the arm behind it.
			std::vector<CompositeItem> color = eval_image(node_id, ART_COLOR_ART);
			if (!color.empty()) {
				result.push_back(color.front());
				if (rendering::Task::Handle line = flatten_items(eval_image(node_id, ART_LINE_ART)))
					result.front().task = blend_pair(result.front().task, line, Color::BLEND_ALPHA_OVER, 1.0);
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
						keep_parts(item, collected);
						result.push_back(item);
					}
				}
			} else {
				// Pass-Through Composite: preserve individual (z_depth, port_path) items!
				result = collected;
			}
		} else if (node->type == "apply_peg") {
			// Harmony Apply-Peg-Transformation: transforms any incoming image stream by incoming Peg transform!
			const TransformResult tr = eval_transform(node_id);
			const auto in_links = graph.incoming_links(node_id, "image");
			for (const auto& l : in_links) {
				auto sub = eval_image(l.from, filter);
				for (auto& item : sub) {
					if (item.task && !tr.matrix.is_identity()) {
						rendering::TaskTransformationAffine::Handle txf(new rendering::TaskTransformationAffine());
						txf->transformation->matrix = tr.matrix;
						txf->sub_task() = item.task;
						item.task = txf;
					}
					item.matrix = tr.matrix*item.matrix;
					item.z_depth += tr.z_depth;
					result.push_back(item);
				}
			}
		} else if (node->type == "waypoint" || node->type == "write") {
			// Waypoint (cable junction/splitter) and Write pass through incoming image wires unchanged.
			for (const auto& l : graph.incoming_links(node_id, "image"))
				for (const CompositeItem& item : eval_image(l.from, filter))
					result.push_back(item);
		} else if (node->type == "effect" && node->effect_type == "colour_card") {
			// Harmony Colour-Card generator: produces a solid background layer.
			Layer::Handle solid = Layer::create("solid_color");
			if (solid) {
				Color card_col = Color::white();
				values.color(root_canvas, card_col);
				solid->set_param("color", ValueBase(card_col));
				solid->set_param("amount", ValueBase(values.real("opacity", 1.0)));
				CanvasBase cb;
				cb.push_back(solid);
				cb.push_back(Layer::Handle());
				Context ctx(cb.begin(), context_params);
				if (rendering::Task::Handle t = ctx.build_rendering_task()) {
					CompositeItem item;
					item.task = t;
					item.z_depth = 1000.0; // behind artwork by default
					item.stable_order = next_order++;
					result.push_back(item);
				}
			}
		} else if (node->type == "effect" && node->effect_type == "selection_lock") {
			// Harmony Selection Lock: the image does not change, but clicks go through it.
			for (const auto& l : graph.incoming_links(node_id, "image"))
				for (CompositeItem& item : eval_image(l.from, filter)) {
					item.is_locked = true;
					result.push_back(item);
				}
		} else if (node->type == "effect" && node->effect_type == "retime") {
			// Harmony Retime: the image and everything behind it, Pegs too, as in another frame.
			at_source_time(*node, [&](GraphEvalContext& other) {
				for (const auto& l : graph.incoming_links(node_id, "image"))
					for (const CompositeItem& item : other.eval_image(l.from, filter))
						result.push_back(item);
			});
			for (CompositeItem& item : result)
				item.stable_order = next_order++;
		} else if (node->type == "effect" && node->effect_type == "loop") {
			// Harmony Loop: repeats the upstream image (Repeat or Ping-Pong) across [loop_start..loop_end].
			Time src_t, t0, t1;
			int cycle = 0, mode = 0;
			resolve_loop_time(*node, src_t, cycle, mode, t0, t1);
			at_time(*node, src_t, [&](GraphEvalContext& other) {
				for (const auto& l : graph.incoming_links(node_id, "image"))
					for (const CompositeItem& item : other.eval_image(l.from, filter))
						result.push_back(item);
			});
			for (CompositeItem& item : result)
				item.stable_order = next_order++;
		} else if (node->type == "effect") {
			const auto in_links = graph.incoming_links(node_id, "image");
			std::vector<CompositeItem> img_items;
			std::vector<CompositeItem> matte_items;
			for (const auto& l : in_links) {
				if (l.to_port == 1) {
					auto sub = eval_image(l.from, ART_DEFAULT);
					matte_items.insert(matte_items.end(), sub.begin(), sub.end());
				} else {
					auto sub = eval_image(l.from, filter);
					img_items.insert(img_items.end(), sub.begin(), sub.end());
				}
			}
			if (!img_items.empty()) {
				Real z = img_items.front().z_depth;
				for (const auto& it : img_items)
					z = std::min(z, it.z_depth);
				rendering::Task::Handle flat = flatten_items(img_items);
				rendering::Task::Handle matte_task = flatten_items(matte_items);
				if (flat) {
					if (node->effect_type == "blur") {
						const Real radius = std::max(Real(0.0), values.real("radius", 0.05));
						if (radius > Real(1e-5)) {
							rendering::TaskBlur::Handle blur(new rendering::TaskBlur());
							blur->blur.size = Vector(radius, radius);
							blur->blur.type = rendering::Blur::GAUSSIAN;
							blur->sub_task() = flat;
							flat = blur;
						}
					} else if (node->effect_type == "glow") {
						const Real radius = std::max(Real(0.0), values.real("radius", 0.25));
						const Real intensity = std::max(Real(0.0), values.real("intensity", 0.8));
						const bool glow_only = values.flag("glow_only", false);

						rendering::Task::Handle halo = clone_task(flat);
						Color glow_col;
						if (values.color(root_canvas, glow_col)) {
							TaskNodeColorizeAlpha::Handle col(new TaskNodeColorizeAlpha());
							col->tint = glow_col;
							col->alpha_scale = 1.0f;
							col->sub_task() = halo;
							halo = col;
						}
						if (radius > Real(1e-5)) {
							rendering::TaskBlur::Handle blur(new rendering::TaskBlur());
							blur->blur.size = Vector(radius, radius);
							blur->blur.type = rendering::Blur::FASTGAUSSIAN;
							blur->sub_task() = halo;
							halo = blur;
						}
						if (glow_only) {
							flat = (std::fabs(intensity - Real(1.0)) < 1e-6)
								? halo
								: blend_pair(rendering::Task::Handle(), halo, Color::BLEND_COMPOSITE, intensity);
						} else if (intensity > Real(1e-5)) {
							// Preserve luminous outer halo over transparency (behind source) AND bloom over edges (ADD).
							const Real outer_a = std::min(Real(1.0), intensity);
							rendering::Task::Handle scaled_halo = (std::fabs(outer_a - Real(1.0)) < 1e-6)
								? clone_task(halo)
								: blend_pair(rendering::Task::Handle(), clone_task(halo), Color::BLEND_COMPOSITE, outer_a);
							rendering::Task::Handle with_outer = blend_pair(scaled_halo, flat, Color::BLEND_COMPOSITE, 1.0);
							flat = blend_pair(with_outer, halo, Color::BLEND_ADD, intensity * 0.5);
						}
					} else if (node->effect_type == "drop_shadow" || node->effect_type == "shadow") {
						const Real ox = values.real("offset_x", 0.15);
						const Real oy = values.real("offset_y", -0.15);
						const Real radius = std::max(Real(0.0), values.real("radius", 0.18));
						const Real sh_opacity = std::max(Real(0.0), std::min(Real(1.0), values.real("opacity", node->opacity < 0.999 ? node->opacity : Real(0.55))));
						const bool shadow_only = values.flag("shadow_only", false);
						Color sh_col(0.0f, 0.0f, 0.0f, 1.0f);
						values.color(root_canvas, sh_col);

						rendering::Task::Handle shadow_src = matte_task ? matte_task : clone_task(flat);
						TaskNodeColorizeAlpha::Handle col(new TaskNodeColorizeAlpha());
						col->tint = sh_col;
						col->alpha_scale = static_cast<float>(sh_opacity);
						col->sub_task() = shadow_src;
						rendering::Task::Handle shadow_task = col;

						if (std::fabs(ox) > 1e-6 || std::fabs(oy) > 1e-6) {
							rendering::TaskTransformationAffine::Handle txf(new rendering::TaskTransformationAffine());
							txf->transformation->matrix = Matrix().set_translate(ox, oy);
							txf->sub_task() = shadow_task;
							shadow_task = txf;
						}
						if (radius > Real(1e-5)) {
							rendering::TaskBlur::Handle blur(new rendering::TaskBlur());
							blur->blur.size = Vector(radius, radius);
							blur->blur.type = rendering::Blur::FASTGAUSSIAN;
							blur->sub_task() = shadow_task;
							shadow_task = blur;
						}
						flat = shadow_only
							? shadow_task
							: blend_pair(shadow_task, flat, Color::BLEND_COMPOSITE, 1.0);
					} else if (node->effect_type == "tone" || node->effect_type == "highlight") {
						const bool is_hl = (node->effect_type == "highlight");
						const Real radius = std::max(Real(0.0), values.real("radius", 0.05));
						const Real eff_opacity = std::max(Real(0.0), std::min(Real(1.0),
							values.real("opacity", node->opacity < 0.999 ? node->opacity : (is_hl ? Real(0.55) : Real(0.45)))));
						Color eff_col = is_hl
							? Color(1.0f, 0.97f, 0.85f, 1.0f)
							: Color(0.10f, 0.14f, 0.25f, 1.0f);
						values.color(root_canvas, eff_col);

						bool invert_matte = values.inverted();
						rendering::Task::Handle m = matte_task;
						if (!m) {
							// Self-offset directional cel-shading rim when no external matte is wired
							const Real ox = values.real("offset_x", is_hl ? 0.16 : -0.16);
							const Real oy = values.real("offset_y", is_hl ? -0.16 : 0.16);
							rendering::TaskTransformationAffine::Handle txf(new rendering::TaskTransformationAffine());
							txf->transformation->matrix = Matrix().set_translate(ox, oy);
							txf->sub_task() = clone_task(flat);
							m = txf;
							invert_matte = !invert_matte;
						}
						if (radius > Real(1e-5)) {
							rendering::TaskBlur::Handle blur(new rendering::TaskBlur());
							blur->blur.size = Vector(radius, radius);
							blur->blur.type = rendering::Blur::FASTGAUSSIAN;
							blur->sub_task() = m;
							m = blur;
						}

						// Build silhouette of `flat` in `eff_col`, clip by matte -> zero bleed outside character!
						TaskNodeColorizeAlpha::Handle sil(new TaskNodeColorizeAlpha());
						sil->tint = eff_col;
						sil->alpha_scale = 1.0f;
						sil->sub_task() = clone_task(flat);

						const Color::BlendMethod clip_mode = invert_matte
							? Color::BLEND_ALPHA_OVER
							: Color::BLEND_ALPHA;
						rendering::Task::Handle masked = blend_pair(sil, m, clip_mode, 1.0);
						const Color::BlendMethod comp_mode = is_hl
							? Color::BLEND_SCREEN
							: Color::BLEND_COMPOSITE;
						flat = blend_pair(flat, masked, comp_mode, eff_opacity);
					} else if (node->effect_type == "colour_override" || node->effect_type == "color_override") {
						const float tol = static_cast<float>(std::max(Real(0.001), values.real("tolerance", 0.08)));
						std::vector<ColorOverrideRule> rules;

						auto parse_list = [&](const String& spec) {
							size_t pos = 0;
							while (pos < spec.size()) {
								size_t semi = spec.find(';', pos);
								if (semi == String::npos)
									semi = spec.size();
								const String pair_str = spec.substr(pos, semi - pos);
								const size_t colon = pair_str.find(':');
								if (colon != String::npos) {
									const String lhs = pair_str.substr(0, colon);
									const String rhs = pair_str.substr(colon + 1);
									Color c_src, c_dst;
									if (resolve_color_or_palette(root_canvas, lhs, c_src)
									 && resolve_color_or_palette(root_canvas, rhs, c_dst))
									{
										ColorOverrideRule rule;
										rule.src = c_src;
										rule.dst = c_dst;
										rule.tolerance = tol;
										rules.push_back(rule);
									}
								}
								pos = semi + 1;
							}
						};

						auto it_ov = node->params.find("overrides");
						if (it_ov != node->params.end())
							parse_list(it_ov->second);
						auto it_pal = node->params.find("palette_overrides");
						if (it_pal != node->params.end())
							parse_list(it_pal->second);

						if (!rules.empty()) {
							TaskNodeColourOverride::Handle cov(new TaskNodeColourOverride());
							cov->rules = rules;
							cov->sub_task() = flat;
							flat = cov;
						}
					} else if (node->effect_type == "opacity" || node->effect_type == "transparency" || node->effect_type == "fade") {
						const Real opacity = values.layer ? values.real("opacity", 1.0) : node->opacity;
						if (opacity <= Real(1e-6))
							flat = rendering::Task::Handle();
						else if (opacity < Real(1.0) - Real(1e-6))
							flat = blend_pair(rendering::Task::Handle(), flat, Color::BLEND_COMPOSITE, opacity);
					}
					if (flat) {
						CompositeItem item;
						item.task = flat;
						item.z_depth = z;
						item.stable_order = next_order++;
						keep_parts(item, img_items);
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

String find_output(const LullabyNodeGraph& graph)
{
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
	return output_id;
}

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

Layer::Handle
Layer_LullabyNodeGraph::hit_check(Context context, const Point& point) const
{
	const LullabyNodeGraph& graph = get_parsed_graph();
	const String output_id = find_output(graph);
	if (output_id.empty() || !get_sub_canvas())
		return Layer_PasteCanvas::hit_check(context, point);

	bool check_myself_first;
	Layer::Handle layer = basic_hit_check(context, point, check_myself_first);
	if (!check_myself_first)
		return layer;

	const Matrix matrix = get_summary_transformation().get_matrix();
	if (matrix.is_invertible()) {
		ContextParams params(context.get_params());
		apply_z_range_to_params(params);
		Canvas::ConstHandle root;
		if (get_canvas())
			root = Canvas::Handle(get_canvas()->get_root());
		GraphEvalContext eval(graph, params, get_sub_canvas(), root);
		eval.picking = true;
		layer = GraphEvalContext::find_drawing_at(
			eval.eval_image(output_id, ART_DEFAULT), Matrix(matrix).invert().get_transformed(point), params );
		if (layer)
			return get_param("children_lock").get(bool()) ? Layer::Handle(const_cast<Layer_LullabyNodeGraph*>(this)) : layer;
	}
	return context.hit_check(point);
}

rendering::Task::Handle
Layer_LullabyNodeGraph::build_rendering_task_vfunc(Context context) const
{
	const LullabyNodeGraph& graph = get_parsed_graph();
	if (graph.empty() || !get_sub_canvas())
		return Layer_PasteCanvas::build_rendering_task_vfunc(context);

	const String output_id = find_output(graph);
	if (output_id.empty())
		return context.build_rendering_task();

	ContextParams sub_params(context.get_params());
	apply_z_range_to_params(sub_params);

	Canvas::ConstHandle root_c;
	if (get_canvas())
		root_c = Canvas::Handle(get_canvas()->get_root());
	GraphEvalContext eval(graph, sub_params, get_sub_canvas(), root_c);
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

	rendering::Task::Handle below = context.build_rendering_task();
	const Real vis_amount = get_amount() * Context::z_depth_visibility(context.get_params(), *this);
	if (!below && get_blend_method() == Color::BLEND_COMPOSITE && std::fabs(vis_amount - Real(1.0)) < 1e-6)
		return sub_task;

	rendering::TaskBlend::Handle task_blend(new rendering::TaskBlend());
	task_blend->amount = vis_amount;
	task_blend->blend_method = get_blend_method();
	task_blend->sub_task_a() = below;
	task_blend->sub_task_b() = sub_task;
	return task_blend;
}
