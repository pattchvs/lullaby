/* === L U L L A B Y ======================================================= */
/*!	\file synfig/rendering/wgpu/rendererwgpu.cpp
**	\brief RendererWGPU & RendererPreviewWGPU Implementation
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**
**	This file is part of Lullaby (derived from Synfig Studio).
**
**	Lullaby is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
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

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include <synfig/localization.h>

#include "rendererwgpu.h"
#include "wgpucontext.h"
#include "task/taskwgpu.h"
#include "../software/task/tasksw.h"

#include "../common/optimizer/optimizerblendassociative.h"
#include "../common/optimizer/optimizerblendmerge.h"
#include "../common/optimizer/optimizerblendtotarget.h"
#include "../common/optimizer/optimizerdraft.h"
#include "../common/optimizer/optimizerlist.h"
#include "../common/optimizer/optimizerpass.h"
#include "../common/optimizer/optimizerproxysurface.h"
#include "../common/optimizer/optimizertransformation.h"

#endif

using namespace synfig;
using namespace rendering;

RendererWGPU::RendererWGPU()
{
	// GPU tasks take priority; unsupported exotic tasks automatically fall back to Cobra SW
	// with seamless SurfaceResource transfer at CPU<->GPU boundaries.
	register_mode(TaskWGPU::mode_token.handle());
	register_mode(TaskSW::mode_token.handle());

	register_optimizer(new OptimizerTransformation());
	register_optimizer(new OptimizerPass(false));
	register_optimizer(new OptimizerPass(true));
	register_optimizer(new OptimizerBlendMerge());
	register_optimizer(new OptimizerList());
	register_optimizer(new OptimizerBlendToTarget());
	register_optimizer(new OptimizerBlendAssociative());
}

RendererWGPU::~RendererWGPU() = default;

String
RendererWGPU::get_name() const
{
	return _("Cobra (GPU - WebGPU)");
}

void
RendererWGPU::initialize()
{
	// Lazy initialization: keep CLI software rendering startup overhead at 0 ms.
}

void
RendererWGPU::deinitialize()
{
	wgpu::Context::instance().deinitialize();
}

bool
RendererWGPU::is_hardware_available()
{
	wgpu::Context& ctx = wgpu::Context::instance();
	return ctx.initialize() && ctx.has_hardware_gpu();
}

bool
RendererWGPU::is_available()
{
	wgpu::Context& ctx = wgpu::Context::instance();
	return ctx.initialize() && ctx.is_available();
}

String
RendererWGPU::get_adapter_summary()
{
	wgpu::Context& ctx = wgpu::Context::instance();
	if (!ctx.is_available())
		return "Unavailable";
	return ctx.get_adapter_name() + " (" + ctx.get_backend_name() + ")";
}

RendererPreviewWGPU::RendererPreviewWGPU()
{
	register_mode(TaskWGPU::mode_token.handle());
	register_mode(TaskSW::mode_token.handle());

	register_optimizer(new OptimizerProxySurface());
	register_optimizer(new OptimizerDraftContour(2.0, true));
	register_optimizer(new OptimizerTransformation());
	register_optimizer(new OptimizerDraftTransformation());
	register_optimizer(new OptimizerPass(false));
	register_optimizer(new OptimizerPass(true));
	register_optimizer(new OptimizerBlendMerge());
	register_optimizer(new OptimizerList());
	register_optimizer(new OptimizerBlendToTarget());
	register_optimizer(new OptimizerBlendAssociative());
}

RendererPreviewWGPU::~RendererPreviewWGPU() = default;

String
RendererPreviewWGPU::get_name() const
{
	return _("Cobra Preview (GPU - WebGPU)");
}
