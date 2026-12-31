/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_nodes/main.cpp
**	\brief Entry point for Lullaby Nodes module (libmod_lullaby_nodes).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**
**	This file is part of Lullaby (a fork of Synfig).
**
**	Lullaby is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 2 of the License, or
**	(at your option) any later version.
**
**	Lullaby is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with Lullaby.  If not, see <https://www.gnu.org/licenses/>.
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
#include <synfig/layer.h>
#include <synfig/module.h>
#include <synfig/string.h>

#include "layer_lullaby_camera.h"
#include "layer_lullaby_glow.h"
#include "layer_lullaby_node_graph.h"
#include "layer_lullaby_node_params.h"

#endif

using namespace synfig;

MODULE_DESC_BEGIN(libmod_lullaby_nodes)
	MODULE_NAME("Lullaby Nodes")
	MODULE_DESCRIPTION("Harmony-style compositing and transform node graph layer for Lullaby")
	MODULE_AUTHOR("Lullaby Contributors")
	MODULE_VERSION("1.0")
	MODULE_COPYRIGHT(SYNFIG_COPYRIGHT)
MODULE_DESC_END

MODULE_INVENTORY_BEGIN(libmod_lullaby_nodes)
	BEGIN_LAYERS
		LAYER(Layer_LullabyCamera)
		LAYER(Layer_LullabyGlow)
		LAYER(Layer_LullabyNodeGraph)
		LAYER(Layer_LullabyNodeParams)
	END_LAYERS
MODULE_INVENTORY_END
