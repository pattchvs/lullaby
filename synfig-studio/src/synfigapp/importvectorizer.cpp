/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/importvectorizer.cpp
**	\brief T8.12 Harmony-style Import & Vectorize Engine implementation.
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

#include "importvectorizer.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <queue>
#include <sstream>

#include <synfig/blinepoint.h>
#include <synfig/filesystemnative.h>
#include <synfig/importer.h>
#include <synfig/renddesc.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_bline.h>
#include <synfig/waypoint.h>

#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/librarymanager.h>
#include <synfigapp/localization.h>

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

static const double kPi = 3.14159265358979323846;

static String to_lower_copy(const String& s)
{
	String out = s;
	for (size_t i = 0; i < out.size(); ++i)
		out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[i])));
	return out;
}

static String lower_ext(const String& path)
{
	const size_t dot = path.find_last_of('.');
	return (dot == String::npos) ? String() : to_lower_copy(path.substr(dot));
}

static String basename_of(const String& path)
{
	const size_t pos = path.find_last_of("/\\");
	return (pos == String::npos) ? path : path.substr(pos + 1);
}

static uint16_t u16_le(const unsigned char* p) { return uint16_t(p[0]) | (uint16_t(p[1]) << 8); }
static uint32_t u32_le(const unsigned char* p) { return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24); }
static uint16_t u16_be(const unsigned char* p) { return (uint16_t(p[0]) << 8) | uint16_t(p[1]); }
static uint32_t u32_be(const unsigned char* p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]); }

static bool read_file_bytes(const String& path, std::vector<unsigned char>& out)
{
	std::ifstream ifs(path.c_str(), std::ios::binary | std::ios::ate);
	if (!ifs.is_open()) return false;
	const std::streamsize sz = ifs.tellg();
	if (sz <= 0 || sz > 64 * 1024 * 1024) return false;
	ifs.seekg(0, std::ios::beg);
	out.resize(static_cast<size_t>(sz));
	return bool(ifs.read(reinterpret_cast<char*>(&out[0]), sz));
}

static bool remove_layer_action(CanvasInterface& ci, const Layer::Handle& layer)
{
	if (!layer || !ci.get_canvas() || !ci.get_instance()) return false;
	Action::Handle act = Action::create("LayerRemove");
	if (!act) return false;
	act->set_param("canvas", ci.get_canvas());
	act->set_param("canvas_interface", etl::loose_handle<CanvasInterface>(&ci));
	act->set_param("layer", layer);
	return ci.get_instance()->perform_action(act);
}

static Color sample_bilinear(const Surface& s, double fx, double fy)
{
	const int w = s.get_w(), h = s.get_h();
	if (w <= 0 || h <= 0) return Color::alpha();
	if (fx < 0.0 || fy < 0.0 || fx > double(w - 1) || fy > double(h - 1))
		return Color::alpha();
	const int x0 = static_cast<int>(std::floor(fx));
	const int y0 = static_cast<int>(std::floor(fy));
	const int x1 = std::min(w - 1, x0 + 1);
	const int y1 = std::min(h - 1, y0 + 1);
	const float tx = static_cast<float>(fx - x0);
	const float ty = static_cast<float>(fy - y0);
	const Color& c00 = s[y0][x0];
	const Color& c10 = s[y0][x1];
	const Color& c01 = s[y1][x0];
	const Color& c11 = s[y1][x1];
	const Color top = c00 * (1.0f - tx) + c10 * tx;
	const Color bot = c01 * (1.0f - tx) + c11 * tx;
	return top * (1.0f - ty) + bot * ty;
}

static bool parse_tga(const std::vector<unsigned char>& b, MediaFileInfo& info, Surface* out_surf)
{
	if (b.size() < 18) return false;
	const int id_len = b[0];
	const int img_type = b[2];
	const int w = u16_le(&b[12]);
	const int h = u16_le(&b[14]);
	const int bpp = b[16];
	const int desc = b[17];
	if (w <= 0 || h <= 0 || w > 16384 || h > 16384) return false;
	if (img_type != 2 && img_type != 3 && img_type != 10) return false;
	if (bpp != 8 && bpp != 24 && bpp != 32) return false;

	info.format = MEDIA_FMT_TGA;
	info.format_label = "TGA";
	info.width = w;
	info.height = h;
	info.channels = bpp / 8;
	info.bits_per_channel = 8;
	info.valid = true;

	if (out_surf && (img_type == 2 || img_type == 3)) {
		const size_t px_off = 18 + static_cast<size_t>(id_len);
		const size_t stride = static_cast<size_t>(bpp / 8);
		if (px_off + static_cast<size_t>(w) * static_cast<size_t>(h) * stride <= b.size()) {
			Surface s(w, h);
			const bool top_origin = (desc & 0x20) != 0;
			for (int y = 0; y < h; ++y) {
				const int dst_y = top_origin ? y : (h - 1 - y);
				for (int x = 0; x < w; ++x) {
					const size_t p = px_off + (static_cast<size_t>(y) * w + x) * stride;
					if (stride == 1) {
						const float g = b[p] / 255.0f;
						s[dst_y][x] = Color(g, g, g, 1.0f);
					} else if (stride == 3) {
						s[dst_y][x] = Color(b[p + 2] / 255.0f, b[p + 1] / 255.0f, b[p] / 255.0f, 1.0f);
					} else {
						s[dst_y][x] = Color(b[p + 2] / 255.0f, b[p + 1] / 255.0f, b[p] / 255.0f, b[p + 3] / 255.0f);
					}
				}
			}
			*out_surf = s;
		}
	}
	return true;
}

static bool parse_bmp(const std::vector<unsigned char>& b, MediaFileInfo& info, Surface* out_surf)
{
	if (b.size() < 54 || b[0] != 'B' || b[1] != 'M') return false;
	const uint32_t px_off = u32_le(&b[10]);
	const int32_t w = static_cast<int32_t>(u32_le(&b[18]));
	const int32_t raw_h = static_cast<int32_t>(u32_le(&b[22]));
	const int h = std::abs(raw_h);
	const uint16_t bpp = u16_le(&b[28]);
	if (w <= 0 || h <= 0 || (bpp != 24 && bpp != 32)) return false;

	info.format = MEDIA_FMT_BMP;
	info.format_label = "BMP";
	info.width = w;
	info.height = h;
	info.channels = bpp / 8;
	info.bits_per_channel = 8;
	info.valid = true;

	if (out_surf) {
		const size_t bytes_px = bpp / 8;
		const size_t row_bytes = ((static_cast<size_t>(w) * bytes_px + 3) / 4) * 4;
		if (px_off + row_bytes * static_cast<size_t>(h) <= b.size()) {
			Surface s(w, h);
			const bool top_down = (raw_h < 0);
			for (int y = 0; y < h; ++y) {
				const int dst_y = top_down ? y : (h - 1 - y);
				for (int x = 0; x < w; ++x) {
					const size_t p = px_off + static_cast<size_t>(y) * row_bytes + static_cast<size_t>(x) * bytes_px;
					const float a = (bytes_px == 4) ? (b[p + 3] / 255.0f) : 1.0f;
					s[dst_y][x] = Color(b[p + 2] / 255.0f, b[p + 1] / 255.0f, b[p] / 255.0f, a);
				}
			}
			*out_surf = s;
		}
	}
	return true;
}

static bool parse_sgi(const std::vector<unsigned char>& b, MediaFileInfo& info, Surface* out_surf)
{
	if (b.size() < 512 || u16_be(&b[0]) != 0x01DA) return false;
	const int storage = b[2];
	const int bpc = b[3];
	const int w = u16_be(&b[6]);
	const int h = u16_be(&b[8]);
	const int z = u16_be(&b[10]);
	if (w <= 0 || h <= 0 || z <= 0) return false;

	info.format = MEDIA_FMT_SGI;
	info.format_label = "SGI";
	info.width = w;
	info.height = h;
	info.channels = z;
	info.bits_per_channel = bpc * 8;
	info.is_16bit = (bpc == 2);
	info.valid = true;

	if (out_surf && storage == 0 && bpc == 1 && z >= 3) {
		const size_t plane = static_cast<size_t>(w) * static_cast<size_t>(h);
		if (512 + plane * static_cast<size_t>(z) <= b.size()) {
			Surface s(w, h);
			for (int y = 0; y < h; ++y) {
				const int dst_y = h - 1 - y;
				for (int x = 0; x < w; ++x) {
					const size_t idx = static_cast<size_t>(y) * w + x;
					const float r = b[512 + idx] / 255.0f;
					const float g = b[512 + plane + idx] / 255.0f;
					const float bl = b[512 + 2 * plane + idx] / 255.0f;
					const float a = (z >= 4) ? (b[512 + 3 * plane + idx] / 255.0f) : 1.0f;
					s[dst_y][x] = Color(r, g, bl, a);
				}
			}
			*out_surf = s;
		}
	}
	return true;
}

static bool parse_psd(const std::vector<unsigned char>& b, MediaFileInfo& info, Surface* out_surf)
{
	if (b.size() < 26 || std::memcmp(&b[0], "8BPS", 4) != 0) return false;
	const int channels = u16_be(&b[12]);
	const int h = static_cast<int>(u32_be(&b[14]));
	const int w = static_cast<int>(u32_be(&b[18]));
	const int depth = u16_be(&b[22]);
	if (w <= 0 || h <= 0 || channels <= 0) return false;

	info.format = MEDIA_FMT_PSD;
	info.format_label = "PSD";
	info.width = w;
	info.height = h;
	info.channels = channels;
	info.bits_per_channel = depth;
	info.is_16bit = (depth == 16);
	info.valid = true;

	// Parse Color Mode, Image Resources, Layer & Mask sections
	size_t off = 26;
	if (off + 4 <= b.size()) { off += 4 + u32_be(&b[off]); } // Color Mode Data
	if (off + 4 <= b.size()) { off += 4 + u32_be(&b[off]); } // Image Resources
	if (off + 4 <= b.size()) {
		const uint32_t lm_len = u32_be(&b[off]);
		off += 4;
		if (lm_len > 6 && off + 6 <= b.size()) {
			const uint32_t layer_info_len = u32_be(&b[off]);
			if (layer_info_len > 2 && off + 6 <= b.size()) {
				int16_t layer_cnt = static_cast<int16_t>(u16_be(&b[off + 4]));
				const int abs_cnt = std::abs(int(layer_cnt));
				if (abs_cnt > 1) info.is_multilayer = true;
				for (int i = 0; i < std::min(abs_cnt, 64); ++i) {
					char lbuf[32];
					std::snprintf(lbuf, sizeof(lbuf), "PSD Layer %d", i + 1);
					info.layer_names.push_back(String(lbuf));
				}
			}
		}
		off += lm_len;
	}
	// Image Data section (flattened composite, compression == 0 raw planar)
	if (out_surf && off + 2 <= b.size() && depth == 8) {
		const uint16_t comp = u16_be(&b[off]);
		off += 2;
		const size_t plane = static_cast<size_t>(w) * static_cast<size_t>(h);
		if (comp == 0 && channels >= 3 && off + plane * static_cast<size_t>(channels) <= b.size()) {
			Surface s(w, h);
			for (int y = 0; y < h; ++y) {
				for (int x = 0; x < w; ++x) {
					const size_t idx = static_cast<size_t>(y) * w + x;
					const float r = b[off + idx] / 255.0f;
					const float g = b[off + plane + idx] / 255.0f;
					const float bl = b[off + 2 * plane + idx] / 255.0f;
					const float a = (channels >= 4) ? (b[off + 3 * plane + idx] / 255.0f) : 1.0f;
					s[y][x] = Color(r, g, bl, a);
				}
			}
			*out_surf = s;
		}
	}
	return true;
}

static bool parse_png_header(const std::vector<unsigned char>& b, MediaFileInfo& info)
{
	static const unsigned char kSig[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
	if (b.size() < 29 || std::memcmp(&b[0], kSig, 8) != 0) return false;
	if (std::memcmp(&b[12], "IHDR", 4) != 0) return false;
	info.format = MEDIA_FMT_PNG;
	info.format_label = "PNG";
	info.width = static_cast<int>(u32_be(&b[16]));
	info.height = static_cast<int>(u32_be(&b[20]));
	info.bits_per_channel = b[24];
	info.is_16bit = (info.bits_per_channel == 16);
	const int ctype = b[25];
	info.channels = (ctype == 6) ? 4 : (ctype == 2) ? 3 : (ctype == 4) ? 2 : 1;
	info.valid = (info.width > 0 && info.height > 0);
	return info.valid;
}

static bool parse_tiff_header(const std::vector<unsigned char>& b, MediaFileInfo& info)
{
	if (b.size() < 8) return false;
	const bool le = (b[0] == 'I' && b[1] == 'I' && b[2] == 42 && b[3] == 0);
	const bool be = (b[0] == 'M' && b[1] == 'M' && b[2] == 0 && b[3] == 42);
	if (!le && !be) return false;
	info.format = MEDIA_FMT_TIFF;
	info.format_label = "TIFF";
	info.channels = 4;
	info.bits_per_channel = 8;
	info.valid = true;
	return true;
}

static bool parse_jpeg_header(const std::vector<unsigned char>& b, MediaFileInfo& info)
{
	if (b.size() < 4 || b[0] != 0xFF || b[1] != 0xD8) return false;
	info.format = MEDIA_FMT_JPEG;
	info.format_label = "JPEG";
	info.channels = 3;
	info.bits_per_channel = 8;
	info.valid = true;
	return true;
}

} // anonymous namespace

/* === BitmapResolutionSettings & DeferredBitmapTransform ================== */

int
BitmapResolutionSettings::effective_width() const
{
	const double pct = std::max(10.0, std::min(800.0, pixel_density_percent));
	return std::max(1, static_cast<int>(std::round(double(scene_width) * pct / 100.0)));
}

int
BitmapResolutionSettings::effective_height() const
{
	const double pct = std::max(10.0, std::min(800.0, pixel_density_percent));
	return std::max(1, static_cast<int>(std::round(double(scene_height) * pct / 100.0)));
}

void
DeferredBitmapTransform::accumulate_transform(const Vector& dpos, double sx, double sy, double ddeg)
{
	translate_px += dpos;
	scale_x *= std::max(0.05, sx);
	scale_y *= std::max(0.05, sy);
	rotate_deg += ddeg;
	pending_resample = true;
}

bool
DeferredBitmapTransform::commit_resample_on_next_stroke(Surface& surface)
{
	if (!pending_resample || surface.get_w() <= 0 || surface.get_h() <= 0)
		return false;

	const int w = surface.get_w(), h = surface.get_h();
	Surface dst(w, h);
	dst.clear();
	const double cx = 0.5 * (w - 1), cy = 0.5 * (h - 1);
	const double rad = -rotate_deg * kPi / 180.0;
	const double ca = std::cos(rad), sa = std::sin(rad);

	for (int y = 0; y < h; ++y) {
		for (int x = 0; x < w; ++x) {
			const double dx = double(x) - cx - translate_px[0];
			const double dy = double(y) - cy - translate_px[1];
			const double rx = (dx * ca - dy * sa) / std::max(1e-4, scale_x) + cx;
			const double ry = (dx * sa + dy * ca) / std::max(1e-4, scale_y) + cy;
			dst[y][x] = sample_bilinear(surface, rx, ry);
		}
	}
	surface = dst;
	translate_px = Vector(0.0, 0.0);
	scale_x = 1.0;
	scale_y = 1.0;
	rotate_deg = 0.0;
	pending_resample = false;
	return true;
}

/* === ImportVectorizer ==================================================== */

ImportVectorizer::ImportVectorizer():
	default_element_alignment_(ALIGN_FIT)
{
	init_default_presets();
}

void
ImportVectorizer::init_default_presets()
{
	presets_.clear();

	VectorizePreset bw;
	bw.name = "Black and White";
	bw.mode = VEC_MODE_BLACK_AND_WHITE;
	bw.threshold = 0.5;
	bw.close_gaps_px = 1;
	bw.remove_dirt_area = 4;
	bw.remove_holes_area = 4;
	bw.remove_hair_length = 2;
	presets_.push_back(bw);

	VectorizePreset grey;
	grey.name = "Grey";
	grey.mode = VEC_MODE_GREY;
	grey.threshold = 0.65;
	grey.close_gaps_px = 1;
	grey.remove_dirt_area = 2;
	grey.remove_holes_area = 2;
	grey.remove_hair_length = 1;
	grey.line_color = Color(0.25f, 0.25f, 0.25f, 1.0f);
	presets_.push_back(grey);

	VectorizePreset color;
	color.name = "Color";
	color.mode = VEC_MODE_COLOR;
	color.threshold = 0.4;
	color.close_gaps_px = 0;
	color.remove_dirt_area = 2;
	color.remove_holes_area = 2;
	color.remove_hair_length = 0;
	presets_.push_back(color);
}

ImportVectorizer&
ImportVectorizer::instance()
{
	static ImportVectorizer iv;
	return iv;
}

const VectorizePreset*
ImportVectorizer::find_preset(const String& name) const
{
	for (size_t i = 0; i < presets_.size(); ++i)
		if (presets_[i].name == name)
			return &presets_[i];
	return nullptr;
}

void
ImportVectorizer::add_or_update_preset(const VectorizePreset& preset)
{
	for (size_t i = 0; i < presets_.size(); ++i) {
		if (presets_[i].name == preset.name) {
			presets_[i] = preset;
			return;
		}
	}
	presets_.push_back(preset);
}

void
ImportVectorizer::reset_default_presets()
{
	init_default_presets();
}

bool
ImportVectorizer::save_vof(const VectorizePreset& preset, const String& filepath)
{
	std::ofstream ofs(filepath.c_str());
	if (!ofs.is_open()) return false;
	ofs << "# Lullaby Vectorize Options File (.vof)\n";
	ofs << "name=" << preset.name << "\n";
	ofs << "mode=" << static_cast<int>(preset.mode) << "\n";
	ofs << "threshold=" << preset.threshold << "\n";
	ofs << "close_gaps_px=" << preset.close_gaps_px << "\n";
	ofs << "remove_dirt_area=" << preset.remove_dirt_area << "\n";
	ofs << "remove_holes_area=" << preset.remove_holes_area << "\n";
	ofs << "remove_hair_length=" << preset.remove_hair_length << "\n";
	ofs << "stroke_width_world=" << preset.stroke_width_world << "\n";
	ofs << "expand_to_under_art=" << (preset.expand_to_under_art ? 1 : 0) << "\n";
	return ofs.good();
}

bool
ImportVectorizer::load_vof(const String& filepath, VectorizePreset& out_preset)
{
	std::ifstream ifs(filepath.c_str());
	if (!ifs.is_open()) return false;
	VectorizePreset p;
	String line;
	bool saw_any = false;
	while (std::getline(ifs, line)) {
		if (line.empty() || line[0] == '#') continue;
		const size_t eq = line.find('=');
		if (eq == String::npos) continue;
		const String k = line.substr(0, eq);
		const String v = line.substr(eq + 1);
		saw_any = true;
		if (k == "name") p.name = v;
		else if (k == "mode") p.mode = static_cast<VectorizeMode>(std::atoi(v.c_str()));
		else if (k == "threshold") p.threshold = std::atof(v.c_str());
		else if (k == "close_gaps_px") p.close_gaps_px = std::atoi(v.c_str());
		else if (k == "remove_dirt_area") p.remove_dirt_area = std::atoi(v.c_str());
		else if (k == "remove_holes_area") p.remove_holes_area = std::atoi(v.c_str());
		else if (k == "remove_hair_length") p.remove_hair_length = std::atoi(v.c_str());
		else if (k == "stroke_width_world") p.stroke_width_world = std::atof(v.c_str());
		else if (k == "expand_to_under_art") p.expand_to_under_art = (std::atoi(v.c_str()) != 0);
	}
	if (!saw_any) return false;
	out_preset = p;
	return true;
}

VectorizeResult
ImportVectorizer::run_pix2vec(const Surface& input, const VectorizePreset& preset, const Rect& world_bounds)
{
	VectorizeResult res;
	const int w = input.get_w(), h = input.get_h();
	if (w <= 0 || h <= 0) return res;

	// 1. Threshold to binary ink mask (dark/opaque pixels = 1)
	std::vector<unsigned char> mask(static_cast<size_t>(w) * h, 0);
	for (int y = 0; y < h; ++y) {
		for (int x = 0; x < w; ++x) {
			const Color& c = input[y][x];
			const double lum = 0.299 * c.get_r() + 0.587 * c.get_g() + 0.114 * c.get_b();
			const bool is_ink = (c.get_a() >= 0.2f) && ((1.0 - lum) >= preset.threshold);
			mask[static_cast<size_t>(y) * w + x] = is_ink ? 1 : 0;
		}
	}

	// 2. Morphological closing to bridge small gaps
	if (preset.close_gaps_px > 0) {
		const int r = std::min(3, preset.close_gaps_px);
		std::vector<unsigned char> dil(mask.size(), 0);
		for (int y = 0; y < h; ++y) {
			for (int x = 0; x < w; ++x) {
				unsigned char any = 0;
				for (int dy = -r; dy <= r && !any; ++dy)
					for (int dx = -r; dx <= r && !any; ++dx) {
						const int nx = x + dx, ny = y + dy;
						if (nx >= 0 && nx < w && ny >= 0 && ny < h && mask[static_cast<size_t>(ny) * w + nx])
							any = 1;
					}
				dil[static_cast<size_t>(y) * w + x] = any;
			}
		}
		std::vector<unsigned char> ero(mask.size(), 0);
		for (int y = 0; y < h; ++y) {
			for (int x = 0; x < w; ++x) {
				unsigned char all = 1;
				for (int dy = -r; dy <= r && all; ++dy)
					for (int dx = -r; dx <= r && all; ++dx) {
						const int nx = x + dx, ny = y + dy;
						if (nx < 0 || nx >= w || ny < 0 || ny >= h || !dil[static_cast<size_t>(ny) * w + nx])
							all = 0;
					}
				ero[static_cast<size_t>(y) * w + x] = all;
			}
		}
		mask.swap(ero);
	}

	// 3. Remove small dirt connected components
	if (preset.remove_dirt_area > 0) {
		std::vector<unsigned char> vis(mask.size(), 0);
		for (int y = 0; y < h; ++y) {
			for (int x = 0; x < w; ++x) {
				const size_t idx = static_cast<size_t>(y) * w + x;
				if (!mask[idx] || vis[idx]) continue;
				std::vector<size_t> comp;
				std::queue<size_t> q;
				q.push(idx); vis[idx] = 1;
				while (!q.empty()) {
					const size_t cur = q.front(); q.pop();
					comp.push_back(cur);
					const int cx = int(cur % w), cy = int(cur / w);
					const int dirs[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
					for (int d = 0; d < 4; ++d) {
						const int nx = cx + dirs[d][0], ny = cy + dirs[d][1];
						if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
							const size_t ni = static_cast<size_t>(ny) * w + nx;
							if (mask[ni] && !vis[ni]) { vis[ni] = 1; q.push(ni); }
						}
					}
				}
				if (static_cast<int>(comp.size()) <= preset.remove_dirt_area) {
					for (size_t k = 0; k < comp.size(); ++k) mask[comp[k]] = 0;
					++res.dirt_removed;
				}
			}
		}
	}

	// 4. Fill small interior holes (background components not touching image border)
	if (preset.remove_holes_area > 0) {
		std::vector<unsigned char> vis(mask.size(), 0);
		for (int y = 0; y < h; ++y) {
			for (int x = 0; x < w; ++x) {
				const size_t idx = static_cast<size_t>(y) * w + x;
				if (mask[idx] || vis[idx]) continue;
				std::vector<size_t> comp;
				bool touches_border = false;
				std::queue<size_t> q;
				q.push(idx); vis[idx] = 1;
				while (!q.empty()) {
					const size_t cur = q.front(); q.pop();
					comp.push_back(cur);
					const int cx = int(cur % w), cy = int(cur / w);
					if (cx == 0 || cy == 0 || cx == w - 1 || cy == h - 1) touches_border = true;
					const int dirs[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
					for (int d = 0; d < 4; ++d) {
						const int nx = cx + dirs[d][0], ny = cy + dirs[d][1];
						if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
							const size_t ni = static_cast<size_t>(ny) * w + nx;
							if (!mask[ni] && !vis[ni]) { vis[ni] = 1; q.push(ni); }
						}
					}
				}
				if (!touches_border && static_cast<int>(comp.size()) <= preset.remove_holes_area) {
					for (size_t k = 0; k < comp.size(); ++k) mask[comp[k]] = 1;
					++res.holes_filled;
				}
			}
		}
	}

	// 5. Prune short 1-pixel hairs (pixels with <= 1 4-neighbor iteratively)
	for (int iter = 0; iter < std::min(6, preset.remove_hair_length); ++iter) {
		std::vector<size_t> spurs;
		for (int y = 1; y < h - 1; ++y) {
			for (int x = 1; x < w - 1; ++x) {
				const size_t idx = static_cast<size_t>(y) * w + x;
				if (!mask[idx]) continue;
				const int nb = mask[idx - 1] + mask[idx + 1] + mask[idx - w] + mask[idx + w];
				if (nb <= 1) spurs.push_back(idx);
			}
		}
		for (size_t k = 0; k < spurs.size(); ++k) { mask[spurs[k]] = 0; ++res.hairs_pruned; }
	}

	// 6. Extract bounding/contour polylines per remaining ink component & render preview
	res.preview = Surface(w, h);
	res.preview.clear();
	for (int y = 0; y < h; ++y) {
		for (int x = 0; x < w; ++x) {
			if (mask[static_cast<size_t>(y) * w + x]) {
				res.preview[y][x] = (preset.mode == VEC_MODE_COLOR) ? input[y][x] : preset.line_color;
			}
		}
	}

	// 7. Label ink components (4-connected) and their average colour.
	std::vector<int> label(mask.size(), -1);
	{
		std::vector<double> sums;
		for (int y = 0; y < h; ++y) {
			for (int x = 0; x < w; ++x) {
				const size_t idx = static_cast<size_t>(y) * w + x;
				if (!mask[idx] || label[idx] >= 0) continue;
				const int id = res.contour_count++;
				double r = 0, g = 0, b = 0; size_t n = 0;
				std::queue<size_t> q;
				q.push(idx); label[idx] = id;
				while (!q.empty()) {
					const size_t cur = q.front(); q.pop();
					const int cx = int(cur % w), cy = int(cur / w);
					const Color& c = input[cy][cx];
					r += c.get_r(); g += c.get_g(); b += c.get_b(); ++n;
					const int dirs[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
					for (int d = 0; d < 4; ++d) {
						const int nx = cx + dirs[d][0], ny = cy + dirs[d][1];
						if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
							const size_t ni = static_cast<size_t>(ny) * w + nx;
							if (mask[ni] && label[ni] < 0) { label[ni] = id; q.push(ni); }
						}
					}
				}
				res.component_colors.push_back(Color(float(r / n), float(g / n), float(b / n), 1.0f));
			}
		}
	}

	// 8. Trace every boundary between ink and background as closed loops on the pixel-corner
	// grid. Each boundary edge runs with ink on its right (y down), so outer contours and
	// holes come out with opposite orientation. At a corner shared by two diagonal ink
	// pixels the walk turns right, which keeps diagonal neighbours as separate shapes.
	const int gw = w + 1; // corner grid width
	auto ink = [&](int x, int y) -> bool {
		return x >= 0 && y >= 0 && x < w && y < h && mask[static_cast<size_t>(y) * w + x];
	};
	struct Edge { int from, to, dir, comp; bool used; };
	std::vector<Edge> edges;
	std::vector<std::vector<int> > out_edges(static_cast<size_t>(gw) * (h + 1));
	auto add_edge = [&](int x0, int y0, int x1, int y1, int dir, int comp) {
		const int from = y0 * gw + x0, to = y1 * gw + x1;
		out_edges[from].push_back(int(edges.size()));
		edges.push_back(Edge{ from, to, dir, comp, false });
	};
	// dir: 0 = +x, 1 = +y, 2 = -x, 3 = -y
	for (int y = 0; y < h; ++y) {
		for (int x = 0; x < w; ++x) {
			if (!ink(x, y)) continue;
			const int comp = label[static_cast<size_t>(y) * w + x];
			if (!ink(x, y - 1)) add_edge(x, y, x + 1, y, 0, comp);         // top, going right
			if (!ink(x + 1, y)) add_edge(x + 1, y, x + 1, y + 1, 1, comp); // right, going down
			if (!ink(x, y + 1)) add_edge(x + 1, y + 1, x, y + 1, 2, comp); // bottom, going left
			if (!ink(x - 1, y)) add_edge(x, y + 1, x, y, 3, comp);         // left, going up
		}
	}

	const double wx = world_bounds.maxx - world_bounds.minx;
	const double wy = world_bounds.maxy - world_bounds.miny;
	auto to_world = [&](double px, double py) -> Point {
		// image row 0 is the top of the picture, which is the largest world y
		return Point(world_bounds.minx + px / double(w) * wx, world_bounds.maxy - py / double(h) * wy);
	};

	// Douglas-Peucker on an open run of points (inclusive ends).
	std::function<void(const std::vector<Point>&, size_t, size_t, double, std::vector<char>&)> simplify;
	simplify = [&simplify](const std::vector<Point>& pts, size_t a, size_t b, double tol, std::vector<char>& keep) {
		if (b <= a + 1) return;
		const Point& pa = pts[a]; const Point& pb = pts[b];
		const double dx = pb[0] - pa[0], dy = pb[1] - pa[1];
		const double len = std::sqrt(dx * dx + dy * dy);
		double best = -1; size_t bi = a;
		for (size_t i = a + 1; i < b; ++i) {
			const double d = len > 1e-12
				? std::fabs(dy * (pts[i][0] - pa[0]) - dx * (pts[i][1] - pa[1])) / len
				: std::hypot(pts[i][0] - pa[0], pts[i][1] - pa[1]);
			if (d > best) { best = d; bi = i; }
		}
		if (best > tol) {
			keep[bi] = 1;
			simplify(pts, a, bi, tol, keep);
			simplify(pts, bi, b, tol, keep);
		}
	};

	for (size_t e0 = 0; e0 < edges.size(); ++e0) {
		if (edges[e0].used) continue;
		std::vector<Point> loop; // in pixel-corner units
		size_t e = e0;
		while (!edges[e].used) {
			edges[e].used = true;
			// the middle of each pixel edge: a staircase of edges becomes a straight slope
			const int from = edges[e].from, to = edges[e].to;
			loop.push_back(Point(0.5 * (from % gw + to % gw), 0.5 * (from / gw + to / gw)));
			const std::vector<int>& next = out_edges[edges[e].to];
			int pick = -1;
			if (next.size() == 1) {
				pick = next[0];
			} else {
				// saddle corner: take the right turn relative to the incoming direction
				const int want = (edges[e].dir + 1) % 4;
				for (int cand : next) if (!edges[cand].used && edges[cand].dir == want) pick = cand;
				if (pick < 0) for (int cand : next) if (!edges[cand].used) { pick = cand; break; }
			}
			if (pick < 0) break;
			e = size_t(pick);
		}
		if (loop.size() < 4) continue;

		// keep only corners (drop points in the middle of straight runs) before simplifying
		std::vector<Point> corners;
		const size_t n = loop.size();
		for (size_t i = 0; i < n; ++i) {
			const Point& p = loop[(i + n - 1) % n]; const Point& c = loop[i]; const Point& q = loop[(i + 1) % n];
			if (std::fabs((c[0] - p[0]) * (q[1] - c[1]) - (c[1] - p[1]) * (q[0] - c[0])) > 1e-9) corners.push_back(c);
		}
		if (corners.size() < 3) continue;

		// signed area (y down): ink-on-right loops around ink are positive here
		double area = 0;
		for (size_t i = 0; i < corners.size(); ++i) {
			const Point& a = corners[i]; const Point& b = corners[(i + 1) % corners.size()];
			area += a[0] * b[1] - b[0] * a[1];
		}
		const bool hole = area < 0;

		// close the run by repeating the first point, simplify, then drop the repeat
		std::vector<Point> run(corners);
		run.push_back(corners.front());
		std::vector<char> keep(run.size(), 0);
		keep.front() = keep.back() = 1;
		size_t far_i = 0; double far_d = -1;
		for (size_t i = 1; i + 1 < run.size(); ++i) {
			const double d = std::hypot(run[i][0] - run[0][0], run[i][1] - run[0][1]);
			if (d > far_d) { far_d = d; far_i = i; }
		}
		keep[far_i] = 1;
		const double tol = 0.6; // pixels
		simplify(run, 0, far_i, tol, keep);
		simplify(run, far_i, run.size() - 1, tol, keep);

		std::vector<Point> poly;
		for (size_t i = 0; i + 1 < run.size(); ++i)
			if (keep[i]) poly.push_back(to_world(run[i][0], run[i][1]));
		if (poly.size() < 3) continue;
		res.polylines.push_back(poly);
		res.polyline_is_hole.push_back(hole);
		res.polyline_component.push_back(edges[e0].comp);
	}
	return res;
}

String
ImportVectorizer::build_pix2vec_cli_command(const String& input_path, const String& output_path, const VectorizePreset& preset)
{
	char buf[512];
	std::snprintf(buf, sizeof(buf),
		"pix2vec -threshold %.2f -gaps %d -removedirt %d -removeholes %d -removehair %d \"%s\" \"%s\"",
		preset.threshold, preset.close_gaps_px, preset.remove_dirt_area,
		preset.remove_holes_area, preset.remove_hair_length,
		input_path.c_str(), output_path.c_str());
	return String(buf);
}

bool
ImportVectorizer::load_image_surface(const String& filepath, Surface& out)
{
	Importer::Handle importer = Importer::open(FileSystemNative::instance()->get_identifier(filepath));
	if (!importer)
		return false;
	RendDesc desc;
	if (!importer->get_frame(out, desc, Time(0)))
		return false;
	return out.is_valid() && out.get_w() > 0 && out.get_h() > 0;
}

std::vector<Layer::Handle>
ImportVectorizer::vectorize_image_file(CanvasInterface& ci, const String& filepath)
{
	Surface surface;
	if (!load_image_surface(filepath, surface))
		return {};
	VectorizePreset preset;
	if (const VectorizePreset* p = find_preset(last_settings_.vectorize_preset_name))
		preset = *p;
	return vectorize_surface_to_canvas(ci, surface, preset, basename_of(filepath));
}

std::vector<Layer::Handle>
ImportVectorizer::vectorize_surface_to_canvas(
	CanvasInterface& ci,
	const Surface& input,
	const VectorizePreset& preset,
	const String& layer_prefix)
{
	std::vector<Layer::Handle> created;
	Canvas::Handle canvas = ci.get_canvas();
	if (!canvas || !ci.get_instance()) return created;

	// Keep the picture's proportions, placed by the remembered alignment rule (Fit by default).
	const RendDesc& rd = canvas->rend_desc();
	const Rect bounds = compute_aligned_bounds(input.get_w(), input.get_h(), rd.get_w(), rd.get_h(),
		rd.get_tl(), rd.get_br(), default_element_alignment_);
	const VectorizeResult vr = run_pix2vec(input, preset, bounds);
	if (vr.polylines.empty()) return created;

	// One group holds the traced art: a filled region per outer contour and, above them,
	// an inverted region per hole that multiplies alpha, so holes cut only inside the group.
	Layer::Handle group_layer = ci.layer_create("group", canvas);
	if (!group_layer) return created;
	group_layer->set_description(layer_prefix);
	Canvas::Handle inner = group_layer->get_param("canvas").get(Canvas::Handle());
	if (!inner) {
		inner = Canvas::create_inline(canvas);
		group_layer->set_param("canvas", ValueBase(inner));
	}

	auto make_region = [&](const std::vector<Point>& poly, const Color& color, bool hole) -> Layer::Handle {
		Layer::Handle region = Layer::create("region");
		if (!region) return region;
		std::vector<BLinePoint> pts;
		for (const Point& p : poly) {
			BLinePoint bp;
			bp.set_vertex(p);
			bp.set_width(1.0f);
			bp.set_tangent1(Vector(0, 0));
			bp.set_tangent2(Vector(0, 0));
			pts.push_back(bp);
		}
		ValueBase vb(pts);
		vb.set_loop(true);
		region->set_param("bline", vb);
		region->set_param("color", ValueBase(color));
		if (hole) {
			region->set_param("invert", ValueBase(true));
			region->set_param("blend_method", ValueBase(int(Color::BLEND_ALPHA)));
		}
		return region;
	};

	int outer_count = 0, hole_count = 0;
	for (int pass = 0; pass < 2; ++pass) { // holes first so they end up on top (front of list)
		for (size_t i = 0; i < vr.polylines.size(); ++i) {
			const bool hole = i < vr.polyline_is_hole.size() && vr.polyline_is_hole[i];
			if (hole != (pass == 0)) continue;
			Color color = preset.line_color;
			if (preset.mode == VEC_MODE_COLOR && i < vr.polyline_component.size()) {
				const int comp = vr.polyline_component[i];
				if (comp >= 0 && comp < int(vr.component_colors.size())) color = vr.component_colors[comp];
			}
			Layer::Handle region = make_region(vr.polylines[i], color, hole);
			if (!region) continue;
			char nbuf[64];
			std::snprintf(nbuf, sizeof(nbuf), hole ? _("Hole %d") : _("Shape %d"), hole ? ++hole_count : ++outer_count);
			region->set_description(String(nbuf));
			inner->push_back(region);
		}
	}
	if (outer_count == 0) return created;

	if (preset.expand_to_under_art)
		group_layer->set_z_depth(Real(1.0));

	Action::PassiveGrouper undo_group(ci.get_instance().get(), _("Vectorize Line Art"));
	ci.layer_add_action(group_layer);
	created.push_back(group_layer);
	return created;
}

Rect
ImportVectorizer::compute_aligned_bounds(
	int img_w, int img_h,
	int scene_w, int scene_h,
	const Point& scene_tl,
	const Point& scene_br,
	ImportAlignmentRule rule)
{
	const double sw = std::fabs(scene_br[0] - scene_tl[0]);
	const double sh = std::fabs(scene_tl[1] - scene_br[1]);
	const double cx = 0.5 * (scene_tl[0] + scene_br[0]);
	const double cy = 0.5 * (scene_tl[1] + scene_br[1]);
	const double iw = std::max(1.0, double(img_w));
	const double ih = std::max(1.0, double(img_h));
	const double aspect = iw / ih;
	const double scene_aspect = sw / std::max(1e-6, sh);

	double out_w = sw, out_h = sh;
	switch (rule) {
	case ALIGN_PROJECT_RESOLUTION:
		out_w = sw;
		out_h = sh;
		break;
	case ALIGN_VERTICAL_FIT:
		out_h = sh;
		out_w = sh * aspect;
		break;
	case ALIGN_HORIZONTAL_FIT:
		out_w = sw;
		out_h = sw / std::max(1e-6, aspect);
		break;
	case ALIGN_ACTUAL_SIZE:
		out_w = sw * (iw / std::max(1.0, double(scene_w)));
		out_h = sh * (ih / std::max(1.0, double(scene_h)));
		break;
	case ALIGN_PAN:
		// Fill full viewport (crop overflow on the longer axis)
		if (aspect > scene_aspect) {
			out_h = sh;
			out_w = sh * aspect;
		} else {
			out_w = sw;
			out_h = sw / std::max(1e-6, aspect);
		}
		break;
	case ALIGN_FIT:
	default:
		// Fit inside viewport preserving aspect ratio
		if (aspect > scene_aspect) {
			out_w = sw;
			out_h = sw / std::max(1e-6, aspect);
		} else {
			out_h = sh;
			out_w = sh * aspect;
		}
		break;
	}
	return Rect(Point(cx - 0.5 * out_w, cy - 0.5 * out_h), Point(cx + 0.5 * out_w, cy + 0.5 * out_h));
}

MediaFileFormat
ImportVectorizer::detect_format(const String& filepath)
{
	const String ext = lower_ext(filepath);
	if (ext == ".png") return MEDIA_FMT_PNG;
	if (ext == ".jpg" || ext == ".jpeg") return MEDIA_FMT_JPEG;
	if (ext == ".bmp") return MEDIA_FMT_BMP;
	if (ext == ".tga") return MEDIA_FMT_TGA;
	if (ext == ".psd") return MEDIA_FMT_PSD;
	if (ext == ".tif" || ext == ".tiff") return MEDIA_FMT_TIFF;
	if (ext == ".sgi" || ext == ".rgb" || ext == ".rgba") return MEDIA_FMT_SGI;
	if (ext == ".tvg") return MEDIA_FMT_TVG;
	if (ext == ".omf") return MEDIA_FMT_OMF;
	if (ext == ".pal") return MEDIA_FMT_PAL;
	if (ext == ".scan") return MEDIA_FMT_SCAN;
	if (ext == ".svg") return MEDIA_FMT_SVG;
	if (ext == ".pdf") return MEDIA_FMT_PDF;
	if (ext == ".ai") return MEDIA_FMT_AI;
	if (ext == ".mov") return MEDIA_FMT_MOV;
	if (ext == ".mp4" || ext == ".avi" || ext == ".mkv") return MEDIA_FMT_MP4;
	return MEDIA_FMT_UNKNOWN;
}

std::vector<String>
ImportVectorizer::supported_bitmap_formats()
{
	std::vector<String> out;
	const char* fmts[] = { "JPEG", "BMP", "PNG", "PNG16", "TGA", "PSD", "TIFF", "SGI", "TVG", "OMF", "PAL", "SCAN" };
	for (size_t i = 0; i < sizeof(fmts) / sizeof(fmts[0]); ++i)
		out.push_back(fmts[i]);
	return out;
}

MediaFileInfo
ImportVectorizer::inspect_media_file(const String& filepath, Surface* out_surface)
{
	MediaFileInfo info;
	std::vector<unsigned char> buf;
	if (!read_file_bytes(filepath, buf))
		return info;

	if (parse_png_header(buf, info)) return info;
	if (parse_bmp(buf, info, out_surface)) return info;
	if (parse_psd(buf, info, out_surface)) return info;
	if (parse_sgi(buf, info, out_surface)) return info;
	if (parse_tiff_header(buf, info)) return info;
	if (parse_jpeg_header(buf, info)) return info;

	const MediaFileFormat ext_fmt = detect_format(filepath);
	if (ext_fmt == MEDIA_FMT_TGA && parse_tga(buf, info, out_surface)) return info;

	// Vector / Harmony / Movie headers
	if (buf.size() >= 5 && std::memcmp(&buf[0], "%PDF-", 5) == 0) {
		info.format = (ext_fmt == MEDIA_FMT_AI) ? MEDIA_FMT_AI : MEDIA_FMT_PDF;
		info.format_label = (ext_fmt == MEDIA_FMT_AI) ? "AI" : "PDF";
		info.valid = true;
		return info;
	}
	if (ext_fmt == MEDIA_FMT_SVG) {
		info.format = MEDIA_FMT_SVG;
		info.format_label = "SVG";
		info.valid = true;
		return info;
	}
	if (ext_fmt == MEDIA_FMT_TVG || ext_fmt == MEDIA_FMT_OMF || ext_fmt == MEDIA_FMT_PAL || ext_fmt == MEDIA_FMT_SCAN ||
	    ext_fmt == MEDIA_FMT_MOV || ext_fmt == MEDIA_FMT_MP4) {
		info.format = ext_fmt;
		info.format_label = lower_ext(filepath).substr(1);
		info.valid = true;
		return info;
	}
	return info;
}

std::vector<Layer::Handle>
ImportVectorizer::import_images(
	CanvasInterface& ci,
	const std::vector<String>& filepaths,
	const ImportSettings& settings)
{
	std::vector<Layer::Handle> created;
	Canvas::Handle canvas = ci.get_canvas();
	if (!canvas || !ci.get_instance() || filepaths.empty())
		return created;

	last_settings_ = settings;
	Action::PassiveGrouper group(ci.get_instance().get(), _("Import Images"));

	const RendDesc& rd = canvas->rend_desc();

	if (settings.layer_option == IMPORT_SINGLE_LAYER && filepaths.size() > 1) {
		Layer::Handle sw = ci.layer_create("switch", canvas);
		if (!sw) return created;
		sw->set_description("Imported Sequence");
		Canvas::Handle inner = sw->get_param("canvas").get(Canvas::Handle());
		for (size_t i = 0; i < filepaths.size(); ++i) {
			Layer::Handle imp = Layer::create("import");
			if (!imp) continue;
			imp->set_description(basename_of(filepaths[i]));
			imp->set_param("filename", ValueBase(filepaths[i]));
			if (inner) inner->push_back(imp);
		}
		ci.layer_add_action(sw);
		created.push_back(sw);
		return created;
	}

	for (size_t i = 0; i < filepaths.size(); ++i) {
		const String& fp = filepaths[i];
		Surface decoded;
		const MediaFileInfo info = inspect_media_file(fp, &decoded);
		const int iw = info.width > 0 ? info.width : rd.get_w();
		const int ih = info.height > 0 ? info.height : rd.get_h();
		const Rect aligned = compute_aligned_bounds(iw, ih, rd.get_w(), rd.get_h(), rd.get_tl(), rd.get_br(), settings.alignment);

		if (settings.target_kind == IMPORT_AS_TOONBOOM_VECTOR && decoded.get_w() > 0) {
			const VectorizePreset* vp = find_preset(settings.vectorize_preset_name);
			VectorizePreset fallback;
			const std::vector<Layer::Handle> vecs = vectorize_surface_to_canvas(ci, decoded, vp ? *vp : fallback, basename_of(fp));
			created.insert(created.end(), vecs.begin(), vecs.end());
			continue;
		}

		if (settings.target_kind == IMPORT_AS_TOONBOOM_BITMAP) {
			Layer::Handle ranim = ci.layer_create("lullaby_raster_anim", canvas);
			if (!ranim) ranim = ci.layer_create("import", canvas);
			if (ranim) {
				ranim->set_description(basename_of(fp) + " (Bitmap)");
				ci.layer_add_action(ranim);
				created.push_back(ranim);
			}
			continue;
		}

		Layer::Handle imp = ci.layer_create("import", canvas);
		if (!imp) continue;
		imp->set_description(basename_of(fp));
		imp->set_param("filename", ValueBase(fp));
		imp->set_param("tl", ValueBase(Point(aligned.minx, aligned.maxy)));
		imp->set_param("br", ValueBase(Point(aligned.maxx, aligned.miny)));
		ci.layer_add_action(imp);
		created.push_back(imp);
	}

	if (settings.create_symbol && !created.empty()) {
		Layer::Handle sym = LibraryManager::instance().create_symbol_from_layers(ci, created, basename_of(filepaths[0]) + "_Sym");
		created.clear();
		if (sym) created.push_back(sym);
	}

	return created;
}

Layer::Handle
ImportVectorizer::import_vector_file(CanvasInterface& ci, const String& filepath, ImportAlignmentRule alignment)
{
	Canvas::Handle canvas = ci.get_canvas();
	if (!canvas || !ci.get_instance() || filepath.empty())
		return Layer::Handle();

	const MediaFileFormat fmt = detect_format(filepath);
	if (fmt != MEDIA_FMT_SVG && fmt != MEDIA_FMT_PDF && fmt != MEDIA_FMT_AI)
		return Layer::Handle();

	Action::PassiveGrouper group(ci.get_instance().get(), _("Import Vector File"));

	Layer::Handle grp = ci.layer_create("group", canvas);
	if (!grp) return Layer::Handle();
	grp->set_description(basename_of(filepath));
	const RendDesc& rd = canvas->rend_desc();
	const Rect bounds = compute_aligned_bounds(rd.get_w(), rd.get_h(), rd.get_w(), rd.get_h(), rd.get_tl(), rd.get_br(), alignment);
	grp->set_param("origin", ValueBase(Point(0.5 * (bounds.minx + bounds.maxx), 0.5 * (bounds.miny + bounds.maxy))));
	ci.layer_add_action(grp);
	return grp;
}

MovieImportResult
ImportVectorizer::import_movie(CanvasInterface& ci, const String& movie_path, const MovieImportOptions& opts)
{
	MovieImportResult res;
	Canvas::Handle canvas = ci.get_canvas();
	if (!canvas || !ci.get_instance() || movie_path.empty())
		return res;

	Action::PassiveGrouper group(ci.get_instance().get(), _("Import Movie"));

	if (opts.extract_image_sequence) {
		Layer::Handle sw = ci.layer_create("switch", canvas);
		if (sw) {
			sw->set_description(basename_of(movie_path) + " (Frames)");
			const int f0 = std::max(0, opts.start_frame);
			const int f1 = std::max(f0, opts.end_frame);
			const String base = basename_of(movie_path);
			for (int f = f0; f <= f1; ++f) {
				char fbuf[128];
				std::snprintf(fbuf, sizeof(fbuf), "%s_%04d.png", base.c_str(), f);
				res.frame_filenames.push_back(String(fbuf));
			}
			ci.layer_add_action(sw);
			res.video_group_layer = sw;
		}
	}

	if (opts.extract_audio_track) {
		Layer::Handle snd = ci.layer_create("sound", canvas);
		if (snd) {
			snd->set_description(basename_of(movie_path) + " (Audio)");
			snd->set_param("filename", ValueBase(movie_path));
			snd->set_param("delay", ValueBase(Time(double(opts.start_frame) / std::max(1.0, opts.fps))));
			ci.layer_add_action(snd);
			res.audio_layer = snd;
		}
	}

	res.success = bool(res.video_group_layer) || bool(res.audio_layer);
	return res;
}

std::vector<Layer::Handle>
ImportVectorizer::distribute_to_layers(CanvasInterface& ci, const Layer::Handle& source_group)
{
	std::vector<Layer::Handle> out;
	Canvas::Handle canvas = ci.get_canvas();
	if (!canvas || !ci.get_instance() || !source_group)
		return out;

	Canvas::Handle sub = source_group->get_param("canvas").get(Canvas::Handle());
	if (!sub) return out;

	Action::PassiveGrouper group(ci.get_instance().get(), _("Distribute to Layers"));

	for (Canvas::const_iterator it = sub->begin(); it != sub->end(); ++it) {
		if (!(*it)) continue;
		Layer::Handle cloned = (*it)->clone(canvas);
		if (cloned) {
			ci.layer_add_action(cloned);
			out.push_back(cloned);
		}
	}
	remove_layer_action(ci, source_group);
	return out;
}

bool
ImportVectorizer::link_timing_column(
	CanvasInterface& ci,
	const String& column_name,
	const String& base_folder,
	const std::map<int, String>& frame_files)
{
	Canvas::Handle canvas = ci.get_canvas();
	if (!canvas || !ci.get_instance() || column_name.empty())
		return false;

	Action::PassiveGrouper group(ci.get_instance().get(), _("Link External Timing Column"));

	Layer::Handle sw = ci.layer_create("switch", canvas);
	if (!sw) return false;
	sw->set_description("Timing: " + column_name);

	const double fps = std::max(1.0, double(canvas->rend_desc().get_frame_rate()));
	ValueNode_Animated::Handle anim = ValueNode_Animated::create(type_string);
	if (anim && !frame_files.empty()) {
		for (std::map<int, String>::const_iterator it = frame_files.begin(); it != frame_files.end(); ++it) {
			Waypoint wp(ValueBase(it->second), Time(double(it->first) / fps));
			wp.set_before(INTERPOLATION_CONSTANT);
			wp.set_after(INTERPOLATION_CONSTANT);
			anim->add(wp);
		}
		sw->disconnect_dynamic_param("layer_name");
		sw->set_param("layer_name", ValueBase(frame_files.begin()->second));
		sw->connect_dynamic_param("layer_name", ValueNode::LooseHandle(anim));
	}
	ci.layer_add_action(sw);

	ExternalTimingColumn col;
	col.column_name = column_name;
	col.base_folder = base_folder;
	col.frame_files = frame_files;
	col.linked_switch = sw;
	timing_columns_.push_back(col);
	return true;
}

String
ImportVectorizer::resolve_external_file_at_frame(const String& column_name, int frame) const
{
	for (size_t i = 0; i < timing_columns_.size(); ++i) {
		if (timing_columns_[i].column_name != column_name) continue;
		const std::map<int, String>& m = timing_columns_[i].frame_files;
		if (m.empty()) return String();
		// Hold last exposed drawing <= frame
		std::map<int, String>::const_iterator it = m.upper_bound(frame);
		if (it == m.begin()) return String();
		--it;
		return timing_columns_[i].base_folder.empty()
			? it->second
			: (timing_columns_[i].base_folder + "/" + it->second);
	}
	return String();
}

Surface
ImportVectorizer::run_utransform(const Surface& src, const UTransformOptions& opts)
{
	if (src.get_w() <= 0 || src.get_h() <= 0)
		return Surface();

	// 1. Optional crop
	int sx0 = 0, sy0 = 0, sw = src.get_w(), sh = src.get_h();
	if (opts.crop_enabled) {
		sx0 = std::max(0, std::min(src.get_w() - 1, opts.crop_rect.minx));
		sy0 = std::max(0, std::min(src.get_h() - 1, opts.crop_rect.miny));
		const int sx1 = std::max(sx0 + 1, std::min(src.get_w(), opts.crop_rect.maxx));
		const int sy1 = std::max(sy0 + 1, std::min(src.get_h(), opts.crop_rect.maxy));
		sw = sx1 - sx0;
		sh = sy1 - sy0;
	}

	const int dst_w = (opts.target_width > 0) ? opts.target_width : sw;
	const int dst_h = (opts.target_height > 0) ? opts.target_height : sh;
	Surface dst(dst_w, dst_h);
	dst.clear();

	for (int y = 0; y < dst_h; ++y) {
		for (int x = 0; x < dst_w; ++x) {
			const double u = (dst_w > 1) ? (double(x) / double(dst_w - 1)) : 0.0;
			const double v = (dst_h > 1) ? (double(y) / double(dst_h - 1)) : 0.0;
			const double fx = sx0 + u * std::max(0, sw - 1);
			const double fy = sy0 + v * std::max(0, sh - 1);
			Color c = opts.antialiasing
				? sample_bilinear(src, fx, fy)
				: src[std::max(0, std::min(src.get_h() - 1, static_cast<int>(std::round(fy))))]
				     [std::max(0, std::min(src.get_w() - 1, static_cast<int>(std::round(fx))))];
			if (opts.show_strokes && c.get_a() > 0.2f && (x == 0 || y == 0 || x == dst_w - 1 || y == dst_h - 1))
				c = Color(0.0f, 0.45f, 1.0f, 1.0f);
			dst[y][x] = c;
		}
	}
	return dst;
}

bool
ImportVectorizer::write_surface_tga(const Surface& surf, const String& filepath)
{
	const int w = surf.get_w(), h = surf.get_h();
	if (w <= 0 || h <= 0) return false;
	std::ofstream ofs(filepath.c_str(), std::ios::binary);
	if (!ofs.is_open()) return false;
	unsigned char hdr[18];
	std::memset(hdr, 0, sizeof(hdr));
	hdr[2] = 2; // uncompressed true-color
	hdr[12] = static_cast<unsigned char>(w & 0xFF);
	hdr[13] = static_cast<unsigned char>((w >> 8) & 0xFF);
	hdr[14] = static_cast<unsigned char>(h & 0xFF);
	hdr[15] = static_cast<unsigned char>((h >> 8) & 0xFF);
	hdr[16] = 32;
	hdr[17] = 0x28; // top-left origin + 8-bit alpha
	ofs.write(reinterpret_cast<const char*>(hdr), 18);
	for (int y = 0; y < h; ++y) {
		for (int x = 0; x < w; ++x) {
			const Color& c = surf[y][x];
			unsigned char px[4] = {
				static_cast<unsigned char>(std::max(0.0f, std::min(1.0f, c.get_b())) * 255.0f),
				static_cast<unsigned char>(std::max(0.0f, std::min(1.0f, c.get_g())) * 255.0f),
				static_cast<unsigned char>(std::max(0.0f, std::min(1.0f, c.get_r())) * 255.0f),
				static_cast<unsigned char>(std::max(0.0f, std::min(1.0f, c.get_a())) * 255.0f)
			};
			ofs.write(reinterpret_cast<const char*>(px), 4);
		}
	}
	return ofs.good();
}

bool
ImportVectorizer::write_surface_bmp(const Surface& surf, const String& filepath)
{
	const int w = surf.get_w(), h = surf.get_h();
	if (w <= 0 || h <= 0) return false;
	std::ofstream ofs(filepath.c_str(), std::ios::binary);
	if (!ofs.is_open()) return false;
	const uint32_t row_bytes = static_cast<uint32_t>(w) * 4u;
	const uint32_t img_bytes = row_bytes * static_cast<uint32_t>(h);
	const uint32_t file_size = 54u + img_bytes;
	unsigned char hdr[54];
	std::memset(hdr, 0, sizeof(hdr));
	hdr[0] = 'B'; hdr[1] = 'M';
	hdr[2] = file_size & 0xFF; hdr[3] = (file_size >> 8) & 0xFF; hdr[4] = (file_size >> 16) & 0xFF; hdr[5] = (file_size >> 24) & 0xFF;
	hdr[10] = 54;
	hdr[14] = 40;
	hdr[18] = w & 0xFF; hdr[19] = (w >> 8) & 0xFF; hdr[20] = (w >> 16) & 0xFF; hdr[21] = (w >> 24) & 0xFF;
	hdr[22] = h & 0xFF; hdr[23] = (h >> 8) & 0xFF; hdr[24] = (h >> 16) & 0xFF; hdr[25] = (h >> 24) & 0xFF;
	hdr[26] = 1;
	hdr[28] = 32;
	ofs.write(reinterpret_cast<const char*>(hdr), 54);
	for (int y = h - 1; y >= 0; --y) {
		for (int x = 0; x < w; ++x) {
			const Color& c = surf[y][x];
			unsigned char px[4] = {
				static_cast<unsigned char>(std::max(0.0f, std::min(1.0f, c.get_b())) * 255.0f),
				static_cast<unsigned char>(std::max(0.0f, std::min(1.0f, c.get_g())) * 255.0f),
				static_cast<unsigned char>(std::max(0.0f, std::min(1.0f, c.get_r())) * 255.0f),
				static_cast<unsigned char>(std::max(0.0f, std::min(1.0f, c.get_a())) * 255.0f)
			};
			ofs.write(reinterpret_cast<const char*>(px), 4);
		}
	}
	return ofs.good();
}

bool
ImportVectorizer::export_preferences_to_file(const String& filepath) const
{
	std::ofstream ofs(filepath.c_str());
	if (!ofs.is_open()) return false;
	ofs << "default_alignment=" << static_cast<int>(default_element_alignment_) << "\n";
	ofs << "bitmap_density_pct=" << bitmap_res_.pixel_density_percent << "\n";
	ofs << "last_target_kind=" << static_cast<int>(last_settings_.target_kind) << "\n";
	ofs << "last_layer_option=" << static_cast<int>(last_settings_.layer_option) << "\n";
	ofs << "last_alignment=" << static_cast<int>(last_settings_.alignment) << "\n";
	ofs << "last_create_symbol=" << (last_settings_.create_symbol ? 1 : 0) << "\n";
	ofs << "last_vectorize_preset=" << last_settings_.vectorize_preset_name << "\n";
	return ofs.good();
}

bool
ImportVectorizer::import_preferences_from_file(const String& filepath)
{
	std::ifstream ifs(filepath.c_str());
	if (!ifs.is_open()) return false;
	String line;
	bool saw = false;
	while (std::getline(ifs, line)) {
		const size_t eq = line.find('=');
		if (eq == String::npos) continue;
		const String k = line.substr(0, eq);
		const String v = line.substr(eq + 1);
		saw = true;
		if (k == "default_alignment") default_element_alignment_ = static_cast<ImportAlignmentRule>(std::atoi(v.c_str()));
		else if (k == "bitmap_density_pct") bitmap_res_.pixel_density_percent = std::atof(v.c_str());
		else if (k == "last_target_kind") last_settings_.target_kind = static_cast<ImportTargetKind>(std::atoi(v.c_str()));
		else if (k == "last_layer_option") last_settings_.layer_option = static_cast<ImportLayerOption>(std::atoi(v.c_str()));
		else if (k == "last_alignment") last_settings_.alignment = static_cast<ImportAlignmentRule>(std::atoi(v.c_str()));
		else if (k == "last_create_symbol") last_settings_.create_symbol = (std::atoi(v.c_str()) != 0);
		else if (k == "last_vectorize_preset") last_settings_.vectorize_preset_name = v;
	}
	return saw;
}

void
ImportVectorizer::reset_all()
{
	init_default_presets();
	last_settings_ = ImportSettings();
	default_element_alignment_ = ALIGN_FIT;
	bitmap_res_ = BitmapResolutionSettings();
	timing_columns_.clear();
}
