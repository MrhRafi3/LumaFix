# LumaFix Native Engine Performance Benchmarks

## Test Environment

- **Hardware:** Apple Silicon `arm64` (macOS 27.2.1 `darwin-arm64`)
- **Compiler:** AppleClang 21.0.0 (`C++17`, `-O3` Release)
- **Methodology:** `native/lumafix_core/benchmarks/bench_lumafix_engine.cpp` — 50 measured iterations after 5 warm-up runs for `1200×670` (preview); 20 runs for `1080p`; 15 runs for `12 MP`; 5 runs for `24 MP`; 3 runs for `48 MP`.
- **Note:** All measurements below are host Apple Silicon (`darwin-arm64`) results, distinct from physical iOS/Android mobile device measurements.

## Before vs. After Native C++ Benchmarks (`bench_lumafix_engine`)

| Benchmark | Resolution | Before (Median) | After (Median) | Speedup |
|---|---|---:|---:|---:|
| Neutral (Zero-op Copy) | 1200×670 (0.8 MP) | 0.10 ms | 0.08 ms | 1.25× |
| Tone Only (Exp +20, Con +25) | 1200×670 (0.8 MP) | 1.17 ms | 0.53 ms | 2.21× |
| Tone Only In-Place | 1200×670 (0.8 MP) | 1.17 ms | 0.55 ms | 2.13× |
| Saturation Only (+25) | 1200×670 (0.8 MP) | 2.83 ms | 0.75 ms | 3.77× |
| Fused Tone+Sat Out-of-Place | 1200×670 (0.8 MP) | 2.84 ms | 0.74 ms | 3.84× |
| Full Monochrome (Sat -100) | 1200×670 (0.8 MP) | 2.24 ms | 0.68 ms | 3.29× |
| Phase 3 Full Tone (Curves+Color+Sat) | 1200×670 (0.8 MP) | 2.87 ms | 0.75 ms | 3.83× |
| Standalone Vibrance (+35) | 1200×670 (0.8 MP) | 6.46 ms | 1.68 ms | 3.85× |
| Standalone Clarity (+30) | 1200×670 (0.8 MP) | 4.72 ms | 1.47 ms | 3.21× |
| Standalone Vignette (-45) | 1200×670 (0.8 MP) | 3.70 ms | 1.42 ms | 2.61× |
| **Phase 6 Unified Pipeline (All Fused)** | **1200×670 (0.8 MP)** | **48.06 ms** | **11.44 ms** | **4.20×** |
| **12 MP Full Tone (Curves+Tone+Sat)** | **4000×3000 (12 MP)** | **102.89 ms** | **26.04 ms** | **3.95×** |
| **12 MP Phase 6 Unified Pipeline** | **4000×3000 (12 MP)** | **798.11 ms** | **167.40 ms** | **4.77×** |

## New Stage A & Stage D Kernels & Multi-Resolution Scaling (Post-Optimization)

| Benchmark | Resolution | Median | P95 |
|---|---|---:|---:|
| HSL 8-Band Mixer (720-entry Hue LUT) | 1200×670 (0.8 MP) | 2.78 ms | 2.93 ms |
| Lens Blur (strength 60, O(N) sliding) | 1200×670 (0.8 MP) | 2.13 ms | 2.38 ms |
| Sharpening (strength 50) | 1200×670 (0.8 MP) | 1.55 ms | 1.84 ms |
| Geometry (5° straighten + crop) | 1200×670 (0.8 MP) | 1.67 ms | 2.44 ms |
| Portrait (SkinSmooth 60 + Brighten 20) | 1200×670 (0.8 MP) | 8.67 ms | 10.09 ms |
| Selective Mask (Radial + Tone) | 1200×670 (0.8 MP) | 1.99 ms | 2.10 ms |
| Histogram (R/G/B/Luma) | 1200×670 (0.8 MP) | 0.50 ms | 0.51 ms |
| Unified Pipeline — 1080p | 1920×1080 (2.1 MP) | 28.81 ms | 33.79 ms |
| Unified Pipeline — 24 MP | 6000×4000 (24 MP) | 325.10 ms | 343.59 ms |
| Unified Pipeline — 48 MP | 8000×6000 (48 MP) | 653.49 ms | 655.10 ms |
