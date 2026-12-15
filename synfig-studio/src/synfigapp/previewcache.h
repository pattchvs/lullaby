/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/previewcache.h
**	\brief Preview Manager, Preview Resolution (1:1..1:32), Progressive Render Preview,
**	       Playback Caching (Enable, size), Render View RAM/Disk Image Cache, and PNG writer (T6.10).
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

#ifndef __SYNFIG_APP_PREVIEWCACHE_H
#define __SYNFIG_APP_PREVIEWCACHE_H

#include <cstdint>
#include <list>
#include <mutex>
#include <vector>

#include <synfig/color.h>
#include <synfig/string.h>

namespace synfigapp {

class PreviewCacheManager
{
public:
	static PreviewCacheManager& instance();

	//! Harmony Preview Resolution divisor: 1 (1:1), 2 (1:2), 4 (1:4), 8 (1:8), 16 (1:16), 32 (1:32).
	void set_preview_resolution(int divisor);
	int preview_resolution() const { return preview_resolution_; }
	void scaled_dimensions(int full_w, int full_h, int& out_w, int& out_h) const;

	//! Progressive Render Preview (coarse-to-fine preview passes).
	void set_progressive_preview(bool enabled) { progressive_preview_ = enabled; }
	bool progressive_preview() const { return progressive_preview_; }
	std::vector<int> progressive_pass_divisors() const;

	//! Playback caching (Enable + max MB RAM budget with LRU eviction).
	void set_playback_cache_enabled(bool enabled) { playback_cache_enabled_ = enabled; }
	bool playback_cache_enabled() const { return playback_cache_enabled_; }
	void set_playback_cache_max_mb(size_t mb);
	size_t playback_cache_max_mb() const { return playback_cache_max_mb_; }

	//! Render View Image Cache (RAM percentage + optional disk cache directory).
	void set_ram_percent(int pct);
	int ram_percent() const { return ram_percent_; }
	void set_disk_cache_path(const synfig::String& path);
	const synfig::String& disk_cache_path() const { return disk_cache_path_; }

	//! Store / fetch a rendered preview frame (RGBA8) in RAM LRU cache (spilling to disk if configured).
	void put_frame(const synfig::String& key, int w, int h, const std::vector<synfig::Color>& pixels);
	bool get_frame(const synfig::String& key, int& out_w, int& out_h, std::vector<synfig::Color>& out_pixels);
	void clear_all();

	size_t cached_frame_count() const;
	size_t cached_bytes() const;
	size_t hit_count() const { return hits_; }
	size_t miss_count() const { return misses_; }

	//! Write a standard 32-bit RGBA PNG file with zero external library dependencies.
	static bool write_rgba_png(const synfig::String& filepath, int w, int h, const std::vector<synfig::Color>& pixels);

private:
	PreviewCacheManager() = default;

	struct Entry {
		synfig::String key;
		int w = 0;
		int h = 0;
		std::vector<uint8_t> rgba;
	};

	void evict_locked();
	synfig::String disk_file_for_key(const synfig::String& key) const;

	mutable std::mutex mutex_;
	int preview_resolution_ = 1;
	bool progressive_preview_ = false;
	bool playback_cache_enabled_ = true;
	size_t playback_cache_max_mb_ = 256;
	int ram_percent_ = 25;
	synfig::String disk_cache_path_;
	std::list<Entry> lru_;
	size_t total_bytes_ = 0;
	size_t hits_ = 0;
	size_t misses_ = 0;
};

} // namespace synfigapp

#endif
