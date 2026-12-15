/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/previewcache.cpp
**	\brief Implementation of PreviewCacheManager and zero-dependency PNG writer (T6.10).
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

#include "previewcache.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <sstream>

#include <synfig/filesystemnative.h>

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

inline uint8_t f_to_u8(float v)
{
	if (!std::isfinite(v) || v <= 0.0f) return 0;
	if (v >= 1.0f) return 255;
	return static_cast<uint8_t>(std::lround(v * 255.0f));
}

uint32_t png_crc32(const uint8_t* data, size_t len)
{
	static uint32_t table[256];
	static bool ready = false;
	if (!ready) {
		for (uint32_t i = 0; i < 256; ++i) {
			uint32_t c = i;
			for (int k = 0; k < 8; ++k)
				c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
			table[i] = c;
		}
		ready = true;
	}
	uint32_t c = 0xFFFFFFFFu;
	for (size_t i = 0; i < len; ++i)
		c = table[(c ^ data[i]) & 0xFFu] ^ (c >> 8);
	return c ^ 0xFFFFFFFFu;
}

void write_be32(std::vector<uint8_t>& buf, uint32_t v)
{
	buf.push_back(static_cast<uint8_t>((v >> 24) & 0xFFu));
	buf.push_back(static_cast<uint8_t>((v >> 16) & 0xFFu));
	buf.push_back(static_cast<uint8_t>((v >>  8) & 0xFFu));
	buf.push_back(static_cast<uint8_t>( v        & 0xFFu));
}

void write_png_chunk(std::vector<uint8_t>& out, const char type[4], const uint8_t* data, size_t len)
{
	write_be32(out, static_cast<uint32_t>(len));
	const size_t start = out.size();
	out.insert(out.end(), type, type + 4);
	if (len > 0 && data)
		out.insert(out.end(), data, data + len);
	const uint32_t crc = png_crc32(&out[start], 4 + len);
	write_be32(out, crc);
}

} // anonymous namespace

PreviewCacheManager&
PreviewCacheManager::instance()
{
	static PreviewCacheManager* inst = new PreviewCacheManager();
	return *inst;
}

void
PreviewCacheManager::set_preview_resolution(int divisor)
{
	// Clamp to exact Harmony fractions: 1, 2, 4, 8, 16, 32
	int best = 1;
	const int allowed[6] = { 1, 2, 4, 8, 16, 32 };
	int best_dist = std::abs(divisor - 1);
	for (int i = 1; i < 6; ++i) {
		const int d = std::abs(divisor - allowed[i]);
		if (d < best_dist) { best_dist = d; best = allowed[i]; }
	}
	preview_resolution_ = best;
}

void
PreviewCacheManager::scaled_dimensions(int full_w, int full_h, int& out_w, int& out_h) const
{
	const int div = std::max(1, preview_resolution_);
	out_w = std::max(1, (full_w + div - 1) / div);
	out_h = std::max(1, (full_h + div - 1) / div);
}

std::vector<int>
PreviewCacheManager::progressive_pass_divisors() const
{
	std::vector<int> passes;
	const int target = std::max(1, preview_resolution_);
	if (!progressive_preview_) {
		passes.push_back(target);
		return passes;
	}
	const int ladder[4] = { 8, 4, 2, 1 };
	for (int i = 0; i < 4; ++i) {
		if (ladder[i] >= target)
			passes.push_back(ladder[i]);
	}
	if (passes.empty() || passes.back() != target)
		passes.push_back(target);
	return passes;
}

void
PreviewCacheManager::set_playback_cache_max_mb(size_t mb)
{
	std::lock_guard<std::mutex> lock(mutex_);
	playback_cache_max_mb_ = std::max<size_t>(1, mb);
	evict_locked();
}

void
PreviewCacheManager::set_ram_percent(int pct)
{
	ram_percent_ = std::max(5, std::min(85, pct));
}

void
PreviewCacheManager::set_disk_cache_path(const String& path)
{
	std::lock_guard<std::mutex> lock(mutex_);
	disk_cache_path_ = path;
	if (!path.empty())
		FileSystemNative::instance()->directory_create_recursive(path);
}

String
PreviewCacheManager::disk_file_for_key(const String& key) const
{
	if (disk_cache_path_.empty())
		return String();
	const size_t h = std::hash<std::string>()(key);
	std::ostringstream oss;
	oss << disk_cache_path_ << "/lcache_" << std::hex << h << ".bin";
	return oss.str();
}

void
PreviewCacheManager::evict_locked()
{
	const size_t limit = playback_cache_max_mb_ * 1024u * 1024u;
	while (total_bytes_ > limit && !lru_.empty()) {
		const Entry& victim = lru_.back();
		if (!disk_cache_path_.empty() && !victim.rgba.empty()) {
			const String fpath = disk_file_for_key(victim.key);
			std::ofstream ofs(fpath.c_str(), std::ios::binary);
			if (ofs.is_open()) {
				const int32_t hdr[2] = { victim.w, victim.h };
				ofs.write(reinterpret_cast<const char*>(hdr), sizeof(hdr));
				ofs.write(reinterpret_cast<const char*>(&victim.rgba[0]), static_cast<std::streamsize>(victim.rgba.size()));
			}
		}
		total_bytes_ -= victim.rgba.size();
		lru_.pop_back();
	}
}

void
PreviewCacheManager::put_frame(const String& key, int w, int h, const std::vector<Color>& pixels)
{
	if (!playback_cache_enabled_ || w <= 0 || h <= 0 || pixels.size() < static_cast<size_t>(w) * h)
		return;
	std::vector<uint8_t> packed(static_cast<size_t>(w) * h * 4u);
	for (size_t i = 0; i < static_cast<size_t>(w) * h; ++i) {
		packed[i * 4 + 0] = f_to_u8(pixels[i].get_r());
		packed[i * 4 + 1] = f_to_u8(pixels[i].get_g());
		packed[i * 4 + 2] = f_to_u8(pixels[i].get_b());
		packed[i * 4 + 3] = f_to_u8(pixels[i].get_a());
	}

	std::lock_guard<std::mutex> lock(mutex_);
	// Also persist to disk cache eagerly when disk cache directory is configured
	if (!disk_cache_path_.empty()) {
		const String fpath = disk_file_for_key(key);
		std::ofstream ofs(fpath.c_str(), std::ios::binary);
		if (ofs.is_open()) {
			const int32_t hdr[2] = { w, h };
			ofs.write(reinterpret_cast<const char*>(hdr), sizeof(hdr));
			ofs.write(reinterpret_cast<const char*>(&packed[0]), static_cast<std::streamsize>(packed.size()));
		}
	}
	for (auto it = lru_.begin(); it != lru_.end(); ++it) {
		if (it->key == key) {
			total_bytes_ -= it->rgba.size();
			it->w = w;
			it->h = h;
			it->rgba.swap(packed);
			total_bytes_ += it->rgba.size();
			lru_.splice(lru_.begin(), lru_, it);
			evict_locked();
			return;
		}
	}
	Entry e;
	e.key = key;
	e.w = w;
	e.h = h;
	e.rgba.swap(packed);
	total_bytes_ += e.rgba.size();
	lru_.push_front(std::move(e));
	evict_locked();
}

bool
PreviewCacheManager::get_frame(const String& key, int& out_w, int& out_h, std::vector<Color>& out_pixels)
{
	if (!playback_cache_enabled_) {
		++misses_;
		return false;
	}
	std::lock_guard<std::mutex> lock(mutex_);
	for (auto it = lru_.begin(); it != lru_.end(); ++it) {
		if (it->key == key) {
			out_w = it->w;
			out_h = it->h;
			const size_t n = static_cast<size_t>(out_w) * out_h;
			out_pixels.resize(n);
			for (size_t i = 0; i < n; ++i) {
				out_pixels[i] = Color(
					it->rgba[i * 4 + 0] / 255.0f,
					it->rgba[i * 4 + 1] / 255.0f,
					it->rgba[i * 4 + 2] / 255.0f,
					it->rgba[i * 4 + 3] / 255.0f);
			}
			lru_.splice(lru_.begin(), lru_, it);
			++hits_;
			return true;
		}
	}
	// Try disk cache fallback if configured
	if (!disk_cache_path_.empty()) {
		const String fpath = disk_file_for_key(key);
		std::ifstream ifs(fpath.c_str(), std::ios::binary);
		if (ifs.is_open()) {
			int32_t hdr[2] = { 0, 0 };
			ifs.read(reinterpret_cast<char*>(hdr), sizeof(hdr));
			if (ifs.good() && hdr[0] > 0 && hdr[1] > 0) {
				const size_t n = static_cast<size_t>(hdr[0]) * hdr[1];
				std::vector<uint8_t> raw(n * 4u);
				ifs.read(reinterpret_cast<char*>(&raw[0]), static_cast<std::streamsize>(raw.size()));
				if (ifs.good()) {
					out_w = hdr[0];
					out_h = hdr[1];
					out_pixels.resize(n);
					for (size_t i = 0; i < n; ++i) {
						out_pixels[i] = Color(
							raw[i * 4 + 0] / 255.0f,
							raw[i * 4 + 1] / 255.0f,
							raw[i * 4 + 2] / 255.0f,
							raw[i * 4 + 3] / 255.0f);
					}
					++hits_;
					return true;
				}
			}
		}
	}
	++misses_;
	return false;
}

void
PreviewCacheManager::clear_all()
{
	std::lock_guard<std::mutex> lock(mutex_);
	lru_.clear();
	total_bytes_ = 0;
	hits_ = 0;
	misses_ = 0;
}

size_t
PreviewCacheManager::cached_frame_count() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return lru_.size();
}

size_t
PreviewCacheManager::cached_bytes() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return total_bytes_;
}

bool
PreviewCacheManager::write_rgba_png(const String& filepath, int w, int h, const std::vector<Color>& pixels)
{
	if (w <= 0 || h <= 0 || pixels.size() < static_cast<size_t>(w) * h)
		return false;

	// Build raw scanlines (filter byte 0 + RGBA8 per row)
	const size_t row_bytes = 1u + static_cast<size_t>(w) * 4u;
	std::vector<uint8_t> raw(row_bytes * static_cast<size_t>(h), 0);
	for (int y = 0; y < h; ++y) {
		uint8_t* dst = &raw[static_cast<size_t>(y) * row_bytes];
		dst[0] = 0; // filter: None
		for (int x = 0; x < w; ++x) {
			const Color& c = pixels[static_cast<size_t>(y) * w + x];
			dst[1 + x * 4 + 0] = f_to_u8(c.get_r());
			dst[1 + x * 4 + 1] = f_to_u8(c.get_g());
			dst[1 + x * 4 + 2] = f_to_u8(c.get_b());
			dst[1 + x * 4 + 3] = f_to_u8(c.get_a());
		}
	}

	// Wrap raw scanlines in valid zlib stored-DEFLATE stream + Adler-32
	std::vector<uint8_t> zstream;
	zstream.reserve(raw.size() + 64u);
	zstream.push_back(0x78); // CMF: deflate, 32K window
	zstream.push_back(0x01); // FLG: no dict, check bits valid (0x7801 % 31 == 0)

	size_t off = 0;
	while (off < raw.size()) {
		const size_t chunk = std::min<size_t>(65535u, raw.size() - off);
		const bool final_blk = (off + chunk >= raw.size());
		zstream.push_back(final_blk ? 0x01 : 0x00);
		const uint16_t len16 = static_cast<uint16_t>(chunk);
		const uint16_t nlen16 = static_cast<uint16_t>(~len16);
		zstream.push_back(static_cast<uint8_t>(len16 & 0xFFu));
		zstream.push_back(static_cast<uint8_t>((len16 >> 8) & 0xFFu));
		zstream.push_back(static_cast<uint8_t>(nlen16 & 0xFFu));
		zstream.push_back(static_cast<uint8_t>((nlen16 >> 8) & 0xFFu));
		zstream.insert(zstream.end(), raw.begin() + static_cast<ptrdiff_t>(off), raw.begin() + static_cast<ptrdiff_t>(off + chunk));
		off += chunk;
	}

	// Adler-32 checksum
	uint32_t s1 = 1, s2 = 0;
	for (size_t i = 0; i < raw.size(); ++i) {
		s1 = (s1 + raw[i]) % 65521u;
		s2 = (s2 + s1) % 65521u;
	}
	write_be32(zstream, (s2 << 16) | s1);

	std::vector<uint8_t> png;
	static const uint8_t sig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
	png.insert(png.end(), sig, sig + 8);

	std::vector<uint8_t> ihdr;
	write_be32(ihdr, static_cast<uint32_t>(w));
	write_be32(ihdr, static_cast<uint32_t>(h));
	ihdr.push_back(8); // bit depth
	ihdr.push_back(6); // color type RGBA
	ihdr.push_back(0); // compression
	ihdr.push_back(0); // filter
	ihdr.push_back(0); // interlace
	write_png_chunk(png, "IHDR", &ihdr[0], ihdr.size());
	write_png_chunk(png, "IDAT", &zstream[0], zstream.size());
	write_png_chunk(png, "IEND", nullptr, 0);

	std::ofstream ofs(filepath.c_str(), std::ios::binary);
	if (!ofs.is_open())
		return false;
	ofs.write(reinterpret_cast<const char*>(&png[0]), static_cast<std::streamsize>(png.size()));
	return ofs.good();
}
