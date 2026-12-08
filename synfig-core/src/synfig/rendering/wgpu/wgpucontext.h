/* === L U L L A B Y ======================================================= */
/*!	\file synfig/rendering/wgpu/wgpucontext.h
**	\brief WebGPU Context: Single-Pass MSAA Contour Batcher, Texture Pool & Ring Buffers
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

#ifndef __SYNFIG_RENDERING_WGPU_CONTEXT_H
#define __SYNFIG_RENDERING_WGPU_CONTEXT_H

#include <cstdint>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include <webgpu/webgpu.h>
#include <webgpu/wgpu.h>

#include <synfig/color.h>
#include <synfig/string.h>
#include <synfig/synfig_export.h>

namespace synfig
{
namespace rendering
{
namespace wgpu
{

inline WGPUStringView str_view(const char* s)
{
	WGPUStringView v = WGPU_STRING_VIEW_INIT;
	v.data = s;
	v.length = s ? std::strlen(s) : 0;
	return v;
}

//! Universal core-spec WebGPU texture format: filterable, renderable, 4x MSAA, HDR-safe.
//! SurfaceWGPU stores PREMULTIPLIED RGBA16Float (r*a, g*a, b*a, a).
constexpr WGPUTextureFormat SURFACE_FORMAT = WGPUTextureFormat_RGBA16Float;
constexpr WGPUTextureFormat DEPTH_STENCIL_FORMAT = WGPUTextureFormat_Depth24PlusStencil8;
constexpr uint32_t CONTOUR_MSAA_SAMPLES = 4;

//! Portable IEEE 754 float32 <-> float16 conversion helpers (clamps overflow to +/-65504).
uint16_t float_to_half(float f);
float half_to_float(uint16_t h);

//! Pack straight Synfig Colors -> premultiplied RGBA16Float; unpack premultiplied RGBA16Float -> straight Colors.
void pack_colors_to_rgba16f(const Color* src, uint16_t* dst, size_t pixel_count);
void unpack_rgba16f_to_colors(const uint16_t* src, Color* dst, size_t pixel_count);

//! Reusable 2D RGBA16Float texture
struct ScratchTexture {
	WGPUTexture texture = nullptr;
	WGPUTextureView view = nullptr;
	uint32_t width = 0;
	uint32_t height = 0;
};

//! Exact-size MSAA color + depth-stencil pair for single-pass direct contour batching
struct DirectMSAATarget {
	WGPUTexture msaa_color = nullptr;
	WGPUTextureView msaa_color_view = nullptr;
	WGPUTexture msaa_stencil = nullptr;
	WGPUTextureView msaa_stencil_view = nullptr;
	uint32_t width = 0;
	uint32_t height = 0;
};

//! Persistent 4x MSAA (or 1x) coverage + depth-stencil target for exotic-blend / invert contours
struct ContourMSAATarget {
	WGPUTexture msaa_color = nullptr;
	WGPUTextureView msaa_color_view = nullptr;
	WGPUTexture resolve_color = nullptr;
	WGPUTextureView resolve_color_view = nullptr;
	WGPUTexture msaa_stencil = nullptr;
	WGPUTextureView msaa_stencil_view = nullptr;
	uint32_t width = 0;
	uint32_t height = 0;
};

class SYNFIG_EXPORT Context
{
public:
	static Context& instance();

	bool initialize();
	void deinitialize();

	bool is_available() const { return initialized_ && device_ != nullptr; }
	bool has_hardware_gpu() const { return is_available() && is_hardware_; }

	const String& get_adapter_name() const { return adapter_name_; }
	const String& get_backend_name() const { return backend_name_; }

	WGPUInstance get_instance() const { return instance_; }
	WGPUAdapter get_adapter() const { return adapter_; }
	WGPUDevice get_device() const { return device_; }
	WGPUQueue get_queue() const { return queue_; }

	std::mutex& mutex() { return mutex_; }

	WGPUSampler sampler_linear() const { return sampler_linear_; }
	WGPUSampler sampler_nearest() const { return sampler_nearest_; }
	WGPUTextureView dummy_texture_view() const { return dummy_view_; }

	// ---- SurfaceWGPU texture pool (zero vkCreateImage/vkDestroyImage per frame!) ----
	ScratchTexture acquire_surface_texture(uint32_t width, uint32_t height);
	void recycle_surface_texture(ScratchTexture tex);

	// ---- Batched command encoding & zero-allocation ring buffers (caller holds mutex()) ----

	//! Ends any active single-pass contour batch and returns the active command encoder.
	WGPUCommandEncoder active_encoder();

	bool has_pending_commands() const { return active_encoder_ != nullptr || active_contour_pass_ != nullptr; }

	//! Uploads staged ring buffers and submits all batched passes in ONE wgpuQueueSubmit().
	void flush();

	//! Single-pass batched contour rendering onto dst_tex/dst_view (all consecutive BLEND_COMPOSITE
	//! contours share ONE single 4x MSAA render pass and ONE single hardware resolve!).
	WGPURenderPassEncoder begin_or_continue_contour_pass(
		WGPUTexture dst_tex,
		WGPUTextureView dst_view,
		uint32_t width,
		uint32_t height,
		bool use_msaa,
		bool load_existing_bg);
	void end_contour_pass();

	//! Staging ring buffers (auto-flush if ring would overflow; call BEFORE active_encoder / contour_pass)
	uint32_t stage_uniform(const void* data, size_t size);
	WGPUBuffer uniform_ring() const { return uniform_ring_; }

	uint64_t stage_vertices(const float* data, size_t float_count);
	WGPUBuffer vertex_ring() const { return vertex_ring_; }

	void defer_release(WGPUBindGroup bg);

	//! Persistent monotonically-grown scratch textures (slot 0 = bg snapshot, 1 = blur H, 2 = src snapshot)
	const ScratchTexture* ensure_scratch(int slot, uint32_t width, uint32_t height);

	//! Persistent coverage targets for exotic-blend / invert contour fallback
	const ContourMSAATarget* ensure_contour_msaa(uint32_t width, uint32_t height);
	const ContourMSAATarget* ensure_contour_1x(uint32_t width, uint32_t height);

	//! Persistent dynamic-offset bind groups (0 bind group allocs per contour!)
	WGPUBindGroup contour_bind_group() const { return contour_bg_; }
	WGPUBindGroup contour_composite_bind_group(bool use_msaa, bool do_blend);

	//! Pipelines
	WGPURenderPipeline pipeline_blend() const { return pipeline_blend_; }
	WGPUBindGroupLayout bgl_blend() const { return bgl_blend_; }

	WGPURenderPipeline pipeline_affine() const { return pipeline_affine_; }
	WGPUBindGroupLayout bgl_affine() const { return bgl_affine_; }

	WGPURenderPipeline pipeline_blur_h() const { return pipeline_blur_h_; }
	WGPURenderPipeline pipeline_blur_v() const { return pipeline_blur_v_; }
	WGPUBindGroupLayout bgl_blur() const { return bgl_blur_; }

	WGPURenderPipeline pipeline_colormatrix() const { return pipeline_colormatrix_; }
	WGPUBindGroupLayout bgl_colormatrix() const { return bgl_colormatrix_; }

	WGPURenderPipeline pipeline_gamma() const { return pipeline_gamma_; }
	WGPUBindGroupLayout bgl_gamma() const { return bgl_gamma_; }

	WGPURenderPipeline pipeline_contour_stencil_nonzero(bool msaa) const
		{ return msaa ? pipeline_contour_stencil_nz_msaa_ : pipeline_contour_stencil_nz_1x_; }
	WGPURenderPipeline pipeline_contour_stencil_evenodd(bool msaa) const
		{ return msaa ? pipeline_contour_stencil_eo_msaa_ : pipeline_contour_stencil_eo_1x_; }
	WGPURenderPipeline pipeline_contour_cover(bool msaa, bool invert) const
		{ return msaa ? (invert ? pipeline_contour_cover_inv_msaa_ : pipeline_contour_cover_msaa_)
		              : (invert ? pipeline_contour_cover_inv_1x_ : pipeline_contour_cover_1x_); }
	WGPURenderPipeline pipeline_contour_direct_cover(bool msaa) const
		{ return msaa ? pipeline_contour_direct_cover_msaa_ : pipeline_contour_direct_cover_1x_; }
	WGPUBindGroupLayout bgl_contour() const { return bgl_contour_; }

	WGPURenderPipeline pipeline_contour_composite() const { return pipeline_contour_composite_; }
	WGPUBindGroupLayout bgl_contour_composite() const { return bgl_contour_composite_; }

	bool readback_texture(WGPUTexture texture, uint32_t width, uint32_t height, Color* dest);
	bool upload_texture(WGPUTexture texture, uint32_t width, uint32_t height, const Color* src);
	void clear_texture(WGPUTextureView view);

private:
	static constexpr size_t UNIFORM_RING_BYTES = 4 * 1024 * 1024;
	static constexpr size_t VERTEX_RING_BYTES  = 8 * 1024 * 1024;
	static constexpr size_t UNIFORM_ALIGN      = 256;

	Context() = default;
	~Context();
	Context(const Context&) = delete;
	Context& operator=(const Context&) = delete;

	bool create_pipelines();
	void destroy_pipelines();
	void destroy_contour_target(ContourMSAATarget& target);
	void destroy_direct_msaa(DirectMSAATarget& target);
	void destroy_scratch(ScratchTexture& s);
	const DirectMSAATarget* ensure_direct_msaa(uint32_t width, uint32_t height, bool use_msaa);
	WGPUShaderModule create_shader_module(const char* wgsl, const char* label);

	std::mutex mutex_;
	bool attempted_ = false;
	bool initialized_ = false;
	bool is_hardware_ = false;

	String adapter_name_;
	String backend_name_;

	WGPUInstance instance_ = nullptr;
	WGPUAdapter adapter_ = nullptr;
	WGPUDevice device_ = nullptr;
	WGPUQueue queue_ = nullptr;

	WGPUSampler sampler_linear_ = nullptr;
	WGPUSampler sampler_nearest_ = nullptr;

	WGPUTexture dummy_tex_ = nullptr;
	WGPUTextureView dummy_view_ = nullptr;

	// Command batcher & ring buffers
	WGPUCommandEncoder active_encoder_ = nullptr;
	WGPURenderPassEncoder active_contour_pass_ = nullptr;
	WGPUTexture active_contour_dst_ = nullptr;
	uint32_t active_contour_w_ = 0;
	uint32_t active_contour_h_ = 0;
	bool active_contour_msaa_ = false;

	WGPUBuffer uniform_ring_ = nullptr;
	WGPUBuffer vertex_ring_ = nullptr;
	std::vector<uint8_t> cpu_uniform_data_;
	size_t cpu_uniform_pos_ = 0;
	std::vector<uint8_t> cpu_vertex_data_;
	size_t cpu_vertex_pos_ = 0;
	std::vector<WGPUBindGroup> deferred_bind_groups_;

	// Recycled SurfaceWGPU textures (avoid per-frame vkCreateImage / vkDestroyImage)
	std::vector<ScratchTexture> surface_tex_pool_;
	std::vector<ScratchTexture> deferred_recycled_surfaces_;

	// Reusable readback staging buffer
	WGPUBuffer readback_buf_ = nullptr;
	uint64_t readback_buf_size_ = 0;

	// Exact-size MSAA / 1x stencil targets for direct single-pass contour batching
	std::map<uint64_t, DirectMSAATarget> direct_msaa_cache_;
	std::map<uint64_t, DirectMSAATarget> direct_1x_cache_;
	size_t direct_cache_bytes_ = 0;

	// Persistent scratch slots (0 = bg snapshot, 1 = blur H temp, 2 = src snapshot)
	ScratchTexture scratches_[3];
	ContourMSAATarget contour_msaa_;
	ContourMSAATarget contour_1x_;

	// Cached pipelines & bind group layouts
	WGPUBindGroupLayout bgl_blend_ = nullptr;
	WGPURenderPipeline pipeline_blend_ = nullptr;

	WGPUBindGroupLayout bgl_affine_ = nullptr;
	WGPURenderPipeline pipeline_affine_ = nullptr;

	WGPUBindGroupLayout bgl_blur_ = nullptr;
	WGPURenderPipeline pipeline_blur_h_ = nullptr;
	WGPURenderPipeline pipeline_blur_v_ = nullptr;

	WGPUBindGroupLayout bgl_colormatrix_ = nullptr;
	WGPURenderPipeline pipeline_colormatrix_ = nullptr;

	WGPUBindGroupLayout bgl_gamma_ = nullptr;
	WGPURenderPipeline pipeline_gamma_ = nullptr;

	WGPUBindGroupLayout bgl_blit_ = nullptr;
	WGPURenderPipeline pipeline_blit_msaa_ = nullptr;
	WGPURenderPipeline pipeline_blit_1x_ = nullptr;

	WGPUBindGroupLayout bgl_contour_ = nullptr;
	WGPUBindGroup contour_bg_ = nullptr;
	WGPURenderPipeline pipeline_contour_stencil_nz_msaa_ = nullptr;
	WGPURenderPipeline pipeline_contour_stencil_eo_msaa_ = nullptr;
	WGPURenderPipeline pipeline_contour_cover_msaa_ = nullptr;
	WGPURenderPipeline pipeline_contour_cover_inv_msaa_ = nullptr;
	WGPURenderPipeline pipeline_contour_direct_cover_msaa_ = nullptr;
	WGPURenderPipeline pipeline_contour_stencil_nz_1x_ = nullptr;
	WGPURenderPipeline pipeline_contour_stencil_eo_1x_ = nullptr;
	WGPURenderPipeline pipeline_contour_cover_1x_ = nullptr;
	WGPURenderPipeline pipeline_contour_cover_inv_1x_ = nullptr;
	WGPURenderPipeline pipeline_contour_direct_cover_1x_ = nullptr;

	WGPUBindGroupLayout bgl_contour_composite_ = nullptr;
	WGPURenderPipeline pipeline_contour_composite_ = nullptr;
	WGPUBindGroup contour_comp_bg_[4] = { nullptr, nullptr, nullptr, nullptr };
};

} /* end namespace wgpu */
} /* end namespace rendering */
} /* end namespace synfig */

#endif /* __SYNFIG_RENDERING_WGPU_CONTEXT_H */
