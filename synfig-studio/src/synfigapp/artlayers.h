/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/artlayers.h
**	\brief Harmony art layers (Underlay, Color, Line, Overlay), Art Layer Manager,
**	       and display-only Light Table / Art Layer Preview for vector drawings.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIGAPP_ARTLAYERS_H
#define __SYNFIGAPP_ARTLAYERS_H

#include <utility>
#include <vector>

#include <sigc++/sigc++.h>

#include <synfig/canvas.h>
#include <synfig/layer.h>

namespace synfigapp {

class CanvasInterface;

/*!	A drawing is a Switch (or a group) whose exposures hold up to four groups, one for each
**	art layer. Drawing tools create their layers through get_target(), so that new artwork
**	goes into the drawing instead of beside it.
*/
namespace ArtLayers {

enum Art {
	AUTO,     //!< lines in Line Art, everything else in Color Art
	UNDERLAY,
	COLOR_ART,
	LINE_ART,
	OVERLAY
};

//! Display-only preview mode for a drawing's four art layers (never affects final render or .sif).
enum PreviewMode {
	PREVIEW_ALL = 0,                    //!< Preview All Art Layers at full opacity
	PREVIEW_ACTIVE_ONLY = 1,            //!< Isolate only the active Art Layer (e.g. Colour Art only)
	PREVIEW_LINE_AND_COLOR = 2,         //!< Preview Line Art + Colour Art (hide Overlay & Underlay)
	PREVIEW_ACTIVE_WITH_LIGHT_TABLE = 3 //!< Active Art Layer at 100%, other Art Layers dimmed
};

//! Display-only Light Table configuration (affects WorkArea preview only, never saved or rendered).
struct LightTableConfig {
	bool enabled;                  //!< Master Light Table toggle (dims non-selected layers)
	float other_layers_opacity;    //!< 0.05..1.0 washout opacity for non-selected layers / reference drawings
	float art_layer_opacity;       //!< 0.05..1.0 washout opacity for non-active art layers
	bool dim_non_selected_layers;  //!< Dim sibling layers outside the active layer/drawing
	bool dim_other_art_layers;     //!< Dim non-active art layers in PREVIEW_ACTIVE_WITH_LIGHT_TABLE
	bool breakdown_trace_mode;     //!< Character breakdown tracing mode (washes out all non-selected reference layers)

	LightTableConfig():
		enabled(false),
		other_layers_opacity(0.35f),
		art_layer_opacity(0.30f),
		dim_non_selected_layers(true),
		dim_other_art_layers(true),
		breakdown_trace_mode(false) {}

	bool operator==(const LightTableConfig& rhs) const;
	bool operator!=(const LightTableConfig& rhs) const { return !(*this == rhs); }
};

//! Snapshot of layer counts and enabled flags across the four art layers of an exposure.
struct ArtLayerStats {
	int overlay_count;
	int line_count;
	int color_count;
	int underlay_count;
	bool overlay_enabled;
	bool line_enabled;
	bool color_enabled;
	bool underlay_enabled;

	ArtLayerStats():
		overlay_count(0), line_count(0), color_count(0), underlay_count(0),
		overlay_enabled(true), line_enabled(true), color_enabled(true), underlay_enabled(true) {}
};

//! The art layer chosen by the user for new artwork.
Art get_current();
void set_current(Art art);

//! Switch active art layer (e.g. Switch to Colour Art / Line Art) and notify preview renderers.
void switch_to(Art art);

//! Display-only Art Layer Preview Mode (Preview All, Isolate Active, Line+Colour, Active+Light Table).
PreviewMode get_preview_mode();
void set_preview_mode(PreviewMode mode);

//! Display-only Light Table configuration.
const LightTableConfig& get_light_table_config();
void set_light_table_config(const LightTableConfig& cfg);

//! Emitted whenever active art layer, preview mode, or Light Table config changes.
sigc::signal<void>& signal_display_changed();

//! Add the four empty art layers to a new exposure, without undo.
void fill_exposure(const synfig::Layer::Handle& exposure);

//! True when `canvas` holds art layer groups.
bool is_exposure(const synfig::Canvas::Handle& canvas);

//! Layers to go through from a selected drawing down to its current exposure, starting with
//! `layer` itself. Empty when `layer` is not a drawing or is already inside its exposure.
std::vector<synfig::Layer::Handle> path_to_exposure(const synfig::Layer::Handle& layer);

//! Where a tool must create a `type` layer, given the place beside the selected layer.
//! Changes `canvas` and `depth` only inside drawings. Creates the art group when missing (undoable).
void get_target(CanvasInterface& canvas_interface, const synfig::String& type, synfig::Canvas::Handle& canvas, int& depth);

//! Return the Overlay / LineArt / ColorArt / Underlay group of the drawing's current exposure (or null).
synfig::Layer::Handle find_art_group(const synfig::Layer::Handle& drawing, Art art);

//! Inspect counts and enabled state of the four art layers in `drawing`'s current exposure.
ArtLayerStats get_stats(const synfig::Layer::Handle& drawing);

//! Toggle active/visibility of a specific art layer in `drawing` (undoable).
bool set_art_layer_enabled(
	CanvasInterface& canvas_interface,
	const synfig::Layer::Handle& drawing,
	Art art,
	bool enabled,
	bool all_exposures = false);

//! Empty all layers inside `art` in `drawing` (undoable). Returns number of removed layers.
int clear_art_layer(
	CanvasInterface& canvas_interface,
	const synfig::Layer::Handle& drawing,
	Art art,
	bool all_exposures = false);

//! Deep-clone all artwork from `src` art layer into `dst` art layer (undoable). Returns cloned count.
int clone_art_layer(
	CanvasInterface& canvas_interface,
	const synfig::Layer::Handle& drawing,
	Art src,
	Art dst,
	bool all_exposures = false);

//! Merge artwork from `src` art layer into `dst` art layer (undoable).
//! When `keep_source` is false, `src` is cleared after copying into `dst`. Returns merged count.
int merge_art_layers(
	CanvasInterface& canvas_interface,
	const synfig::Layer::Handle& drawing,
	Art src,
	Art dst,
	bool keep_source = false,
	bool all_exposures = false);

/*!	\class ScopedPreviewGuard
**	\brief Display-only RAII guard applied around WorkArea `build_rendering_task()` to
**	       render Light Table dimming and Art Layer Preview isolation without ever mutating
**	       saved documents or final renders. Restores all layer states in its destructor.
*/
class ScopedPreviewGuard {
	std::vector<std::pair<synfig::Layer::Handle, synfig::Real> > saved_amounts_;
	std::vector<std::pair<synfig::Layer::Handle, bool> > saved_actives_;

	ScopedPreviewGuard(const ScopedPreviewGuard&);
	ScopedPreviewGuard& operator=(const ScopedPreviewGuard&);

public:
	ScopedPreviewGuard(const synfig::Canvas::Handle& root_canvas, const synfig::Layer::Handle& selected_layer);
	~ScopedPreviewGuard();

	bool is_active() const { return !saved_amounts_.empty() || !saved_actives_.empty(); }
};

} // namespace ArtLayers
} // namespace synfigapp

#endif