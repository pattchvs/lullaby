/* === L U L L A B Y ======================================================= */
/*!	\file synfig/rendering/wgpu/surfacewgpu.cpp
**	\brief SurfaceWGPU Implementation (Pooled Zero-Alloc Textures & Batched Copies)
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

#include <vector>
#include <synfig/general.h>

#include "surfacewgpu.h"
#include "wgpucontext.h"

#endif

using namespace synfig;
using namespace rendering;

Surface::Token SurfaceWGPU::token(
	Desc<SurfaceWGPU>("SurfaceWGPU") );

SurfaceWGPU::SurfaceWGPU() = default;

SurfaceWGPU::SurfaceWGPU(const Surface &other)
{
	assign(other);
}

SurfaceWGPU::~SurfaceWGPU()
{
	wgpu::Context& ctx = wgpu::Context::instance();
	if (texture_ && ctx.is_available()) {
		std::lock_guard<std::mutex> lock(ctx.mutex());
		wgpu::ScratchTexture s;
		s.texture = texture_;
		s.view = view_;
		s.width = static_cast<uint32_t>(std::max(0, get_width()));
		s.height = static_cast<uint32_t>(std::max(0, get_height()));
		texture_ = nullptr;
		view_ = nullptr;
		ctx.recycle_surface_texture(s);
	} else {
		release_gpu();
	}
}

void
SurfaceWGPU::release_gpu()
{
	if (view_) {
		wgpuTextureViewRelease(view_);
		view_ = nullptr;
	}
	if (texture_) {
		wgpuTextureDestroy(texture_);
		wgpuTextureRelease(texture_);
		texture_ = nullptr;
	}
}

bool
SurfaceWGPU::create_vfunc(int width, int height)
{
	wgpu::Context& ctx = wgpu::Context::instance();
	if (!ctx.initialize())
		return false;

	std::lock_guard<std::mutex> lock(ctx.mutex());
	if (texture_) {
		wgpu::ScratchTexture old;
		old.texture = texture_;
		old.view = view_;
		old.width = static_cast<uint32_t>(std::max(0, get_width()));
		old.height = static_cast<uint32_t>(std::max(0, get_height()));
		texture_ = nullptr;
		view_ = nullptr;
		ctx.recycle_surface_texture(old);
	}

	wgpu::ScratchTexture acquired = ctx.acquire_surface_texture(
		static_cast<uint32_t>(width), static_cast<uint32_t>(height));
	if (!acquired.texture)
		return false;

	texture_ = acquired.texture;
	view_ = acquired.view;
	ctx.clear_texture(view_);
	return true;
}

bool
SurfaceWGPU::assign_vfunc(const Surface &surface)
{
	const int w = surface.get_width();
	const int h = surface.get_height();
	if (w <= 0 || h <= 0) {
		reset_vfunc();
		return true;
	}

	wgpu::Context& ctx = wgpu::Context::instance();
	if (!ctx.initialize())
		return false;

	// Fast path: batched GPU-to-GPU copy if source is already a SurfaceWGPU
	if (const SurfaceWGPU* src_gpu = dynamic_cast<const SurfaceWGPU*>(&surface)) {
		if (!src_gpu->get_texture())
			return false;
		if (!texture_ || get_width() != w || get_height() != h) {
			if (!create_vfunc(w, h))
				return false;
		}
		std::lock_guard<std::mutex> lock(ctx.mutex());
		WGPUCommandEncoder encoder = ctx.active_encoder();
		WGPUTexelCopyTextureInfo src_info = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
		src_info.texture = src_gpu->get_texture();
		WGPUTexelCopyTextureInfo dst_info = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
		dst_info.texture = texture_;
		WGPUExtent3D extent = { static_cast<uint32_t>(w), static_cast<uint32_t>(h), 1 };
		wgpuCommandEncoderCopyTextureToTexture(encoder, &src_info, &dst_info, &extent);
		return true;
	}

	// Upload from CPU Surface (e.g. SurfaceSW or SurfaceSWPacked)
	const Color* pixels = surface.get_pixels_pointer();
	std::vector<Color> temp_pixels;
	if (!pixels) {
		temp_pixels.resize(static_cast<size_t>(w) * static_cast<size_t>(h));
		if (!surface.get_pixels(temp_pixels.data()))
			return false;
		pixels = temp_pixels.data();
	}

	if (!texture_ || get_width() != w || get_height() != h) {
		if (!create_vfunc(w, h))
			return false;
	}

	std::lock_guard<std::mutex> lock(ctx.mutex());
	return ctx.upload_texture(texture_, static_cast<uint32_t>(w), static_cast<uint32_t>(h), pixels);
}

bool
SurfaceWGPU::clear_vfunc()
{
	if (!view_)
		return true;
	wgpu::Context& ctx = wgpu::Context::instance();
	if (!ctx.is_available())
		return false;
	std::lock_guard<std::mutex> lock(ctx.mutex());
	ctx.clear_texture(view_);
	return true;
}

bool
SurfaceWGPU::reset_vfunc()
{
	wgpu::Context& ctx = wgpu::Context::instance();
	if (texture_ && ctx.is_available()) {
		std::lock_guard<std::mutex> lock(ctx.mutex());
		wgpu::ScratchTexture s;
		s.texture = texture_;
		s.view = view_;
		s.width = static_cast<uint32_t>(std::max(0, get_width()));
		s.height = static_cast<uint32_t>(std::max(0, get_height()));
		texture_ = nullptr;
		view_ = nullptr;
		ctx.recycle_surface_texture(s);
	} else {
		release_gpu();
	}
	return true;
}

bool
SurfaceWGPU::get_pixels_vfunc(Color *buffer) const
{
	if (!buffer || !texture_ || get_width() <= 0 || get_height() <= 0)
		return false;

	wgpu::Context& ctx = wgpu::Context::instance();
	if (!ctx.is_available())
		return false;

	std::lock_guard<std::mutex> lock(ctx.mutex());
	return ctx.readback_texture(
		texture_,
		static_cast<uint32_t>(get_width()),
		static_cast<uint32_t>(get_height()),
		buffer);
}
