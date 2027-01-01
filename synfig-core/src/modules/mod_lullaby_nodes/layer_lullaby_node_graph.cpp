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
#include "lullaby_effect_tasks.h"
#include "master_controller.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <unordered_map>
#include <vector>

#include <synfig/context.h>
#include <synfig/general.h>
#include <synfig/layers/layer_skeleton.h>
#include <synfig/layers/layer_switch.h>
#include <synfig/localization.h>
#include <synfig/rendering/common/task/taskblend.h>
#include <synfig/rendering/common/task/taskblur.h>
#include <synfig/rendering/common/task/taskpixelprocessor.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/software/task/tasksw.h>
#include <synfig/valuenode.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_bone.h>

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
		if (key == "offset_bx" || key == "offset_by")
			return layer->get_param("displacement_b").get(Vector())[key == "offset_bx" ? 0 : 1];
		ValueBase vb = layer->get_param(key);
		return vb.get_type() == type_real ? vb.get(Real()) : param_real(node, key, fallback);
	}

	int integer(const String& key, int fallback) const
	{
		if (layer) {
			ValueBase vb = layer->get_param(key);
			if (vb.get_type() == type_integer)
				return vb.get(int());
		}
		auto it = node.params.find(key);
		if (it == node.params.end() || it->second.empty())
			return fallback;
		return std::atoi(it->second.c_str());
	}

	String str(const String& key, const String& fallback = String()) const
	{
		if (layer) {
			ValueBase vb = layer->get_param(key);
			if (vb.get_type() == type_string) {
				const String s = vb.get(String());
				if (!s.empty())
					return s;
			}
		}
		auto it = node.params.find(key);
		return (it == node.params.end()) ? fallback : it->second;
	}

	bool flag(const String& key, bool fallback) const
	{
		if (layer) {
			ValueBase vb = layer->get_param(key);
			if (vb.get_type() == type_bool)
				return vb.get(bool());
		}
		return param_bool(node, key, fallback);
	}

	bool color_b(const Canvas::ConstHandle& root, Color& out) const
	{
		if (layer) {
			ValueBase vb = layer->get_param("color_b");
			if (vb.get_type() == type_color) {
				out = vb.get(Color());
				return true;
			}
		}
		std::map<String, String>::const_iterator it = node.params.find("color_b");
		return it != node.params.end() && resolve_color_or_palette(root, it->second, out);
	}

	Vector vec(const String& key, const Vector& fallback) const
	{
		if (layer) {
			ValueBase vb = layer->get_param(key);
			if (vb.get_type() == type_vector)
				return vb.get(Vector());
		}
		auto ix = node.params.find(key + "_x");
		auto iy = node.params.find(key + "_y");
		if (ix != node.params.end() || iy != node.params.end()) {
			return Vector(
				ix != node.params.end() ? Real(std::atof(ix->second.c_str())) : fallback[0],
				iy != node.params.end() ? Real(std::atof(iy->second.c_str())) : fallback[1] );
		}
		return fallback;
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
	int override_mode;
	float fade;

	TaskNodeColourOverride(): override_mode(LULLABY_COV_RGBA), fade(1.0f) {}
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
		const float f = fade < 0.0f ? 0.0f : (fade > 1.0f ? 1.0f : fade);

		for (int y = ra.miny; y < ra.maxy; ++y) {
			const Color* s = &src[y - r.miny + offset[1]][ra.minx - r.minx + offset[0]];
			Color* d = &dst[y][ra.minx];
			for (int x = ra.minx; x < ra.maxx; ++x, ++s, ++d) {
				const Color orig = *s;
				Color target = orig;
				bool matched = false;
				if (orig.get_a() > 1e-4f) {
					for (size_t k = 0; k < rules.size(); ++k) {
						const ColorOverrideRule& rule = rules[k];
						const float dr = orig.get_r() - rule.src.get_r();
						const float dg = orig.get_g() - rule.src.get_g();
						const float db = orig.get_b() - rule.src.get_b();
						const float dist2 = dr*dr + dg*dg + db*db;
						if (dist2 <= rule.tolerance * rule.tolerance) {
							matched = true;
							if (override_mode == LULLABY_COV_RGB_ONLY) {
								target.set_r(rule.dst.get_r());
								target.set_g(rule.dst.get_g());
								target.set_b(rule.dst.get_b());
								target.set_a(orig.get_a());
							} else if (override_mode == LULLABY_COV_ALPHA_ONLY) {
								target.set_r(orig.get_r());
								target.set_g(orig.get_g());
								target.set_b(orig.get_b());
								target.set_a(orig.get_a() * rule.dst.get_a());
							} else if (override_mode == LULLABY_COV_NOT_VISIBLE) {
								target.set_a(0.0f);
							} else {
								// LULLABY_COV_RGBA or LULLABY_COV_RENDER_SELECTED
								target.set_r(rule.dst.get_r());
								target.set_g(rule.dst.get_g());
								target.set_b(rule.dst.get_b());
								target.set_a(orig.get_a() * rule.dst.get_a());
							}
							break;
						}
					}
					if (!matched && override_mode == LULLABY_COV_RENDER_SELECTED)
						target.set_a(0.0f);
				}
				if (f >= 1.0f - 1e-5f) {
					*d = target;
				} else if (f <= 1e-5f) {
					*d = orig;
				} else {
					*d = Color(
						orig.get_r() + (target.get_r() - orig.get_r()) * f,
						orig.get_g() + (target.get_g() - orig.get_g()) * f,
						orig.get_b() + (target.get_b() - orig.get_b()) * f,
						orig.get_a() + (target.get_a() - orig.get_a()) * f
					);
				}
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeColourOverrideSW::token(
	DescReal<TaskNodeColourOverrideSW, TaskNodeColourOverride>("LullabyNodeColourOverrideSW") );

// Harmony Blending modes (0..18) + Seamless Bitmap conjoint-over (19)
enum HarmonyBlendMode {
	HBLEND_NORMAL = 0,
	HBLEND_MULTIPLY = 1,
	HBLEND_SCREEN = 2,
	HBLEND_OVERLAY = 3,
	HBLEND_HARD_LIGHT = 4,
	HBLEND_SOFT_LIGHT = 5,
	HBLEND_DIFFERENCE = 6,
	HBLEND_ADD = 7,
	HBLEND_SUBTRACT = 8,
	HBLEND_DIVIDE = 9,
	HBLEND_DARKEN = 10,
	HBLEND_LIGHTEN = 11,
	HBLEND_COLOR = 12,
	HBLEND_HUE = 13,
	HBLEND_SATURATION = 14,
	HBLEND_LUMINOSITY = 15,
	HBLEND_ERASE = 16,
	HBLEND_INVERT = 17,
	HBLEND_REPLACE = 18,
	HBLEND_SEAMLESS = 19
};

static inline float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

static void rgb_to_hsl(float r, float g, float b, float& h, float& s, float& l)
{
	const float mx = std::max(r, std::max(g, b));
	const float mn = std::min(r, std::min(g, b));
	l = 0.5f * (mx + mn);
	const float d = mx - mn;
	if (d < 1e-6f) {
		h = 0.0f; s = 0.0f;
		return;
	}
	s = (l > 0.5f) ? (d / std::max(1e-6f, 2.0f - mx - mn)) : (d / std::max(1e-6f, mx + mn));
	if (mx == r)      h = (g - b) / d + (g < b ? 6.0f : 0.0f);
	else if (mx == g) h = (b - r) / d + 2.0f;
	else              h = (r - g) / d + 4.0f;
	h /= 6.0f;
}

static float hue_to_rgb(float p, float q, float t)
{
	if (t < 0.0f) t += 1.0f;
	if (t > 1.0f) t -= 1.0f;
	if (t < 1.0f / 6.0f) return p + (q - p) * 6.0f * t;
	if (t < 0.5f)        return q;
	if (t < 2.0f / 3.0f) return p + (q - p) * (2.0f / 3.0f - t) * 6.0f;
	return p;
}

static void hsl_to_rgb(float h, float s, float l, float& r, float& g, float& b)
{
	if (s < 1e-6f) {
		r = g = b = l;
		return;
	}
	const float q = (l < 0.5f) ? (l * (1.0f + s)) : (l + s - l * s);
	const float p = 2.0f * l - q;
	r = hue_to_rgb(p, q, h + 1.0f / 3.0f);
	g = hue_to_rgb(p, q, h);
	b = hue_to_rgb(p, q, h - 1.0f / 3.0f);
}

static Color blend_harmony_pixel(const Color& bot, const Color& top, int mode, float amount)
{
	const float ba = clamp01(bot.get_a());
	const float ta = clamp01(top.get_a() * amount);
	if (mode == HBLEND_REPLACE) {
		if (amount >= 1.0f - 1e-5f)
			return top;
		const float out_a = ba * (1.0f - amount) + top.get_a() * amount;
		if (out_a <= 1e-6f)
			return Color::alpha();
		const float r = (bot.get_r() * ba * (1.0f - amount) + top.get_r() * top.get_a() * amount) / out_a;
		const float g = (bot.get_g() * ba * (1.0f - amount) + top.get_g() * top.get_a() * amount) / out_a;
		const float b = (bot.get_b() * ba * (1.0f - amount) + top.get_b() * top.get_a() * amount) / out_a;
		return Color(r, g, b, out_a);
	}
	if (ta <= 1e-6f)
		return bot;
	if (mode == HBLEND_ERASE) {
		const float out_a = ba * (1.0f - ta);
		return (out_a <= 1e-6f) ? Color::alpha() : Color(bot.get_r(), bot.get_g(), bot.get_b(), out_a);
	}
	if (mode == HBLEND_SEAMLESS) {
		// Porter-Duff conjoint-over: adjacent anti-aliased edges combine without dark seams.
		const float out_a = std::min(1.0f, ba + ta);
		if (out_a <= 1e-6f)
			return Color::alpha();
		const float w_bot = std::max(0.0f, out_a - ta);
		const float r = (top.get_r() * ta + bot.get_r() * w_bot) / out_a;
		const float g = (top.get_g() * ta + bot.get_g() * w_bot) / out_a;
		const float b = (top.get_b() * ta + bot.get_b() * w_bot) / out_a;
		return Color(r, g, b, out_a);
	}
	if (ba <= 1e-6f) {
		// Over transparent backdrop: ONTO/destructive modes produce nothing; additive/normal modes emit top.
		if (mode == HBLEND_MULTIPLY || mode == HBLEND_OVERLAY || mode == HBLEND_HARD_LIGHT
		 || mode == HBLEND_SOFT_LIGHT || mode == HBLEND_DARKEN || mode == HBLEND_SUBTRACT
		 || mode == HBLEND_DIVIDE || mode == HBLEND_COLOR || mode == HBLEND_HUE
		 || mode == HBLEND_SATURATION || mode == HBLEND_LUMINOSITY || mode == HBLEND_INVERT)
			return Color::alpha();
		return Color(top.get_r(), top.get_g(), top.get_b(), ta);
	}

	const float br = clamp01(bot.get_r()), bg = clamp01(bot.get_g()), bb = clamp01(bot.get_b());
	const float tr = clamp01(top.get_r()), tg = clamp01(top.get_g()), tb = clamp01(top.get_b());
	float rr = tr, rg = tg, rb = tb;

	auto chan_overlay = [](float b, float t) -> float {
		return (b < 0.5f) ? (2.0f * b * t) : (1.0f - 2.0f * (1.0f - b) * (1.0f - t));
	};
	auto chan_soft = [](float b, float t) -> float {
		return (1.0f - 2.0f * t) * b * b + 2.0f * t * b;
	};

	switch (mode) {
	case HBLEND_NORMAL:
		break;
	case HBLEND_MULTIPLY:
		rr = br * tr; rg = bg * tg; rb = bb * tb;
		break;
	case HBLEND_SCREEN:
		rr = 1.0f - (1.0f - br) * (1.0f - tr);
		rg = 1.0f - (1.0f - bg) * (1.0f - tg);
		rb = 1.0f - (1.0f - bb) * (1.0f - tb);
		break;
	case HBLEND_OVERLAY:
		rr = chan_overlay(br, tr); rg = chan_overlay(bg, tg); rb = chan_overlay(bb, tb);
		break;
	case HBLEND_HARD_LIGHT:
		rr = chan_overlay(tr, br); rg = chan_overlay(tg, bg); rb = chan_overlay(tb, bb);
		break;
	case HBLEND_SOFT_LIGHT:
		rr = chan_soft(br, tr); rg = chan_soft(bg, tg); rb = chan_soft(bb, tb);
		break;
	case HBLEND_DIFFERENCE:
		rr = std::fabs(br - tr); rg = std::fabs(bg - tg); rb = std::fabs(bb - tb);
		break;
	case HBLEND_ADD:
		rr = clamp01(br + tr); rg = clamp01(bg + tg); rb = clamp01(bb + tb);
		break;
	case HBLEND_SUBTRACT:
		rr = clamp01(br - tr); rg = clamp01(bg - tg); rb = clamp01(bb - tb);
		break;
	case HBLEND_DIVIDE:
		rr = clamp01(br / std::max(0.004f, tr));
		rg = clamp01(bg / std::max(0.004f, tg));
		rb = clamp01(bb / std::max(0.004f, tb));
		break;
	case HBLEND_DARKEN:
		rr = std::min(br, tr); rg = std::min(bg, tg); rb = std::min(bb, tb);
		break;
	case HBLEND_LIGHTEN:
		rr = std::max(br, tr); rg = std::max(bg, tg); rb = std::max(bb, tb);
		break;
	case HBLEND_INVERT:
		rr = 1.0f - br; rg = 1.0f - bg; rb = 1.0f - bb;
		break;
	case HBLEND_COLOR:
	case HBLEND_HUE:
	case HBLEND_SATURATION:
	case HBLEND_LUMINOSITY: {
		float bh, bs, bl, th, ts, tl;
		rgb_to_hsl(br, bg, bb, bh, bs, bl);
		rgb_to_hsl(tr, tg, tb, th, ts, tl);
		if (mode == HBLEND_COLOR)           hsl_to_rgb(th, ts, bl, rr, rg, rb);
		else if (mode == HBLEND_HUE)        hsl_to_rgb(th, bs, bl, rr, rg, rb);
		else if (mode == HBLEND_SATURATION) hsl_to_rgb(bh, ts, bl, rr, rg, rb);
		else                                hsl_to_rgb(bh, bs, tl, rr, rg, rb);
		break;
	}
	default:
		break;
	}

	const bool is_onto_mode = (mode == HBLEND_MULTIPLY || mode == HBLEND_OVERLAY || mode == HBLEND_HARD_LIGHT
	                        || mode == HBLEND_SOFT_LIGHT || mode == HBLEND_DARKEN || mode == HBLEND_SUBTRACT
	                        || mode == HBLEND_DIVIDE || mode == HBLEND_COLOR || mode == HBLEND_HUE
	                        || mode == HBLEND_SATURATION || mode == HBLEND_LUMINOSITY || mode == HBLEND_INVERT);
	if (is_onto_mode) {
		// Preserve bottom alpha; interpolate bottom RGB toward blended RGB by ta.
		return Color(
			br * (1.0f - ta) + rr * ta,
			bg * (1.0f - ta) + rg * ta,
			bb * (1.0f - ta) + rb * ta,
			ba );
	}
	// Standard Porter-Duff compositing with blended overlap region:
	const float out_a = ta + ba * (1.0f - ta);
	if (out_a <= 1e-6f)
		return Color::alpha();
	const float r = (ta * (1.0f - ba) * tr + ba * (1.0f - ta) * br + ta * ba * rr) / out_a;
	const float g = (ta * (1.0f - ba) * tg + ba * (1.0f - ta) * bg + ta * ba * rg) / out_a;
	const float b = (ta * (1.0f - ba) * tb + ba * (1.0f - ta) * bb + ta * ba * rb) / out_a;
	return Color(clamp01(r), clamp01(g), clamp01(b), clamp01(out_a));
}

class TaskNodeBlendEx : public rendering::Task
{
public:
	typedef etl::handle<TaskNodeBlendEx> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	int mode;
	float amount;

	TaskNodeBlendEx(): mode(HBLEND_NORMAL), amount(1.0f) {}

	Rect calc_bounds() const override
	{
		Rect ra = sub_task(0) ? sub_task(0)->get_bounds() : Rect::zero();
		Rect rb = sub_task(1) ? sub_task(1)->get_bounds() : Rect::zero();
		return ra | rb;
	}

	void set_coords_sub_tasks() override
	{
		if (!is_valid_coords()) {
			Task::set_coords_sub_tasks();
			return;
		}
		for (size_t i = 0; i < sub_tasks.size(); ++i) {
			if (sub_tasks[i] && !sub_tasks[i]->target_surface)
				sub_tasks[i]->set_coords(source_rect, target_rect.get_size());
		}
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeBlendEx::token(
	DescAbstract<TaskNodeBlendEx>("LullabyNodeBlendEx") );

class TaskNodeBlendExSW : public TaskNodeBlendEx, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeBlendExSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		RectInt r = target_rect;
		if (!r.valid())
			return true;
		LockWrite ldst(this);
		if (!ldst) return false;
		Surface& dst = ldst->get_surface();

		const Task::Handle ta = sub_task(0);
		const Task::Handle tb = sub_task(1);
		const bool has_a = ta && ta->is_valid();
		const bool has_b = tb && tb->is_valid();
		LockRead la(has_a ? ta : Task::Handle());
		LockRead lb(has_b ? tb : Task::Handle());
		const Surface* sa = (has_a && la) ? &la->get_surface() : nullptr;
		const Surface* sb = (has_b && lb) ? &lb->get_surface() : nullptr;
		const RectInt ra = sa ? ta->target_rect : RectInt::zero();
		const RectInt rb = sb ? tb->target_rect : RectInt::zero();
		const Vector my_upp = get_units_per_pixel();
		const Vector pa_ppu = sa ? ta->get_pixels_per_unit() : Vector();
		const Vector pb_ppu = sb ? tb->get_pixels_per_unit() : Vector();
		const bool same_a = sa && approximate_equal(get_pixels_per_unit()[0], pa_ppu[0]) && approximate_equal(get_pixels_per_unit()[1], pa_ppu[1]);
		const bool same_b = sb && approximate_equal(get_pixels_per_unit()[0], pb_ppu[0]) && approximate_equal(get_pixels_per_unit()[1], pb_ppu[1]);
		const VectorInt oa = same_a ? rendering::TaskList::calc_target_offset(*this, *ta) : VectorInt();
		const VectorInt ob = same_b ? rendering::TaskList::calc_target_offset(*this, *tb) : VectorInt();

		for (int y = r.miny; y < r.maxy; ++y) {
			Color* d = &dst[y][r.minx];
			const double wy = source_rect.miny + (y - r.miny + 0.5) * my_upp[1];
			const int ya = same_a ? (y + oa[1]) : (sa ? (ra.miny + static_cast<int>(std::floor((wy - ta->source_rect.miny) * pa_ppu[1]))) : -1);
			const int yb = same_b ? (y + ob[1]) : (sb ? (rb.miny + static_cast<int>(std::floor((wy - tb->source_rect.miny) * pb_ppu[1]))) : -1);
			const bool ya_ok = sa && ya >= ra.miny && ya < ra.maxy;
			const bool yb_ok = sb && yb >= rb.miny && yb < rb.maxy;
			for (int x = r.minx; x < r.maxx; ++x, ++d) {
				const double wx = source_rect.minx + (x - r.minx + 0.5) * my_upp[0];
				const int xa = same_a ? (x + oa[0]) : (sa ? (ra.minx + static_cast<int>(std::floor((wx - ta->source_rect.minx) * pa_ppu[0]))) : -1);
				const int xb = same_b ? (x + ob[0]) : (sb ? (rb.minx + static_cast<int>(std::floor((wx - tb->source_rect.minx) * pb_ppu[0]))) : -1);
				const Color ca = (ya_ok && xa >= ra.minx && xa < ra.maxx) ? (*sa)[ya][xa] : Color::alpha();
				const Color cb = (yb_ok && xb >= rb.minx && xb < rb.maxx) ? (*sb)[yb][xb] : Color::alpha();
				*d = blend_harmony_pixel(ca, cb, mode, amount);
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeBlendExSW::token(
	DescReal<TaskNodeBlendExSW, TaskNodeBlendEx>("LullabyNodeBlendExSW") );

//! Seam-free universal matte mixer: mixes sub_task(0)=original and sub_task(1)=effected by sub_task(2)=matte alpha.
class TaskNodeMatteMix : public rendering::Task
{
public:
	typedef etl::handle<TaskNodeMatteMix> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool inverted;
	TaskNodeMatteMix(): inverted(false) {}

	Rect calc_bounds() const override
	{
		Rect r = sub_task(0) ? sub_task(0)->get_bounds() : Rect::zero();
		if (sub_task(1)) r |= sub_task(1)->get_bounds();
		return r;
	}

	void set_coords_sub_tasks() override
	{
		if (!is_valid_coords()) {
			Task::set_coords_sub_tasks();
			return;
		}
		for (size_t i = 0; i < sub_tasks.size(); ++i) {
			if (sub_tasks[i])
				sub_tasks[i]->set_coords(source_rect, target_rect.get_size());
		}
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeMatteMix::token(
	DescAbstract<TaskNodeMatteMix>("LullabyNodeMatteMix") );

class TaskNodeMatteMixSW : public TaskNodeMatteMix, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeMatteMixSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		RectInt r = target_rect;
		if (!r.valid())
			return true;
		LockWrite ldst(this);
		if (!ldst) return false;
		Surface& dst = ldst->get_surface();

		const Task::Handle t0 = sub_task(0), t1 = sub_task(1), t2 = sub_task(2);
		LockRead l0(t0 && t0->is_valid() ? t0 : Task::Handle());
		LockRead l1(t1 && t1->is_valid() ? t1 : Task::Handle());
		LockRead l2(t2 && t2->is_valid() ? t2 : Task::Handle());
		const Surface* s0 = l0 ? &l0->get_surface() : nullptr;
		const Surface* s1 = l1 ? &l1->get_surface() : nullptr;
		const Surface* s2 = l2 ? &l2->get_surface() : nullptr;
		const VectorInt o0 = s0 ? rendering::TaskList::calc_target_offset(*this, *t0) : VectorInt();
		const VectorInt o1 = s1 ? rendering::TaskList::calc_target_offset(*this, *t1) : VectorInt();
		const VectorInt o2 = s2 ? rendering::TaskList::calc_target_offset(*this, *t2) : VectorInt();
		const RectInt r0 = s0 ? t0->target_rect : RectInt::zero();
		const RectInt r1 = s1 ? t1->target_rect : RectInt::zero();
		const RectInt r2 = s2 ? t2->target_rect : RectInt::zero();

		for (int y = r.miny; y < r.maxy; ++y) {
			Color* d = &dst[y][r.minx];
			for (int x = r.minx; x < r.maxx; ++x, ++d) {
				const int x0 = x + o0[0], y0 = y + o0[1];
				const int x1 = x + o1[0], y1 = y + o1[1];
				const int x2 = x + o2[0], y2 = y + o2[1];
				const Color c0 = (s0 && x0 >= r0.minx && x0 < r0.maxx && y0 >= r0.miny && y0 < r0.maxy) ? (*s0)[y0][x0] : Color::alpha();
				const Color c1 = (s1 && x1 >= r1.minx && x1 < r1.maxx && y1 >= r1.miny && y1 < r1.maxy) ? (*s1)[y1][x1] : Color::alpha();
				const float m = (s2 && x2 >= r2.minx && x2 < r2.maxx && y2 >= r2.miny && y2 < r2.maxy) ? clamp01((*s2)[y2][x2].get_a()) : 0.0f;
				const float w = inverted ? (1.0f - m) : m;
				const float iw = 1.0f - w;
				const float a0 = clamp01(c0.get_a()), a1 = clamp01(c1.get_a());
				const float out_a = a0 * iw + a1 * w;
				if (out_a <= 1e-6f) {
					*d = Color::alpha();
				} else {
					const float rr = (c0.get_r() * a0 * iw + c1.get_r() * a1 * w) / out_a;
					const float rg = (c0.get_g() * a0 * iw + c1.get_g() * a1 * w) / out_a;
					const float rb = (c0.get_b() * a0 * iw + c1.get_b() * a1 * w) / out_a;
					*d = Color(rr, rg, rb, out_a);
				}
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeMatteMixSW::token(
	DescReal<TaskNodeMatteMixSW, TaskNodeMatteMix>("LullabyNodeMatteMixSW") );

//! Morphological Matte Resize (positive radius expands alpha, negative shrinks alpha).
class TaskNodeMatteResize : public rendering::Task
{
public:
	typedef etl::handle<TaskNodeMatteResize> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	Real radius;
	TaskNodeMatteResize(): radius(0.0) {}

	Rect calc_bounds() const override
	{
		Rect b = sub_task(0) ? sub_task(0)->get_bounds() : Rect::zero();
		if (b.is_valid() && radius > 0.0)
			b.expand_x(radius).expand_y(radius);
		return b;
	}

	void set_coords_sub_tasks() override
	{
		if (!is_valid_coords()) {
			Task::set_coords_sub_tasks();
			return;
		}
		if (sub_task(0) && !sub_task(0)->target_surface)
			sub_task(0)->set_coords(source_rect, target_rect.get_size());
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeMatteResize::token(
	DescAbstract<TaskNodeMatteResize>("LullabyNodeMatteResize") );

class TaskNodeMatteResizeSW : public TaskNodeMatteResize, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeMatteResizeSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		RectInt r = target_rect;
		if (!r.valid() || !sub_task(0) || !sub_task(0)->is_valid())
			return true;
		LockWrite ldst(this);
		if (!ldst) return false;
		LockRead lsrc(sub_task(0));
		if (!lsrc) return false;

		const Surface& src = lsrc->get_surface();
		Surface& dst = ldst->get_surface();
		const VectorInt off = rendering::TaskList::calc_target_offset(*this, *sub_task(0));
		const RectInt sr = sub_task(0)->target_rect;
		const Vector ppu = get_pixels_per_unit();
		const int pr = std::min(24, std::max(0, static_cast<int>(std::round(std::fabs(radius) * std::max(std::fabs(ppu[0]), std::fabs(ppu[1]))))));
		const bool dilate = (radius >= 0.0);

		for (int y = r.miny; y < r.maxy; ++y) {
			Color* d = &dst[y][r.minx];
			for (int x = r.minx; x < r.maxx; ++x, ++d) {
				const int cx = x + off[0], cy = y + off[1];
				const Color center = (cx >= sr.minx && cx < sr.maxx && cy >= sr.miny && cy < sr.maxy) ? src[cy][cx] : Color::alpha();
				if (pr == 0) {
					*d = center;
					continue;
				}
				float best_a = dilate ? 0.0f : 1.0f;
				Color best_c = center;
				const int pr2 = pr * pr;
				for (int dy = -pr; dy <= pr; ++dy) {
					const int sy = cy + dy;
					for (int dx = -pr; dx <= pr; ++dx) {
						if (dx * dx + dy * dy > pr2)
							continue;
						const int sx = cx + dx;
						const Color c = (sx >= sr.minx && sx < sr.maxx && sy >= sr.miny && sy < sr.maxy) ? src[sy][sx] : Color::alpha();
						const float a = clamp01(c.get_a());
						if (dilate) {
							if (a > best_a) { best_a = a; best_c = c; }
						} else {
							if (a < best_a) { best_a = a; }
						}
					}
				}
				*d = (best_a <= 1e-6f) ? Color::alpha() : Color(best_c.get_r(), best_c.get_g(), best_c.get_b(), best_a);
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeMatteResizeSW::token(
	DescReal<TaskNodeMatteResizeSW, TaskNodeMatteResize>("LullabyNodeMatteResizeSW") );

//! Radial Zoom Blur centered at `focal_point` in scene coordinates.
class TaskNodeRadialZoomBlur : public rendering::TaskPixelProcessor
{
public:
	typedef etl::handle<TaskNodeRadialZoomBlur> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	Real strength;
	Point focal_point;
	TaskNodeRadialZoomBlur(): strength(0.25), focal_point(0.0, 0.0) {}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeRadialZoomBlur::token(
	DescAbstract<TaskNodeRadialZoomBlur>("LullabyNodeRadialZoomBlur") );

class TaskNodeRadialZoomBlurSW : public TaskNodeRadialZoomBlur, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeRadialZoomBlurSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		RectInt r = target_rect;
		if (!r.valid() || !sub_task() || !sub_task()->is_valid())
			return true;
		LockWrite ldst(this);
		if (!ldst) return false;
		LockRead lsrc(sub_task());
		if (!lsrc) return false;

		const Surface& src = lsrc->get_surface();
		Surface& dst = ldst->get_surface();
		const VectorInt off = rendering::TaskList::calc_target_offset(*this, *sub_task());
		const RectInt sr = sub_task()->target_rect;
		const Vector ppu = get_pixels_per_unit();
		const double fpx = r.minx + (focal_point[0] - source_rect.minx) * ppu[0];
		const double fpy = r.miny + (focal_point[1] - source_rect.miny) * ppu[1];
		const double s = std::max(0.0, std::min(1.0, static_cast<double>(strength)));
		const int kSamples = 16;

		for (int y = r.miny; y < r.maxy; ++y) {
			Color* d = &dst[y][r.minx];
			for (int x = r.minx; x < r.maxx; ++x, ++d) {
				if (s < 1e-4) {
					const int sx = x + off[0], sy = y + off[1];
					*d = (sx >= sr.minx && sx < sr.maxx && sy >= sr.miny && sy < sr.maxy) ? src[sy][sx] : Color::alpha();
					continue;
				}
				double acc_r = 0.0, acc_g = 0.0, acc_b = 0.0, acc_a = 0.0;
				const double dx = fpx - x;
				const double dy = fpy - y;
				for (int i = 0; i < kSamples; ++i) {
					const double t = (static_cast<double>(i) / static_cast<double>(kSamples - 1)) * s;
					const int sx = static_cast<int>(std::round(x + dx * t)) + off[0];
					const int sy = static_cast<int>(std::round(y + dy * t)) + off[1];
					if (sx >= sr.minx && sx < sr.maxx && sy >= sr.miny && sy < sr.maxy) {
						const Color& c = src[sy][sx];
						const double a = clamp01(c.get_a());
						acc_r += c.get_r() * a;
						acc_g += c.get_g() * a;
						acc_b += c.get_b() * a;
						acc_a += a;
					}
				}
				const double out_a = acc_a / kSamples;
				if (out_a <= 1e-6)
					*d = Color::alpha();
				else
					*d = Color(static_cast<float>(acc_r / acc_a), static_cast<float>(acc_g / acc_a), static_cast<float>(acc_b / acc_a), static_cast<float>(out_a));
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeRadialZoomBlurSW::token(
	DescReal<TaskNodeRadialZoomBlurSW, TaskNodeRadialZoomBlur>("LullabyNodeRadialZoomBlurSW") );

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
	int harmony_blend;
	std::vector<int> port_path;
	size_t stable_order;

	// Only filled to find the drawing under a click.
	Layer::Handle drawing;
	std::shared_ptr<const std::vector<CompositeItem>> parts; // what a Cutter, an effect or a bitmap Composite joined
	Matrix matrix;                                           // of the drawing inside its parents, or of `parts`
	bool is_cut;
	bool is_locked;

	CompositeItem(): z_depth(0.0), amount(1.0), harmony_blend(HBLEND_NORMAL), stable_order(0), is_cut(false), is_locked(false) {}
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
	std::unordered_map<String, std::map<String, MasterControllerDelta>> mc_eval_cache;
	bool mc_eval_ready;
	// Keyed by node_id + "#" + art_filter
	std::unordered_map<String, std::vector<CompositeItem>> image_cache;
	std::set<String> image_visiting;
	size_t next_order;
	bool bypass_sprite_cache;
	// Harmony Colour Selector: while set, drawings give only the layers painted with these
	// Library colours (and everything else when colour_filter_inverted).
	std::set<String> colour_filter;
	bool colour_filter_inverted = false;
	String colour_filter_key;
	bool picking = false; // keep in the items what find_drawing_at() needs
	// T6.10 Composite preview cache & per-node timing profiler
	bool composite_cache_enabled = false;
	bool preview_mode = false;
	int preview_resolution = 1;
	bool profile_enabled = false;
	size_t graph_hash = 0;
	std::map<String, long long> node_timings_us;
	std::map<String, bool> node_cache_hits;

	struct CompositeCacheEntry {
		String key;
		std::vector<CompositeItem> items;
	};
	static std::mutex& composite_cache_mutex()
	{
		static std::mutex* m = new std::mutex();
		return *m;
	}
	static std::list<CompositeCacheEntry>& composite_cache_lru()
	{
		static std::list<CompositeCacheEntry>* lru = new std::list<CompositeCacheEntry>();
		return *lru;
	}
	static void clear_composite_cache_storage()
	{
		std::lock_guard<std::mutex> lock(composite_cache_mutex());
		composite_cache_lru().clear();
	}
	static void erase_composite_cache_for_canvas(const Canvas* sub_c)
	{
		if (!sub_c)
			return;
		std::ostringstream prefix;
		prefix << reinterpret_cast<uintptr_t>(sub_c) << ':';
		const String p = prefix.str();
		std::lock_guard<std::mutex> lock(composite_cache_mutex());
		auto& lru = composite_cache_lru();
		for (auto it = lru.begin(); it != lru.end(); ) {
			if (it->key.compare(0, p.size(), p) == 0)
				it = lru.erase(it);
			else
				++it;
		}
	}
	static bool lookup_composite_cache(const String& key, std::vector<CompositeItem>& out)
	{
		std::lock_guard<std::mutex> lock(composite_cache_mutex());
		auto& lru = composite_cache_lru();
		for (auto it = lru.begin(); it != lru.end(); ++it) {
			if (it->key == key) {
				out = clone_items(it->items);
				lru.splice(lru.begin(), lru, it);
				return true;
			}
		}
		return false;
	}
	static void store_composite_cache(const String& key, const std::vector<CompositeItem>& items)
	{
		std::lock_guard<std::mutex> lock(composite_cache_mutex());
		auto& lru = composite_cache_lru();
		for (auto it = lru.begin(); it != lru.end(); ++it) {
			if (it->key == key) {
				it->items = clone_items(items);
				lru.splice(lru.begin(), lru, it);
				return;
			}
		}
		CompositeCacheEntry entry;
		entry.key = key;
		entry.items = clone_items(items);
		lru.push_front(std::move(entry));
		while (lru.size() > 128)
			lru.pop_back();
	}

	String format_perf_report() const
	{
		std::ostringstream oss;
		bool first = true;
		for (auto it = node_timings_us.begin(); it != node_timings_us.end(); ++it) {
			const LullabyGraphNode* n = graph.find_node(it->first);
			const String nm = n ? n->name : it->first;
			const String tp = n ? n->type : String("unknown");
			auto hit_it = node_cache_hits.find(it->first);
			const int hit = (hit_it != node_cache_hits.end() && hit_it->second) ? 1 : 0;
			if (!first) oss << ';';
			first = false;
			oss << it->first << '|' << nm << '|' << tp << '|' << it->second << '|' << hit;
		}
		return oss.str();
	}

	GraphEvalContext(const LullabyNodeGraph& g, const ContextParams& cp, Canvas::ConstHandle sub_canvas, Canvas::ConstHandle root_c):
		graph(g),
		context_params(cp),
		layers_canvas(sub_canvas),
		root_canvas(root_c),
		mc_eval_ready(false),
		next_order(0),
		bypass_sprite_cache(false)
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
			copy.harmony_blend = item.harmony_blend;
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

	static rendering::Task::Handle blend_harmony(
		const rendering::Task::Handle& bottom,
		const rendering::Task::Handle& top,
		int mode,
		Real amount = 1.0)
	{
		if (!top)
			return bottom;
		TaskNodeBlendEx::Handle tb(new TaskNodeBlendEx());
		tb->mode = mode;
		tb->amount = static_cast<float>(amount);
		tb->sub_task(0) = bottom;
		tb->sub_task(1) = top;
		return tb;
	}

	static rendering::Task::Handle flatten_items(std::vector<CompositeItem> items, bool seamless = false)
	{
		if (items.empty())
			return rendering::Task::Handle();
		sort_items(items);

		rendering::Task::Handle acc;
		for (const auto& item : items) {
			if (!item.task)
				continue;
			if (!acc) {
				if (item.harmony_blend != HBLEND_NORMAL)
					acc = blend_harmony(rendering::Task::Handle(), item.task, item.harmony_blend, item.amount);
				else if (item.amount < Real(1.0) - Real(1e-6))
					acc = blend_pair(rendering::Task::Handle(), item.task, Color::BLEND_COMPOSITE, item.amount);
				else
					acc = item.task;
			} else if (item.harmony_blend != HBLEND_NORMAL) {
				acc = blend_harmony(acc, item.task, item.harmony_blend, item.amount);
			} else if (seamless) {
				acc = blend_harmony(acc, item.task, HBLEND_SEAMLESS, item.amount);
			} else {
				acc = blend_pair(acc, item.task, Color::BLEND_COMPOSITE, item.amount);
			}
		}
		return acc;
	}

	//! Optional Composite Output Z port override (incoming `kind == "z"` wire).
	bool eval_z_override(const String& node_id, Real& out_z)
	{
		const auto zlinks = graph.incoming_links(node_id, "z");
		if (zlinks.empty())
			return false;
		// Walk all upstream image nodes feeding the source Composite to find its frontmost (min) Z depth.
		std::set<String> visited;
		std::vector<String> queue(1, zlinks.front().from);
		visited.insert(zlinks.front().from);
		bool found = false;
		Real best_z = 0.0;
		for (size_t qi = 0; qi < queue.size(); ++qi) {
			const LullabyGraphNode* n = graph.find_node(queue[qi]);
			if (!n)
				continue;
			if (n->type == "drawing") {
				const Real z = eval_transform(n->id).z_depth;
				if (!found || z < best_z) {
					best_z = z;
					found = true;
				}
			}
			const auto inc = graph.incoming_links(n->id, "image");
			for (size_t k = 0; k < inc.size(); ++k) {
				if (visited.insert(inc[k].from).second)
					queue.push_back(inc[k].from);
			}
		}
		if (!found)
			return false;
		out_z = best_z;
		return true;
	}

	//! Resolve optional Timeline `matte_layer` parameter when no Matte wire is connected on port 1.
	rendering::Task::Handle resolve_matte_layer_task(const String& self_id, const NodeValues& values)
	{
		const String matte_name = values.str("matte_layer");
		if (matte_name.empty())
			return rendering::Task::Handle();
		for (size_t i = 0; i < graph.nodes.size(); ++i) {
			const LullabyGraphNode& n = graph.nodes[i];
			if (n.id == self_id)
				continue;
			if (n.id == matte_name || n.name == matte_name || n.layer == matte_name)
				return flatten_items(eval_image(n.id, ART_DEFAULT));
		}
		auto it = layers_by_desc.find(matte_name);
		if (it != layers_by_desc.end() && it->second) {
			CanvasBase cb;
			cb.push_back(it->second);
			cb.push_back(Layer::Handle());
			Context ctx(cb.begin(), context_params);
			return ctx.build_rendering_task();
		}
		return rendering::Task::Handle();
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

	static bool is_t67_transform_node(const String& t)
	{
		return t == "offset" || t == "static_transform" || t == "quake" || t == "shake"
		    || t == "quadmap" || t == "constraint_1pt" || t == "constraint_2pt"
		    || t == "constraint_multi" || t == "transform_limit" || t == "transform_switch"
		    || t == "transform_gate" || t == "dynamic_spring"
		    || t == "kinematic_output" || t == "bone_deformer" || t == "deformation_switch"
		    || t == "weighted_deform" || t == "glue"
		    || t == "skeleton_bone" || t == "ik_nail" || t == "skeleton_controller"
		    || t == "master_controller"
		    || t == "write" || t == "multi_layer_write" || t == "scale_output";
	}

	NodeValues values_of(const LullabyGraphNode& node) const
	{
		Layer::Handle layer;
		// A deformation switch keeps its animated active chain on a layer (Harmony picks it by drawing).
		if ((node.type == "effect" || node.type == "cutter" || node.type == "retime_transform"
		  || node.type == "loop_transform" || node.type == "deformation_switch"
		  || is_t67_transform_node(node.type)) && !node.layer.empty()) {
			auto it = layers_by_desc.find(node.layer);
			if (it != layers_by_desc.end() && it->second->get_name() == "lullaby_node_params")
				layer = it->second;
		}
		return NodeValues{ node, layer };
	}

	static void scan_valuenode_times(const ValueNode::ConstHandle& vn, Time& min_t, Time& max_t, bool& found)
	{
		if (!vn) return;
		if (auto anim = etl::handle<const ValueNode_Animated>::cast_dynamic(vn)) {
			const auto& wps = anim->waypoint_list();
			for (size_t i = 0; i < wps.size(); ++i) {
				const Time wt = wps[i].get_time();
				if (!found) { min_t = max_t = wt; found = true; }
				else {
					if (wt < min_t) min_t = wt;
					if (wt > max_t) max_t = wt;
				}
			}
		}
		if (auto link = etl::handle<const LinkableValueNode>::cast_dynamic(vn)) {
			const int n = link->link_count();
			for (int i = 0; i < n; ++i)
				scan_valuenode_times(ValueNode::ConstHandle(link->get_link(i).get()), min_t, max_t, found);
		}
	}

	bool detect_upstream_keyframe_range(const String& start_id, Time& out_t0, Time& out_t1) const
	{
		std::set<String> vis;
		std::vector<String> q;
		q.push_back(start_id);
		vis.insert(start_id);
		Time min_t(0.0), max_t(0.0);
		bool found = false;
		for (size_t qi = 0; qi < q.size(); ++qi) {
			const LullabyGraphNode* n = graph.find_node(q[qi]);
			if (!n) continue;
			if (q[qi] != start_id) {
				Layer::Handle l = find_layer(*n);
				if (l) {
					const Layer::DynamicParamList& dpl = l->dynamic_param_list();
					for (auto it = dpl.begin(); it != dpl.end(); ++it)
						scan_valuenode_times(it->second, min_t, max_t, found);
				}
			}
			const auto tlinks = graph.incoming_links(q[qi], "transform");
			for (size_t k = 0; k < tlinks.size(); ++k)
				if (vis.insert(tlinks[k].from).second) q.push_back(tlinks[k].from);
			const auto ilinks = graph.incoming_links(q[qi], "image");
			for (size_t k = 0; k < ilinks.size(); ++k)
				if (vis.insert(ilinks[k].from).second) q.push_back(ilinks[k].from);
		}
		if (found && (double(max_t) - double(min_t)) > 1e-6) {
			out_t0 = min_t;
			out_t1 = max_t;
			return true;
		}
		return false;
	}

	struct Decomposed2D {
		Real tx, ty;
		Real angle_rad;
		Real sx, sy;
		Real skew;
		Decomposed2D(): tx(0), ty(0), angle_rad(0), sx(1), sy(1), skew(0) {}
	};

	static Decomposed2D decompose_matrix_2d(const Matrix& m)
	{
		Decomposed2D d;
		const Point o = m.get_transformed(Point(0.0, 0.0));
		const Vector ex = m.get_transformed(Point(1.0, 0.0)) - o;
		const Vector ey = m.get_transformed(Point(0.0, 1.0)) - o;
		d.tx = o[0];
		d.ty = o[1];
		d.sx = ex.mag();
		d.angle_rad = (d.sx > 1e-9) ? std::atan2(ex[1], ex[0]) : 0.0;
		const Real c = std::cos(d.angle_rad), s = std::sin(d.angle_rad);
		// Rotate ey back by -angle to separate orthogonal scale_y and horizontal shear/skew
		const Real ey_x =  ey[0] * c + ey[1] * s;
		const Real ey_y = -ey[0] * s + ey[1] * c;
		d.sy = ey_y;
		d.skew = (std::fabs(d.sy) > 1e-9) ? (ey_x / d.sy) : 0.0;
		return d;
	}

	static Matrix compose_matrix_2d(const Decomposed2D& d)
	{
		Matrix shear;
		shear.set_identity();
		shear.m10 = d.skew;
		return Matrix().set_translate(d.tx, d.ty)
		     * Matrix().set_rotate(Angle::rad(d.angle_rad))
		     * shear
		     * Matrix().set_scale(d.sx, d.sy);
	}

	static Real shortest_angle_diff(Real a, Real b)
	{
		const Real pi = 3.14159265358979323846;
		Real d = std::fmod(b - a + pi, 2.0 * pi);
		if (d < 0.0) d += 2.0 * pi;
		return d - pi;
	}

	static Real quake_hash_signed(int idx, int channel, int seed)
	{
		uint32_t h = static_cast<uint32_t>(idx) * 374761393u
		           + static_cast<uint32_t>(channel) * 668265263u
		           + static_cast<uint32_t>(seed) * 1597334677u;
		h = (h ^ (h >> 13)) * 1274126177u;
		h ^= (h >> 16);
		return static_cast<Real>(h & 0x00ffffffu) * (2.0 / 16777216.0) - 1.0;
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
		other.bypass_sprite_cache = bypass_sprite_cache;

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
		if (values.flag("auto_range", false))
			detect_upstream_keyframe_range(node.id, out_t0, out_t1);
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

	//! Resolve the bone transform matrix driven by a `skeleton_controller` for a bound child node.
	Matrix eval_skeleton_controller_bone_matrix(
		const LullabyGraphNode& ctrl_node,
		const String& child_id,
		const String& child_name) const
	{
		Matrix out;
		out.set_identity();
		const NodeValues cv = values_of(ctrl_node);
		if (!cv.enabled())
			return out;

		// Parse bindings ("node_id=BoneName;node_name=BoneName;...")
		String target_bone = cv.str("active_bone", "");
		const String bindings_str = cv.str("bindings", "");
		if (!bindings_str.empty()) {
			size_t pos = 0;
			while (pos < bindings_str.size()) {
				size_t semi = bindings_str.find(';', pos);
				if (semi == String::npos) semi = bindings_str.size();
				const String entry = bindings_str.substr(pos, semi - pos);
				const size_t eq = entry.find('=');
				if (eq != String::npos) {
					const String key = entry.substr(0, eq);
					const String bname = entry.substr(eq + 1);
					if (key == child_id || (!child_name.empty() && key == child_name)) {
						target_bone = bname;
						break;
					}
				}
				pos = semi + 1;
			}
		}

		// Locate skeleton layer by description (inside node graph OR on root canvas)
		const String skel_desc = cv.str("skeleton_layer", "");
		Layer::Handle skel_layer;
		if (!skel_desc.empty()) {
			auto it = layers_by_desc.find(skel_desc);
			if (it != layers_by_desc.end() && it->second->get_name() == "skeleton")
				skel_layer = it->second;
		}
		if (!skel_layer) {
			for (auto it = layers_by_desc.begin(); it != layers_by_desc.end(); ++it) {
				if (it->second && it->second->get_name() == "skeleton") {
					skel_layer = it->second;
					break;
				}
			}
		}
		if (!skel_layer && root_canvas) {
			for (auto it = root_canvas->begin(); it != root_canvas->end(); ++it) {
				if (!*it || (*it)->get_name() != "skeleton") continue;
				if (skel_desc.empty() || (*it)->get_description() == skel_desc) {
					skel_layer = *it;
					break;
				}
			}
		}
		if (!skel_layer)
			return out;

		const ValueBase bones_vb = skel_layer->get_param("bones");
		if (bones_vb.get_type() != type_list)
			return out;
		const ValueBase::List& blist = bones_vb.get_list();
		const Bone* found_bone = nullptr;
		Bone chosen;
		for (size_t i = 0; i < blist.size(); ++i) {
			if (blist[i].get_type() != type_bone_object)
				continue;
			const Bone b = blist[i].get(Bone());
			if (!target_bone.empty() && b.get_name() == target_bone) {
				chosen = b;
				found_bone = &chosen;
				break;
			}
			if (target_bone.empty() && !found_bone) {
				chosen = b;
				found_bone = &chosen;
			}
		}
		if (!found_bone)
			return out;

		const bool rest_mode = cv.flag("rest_pose_mode", false);
		if (rest_mode) {
			out = Matrix().set_translate(found_bone->get_origin())
			    * Matrix().set_rotate(found_bone->get_angle())
			    * Matrix().set_scale(found_bone->get_scalex() * found_bone->get_scalelx(), Real(1.0));
		} else {
			out = found_bone->get_animated_matrix();
		}
		const Real lskew = cv.real("local_skew", 0.0);
		if (std::fabs(lskew) > Real(1e-6)) {
			const Real rad = lskew * (3.14159265358979323846 / 180.0);
			Matrix shear;
			shear.set_identity();
			shear.m10 = std::tan(rad);
			out = out * shear;
		}
		return out;
	}

	void ensure_mc_evaluated()
	{
		if (mc_eval_ready)
			return;
		mc_eval_ready = true;
		for (size_t i = 0; i < graph.nodes.size(); ++i) {
			const LullabyGraphNode& n = graph.nodes[i];
			if (n.type != "master_controller" || !n.enabled)
				continue;
			const NodeValues mv = values_of(n);
			if (!mv.enabled())
				continue;
			MasterControllerConfig cfg;
			cfg.widget_type = mv.integer("widget_type", 0);
			cfg.interp_mode = mv.integer("interp_mode", 0);
			cfg.value_x = mv.real("value_x", 0.0);
			cfg.value_y = mv.real("value_y", 0.0);
			cfg.checked = mv.flag("checked", false);
			cfg.additive = mv.flag("additive", true);
			cfg.setup_mode = mv.flag("setup_mode", false);
			cfg.invert = mv.flag("invert", false);
			cfg.horizontal = mv.flag("horizontal", true);
			cfg.grid_cols = mv.integer("grid_cols", 3);
			cfg.grid_rows = mv.integer("grid_rows", 3);
			cfg.grid_center = mv.vec("grid_center", Vector(0.0, 0.0));
			cfg.cell_size = mv.vec("cell_size", Vector(1.0, 1.0));
			cfg.show_grid_lines = mv.flag("show_grid_lines", true);
			cfg.interpolate_grid = mv.flag("interpolate_grid", true);
			cfg.min_x = mv.real("min_x", -1.0);
			cfg.max_x = mv.real("max_x", 1.0);
			cfg.min_y = mv.real("min_y", -1.0);
			cfg.max_y = mv.real("max_y", 1.0);
			cfg.timeline_start = mv.real("timeline_start", 0.0);
			cfg.timeline_end = mv.real("timeline_end", 24.0);
			cfg.weight = mv.real("weight", 1.0);
			cfg.target_paths = mv.str("target_paths", "");
			cfg.target_attribute = mv.str("target_attribute", "pos");
			cfg.pose_bank = mv.str("pose_bank", "");
			mc_eval_cache[n.id] = mc_evaluate(cfg);
		}
	}

	MasterControllerDelta eval_mc_delta_for_node(const LullabyGraphNode& target_node, bool& any_hit, bool& any_replace)
	{
		ensure_mc_evaluated();
		MasterControllerDelta sum;
		any_hit = false;
		any_replace = false;
		if (mc_eval_cache.empty())
			return sum;
		for (size_t i = 0; i < graph.nodes.size(); ++i) {
			const LullabyGraphNode& mc = graph.nodes[i];
			if (mc.type != "master_controller" || !mc.enabled)
				continue;
			auto cit = mc_eval_cache.find(mc.id);
			if (cit == mc_eval_cache.end() || cit->second.empty())
				continue;
			const NodeValues mv = values_of(mc);
			const bool is_add = mv.flag("additive", true);
			for (auto dit = cit->second.begin(); dit != cit->second.end(); ++dit) {
				if (mc_target_matches_node(dit->first, mc.group, target_node.id, target_node.name, target_node.group)) {
					sum.add_weighted(dit->second, Real(1.0));
					any_hit = true;
					if (!is_add) any_replace = true;
				}
			}
		}
		return sum;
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

		const NodeValues values = values_of(*node);
		const Real fps = (root_canvas && root_canvas->rend_desc().get_frame_rate() > 0.0)
			? Real(root_canvas->rend_desc().get_frame_rate()) : Real(24.0);
		const Time now = layers_canvas ? layers_canvas->get_time() : Time(0.0);
		const Real cur_frame = Real(now) * fps;

		// Compose upstream parent transform(s).
		const auto tlinks = graph.incoming_links(node_id, "transform");
		Matrix parent_m;
		Real parent_z = 0.0;

		if (values.enabled() && node->type == "transform_switch") {
			if (!tlinks.empty()) {
				const int want_port = values.integer("active_port", 0);
				String pick_from = tlinks.front().from;
				for (size_t i = 0; i < tlinks.size(); ++i) {
					if (tlinks[i].to_port == want_port) {
						pick_from = tlinks[i].from;
						break;
					}
				}
				const TransformResult tr = eval_transform(pick_from);
				parent_m = tr.matrix;
				parent_z = tr.z_depth;
			}
		} else if (values.enabled() && node->type == "deformation_switch") {
			if (!tlinks.empty()) {
				const int want_port = values.integer("active_port", 0);
				String pick_from = tlinks.front().from;
				for (size_t i = 0; i < tlinks.size(); ++i) {
					if (tlinks[i].to_port == want_port) {
						pick_from = tlinks[i].from;
						break;
					}
				}
				const TransformResult tr = eval_transform(pick_from);
				parent_m = tr.matrix;
				parent_z = tr.z_depth;
			}
		} else if (values.enabled() && node->type == "kinematic_output") {
			if (!tlinks.empty()) {
				const TransformResult base_tr = eval_transform(tlinks.front().from);
				parent_m = base_tr.matrix;
				parent_z = base_tr.z_depth;
				std::vector<BLinePoint> rest;
				const std::vector<CurveDeformation> deformations = find_deformations(node_id, &rest);
				if (!deformations.empty()) {
					const int kmode = values.integer("kinematic_mode", 0);
					const bool follow_ang = values.flag("follow_angle", true);
					const bool follow_sc = values.flag("follow_scale", false);
					Point rest_pt(0.0, 0.0);
					Vector rest_dir(1.0, 0.0);
					bool has_rest = false;
					if (kmode == 1) {
						rest_pt = values.vec("displacement", Vector(0.0, 0.0));
						rest_dir = Vector(1.0, 0.0);
						has_rest = true;
					} else {
						const Real t = values.real("curve_t", 1.0);
						has_rest = deformations.front().rest_at_t(t, rest_pt, rest_dir);
						if (!has_rest && !rest.empty())
							has_rest = CurveDeformation::find_tip(rest, rest_pt, rest_dir);
					}
					if (has_rest) {
						const KinematicPose pose = CurveDeformation::eval_chain_kinematic(deformations, rest_pt, rest_dir);
						if (pose.valid) {
							const Angle turn = follow_ang ? (pose.direction.angle() - rest_dir.angle()) : Angle::zero();
							const Real sc = follow_sc ? pose.scale : Real(1.0);
							const Matrix km = Matrix().set_translate(pose.position)
							                * Matrix().set_rotate(turn)
							                * Matrix().set_scale(sc, sc)
							                * Matrix().set_translate(-rest_pt);
							parent_m = parent_m * km;
						}
					}
				}
			}
		} else if (values.enabled() && node->type == "constraint_1pt") {
			const Real w = std::max(Real(0.0), std::min(Real(1.0), values.real("weight", 1.0)));
			const bool p_tr = values.flag("pass_translate", true);
			const bool p_rot = values.flag("pass_rotate", true);
			const bool p_sc = values.flag("pass_scale", true);
			TransformResult tr_a, tr_b;
			if (tlinks.size() >= 2) {
				tr_a = eval_transform(tlinks[0].from);
				tr_b = eval_transform(tlinks[1].from);
			} else if (tlinks.size() == 1) {
				tr_b = eval_transform(tlinks[0].from);
			}
			const Decomposed2D da = decompose_matrix_2d(tr_a.matrix);
			const Decomposed2D db = decompose_matrix_2d(tr_b.matrix);
			Decomposed2D out = da;
			if (p_tr)  { out.tx = da.tx + (db.tx - da.tx) * w; out.ty = da.ty + (db.ty - da.ty) * w; }
			if (p_rot) { out.angle_rad = da.angle_rad + shortest_angle_diff(da.angle_rad, db.angle_rad) * w; }
			if (p_sc)  { out.sx = da.sx + (db.sx - da.sx) * w; out.sy = da.sy + (db.sy - da.sy) * w; }
			parent_m = compose_matrix_2d(out);
			parent_z = tr_a.z_depth + (tr_b.z_depth - tr_a.z_depth) * w;
		} else if (values.enabled() && node->type == "constraint_2pt") {
			if (tlinks.size() >= 2) {
				const Real w = std::max(Real(0.0), std::min(Real(1.0), values.real("weight", 0.5)));
				const bool p_tr = values.flag("pass_translate", true);
				const bool p_rot = values.flag("pass_rotate", true);
				const bool p_sc = values.flag("pass_scale", false);
				const Real rest_rad = values.real("angle_deg", 0.0) * (3.14159265358979323846 / 180.0);
				const TransformResult tr_a = eval_transform(tlinks[0].from);
				const TransformResult tr_b = eval_transform(tlinks[1].from);
				const Point pa = tr_a.matrix.get_transformed(Point(0.0, 0.0));
				const Point pb = tr_b.matrix.get_transformed(Point(0.0, 0.0));
				const Vector diff = pb - pa;
				Decomposed2D out;
				if (p_tr) {
					out.tx = pa[0] + diff[0] * w;
					out.ty = pa[1] + diff[1] * w;
				}
				if (p_rot && diff.mag_squared() > 1e-10)
					out.angle_rad = std::atan2(diff[1], diff[0]) - rest_rad;
				if (p_sc && diff.mag_squared() > 1e-10)
					out.sx = out.sy = diff.mag();
				parent_m = compose_matrix_2d(out);
				parent_z = tr_a.z_depth + (tr_b.z_depth - tr_a.z_depth) * w;
			} else if (tlinks.size() == 1) {
				const TransformResult tr = eval_transform(tlinks[0].from);
				parent_m = tr.matrix;
				parent_z = tr.z_depth;
			}
		} else if (values.enabled() && node->type == "constraint_multi") {
			if (!tlinks.empty()) {
				const Real w = std::max(Real(0.0), std::min(Real(1.0), values.real("weight", 1.0)));
				const bool p_tr = values.flag("pass_translate", true);
				const bool p_rot = values.flag("pass_rotate", true);
				const bool p_sc = values.flag("pass_scale", true);
				Real sum_x = 0.0, sum_y = 0.0, sum_cos = 0.0, sum_sin = 0.0, sum_sx = 0.0, sum_sy = 0.0, sum_z = 0.0;
				Decomposed2D first_d;
				Real first_z = 0.0;
				for (size_t i = 0; i < tlinks.size(); ++i) {
					const TransformResult tr = eval_transform(tlinks[i].from);
					const Decomposed2D d = decompose_matrix_2d(tr.matrix);
					if (i == 0) { first_d = d; first_z = tr.z_depth; }
					sum_x += d.tx; sum_y += d.ty;
					sum_cos += std::cos(d.angle_rad); sum_sin += std::sin(d.angle_rad);
					sum_sx += d.sx; sum_sy += d.sy;
					sum_z += tr.z_depth;
				}
				const Real inv_n = 1.0 / Real(tlinks.size());
				Decomposed2D avg;
				avg.tx = sum_x * inv_n;
				avg.ty = sum_y * inv_n;
				avg.angle_rad = std::atan2(sum_sin, sum_cos);
				avg.sx = sum_sx * inv_n;
				avg.sy = sum_sy * inv_n;
				Decomposed2D out = first_d;
				if (p_tr)  { out.tx = first_d.tx + (avg.tx - first_d.tx) * w; out.ty = first_d.ty + (avg.ty - first_d.ty) * w; }
				if (p_rot) { out.angle_rad = first_d.angle_rad + shortest_angle_diff(first_d.angle_rad, avg.angle_rad) * w; }
				if (p_sc)  { out.sx = first_d.sx + (avg.sx - first_d.sx) * w; out.sy = first_d.sy + (avg.sy - first_d.sy) * w; }
				parent_m = compose_matrix_2d(out);
				parent_z = first_z + (sum_z * inv_n - first_z) * w;
			}
		} else if (!tlinks.empty()) {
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
			} else if (values.enabled() && node->type == "dynamic_spring") {
				// Stateless deterministic lookback damped-spring integration:
				// renders bit-identically regardless of frame evaluation order!
				const Real stiffness = std::max(Real(0.5), values.real("stiffness", 18.0));
				const Real damping = std::max(Real(0.02), std::min(Real(2.5), values.real("damping", 0.35)));
				const Real gravity = values.real("gravity", 0.0);
				const Real arm_len = std::max(Real(0.1), values.real("spring_length", 1.0));
				const Real influence = std::max(Real(0.0), std::min(Real(1.0), values.real("weight", 1.0)));
				const int lookback = std::max(1, std::min(240, values.integer("lookback_frames", 48)));
				const Time t_scene_start = root_canvas ? root_canvas->rend_desc().get_time_start() : Time(0.0);
				const int f_scene_start = static_cast<int>(std::floor(Real(t_scene_start) * fps + 0.5));
				const int f_now = static_cast<int>(std::floor(cur_frame + 1e-6));
				const int f_start = std::max(f_scene_start, f_now - lookback);

				TransformResult start_tr;
				at_time(*node, Time(Real(f_start) / fps), [&](GraphEvalContext& other) {
					start_tr = other.eval_transform(tlinks.front().from);
				});
				Decomposed2D cur_d = decompose_matrix_2d(start_tr.matrix);
				Real px = cur_d.tx, py = cur_d.ty, pang = cur_d.angle_rad;
				Real vx = 0.0, vy = 0.0, vang = 0.0;
				const Real c_damp = 2.0 * damping * std::sqrt(stiffness);
				const int SUBSTEPS = 4;
				const Real dt = (1.0 / fps) / Real(SUBSTEPS);

				TransformResult now_tr = start_tr;
				for (int fr = f_start + 1; fr <= f_now; ++fr) {
					TransformResult target_tr;
					at_time(*node, Time(Real(fr) / fps), [&](GraphEvalContext& other) {
						target_tr = other.eval_transform(tlinks.front().from);
					});
					now_tr = target_tr;
					const Decomposed2D td = decompose_matrix_2d(target_tr.matrix);
					for (int s = 0; s < SUBSTEPS; ++s) {
						const Real ax = stiffness * (td.tx - px) - c_damp * vx;
						const Real ay = stiffness * (td.ty - py) - c_damp * vy - gravity;
						vx += ax * dt; vy += ay * dt;
						px += vx * dt; py += vy * dt;
						const Real torque = -ax / arm_len;
						const Real aang = stiffness * shortest_angle_diff(pang, td.angle_rad) - c_damp * vang + torque * 0.35;
						vang += aang * dt;
						pang += vang * dt;
					}
				}
				const Decomposed2D nd = decompose_matrix_2d(now_tr.matrix);
				Decomposed2D out = nd;
				out.tx = nd.tx + (px - nd.tx) * influence;
				out.ty = nd.ty + (py - nd.ty) * influence;
				out.angle_rad = nd.angle_rad + shortest_angle_diff(nd.angle_rad, pang) * influence;
				parent_tr.matrix = compose_matrix_2d(out);
				parent_tr.z_depth = now_tr.z_depth;
			} else {
				parent_tr = eval_transform(tlinks.front().from);
			}
			parent_m = parent_tr.matrix;
			parent_z = parent_tr.z_depth;
			// Drawings bend with a deformer. A Peg below it holds on to the end of the curve.
			const LullabyGraphNode* parent_node = graph.find_node(tlinks.front().from);
			if ((!parent_node || parent_node->type != "kinematic_output")
			 && (node->type == "peg" || node->type == "apply_peg" || node->type == "apply_image_transformation"))
				parent_m = parent_m*find_tip_matrix(node_id);
			// Chain to Parent for Skeleton Bone: start at parent bone tip (parent.length, 0)
			if (parent_node && parent_node->type == "skeleton_bone" && node->type == "skeleton_bone"
			 && values.flag("chain_to_parent", true)) {
				const NodeValues pv = values_of(*parent_node);
				const bool p_rest = pv.flag("rest_pose_mode", false);
				const Real p_len = p_rest ? pv.real("rest_length", 1.0) : pv.real("bone_length", 1.0);
				parent_m = parent_m * Matrix().set_translate(p_len, Real(0.0));
			}
			// Skeleton Controller drives each bound child Drawing/Peg by its bound Skeleton Bone
			if (parent_node && parent_node->type == "skeleton_controller") {
				const Matrix bone_m = eval_skeleton_controller_bone_matrix(*parent_node, node->id, node->name);
				parent_m = parent_m * bone_m;
			}
		}

		// Post-parent filtering modifiers: Transform Limit & Transform Gate
		if (values.enabled() && node->type == "transform_limit") {
			Decomposed2D d = decompose_matrix_2d(parent_m);
			if (values.flag("ignore_parent_rotation", false)) d.angle_rad = 0.0;
			if (values.flag("ignore_parent_scale", false)) { d.sx = 1.0; d.sy = 1.0; }
			if (values.flag("ignore_parent_skew", false)) d.skew = 0.0;
			if (values.flag("limit_pos", false)) {
				d.tx = std::max(values.real("min_tx", -10.0), std::min(values.real("max_tx", 10.0), d.tx));
				d.ty = std::max(values.real("min_ty", -10.0), std::min(values.real("max_ty", 10.0), d.ty));
			}
			if (values.flag("limit_angle", false)) {
				const Real rad2deg = 180.0 / 3.14159265358979323846;
				const Real deg = std::max(values.real("min_angle", -180.0), std::min(values.real("max_angle", 180.0), d.angle_rad * rad2deg));
				d.angle_rad = deg / rad2deg;
			}
			if (values.flag("limit_scale", false)) {
				const Real mn = values.real("min_scale", 0.1), mx = values.real("max_scale", 10.0);
				d.sx = std::max(mn, std::min(mx, d.sx));
				d.sy = std::max(mn, std::min(mx, d.sy));
			}
			parent_m = compose_matrix_2d(d);
		} else if (values.enabled() && node->type == "transform_gate") {
			const Real w = std::max(Real(0.0), std::min(Real(1.0), values.real("weight", 1.0)));
			const bool p_tr = values.flag("pass_translate", true);
			const bool p_rot = values.flag("pass_rotate", true);
			const bool p_sc = values.flag("pass_scale", true);
			const bool p_sk = values.flag("pass_skew", true);
			const Decomposed2D d = decompose_matrix_2d(parent_m);
			Decomposed2D out;
			if (p_tr)  { out.tx = d.tx * w; out.ty = d.ty * w; }
			if (p_rot) { out.angle_rad = d.angle_rad * w; }
			if (p_sc)  { out.sx = 1.0 + (d.sx - 1.0) * w; out.sy = 1.0 + (d.sy - 1.0) * w; }
			if (p_sk)  { out.skew = d.skew * w; }
			parent_m = compose_matrix_2d(out);
			parent_z *= (p_tr ? w : Real(0.0));
		} else if (values.enabled() && node->type == "ik_nail") {
			if (values.flag("nailed", true)) {
				const Real w = std::max(Real(0.0), std::min(Real(1.0), values.real("weight", 1.0)));
				if (w > Real(1e-7)) {
					const Vector nail_p = values.vec("nail_pos", Vector(0.0, 0.0));
					Decomposed2D d = decompose_matrix_2d(parent_m);
					d.tx = d.tx + (nail_p[0] - d.tx) * w;
					d.ty = d.ty + (nail_p[1] - d.ty) * w;
					if (values.flag("lock_rotation", false)) {
						const Real target_rad = values.real("nail_angle", 0.0) * (3.14159265358979323846 / 180.0);
						d.angle_rad = d.angle_rad + shortest_angle_diff(d.angle_rad, target_rad) * w;
					}
					parent_m = compose_matrix_2d(d);
				}
			}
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
			// T6.9 Additive Master Controller delta (preserves underlying animation!)
			bool mc_hit = false, mc_replace = false;
			const MasterControllerDelta mcd = eval_mc_delta_for_node(*node, mc_hit, mc_replace);
			if (mc_hit && !mcd.is_zero()) {
				const Real sx = std::max(Real(1e-4), Real(1.0) + mcd.dsx);
				const Real sy = std::max(Real(1e-4), Real(1.0) + mcd.dsy);
				const Matrix delta_m = Matrix().set_translate(mcd.dx, mcd.dy)
				                     * Matrix().set_rotate(Angle::deg(mcd.angle_deg))
				                     * Matrix().set_scale(sx, sy);
				if (mc_replace)
					local_m = delta_m;
				else
					local_m = delta_m * local_m;
			}
		} else if (values.enabled() && (node->type == "offset" || node->type == "static_transform")) {
			const Vector pos = values.vec("displacement", Vector(values.real("offset_x", 0.0), values.real("offset_y", 0.0)));
			const Vector piv = values.vec("pivot", Vector(0.0, 0.0));
			const Real ang = values.real("angle_deg", 0.0);
			const Real sx = values.real("scale_x", 1.0);
			const Real sy = values.real("scale_y", 1.0);
			const Real sk = values.real("skew", 0.0);
			Matrix shear;
			shear.set_identity();
			shear.m10 = sk;
			local_m = Matrix().set_translate(pos + piv)
			        * Matrix().set_rotate(Angle::deg(ang))
			        * shear
			        * Matrix().set_scale(sx, sy)
			        * Matrix().set_translate(-piv);
			local_z = values.real("z_offset", 0.0);
		} else if (values.enabled() && node->type == "quake") {
			const Real hold = std::max(Real(1.0), values.real("hold_time", 1.0));
			const bool interp = values.flag("interpolate", true);
			const Real amp = values.real("move_amplitude", 0.25);
			const Real rot_amp = values.real("rotation_amplitude", 5.0);
			const bool ax = values.flag("apply_x", true);
			const bool ay = values.flag("apply_y", true);
			const bool az = values.flag("apply_z", false);
			const int seed = values.integer("seed", 1);
			const Vector piv = values.vec("pivot", Vector(0.0, 0.0));

			const Real bucket_f = cur_frame / hold;
			const int idx = static_cast<int>(std::floor(bucket_f));
			const Real frac = bucket_f - Real(idx);
			const Real sm = interp ? (frac * frac * (3.0 - 2.0 * frac)) : Real(0.0);

			auto sample_q = [&](int ch) -> Real {
				const Real v0 = quake_hash_signed(idx, ch, seed);
				if (!interp) return v0;
				const Real v1 = quake_hash_signed(idx + 1, ch, seed);
				return v0 + (v1 - v0) * sm;
			};

			const Real dx = ax ? sample_q(1) * amp : Real(0.0);
			const Real dy = ay ? sample_q(2) * amp : Real(0.0);
			const Real dz = az ? sample_q(3) * amp : Real(0.0);
			const Real drot = sample_q(4) * rot_amp;
			const Real z_scale = az ? std::max(Real(0.1), Real(1.0) + dz * Real(0.25)) : Real(1.0);
			local_m = Matrix().set_translate(Vector(dx, dy) + piv)
			        * Matrix().set_rotate(Angle::deg(drot))
			        * Matrix().set_scale(z_scale, z_scale)
			        * Matrix().set_translate(-piv);
			local_z = dz;
		} else if (values.enabled() && node->type == "shake") {
			const Real freq = std::max(Real(1e-4), values.real("frequency", 0.35));
			const int octaves = std::max(1, std::min(8, values.integer("octaves", 3)));
			const Real mult = values.real("multiplier", 1.0);
			const int steps = std::max(1, values.integer("steps", 1));
			const int seed = values.integer("seed", 1);
			const Vector piv = values.vec("pivot", Vector(0.0, 0.0));

			const Real t_step = (steps > 1) ? (std::floor(cur_frame / Real(steps)) * Real(steps)) : cur_frame;
			const float sample_t = static_cast<float>(t_step * freq);
			auto s_noise = [&](int ch) -> Real {
				return Real(lullaby_eval_noise(sample_t, static_cast<float>(ch) * 13.7f, 0.0f,
					LULLABY_NOISE_PERLIN, seed + ch * 53, octaves, 0.5f, 2.0f, false)) * mult;
			};

			const Real dx = s_noise(1) * values.real("amp_pos_x", 0.25);
			const Real dy = s_noise(2) * values.real("amp_pos_y", 0.25);
			const Real dz = s_noise(3) * values.real("amp_pos_z", 0.0);
			const Real rx = s_noise(4) * values.real("amp_rot_x", 0.0);
			const Real ry = s_noise(5) * values.real("amp_rot_y", 0.0);
			const Real rz = s_noise(6) * values.real("amp_rot_z", 5.0);
			const Real rad = 3.14159265358979323846 / 180.0;
			const Real sx = std::max(Real(0.05), std::cos(ry * rad) * std::max(Real(0.1), Real(1.0) + dz * Real(0.2)));
			const Real sy = std::max(Real(0.05), std::cos(rx * rad) * std::max(Real(0.1), Real(1.0) + dz * Real(0.2)));
			local_m = Matrix().set_translate(Vector(dx, dy) + piv)
			        * Matrix().set_rotate(Angle::deg(rz))
			        * Matrix().set_scale(sx, sy)
			        * Matrix().set_translate(-piv);
			local_z = dz;
		} else if (values.enabled() && node->type == "quadmap") {
			// Best-fit affine approximation of the 4-corner quad for transform-driven rig children
			const Vector tl = values.vec("pt_tl", Vector(-2.0,  2.0));
			const Vector tr_p = values.vec("pt_tr", Vector( 2.0,  2.0));
			const Vector bl = values.vec("pt_bl", Vector(-2.0, -2.0));
			const Vector br = values.vec("pt_br", Vector( 2.0, -2.0));
			const Vector center = (tl + tr_p + bl + br) * Real(0.25);
			const Vector ex = ((tr_p - tl) + (br - bl)) * Real(0.5 / 4.0);
			const Vector ey = ((tl - bl) + (tr_p - br)) * Real(0.5 / 4.0);
			local_m.set_identity();
			local_m.m00 = ex[0]; local_m.m01 = ex[1];
			local_m.m10 = ey[0]; local_m.m11 = ey[1];
			local_m.m20 = center[0]; local_m.m21 = center[1];
		} else if (values.enabled() && node->type == "skeleton_bone") {
			const bool rest_mode = values.flag("rest_pose_mode", false);
			const Vector pos = rest_mode
				? values.vec("rest_offset", Vector(0.0, 0.0))
				: values.vec("displacement", Vector(0.0, 0.0));
			Real ang_deg = rest_mode
				? values.real("rest_angle", 0.0)
				: values.real("angle_deg", 0.0);
			if (!rest_mode && values.flag("apply_constraints", true)) {
				const Real cw = std::max(Real(0.0), std::min(Real(1.0), values.real("constraint_weight", 1.0)));
				Real lo = values.real("min_angle", -180.0);
				Real hi = values.real("max_angle", 180.0);
				if (lo > hi) std::swap(lo, hi);
				const Real clamped = std::max(lo, std::min(hi, ang_deg));
				ang_deg = ang_deg + (clamped - ang_deg) * cw;
			}
			const Real sx = values.real("scale_x", 1.0);
			const Real sy = values.real("scale_y", 1.0);
			const Real lskew_deg = values.real("local_skew", 0.0);
			const Real lskew_rad = std::max(Real(-85.0), std::min(Real(85.0), lskew_deg)) * (3.14159265358979323846 / 180.0);
			Matrix shear;
			shear.set_identity();
			shear.m10 = std::tan(lskew_rad);
			local_m = Matrix().set_translate(pos)
			        * Matrix().set_rotate(Angle::deg(ang_deg))
			        * shear
			        * Matrix().set_scale(sx, sy);
		}

		// Synfig Matrix3::operator*(rhs) computes row_i = (*this).get_transformed(rhs.row_i),
		// so (parent_m * local_m).get_transformed(v) == parent_m.get_transformed(local_m.get_transformed(v)):
		// child local transform applies first, then parent transform!
		result.parent_matrix = parent_m;
		result.local_matrix = local_m;
		result.matrix = parent_m * local_m;
		if (values.enabled() && node->type == "skeleton_bone" && values.flag("nailed", false)) {
			const Real nw = std::max(Real(0.0), std::min(Real(1.0), values.real("weight", 1.0)));
			if (nw > Real(1e-7)) {
				const Vector nail_p = values.vec("nail_pos", Vector(0.0, 0.0));
				Decomposed2D d = decompose_matrix_2d(result.matrix);
				d.tx = d.tx + (nail_p[0] - d.tx) * nw;
				d.ty = d.ty + (nail_p[1] - d.ty) * nw;
				result.matrix = compose_matrix_2d(d);
			}
		}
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

	//! Build a CurveDeformation from a `deformer` layer or `bone_deformer` node.
	CurveDeformation build_single_deformation(
		const LullabyGraphNode& node,
		int override_glue_mode,
		Real override_glue_tension,
		std::vector<BLinePoint>* closest_rest ) const
	{
		if (node.type == "bone_deformer") {
			const NodeValues vals = values_of(node);
			if (!vals.enabled())
				return CurveDeformation();
			const Real rad = 3.14159265358979323846 / 180.0;
			const Vector ro = vals.vec("rest_offset", Vector(0.0, 0.0));
			const Real ra = vals.real("rest_angle", 0.0) * rad;
			const Real rl = std::max(Real(0.05), vals.real("rest_length", 1.0));
			const Real rrad = std::max(Real(0.05), vals.real("rest_radius", 0.5));
			const Vector dof = vals.vec("displacement", ro);
			const Real da = vals.real("angle_deg", vals.real("rest_angle", 0.0)) * rad;
			const Real dl = std::max(Real(0.05), vals.real("bone_length", rl));
			const Real drad = std::max(Real(0.05), vals.real("bone_radius", rrad));

			std::vector<BLinePoint> rp(2), dp(2);
			rp[0].set_vertex(ro);
			rp[0].set_tangent(Vector(std::cos(ra) * rl, std::sin(ra) * rl));
			rp[0].set_width(static_cast<float>(rrad));
			rp[1].set_vertex(ro + Vector(std::cos(ra) * rl, std::sin(ra) * rl));
			rp[1].set_tangent(Vector(std::cos(ra) * rl, std::sin(ra) * rl));
			rp[1].set_width(static_cast<float>(rrad));

			dp[0].set_vertex(dof);
			dp[0].set_tangent(Vector(std::cos(da) * dl, std::sin(da) * dl));
			dp[0].set_width(static_cast<float>(drad));
			dp[1].set_vertex(dof + Vector(std::cos(da) * dl, std::sin(da) * dl));
			dp[1].set_tangent(Vector(std::cos(da) * dl, std::sin(da) * dl));
			dp[1].set_width(static_cast<float>(drad));

			if (closest_rest && closest_rest->empty())
				*closest_rest = rp;

			DeformConfig cfg;
			cfg.mode = vals.flag("game_bone", false) ? LULLABY_DEFORM_GAME_BONE : LULLABY_DEFORM_BONE;
			cfg.bias = vals.real("bias", 0.5);
			cfg.influence_mode = vals.integer("influence_mode", LULLABY_ROI_INFINITE);
			cfg.influence_radius = vals.real("influence_radius", 1.5);
			cfg.influence_fade = vals.real("influence_fade", 0.5);
			cfg.glue_mode = override_glue_mode >= 0 ? override_glue_mode : LULLABY_GLUE_CURVE;
			cfg.glue_tension = override_glue_tension >= 0.0 ? override_glue_tension : Real(0.5);
			return CurveDeformation(rp, dp, cfg);
		}

		Layer::Handle layer = node.enabled ? find_layer(node) : Layer::Handle();
		if (!layer || !layer->active())
			return CurveDeformation();
		const ValueBase rest = layer->get_param("rest_bline");
		const ValueBase deformed = layer->get_param("deform_bline");
		if (rest.get_type() != type_list || deformed.get_type() != type_list)
			return CurveDeformation();
		const std::vector<BLinePoint> rp = rest.get_list_of(BLinePoint());
		const std::vector<BLinePoint> dp = deformed.get_list_of(BLinePoint());
		if (closest_rest && closest_rest->empty())
			*closest_rest = rp;

		DeformConfig cfg;
		auto get_i = [&](const char* k, int fb) -> int {
			ValueBase vb = layer->get_param(k);
			return vb.get_type() == type_integer ? vb.get(int()) : fb;
		};
		auto get_r = [&](const char* k, Real fb) -> Real {
			ValueBase vb = layer->get_param(k);
			return vb.get_type() == type_real ? vb.get(Real()) : fb;
		};
		cfg.mode = get_i("deform_mode", LULLABY_DEFORM_CURVE);
		cfg.influence_mode = get_i("influence_mode", LULLABY_ROI_INFINITE);
		cfg.influence_radius = get_r("width", 1.5);
		cfg.influence_longitudinal = get_r("influence_longitudinal", 0.0);
		cfg.influence_fade = get_r("influence_fade", 0.5);
		cfg.quality = get_i("quality", 2);
		cfg.glue_mode = override_glue_mode >= 0 ? override_glue_mode : get_i("glue_mode", LULLABY_GLUE_CURVE);
		cfg.glue_tension = override_glue_tension >= 0.0 ? override_glue_tension : get_r("glue_tension", 0.5);
		cfg.bias = get_r("bias", 0.5);
		return CurveDeformation(rp, dp, cfg);
	}

	//! Deformers between a drawing and its Peg, the closest to the drawing first.
	//! Supports Curve, Bone, Game Bone, Envelope, Free Form, Shape Aware,
	//! Weighted Deform, Deformation Switch, Glue, and chained deformers in sequence.
	//! The port a "drawing:port;..." list gives to the drawing on show, 0 when it names none.
	int port_of_drawing(const String& ports, const String& drawing_id) const
	{
		const LullabyGraphNode* drawing = graph.find_node(drawing_id);
		auto sw = drawing ? etl::handle<Layer_Switch>::cast_dynamic(find_layer(*drawing)) : etl::handle<Layer_Switch>();
		if (!sw)
			return 0;
		const String shown = sw->get_param("layer_name").get(String());
		for (size_t start = 0; start < ports.size();) {
			const size_t end = std::min(ports.find(';', start), ports.size());
			const String item = ports.substr(start, end - start);
			const size_t colon = item.rfind(':');
			if (colon != String::npos && item.substr(0, colon) == shown)
				return std::atoi(item.c_str() + colon + 1);
			start = end + 1;
		}
		return 0;
	}

	std::vector<CurveDeformation> find_deformations(const String& drawing_id, std::vector<BLinePoint>* closest_rest = nullptr) const
	{
		std::vector<CurveDeformation> result;
		std::set<String> visited;
		String id = drawing_id;
		int pending_glue_mode = -1;
		Real pending_glue_tension = -1.0;

		while (visited.insert(id).second) {
			const auto tlinks = graph.incoming_links(id, "transform");
			if (tlinks.empty())
				break;
			id = tlinks.front().from;
			const LullabyGraphNode* node = graph.find_node(id);
			if (!node)
				break;

			if (node->type == "retime_transform" || node->type == "loop_transform") {
				std::vector<BLinePoint> rest;
				std::vector<CurveDeformation> above;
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

			if (node->type == "glue") {
				const NodeValues gv = values_of(*node);
				if (gv.enabled()) {
					pending_glue_mode = gv.integer("glue_mode", LULLABY_GLUE_CURVE);
					pending_glue_tension = gv.real("glue_tension", 0.5);
				}
				continue;
			}

			if (node->type == "deformation_switch") {
				const NodeValues sv = values_of(*node);
				const auto slinks = graph.incoming_links(id, "transform");
				if (slinks.empty())
					break;
				int want = sv.enabled() ? sv.integer("active_port", 0) : 0;
				// Harmony's Transformation Switch: each drawing names the chain that deforms it.
				const String ports = sv.str("drawing_ports");
				if (sv.enabled() && !ports.empty())
					want = port_of_drawing(ports, drawing_id);
				String pick = slinks.front().from;
				for (size_t i = 0; i < slinks.size(); ++i) {
					if (slinks[i].to_port == want) {
						pick = slinks[i].from;
						break;
					}
				}
				// Evaluate the selected chain directly (including the picked node itself if it's a deformer)
				if (const LullabyGraphNode* pn = graph.find_node(pick)) {
					if (pn->type == "deformer" || pn->type == "bone_deformer") {
						CurveDeformation d = build_single_deformation(*pn, pending_glue_mode, pending_glue_tension, closest_rest);
						if (d.is_active()) result.push_back(d);
					}
					const auto above = find_deformations(pick, closest_rest);
					result.insert(result.end(), above.begin(), above.end());
				}
				break;
			}

			if (node->type == "weighted_deform") {
				const auto wlinks = graph.incoming_links(id, "transform");
				std::vector<CurveDeformation> weighted_sources;
				for (size_t i = 0; i < wlinks.size(); ++i) {
					const LullabyGraphNode* src_n = graph.find_node(wlinks[i].from);
					if (!src_n) continue;
					if (src_n->type == "deformer" || src_n->type == "bone_deformer") {
						CurveDeformation d = build_single_deformation(*src_n, pending_glue_mode, pending_glue_tension, closest_rest);
						if (d.is_active()) weighted_sources.push_back(d);
					}
					const auto sub = find_deformations(wlinks[i].from, closest_rest);
					weighted_sources.insert(weighted_sources.end(), sub.begin(), sub.end());
				}
				CurveDeformation combined = CurveDeformation::make_weighted(weighted_sources);
				if (combined.is_active())
					result.push_back(combined);
				break;
			}

			if (node->type != "deformer" && node->type != "bone_deformer")
				break;

			CurveDeformation deformation = build_single_deformation(*node, pending_glue_mode, pending_glue_tension, closest_rest);
			pending_glue_mode = -1;
			pending_glue_tension = -1.0;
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

	bool colour_selected(const Layer::Handle& layer) const
	{
		const auto& links = layer->dynamic_param_list();
		auto it = links.find("color");
		const bool listed = it != links.end() && it->second && colour_filter.count(it->second->get_id());
		return listed != colour_filter_inverted;
	}

	// The layers of a drawing, back to front, keeping only the ones the Colour Selector wants.
	rendering::Task::Handle build_art_canvas_task(Canvas::Handle canvas) const
	{
		if (colour_filter.empty() || !canvas)
			return build_canvas_task(canvas);
		CanvasBase sorted;
		canvas->get_context_sorted(context_params, sorted);
		rendering::Task::Handle result;
		for (const Layer::Handle& layer : sorted) {
			if (!layer || !layer->active() || layer->get_exclude_from_rendering())
				continue;
			rendering::Task::Handle task;
			Real amount = 1.0;
			if (auto pc = etl::handle<Layer_PasteCanvas>::cast_dynamic(layer)) {
				task = build_art_canvas_task(pc->get_sub_canvas());
				const Matrix m = pc->get_summary_transformation().get_matrix();
				if (task && !m.is_identity()) {
					rendering::TaskTransformationAffine::Handle txf(new rendering::TaskTransformationAffine());
					txf->transformation->matrix = m;
					txf->sub_task() = task;
					task = txf;
				}
				amount = pc->get_amount();
			} else if (colour_selected(layer)) {
				CanvasBase one;
				one.push_back(layer);
				one.push_back(Layer::Handle());
				task = Context(one.begin(), context_params).build_rendering_task();
			}
			if (!task)
				continue;
			if (result || std::fabs(amount - 1.0) > 1e-6)
				result = blend_pair(result, task, Color::BLEND_COMPOSITE, amount);
			else
				result = task;
		}
		return result;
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
			&& !bypass_sprite_cache && colour_filter.empty()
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
							rendering::Task::Handle art_task = build_art_canvas_task(art_pc->get_sub_canvas());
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
						content_task = build_art_canvas_task(frame_canvas);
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
		const String cache_key = node_id + "#" + std::to_string(static_cast<int>(filter)) + colour_filter_key;
		auto cached = image_cache.find(cache_key);
		if (cached != image_cache.end())
			return clone_items(cached->second);

		if (image_visiting.count(cache_key))
			return {}; // Cycle guard

		const LullabyGraphNode* node = graph.find_node(node_id);
		if (!node)
			return {};

		const auto prof_t0 = profile_enabled
			? std::chrono::steady_clock::now()
			: std::chrono::steady_clock::time_point();

		// T6.10 Composite Preview Cache (preview_mode only — never affects final render!)
		String comp_cache_key;
		if (node->type == "composite" && composite_cache_enabled && preview_mode && !picking) {
			const long long time_ms = layers_canvas
				? static_cast<long long>(std::llround(double(layers_canvas->get_time()) * 1000.0))
				: 0ll;
			std::ostringstream ks;
			ks << reinterpret_cast<uintptr_t>(layers_canvas.get()) << ':' << graph_hash << ':'
			   << node_id << ':' << static_cast<int>(filter) << ':' << time_ms << ':' << preview_resolution
			   << colour_filter_key;
			comp_cache_key = ks.str();
			std::vector<CompositeItem> hit_items;
			if (lookup_composite_cache(comp_cache_key, hit_items)) {
				image_cache[cache_key] = clone_items(hit_items);
				if (profile_enabled) {
					const auto us = std::chrono::duration_cast<std::chrono::microseconds>(
						std::chrono::steady_clock::now() - prof_t0).count();
					node_timings_us[node_id] += us;
					node_cache_hits[node_id] = true;
				}
				return hit_items;
			}
		}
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
			Matrix matrix = deformations.empty() ? tr.matrix : tr.parent_matrix;

			// T6.6 Drawing › Turn Before Alignment / Flip Horizontal / Flip Vertical
			const int turn_deg = values.integer("turn_before_alignment", 0);
			const bool flip_h = values.flag("flip_horizontal", false);
			const bool flip_v = values.flag("flip_vertical", false);
			if (turn_deg != 0 || flip_h || flip_v) {
				Matrix pre;
				pre.set_identity();
				if (turn_deg != 0)
					pre *= Matrix().set_rotate(Angle::deg(Real(turn_deg)));
				if (flip_h || flip_v)
					pre *= Matrix().set_scale(flip_h ? -1.0 : 1.0, flip_v ? -1.0 : 1.0);
				matrix = pre * matrix;
			}

			// T6.6 Drawing › Texture Filter (0=Bilinear, 1=Nearest, 2=Nearest Filtered)
			const int tex_filter = values.integer("texture_filter", 0);
			Color::Interpolation interp = Color::INTERPOLATION_LINEAR;
			if (tex_filter == 1)
				interp = Color::INTERPOLATION_NEAREST;
			else if (tex_filter == 2)
				interp = Color::INTERPOLATION_COSINE;

			auto build = [&](ArtFilter art) -> rendering::Task::Handle {
				bool is_sprite = false;
				rendering::Task::Handle art_task =
					build_drawing_art_task(*node, layer, art, deformations, tr.local_matrix, &is_sprite);
				if (art_task && (is_sprite || !matrix.is_identity() || tex_filter != 0)) {
					rendering::TaskTransformationAffine::Handle txf(new rendering::TaskTransformationAffine());
					txf->transformation->matrix = matrix;
					txf->interpolation = interp;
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
			// T6.6 Drawing › Antialiasing Quality & Exponent
			const int aa_qual = values.integer("aa_quality", 2);
			const float aa_exp = static_cast<float>(values.real("aa_exponent", 1.0));
			if (task && (aa_qual == 0 || std::fabs(aa_exp - 1.0f) > 1e-4f)) {
				TaskNodeDrawingAA::Handle aa(new TaskNodeDrawingAA());
				aa->aa_quality = aa_qual;
				aa->aa_exponent = aa_exp;
				aa->sub_task() = task;
				task = aa;
			}
			if (task) {
				// Optional Matte port directly on Drawing node (incoming image wire).
				const auto drw_mattes = graph.incoming_links(node_id, "image");
				if (!drw_mattes.empty()) {
					std::vector<CompositeItem> matte_items;
					for (const auto& ml : drw_mattes) {
						auto sub = eval_image(ml.from, ART_DEFAULT);
						matte_items.insert(matte_items.end(), sub.begin(), sub.end());
					}
					rendering::Task::Handle matte_task = flatten_items(matte_items);
					if (matte_task) {
						const Color::BlendMethod cm = values.inverted() ? Color::BLEND_ALPHA_OVER : Color::BLEND_ALPHA;
						task = blend_pair(task, matte_task, cm, 1.0);
					} else if (!values.inverted()) {
						task = rendering::Task::Handle();
					}
				}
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
				Real drw_z = tr.z_depth;
				eval_z_override(node_id, drw_z);
				CompositeItem item;
				item.task = task;
				item.z_depth = drw_z;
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
				if (!matte_task)
					matte_task = resolve_matte_layer_task(node_id, values);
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
					if (img_items.size() == 1)
						item.drawing = img_items.front().drawing;
					keep_parts(item, img_items);
					item.stable_order = next_order++;
					result.push_back(item);
				}
			}
		} else if (node->type == "composite" && (node->mode == "bitmap" || node->mode == "seamless_bitmap") && filter == ART_PATCH) {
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
			Real z_override = 0.0;
			const bool has_z_override = eval_z_override(node_id, z_override);
			if (node->mode == "bitmap" || node->mode == "seamless_bitmap") {
				if (!collected.empty()) {
					Real z = collected.front().z_depth;
					for (const auto& it : collected)
						z = std::min(z, it.z_depth);
					if (has_z_override)
						z = z_override;
					rendering::Task::Handle flat = flatten_items(collected, node->mode == "seamless_bitmap");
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
				if (has_z_override) {
					for (auto& item : collected)
						item.z_depth = z_override;
				}
				result = collected;
			}
		} else if (node->type == "apply_peg" || node->type == "apply_image_transformation") {
			// Harmony Apply-Peg-Transformation & Apply-Image-Transformation (unclipped image transform):
			const TransformResult tr = eval_transform(node_id);
			const auto in_links = graph.incoming_links(node_id, "image");
			const bool prev_bypass = bypass_sprite_cache;
			if (node->type == "apply_image_transformation")
				bypass_sprite_cache = true;
			for (const auto& l : in_links) {
				auto sub = eval_image(l.from, filter);
				for (auto& item : sub) {
					if (item.task && !tr.matrix.is_identity()) {
						rendering::TaskTransformationAffine::Handle txf(new rendering::TaskTransformationAffine());
						txf->transformation->matrix = tr.matrix;
						txf->interpolation = Color::INTERPOLATION_LINEAR;
						txf->sub_task() = item.task;
						item.task = txf;
					}
					item.matrix = tr.matrix*item.matrix;
					item.z_depth += tr.z_depth;
					result.push_back(item);
				}
			}
			bypass_sprite_cache = prev_bypass;
		} else if (node->type == "quadmap") {
			// Harmony Quadmap: 4-corner perspective warp on incoming image stream (with optional upstream transform).
			const bool prev_bypass = bypass_sprite_cache;
			bypass_sprite_cache = true;
			const auto in_links = graph.incoming_links(node_id, "image");
			std::vector<CompositeItem> img_items;
			for (const auto& l : in_links)
				if (l.to_port == 0) {
					auto sub = eval_image(l.from, filter);
					img_items.insert(img_items.end(), sub.begin(), sub.end());
				}
			if (!img_items.empty()) {
				rendering::Task::Handle flat = flatten_items(img_items);
				if (flat) {
					TaskNodeQuadmap::Handle qm(new TaskNodeQuadmap());
					qm->dst_tl = values.vec("pt_tl", Vector(-2.0,  2.0));
					qm->dst_tr = values.vec("pt_tr", Vector( 2.0,  2.0));
					qm->dst_bl = values.vec("pt_bl", Vector(-2.0, -2.0));
					qm->dst_br = values.vec("pt_br", Vector( 2.0, -2.0));
					qm->use_src_bounds = true;
					qm->sub_task(0) = flat;

					rendering::Task::Handle out_task = qm;
					// Compose upstream parent transform if wired to Quadmap's transform input
					const TransformResult tr = eval_transform(node_id);
					if (!tr.parent_matrix.is_identity()) {
						rendering::TaskTransformationAffine::Handle txf(new rendering::TaskTransformationAffine());
						txf->transformation->matrix = tr.parent_matrix;
						txf->sub_task() = out_task;
						out_task = txf;
					}
					CompositeItem item;
					item.task = out_task;
					item.z_depth = img_items.front().z_depth + tr.z_depth;
					item.stable_order = next_order++;
					keep_parts(item, img_items);
					result.push_back(item);
				}
			}
			bypass_sprite_cache = prev_bypass;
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
					item.z_depth = values.real("z_offset", 1000.0); // behind artwork by default
					item.stable_order = next_order++;
					result.push_back(item);
				}
			}
		} else if (node->type == "effect" && node->effect_type == "gradient") {
			TaskNodeGradient::Handle g(new TaskNodeGradient());
			g->gradient_type = values.integer("gradient_type", 0);
			g->point_a = Point(values.real("offset_x", -2.0), values.real("offset_y", 0.0));
			g->point_b = Point(values.real("offset_bx", 2.0), values.real("offset_by", 0.0));
			Color ca = Color::black(), cb_col = Color::white();
			values.color(root_canvas, ca);
			values.color_b(root_canvas, cb_col);
			g->color_a = ca;
			g->color_b = cb_col;
			g->opacity = values.real("opacity", 1.0);
			CompositeItem item;
			item.task = g;
			item.z_depth = 0.0;
			item.stable_order = next_order++;
			result.push_back(item);
		} else if (node->type == "effect" && node->effect_type == "grid") {
			TaskNodeGrid::Handle gr(new TaskNodeGrid());
			gr->grid_size = std::max(Real(0.01), values.real("grid_size", 0.5));
			gr->line_width = std::max(Real(0.001), values.real("line_width", 0.02));
			gr->subdivisions = std::max(1, values.integer("subdivisions", 1));
			Color lc(0.2f, 0.2f, 0.2f, 1.0f), bg(0.0f, 0.0f, 0.0f, 0.0f);
			values.color(root_canvas, lc);
			if (values.color_b(root_canvas, bg))
				gr->bg_color = bg;
			gr->line_color = lc;
			gr->opacity = values.real("opacity", 1.0);
			CompositeItem item;
			item.task = gr;
			item.z_depth = 0.0;
			item.stable_order = next_order++;
			result.push_back(item);
		} else if (node->type == "effect" && node->effect_type == "turbulent_noise") {
			const Real fps = (root_canvas && root_canvas->rend_desc().get_frame_rate() > 0.0)
				? Real(root_canvas->rend_desc().get_frame_rate()) : Real(24.0);
			const int frame_idx = layers_canvas ? static_cast<int>(std::floor(layers_canvas->get_time() * fps + 0.5)) : 0;
			TaskNodeTurbulentNoise::Handle tn(new TaskNodeTurbulentNoise());
			tn->noise_type = values.integer("noise_type", LULLABY_NOISE_PERLIN);
			tn->frequency = values.real("frequency", 2.5);
			tn->offset = Vector(values.real("offset_x", 0.0), values.real("offset_y", 0.0));
			const bool rpf = values.flag("random_per_frame", false);
			tn->seed = values.integer("seed", 1) + (rpf ? frame_idx * 997 : 0);
			tn->evolution = values.real("evolution", 0.0);
			tn->complexity = values.integer("complexity", 4);
			tn->gain = values.real("gain", 0.5);
			tn->sub_scaling = values.real("sub_scaling", 2.0);
			Color ca = Color::black(), cb_col = Color::white();
			values.color(root_canvas, ca);
			values.color_b(root_canvas, cb_col);
			tn->color_a = ca;
			tn->color_b = cb_col;
			tn->opacity = values.real("opacity", 1.0);
			CompositeItem item;
			item.task = tn;
			item.z_depth = 0.0;
			item.stable_order = next_order++;
			result.push_back(item);
		} else if (node->type == "effect" && node->effect_type == "animated_matte") {
			auto parse_verts = [](const String& spec) -> std::vector<AnimatedMatteVertex> {
				std::vector<AnimatedMatteVertex> out;
				size_t pos = 0;
				while (pos < spec.size()) {
					size_t semi = spec.find(';', pos);
					if (semi == String::npos) semi = spec.size();
					const String tok = spec.substr(pos, semi - pos);
					const size_t c1 = tok.find(',');
					if (c1 != String::npos) {
						const size_t c2 = tok.find(',', c1 + 1);
						AnimatedMatteVertex v;
						v.x = std::atof(tok.substr(0, c1).c_str());
						v.y = std::atof((c2 == String::npos ? tok.substr(c1 + 1) : tok.substr(c1 + 1, c2 - c1 - 1)).c_str());
						v.feather = (c2 != String::npos) ? std::atof(tok.substr(c2 + 1).c_str()) : 0.0;
						out.push_back(v);
					}
					pos = semi + 1;
				}
				return out;
			};

			const Real fps = (root_canvas && root_canvas->rend_desc().get_frame_rate() > 0.0)
				? Real(root_canvas->rend_desc().get_frame_rate()) : Real(24.0);
			const Real cur_frame = layers_canvas ? Real(layers_canvas->get_time()) * fps : Real(0.0);
			std::vector<AnimatedMatteVertex> verts;
			const String kf_spec = values.str("matte_keyframes");
			if (!kf_spec.empty()) {
				std::vector<std::pair<Real, std::vector<AnimatedMatteVertex>>> keys;
				size_t pos = 0;
				while (pos < kf_spec.size()) {
					size_t bar = kf_spec.find('|', pos);
					if (bar == String::npos) bar = kf_spec.size();
					const String entry = kf_spec.substr(pos, bar - pos);
					const size_t colon = entry.find(':');
					if (colon != String::npos) {
						Real fr = std::atof(entry.substr(0, colon).c_str());
						auto vlist = parse_verts(entry.substr(colon + 1));
						if (!vlist.empty())
							keys.push_back(std::make_pair(fr, vlist));
					}
					pos = bar + 1;
				}
				std::sort(keys.begin(), keys.end(),
					[](const std::pair<Real, std::vector<AnimatedMatteVertex>>& a,
					   const std::pair<Real, std::vector<AnimatedMatteVertex>>& b) { return a.first < b.first; });
				if (!keys.empty()) {
					if (cur_frame <= keys.front().first || keys.size() == 1) {
						verts = keys.front().second;
					} else if (cur_frame >= keys.back().first) {
						verts = keys.back().second;
					} else {
						for (size_t ki = 0; ki + 1 < keys.size(); ++ki) {
							if (cur_frame >= keys[ki].first && cur_frame <= keys[ki + 1].first) {
								const Real span = keys[ki + 1].first - keys[ki].first;
								const Real t = span > 1e-6 ? (cur_frame - keys[ki].first) / span : Real(0.0);
								const auto& va = keys[ki].second;
								const auto& vb = keys[ki + 1].second;
								const size_t nv = std::min(va.size(), vb.size());
								verts.resize(nv);
								for (size_t vi = 0; vi < nv; ++vi) {
									verts[vi].x = va[vi].x + (vb[vi].x - va[vi].x) * t;
									verts[vi].y = va[vi].y + (vb[vi].y - va[vi].y) * t;
									verts[vi].feather = va[vi].feather + (vb[vi].feather - va[vi].feather) * t;
								}
								break;
							}
						}
					}
				}
			}
			if (verts.empty())
				verts = parse_verts(values.str("matte_contour"));
			if (verts.size() < 3) {
				verts.clear();
				verts.push_back({ -1.0, -1.0, 0.0 });
				verts.push_back({  1.0, -1.0, 0.0 });
				verts.push_back({  1.0,  1.0, 0.0 });
				verts.push_back({ -1.0,  1.0, 0.0 });
			}

			TaskNodeAnimatedMatte::Handle am(new TaskNodeAnimatedMatte());
			am->vertices = verts;
			am->feather_inner = values.real("feather_inner", 0.0);
			am->feather_outer = values.real("feather_outer", 0.15);
			am->opacity = values.real("opacity", 1.0);
			am->inverted = values.inverted();
			Color mcol = Color::white();
			values.color(root_canvas, mcol);
			am->color = mcol;

			// If an upstream drawing is wired into port 0, apply the animated matte directly to it;
			// otherwise emit the feathered matte itself (usable as a Matte wire source!).
			const auto in_links = graph.incoming_links(node_id, "image");
			std::vector<CompositeItem> img_items;
			for (const auto& l : in_links)
				if (l.to_port == 0) {
					auto sub = eval_image(l.from, filter);
					img_items.insert(img_items.end(), sub.begin(), sub.end());
				}
			CompositeItem item;
			if (!img_items.empty()) {
				rendering::Task::Handle flat_src = flatten_items(img_items);
				item.task = blend_pair(flat_src, am, Color::BLEND_ALPHA, 1.0);
				item.z_depth = img_items.front().z_depth;
			} else {
				item.task = am;
				item.z_depth = 0.0;
			}
			item.stable_order = next_order++;
			result.push_back(item);
		} else if (node->type == "effect" && (node->effect_type == "motion_blur_legacy" || node->effect_type == "motion_blur")) {
			const bool prev_bypass = bypass_sprite_cache;
			bypass_sprite_cache = true;
			const bool is_legacy = (node->effect_type == "motion_blur_legacy");
			const Real fps = (root_canvas && root_canvas->rend_desc().get_frame_rate() > 0.0)
				? Real(root_canvas->rend_desc().get_frame_rate()) : Real(24.0);
			const Time now = layers_canvas ? layers_canvas->get_time() : Time(0.0);
			const Real span_frames = std::max(Real(0.0), is_legacy
				? values.real("trail_frames", 3.0)
				: values.real("duration", 1.0));
			const int samples = std::max(1, std::min(32, values.integer("samples", 5)));
			const float falloff = static_cast<float>(std::max(Real(0.0), std::min(Real(1.0), values.real("falloff", 0.5))));
			const bool mirror = is_legacy && values.flag("mirror_edges", false);
			const bool preroll = is_legacy ? true : values.flag("preroll", true);

			TaskNodeMotionTrail::Handle trail(new TaskNodeMotionTrail());
			trail->mirror_edges = mirror;
			Real z = 0.0;
			bool has_z = false;

			const auto in_links = graph.incoming_links(node_id, "image");
			for (int si = 0; si < samples; ++si) {
				const Real u = (samples > 1) ? (Real(si) / Real(samples - 1)) : Real(0.0);
				// u = 0 is current frame (newest); u = 1 is oldest frame in trail
				const Real offset_frames = preroll ? (-u * span_frames) : ((0.5 - u) * span_frames);
				const Time st = now + Time(offset_frames / fps);
				std::vector<CompositeItem> sub_items;
				at_time(*node, st, [&](GraphEvalContext& other) {
					for (const auto& l : in_links)
						if (l.to_port == 0) {
							auto sub = other.eval_image(l.from, filter);
							sub_items.insert(sub_items.end(), sub.begin(), sub.end());
						}
				});
				if (!sub_items.empty()) {
					if (!has_z) { z = sub_items.front().z_depth; has_z = true; }
					if (rendering::Task::Handle stask = flatten_items(sub_items)) {
						const int idx = static_cast<int>(trail->weights.size());
						trail->sub_task(idx) = stask;
						const float w = std::pow(1.0f - falloff * 0.85f, static_cast<float>(u) * 3.0f);
						trail->weights.push_back(std::max(0.05f, w));
					}
				}
			}
			if (!trail->weights.empty()) {
				CompositeItem item;
				item.task = (trail->weights.size() == 1 && !mirror) ? trail->sub_task(0) : rendering::Task::Handle(trail);
				item.z_depth = z;
				item.stable_order = next_order++;
				result.push_back(item);
			}
			bypass_sprite_cache = prev_bypass;
		} else if (node->type == "effect" && node->effect_type == "cross_dissolve") {
			const bool prev_bypass = bypass_sprite_cache;
			bypass_sprite_cache = true;
			const auto in_links = graph.incoming_links(node_id, "image");
			std::vector<CompositeItem> items_a, items_b;
			for (const auto& l : in_links) {
				if (l.to_port == 1) {
					auto sub = eval_image(l.from, filter);
					items_b.insert(items_b.end(), sub.begin(), sub.end());
				} else {
					auto sub = eval_image(l.from, filter);
					items_a.insert(items_a.end(), sub.begin(), sub.end());
				}
			}
			rendering::Task::Handle ta = flatten_items(items_a);
			rendering::Task::Handle tb = flatten_items(items_b);
			if (ta || tb) {
				TaskNodeCrossDissolve::Handle xd(new TaskNodeCrossDissolve());
				xd->mix = static_cast<float>(values.real("mix", 0.5));
				xd->fade_mode = values.integer("fade_mode", 0);
				Color dip = Color::black();
				values.color(root_canvas, dip);
				xd->dip_color = dip;
				xd->sub_task(0) = ta;
				xd->sub_task(1) = tb;
				CompositeItem item;
				item.task = xd;
				item.z_depth = !items_a.empty() ? items_a.front().z_depth : (!items_b.empty() ? items_b.front().z_depth : 0.0);
				item.stable_order = next_order++;
				result.push_back(item);
			}
			bypass_sprite_cache = prev_bypass;
		} else if (node->type == "effect" && node->effect_type == "visibility") {
			// Harmony Visibility: separate OpenGL preview & final Soft Render visibility switches.
			const bool show_ogl = values.flag("display_in_ogl", true);
			const bool show_render = values.flag("softrender", node->opacity > Real(1e-6));
			const bool visible = context_params.render_excluded_contexts ? show_ogl : show_render;
			if (visible) {
				for (const auto& l : graph.incoming_links(node_id, "image"))
					if (l.to_port == 0)
						for (const CompositeItem& item : eval_image(l.from, filter))
							result.push_back(item);
			}
		} else if (node->type == "effect" && node->effect_type == "colour_selector") {
			// Harmony Colour Selector: only the parts painted with the chosen palette colours.
			std::set<String> names;
			const String list = values.str("colours");
			for (size_t start = 0; start <= list.size();) {
				const size_t end = std::min(list.find(';', start), list.size());
				if (end > start)
					names.insert(list.substr(start, end - start));
				start = end + 1;
			}
			const bool inv = values.inverted();
			if (!names.empty() || inv) {
				const auto prev_filter = colour_filter;
				const bool prev_inv = colour_filter_inverted;
				const String prev_key = colour_filter_key;
				colour_filter = names;
				colour_filter_inverted = inv;
				colour_filter_key = "|" + String(inv ? "!" : "") + list;
				if (names.empty())  // inverted with nothing chosen: keep everything
					colour_filter_key.clear(), colour_filter.clear(), colour_filter_inverted = false;
				for (const auto& l : graph.incoming_links(node_id, "image"))
					if (l.to_port == 0)
						for (const CompositeItem& item : eval_image(l.from, filter))
							result.push_back(item);
				colour_filter = prev_filter;
				colour_filter_inverted = prev_inv;
				colour_filter_key = prev_key;
			}
		} else if (node->type == "effect" && node->effect_type == "port_filter") {
			// Port Filter: keep (or exclude when Inverted) upstream items whose drawing name matches pattern.
			String pat = values.str("filter_pattern");
			for (size_t k = 0; k < pat.size(); ++k)
				pat[k] = static_cast<char>(std::tolower(static_cast<unsigned char>(pat[k])));
			const bool inv = values.inverted();
			for (const auto& l : graph.incoming_links(node_id, "image")) {
				if (l.to_port != 0)
					continue;
				for (const CompositeItem& item : eval_image(l.from, filter)) {
					if (pat.empty()) {
						if (!inv)
							result.push_back(item);
						continue;
					}
					String dname = item.drawing ? item.drawing->get_description() : String();
					for (size_t k = 0; k < dname.size(); ++k)
						dname[k] = static_cast<char>(std::tolower(static_cast<unsigned char>(dname[k])));
					const bool matched = (dname.find(pat) != String::npos);
					if (matched != inv)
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
			const bool prev_bypass = bypass_sprite_cache;
			bypass_sprite_cache = true;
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
				if (!matte_task)
					matte_task = resolve_matte_layer_task(node_id, values);
				if (flat) {
					const bool custom_matte = (node->effect_type == "drop_shadow" || node->effect_type == "shadow"
					                        || node->effect_type == "tone" || node->effect_type == "highlight"
					                        || node->effect_type == "blending");
					rendering::Task::Handle orig_flat = (!custom_matte && matte_task) ? clone_task(flat) : rendering::Task::Handle();
					int out_blend = HBLEND_NORMAL;
					Real out_amount = 1.0;

					if (node->effect_type == "blur" || node->effect_type == "blur_gaussian" || node->effect_type == "matte_blur") {
						const Real rx = std::max(Real(0.0), values.real("radius", node->effect_type == "matte_blur" ? 0.12 : 0.05));
						const Real raw_ry = values.real("radius_y", -1.0);
						const Real ry = raw_ry >= Real(0.0) ? raw_ry : rx;
						if (rx > Real(1e-5) || ry > Real(1e-5)) {
							rendering::TaskBlur::Handle blur(new rendering::TaskBlur());
							blur->blur.size = Vector(rx, ry);
							blur->blur.type = rendering::Blur::GAUSSIAN;
							blur->sub_task() = flat;
							flat = blur;
						}
					} else if (node->effect_type == "blur_box") {
						const Real rx = std::max(Real(0.0), values.real("radius", 0.08));
						const Real raw_ry = values.real("radius_y", -1.0);
						const Real ry = raw_ry >= Real(0.0) ? raw_ry : rx;
						if (rx > Real(1e-5) || ry > Real(1e-5)) {
							rendering::TaskBlur::Handle blur(new rendering::TaskBlur());
							blur->blur.size = Vector(rx, ry);
							blur->blur.type = rendering::Blur::BOX;
							blur->sub_task() = flat;
							flat = blur;
						}
					} else if (node->effect_type == "blur_directional") {
						const Real radius = std::max(Real(0.0), values.real("radius", 0.15));
						const int preset = values.integer("blur_direction", 0);
						Real angle = values.real("blur_angle", 0.0);
						if (preset == 1) angle = 0.0;
						else if (preset == 2) angle = 90.0;
						else if (preset == 3) angle = 45.0;
						else if (preset == 4) angle = -45.0;
						if (radius > Real(1e-5)) {
							TaskNodeDirectionalBlur::Handle db(new TaskNodeDirectionalBlur());
							db->radius = radius;
							db->angle_deg = angle;
							db->falloff = values.real("falloff", 0.5);
							db->sub_task(0) = flat;
							flat = db;
						}
					} else if (node->effect_type == "turbulence") {
						const Real amt = values.real("amount", 0.12);
						if (std::fabs(amt) > Real(1e-5)) {
							const Real fps = (root_canvas && root_canvas->rend_desc().get_frame_rate() > 0.0)
								? Real(root_canvas->rend_desc().get_frame_rate()) : Real(24.0);
							const int frame_idx = layers_canvas ? static_cast<int>(std::floor(layers_canvas->get_time() * fps + 0.5)) : 0;
							const bool rpf = values.flag("random_per_frame", false);
							TaskNodeTurbulence::Handle tb(new TaskNodeTurbulence());
							tb->noise_type = values.integer("noise_type", LULLABY_NOISE_PERLIN);
							tb->amount = amt;
							tb->frequency = values.real("frequency", 2.0);
							tb->offset = Vector(values.real("offset_x", 0.0), values.real("offset_y", 0.0));
							tb->seed = values.integer("seed", 1) + (rpf ? frame_idx * 997 : 0);
							tb->evolution = values.real("evolution", 0.0);
							tb->complexity = values.integer("complexity", 3);
							tb->gain = values.real("gain", 0.5);
							tb->sub_scaling = values.real("sub_scaling", 2.0);
							tb->sub_task(0) = flat;
							flat = tb;
						}
					} else if (node->effect_type == "bloom") {
						const Real radius = std::max(Real(0.0), values.real("radius", 0.25));
						const Real intensity = std::max(Real(0.0), values.real("intensity", 0.85));
						const bool glow_only = values.flag("glow_only", false);
						const bool grey_out = values.flag("greyscale_output", false);

						TaskNodeBloomExtract::Handle ext(new TaskNodeBloomExtract());
						ext->threshold = static_cast<float>(values.real("threshold", 0.6));
						ext->gamma = static_cast<float>(values.real("gamma_rgb", 1.0));
						ext->greyscale_output = grey_out;
						ext->sub_task() = clone_task(flat);

						rendering::Task::Handle halo = ext;
						if (radius > Real(1e-5)) {
							rendering::TaskBlur::Handle blur(new rendering::TaskBlur());
							blur->blur.size = Vector(radius, radius);
							blur->blur.type = rendering::Blur::FASTGAUSSIAN;
							blur->sub_task() = halo;
							halo = blur;
						}
						if (grey_out || glow_only) {
							flat = (std::fabs(intensity - Real(1.0)) < 1e-6)
								? halo
								: blend_pair(rendering::Task::Handle(), halo, Color::BLEND_COMPOSITE, intensity);
						} else if (intensity > Real(1e-5)) {
							flat = blend_pair(flat, halo, Color::BLEND_ADD, intensity);
						}
					} else if (node->effect_type == "colour_scale" || node->effect_type == "color_scale") {
						TaskNodeColourScale::Handle cs(new TaskNodeColourScale());
						cs->scale_r = static_cast<float>(values.real("scale_r", 1.0));
						cs->scale_g = static_cast<float>(values.real("scale_g", 1.0));
						cs->scale_b = static_cast<float>(values.real("scale_b", 1.0));
						cs->scale_a = static_cast<float>(values.real("scale_a", 1.0));
						cs->offset_r = static_cast<float>(values.real("offset_r", 0.0));
						cs->offset_g = static_cast<float>(values.real("offset_g", 0.0));
						cs->offset_b = static_cast<float>(values.real("offset_b", 0.0));
						cs->offset_a = static_cast<float>(values.real("offset_a", 0.0));
						cs->sub_task() = flat;
						flat = cs;
					} else if (node->effect_type == "contrast" || node->effect_type == "brightness_contrast") {
						TaskNodeBrightnessContrast::Handle bc(new TaskNodeBrightnessContrast());
						bc->brightness = (node->effect_type == "brightness_contrast") ? static_cast<float>(values.real("brightness", 0.0)) : 0.0f;
						bc->contrast = static_cast<float>(values.real("contrast", 0.0));
						bc->mid_point = static_cast<float>(values.real("mid_point", 0.5));
						bc->sub_task() = flat;
						flat = bc;
					} else if (node->effect_type == "gamma") {
						TaskNodeGamma::Handle gm(new TaskNodeGamma());
						gm->gamma_rgb = static_cast<float>(values.real("gamma_rgb", 1.0));
						gm->gamma_r = static_cast<float>(values.real("gamma_r", 1.0));
						gm->gamma_g = static_cast<float>(values.real("gamma_g", 1.0));
						gm->gamma_b = static_cast<float>(values.real("gamma_b", 1.0));
						gm->gamma_a = static_cast<float>(values.real("gamma_a", 1.0));
						gm->sub_task() = flat;
						flat = gm;
					} else if (node->effect_type == "greyscale" || node->effect_type == "grayscale") {
						TaskNodeGreyscale::Handle gs(new TaskNodeGreyscale());
						gs->amount = static_cast<float>(values.real("amount", 1.0));
						gs->sub_task() = flat;
						flat = gs;
					} else if (node->effect_type == "hue_saturation") {
						TaskNodeHueSaturation::Handle hs(new TaskNodeHueSaturation());
						hs->hue_deg = static_cast<float>(values.real("hue", 0.0));
						hs->saturation = static_cast<float>(values.real("saturation", 0.0));
						hs->lightness = static_cast<float>(values.real("lightness", 0.0));
						hs->colorize = values.flag("colorize", false);
						hs->sub_task() = flat;
						flat = hs;
					} else if (node->effect_type == "colour_curves" || node->effect_type == "color_curves"
					        || node->effect_type == "colour_levels" || node->effect_type == "color_levels") {
						TaskNodeColourCurves::Handle cc(new TaskNodeColourCurves());
						cc->in_black = static_cast<float>(values.real("in_black", 0.0));
						cc->in_white = static_cast<float>(values.real("in_white", 1.0));
						cc->midtone = static_cast<float>(values.real("mid_point", 0.5));
						cc->out_black = static_cast<float>(values.real("out_black", 0.0));
						cc->out_white = static_cast<float>(values.real("out_white", 1.0));
						cc->gamma_r = static_cast<float>(values.real("gamma_r", 1.0));
						cc->gamma_g = static_cast<float>(values.real("gamma_g", 1.0));
						cc->gamma_b = static_cast<float>(values.real("gamma_b", 1.0));
						cc->sub_task() = flat;
						flat = cc;
					} else if (node->effect_type == "grain") {
						const Real fps = (root_canvas && root_canvas->rend_desc().get_frame_rate() > 0.0)
							? Real(root_canvas->rend_desc().get_frame_rate()) : Real(24.0);
						const int frame_idx = layers_canvas ? static_cast<int>(std::floor(layers_canvas->get_time() * fps + 0.5)) : 0;
						TaskNodeGrain::Handle gr(new TaskNodeGrain());
						gr->noise_amount = static_cast<float>(values.real("amount", 0.15));
						gr->smooth = static_cast<float>(values.real("smooth", 0.0));
						gr->seed = values.integer("seed", 1);
						gr->frame_salt = values.flag("random_per_frame", false) ? frame_idx : 0;
						gr->sub_task() = flat;
						flat = gr;
					} else if (node->effect_type == "light_shading") {
						TaskNodeLightShading::Handle ls(new TaskNodeLightShading());
						ls->light_pos = Point(values.real("offset_x", 1.5), values.real("offset_y", 1.5));
						ls->elevation = values.real("elevation", 0.5);
						ls->radius = std::max(Real(0.01), values.real("radius", 0.15));
						ls->intensity = values.real("intensity", 0.75);
						ls->opacity = values.real("opacity", 1.0);
						Color lcol(1.0f, 0.96f, 0.88f, 1.0f);
						values.color(root_canvas, lcol);
						ls->light_color = lcol;
						ls->sub_task(0) = flat;
						flat = ls;
					} else if (node->effect_type == "matte_resize") {
						const Real radius = values.real("radius", 0.05);
						if (std::fabs(radius) > Real(1e-5)) {
							TaskNodeMatteResize::Handle mr(new TaskNodeMatteResize());
							mr->radius = radius;
							mr->sub_task(0) = flat;
							flat = mr;
						}
					} else if (node->effect_type == "radial_zoom_blur" || node->effect_type == "blur_radial_zoom") {
						const Real strength = std::max(Real(0.0), values.real("radius", 0.25));
						if (strength > Real(1e-5)) {
							TaskNodeRadialZoomBlur::Handle rzb(new TaskNodeRadialZoomBlur());
							rzb->strength = strength;
							rzb->focal_point = Point(values.real("offset_x", 0.0), values.real("offset_y", 0.0));
							rzb->sub_task() = flat;
							flat = rzb;
						}
					} else if (node->effect_type == "blending") {
						out_blend = values.integer("blend_mode", HBLEND_MULTIPLY);
						out_amount = std::max(Real(0.0), std::min(Real(1.0),
							values.layer ? values.real("opacity", 1.0) : node->opacity));
						if (matte_task) {
							const Color::BlendMethod cm = values.inverted() ? Color::BLEND_ALPHA_OVER : Color::BLEND_ALPHA;
							flat = blend_pair(flat, matte_task, cm, 1.0);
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
						const bool use_source = values.flag("use_source_color", false);
						const bool multiplicative = values.flag("multiplicative", false);
						Color sh_col(0.0f, 0.0f, 0.0f, 1.0f);
						values.color(root_canvas, sh_col);

						rendering::Task::Handle shadow_src = matte_task ? matte_task : clone_task(flat);
						rendering::Task::Handle shadow_task;
						if (use_source) {
							shadow_task = (sh_opacity < Real(1.0) - Real(1e-5))
								? blend_pair(rendering::Task::Handle(), shadow_src, Color::BLEND_COMPOSITE, sh_opacity)
								: shadow_src;
						} else {
							TaskNodeColorizeAlpha::Handle col(new TaskNodeColorizeAlpha());
							col->tint = sh_col;
							col->alpha_scale = static_cast<float>(sh_opacity);
							col->sub_task() = shadow_src;
							shadow_task = col;
						}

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
						if (shadow_only) {
							flat = shadow_task;
							if (multiplicative)
								out_blend = HBLEND_MULTIPLY;
						} else if (multiplicative) {
							flat = blend_harmony(flat, shadow_task, HBLEND_MULTIPLY, 1.0);
						} else {
							flat = blend_pair(shadow_task, flat, Color::BLEND_COMPOSITE, 1.0);
						}
					} else if (node->effect_type == "tone" || node->effect_type == "highlight") {
						const bool is_hl = (node->effect_type == "highlight");
						const Real radius = std::max(Real(0.0), values.real("radius", 0.05));
						const int blur_type = values.integer("blur_type", 0); // 0=Radial, 1=Directional
						const Real blur_angle = values.real("blur_angle", 0.0);
						const Real falloff = values.real("falloff", 0.5);
						const bool use_matte_col = values.flag("use_matte_color", false);
						const Real eff_opacity = std::max(Real(0.0), std::min(Real(1.0),
							values.real("opacity", node->opacity < 0.999 ? node->opacity : (is_hl ? Real(0.55) : Real(0.45)))));
						const bool multiplicative = !is_hl && values.flag("multiplicative", false);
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
							if (blur_type == 1) {
								TaskNodeDirectionalBlur::Handle db(new TaskNodeDirectionalBlur());
								db->radius = radius;
								db->angle_deg = blur_angle;
								db->falloff = falloff;
								db->sub_task(0) = m;
								m = db;
							} else {
								rendering::TaskBlur::Handle blur(new rendering::TaskBlur());
								blur->blur.size = Vector(radius, radius);
								blur->blur.type = rendering::Blur::FASTGAUSSIAN;
								blur->sub_task() = m;
								m = blur;
							}
						}

						// Build silhouette of `flat` in `eff_col`, clip by matte (or tint with matte RGB when Use Matte Colour is enabled)
						TaskNodeColorizeAlpha::Handle sil(new TaskNodeColorizeAlpha());
						sil->tint = eff_col;
						sil->alpha_scale = 1.0f;
						sil->sub_task() = clone_task(flat);

						rendering::Task::Handle masked;
						if (use_matte_col) {
							TaskNodeMatteTint::Handle mt(new TaskNodeMatteTint());
							mt->inverted = invert_matte;
							mt->sub_task(0) = sil;
							mt->sub_task(1) = m;
							masked = mt;
						} else {
							const Color::BlendMethod clip_mode = invert_matte
								? Color::BLEND_ALPHA_OVER
								: Color::BLEND_ALPHA;
							masked = blend_pair(sil, m, clip_mode, 1.0);
						}
						if (multiplicative) {
							flat = blend_harmony(flat, masked, HBLEND_MULTIPLY, eff_opacity);
						} else {
							const Color::BlendMethod comp_mode = is_hl
								? Color::BLEND_SCREEN
								: Color::BLEND_COMPOSITE;
							flat = blend_pair(flat, masked, comp_mode, eff_opacity);
						}
					} else if (node->effect_type == "colour_override" || node->effect_type == "color_override"
					        || node->effect_type == "colour_fade" || node->effect_type == "color_fade") {
						const bool is_fade = (node->effect_type == "colour_fade" || node->effect_type == "color_fade");
						const float tol = static_cast<float>(std::max(Real(0.001), values.real("tolerance", 0.08)));
						const int ov_mode = values.integer("override_mode", LULLABY_COV_RGBA);
						const float fade_val = is_fade ? static_cast<float>(values.real("fade", 1.0)) : 1.0f;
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

						if (!rules.empty() || ov_mode == LULLABY_COV_RENDER_SELECTED) {
							TaskNodeColourOverride::Handle cov(new TaskNodeColourOverride());
							cov->rules = rules;
							cov->override_mode = ov_mode;
							cov->fade = fade_val;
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
					if (!custom_matte && matte_task && orig_flat) {
						// Universal Matte port on all effects (Blur, Radial Zoom Blur, Glow, Transparency, Colour-Override, etc.)
						TaskNodeMatteMix::Handle mix(new TaskNodeMatteMix());
						mix->inverted = values.inverted();
						mix->sub_task(0) = orig_flat;
						mix->sub_task(1) = flat;
						mix->sub_task(2) = matte_task;
						flat = mix;
					}
					if (flat) {
						CompositeItem item;
						item.task = flat;
						item.z_depth = z;
						item.amount = out_amount;
						item.harmony_blend = out_blend;
						item.stable_order = next_order++;
						if (img_items.size() == 1)
							item.drawing = img_items.front().drawing;
						keep_parts(item, img_items);
						result.push_back(item);
					}
				}
			}
			bypass_sprite_cache = prev_bypass;
		} else if (node->type == "display" || node->type == "write" || node->type == "multi_layer_write") {
			const auto in_links = graph.incoming_links(node_id, "image");
			for (const auto& l : in_links) {
				auto sub = eval_image(l.from, filter);
				for (auto& item : sub) {
					item.port_path.insert(item.port_path.begin(), l.to_port);
					result.push_back(item);
				}
			}
		} else if (node->type == "scale_output") {
			const auto in_links = graph.incoming_links(node_id, "image");
			std::vector<CompositeItem> collected;
			for (const auto& l : in_links) {
				auto sub = eval_image(l.from, filter);
				collected.insert(collected.end(), sub.begin(), sub.end());
			}
			const int preset = values.integer("resolution_name", 0);
			int tw = values.integer("custom_width", 1920);
			int th = values.integer("custom_height", 1080);
			if (preset == 1) { tw = 1920; th = 1080; }
			else if (preset == 2) { tw = 1280; th = 720; }
			else if (preset == 3) { tw = 3840; th = 2160; }
			else if (preset == 4) { tw = 2048; th = 1080; }
			else if (preset == 5) { tw = 720;  th = 480; }
			else if (preset == 6) { tw = 720;  th = 576; }
			else if (preset == 7) { tw = 1080; th = 1080; }
			const int sw = (root_canvas && root_canvas->rend_desc().get_w() > 0) ? root_canvas->rend_desc().get_w() : 1920;
			const int sh = (root_canvas && root_canvas->rend_desc().get_h() > 0) ? root_canvas->rend_desc().get_h() : 1080;
			Real sx = (preset == 0) ? Real(1.0) : (Real(std::max(1, tw)) / Real(sw));
			Real sy = (preset == 0) ? Real(1.0) : (Real(std::max(1, th)) / Real(sh));
			if (values.flag("keep_aspect", true) && preset != 0) {
				const Real uni = std::min(sx, sy);
				sx = sy = uni;
			}
			for (size_t i = 0; i < collected.size(); ++i) {
				if (collected[i].task && (std::fabs(sx - Real(1.0)) > Real(1e-4) || std::fabs(sy - Real(1.0)) > Real(1e-4))) {
					rendering::TaskTransformationAffine::Handle sf(new rendering::TaskTransformationAffine());
					sf->transformation->matrix = Matrix().set_scale(sx, sy);
					sf->interpolation = Color::INTERPOLATION_LINEAR;
					sf->sub_task() = collected[i].task;
					collected[i].task = sf;
				}
				result.push_back(collected[i]);
			}
		}

		image_visiting.erase(cache_key);
		image_cache[cache_key] = clone_items(result);
		if (!comp_cache_key.empty())
			store_composite_cache(comp_cache_key, result);
		if (profile_enabled) {
			const auto us = std::chrono::duration_cast<std::chrono::microseconds>(
				std::chrono::steady_clock::now() - prof_t0).count();
			node_timings_us[node_id] += us;
			if (node_cache_hits.find(node_id) == node_cache_hits.end())
				node_cache_hits[node_id] = false;
		}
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
	param_graph_xml(ValueBase(String())),
	param_active_display(ValueBase(String())),
	param_preview_resolution(ValueBase(int(1))),
	param_composite_cache(ValueBase(true)),
	param_preview_mode(ValueBase(false)),
	param_progressive_preview(ValueBase(false)),
	param_profile_enabled(ValueBase(false))
{
	SET_INTERPOLATION_DEFAULTS();
	SET_STATIC_DEFAULTS();
}

void
Layer_LullabyNodeGraph::clear_composite_preview_cache()
{
	GraphEvalContext::clear_composite_cache_storage();
}

Layer_LullabyNodeGraph::~Layer_LullabyNodeGraph()
{
	if (get_sub_canvas())
		GraphEvalContext::erase_composite_cache_for_canvas(get_sub_canvas().get());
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
	if (param == "active_display" && value.same_type_as(String())) {
		param_active_display = value;
		return true;
	}
	if (param == "preview_resolution" && value.same_type_as(int())) {
		const int v = value.get(int());
		param_preview_resolution = ValueBase(std::max(1, std::min(32, v)));
		return true;
	}
	if (param == "composite_cache" && value.same_type_as(bool())) {
		param_composite_cache = value;
		return true;
	}
	if (param == "preview_mode" && value.same_type_as(bool())) {
		param_preview_mode = value;
		return true;
	}
	if (param == "progressive_preview" && value.same_type_as(bool())) {
		param_progressive_preview = value;
		return true;
	}
	if (param == "profile_enabled" && value.same_type_as(bool())) {
		param_profile_enabled = value;
		return true;
	}
	if (param == "flush_composite_cache") {
		clear_composite_preview_cache();
		return true;
	}
	return Layer_PasteCanvas::set_param(param, value);
}

ValueBase
Layer_LullabyNodeGraph::get_param(const String& param) const
{
	EXPORT_VALUE(param_graph_xml);
	EXPORT_VALUE(param_active_display);
	EXPORT_VALUE(param_preview_resolution);
	EXPORT_VALUE(param_composite_cache);
	EXPORT_VALUE(param_preview_mode);
	EXPORT_VALUE(param_progressive_preview);
	EXPORT_VALUE(param_profile_enabled);
	if (param == "last_perf_report")
		return ValueBase(last_perf_report_);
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
		.set_description(_("Compositing and transform node graph definition"))
		.set_static(true)
	);
	ret.push_back(ParamDesc("active_display")
		.set_local_name(_("Active Display"))
		.set_description(_("Active Display or Write node ID ('__ALL__' shows all displays)"))
		.set_static(true)
	);
	ret.push_back(ParamDesc("preview_resolution")
		.set_local_name(_("Preview Resolution"))
		.set_hint("enum")
		.add_enum_value(1,  "1:1",  "1:1")
		.add_enum_value(2,  "1:2",  "1:2")
		.add_enum_value(4,  "1:4",  "1:4")
		.add_enum_value(8,  "1:8",  "1:8")
		.add_enum_value(16, "1:16", "1:16")
		.add_enum_value(32, "1:32", "1:32")
		.set_static(true)
	);
	ret.push_back(ParamDesc("composite_cache")
		.set_local_name(_("Composite Preview Cache"))
		.set_static(true)
	);
	ret.push_back(ParamDesc("preview_mode")
		.set_local_name(_("Preview Mode"))
		.set_static(true)
	);
	ret.push_back(ParamDesc("progressive_preview")
		.set_local_name(_("Progressive Render Preview"))
		.set_static(true)
	);
	ret.push_back(ParamDesc("profile_enabled")
		.set_local_name(_("Performance Report Profiling"))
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
		Point pick_pt = Matrix(matrix).invert().get_transformed(point);
		// Apply active Camera transform to stage hit-check
		for (size_t ci = 0; ci < graph.nodes.size(); ++ci) {
			const LullabyGraphNode& cn = graph.nodes[ci];
			if (cn.type == "camera" && cn.enabled) {
				const TransformResult cam_tr = eval.eval_transform(cn.id);
				if (!cam_tr.matrix.is_identity())
					pick_pt = cam_tr.matrix.get_transformed(pick_pt);
				break;
			}
		}
		layer = GraphEvalContext::find_drawing_at(
			eval.eval_image(output_id, ART_DEFAULT), pick_pt, params );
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

	const String active_disp = param_active_display.get(String());
	const String output_id = active_disp.empty() ? find_output(graph) : active_disp;
	if (output_id.empty())
		return context.build_rendering_task();

	ContextParams sub_params(context.get_params());
	apply_z_range_to_params(sub_params);

	Canvas::ConstHandle root_c;
	if (get_canvas())
		root_c = Canvas::Handle(get_canvas()->get_root());
	GraphEvalContext eval(graph, sub_params, get_sub_canvas(), root_c);
	eval.composite_cache_enabled = param_composite_cache.get(bool());
	eval.preview_mode = param_preview_mode.get(bool());
	eval.preview_resolution = std::max(1, param_preview_resolution.get(int()));
	eval.profile_enabled = param_profile_enabled.get(bool());
	eval.graph_hash = std::hash<std::string>()(cached_graph_xml_);

	std::vector<CompositeItem> items;
	if (output_id == "__ALL__") {
		for (size_t i = 0; i < graph.nodes.size(); ++i) {
			if (graph.nodes[i].type == "display" && graph.nodes[i].enabled) {
				auto sub = eval.eval_image(graph.nodes[i].id, ART_DEFAULT);
				items.insert(items.end(), sub.begin(), sub.end());
			}
		}
	} else if (output_id.find('#') != String::npos) {
		const size_t hash = output_id.find('#');
		const String nid = output_id.substr(0, hash);
		const int want_port = std::atoi(output_id.substr(hash + 1).c_str());
		const auto in_links = graph.incoming_links(nid, "image");
		for (size_t i = 0; i < in_links.size(); ++i) {
			if (in_links[i].to_port == want_port) {
				auto sub = eval.eval_image(in_links[i].from, ART_DEFAULT);
				items.insert(items.end(), sub.begin(), sub.end());
			}
		}
	} else {
		items = eval.eval_image(output_id, ART_DEFAULT);
	}
	if (eval.profile_enabled)
		last_perf_report_ = eval.format_perf_report();
	rendering::Task::Handle sub_task = GraphEvalContext::flatten_items(items);

	if (sub_task) {
		// Apply active Camera node transform (Camera Peg / Camera Quake / Camera Shake)
		for (size_t ci = 0; ci < graph.nodes.size(); ++ci) {
			const LullabyGraphNode& cn = graph.nodes[ci];
			if (cn.type == "camera" && cn.enabled) {
				const TransformResult cam_tr = eval.eval_transform(cn.id);
				if (!cam_tr.matrix.is_identity() && cam_tr.matrix.is_invertible()) {
					rendering::TaskTransformationAffine::Handle cxf(new rendering::TaskTransformationAffine());
					cxf->transformation->matrix = Matrix(cam_tr.matrix).invert();
					cxf->interpolation = Color::INTERPOLATION_LINEAR;
					cxf->sub_task() = sub_task;
					sub_task = cxf;
				}
				break;
			}
		}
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
