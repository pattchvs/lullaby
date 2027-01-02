/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/brushmanager.h
**	\brief Harmony-parity Brush, Pencil, Eraser, Stabilizer, Pressure Feel,
**	       Tip/Texture Library, and Pencil Retouch/Batch Edit engine (T8.6).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_APP_BRUSHMANAGER_H
#define __SYNFIG_APP_BRUSHMANAGER_H

#include <deque>
#include <list>
#include <map>
#include <string>
#include <vector>

#include <synfig/blinepoint.h>
#include <synfig/layer.h>
#include <synfig/real.h>
#include <synfig/string.h>
#include <synfig/vector.h>

#include <synfigapp/canvasinterface.h>

namespace synfigapp {

enum StabilizerMode {
	STABILIZER_OFF = 0,
	STABILIZER_AVERAGE = 1,
	STABILIZER_WEIGHTED = 2,
	//! Harmony's Pulled String: the tip follows the pen on a string, so it moves only when the string is tight
	STABILIZER_PULLED_STRING = 3
};

enum PressureCurvePreset {
	PRESSURE_CURVE_LINEAR = 0,
	PRESSURE_CURVE_SOFT = 1,
	PRESSURE_CURVE_HARD = 2,
	PRESSURE_CURVE_CUSTOM = 3
};

enum BrushPresetCategory {
	PRESET_VECTOR_BRUSH = 0,
	PRESET_PENCIL = 1,
	PRESET_BITMAP_BRUSH = 2,
	PRESET_ERASER = 3
};

enum BrushDisplayMode {
	DISPLAY_SMALL_THUMBNAIL = 0,
	DISPLAY_LARGE_THUMBNAIL = 1,
	DISPLAY_STROKE_VIEW = 2
};

enum DrawOptionMode {
	DRAW_NORMAL = 0,
	DRAW_BEHIND = 1,
	DRAW_AUTO_FILL = 2,
	DRAW_STENCIL_BRUSH = 3,
	DRAW_OVERLAY = 4,
	DRAW_REPAINT_BRUSH = 5
};

enum PencilLineShape {
	PENCIL_SHAPE_ROUND = 0,
	PENCIL_SHAPE_FLAT = 1,
	PENCIL_SHAPE_BEVEL = 2
};

enum PencilStencilType {
	STENCIL_UNIFORM = 0,
	STENCIL_TAPER_BOTH = 1,
	STENCIL_TAPER_START = 2,
	STENCIL_TAPER_END = 3,
	STENCIL_CALLIGRAPHY = 4,
	STENCIL_SWELL_MIDDLE = 5
};

enum PencilRetouchMode {
	RETOUCH_INCREASE = 0,
	RETOUCH_DECREASE = 1,
	RETOUCH_REPLACE = 2,
	RETOUCH_SMOOTH = 3
};

struct StrokeSample {
	synfig::Point pos;
	float pressure;
	float tilt_x;
	float tilt_y;
	float rotation;

	StrokeSample():
		pos(0, 0), pressure(1.0f), tilt_x(0.0f), tilt_y(0.0f), rotation(0.0f) {}
	StrokeSample(const synfig::Point& p, float pr, float tx = 0.0f, float ty = 0.0f, float rot = 0.0f):
		pos(p), pressure(pr), tilt_x(tx), tilt_y(ty), rotation(rot) {}
};

//! Real-time and batch pen stabilizer (Off / Average / Weighted / Pulled String, distance 0..100)
class PenStabilizer {
public:
	StabilizerMode mode;
	double distance; // 0..100

	PenStabilizer();

	void reset();
	StrokeSample filter(const StrokeSample& raw);
	std::vector<StrokeSample> stabilize_stroke(const std::vector<StrokeSample>& raw) const;

private:
	std::deque<StrokeSample> window_;
	bool has_prev_;
	StrokeSample prev_;
};

//! Adjustable Pen Pressure Feel curve (cubic Bezier / gamma transfer)
class PressureCurve {
public:
	PressureCurvePreset preset;
	double cp1_x;
	double cp1_y;
	double cp2_x;
	double cp2_y;
	double min_output;
	double max_output;
	double tilt_sensitivity;

	PressureCurve();

	void apply_preset(PressureCurvePreset p);
	float evaluate(float raw_pressure) const;
};

//! Separate Centerline & Contour Smoothing plus Pencil Stencils
class StrokeSmoother {
public:
	//! Smooth centerline positions (strength 0..100)
	static void smooth_centerline(std::list<synfig::Point>& points, double strength);
	//! Smooth width / contour envelope (strength 0..100)
	static void smooth_contour(std::list<synfig::Real>& widths, double strength);
	//! Apply a built-in Pencil Stencil profile to BLinePoint widths
	static void apply_pencil_stencil(std::vector<synfig::BLinePoint>& bline, PencilStencilType stencil, double min_w = 0.1, double max_w = 1.0);
};

struct BrushTipEntry {
	synfig::String id;
	synfig::String name;
	synfig::String filename; // empty for procedural built-ins
	int procedural_preset;   // 0..4 for built-in, 5 for custom image
	bool is_pencil_texture;
	bool builtin;

	BrushTipEntry(): procedural_preset(0), is_pencil_texture(false), builtin(false) {}
};

struct BrushPreset {
	synfig::String id;
	synfig::String name;
	BrushPresetCategory category;
	bool builtin;

	// Tip properties
	bool textured_tip;
	synfig::String tip_id;
	synfig::String tip_filename;
	int procedural_tip_preset;
	double min_size;
	double max_size;
	double base_width;
	double hardness;
	double spacing;
	double roundness;
	double angle_deg;
	int angle_function; // 0=Constant, 1=Heading, 2=Azimuth, 3=Twist
	double pen_tilt_sensitivity;
	double pen_rotation_sensitivity;
	PencilLineShape line_shape;
	PencilStencilType stencil;

	// Randomness
	double size_jitter;
	double angle_jitter_deg;
	double spacing_jitter;
	int count_per_stamp;
	double count_jitter;
	double scatter;
	double offset_x;
	double offset_y;

	// Transparency & Paper Texture
	bool antialiasing;
	double flow;
	double min_opacity;
	double max_opacity;
	bool opacity_by_pressure;
	double grain;
	bool dual_tip_enabled;
	synfig::String dual_tip_filename;
	double dual_tip_scale;
	synfig::String paper_texture_filename;
	double paper_scale;
	bool paper_additive;
	bool paper_aligned;

	// Smoothing & Animation
	double centerline_smoothing;
	double contour_smoothing;
	bool animate_texture;
	int texture_offset_type;
	int texture_seed;

	// Bitmap / libmypaint backing (.myb)
	synfig::String myb_path;
	std::map<int, float> myb_settings;

	BrushPreset();
};

//! Singleton manager for Brush/Pencil/Eraser presets, Tips/Textures library,
//! Pen Stabilizer, Pressure Feel curve, and global brush/pencil preferences.
class BrushManager {
public:
	static BrushManager& instance();

	// Stabilizer & Pressure Feel
	PenStabilizer& stabilizer() { return stabilizer_; }
	const PenStabilizer& stabilizer() const { return stabilizer_; }
	PressureCurve& pressure_curve() { return pressure_curve_; }
	const PressureCurve& pressure_curve() const { return pressure_curve_; }

	// Active drawing options & preferences
	DrawOptionMode get_draw_option() const { return draw_option_; }
	void set_draw_option(DrawOptionMode m) { draw_option_ = m; }

	BrushDisplayMode get_display_mode() const { return display_mode_; }
	void set_display_mode(BrushDisplayMode m) { display_mode_ = m; }

	double get_default_texture_pixel_density() const { return default_texture_pixel_density_; }
	void set_default_texture_pixel_density(double d);

	bool get_auto_save_pencil_styles() const { return auto_save_pencil_styles_; }
	void set_auto_save_pencil_styles(bool v) { auto_save_pencil_styles_ = v; }

	double get_default_pencil_opacity() const { return default_pencil_opacity_; }
	void set_default_pencil_opacity(double v);

	double get_default_bitmap_canvas_percent() const { return default_bitmap_canvas_percent_; }
	void set_default_bitmap_canvas_percent(double pct);

	// Tip & Pencil Texture Library
	static bool is_supported_texture_extension(const synfig::String& path);
	std::vector<BrushTipEntry> list_tips() const;
	std::vector<BrushTipEntry> list_pencil_textures() const;
	const BrushTipEntry* find_tip(const synfig::String& id) const;
	synfig::String add_tip(const synfig::String& name, const synfig::String& filename, bool is_pencil_texture = false);
	synfig::String import_texture_file(const synfig::String& src_path, const synfig::String& library_dir, const synfig::String& display_name, bool is_pencil_texture);
	bool rename_tip(const synfig::String& id, const synfig::String& new_name);
	bool delete_tip(const synfig::String& id);
	bool export_tip(const synfig::String& id, const synfig::String& dest_path) const;

	synfig::String get_selected_pencil_texture_id() const { return selected_pencil_texture_id_; }
	void set_selected_pencil_texture_id(const synfig::String& id);

	// Brush / Pencil / Eraser Presets CRUD
	std::vector<BrushPreset> list_presets(BrushPresetCategory category) const;
	std::vector<BrushPreset> list_all_presets() const { return presets_; }
	const BrushPreset* find_preset(const synfig::String& id) const;
	synfig::String create_preset(const BrushPreset& preset);
	bool update_preset(const synfig::String& id, const BrushPreset& updated);
	bool rename_preset(const synfig::String& id, const synfig::String& new_name);
	bool delete_preset(const synfig::String& id);

	synfig::String get_active_preset_id(BrushPresetCategory cat) const;
	void set_active_preset_id(BrushPresetCategory cat, const synfig::String& id);
	BrushPreset get_active_preset(BrushPresetCategory cat) const;

	// Apply preset to a synfig textured/outline layer
	void apply_preset_to_layer(
		const BrushPreset& preset,
		const synfig::Layer::Handle& layer,
		float tilt_x = 0.0f,
		float tilt_y = 0.0f,
		float pen_rotation = 0.0f) const;

	// Persistence (JSON-like / .myb v3)
	bool save_library_to_dir(const synfig::String& dir) const;
	bool load_library_from_dir(const synfig::String& dir);
	static bool write_myb_v3_file(const synfig::String& path, const std::map<int, float>& settings, bool is_eraser);

	void load_from_settings();
	void save_to_settings() const;
	void reset_defaults();

private:
	BrushManager();

	PenStabilizer stabilizer_;
	PressureCurve pressure_curve_;
	DrawOptionMode draw_option_;
	BrushDisplayMode display_mode_;

	double default_texture_pixel_density_;
	bool auto_save_pencil_styles_;
	double default_pencil_opacity_;
	double default_bitmap_canvas_percent_;

	std::vector<BrushTipEntry> tips_;
	std::vector<BrushPreset> presets_;
	synfig::String selected_pencil_texture_id_;
	std::map<BrushPresetCategory, synfig::String> active_preset_ids_;
	int next_uid_;
};

struct EditPencilLinesParams {
	bool set_width;
	double width;
	bool set_opacity;
	double opacity;
	bool set_min_max_size;
	double min_size;
	double max_size;
	bool set_tip;
	synfig::String tip_id;
	bool set_stencil;
	PencilStencilType stencil;
	bool set_paper_texture;
	synfig::String paper_texture;
	double paper_scale;
	bool set_animate_texture;
	bool animate_texture;
	int texture_offset_type;
	int texture_seed;

	EditPencilLinesParams():
		set_width(false), width(0.16),
		set_opacity(false), opacity(1.0),
		set_min_max_size(false), min_size(0.1), max_size(1.0),
		set_tip(false),
		set_stencil(false), stencil(STENCIL_UNIFORM),
		set_paper_texture(false), paper_scale(1.0),
		set_animate_texture(false), animate_texture(false),
		texture_offset_type(0), texture_seed(101) {}
};

//! Headless Pencil Edit / Retouch / Pump-Deflate / Textured Distortion operations
class PencilEditEngine {
public:
	//! Batch edit selected outline / advanced_outline / lullaby_textured_outline layers
	static int batch_edit_pencil_lines(
		const etl::handle<CanvasInterface>& ci,
		const std::vector<synfig::Layer::Handle>& layers,
		const EditPencilLinesParams& params);

	//! Pencil Retouch (Increase, Decrease, Replace, Smooth) + Control Points Smoothing
	static bool retouch_bline_layer(
		const etl::handle<CanvasInterface>& ci,
		const synfig::Layer::Handle& layer,
		const synfig::Point& center,
		double retouch_radius,
		PencilRetouchMode mode,
		double strength,
		double target_width,
		double control_points_smoothing,
		double pen_pressure = 1.0);

	//! Pump (>1.0) or Deflate (<1.0) pencil pressure along a layer (whole stroke if radius <= 0)
	static bool pump_deflate_pencil_pressure(
		const etl::handle<CanvasInterface>& ci,
		const synfig::Layer::Handle& layer,
		double factor,
		const synfig::Point& center = synfig::Point(0, 0),
		double radius = 0.0);

	//! Distort a textured stroke's BLine via 4-corner Envelope / Perspective quad mapping
	static bool distort_stroke_quad(
		const etl::handle<CanvasInterface>& ci,
		const synfig::Layer::Handle& layer,
		const synfig::Point src_quad[4],
		const synfig::Point dst_quad[4],
		bool perspective = true);
};

} // namespace synfigapp

#endif // __SYNFIG_APP_BRUSHMANAGER_H
