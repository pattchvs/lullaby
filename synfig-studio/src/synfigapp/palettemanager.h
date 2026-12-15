/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/palettemanager.h
**	\brief Harmony-parity Colour & Palette Management, Persistent Colour IDs,
**	       Cloned Palette Overrides (Day -> Night), Colour Fade, Optimization,
**	       Tint Mode, and Scene Colour Space Management (T8.5).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_APP_PALETTEMANAGER_H
#define __SYNFIG_APP_PALETTEMANAGER_H

#include <map>
#include <set>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/color.h>
#include <synfig/gradient.h>
#include <synfig/layer.h>
#include <synfig/real.h>
#include <synfig/string.h>
#include <synfig/time.h>

#include <synfigapp/canvasinterface.h>

namespace synfigapp {

enum PaletteKind {
	PALETTE_COLOUR = 0,
	PALETTE_PENCIL_TEXTURE = 1
};

enum PaletteLocation {
	PALETTE_LOC_ELEMENT = 0,
	PALETTE_LOC_SCENE = 1,
	PALETTE_LOC_JOB = 2,
	PALETTE_LOC_ENVIRONMENT = 3
};

enum PaletteFilterMode {
	PALETTE_FILTER_ALL = 0,
	PALETTE_FILTER_COLOUR = 1,
	PALETTE_FILTER_PENCIL_TEXTURE = 2
};

enum SwatchType {
	SWATCH_SOLID = 0,
	SWATCH_LINEAR_GRADIENT = 1,
	SWATCH_RADIAL_GRADIENT = 2,
	SWATCH_TEXTURE = 3
};

enum SwatchDisplayMode {
	SWATCH_DISPLAY_SWATCH = 0,
	SWATCH_DISPLAY_LIST = 1,
	SWATCH_DISPLAY_RGB_VALUES = 2
};

enum TintBlendMode {
	TINT_OFFSET = 0,
	TINT_BLEND = 1
};

enum WorkingColorSpace {
	COLOR_SPACE_SRGB = 0,
	COLOR_SPACE_LINEAR_REC709 = 1,
	COLOR_SPACE_REC2020 = 2,
	COLOR_SPACE_ACESCG = 3,
	COLOR_SPACE_DISPLAY_P3 = 4
};

enum SceneBitDepth {
	BIT_DEPTH_8 = 8,
	BIT_DEPTH_16 = 16,
	BIT_DEPTH_32 = 32
};

struct HarmonySwatch {
	synfig::String color_id;       // Persistent Harmony Colour ID linking drawings to swatches
	synfig::String name;
	SwatchType type;
	synfig::Color color;
	synfig::Gradient gradient;
	synfig::String texture_path;
	bool protected_swatch;         // Protect Colour command lock

	HarmonySwatch():
		type(SWATCH_SOLID),
		color(synfig::Color::black()),
		protected_swatch(false) {}
};

struct HarmonyPalette {
	synfig::String palette_id;
	synfig::String name;
	PaletteKind kind;
	PaletteLocation location;
	synfig::String element_id;      // For Advanced Palette Lists (per-element binding)
	synfig::String file_path;       // Backing .lpal / .plt / .gpl file
	bool is_external_link;
	bool is_master_palette;         // Master palette per character
	synfig::String clone_of_id;     // Non-empty if cloned from another palette (shared color_ids!)
	std::vector<HarmonySwatch> swatches;

	HarmonyPalette():
		kind(PALETTE_COLOUR),
		location(PALETTE_LOC_SCENE),
		is_external_link(false),
		is_master_palette(false) {}
};

struct ColorOptimizeReport {
	int unused_removed;
	int duplicates_merged;
	int palettes_removed;
	int palettes_merged;

	ColorOptimizeReport():
		unused_removed(0), duplicates_merged(0),
		palettes_removed(0), palettes_merged(0) {}
};

//! Scene-level Colour Space Management (sRGB, Linear Rec.709, Rec.2020, ACEScg, Display P3; 8/16/32-bit)
class ColourSpaceManager {
public:
	static ColourSpaceManager& instance();

	WorkingColorSpace get_working_space() const { return working_space_; }
	void set_working_space(WorkingColorSpace cs) { working_space_ = cs; }

	SceneBitDepth get_bit_depth() const { return bit_depth_; }
	void set_bit_depth(SceneBitDepth bd) { bit_depth_ = bd; }

	static synfig::String space_name(WorkingColorSpace cs);
	static WorkingColorSpace space_from_name(const synfig::String& name);

	//! Convert an sRGB color into the specified working colour space (linearized + gamut matrix)
	static synfig::Color srgb_to_space(const synfig::Color& c, WorkingColorSpace target);
	//! Convert a working colour space color back to sRGB display
	static synfig::Color space_to_srgb(const synfig::Color& c, WorkingColorSpace src);

	//! Save/Load colour space & bit depth in Synfig Canvas metadata (zero .sif format break!)
	static void apply_to_canvas(const synfig::Canvas::Handle& canvas, WorkingColorSpace cs, SceneBitDepth bd);
	static void read_from_canvas(const synfig::Canvas::Handle& canvas, WorkingColorSpace& out_cs, SceneBitDepth& out_bd);

private:
	ColourSpaceManager(): working_space_(COLOR_SPACE_SRGB), bit_depth_(BIT_DEPTH_16) {}
	WorkingColorSpace working_space_;
	SceneBitDepth bit_depth_;
};

//! Harmony Palette & Colour Management Engine (singleton + headless testable)
class PaletteManager {
public:
	static PaletteManager& instance();

	static synfig::String export_id_for_color_id(const synfig::String& color_id);

	// Display & Filter settings
	SwatchDisplayMode get_display_mode() const { return display_mode_; }
	void set_display_mode(SwatchDisplayMode m) { display_mode_ = m; }

	PaletteFilterMode get_filter_mode() const { return filter_mode_; }
	void set_filter_mode(PaletteFilterMode f) { filter_mode_ = f; }

	bool is_master_lock_enabled() const { return master_lock_enabled_; }
	void set_master_lock_enabled(bool v) { master_lock_enabled_ = v; }

	// Palette List CRUD & Ordering
	std::vector<HarmonyPalette> list_palettes(PaletteFilterMode filter = PALETTE_FILTER_ALL) const;
	std::vector<HarmonyPalette> list_element_palettes(const synfig::String& element_id) const;
	const HarmonyPalette* find_palette(const synfig::String& palette_id) const;
	HarmonyPalette* find_palette_mut(const synfig::String& palette_id);
	synfig::String active_palette_id() const { return active_palette_id_; }
	void set_active_palette_id(const synfig::String& id);

	synfig::String create_palette(
		const synfig::String& name,
		PaletteKind kind = PALETTE_COLOUR,
		PaletteLocation loc = PALETTE_LOC_SCENE,
		const synfig::String& element_id = synfig::String());

	//! Clone palette: preserves ALL color_ids so Day -> Night override works without repainting!
	synfig::String clone_palette(const synfig::String& source_id, const synfig::String& new_name);
	//! Duplicate palette: creates independent swatches with BRAND-NEW color_ids
	synfig::String duplicate_palette(const synfig::String& source_id, const synfig::String& new_name);
	bool rename_palette(const synfig::String& palette_id, const synfig::String& new_name);
	bool remove_palette(const synfig::String& palette_id, bool delete_on_disk = false);
	bool move_palette_order(const synfig::String& palette_id, int delta); // -1 up, +1 down
	bool set_master_palette(const synfig::String& palette_id, bool is_master);

	//! Create a new palette from currently selected layers' colors (with new IDs)
	synfig::String create_palette_from_selection(
		const std::vector<synfig::Layer::Handle>& selected_layers,
		const synfig::String& name);

	// Swatch CRUD, Orphan Detection, Clipboard (Cut/Copy/Paste Values/New/Clone/ID), Colour Storage Library
	synfig::String add_swatch(
		const synfig::String& palette_id,
		const synfig::String& name,
		const synfig::Color& color,
		SwatchType type = SWATCH_SOLID,
		const synfig::Gradient& grad = synfig::Gradient(),
		const synfig::String& texture_path = synfig::String(),
		const synfig::String& explicit_color_id = synfig::String());

	bool update_swatch_color(const synfig::String& palette_id, const synfig::String& color_id, const synfig::Color& color);
	bool update_swatch_gradient(const synfig::String& palette_id, const synfig::String& color_id, const synfig::Gradient& grad, bool radial);
	bool update_swatch_texture(const synfig::String& palette_id, const synfig::String& color_id, const synfig::String& tex_path);
	bool rename_swatch(const synfig::String& palette_id, const synfig::String& color_id, const synfig::String& new_name);
	bool set_swatch_protected(const synfig::String& palette_id, const synfig::String& color_id, bool prot);

	//! Count layers referencing a color_id (orphan warning before delete)
	int count_color_id_references(const synfig::Canvas::Handle& canvas, const synfig::String& color_id) const;
	//! Delete swatch (refuses if protected; returns orphan reference count via out_orphans)
	bool delete_swatch(const synfig::String& palette_id, const synfig::String& color_id, const synfig::Canvas::Handle& canvas, int* out_orphans = nullptr);
	//! Recover a deleted/orphan colour ID into a palette
	bool recover_orphan_color_id(const synfig::String& palette_id, const synfig::String& color_id, const synfig::String& name, const synfig::Color& fallback);

	// Clipboard operations
	bool copy_swatch(const synfig::String& palette_id, const synfig::String& color_id, bool cut = false);
	synfig::String copy_color_id(const synfig::String& palette_id, const synfig::String& color_id) const;
	synfig::String paste_swatch_as_new(const synfig::String& target_palette_id);
	synfig::String paste_swatch_as_clone(const synfig::String& target_palette_id);
	bool paste_swatch_values(const synfig::String& target_palette_id, const synfig::String& target_color_id);

	// Colour Storage Library (unlinked personal colour storage)
	void add_to_storage_library(const HarmonySwatch& swatch);
	std::vector<HarmonySwatch> list_storage_library() const { return storage_library_; }
	void clear_storage_library() { storage_library_.clear(); }

	// Tint Mode (Offset / Blend)
	static synfig::Color tint_color(const synfig::Color& base, const synfig::Color& tint, TintBlendMode mode, double amount);
	bool tint_palette(const synfig::String& palette_id, const synfig::Color& tint, TintBlendMode mode, double amount);

	// File I/O: Save/Load .lpal, Import/Link Harmony .plt & GIMP .gpl, Back up Palettes
	bool save_palette_file(const synfig::String& palette_id, const synfig::String& path);
	synfig::String import_or_link_palette_file(
		const synfig::String& path,
		bool external_link,
		PaletteLocation loc = PALETTE_LOC_SCENE);
	bool backup_palettes_to_dir(const synfig::String& dir) const;

	// Scene Binding, Whole Palette Overrides (Clone Day -> Night), Colour Fade & Pencil Line Texture/Gradient
	//! Bind matching layer colors in canvas to exported ValueNodes keyed by swatch color_id
	int bind_canvas_to_palette(
		const etl::handle<CanvasInterface>& ci,
		const synfig::String& palette_id,
		double tolerance = 0.03);

	//! Whole Palette Override: swap exported ValueNode colors using a clone palette (e.g., Day -> Night!)
	int apply_palette_override(
		const etl::handle<CanvasInterface>& ci,
		const synfig::String& override_palette_id,
		const synfig::Time& t = synfig::Time(0));

	//! Override a single colour ID in the scene
	bool override_single_color(
		const etl::handle<CanvasInterface>& ci,
		const synfig::String& color_id,
		const synfig::Color& override_color,
		const synfig::Time& t = synfig::Time(0));

	//! Fade to alternate palette (fade_amount in [0..1], animatable across time)
	int fade_to_palette(
		const etl::handle<CanvasInterface>& ci,
		const synfig::String& from_palette_id,
		const synfig::String& to_palette_id,
		double fade_amount,
		const synfig::Time& t = synfig::Time(0));

	//! Fade an individual colour ID toward a custom color
	bool fade_individual_color(
		const etl::handle<CanvasInterface>& ci,
		const synfig::String& color_id,
		const synfig::Color& from_color,
		const synfig::Color& to_color,
		double fade_amount,
		const synfig::Time& t = synfig::Time(0));

	//! Edit texture or gradient on a pencil line (lullaby_textured_outline or advanced_outline)
	bool apply_swatch_to_pencil_line(
		const etl::handle<CanvasInterface>& ci,
		const synfig::Layer::Handle& line_layer,
		const synfig::String& palette_id,
		const synfig::String& color_id);

	// Optimize Colours & Optimize Palettes
	std::vector<synfig::String> find_unused_colors(const synfig::Canvas::Handle& canvas, const synfig::String& palette_id) const;
	std::vector<std::pair<synfig::String, synfig::String> > find_duplicate_colors(const synfig::String& palette_id, double tol = 0.01) const;
	ColorOptimizeReport optimize_colors(const etl::handle<CanvasInterface>& ci, const synfig::String& palette_id, bool remove_unused, bool merge_duplicates);
	ColorOptimizeReport optimize_palettes(const etl::handle<CanvasInterface>& ci, bool remove_unused_palettes, bool merge_identical_palettes);

	void reset_defaults();

private:
	PaletteManager();
	synfig::String generate_uid(const char* prefix);

	std::vector<HarmonyPalette> palettes_;
	std::vector<HarmonySwatch> storage_library_;
	synfig::String active_palette_id_;
	bool has_clipboard_;
	HarmonySwatch clipboard_swatch_;
	SwatchDisplayMode display_mode_;
	PaletteFilterMode filter_mode_;
	bool master_lock_enabled_;
	int next_uid_;
};

} // namespace synfigapp

#endif // __SYNFIG_APP_PALETTEMANAGER_H
