/* === L U L L A B Y ======================================================= */
/*!	\file synfig/rendering/wgpu/task/taskcontourwgpu.cpp
**	\brief TaskContourWGPU (Single-Pass Batched 4x MSAA Stencil-then-Cover Vector Rasterizer)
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

#include <cmath>
#include <vector>

#include "../../common/task/taskcontour.h"
#include "../../common/task/taskblend.h"
#include "../wgpupipelines.h"
#include "taskwgpu.h"

#endif

using namespace synfig;
using namespace rendering;

namespace {

inline void emit_tri(std::vector<float>& verts, const Vector& anchor, const Vector& a, const Vector& b)
{
	verts.push_back(static_cast<float>(anchor[0]));
	verts.push_back(static_cast<float>(anchor[1]));
	verts.push_back(static_cast<float>(a[0]));
	verts.push_back(static_cast<float>(a[1]));
	verts.push_back(static_cast<float>(b[0]));
	verts.push_back(static_cast<float>(b[1]));
}

void flatten_conic(
	std::vector<float>& verts,
	const Vector& anchor,
	const Vector& p0, const Vector& p1, const Vector& p2,
	double tol_sq, int depth)
{
	const Vector mid = (p0 + p2) * 0.5;
	const Vector diff = p1 - mid;
	if (depth >= 8 || diff.mag_squared() <= tol_sq) {
		emit_tri(verts, anchor, p0, p2);
		return;
	}
	const Vector q0 = (p0 + p1) * 0.5;
	const Vector q1 = (p1 + p2) * 0.5;
	const Vector r0 = (q0 + q1) * 0.5;
	flatten_conic(verts, anchor, p0, q0, r0, tol_sq, depth + 1);
	flatten_conic(verts, anchor, r0, q1, p2, tol_sq, depth + 1);
}

void flatten_cubic(
	std::vector<float>& verts,
	const Vector& anchor,
	const Vector& p0, const Vector& p1, const Vector& p2, const Vector& p3,
	double tol_sq, int depth)
{
	const Vector chord = p3 - p0;
	const double len2 = chord.mag_squared();
	double err2 = 0.0;
	if (len2 > 1e-12) {
		const double d1 = (p1[0] - p0[0]) * chord[1] - (p1[1] - p0[1]) * chord[0];
		const double d2 = (p2[0] - p0[0]) * chord[1] - (p2[1] - p0[1]) * chord[0];
		err2 = std::max(d1 * d1, d2 * d2) / len2;
	} else {
		err2 = std::max((p1 - p0).mag_squared(), (p2 - p0).mag_squared());
	}

	if (depth >= 8 || err2 <= tol_sq) {
		emit_tri(verts, anchor, p0, p3);
		return;
	}

	const Vector p01 = (p0 + p1) * 0.5;
	const Vector p12 = (p1 + p2) * 0.5;
	const Vector p23 = (p2 + p3) * 0.5;
	const Vector p012 = (p01 + p12) * 0.5;
	const Vector p123 = (p12 + p23) * 0.5;
	const Vector mid = (p012 + p123) * 0.5;
	flatten_cubic(verts, anchor, p0, p01, p012, mid, tol_sq, depth + 1);
	flatten_cubic(verts, anchor, mid, p123, p23, p3, tol_sq, depth + 1);
}

void build_contour_fan_vertices(
	const Contour::ChunkList& chunks,
	const Matrix& matrix,
	double detail,
	std::vector<float>& verts)
{
	verts.clear();
	verts.reserve(chunks.size() * 12);
	const double tol = std::max(0.15, 0.25 * detail);
	const double tol_sq = tol * tol;

	bool has_subpath = false;
	Vector start(0, 0), cur(0, 0), anchor(0, 0);

	auto close_subpath = [&]() {
		if (has_subpath) {
			if ((cur - start).mag_squared() > 1e-12)
				emit_tri(verts, anchor, cur, start);
			has_subpath = false;
		}
	};

	for (const Contour::Chunk& c : chunks) {
		switch (c.type) {
		case Contour::CLOSE:
			close_subpath();
			break;
		case Contour::MOVE: {
			close_subpath();
			start = matrix.get_transformed(c.p1);
			cur = start;
			anchor = start;
			has_subpath = true;
			break;
		}
		case Contour::LINE: {
			const Vector p1 = matrix.get_transformed(c.p1);
			if (!has_subpath) {
				start = cur = anchor = p1;
				has_subpath = true;
			} else {
				emit_tri(verts, anchor, cur, p1);
				cur = p1;
			}
			break;
		}
		case Contour::CONIC: {
			const Vector p1 = matrix.get_transformed(c.p1);
			const Vector pp0 = matrix.get_transformed(c.pp0);
			if (!has_subpath) {
				start = cur = anchor = p1;
				has_subpath = true;
			} else {
				flatten_conic(verts, anchor, cur, pp0, p1, tol_sq, 0);
				cur = p1;
			}
			break;
		}
		case Contour::CUBIC: {
			const Vector p1 = matrix.get_transformed(c.p1);
			const Vector pp0 = matrix.get_transformed(c.pp0);
			const Vector pp1 = matrix.get_transformed(c.pp1);
			if (!has_subpath) {
				start = cur = anchor = p1;
				has_subpath = true;
			} else {
				flatten_cubic(verts, anchor, cur, pp0, pp1, p1, tol_sq, 0);
				cur = p1;
			}
			break;
		}
		default:
			break;
		}
	}
	close_subpath();
}

class TaskContourWGPU: public TaskContour,
                       public TaskWGPU,
                       public TaskInterfaceBlendToTarget
{
public:
	typedef etl::handle<TaskContourWGPU> Handle;
	static Token token;
	virtual Token::Handle get_token() const { return token.handle(); }

	virtual void on_target_set_as_source() {
		Task::Handle &subtask = sub_task(0);
		if ( subtask
		  && subtask->target_surface == target_surface
		  && !Color::is_straight(blend_method) )
		{
			trunc_by_bounds();
			subtask->source_rect = source_rect;
			subtask->target_rect = target_rect;
		}
	}

	virtual Color::BlendMethodFlags get_supported_blend_methods() const
		{ return Color::BLEND_METHODS_ALL & ~Color::BLEND_METHODS_STRAIGHT; }

	virtual bool run(RunParams&) const {
		if (!is_valid()) return true;
		if (!contour) return false;

		wgpu::Context& ctx = wgpu::Context::instance();
		if (!ctx.initialize()) return false;

		LockWrite ldst(this);
		if (!ldst) return false;
		SurfaceWGPU* dst_surf = ldst.cast_handle().get();
		if (!dst_surf || !dst_surf->get_texture()) return false;

		const uint32_t dst_w = static_cast<uint32_t>(dst_surf->get_width());
		const uint32_t dst_h = static_cast<uint32_t>(dst_surf->get_height());
		RectInt r = target_rect;
		rect_set_intersect(r, r, RectInt(0, 0, static_cast<int>(dst_w), static_cast<int>(dst_h)));
		if (!r.valid()) return true;

		const Vector ppu = get_pixels_per_unit();
		Matrix bounds_transformation;
		bounds_transformation.m00 = ppu[0];
		bounds_transformation.m11 = ppu[1];
		bounds_transformation.m20 = target_rect.minx - ppu[0] * source_rect.minx;
		bounds_transformation.m21 = target_rect.miny - ppu[1] * source_rect.miny;

		const Matrix matrix = bounds_transformation * transformation->matrix;

		thread_local std::vector<float> verts;
		build_contour_fan_vertices(contour->get_chunks(), matrix, detail, verts);

		if (verts.empty() && !contour->invert)
			return true;

		const uint32_t rw = static_cast<uint32_t>(r.get_width());
		const uint32_t rh = static_cast<uint32_t>(r.get_height());
		const bool use_msaa = (allow_antialias && contour->antialias);

		// Fast single-pass batched path: BLEND_COMPOSITE (or unblended) and !invert
		// Shares ONE 4x MSAA render pass across hundreds of consecutive contours with ZERO
		// per-contour texture copies, ZERO per-contour resolves, and auto-clearing stencil!
		const float eff_a = static_cast<float>(contour->color.get_a() * (blend ? amount : 1.0));
		const bool can_direct_batch =
			!contour->invert &&
			(!blend || blend_method == Color::BLEND_COMPOSITE) &&
			eff_a >= 0.0f && eff_a <= 1.0f;

		std::lock_guard<std::mutex> lock(ctx.mutex());

		if (can_direct_batch) {
			if (eff_a <= 1e-6f || verts.empty())
				return true;

			wgpu::ContourUniforms cu = {};
			cu.origin_x = 0.0f;
			cu.origin_y = 0.0f;
			cu.inv_width = 1.0f / static_cast<float>(dst_w);
			cu.inv_height = 1.0f / static_cast<float>(dst_h);
			cu.quad_minx = static_cast<float>(r.minx);
			cu.quad_miny = static_cast<float>(r.miny);
			cu.quad_maxx = static_cast<float>(r.maxx);
			cu.quad_maxy = static_cast<float>(r.maxy);
			cu.premul_r = contour->color.get_r() * eff_a;
			cu.premul_g = contour->color.get_g() * eff_a;
			cu.premul_b = contour->color.get_b() * eff_a;
			cu.premul_a = eff_a;

			const uint64_t vb_bytes = verts.size() * sizeof(float);
			const uint64_t vb_off = ctx.stage_vertices(verts.data(), verts.size());
			const uint32_t cu_off = ctx.stage_uniform(&cu, sizeof(cu));

			WGPURenderPassEncoder pass = ctx.begin_or_continue_contour_pass(
				dst_surf->get_texture(), dst_surf->get_view(), dst_w, dst_h, use_msaa, blend);
			if (!pass) return false;

			wgpuRenderPassEncoderSetScissorRect(pass,
				static_cast<uint32_t>(r.minx), static_cast<uint32_t>(r.miny), rw, rh);
			wgpuRenderPassEncoderSetBindGroup(pass, 0, ctx.contour_bind_group(), 1, &cu_off);

			WGPURenderPipeline spipe = (contour->winding_style == Contour::WINDING_EVEN_ODD)
				? ctx.pipeline_contour_stencil_evenodd(use_msaa)
				: ctx.pipeline_contour_stencil_nonzero(use_msaa);
			wgpuRenderPassEncoderSetPipeline(pass, spipe);
			wgpuRenderPassEncoderSetVertexBuffer(pass, 0, ctx.vertex_ring(), vb_off, vb_bytes);
			wgpuRenderPassEncoderDraw(pass, static_cast<uint32_t>(verts.size() / 2), 1, 0, 0);

			wgpuRenderPassEncoderSetPipeline(pass, ctx.pipeline_contour_direct_cover(use_msaa));
			wgpuRenderPassEncoderSetStencilReference(pass, 0u);
			wgpuRenderPassEncoderDraw(pass, 6, 1, 0, 0);
			return true;
		}

		// General path for invert=true or non-composite blend modes (Multiply, Overlay, etc.)
		ctx.end_contour_pass();

		const wgpu::ContourMSAATarget* cov_target =
			use_msaa ? ctx.ensure_contour_msaa(rw, rh) : ctx.ensure_contour_1x(rw, rh);
		if (!cov_target) return false;

		const wgpu::ScratchTexture* scratch_bg = nullptr;
		if (blend) {
			scratch_bg = ctx.ensure_scratch(0, rw, rh);
			if (!scratch_bg) return false;
		}

		wgpu::ContourUniforms cu = {};
		cu.origin_x = static_cast<float>(r.minx);
		cu.origin_y = static_cast<float>(r.miny);
		cu.inv_width = 1.0f / static_cast<float>(cov_target->width);
		cu.inv_height = 1.0f / static_cast<float>(cov_target->height);

		wgpu::ContourCompositeUniforms comp_u = {};
		comp_u.color_r = contour->color.get_r();
		comp_u.color_g = contour->color.get_g();
		comp_u.color_b = contour->color.get_b();
		comp_u.color_a = contour->color.get_a();
		comp_u.amount = blend ? static_cast<float>(amount) : 1.0f;
		comp_u.dst_origin_x = r.minx;
		comp_u.dst_origin_y = r.miny;
		comp_u.do_blend = blend ? 1 : 0;
		comp_u.blend_method = blend ? static_cast<int32_t>(blend_method) : static_cast<int32_t>(Color::BLEND_COMPOSITE);

		uint64_t vb_off = 0;
		const uint64_t vb_bytes = verts.size() * sizeof(float);
		if (!verts.empty()) {
			vb_off = ctx.stage_vertices(verts.data(), verts.size());
		}
		const uint32_t cu_off = ctx.stage_uniform(&cu, sizeof(cu));
		const uint32_t comp_off = ctx.stage_uniform(&comp_u, sizeof(comp_u));

		WGPUBindGroup comp_bg = ctx.contour_composite_bind_group(use_msaa, blend);
		if (!comp_bg) return false;

		WGPUCommandEncoder encoder = ctx.active_encoder();

		if (blend) {
			WGPUTexelCopyTextureInfo src_i = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
			src_i.texture = dst_surf->get_texture();
			src_i.origin = { static_cast<uint32_t>(r.minx), static_cast<uint32_t>(r.miny), 0 };
			WGPUTexelCopyTextureInfo dst_i = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
			dst_i.texture = scratch_bg->texture;
			WGPUExtent3D ext = { rw, rh, 1 };
			wgpuCommandEncoderCopyTextureToTexture(encoder, &src_i, &dst_i, &ext);
		}

		{
			WGPURenderPassColorAttachment catt = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
			if (use_msaa) {
				catt.view = cov_target->msaa_color_view;
				catt.resolveTarget = cov_target->resolve_color_view;
			} else {
				catt.view = cov_target->resolve_color_view;
			}
			catt.loadOp = WGPULoadOp_Clear;
			catt.storeOp = WGPUStoreOp_Store;
			catt.clearValue = { 0.0, 0.0, 0.0, 0.0 };

			WGPURenderPassDepthStencilAttachment dsatt = WGPU_RENDER_PASS_DEPTH_STENCIL_ATTACHMENT_INIT;
			dsatt.view = cov_target->msaa_stencil_view;
			dsatt.depthLoadOp = WGPULoadOp_Clear;
			dsatt.depthStoreOp = WGPUStoreOp_Discard;
			dsatt.depthClearValue = 1.0f;
			dsatt.stencilLoadOp = WGPULoadOp_Clear;
			dsatt.stencilStoreOp = WGPUStoreOp_Discard;
			dsatt.stencilClearValue = 0u;

			WGPURenderPassDescriptor rpd = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
			rpd.colorAttachmentCount = 1;
			rpd.colorAttachments = &catt;
			rpd.depthStencilAttachment = &dsatt;

			WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &rpd);
			wgpuRenderPassEncoderSetScissorRect(pass, 0, 0, rw, rh);
			wgpuRenderPassEncoderSetBindGroup(pass, 0, ctx.contour_bind_group(), 1, &cu_off);

			if (vb_bytes > 0) {
				WGPURenderPipeline spipe = (contour->winding_style == Contour::WINDING_EVEN_ODD)
					? ctx.pipeline_contour_stencil_evenodd(use_msaa)
					: ctx.pipeline_contour_stencil_nonzero(use_msaa);
				wgpuRenderPassEncoderSetPipeline(pass, spipe);
				wgpuRenderPassEncoderSetVertexBuffer(pass, 0, ctx.vertex_ring(), vb_off, vb_bytes);
				wgpuRenderPassEncoderDraw(pass, static_cast<uint32_t>(verts.size() / 2), 1, 0, 0);
			}

			wgpuRenderPassEncoderSetPipeline(pass, ctx.pipeline_contour_cover(use_msaa, contour->invert));
			wgpuRenderPassEncoderSetStencilReference(pass, 0u);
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
			wgpuRenderPassEncoderSetPipeline(pass, ctx.pipeline_contour_composite());
			wgpuRenderPassEncoderSetBindGroup(pass, 0, comp_bg, 1, &comp_off);
			wgpuRenderPassEncoderSetScissorRect(pass,
				static_cast<uint32_t>(r.minx), static_cast<uint32_t>(r.miny), rw, rh);
			wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
			wgpuRenderPassEncoderEnd(pass);
			wgpuRenderPassEncoderRelease(pass);
		}

		return true;
	}
};

Task::Token TaskContourWGPU::token(
	DescReal<TaskContourWGPU, TaskContour>("ContourWGPU") );

} // anonymous namespace
