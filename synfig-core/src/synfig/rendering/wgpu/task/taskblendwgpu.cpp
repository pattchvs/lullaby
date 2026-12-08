/* === L U L L A B Y ======================================================= */
/*!	\file synfig/rendering/wgpu/task/taskblendwgpu.cpp
**	\brief TaskBlendWGPU (Batched GPU 25-mode Synfig Color Blender)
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

#include "../../common/task/taskblend.h"
#include "../wgpupipelines.h"
#include "taskwgpu.h"

#endif

using namespace synfig;
using namespace rendering;

namespace {

class TaskBlendWGPU: public TaskBlend,
                     public TaskWGPU,
                     public TaskInterfaceTargetAsSource
{
public:
	typedef etl::handle<TaskBlendWGPU> Handle;
	static Token token;
	virtual Token::Handle get_token() const { return token.handle(); }

	virtual void on_target_set_as_source() {
		if ( sub_task_a()
		  && sub_task_a()->target_surface == target_surface
		  && !Color::is_straight(blend_method) )
		{
			trunc_source_rect(sub_task_b() ? sub_task_b()->source_rect : Rect());
			sub_task_a()->source_rect = source_rect;
			sub_task_a()->target_rect = target_rect;
		}
	}

	virtual bool run(RunParams&) const {
		if (!is_valid()) return true;

		wgpu::Context& ctx = wgpu::Context::instance();
		if (!ctx.initialize()) return false;

		LockWrite lc(this);
		if (!lc) return false;
		SurfaceWGPU* dst_surf = lc.cast_handle().get();
		if (!dst_surf || !dst_surf->get_texture()) return false;

		RectInt r = target_rect;
		rect_set_intersect(r, r, RectInt(0, 0, dst_surf->get_width(), dst_surf->get_height()));
		if (!r.valid()) return true;

		const uint32_t rw = static_cast<uint32_t>(r.get_width());
		const uint32_t rh = static_cast<uint32_t>(r.get_height());

		bool has_a = false;
		bool a_is_target = false;
		RectInt ra = RectInt::zero();
		VectorInt oa(0, 0);
		if (sub_task_a() && sub_task_a()->is_valid()) {
			oa = get_offset_a();
			ra = sub_task_a()->target_rect - oa;
			if (ra.is_valid()) {
				rect_set_intersect(ra, ra, r);
				if (ra.is_valid()) {
					has_a = true;
					a_is_target = (sub_task_a()->target_surface == target_surface);
				}
			}
		}

		bool has_b = false;
		bool b_is_target = false;
		RectInt rb = RectInt::zero();
		VectorInt ob(0, 0);
		if (sub_task_b() && sub_task_b()->is_valid()) {
			ob = get_offset_b();
			rb = sub_task_b()->target_rect - ob;
			if (rb.is_valid()) {
				rect_set_intersect(rb, rb, r);
				if (rb.is_valid()) {
					has_b = true;
					b_is_target = (sub_task_b()->target_surface == target_surface);
				}
			}
		}

		SurfaceWGPU::Handle surf_a_holder;
		SurfaceWGPU::Handle surf_b_holder;

		std::unique_ptr<LockRead> la_lock;
		if (has_a && !a_is_target) {
			la_lock.reset(new LockRead(sub_task_a()));
			if (!(*la_lock)) return false;
			surf_a_holder = la_lock->cast_handle();
		}

		std::unique_ptr<LockRead> lb_lock;
		if (has_b && !b_is_target) {
			lb_lock.reset(new LockRead(sub_task_b()));
			if (!(*lb_lock)) return false;
			surf_b_holder = lb_lock->cast_handle();
		}

		std::lock_guard<std::mutex> lock(ctx.mutex());

		const wgpu::ScratchTexture* scratch_copy = nullptr;
		if (a_is_target || b_is_target) {
			scratch_copy = ctx.ensure_scratch(0, rw, rh);
			if (!scratch_copy) return false;
		}

		wgpu::BlendUniforms u = {};
		u.dst_origin_x = r.minx;
		u.dst_origin_y = r.miny;
		u.has_a = has_a ? 1 : 0;
		u.has_b = has_b ? 1 : 0;
		u.rect_a_minx = ra.minx;
		u.rect_a_miny = ra.miny;
		u.rect_a_maxx = ra.maxx;
		u.rect_a_maxy = ra.maxy;
		u.rect_b_minx = rb.minx;
		u.rect_b_miny = rb.miny;
		u.rect_b_maxx = rb.maxx;
		u.rect_b_maxy = rb.maxy;
		u.offset_a_x = a_is_target ? -r.minx : oa[0];
		u.offset_a_y = a_is_target ? -r.miny : oa[1];
		u.offset_b_x = b_is_target ? -r.minx : ob[0];
		u.offset_b_y = b_is_target ? -r.miny : ob[1];
		u.blend_method = static_cast<int32_t>(blend_method);
		u.is_straight = Color::is_straight(blend_method) ? 1 : 0;
		u.amount = static_cast<float>(amount);

		const uint32_t u_off = ctx.stage_uniform(&u, sizeof(u));

		WGPUTextureView view_a = ctx.dummy_texture_view();
		if (has_a) view_a = a_is_target ? scratch_copy->view : surf_a_holder->get_view();
		WGPUTextureView view_b = ctx.dummy_texture_view();
		if (has_b) view_b = b_is_target ? scratch_copy->view : surf_b_holder->get_view();

		WGPUBindGroupEntry entries[3] = {
			WGPU_BIND_GROUP_ENTRY_INIT,
			WGPU_BIND_GROUP_ENTRY_INIT,
			WGPU_BIND_GROUP_ENTRY_INIT
		};
		entries[0].binding = 0; entries[0].buffer = ctx.uniform_ring(); entries[0].offset = u_off; entries[0].size = sizeof(u);
		entries[1].binding = 1; entries[1].textureView = view_a;
		entries[2].binding = 2; entries[2].textureView = view_b;

		WGPUBindGroupDescriptor bgd = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
		bgd.layout = ctx.bgl_blend();
		bgd.entryCount = 3;
		bgd.entries = entries;
		WGPUBindGroup bg = wgpuDeviceCreateBindGroup(ctx.get_device(), &bgd);
		ctx.defer_release(bg);

		WGPUCommandEncoder encoder = ctx.active_encoder();

		if (scratch_copy) {
			WGPUTexelCopyTextureInfo src_i = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
			src_i.texture = dst_surf->get_texture();
			src_i.origin = { static_cast<uint32_t>(r.minx), static_cast<uint32_t>(r.miny), 0 };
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
		wgpuRenderPassEncoderSetPipeline(pass, ctx.pipeline_blend());
		wgpuRenderPassEncoderSetBindGroup(pass, 0, bg, 0, nullptr);
		wgpuRenderPassEncoderSetScissorRect(pass,
			static_cast<uint32_t>(r.minx), static_cast<uint32_t>(r.miny), rw, rh);
		wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
		wgpuRenderPassEncoderEnd(pass);
		wgpuRenderPassEncoderRelease(pass);

		return true;
	}
};

Task::Token TaskBlendWGPU::token(
	DescReal<TaskBlendWGPU, TaskBlend>("BlendWGPU") );

} // anonymous namespace
