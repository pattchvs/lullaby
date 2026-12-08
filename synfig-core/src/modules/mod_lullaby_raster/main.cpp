/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_raster/main.cpp
**	\brief Module entry point for lullaby_raster_anim (T3.1).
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

#include "layer_lullaby_raster_anim.h"

#endif

MODULE_DESC_BEGIN(mod_lullaby_raster)
	MODULE_NAME("Lullaby Raster Animation")
	MODULE_DESCRIPTION("Frame-by-frame raster animation layer (lullaby_raster_anim) stored in .sfg containers")
	MODULE_AUTHOR("Lullaby Contributors")
	MODULE_VERSION("1.0")
	MODULE_COPYRIGHT("Copyright (c) 2026 Lullaby Contributors")
MODULE_DESC_END

MODULE_INVENTORY_BEGIN(mod_lullaby_raster)
	BEGIN_LAYERS
		LAYER(synfig::Layer_LullabyRasterAnim)
	END_LAYERS
MODULE_INVENTORY_END
