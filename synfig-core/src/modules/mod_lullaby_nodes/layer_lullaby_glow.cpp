/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_nodes/layer_lullaby_glow.cpp
**	\brief Glow: a soft copy of what is below, screened over it.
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

#include "layer_lullaby_glow.h"

#include <algorithm>

#include <synfig/context.h>
#include <synfig/localization.h>
#include <synfig/paramdesc.h>
#include <synfig/rendering/common/task/taskblur.h>

#endif

using namespace synfig;

SYNFIG_LAYER_INIT(Layer_LullabyGlow);
SYNFIG_LAYER_SET_NAME(Layer_LullabyGlow, "lullaby_glow");
SYNFIG_LAYER_SET_LOCAL_NAME(Layer_LullabyGlow, N_("Glow"));
SYNFIG_LAYER_SET_CATEGORY(Layer_LullabyGlow, N_("Stylize"));
SYNFIG_LAYER_SET_VERSION(Layer_LullabyGlow, "0.1");

// Amount is the intensity; Screen brightens without going past white
Layer_LullabyGlow::Layer_LullabyGlow():
	Layer_CompositeFork(0.6, Color::BLEND_SCREEN),
	param_softness(ValueBase(Real(0.8)))
{
	SET_INTERPOLATION_DEFAULTS();
	SET_STATIC_DEFAULTS();
}

bool
Layer_LullabyGlow::set_param(const String& param, const ValueBase& value)
{
	IMPORT_VALUE_PLUS(param_softness, {
		if (param_softness.get(Real()) < 0) param_softness.set(Real(0));
	});
	return Layer_Composite::set_param(param, value);
}

ValueBase
Layer_LullabyGlow::get_param(const String& param) const
{
	EXPORT_VALUE(param_softness);
	EXPORT_NAME();
	EXPORT_VERSION();
	return Layer_Composite::get_param(param);
}

Layer::Vocab
Layer_LullabyGlow::get_param_vocab() const
{
	Layer::Vocab ret(Layer_Composite::get_param_vocab());
	ret.push_back(ParamDesc("softness")
		.set_local_name(_("Softness"))
		.set_description(_("How far the glow spreads"))
		.set_is_distance());
	return ret;
}

Color
Layer_LullabyGlow::get_color(Context context, const Point& pos) const
{
	// Picking a colour: the glow of a point is close to the point itself
	const Color c = context.get_color(pos);
	return Color::blend(c, c, get_amount(), get_blend_method());
}

Rect
Layer_LullabyGlow::get_full_bounding_rect(Context context) const
{
	if (is_disabled() || Color::is_onto(get_blend_method()))
		return context.get_full_bounding_rect();
	const Real s = 3.0 * param_softness.get(Real());
	return context.get_full_bounding_rect().expand_x(s).expand_y(s);
}

rendering::Task::Handle
Layer_LullabyGlow::build_composite_fork_task_vfunc(ContextParams /* context_params */, rendering::Task::Handle sub_task) const
{
	const Real s = param_softness.get(Real());
	if (!sub_task || s <= 1e-6)
		return sub_task ? sub_task->clone_recursive() : rendering::Task::Handle();
	rendering::TaskBlur::Handle blur(new rendering::TaskBlur());
	blur->blur.size = Vector(s, s);
	blur->blur.type = rendering::Blur::GAUSSIAN;
	blur->sub_task() = sub_task->clone_recursive();
	return blur;
}
