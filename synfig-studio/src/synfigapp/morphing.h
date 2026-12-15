/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/morphing.h
**	\brief T7.7 Vector Drawing Morphing Engine (automatic correspondence across
**	       mismatched vertex counts, hint points, Morphing Layers, velocity
**	       function curve, Insert Morphing Key Drawing, Delete Morphing, and
**	       transparent colour holes / Flatten).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIGAPP_MORPHING_H
#define __SYNFIGAPP_MORPHING_H

#include <utility>
#include <vector>

#include <synfig/blinepoint.h>
#include <synfig/canvas.h>
#include <synfig/color.h>
#include <synfig/layer.h>
#include <synfig/string.h>
#include <synfig/time.h>
#include <synfig/vector.h>

namespace synfigapp {

class CanvasInterface;

enum MorphEasePreset {
	MORPH_EASE_LINEAR = 0,
	MORPH_EASE_IN = 1,
	MORPH_EASE_OUT = 2,
	MORPH_EASE_IN_OUT = 3,
	MORPH_EASE_CUSTOM = 4
};

//! Shared velocity / progress function curve for morphing sequences (cubic Bezier on [0,1]).
struct MorphVelocityCurve {
	MorphEasePreset preset;
	double x1, y1, x2, y2;

	MorphVelocityCurve(MorphEasePreset p = MORPH_EASE_IN_OUT);
	MorphVelocityCurve(double cx1, double cy1, double cx2, double cy2):
		preset(MORPH_EASE_CUSTOM), x1(cx1), y1(cy1), x2(cx2), y2(cy2) {}

	static MorphVelocityCurve from_preset(MorphEasePreset p);

	//! Evaluate morphed progress in [0, 1] for normalized time u in [0, 1].
	double evaluate(double u) const;
};

//! Correspondence hint pinning normalized arc-length parameter source_u -> target_u.
struct MorphHint {
	double source_u; //!< [0, 1) on source contour
	double target_u; //!< [0, 1) on target contour

	MorphHint(double su = 0.0, double tu = 0.0): source_u(su), target_u(tu) {}
};

//! Extracted vector shape (outer contour + optional transparent inner holes).
struct MorphShape {
	std::vector<synfig::BLinePoint> contour;
	std::vector<std::vector<synfig::BLinePoint> > holes;
	bool loop;
	bool is_outline;
	synfig::Color color;
	synfig::Real width;
	synfig::Point origin;

	MorphShape():
		loop(true),
		is_outline(false),
		color(0, 0, 0, 1),
		width(0.08),
		origin(0, 0) {}
};

struct MorphOptions {
	int start_frame;
	int end_frame;
	int sample_count; //!< 0 = automatic based on source & target vertex counts
	MorphVelocityCurve velocity;
	std::vector<MorphHint> hints;
	bool flatten_holes;
	synfig::Layer::Handle target_morph_layer; //!< optional parent MorphLayer group

	MorphOptions():
		start_frame(0),
		end_frame(12),
		sample_count(0),
		velocity(MORPH_EASE_IN_OUT),
		flatten_holes(true) {}
};

struct MorphSequence {
	synfig::String id;
	synfig::String name;
	int start_frame;
	int end_frame;
	int sample_count;
	MorphShape source_shape;
	MorphShape target_shape;
	MorphVelocityCurve velocity;
	std::vector<MorphHint> hints;
	bool flatten_holes;
	synfig::Layer::Handle switch_layer;
	synfig::Layer::Handle morph_layer_group;

	MorphSequence():
		start_frame(0),
		end_frame(12),
		sample_count(24),
		flatten_holes(true) {}
};

class MorphingEngine {
	std::vector<MorphSequence> sequences_;
	int next_id_;

	synfig::String alloc_id();
	int find_index(const synfig::String& id) const;

	bool rebuild_switch_frames(CanvasInterface& ci, MorphSequence& seq);

public:
	MorphingEngine(): next_id_(1) {}

	static MorphingEngine& instance();

	//! Extract vector contour, color, loop and width from a region or outline layer.
	static bool extract_shape(const synfig::Layer::Handle& layer, synfig::Time t, MorphShape& out);

	//! Attach an invisible-colour / transparent cutout hole shape to a MorphShape.
	static void add_hole(MorphShape& shape, const std::vector<synfig::BLinePoint>& hole_loop);

	//! Resample a cubic Bezier BLine contour by arc length to `target_count` points.
	static std::vector<synfig::BLinePoint> resample_contour(
		const std::vector<synfig::BLinePoint>& pts, bool loop, int target_count);

	//! Align two contours (matching winding, cyclic shift or hint segments) to equal vertex counts.
	static void align_contours(
		const std::vector<synfig::BLinePoint>& src_in,
		const std::vector<synfig::BLinePoint>& dst_in,
		bool loop,
		int target_count,
		const std::vector<MorphHint>& hints,
		std::vector<synfig::BLinePoint>& out_src,
		std::vector<synfig::BLinePoint>& out_dst);

	//! Compute interpolated MorphShape at progress p in [0, 1] (including holes and color/alpha).
	static MorphShape interpolate_shape(
		const MorphShape& src,
		const MorphShape& dst,
		double progress,
		int sample_count,
		const std::vector<MorphHint>& hints);

	//! Flatten outer contour + transparent holes into a single unified double-edged loop.
	static std::vector<synfig::BLinePoint> flatten_with_holes(
		const std::vector<synfig::BLinePoint>& outer,
		const std::vector<std::vector<synfig::BLinePoint> >& holes);

	//! Create a dedicated Morphing Layer group inside the canvas (undoable).
	synfig::Layer::Handle create_morph_layer(
		CanvasInterface& ci,
		const synfig::String& name,
		const synfig::Canvas::Handle& parent_canvas = synfig::Canvas::Handle());

	//! List existing MorphLayer groups inside a canvas.
	static std::vector<synfig::Layer::Handle> list_morph_layers(const synfig::Canvas::Handle& canvas);

	//! Create an undoable morphing sequence between two vector layers across [start_frame, end_frame].
	synfig::String create_morphing(
		CanvasInterface& ci,
		const synfig::Layer::Handle& source_layer,
		const synfig::Layer::Handle& target_layer,
		const MorphOptions& opts);

	//! Create an undoable morphing sequence directly from two MorphShapes (e.g. with holes attached).
	synfig::String create_morphing_from_shapes(
		CanvasInterface& ci,
		const MorphShape& source_shape,
		const MorphShape& target_shape,
		const MorphOptions& opts,
		const synfig::String& name = synfig::String());

	//! Update the shared velocity function curve of a sequence (rebuilds intermediate frames undoably).
	bool update_velocity_curve(
		CanvasInterface& ci,
		const synfig::String& sequence_id,
		const MorphVelocityCurve& new_curve);

	//! Insert Morphing Key Drawing at `at_frame`: freezes intermediate pose into an editable layer
	//! and splits the sequence into [start, at_frame] and [at_frame, end].
	//! Returns pair(left_seq_id, right_seq_id) and optionally fills `out_key_layer`.
	std::pair<synfig::String, synfig::String> insert_morphing_key_drawing(
		CanvasInterface& ci,
		const synfig::String& sequence_id,
		int at_frame,
		const MorphShape* custom_mid_shape = nullptr,
		synfig::Layer::Handle* out_key_layer = nullptr);

	//! Delete a morphing sequence and remove its Switch layer from canvas (undoable).
	bool delete_morphing(CanvasInterface& ci, const synfig::String& sequence_id);

	const MorphSequence* find_sequence(const synfig::String& id) const;
	const std::vector<MorphSequence>& sequences() const { return sequences_; }
	void clear_registry() { sequences_.clear(); next_id_ = 1; }
};

} // namespace synfigapp

#endif // __SYNFIGAPP_MORPHING_H
