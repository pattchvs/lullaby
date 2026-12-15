/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/drawingguides.cpp
**	\brief T7.5 Drawing Guides engine (Ruler, Square Grid, Symmetry, Alignment,
**	       undoable scene persistence, live stroke constraints, live mirroring).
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

#include "drawingguides.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

static const double kPi = 3.14159265358979323846;

static Vector unit_dir(double angle_deg)
{
	const double rad = angle_deg * kPi / 180.0;
	return Vector(std::cos(rad), std::sin(rad));
}

static Vector reflect_vector_across_axis(const Vector& v, const Vector& axis_unit)
{
	// Reflect vector v across line with unit direction `axis_unit`:
	// v' = 2 * dot(v, axis) * axis - v
	const double proj = v[0] * axis_unit[0] + v[1] * axis_unit[1];
	return Vector(2.0 * proj * axis_unit[0] - v[0], 2.0 * proj * axis_unit[1] - v[1]);
}

static Point reflect_point_across_axis(const Point& p, const Point& origin, const Vector& axis_unit)
{
	const Vector rel = p - origin;
	return origin + reflect_vector_across_axis(rel, axis_unit);
}

static BLinePoint reflect_bline_point_across_axis(const BLinePoint& bp, const Point& origin, const Vector& axis_unit)
{
	BLinePoint out = bp;
	out.set_vertex(reflect_point_across_axis(bp.get_vertex(), origin, axis_unit));
	out.set_tangent1(reflect_vector_across_axis(bp.get_tangent1(), axis_unit));
	out.set_tangent2(reflect_vector_across_axis(bp.get_tangent2(), axis_unit));
	return out;
}

static String sanitize_field(const String& s)
{
	String out = s;
	for (size_t i = 0; i < out.size(); ++i)
		if (out[i] == '|' || out[i] == '\n' || out[i] == '\r')
			out[i] = '_';
	return out;
}

static std::vector<String> split_char(const String& s, char delim)
{
	std::vector<String> parts;
	std::stringstream ss(s);
	String item;
	while (std::getline(ss, item, delim))
		parts.push_back(item);
	return parts;
}

} // anonymous namespace

const char*
DrawingGuides::metadata_key()
{
	return "lullaby_drawing_guides";
}

DrawingGuides&
DrawingGuides::instance()
{
	static DrawingGuides inst;
	return inst;
}

String
DrawingGuides::alloc_id()
{
	char buf[32];
	std::snprintf(buf, sizeof(buf), "guide_%d", next_id_++);
	return String(buf);
}

int
DrawingGuides::find_index(const String& id) const
{
	for (size_t i = 0; i < guides_.size(); ++i)
		if (guides_[i].id == id)
			return static_cast<int>(i);
	return -1;
}

void DrawingGuides::set_enabled(bool v)              { if (enabled_ != v) { enabled_ = v; signal_changed_(); } }
bool DrawingGuides::toggle_enabled()                 { enabled_ = !enabled_; signal_changed_(); return enabled_; }
void DrawingGuides::set_align_with_guide(bool v)     { if (align_with_guide_ != v) { align_with_guide_ = v; signal_changed_(); } }
void DrawingGuides::set_lock_guides(bool v)          { if (lock_guides_ != v) { lock_guides_ = v; signal_changed_(); } }
void DrawingGuides::set_show_reference_lines(bool v) { if (show_reference_lines_ != v) { show_reference_lines_ = v; signal_changed_(); } }
void DrawingGuides::set_full_cursor_display(bool v)  { if (full_cursor_display_ != v) { full_cursor_display_ = v; signal_changed_(); } }

const DrawingGuide*
DrawingGuides::active_guide() const
{
	const int idx = find_index(active_id_);
	if (idx >= 0)
		return &guides_[static_cast<size_t>(idx)];
	return guides_.empty() ? nullptr : &guides_.front();
}

const DrawingGuide*
DrawingGuides::find_guide(const String& id) const
{
	const int idx = find_index(id);
	return idx >= 0 ? &guides_[static_cast<size_t>(idx)] : nullptr;
}

bool
DrawingGuides::set_active_guide(const String& id)
{
	if (find_index(id) < 0)
		return false;
	active_id_ = id;
	signal_changed_();
	return true;
}

String
DrawingGuides::type_label(GuideType t)
{
	switch (t) {
	case GUIDE_RULER:               return "Ruler";
	case GUIDE_SQUARE_GRID:         return "Square Grid";
	case GUIDE_SYMMETRY_VERTICAL:   return "Symmetry (Vertical)";
	case GUIDE_SYMMETRY_HORIZONTAL: return "Symmetry (Horizontal)";
	case GUIDE_SYMMETRY_DUAL:       return "Symmetry (Dual Axis)";
	case GUIDE_ALIGN_HORIZONTAL:    return "Horizontal Alignment";
	case GUIDE_ALIGN_VERTICAL:      return "Vertical Alignment";
	}
	return "Guide";
}

String
DrawingGuides::add_guide(
	GuideType type,
	const String& name,
	const Point& origin,
	double angle_deg,
	double spacing)
{
	DrawingGuide g;
	g.id = alloc_id();
	g.type = type;
	g.name = name.empty() ? (type_label(type) + " " + g.id) : name;
	g.origin = origin;
	g.angle_deg = angle_deg;
	g.spacing = std::max(0.05, spacing);
	g.visible = true;
	g.locked = false;
	guides_.push_back(g);
	active_id_ = g.id;
	signal_changed_();
	return g.id;
}

String
DrawingGuides::add_symmetry_guide(GuideType sym_type, const Point& origin, double angle_deg)
{
	if (sym_type != GUIDE_SYMMETRY_VERTICAL
	 && sym_type != GUIDE_SYMMETRY_HORIZONTAL
	 && sym_type != GUIDE_SYMMETRY_DUAL)
		sym_type = GUIDE_SYMMETRY_VERTICAL;
	return add_guide(sym_type, String(), origin, angle_deg, 0.5);
}

String
DrawingGuides::add_alignment_guide(bool horizontal, double coord)
{
	if (horizontal)
		return add_guide(GUIDE_ALIGN_HORIZONTAL, String(), Point(0.0, coord), 0.0, 0.5);
	return add_guide(GUIDE_ALIGN_VERTICAL, String(), Point(coord, 0.0), 90.0, 0.5);
}

bool
DrawingGuides::rename_guide(const String& id, const String& new_name)
{
	const int idx = find_index(id);
	if (idx < 0 || new_name.empty())
		return false;
	guides_[static_cast<size_t>(idx)].name = new_name;
	signal_changed_();
	return true;
}

bool
DrawingGuides::move_guide(const String& id, const Point& new_origin)
{
	if (lock_guides_) return false;
	const int idx = find_index(id);
	if (idx < 0 || guides_[static_cast<size_t>(idx)].locked)
		return false;
	guides_[static_cast<size_t>(idx)].origin = new_origin;
	signal_changed_();
	return true;
}

bool
DrawingGuides::rotate_guide(const String& id, double new_angle_deg)
{
	if (lock_guides_) return false;
	const int idx = find_index(id);
	if (idx < 0 || guides_[static_cast<size_t>(idx)].locked)
		return false;
	guides_[static_cast<size_t>(idx)].angle_deg = new_angle_deg;
	signal_changed_();
	return true;
}

bool
DrawingGuides::set_guide_spacing(const String& id, double new_spacing)
{
	if (lock_guides_) return false;
	const int idx = find_index(id);
	if (idx < 0 || guides_[static_cast<size_t>(idx)].locked)
		return false;
	guides_[static_cast<size_t>(idx)].spacing = std::max(0.05, new_spacing);
	signal_changed_();
	return true;
}

bool
DrawingGuides::set_guide_visible(const String& id, bool visible)
{
	const int idx = find_index(id);
	if (idx < 0) return false;
	guides_[static_cast<size_t>(idx)].visible = visible;
	signal_changed_();
	return true;
}

bool
DrawingGuides::set_guide_locked(const String& id, bool locked)
{
	const int idx = find_index(id);
	if (idx < 0) return false;
	guides_[static_cast<size_t>(idx)].locked = locked;
	signal_changed_();
	return true;
}

bool
DrawingGuides::reorder_guide(size_t from_index, size_t to_index)
{
	if (from_index >= guides_.size() || to_index >= guides_.size() || from_index == to_index)
		return false;
	DrawingGuide item = guides_[from_index];
	guides_.erase(guides_.begin() + static_cast<ptrdiff_t>(from_index));
	guides_.insert(guides_.begin() + static_cast<ptrdiff_t>(to_index), item);
	signal_changed_();
	return true;
}

bool
DrawingGuides::move_guide_up(const String& id)
{
	const int idx = find_index(id);
	if (idx <= 0) return false;
	return reorder_guide(static_cast<size_t>(idx), static_cast<size_t>(idx - 1));
}

bool
DrawingGuides::move_guide_down(const String& id)
{
	const int idx = find_index(id);
	if (idx < 0 || static_cast<size_t>(idx + 1) >= guides_.size()) return false;
	return reorder_guide(static_cast<size_t>(idx), static_cast<size_t>(idx + 1));
}

bool
DrawingGuides::delete_guide(const String& id)
{
	if (lock_guides_) return false;
	const int idx = find_index(id);
	if (idx < 0 || guides_[static_cast<size_t>(idx)].locked)
		return false;
	guides_.erase(guides_.begin() + idx);
	if (active_id_ == id)
		active_id_ = guides_.empty() ? String() : guides_.front().id;
	signal_changed_();
	return true;
}

int
DrawingGuides::clear_alignment_guides()
{
	if (lock_guides_) return 0;
	int removed = 0;
	std::vector<DrawingGuide> kept;
	for (size_t i = 0; i < guides_.size(); ++i) {
		if (guides_[i].is_alignment() && !guides_[i].locked) {
			++removed;
		} else {
			kept.push_back(guides_[i]);
		}
	}
	if (removed > 0) {
		guides_.swap(kept);
		if (find_index(active_id_) < 0)
			active_id_ = guides_.empty() ? String() : guides_.front().id;
		signal_changed_();
	}
	return removed;
}

void
DrawingGuides::clear_all()
{
	guides_.clear();
	active_id_.clear();
	next_id_ = 1;
	enabled_ = true;
	align_with_guide_ = true;
	lock_guides_ = false;
	show_reference_lines_ = true;
	full_cursor_display_ = false;
	signal_changed_();
}

String
DrawingGuides::serialize() const
{
	std::ostringstream oss;
	oss << "OPTS|" << (enabled_ ? 1 : 0)
	    << "|" << (align_with_guide_ ? 1 : 0)
	    << "|" << (lock_guides_ ? 1 : 0)
	    << "|" << (show_reference_lines_ ? 1 : 0)
	    << "|" << (full_cursor_display_ ? 1 : 0)
	    << "|" << sanitize_field(active_id_) << "\n";
	for (size_t i = 0; i < guides_.size(); ++i) {
		const DrawingGuide& g = guides_[i];
		oss << "G|" << sanitize_field(g.id)
		    << "|" << sanitize_field(g.name)
		    << "|" << static_cast<int>(g.type)
		    << "|" << g.origin[0]
		    << "|" << g.origin[1]
		    << "|" << g.angle_deg
		    << "|" << g.spacing
		    << "|" << (g.visible ? 1 : 0)
		    << "|" << (g.locked ? 1 : 0) << "\n";
	}
	return oss.str();
}

bool
DrawingGuides::deserialize(const String& data)
{
	std::vector<DrawingGuide> parsed;
	bool en = true, al = true, lk = false, ref = true, cur = false;
	String act_id;

	std::stringstream ss(data);
	String line;
	bool any = false;
	while (std::getline(ss, line)) {
		if (line.empty()) continue;
		const std::vector<String> f = split_char(line, '|');
		if (f.empty()) continue;
		if (f[0] == "OPTS" && f.size() >= 7) {
			en  = std::atoi(f[1].c_str()) != 0;
			al  = std::atoi(f[2].c_str()) != 0;
			lk  = std::atoi(f[3].c_str()) != 0;
			ref = std::atoi(f[4].c_str()) != 0;
			cur = std::atoi(f[5].c_str()) != 0;
			act_id = f[6];
			any = true;
		} else if (f[0] == "G" && f.size() >= 10) {
			DrawingGuide g;
			g.id        = f[1];
			g.name      = f[2];
			g.type      = static_cast<GuideType>(std::atoi(f[3].c_str()));
			g.origin[0] = std::atof(f[4].c_str());
			g.origin[1] = std::atof(f[5].c_str());
			g.angle_deg = std::atof(f[6].c_str());
			g.spacing   = std::max(0.05, std::atof(f[7].c_str()));
			g.visible   = std::atoi(f[8].c_str()) != 0;
			g.locked    = std::atoi(f[9].c_str()) != 0;
			parsed.push_back(g);
			any = true;
		}
	}
	if (!any && !data.empty())
		return false;

	enabled_ = en;
	align_with_guide_ = al;
	lock_guides_ = lk;
	show_reference_lines_ = ref;
	full_cursor_display_ = cur;
	guides_.swap(parsed);
	active_id_ = act_id;
	if (find_index(active_id_) < 0 && !guides_.empty())
		active_id_ = guides_.front().id;
	signal_changed_();
	return true;
}

void
DrawingGuides::save_to_canvas(CanvasInterface& ci) const
{
	Canvas::Handle canvas = ci.get_canvas();
	if (!canvas)
		return;
	const String data = serialize();
	if (canvas->get_meta_data(metadata_key()) == data)
		return;
	if (ci.get_instance()) {
		Action::Handle act = Action::create("CanvasMetadataSet");
		if (act) {
			act->set_param("canvas", canvas);
			act->set_param("canvas_interface", etl::loose_handle<CanvasInterface>(&ci));
			act->set_param("key", String(metadata_key()));
			act->set_param("value", data);
			if (act->is_ready() && ci.get_instance()->perform_action(act))
				return;
		}
	}
	canvas->set_meta_data(metadata_key(), data);
}

bool
DrawingGuides::load_from_canvas(const Canvas::Handle& canvas)
{
	if (!canvas)
		return false;
	const String raw = canvas->get_meta_data(metadata_key());
	if (raw.empty()) {
		guides_.clear();
		active_id_.clear();
		signal_changed_();
		return true;
	}
	return deserialize(raw);
}

bool
DrawingGuides::constrain_stroke_vec(std::vector<Point>& points) const
{
	if (!enabled_ || !align_with_guide_ || points.size() < 2)
		return false;
	const DrawingGuide* g = active_guide();
	if (!g || !g->visible || g->is_symmetry())
		return false;

	Vector axis(1.0, 0.0);
	Point anchor = points.front();

	if (g->type == GUIDE_RULER) {
		axis = unit_dir(g->angle_deg);
	} else if (g->type == GUIDE_ALIGN_HORIZONTAL) {
		axis = Vector(1.0, 0.0);
		if (std::fabs(anchor[1] - g->origin[1]) < 0.35)
			anchor[1] = g->origin[1];
	} else if (g->type == GUIDE_ALIGN_VERTICAL) {
		axis = Vector(0.0, 1.0);
		if (std::fabs(anchor[0] - g->origin[0]) < 0.35)
			anchor[0] = g->origin[0];
	} else if (g->type == GUIDE_SQUARE_GRID) {
		const Vector a1 = unit_dir(g->angle_deg);
		const Vector a2(-a1[1], a1[0]);
		// Choose the rotated grid axis closest to the stroke's dominant direction
		Vector delta = points.back() - points.front();
		if (delta.mag() < 1e-6 && points.size() >= 2)
			delta = points[1] - points[0];
		const double p1 = std::fabs(delta[0] * a1[0] + delta[1] * a1[1]);
		const double p2 = std::fabs(delta[0] * a2[0] + delta[1] * a2[1]);
		axis = (p1 >= p2) ? a1 : a2;
	} else {
		return false;
	}

	for (size_t i = 0; i < points.size(); ++i) {
		const Vector rel = points[i] - anchor;
		const double t = rel[0] * axis[0] + rel[1] * axis[1];
		points[i] = anchor + axis * t;
	}
	return true;
}

bool
DrawingGuides::constrain_stroke(std::list<Point>& points) const
{
	if (!enabled_ || !align_with_guide_ || points.size() < 2)
		return false;
	std::vector<Point> vec(points.begin(), points.end());
	if (!constrain_stroke_vec(vec))
		return false;
	points.assign(vec.begin(), vec.end());
	return true;
}

bool
DrawingGuides::has_active_symmetry() const
{
	if (!enabled_)
		return false;
	const DrawingGuide* g = active_guide();
	return g && g->visible && g->is_symmetry();
}

std::vector<Point>
DrawingGuides::mirror_point(const Point& p, const DrawingGuide& g)
{
	std::vector<Point> out;
	if (!g.is_symmetry())
		return out;

	// Vertical symmetry axis: angle 90° + g.angle_deg; Horizontal symmetry axis: angle g.angle_deg
	const Vector v_axis = unit_dir(90.0 + g.angle_deg);
	const Vector h_axis = unit_dir(g.angle_deg);

	if (g.type == GUIDE_SYMMETRY_VERTICAL) {
		out.push_back(reflect_point_across_axis(p, g.origin, v_axis));
	} else if (g.type == GUIDE_SYMMETRY_HORIZONTAL) {
		out.push_back(reflect_point_across_axis(p, g.origin, h_axis));
	} else if (g.type == GUIDE_SYMMETRY_DUAL) {
		const Point pv = reflect_point_across_axis(p, g.origin, v_axis);
		const Point ph = reflect_point_across_axis(p, g.origin, h_axis);
		const Point pvh = reflect_point_across_axis(pv, g.origin, h_axis);
		out.push_back(pv);
		out.push_back(ph);
		out.push_back(pvh);
	}
	return out;
}

std::vector<BLinePoint>
DrawingGuides::mirror_bline_point(const BLinePoint& bp, const DrawingGuide& g)
{
	std::vector<BLinePoint> out;
	if (!g.is_symmetry())
		return out;

	const Vector v_axis = unit_dir(90.0 + g.angle_deg);
	const Vector h_axis = unit_dir(g.angle_deg);

	if (g.type == GUIDE_SYMMETRY_VERTICAL) {
		out.push_back(reflect_bline_point_across_axis(bp, g.origin, v_axis));
	} else if (g.type == GUIDE_SYMMETRY_HORIZONTAL) {
		out.push_back(reflect_bline_point_across_axis(bp, g.origin, h_axis));
	} else if (g.type == GUIDE_SYMMETRY_DUAL) {
		const BLinePoint bv = reflect_bline_point_across_axis(bp, g.origin, v_axis);
		const BLinePoint bh = reflect_bline_point_across_axis(bp, g.origin, h_axis);
		const BLinePoint bvh = reflect_bline_point_across_axis(bv, g.origin, h_axis);
		out.push_back(bv);
		out.push_back(bh);
		out.push_back(bvh);
	}
	return out;
}

std::vector<std::list<BLinePoint> >
DrawingGuides::mirror_bline(const std::list<BLinePoint>& bline) const
{
	std::vector<std::list<BLinePoint> > result;
	if (!has_active_symmetry() || bline.empty())
		return result;
	const DrawingGuide* g = active_guide();
	const size_t copies = (g->type == GUIDE_SYMMETRY_DUAL) ? 3u : 1u;
	result.resize(copies);
	for (std::list<BLinePoint>::const_iterator it = bline.begin(); it != bline.end(); ++it) {
		const std::vector<BLinePoint> m = mirror_bline_point(*it, *g);
		for (size_t c = 0; c < copies && c < m.size(); ++c)
			result[c].push_back(m[c]);
	}
	return result;
}

int
DrawingGuides::mirror_point_edit(
	std::vector<BLinePoint>& bline,
	size_t edited_index,
	const BLinePoint& new_bp,
	double match_tolerance) const
{
	if (!has_active_symmetry() || edited_index >= bline.size())
		return -1;
	const DrawingGuide* g = active_guide();
	const BLinePoint old_bp = bline[edited_index];
	bline[edited_index] = new_bp;

	const std::vector<Point> old_mirrors = mirror_point(old_bp.get_vertex(), *g);
	const std::vector<BLinePoint> new_mirrors = mirror_bline_point(new_bp, *g);
	if (old_mirrors.empty() || new_mirrors.empty())
		return -1;

	int best_idx = -1;
	double best_d = match_tolerance;
	size_t best_m = 0;
	for (size_t m = 0; m < old_mirrors.size() && m < new_mirrors.size(); ++m) {
		for (size_t i = 0; i < bline.size(); ++i) {
			if (i == edited_index) continue;
			const double d = (bline[i].get_vertex() - old_mirrors[m]).mag();
			if (d <= best_d) {
				best_d = d;
				best_idx = static_cast<int>(i);
				best_m = m;
			}
		}
	}
	if (best_idx >= 0)
		bline[static_cast<size_t>(best_idx)] = new_mirrors[best_m];
	return best_idx;
}
