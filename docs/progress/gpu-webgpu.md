# GPU Rendering Backend (WebGPU — Metal / D3D12 / Vulkan)

## Summary
Implemented the production WebGPU Cobra rendering backend (`RendererWGPU` / `RendererPreviewWGPU`) using `wgpu-native v29.0.1.1` (native Metal on Apple Silicon, D3D12/Vulkan on Windows, Vulkan on Linux), with automatic hybrid CPU↔GPU fallback, single-pass batched 4× MSAA vector rasterization, zero-allocation ring buffers, and pooled GPU textures.

## Architecture & Key Changes
- **Cross-Platform CMake & Packaging (`cmake/FindWGPUNative.cmake`, `CMakeLists.txt`, `synfig-core/src/synfig/CMakeLists.txt`):**
  - Automatically locates `WGPU_NATIVE_ROOT` or downloads `wgpu-native v29.0.1.1` for Linux (`x86_64`/`aarch64`), macOS (`arm64` Apple Silicon / `x86_64`), and Windows (`x86_64-gnu` / `msvc`).
  - Stages and installs `libwgpu_native.{so,dylib}` / `wgpu_native.dll` for self-contained AppImage, macOS `.dmg`, and Windows NSIS bundles (`IMPORTED_NO_SONAME TRUE` on Linux for clean `DT_NEEDED`).
- **WebGPU Context, Batcher & Pooled Surfaces (`synfig-core/src/synfig/rendering/wgpu/`):**
  - `Context`: Lazy initialization (0 ms overhead for software CLI renders), hardware vs fallback adapter detection, batched `WGPUCommandEncoder` (single `wgpuQueueSubmit` per frame), 4 MB uniform ring + 8 MB vertex ring, persistent dynamic-offset bind groups, recycled `SurfaceWGPU` texture pool, and VRAM-budgeted exact-size 4× MSAA targets (`storeOp = Discard` for Apple Silicon Metal TBDR on-chip tile memory).
  - `SurfaceWGPU`: Premultiplied `RGBA16Float` textures (universally filterable, renderable, 4× MSAA, HDR-safe across Metal/D3D12/Vulkan) with portable IEEE 754 f32↔f16 boundary conversion.
- **All 6 Core Cobra GPU Tasks & WGSL Shaders (`synfig-core/src/synfig/rendering/wgpu/task/`):**
  - `TaskContourWGPU`: Single-pass batched 4× MSAA stencil-then-cover vector rasterizer (`WINDING_NON_ZERO` & `WINDING_EVEN_ODD`, adaptive conic/cubic Bezier flattening, tight-rect auto-clearing stencil cover quad, hardware premultiplied SrcOver blend, plus full 25-mode + `invert` composite fallback).
  - `TaskTransformationAffineWGPU`: Nearest / Linear / Cosine / Catmull-Rom Cubic affine resampling + edge AA + blend.
  - `TaskBlendWGPU`: Full 25-mode Synfig `Color::blend()` port in WGSL.
  - `TaskBlurWGPU`: 2-pass separable GPU Gaussian / FastGaussian / Box blur with automatic software fallback for rare 2D Disc/Cross or >127 px radii.
  - `TaskPixelColorMatrixWGPU`: Full 5×4 ColorMatrix in WGSL.
  - `TaskPixelGammaWGPU`: Per-channel signed power gamma correction in WGSL.
- **Hybrid Optimizer Fix (`synfig-core/src/synfig/rendering/common/optimizer/optimizerblendtotarget.cpp`):**
  - Prevented `OptimizerBlendToTarget` from merging SW fallback tasks directly onto GPU target surfaces, eliminating mid-frame GPU→CPU→GPU stalls (`TaskRadialGradientSW` in `sita.sif` dropped from 449.7 ms → 0.38 ms).
- **Renderer Registration, Studio UI & CLI (`renderer.cpp`, `canvasview.cpp`):**
  - Registered `"gpu"` (`Cobra (GPU - WebGPU)`) and `"gpu-preview"` (`Cobra Preview (GPU - WebGPU)`), with `TaskWGPU` priority + automatic `TaskSW` fallback and graceful fallback to software when no WebGPU adapter is present (`LULLABY_DISABLE_WGPU=1` supported).
  - Work Area toolbar adds `GPU Preview` and `GPU` and automatically selects `gpu-preview` when a hardware GPU adapter is detected, while keeping `lullaby-render` defaulting to bit-exact CPU `software` for render farm determinism (`--renderer=gpu` available for fast local exports).

## Verification (AMD Radeon Vega 8 Vulkan Hardware)
- `test_lullaby_wgpu`: **100% passed** (0.28s) — `SurfaceWGPU` roundtrip (`max_diff=0.00072`), 18 Synfig blend modes (`diff<0.005`), ColorMatrix (`max_diff=0.00043`), Gamma (`max_diff=0.00066`), Affine (`mean_diff=0.0066`), FastGaussian Blur (`mean_diff=0.0030`), 4× MSAA self-intersecting star Contours (`NON_ZERO`/`EVEN_ODD`/`invert`, `mean_diff=0.0025–0.0034`).
- `sita.sif` (960×540 real character rig, 396 contours/frame): `mean_abs_diff = 0.00122` vs Cobra SW; `ContourWGPU` 17.6 ms/frame, `PixelGammaWGPU` 0.035 ms/frame, `BlurWGPU` 0.2 ms/blur.
- Heavy 1080p Gaussian Blur + ColorCorrect (10 frames): **30.35s (SW) → 1.91s (GPU) = 15.9× faster end-to-end!**
- Full CTest suite: **37/37 passed** (plus verified clean fallback with `LULLABY_DISABLE_WGPU=1`).
