/* === L U L L A B Y ======================================================= */
/*!	\file synfig/rendering/wgpu/task/taskblurwgpu.cpp
**	\brief TaskBlurWGPU (Batched Separable GPU Gaussian / FastGaussian / Box Blur)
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
#include <vector>

#include "../../common/task/taskblur.h"
#include "../../common/task/taskblend.h"
#include "../../software/function/blur.h"
#include "../../software/function/blurtemplates.h"
#include "../../software/surfacesw.h"
#include "../wgpupipelines.h"
#include "taskwgpu.h"

#endif

using namespace synfig;
using namespace rendering;

namespace {

void build_1d_box_kernel(double amplified_size, std::vector<float>& half_weights)
{
	const int r = static_cast<int>(std::ceil(std::fabs(amplified_size)));
	if (r <= 0 || amplified_size <= 1e-6) {
		half_weights.assign(1, 1.0f);
		return;
	}
	half_weights.resize(static_cast<size_t>(r) + 1, 0.0f);
	for (int i = 0; i <= r; ++i) {
		const double d = static_cast<double>(i);
		if (d + 0.5 <= amplified_size)
			half_weights[i] = 1.0f;
		else if (d - 0.5 < amplified_size)
			half_weights[i] = static_cast<float>(amplified_size - (d - 0.5));
		else
			half_weights[i] = 0.0f;
	}
	double sum = half_weights[0];
	for (size_t i = 1; i < half_weights.size(); ++i)
		sum += 2.0 * half_weights[i];
	if (sum > 1e-12) {
		const float inv_sum = static_cast<float>(1.0 / sum);
		for (float& w : half_weights) w *= inv_sum;
	} else {
		half_weights.assign(1, 1.0f);
	}
}

class TaskBlurWGPU: public TaskBlur,
                    public TaskWGPU,
                    public TaskInterfaceBlendToTarget
{
public:
	typedef etl::handle<TaskBlurWGPU> Handle;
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

		const Vector ppu = get_pixels_per_unit();
		const Vector s = blur.size.multiply_coords(ppu);
		const double amp = software::Blur::get_size_amplifier(blur.type);
		const double sx = std::fabs(s[0] * amp);
		const double sy = std::fabs(s[1] * amp);
		const VectorInt extra = software::Blur::get_extra_size(blur.type, s);

		const bool separable_gpu_type =
			(blur.type == rendering::Blur::GAUSSIAN ||
			 blur.type == rendering::Blur::FASTGAUSSIAN ||
			 blur.type == rendering::Blur::BOX);

		const int rx = (sx > 1e-6) ? extra[0] : 0;
		const int ry = (sy > 1e-6) ? extra[1] : 0;

		if (!separable_gpu_type || rx >= wgpu::MAX_BLUR_TAPS || ry >= wgpu::MAX_BLUR_TAPS) {
			Task::LockWriteGeneric<SurfaceSW> la_sw(this);
			Task::LockReadGeneric<SurfaceSW> lb_sw(sub_task());
			if (!la_sw || !lb_sw) return false;
			VectorInt offset = TaskList::calc_target_offset(*this, *sub_task()) + target_rect.get_min();
			software::Blur::blur(
				software::Blur::Params(
					la_sw->get_surface(), target_rect,
					lb_sw->get_surface(), offset,
					blur.type, s,
					blend, blend_method, amount));
			return true;
		}

		wgpu::Context& ctx = wgpu::Context::instance();
		if (!ctx.initialize()) return false;

		const bool in_place = (sub_task()->target_surface == target_surface);
		LockWrite ldst(this);
		if (!ldst) return false;
		SurfaceWGPU* dst_surf = ldst.cast_handle().get();
		if (!dst_surf || !dst_surf->get_texture()) return false;

		std::unique_ptr<LockRead> lsrc_lock;
		SurfaceWGPU* src_surf = dst_surf;
		if (!in_place) {
			lsrc_lock.reset(new LockRead(sub_task()));
			if (!(*lsrc_lock)) return false;
			src_surf = lsrc_lock->cast_handle().get();
			if (!src_surf || !src_surf->get_texture()) return false;
		}

		RectInt dr = target_rect;
		rect_set_intersect(dr, dr, RectInt(0, 0, dst_surf->get_width(), dst_surf->get_height()));
		if (!dr.valid()) return true;

		const VectorInt offset = TaskList::calc_target_offset(*this, *sub_task());
		const RectInt src_bounds(0, 0, src_surf->get_width(), src_surf->get_height());

		RectInt h_rect = dr;
		h_rect.miny -= ry;
		h_rect.maxy += ry;
		const uint32_t hw = static_cast<uint32_t>(h_rect.get_width());
		const uint32_t hh = static_cast<uint32_t>(h_rect.get_height());
		const uint32_t dw = static_cast<uint32_t>(dr.get_width());
		const uint32_t dh = static_cast<uint32_t>(dr.get_height());

		std::vector<float> kx, ky;
		if (blur.type == rendering::Blur::BOX) {
			build_1d_box_kernel(sx, kx);
			build_1d_box_kernel(sy, ky);
		} else {
			auto fill_gauss = [](int r, double sigma, std::vector<float>& out) {
				out.resize(static_cast<size_t>(r) + 1, 0.0f);
				if (r == 0) { out[0] = 1.0f; return; }
				double sum = 0.0;
				for (int i = 0; i <= r; ++i) {
					const double v = software::BlurTemplates::gauss(static_cast<double>(i), sigma);
					out[i] = static_cast<float>(v);
					sum += (i == 0) ? v : 2.0 * v;
				}
				const float inv = (sum > 1e-12) ? static_cast<float>(1.0 / sum) : 1.0f;
				for (float& w : out) w *= inv;
			};
			fill_gauss(rx, sx, kx);
			fill_gauss(ry, sy, ky);
		}

		std::lock_guard<std::mutex> lock(ctx.mutex());

		const wgpu::ScratchTexture* scratch_h = ctx.ensure_scratch(1, hw, hh);
		if (!scratch_h) return false;

		const wgpu::ScratchTexture* scratch_bg = nullptr;
		if (blend) {
			scratch_bg = ctx.ensure_scratch(0, dw, dh);
			if (!scratch_bg) return false;
		}

		wgpu::BlurUniforms uh = {};
		uh.offset_x = h_rect.minx + offset[0];
		uh.offset_y = h_rect.miny + offset[1];
		uh.radius = static_cast<int32_t>(kx.size()) - 1;
		uh.do_blend = 0;
		uh.src_minx = src_bounds.minx;
		uh.src_miny = src_bounds.miny;
		uh.src_maxx = src_bounds.maxx;
		uh.src_maxy = src_bounds.maxy;
		uh.weight_scale = 1.0f;
		for (size_t i = 0; i < kx.size() && i < static_cast<size_t>(wgpu::MAX_BLUR_TAPS); ++i)
			uh.weights[i] = kx[i];

		wgpu::BlurUniforms uv = {};
		uv.offset_x = -h_rect.minx;
		uv.offset_y = -h_rect.miny;
		uv.radius = static_cast<int32_t>(ky.size()) - 1;
		uv.do_blend = blend ? 1 : 0;
		uv.dst_origin_x = dr.minx;
		uv.dst_origin_y = dr.miny;
		uv.blend_method = static_cast<int32_t>(blend_method);
		uv.is_cross_second = 0;
		uv.src_minx = 0;
		uv.src_miny = 0;
		uv.src_maxx = static_cast<int32_t>(hw);
		uv.src_maxy = static_cast<int32_t>(hh);
		uv.amount = static_cast<float>(amount);
		uv.weight_scale = 1.0f;
		for (size_t i = 0; i < ky.size() && i < static_cast<size_t>(wgpu::MAX_BLUR_TAPS); ++i)
			uv.weights[i] = ky[i];

		const uint32_t uh_off = ctx.stage_uniform(&uh, sizeof(uh));
		const uint32_t uv_off = ctx.stage_uniform(&uv, sizeof(uv));

		WGPUBindGroupEntry eh[3] = { WGPU_BIND_GROUP_ENTRY_INIT, WGPU_BIND_GROUP_ENTRY_INIT, WGPU_BIND_GROUP_ENTRY_INIT };
		eh[0].binding = 0; eh[0].buffer = ctx.uniform_ring(); eh[0].offset = uh_off; eh[0].size = sizeof(uh);
		eh[1].binding = 1; eh[1].textureView = src_surf->get_view();
		eh[2].binding = 2; eh[2].textureView = ctx.dummy_texture_view();
		WGPUBindGroupDescriptor bghd = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
		bghd.layout = ctx.bgl_blur();
		bghd.entryCount = 3;
		bghd.entries = eh;
		WGPUBindGroup bgh = wgpuDeviceCreateBindGroup(ctx.get_device(), &bghd);
		ctx.defer_release(bgh);

		WGPUBindGroupEntry ev[3] = { WGPU_BIND_GROUP_ENTRY_INIT, WGPU_BIND_GROUP_ENTRY_INIT, WGPU_BIND_GROUP_ENTRY_INIT };
		ev[0].binding = 0; ev[0].buffer = ctx.uniform_ring(); ev[0].offset = uv_off; ev[0].size = sizeof(uv);
		ev[1].binding = 1; ev[1].textureView = scratch_h->view;
		ev[2].binding = 2; ev[2].textureView = blend ? scratch_bg->view : ctx.dummy_texture_view();
		WGPUBindGroupDescriptor bgvd = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
		bgvd.layout = ctx.bgl_blur();
		bgvd.entryCount = 3;
		bgvd.entries = ev;
		WGPUBindGroup bgv = wgpuDeviceCreateBindGroup(ctx.get_device(), &bgvd);
		ctx.defer_release(bgv);

		WGPUCommandEncoder encoder = ctx.active_encoder();

		if (blend) {
			WGPUTexelCopyTextureInfo src_i = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
			src_i.texture = dst_surf->get_texture();
			src_i.origin = { static_cast<uint32_t>(dr.minx), static_cast<uint32_t>(dr.miny), 0 };
			WGPUTexelCopyTextureInfo dst_i = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
			dst_i.texture = scratch_bg->texture;
			WGPUExtent3D ext = { dw, dh, 1 };
			wgpuCommandEncoderCopyTextureToTexture(encoder, &src_i, &dst_i, &ext);
		}

		{
			WGPURenderPassColorAttachment att = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
			att.view = scratch_h->view;
			att.loadOp = WGPULoadOp_Load;
			att.storeOp = WGPUStoreOp_Store;
			WGPURenderPassDescriptor rpd = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
			rpd.colorAttachmentCount = 1;
			rpd.colorAttachments = &att;
			WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &rpd);
			wgpuRenderPassEncoderSetPipeline(pass, ctx.pipeline_blur_h());
			wgpuRenderPassEncoderSetBindGroup(pass, 0, bgh, 0, nullptr);
			wgpuRenderPassEncoderSetScissorRect(pass, 0, 0, hw, hh);
			wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
			wgpuRenderPassEncoderEnd(pass);
			wgpuRenderPassEncoderRelease(pass);
		}

		{
			WGPURenderPassColorAttachment att = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
			att.view = dst_surf->get_view();
			att.loadOp = WGPULoadOp_Load;
			att.storeOp = WGPUStoreOp_Store;
			WGPURenderPassDescriptor rpd = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
			rpd.colorAttachmentCount = 1;
			rpd.colorAttachments = &att;
			WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &rpd);
			wgpuRenderPassEncoderSetPipeline(pass, ctx.pipeline_blur_v());
			wgpuRenderPassEncoderSetBindGroup(pass, 0, bgv, 0, nullptr);
			wgpuRenderPassEncoderSetScissorRect(pass,
				static_cast<uint32_t>(dr.minx), static_cast<uint32_t>(dr.miny), dw, dh);
			wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
			wgpuRenderPassEncoderEnd(pass);
			wgpuRenderPassEncoderRelease(pass);
		}

		return true;
	}
};

Task::Token TaskBlurWGPU::token(
	DescReal<TaskBlurWGPU, TaskBlur>("BlurWGPU") );

} // anonymous namespace
