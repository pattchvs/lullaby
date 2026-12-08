/* === L U L L A B Y ======================================================= */
/*!	\file synfig/rendering/wgpu/task/tasktransformationaffinewgpu.cpp
**	\brief TaskTransformationAffineWGPU (Batched GPU Affine Sprite Resampler + Blend)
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
#include <cmath>

#include "../../common/task/tasktransformation.h"
#include "../../common/task/taskblend.h"
#include "../wgpupipelines.h"
#include "taskwgpu.h"

#endif

using namespace synfig;
using namespace rendering;

namespace {

class TaskTransformationAffineWGPU: public TaskTransformationAffine,
                                    public TaskWGPU,
                                    public TaskInterfaceBlendToTarget
{
public:
	typedef etl::handle<TaskTransformationAffineWGPU> Handle;
	static Token token;
	virtual Token::Handle get_token() const { return token.handle(); }

	virtual int get_target_subtask_index() const
		{ return 1; }
	virtual Color::BlendMethodFlags get_supported_blend_methods() const
		{ return Color::BLEND_METHODS_ALL & ~Color::BLEND_METHODS_STRAIGHT; }

	virtual bool run(RunParams&) const {
		if (!is_valid() || !sub_task() || !sub_task()->is_valid())
			return true;

		if (blend && std::fabs(amount) < 1e-10)
			return true;

		wgpu::Context& ctx = wgpu::Context::instance();
		if (!ctx.initialize()) return false;

		LockWrite ldst(this);
		if (!ldst) return false;
		SurfaceWGPU* dst_surf = ldst.cast_handle().get();
		if (!dst_surf || !dst_surf->get_texture()) return false;

		const bool in_place = (sub_task()->target_surface == target_surface);
		std::unique_ptr<LockRead> lsrc_lock;
		SurfaceWGPU* src_surf = dst_surf;
		if (!in_place) {
			lsrc_lock.reset(new LockRead(sub_task()));
			if (!(*lsrc_lock)) return false;
			src_surf = lsrc_lock->cast_handle().get();
			if (!src_surf || !src_surf->get_texture()) return false;
		}

		const Vector src_upp = sub_task()->get_units_per_pixel();
		Matrix src_pixels_to_units;
		src_pixels_to_units.m00 = src_upp[0];
		src_pixels_to_units.m11 = src_upp[1];
		src_pixels_to_units.m20 = sub_task()->source_rect.minx - src_upp[0] * sub_task()->target_rect.minx;
		src_pixels_to_units.m21 = sub_task()->source_rect.miny - src_upp[1] * sub_task()->target_rect.miny;

		const Vector dst_ppu = get_pixels_per_unit();
		Matrix dst_units_to_pixels;
		dst_units_to_pixels.m00 = dst_ppu[0];
		dst_units_to_pixels.m11 = dst_ppu[1];
		dst_units_to_pixels.m20 = target_rect.minx - dst_ppu[0] * source_rect.minx;
		dst_units_to_pixels.m21 = target_rect.miny - dst_ppu[1] * source_rect.miny;

		const Matrix matrix = dst_units_to_pixels * transformation->matrix * src_pixels_to_units;
		if (!matrix.is_invertible())
			return true;
		Matrix inv = matrix;
		inv.invert();

		RectInt r = target_rect;
		rect_set_intersect(r, r, RectInt(0, 0, dst_surf->get_width(), dst_surf->get_height()));
		if (!r.valid()) return true;

		RectInt sr = sub_task()->target_rect;
		rect_set_intersect(sr, sr, RectInt(0, 0, src_surf->get_width(), src_surf->get_height()));
		if (!sr.valid()) return true;

		const uint32_t rw = static_cast<uint32_t>(r.get_width());
		const uint32_t rh = static_cast<uint32_t>(r.get_height());

		std::lock_guard<std::mutex> lock(ctx.mutex());

		const wgpu::ScratchTexture* scratch_src = nullptr;
		if (in_place) {
			scratch_src = ctx.ensure_scratch(2,
				static_cast<uint32_t>(src_surf->get_width()),
				static_cast<uint32_t>(src_surf->get_height()));
			if (!scratch_src) return false;
		}

		const wgpu::ScratchTexture* scratch_bg = nullptr;
		if (blend) {
			scratch_bg = ctx.ensure_scratch(0, rw, rh);
			if (!scratch_bg) return false;
		}

		wgpu::AffineUniforms u = {};
		u.inv_m00 = static_cast<float>(inv.m00);
		u.inv_m10 = static_cast<float>(inv.m10);
		u.inv_m20 = static_cast<float>(inv.m20);
		u.inv_m01 = static_cast<float>(inv.m01);
		u.inv_m11 = static_cast<float>(inv.m11);
		u.inv_m21 = static_cast<float>(inv.m21);
		u.src_minx = sr.minx;
		u.src_miny = sr.miny;
		u.src_maxx = sr.maxx;
		u.src_maxy = sr.maxy;
		u.dst_origin_x = r.minx;
		u.dst_origin_y = r.miny;
		u.interpolation = static_cast<int32_t>(interpolation);
		u.do_blend = blend ? 1 : 0;
		u.blend_method = static_cast<int32_t>(blend_method);
		u.amount = static_cast<float>(amount);

		const uint32_t u_off = ctx.stage_uniform(&u, sizeof(u));

		WGPUBindGroupEntry entries[3] = {
			WGPU_BIND_GROUP_ENTRY_INIT,
			WGPU_BIND_GROUP_ENTRY_INIT,
			WGPU_BIND_GROUP_ENTRY_INIT
		};
		entries[0].binding = 0; entries[0].buffer = ctx.uniform_ring(); entries[0].offset = u_off; entries[0].size = sizeof(u);
		entries[1].binding = 1; entries[1].textureView = in_place ? scratch_src->view : src_surf->get_view();
		entries[2].binding = 2; entries[2].textureView = blend ? scratch_bg->view : ctx.dummy_texture_view();

		WGPUBindGroupDescriptor bgd = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
		bgd.layout = ctx.bgl_affine();
		bgd.entryCount = 3;
		bgd.entries = entries;
		WGPUBindGroup bg = wgpuDeviceCreateBindGroup(ctx.get_device(), &bgd);
		ctx.defer_release(bg);

		WGPUCommandEncoder encoder = ctx.active_encoder();

		if (in_place) {
			WGPUTexelCopyTextureInfo src_i = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
			src_i.texture = dst_surf->get_texture();
			WGPUTexelCopyTextureInfo dst_i = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
			dst_i.texture = scratch_src->texture;
			WGPUExtent3D ext = {
				static_cast<uint32_t>(src_surf->get_width()),
				static_cast<uint32_t>(src_surf->get_height()),
				1
			};
			wgpuCommandEncoderCopyTextureToTexture(encoder, &src_i, &dst_i, &ext);
		}
		if (blend) {
			WGPUTexelCopyTextureInfo src_i = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
			src_i.texture = dst_surf->get_texture();
			src_i.origin = { static_cast<uint32_t>(r.minx), static_cast<uint32_t>(r.miny), 0 };
			WGPUTexelCopyTextureInfo dst_i = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
			dst_i.texture = scratch_bg->texture;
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
		wgpuRenderPassEncoderSetPipeline(pass, ctx.pipeline_affine());
		wgpuRenderPassEncoderSetBindGroup(pass, 0, bg, 0, nullptr);
		wgpuRenderPassEncoderSetScissorRect(pass,
			static_cast<uint32_t>(r.minx), static_cast<uint32_t>(r.miny), rw, rh);
		wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
		wgpuRenderPassEncoderEnd(pass);
		wgpuRenderPassEncoderRelease(pass);

		return true;
	}
};

Task::Token TaskTransformationAffineWGPU::token(
	DescReal<TaskTransformationAffineWGPU, TaskTransformationAffine>("TransformationAffineWGPU") );

} // anonymous namespace
