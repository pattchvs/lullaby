/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/importvectorizer.h
**	\brief T8.12 Harmony-style Import & Vectorize Engine (Vectorization presets
**	       & .vof save/load, Pix2vec line-art vectorization with threshold/gaps/
**	       dirt/holes/hair removal, Bitmap Resolution %, Deferred Bitmap
**	       Transform resampling, Multi-format bitmap/PSD/TGA/SGI/PNG16 readers,
**	       6 Alignment Rules, Movie to Sequence+Audio import, Vector AI/PDF/SVG
**	       import, Distribute to Layers, External Timing Columns, utransform
**	       & Preferences file import/export).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIGAPP_IMPORTVECTORIZER_H
#define __SYNFIGAPP_IMPORTVECTORIZER_H

#include <cstdint>
#include <map>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/color.h>
#include <synfig/layer.h>
#include <synfig/rect.h>
#include <synfig/string.h>
#include <synfig/surface.h>
#include <synfig/vector.h>

namespace synfigapp {

class CanvasInterface;

enum VectorizeMode {
	VEC_MODE_BLACK_AND_WHITE = 0,
	VEC_MODE_GREY = 1,
	VEC_MODE_COLOR = 2
};

enum ImportAlignmentRule {
	ALIGN_FIT = 0,
	ALIGN_PAN = 1,
	ALIGN_PROJECT_RESOLUTION = 2,
	ALIGN_VERTICAL_FIT = 3,
	ALIGN_HORIZONTAL_FIT = 4,
	ALIGN_ACTUAL_SIZE = 5
};

enum ImportLayerOption {
	IMPORT_SINGLE_LAYER = 0,
	IMPORT_PER_FILENAME = 1,
	IMPORT_INTO_EXISTING = 2
};

enum ImportTargetKind {
	IMPORT_AS_BITMAP_IMAGE = 0,
	IMPORT_AS_TOONBOOM_BITMAP = 1, //!< Editable lullaby_raster_anim layer
	IMPORT_AS_TOONBOOM_VECTOR = 2  //!< Vectorize on import into outline/region layers
};

enum MediaFileFormat {
	MEDIA_FMT_UNKNOWN = 0,
	MEDIA_FMT_PNG = 1,
	MEDIA_FMT_JPEG = 2,
	MEDIA_FMT_BMP = 3,
	MEDIA_FMT_TGA = 4,
	MEDIA_FMT_PSD = 5,
	MEDIA_FMT_TIFF = 6,
	MEDIA_FMT_SGI = 7,
	MEDIA_FMT_TVG = 8,
	MEDIA_FMT_OMF = 9,
	MEDIA_FMT_PAL = 10,
	MEDIA_FMT_SCAN = 11,
	MEDIA_FMT_SVG = 12,
	MEDIA_FMT_PDF = 13,
	MEDIA_FMT_AI = 14,
	MEDIA_FMT_MOV = 15,
	MEDIA_FMT_MP4 = 16
};

struct VectorizePreset {
	synfig::String name;
	VectorizeMode mode;
	double threshold;          //!< 0..1 luminance/alpha threshold
	int close_gaps_px;         //!< morphological gap closing radius in pixels
	int remove_dirt_area;      //!< discard blobs with area <= N pixels
	int remove_holes_area;     //!< fill interior holes with area <= N pixels
	int remove_hair_length;    //!< prune thin 1px hair spurs <= N pixels
	double stroke_width_world; //!< output vector outline width
	bool expand_to_under_art;  //!< send vectorized strokes to art layer below
	synfig::Color line_color;

	VectorizePreset():
		name("Black and White"),
		mode(VEC_MODE_BLACK_AND_WHITE),
		threshold(0.5),
		close_gaps_px(1),
		remove_dirt_area(4),
		remove_holes_area(4),
		remove_hair_length(2),
		stroke_width_world(0.06),
		expand_to_under_art(false),
		line_color(0.0f, 0.0f, 0.0f, 1.0f) {}
};

struct BitmapResolutionSettings {
	double pixel_density_percent; //!< 100.0 = 1x scene resolution, 200.0 = 2x
	int scene_width;
	int scene_height;

	BitmapResolutionSettings():
		pixel_density_percent(100.0),
		scene_width(1920),
		scene_height(1080) {}

	int effective_width() const;
	int effective_height() const;
};

//! Non-destructive bitmap transform resampled only when the next brush stroke begins
struct DeferredBitmapTransform {
	synfig::Vector translate_px;
	double scale_x;
	double scale_y;
	double rotate_deg;
	bool pending_resample;

	DeferredBitmapTransform():
		translate_px(0.0, 0.0),
		scale_x(1.0),
		scale_y(1.0),
		rotate_deg(0.0),
		pending_resample(false) {}

	void accumulate_transform(const synfig::Vector& dpos, double sx, double sy, double ddeg);
	bool commit_resample_on_next_stroke(synfig::Surface& surface);
};

struct MediaFileInfo {
	MediaFileFormat format;
	synfig::String format_label;
	int width;
	int height;
	int channels;
	int bits_per_channel;
	bool is_16bit;
	bool is_multilayer;
	std::vector<synfig::String> layer_names;
	bool valid;

	MediaFileInfo():
		format(MEDIA_FMT_UNKNOWN),
		format_label("UNKNOWN"),
		width(0),
		height(0),
		channels(0),
		bits_per_channel(8),
		is_16bit(false),
		is_multilayer(false),
		valid(false) {}
};

struct ImportSettings {
	ImportTargetKind target_kind;
	ImportLayerOption layer_option;
	ImportAlignmentRule alignment;
	bool create_symbol;
	bool flatten_psd_single_layer;
	synfig::String vectorize_preset_name;
	synfig::Layer::Handle existing_target_layer;

	ImportSettings():
		target_kind(IMPORT_AS_BITMAP_IMAGE),
		layer_option(IMPORT_PER_FILENAME),
		alignment(ALIGN_FIT),
		create_symbol(false),
		flatten_psd_single_layer(true),
		vectorize_preset_name("Black and White") {}
};

struct MovieImportOptions {
	int start_frame;
	int end_frame; //!< < 0 means full duration
	double fps;
	bool extract_image_sequence;
	bool extract_audio_track;
	ImportAlignmentRule alignment;

	MovieImportOptions():
		start_frame(0),
		end_frame(24),
		fps(24.0),
		extract_image_sequence(true),
		extract_audio_track(true),
		alignment(ALIGN_FIT) {}
};

struct MovieImportResult {
	synfig::Layer::Handle video_group_layer;
	synfig::Layer::Handle audio_layer;
	std::vector<synfig::String> frame_filenames;
	bool success;

	MovieImportResult(): success(false) {}
};

struct ExternalTimingColumn {
	synfig::String column_name;
	synfig::String base_folder;
	std::map<int, synfig::String> frame_files;
	synfig::Layer::Handle linked_switch;
};

struct UTransformOptions {
	synfig::String output_format; //!< "TGA", "BMP", "PNG", "PSD", "PDF", "PPM"
	int target_width;
	int target_height;
	bool antialiasing;
	bool show_strokes;
	ImportAlignmentRule alignment;
	bool crop_enabled;
	synfig::RectInt crop_rect;

	UTransformOptions():
		output_format("TGA"),
		target_width(0),
		target_height(0),
		antialiasing(true),
		show_strokes(false),
		alignment(ALIGN_FIT),
		crop_enabled(false),
		crop_rect(0, 0, 0, 0) {}
};

struct VectorizeResult {
	int contour_count;
	int dirt_removed;
	int holes_filled;
	int hairs_pruned;
	std::vector<std::vector<synfig::Point> > polylines; //!< closed contours in world units
	std::vector<bool> polyline_is_hole;                 //!< parallel to polylines: true for a hole inside ink
	std::vector<int> polyline_component;                //!< parallel to polylines: ink component index
	std::vector<synfig::Color> component_colors;        //!< average source colour per component
	synfig::Surface preview;

	VectorizeResult(): contour_count(0), dirt_removed(0), holes_filled(0), hairs_pruned(0) {}
};

class ImportVectorizer {
	std::vector<VectorizePreset> presets_;
	ImportSettings last_settings_;
	ImportAlignmentRule default_element_alignment_;
	BitmapResolutionSettings bitmap_res_;
	std::vector<ExternalTimingColumn> timing_columns_;

	void init_default_presets();

public:
	ImportVectorizer();

	static ImportVectorizer& instance();

	// Vectorization presets & .vof persistence
	const std::vector<VectorizePreset>& presets() const { return presets_; }
	const VectorizePreset* find_preset(const synfig::String& name) const;
	void add_or_update_preset(const VectorizePreset& preset);
	void reset_default_presets();
	static bool save_vof(const VectorizePreset& preset, const synfig::String& filepath);
	static bool load_vof(const synfig::String& filepath, VectorizePreset& out_preset);

	// Pix2vec / Vectorize Line Art engine
	static VectorizeResult run_pix2vec(
		const synfig::Surface& input,
		const VectorizePreset& preset,
		const synfig::Rect& world_bounds = synfig::Rect(synfig::Point(-4.0, -2.25), synfig::Point(4.0, 2.25)));
	static synfig::String build_pix2vec_cli_command(const synfig::String& input_path, const synfig::String& output_path, const VectorizePreset& preset);

	//! Decode any image synfig can import (PNG, JPEG, TIFF, PSD, ...) at its own size.
	static bool load_image_surface(const synfig::String& filepath, synfig::Surface& out);
	//! Load an image file and turn its line art into outline layers, as one undo step.
	std::vector<synfig::Layer::Handle> vectorize_image_file(
		CanvasInterface& ci,
		const synfig::String& filepath);

	std::vector<synfig::Layer::Handle> vectorize_surface_to_canvas(
		CanvasInterface& ci,
		const synfig::Surface& input,
		const VectorizePreset& preset,
		const synfig::String& layer_prefix = "Vectorized");

	// Bitmap Resolution & Alignment Rule math
	BitmapResolutionSettings& bitmap_resolution() { return bitmap_res_; }
	const BitmapResolutionSettings& bitmap_resolution() const { return bitmap_res_; }
	void set_default_element_alignment(ImportAlignmentRule rule) { default_element_alignment_ = rule; }
	ImportAlignmentRule default_element_alignment() const { return default_element_alignment_; }

	static synfig::Rect compute_aligned_bounds(
		int img_w, int img_h,
		int scene_w, int scene_h,
		const synfig::Point& scene_tl,
		const synfig::Point& scene_br,
		ImportAlignmentRule rule);

	// Format inspection & native bitmap readers (PNG16, JPEG, BMP, TGA, PSD, TIFF, SGI, TVG, OMF, PAL, SCAN, SVG, PDF, AI, MOV)
	static MediaFileFormat detect_format(const synfig::String& filepath);
	static MediaFileInfo inspect_media_file(const synfig::String& filepath, synfig::Surface* out_surface = nullptr);
	static std::vector<synfig::String> supported_bitmap_formats();

	// Import Images, Vector files (AI/PDF/SVG), Movie (QuickTime -> Sequence + Audio), Remembered settings
	const ImportSettings& remembered_import_settings() const { return last_settings_; }
	void set_remembered_import_settings(const ImportSettings& s) { last_settings_ = s; }

	std::vector<synfig::Layer::Handle> import_images(
		CanvasInterface& ci,
		const std::vector<synfig::String>& filepaths,
		const ImportSettings& settings);

	synfig::Layer::Handle import_vector_file(
		CanvasInterface& ci,
		const synfig::String& filepath,
		ImportAlignmentRule alignment = ALIGN_FIT);

	MovieImportResult import_movie(
		CanvasInterface& ci,
		const synfig::String& movie_path,
		const MovieImportOptions& opts = MovieImportOptions());

	// Distribute to Layers
	std::vector<synfig::Layer::Handle> distribute_to_layers(
		CanvasInterface& ci,
		const synfig::Layer::Handle& source_group);

	// Timing columns linked to external files
	bool link_timing_column(
		CanvasInterface& ci,
		const synfig::String& column_name,
		const synfig::String& base_folder,
		const std::map<int, synfig::String>& frame_files);
	synfig::String resolve_external_file_at_frame(const synfig::String& column_name, int frame) const;
	const std::vector<ExternalTimingColumn>& timing_columns() const { return timing_columns_; }

	// utransform image/vector conversion utility
	static synfig::Surface run_utransform(const synfig::Surface& src, const UTransformOptions& opts);
	static bool write_surface_tga(const synfig::Surface& surf, const synfig::String& filepath);
	static bool write_surface_bmp(const synfig::Surface& surf, const synfig::String& filepath);

	// Import / Export preferences file
	bool export_preferences_to_file(const synfig::String& filepath) const;
	bool import_preferences_from_file(const synfig::String& filepath);

	void reset_all();
};

} // namespace synfigapp

#endif // __SYNFIGAPP_IMPORTVECTORIZER_H
