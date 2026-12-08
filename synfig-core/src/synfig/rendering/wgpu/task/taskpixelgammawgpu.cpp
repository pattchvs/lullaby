/* === L U L L A B Y ======================================================= */
/*!	\file synfig/rendering/wgpu/task/taskpixelgammawgpu.cpp
**	\brief TaskPixelGammaWGPU (Batched GPU Per-Channel Gamma Correction)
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

#include <algorithm>
#include "../../common/task/taskpixelprocessor.h"
#include "../wgpupipelines.h"
#include "taskwgpu.h"

#endif

using namespace synfig;
using namespace rendering;

namespace {

inline float clamp_gamma_positive(ColorReal x)
{
	const ColorReal max_val = ColorReal(1.0) / real_low_precision<ColorReal>();
	return static_cast<float>(synfig::clamp(x, real_low_precision<ColorReal>(), max_val));
}

class TaskPixelGammaWGPU: public TaskPixelGamma, public TaskWGPU
{
public:
	typedef etl::handle<TaskPixelGammaWGPU> Handle;
	static Token token;
	virtual Token::Handle get_token() const { return token.handle(); }

	virtual bool run(RunParams&) const {
		if (!is_valid() || !sub_task() || !sub_task()->is_valid())
			return true;

		wgpu::Context& ctx = wgpu::Context::instance();
		if (!ctx.initialize()) return false;

		LockWrite ldst(this);
		if (!ldst) return false;
		SurfaceWGPU* dst_surf = ldst.cast_handle().get();
		if (!dst_surf || !dst_surf->get_texture()) return false;

		RectInt rd = target_rect;
		const VectorInt offset_px = get_offset();
		RectInt rs = sub_task()->target_rect + rd.get_min() + offset_px;
		rect_set_intersect(rs, rs, rd);
		rect_set_intersect(rs, rs, RectInt(0, 0, dst_surf->get_width(), dst_surf->get_height()));
		if (!rs.valid()) return true;

		const bool in_place = (sub_task()->target_surface == target_surface);
		std::unique_ptr<LockRead> lsrc_lock;
		SurfaceWGPU* src_surf = dst_surf;
		if (!in_place) {
			lsrc_lock.reset(new LockRead(sub_task()));
			if (!(*lsrc_lock)) return false;
			src_surf = lsrc_lock->cast_handle().get();
			if (!src_surf || !src_surf->get_texture()) return false;
		}

		const uint32_t rw = static_cast<uint32_t>(rs.get_width());
		const uint32_t rh = static_cast<uint32_t>(rs.get_height());

		std::lock_guard<std::mutex> lock(ctx.mutex());

		const wgpu::ScratchTexture* scratch_copy = nullptr;
		if (in_place) {
			scratch_copy = ctx.ensure_scratch(0, rw, rh);
			if (!scratch_copy) return false;
		}

		wgpu::GammaUniforms u = {};
		u.gamma_r = clamp_gamma_positive(gamma.get_r());
		u.gamma_g = clamp_gamma_positive(gamma.get_g());
		u.gamma_b = clamp_gamma_positive(gamma.get_b());
		if (in_place) {
			u.src_offset_x = rs.minx;
			u.src_offset_y = rs.miny;
			u.src_minx = 0; u.src_miny = 0;
			u.src_maxx = static_cast<int32_t>(rw);
			u.src_maxy = static_cast<int32_t>(rh);
		} else {
			u.src_offset_x = rd.minx + offset_px[0];
			u.src_offset_y = rd.miny + offset_px[1];
			u.src_minx = 0; u.src_miny = 0;
			u.src_maxx = src_surf->get_width();
			u.src_maxy = src_surf->get_height();
		}

		const uint32_t u_off = ctx.stage_uniform(&u, sizeof(u));

		WGPUBindGroupEntry entries[2] = { WGPU_BIND_GROUP_ENTRY_INIT, WGPU_BIND_GROUP_ENTRY_INIT };
		entries[0].binding = 0; entries[0].buffer = ctx.uniform_ring(); entries[0].offset = u_off; entries[0].size = sizeof(u);
		entries[1].binding = 1; entries[1].textureView = in_place ? scratch_copy->view : src_surf->get_view();
		WGPUBindGroupDescriptor bgd = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
		bgd.layout = ctx.bgl_gamma();
		bgd.entryCount = 2;
		bgd.entries = entries;
		WGPUBindGroup bg = wgpuDeviceCreateBindGroup(ctx.get_device(), &bgd);
		ctx.defer_release(bg);

		WGPUCommandEncoder encoder = ctx.active_encoder();

		if (in_place) {
			WGPUTexelCopyTextureInfo src_i = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
			src_i.texture = dst_surf->get_texture();
			src_i.origin = { static_cast<uint32_t>(rs.minx), static_cast<uint32_t>(rs.miny), 0 };
			WGPUTexelCopyTextureInfo dst_i = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
			dst_i.texture = scratch_copy->texture;
			WGPUExtent3D ext = { rw, rh, 1 };
			wgpuCommandEncoderCopyTextureToTexture(encoder, &src_i, &dst_i, &ext);
		}

		WGPURenderPassColorAttachment att = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
		att.view = dst_surf->get_view();
		att.loadOp = WGPULoadOp_Load;
		att.storeOp = WGPUStoreOp_Store;
		WGPURenderPassDescriptor rpd = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
		rpd.colorAttachmentCount = 1;
		rpd.colorAttachments = &att;

		WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &rpd);
		wgpuRenderPassEncoderSetPipeline(pass, ctx.pipeline_gamma());
		wgpuRenderPassEncoderSetBindGroup(pass, 0, bg, 0, nullptr);
		wgpuRenderPassEncoderSetScissorRect(pass,
			static_cast<uint32_t>(rs.minx), static_cast<uint32_t>(rs.miny), rw, rh);
		wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
		wgpuRenderPassEncoderEnd(pass);
		wgpuRenderPassEncoderRelease(pass);

		return true;
	}
};

Task::Token TaskPixelGammaWGPU::token(
	DescReal<TaskPixelGammaWGPU, TaskPixelGamma>("PixelGammaWGPU") );

} // anonymous namespace
