/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/viewcontrols.cpp
**	\brief T8.8 View Controls, Field Charts, Safe Area, Render Modes, Advanced
**	       Onion Skin, Shift & Trace Properties, Playback & References.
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

#include "viewcontrols.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <synfig/general.h>
#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/localization.h>

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

static double normalize_angle_deg(double deg)
{
	double r = std::fmod(deg, 360.0);
	if (r > 180.0) r -= 360.0;
	if (r <= -180.0) r += 360.0;
	if (std::fabs(r) < 1e-6) r = 0.0;
	return r;
}

static bool remove_layer_via_action(CanvasInterface& ci, const Layer::Handle& layer)
{
	if (!layer || !layer->get_canvas() || !ci.get_instance())
		return false;
	Action::Handle act = Action::create("LayerRemove");
	if (!act)
		return false;
	act->set_param("canvas", layer->get_canvas());
	act->set_param("canvas_interface", etl::handle<CanvasInterface>(&ci));
	act->set_param("layer", layer);
	return act->is_ready() && ci.get_instance()->perform_action(act);
}

} // anonymous namespace

/* === ViewTransformState ================================================== */

void
ViewTransformState::rotate_cw(double step_deg)
{
	rotation_deg = normalize_angle_deg(rotation_deg + step_deg);
}

void
ViewTransformState::rotate_ccw(double step_deg)
{
	rotation_deg = normalize_angle_deg(rotation_deg - step_deg);
}

void
ViewTransformState::reset_rotation()
{
	rotation_deg = 0.0;
}

void
ViewTransformState::apply_touch_rotate(double delta_deg)
{
	if (!touch_rotate_enabled)
		return;
	rotation_deg = normalize_angle_deg(rotation_deg + delta_deg);
}

double
ViewTransformState::clamp_zoom(double z) const
{
	const double mz = std::max(1.0, max_zoom);
	return std::max(0.02, std::min(mz, z));
}

double
ViewTransformState::toggle_quick_closeup(double current_zoom)
{
	if (!quick_closeup_active) {
		pre_closeup_zoom = current_zoom;
		quick_closeup_active = true;
		const double factor = std::max(1.1, quick_closeup_factor);
		return clamp_zoom(current_zoom * factor);
	} else {
		quick_closeup_active = false;
		return clamp_zoom(pre_closeup_zoom);
	}
}

double
ViewTransformState::default_zoom_for(WorkspaceViewMode mode) const
{
	switch (mode) {
	case VIEW_TOP:  return clamp_zoom(default_zoom_top);
	case VIEW_SIDE: return clamp_zoom(default_zoom_side);
	case VIEW_DRAWING:
	case VIEW_CAMERA:
	default:        return clamp_zoom(default_zoom_camera);
	}
}

FullScreenMode
ViewTransformState::cycle_fullscreen()
{
	switch (fullscreen_mode) {
	case FULLSCREEN_OFF:        fullscreen_mode = FULLSCREEN_CANVAS; break;
	case FULLSCREEN_CANVAS:     fullscreen_mode = FULLSCREEN_HIDE_DOCKS; break;
	case FULLSCREEN_HIDE_DOCKS: fullscreen_mode = FULLSCREEN_OFF; break;
	}
	return fullscreen_mode;
}

Vector
ViewTransformState::world_to_fields(const Point& pt, const RendDesc& desc, int field_count)
{
	const Rect r(desc.get_tl(), desc.get_br());
	const double w = std::max(1e-6, double(r.maxx - r.minx));
	const double h = std::max(1e-6, double(r.maxy - r.miny));
	const double cx = 0.5 * (r.minx + r.maxx);
	const double cy = 0.5 * (r.miny + r.maxy);
	const double half_f = std::max(1, field_count) * 0.5;
	const double ew = ((pt[0] - cx) / (w * 0.5)) * half_f;
	const double ns = ((pt[1] - cy) / (h * 0.5)) * half_f;
	return Vector(ew, ns);
}

String
ViewTransformState::format_field_coords(const Point& pt, const RendDesc& desc, int field_count)
{
	const Vector f = world_to_fields(pt, desc, field_count);
	char buf[64];
	std::snprintf(buf, sizeof(buf), "%.2f%c, %.2f%c",
		std::fabs(f[0]), f[0] >= 0.0 ? 'E' : 'W',
		std::fabs(f[1]), f[1] >= 0.0 ? 'N' : 'S');
	return String(buf);
}

/* === GridOverlayConfig =================================================== */

std::vector<LineSegment2D>
GridOverlayConfig::build_field_chart_lines(const RendDesc& desc, int fields, bool outline_only)
{
	std::vector<LineSegment2D> out;
	const int n = std::max(2, fields);
	const Rect r(desc.get_tl(), desc.get_br());
	const double x0 = r.minx, x1 = r.maxx, y0 = r.miny, y1 = r.maxy;

	// Always add outer camera / field frame boundary
	out.push_back(LineSegment2D(Point(x0, y0), Point(x1, y0), true));
	out.push_back(LineSegment2D(Point(x1, y0), Point(x1, y1), true));
	out.push_back(LineSegment2D(Point(x1, y1), Point(x0, y1), true));
	out.push_back(LineSegment2D(Point(x0, y1), Point(x0, y0), true));
	if (outline_only)
		return out;

	const double cx = 0.5 * (x0 + x1);
	const double cy = 0.5 * (y0 + y1);

	// Vertical and horizontal field lines (standard 12-field or 16-field grid)
	for (int i = 1; i < n; ++i) {
		const double t = double(i) / double(n);
		const double x = x0 + (x1 - x0) * t;
		const double y = y0 + (y1 - y0) * t;
		const bool is_center = (i * 2 == n);
		out.push_back(LineSegment2D(Point(x, y0), Point(x, y1), is_center));
		out.push_back(LineSegment2D(Point(x0, y), Point(x1, y), is_center));
	}

	// Diagonal alignment lines through center (classic Harmony Field Chart)
	out.push_back(LineSegment2D(Point(x0, y0), Point(x1, y1), false));
	out.push_back(LineSegment2D(Point(x0, y1), Point(x1, y0), false));
	// Center cross marker
	const double tick = std::min(x1 - x0, y1 - y0) * 0.04;
	out.push_back(LineSegment2D(Point(cx - tick, cy), Point(cx + tick, cy), true));
	out.push_back(LineSegment2D(Point(cx, cy - tick), Point(cx, cy + tick), true));

	return out;
}

std::vector<LineSegment2D>
GridOverlayConfig::build_proportion_grid_lines(const RendDesc& desc, int divisions, bool outline_only)
{
	std::vector<LineSegment2D> out;
	const int divs = std::max(2, std::min(16, divisions));
	const Rect r(desc.get_tl(), desc.get_br());
	const double x0 = r.minx, x1 = r.maxx, y0 = r.miny, y1 = r.maxy;

	out.push_back(LineSegment2D(Point(x0, y0), Point(x1, y0), true));
	out.push_back(LineSegment2D(Point(x1, y0), Point(x1, y1), true));
	out.push_back(LineSegment2D(Point(x1, y1), Point(x0, y1), true));
	out.push_back(LineSegment2D(Point(x0, y1), Point(x0, y0), true));
	if (outline_only)
		return out;

	for (int i = 1; i < divs; ++i) {
		const double t = double(i) / double(divs);
		const double x = x0 + (x1 - x0) * t;
		const double y = y0 + (y1 - y0) * t;
		out.push_back(LineSegment2D(Point(x, y0), Point(x, y1), false));
		out.push_back(LineSegment2D(Point(x0, y), Point(x1, y), false));
	}
	return out;
}

void
GridOverlayConfig::build_safe_area_rects(
	const RendDesc& desc,
	Rect& out_action_safe,
	Rect& out_title_safe)
{
	const Rect r(desc.get_tl(), desc.get_br());
	const double cx = 0.5 * (r.minx + r.maxx);
	const double cy = 0.5 * (r.miny + r.maxy);
	const double hw = 0.5 * (r.maxx - r.minx);
	const double hh = 0.5 * (r.maxy - r.miny);

	// Standard broadcast Action Safe = 90%, Title Safe = 80%
	out_action_safe = Rect(cx - hw * 0.90, cy - hh * 0.90, cx + hw * 0.90, cy + hh * 0.90);
	out_title_safe  = Rect(cx - hw * 0.80, cy - hh * 0.80, cx + hw * 0.80, cy + hh * 0.80);
}

/* === AdvancedOnionState ================================================== */

void
AdvancedOnionState::set_quick_count(int count)
{
	const int c = std::max(0, std::min(3, count));
	timeline_handle_past = c;
	timeline_handle_future = c;
}

void
AdvancedOnionState::set_timeline_handles(int past, int future)
{
	timeline_handle_past = std::max(0, std::min(20, past));
	timeline_handle_future = std::max(0, std::min(20, future));
}

void
AdvancedOnionState::include_frame(int frame)
{
	excluded_frames.erase(frame);
	included_frames.insert(frame);
	custom_drawings_enabled = true;
}

void
AdvancedOnionState::exclude_frame(int frame)
{
	included_frames.erase(frame);
	excluded_frames.insert(frame);
	custom_drawings_enabled = true;
}

void
AdvancedOnionState::clear_custom_frames()
{
	included_frames.clear();
	excluded_frames.clear();
	custom_drawings_enabled = false;
}

void
AdvancedOnionState::resolve_frames(
	int current_frame,
	int past_count,
	int future_count,
	int min_frame,
	int max_frame,
	std::vector<int>& out_past,
	std::vector<int>& out_future) const
{
	out_past.clear();
	out_future.clear();

	std::set<int> past_set, future_set;
	for (int i = 1; i <= past_count; ++i) {
		const int f = current_frame - i;
		if (f >= min_frame && f <= max_frame && !excluded_frames.count(f))
			past_set.insert(f);
	}
	for (int i = 1; i <= future_count; ++i) {
		const int f = current_frame + i;
		if (f >= min_frame && f <= max_frame && !excluded_frames.count(f))
			future_set.insert(f);
	}

	if (custom_drawings_enabled) {
		for (std::set<int>::const_iterator it = included_frames.begin(); it != included_frames.end(); ++it) {
			const int f = *it;
			if (f < min_frame || f > max_frame || f == current_frame) continue;
			if (f < current_frame)
				past_set.insert(f);
			else
				future_set.insert(f);
		}
	}

	// Closest-first order for past (descending) and future (ascending)
	for (std::set<int>::reverse_iterator it = past_set.rbegin(); it != past_set.rend(); ++it)
		out_past.push_back(*it);
	for (std::set<int>::const_iterator it = future_set.begin(); it != future_set.end(); ++it)
		out_future.push_back(*it);
}

/* === ShiftTraceProperties ================================================ */

double
ShiftTraceProperties::get_scale(int frame) const
{
	std::map<int, double>::const_iterator it = frame_scales.find(frame);
	return it != frame_scales.end() ? it->second : 1.0;
}

void
ShiftTraceProperties::set_scale(int frame, double scale)
{
	const double clamped = std::max(0.1, std::min(10.0, scale));
	if (std::fabs(clamped - 1.0) < 1e-4)
		frame_scales.erase(frame);
	else
		frame_scales[frame] = clamped;
}

void
ShiftTraceProperties::reset_scale(int frame)
{
	frame_scales.erase(frame);
}

void
ShiftTraceProperties::reset_all_scales()
{
	frame_scales.clear();
}

void
ShiftTraceProperties::set_shortcut(const String& action, const String& key)
{
	if (action == "prev_ref")      key_prev_ref = key;
	else if (action == "next_ref") key_next_ref = key;
	else if (action == "reset")    key_reset = key;
	else if (action == "exit")     key_exit = key;
}

String
ShiftTraceProperties::get_shortcut(const String& action) const
{
	if (action == "prev_ref")      return key_prev_ref;
	if (action == "next_ref")      return key_next_ref;
	if (action == "reset")         return key_reset;
	if (action == "exit")          return key_exit;
	return String();
}

String
ShiftTraceProperties::match_shortcut(const String& key) const
{
	if (key.empty()) return String();
	if (key == key_prev_ref) return "prev_ref";
	if (key == key_next_ref) return "next_ref";
	if (key == key_reset)    return "reset";
	if (key == key_exit)     return "exit";
	return String();
}

int
ShiftTraceProperties::pick_reference_frame_at(
	const Point& world_pt,
	const std::vector<std::pair<int, Point> >& frame_centers,
	double max_radius)
{
	int best_frame = -1;
	double best_d = max_radius;
	for (size_t i = 0; i < frame_centers.size(); ++i) {
		const double d = (frame_centers[i].second - world_pt).mag();
		if (d <= best_d) {
			best_d = d;
			best_frame = frame_centers[i].first;
		}
	}
	return best_frame;
}

/* === PlaybackController ================================================== */

std::pair<int, int>
PlaybackController::compute_mini_playback_range(int current_frame, int min_frame, int max_frame) const
{
	const int start_f = std::max(min_frame, current_frame - std::max(0, mini_playback_before));
	const int end_f = std::min(max_frame, current_frame + std::max(0, mini_playback_after));
	return std::make_pair(start_f, std::max(start_f, end_f));
}

std::pair<int, int>
PlaybackController::compute_selected_drawings_range(const std::vector<int>& selected_frames)
{
	if (selected_frames.empty())
		return std::make_pair(0, 0);
	int lo = selected_frames[0], hi = selected_frames[0];
	for (size_t i = 1; i < selected_frames.size(); ++i) {
		lo = std::min(lo, selected_frames[i]);
		hi = std::max(hi, selected_frames[i]);
	}
	return std::make_pair(lo, hi);
}

int
PlaybackController::jog_step(int current_frame, int delta, int min_frame, int max_frame)
{
	return std::max(min_frame, std::min(max_frame, current_frame + delta));
}

void
PlaybackController::set_shuttle(double speed)
{
	shuttle_speed = std::max(-8.0, std::min(8.0, speed));
	if (std::fabs(shuttle_speed) > 1e-3)
		preview_cancelled = false;
}

int
PlaybackController::flip_drawing(int current_frame, const std::vector<int>& drawing_frames, int direction)
{
	if (drawing_frames.empty())
		return current_frame + (direction >= 0 ? 1 : -1);
	std::vector<int> sorted = drawing_frames;
	std::sort(sorted.begin(), sorted.end());
	sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());
	if (direction >= 0) {
		for (size_t i = 0; i < sorted.size(); ++i)
			if (sorted[i] > current_frame)
				return sorted[i];
		return sorted.front(); // wrap around for rapid animation flipping
	} else {
		for (size_t i = sorted.size(); i > 0; --i)
			if (sorted[i - 1] < current_frame)
				return sorted[i - 1];
		return sorted.back();
	}
}

Layer::Handle
PlaybackController::step_layer(
	const Canvas::Handle& canvas,
	const Layer::Handle& current_layer,
	int direction)
{
	if (!canvas || canvas->empty())
		return Layer::Handle();
	std::vector<Layer::Handle> layers(canvas->begin(), canvas->end());
	if (!current_layer)
		return direction >= 0 ? layers.front() : layers.back();
	for (size_t i = 0; i < layers.size(); ++i) {
		if (layers[i] == current_layer) {
			const int next = static_cast<int>(i) + (direction >= 0 ? 1 : -1);
			if (next < 0) return layers.front();
			if (next >= static_cast<int>(layers.size())) return layers.back();
			return layers[static_cast<size_t>(next)];
		}
	}
	return layers.front();
}

/* === ReferenceManager ==================================================== */

String
ReferenceManager::alloc_id()
{
	char buf[32];
	std::snprintf(buf, sizeof(buf), "ref_%d", next_id_++);
	return String(buf);
}

String
ReferenceManager::import_reference(
	CanvasInterface& ci,
	const String& filepath,
	const String& name,
	bool is_default,
	float opacity)
{
	Canvas::Handle canvas = ci.get_canvas();
	if (!canvas || !ci.get_instance())
		return String();
	Action::PassiveGrouper group(ci.get_instance().get(), _("Import Reference"));
	Layer::Handle ref_layer = ci.layer_create("import", canvas);
	if (!ref_layer)
		ref_layer = ci.layer_create("group", canvas);
	if (!ref_layer)
		return String();

	const String label = name.empty() ? (filepath.empty() ? String("Reference") : filepath) : name;
	ref_layer->set_description("[REF] " + label);
	if (!filepath.empty())
		ref_layer->set_param("filename", ValueBase(filepath));
	ref_layer->set_param("amount", ValueBase(Real(std::max(0.05f, std::min(1.0f, opacity)))));
	ref_layer->set_exclude_from_rendering(true);

	if (!ci.layer_add_action(ref_layer))
		return String();

	ReferenceItem item;
	item.id = alloc_id();
	item.name = label;
	item.filepath = filepath;
	item.loaded = true;
	item.is_default = is_default;
	item.visible = true;
	item.is_rotoscope = false;
	item.opacity = opacity;
	item.layer = ref_layer;
	items_.push_back(item);
	return item.id;
}

String
ReferenceManager::use_current_drawing_as_reference(
	CanvasInterface& ci,
	const Layer::Handle& drawing,
	float opacity)
{
	Canvas::Handle canvas = ci.get_canvas();
	if (!canvas || !drawing || !ci.get_instance())
		return String();
	Action::PassiveGrouper group(ci.get_instance().get(), _("Use Current Drawing as Reference"));
	Layer::Handle dup = drawing->clone(canvas, GUID());
	if (!dup)
		return String();
	dup->set_canvas(canvas);
	const String label = drawing->get_description().empty() ? String("Current Drawing Ref") : (drawing->get_description() + " (Ref)");
	dup->set_description("[REF] " + label);
	dup->set_param("amount", ValueBase(Real(std::max(0.05f, std::min(1.0f, opacity)))));
	dup->set_exclude_from_rendering(true);
	if (!ci.layer_add_action(dup))
		return String();

	ReferenceItem item;
	item.id = alloc_id();
	item.name = label;
	item.loaded = true;
	item.is_default = false;
	item.visible = true;
	item.is_rotoscope = false;
	item.opacity = opacity;
	item.layer = dup;
	items_.push_back(item);
	return item.id;
}

String
ReferenceManager::setup_rotoscoping_layer(
	CanvasInterface& ci,
	const String& filepath,
	float opacity)
{
	Canvas::Handle canvas = ci.get_canvas();
	if (!canvas || !ci.get_instance())
		return String();
	Action::PassiveGrouper group(ci.get_instance().get(), _("Setup Rotoscoping Layer"));
	Layer::Handle roto = ci.layer_create("import", canvas);
	if (!roto)
		roto = ci.layer_create("group", canvas);
	if (!roto)
		return String();
	roto->set_description("[ROTO] " + (filepath.empty() ? String("Rotoscope") : filepath));
	if (!filepath.empty())
		roto->set_param("filename", ValueBase(filepath));
	roto->set_param("amount", ValueBase(Real(std::max(0.05f, std::min(1.0f, opacity)))));
	roto->set_exclude_from_rendering(true);
	if (!ci.layer_add_action(roto))
		return String();
	// Move rotoscoping layer to the bottom of the canvas stack so animators draw cleanly above it
	if (canvas->size() > 1)
		ci.layer_move_action(roto, static_cast<int>(canvas->size()) - 1);

	ReferenceItem item;
	item.id = alloc_id();
	item.name = filepath.empty() ? String("Rotoscope") : filepath;
	item.filepath = filepath;
	item.loaded = true;
	item.is_default = false;
	item.visible = true;
	item.is_rotoscope = true;
	item.opacity = opacity;
	item.layer = roto;
	items_.push_back(item);
	return item.id;
}

int
ReferenceManager::load_default_references()
{
	int count = 0;
	for (size_t i = 0; i < items_.size(); ++i) {
		if (items_[i].is_default) {
			items_[i].loaded = true;
			items_[i].visible = true;
			if (items_[i].layer)
				items_[i].layer->set_active(true);
			++count;
		}
	}
	return count;
}

bool
ReferenceManager::unload_reference(const String& id)
{
	for (size_t i = 0; i < items_.size(); ++i) {
		if (items_[i].id == id) {
			items_[i].loaded = false;
			items_[i].visible = false;
			if (items_[i].layer)
				items_[i].layer->set_active(false);
			return true;
		}
	}
	return false;
}

bool
ReferenceManager::reload_reference(const String& id)
{
	for (size_t i = 0; i < items_.size(); ++i) {
		if (items_[i].id == id) {
			items_[i].loaded = true;
			items_[i].visible = true;
			if (items_[i].layer)
				items_[i].layer->set_active(true);
			return true;
		}
	}
	return false;
}

bool
ReferenceManager::delete_reference(CanvasInterface& ci, const String& id)
{
	for (size_t i = 0; i < items_.size(); ++i) {
		if (items_[i].id == id) {
			if (items_[i].layer && items_[i].layer->get_canvas())
				remove_layer_via_action(ci, items_[i].layer);
			items_.erase(items_.begin() + static_cast<ptrdiff_t>(i));
			return true;
		}
	}
	return false;
}

/* === Viewport ARGB32 Filters ============================================= */

void
synfigapp::apply_matte_view_argb32(
	uint32_t* dst,
	const uint32_t* src,
	int width,
	int height,
	int dst_stride_px,
	int src_stride_px)
{
	if (!dst || !src || width <= 0 || height <= 0)
		return;
	for (int y = 0; y < height; ++y) {
		const uint32_t* srow = src + y * src_stride_px;
		uint32_t* drow = dst + y * dst_stride_px;
		for (int x = 0; x < width; ++x) {
			const uint32_t a = (srow[x] >> 24) & 0xFFu;
			// Matte View: opaque white-on-black alpha silhouette
			drow[x] = (0xFFu << 24) | (a << 16) | (a << 8) | a;
		}
	}
}

void
synfigapp::apply_strokes_view_argb32(
	uint32_t* dst,
	const uint32_t* src,
	int width,
	int height,
	int dst_stride_px,
	int src_stride_px,
	bool colour_wash)
{
	if (!dst || !src || width <= 0 || height <= 0)
		return;
	for (int y = 0; y < height; ++y) {
		const int ym = std::max(0, y - 1);
		const int yp = std::min(height - 1, y + 1);
		const uint32_t* srow = src + y * src_stride_px;
		const uint32_t* srow_m = src + ym * src_stride_px;
		const uint32_t* srow_p = src + yp * src_stride_px;
		uint32_t* drow = dst + y * dst_stride_px;
		for (int x = 0; x < width; ++x) {
			const int xm = std::max(0, x - 1);
			const int xp = std::min(width - 1, x + 1);
			const uint32_t c = srow[x];
			const int a = static_cast<int>((c >> 24) & 0xFFu);
			const int r = static_cast<int>((c >> 16) & 0xFFu);
			const int g = static_cast<int>((c >> 8) & 0xFFu);
			const int b = static_cast<int>(c & 0xFFu);

			auto diff = [&](uint32_t nb) -> int {
				const int na = static_cast<int>((nb >> 24) & 0xFFu);
				const int nr = static_cast<int>((nb >> 16) & 0xFFu);
				const int ng = static_cast<int>((nb >> 8) & 0xFFu);
				const int nb_c = static_cast<int>(nb & 0xFFu);
				return std::abs(a - na) + std::abs(r - nr) + std::abs(g - ng) + std::abs(b - nb_c);
			};

			const int edge = std::max(
				std::max(diff(srow[xm]), diff(srow[xp])),
				std::max(diff(srow_m[x]), diff(srow_p[x])));

			if (edge > 48) {
				// Crisp Harmony cyan-blue stroke contour highlight
				drow[x] = 0xFF0099FFu;
			} else if (colour_wash && a > 0) {
				// Colour Wash: soft 35% washed-out fill behind strokes
				const uint32_t wa = static_cast<uint32_t>(a * 35 / 100);
				const uint32_t wr = static_cast<uint32_t>(r * 35 / 100);
				const uint32_t wg = static_cast<uint32_t>(g * 35 / 100);
				const uint32_t wb = static_cast<uint32_t>(b * 35 / 100);
				drow[x] = (wa << 24) | (wr << 16) | (wg << 8) | wb;
			} else {
				drow[x] = 0u;
			}
		}
	}
}

/* === ViewControls Singleton ============================================== */

ViewControls&
ViewControls::instance()
{
	static ViewControls inst;
	return inst;
}

void
ViewControls::set_render_mode(ViewportRenderMode mode)
{
	if (render_mode_ == mode)
		return;
	render_mode_ = mode;
	signal_changed_();
}

void
ViewControls::set_auto_render(bool enabled)
{
	if (auto_render_ == enabled)
		return;
	auto_render_ = enabled;
	signal_changed_();
}

void
ViewControls::request_render_current_frame()
{
	render_current_requested_ = true;
	signal_changed_();
}

bool
ViewControls::consume_render_current_frame_request()
{
	if (!render_current_requested_)
		return false;
	render_current_requested_ = false;
	return true;
}

void
ViewControls::reset_defaults()
{
	transform_ = ViewTransformState();
	grid_ = GridOverlayConfig();
	render_mode_ = RENDER_NORMAL;
	auto_render_ = true;
	render_current_requested_ = false;
	advanced_onion_ = AdvancedOnionState();
	shift_trace_ = ShiftTraceProperties();
	playback_ = PlaybackController();
	references_.clear_registry();
	signal_changed_();
}
