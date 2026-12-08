/* === L U L L A B Y ======================================================= */
/*!	\file synfig/rendering/wgpu/surfacewgpu.h
**	\brief SurfaceWGPU Header (GPU-resident RGBA16Float texture surface)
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

#ifndef __SYNFIG_RENDERING_SURFACEWGPU_H
#define __SYNFIG_RENDERING_SURFACEWGPU_H

#include <webgpu/webgpu.h>
#include "../surface.h"

namespace synfig
{
namespace rendering
{

class SYNFIG_EXPORT SurfaceWGPU: public Surface
{
public:
	typedef etl::handle<SurfaceWGPU> Handle;
	SYNFIG_EXPORT static Token token;
	virtual Token::Handle get_token() const
		{ return token.handle(); }

private:
	WGPUTexture texture_ = nullptr;
	WGPUTextureView view_ = nullptr;

	void release_gpu();

protected:
	virtual bool create_vfunc(int width, int height);
	virtual bool assign_vfunc(const Surface &surface);
	virtual bool clear_vfunc();
	virtual bool reset_vfunc();
	virtual bool get_pixels_vfunc(Color *buffer) const;

public:
	SurfaceWGPU();
	explicit SurfaceWGPU(const Surface &other);
	virtual ~SurfaceWGPU();

	WGPUTexture get_texture() const { return texture_; }
	WGPUTextureView get_view() const { return view_; }
};

} /* end namespace rendering */
} /* end namespace synfig */

#endif /* __SYNFIG_RENDERING_SURFACEWGPU_H */
