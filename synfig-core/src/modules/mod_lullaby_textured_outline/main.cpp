/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_textured_outline/main.cpp
**	\brief Entry point for Lullaby textured outline module (T3.5).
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
#include <synfig/string.h>

#include "layer_lullaby_textured_outline.h"

#endif

using namespace synfig;

MODULE_DESC_BEGIN(libmod_lullaby_textured_outline)
	MODULE_NAME("Lullaby Textured Outline")
	MODULE_DESCRIPTION("Deterministic Harmony-style textured vector brush outline layer for Cobra")
	MODULE_AUTHOR("Lullaby Contributors")
	MODULE_VERSION("0.1")
	MODULE_COPYRIGHT(SYNFIG_COPYRIGHT)
MODULE_DESC_END

MODULE_INVENTORY_BEGIN(libmod_lullaby_textured_outline)
	BEGIN_LAYERS
		LAYER(Layer_LullabyTexturedOutline)
	END_LAYERS
MODULE_INVENTORY_END
