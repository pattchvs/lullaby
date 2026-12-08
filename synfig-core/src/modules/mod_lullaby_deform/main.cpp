/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_deform/main.cpp
**	\brief Module entry point for lullaby_curve_deform (T3.3).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#define SYNFIG_MODULE

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include <synfig/localization.h>
#include <synfig/general.h>
#include <synfig/module.h>

#include "layer_lullaby_curve_deform.h"

#endif

MODULE_DESC_BEGIN(mod_lullaby_deform)
	MODULE_NAME("Lullaby Curve Deformer")
	MODULE_DESCRIPTION("Harmony-style Cobra curve deformer layer (lullaby_curve_deform) for vector and bitmap artwork")
	MODULE_AUTHOR("Lullaby Contributors")
	MODULE_VERSION("1.0")
	MODULE_COPYRIGHT("Copyright (c) 2026 Lullaby Contributors")
MODULE_DESC_END

MODULE_INVENTORY_BEGIN(mod_lullaby_deform)
	BEGIN_LAYERS
		LAYER(synfig::Layer_LullabyCurveDeform)
	END_LAYERS
MODULE_INVENTORY_END
