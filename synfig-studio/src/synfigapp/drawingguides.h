/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/drawingguides.h
**	\brief T7.5 Drawing Guides (Ruler, Rotatable Square Grid, Vertical /
**	       Horizontal / Dual-Axis Symmetry, Alignment Guides, Align-with-Guide,
**	       Lock, Reference Lines, Full Cursor Display, and undoable scene save).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIGAPP_DRAWINGGUIDES_H
#define __SYNFIGAPP_DRAWINGGUIDES_H

#include <list>
#include <vector>

#include <sigc++/sigc++.h>

#include <synfig/blinepoint.h>
#include <synfig/canvas.h>
#include <synfig/string.h>
#include <synfig/vector.h>

namespace synfigapp {

class CanvasInterface;

enum GuideType {
	GUIDE_RULER = 0,
	GUIDE_SQUARE_GRID = 1,
	GUIDE_SYMMETRY_VERTICAL = 2,
	GUIDE_SYMMETRY_HORIZONTAL = 3,
	GUIDE_SYMMETRY_DUAL = 4,
	GUIDE_ALIGN_HORIZONTAL = 5,
	GUIDE_ALIGN_VERTICAL = 6
};

struct DrawingGuide {
	synfig::String id;
	synfig::String name;
	GuideType type;
	synfig::Point origin;
	double angle_deg;   //!< Rotation angle in degrees (0 = horizontal axis, 90 = vertical)
	double spacing;     //!< Grid spacing in world units (for GUIDE_SQUARE_GRID)
	bool visible;
	bool locked;

	DrawingGuide():
		type(GUIDE_RULER),
		origin(0.0, 0.0),
		angle_deg(0.0),
		spacing(0.5),
		visible(true),
		locked(false) {}

	bool is_symmetry() const {
		return type == GUIDE_SYMMETRY_VERTICAL
			|| type == GUIDE_SYMMETRY_HORIZONTAL
			|| type == GUIDE_SYMMETRY_DUAL;
	}

	bool is_alignment() const {
		return type == GUIDE_ALIGN_HORIZONTAL || type == GUIDE_ALIGN_VERTICAL;
	}
};

class DrawingGuides {
	bool enabled_;
	bool align_with_guide_;
	bool lock_guides_;
	bool show_reference_lines_;
	bool full_cursor_display_;
	synfig::Point last_cursor_world_;
	bool has_cursor_;

	std::vector<DrawingGuide> guides_;
	synfig::String active_id_;
	int next_id_;
	sigc::signal<void> signal_changed_;

	DrawingGuides():
		enabled_(true),
		align_with_guide_(true),
		lock_guides_(false),
		show_reference_lines_(true),
		full_cursor_display_(false),
		last_cursor_world_(0.0, 0.0),
		has_cursor_(false),
		next_id_(1) {}

	synfig::String alloc_id();
	int find_index(const synfig::String& id) const;

public:
	static const char* metadata_key();
	static DrawingGuides& instance();

	// Global Guides View toggles
	bool enabled() const { return enabled_; }
	void set_enabled(bool v);
	bool toggle_enabled();

	bool align_with_guide() const { return align_with_guide_; }
	void set_align_with_guide(bool v);

	bool lock_guides() const { return lock_guides_; }
	void set_lock_guides(bool v);

	bool show_reference_lines() const { return show_reference_lines_; }
	void set_show_reference_lines(bool v);

	bool full_cursor_display() const { return full_cursor_display_; }
	void set_full_cursor_display(bool v);

	void set_cursor_world(const synfig::Point& p) { last_cursor_world_ = p; has_cursor_ = true; }
	bool has_cursor() const { return has_cursor_; }
	synfig::Point cursor_world() const { return last_cursor_world_; }

	// Guide list management
	const std::vector<DrawingGuide>& guides() const { return guides_; }
	const DrawingGuide* active_guide() const;
	const DrawingGuide* find_guide(const synfig::String& id) const;
	bool set_active_guide(const synfig::String& id);

	synfig::String add_guide(
		GuideType type,
		const synfig::String& name = synfig::String(),
		const synfig::Point& origin = synfig::Point(0.0, 0.0),
		double angle_deg = 0.0,
		double spacing = 0.5);

	synfig::String add_symmetry_guide(
		GuideType sym_type,
		const synfig::Point& origin = synfig::Point(0.0, 0.0),
		double angle_deg = 0.0);

	synfig::String add_alignment_guide(bool horizontal, double coord = 0.0);

	bool rename_guide(const synfig::String& id, const synfig::String& new_name);
	bool move_guide(const synfig::String& id, const synfig::Point& new_origin);
	bool rotate_guide(const synfig::String& id, double new_angle_deg);
	bool set_guide_spacing(const synfig::String& id, double new_spacing);
	bool set_guide_visible(const synfig::String& id, bool visible);
	bool set_guide_locked(const synfig::String& id, bool locked);

	bool reorder_guide(size_t from_index, size_t to_index);
	bool move_guide_up(const synfig::String& id);
	bool move_guide_down(const synfig::String& id);
	bool delete_guide(const synfig::String& id);
	int clear_alignment_guides();
	void clear_all();

	// Undoable scene metadata persistence
	synfig::String serialize() const;
	bool deserialize(const synfig::String& data);
	void save_to_canvas(CanvasInterface& ci) const;
	bool load_from_canvas(const synfig::Canvas::Handle& canvas);

	// Live drawing constraints (Align with Guide: Ruler, Square Grid, Alignment)
	bool constrain_stroke(std::list<synfig::Point>& points) const;
	bool constrain_stroke_vec(std::vector<synfig::Point>& points) const;

	// Live symmetry mirroring (Vertical, Horizontal, Dual Axis)
	bool has_active_symmetry() const;
	static std::vector<synfig::Point> mirror_point(const synfig::Point& p, const DrawingGuide& g);
	static std::vector<synfig::BLinePoint> mirror_bline_point(const synfig::BLinePoint& bp, const DrawingGuide& g);
	std::vector<std::list<synfig::BLinePoint> > mirror_bline(const std::list<synfig::BLinePoint>& bline) const;

	//! Mirror an edited spline vertex/tangents onto its symmetric partner point in `bline`.
	//! Returns the partner index (>= 0) updated, or -1 if no symmetric partner was matched.
	int mirror_point_edit(
		std::vector<synfig::BLinePoint>& bline,
		size_t edited_index,
		const synfig::BLinePoint& new_bp,
		double match_tolerance = 0.5) const;

	static synfig::String type_label(GuideType t);

	sigc::signal<void>& signal_changed() { return signal_changed_; }
	void notify_changed() { signal_changed_(); }
};

} // namespace synfigapp

#endif // __SYNFIGAPP_DRAWINGGUIDES_H
