# LumaFix Native C++ Engine Architecture (`lumafix_core`)

## 1. Overview

`lumafix_core` is a modular C++17 image-processing engine exposed to Flutter/Dart via a stable C-compatible ABI (`native/lumafix_core/include/lumafix_engine.h`) and bound through `dart:ffi` (`lib/core/native_engine/lumafix_ffi.dart`).

```text
Flutter UI / EditorScreen
  └── ImagePipeline (lib/core/image_engine/image_pipeline.dart)
        ├── Interactive Preview (no Geometry/Portrait/Masks):
        │     └── NativePreviewWorker (persistent Isolate)
        │           └── NativeRenderSession (LumaFixSession) -> lumafix_core
        ├── Interactive Preview (with Geometry/Portrait/Masks):
        │     └── compute(_isolatePreviewExtendedEntry) -> lumafix_core
        ├── Full-Resolution Export:
        │     └── compute(_isolateProcessEntry) -> Geometry -> Resize -> Portrait -> Pipeline -> Masks
        └── Fallback (EngineMode.dartOnly or missing native lib):
              └── Pure Dart Engine (package:image + FilterKernels + PortraitEngine + MaskEngine)
```

## 2. Native Module Structure (`native/lumafix_core/src/`)

| Module | Files | Responsibility |
|---|---|---|
| **Core** | `core/thread_pool.{h,cpp}` | Bounded persistent thread pool (`clamp(hw_concurrency, 2, 6)`) with row-strip work stealing and lock-free `std::atomic<uint64_t>` cancellation. |
| **Memory** | `core/buffer_pool.{h,cpp}` | Thread-safe `BufferPool` + RAII `ScopedScratchBuffer` (64 MB cache cap, buffers >32 MB freed immediately). |
| **SIMD** | `core/simd_utils.h` | ARM NEON (`__ARM_NEON` / `__aarch64__`) row swizzle, float32x4 Rec.709 monochrome, and O(N) sliding-window box blur with portable scalar fallbacks. |
| **Color** | `color/tone_lut.{h,cpp}`, `color/hsl_mixer.{h,cpp}`, `color/skin_detect.h` | Fritsch-Carlson monotonic cubic spline curves, composite 1D RGB LUTs, 720-entry 0.5° HSL Hue LUT, and YCbCr/HSL skin-tone protection. |
| **Filters** | `filters/effects_kernels.{h,cpp}` | Parallel Structure, skin-protected Laplacian Sharpening, downsampled Diffusion Bloom/Glow, Chromatic Aberration, and O(N) cache-friendly separable Lens Blur. |
| **Geometry** | `geometry/geometry_ops.{h,cpp}` | Orthogonal 90°/180°/270° fast-path, continuous bilinear straighten rotation, horizontal/vertical flips, normalized crop, and multithreaded bilinear resize. |
| **Portrait** | `portrait/portrait_ops.{h,cpp}` | Ring/ray blemish inpainting, 256-entry Gaussian range-LUT 5×5 YCbCr bilateral skin smoothing, and midtone skin brightening. |
| **Masks** | `masks/mask_ops.{h,cpp}` | Hermite smoothstep brush/erase stroke rasterizer and multithreaded selective mask blending (raster, brush, linear, radial + rubylith overlay). |
| **Analysis** | `analysis/histogram.{h,cpp}` | Parallel 256-bin R, G, B, and Luma histogram computation. |
| **Pipeline** | `pipeline/pipeline_executor.{h,cpp}` | Fast-paths (Neutral, Tone-only, Tone+Sat) + fused general pixel pass with deterministic spatial film grain. |
| **Vision** | `lumafix_vision.{h,mm}` | Apple Vision `VNGeneratePersonSegmentationRequest` on macOS/iOS + multithreaded C++ skin/spatial fallback on Android/Linux/Windows. |
| **C ABI** | `lumafix_engine_c_api.cpp` | Exception-safe C ABI entrypoints and `LumaFixSession` lifecycle management. |

## 3. FFI & Memory Ownership Rules

1. **C ABI Boundary:** Only POD C structs, primitive types, and opaque handles (`LumaFixSession*`) cross FFI. C++ exceptions are caught inside every C entrypoint and mapped to `LumaFixStatus`.
2. **Stateless Calls:** Caller owns `src->data`, `dst->data`, and descriptor structs. Native functions never free or reallocate caller-owned buffers.
3. **Persistent Sessions (`LumaFixSession`):**
   - `lumafix_session_create` copies the immutable preview source buffer into native-owned storage and pre-allocates a reusable output buffer.
   - `lumafix_session_cancel(session, gen)` atomically advances `cancel_generation` without acquiring `render_mutex`, aborting active row strips at the next strip boundary.
   - `lumafix_session_render` returns `LUMAFIX_STATUS_CANCELLED` (`1`) if superseded; otherwise populates `out_view` (valid until next `render`, `update_source`, or `destroy`).
   - `lumafix_session_destroy` sets `cancel_generation = UINT64_MAX`, waits for `render_mutex`, and frees all session storage.
   - Dart's `NativeRenderSession.dispose()` is idempotent and guards against use-after-dispose with `StateError`.

## 4. Build & Verification Instructions

### Host macOS (Tests & Benchmarks)
```bash
cmake -S native/lumafix_core -B native/lumafix_core/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build native/lumafix_core/build
./native/lumafix_core/build/test_lumafix_engine
./native/lumafix_core/build/bench_lumafix_engine
flutter test test/core/
```

### Android (NDK CMake)
Integrated via `android/app/build.gradle.kts` (`externalNativeBuild.cmake`) for `arm64-v8a`, `armeabi-v7a`, and `x86_64`.

### iOS (Static CMake + Force-Load)
Integrated via `ios/scripts/build_lumafix_core.sh`, `ios/Runner.xcodeproj/project.pbxproj` (`Build lumafix_core` phase), and `ios/Flutter/{Debug,Release}.xcconfig` (`-force_load` + `DEAD_CODE_STRIPPING = NO`). Dart loads symbols via `DynamicLibrary.process()` in `LumaFixNativeEngine.load()`.

## 5. Platform Compatibility Matrix

| Platform | Architecture(s) | Library Form | Vision Segmentation | Status |
|---|---|---|---|---|
| **macOS** | `arm64` | `liblumafix_core.dylib` | Apple Vision (`VNGeneratePersonSegmentationRequest`) | Verified (host tests + benchmarks) |
| **iOS Simulator** | `arm64`, `x86_64` | `liblumafix_core.a` (static force-load) | Apple Vision | Verified (CMake static build + 25 `_lumafix_*` symbols via `nm -gU`) |
| **iOS Device** | `arm64` | `liblumafix_core.a` (static force-load) | Apple Vision | Verified (CMake static build + 25 `_lumafix_*` symbols via `nm -gU`; unsigned) |
| **Android** | `arm64-v8a`, `armeabi-v7a`, `x86_64` | `liblumafix_core.so` | C++ skin + spatial fallback | Verified (NDK 28.2 CMake builds; physical device runtime not tested) |

## 6. Known Limitations & Future Roadmap

- **Image Codecs (JPEG/PNG/HEIC):** Decoding and encoding still use pure Dart `package:image` during import/export. Platform-native codecs (iOS ImageIO / Android `BitmapFactory` & `Bitmap.compress`) are the highest-leverage next optimization for multi-megapixel export wall time.
- **GPU Compute (Metal / Vulkan):** Intentionally deferred; CPU thread pool + NEON already achieves ~11.4 ms for the full fused preview pipeline at 1200×670.
- **On-Device Benchmarking:** Current benchmarks were measured on host Apple Silicon (`darwin-arm64`). Thermal and memory profiling on physical iOS and Android devices remains a future verification step.
