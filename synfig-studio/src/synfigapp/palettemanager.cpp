/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/palettemanager.cpp
**	\brief Harmony-parity Colour & Palette Management, Persistent Colour IDs,
**	       Cloned Palette Overrides (Day -> Night), Colour Fade, Optimization,
**	       Tint Mode, and Scene Colour Space Management (T8.5).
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

#include <synfigapp/palettemanager.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>

#ifdef _WIN32
#	include <direct.h>
#else
#	include <sys/stat.h>
#endif

#include <synfig/general.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/localization.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_const.h>

#include <synfigapp/action.h>
#include <synfigapp/action_system.h>
#include <synfigapp/instance.h>
#include <synfigapp/lineshapes.h>

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

static void ensure_dir(const String& dir)
{
	if (dir.empty()) return;
#ifdef _WIN32
	_mkdir(dir.c_str());
#else
	mkdir(dir.c_str(), 0755);
#endif
}

static double clamp01(double v)
{
	return std::max(0.0, std::min(1.0, v));
}

static double srgb_to_linear_ch(double c)
{
	c = std::max(0.0, c);
	return (c <= 0.04045) ? (c / 12.92) : std::pow((c + 0.055) / 1.055, 2.4);
}

static double linear_to_srgb_ch(double c)
{
	c = std::max(0.0, c);
	return (c <= 0.0031308) ? (c * 12.92) : (1.055 * std::pow(c, 1.0 / 2.4) - 0.055);
}

static void mat3_mul(const double M[9], double r, double g, double b, double& or_, double& og, double& ob)
{
	or_ = M[0] * r + M[1] * g + M[2] * b;
	og  = M[3] * r + M[4] * g + M[5] * b;
	ob  = M[6] * r + M[7] * g + M[8] * b;
}

static bool colors_close(const Color& a, const Color& b, double tol)
{
	return std::fabs(a.get_r() - b.get_r()) <= tol
	    && std::fabs(a.get_g() - b.get_g()) <= tol
	    && std::fabs(a.get_b() - b.get_b()) <= tol
	    && std::fabs(a.get_a() - b.get_a()) <= tol;
}

static void collect_all_layers(const Canvas::Handle& canvas, std::vector<Layer::Handle>& out)
{
	if (!canvas) return;
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		const Layer::Handle& l = *it;
		if (!l) continue;
		out.push_back(l);
		if (Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(l)) {
			if (pc->get_sub_canvas())
				collect_all_layers(pc->get_sub_canvas(), out);
		}
	}
}

static ValueNode::Handle safe_find_value_node(const Canvas::Handle& canvas, const String& export_id)
{
	if (!canvas || export_id.empty())
		return ValueNode::Handle();
	try {
		return canvas->find_value_node(export_id, false);
	} catch (...) {
		return ValueNode::Handle();
	}
}

static bool set_exported_color_at_time(
	const Canvas::Handle& canvas,
	const String& export_id,
	const Color& c,
	const Time& t)
{
	if (!canvas)
		return false;
	ValueNode::Handle vn = safe_find_value_node(canvas, export_id);
	if (!vn)
		return false;

	if (ValueNode_Animated::Handle anim = ValueNode_Animated::Handle::cast_dynamic(vn)) {
		bool updated = false;
		ValueNode_Animated::WaypointList& wps = anim->editable_waypoint_list();
		for (ValueNode_Animated::WaypointList::iterator it = wps.begin(); it != wps.end(); ++it) {
			if (std::fabs(double(it->get_time()) - double(t)) < 1e-4) {
				it->set_value(ValueBase(c));
				updated = true;
				break;
			}
		}
		if (!updated)
			anim->new_waypoint(t, ValueBase(c));
		anim->changed();
		return true;
	}
	if (ValueNode_Const::Handle cnst = ValueNode_Const::Handle::cast_dynamic(vn)) {
		cnst->set_value(ValueBase(c));
		cnst->changed();
		return true;
	}
	return false;
}

static ValueNode::Handle ensure_exported_color_vn(
	const Canvas::Handle& canvas,
	const String& export_id,
	const Color& initial_color)
{
	if (!canvas)
		return ValueNode::Handle();
	ValueNode::Handle existing = safe_find_value_node(canvas, export_id);
	if (existing)
		return existing;
	ValueNode_Animated::Handle anim = ValueNode_Animated::create(ValueBase(initial_color), Time(0));
	if (!anim)
		return ValueNode::Handle();
	canvas->add_value_node(anim, export_id);
	return anim;
}

static String to_lower_str(const String& s)
{
	String out(s);
	for (size_t i = 0; i < out.size(); ++i)
		out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[i])));
	return out;
}

static std::vector<String> split_pipe(const String& line)
{
	std::vector<String> out;
	size_t start = 0;
	while (start <= line.size()) {
		size_t pos = line.find('|', start);
		if (pos == String::npos) {
			out.push_back(line.substr(start));
			break;
		}
		out.push_back(line.substr(start, pos - start));
		start = pos + 1;
	}
	return out;
}

static double parse_d(const String& s, double def)
{
	std::istringstream iss(s);
	iss.imbue(std::locale::classic());
	double v = def;
	iss >> v;
	return iss.fail() ? def : v;
}

static int parse_i(const String& s, int def)
{
	std::istringstream iss(s);
	iss.imbue(std::locale::classic());
	int v = def;
	iss >> v;
	return iss.fail() ? def : v;
}

} // anonymous namespace

/* === ColourSpaceManager ================================================== */

ColourSpaceManager&
ColourSpaceManager::instance()
{
	static ColourSpaceManager* inst = new ColourSpaceManager();
	return *inst;
}

String
ColourSpaceManager::space_name(WorkingColorSpace cs)
{
	switch (cs) {
	case COLOR_SPACE_SRGB:          return "sRGB";
	case COLOR_SPACE_LINEAR_REC709: return "Linear Rec.709";
	case COLOR_SPACE_REC2020:       return "Rec.2020";
	case COLOR_SPACE_ACESCG:        return "ACEScg";
	case COLOR_SPACE_DISPLAY_P3:    return "Display P3";
	default:                        return "sRGB";
	}
}

WorkingColorSpace
ColourSpaceManager::space_from_name(const String& name)
{
	const String low = to_lower_str(name);
	if (low.find("aces") != String::npos) return COLOR_SPACE_ACESCG;
	if (low.find("2020") != String::npos) return COLOR_SPACE_REC2020;
	if (low.find("p3")   != String::npos) return COLOR_SPACE_DISPLAY_P3;
	if (low.find("709")  != String::npos || low.find("linear") != String::npos) return COLOR_SPACE_LINEAR_REC709;
	return COLOR_SPACE_SRGB;
}

Color
ColourSpaceManager::srgb_to_space(const Color& c, WorkingColorSpace target)
{
	if (target == COLOR_SPACE_SRGB)
		return c;
	const double lr = srgb_to_linear_ch(c.get_r());
	const double lg = srgb_to_linear_ch(c.get_g());
	const double lb = srgb_to_linear_ch(c.get_b());
	double r = lr, g = lg, b = lb;

	if (target == COLOR_SPACE_ACESCG) {
		// Linear sRGB (Rec.709) -> ACEScg (AP1) D65->D60 approximate matrix
		static const double k709ToACEScg[9] = {
			0.613097, 0.339523, 0.047379,
			0.070194, 0.916354, 0.013452,
			0.020616, 0.109570, 0.869815
		};
		mat3_mul(k709ToACEScg, lr, lg, lb, r, g, b);
	} else if (target == COLOR_SPACE_REC2020) {
		static const double k709To2020[9] = {
			0.627404, 0.329283, 0.043313,
			0.069097, 0.919540, 0.011362,
			0.016391, 0.088013, 0.895595
		};
		mat3_mul(k709To2020, lr, lg, lb, r, g, b);
	} else if (target == COLOR_SPACE_DISPLAY_P3) {
		static const double k709ToP3[9] = {
			0.822462, 0.177538, 0.000000,
			0.033194, 0.966806, 0.000000,
			0.017083, 0.072397, 0.910520
		};
		mat3_mul(k709ToP3, lr, lg, lb, r, g, b);
	}
	return Color(static_cast<float>(r), static_cast<float>(g), static_cast<float>(b), c.get_a());
}

Color
ColourSpaceManager::space_to_srgb(const Color& c, WorkingColorSpace src)
{
	if (src == COLOR_SPACE_SRGB)
		return c;
	double lr = c.get_r(), lg = c.get_g(), lb = c.get_b();
	if (src == COLOR_SPACE_ACESCG) {
		static const double kACEScgTo709[9] = {
			 1.705051, -0.621792, -0.083259,
			-0.130256,  1.140805, -0.010548,
			-0.024003, -0.128969,  1.152972
		};
		mat3_mul(kACEScgTo709, c.get_r(), c.get_g(), c.get_b(), lr, lg, lb);
	} else if (src == COLOR_SPACE_REC2020) {
		static const double k2020To709[9] = {
			 1.660491, -0.587641, -0.072850,
			-0.124550,  1.132900, -0.008349,
			-0.018151, -0.100579,  1.118730
		};
		mat3_mul(k2020To709, c.get_r(), c.get_g(), c.get_b(), lr, lg, lb);
	} else if (src == COLOR_SPACE_DISPLAY_P3) {
		static const double kP3To709[9] = {
			 1.224940, -0.224940,  0.000000,
			-0.042057,  1.042057,  0.000000,
			-0.019638, -0.078636,  1.098274
		};
		mat3_mul(kP3To709, c.get_r(), c.get_g(), c.get_b(), lr, lg, lb);
	}
	return Color(
		static_cast<float>(clamp01(linear_to_srgb_ch(lr))),
		static_cast<float>(clamp01(linear_to_srgb_ch(lg))),
		static_cast<float>(clamp01(linear_to_srgb_ch(lb))),
		c.get_a() );
}

void
ColourSpaceManager::apply_to_canvas(const Canvas::Handle& canvas, WorkingColorSpace cs, SceneBitDepth bd)
{
	instance().set_working_space(cs);
	instance().set_bit_depth(bd);
	if (!canvas)
		return;
	canvas->set_meta_data("lullaby:color_space", space_name(cs));
	std::ostringstream oss;
	oss << static_cast<int>(bd);
	canvas->set_meta_data("lullaby:bit_depth", oss.str());
}

void
ColourSpaceManager::read_from_canvas(const Canvas::Handle& canvas, WorkingColorSpace& out_cs, SceneBitDepth& out_bd)
{
	out_cs = instance().get_working_space();
	out_bd = instance().get_bit_depth();
	if (!canvas)
		return;
	const String cs_str = canvas->get_meta_data("lullaby:color_space");
	if (!cs_str.empty())
		out_cs = space_from_name(cs_str);
	const String bd_str = canvas->get_meta_data("lullaby:bit_depth");
	if (!bd_str.empty()) {
		const int b = parse_i(bd_str, 16);
		if (b == 8 || b == 16 || b == 32)
			out_bd = static_cast<SceneBitDepth>(b);
	}
}

/* === PaletteManager ====================================================== */

PaletteManager&
PaletteManager::instance()
{
	static PaletteManager* inst = new PaletteManager();
	return *inst;
}

String
PaletteManager::export_id_for_color_id(const String& color_id)
{
	return String("lullaby_cid_") + color_id;
}

PaletteManager::PaletteManager():
	has_clipboard_(false),
	display_mode_(SWATCH_DISPLAY_SWATCH),
	filter_mode_(PALETTE_FILTER_ALL),
	master_lock_enabled_(false),
	next_uid_(1)
{
	reset_defaults();
}

String
PaletteManager::generate_uid(const char* prefix)
{
	std::ostringstream oss;
	oss << prefix << "_" << (next_uid_++);
	return oss.str();
}

void
PaletteManager::reset_defaults()
{
	palettes_.clear();
	storage_library_.clear();
	has_clipboard_ = false;
	display_mode_ = SWATCH_DISPLAY_SWATCH;
	filter_mode_ = PALETTE_FILTER_ALL;
	master_lock_enabled_ = false;

	String def_id = create_palette("Default Scene Palette", PALETTE_COLOUR, PALETTE_LOC_SCENE);
	add_swatch(def_id, "Line Ink",   Color(0.08f, 0.08f, 0.10f, 1.0f));
	add_swatch(def_id, "Skin Base",  Color(0.96f, 0.78f, 0.65f, 1.0f));
	add_swatch(def_id, "Shirt Main", Color(0.22f, 0.52f, 0.88f, 1.0f));
	add_swatch(def_id, "Shadow",     Color(0.18f, 0.22f, 0.36f, 0.70f));
	active_palette_id_ = def_id;
}

std::vector<HarmonyPalette>
PaletteManager::list_palettes(PaletteFilterMode filter) const
{
	std::vector<HarmonyPalette> out;
	for (size_t i = 0; i < palettes_.size(); ++i) {
		if (filter == PALETTE_FILTER_COLOUR && palettes_[i].kind != PALETTE_COLOUR)
			continue;
		if (filter == PALETTE_FILTER_PENCIL_TEXTURE && palettes_[i].kind != PALETTE_PENCIL_TEXTURE)
			continue;
		out.push_back(palettes_[i]);
	}
	return out;
}

std::vector<HarmonyPalette>
PaletteManager::list_element_palettes(const String& element_id) const
{
	std::vector<HarmonyPalette> out;
	for (size_t i = 0; i < palettes_.size(); ++i) {
		if (palettes_[i].location == PALETTE_LOC_ELEMENT && palettes_[i].element_id == element_id)
			out.push_back(palettes_[i]);
	}
	return out;
}

const HarmonyPalette*
PaletteManager::find_palette(const String& palette_id) const
{
	for (size_t i = 0; i < palettes_.size(); ++i) {
		if (palettes_[i].palette_id == palette_id)
			return &palettes_[i];
	}
	return nullptr;
}

HarmonyPalette*
PaletteManager::find_palette_mut(const String& palette_id)
{
	for (size_t i = 0; i < palettes_.size(); ++i) {
		if (palettes_[i].palette_id == palette_id)
			return &palettes_[i];
	}
	return nullptr;
}

void
PaletteManager::set_active_palette_id(const String& id)
{
	if (find_palette(id))
		active_palette_id_ = id;
}

String
PaletteManager::create_palette(const String& name, PaletteKind kind, PaletteLocation loc, const String& element_id)
{
	HarmonyPalette p;
	p.palette_id = generate_uid("pal");
	p.name = name.empty() ? p.palette_id : name;
	p.kind = kind;
	p.location = loc;
	p.element_id = element_id;
	palettes_.push_back(p);
	active_palette_id_ = p.palette_id;
	return p.palette_id;
}

String
PaletteManager::clone_palette(const String& source_id, const String& new_name)
{
	const HarmonyPalette* src = find_palette(source_id);
	if (!src)
		return String();
	HarmonyPalette copy = *src;
	copy.palette_id = generate_uid("pal");
	copy.name = new_name.empty() ? (src->name + " Clone") : new_name;
	copy.clone_of_id = src->palette_id;
	copy.file_path.clear();
	copy.is_external_link = false;
	// Preserves ALL swatch.color_id values identically!
	palettes_.push_back(copy);
	return copy.palette_id;
}

String
PaletteManager::duplicate_palette(const String& source_id, const String& new_name)
{
	const HarmonyPalette* src = find_palette(source_id);
	if (!src)
		return String();
	HarmonyPalette copy = *src;
	copy.palette_id = generate_uid("pal");
	copy.name = new_name.empty() ? (src->name + " Copy") : new_name;
	copy.clone_of_id.clear();
	copy.file_path.clear();
	copy.is_external_link = false;
	// Brand-new independent color_ids!
	for (size_t i = 0; i < copy.swatches.size(); ++i)
		copy.swatches[i].color_id = generate_uid("cid");
	palettes_.push_back(copy);
	return copy.palette_id;
}

bool
PaletteManager::rename_palette(const String& palette_id, const String& new_name)
{
	if (new_name.empty())
		return false;
	HarmonyPalette* p = find_palette_mut(palette_id);
	if (!p)
		return false;
	p->name = new_name;
	return true;
}

bool
PaletteManager::remove_palette(const String& palette_id, bool delete_on_disk)
{
	for (size_t i = 0; i < palettes_.size(); ++i) {
		if (palettes_[i].palette_id == palette_id) {
			if (delete_on_disk && !palettes_[i].file_path.empty())
				std::remove(palettes_[i].file_path.c_str());
			palettes_.erase(palettes_.begin() + static_cast<ptrdiff_t>(i));
			if (active_palette_id_ == palette_id)
				active_palette_id_ = palettes_.empty() ? String() : palettes_.front().palette_id;
			return true;
		}
	}
	return false;
}

bool
PaletteManager::move_palette_order(const String& palette_id, int delta)
{
	if (delta == 0) return false;
	for (size_t i = 0; i < palettes_.size(); ++i) {
		if (palettes_[i].palette_id == palette_id) {
			const int target = static_cast<int>(i) + delta;
			if (target < 0 || target >= static_cast<int>(palettes_.size()))
				return false;
			std::swap(palettes_[i], palettes_[static_cast<size_t>(target)]);
			return true;
		}
	}
	return false;
}

bool
PaletteManager::set_master_palette(const String& palette_id, bool is_master)
{
	HarmonyPalette* p = find_palette_mut(palette_id);
	if (!p) return false;
	p->is_master_palette = is_master;
	return true;
}

String
PaletteManager::create_palette_from_selection(const std::vector<Layer::Handle>& selected_layers, const String& name)
{
	String pid = create_palette(name.empty() ? String("Selection Palette") : name, PALETTE_COLOUR, PALETTE_LOC_SCENE);
	int idx = 1;
	for (size_t i = 0; i < selected_layers.size(); ++i) {
		if (!selected_layers[i]) continue;
		ValueBase cv = selected_layers[i]->get_param("color");
		if (cv.get_type() != type_color) continue;
		Color c = cv.get(Color());
		// Deduplicate exact matches inside the new palette
		bool exists = false;
		const HarmonyPalette* p = find_palette(pid);
		for (size_t s = 0; p && s < p->swatches.size(); ++s) {
			if (colors_close(p->swatches[s].color, c, 0.005)) {
				exists = true;
				break;
			}
		}
		if (!exists) {
			String sname = selected_layers[i]->get_description();
			if (sname.empty()) {
				std::ostringstream oss;
				oss << "Color " << (idx++);
				sname = oss.str();
			}
			add_swatch(pid, sname, c);
		}
	}
	return pid;
}

String
PaletteManager::add_swatch(
	const String& palette_id,
	const String& name,
	const Color& color,
	SwatchType type,
	const Gradient& grad,
	const String& texture_path,
	const String& explicit_color_id)
{
	HarmonyPalette* p = find_palette_mut(palette_id);
	if (!p) return String();
	HarmonySwatch sw;
	sw.color_id = explicit_color_id.empty() ? generate_uid("cid") : explicit_color_id;
	sw.name = name.empty() ? sw.color_id : name;
	sw.type = type;
	sw.color = color;
	sw.gradient = grad;
	sw.texture_path = texture_path;
	p->swatches.push_back(sw);
	return sw.color_id;
}

bool
PaletteManager::update_swatch_color(const String& palette_id, const String& color_id, const Color& color)
{
	HarmonyPalette* p = find_palette_mut(palette_id);
	if (!p) return false;
	for (size_t i = 0; i < p->swatches.size(); ++i) {
		if (p->swatches[i].color_id == color_id) {
			if (p->swatches[i].protected_swatch)
				return false;
			p->swatches[i].color = color;
			return true;
		}
	}
	return false;
}

bool
PaletteManager::update_swatch_gradient(const String& palette_id, const String& color_id, const Gradient& grad, bool radial)
{
	HarmonyPalette* p = find_palette_mut(palette_id);
	if (!p) return false;
	for (size_t i = 0; i < p->swatches.size(); ++i) {
		if (p->swatches[i].color_id == color_id) {
			if (p->swatches[i].protected_swatch)
				return false;
			p->swatches[i].type = radial ? SWATCH_RADIAL_GRADIENT : SWATCH_LINEAR_GRADIENT;
			p->swatches[i].gradient = grad;
			return true;
		}
	}
	return false;
}

bool
PaletteManager::update_swatch_texture(const String& palette_id, const String& color_id, const String& tex_path)
{
	HarmonyPalette* p = find_palette_mut(palette_id);
	if (!p) return false;
	for (size_t i = 0; i < p->swatches.size(); ++i) {
		if (p->swatches[i].color_id == color_id) {
			if (p->swatches[i].protected_swatch)
				return false;
			p->swatches[i].type = SWATCH_TEXTURE;
			p->swatches[i].texture_path = tex_path;
			return true;
		}
	}
	return false;
}

bool
PaletteManager::rename_swatch(const String& palette_id, const String& color_id, const String& new_name)
{
	HarmonyPalette* p = find_palette_mut(palette_id);
	if (!p || new_name.empty()) return false;
	for (size_t i = 0; i < p->swatches.size(); ++i) {
		if (p->swatches[i].color_id == color_id) {
			p->swatches[i].name = new_name;
			return true;
		}
	}
	return false;
}

bool
PaletteManager::set_swatch_protected(const String& palette_id, const String& color_id, bool prot)
{
	HarmonyPalette* p = find_palette_mut(palette_id);
	if (!p) return false;
	for (size_t i = 0; i < p->swatches.size(); ++i) {
		if (p->swatches[i].color_id == color_id) {
			p->swatches[i].protected_swatch = prot;
			return true;
		}
	}
	return false;
}

int
PaletteManager::count_color_id_references(const Canvas::Handle& canvas, const String& color_id) const
{
	if (!canvas || color_id.empty()) return 0;
	const String exp_id = export_id_for_color_id(color_id);
	std::vector<Layer::Handle> layers;
	collect_all_layers(canvas, layers);
	int refs = 0;
	for (size_t i = 0; i < layers.size(); ++i) {
		const Layer::DynamicParamList& dyn = layers[i]->dynamic_param_list();
		Layer::DynamicParamList::const_iterator it = dyn.find("color");
		if (it != dyn.end() && it->second && it->second->get_id() == exp_id)
			++refs;
	}
	return refs;
}

bool
PaletteManager::delete_swatch(const String& palette_id, const String& color_id, const Canvas::Handle& canvas, int* out_orphans)
{
	HarmonyPalette* p = find_palette_mut(palette_id);
	if (!p) return false;
	for (size_t i = 0; i < p->swatches.size(); ++i) {
		if (p->swatches[i].color_id == color_id) {
			if (p->swatches[i].protected_swatch)
				return false;
			const int orphans = count_color_id_references(canvas, color_id);
			if (out_orphans)
				*out_orphans = orphans;
			p->swatches.erase(p->swatches.begin() + static_cast<ptrdiff_t>(i));
			return true;
		}
	}
	return false;
}

bool
PaletteManager::recover_orphan_color_id(const String& palette_id, const String& color_id, const String& name, const Color& fallback)
{
	if (color_id.empty()) return false;
	return !add_swatch(palette_id, name.empty() ? String("Recovered") : name, fallback, SWATCH_SOLID, Gradient(), String(), color_id).empty();
}

bool
PaletteManager::copy_swatch(const String& palette_id, const String& color_id, bool cut)
{
	HarmonyPalette* p = find_palette_mut(palette_id);
	if (!p) return false;
	for (size_t i = 0; i < p->swatches.size(); ++i) {
		if (p->swatches[i].color_id == color_id) {
			clipboard_swatch_ = p->swatches[i];
			has_clipboard_ = true;
			if (cut && !p->swatches[i].protected_swatch)
				p->swatches.erase(p->swatches.begin() + static_cast<ptrdiff_t>(i));
			return true;
		}
	}
	return false;
}

String
PaletteManager::copy_color_id(const String& palette_id, const String& color_id) const
{
	const HarmonyPalette* p = find_palette(palette_id);
	if (!p) return String();
	for (size_t i = 0; i < p->swatches.size(); ++i) {
		if (p->swatches[i].color_id == color_id)
			return p->swatches[i].color_id;
	}
	return String();
}

String
PaletteManager::paste_swatch_as_new(const String& target_palette_id)
{
	if (!has_clipboard_) return String();
	return add_swatch(
		target_palette_id,
		clipboard_swatch_.name,
		clipboard_swatch_.color,
		clipboard_swatch_.type,
		clipboard_swatch_.gradient,
		clipboard_swatch_.texture_path,
		String());
}

String
PaletteManager::paste_swatch_as_clone(const String& target_palette_id)
{
	if (!has_clipboard_) return String();
	return add_swatch(
		target_palette_id,
		clipboard_swatch_.name,
		clipboard_swatch_.color,
		clipboard_swatch_.type,
		clipboard_swatch_.gradient,
		clipboard_swatch_.texture_path,
		clipboard_swatch_.color_id);
}

bool
PaletteManager::paste_swatch_values(const String& target_palette_id, const String& target_color_id)
{
	if (!has_clipboard_) return false;
	HarmonyPalette* p = find_palette_mut(target_palette_id);
	if (!p) return false;
	for (size_t i = 0; i < p->swatches.size(); ++i) {
		if (p->swatches[i].color_id == target_color_id) {
			if (p->swatches[i].protected_swatch)
				return false;
			p->swatches[i].color = clipboard_swatch_.color;
			p->swatches[i].type = clipboard_swatch_.type;
			p->swatches[i].gradient = clipboard_swatch_.gradient;
			p->swatches[i].texture_path = clipboard_swatch_.texture_path;
			return true;
		}
	}
	return false;
}

void
PaletteManager::add_to_storage_library(const HarmonySwatch& swatch)
{
	storage_library_.push_back(swatch);
}

Color
PaletteManager::tint_color(const Color& base, const Color& tint, TintBlendMode mode, double amount)
{
	const double a = clamp01(amount);
	if (mode == TINT_OFFSET) {
		return Color(
			static_cast<float>(clamp01(base.get_r() + (tint.get_r() - 0.5) * 2.0 * a)),
			static_cast<float>(clamp01(base.get_g() + (tint.get_g() - 0.5) * 2.0 * a)),
			static_cast<float>(clamp01(base.get_b() + (tint.get_b() - 0.5) * 2.0 * a)),
			base.get_a() );
	}
	// TINT_BLEND
	return Color(
		static_cast<float>(base.get_r() * (1.0 - a) + tint.get_r() * a),
		static_cast<float>(base.get_g() * (1.0 - a) + tint.get_g() * a),
		static_cast<float>(base.get_b() * (1.0 - a) + tint.get_b() * a),
		base.get_a() );
}

bool
PaletteManager::tint_palette(const String& palette_id, const Color& tint, TintBlendMode mode, double amount)
{
	HarmonyPalette* p = find_palette_mut(palette_id);
	if (!p) return false;
	for (size_t i = 0; i < p->swatches.size(); ++i) {
		if (!p->swatches[i].protected_swatch)
			p->swatches[i].color = tint_color(p->swatches[i].color, tint, mode, amount);
	}
	return true;
}

bool
PaletteManager::save_palette_file(const String& palette_id, const String& path)
{
	HarmonyPalette* p = find_palette_mut(palette_id);
	if (!p || path.empty()) return false;
	std::ofstream out(path.c_str(), std::ios::trunc);
	if (!out.is_open()) return false;
	out.imbue(std::locale::classic());
	out << "LULLABY_PALETTE_V1\n";
	out << "META|" << p->palette_id << "|" << p->name << "|"
	    << static_cast<int>(p->kind) << "|" << static_cast<int>(p->location) << "|"
	    << p->element_id << "|" << (p->is_master_palette ? 1 : 0) << "|"
	    << p->clone_of_id << "\n";
	for (size_t i = 0; i < p->swatches.size(); ++i) {
		const HarmonySwatch& sw = p->swatches[i];
		out << "SWATCH|" << sw.color_id << "|" << sw.name << "|"
		    << static_cast<int>(sw.type) << "|"
		    << std::fixed << std::setprecision(6)
		    << sw.color.get_r() << "|" << sw.color.get_g() << "|"
		    << sw.color.get_b() << "|" << sw.color.get_a() << "|"
		    << sw.texture_path << "|" << (sw.protected_swatch ? 1 : 0) << "\n";
	}
	p->file_path = path;
	return out.good();
}

String
PaletteManager::import_or_link_palette_file(const String& path, bool external_link, PaletteLocation loc)
{
	std::ifstream in(path.c_str());
	if (!in.is_open())
		return String();
	in.imbue(std::locale::classic());

	String first_line;
	if (!std::getline(in, first_line))
		return String();
	if (!first_line.empty() && first_line[first_line.size() - 1] == '\r')
		first_line.erase(first_line.size() - 1);

	HarmonyPalette p;
	p.palette_id = generate_uid("pal");
	p.location = loc;
	p.file_path = path;
	p.is_external_link = external_link;
	size_t sl = path.find_last_of("/\\");
	p.name = (sl == String::npos) ? path : path.substr(sl + 1);

	if (first_line == "LULLABY_PALETTE_V1") {
		String line;
		while (std::getline(in, line)) {
			if (!line.empty() && line[line.size() - 1] == '\r')
				line.erase(line.size() - 1);
			std::vector<String> f = split_pipe(line);
			if (f.empty()) continue;
			if (f[0] == "META" && f.size() >= 8) {
				p.name = f[2];
				p.kind = static_cast<PaletteKind>(parse_i(f[3], 0));
				p.element_id = f[5];
				p.is_master_palette = (parse_i(f[6], 0) != 0);
				p.clone_of_id = f[7];
			} else if (f[0] == "SWATCH" && f.size() >= 10) {
				HarmonySwatch sw;
				sw.color_id = f[1].empty() ? generate_uid("cid") : f[1];
				sw.name = f[2];
				sw.type = static_cast<SwatchType>(parse_i(f[3], 0));
				sw.color = Color(
					static_cast<float>(parse_d(f[4], 0.0)),
					static_cast<float>(parse_d(f[5], 0.0)),
					static_cast<float>(parse_d(f[6], 0.0)),
					static_cast<float>(parse_d(f[7], 1.0)));
				sw.texture_path = f[8];
				sw.protected_swatch = (parse_i(f[9], 0) != 0);
				p.swatches.push_back(sw);
			}
		}
	} else if (first_line.find("ToonBoomAnimationInc") != String::npos || to_lower_str(path).find(".plt") != String::npos) {
		// Harmony .plt format: Solid <name> <hex_id> <R> <G> <B> <A>
		String line;
		while (std::getline(in, line)) {
			std::istringstream iss(line);
			iss.imbue(std::locale::classic());
			String kind_tok;
			iss >> kind_tok;
			if (kind_tok == "Solid") {
				String sname, hex_id;
				int r = 0, g = 0, b = 0, a = 255;
				if (iss >> sname >> hex_id >> r >> g >> b >> a) {
					HarmonySwatch sw;
					sw.color_id = hex_id.empty() ? generate_uid("cid") : hex_id;
					sw.name = sname;
					sw.type = SWATCH_SOLID;
					sw.color = Color(r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f);
					p.swatches.push_back(sw);
				}
			}
		}
	} else if (first_line.find("GIMP Palette") != String::npos || to_lower_str(path).find(".gpl") != String::npos) {
		String line;
		while (std::getline(in, line)) {
			if (line.empty() || line[0] == '#') continue;
			if (line.compare(0, 5, "Name:") == 0) {
				p.name = line.substr(5);
				while (!p.name.empty() && std::isspace(static_cast<unsigned char>(p.name[0])))
					p.name.erase(0, 1);
				continue;
			}
			std::istringstream iss(line);
			iss.imbue(std::locale::classic());
			int r = 0, g = 0, b = 0;
			if (iss >> r >> g >> b) {
				String sname;
				std::getline(iss, sname);
				while (!sname.empty() && std::isspace(static_cast<unsigned char>(sname[0])))
					sname.erase(0, 1);
				HarmonySwatch sw;
				sw.color_id = generate_uid("cid");
				sw.name = sname.empty() ? sw.color_id : sname;
				sw.type = SWATCH_SOLID;
				sw.color = Color(r / 255.0f, g / 255.0f, b / 255.0f, 1.0f);
				p.swatches.push_back(sw);
			}
		}
	}

	palettes_.push_back(p);
	return p.palette_id;
}

bool
PaletteManager::backup_palettes_to_dir(const String& dir) const
{
	if (dir.empty()) return false;
	ensure_dir(dir);
	bool ok = true;
	for (size_t i = 0; i < palettes_.size(); ++i) {
		const String out_path = dir + "/" + palettes_[i].palette_id + ".lpal";
		// Save without mutating file_path on const object
		std::ofstream out(out_path.c_str(), std::ios::trunc);
		if (!out.is_open()) { ok = false; continue; }
		out.imbue(std::locale::classic());
		out << "LULLABY_PALETTE_V1\n";
		out << "META|" << palettes_[i].palette_id << "|" << palettes_[i].name << "|"
		    << static_cast<int>(palettes_[i].kind) << "|" << static_cast<int>(palettes_[i].location) << "|"
		    << palettes_[i].element_id << "|" << (palettes_[i].is_master_palette ? 1 : 0) << "|"
		    << palettes_[i].clone_of_id << "\n";
		for (size_t s = 0; s < palettes_[i].swatches.size(); ++s) {
			const HarmonySwatch& sw = palettes_[i].swatches[s];
			out << "SWATCH|" << sw.color_id << "|" << sw.name << "|"
			    << static_cast<int>(sw.type) << "|"
			    << std::fixed << std::setprecision(6)
			    << sw.color.get_r() << "|" << sw.color.get_g() << "|"
			    << sw.color.get_b() << "|" << sw.color.get_a() << "|"
			    << sw.texture_path << "|" << (sw.protected_swatch ? 1 : 0) << "\n";
		}
	}
	return ok;
}

int
PaletteManager::bind_canvas_to_palette(
	const etl::handle<CanvasInterface>& ci,
	const String& palette_id,
	double tolerance)
{
	const HarmonyPalette* p = find_palette(palette_id);
	if (!p || !ci || !ci->get_canvas())
		return 0;

	Canvas::Handle root = ci->get_canvas()->get_root();
	std::vector<Layer::Handle> layers;
	collect_all_layers(root, layers);

	std::unique_ptr<Action::PassiveGrouper> group;
	if (ci->get_instance())
		group.reset(new Action::PassiveGrouper(ci->get_instance().get(), _("Bind Palette Colour IDs")));

	int bound = 0;
	for (size_t li = 0; li < layers.size(); ++li) {
		const Layer::Handle& l = layers[li];
		if (!l) continue;
		ValueBase cv = l->get_param("color");
		if (cv.get_type() != type_color)
			continue;
		const Color lc = cv.get(Color());

		for (size_t s = 0; s < p->swatches.size(); ++s) {
			if (colors_close(lc, p->swatches[s].color, tolerance)) {
				const String exp_id = export_id_for_color_id(p->swatches[s].color_id);
				ValueNode::Handle vn = ensure_exported_color_vn(root, exp_id, p->swatches[s].color);
				if (vn) {
					l->connect_dynamic_param("color", vn);
					ci->signal_layer_param_changed()(l, "color");
					++bound;
				}
				break;
			}
		}
	}
	return bound;
}

int
PaletteManager::apply_palette_override(
	const etl::handle<CanvasInterface>& ci,
	const String& override_palette_id,
	const Time& t)
{
	const HarmonyPalette* p = find_palette(override_palette_id);
	if (!p || !ci || !ci->get_canvas())
		return 0;

	Canvas::Handle root = ci->get_canvas()->get_root();
	int updated = 0;
	for (size_t s = 0; s < p->swatches.size(); ++s) {
		const String exp_id = export_id_for_color_id(p->swatches[s].color_id);
		if (set_exported_color_at_time(root, exp_id, p->swatches[s].color, t))
			++updated;
	}
	return updated;
}

bool
PaletteManager::override_single_color(
	const etl::handle<CanvasInterface>& ci,
	const String& color_id,
	const Color& override_color,
	const Time& t)
{
	if (!ci || !ci->get_canvas() || color_id.empty())
		return false;
	return set_exported_color_at_time(ci->get_canvas()->get_root(), export_id_for_color_id(color_id), override_color, t);
}

int
PaletteManager::fade_to_palette(
	const etl::handle<CanvasInterface>& ci,
	const String& from_palette_id,
	const String& to_palette_id,
	double fade_amount,
	const Time& t)
{
	const HarmonyPalette* p_from = find_palette(from_palette_id);
	const HarmonyPalette* p_to = find_palette(to_palette_id);
	if (!p_from || !p_to || !ci || !ci->get_canvas())
		return 0;

	const double f = clamp01(fade_amount);
	std::map<String, Color> to_map;
	for (size_t i = 0; i < p_to->swatches.size(); ++i)
		to_map[p_to->swatches[i].color_id] = p_to->swatches[i].color;

	Canvas::Handle root = ci->get_canvas()->get_root();
	int faded = 0;
	for (size_t i = 0; i < p_from->swatches.size(); ++i) {
		const String& cid = p_from->swatches[i].color_id;
		std::map<String, Color>::const_iterator it = to_map.find(cid);
		if (it == to_map.end())
			continue;
		const Color& a = p_from->swatches[i].color;
		const Color& b = it->second;
		const Color blended(
			static_cast<float>(a.get_r() * (1.0 - f) + b.get_r() * f),
			static_cast<float>(a.get_g() * (1.0 - f) + b.get_g() * f),
			static_cast<float>(a.get_b() * (1.0 - f) + b.get_b() * f),
			static_cast<float>(a.get_a() * (1.0 - f) + b.get_a() * f) );
		if (set_exported_color_at_time(root, export_id_for_color_id(cid), blended, t))
			++faded;
	}
	return faded;
}

bool
PaletteManager::fade_individual_color(
	const etl::handle<CanvasInterface>& ci,
	const String& color_id,
	const Color& from_color,
	const Color& to_color,
	double fade_amount,
	const Time& t)
{
	const double f = clamp01(fade_amount);
	const Color blended(
		static_cast<float>(from_color.get_r() * (1.0 - f) + to_color.get_r() * f),
		static_cast<float>(from_color.get_g() * (1.0 - f) + to_color.get_g() * f),
		static_cast<float>(from_color.get_b() * (1.0 - f) + to_color.get_b() * f),
		static_cast<float>(from_color.get_a() * (1.0 - f) + to_color.get_a() * f) );
	return override_single_color(ci, color_id, blended, t);
}

bool
PaletteManager::apply_swatch_to_pencil_line(
	const etl::handle<CanvasInterface>& ci,
	const Layer::Handle& line_layer,
	const String& palette_id,
	const String& color_id)
{
	const HarmonyPalette* p = find_palette(palette_id);
	if (!p || !line_layer)
		return false;

	const HarmonySwatch* sw = nullptr;
	for (size_t i = 0; i < p->swatches.size(); ++i) {
		if (p->swatches[i].color_id == color_id) {
			sw = &p->swatches[i];
			break;
		}
	}
	if (!sw) return false;

	if (sw->type == SWATCH_TEXTURE && line_layer->get_name() == "lullaby_textured_outline") {
		line_layer->set_param("brush_preset", ValueBase(int(5)));
		line_layer->set_param("tip_filename", ValueBase(sw->texture_path));
		if (ci) ci->signal_layer_param_changed()(line_layer, "tip_filename");
		return true;
	}
	if ((sw->type == SWATCH_LINEAR_GRADIENT || sw->type == SWATCH_RADIAL_GRADIENT) && ci) {
		Layer::Handle gl = VectorEditTools::edit_shape_gradient(
			ci, line_layer, Point(-2.0, 0.0), Point(2.0, 0.0),
			sw->type == SWATCH_RADIAL_GRADIENT, sw->gradient);
		return bool(gl);
	}
	line_layer->set_param("color", ValueBase(sw->color));
	if (ci) ci->signal_layer_param_changed()(line_layer, "color");
	return true;
}

std::vector<String>
PaletteManager::find_unused_colors(const Canvas::Handle& canvas, const String& palette_id) const
{
	std::vector<String> unused;
	const HarmonyPalette* p = find_palette(palette_id);
	if (!p) return unused;
	for (size_t i = 0; i < p->swatches.size(); ++i) {
		if (count_color_id_references(canvas, p->swatches[i].color_id) == 0)
			unused.push_back(p->swatches[i].color_id);
	}
	return unused;
}

std::vector<std::pair<String, String> >
PaletteManager::find_duplicate_colors(const String& palette_id, double tol) const
{
	std::vector<std::pair<String, String> > dups;
	const HarmonyPalette* p = find_palette(palette_id);
	if (!p) return dups;
	for (size_t i = 0; i < p->swatches.size(); ++i) {
		for (size_t j = i + 1; j < p->swatches.size(); ++j) {
			if (p->swatches[i].type == SWATCH_SOLID && p->swatches[j].type == SWATCH_SOLID
			 && colors_close(p->swatches[i].color, p->swatches[j].color, tol)) {
				dups.push_back(std::make_pair(p->swatches[i].color_id, p->swatches[j].color_id));
			}
		}
	}
	return dups;
}

ColorOptimizeReport
PaletteManager::optimize_colors(
	const etl::handle<CanvasInterface>& ci,
	const String& palette_id,
	bool remove_unused,
	bool merge_duplicates)
{
	ColorOptimizeReport rep;
	HarmonyPalette* p = find_palette_mut(palette_id);
	if (!p) return rep;
	Canvas::Handle canvas = ci ? ci->get_canvas() : Canvas::Handle();

	if (merge_duplicates) {
		std::vector<std::pair<String, String> > dups = find_duplicate_colors(palette_id, 0.01);
		std::set<String> to_remove;
		for (size_t i = 0; i < dups.size(); ++i) {
			const String& keep_id = dups[i].first;
			const String& drop_id = dups[i].second;
			if (to_remove.count(keep_id) || to_remove.count(drop_id))
				continue;
			// Rewire layers from drop_id -> keep_id
			if (canvas) {
				Canvas::Handle root = canvas->get_root();
				ValueNode::Handle keep_vn = safe_find_value_node(root, export_id_for_color_id(keep_id));
				if (keep_vn) {
					std::vector<Layer::Handle> layers;
					collect_all_layers(root, layers);
					const String drop_exp = export_id_for_color_id(drop_id);
					for (size_t li = 0; li < layers.size(); ++li) {
						const Layer::DynamicParamList& dyn = layers[li]->dynamic_param_list();
						Layer::DynamicParamList::const_iterator it = dyn.find("color");
						if (it != dyn.end() && it->second && it->second->get_id() == drop_exp)
							layers[li]->connect_dynamic_param("color", keep_vn);
					}
				}
			}
			to_remove.insert(drop_id);
		}
		for (std::set<String>::const_iterator it = to_remove.begin(); it != to_remove.end(); ++it) {
			if (delete_swatch(palette_id, *it, canvas))
				++rep.duplicates_merged;
		}
	}

	if (remove_unused && canvas) {
		std::vector<String> unused = find_unused_colors(canvas, palette_id);
		for (size_t i = 0; i < unused.size(); ++i) {
			if (delete_swatch(palette_id, unused[i], canvas))
				++rep.unused_removed;
		}
	}

	return rep;
}

ColorOptimizeReport
PaletteManager::optimize_palettes(
	const etl::handle<CanvasInterface>& ci,
	bool remove_unused_palettes,
	bool merge_identical_palettes)
{
	ColorOptimizeReport rep;
	Canvas::Handle canvas = ci ? ci->get_canvas() : Canvas::Handle();

	if (merge_identical_palettes && palettes_.size() > 1) {
		// Merge palettes that share the same name and location into the first one
		for (size_t i = 0; i < palettes_.size(); ++i) {
			for (size_t j = i + 1; j < palettes_.size(); ) {
				if (palettes_[i].name == palettes_[j].name && palettes_[i].kind == palettes_[j].kind) {
					for (size_t s = 0; s < palettes_[j].swatches.size(); ++s)
						palettes_[i].swatches.push_back(palettes_[j].swatches[s]);
					palettes_.erase(palettes_.begin() + static_cast<ptrdiff_t>(j));
					++rep.palettes_merged;
				} else {
					++j;
				}
			}
		}
	}

	if (remove_unused_palettes && canvas) {
		for (size_t i = 0; i < palettes_.size(); ) {
			if (palettes_[i].is_master_palette || !palettes_[i].clone_of_id.empty()) {
				++i;
				continue;
			}
			int total_refs = 0;
			for (size_t s = 0; s < palettes_[i].swatches.size(); ++s)
				total_refs += count_color_id_references(canvas, palettes_[i].swatches[s].color_id);
			if (total_refs == 0 && palettes_.size() > 1) {
				palettes_.erase(palettes_.begin() + static_cast<ptrdiff_t>(i));
				++rep.palettes_removed;
			} else {
				++i;
			}
		}
	}
	return rep;
}
