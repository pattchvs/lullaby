/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_nodes/layer_lullaby_glow.h
**	\brief Glow: a soft copy of what is below, screened over it (the Compositing
**	       screen's "Glow" effect, with Intensity and Softness).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_LAYER_LULLABY_GLOW_H
#define __SYNFIG_LAYER_LULLABY_GLOW_H

#include <synfig/layers/layer_composite_fork.h>

namespace synfig {

class Layer_LullabyGlow : public Layer_CompositeFork
{
	SYNFIG_LAYER_MODULE_EXT

private:
	ValueBase param_softness; //!< blur size, in scene units

public:
	Layer_LullabyGlow();

	virtual bool set_param(const String& param, const ValueBase& value) override;
	virtual ValueBase get_param(const String& param) const override;
	virtual Vocab get_param_vocab() const override;
	virtual Color get_color(Context context, const Point& pos) const override;
	virtual Rect get_full_bounding_rect(Context context) const override;

protected:
	virtual rendering::Task::Handle build_composite_fork_task_vfunc(ContextParams context_params, rendering::Task::Handle sub_task) const override;
};

} // namespace synfig

#endif
