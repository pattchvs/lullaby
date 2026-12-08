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
	Real cos_a;
	Real sin_a;
	float alpha;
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

	mutable std::shared_ptr<LullabyBrushTipMask> cached_tip_;
	mutable int cached_tip_preset_;
	mutable Real cached_tip_hardness_;
	mutable Real cached_tip_grain_;
	mutable int cached_tip_seed_;
	mutable String cached_tip_filename_;

	std::shared_ptr<LullabyBrushTipMask> get_or_build_tip_mask() const;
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
	virtual rendering::Task::Handle build_composite_task_vfunc(ContextParams context_params) const override;
};

} // namespace synfig

#endif
