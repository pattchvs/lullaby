/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_textured_outline/layer_lullaby_textured_outline.h
**	\brief Deterministic textured vector outline layer (lullaby_textured_outline).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_LAYER_LULLABY_TEXTURED_OUTLINE_H
#define __SYNFIG_LAYER_LULLABY_TEXTURED_OUTLINE_H

#include <memory>
#include <vector>

#include <synfig/angle.h>
#include <synfig/blinepoint.h>
#include <synfig/color.h>
#include <synfig/layers/layer_composite.h>
#include <synfig/real.h>
#include <synfig/string.h>
#include <synfig/value.h>
#include <synfig/vector.h>

namespace synfig {

struct LullabyBrushStamp
{
	Point pos;
	Real radius;
	Real roundness;
	Real cos_a;
	Real sin_a;
	float alpha;
	Real arc_s;
};

struct LullabyBrushTipMask
{
	int size;
	std::vector<float> alpha; // size * size in [0, 1]
};

class Layer_LullabyTexturedOutline : public Layer_Composite
{
	SYNFIG_LAYER_MODULE_EXT

public:
	enum BrushPreset {
		BRUSH_PENCIL = 0,
		BRUSH_CHALK = 1,
		BRUSH_DRY_BRUSH = 2,
		BRUSH_CHARCOAL = 3,
		BRUSH_SOFT_ROUND = 4,
		BRUSH_CUSTOM_TIP = 5
	};

	enum AngleFunction {
		ANGLE_CONSTANT = 0,
		ANGLE_HEADING = 1,
		ANGLE_AZIMUTH = 2,
		ANGLE_TWIST = 3
	};

	enum TextureOffsetType {
		TEX_OFFSET_FIXED = 0,
		TEX_OFFSET_PER_FRAME = 1,
		TEX_OFFSET_RANDOM_SEED = 2,
		TEX_OFFSET_SCROLL = 3
	};

private:
	ValueBase param_color;
	ValueBase param_origin;
	ValueBase param_bline;
	ValueBase param_width;
	ValueBase param_brush_preset;
	ValueBase param_tip_filename;
	ValueBase param_spacing;
	ValueBase param_scatter;
	ValueBase param_size_jitter;
	ValueBase param_angle_jitter;
	ValueBase param_opacity_jitter;
	ValueBase param_grain;
	ValueBase param_hardness;
	ValueBase param_follow_tangent;
	ValueBase param_seed;

	// T8.6 Harmony parity brush/pencil parameters
	ValueBase param_roundness;
	ValueBase param_angle;
	ValueBase param_angle_function;
	ValueBase param_pen_tilt_sensitivity;
	ValueBase param_pen_tilt_x;
	ValueBase param_pen_tilt_y;
	ValueBase param_pen_rotation;
	ValueBase param_paper_texture_filename;
	ValueBase param_paper_scale;
	ValueBase param_paper_additive;
	ValueBase param_paper_aligned;
	ValueBase param_antialiasing;
	ValueBase param_flow;
	ValueBase param_min_opacity;
	ValueBase param_max_opacity;
	ValueBase param_min_size;
	ValueBase param_max_size;
	ValueBase param_spacing_jitter;
	ValueBase param_count_per_stamp;
	ValueBase param_count_jitter;
	ValueBase param_offset_x;
	ValueBase param_offset_y;
	ValueBase param_dual_tip_enabled;
	ValueBase param_dual_tip_filename;
	ValueBase param_dual_tip_scale;
	ValueBase param_animate_texture;
	ValueBase param_texture_offset_type;
	ValueBase param_texture_pixel_density;

	mutable Time current_time_;

	mutable std::shared_ptr<LullabyBrushTipMask> cached_tip_;
	mutable int cached_tip_preset_;
	mutable Real cached_tip_hardness_;
	mutable Real cached_tip_grain_;
	mutable int cached_tip_seed_;
	mutable String cached_tip_filename_;

	mutable std::shared_ptr<LullabyBrushTipMask> cached_dual_tip_;
	mutable String cached_dual_tip_filename_;

	mutable std::shared_ptr<LullabyBrushTipMask> cached_paper_;
	mutable String cached_paper_filename_;
	mutable int cached_paper_seed_;

	std::shared_ptr<LullabyBrushTipMask> load_mask_from_file(const String& filename) const;
	std::shared_ptr<LullabyBrushTipMask> get_or_build_tip_mask() const;
	std::shared_ptr<LullabyBrushTipMask> get_or_build_dual_tip_mask() const;
	std::shared_ptr<LullabyBrushTipMask> get_or_build_paper_mask() const;
	void build_stamps(std::vector<LullabyBrushStamp>& out_stamps, Rect& out_bounds) const;

public:
	Layer_LullabyTexturedOutline();
	virtual ~Layer_LullabyTexturedOutline();

	virtual String get_local_name() const override;

	virtual bool set_param(const String& param, const ValueBase& value) override;
	virtual ValueBase get_param(const String& param) const override;
	virtual Vocab get_param_vocab() const override;

	virtual Rect get_bounding_rect() const override;
	virtual Rect get_full_bounding_rect(Context context) const override;

protected:
	virtual void set_time_vfunc(IndependentContext context, Time time) const override;
	virtual rendering::Task::Handle build_composite_task_vfunc(ContextParams context_params) const override;
};

} // namespace synfig

#endif
