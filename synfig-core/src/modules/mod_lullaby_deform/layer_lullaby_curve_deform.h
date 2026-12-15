/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_deform/layer_lullaby_curve_deform.h
**	\brief Harmony-style Curve Deformer layer (lullaby_curve_deform) for Cobra.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_LAYER_LULLABY_CURVE_DEFORM_H
#define __SYNFIG_LAYER_LULLABY_CURVE_DEFORM_H

#include <vector>

#include <synfig/blinepoint.h>
#include <synfig/layers/layer_meshtransform.h>

namespace synfig {

class Layer_LullabyCurveDeform : public Layer_MeshTransform
{
	SYNFIG_LAYER_MODULE_EXT

private:
	ValueBase param_rest_bline;
	ValueBase param_deform_bline;
	ValueBase param_origin;
	ValueBase param_width;
	ValueBase param_subdivisions;
	ValueBase param_cross_subdivisions;
	ValueBase param_stretch;
	// T6.8 complete deformer properties
	ValueBase param_deform_mode;
	ValueBase param_influence_mode;
	ValueBase param_influence_longitudinal;
	ValueBase param_influence_fade;
	ValueBase param_quality;
	ValueBase param_glue_mode;
	ValueBase param_glue_tension;
	ValueBase param_bias;

	struct ArcSample {
		Real s;
		Point pos;
		Vector tangent;
	};

	static void sample_bline_arclength(
		const std::vector<BLinePoint>& bline,
		const Vector& origin,
		std::vector<ArcSample>& out_samples,
		Real& out_total_length );

	static void eval_at_arclength(
		const std::vector<ArcSample>& samples,
		Real total_length,
		Real target_s,
		Point& out_pos,
		Vector& out_normal );

	void rebuild_mesh();

public:
	Layer_LullabyCurveDeform();
	~Layer_LullabyCurveDeform();

	bool set_param(const String& param, const ValueBase& value) override;
	ValueBase get_param(const String& param) const override;
	Vocab get_param_vocab() const override;

protected:
	rendering::Task::Handle build_composite_fork_task_vfunc(
		ContextParams context_params,
		rendering::Task::Handle sub_task ) const override;
};

} // namespace synfig

#endif // __SYNFIG_LAYER_LULLABY_CURVE_DEFORM_H
