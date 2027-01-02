/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/viewcontrols.h
**	\brief T8.8 View Controls, Field Charts, Safe Area, Render Modes (Matte /
**	       OpenGL Fast / Show Strokes), Advanced Onion Skin, Shift & Trace
**	       Properties, Flipping / Jog / Shuttle / Mini Playback, and References.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIGAPP_VIEWCONTROLS_H
#define __SYNFIGAPP_VIEWCONTROLS_H

#include <cstdint>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include <sigc++/sigc++.h>

#include <synfig/canvas.h>
#include <synfig/color.h>
#include <synfig/layer.h>
#include <synfig/rect.h>
#include <synfig/renddesc.h>
#include <synfig/string.h>
#include <synfig/vector.h>

namespace synfigapp {

class CanvasInterface;

enum WorkspaceViewMode {
	VIEW_CAMERA = 0,
	VIEW_DRAWING = 1,
	VIEW_TOP = 2,
	VIEW_SIDE = 3
};

enum FullScreenMode {
	FULLSCREEN_OFF = 0,
	FULLSCREEN_CANVAS = 1,
	FULLSCREEN_HIDE_DOCKS = 2
};

enum GridKind {
	GRID_SQUARE = 0,
	GRID_FIELD_12 = 1,
	GRID_FIELD_16 = 2,
	GRID_PROPORTION = 3
};

enum GridPlacement {
	GRID_UNDERLAY = 0,
	GRID_OVERLAY = 1
};

enum ViewportRenderMode {
	RENDER_NORMAL = 0,
	RENDER_OPENGL_FAST = 1,
	RENDER_MATTE = 2,
	RENDER_STROKES = 3,
	RENDER_STROKES_COLOUR_WASH = 4
};

enum PegPosition {
	PEG_TOP = 0,
	PEG_BOTTOM = 1
};

struct LineSegment2D {
	synfig::Point a;
	synfig::Point b;
	bool major;

	LineSegment2D(): major(false) {}
	LineSegment2D(const synfig::Point& p0, const synfig::Point& p1, bool is_major = false):
		a(p0), b(p1), major(is_major) {}
};

struct ViewTransformState {
	double rotation_deg;
	//! Harmony's Mirror View: the stage shows the scene flipped left to right. Only the view, never the render.
	bool mirror_view = false;
	WorkspaceViewMode view_mode;
	FullScreenMode fullscreen_mode;

	double quick_closeup_factor;
	double max_zoom;
	bool shortcut_zooms_on_mouse;
	bool quick_closeup_active;
	double pre_closeup_zoom;

	double default_zoom_camera;
	double default_zoom_top;
	double default_zoom_side;

	bool touch_pan_enabled;
	bool touch_zoom_enabled;
	bool touch_rotate_enabled;

	synfig::Point cursor_world;
	synfig::Color cursor_color;

	ViewTransformState():
		rotation_deg(0.0),
		view_mode(VIEW_CAMERA),
		fullscreen_mode(FULLSCREEN_OFF),
		quick_closeup_factor(2.5),
		max_zoom(64.0),
		shortcut_zooms_on_mouse(true),
		quick_closeup_active(false),
		pre_closeup_zoom(1.0),
		default_zoom_camera(1.0),
		default_zoom_top(1.0),
		default_zoom_side(1.0),
		touch_pan_enabled(true),
		touch_zoom_enabled(true),
		touch_rotate_enabled(true),
		cursor_world(0, 0),
		cursor_color(0, 0, 0, 0) {}

	void rotate_cw(double step_deg = 15.0);
	void rotate_ccw(double step_deg = 15.0);
	void reset_rotation();
	void apply_touch_rotate(double delta_deg);

	double toggle_quick_closeup(double current_zoom);
	double clamp_zoom(double z) const;
	double default_zoom_for(WorkspaceViewMode mode) const;
	FullScreenMode cycle_fullscreen();

	//! Convert a world point to standard animation Field Chart coordinates (EW, NS) in [-fields/2, +fields/2].
	static synfig::Vector world_to_fields(const synfig::Point& pt, const synfig::RendDesc& desc, int field_count = 12);
	static synfig::String format_field_coords(const synfig::Point& pt, const synfig::RendDesc& desc, int field_count = 12);
};

struct GridOverlayConfig {
	GridKind kind;
	GridPlacement placement;
	bool outline_only;
	bool show_safe_area;
	int proportion_divisions;
	bool field_units_enabled;

	GridOverlayConfig():
		kind(GRID_SQUARE),
		placement(GRID_OVERLAY),
		outline_only(false),
		show_safe_area(false),
		proportion_divisions(3),
		field_units_enabled(false) {}

	//! Build world-space lines for 12-Field or 16-Field chart (or outer border only when outline_only).
	static std::vector<LineSegment2D> build_field_chart_lines(
		const synfig::RendDesc& desc, int fields, bool outline_only);

	//! Build world-space lines for Proportion Grid (e.g. 3x3 Rule of Thirds, NxN divisions).
	static std::vector<LineSegment2D> build_proportion_grid_lines(
		const synfig::RendDesc& desc, int divisions, bool outline_only);

	//! Build Title Safe (80%) and Action Safe (90%) rectangles in world coordinates.
	static void build_safe_area_rects(
		const synfig::RendDesc& desc,
		synfig::Rect& out_action_safe,
		synfig::Rect& out_title_safe);
};

struct AdvancedOnionState {
	bool selected_layers_only;
	bool custom_drawings_enabled;
	std::set<int> included_frames;
	std::set<int> excluded_frames;
	int timeline_handle_past;
	int timeline_handle_future;

	AdvancedOnionState():
		selected_layers_only(false),
		custom_drawings_enabled(false),
		timeline_handle_past(1),
		timeline_handle_future(1) {}

	void set_quick_count(int count);
	void set_timeline_handles(int past, int future);
	void include_frame(int frame);
	void exclude_frame(int frame);
	void clear_custom_frames();

	//! Resolve past and future frame indices honoring custom include/exclude sets.
	void resolve_frames(
		int current_frame,
		int past_count,
		int future_count,
		int min_frame,
		int max_frame,
		std::vector<int>& out_past,
		std::vector<int>& out_future) const;
};

struct ShiftTraceProperties {
	bool enabled;
	bool show_crosshair;
	bool show_manipulators;
	bool show_outline;
	bool show_pegs;
	PegPosition peg_position;
	std::map<int, double> frame_scales;

	// Customizable keyboard shortcuts (action -> key name)
	synfig::String key_prev_ref;
	synfig::String key_next_ref;
	synfig::String key_reset;
	synfig::String key_exit;

	ShiftTraceProperties():
		enabled(true),
		show_crosshair(true),
		show_manipulators(true),
		show_outline(true),
		show_pegs(false),
		peg_position(PEG_TOP),
		key_prev_ref("["),
		key_next_ref("]"),
		key_reset("r"),
		key_exit("Escape") {}

	double get_scale(int frame) const;
	void set_scale(int frame, double scale);
	void reset_scale(int frame);
	void reset_all_scales();

	void set_shortcut(const synfig::String& action, const synfig::String& key);
	synfig::String get_shortcut(const synfig::String& action) const;
	synfig::String match_shortcut(const synfig::String& key) const;

	//! Pick the closest reference frame to `world_pt` within `max_radius` (for Ctrl+Click / click onion skin).
	static int pick_reference_frame_at(
		const synfig::Point& world_pt,
		const std::vector<std::pair<int, synfig::Point> >& frame_centers,
		double max_radius);
};

struct PlaybackController {
	int mini_playback_before;
	int mini_playback_after;
	double shuttle_speed;
	bool preview_cancelled;

	PlaybackController():
		mini_playback_before(5),
		mini_playback_after(5),
		shuttle_speed(0.0),
		preview_cancelled(false) {}

	std::pair<int, int> compute_mini_playback_range(int current_frame, int min_frame, int max_frame) const;
	static std::pair<int, int> compute_selected_drawings_range(const std::vector<int>& selected_frames);
	static int jog_step(int current_frame, int delta, int min_frame, int max_frame);
	void set_shuttle(double speed);
	void cancel_preview() { preview_cancelled = true; shuttle_speed = 0.0; }
	void reset_cancel() { preview_cancelled = false; }

	//! Flip to previous (-1) or next (+1) drawing/keyframe in a sorted frame list.
	static int flip_drawing(int current_frame, const std::vector<int>& drawing_frames, int direction);

	//! Step to previous (-1) or next (+1) layer in a canvas.
	static synfig::Layer::Handle step_layer(
		const synfig::Canvas::Handle& canvas,
		const synfig::Layer::Handle& current_layer,
		int direction);
};

struct ReferenceItem {
	synfig::String id;
	synfig::String name;
	synfig::String filepath;
	bool loaded;
	bool is_default;
	bool visible;
	bool is_rotoscope;
	float opacity;
	synfig::Layer::Handle layer;

	ReferenceItem():
		loaded(false), is_default(false), visible(true), is_rotoscope(false), opacity(0.5f) {}
};

class ReferenceManager {
	std::vector<ReferenceItem> items_;
	int next_id_;

	synfig::String alloc_id();

public:
	ReferenceManager(): next_id_(1) {}

	//! Import an image/reference file as a dimmed non-rendering reference layer (undoable).
	synfig::String import_reference(
		CanvasInterface& ci,
		const synfig::String& filepath,
		const synfig::String& name = synfig::String(),
		bool is_default = false,
		float opacity = 0.5f);

	//! Snapshot/clone the current drawing into a display reference layer (undoable).
	synfig::String use_current_drawing_as_reference(
		CanvasInterface& ci,
		const synfig::Layer::Handle& drawing,
		float opacity = 0.45f);

	//! Setup a background rotoscoping video/image sequence layer at the bottom of the canvas (undoable).
	synfig::String setup_rotoscoping_layer(
		CanvasInterface& ci,
		const synfig::String& filepath,
		float opacity = 0.6f);

	//! Load (re-enable) all references marked as default. Returns count loaded.
	int load_default_references();

	//! Unload (hide/disable without deleting metadata) a reference by id.
	bool unload_reference(const synfig::String& id);

	//! Reload a previously unloaded reference by id.
	bool reload_reference(const synfig::String& id);

	//! Delete a reference and remove its canvas layer (undoable).
	bool delete_reference(CanvasInterface& ci, const synfig::String& id);

	const std::vector<ReferenceItem>& items() const { return items_; }
	void clear_registry() { items_.clear(); }
};

//! Fast ARGB32 Matte View filter: turns alpha channel into grayscale white-on-black matte.
void apply_matte_view_argb32(
	uint32_t* dst,
	const uint32_t* src,
	int width,
	int height,
	int dst_stride_px,
	int src_stride_px);

//! Fast ARGB32 Show Strokes / Show Strokes with Colour Wash filter.
void apply_strokes_view_argb32(
	uint32_t* dst,
	const uint32_t* src,
	int width,
	int height,
	int dst_stride_px,
	int src_stride_px,
	bool colour_wash);

//! Process-wide View Controls singleton coordinating WorkArea, Grid, Shift&Trace, Onion Skin & Playback.
class ViewControls {
	ViewTransformState transform_;
	GridOverlayConfig grid_;
	ViewportRenderMode render_mode_;
	bool auto_render_;
	bool render_current_requested_;
	AdvancedOnionState advanced_onion_;
	ShiftTraceProperties shift_trace_;
	PlaybackController playback_;
	ReferenceManager references_;
	sigc::signal<void> signal_changed_;

	ViewControls():
		render_mode_(RENDER_NORMAL),
		auto_render_(true),
		render_current_requested_(false) {}

public:
	static ViewControls& instance();

	ViewTransformState& transform() { return transform_; }
	const ViewTransformState& transform() const { return transform_; }

	GridOverlayConfig& grid() { return grid_; }
	const GridOverlayConfig& grid() const { return grid_; }

	ViewportRenderMode render_mode() const { return render_mode_; }
	void set_render_mode(ViewportRenderMode mode);

	bool auto_render() const { return auto_render_; }
	void set_auto_render(bool enabled);
	void request_render_current_frame();
	bool consume_render_current_frame_request();

	AdvancedOnionState& advanced_onion() { return advanced_onion_; }
	const AdvancedOnionState& advanced_onion() const { return advanced_onion_; }

	ShiftTraceProperties& shift_trace() { return shift_trace_; }
	const ShiftTraceProperties& shift_trace() const { return shift_trace_; }

	PlaybackController& playback() { return playback_; }
	const PlaybackController& playback() const { return playback_; }

	ReferenceManager& references() { return references_; }
	const ReferenceManager& references() const { return references_; }

	void notify_changed() { signal_changed_(); }
	sigc::signal<void>& signal_changed() { return signal_changed_; }

	void reset_defaults();
};

} // namespace synfigapp

#endif // __SYNFIGAPP_VIEWCONTROLS_H
