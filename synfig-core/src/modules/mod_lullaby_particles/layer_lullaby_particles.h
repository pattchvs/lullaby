/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_particles/layer_lullaby_particles.h
**	\brief Deterministic closed-form particle emitter layer (lullaby_particles).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_LAYER_LULLABY_PARTICLES_H
#define __SYNFIG_LAYER_LULLABY_PARTICLES_H

#include <vector>

#include <synfig/angle.h>
#include <synfig/color.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/real.h>
#include <synfig/time.h>
#include <synfig/value.h>
#include <synfig/vector.h>

namespace synfig {

struct LullabyParticleInstance
{
	Point pos;
	Real scale;
	Real cos_a;
	Real sin_a;
	float alpha;
};

class Layer_LullabyParticles : public Layer_PasteCanvas
{
	SYNFIG_LAYER_MODULE_EXT

private:
	ValueBase param_rate;
	ValueBase param_lifetime;
	ValueBase param_lifetime_variation;
	ValueBase param_seed;
	ValueBase param_emitter_origin;
	ValueBase param_emitter_size;
	ValueBase param_velocity;
	ValueBase param_velocity_spread;
	ValueBase param_gravity;
	ValueBase param_wind;
	ValueBase param_scale;
	ValueBase param_scale_variation;
	ValueBase param_rotation_speed;
	ValueBase param_rotation_variation;
	ValueBase param_orient_to_velocity;
	ValueBase param_fade_in;
	ValueBase param_fade_out;
	ValueBase param_prewarm;
	ValueBase param_max_particles;
	ValueBase param_default_color;
	ValueBase param_default_radius;

	mutable Time cur_time;

	void evaluate_particles(Time t, std::vector<LullabyParticleInstance>& out) const;

public:
	Layer_LullabyParticles();
	virtual ~Layer_LullabyParticles();

	virtual String get_local_name() const override;

	virtual bool set_param(const String& param, const ValueBase& value) override;
	virtual ValueBase get_param(const String& param) const override;
	virtual Vocab get_param_vocab() const override;

	virtual Rect get_full_bounding_rect(Context context) const override;

protected:
	virtual void set_time_vfunc(IndependentContext context, Time time) const override;
	virtual rendering::Task::Handle build_rendering_task_vfunc(Context context) const override;
};

} // namespace synfig

#endif
