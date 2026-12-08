# Lullaby GPU Render Study Prototype (T3.6)

Standalone benchmark comparing Cobra Software CPU tasks (`libsynfig`) against real GPU shaders via headless EGL + OpenGL 3.3/4.6 Core (`libepoxy`).

## Workloads
1. **Regions & Outlines (`TaskContourSW` vs GPU Stencil-then-Cover + 8× MSAA):** 200 animated 12-vertex non-convex polygons.
2. **Gaussian Blur (`TaskBlurSW` FastGaussian & FFT Gaussian vs GPU 2-Pass Separable Bilinear Tap-Paired Shader):** σ = 12 px in RGBA16F linear space.
3. **Affine Cutout Sprites + Alpha Blend (`TaskTransformationAffineSW` + `TaskBlendSW` vs GPU Textured Quad Batch):** 200 rotated/scaled 256×256 sprites.
4. **Per-Pixel Color Matrix + Gamma (`TaskPixelColorMatrixSW` + `TaskPixelGammaSW` vs GPU Fragment Shader).**

Each GPU workload reports both **VRAM-only** time (simulating direct `CAMetalLayer` / WebGPU swapchain presentation) and **GPU + CPU Readback** time (`glReadPixels`).

## Building & Running (Linux with DRI GPU)
```bash
c++ -O3 -std=gnu++11 bench/gpu_proto/gpu_proto.cpp \
  -I synfig-core/src \
  $(pkg-config --cflags sigc++-2.0 glibmm-2.4 giomm-2.4 libxml++-2.6 epoxy egl) \
  -L build/output/Release/lib -Wl,-rpath,build/output/Release/lib \
  -lsynfig $(pkg-config --libs epoxy egl glibmm-2.4 giomm-2.4) \
  -o build/output/Release/bin/lullaby-gpu-proto

./build/output/Release/bin/lullaby-gpu-proto
```

See [`docs/T3.6-GPU-RENDER-STUDY.md`](../../docs/T3.6-GPU-RENDER-STUDY.md) for the full report and analysis.
