/* === S Y N F I G ========================================================= */
/*!	\file synfig/rendering/common/optimizer/optimizerproxysurface.cpp
**	\brief OptimizerProxySurface — cached viewport image proxies
**
**	\legal
**	Copyright (c) 2026 Lullaby contributors
**
**	This file is part of Lullaby, based on Synfig.
**
**	Synfig is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 2 of the License, or
**	(at your option) any later version.
**
**	Synfig is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with Synfig.  If not, see <https://www.gnu.org/licenses/>.
**	\endlegal
*/
/* ========================================================================= */

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <list>
#include <map>
#include <mutex>

#include "optimizerproxysurface.h"
#include "../../software/surfacesw.h"
#include "../../software/surfaceswpacked.h"

#endif

using namespace synfig;
using namespace rendering;

namespace {

struct ProxyKey {
	int surface_id;
	uint64_t version;
	int orig_w;
	int orig_h;
	int proxy_w;
	int proxy_h;

	bool operator<(const ProxyKey &other) const {
		if (surface_id != other.surface_id) return surface_id < other.surface_id;
		if (version != other.version) return version < other.version;
		if (orig_w != other.orig_w) return orig_w < other.orig_w;
		if (orig_h != other.orig_h) return orig_h < other.orig_h;
		if (proxy_w != other.proxy_w) return proxy_w < other.proxy_w;
		return proxy_h < other.proxy_h;
	}
};

struct ProxyEntry {
	ProxyKey key;
	SurfaceResource::Handle surface;
	size_t bytes;
};

class ProxyCache {
private:
	static constexpr size_t MAX_CACHE_BYTES = 128u * 1024u * 1024u;
	static constexpr size_t MAX_CACHE_ITEMS = 64u;

	std::mutex mutex;
	std::list<ProxyEntry> lru;
	std::map<ProxyKey, std::list<ProxyEntry>::iterator> index;
	size_t total_bytes = 0;

public:
	SurfaceResource::Handle find(const ProxyKey &key) {
		std::lock_guard<std::mutex> lock(mutex);
		auto it = index.find(key);
		if (it == index.end())
			return SurfaceResource::Handle();
		lru.splice(lru.begin(), lru, it->second);
		return it->second->surface;
	}

	void put(const ProxyKey &key, const SurfaceResource::Handle &surface) {
		if (!surface || !surface->is_exists())
			return;
		const size_t bytes =
			static_cast<size_t>(surface->get_width()) *
			static_cast<size_t>(surface->get_height()) *
			sizeof(Color);

		std::lock_guard<std::mutex> lock(mutex);
		auto it = index.find(key);
		if (it != index.end()) {
			total_bytes -= it->second->bytes;
			it->second->surface = surface;
			it->second->bytes = bytes;
			total_bytes += bytes;
			lru.splice(lru.begin(), lru, it->second);
		} else {
			lru.push_front(ProxyEntry{key, surface, bytes});
			index[key] = lru.begin();
			total_bytes += bytes;
		}

		while ((total_bytes > MAX_CACHE_BYTES || lru.size() > MAX_CACHE_ITEMS) && lru.size() > 1) {
			const ProxyEntry &back = lru.back();
			total_bytes -= back.bytes;
			index.erase(back.key);
			lru.pop_back();
		}
	}

	void clear() {
		std::lock_guard<std::mutex> lock(mutex);
		lru.clear();
		index.clear();
		total_bytes = 0;
	}
};

ProxyCache& global_proxy_cache() {
	static ProxyCache cache;
	return cache;
}

int configured_max_proxy_size(int fallback) {
	if (const char *env = std::getenv("LULLABY_PROXY_MAX_SIZE")) {
		const int v = std::atoi(env);
		return v > 0 ? v : 0;
	}
	return fallback;
}

//! Fast 2x2-tap area-averaged downscale from `src` into a newly allocated SurfaceSW.
SurfaceResource::Handle
build_proxy_surface(const SurfaceResource::Handle &source, int proxy_w, int proxy_h)
{
	SurfaceResource::LockReadBase lock(source);
	const int src_w = source->get_width();
	const int src_h = source->get_height();
	if (src_w <= 0 || src_h <= 0 || proxy_w <= 0 || proxy_h <= 0)
		return SurfaceResource::Handle();

	SurfaceSW::Handle dst_sw(new SurfaceSW());
	dst_sw->create(proxy_w, proxy_h);
	synfig::Surface &dst = dst_sw->get_surface();

	const double step_x = static_cast<double>(src_w) / static_cast<double>(proxy_w);
	const double step_y = static_cast<double>(src_h) / static_cast<double>(proxy_h);

	if (lock.convert<SurfaceSWPacked>(false)) {
		SurfaceSWPacked::Handle packed = lock.cast<SurfaceSWPacked>();
		if (!packed)
			return SurfaceResource::Handle();
		software::PackedSurface::Reader reader(packed->get_surface());
		for (int py = 0; py < proxy_h; ++py) {
			const int sy0 = std::min(src_h - 1, static_cast<int>((py + 0.25) * step_y));
			const int sy1 = std::min(src_h - 1, static_cast<int>((py + 0.75) * step_y));
			Color *row = dst[py];
			for (int px = 0; px < proxy_w; ++px) {
				const int sx0 = std::min(src_w - 1, static_cast<int>((px + 0.25) * step_x));
				const int sx1 = std::min(src_w - 1, static_cast<int>((px + 0.75) * step_x));
				const Color c00 = reader.get_pixel(sx0, sy0);
				const Color c10 = reader.get_pixel(sx1, sy0);
				const Color c01 = reader.get_pixel(sx0, sy1);
				const Color c11 = reader.get_pixel(sx1, sy1);
				row[px] = Color(
					0.25f * (c00.get_r() + c10.get_r() + c01.get_r() + c11.get_r()),
					0.25f * (c00.get_g() + c10.get_g() + c01.get_g() + c11.get_g()),
					0.25f * (c00.get_b() + c10.get_b() + c01.get_b() + c11.get_b()),
					0.25f * (c00.get_a() + c10.get_a() + c01.get_a() + c11.get_a()));
			}
		}
		return new SurfaceResource(dst_sw);
	}

	if (lock.convert<SurfaceSW>()) {
		SurfaceSW::Handle sw = lock.cast<SurfaceSW>();
		if (!sw)
			return SurfaceResource::Handle();
		const synfig::Surface &src = sw->get_surface();
		for (int py = 0; py < proxy_h; ++py) {
			const int sy0 = std::min(src_h - 1, static_cast<int>((py + 0.25) * step_y));
			const int sy1 = std::min(src_h - 1, static_cast<int>((py + 0.75) * step_y));
			const Color *srow0 = src[sy0];
			const Color *srow1 = src[sy1];
			Color *row = dst[py];
			for (int px = 0; px < proxy_w; ++px) {
				const int sx0 = std::min(src_w - 1, static_cast<int>((px + 0.25) * step_x));
				const int sx1 = std::min(src_w - 1, static_cast<int>((px + 0.75) * step_x));
				const Color &c00 = srow0[sx0];
				const Color &c10 = srow0[sx1];
				const Color &c01 = srow1[sx0];
				const Color &c11 = srow1[sx1];
				row[px] = Color(
					0.25f * (c00.get_r() + c10.get_r() + c01.get_r() + c11.get_r()),
					0.25f * (c00.get_g() + c10.get_g() + c01.get_g() + c11.get_g()),
					0.25f * (c00.get_b() + c10.get_b() + c01.get_b() + c11.get_b()),
					0.25f * (c00.get_a() + c10.get_a() + c01.get_a() + c11.get_a()));
			}
		}
		return new SurfaceResource(dst_sw);
	}

	return SurfaceResource::Handle();
}

} // anonymous namespace


OptimizerProxySurface::OptimizerProxySurface(int max_proxy_size):
	max_proxy_size(max_proxy_size)
{
	category_id = CATEGORY_ID_BEGIN;
	for_task = true;
}

SurfaceResource::Handle
OptimizerProxySurface::get_or_create_proxy(
	const SurfaceResource::Handle &source,
	int max_dim )
{
	if (!source || !source->is_exists() || source->is_blank() || max_dim <= 0)
		return source;

	const int orig_w = source->get_width();
	const int orig_h = source->get_height();
	if (orig_w <= max_dim && orig_h <= max_dim)
		return source;

	const double scale = std::min(
		static_cast<double>(max_dim) / static_cast<double>(orig_w),
		static_cast<double>(max_dim) / static_cast<double>(orig_h));
	const int proxy_w = std::max(1, static_cast<int>(std::lround(orig_w * scale)));
	const int proxy_h = std::max(1, static_cast<int>(std::lround(orig_h * scale)));

	const ProxyKey key{
		source->get_id(),
		source->get_version(),
		orig_w,
		orig_h,
		proxy_w,
		proxy_h
	};

	if (SurfaceResource::Handle cached = global_proxy_cache().find(key))
		return cached;

	SurfaceResource::Handle built = build_proxy_surface(source, proxy_w, proxy_h);
	if (!built)
		return source;

	global_proxy_cache().put(key, built);
	return built;
}

void
OptimizerProxySurface::clear_cache()
{
	global_proxy_cache().clear();
}

void
OptimizerProxySurface::run(const RunParams &params) const
{
	// Only replace input bitmap TaskSurface leaves (never root canvas target).
	if (!params.parent || !params.ref_task)
		return;

	TaskSurface::Handle task_surface = TaskSurface::Handle::cast_dynamic(params.ref_task);
	if (!task_surface || !task_surface->target_surface || !task_surface->target_surface->is_exists()
	 || task_surface->target_surface->is_blank())
		return;

	const int max_dim = configured_max_proxy_size(max_proxy_size);
	if (max_dim <= 0)
		return;

	const VectorInt orig_size = task_surface->target_surface->get_size();
	if (orig_size[0] <= max_dim && orig_size[1] <= max_dim)
		return;

	// Only proxy full-image TaskSurface nodes so cropped sub-rects preserve exact UVs.
	if (task_surface->target_rect != RectInt(VectorInt(), orig_size))
		return;

	SurfaceResource::Handle proxy = get_or_create_proxy(task_surface->target_surface, max_dim);
	if (!proxy || proxy == task_surface->target_surface)
		return;

	TaskSurface::Handle cloned = TaskSurface::Handle::cast_dynamic(task_surface->clone());
	cloned->target_surface = proxy;
	cloned->target_rect = RectInt(VectorInt(), proxy->get_size());
	apply(params, cloned);
}
