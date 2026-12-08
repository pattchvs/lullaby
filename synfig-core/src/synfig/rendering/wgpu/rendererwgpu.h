/* === L U L L A B Y ======================================================= */
/*!	\file synfig/rendering/wgpu/rendererwgpu.h
**	\brief RendererWGPU & RendererPreviewWGPU (WebGPU Cobra Backend)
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

#ifndef __SYNFIG_RENDERING_RENDERERWGPU_H
#define __SYNFIG_RENDERING_RENDERERWGPU_H

#include "../renderer.h"

namespace synfig
{
namespace rendering
{

class SYNFIG_EXPORT RendererWGPU: public Renderer
{
public:
	typedef etl::handle<RendererWGPU> Handle;

	RendererWGPU();
	virtual ~RendererWGPU();

	virtual String get_name() const;

	static void initialize();
	static void deinitialize();

	//! Returns true if a real hardware GPU adapter (Metal / D3D12 / Vulkan) is available.
	static bool is_hardware_available();

	//! Returns true if any WebGPU adapter (hardware or software fallback) is available.
	static bool is_available();

	//! Human-readable description of the active WebGPU adapter (e.g. "Apple M3 (Metal)").
	static String get_adapter_summary();
};

class SYNFIG_EXPORT RendererPreviewWGPU: public Renderer
{
public:
	typedef etl::handle<RendererPreviewWGPU> Handle;

	RendererPreviewWGPU();
	virtual ~RendererPreviewWGPU();

	virtual String get_name() const;
};

} /* end namespace rendering */
} /* end namespace synfig */

#endif /* __SYNFIG_RENDERING_RENDERERWGPU_H */
