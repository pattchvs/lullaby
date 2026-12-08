/* === L U L L A B Y ======================================================= */
/*!	\file synfig/rendering/wgpu/wgpucontext.cpp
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

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include <synfig/general.h>

#include "wgpucontext.h"
#include "wgpupipelines.h"

#endif

namespace synfig
{
namespace rendering
{
namespace wgpu
{

// ---- Portable IEEE 754 float32 <-> float16 codec (Premultiplied RGBA16F) ----

uint16_t
float_to_half(float f)
{
	if (!std::isfinite(f))
		return std::signbit(f) ? 0xFBFFu : 0x7BFFu;
	if (f > 65504.0f) return 0x7BFFu;
	if (f < -65504.0f) return 0xFBFFu;

	uint32_t bits = 0;
	std::memcpy(&bits, &f, sizeof(bits));
	const uint32_t sign = (bits >> 16) & 0x8000u;
	int32_t exp = static_cast<int32_t>((bits >> 23) & 0xFFu) - 127 + 15;
	uint32_t mant = bits & 0x007FFFFFu;

	if (exp <= 0) {
		if (exp < -10)
			return static_cast<uint16_t>(sign);
		mant = (mant | 0x00800000u) >> (1 - exp);
		if (mant & 0x00001000u)
			mant += 0x00002000u;
		return static_cast<uint16_t>(sign | (mant >> 13));
	}
	if (exp >= 31)
		return static_cast<uint16_t>(sign | 0x7BFFu);

	if (mant & 0x00001000u) {
		mant += 0x00002000u;
		if (mant & 0x00800000u) {
			mant = 0;
			++exp;
			if (exp >= 31)
				return static_cast<uint16_t>(sign | 0x7BFFu);
		}
	}
	return static_cast<uint16_t>(sign | (static_cast<uint32_t>(exp) << 10) | (mant >> 13));
}

float
half_to_float(uint16_t h)
{
	const uint32_t sign = static_cast<uint32_t>(h & 0x8000u) << 16;
	uint32_t exp = (h >> 10) & 0x1Fu;
	uint32_t mant = h & 0x03FFu;
	uint32_t bits = 0;

	if (exp == 0) {
		if (mant == 0) {
			bits = sign;
		} else {
			exp = 127 - 14;
			while ((mant & 0x0400u) == 0) {
				mant <<= 1;
				--exp;
			}
			mant &= 0x03FFu;
			bits = sign | (exp << 23) | (mant << 13);
		}
	} else if (exp == 31) {
		bits = sign | 0x7F800000u | (mant << 13);
	} else {
		bits = sign | ((exp - 15 + 127) << 23) | (mant << 13);
	}

	float out = 0.0f;
	std::memcpy(&out, &bits, sizeof(out));
	return out;
}

void
pack_colors_to_rgba16f(const Color* src, uint16_t* dst, size_t pixel_count)
{
	for (size_t i = 0; i < pixel_count; ++i) {
		const float a = src[i].get_a();
		dst[i * 4 + 0] = float_to_half(src[i].get_r() * a);
		dst[i * 4 + 1] = float_to_half(src[i].get_g() * a);
		dst[i * 4 + 2] = float_to_half(src[i].get_b() * a);
		dst[i * 4 + 3] = float_to_half(a);
	}
}

void
unpack_rgba16f_to_colors(const uint16_t* src, Color* dst, size_t pixel_count)
{
	for (size_t i = 0; i < pixel_count; ++i) {
		const float a = half_to_float(src[i * 4 + 3]);
		if (std::fabs(a) > 1e-6f) {
			const float inv_a = 1.0f / a;
			dst[i] = Color(
				half_to_float(src[i * 4 + 0]) * inv_a,
				half_to_float(src[i * 4 + 1]) * inv_a,
				half_to_float(src[i * 4 + 2]) * inv_a,
				a);
		} else {
			dst[i] = Color::alpha();
		}
	}
}

// ---- Callbacks -------------------------------------------------------------

namespace {

struct AdapterRequestResult {
	WGPUAdapter adapter = nullptr;
	bool done = false;
};

void on_adapter_request(
	WGPURequestAdapterStatus status,
	WGPUAdapter adapter,
	WGPUStringView message,
	void* userdata1,
	void*)
{
	auto* res = static_cast<AdapterRequestResult*>(userdata1);
	if (status == WGPURequestAdapterStatus_Success && adapter) {
		res->adapter = adapter;
	} else if (message.data && message.length > 0) {
		synfig::info("WebGPU adapter request note: %.*s", static_cast<int>(message.length), message.data);
	}
	res->done = true;
}

struct DeviceRequestResult {
	WGPUDevice device = nullptr;
	bool done = false;
};

void on_device_request(
	WGPURequestDeviceStatus status,
	WGPUDevice device,
	WGPUStringView message,
	void* userdata1,
	void*)
{
	auto* res = static_cast<DeviceRequestResult*>(userdata1);
	if (status == WGPURequestDeviceStatus_Success && device) {
		res->device = device;
	} else if (message.data && message.length > 0) {
		synfig::warning("WebGPU device request failed: %.*s", static_cast<int>(message.length), message.data);
	}
	res->done = true;
}

void on_uncaptured_error(
	WGPUDevice const*,
	WGPUErrorType type,
	WGPUStringView message,
	void*,
	void*)
{
	synfig::warning("WebGPU uncaptured error (%d): %.*s",
		static_cast<int>(type),
		static_cast<int>(message.length),
		message.data ? message.data : "");
}

struct BufferMapResult {
	WGPUMapAsyncStatus status = WGPUMapAsyncStatus_Error;
	bool done = false;
};

void on_buffer_mapped(
	WGPUMapAsyncStatus status,
	WGPUStringView,
	void* userdata1,
	void*)
{
	auto* res = static_cast<BufferMapResult*>(userdata1);
	res->status = status;
	res->done = true;
}

const char* backend_type_name(WGPUBackendType t)
{
	switch (t) {
	case WGPUBackendType_Metal:    return "Metal";
	case WGPUBackendType_D3D12:    return "D3D12";
	case WGPUBackendType_Vulkan:   return "Vulkan";
	case WGPUBackendType_D3D11:    return "D3D11";
	case WGPUBackendType_OpenGL:   return "OpenGL";
	case WGPUBackendType_OpenGLES: return "OpenGLES";
	default:                       return "Unknown";
	}
}

WGPUBindGroupLayoutEntry make_uniform_bgl_entry(uint32_t binding, WGPUShaderStage vis, bool dynamic_offset = false)
{
	WGPUBindGroupLayoutEntry e = WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT;
	e.binding = binding;
	e.visibility = vis;
	e.buffer.type = WGPUBufferBindingType_Uniform;
	e.buffer.hasDynamicOffset = dynamic_offset ? WGPU_TRUE : WGPU_FALSE;
	return e;
}

WGPUBindGroupLayoutEntry make_texture_bgl_entry(uint32_t binding)
{
	WGPUBindGroupLayoutEntry e = WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT;
	e.binding = binding;
	e.visibility = WGPUShaderStage_Fragment;
	e.texture.sampleType = WGPUTextureSampleType_Float;
	e.texture.viewDimension = WGPUTextureViewDimension_2D;
	return e;
}

inline uint64_t size_key(uint32_t w, uint32_t h)
{
	return (static_cast<uint64_t>(w) << 32) | static_cast<uint64_t>(h);
}

} // anonymous namespace

// ---- Context implementation ------------------------------------------------

Context&
Context::instance()
{
	static Context ctx;
	return ctx;
}

Context::~Context()
{
	deinitialize();
}

bool
Context::initialize()
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (initialized_)
		return device_ != nullptr;
	if (attempted_)
		return false;
	attempted_ = true;

	const char* disable_env = std::getenv("LULLABY_DISABLE_WGPU");
	if (disable_env && disable_env[0] == '1') {
		synfig::info("WebGPU backend disabled via LULLABY_DISABLE_WGPU=1");
		return false;
	}

	WGPUInstanceDescriptor inst_desc = WGPU_INSTANCE_DESCRIPTOR_INIT;
	instance_ = wgpuCreateInstance(&inst_desc);
	if (!instance_) {
		synfig::warning("WebGPU: wgpuCreateInstance failed");
		return false;
	}

	AdapterRequestResult adapter_res;
	for (int attempt = 0; attempt < 2 && !adapter_res.adapter; ++attempt) {
		adapter_res = AdapterRequestResult{};
		WGPURequestAdapterOptions opts = WGPU_REQUEST_ADAPTER_OPTIONS_INIT;
		opts.powerPreference = WGPUPowerPreference_HighPerformance;
		opts.forceFallbackAdapter = (attempt == 1) ? WGPU_TRUE : WGPU_FALSE;

		WGPURequestAdapterCallbackInfo cb = WGPU_REQUEST_ADAPTER_CALLBACK_INFO_INIT;
		cb.mode = WGPUCallbackMode_AllowSpontaneous;
		cb.callback = &on_adapter_request;
		cb.userdata1 = &adapter_res;

		wgpuInstanceRequestAdapter(instance_, &opts, cb);
	}

	if (!adapter_res.adapter) {
		synfig::info("WebGPU: no compatible GPU or fallback adapter found; using software renderer.");
		wgpuInstanceRelease(instance_);
		instance_ = nullptr;
		return false;
	}
	adapter_ = adapter_res.adapter;

	WGPUAdapterInfo info = WGPU_ADAPTER_INFO_INIT;
	wgpuAdapterGetInfo(adapter_, &info);
	if (info.device.data && info.device.length > 0)
		adapter_name_.assign(info.device.data, info.device.length);
	else
		adapter_name_ = "WebGPU Adapter";
	backend_name_ = backend_type_name(info.backendType);
	is_hardware_ = (info.adapterType == WGPUAdapterType_DiscreteGPU ||
	                info.adapterType == WGPUAdapterType_IntegratedGPU);
	wgpuAdapterInfoFreeMembers(info);

	DeviceRequestResult dev_res;
	WGPUDeviceDescriptor dev_desc = WGPU_DEVICE_DESCRIPTOR_INIT;
	dev_desc.label = str_view("Lullaby WebGPU Device");
	dev_desc.uncapturedErrorCallbackInfo.callback = &on_uncaptured_error;

	WGPURequestDeviceCallbackInfo dev_cb = WGPU_REQUEST_DEVICE_CALLBACK_INFO_INIT;
	dev_cb.mode = WGPUCallbackMode_AllowSpontaneous;
	dev_cb.callback = &on_device_request;
	dev_cb.userdata1 = &dev_res;

	wgpuAdapterRequestDevice(adapter_, &dev_desc, dev_cb);
	if (!dev_res.device) {
		synfig::warning("WebGPU: failed to create logical device on %s (%s)",
			adapter_name_.c_str(), backend_name_.c_str());
		wgpuAdapterRelease(adapter_);
		wgpuInstanceRelease(instance_);
		adapter_ = nullptr;
		instance_ = nullptr;
		return false;
	}
	device_ = dev_res.device;
	queue_ = wgpuDeviceGetQueue(device_);

	// Ring buffers
	{
		WGPUBufferDescriptor ub = WGPU_BUFFER_DESCRIPTOR_INIT;
		ub.label = str_view("LullabyUniformRing");
		ub.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
		ub.size = UNIFORM_RING_BYTES;
		uniform_ring_ = wgpuDeviceCreateBuffer(device_, &ub);
		cpu_uniform_data_.resize(UNIFORM_RING_BYTES);
		cpu_uniform_pos_ = 0;

		WGPUBufferDescriptor vb = WGPU_BUFFER_DESCRIPTOR_INIT;
		vb.label = str_view("LullabyVertexRing");
		vb.usage = WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst;
		vb.size = VERTEX_RING_BYTES;
		vertex_ring_ = wgpuDeviceCreateBuffer(device_, &vb);
		cpu_vertex_data_.resize(VERTEX_RING_BYTES);
		cpu_vertex_pos_ = 0;
	}

	// Samplers
	{
		WGPUSamplerDescriptor sdesc = WGPU_SAMPLER_DESCRIPTOR_INIT;
		sdesc.addressModeU = WGPUAddressMode_ClampToEdge;
		sdesc.addressModeV = WGPUAddressMode_ClampToEdge;
		sdesc.addressModeW = WGPUAddressMode_ClampToEdge;
		sdesc.magFilter = WGPUFilterMode_Linear;
		sdesc.minFilter = WGPUFilterMode_Linear;
		sdesc.mipmapFilter = WGPUMipmapFilterMode_Nearest;
		sampler_linear_ = wgpuDeviceCreateSampler(device_, &sdesc);

		sdesc.magFilter = WGPUFilterMode_Nearest;
		sdesc.minFilter = WGPUFilterMode_Nearest;
		sampler_nearest_ = wgpuDeviceCreateSampler(device_, &sdesc);
	}

	// 1x1 transparent dummy texture
	{
		WGPUTextureDescriptor tdesc = WGPU_TEXTURE_DESCRIPTOR_INIT;
		tdesc.label = str_view("Lullaby Dummy 1x1");
		tdesc.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst | WGPUTextureUsage_RenderAttachment;
		tdesc.dimension = WGPUTextureDimension_2D;
		tdesc.size = { 1, 1, 1 };
		tdesc.format = SURFACE_FORMAT;
		tdesc.mipLevelCount = 1;
		tdesc.sampleCount = 1;
		dummy_tex_ = wgpuDeviceCreateTexture(device_, &tdesc);
		WGPUTextureViewDescriptor vdesc = WGPU_TEXTURE_VIEW_DESCRIPTOR_INIT;
		vdesc.format = SURFACE_FORMAT;
		vdesc.dimension = WGPUTextureViewDimension_2D;
		vdesc.mipLevelCount = 1;
		vdesc.arrayLayerCount = 1;
		dummy_view_ = wgpuTextureCreateView(dummy_tex_, &vdesc);
		clear_texture(dummy_view_);
		flush();
	}

	if (!create_pipelines()) {
		synfig::warning("WebGPU: failed to compile WGSL render pipelines");
		destroy_pipelines();
		deinitialize();
		return false;
	}

	// Persistent dynamic-offset bind group for ContourUniforms
	{
		WGPUBindGroupEntry ce[1] = { WGPU_BIND_GROUP_ENTRY_INIT };
		ce[0].binding = 0;
		ce[0].buffer = uniform_ring_;
		ce[0].offset = 0;
		ce[0].size = sizeof(ContourUniforms);
		WGPUBindGroupDescriptor cbgd = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
		cbgd.layout = bgl_contour_;
		cbgd.entryCount = 1;
		cbgd.entries = ce;
		contour_bg_ = wgpuDeviceCreateBindGroup(device_, &cbgd);
	}

	initialized_ = true;
	synfig::info("WebGPU initialized: %s (%s, %s)",
		adapter_name_.c_str(),
		backend_name_.c_str(),
		is_hardware_ ? "hardware GPU" : "software adapter");
	return true;
}

void
Context::deinitialize()
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (!instance_ && !device_)
		return;

	flush();

	if (contour_bg_) { wgpuBindGroupRelease(contour_bg_); contour_bg_ = nullptr; }
	for (int i = 0; i < 4; ++i) {
		if (contour_comp_bg_[i]) { wgpuBindGroupRelease(contour_comp_bg_[i]); contour_comp_bg_[i] = nullptr; }
	}
	destroy_pipelines();
	destroy_contour_target(contour_msaa_);
	destroy_contour_target(contour_1x_);
	for (auto& kv : direct_msaa_cache_) destroy_direct_msaa(kv.second);
	direct_msaa_cache_.clear();
	for (auto& kv : direct_1x_cache_) destroy_direct_msaa(kv.second);
	direct_1x_cache_.clear();
	direct_cache_bytes_ = 0;
	for (int i = 0; i < 3; ++i)
		destroy_scratch(scratches_[i]);

	for (auto& s : surface_tex_pool_) destroy_scratch(s);
	surface_tex_pool_.clear();
	for (auto& s : deferred_recycled_surfaces_) destroy_scratch(s);
	deferred_recycled_surfaces_.clear();

	if (readback_buf_) { wgpuBufferRelease(readback_buf_); readback_buf_ = nullptr; readback_buf_size_ = 0; }
	if (uniform_ring_) { wgpuBufferRelease(uniform_ring_); uniform_ring_ = nullptr; }
	if (vertex_ring_) { wgpuBufferRelease(vertex_ring_); vertex_ring_ = nullptr; }
	cpu_uniform_data_.clear();
	cpu_vertex_data_.clear();

	if (dummy_view_) { wgpuTextureViewRelease(dummy_view_); dummy_view_ = nullptr; }
	if (dummy_tex_) { wgpuTextureDestroy(dummy_tex_); wgpuTextureRelease(dummy_tex_); dummy_tex_ = nullptr; }
	if (sampler_linear_) { wgpuSamplerRelease(sampler_linear_); sampler_linear_ = nullptr; }
	if (sampler_nearest_) { wgpuSamplerRelease(sampler_nearest_); sampler_nearest_ = nullptr; }
	if (queue_) { wgpuQueueRelease(queue_); queue_ = nullptr; }
	if (device_) { wgpuDeviceRelease(device_); device_ = nullptr; }
	if (adapter_) { wgpuAdapterRelease(adapter_); adapter_ = nullptr; }
	if (instance_) { wgpuInstanceRelease(instance_); instance_ = nullptr; }

	initialized_ = false;
	attempted_ = false;
	is_hardware_ = false;
}

// ---- SurfaceWGPU Texture Pool ----------------------------------------------

ScratchTexture
Context::acquire_surface_texture(uint32_t width, uint32_t height)
{
	for (auto it = surface_tex_pool_.begin(); it != surface_tex_pool_.end(); ++it) {
		if (it->width == width && it->height == height) {
			ScratchTexture out = *it;
			surface_tex_pool_.erase(it);
			return out;
		}
	}

	ScratchTexture out;
	WGPUTextureDescriptor desc = WGPU_TEXTURE_DESCRIPTOR_INIT;
	desc.label = str_view("SurfaceWGPU");
	desc.usage = WGPUTextureUsage_TextureBinding
	           | WGPUTextureUsage_RenderAttachment
	           | WGPUTextureUsage_CopySrc
	           | WGPUTextureUsage_CopyDst;
	desc.dimension = WGPUTextureDimension_2D;
	desc.size = { width, height, 1 };
	desc.format = SURFACE_FORMAT;
	desc.mipLevelCount = 1;
	desc.sampleCount = 1;

	out.texture = wgpuDeviceCreateTexture(device_, &desc);
	if (!out.texture) return out;
	WGPUTextureViewDescriptor view_desc = WGPU_TEXTURE_VIEW_DESCRIPTOR_INIT;
	view_desc.format = SURFACE_FORMAT;
	view_desc.dimension = WGPUTextureViewDimension_2D;
	view_desc.mipLevelCount = 1;
	view_desc.arrayLayerCount = 1;
	out.view = wgpuTextureCreateView(out.texture, &view_desc);
	if (!out.view) {
		wgpuTextureDestroy(out.texture);
		wgpuTextureRelease(out.texture);
		out.texture = nullptr;
		return out;
	}
	out.width = width;
	out.height = height;
	return out;
}

void
Context::recycle_surface_texture(ScratchTexture tex)
{
	if (!tex.texture) return;
	if (tex.texture == active_contour_dst_)
		end_contour_pass();

	if (has_pending_commands()) {
		// Keep alive until flush() finishes the batch referencing it
		deferred_recycled_surfaces_.push_back(tex);
	} else {
		if (surface_tex_pool_.size() >= 64) {
			destroy_scratch(surface_tex_pool_.front());
			surface_tex_pool_.erase(surface_tex_pool_.begin());
		}
		surface_tex_pool_.push_back(tex);
	}
}

// ---- Batched Command Encoding & Single-Pass Contour Batcher ----------------

void
Context::end_contour_pass()
{
	if (active_contour_pass_) {
		wgpuRenderPassEncoderEnd(active_contour_pass_);
		wgpuRenderPassEncoderRelease(active_contour_pass_);
		active_contour_pass_ = nullptr;
		active_contour_dst_ = nullptr;
		active_contour_w_ = 0;
		active_contour_h_ = 0;
	}
}

WGPUCommandEncoder
Context::active_encoder()
{
	end_contour_pass();
	if (!active_encoder_ && device_) {
		WGPUCommandEncoderDescriptor enc_desc = WGPU_COMMAND_ENCODER_DESCRIPTOR_INIT;
		active_encoder_ = wgpuDeviceCreateCommandEncoder(device_, &enc_desc);
	}
	return active_encoder_;
}

WGPURenderPassEncoder
Context::begin_or_continue_contour_pass(
	WGPUTexture dst_tex,
	WGPUTextureView dst_view,
	uint32_t width,
	uint32_t height,
	bool use_msaa,
	bool load_existing_bg)
{
	if (active_contour_pass_ &&
	    active_contour_dst_ == dst_tex &&
	    active_contour_w_ == width &&
	    active_contour_h_ == height &&
	    active_contour_msaa_ == use_msaa)
	{
		return active_contour_pass_;
	}

	end_contour_pass();

	const DirectMSAATarget* target = ensure_direct_msaa(width, height, use_msaa);
	if (!target)
		return nullptr;

	// If existing dst_tex pixels must be preserved underneath this batch of contours,
	// snapshot dst_tex ONCE into scratches_[0] and blit it as the first draw of the pass.
	const ScratchTexture* bg_snap = nullptr;
	WGPUBindGroup blit_bg = nullptr;
	if (load_existing_bg) {
		bg_snap = ensure_scratch(0, width, height);
		if (!bg_snap) return nullptr;

		WGPUBindGroupEntry be[1] = { WGPU_BIND_GROUP_ENTRY_INIT };
		be[0].binding = 0;
		be[0].textureView = bg_snap->view;
		WGPUBindGroupDescriptor bgd = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
		bgd.layout = bgl_blit_;
		bgd.entryCount = 1;
		bgd.entries = be;
		blit_bg = wgpuDeviceCreateBindGroup(device_, &bgd);
		defer_release(blit_bg);
	}

	if (!active_encoder_) {
		WGPUCommandEncoderDescriptor enc_desc = WGPU_COMMAND_ENCODER_DESCRIPTOR_INIT;
		active_encoder_ = wgpuDeviceCreateCommandEncoder(device_, &enc_desc);
	}

	if (bg_snap) {
		WGPUTexelCopyTextureInfo src_i = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
		src_i.texture = dst_tex;
		WGPUTexelCopyTextureInfo dst_i = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
		dst_i.texture = bg_snap->texture;
		WGPUExtent3D ext = { width, height, 1 };
		wgpuCommandEncoderCopyTextureToTexture(active_encoder_, &src_i, &dst_i, &ext);
	}

	WGPURenderPassColorAttachment catt = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
	if (use_msaa) {
		catt.view = target->msaa_color_view;
		catt.resolveTarget = dst_view;
		catt.loadOp = WGPULoadOp_Clear;
		catt.storeOp = WGPUStoreOp_Discard; // On Apple Silicon Metal TBDR, stays 100% in on-chip tile memory!
	} else {
		catt.view = dst_view;
		catt.loadOp = load_existing_bg ? WGPULoadOp_Load : WGPULoadOp_Clear;
		catt.storeOp = WGPUStoreOp_Store;
	}
	catt.clearValue = { 0.0, 0.0, 0.0, 0.0 };

	WGPURenderPassDepthStencilAttachment dsatt = WGPU_RENDER_PASS_DEPTH_STENCIL_ATTACHMENT_INIT;
	dsatt.view = target->msaa_stencil_view;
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

	active_contour_pass_ = wgpuCommandEncoderBeginRenderPass(active_encoder_, &rpd);
	active_contour_dst_ = dst_tex;
	active_contour_w_ = width;
	active_contour_h_ = height;
	active_contour_msaa_ = use_msaa;

	if (use_msaa && blit_bg) {
		wgpuRenderPassEncoderSetPipeline(active_contour_pass_, pipeline_blit_msaa_);
		wgpuRenderPassEncoderSetBindGroup(active_contour_pass_, 0, blit_bg, 0, nullptr);
		wgpuRenderPassEncoderSetScissorRect(active_contour_pass_, 0, 0, width, height);
		wgpuRenderPassEncoderDraw(active_contour_pass_, 3, 1, 0, 0);
	}

	return active_contour_pass_;
}

void
Context::flush()
{
	end_contour_pass();

	if (!active_encoder_) {
		cpu_uniform_pos_ = 0;
		cpu_vertex_pos_ = 0;
		for (WGPUBindGroup bg : deferred_bind_groups_)
			wgpuBindGroupRelease(bg);
		deferred_bind_groups_.clear();
	} else {
		if (cpu_uniform_pos_ > 0 && uniform_ring_) {
			wgpuQueueWriteBuffer(queue_, uniform_ring_, 0, cpu_uniform_data_.data(), cpu_uniform_pos_);
		}
		if (cpu_vertex_pos_ > 0 && vertex_ring_) {
			wgpuQueueWriteBuffer(queue_, vertex_ring_, 0, cpu_vertex_data_.data(), cpu_vertex_pos_);
		}

		WGPUCommandBufferDescriptor cb_desc = WGPU_COMMAND_BUFFER_DESCRIPTOR_INIT;
		WGPUCommandBuffer cb = wgpuCommandEncoderFinish(active_encoder_, &cb_desc);
		wgpuQueueSubmit(queue_, 1, &cb);
		wgpuCommandBufferRelease(cb);
		wgpuCommandEncoderRelease(active_encoder_);
		active_encoder_ = nullptr;

		cpu_uniform_pos_ = 0;
		cpu_vertex_pos_ = 0;
		for (WGPUBindGroup bg : deferred_bind_groups_)
			wgpuBindGroupRelease(bg);
		deferred_bind_groups_.clear();
	}

	for (auto& s : deferred_recycled_surfaces_) {
		if (surface_tex_pool_.size() >= 64) {
			destroy_scratch(surface_tex_pool_.front());
			surface_tex_pool_.erase(surface_tex_pool_.begin());
		}
		surface_tex_pool_.push_back(s);
	}
	deferred_recycled_surfaces_.clear();
}

uint32_t
Context::stage_uniform(const void* data, size_t size)
{
	const size_t aligned = (size + UNIFORM_ALIGN - 1) & ~(UNIFORM_ALIGN - 1);
	if (cpu_uniform_pos_ + aligned > UNIFORM_RING_BYTES) {
		flush();
	}
	const uint32_t offset = static_cast<uint32_t>(cpu_uniform_pos_);
	std::memcpy(cpu_uniform_data_.data() + offset, data, size);
	cpu_uniform_pos_ += aligned;
	return offset;
}

uint64_t
Context::stage_vertices(const float* data, size_t float_count)
{
	const size_t bytes = float_count * sizeof(float);
	const size_t aligned = (bytes + 15) & ~size_t(15);
	if (cpu_vertex_pos_ + aligned > VERTEX_RING_BYTES) {
		flush();
	}
	const uint64_t offset = static_cast<uint64_t>(cpu_vertex_pos_);
	std::memcpy(cpu_vertex_data_.data() + offset, data, bytes);
	cpu_vertex_pos_ += aligned;
	return offset;
}

void
Context::defer_release(WGPUBindGroup bg)
{
	if (bg)
		deferred_bind_groups_.push_back(bg);
}

WGPUShaderModule
Context::create_shader_module(const char* wgsl, const char* label)
{
	WGPUShaderSourceWGSL source = WGPU_SHADER_SOURCE_WGSL_INIT;
	source.code = str_view(wgsl);

	WGPUShaderModuleDescriptor desc = WGPU_SHADER_MODULE_DESCRIPTOR_INIT;
	desc.nextInChain = &source.chain;
	desc.label = str_view(label);
	return wgpuDeviceCreateShaderModule(device_, &desc);
}

bool
Context::create_pipelines()
{
	auto create_fullscreen_pipeline = [&](
		const std::string& wgsl,
		const char* label,
		const WGPUBindGroupLayoutEntry* entries,
		size_t entry_count,
		WGPUBindGroupLayout& out_bgl,
		WGPURenderPipeline& out_pipe) -> bool
	{
		WGPUShaderModule mod = create_shader_module(wgsl.c_str(), label);
		if (!mod) return false;

		WGPUBindGroupLayoutDescriptor bgld = WGPU_BIND_GROUP_LAYOUT_DESCRIPTOR_INIT;
		bgld.label = str_view(label);
		bgld.entryCount = entry_count;
		bgld.entries = entries;
		out_bgl = wgpuDeviceCreateBindGroupLayout(device_, &bgld);

		WGPUPipelineLayoutDescriptor pld = WGPU_PIPELINE_LAYOUT_DESCRIPTOR_INIT;
		pld.bindGroupLayoutCount = 1;
		pld.bindGroupLayouts = &out_bgl;
		WGPUPipelineLayout pl = wgpuDeviceCreatePipelineLayout(device_, &pld);

		WGPUColorTargetState color_target = WGPU_COLOR_TARGET_STATE_INIT;
		color_target.format = SURFACE_FORMAT;
		color_target.writeMask = WGPUColorWriteMask_All;

		WGPUFragmentState frag = WGPU_FRAGMENT_STATE_INIT;
		frag.module = mod;
		frag.entryPoint = str_view("fs_main");
		frag.targetCount = 1;
		frag.targets = &color_target;

		WGPURenderPipelineDescriptor rp = WGPU_RENDER_PIPELINE_DESCRIPTOR_INIT;
		rp.label = str_view(label);
		rp.layout = pl;
		rp.vertex.module = mod;
		rp.vertex.entryPoint = str_view("vs_fullscreen");
		rp.primitive.topology = WGPUPrimitiveTopology_TriangleList;
		rp.multisample.count = 1;
		rp.multisample.mask = 0xFFFFFFFFu;
		rp.fragment = &frag;

		out_pipe = wgpuDeviceCreateRenderPipeline(device_, &rp);
		wgpuPipelineLayoutRelease(pl);
		wgpuShaderModuleRelease(mod);
		return out_pipe != nullptr;
	};

	// 1. Blend
	{
		WGPUBindGroupLayoutEntry e[3] = {
			make_uniform_bgl_entry(0, WGPUShaderStage_Fragment),
			make_texture_bgl_entry(1),
			make_texture_bgl_entry(2)
		};
		if (!create_fullscreen_pipeline(build_wgsl_blend(), "LullabyBlend", e, 3, bgl_blend_, pipeline_blend_))
			return false;
	}

	// 2. Affine
	{
		WGPUBindGroupLayoutEntry e[3] = {
			make_uniform_bgl_entry(0, WGPUShaderStage_Fragment),
			make_texture_bgl_entry(1),
			make_texture_bgl_entry(2)
		};
		if (!create_fullscreen_pipeline(build_wgsl_affine(), "LullabyAffine", e, 3, bgl_affine_, pipeline_affine_))
			return false;
	}

	// 3. Separable Blur H + V
	{
		WGPUBindGroupLayoutEntry e[3] = {
			make_uniform_bgl_entry(0, WGPUShaderStage_Fragment),
			make_texture_bgl_entry(1),
			make_texture_bgl_entry(2)
		};
		if (!create_fullscreen_pipeline(build_wgsl_blur(false), "LullabyBlurH", e, 3, bgl_blur_, pipeline_blur_h_))
			return false;

		WGPUBindGroupLayout dummy_bgl = nullptr;
		if (!create_fullscreen_pipeline(build_wgsl_blur(true), "LullabyBlurV", e, 3, dummy_bgl, pipeline_blur_v_)) {
			if (dummy_bgl) wgpuBindGroupLayoutRelease(dummy_bgl);
			return false;
		}
		if (dummy_bgl) wgpuBindGroupLayoutRelease(dummy_bgl);
	}

	// 4. ColorMatrix
	{
		WGPUBindGroupLayoutEntry e[2] = {
			make_uniform_bgl_entry(0, WGPUShaderStage_Fragment),
			make_texture_bgl_entry(1)
		};
		if (!create_fullscreen_pipeline(build_wgsl_colormatrix(), "LullabyColorMatrix", e, 2, bgl_colormatrix_, pipeline_colormatrix_))
			return false;
	}

	// 5. Gamma
	{
		WGPUBindGroupLayoutEntry e[2] = {
			make_uniform_bgl_entry(0, WGPUShaderStage_Fragment),
			make_texture_bgl_entry(1)
		};
		if (!create_fullscreen_pipeline(build_wgsl_gamma(), "LullabyGamma", e, 2, bgl_gamma_, pipeline_gamma_))
			return false;
	}

	// 6. Blit into MSAA / 1x contour pass (initializes background ONCE per contour batch)
	{
		WGPUShaderModule mod = create_shader_module(build_wgsl_blit().c_str(), "LullabyBlit");
		if (!mod) return false;
		WGPUBindGroupLayoutEntry e[1] = { make_texture_bgl_entry(0) };
		WGPUBindGroupLayoutDescriptor bgld = WGPU_BIND_GROUP_LAYOUT_DESCRIPTOR_INIT;
		bgld.entryCount = 1;
		bgld.entries = e;
		bgl_blit_ = wgpuDeviceCreateBindGroupLayout(device_, &bgld);

		WGPUPipelineLayoutDescriptor pld = WGPU_PIPELINE_LAYOUT_DESCRIPTOR_INIT;
		pld.bindGroupLayoutCount = 1;
		pld.bindGroupLayouts = &bgl_blit_;
		WGPUPipelineLayout pl = wgpuDeviceCreatePipelineLayout(device_, &pld);

		auto make_blit_pipe = [&](uint32_t samples) -> WGPURenderPipeline {
			WGPUColorTargetState ct = WGPU_COLOR_TARGET_STATE_INIT;
			ct.format = SURFACE_FORMAT;
			ct.writeMask = WGPUColorWriteMask_All;

			WGPUFragmentState frag = WGPU_FRAGMENT_STATE_INIT;
			frag.module = mod;
			frag.entryPoint = str_view("fs_main");
			frag.targetCount = 1;
			frag.targets = &ct;

			WGPUDepthStencilState ds = WGPU_DEPTH_STENCIL_STATE_INIT;
			ds.format = DEPTH_STENCIL_FORMAT;
			ds.depthWriteEnabled = WGPUOptionalBool_False;
			ds.depthCompare = WGPUCompareFunction_Always;
			ds.stencilReadMask = 0x00u;
			ds.stencilWriteMask = 0x00u;
			ds.stencilFront.compare = WGPUCompareFunction_Always;
			ds.stencilFront.failOp = WGPUStencilOperation_Keep;
			ds.stencilFront.depthFailOp = WGPUStencilOperation_Keep;
			ds.stencilFront.passOp = WGPUStencilOperation_Keep;
			ds.stencilBack = ds.stencilFront;

			WGPURenderPipelineDescriptor rp = WGPU_RENDER_PIPELINE_DESCRIPTOR_INIT;
			rp.layout = pl;
			rp.vertex.module = mod;
			rp.vertex.entryPoint = str_view("vs_fullscreen");
			rp.primitive.topology = WGPUPrimitiveTopology_TriangleList;
			rp.depthStencil = &ds;
			rp.multisample.count = samples;
			rp.multisample.mask = 0xFFFFFFFFu;
			rp.fragment = &frag;
			return wgpuDeviceCreateRenderPipeline(device_, &rp);
		};

		pipeline_blit_msaa_ = make_blit_pipe(CONTOUR_MSAA_SAMPLES);
		pipeline_blit_1x_   = make_blit_pipe(1);
		wgpuPipelineLayoutRelease(pl);
		wgpuShaderModuleRelease(mod);
		if (!pipeline_blit_msaa_ || !pipeline_blit_1x_) return false;
	}

	// 7. Contour Stencil-then-Cover (both single-pass direct hardware blend AND coverage mask)
	{
		WGPUShaderModule mod = create_shader_module(build_wgsl_contour_geom().c_str(), "LullabyContourGeom");
		if (!mod) return false;

		WGPUBindGroupLayoutEntry e[1] = {
			make_uniform_bgl_entry(0, WGPUShaderStage_Vertex | WGPUShaderStage_Fragment, true)
		};
		WGPUBindGroupLayoutDescriptor bgld = WGPU_BIND_GROUP_LAYOUT_DESCRIPTOR_INIT;
		bgld.label = str_view("LullabyContourBGL");
		bgld.entryCount = 1;
		bgld.entries = e;
		bgl_contour_ = wgpuDeviceCreateBindGroupLayout(device_, &bgld);

		WGPUPipelineLayoutDescriptor pld = WGPU_PIPELINE_LAYOUT_DESCRIPTOR_INIT;
		pld.bindGroupLayoutCount = 1;
		pld.bindGroupLayouts = &bgl_contour_;
		WGPUPipelineLayout pl = wgpuDeviceCreatePipelineLayout(device_, &pld);

		WGPUVertexAttribute attr = WGPU_VERTEX_ATTRIBUTE_INIT;
		attr.format = WGPUVertexFormat_Float32x2;
		attr.offset = 0;
		attr.shaderLocation = 0;

		WGPUVertexBufferLayout vbl = WGPU_VERTEX_BUFFER_LAYOUT_INIT;
		vbl.arrayStride = 2 * sizeof(float);
		vbl.stepMode = WGPUVertexStepMode_Vertex;
		vbl.attributeCount = 1;
		vbl.attributes = &attr;

		auto make_stencil_pipe = [&](uint32_t samples, bool even_odd) -> WGPURenderPipeline {
			WGPUColorTargetState ct = WGPU_COLOR_TARGET_STATE_INIT;
			ct.format = SURFACE_FORMAT;
			ct.writeMask = WGPUColorWriteMask_None;

			WGPUFragmentState frag = WGPU_FRAGMENT_STATE_INIT;
			frag.module = mod;
			frag.entryPoint = str_view("fs_stencil");
			frag.targetCount = 1;
			frag.targets = &ct;

			WGPUDepthStencilState ds = WGPU_DEPTH_STENCIL_STATE_INIT;
			ds.format = DEPTH_STENCIL_FORMAT;
			ds.depthWriteEnabled = WGPUOptionalBool_False;
			ds.depthCompare = WGPUCompareFunction_Always;
			ds.stencilReadMask = 0xFFu;
			ds.stencilWriteMask = 0xFFu;
			ds.stencilFront.compare = WGPUCompareFunction_Always;
			ds.stencilFront.failOp = WGPUStencilOperation_Keep;
			ds.stencilFront.depthFailOp = WGPUStencilOperation_Keep;
			ds.stencilBack.compare = WGPUCompareFunction_Always;
			ds.stencilBack.failOp = WGPUStencilOperation_Keep;
			ds.stencilBack.depthFailOp = WGPUStencilOperation_Keep;
			if (even_odd) {
				ds.stencilFront.passOp = WGPUStencilOperation_Invert;
				ds.stencilBack.passOp = WGPUStencilOperation_Invert;
			} else {
				ds.stencilFront.passOp = WGPUStencilOperation_IncrementWrap;
				ds.stencilBack.passOp = WGPUStencilOperation_DecrementWrap;
			}

			WGPURenderPipelineDescriptor rp = WGPU_RENDER_PIPELINE_DESCRIPTOR_INIT;
			rp.layout = pl;
			rp.vertex.module = mod;
			rp.vertex.entryPoint = str_view("vs_contour");
			rp.vertex.bufferCount = 1;
			rp.vertex.buffers = &vbl;
			rp.primitive.topology = WGPUPrimitiveTopology_TriangleList;
			rp.primitive.cullMode = WGPUCullMode_None;
			rp.depthStencil = &ds;
			rp.multisample.count = samples;
			rp.multisample.mask = 0xFFFFFFFFu;
			rp.fragment = &frag;
			return wgpuDeviceCreateRenderPipeline(device_, &rp);
		};

		auto make_cover_pipe = [&](uint32_t samples, bool invert) -> WGPURenderPipeline {
			WGPUColorTargetState ct = WGPU_COLOR_TARGET_STATE_INIT;
			ct.format = SURFACE_FORMAT;
			ct.writeMask = WGPUColorWriteMask_All;

			WGPUFragmentState frag = WGPU_FRAGMENT_STATE_INIT;
			frag.module = mod;
			frag.entryPoint = str_view("fs_cover");
			frag.targetCount = 1;
			frag.targets = &ct;

			WGPUDepthStencilState ds = WGPU_DEPTH_STENCIL_STATE_INIT;
			ds.format = DEPTH_STENCIL_FORMAT;
			ds.depthWriteEnabled = WGPUOptionalBool_False;
			ds.depthCompare = WGPUCompareFunction_Always;
			ds.stencilReadMask = 0xFFu;
			ds.stencilWriteMask = 0x00u;
			const WGPUCompareFunction cmp = invert ? WGPUCompareFunction_Equal : WGPUCompareFunction_NotEqual;
			ds.stencilFront.compare = cmp;
			ds.stencilFront.failOp = WGPUStencilOperation_Keep;
			ds.stencilFront.depthFailOp = WGPUStencilOperation_Keep;
			ds.stencilFront.passOp = WGPUStencilOperation_Keep;
			ds.stencilBack = ds.stencilFront;

			WGPURenderPipelineDescriptor rp = WGPU_RENDER_PIPELINE_DESCRIPTOR_INIT;
			rp.layout = pl;
			rp.vertex.module = mod;
			rp.vertex.entryPoint = str_view("vs_cover");
			rp.primitive.topology = WGPUPrimitiveTopology_TriangleList;
			rp.depthStencil = &ds;
			rp.multisample.count = samples;
			rp.multisample.mask = 0xFFFFFFFFu;
			rp.fragment = &frag;
			return wgpuDeviceCreateRenderPipeline(device_, &rp);
		};

		// Single-pass direct cover: hardware premultiplied SrcOver blend + auto-clears stencil to 0!
		auto make_direct_cover_pipe = [&](uint32_t samples) -> WGPURenderPipeline {
			WGPUBlendState blend_state = WGPU_BLEND_STATE_INIT;
			blend_state.color.operation = WGPUBlendOperation_Add;
			blend_state.color.srcFactor = WGPUBlendFactor_One;
			blend_state.color.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;
			blend_state.alpha.operation = WGPUBlendOperation_Add;
			blend_state.alpha.srcFactor = WGPUBlendFactor_One;
			blend_state.alpha.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;

			WGPUColorTargetState ct = WGPU_COLOR_TARGET_STATE_INIT;
			ct.format = SURFACE_FORMAT;
			ct.blend = &blend_state;
			ct.writeMask = WGPUColorWriteMask_All;

			WGPUFragmentState frag = WGPU_FRAGMENT_STATE_INIT;
			frag.module = mod;
			frag.entryPoint = str_view("fs_cover_direct");
			frag.targetCount = 1;
			frag.targets = &ct;

			WGPUDepthStencilState ds = WGPU_DEPTH_STENCIL_STATE_INIT;
			ds.format = DEPTH_STENCIL_FORMAT;
			ds.depthWriteEnabled = WGPUOptionalBool_False;
			ds.depthCompare = WGPUCompareFunction_Always;
			ds.stencilReadMask = 0xFFu;
			ds.stencilWriteMask = 0xFFu;
			ds.stencilFront.compare = WGPUCompareFunction_NotEqual;
			ds.stencilFront.failOp = WGPUStencilOperation_Zero;
			ds.stencilFront.depthFailOp = WGPUStencilOperation_Zero;
			ds.stencilFront.passOp = WGPUStencilOperation_Zero;
			ds.stencilBack = ds.stencilFront;

			WGPURenderPipelineDescriptor rp = WGPU_RENDER_PIPELINE_DESCRIPTOR_INIT;
			rp.layout = pl;
			rp.vertex.module = mod;
			rp.vertex.entryPoint = str_view("vs_cover_quad");
			rp.primitive.topology = WGPUPrimitiveTopology_TriangleList;
			rp.depthStencil = &ds;
			rp.multisample.count = samples;
			rp.multisample.mask = 0xFFFFFFFFu;
			rp.fragment = &frag;
			return wgpuDeviceCreateRenderPipeline(device_, &rp);
		};

		pipeline_contour_stencil_nz_msaa_ = make_stencil_pipe(CONTOUR_MSAA_SAMPLES, false);
		pipeline_contour_stencil_eo_msaa_ = make_stencil_pipe(CONTOUR_MSAA_SAMPLES, true);
		pipeline_contour_cover_msaa_      = make_cover_pipe(CONTOUR_MSAA_SAMPLES, false);
		pipeline_contour_cover_inv_msaa_  = make_cover_pipe(CONTOUR_MSAA_SAMPLES, true);
		pipeline_contour_direct_cover_msaa_ = make_direct_cover_pipe(CONTOUR_MSAA_SAMPLES);

		pipeline_contour_stencil_nz_1x_   = make_stencil_pipe(1, false);
		pipeline_contour_stencil_eo_1x_   = make_stencil_pipe(1, true);
		pipeline_contour_cover_1x_        = make_cover_pipe(1, false);
		pipeline_contour_cover_inv_1x_    = make_cover_pipe(1, true);
		pipeline_contour_direct_cover_1x_ = make_direct_cover_pipe(1);

		wgpuPipelineLayoutRelease(pl);
		wgpuShaderModuleRelease(mod);

		if (!pipeline_contour_stencil_nz_msaa_ || !pipeline_contour_stencil_eo_msaa_ ||
		    !pipeline_contour_cover_msaa_ || !pipeline_contour_cover_inv_msaa_ ||
		    !pipeline_contour_direct_cover_msaa_ ||
		    !pipeline_contour_stencil_nz_1x_ || !pipeline_contour_stencil_eo_1x_ ||
		    !pipeline_contour_cover_1x_ || !pipeline_contour_cover_inv_1x_ ||
		    !pipeline_contour_direct_cover_1x_)
			return false;
	}

	// 8. Contour coverage composite (exotic blends / invert fallback)
	{
		WGPUBindGroupLayoutEntry e[3] = {
			make_uniform_bgl_entry(0, WGPUShaderStage_Fragment, true),
			make_texture_bgl_entry(1),
			make_texture_bgl_entry(2)
		};
		if (!create_fullscreen_pipeline(build_wgsl_contour_composite(), "LullabyContourComposite", e, 3,
				bgl_contour_composite_, pipeline_contour_composite_))
			return false;
	}

	return true;
}

void
Context::destroy_pipelines()
{
	auto rel_pipe = [](WGPURenderPipeline& p) { if (p) { wgpuRenderPipelineRelease(p); p = nullptr; } };
	auto rel_bgl  = [](WGPUBindGroupLayout& l) { if (l) { wgpuBindGroupLayoutRelease(l); l = nullptr; } };

	rel_pipe(pipeline_blend_); rel_bgl(bgl_blend_);
	rel_pipe(pipeline_affine_); rel_bgl(bgl_affine_);
	rel_pipe(pipeline_blur_h_); rel_pipe(pipeline_blur_v_); rel_bgl(bgl_blur_);
	rel_pipe(pipeline_colormatrix_); rel_bgl(bgl_colormatrix_);
	rel_pipe(pipeline_gamma_); rel_bgl(bgl_gamma_);
	rel_pipe(pipeline_blit_msaa_); rel_pipe(pipeline_blit_1x_); rel_bgl(bgl_blit_);
	rel_pipe(pipeline_contour_stencil_nz_msaa_);
	rel_pipe(pipeline_contour_stencil_eo_msaa_);
	rel_pipe(pipeline_contour_cover_msaa_);
	rel_pipe(pipeline_contour_cover_inv_msaa_);
	rel_pipe(pipeline_contour_direct_cover_msaa_);
	rel_pipe(pipeline_contour_stencil_nz_1x_);
	rel_pipe(pipeline_contour_stencil_eo_1x_);
	rel_pipe(pipeline_contour_cover_1x_);
	rel_pipe(pipeline_contour_cover_inv_1x_);
	rel_pipe(pipeline_contour_direct_cover_1x_);
	rel_bgl(bgl_contour_);
	rel_pipe(pipeline_contour_composite_); rel_bgl(bgl_contour_composite_);
}

void
Context::destroy_scratch(ScratchTexture& s)
{
	if (&s == &scratches_[0]) {
		for (int i = 0; i < 4; ++i) {
			if (contour_comp_bg_[i]) { wgpuBindGroupRelease(contour_comp_bg_[i]); contour_comp_bg_[i] = nullptr; }
		}
	}
	if (s.view) { wgpuTextureViewRelease(s.view); s.view = nullptr; }
	if (s.texture) { wgpuTextureDestroy(s.texture); wgpuTextureRelease(s.texture); s.texture = nullptr; }
	s.width = 0;
	s.height = 0;
}

void
Context::destroy_direct_msaa(DirectMSAATarget& target)
{
	auto rel_tex = [](WGPUTexture& t, WGPUTextureView& v) {
		if (v) { wgpuTextureViewRelease(v); v = nullptr; }
		if (t) { wgpuTextureDestroy(t); wgpuTextureRelease(t); t = nullptr; }
	};
	rel_tex(target.msaa_color, target.msaa_color_view);
	rel_tex(target.msaa_stencil, target.msaa_stencil_view);
	target.width = 0;
	target.height = 0;
}

void
Context::destroy_contour_target(ContourMSAATarget& target)
{
	for (int i = 0; i < 4; ++i) {
		if (contour_comp_bg_[i]) { wgpuBindGroupRelease(contour_comp_bg_[i]); contour_comp_bg_[i] = nullptr; }
	}
	auto rel_tex = [](WGPUTexture& t, WGPUTextureView& v) {
		if (v) { wgpuTextureViewRelease(v); v = nullptr; }
		if (t) { wgpuTextureDestroy(t); wgpuTextureRelease(t); t = nullptr; }
	};
	rel_tex(target.msaa_color, target.msaa_color_view);
	rel_tex(target.resolve_color, target.resolve_color_view);
	rel_tex(target.msaa_stencil, target.msaa_stencil_view);
	target.width = 0;
	target.height = 0;
}

const DirectMSAATarget*
Context::ensure_direct_msaa(uint32_t width, uint32_t height, bool use_msaa)
{
	auto& cache = use_msaa ? direct_msaa_cache_ : direct_1x_cache_;
	const uint64_t key = size_key(width, height);
	auto it = cache.find(key);
	if (it != cache.end())
		return &it->second;

	const uint32_t samples = use_msaa ? CONTOUR_MSAA_SAMPLES : 1;
	const size_t bytes_per_pixel = use_msaa ? (8u + 4u) * samples : 4u;
	const size_t entry_bytes = static_cast<size_t>(width) * static_cast<size_t>(height) * bytes_per_pixel;
	constexpr size_t MAX_DIRECT_CACHE_BYTES = 160u * 1024u * 1024u; // 160 MB VRAM cap

	if (direct_cache_bytes_ + entry_bytes > MAX_DIRECT_CACHE_BYTES && (!direct_msaa_cache_.empty() || !direct_1x_cache_.empty())) {
		flush();
		for (auto& kv : direct_msaa_cache_) destroy_direct_msaa(kv.second);
		direct_msaa_cache_.clear();
		for (auto& kv : direct_1x_cache_) destroy_direct_msaa(kv.second);
		direct_1x_cache_.clear();
		direct_cache_bytes_ = 0;
	}

	DirectMSAATarget t;
	auto make_2d = [&](WGPUTextureFormat fmt, WGPUTexture& tex, WGPUTextureView& view) -> bool {
		WGPUTextureDescriptor td = WGPU_TEXTURE_DESCRIPTOR_INIT;
		td.usage = WGPUTextureUsage_RenderAttachment;
		td.dimension = WGPUTextureDimension_2D;
		td.size = { width, height, 1 };
		td.format = fmt;
		td.mipLevelCount = 1;
		td.sampleCount = samples;
		tex = wgpuDeviceCreateTexture(device_, &td);
		if (!tex) return false;
		WGPUTextureViewDescriptor vd = WGPU_TEXTURE_VIEW_DESCRIPTOR_INIT;
		vd.format = fmt;
		vd.dimension = WGPUTextureViewDimension_2D;
		vd.mipLevelCount = 1;
		vd.arrayLayerCount = 1;
		view = wgpuTextureCreateView(tex, &vd);
		return view != nullptr;
	};

	if (use_msaa && !make_2d(SURFACE_FORMAT, t.msaa_color, t.msaa_color_view)) {
		destroy_direct_msaa(t);
		return nullptr;
	}
	if (!make_2d(DEPTH_STENCIL_FORMAT, t.msaa_stencil, t.msaa_stencil_view)) {
		destroy_direct_msaa(t);
		return nullptr;
	}
	t.width = width;
	t.height = height;
	direct_cache_bytes_ += entry_bytes;
	auto inserted = cache.emplace(key, t);
	return &inserted.first->second;
}

WGPUBindGroup
Context::contour_composite_bind_group(bool use_msaa, bool do_blend)
{
	const int idx = (use_msaa ? 2 : 0) | (do_blend ? 1 : 0);
	if (contour_comp_bg_[idx])
		return contour_comp_bg_[idx];

	const ContourMSAATarget& cov = use_msaa ? contour_msaa_ : contour_1x_;
	WGPUTextureView bg_view = do_blend ? scratches_[0].view : dummy_view_;
	if (!cov.resolve_color_view || !bg_view)
		return nullptr;

	WGPUBindGroupEntry compe[3] = { WGPU_BIND_GROUP_ENTRY_INIT, WGPU_BIND_GROUP_ENTRY_INIT, WGPU_BIND_GROUP_ENTRY_INIT };
	compe[0].binding = 0; compe[0].buffer = uniform_ring_; compe[0].offset = 0; compe[0].size = sizeof(ContourCompositeUniforms);
	compe[1].binding = 1; compe[1].textureView = cov.resolve_color_view;
	compe[2].binding = 2; compe[2].textureView = bg_view;

	WGPUBindGroupDescriptor comp_bgd = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
	comp_bgd.layout = bgl_contour_composite_;
	comp_bgd.entryCount = 3;
	comp_bgd.entries = compe;
	contour_comp_bg_[idx] = wgpuDeviceCreateBindGroup(device_, &comp_bgd);
	return contour_comp_bg_[idx];
}

const ScratchTexture*
Context::ensure_scratch(int slot, uint32_t width, uint32_t height)
{
	ScratchTexture& s = scratches_[slot];
	if (s.texture && s.width >= width && s.height >= height)
		return &s;

	flush();
	const uint32_t alloc_w = std::max(width, s.width);
	const uint32_t alloc_h = std::max(height, s.height);
	destroy_scratch(s);

	WGPUTextureDescriptor desc = WGPU_TEXTURE_DESCRIPTOR_INIT;
	desc.label = str_view("LullabyScratch");
	desc.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_RenderAttachment
	           | WGPUTextureUsage_CopySrc | WGPUTextureUsage_CopyDst;
	desc.dimension = WGPUTextureDimension_2D;
	desc.size = { alloc_w, alloc_h, 1 };
	desc.format = SURFACE_FORMAT;
	desc.mipLevelCount = 1;
	desc.sampleCount = 1;

	s.texture = wgpuDeviceCreateTexture(device_, &desc);
	if (!s.texture) return nullptr;
	WGPUTextureViewDescriptor vdesc = WGPU_TEXTURE_VIEW_DESCRIPTOR_INIT;
	vdesc.format = SURFACE_FORMAT;
	vdesc.dimension = WGPUTextureViewDimension_2D;
	vdesc.mipLevelCount = 1;
	vdesc.arrayLayerCount = 1;
	s.view = wgpuTextureCreateView(s.texture, &vdesc);
	if (!s.view) {
		destroy_scratch(s);
		return nullptr;
	}
	s.width = alloc_w;
	s.height = alloc_h;
	return &s;
}

const ContourMSAATarget*
Context::ensure_contour_msaa(uint32_t width, uint32_t height)
{
	if (contour_msaa_.width >= width && contour_msaa_.height >= height && contour_msaa_.msaa_color)
		return &contour_msaa_;

	flush();
	const uint32_t alloc_w = std::max(width, contour_msaa_.width);
	const uint32_t alloc_h = std::max(height, contour_msaa_.height);
	destroy_contour_target(contour_msaa_);

	auto make_2d = [&](WGPUTextureFormat fmt, uint32_t samples, WGPUTextureUsage usage,
	                   WGPUTexture& tex, WGPUTextureView& view) -> bool {
		WGPUTextureDescriptor td = WGPU_TEXTURE_DESCRIPTOR_INIT;
		td.usage = usage;
		td.dimension = WGPUTextureDimension_2D;
		td.size = { alloc_w, alloc_h, 1 };
		td.format = fmt;
		td.mipLevelCount = 1;
		td.sampleCount = samples;
		tex = wgpuDeviceCreateTexture(device_, &td);
		if (!tex) return false;
		WGPUTextureViewDescriptor vd = WGPU_TEXTURE_VIEW_DESCRIPTOR_INIT;
		vd.format = fmt;
		vd.dimension = WGPUTextureViewDimension_2D;
		vd.mipLevelCount = 1;
		vd.arrayLayerCount = 1;
		view = wgpuTextureCreateView(tex, &vd);
		return view != nullptr;
	};

	if (!make_2d(SURFACE_FORMAT, CONTOUR_MSAA_SAMPLES, WGPUTextureUsage_RenderAttachment,
	             contour_msaa_.msaa_color, contour_msaa_.msaa_color_view) ||
	    !make_2d(SURFACE_FORMAT, 1, WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding,
	             contour_msaa_.resolve_color, contour_msaa_.resolve_color_view) ||
	    !make_2d(DEPTH_STENCIL_FORMAT, CONTOUR_MSAA_SAMPLES, WGPUTextureUsage_RenderAttachment,
	             contour_msaa_.msaa_stencil, contour_msaa_.msaa_stencil_view)) {
		destroy_contour_target(contour_msaa_);
		return nullptr;
	}

	contour_msaa_.width = alloc_w;
	contour_msaa_.height = alloc_h;
	return &contour_msaa_;
}

const ContourMSAATarget*
Context::ensure_contour_1x(uint32_t width, uint32_t height)
{
	if (contour_1x_.width >= width && contour_1x_.height >= height && contour_1x_.resolve_color)
		return &contour_1x_;

	flush();
	const uint32_t alloc_w = std::max(width, contour_1x_.width);
	const uint32_t alloc_h = std::max(height, contour_1x_.height);
	destroy_contour_target(contour_1x_);

	auto make_2d = [&](WGPUTextureFormat fmt, WGPUTextureUsage usage,
	                   WGPUTexture& tex, WGPUTextureView& view) -> bool {
		WGPUTextureDescriptor td = WGPU_TEXTURE_DESCRIPTOR_INIT;
		td.usage = usage;
		td.dimension = WGPUTextureDimension_2D;
		td.size = { alloc_w, alloc_h, 1 };
		td.format = fmt;
		td.mipLevelCount = 1;
		td.sampleCount = 1;
		tex = wgpuDeviceCreateTexture(device_, &td);
		if (!tex) return false;
		WGPUTextureViewDescriptor vd = WGPU_TEXTURE_VIEW_DESCRIPTOR_INIT;
		vd.format = fmt;
		vd.dimension = WGPUTextureViewDimension_2D;
		vd.mipLevelCount = 1;
		vd.arrayLayerCount = 1;
		view = wgpuTextureCreateView(tex, &vd);
		return view != nullptr;
	};

	if (!make_2d(SURFACE_FORMAT, WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding,
	             contour_1x_.resolve_color, contour_1x_.resolve_color_view) ||
	    !make_2d(DEPTH_STENCIL_FORMAT, WGPUTextureUsage_RenderAttachment,
	             contour_1x_.msaa_stencil, contour_1x_.msaa_stencil_view)) {
		destroy_contour_target(contour_1x_);
		return nullptr;
	}

	contour_1x_.width = alloc_w;
	contour_1x_.height = alloc_h;
	return &contour_1x_;
}

void
Context::clear_texture(WGPUTextureView view)
{
	if (!view || !device_)
		return;
	WGPUCommandEncoder encoder = active_encoder();
	WGPURenderPassColorAttachment att = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
	att.view = view;
	att.loadOp = WGPULoadOp_Clear;
	att.storeOp = WGPUStoreOp_Store;
	att.clearValue = { 0.0, 0.0, 0.0, 0.0 };

	WGPURenderPassDescriptor rp = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
	rp.colorAttachmentCount = 1;
	rp.colorAttachments = &att;

	WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &rp);
	wgpuRenderPassEncoderEnd(pass);
	wgpuRenderPassEncoderRelease(pass);
}

bool
Context::upload_texture(WGPUTexture texture, uint32_t width, uint32_t height, const Color* src)
{
	if (!texture || !src || width == 0 || height == 0)
		return false;

	if (has_pending_commands())
		flush();

	const size_t pixel_count = static_cast<size_t>(width) * static_cast<size_t>(height);
	std::vector<uint16_t> packed(pixel_count * 4);
	pack_colors_to_rgba16f(src, packed.data(), pixel_count);

	WGPUTexelCopyTextureInfo dst = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
	dst.texture = texture;
	WGPUTexelCopyBufferLayout layout = WGPU_TEXEL_COPY_BUFFER_LAYOUT_INIT;
	layout.bytesPerRow = width * 8;
	layout.rowsPerImage = height;
	WGPUExtent3D extent = { width, height, 1 };

	wgpuQueueWriteTexture(queue_, &dst, packed.data(), packed.size() * sizeof(uint16_t), &layout, &extent);
	return true;
}

bool
Context::readback_texture(WGPUTexture texture, uint32_t width, uint32_t height, Color* dest)
{
	if (!texture || !dest || width == 0 || height == 0)
		return false;

	const uint32_t unpadded_bpr = width * 8;
	const uint32_t padded_bpr = (unpadded_bpr + 255u) & ~255u;
	const uint64_t buf_size = static_cast<uint64_t>(padded_bpr) * static_cast<uint64_t>(height);

	if (!readback_buf_ || readback_buf_size_ < buf_size) {
		if (readback_buf_) wgpuBufferRelease(readback_buf_);
		WGPUBufferDescriptor bdesc = WGPU_BUFFER_DESCRIPTOR_INIT;
		bdesc.label = str_view("LullabyReadback");
		bdesc.usage = WGPUBufferUsage_CopyDst | WGPUBufferUsage_MapRead;
		bdesc.size = buf_size;
		readback_buf_ = wgpuDeviceCreateBuffer(device_, &bdesc);
		readback_buf_size_ = readback_buf_ ? buf_size : 0;
		if (!readback_buf_) return false;
	}

	WGPUCommandEncoder encoder = active_encoder();
	WGPUTexelCopyTextureInfo src_tex = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
	src_tex.texture = texture;

	WGPUTexelCopyBufferInfo dst_buf = WGPU_TEXEL_COPY_BUFFER_INFO_INIT;
	dst_buf.buffer = readback_buf_;
	dst_buf.layout.bytesPerRow = padded_bpr;
	dst_buf.layout.rowsPerImage = height;

	WGPUExtent3D extent = { width, height, 1 };
	wgpuCommandEncoderCopyTextureToBuffer(encoder, &src_tex, &dst_buf, &extent);

	flush();

	BufferMapResult map_res;
	WGPUBufferMapCallbackInfo mcb = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
	mcb.mode = WGPUCallbackMode_AllowSpontaneous;
	mcb.callback = &on_buffer_mapped;
	mcb.userdata1 = &map_res;

	wgpuBufferMapAsync(readback_buf_, WGPUMapMode_Read, 0, buf_size, mcb);
	while (!map_res.done) {
		wgpuDevicePoll(device_, WGPU_TRUE, nullptr);
	}

	bool ok = false;
	if (map_res.status == WGPUMapAsyncStatus_Success) {
		const uint8_t* mapped = static_cast<const uint8_t*>(
			wgpuBufferGetConstMappedRange(readback_buf_, 0, buf_size));
		if (mapped) {
			for (uint32_t y = 0; y < height; ++y) {
				const uint16_t* row = reinterpret_cast<const uint16_t*>(mapped + static_cast<size_t>(y) * padded_bpr);
				unpack_rgba16f_to_colors(row, dest + static_cast<size_t>(y) * width, width);
			}
			ok = true;
		}
		wgpuBufferUnmap(readback_buf_);
	}

	return ok;
}

} /* end namespace wgpu */
} /* end namespace rendering */
} /* end namespace synfig */
