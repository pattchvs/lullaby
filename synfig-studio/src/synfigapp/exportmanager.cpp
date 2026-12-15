/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/exportmanager.cpp
**	\brief T8.13 Harmony-style Export, Render & Games Engine implementation.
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

#include "exportmanager.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

#include <synfig/context.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/software/surfacesw.h>
#include <synfig/rendering/surface.h>

#include <synfigapp/importvectorizer.h>

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

static void push_u16_le(std::vector<unsigned char>& b, uint16_t v)
{
	b.push_back(static_cast<unsigned char>(v & 0xFF));
	b.push_back(static_cast<unsigned char>((v >> 8) & 0xFF));
}

static void push_u32_le(std::vector<unsigned char>& b, uint32_t v)
{
	b.push_back(static_cast<unsigned char>(v & 0xFF));
	b.push_back(static_cast<unsigned char>((v >> 8) & 0xFF));
	b.push_back(static_cast<unsigned char>((v >> 16) & 0xFF));
	b.push_back(static_cast<unsigned char>((v >> 24) & 0xFF));
}

static void push_u64_le(std::vector<unsigned char>& b, uint64_t v)
{
	for (int i = 0; i < 8; ++i)
		b.push_back(static_cast<unsigned char>((v >> (i * 8)) & 0xFF));
}

static void push_f32_le(std::vector<unsigned char>& b, float f)
{
	uint32_t u = 0;
	std::memcpy(&u, &f, 4);
	push_u32_le(b, u);
}

static void push_u16_be(std::vector<unsigned char>& b, uint16_t v)
{
	b.push_back(static_cast<unsigned char>((v >> 8) & 0xFF));
	b.push_back(static_cast<unsigned char>(v & 0xFF));
}

static void push_u32_be(std::vector<unsigned char>& b, uint32_t v)
{
	b.push_back(static_cast<unsigned char>((v >> 24) & 0xFF));
	b.push_back(static_cast<unsigned char>((v >> 16) & 0xFF));
	b.push_back(static_cast<unsigned char>((v >> 8) & 0xFF));
	b.push_back(static_cast<unsigned char>(v & 0xFF));
}

static uint32_t read_u32_le(const unsigned char* p)
{
	return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

static float read_f32_le(const unsigned char* p)
{
	uint32_t u = read_u32_le(p);
	float f = 0.0f;
	std::memcpy(&f, &u, 4);
	return f;
}

static unsigned char to_u8(float v)
{
	const float c = std::max(0.0f, std::min(1.0f, v));
	return static_cast<unsigned char>(std::round(c * 255.0f));
}

static uint16_t to_u16(float v)
{
	const float c = std::max(0.0f, std::min(1.0f, v));
	return static_cast<uint16_t>(std::round(c * 65535.0f));
}

static bool write_bytes(const String& path, const std::vector<unsigned char>& data)
{
	std::ofstream ofs(path.c_str(), std::ios::binary);
	if (!ofs.is_open()) return false;
	if (!data.empty())
		ofs.write(reinterpret_cast<const char*>(&data[0]), static_cast<std::streamsize>(data.size()));
	return ofs.good();
}

static String join_path(const String& dir, const String& file)
{
	if (dir.empty()) return file;
	const char last = dir[dir.size() - 1];
	return (last == '/' || last == '\\') ? (dir + file) : (dir + "/" + file);
}

static uint32_t crc32_ieee(const unsigned char* data, size_t len)
{
	uint32_t crc = 0xFFFFFFFFu;
	for (size_t i = 0; i < len; ++i) {
		crc ^= data[i];
		for (int k = 0; k < 8; ++k)
			crc = (crc & 1u) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
	}
	return crc ^ 0xFFFFFFFFu;
}

static uint32_t adler32_calc(const unsigned char* data, size_t len)
{
	uint32_t a = 1, b = 0;
	for (size_t i = 0; i < len; ++i) {
		a = (a + data[i]) % 65521u;
		b = (b + a) % 65521u;
	}
	return (b << 16) | a;
}

static void push_png_chunk(std::vector<unsigned char>& out, const char type[4], const std::vector<unsigned char>& payload)
{
	push_u32_be(out, static_cast<uint32_t>(payload.size()));
	const size_t tstart = out.size();
	for (int i = 0; i < 4; ++i) out.push_back(static_cast<unsigned char>(type[i]));
	out.insert(out.end(), payload.begin(), payload.end());
	const uint32_t crc = crc32_ieee(&out[tstart], 4 + payload.size());
	push_u32_be(out, crc);
}

static int next_pow2(int v)
{
	int p = 1;
	while (p < v && p < 16384) p <<= 1;
	return p;
}

static double surface_mean_diff(const Surface& a, const Surface& b)
{
	if (a.get_w() != b.get_w() || a.get_h() != b.get_h() || a.get_w() <= 0 || a.get_h() <= 0)
		return 1.0;
	double acc = 0.0;
	const size_t n = static_cast<size_t>(a.get_w()) * static_cast<size_t>(a.get_h());
	for (int y = 0; y < a.get_h(); ++y) {
		for (int x = 0; x < a.get_w(); ++x) {
			const Color& ca = a[y][x];
			const Color& cb = b[y][x];
			acc += 0.25 * (std::fabs(ca.get_r() - cb.get_r()) + std::fabs(ca.get_g() - cb.get_g())
				+ std::fabs(ca.get_b() - cb.get_b()) + std::fabs(ca.get_a() - cb.get_a()));
		}
	}
	return acc / double(std::max<size_t>(1, n));
}

static String ext_for_format(ExportImageFormat fmt)
{
	switch (fmt) {
	case EXP_IMG_PNG:
	case EXP_IMG_PNGDP4_16BIT: return ".png";
	case EXP_IMG_JPEG: return ".jpg";
	case EXP_IMG_TGA:  return ".tga";
	case EXP_IMG_TIFF: return ".tif";
	case EXP_IMG_PSD:  return ".psd";
	case EXP_IMG_SGI:  return ".sgi";
	case EXP_IMG_DPX:  return ".dpx";
	case EXP_IMG_EXR:  return ".exr";
	}
	return ".png";
}

static String json_escape(const String& s)
{
	String out;
	for (size_t i = 0; i < s.size(); ++i) {
		if (s[i] == '"' || s[i] == '\\') out.push_back('\\');
		out.push_back(s[i]);
	}
	return out;
}

} // anonymous namespace

/* === ExportManager ======================================================= */

ExportManager&
ExportManager::instance()
{
	static ExportManager mgr;
	return mgr;
}

void
ExportManager::log_line(const String& msg)
{
	debug_log_.push_back(msg);
}

/* === Multi-Format Writers & EXR Reader =================================== */

bool
ExportManager::write_png_16bit(const Surface& surf, const String& filepath, bool include_alpha)
{
	const int w = surf.get_w(), h = surf.get_h();
	if (w <= 0 || h <= 0) return false;

	const int ch = include_alpha ? 4 : 3;
	const int ctype = include_alpha ? 6 : 2;
	std::vector<unsigned char> raw;
	raw.reserve(static_cast<size_t>(h) * (1 + static_cast<size_t>(w) * ch * 2));
	for (int y = 0; y < h; ++y) {
		raw.push_back(0); // filter type 0 (None)
		for (int x = 0; x < w; ++x) {
			const Color& c = surf[y][x];
			push_u16_be(raw, to_u16(c.get_r()));
			push_u16_be(raw, to_u16(c.get_g()));
			push_u16_be(raw, to_u16(c.get_b()));
			if (include_alpha) push_u16_be(raw, to_u16(c.get_a()));
		}
	}

	// Build valid zlib stream using uncompressed DEFLATE stored blocks (max 65535 bytes/block)
	std::vector<unsigned char> zbuf;
	zbuf.push_back(0x78); // CMF
	zbuf.push_back(0x01); // FLG (no preset dict, FCHECK valid: 0x7801 % 31 == 0)
	size_t off = 0;
	while (off < raw.size()) {
		const size_t chunk = std::min<size_t>(65535u, raw.size() - off);
		const bool final_blk = (off + chunk >= raw.size());
		zbuf.push_back(final_blk ? 0x01 : 0x00);
		const uint16_t len = static_cast<uint16_t>(chunk);
		const uint16_t nlen = static_cast<uint16_t>(~len);
		push_u16_le(zbuf, len);
		push_u16_le(zbuf, nlen);
		zbuf.insert(zbuf.end(), raw.begin() + static_cast<ptrdiff_t>(off), raw.begin() + static_cast<ptrdiff_t>(off + chunk));
		off += chunk;
	}
	push_u32_be(zbuf, adler32_calc(&raw[0], raw.size()));

	static const unsigned char kPngSig[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
	std::vector<unsigned char> png(kPngSig, kPngSig + 8);

	std::vector<unsigned char> ihdr;
	push_u32_be(ihdr, static_cast<uint32_t>(w));
	push_u32_be(ihdr, static_cast<uint32_t>(h));
	ihdr.push_back(16); // 16-bit per channel (PNGDP4)
	ihdr.push_back(static_cast<unsigned char>(ctype));
	ihdr.push_back(0); ihdr.push_back(0); ihdr.push_back(0);
	push_png_chunk(png, "IHDR", ihdr);
	push_png_chunk(png, "IDAT", zbuf);
	push_png_chunk(png, "IEND", std::vector<unsigned char>());
	return write_bytes(filepath, png);
}

bool
ExportManager::write_tga(const Surface& surf, const String& filepath)
{
	return ImportVectorizer::write_surface_tga(surf, filepath);
}

bool
ExportManager::write_tiff(const Surface& surf, const String& filepath, bool is_16bit)
{
	const int w = surf.get_w(), h = surf.get_h();
	if (w <= 0 || h <= 0) return false;
	const uint16_t bps = is_16bit ? 16 : 8;
	const uint32_t pixel_bytes = static_cast<uint32_t>(w) * static_cast<uint32_t>(h) * 4u * (bps / 8u);

	std::vector<unsigned char> b;
	// Little-endian TIFF header ("II", 42, IFD offset = 8)
	b.push_back('I'); b.push_back('I');
	push_u16_le(b, 42);
	push_u32_le(b, 8);

	const uint16_t num_entries = 10;
	const uint32_t bps_offset = 8 + 2 + num_entries * 12 + 4;
	const uint32_t data_offset = bps_offset + 8;

	push_u16_le(b, num_entries);
	auto add_tag = [&](uint16_t tag, uint16_t type, uint32_t count, uint32_t val) {
		push_u16_le(b, tag); push_u16_le(b, type); push_u32_le(b, count); push_u32_le(b, val);
	};
	add_tag(256, 4, 1, static_cast<uint32_t>(w));          // ImageWidth
	add_tag(257, 4, 1, static_cast<uint32_t>(h));          // ImageLength
	add_tag(258, 3, 4, bps_offset);                        // BitsPerSample (4 shorts)
	add_tag(259, 3, 1, 1);                                 // Compression = None
	add_tag(262, 3, 1, 2);                                 // Photometric = RGB
	add_tag(273, 4, 1, data_offset);                       // StripOffsets
	add_tag(277, 3, 1, 4);                                 // SamplesPerPixel = 4 (RGBA)
	add_tag(278, 4, 1, static_cast<uint32_t>(h));          // RowsPerStrip
	add_tag(279, 4, 1, pixel_bytes);                       // StripByteCounts
	add_tag(338, 3, 1, 2);                                 // ExtraSamples = Unassociated Alpha
	push_u32_le(b, 0);                                     // Next IFD = 0

	for (int c = 0; c < 4; ++c) push_u16_le(b, bps);

	for (int y = 0; y < h; ++y) {
		for (int x = 0; x < w; ++x) {
			const Color& c = surf[y][x];
			if (is_16bit) {
				push_u16_le(b, to_u16(c.get_r()));
				push_u16_le(b, to_u16(c.get_g()));
				push_u16_le(b, to_u16(c.get_b()));
				push_u16_le(b, to_u16(c.get_a()));
			} else {
				b.push_back(to_u8(c.get_r()));
				b.push_back(to_u8(c.get_g()));
				b.push_back(to_u8(c.get_b()));
				b.push_back(to_u8(c.get_a()));
			}
		}
	}
	return write_bytes(filepath, b);
}

bool
ExportManager::write_psd(const Surface& surf, const String& filepath)
{
	const int w = surf.get_w(), h = surf.get_h();
	if (w <= 0 || h <= 0) return false;
	std::vector<unsigned char> b;
	b.push_back('8'); b.push_back('B'); b.push_back('P'); b.push_back('S');
	push_u16_be(b, 1);
	for (int i = 0; i < 6; ++i) b.push_back(0);
	push_u16_be(b, 4);  // RGBA
	push_u32_be(b, static_cast<uint32_t>(h));
	push_u32_be(b, static_cast<uint32_t>(w));
	push_u16_be(b, 8);
	push_u16_be(b, 3);  // RGB color mode
	push_u32_be(b, 0);  // Color Mode Data
	push_u32_be(b, 0);  // Image Resources
	push_u32_be(b, 0);  // Layer & Mask
	push_u16_be(b, 0);  // Raw uncompressed planar
	for (int ch = 0; ch < 4; ++ch) {
		for (int y = 0; y < h; ++y) {
			for (int x = 0; x < w; ++x) {
				const Color& c = surf[y][x];
				const float v = (ch == 0) ? c.get_r() : (ch == 1) ? c.get_g() : (ch == 2) ? c.get_b() : c.get_a();
				b.push_back(to_u8(v));
			}
		}
	}
	return write_bytes(filepath, b);
}

bool
ExportManager::write_sgi(const Surface& surf, const String& filepath)
{
	const int w = surf.get_w(), h = surf.get_h();
	if (w <= 0 || h <= 0) return false;
	std::vector<unsigned char> b(512, 0);
	b[0] = 0x01; b[1] = 0xDA;
	b[2] = 0; b[3] = 1; // verbatim, 1 byte/channel
	b[5] = 3;           // 3D
	b[6] = static_cast<unsigned char>((w >> 8) & 0xFF); b[7] = static_cast<unsigned char>(w & 0xFF);
	b[8] = static_cast<unsigned char>((h >> 8) & 0xFF); b[9] = static_cast<unsigned char>(h & 0xFF);
	b[11] = 4;          // RGBA
	b[19] = 255;        // pixmax = 255
	for (int ch = 0; ch < 4; ++ch) {
		for (int y = h - 1; y >= 0; --y) {
			for (int x = 0; x < w; ++x) {
				const Color& c = surf[y][x];
				const float v = (ch == 0) ? c.get_r() : (ch == 1) ? c.get_g() : (ch == 2) ? c.get_b() : c.get_a();
				b.push_back(to_u8(v));
			}
		}
	}
	return write_bytes(filepath, b);
}

bool
ExportManager::write_dpx(const Surface& surf, const String& filepath)
{
	const int w = surf.get_w(), h = surf.get_h();
	if (w <= 0 || h <= 0) return false;
	const uint32_t data_off = 2048;
	const uint32_t img_bytes = static_cast<uint32_t>(w) * static_cast<uint32_t>(h) * 3u * 2u; // 16-bit RGB
	std::vector<unsigned char> b(data_off, 0);
	// Big-endian DPX magic "SDPX"
	b[0] = 'S'; b[1] = 'D'; b[2] = 'P'; b[3] = 'X';
	auto put32 = [&](size_t pos, uint32_t v) {
		b[pos] = (v >> 24) & 0xFF; b[pos + 1] = (v >> 16) & 0xFF; b[pos + 2] = (v >> 8) & 0xFF; b[pos + 3] = v & 0xFF;
	};
	put32(4, data_off);
	std::memcpy(&b[8], "V2.0", 4);
	put32(16, data_off + img_bytes);
	put32(772, static_cast<uint32_t>(w)); // pixels per line
	put32(776, static_cast<uint32_t>(h)); // lines per image
	b[800] = 50; // RGB descriptor
	b[803] = 16; // 16-bit per component
	for (int y = 0; y < h; ++y) {
		for (int x = 0; x < w; ++x) {
			const Color& c = surf[y][x];
			push_u16_be(b, to_u16(c.get_r()));
			push_u16_be(b, to_u16(c.get_g()));
			push_u16_be(b, to_u16(c.get_b()));
		}
	}
	return write_bytes(filepath, b);
}

bool
ExportManager::write_exr(const Surface& surf, const String& filepath, bool cryptomatte)
{
	const int w = surf.get_w(), h = surf.get_h();
	if (w <= 0 || h <= 0) return false;

	std::vector<unsigned char> b;
	// OpenEXR 2.0 single-part scanline magic + version
	push_u32_le(b, 20000630u); // 0x01312F76
	push_u32_le(b, 2u);

	auto push_cstr = [&](const char* s) {
		while (*s) b.push_back(static_cast<unsigned char>(*s++));
		b.push_back(0);
	};
	auto push_attr = [&](const char* name, const char* type, const std::vector<unsigned char>& val) {
		push_cstr(name);
		push_cstr(type);
		push_u32_le(b, static_cast<uint32_t>(val.size()));
		b.insert(b.end(), val.begin(), val.end());
	};

	// Channels attribute (alphabetical order as required by OpenEXR spec: A, B, [CryptoObject00], G, R)
	std::vector<String> ch_names;
	ch_names.push_back("A");
	ch_names.push_back("B");
	if (cryptomatte) ch_names.push_back("CryptoObject00");
	ch_names.push_back("G");
	ch_names.push_back("R");

	std::vector<unsigned char> ch_attr;
	for (size_t i = 0; i < ch_names.size(); ++i) {
		for (size_t k = 0; k < ch_names[i].size(); ++k) ch_attr.push_back(static_cast<unsigned char>(ch_names[i][k]));
		ch_attr.push_back(0);
		push_u32_le(ch_attr, 2u); // FLOAT (32-bit IEEE)
		ch_attr.push_back(0); ch_attr.push_back(0); ch_attr.push_back(0); ch_attr.push_back(0);
		push_u32_le(ch_attr, 1u); // xSampling
		push_u32_le(ch_attr, 1u); // ySampling
	}
	ch_attr.push_back(0); // end of chlist
	push_attr("channels", "chlist", ch_attr);

	std::vector<unsigned char> comp(1, 0); // NO_COMPRESSION
	push_attr("compression", "compression", comp);

	std::vector<unsigned char> box;
	push_u32_le(box, 0); push_u32_le(box, 0);
	push_u32_le(box, static_cast<uint32_t>(w - 1)); push_u32_le(box, static_cast<uint32_t>(h - 1));
	push_attr("dataWindow", "box2i", box);
	push_attr("displayWindow", "box2i", box);

	std::vector<unsigned char> lo(1, 0); // INCREASING_Y
	push_attr("lineOrder", "lineOrder", lo);

	std::vector<unsigned char> par; push_f32_le(par, 1.0f);
	push_attr("pixelAspectRatio", "float", par);

	std::vector<unsigned char> swc; push_f32_le(swc, 0.0f); push_f32_le(swc, 0.0f);
	push_attr("screenWindowCenter", "v2f", swc);

	std::vector<unsigned char> sww; push_f32_le(sww, 1.0f);
	push_attr("screenWindowWidth", "float", sww);

	b.push_back(0); // end of header

	// Scanline offset table
	const size_t table_pos = b.size();
	const uint32_t line_bytes = static_cast<uint32_t>(w) * static_cast<uint32_t>(ch_names.size()) * 4u;
	uint64_t cur_off = uint64_t(table_pos) + uint64_t(h) * 8u;
	for (int y = 0; y < h; ++y) {
		push_u64_le(b, cur_off);
		cur_off += 8u + line_bytes;
	}

	// Scanline blocks
	for (int y = 0; y < h; ++y) {
		push_u32_le(b, static_cast<uint32_t>(y));
		push_u32_le(b, line_bytes);
		for (size_t ci = 0; ci < ch_names.size(); ++ci) {
			const String& cn = ch_names[ci];
			for (int x = 0; x < w; ++x) {
				const Color& c = surf[y][x];
				float v = 0.0f;
				if (cn == "R") v = c.get_r();
				else if (cn == "G") v = c.get_g();
				else if (cn == "B") v = c.get_b();
				else if (cn == "A") v = c.get_a();
				else v = (c.get_a() > 0.1f) ? 1.0f : 0.0f; // CryptoObject00 ID matte
				push_f32_le(b, v);
			}
		}
	}
	return write_bytes(filepath, b);
}

bool
ExportManager::read_exr(const String& filepath, Surface& out_surf, std::vector<String>* out_channels)
{
	std::ifstream ifs(filepath.c_str(), std::ios::binary | std::ios::ate);
	if (!ifs.is_open()) return false;
	const std::streamsize sz = ifs.tellg();
	if (sz < 32) return false;
	ifs.seekg(0, std::ios::beg);
	std::vector<unsigned char> b(static_cast<size_t>(sz));
	if (!ifs.read(reinterpret_cast<char*>(&b[0]), sz)) return false;
	if (read_u32_le(&b[0]) != 20000630u) return false;

	size_t off = 8;
	std::vector<String> ch_names;
	int w = 0, h = 0;

	while (off < b.size() && b[off] != 0) {
		String aname;
		while (off < b.size() && b[off] != 0) aname.push_back(static_cast<char>(b[off++]));
		if (off >= b.size()) return false; ++off;
		String atype;
		while (off < b.size() && b[off] != 0) atype.push_back(static_cast<char>(b[off++]));
		if (off + 5 > b.size()) return false; ++off;
		const uint32_t asize = read_u32_le(&b[off]);
		off += 4;
		if (off + asize > b.size()) return false;

		if (aname == "channels") {
			size_t co = off;
			const size_t cend = off + asize;
			while (co < cend && b[co] != 0) {
				String cn;
				while (co < cend && b[co] != 0) cn.push_back(static_cast<char>(b[co++]));
				++co;
				ch_names.push_back(cn);
				co += 16; // pixel_type + pLinear + reserved + x/ySampling
			}
		} else if (aname == "dataWindow" && asize >= 16) {
			const int x0 = static_cast<int>(read_u32_le(&b[off + 0]));
			const int y0 = static_cast<int>(read_u32_le(&b[off + 4]));
			const int x1 = static_cast<int>(read_u32_le(&b[off + 8]));
			const int y1 = static_cast<int>(read_u32_le(&b[off + 12]));
			w = x1 - x0 + 1;
			h = y1 - y0 + 1;
		}
		off += asize;
	}
	if (w <= 0 || h <= 0 || ch_names.empty() || off >= b.size()) return false;
	++off; // skip header terminator
	if (out_channels) *out_channels = ch_names;

	// Skip offset table (h * 8 bytes)
	off += static_cast<size_t>(h) * 8u;
	out_surf = Surface(w, h);
	out_surf.clear();

	for (int row = 0; row < h; ++row) {
		if (off + 8 > b.size()) break;
		const int y = static_cast<int>(read_u32_le(&b[off]));
		const uint32_t nbytes = read_u32_le(&b[off + 4]);
		off += 8;
		if (off + nbytes > b.size() || y < 0 || y >= h) break;
		size_t p = off;
		for (size_t ci = 0; ci < ch_names.size(); ++ci) {
			const String& cn = ch_names[ci];
			for (int x = 0; x < w; ++x) {
				const float v = read_f32_le(&b[p]);
				p += 4;
				if (cn == "R") out_surf[y][x].set_r(v);
				else if (cn == "G") out_surf[y][x].set_g(v);
				else if (cn == "B") out_surf[y][x].set_b(v);
				else if (cn == "A") out_surf[y][x].set_a(v);
			}
		}
		off += nbytes;
	}
	return true;
}

bool
ExportManager::write_surface_format(const Surface& surf, const String& filepath, ExportImageFormat fmt, bool include_alpha, bool cryptomatte)
{
	switch (fmt) {
	case EXP_IMG_PNG:
	case EXP_IMG_PNGDP4_16BIT: return write_png_16bit(surf, filepath, include_alpha);
	case EXP_IMG_TGA:          return write_tga(surf, filepath);
	case EXP_IMG_TIFF:         return write_tiff(surf, filepath, false);
	case EXP_IMG_PSD:          return write_psd(surf, filepath);
	case EXP_IMG_SGI:          return write_sgi(surf, filepath);
	case EXP_IMG_DPX:          return write_dpx(surf, filepath);
	case EXP_IMG_EXR:          return write_exr(surf, filepath, cryptomatte);
	case EXP_IMG_JPEG:         return ImportVectorizer::write_surface_bmp(surf, filepath);
	}
	return false;
}

/* === GIF Dithering ======================================================= */

Surface
ExportManager::quantize_for_gif(const Surface& src, GifDitherMode dither, int levels)
{
	const int w = src.get_w(), h = src.get_h();
	if (w <= 0 || h <= 0) return Surface();
	const int lv = std::max(2, std::min(16, levels));
	const float step = 1.0f / float(lv - 1);

	Surface out(w, h);
	for (int y = 0; y < h; ++y)
		for (int x = 0; x < w; ++x)
			out[y][x] = src[y][x];

	static const float kBayer4[4][4] = {
		{  0.0f/16.0f,  8.0f/16.0f,  2.0f/16.0f, 10.0f/16.0f },
		{ 12.0f/16.0f,  4.0f/16.0f, 14.0f/16.0f,  6.0f/16.0f },
		{  3.0f/16.0f, 11.0f/16.0f,  1.0f/16.0f,  9.0f/16.0f },
		{ 15.0f/16.0f,  7.0f/16.0f, 13.0f/16.0f,  5.0f/16.0f }
	};

	auto qchan = [step](float v) -> float {
		const float c = std::max(0.0f, std::min(1.0f, v));
		return std::round(c / step) * step;
	};

	for (int y = 0; y < h; ++y) {
		for (int x = 0; x < w; ++x) {
			Color cur = out[y][x];
			if (dither == GIF_DITHER_PATTERN) {
				const float bias = (kBayer4[y & 3][x & 3] - 0.5f) * step;
				out[y][x] = Color(qchan(cur.get_r() + bias), qchan(cur.get_g() + bias), qchan(cur.get_b() + bias), cur.get_a() >= 0.5f ? 1.0f : 0.0f);
			} else if (dither == GIF_DITHER_DIFFUSION) {
				const Color q(qchan(cur.get_r()), qchan(cur.get_g()), qchan(cur.get_b()), cur.get_a() >= 0.5f ? 1.0f : 0.0f);
				const Color err = cur - q;
				out[y][x] = q;
				auto add_err = [&](int nx, int ny, float wt) {
					if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
						out[ny][nx].set_r(out[ny][nx].get_r() + err.get_r() * wt);
						out[ny][nx].set_g(out[ny][nx].get_g() + err.get_g() * wt);
						out[ny][nx].set_b(out[ny][nx].get_b() + err.get_b() * wt);
					}
				};
				add_err(x + 1, y,     7.0f / 16.0f);
				add_err(x - 1, y + 1, 3.0f / 16.0f);
				add_err(x,     y + 1, 5.0f / 16.0f);
				add_err(x + 1, y + 1, 1.0f / 16.0f);
			} else {
				out[y][x] = Color(qchan(cur.get_r()), qchan(cur.get_g()), qchan(cur.get_b()), cur.get_a() >= 0.5f ? 1.0f : 0.0f);
			}
		}
	}
	return out;
}

/* === Movie Codecs & FFmpeg Arguments ===================================== */

String
ExportManager::codec_name(MovieCodec codec)
{
	switch (codec) {
	case CODEC_H264:                return "H.264";
	case CODEC_H265:                return "H.265";
	case CODEC_MPEG4:               return "MPEG-4";
	case CODEC_ANIMATION_ALPHA:     return "QuickTime Animation (Alpha)";
	case CODEC_PRORES_422:          return "Apple ProRes 422";
	case CODEC_PRORES_422_HQ:       return "Apple ProRes 422 HQ";
	case CODEC_PRORES_422_LT:       return "Apple ProRes 422 LT";
	case CODEC_PRORES_422_PROXY:    return "Apple ProRes 422 Proxy";
	case CODEC_PRORES_4444_ALPHA:   return "Apple ProRes 4444 (Alpha)";
	case CODEC_PRORES_4444_XQ_ALPHA:return "Apple ProRes 4444 XQ (Alpha)";
	}
	return "H.264";
}

bool
ExportManager::codec_supports_alpha(MovieCodec codec)
{
	return codec == CODEC_ANIMATION_ALPHA
		|| codec == CODEC_PRORES_4444_ALPHA
		|| codec == CODEC_PRORES_4444_XQ_ALPHA;
}

std::vector<String>
ExportManager::build_ffmpeg_args(
	const MovieExportOptions& opts,
	const String& input_pattern,
	const String& output_path,
	double fps)
{
	std::vector<String> a;
	char buf[64];
	a.push_back("-y");
	a.push_back("-framerate");
	std::snprintf(buf, sizeof(buf), "%.2f", std::max(1.0, fps));
	a.push_back(buf);
	a.push_back("-i");
	a.push_back(input_pattern);

	if (opts.container == ".gif") {
		a.push_back("-loop");
		std::snprintf(buf, sizeof(buf), "%d", std::max(0, opts.gif_loop_count));
		a.push_back(buf);
		a.push_back("-vf");
		a.push_back(opts.gif_dither == GIF_DITHER_NONE
			? "palettegen=stats_mode=diff,paletteuse=dither=none"
			: (opts.gif_dither == GIF_DITHER_PATTERN
				? "palettegen,paletteuse=dither=bayer:bayer_scale=2"
				: "palettegen,paletteuse=dither=floyd_steinberg"));
		a.push_back(output_path);
		return a;
	}

	switch (opts.codec) {
	case CODEC_H265:
		a.push_back("-c:v"); a.push_back("libx265");
		a.push_back("-pix_fmt"); a.push_back("yuv420p");
		break;
	case CODEC_MPEG4:
		a.push_back("-c:v"); a.push_back("mpeg4");
		a.push_back("-pix_fmt"); a.push_back("yuv420p");
		break;
	case CODEC_ANIMATION_ALPHA:
		a.push_back("-c:v"); a.push_back("qtrle");
		a.push_back("-pix_fmt"); a.push_back("argb");
		break;
	case CODEC_PRORES_422_PROXY:
		a.push_back("-c:v"); a.push_back("prores_ks");
		a.push_back("-profile:v"); a.push_back("0");
		a.push_back("-pix_fmt"); a.push_back("yuv422p10le");
		break;
	case CODEC_PRORES_422_LT:
		a.push_back("-c:v"); a.push_back("prores_ks");
		a.push_back("-profile:v"); a.push_back("1");
		a.push_back("-pix_fmt"); a.push_back("yuv422p10le");
		break;
	case CODEC_PRORES_422:
		a.push_back("-c:v"); a.push_back("prores_ks");
		a.push_back("-profile:v"); a.push_back("2");
		a.push_back("-pix_fmt"); a.push_back("yuv422p10le");
		break;
	case CODEC_PRORES_422_HQ:
		a.push_back("-c:v"); a.push_back("prores_ks");
		a.push_back("-profile:v"); a.push_back("3");
		a.push_back("-pix_fmt"); a.push_back("yuv422p10le");
		break;
	case CODEC_PRORES_4444_ALPHA:
		a.push_back("-c:v"); a.push_back("prores_ks");
		a.push_back("-profile:v"); a.push_back("4");
		a.push_back("-pix_fmt"); a.push_back("yuva444p10le");
		break;
	case CODEC_PRORES_4444_XQ_ALPHA:
		a.push_back("-c:v"); a.push_back("prores_ks");
		a.push_back("-profile:v"); a.push_back("5");
		a.push_back("-pix_fmt"); a.push_back("yuva444p10le");
		break;
	case CODEC_H264:
	default:
		a.push_back("-c:v"); a.push_back("libx264");
		a.push_back("-pix_fmt"); a.push_back("yuv420p");
		break;
	}

	if (opts.data_rate_kbps > 0) {
		std::snprintf(buf, sizeof(buf), "%dk", opts.data_rate_kbps);
		a.push_back("-b:v"); a.push_back(buf);
		a.push_back("-maxrate"); a.push_back(buf);
	}

	if (opts.audio_enabled) {
		a.push_back("-c:a"); a.push_back("aac");
		std::snprintf(buf, sizeof(buf), "%d", std::max(8000, opts.audio_sample_rate));
		a.push_back("-ar"); a.push_back(buf);
		std::snprintf(buf, sizeof(buf), "%d", (opts.audio_channels == 1) ? 1 : 2);
		a.push_back("-ac"); a.push_back(buf);
		std::snprintf(buf, sizeof(buf), "%dk", std::max(32, opts.audio_bitrate_kbps));
		a.push_back("-b:a"); a.push_back(buf);
	} else {
		a.push_back("-an");
	}
	a.push_back(output_path);
	return a;
}

/* === Render Frame, Sequences, OpenGL Frames, Record & Play =============== */

Surface
ExportManager::render_canvas_frame(const Canvas::Handle& canvas, int frame, double fps, int width, int height)
{
	if (!canvas || width <= 0 || height <= 0)
		return Surface();
	canvas->set_time(Time(double(frame) / std::max(1.0, fps)));
	rendering::Renderer::Handle renderer = rendering::Renderer::get_renderer("software");
	if (!renderer) renderer = rendering::Renderer::get_renderer("");
	rendering::Task::Handle task = canvas->get_context(ContextParams()).build_rendering_task();
	if (!task || !renderer)
		return Surface(width, height);
	rendering::SurfaceResource::Handle sr = new rendering::SurfaceResource();
	sr->create(width, height);
	task->target_surface = sr;
	task->target_rect = RectInt(0, 0, width, height);
	task->source_rect = Rect(canvas->rend_desc().get_tl(), canvas->rend_desc().get_br());
	rendering::Task::List list;
	list.push_back(task);
	renderer->run(list);
	rendering::SurfaceResource::LockRead<rendering::SurfaceSW> lock(sr);
	return lock ? lock->get_surface() : Surface(width, height);
}

String
ExportManager::format_sequence_filename(const WriteNodeOptions& opts, int frame)
{
	char num[32];
	const int pad = std::max(1, std::min(8, opts.leading_zeros));
	std::snprintf(num, sizeof(num), "%0*d", pad, frame);
	return join_path(opts.output_dir, opts.prefix + String(num) + ext_for_format(opts.format));
}

std::vector<String>
ExportManager::export_image_sequence(const Canvas::Handle& canvas, const WriteNodeOptions& opts)
{
	std::vector<String> files;
	if (!canvas) return files;
	const int f0 = opts.start_frame;
	const int f1 = std::max(f0, opts.end_frame);
	log_line("Starting Write sequence export: frames " + std::to_string(f0) + ".." + std::to_string(f1));
	for (int f = f0; f <= f1; ++f) {
		const Surface s = render_canvas_frame(canvas, f, opts.fps, opts.width, opts.height);
		const String path = format_sequence_filename(opts, f);
		if (write_surface_format(s, path, opts.format, opts.include_alpha, opts.cryptomatte_channels)) {
			files.push_back(path);
			log_line("Wrote frame " + std::to_string(f) + " -> " + path);
		} else {
			log_line("ERROR writing frame " + std::to_string(f) + " -> " + path);
		}
	}
	return files;
}

std::vector<String>
ExportManager::export_opengl_frames(
	const Canvas::Handle& canvas,
	const String& output_dir,
	const String& prefix,
	int start_frame,
	int end_frame,
	int width,
	int height,
	double fps)
{
	WriteNodeOptions o;
	o.output_dir = output_dir;
	o.prefix = prefix.empty() ? String("gl_") : prefix;
	o.start_frame = start_frame;
	o.end_frame = end_frame;
	o.width = width;
	o.height = height;
	o.fps = fps;
	o.format = EXP_IMG_TGA;
	log_line("Export OpenGL preview frames");
	return export_image_sequence(canvas, o);
}

String
ExportManager::build_play_command(const String& sequence_pattern, double fps, bool loop)
{
	char buf[512];
	std::snprintf(buf, sizeof(buf), "lullaby-play --fps %.2f %s \"%s\"",
		std::max(1.0, fps), loop ? "--loop" : "", sequence_pattern.c_str());
	return String(buf);
}

PlaySession
ExportManager::record_and_play(const Canvas::Handle& canvas, const WriteNodeOptions& opts)
{
	PlaySession ps;
	ps.fps = opts.fps;
	ps.loop = true;
	ps.frame_files = export_image_sequence(canvas, opts);
	const String pattern = join_path(opts.output_dir, opts.prefix + "%0" + std::to_string(std::max(1, opts.leading_zeros)) + "d" + ext_for_format(opts.format));
	ps.player_command = build_play_command(pattern, opts.fps, true);
	log_line("Record & Play ready (" + std::to_string(ps.frame_files.size()) + " frames): " + ps.player_command);
	return ps;
}

/* === Batch Render Queue & Debug Log ====================================== */

String
ExportManager::enqueue_batch_job(const String& scene_name, const WriteNodeOptions& opts)
{
	BatchRenderJob job;
	char buf[32];
	std::snprintf(buf, sizeof(buf), "job_%d", next_job_id_++);
	job.id = String(buf);
	job.scene_name = scene_name;
	job.write_opts = opts;
	job.status = "queued";
	batch_queue_.push_back(job);
	log_line("Queued batch job " + job.id + " (" + scene_name + ")");
	return job.id;
}

int
ExportManager::run_batch_queue(const Canvas::Handle& canvas)
{
	int completed = 0;
	for (size_t i = 0; i < batch_queue_.size(); ++i) {
		if (batch_queue_[i].status != "queued") continue;
		batch_queue_[i].output_files = export_image_sequence(canvas, batch_queue_[i].write_opts);
		batch_queue_[i].status = batch_queue_[i].output_files.empty() ? "failed" : "done";
		if (batch_queue_[i].status == "done") ++completed;
	}
	return completed;
}

bool
ExportManager::export_render_farm_manifest(const String& filepath) const
{
	std::ofstream ofs(filepath.c_str());
	if (!ofs.is_open()) return false;
	ofs << "{\n  \"jobs\": [\n";
	for (size_t i = 0; i < batch_queue_.size(); ++i) {
		const BatchRenderJob& j = batch_queue_[i];
		ofs << "    {\"id\": \"" << json_escape(j.id) << "\", \"scene\": \"" << json_escape(j.scene_name)
		    << "\", \"start\": " << j.write_opts.start_frame << ", \"end\": " << j.write_opts.end_frame
		    << ", \"status\": \"" << j.status << "\"}" << (i + 1 < batch_queue_.size() ? "," : "") << "\n";
	}
	ofs << "  ]\n}\n";
	return ofs.good();
}

bool
ExportManager::write_debug_log(const String& filepath) const
{
	std::ofstream ofs(filepath.c_str());
	if (!ofs.is_open()) return false;
	for (size_t i = 0; i < debug_log_.size(); ++i)
		ofs << debug_log_[i] << "\n";
	return ofs.good();
}

/* === Game Sprite Sheet Exporter ========================================== */

SpriteSheetResult
ExportManager::export_sprite_sheet(const Canvas::Handle& canvas, const SpriteSheetOptions& opts)
{
	SpriteSheetResult res;
	if (!canvas) return res;

	const String out_dir = opts.output_dir.empty() ? default_sprite_export_path_ : opts.output_dir;
	const int f0 = opts.start_frame;
	const int f1 = std::max(f0, opts.end_frame);
	const std::vector<double> scales = opts.resolution_scales.empty() ? std::vector<double>(1, 1.0) : opts.resolution_scales;
	const std::vector<String> pals = opts.palette_names.empty() ? std::vector<String>(1, "Default") : opts.palette_names;

	for (size_t pi = 0; pi < pals.size(); ++pi) {
		for (size_t si = 0; si < scales.size(); ++si) {
			const int fw = std::max(4, static_cast<int>(std::round(opts.frame_width * scales[si])));
			const int fh = std::max(4, static_cast<int>(std::round(opts.frame_height * scales[si])));

			std::vector<Surface> unique_surfs;
			std::vector<SpriteRectEntry> entries;

			for (int f = f0; f <= f1; ++f) {
				Surface cur = render_canvas_frame(canvas, f, opts.fps, fw, fh);
				int matched_idx = -1;
				if (opts.reuse_identical_frames) {
					for (size_t u = 0; u < unique_surfs.size(); ++u) {
						if (surface_mean_diff(cur, unique_surfs[u]) <= opts.reuse_diff_threshold) {
							matched_idx = static_cast<int>(u);
							break;
						}
					}
				}
				SpriteRectEntry e;
				e.source_frame = f;
				e.w = fw; e.h = fh;
				if (matched_idx >= 0) {
					e.atlas_index = matched_idx;
					e.reused = true;
				} else {
					e.atlas_index = static_cast<int>(unique_surfs.size());
					e.reused = false;
					unique_surfs.push_back(cur);
					if (opts.export_sprites_individually) {
						char fbuf[128];
						std::snprintf(fbuf, sizeof(fbuf), "%s_%s_%dx%d_f%04d.png",
							opts.base_name.c_str(), pals[pi].c_str(), fw, fh, f);
						const String sp = join_path(out_dir, String(fbuf));
						if (write_png_16bit(cur, sp, true))
							res.generated_files.push_back(sp);
					}
				}
				entries.push_back(e);
			}

			const int n_unique = std::max(1, static_cast<int>(unique_surfs.size()));
			const int cols = std::max(1, static_cast<int>(std::ceil(std::sqrt(double(n_unique)))));
			const int rows = (n_unique + cols - 1) / cols;
			int aw = cols * fw;
			int ah = rows * fh;
			if (opts.power_of_two) {
				aw = next_pow2(aw);
				ah = next_pow2(ah);
			}

			Surface atlas(aw, ah);
			atlas.clear();
			for (int u = 0; u < static_cast<int>(unique_surfs.size()); ++u) {
				const int ox = (u % cols) * fw;
				const int oy = (u / cols) * fh;
				for (int y = 0; y < fh; ++y)
					for (int x = 0; x < fw; ++x)
						atlas[oy + y][ox + x] = unique_surfs[static_cast<size_t>(u)][y][x];
			}
			for (size_t k = 0; k < entries.size(); ++k) {
				entries[k].x = (entries[k].atlas_index % cols) * fw;
				entries[k].y = (entries[k].atlas_index / cols) * fh;
			}

			char tag[128];
			std::snprintf(tag, sizeof(tag), "%s_%s_%dx%d", opts.base_name.c_str(), pals[pi].c_str(), fw, fh);
			const String atlas_png = join_path(out_dir, String(tag) + ".png");
			write_png_16bit(atlas, atlas_png, true);
			res.generated_files.push_back(atlas_png);

			if (opts.export_xml) {
				const String xmlp = join_path(out_dir, String(tag) + ".xml");
				std::ofstream xfs(xmlp.c_str());
				if (xfs.is_open()) {
					xfs << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
					xfs << "<spritesheets name=\"" << opts.base_name << "\" palette=\"" << pals[pi]
					    << "\" width=\"" << aw << "\" height=\"" << ah << "\">\n";
					for (size_t k = 0; k < entries.size(); ++k) {
						xfs << "  <sprite frame=\"" << entries[k].source_frame
						    << "\" x=\"" << entries[k].x << "\" y=\"" << entries[k].y
						    << "\" w=\"" << entries[k].w << "\" h=\"" << entries[k].h
						    << "\" reused=\"" << (entries[k].reused ? "true" : "false") << "\"/>\n";
					}
					xfs << "</spritesheets>\n";
					res.generated_files.push_back(xmlp);
					if (pi == 0 && si == 0) res.xml_path = xmlp;
				}
			}

			if (opts.export_easeljs_json) {
				const String jp = join_path(out_dir, String(tag) + "_easeljs.json");
				std::ofstream jfs(jp.c_str());
				if (jfs.is_open()) {
					jfs << "{\n  \"images\": [\"" << json_escape(String(tag) + ".png") << "\"],\n";
					jfs << "  \"framerate\": " << opts.fps << ",\n";
					jfs << "  \"frames\": [\n";
					for (size_t k = 0; k < entries.size(); ++k) {
						jfs << "    [" << entries[k].x << ", " << entries[k].y << ", "
						    << entries[k].w << ", " << entries[k].h << "]"
						    << (k + 1 < entries.size() ? "," : "") << "\n";
					}
					jfs << "  ],\n  \"animations\": {\n";
					if (opts.clip_markers.empty()) {
						jfs << "    \"all\": [0, " << (entries.empty() ? 0 : int(entries.size()) - 1) << "]\n";
					} else {
						for (size_t m = 0; m < opts.clip_markers.size(); ++m) {
							const int sidx = std::max(0, opts.clip_markers[m].start_frame - f0);
							const int eidx = std::max(sidx, std::min(int(entries.size()) - 1, opts.clip_markers[m].end_frame - f0));
							jfs << "    \"" << json_escape(opts.clip_markers[m].name) << "\": [" << sidx << ", " << eidx << "]"
							    << (m + 1 < opts.clip_markers.size() ? "," : "") << "\n";
						}
					}
					jfs << "  }\n}\n";
					res.generated_files.push_back(jp);
					if (pi == 0 && si == 0) res.easeljs_json_path = jp;
				}
			}

			if (pi == 0 && si == 0) {
				res.atlas_width = aw;
				res.atlas_height = ah;
				res.unique_frame_count = static_cast<int>(unique_surfs.size());
				res.total_frame_count = static_cast<int>(entries.size());
				res.entries = entries;
			}
		}
	}

	res.success = !res.generated_files.empty();
	log_line("Exported sprite sheet (" + std::to_string(res.generated_files.size()) + " files)");
	return res;
}

/* === Scene & Node Metadata Editor ======================================== */

void
ExportManager::set_scene_metadata(const Canvas::Handle& canvas, const String& key, const String& value)
{
	scene_metadata_[key] = value;
	if (canvas) canvas->set_meta_data(key, value);
}

String
ExportManager::get_scene_metadata(const Canvas::Handle& canvas, const String& key) const
{
	std::map<String, String>::const_iterator it = scene_metadata_.find(key);
	if (it != scene_metadata_.end()) return it->second;
	return canvas ? canvas->get_meta_data(key) : String();
}

void
ExportManager::set_node_metadata(const String& node_id, const String& key, const String& value)
{
	node_metadata_[node_id][key] = value;
}

String
ExportManager::get_node_metadata(const String& node_id, const String& key) const
{
	std::map<String, std::map<String, String> >::const_iterator nit = node_metadata_.find(node_id);
	if (nit == node_metadata_.end()) return String();
	std::map<String, String>::const_iterator kit = nit->second.find(key);
	return (kit != nit->second.end()) ? kit->second : String();
}

String
ExportManager::export_metadata_json(const Canvas::Handle& /*canvas*/) const
{
	std::ostringstream oss;
	oss << "{\n  \"scene\": {";
	size_t idx = 0;
	for (std::map<String, String>::const_iterator it = scene_metadata_.begin(); it != scene_metadata_.end(); ++it, ++idx) {
		if (idx > 0) oss << ", ";
		oss << "\"" << json_escape(it->first) << "\": \"" << json_escape(it->second) << "\"";
	}
	oss << "},\n  \"nodes\": {";
	size_t nidx = 0;
	for (std::map<String, std::map<String, String> >::const_iterator nit = node_metadata_.begin(); nit != node_metadata_.end(); ++nit, ++nidx) {
		if (nidx > 0) oss << ", ";
		oss << "\"" << json_escape(nit->first) << "\": {";
		size_t kidx = 0;
		for (std::map<String, String>::const_iterator kit = nit->second.begin(); kit != nit->second.end(); ++kit, ++kidx) {
			if (kidx > 0) oss << ", ";
			oss << "\"" << json_escape(kit->first) << "\": \"" << json_escape(kit->second) << "\"";
		}
		oss << "}";
	}
	oss << "}\n}\n";
	return oss.str();
}

void
ExportManager::reset_all()
{
	default_sprite_export_path_ = "exports";
	write_opts_ = WriteNodeOptions();
	movie_opts_ = MovieExportOptions();
	batch_queue_.clear();
	debug_log_.clear();
	scene_metadata_.clear();
	node_metadata_.clear();
	next_job_id_ = 1;
}
