/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/exportmanager.h
**	\brief T8.13 Harmony-style Export, Render & Games Engine (OpenEXR +
**	       Cryptomatte, 16-bit PNGDP4/TGA/TIFF/PSD/SGI/DPX writers, Movie &
**	       ProRes 422/HQ/LT/Proxy/4444/XQ/Animation-Alpha codecs, Audio & Data
**	       Rate options, GIF Diffusion/Pattern Dithering & Loop, Image Sequence
**	       Write Node, OpenGL Frames, Record & Play, Batch Render Queue & Debug
**	       Log, Game Sprite Sheet POT/Reuse/Individual/Multi-Resolution/Palette
**	       Variations/Scene Markers/XML/EaselJS, and Scene+Node Metadata Editor).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIGAPP_EXPORTMANAGER_H
#define __SYNFIGAPP_EXPORTMANAGER_H

#include <cstdint>
#include <map>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/color.h>
#include <synfig/layer.h>
#include <synfig/string.h>
#include <synfig/surface.h>

namespace synfigapp {

enum ExportImageFormat {
	EXP_IMG_PNG = 0,
	EXP_IMG_PNGDP4_16BIT = 1,
	EXP_IMG_JPEG = 2,
	EXP_IMG_TGA = 3,
	EXP_IMG_TIFF = 4,
	EXP_IMG_PSD = 5,
	EXP_IMG_SGI = 6,
	EXP_IMG_DPX = 7,
	EXP_IMG_EXR = 8
};

enum MovieCodec {
	CODEC_H264 = 0,
	CODEC_H265 = 1,
	CODEC_MPEG4 = 2,
	CODEC_ANIMATION_ALPHA = 3,
	CODEC_PRORES_422 = 4,
	CODEC_PRORES_422_HQ = 5,
	CODEC_PRORES_422_LT = 6,
	CODEC_PRORES_422_PROXY = 7,
	CODEC_PRORES_4444_ALPHA = 8,
	CODEC_PRORES_4444_XQ_ALPHA = 9
};

enum GifDitherMode {
	GIF_DITHER_NONE = 0,
	GIF_DITHER_DIFFUSION = 1, //!< Floyd-Steinberg error diffusion
	GIF_DITHER_PATTERN = 2    //!< Bayer 4x4 ordered dithering
};

struct WriteNodeOptions {
	synfig::String output_dir;
	synfig::String prefix;
	int start_frame;
	int end_frame;
	int leading_zeros;
	int width;
	int height;
	double fps;
	ExportImageFormat format;
	int bitmap_quality;       //!< 1..100
	bool include_alpha;
	bool cryptomatte_channels; //!< Write CryptoObject00 channel in EXR
	bool open_in_player_after_export;

	WriteNodeOptions():
		prefix("frame_"),
		start_frame(0),
		end_frame(0),
		leading_zeros(4),
		width(64),
		height(64),
		fps(24.0),
		format(EXP_IMG_PNGDP4_16BIT),
		bitmap_quality(95),
		include_alpha(true),
		cryptomatte_channels(false),
		open_in_player_after_export(false) {}
};

struct MovieExportOptions {
	synfig::String container; //!< ".mov", ".mp4", ".gif"
	MovieCodec codec;
	int data_rate_kbps;       //!< 0 = automatic
	int bitmap_quality;       //!< 1..100
	bool include_alpha;
	bool audio_enabled;
	int audio_sample_rate;    //!< 44100 / 48000
	int audio_channels;       //!< 1 = mono, 2 = stereo
	int audio_bitrate_kbps;
	GifDitherMode gif_dither;
	int gif_loop_count;       //!< 0 = infinite

	MovieExportOptions():
		container(".mov"),
		codec(CODEC_H264),
		data_rate_kbps(8000),
		bitmap_quality(90),
		include_alpha(false),
		audio_enabled(true),
		audio_sample_rate(48000),
		audio_channels(2),
		audio_bitrate_kbps(192),
		gif_dither(GIF_DITHER_DIFFUSION),
		gif_loop_count(0) {}
};

struct ExportClipMarker {
	synfig::String name;
	int start_frame;
	int end_frame;

	ExportClipMarker(): start_frame(0), end_frame(0) {}
	ExportClipMarker(const synfig::String& n, int s, int e): name(n), start_frame(s), end_frame(e) {}
};

struct SpriteSheetOptions {
	synfig::String output_dir;
	synfig::String base_name;
	int start_frame;
	int end_frame;
	int frame_width;
	int frame_height;
	double fps;
	bool power_of_two;             //!< Round atlas width & height up to powers of two
	bool reuse_identical_frames;   //!< Deduplicate frames below threshold
	double reuse_diff_threshold;   //!< Mean pixel delta threshold [0..1]
	bool export_sprites_individually;
	std::vector<double> resolution_scales;     //!< e.g. {1.0, 0.5}
	std::vector<synfig::String> palette_names; //!< e.g. {"Default", "Night"}
	std::vector<ExportClipMarker> clip_markers;
	bool export_xml;
	bool export_easeljs_json;

	SpriteSheetOptions():
		base_name("sprite"),
		start_frame(0),
		end_frame(3),
		frame_width(32),
		frame_height(32),
		fps(24.0),
		power_of_two(true),
		reuse_identical_frames(true),
		reuse_diff_threshold(0.005),
		export_sprites_individually(false),
		export_xml(true),
		export_easeljs_json(true) {
		resolution_scales.push_back(1.0);
		palette_names.push_back("Default");
	}
};

struct SpriteRectEntry {
	int source_frame;
	int atlas_index;
	int x, y, w, h;
	bool reused;
};

struct SpriteSheetResult {
	int atlas_width;
	int atlas_height;
	int unique_frame_count;
	int total_frame_count;
	std::vector<SpriteRectEntry> entries;
	std::vector<synfig::String> generated_files;
	synfig::String xml_path;
	synfig::String easeljs_json_path;
	bool success;

	SpriteSheetResult(): atlas_width(0), atlas_height(0), unique_frame_count(0), total_frame_count(0), success(false) {}
};

struct BatchRenderJob {
	synfig::String id;
	synfig::String scene_name;
	WriteNodeOptions write_opts;
	synfig::String status; //!< "queued", "done", "failed"
	std::vector<synfig::String> output_files;
};

struct PlaySession {
	std::vector<synfig::String> frame_files;
	double fps;
	bool loop;
	int current_frame;
	synfig::String player_command;

	PlaySession(): fps(24.0), loop(true), current_frame(0) {}
};

class ExportManager {
	synfig::String default_sprite_export_path_;
	WriteNodeOptions write_opts_;
	MovieExportOptions movie_opts_;
	std::vector<BatchRenderJob> batch_queue_;
	std::vector<synfig::String> debug_log_;
	std::map<synfig::String, synfig::String> scene_metadata_;
	std::map<synfig::String, std::map<synfig::String, synfig::String> > node_metadata_;
	int next_job_id_;

	void log_line(const synfig::String& msg);

public:
	ExportManager(): default_sprite_export_path_("exports"), next_job_id_(1) {}

	static ExportManager& instance();

	WriteNodeOptions& write_options() { return write_opts_; }
	const WriteNodeOptions& write_options() const { return write_opts_; }
	MovieExportOptions& movie_options() { return movie_opts_; }
	const MovieExportOptions& movie_options() const { return movie_opts_; }
	void set_default_sprite_export_path(const synfig::String& p) { default_sprite_export_path_ = p; }
	const synfig::String& default_sprite_export_path() const { return default_sprite_export_path_; }

	// Multi-format image writers & EXR reader
	static bool write_png_16bit(const synfig::Surface& surf, const synfig::String& filepath, bool include_alpha = true);
	static bool write_tga(const synfig::Surface& surf, const synfig::String& filepath);
	static bool write_tiff(const synfig::Surface& surf, const synfig::String& filepath, bool is_16bit = false);
	static bool write_psd(const synfig::Surface& surf, const synfig::String& filepath);
	static bool write_sgi(const synfig::Surface& surf, const synfig::String& filepath);
	static bool write_dpx(const synfig::Surface& surf, const synfig::String& filepath);
	static bool write_exr(const synfig::Surface& surf, const synfig::String& filepath, bool cryptomatte = false);
	static bool read_exr(const synfig::String& filepath, synfig::Surface& out_surf, std::vector<synfig::String>* out_channels = nullptr);
	static bool write_surface_format(const synfig::Surface& surf, const synfig::String& filepath, ExportImageFormat fmt, bool include_alpha = true, bool cryptomatte = false);

	// GIF dithering (None, Floyd-Steinberg Diffusion, Bayer 4x4 Pattern)
	static synfig::Surface quantize_for_gif(const synfig::Surface& src, GifDitherMode dither, int levels = 6);

	// Movie & Codec FFmpeg command builder (H.264/H.265/MPEG-4/Animation+Alpha/ProRes 422/HQ/LT/Proxy/4444/XQ)
	static synfig::String codec_name(MovieCodec codec);
	static bool codec_supports_alpha(MovieCodec codec);
	static std::vector<synfig::String> build_ffmpeg_args(
		const MovieExportOptions& opts,
		const synfig::String& input_pattern,
		const synfig::String& output_path,
		double fps = 24.0);

	// Render frame, Write Node image sequence, OpenGL preview frames, Record & Play
	static synfig::Surface render_canvas_frame(const synfig::Canvas::Handle& canvas, int frame, double fps, int width, int height);
	static synfig::String format_sequence_filename(const WriteNodeOptions& opts, int frame);
	std::vector<synfig::String> export_image_sequence(const synfig::Canvas::Handle& canvas, const WriteNodeOptions& opts);
	std::vector<synfig::String> export_opengl_frames(
		const synfig::Canvas::Handle& canvas,
		const synfig::String& output_dir,
		const synfig::String& prefix,
		int start_frame,
		int end_frame,
		int width,
		int height,
		double fps = 24.0);
	PlaySession record_and_play(const synfig::Canvas::Handle& canvas, const WriteNodeOptions& opts);
	static synfig::String build_play_command(const synfig::String& sequence_pattern, double fps, bool loop = true);

	// Batch rendering (Render Farm queue) & Debug Log
	synfig::String enqueue_batch_job(const synfig::String& scene_name, const WriteNodeOptions& opts);
	int run_batch_queue(const synfig::Canvas::Handle& canvas);
	bool export_render_farm_manifest(const synfig::String& filepath) const;
	const std::vector<BatchRenderJob>& batch_jobs() const { return batch_queue_; }
	const std::vector<synfig::String>& debug_log() const { return debug_log_; }
	void clear_debug_log() { debug_log_.clear(); }
	bool write_debug_log(const synfig::String& filepath) const;

	// Game Sprite Sheet exporter (POT, Reuse Frames, Individual, Multi-Res, Palettes, Scene Markers, XML & EaselJS)
	SpriteSheetResult export_sprite_sheet(const synfig::Canvas::Handle& canvas, const SpriteSheetOptions& opts);

	// Scene & Node Metadata Editor (synced with canvas + JSON game export)
	void set_scene_metadata(const synfig::Canvas::Handle& canvas, const synfig::String& key, const synfig::String& value);
	synfig::String get_scene_metadata(const synfig::Canvas::Handle& canvas, const synfig::String& key) const;
	void set_node_metadata(const synfig::String& node_id, const synfig::String& key, const synfig::String& value);
	synfig::String get_node_metadata(const synfig::String& node_id, const synfig::String& key) const;
	synfig::String export_metadata_json(const synfig::Canvas::Handle& canvas) const;

	void reset_all();
};

} // namespace synfigapp

#endif // __SYNFIGAPP_EXPORTMANAGER_H
