/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_raster/layer_lullaby_raster_anim.h
**	\brief Frame-by-frame raster animation layer (lullaby_raster_anim) for Cobra.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_LAYER_LULLABY_RASTER_ANIM_H
#define __SYNFIG_LAYER_LULLABY_RASTER_ANIM_H

#include <map>
#include <mutex>
#include <set>
#include <vector>

#include <synfig/layers/layer_bitmap.h>

namespace synfig {

class Layer_LullabyRasterAnim : public Layer_Bitmap
{
	SYNFIG_LAYER_MODULE_EXT

private:
	ValueBase param_drawing;
	ValueBase param_cel_prefix;
	ValueBase param_cels;

	mutable std::mutex cel_mutex_;
	mutable std::map<String, rendering::SurfaceResource::Handle> cel_cache_;
	mutable std::set<String> dirty_cels_;

	static String sanitize_cel_name(const String& raw);
	std::set<String> parse_cel_manifest() const;
	void write_cel_manifest(const std::set<String>& names);
	rendering::SurfaceResource::Handle load_cel_from_fs_locked(const String& cel_name) const;
	void activate_cel_locked(const String& cel_name);

public:
	Layer_LullabyRasterAnim();
	~Layer_LullabyRasterAnim();

	void on_canvas_set() override;
	bool set_param(const String& param, const ValueBase& value) override;
	ValueBase get_param(const String& param) const override;
	Vocab get_param_vocab() const override;

	bool is_surface_modified() const override;
	bool is_animated_raster() const override { return true; }
	String get_active_cel_name() const override;
	std::vector<String> list_cel_names() const override;
	String cel_filename_for(const String& cel_name) const override;
	String allocate_next_cel_name() const override;
	bool ensure_cel_surface(const String& cel_name, int w, int h) override;
	void commit_active_surface_to_cel() override;
	void get_dirty_cels(std::vector<std::pair<String, rendering::SurfaceResource::Handle> >& out) const override;
	void clear_dirty_cels() override;
};

} // namespace synfig

#endif // __SYNFIG_LAYER_LULLABY_RASTER_ANIM_H
