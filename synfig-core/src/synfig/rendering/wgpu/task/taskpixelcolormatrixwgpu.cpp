/* === L U L L A B Y ======================================================= */
/*!	\file synfig/rendering/wgpu/task/taskpixelcolormatrixwgpu.cpp
**	\brief TaskPixelColorMatrixWGPU (Batched GPU 5x4 ColorMatrix)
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

#include "../../common/task/taskpixelprocessor.h"
#include "../wgpupipelines.h"
#include "taskwgpu.h"

#endif

using namespace synfig;
using namespace rendering;

namespace {

class TaskPixelColorMatrixWGPU: public TaskPixelColorMatrix, public TaskWGPU
{
public:
	typedef etl::handle<TaskPixelColorMatrixWGPU> Handle;
	static Token token;
	virtual Token::Handle get_token() const { return token.handle(); }

	virtual bool run(RunParams&) const {
		if (!is_valid()) return true;

		wgpu::Context& ctx = wgpu::Context::instance();
		if (!ctx.initialize()) return false;

		LockWrite ldst(this);
		if (!ldst) return false;
		SurfaceWGPU* dst_surf = ldst.cast_handle().get();
		if (!dst_surf || !dst_surf->get_texture()) return false;

		RectInt rd = target_rect;
		rect_set_intersect(rd, rd, RectInt(0, 0, dst_surf->get_width(), dst_surf->get_height()));
		if (!rd.valid()) return true;

		const bool constant = matrix.is_constant();
		const bool has_src = (!constant && sub_task() && sub_task()->is_valid());
		const bool in_place = (has_src && sub_task()->target_surface == target_surface);

		std::unique_ptr<LockRead> lsrc_lock;
		SurfaceWGPU* src_surf = nullptr;
		if (has_src) {
			if (in_place) {
				src_surf = dst_surf;
			} else {
				lsrc_lock.reset(new LockRead(sub_task()));
				if (!(*lsrc_lock)) return false;
				src_surf = lsrc_lock->cast_handle().get();
				if (!src_surf || !src_surf->get_texture()) return false;
			}
		}

		const uint32_t dw = static_cast<uint32_t>(rd.get_width());
		const uint32_t dh = static_cast<uint32_t>(rd.get_height());

		std::lock_guard<std::mutex> lock(ctx.mutex());

		const wgpu::ScratchTexture* scratch_copy = nullptr;
		if (in_place) {
			scratch_copy = ctx.ensure_scratch(0, dw, dh);
			if (!scratch_copy) return false;
		}

		const Color ax_r = matrix.get_axis_r();
		const Color ax_g = matrix.get_axis_g();
		const Color ax_b = matrix.get_axis_b();
		const Color ax_a = matrix.get_axis_a();
		const Color off  = matrix.get_offset();

		wgpu::ColorMatrixUniforms u = {};
		u.axis_r[0] = ax_r.get_r(); u.axis_r[1] = ax_r.get_g(); u.axis_r[2] = ax_r.get_b(); u.axis_r[3] = ax_r.get_a();
		u.axis_g[0] = ax_g.get_r(); u.axis_g[1] = ax_g.get_g(); u.axis_g[2] = ax_g.get_b(); u.axis_g[3] = ax_g.get_a();
		u.axis_b[0] = ax_b.get_r(); u.axis_b[1] = ax_b.get_g(); u.axis_b[2] = ax_b.get_b(); u.axis_b[3] = ax_b.get_a();
		u.axis_a[0] = ax_a.get_r(); u.axis_a[1] = ax_a.get_g(); u.axis_a[2] = ax_a.get_b(); u.axis_a[3] = ax_a.get_a();
		u.offset[0] = off.get_r();  u.offset[1] = off.get_g();  u.offset[2] = off.get_b();  u.offset[3] = off.get_a();
		u.has_src = has_src ? 1 : 0;
		u.is_constant = constant ? 1 : 0;

		if (has_src) {
			const VectorInt offset_px = get_offset();
			if (in_place) {
				u.src_offset_x = rd.minx;
				u.src_offset_y = rd.miny;
				u.src_minx = 0; u.src_miny = 0;
				u.src_maxx = static_cast<int32_t>(dw);
				u.src_maxy = static_cast<int32_t>(dh);
			} else {
				u.src_offset_x = target_rect.minx + offset_px[0];
				u.src_offset_y = target_rect.miny + offset_px[1];
				const RectInt sr = sub_task()->target_rect;
				u.src_minx = std::max(0, sr.minx);
				u.src_miny = std::max(0, sr.miny);
				u.src_maxx = std::min(src_surf->get_width(), sr.maxx);
				u.src_maxy = std::min(src_surf->get_height(), sr.maxy);
			}
		}

		const uint32_t u_off = ctx.stage_uniform(&u, sizeof(u));
		WGPUTextureView src_view = ctx.dummy_texture_view();
		if (has_src)
			src_view = in_place ? scratch_copy->view : src_surf->get_view();

		WGPUBindGroupEntry entries[2] = { WGPU_BIND_GROUP_ENTRY_INIT, WGPU_BIND_GROUP_ENTRY_INIT };
		entries[0].binding = 0; entries[0].buffer = ctx.uniform_ring(); entries[0].offset = u_off; entries[0].size = sizeof(u);
		entries[1].binding = 1; entries[1].textureView = src_view;
		WGPUBindGroupDescriptor bgd = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
		bgd.layout = ctx.bgl_colormatrix();
		bgd.entryCount = 2;
		bgd.entries = entries;
		WGPUBindGroup bg = wgpuDeviceCreateBindGroup(ctx.get_device(), &bgd);
		ctx.defer_release(bg);

		WGPUCommandEncoder encoder = ctx.active_encoder();

		if (in_place) {
			WGPUTexelCopyTextureInfo src_i = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
			src_i.texture = dst_surf->get_texture();
			src_i.origin = { static_cast<uint32_t>(rd.minx), static_cast<uint32_t>(rd.miny), 0 };
			WGPUTexelCopyTextureInfo dst_i = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
			dst_i.texture = scratch_copy->texture;
			WGPUExtent3D ext = { dw, dh, 1 };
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
		wgpuRenderPassEncoderSetPipeline(pass, ctx.pipeline_colormatrix());
		wgpuRenderPassEncoderSetBindGroup(pass, 0, bg, 0, nullptr);
		wgpuRenderPassEncoderSetScissorRect(pass,
			static_cast<uint32_t>(rd.minx), static_cast<uint32_t>(rd.miny), dw, dh);
		wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
		wgpuRenderPassEncoderEnd(pass);
		wgpuRenderPassEncoderRelease(pass);

		return true;
	}
};

Task::Token TaskPixelColorMatrixWGPU::token(
	DescReal<TaskPixelColorMatrixWGPU, TaskPixelColorMatrix>("PixelColorMatrixWGPU") );

} // anonymous namespace
