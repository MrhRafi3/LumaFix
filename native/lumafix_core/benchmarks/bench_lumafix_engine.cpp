#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <numeric>
#include <vector>

#include "lumafix_engine.h"

struct BenchmarkStats {
    double min_ms;
    double max_ms;
    double mean_ms;
    double median_ms;
    double p95_ms;
};

static BenchmarkStats compute_stats(std::vector<double>& times) {
    std::sort(times.begin(), times.end());
    size_t n = times.size();
    double sum = std::accumulate(times.begin(), times.end(), 0.0);
    BenchmarkStats s;
    s.min_ms = times.front();
    s.max_ms = times.back();
    s.mean_ms = sum / static_cast<double>(n);
    s.median_ms = times[n / 2];
    size_t p95_idx = static_cast<size_t>(std::ceil(0.95 * static_cast<double>(n))) - 1;
    if (p95_idx >= n) p95_idx = n - 1;
    s.p95_ms = times[p95_idx];
    return s;
}

static void print_benchmark_row(const char* name, const BenchmarkStats& s) {
    printf("%-35s | Median: %6.2f ms | P95: %6.2f ms | Mean: %6.2f ms | Min: %6.2f ms | Max: %6.2f ms\n",
           name, s.median_ms, s.p95_ms, s.mean_ms, s.min_ms, s.max_ms);
}

int main() {
    const int32_t width = 1200;
    const int32_t height = 670;
    const int32_t stride = width * 4;
    const size_t total_bytes = static_cast<size_t>(height * stride);
    const int total_pixels = width * height;

    printf("========================================================================================\n");
    printf("LumaFix Core Standalone Native Benchmark\n");
    printf("========================================================================================\n");
    printf("Resolution:       %d x %d (%d pixels, %.2f MB RGBA8)\n",
           width, height, total_pixels, static_cast<double>(total_bytes) / (1024.0 * 1024.0));
    printf("Compiler:         AppleClang (C++17, Release / -O3)\n");
    printf("Target Arch:      Apple Silicon ARM64 (darwin-arm64)\n");
    printf("Iterations:       50 measured runs (after 5 warm-up runs)\n");
    printf("========================================================================================\n\n");

    // Allocate test buffers
    std::vector<uint8_t> src_mem(total_bytes);
    std::vector<uint8_t> dst_mem(total_bytes);

    // Initialize with realistic image gradient
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            size_t idx = static_cast<size_t>(y * stride + x * 4);
            src_mem[idx + 0] = static_cast<uint8_t>((x * 255) / width);
            src_mem[idx + 1] = static_cast<uint8_t>((y * 255) / height);
            src_mem[idx + 2] = static_cast<uint8_t>(((x + y) * 255) / (width + height));
            src_mem[idx + 3] = 255;
        }
    }

    LumaFixImageBuffer src;
    src.data = src_mem.data();
    src.width = width;
    src.height = height;
    src.stride_bytes = stride;
    src.format = LUMAFIX_PIXEL_FORMAT_RGBA8888;

    LumaFixImageBuffer dst;
    dst.data = dst_mem.data();
    dst.width = width;
    dst.height = height;
    dst.stride_bytes = stride;
    dst.format = LUMAFIX_PIXEL_FORMAT_RGBA8888;

    const int warm_up = 5;
    const int iterations = 50;

    // Test cases
    struct TestCase {
        const char* name;
        LumaFixToneParameters params;
        bool in_place;
    };

    TestCase cases[] = {
        {"1. Neutral (Zero-op Copy)", {0.0f, 0.0f, 0.0f}, false},
        {"2. Neutral (In-Place Fast-path)", {0.0f, 0.0f, 0.0f}, true},
        {"3. Tone Only (Exp +20, Con +25)", {20.0f, 25.0f, 0.0f}, false},
        {"4. Tone Only In-Place (Exp +20)", {20.0f, 25.0f, 0.0f}, true},
        {"5. Saturation Only (Sat +25)", {0.0f, 0.0f, 25.0f}, false},
        {"6. Fused Tone+Sat Out-of-Place", {20.0f, 25.0f, 25.0f}, false},
        {"7. Fused Tone+Sat In-Place", {20.0f, 25.0f, 25.0f}, true},
        {"8. Full Monochrome (Sat -100)", {0.0f, 0.0f, -100.0f}, false},
    };

    for (const auto& tc : cases) {
        LumaFixImageBuffer* target_dst = tc.in_place ? &src : &dst;

        // Warm-up
        for (int i = 0; i < warm_up; i++) {
            lumafix_process_tone_rgba8(&src, target_dst, &tc.params);
        }

        // Measure
        std::vector<double> times;
        times.reserve(iterations);

        for (int i = 0; i < iterations; i++) {
            auto start = std::chrono::high_resolution_clock::now();
            lumafix_process_tone_rgba8(&src, target_dst, &tc.params);
            auto end = std::chrono::high_resolution_clock::now();

            std::chrono::duration<double, std::milli> elapsed = end - start;
            times.push_back(elapsed.count());
        }

        BenchmarkStats s = compute_stats(times);
        print_benchmark_row(tc.name, s);
    }

    // Phase 3: Advanced Tone Engine Benchmark (1200x670)
    printf("\n--- Phase 3 Advanced Tone Engine (1200x670) ---\n");
    LumaFixAdvancedToneParameters adv_params{};
    adv_params.exposure = 20.0f;
    adv_params.contrast = 15.0f;
    adv_params.saturation = 25.0f;
    adv_params.highlights = -30.0f;
    adv_params.shadows = 20.0f;
    adv_params.whites = 10.0f;
    adv_params.blacks = -10.0f;
    adv_params.warmth = 20.0f;
    adv_params.tint = -10.0f;

    LumaFixCurvePoint rgb_pts[] = {{0.0f, 0.0f}, {0.25f, 0.20f}, {0.75f, 0.85f}, {1.0f, 1.0f}};
    LumaFixToneCurves curves{};
    curves.rgb.points = rgb_pts;
    curves.rgb.point_count = 4;

    {
        for (int i = 0; i < warm_up; i++) {
            lumafix_process_advanced_tone_rgba8(&src, &dst, &adv_params, &curves);
        }
        std::vector<double> times;
        times.reserve(iterations);
        for (int i = 0; i < iterations; i++) {
            auto start = std::chrono::high_resolution_clock::now();
            lumafix_process_advanced_tone_rgba8(&src, &dst, &adv_params, &curves);
            auto end = std::chrono::high_resolution_clock::now();
            std::chrono::duration<double, std::milli> elapsed = end - start;
            times.push_back(elapsed.count());
        }
        BenchmarkStats s = compute_stats(times);
        print_benchmark_row("Phase 3 Full Tone (Curves+Color+Sat)", s);
    }

    // Phase 6: Expanded Operations & Unified Pipeline (1200x670)
    printf("\n--- Phase 6 Expanded Operations & Unified Pipeline (1200x670) ---\n");
    {
        // 1. Vibrance Standalone
        std::vector<double> times;
        times.reserve(iterations);
        for (int i = 0; i < warm_up; i++) lumafix_process_vibrance_rgba8(&src, &dst, 35.0f);
        for (int i = 0; i < iterations; i++) {
            auto start = std::chrono::high_resolution_clock::now();
            lumafix_process_vibrance_rgba8(&src, &dst, 35.0f);
            auto end = std::chrono::high_resolution_clock::now();
            std::chrono::duration<double, std::milli> el = end - start;
            times.push_back(el.count());
        }
        print_benchmark_row("Phase 6 Standalone Vibrance (+35)", compute_stats(times));
    }
    {
        // 2. Clarity Standalone
        std::vector<double> times;
        times.reserve(iterations);
        for (int i = 0; i < warm_up; i++) lumafix_process_clarity_rgba8(&src, &dst, 30.0f);
        for (int i = 0; i < iterations; i++) {
            auto start = std::chrono::high_resolution_clock::now();
            lumafix_process_clarity_rgba8(&src, &dst, 30.0f);
            auto end = std::chrono::high_resolution_clock::now();
            std::chrono::duration<double, std::milli> el = end - start;
            times.push_back(el.count());
        }
        print_benchmark_row("Phase 6 Standalone Clarity (+30)", compute_stats(times));
    }
    {
        // 3. Vignette Standalone
        LumaFixVignetteParameters v{};
        v.amount = -45.0f;
        v.radius = 45.0f;
        v.feather = 35.0f;
        v.center_x = 0.5f;
        v.center_y = 0.5f;

        std::vector<double> times;
        times.reserve(iterations);
        for (int i = 0; i < warm_up; i++) lumafix_process_vignette_rgba8(&src, &dst, &v);
        for (int i = 0; i < iterations; i++) {
            auto start = std::chrono::high_resolution_clock::now();
            lumafix_process_vignette_rgba8(&src, &dst, &v);
            auto end = std::chrono::high_resolution_clock::now();
            std::chrono::duration<double, std::milli> el = end - start;
            times.push_back(el.count());
        }
        print_benchmark_row("Phase 6 Standalone Vignette (-45)", compute_stats(times));
    }
    {
        // 4. Unified Full Pipeline (Tone + Curves + Vibrance + Clarity + Effects + Vignette + Structure)
        LumaFixPipelineParameters pipe_params{};
        pipe_params.tone = adv_params;
        pipe_params.vibrance = 25.0f;
        pipe_params.clarity = 20.0f;
        pipe_params.effects.drama = 15.0f;
        pipe_params.effects.vintage = 10.0f;
        pipe_params.effects.grain = 10.0f;
        pipe_params.vignette.amount = -35.0f;
        pipe_params.vignette.radius = 45.0f;
        pipe_params.vignette.feather = 35.0f;
        pipe_params.vignette.center_x = 0.5f;
        pipe_params.vignette.center_y = 0.5f;
        pipe_params.structure = 15.0f;

        std::vector<double> times;
        times.reserve(iterations);
        for (int i = 0; i < warm_up; i++) lumafix_process_pipeline_rgba8(&src, &dst, &pipe_params, &curves);
        for (int i = 0; i < iterations; i++) {
            auto start = std::chrono::high_resolution_clock::now();
            lumafix_process_pipeline_rgba8(&src, &dst, &pipe_params, &curves);
            auto end = std::chrono::high_resolution_clock::now();
            std::chrono::duration<double, std::milli> el = end - start;
            times.push_back(el.count());
        }
        print_benchmark_row("Phase 6 Unified Pipeline (All Fused)", compute_stats(times));
    }

    // Full-resolution benchmark (4000x3000 = 12 MP)
    printf("\n--- Full Resolution 12 MP (4000x3000 RGBA8) ---\n");
    const int32_t full_w = 4000;
    const int32_t full_h = 3000;
    const int32_t full_stride = full_w * 4;
    const size_t full_bytes = static_cast<size_t>(full_h * full_stride);

    std::vector<uint8_t> full_src_mem(full_bytes, 128);
    std::vector<uint8_t> full_dst_mem(full_bytes, 0);

    LumaFixImageBuffer full_src;
    full_src.data = full_src_mem.data();
    full_src.width = full_w;
    full_src.height = full_h;
    full_src.stride_bytes = full_stride;
    full_src.format = LUMAFIX_PIXEL_FORMAT_RGBA8888;

    LumaFixImageBuffer full_dst;
    full_dst.data = full_dst_mem.data();
    full_dst.width = full_w;
    full_dst.height = full_h;
    full_dst.stride_bytes = full_stride;
    full_dst.format = LUMAFIX_PIXEL_FORMAT_RGBA8888;

    {
        for (int i = 0; i < 3; i++) {
            lumafix_process_advanced_tone_rgba8(&full_src, &full_dst, &adv_params, &curves);
        }
        std::vector<double> times;
        times.reserve(15);
        for (int i = 0; i < 15; i++) {
            auto start = std::chrono::high_resolution_clock::now();
            lumafix_process_advanced_tone_rgba8(&full_src, &full_dst, &adv_params, &curves);
            auto end = std::chrono::high_resolution_clock::now();
            std::chrono::duration<double, std::milli> elapsed = end - start;
            times.push_back(elapsed.count());
        }
        BenchmarkStats s = compute_stats(times);
        print_benchmark_row("12 MP Full Tone (Curves+Tone+Sat)", s);
    }

    {
        LumaFixPipelineParameters pipe_params{};
        pipe_params.tone = adv_params;
        pipe_params.vibrance = 25.0f;
        pipe_params.clarity = 20.0f;
        pipe_params.effects.drama = 15.0f;
        pipe_params.effects.vintage = 10.0f;
        pipe_params.effects.grain = 10.0f;
        pipe_params.vignette.amount = -35.0f;
        pipe_params.vignette.radius = 45.0f;
        pipe_params.vignette.feather = 35.0f;
        pipe_params.vignette.center_x = 0.5f;
        pipe_params.vignette.center_y = 0.5f;
        pipe_params.structure = 15.0f;

        for (int i = 0; i < 3; i++) {
            lumafix_process_pipeline_rgba8(&full_src, &full_dst, &pipe_params, &curves);
        }
        std::vector<double> times;
        times.reserve(15);
        for (int i = 0; i < 15; i++) {
            auto start = std::chrono::high_resolution_clock::now();
            lumafix_process_pipeline_rgba8(&full_src, &full_dst, &pipe_params, &curves);
            auto end = std::chrono::high_resolution_clock::now();
            std::chrono::duration<double, std::milli> elapsed = end - start;
            times.push_back(elapsed.count());
        }
        BenchmarkStats s = compute_stats(times);
        print_benchmark_row("12 MP Phase 6 Unified Pipeline", s);
    }

    // Expanded Stage A Kernel & Resolution Benchmarks
    printf("\n--- Stage A Kernel Benchmarks (1200x670) ---\n");
    {
        LumaFixHslParameters hsl{};
        hsl.red.hue = 15.0f; hsl.blue.saturation = 30.0f; hsl.green.luminance = -10.0f;
        std::vector<double> times;
        times.reserve(iterations);
        for (int i = 0; i < warm_up; i++) lumafix_process_hsl_rgba8(&src, &dst, &hsl);
        for (int i = 0; i < iterations; i++) {
            auto start = std::chrono::high_resolution_clock::now();
            lumafix_process_hsl_rgba8(&src, &dst, &hsl);
            auto end = std::chrono::high_resolution_clock::now();
            times.push_back(std::chrono::duration<double, std::milli>(end - start).count());
        }
        print_benchmark_row("HSL 8-Band Mixer", compute_stats(times));
    }
    {
        LumaFixPipelineParameters p{};
        p.vignette.radius = 50.0f; p.vignette.feather = 50.0f;
        p.vignette.center_x = 0.5f; p.vignette.center_y = 0.5f;
        p.effects.lens_blur = 60.0f;
        std::vector<double> times;
        times.reserve(iterations);
        for (int i = 0; i < warm_up; i++) lumafix_process_pipeline_rgba8(&src, &dst, &p, nullptr);
        for (int i = 0; i < iterations; i++) {
            auto start = std::chrono::high_resolution_clock::now();
            lumafix_process_pipeline_rgba8(&src, &dst, &p, nullptr);
            auto end = std::chrono::high_resolution_clock::now();
            times.push_back(std::chrono::duration<double, std::milli>(end - start).count());
        }
        print_benchmark_row("Lens Blur (strength 60)", compute_stats(times));
    }
    {
        LumaFixPipelineParameters p{};
        p.vignette.radius = 50.0f; p.vignette.feather = 50.0f;
        p.vignette.center_x = 0.5f; p.vignette.center_y = 0.5f;
        p.sharpening = 50.0f;
        std::vector<double> times;
        times.reserve(iterations);
        for (int i = 0; i < warm_up; i++) lumafix_process_pipeline_rgba8(&src, &dst, &p, nullptr);
        for (int i = 0; i < iterations; i++) {
            auto start = std::chrono::high_resolution_clock::now();
            lumafix_process_pipeline_rgba8(&src, &dst, &p, nullptr);
            auto end = std::chrono::high_resolution_clock::now();
            times.push_back(std::chrono::duration<double, std::milli>(end - start).count());
        }
        print_benchmark_row("Sharpening (strength 50)", compute_stats(times));
    }

    auto bench_res = [&](const char* label, int32_t rw, int32_t rh, int runs) {
        const size_t bytes = static_cast<size_t>(rw) * static_cast<size_t>(rh) * 4;
        std::vector<uint8_t> r_src(bytes, 128);
        std::vector<uint8_t> r_dst(bytes, 0);
        LumaFixImageBuffer bs{r_src.data(), rw, rh, rw * 4, LUMAFIX_PIXEL_FORMAT_RGBA8888};
        LumaFixImageBuffer bd{r_dst.data(), rw, rh, rw * 4, LUMAFIX_PIXEL_FORMAT_RGBA8888};

        LumaFixPipelineParameters pipe_params{};
        pipe_params.tone = adv_params;
        pipe_params.vibrance = 25.0f;
        pipe_params.clarity = 20.0f;
        pipe_params.effects.drama = 15.0f;
        pipe_params.effects.vintage = 10.0f;
        pipe_params.effects.grain = 10.0f;
        pipe_params.vignette.amount = -35.0f;
        pipe_params.vignette.radius = 45.0f;
        pipe_params.vignette.feather = 35.0f;
        pipe_params.vignette.center_x = 0.5f;
        pipe_params.vignette.center_y = 0.5f;
        pipe_params.structure = 15.0f;

        lumafix_process_pipeline_rgba8(&bs, &bd, &pipe_params, &curves); // warm-up
        std::vector<double> times;
        times.reserve(static_cast<size_t>(runs));
        for (int i = 0; i < runs; ++i) {
            auto start = std::chrono::high_resolution_clock::now();
            lumafix_process_pipeline_rgba8(&bs, &bd, &pipe_params, &curves);
            auto end = std::chrono::high_resolution_clock::now();
            times.push_back(std::chrono::duration<double, std::milli>(end - start).count());
        }
        print_benchmark_row(label, compute_stats(times));
    };

    printf("\n--- Multi-Resolution Unified Pipeline ---\n");
    bench_res("1080p (1920x1080, 2.1 MP)", 1920, 1080, 20);
    bench_res("24 MP (6000x4000, 24 MP)", 6000, 4000, 5);
    bench_res("48 MP (8000x6000, 48 MP)", 8000, 6000, 3);

    printf("\n--- Stage D Kernel Benchmarks (1200x670) ---\n");
    {
        LumaFixGeometryParameters gp{};
        gp.rotation_angle = 5.0f;
        gp.crop_left = 0.05f; gp.crop_top = 0.05f;
        gp.crop_right = 0.95f; gp.crop_bottom = 0.95f;
        int32_t gw = 0, gh = 0;
        lumafix_compute_geometry_dimensions(width, height, &gp, &gw, &gh);
        std::vector<uint8_t> g_dst_mem(static_cast<size_t>(gw * gh * 4), 0);
        LumaFixImageBuffer g_dst{g_dst_mem.data(), gw, gh, gw * 4, LUMAFIX_PIXEL_FORMAT_RGBA8888};
        std::vector<double> times;
        times.reserve(20);
        lumafix_transform_geometry_rgba8(&src, &g_dst, &gp);
        for (int i = 0; i < 20; ++i) {
            auto start = std::chrono::high_resolution_clock::now();
            lumafix_transform_geometry_rgba8(&src, &g_dst, &gp);
            auto end = std::chrono::high_resolution_clock::now();
            times.push_back(std::chrono::duration<double, std::milli>(end - start).count());
        }
        print_benchmark_row("Geometry (5deg + crop)", compute_stats(times));
    }
    {
        // Fill skin-like pixels for worst-case portrait bilateral filter
        std::vector<uint8_t> p_src_mem(total_bytes, 0);
        for (size_t i = 0; i < total_bytes; i += 4) {
            p_src_mem[i] = 210; p_src_mem[i + 1] = 150; p_src_mem[i + 2] = 120; p_src_mem[i + 3] = 255;
        }
        LumaFixImageBuffer p_src{p_src_mem.data(), width, height, stride, LUMAFIX_PIXEL_FORMAT_RGBA8888};
        LumaFixPortraitParameters pp{60.0f, 20.0f, nullptr, 0};
        std::vector<double> times;
        times.reserve(15);
        lumafix_process_portrait_rgba8(&p_src, &dst, &pp);
        for (int i = 0; i < 15; ++i) {
            auto start = std::chrono::high_resolution_clock::now();
            lumafix_process_portrait_rgba8(&p_src, &dst, &pp);
            auto end = std::chrono::high_resolution_clock::now();
            times.push_back(std::chrono::duration<double, std::milli>(end - start).count());
        }
        print_benchmark_row("Portrait (SkinSmooth60+Brighten20)", compute_stats(times));
    }
    {
        LumaFixMaskDescriptor md{};
        md.type = LUMAFIX_MASK_RADIAL_GRADIENT;
        md.is_visible = 1; md.opacity = 1.0f; md.density = 1.0f;
        md.radial_center_x = 0.5f; md.radial_center_y = 0.5f;
        md.radial_radius_x = 0.4f; md.radial_radius_y = 0.4f; md.radial_feather = 0.5f;
        md.adjustments.exposure = 25.0f;
        md.adjustments.contrast = 15.0f;
        md.adjustments.saturation = 10.0f;
        std::vector<double> times;
        times.reserve(20);
        lumafix_apply_masks_rgba8(&src, &dst, &md, 1, 0);
        for (int i = 0; i < 20; ++i) {
            auto start = std::chrono::high_resolution_clock::now();
            lumafix_apply_masks_rgba8(&src, &dst, &md, 1, 0);
            auto end = std::chrono::high_resolution_clock::now();
            times.push_back(std::chrono::duration<double, std::milli>(end - start).count());
        }
        print_benchmark_row("Selective Mask (Radial+Tone)", compute_stats(times));
    }
    {
        uint32_t hr[256], hg[256], hb[256], hl[256];
        std::vector<double> times;
        times.reserve(iterations);
        lumafix_compute_histogram_rgba8(&src, hr, hg, hb, hl);
        for (int i = 0; i < iterations; ++i) {
            auto start = std::chrono::high_resolution_clock::now();
            lumafix_compute_histogram_rgba8(&src, hr, hg, hb, hl);
            auto end = std::chrono::high_resolution_clock::now();
            times.push_back(std::chrono::duration<double, std::milli>(end - start).count());
        }
        print_benchmark_row("Histogram (R/G/B/Luma)", compute_stats(times));
    }

    printf("\n========================================================================================\n");
    printf("Benchmark Complete.\n");
    printf("========================================================================================\n");

    return 0;
}

