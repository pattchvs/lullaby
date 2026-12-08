/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_raster/layer_lullaby_raster_anim.cpp
**	\brief Frame-by-frame raster animation layer (lullaby_raster_anim) for Cobra.
**
**	Stores one bitmap cel per drawing name inside the .sfg container under
**	`#images/<prefix><cel>.png`. Exposure is controlled by the animatable
**	`drawing` parameter (Constant waypoints = Harmony hold semantics), making
**	rendering 100% deterministic for render farms, automatically compatible
**	with T2.5 Onion Skin, and directly editable as a column in the T2.3 Xsheet.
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

#include "layer_lullaby_raster_anim.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <sstream>

#include <synfig/canvas.h>
#include <synfig/canvasfilenaming.h>
#include <synfig/filesystem.h>
#include <synfig/general.h>
#include <synfig/guid.h>
#include <synfig/importer.h>
#include <synfig/localization.h>
#include <synfig/paramdesc.h>
#include <synfig/rendering/software/surfacesw.h>
#include <synfig/surface.h>

#endif

using namespace synfig;

SYNFIG_LAYER_INIT(Layer_LullabyRasterAnim);
SYNFIG_LAYER_SET_NAME(Layer_LullabyRasterAnim, "lullaby_raster_anim");
SYNFIG_LAYER_SET_LOCAL_NAME(Layer_LullabyRasterAnim, N_("Raster Animation (Lullaby)"));
SYNFIG_LAYER_SET_CATEGORY(Layer_LullabyRasterAnim, N_("Other"));
SYNFIG_LAYER_SET_VERSION(Layer_LullabyRasterAnim, "0.1");

namespace {

static String make_default_cel_prefix()
{
	const String hex = GUID().get_string().substr(0, 8);
	return CanvasFileNaming::container_prefix + "ra_" + hex + "_";
}

} // anonymous namespace

Layer_LullabyRasterAnim::Layer_LullabyRasterAnim():
	param_drawing(ValueBase(String())),
	param_cel_prefix(ValueBase(make_default_cel_prefix())),
	param_cels(ValueBase(String()))
{
	SET_INTERPOLATION_DEFAULTS();
	SET_STATIC_DEFAULTS();
}

Layer_LullabyRasterAnim::~Layer_LullabyRasterAnim()
{
}

String
Layer_LullabyRasterAnim::sanitize_cel_name(const String& raw)
{
	String out;
	out.reserve(raw.size());
	for (size_t i = 0; i < raw.size(); ++i) {
		const unsigned char ch = static_cast<unsigned char>(raw[i]);
		if (std::isalnum(ch) || ch == '_' || ch == '-')
			out.push_back(static_cast<char>(ch));
	}
	return out;
}

std::set<String>
Layer_LullabyRasterAnim::parse_cel_manifest() const
{
	std::set<String> out;
	const String raw = param_cels.get(String());
	std::stringstream ss(raw);
	String item;
	while (std::getline(ss, item, ',')) {
		const String clean = sanitize_cel_name(item);
		if (!clean.empty())
			out.insert(clean);
	}
	return out;
}

void
Layer_LullabyRasterAnim::write_cel_manifest(const std::set<String>& names)
{
	String joined;
	for (std::set<String>::const_iterator it = names.begin(); it != names.end(); ++it) {
		if (!joined.empty())
			joined += ",";
		joined += *it;
	}
	param_cels.set(joined);
}

String
Layer_LullabyRasterAnim::cel_filename_for(const String& cel_name) const
{
	const String clean = sanitize_cel_name(cel_name);
	if (clean.empty())
		return String();
	String prefix = param_cel_prefix.get(String());
	if (prefix.empty())
		prefix = CanvasFileNaming::container_prefix + "ra_";
	return prefix + clean + ".png";
}

rendering::SurfaceResource::Handle
Layer_LullabyRasterAnim::load_cel_from_fs_locked(const String& cel_name) const
{
	if (cel_name.empty() || !get_canvas() || !get_canvas()->get_file_system())
		return rendering::SurfaceResource::Handle();

	const String short_name = cel_filename_for(cel_name);
	if (short_name.empty())
		return rendering::SurfaceResource::Handle();

	const String full_filename = CanvasFileNaming::make_full_filename(get_canvas()->get_file_name(), short_name);
	if (full_filename.empty())
		return rendering::SurfaceResource::Handle();

	FileSystem::Handle fs = get_canvas()->get_file_system();
	String open_path;
	if (fs->is_file(full_filename)) {
		open_path = full_filename;
	} else {
		const String local_filename = CanvasFileNaming::make_local_filename(get_canvas()->get_file_name(), full_filename);
		if (!local_filename.empty() && fs->is_file(local_filename))
			open_path = local_filename;
	}
	if (open_path.empty())
		return rendering::SurfaceResource::Handle();

	Importer::Handle imp = Importer::open(fs->get_identifier(open_path));
	if (!imp)
		return rendering::SurfaceResource::Handle();

	rendering::Surface::Handle surf = imp->get_frame(get_canvas()->rend_desc(), Time(0));
	if (!surf)
		return rendering::SurfaceResource::Handle();

	return new rendering::SurfaceResource(surf);
}

void
Layer_LullabyRasterAnim::activate_cel_locked(const String& cel_name)
{
	const String clean = sanitize_cel_name(cel_name);
	if (clean.empty() || cel_name == "-") {
		rendering_surface.reset();
		return;
	}

	std::map<String, rendering::SurfaceResource::Handle>::iterator it = cel_cache_.find(clean);
	if (it != cel_cache_.end()) {
		rendering_surface = it->second;
		return;
	}

	rendering::SurfaceResource::Handle loaded = load_cel_from_fs_locked(clean);
	if (loaded) {
		cel_cache_[clean] = loaded;
		rendering_surface = loaded;
	} else {
		rendering_surface.reset();
	}
}

void
Layer_LullabyRasterAnim::on_canvas_set()
{
	Layer_Bitmap::on_canvas_set();
	if (get_canvas()) {
		// Initialize tl/br to canvas dimensions if still at default (-0.5, 0.5)..(0.5, -0.5)
		const Point cur_tl = get_param("tl").get(Point());
		const Point cur_br = get_param("br").get(Point());
		if (approximate_equal(cur_tl[0], Real(-0.5)) && approximate_equal(cur_tl[1], Real(0.5))
		 && approximate_equal(cur_br[0], Real(0.5))  && approximate_equal(cur_br[1], Real(-0.5)))
		{
			set_param("tl", get_canvas()->rend_desc().get_tl());
			set_param("br", get_canvas()->rend_desc().get_br());
		}

		std::lock_guard<std::mutex> lock(cel_mutex_);
		activate_cel_locked(param_drawing.get(String()));
	}
}

bool
Layer_LullabyRasterAnim::set_param(const String& param, const ValueBase& value)
{
	if (param == "drawing" && value.same_type_as(String())) {
		const String next = value.get(String());
		param_drawing.set(next);
		std::lock_guard<std::mutex> lock(cel_mutex_);
		activate_cel_locked(next);
		return true;
	}

	if (param == "cel_prefix" && value.same_type_as(String())) {
		const String next = value.get(String());
		if (next != param_cel_prefix.get(String())) {
			param_cel_prefix.set(next);
			std::lock_guard<std::mutex> lock(cel_mutex_);
			// Clear clean cached entries so cels reload from the new prefix
			for (std::map<String, rendering::SurfaceResource::Handle>::iterator it = cel_cache_.begin();
			     it != cel_cache_.end(); )
			{
				if (!dirty_cels_.count(it->first))
					cel_cache_.erase(it++);
				else
					++it;
			}
			activate_cel_locked(param_drawing.get(String()));
		}
		return true;
	}

	IMPORT_VALUE(param_cels);
	return Layer_Bitmap::set_param(param, value);
}

ValueBase
Layer_LullabyRasterAnim::get_param(const String& param) const
{
	EXPORT_VALUE(param_drawing);
	EXPORT_VALUE(param_cel_prefix);
	EXPORT_VALUE(param_cels);

	EXPORT_NAME();
	EXPORT_VERSION();

	return Layer_Bitmap::get_param(param);
}

Layer::Vocab
Layer_LullabyRasterAnim::get_param_vocab() const
{
	Layer::Vocab ret(Layer_Bitmap::get_param_vocab());

	ret.push_back(ParamDesc("drawing")
		.set_local_name(_("Drawing"))
		.set_description(_("Active cel name exposed at the current frame (empty = blank cel)"))
	);
	ret.push_back(ParamDesc("cel_prefix")
		.set_local_name(_("Cel Prefix"))
		.set_description(_("Container path prefix for cel PNG bitmaps inside .sfg"))
	);
	ret.push_back(ParamDesc("cels")
		.set_local_name(_("Cels"))
		.set_description(_("Comma-separated manifest of cels stored in this raster animation layer"))
	);

	return ret;
}

bool
Layer_LullabyRasterAnim::is_surface_modified() const
{
	std::lock_guard<std::mutex> lock(cel_mutex_);
	return !dirty_cels_.empty() || Layer_Bitmap::is_surface_modified();
}

String
Layer_LullabyRasterAnim::get_active_cel_name() const
{
	return sanitize_cel_name(param_drawing.get(String()));
}

std::vector<String>
Layer_LullabyRasterAnim::list_cel_names() const
{
	std::lock_guard<std::mutex> lock(cel_mutex_);
	std::set<String> all = parse_cel_manifest();
	for (std::map<String, rendering::SurfaceResource::Handle>::const_iterator it = cel_cache_.begin();
	     it != cel_cache_.end(); ++it)
	{
		if (!it->first.empty())
			all.insert(it->first);
	}
	const String active = sanitize_cel_name(param_drawing.get(String()));
	if (!active.empty())
		all.insert(active);
	return std::vector<String>(all.begin(), all.end());
}

String
Layer_LullabyRasterAnim::allocate_next_cel_name() const
{
	const std::vector<String> existing = list_cel_names();
	int max_num = 0;
	for (size_t i = 0; i < existing.size(); ++i) {
		const String& s = existing[i];
		bool all_digits = !s.empty();
		for (size_t k = 0; k < s.size(); ++k) {
			if (!std::isdigit(static_cast<unsigned char>(s[k]))) {
				all_digits = false;
				break;
			}
		}
		if (all_digits) {
			const int val = std::atoi(s.c_str());
			if (val > max_num)
				max_num = val;
		}
	}
	char buf[32];
	std::snprintf(buf, sizeof(buf), "%04d", max_num + 1);
	return String(buf);
}

bool
Layer_LullabyRasterAnim::ensure_cel_surface(const String& cel_name, int w, int h)
{
	const String clean = sanitize_cel_name(cel_name);
	if (clean.empty())
		return false;

	std::lock_guard<std::mutex> lock(cel_mutex_);
	std::map<String, rendering::SurfaceResource::Handle>::iterator it = cel_cache_.find(clean);
	if (it == cel_cache_.end() || !it->second || !it->second->is_exists()) {
		rendering::SurfaceResource::Handle loaded = load_cel_from_fs_locked(clean);
		if (loaded && loaded->is_exists()) {
			cel_cache_[clean] = loaded;
		} else {
			if (w <= 0 || h <= 0) {
				if (get_canvas()) {
					w = std::max(1, get_canvas()->rend_desc().get_w());
					h = std::max(1, get_canvas()->rend_desc().get_h());
				} else {
					w = 512;
					h = 512;
				}
			}
			Surface* blank = new Surface(w, h);
			blank->clear();
			// SurfaceSW(..., true) takes ownership of `blank` and deletes it on destruction
			rendering::SurfaceResource::Handle res = new rendering::SurfaceResource(
				new rendering::SurfaceSW(*blank, true) );
			cel_cache_[clean] = res;
			dirty_cels_.insert(clean);
		}
	}

	std::set<String> manifest = parse_cel_manifest();
	if (manifest.insert(clean).second)
		write_cel_manifest(manifest);

	param_drawing.set(clean);
	rendering_surface = cel_cache_[clean];
	return true;
}

void
Layer_LullabyRasterAnim::commit_active_surface_to_cel()
{
	const String clean = sanitize_cel_name(param_drawing.get(String()));
	if (clean.empty() || !rendering_surface || !rendering_surface->is_exists())
		return;

	std::lock_guard<std::mutex> lock(cel_mutex_);
	cel_cache_[clean] = rendering_surface;
	dirty_cels_.insert(clean);

	std::set<String> manifest = parse_cel_manifest();
	if (manifest.insert(clean).second)
		write_cel_manifest(manifest);

	add_surface_modification_id(GUID());
}

void
Layer_LullabyRasterAnim::get_dirty_cels(
	std::vector<std::pair<String, rendering::SurfaceResource::Handle> >& out ) const
{
	std::lock_guard<std::mutex> lock(cel_mutex_);
	for (std::set<String>::const_iterator it = dirty_cels_.begin(); it != dirty_cels_.end(); ++it) {
		std::map<String, rendering::SurfaceResource::Handle>::const_iterator cit = cel_cache_.find(*it);
		if (cit != cel_cache_.end() && cit->second && cit->second->is_exists()) {
			const String fn = cel_filename_for(*it);
			if (!fn.empty())
				out.push_back(std::make_pair(fn, cit->second));
		}
	}
}

void
Layer_LullabyRasterAnim::clear_dirty_cels()
{
	std::lock_guard<std::mutex> lock(cel_mutex_);
	dirty_cels_.clear();
	reset_surface_modification_id();
}
