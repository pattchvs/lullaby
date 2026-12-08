/* === L U L L A B Y ======================================================= */
/*!	\file bench/gpu_proto/gpu_proto.cpp
**	\brief T3.6 GPU Render Study prototype: apples-to-apples benchmark of
**	       Cobra Software CPU tasks vs real GPU shaders (Regions/Outlines,
**	       Gaussian Blur, Affine Sprite Compositing, ColorMatrix+Gamma).
**
**	Uses headless EGL surfaceless/device context + OpenGL 3.3 Core via libepoxy
**	so it runs on Linux DRI GPUs without an X11/Wayland display server.
**	The exact shaders and algorithms map 1:1 to Metal (Apple Silicon),
**	WebGPU (WGSL), and Vulkan.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include <epoxy/egl.h>
#include <epoxy/gl.h>

#include <synfig/canvas.h>
#include <synfig/color.h>
#include <synfig/context.h>
#include <synfig/general.h>
#include <synfig/layer.h>
#include <synfig/main.h>
#include <synfig/os.h>
#include <synfig/rendering/common/task/taskblend.h>
#include <synfig/rendering/common/task/taskblur.h>
#include <synfig/rendering/common/task/taskcontour.h>
#include <synfig/rendering/common/task/taskpixelprocessor.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/primitive/contour.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/software/surfacesw.h>
#include <synfig/rendering/surface.h>
#include <synfig/surface.h>

using namespace synfig;
using namespace synfig::rendering;

typedef std::chrono::steady_clock Clock;

static double ms_since(Clock::time_point t0)
{
	return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

static double median_of(std::vector<double> v)
{
	if (v.empty()) return 0.0;
	std::sort(v.begin(), v.end());
	return v[v.size() / 2];
}

/* === Headless EGL Context ================================================ */

struct GpuContext {
	EGLDisplay dpy;
	EGLContext ctx;
	std::string renderer_str;
	std::string version_str;

	GpuContext(): dpy(EGL_NO_DISPLAY), ctx(EGL_NO_CONTEXT) {}

	bool init()
	{
		// Prefer hardware EGL device (DRI /dev/dri/renderD128) over llvmpipe
		PFNEGLQUERYDEVICESEXTPROC query_devices =
			reinterpret_cast<PFNEGLQUERYDEVICESEXTPROC>(eglGetProcAddress("eglQueryDevicesEXT"));
		PFNEGLGETPLATFORMDISPLAYEXTPROC get_platform_display =
			reinterpret_cast<PFNEGLGETPLATFORMDISPLAYEXTPROC>(eglGetProcAddress("eglGetPlatformDisplayEXT"));

		if (query_devices && get_platform_display) {
			EGLDeviceEXT devices[8];
			EGLint num = 0;
			if (query_devices(8, devices, &num) && num > 0) {
				for (EGLint i = 0; i < num; ++i) {
					EGLDisplay cand = get_platform_display(EGL_PLATFORM_DEVICE_EXT, devices[i], nullptr);
					if (cand == EGL_NO_DISPLAY) continue;
					EGLint maj = 0, min = 0;
					if (!eglInitialize(cand, &maj, &min)) continue;
					if (try_make_current(cand)) {
						// Skip software llvmpipe if another hardware device exists
						if (renderer_str.find("llvmpipe") == std::string::npos || i == num - 1) {
							dpy = cand;
							return true;
						}
						destroy_ctx(cand);
					}
					eglTerminate(cand);
				}
			}
		}

		// Fallback to default display
		dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
		if (dpy == EGL_NO_DISPLAY) return false;
		EGLint maj = 0, min = 0;
		if (!eglInitialize(dpy, &maj, &min)) return false;
		return try_make_current(dpy);
	}

	bool try_make_current(EGLDisplay cand)
	{
		if (!eglBindAPI(EGL_OPENGL_API))
			return false;
		const EGLint cfg_attribs[] = {
			EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
			EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
			EGL_RED_SIZE, 8,
			EGL_GREEN_SIZE, 8,
			EGL_BLUE_SIZE, 8,
			EGL_ALPHA_SIZE, 8,
			EGL_NONE
		};
		EGLConfig cfg;
		EGLint ncfg = 0;
		if (!eglChooseConfig(cand, cfg_attribs, &cfg, 1, &ncfg) || ncfg == 0)
			return false;

		const EGLint ctx_attribs[] = {
			EGL_CONTEXT_MAJOR_VERSION, 3,
			EGL_CONTEXT_MINOR_VERSION, 3,
			EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT,
			EGL_NONE
		};
		ctx = eglCreateContext(cand, cfg, EGL_NO_CONTEXT, ctx_attribs);
		if (ctx == EGL_NO_CONTEXT)
			return false;
		if (!eglMakeCurrent(cand, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) {
			eglDestroyContext(cand, ctx);
			ctx = EGL_NO_CONTEXT;
			return false;
		}
		const char* r = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
		const char* v = reinterpret_cast<const char*>(glGetString(GL_VERSION));
		renderer_str = r ? r : "unknown";
		version_str  = v ? v : "unknown";
		return true;
	}

	void destroy_ctx(EGLDisplay cand)
	{
		if (ctx != EGL_NO_CONTEXT) {
			eglMakeCurrent(cand, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
			eglDestroyContext(cand, ctx);
			ctx = EGL_NO_CONTEXT;
		}
	}

	~GpuContext()
	{
		if (dpy != EGL_NO_DISPLAY) {
			destroy_ctx(dpy);
			eglTerminate(dpy);
		}
	}
};

static GLuint compile_program(const char* vs_src, const char* fs_src)
{
	auto compile = [](GLenum type, const char* src) -> GLuint {
		GLuint s = glCreateShader(type);
		glShaderSource(s, 1, &src, nullptr);
		glCompileShader(s);
		GLint ok = 0;
		glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
		if (!ok) {
			char log[1024];
			glGetShaderInfoLog(s, sizeof(log), nullptr, log);
			std::cerr << "Shader compile error: " << log << std::endl;
			std::exit(2);
		}
		return s;
	};
	GLuint vs = compile(GL_VERTEX_SHADER, vs_src);
	GLuint fs = compile(GL_FRAGMENT_SHADER, fs_src);
	GLuint prog = glCreateProgram();
	glAttachShader(prog, vs);
	glAttachShader(prog, fs);
	glLinkProgram(prog);
	GLint ok = 0;
	glGetProgramiv(prog, GL_LINK_STATUS, &ok);
	if (!ok) {
		char log[1024];
		glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
		std::cerr << "Program link error: " << log << std::endl;
		std::exit(2);
	}
	glDeleteShader(vs);
	glDeleteShader(fs);
	return prog;
}

/* === Workload 1: Regions & Outlines (200 animated polygons) ============== */

struct Poly2D {
	std::vector<float> pts; // pairs (x, y) in NDC [-1, 1]
	float r, g, b, a;
};

static std::vector<Poly2D> make_test_polygons(int count, int sides, int frame)
{
	std::vector<Poly2D> polys;
	polys.reserve(count);
	const double pi = 3.14159265358979323846;
	for (int i = 0; i < count; ++i) {
		Poly2D p;
		const double cx = -0.82 + 1.64 * ((i % 20) / 19.0) + 0.04 * std::sin(frame * 0.25 + i);
		const double cy = -0.78 + 1.56 * ((i / 20) / 9.0) + 0.04 * std::cos(frame * 0.21 + i * 0.7);
		const double rad = 0.075 + 0.03 * ((i * 7) % 5) / 4.0;
		const double rot = frame * 0.12 + i * 0.31;
		for (int s = 0; s < sides; ++s) {
			const double ang = rot + 2.0 * pi * s / sides;
			// Non-convex star-like contour to exercise real winding rule (not trivial convex quads)
			const double rr = (s % 2 == 0) ? rad : rad * 0.58;
			p.pts.push_back(static_cast<float>(cx + rr * std::cos(ang)));
			p.pts.push_back(static_cast<float>(cy + rr * std::sin(ang)));
		}
		p.r = 0.25f + 0.70f * ((i * 37) % 100) / 100.0f;
		p.g = 0.25f + 0.70f * ((i * 67) % 100) / 100.0f;
		p.b = 0.25f + 0.70f * ((i * 97) % 100) / 100.0f;
		p.a = 0.90f;
		polys.push_back(p);
	}
	return polys;
}

static double bench_regions_cpu(const Renderer::Handle& renderer, int w, int h, int count, int sides, int frames)
{
	std::vector<double> samples;
	for (int f = 0; f <= frames; ++f) {
		const std::vector<Poly2D> polys = make_test_polygons(count, sides, f);
		SurfaceResource::Handle target = new SurfaceResource();
		target->create(w, h);

		Clock::time_point t0 = Clock::now();
		Task::List tasks;
		for (int i = 0; i < count; ++i) {
			Contour::Handle contour = std::make_shared<Contour>();
			contour->color = Color(polys[i].r, polys[i].g, polys[i].b, polys[i].a);
			contour->antialias = true;
			contour->winding_style = Contour::WINDING_NON_ZERO;
			contour->move_to(Vector(polys[i].pts[0], polys[i].pts[1]));
			for (int s = 1; s < sides; ++s)
				contour->line_to(Vector(polys[i].pts[s * 2], polys[i].pts[s * 2 + 1]));
			contour->close();

			TaskContour::Handle tc = new TaskContour();
			tc->contour = contour;
			tc->target_surface = target;
			tc->target_rect = RectInt(0, 0, w, h);
			tc->source_rect = Rect(Vector(-1.0, -1.0), Vector(1.0, 1.0));

			if (tasks.empty()) {
				tasks.push_back(tc);
			} else {
				TaskBlend::Handle tb = new TaskBlend();
				tb->blend_method = Color::BLEND_COMPOSITE;
				tb->amount = 1.0f;
				tb->target_surface = target;
				tb->target_rect = RectInt(0, 0, w, h);
				tb->source_rect = Rect(Vector(-1.0, -1.0), Vector(1.0, 1.0));
				tb->sub_task_a() = tasks.back();
				tb->sub_task_b() = tc;
				tasks.back() = tb;
			}
		}
		renderer->run(tasks);
		double dt = ms_since(t0);
		if (f > 0) samples.push_back(dt);
	}
	return median_of(samples);
}

static void bench_regions_gpu(int w, int h, int count, int sides, int frames, double& out_gpu_ms, double& out_readback_ms)
{
	const char* vs_src = R"(
		#version 330 core
		layout(location = 0) in vec2 aPos;
		void main() { gl_Position = vec4(aPos, 0.0, 1.0); }
	)";
	const char* fs_src = R"(
		#version 330 core
		uniform vec4 uColor;
		out vec4 FragColor;
		void main() { FragColor = vec4(uColor.rgb * uColor.a, uColor.a); }
	)";
	GLuint prog = compile_program(vs_src, fs_src);
	GLint uColor = glGetUniformLocation(prog, "uColor");

	// 8x MSAA FBO with color + stencil (stencil-then-cover non-zero winding)
	GLint max_samples = 4;
	glGetIntegerv(GL_MAX_SAMPLES, &max_samples);
	const GLsizei msaa = std::min(8, max_samples);

	GLuint msaa_fbo, msaa_color, msaa_ds;
	glGenFramebuffers(1, &msaa_fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, msaa_fbo);

	glGenRenderbuffers(1, &msaa_color);
	glBindRenderbuffer(GL_RENDERBUFFER, msaa_color);
	glRenderbufferStorageMultisample(GL_RENDERBUFFER, msaa, GL_RGBA8, w, h);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msaa_color);

	glGenRenderbuffers(1, &msaa_ds);
	glBindRenderbuffer(GL_RENDERBUFFER, msaa_ds);
	glRenderbufferStorageMultisample(GL_RENDERBUFFER, msaa, GL_DEPTH24_STENCIL8, w, h);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, msaa_ds);

	// Resolve FBO
	GLuint resolve_fbo, resolve_tex;
	glGenFramebuffers(1, &resolve_fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, resolve_fbo);
	glGenTextures(1, &resolve_tex);
	glBindTexture(GL_TEXTURE_2D, resolve_tex);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, resolve_tex, 0);

	GLuint vao, vbo;
	glGenVertexArrays(1, &vao);
	glGenBuffers(1, &vbo);
	glBindVertexArray(vao);
	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);

	std::vector<unsigned char> readbuf(static_cast<size_t>(w) * h * 4);
	std::vector<double> gpu_samples, rb_samples;

	// Pre-size dynamic vertex buffer for fan + bounding cover quad per polygon
	std::vector<float> verts;
	verts.reserve(static_cast<size_t>(count) * (sides * 3 + 6) * 2);

	for (int f = 0; f <= frames; ++f) {
		const std::vector<Poly2D> polys = make_test_polygons(count, sides, f);

		glFinish();
		Clock::time_point t0 = Clock::now();

		// Pack all polygon triangle-fans + bounding cover quads into one VBO upload
		verts.clear();
		struct DrawRange { GLint fan_first, fan_count, cov_first; };
		std::vector<DrawRange> ranges;
		ranges.reserve(count);
		for (int i = 0; i < count; ++i) {
			const Poly2D& p = polys[i];
			DrawRange r;
			r.fan_first = static_cast<GLint>(verts.size() / 2);
			float minx = p.pts[0], maxx = p.pts[0], miny = p.pts[1], maxy = p.pts[1];
			for (int s = 0; s < sides; ++s) {
				const float x = p.pts[s * 2], y = p.pts[s * 2 + 1];
				minx = std::min(minx, x); maxx = std::max(maxx, x);
				miny = std::min(miny, y); maxy = std::max(maxy, y);
			}
			const float anchor_x = p.pts[0], anchor_y = p.pts[1];
			for (int s = 1; s < sides - 1; ++s) {
				verts.push_back(anchor_x); verts.push_back(anchor_y);
				verts.push_back(p.pts[s * 2]); verts.push_back(p.pts[s * 2 + 1]);
				verts.push_back(p.pts[(s + 1) * 2]); verts.push_back(p.pts[(s + 1) * 2 + 1]);
			}
			r.fan_count = static_cast<GLint>(verts.size() / 2) - r.fan_first;
			r.cov_first = static_cast<GLint>(verts.size() / 2);
			// Bounding cover quad (2 tris)
			verts.push_back(minx); verts.push_back(miny);
			verts.push_back(maxx); verts.push_back(miny);
			verts.push_back(maxx); verts.push_back(maxy);
			verts.push_back(minx); verts.push_back(miny);
			verts.push_back(maxx); verts.push_back(maxy);
			verts.push_back(minx); verts.push_back(maxy);
			ranges.push_back(r);
		}

		glBindBuffer(GL_ARRAY_BUFFER, vbo);
		glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STREAM_DRAW);

		glBindFramebuffer(GL_FRAMEBUFFER, msaa_fbo);
		glViewport(0, 0, w, h);
		glEnable(GL_MULTISAMPLE);
		glEnable(GL_STENCIL_TEST);
		glEnable(GL_BLEND);
		glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
		glClearColor(0, 0, 0, 0);
		glClearStencil(0);
		glClear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

		glUseProgram(prog);
		glBindVertexArray(vao);

		for (int i = 0; i < count; ++i) {
			// Pass 1: Stencil winding increment/decrement (exact non-zero winding rule!)
			glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
			glStencilMask(0xFF);
			glStencilFunc(GL_ALWAYS, 0, 0xFF);
			glStencilOpSeparate(GL_FRONT, GL_KEEP, GL_KEEP, GL_INCR_WRAP);
			glStencilOpSeparate(GL_BACK,  GL_KEEP, GL_KEEP, GL_DECR_WRAP);
			glDrawArrays(GL_TRIANGLES, ranges[i].fan_first, ranges[i].fan_count);

			// Pass 2: Cover bounding quad where stencil != 0, simultaneously zeroing stencil
			glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
			glStencilFunc(GL_NOTEQUAL, 0, 0xFF);
			glStencilOp(GL_ZERO, GL_ZERO, GL_ZERO);
			glUniform4f(uColor, polys[i].r, polys[i].g, polys[i].b, polys[i].a);
			glDrawArrays(GL_TRIANGLES, ranges[i].cov_first, 6);
		}

		// MSAA resolve blit
		glDisable(GL_STENCIL_TEST);
		glBindFramebuffer(GL_READ_FRAMEBUFFER, msaa_fbo);
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, resolve_fbo);
		glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
		glFinish();
		double dt_gpu = ms_since(t0);

		// Readback into CPU RAM (simulating copying back to Cairo ImageSurface)
		glBindFramebuffer(GL_READ_FRAMEBUFFER, resolve_fbo);
		glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, readbuf.data());
		glFinish();
		double dt_rb = ms_since(t0);

		if (f > 0) {
			gpu_samples.push_back(dt_gpu);
			rb_samples.push_back(dt_rb);
		}
	}

	glDeleteBuffers(1, &vbo);
	glDeleteVertexArrays(1, &vao);
	glDeleteTextures(1, &resolve_tex);
	glDeleteFramebuffers(1, &resolve_fbo);
	glDeleteRenderbuffers(1, &msaa_color);
	glDeleteRenderbuffers(1, &msaa_ds);
	glDeleteFramebuffers(1, &msaa_fbo);
	glDeleteProgram(prog);

	out_gpu_ms = median_of(gpu_samples);
	out_readback_ms = median_of(rb_samples);
}

/* === Workload 2: Separable Gaussian Blur (radius = 12 px) ================ */

static double bench_blur_cpu(const Renderer::Handle& renderer, int w, int h, int blur_type, double sigma_px, int iters)
{
	SurfaceResource::Handle src_surf = new SurfaceResource();
	src_surf->create(w, h);
	{
		SurfaceResource::LockWrite<SurfaceSW> lock(src_surf);
		synfig::Surface& s = lock->get_surface();
		for (int y = 0; y < h; ++y)
			for (int x = 0; x < w; ++x)
				s[y][x] = ((x > w/4 && x < 3*w/4 && y > h/4 && y < 3*h/4)
					? Color(0.85f, 0.35f, 0.25f, 1.0f) : Color(0, 0, 0, 0));
	}

	std::vector<double> samples;
	for (int f = 0; f <= iters; ++f) {
		SurfaceResource::Handle dst_surf = new SurfaceResource();
		dst_surf->create(w, h);

		Clock::time_point t0 = Clock::now();
		TaskSurface::Handle ts = new TaskSurface();
		ts->target_surface = src_surf;
		ts->target_rect = RectInt(0, 0, w, h);
		ts->source_rect = Rect(Vector(0, 0), Vector(w, h));

		TaskBlur::Handle tb = new TaskBlur();
		tb->blur.type = static_cast<Blur::Type>(blur_type);
		tb->blur.size = Vector(sigma_px * 3.0, sigma_px * 3.0);
		tb->sub_task() = ts;
		tb->target_surface = dst_surf;
		tb->target_rect = RectInt(0, 0, w, h);
		tb->source_rect = Rect(Vector(0, 0), Vector(w, h));
		renderer->run(tb);
		double dt = ms_since(t0);
		if (f > 0) samples.push_back(dt);
	}
	return median_of(samples);
}

static void bench_blur_gpu(int w, int h, double sigma_px, int iters, double& out_gpu_ms, double& out_readback_ms)
{
	const char* vs_src = R"(
		#version 330 core
		out vec2 vUV;
		void main() {
			vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
			vUV = p * 0.5 + 0.5;
			gl_Position = vec4(p, 0.0, 1.0);
		}
	)";
	const char* fs_src = R"(
		#version 330 core
		in vec2 vUV;
		uniform sampler2D uTex;
		uniform vec2 uDir;
		uniform int uTapCount;
		uniform float uOffsets[26];
		uniform float uWeights[26];
		out vec4 FragColor;
		void main() {
			vec4 sum = texture(uTex, vUV) * uWeights[0];
			for (int i = 1; i < uTapCount; ++i) {
				vec2 off = uDir * uOffsets[i];
				sum += (texture(uTex, vUV + off) + texture(uTex, vUV - off)) * uWeights[i];
			}
			FragColor = sum;
		}
	)";
	GLuint prog = compile_program(vs_src, fs_src);
	const int radius = std::min(48, static_cast<int>(std::ceil(sigma_px * 3.0)));
	std::vector<double> raw_w(radius + 1, 0.0);
	double wsum = 0.0;
	for (int i = 0; i <= radius; ++i) {
		double g = std::exp(-0.5 * (i * i) / (sigma_px * sigma_px));
		raw_w[i] = g;
		wsum += (i == 0) ? g : 2.0 * g;
	}
	for (int i = 0; i <= radius; ++i) raw_w[i] /= wsum;

	// Hardware bilinear tap-pairing: merges adjacent pairs (2k-1, 2k) into 1 linear fetch
	float offsets[26] = {0};
	float weights[26] = {0};
	int tap_count = 0;
	offsets[tap_count] = 0.0f;
	weights[tap_count] = static_cast<float>(raw_w[0]);
	++tap_count;
	for (int i = 1; i <= radius && tap_count < 26; i += 2) {
		if (i + 1 <= radius) {
			double w1 = raw_w[i], w2 = raw_w[i + 1];
			double wt = w1 + w2;
			offsets[tap_count] = static_cast<float>((i * w1 + (i + 1) * w2) / wt);
			weights[tap_count] = static_cast<float>(wt);
		} else {
			offsets[tap_count] = static_cast<float>(i);
			weights[tap_count] = static_cast<float>(raw_w[i]);
		}
		++tap_count;
	}

	std::vector<float> init_img(static_cast<size_t>(w) * h * 4, 0.0f);
	for (int y = h/4; y < 3*h/4; ++y)
		for (int x = w/4; x < 3*w/4; ++x) {
			size_t idx = (static_cast<size_t>(y) * w + x) * 4;
			init_img[idx+0] = 0.85f; init_img[idx+1] = 0.35f; init_img[idx+2] = 0.25f; init_img[idx+3] = 1.0f;
		}

	GLuint tex[3], fbo[2], vao;
	glGenTextures(3, tex);
	for (int i = 0; i < 3; ++i) {
		glBindTexture(GL_TEXTURE_2D, tex[i]);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, i == 0 ? init_img.data() : nullptr);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	}
	glGenFramebuffers(2, fbo);
	for (int i = 0; i < 2; ++i) {
		glBindFramebuffer(GL_FRAMEBUFFER, fbo[i]);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex[i + 1], 0);
	}
	glGenVertexArrays(1, &vao);
	glBindVertexArray(vao);

	glUseProgram(prog);
	glUniform1i(glGetUniformLocation(prog, "uTex"), 0);
	glUniform1i(glGetUniformLocation(prog, "uTapCount"), tap_count);
	glUniform1fv(glGetUniformLocation(prog, "uOffsets"), 26, offsets);
	glUniform1fv(glGetUniformLocation(prog, "uWeights"), 26, weights);
	GLint uDir = glGetUniformLocation(prog, "uDir");

	std::vector<unsigned char> readbuf(static_cast<size_t>(w) * h * 4);
	std::vector<double> gpu_samples, rb_samples;

	for (int f = 0; f <= iters; ++f) {
		glFinish();
		Clock::time_point t0 = Clock::now();
		glViewport(0, 0, w, h);
		glDisable(GL_BLEND);

		// Horizontal pass
		glBindFramebuffer(GL_FRAMEBUFFER, fbo[0]);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, tex[0]);
		glUniform2f(uDir, 1.0f / w, 0.0f);
		glDrawArrays(GL_TRIANGLES, 0, 3);

		// Vertical pass
		glBindFramebuffer(GL_FRAMEBUFFER, fbo[1]);
		glBindTexture(GL_TEXTURE_2D, tex[1]);
		glUniform2f(uDir, 0.0f, 1.0f / h);
		glDrawArrays(GL_TRIANGLES, 0, 3);

		glFinish();
		double dt_gpu = ms_since(t0);

		glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo[1]);
		glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, readbuf.data());
		glFinish();
		double dt_rb = ms_since(t0);

		if (f > 0) {
			gpu_samples.push_back(dt_gpu);
			rb_samples.push_back(dt_rb);
		}
	}

	glDeleteVertexArrays(1, &vao);
	glDeleteFramebuffers(2, fbo);
	glDeleteTextures(3, tex);
	glDeleteProgram(prog);

	out_gpu_ms = median_of(gpu_samples);
	out_readback_ms = median_of(rb_samples);
}

/* === Workload 3: 200 Affine-Transformed Cutout Sprites + Alpha Blend ===== */

static double bench_sprites_cpu(const Renderer::Handle& renderer, int w, int h, int count, int frames)
{
	// Pre-cached 256x256 cutout sprite surface (matching DrawingSpriteCache!)
	SurfaceResource::Handle sprite = new SurfaceResource();
	sprite->create(256, 256);
	{
		SurfaceResource::LockWrite<SurfaceSW> lock(sprite);
		synfig::Surface& s = lock->get_surface();
		for (int y = 0; y < 256; ++y)
			for (int x = 0; x < 256; ++x) {
				float dx = (x - 128.0f) / 128.0f;
				float dy = (y - 128.0f) / 128.0f;
				float r2 = dx*dx + dy*dy;
				s[y][x] = (r2 < 0.8f) ? Color(0.2f + 0.6f*(x/256.f), 0.5f, 0.8f, 1.0f) : Color(0, 0, 0, 0);
			}
	}

	std::vector<double> samples;
	for (int f = 0; f <= frames; ++f) {
		SurfaceResource::Handle target = new SurfaceResource();
		target->create(w, h);

		Clock::time_point t0 = Clock::now();
		Task::Handle acc;
		for (int i = 0; i < count; ++i) {
			TaskSurface::Handle ts = new TaskSurface();
			ts->target_surface = sprite;
			ts->target_rect = RectInt(0, 0, 256, 256);
			ts->source_rect = Rect(Vector(-1.0, -1.0), Vector(1.0, 1.0));
			ts->use_source_bounds = true;

			TaskTransformationAffine::Handle ta = new TaskTransformationAffine();
			ta->interpolation = Color::INTERPOLATION_LINEAR;
			const double ang = f * 0.15 + i * 0.27;
			const double sc = 0.16;
			const double tx = -0.8 + 1.6 * ((i % 20) / 19.0);
			const double ty = -0.75 + 1.5 * ((i / 20) / 9.0);
			Matrix m;
			m.m00 = sc * std::cos(ang); m.m01 = sc * std::sin(ang);
			m.m10 = -sc * std::sin(ang); m.m11 = sc * std::cos(ang);
			m.m20 = tx; m.m21 = ty;
			ta->transformation->matrix = m;
			ta->sub_task() = ts;
			ta->target_surface = target;
			ta->target_rect = RectInt(0, 0, w, h);
			ta->source_rect = Rect(Vector(-1.0, -1.0), Vector(1.0, 1.0));

			if (!acc) {
				acc = ta;
			} else {
				TaskBlend::Handle tb = new TaskBlend();
				tb->blend_method = Color::BLEND_COMPOSITE;
				tb->amount = 1.0f;
				tb->target_surface = target;
				tb->target_rect = RectInt(0, 0, w, h);
				tb->source_rect = Rect(Vector(-1.0, -1.0), Vector(1.0, 1.0));
				tb->sub_task_a() = acc;
				tb->sub_task_b() = ta;
				acc = tb;
			}
		}
		renderer->run(acc);
		double dt = ms_since(t0);
		if (f > 0) samples.push_back(dt);
	}
	return median_of(samples);
}

static void bench_sprites_gpu(int w, int h, int count, int frames, double& out_gpu_ms, double& out_readback_ms)
{
	const char* vs_src = R"(
		#version 330 core
		layout(location = 0) in vec2 aPos;
		layout(location = 1) in vec2 aUV;
		out vec2 vUV;
		void main() {
			vUV = aUV;
			gl_Position = vec4(aPos, 0.0, 1.0);
		}
	)";
	const char* fs_src = R"(
		#version 330 core
		in vec2 vUV;
		uniform sampler2D uTex;
		out vec4 FragColor;
		void main() { FragColor = texture(uTex, vUV); }
	)";
	GLuint prog = compile_program(vs_src, fs_src);

	std::vector<unsigned char> spr_px(256 * 256 * 4, 0);
	for (int y = 0; y < 256; ++y)
		for (int x = 0; x < 256; ++x) {
			float dx = (x - 128.0f) / 128.0f, dy = (y - 128.0f) / 128.0f;
			if (dx*dx + dy*dy < 0.8f) {
				size_t idx = (y * 256 + x) * 4;
				spr_px[idx+0] = static_cast<unsigned char>((0.2f + 0.6f*(x/256.f)) * 255);
				spr_px[idx+1] = 128; spr_px[idx+2] = 204; spr_px[idx+3] = 255;
			}
		}

	GLuint spr_tex, dst_tex, fbo, vao, vbo;
	glGenTextures(1, &spr_tex);
	glBindTexture(GL_TEXTURE_2D, spr_tex);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 256, 256, 0, GL_RGBA, GL_UNSIGNED_BYTE, spr_px.data());
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	glGenTextures(1, &dst_tex);
	glBindTexture(GL_TEXTURE_2D, dst_tex);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);

	glGenFramebuffers(1, &fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, dst_tex, 0);

	glGenVertexArrays(1, &vao);
	glGenBuffers(1, &vbo);
	glBindVertexArray(vao);
	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));

	std::vector<float> quad_verts;
	quad_verts.reserve(static_cast<size_t>(count) * 6 * 4);
	std::vector<unsigned char> readbuf(static_cast<size_t>(w) * h * 4);
	std::vector<double> gpu_samples, rb_samples;

	for (int f = 0; f <= frames; ++f) {
		glFinish();
		Clock::time_point t0 = Clock::now();

		quad_verts.clear();
		const float cx_uv[6][4] = {
			{-1,-1, 0,0}, {1,-1, 1,0}, {1,1, 1,1},
			{-1,-1, 0,0}, {1,1, 1,1}, {-1,1, 0,1}
		};
		for (int i = 0; i < count; ++i) {
			const float ang = static_cast<float>(f * 0.15 + i * 0.27);
			const float sc = 0.16f;
			const float c = sc * std::cos(ang), s = sc * std::sin(ang);
			const float tx = static_cast<float>(-0.8 + 1.6 * ((i % 20) / 19.0));
			const float ty = static_cast<float>(-0.75 + 1.5 * ((i / 20) / 9.0));
			for (int k = 0; k < 6; ++k) {
				float lx = cx_uv[k][0], ly = cx_uv[k][1];
				quad_verts.push_back(lx * c - ly * s + tx);
				quad_verts.push_back(lx * s + ly * c + ty);
				quad_verts.push_back(cx_uv[k][2]);
				quad_verts.push_back(cx_uv[k][3]);
			}
		}

		glBindFramebuffer(GL_FRAMEBUFFER, fbo);
		glViewport(0, 0, w, h);
		glClearColor(0, 0, 0, 0);
		glClear(GL_COLOR_BUFFER_BIT);
		glEnable(GL_BLEND);
		glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
		glUseProgram(prog);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, spr_tex);
		glUniform1i(glGetUniformLocation(prog, "uTex"), 0);
		glBindBuffer(GL_ARRAY_BUFFER, vbo);
		glBufferData(GL_ARRAY_BUFFER, quad_verts.size() * sizeof(float), quad_verts.data(), GL_STREAM_DRAW);
		glDrawArrays(GL_TRIANGLES, 0, count * 6);
		glFinish();
		double dt_gpu = ms_since(t0);

		glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
		glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, readbuf.data());
		glFinish();
		double dt_rb = ms_since(t0);

		if (f > 0) {
			gpu_samples.push_back(dt_gpu);
			rb_samples.push_back(dt_rb);
		}
	}

	glDeleteBuffers(1, &vbo);
	glDeleteVertexArrays(1, &vao);
	glDeleteFramebuffers(1, &fbo);
	glDeleteTextures(1, &dst_tex);
	glDeleteTextures(1, &spr_tex);
	glDeleteProgram(prog);

	out_gpu_ms = median_of(gpu_samples);
	out_readback_ms = median_of(rb_samples);
}

/* === Workload 4: Per-Pixel ColorMatrix + Gamma (walk/sita surprise!) ===== */

static double bench_color_gamma_cpu(const Renderer::Handle& renderer, int w, int h, int iters)
{
	SurfaceResource::Handle src_surf = new SurfaceResource();
	src_surf->create(w, h);
	{
		SurfaceResource::LockWrite<SurfaceSW> lock(src_surf);
		synfig::Surface& s = lock->get_surface();
		for (int y = 0; y < h; ++y)
			for (int x = 0; x < w; ++x)
				s[y][x] = Color(0.6f, 0.4f, 0.3f, 1.0f);
	}

	std::vector<double> samples;
	for (int f = 0; f <= iters; ++f) {
		SurfaceResource::Handle mid_surf = new SurfaceResource();
		mid_surf->create(w, h);
		SurfaceResource::Handle dst_surf = new SurfaceResource();
		dst_surf->create(w, h);

		Clock::time_point t0 = Clock::now();
		TaskSurface::Handle ts = new TaskSurface();
		ts->target_surface = src_surf;
		ts->target_rect = RectInt(0, 0, w, h);
		ts->source_rect = Rect(Vector(0, 0), Vector(w, h));

		TaskPixelColorMatrix::Handle cm = new TaskPixelColorMatrix();
		cm->matrix.set_saturation(1.15f);
		cm->sub_task() = ts;
		cm->target_surface = mid_surf;
		cm->target_rect = RectInt(0, 0, w, h);
		cm->source_rect = Rect(Vector(0, 0), Vector(w, h));

		TaskPixelGamma::Handle gm = new TaskPixelGamma();
		gm->gamma = Gamma(2.2);
		gm->sub_task() = cm;
		gm->target_surface = dst_surf;
		gm->target_rect = RectInt(0, 0, w, h);
		gm->source_rect = Rect(Vector(0, 0), Vector(w, h));

		renderer->run(gm);
		double dt = ms_since(t0);
		if (f > 0) samples.push_back(dt);
	}
	return median_of(samples);
}

static void bench_color_gamma_gpu(int w, int h, int iters, double& out_gpu_ms, double& out_readback_ms)
{
	const char* vs_src = R"(
		#version 330 core
		out vec2 vUV;
		void main() {
			vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
			vUV = p * 0.5 + 0.5;
			gl_Position = vec4(p, 0.0, 1.0);
		}
	)";
	const char* fs_src = R"(
		#version 330 core
		in vec2 vUV;
		uniform sampler2D uTex;
		uniform mat3 uMat;
		uniform float uGamma;
		out vec4 FragColor;
		void main() {
			vec4 c = texture(uTex, vUV);
			vec3 rgb = max(vec3(0.0), uMat * c.rgb);
			FragColor = vec4(pow(rgb, vec3(uGamma)), c.a);
		}
	)";
	GLuint prog = compile_program(vs_src, fs_src);

	std::vector<float> init_img(static_cast<size_t>(w) * h * 4, 0.5f);
	GLuint src_tex, dst_tex, fbo, vao;
	glGenTextures(1, &src_tex);
	glBindTexture(GL_TEXTURE_2D, src_tex);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, init_img.data());
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

	glGenTextures(1, &dst_tex);
	glBindTexture(GL_TEXTURE_2D, dst_tex);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);

	glGenFramebuffers(1, &fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, dst_tex, 0);

	glGenVertexArrays(1, &vao);
	glBindVertexArray(vao);

	const float mat3[9] = { 1.1f, -0.05f, -0.05f, -0.05f, 1.1f, -0.05f, -0.05f, -0.05f, 1.1f };
	glUseProgram(prog);
	glUniform1i(glGetUniformLocation(prog, "uTex"), 0);
	glUniformMatrix3fv(glGetUniformLocation(prog, "uMat"), 1, GL_FALSE, mat3);
	glUniform1f(glGetUniformLocation(prog, "uGamma"), 1.0f / 2.2f);

	std::vector<unsigned char> readbuf(static_cast<size_t>(w) * h * 4);
	std::vector<double> gpu_samples, rb_samples;

	for (int f = 0; f <= iters; ++f) {
		glFinish();
		Clock::time_point t0 = Clock::now();
		glBindFramebuffer(GL_FRAMEBUFFER, fbo);
		glViewport(0, 0, w, h);
		glDisable(GL_BLEND);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, src_tex);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		glFinish();
		double dt_gpu = ms_since(t0);

		glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
		glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, readbuf.data());
		glFinish();
		double dt_rb = ms_since(t0);

		if (f > 0) {
			gpu_samples.push_back(dt_gpu);
			rb_samples.push_back(dt_rb);
		}
	}

	glDeleteVertexArrays(1, &vao);
	glDeleteFramebuffers(1, &fbo);
	glDeleteTextures(1, &dst_tex);
	glDeleteTextures(1, &src_tex);
	glDeleteProgram(prog);

	out_gpu_ms = median_of(gpu_samples);
	out_readback_ms = median_of(rb_samples);
}

int main(int /*argc*/, char** argv)
{
	OS::fallback_binary_path = filesystem::Path(argv[0]);
	Main synfig_main(OS::get_binary_path().parent_path().parent_path().u8string());

	GpuContext gpu;
	if (!gpu.init()) {
		std::cerr << "ERROR: Failed to initialize headless EGL/OpenGL context." << std::endl;
		return 1;
	}

	std::cout << "GPU Renderer: " << gpu.renderer_str << std::endl;
	std::cout << "GL Version:   " << gpu.version_str << std::endl;
	std::cout << std::endl;

	Renderer::Handle sw_preview = Renderer::get_renderer("software-preview");
	Renderer::Handle sw_full    = Renderer::get_renderer("software");

	const int resolutions[2][2] = { {960, 540}, {1920, 1080} };
	for (int r = 0; r < 2; ++r) {
		const int w = resolutions[r][0], h = resolutions[r][1];
		std::cout << "=== Resolution " << w << "x" << h << " ===" << std::endl;

		// 1. Regions / Outlines (200 animated 12-vertex non-convex shapes)
		double reg_cpu = bench_regions_cpu(sw_preview, w, h, 200, 12, 10);
		double reg_gpu = 0, reg_rb = 0;
		bench_regions_gpu(w, h, 200, 12, 15, reg_gpu, reg_rb);
		std::printf("  Regions (200x12v):  CPU=%7.2f ms | GPU(VRAM)=%6.2f ms (%5.1fx) | GPU+Readback=%6.2f ms (%4.1fx)\n",
			reg_cpu, reg_gpu, reg_cpu / std::max(0.01, reg_gpu), reg_rb, reg_cpu / std::max(0.01, reg_rb));

		// 2. Gaussian Blur (sigma=12px)
		double blur_fast_cpu = bench_blur_cpu(sw_full, w, h, Blur::FASTGAUSSIAN, 12.0, 8);
		double blur_gauss_cpu = bench_blur_cpu(sw_full, w, h, Blur::GAUSSIAN, 12.0, 5);
		double blur_gpu = 0, blur_rb = 0;
		bench_blur_gpu(w, h, 12.0, 15, blur_gpu, blur_rb);
		std::printf("  Blur FastGauss 12p: CPU=%7.2f ms | GPU(VRAM)=%6.2f ms (%5.1fx) | GPU+Readback=%6.2f ms (%4.1fx)\n",
			blur_fast_cpu, blur_gpu, blur_fast_cpu / std::max(0.01, blur_gpu), blur_rb, blur_fast_cpu / std::max(0.01, blur_rb));
		std::printf("  Blur FFT Gauss 12p: CPU=%7.2f ms | GPU(VRAM)=%6.2f ms (%5.1fx) | GPU+Readback=%6.2f ms (%4.1fx)\n",
			blur_gauss_cpu, blur_gpu, blur_gauss_cpu / std::max(0.01, blur_gpu), blur_rb, blur_gauss_cpu / std::max(0.01, blur_rb));

		// 3. 200 Affine Cutout Sprites + Alpha Blend
		double spr_cpu = bench_sprites_cpu(sw_preview, w, h, 200, 8);
		double spr_gpu = 0, spr_rb = 0;
		bench_sprites_gpu(w, h, 200, 15, spr_gpu, spr_rb);
		std::printf("  Sprites (200x256):  CPU=%7.2f ms | GPU(VRAM)=%6.2f ms (%5.1fx) | GPU+Readback=%6.2f ms (%4.1fx)\n",
			spr_cpu, spr_gpu, spr_cpu / std::max(0.01, spr_gpu), spr_rb, spr_cpu / std::max(0.01, spr_rb));

		// 4. Full-frame ColorMatrix + Gamma
		double cg_cpu = bench_color_gamma_cpu(sw_full, w, h, 8);
		double cg_gpu = 0, cg_rb = 0;
		bench_color_gamma_gpu(w, h, 15, cg_gpu, cg_rb);
		std::printf("  ColorMat + Gamma:   CPU=%7.2f ms | GPU(VRAM)=%6.2f ms (%5.1fx) | GPU+Readback=%6.2f ms (%4.1fx)\n",
			cg_cpu, cg_gpu, cg_cpu / std::max(0.01, cg_gpu), cg_rb, cg_cpu / std::max(0.01, cg_rb));

		std::cout << std::endl;
	}
	return 0;
}
