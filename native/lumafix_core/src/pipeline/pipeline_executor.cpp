#include "pipeline_executor.h"
#include "../color/hsl_mixer.h"
#include "../color/skin_detect.h"
#include "../color/tone_lut.h"
#include "../core/simd_utils.h"
#include "../core/thread_pool.h"
#include "../filters/effects_kernels.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace lumafix {

static inline uint32_t spatial_hash_u32(int32_t x, int32_t y) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u + 1337u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

LumaFixStatus execute_pipeline_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixPipelineParameters* params,
    const LumaFixToneCurves* curves,
    const std::atomic<uint64_t>* cancel_gen,
    uint64_t expected_gen
) {
    try {
        // 1. Validate pointers
        if (src == nullptr || dst == nullptr || params == nullptr) {
            return LUMAFIX_ERROR_NULL_POINTER;
        }
        if (src->data == nullptr || dst->data == nullptr) {
            return LUMAFIX_ERROR_NULL_POINTER;
        }

        // 2. Validate dimensions and guard against integer overflow
        if (src->width <= 0 || src->height <= 0 || dst->width <= 0 || dst->height <= 0 ||
            src->width > 65536 || src->height > 65536) {
            return LUMAFIX_ERROR_INVALID_DIMENSIONS;
        }
        if (src->width != dst->width || src->height != dst->height) {
            return LUMAFIX_ERROR_INVALID_DIMENSIONS;
        }

        // 3. Validate pixel formats
        if (src->format != dst->format) {
            return LUMAFIX_ERROR_INVALID_DIMENSIONS;
        }
        if (src->format != LUMAFIX_PIXEL_FORMAT_RGBA8888 &&
            src->format != LUMAFIX_PIXEL_FORMAT_RGB888) {
            return LUMAFIX_ERROR_UNSUPPORTED_FORMAT;
        }

        const int32_t bpp = (src->format == LUMAFIX_PIXEL_FORMAT_RGB888) ? 3 : 4;

        // 4. Validate stride with 64-bit integer overflow protection
        const int64_t min_stride_64 = static_cast<int64_t>(src->width) * static_cast<int64_t>(bpp);
        if (min_stride_64 > INT32_MAX ||
            static_cast<int64_t>(src->stride_bytes) < min_stride_64 ||
            static_cast<int64_t>(dst->stride_bytes) < min_stride_64) {
            return LUMAFIX_ERROR_INVALID_STRIDE;
        }
        const int32_t min_stride = static_cast<int32_t>(min_stride_64);

        // 5. Validate parameters for NaN or Infinity
        const LumaFixAdvancedToneParameters* t = &params->tone;
        if (std::isnan(t->exposure) || std::isinf(t->exposure) ||
            std::isnan(t->contrast) || std::isinf(t->contrast) ||
            std::isnan(t->saturation) || std::isinf(t->saturation) ||
            std::isnan(t->brightness) || std::isinf(t->brightness) ||
            std::isnan(t->warmth) || std::isinf(t->warmth) ||
            std::isnan(t->tint) || std::isinf(t->tint) ||
            std::isnan(t->highlights) || std::isinf(t->highlights) ||
            std::isnan(t->shadows) || std::isinf(t->shadows) ||
            std::isnan(t->whites) || std::isinf(t->whites) ||
            std::isnan(t->blacks) || std::isinf(t->blacks) ||
            std::isnan(t->ambiance) || std::isinf(t->ambiance) ||
            std::isnan(params->vibrance) || std::isinf(params->vibrance) ||
            std::isnan(params->clarity) || std::isinf(params->clarity) ||
            std::isnan(params->structure) || std::isinf(params->structure) ||
            std::isnan(params->sharpening) || std::isinf(params->sharpening) ||
            std::isnan(params->effects.grain) || std::isinf(params->effects.grain) ||
            std::isnan(params->effects.vintage) || std::isinf(params->effects.vintage) ||
            std::isnan(params->effects.drama) || std::isinf(params->effects.drama) ||
            std::isnan(params->effects.bloom) || std::isinf(params->effects.bloom) ||
            std::isnan(params->effects.glow) || std::isinf(params->effects.glow) ||
            std::isnan(params->effects.chromatic_aberration) || std::isinf(params->effects.chromatic_aberration) ||
            std::isnan(params->effects.lens_blur) || std::isinf(params->effects.lens_blur) ||
            std::isnan(params->vignette.amount) || std::isinf(params->vignette.amount) ||
            std::isnan(params->vignette.radius) || std::isinf(params->vignette.radius) ||
            std::isnan(params->vignette.feather) || std::isinf(params->vignette.feather) ||
            std::isnan(params->vignette.center_x) || std::isinf(params->vignette.center_x) ||
            std::isnan(params->vignette.center_y) || std::isinf(params->vignette.center_y)) {
            return LUMAFIX_ERROR_INVALID_PARAMETER;
        }

        const LumaFixHslBand* hsl_bands_check[8] = {
            &params->hsl.red, &params->hsl.orange, &params->hsl.yellow, &params->hsl.green,
            &params->hsl.aqua, &params->hsl.blue, &params->hsl.purple, &params->hsl.magenta
        };
        for (int i = 0; i < 8; i++) {
            if (std::isnan(hsl_bands_check[i]->hue) || std::isinf(hsl_bands_check[i]->hue) ||
                std::isnan(hsl_bands_check[i]->saturation) || std::isinf(hsl_bands_check[i]->saturation) ||
                std::isnan(hsl_bands_check[i]->luminance) || std::isinf(hsl_bands_check[i]->luminance)) {
                return LUMAFIX_ERROR_INVALID_PARAMETER;
            }
        }

        if (curves != nullptr) {
            const LumaFixCurveChannel* channels[4] = {&curves->rgb, &curves->red, &curves->green, &curves->blue};
            for (int c = 0; c < 4; c++) {
                if (channels[c] != nullptr && channels[c]->point_count > 0 && channels[c]->points != nullptr) {
                    for (int32_t p = 0; p < channels[c]->point_count; p++) {
                        if (std::isnan(channels[c]->points[p].x) || std::isinf(channels[c]->points[p].x) ||
                            std::isnan(channels[c]->points[p].y) || std::isinf(channels[c]->points[p].y)) {
                            return LUMAFIX_ERROR_INVALID_PARAMETER;
                        }
                    }
                }
            }
        }

        const float saturation = clamp_float(t->saturation, -100.0f, 100.0f);
        const float vibrance = clamp_float(params->vibrance, -100.0f, 100.0f);
        const float clarity = clamp_float(params->clarity, -100.0f, 100.0f);
        const int32_t bw_mode = params->effects.bw_mode;
        const float grain = clamp_float(params->effects.grain, 0.0f, 100.0f);
        const float vintage = clamp_float(params->effects.vintage, 0.0f, 100.0f);
        const float drama = clamp_float(params->effects.drama, 0.0f, 100.0f);
        const float structure = clamp_float(params->structure, 0.0f, 100.0f);
        const float sharpening = clamp_float(params->sharpening, 0.0f, 100.0f);

        const float vig_amount_param = clamp_float(params->vignette.amount, -100.0f, 100.0f);
        const float vig_radius_param = clamp_float(params->vignette.radius, 0.0f, 100.0f);
        const float vig_feather_param = clamp_float(params->vignette.feather, 0.0f, 100.0f);
        const float vig_cx_norm = clamp_float(params->vignette.center_x, 0.0f, 1.0f);
        const float vig_cy_norm = clamp_float(params->vignette.center_y, 0.0f, 1.0f);

        uint8_t r_lut[256], g_lut[256], b_lut[256];
        bool is_neutral_lut = true;
        build_composite_tone_luts(*t, curves, r_lut, g_lut, b_lut, is_neutral_lut);

        const bool is_neutral_sat = (std::abs(saturation) < 1e-4f && bw_mode == 0);
        const bool is_neutral_vibrance = (std::abs(vibrance) < 1e-4f);
        const bool is_neutral_clarity = (std::abs(clarity) < 1e-4f);
        const bool is_neutral_hsl = is_hsl_neutral(&params->hsl);
        const bool is_neutral_vintage = (vintage <= 0.001f);
        const bool is_neutral_drama = (drama <= 0.001f);
        const bool is_neutral_grain = (grain <= 0.001f);
        const bool is_neutral_bloom = (params->effects.bloom <= 0.001f);
        const bool is_neutral_glow = (params->effects.glow <= 0.001f);
        const bool is_neutral_chromatic = (params->effects.chromatic_aberration <= 0.001f);
        const bool is_neutral_lens_blur = (params->effects.lens_blur <= 0.001f);
        const bool is_neutral_vignette = (std::abs(vig_amount_param) < 1e-4f);
        const bool is_neutral_structure = (structure <= 0.001f);
        const bool is_neutral_sharpening = (sharpening <= 0.001f);

        const int32_t width = src->width;
        const int32_t height = src->height;
        const int32_t src_stride = src->stride_bytes;
        const int32_t dst_stride = dst->stride_bytes;
        const int32_t channels = bpp;
        auto& pool = ThreadPool::instance();

        // Fast-path 0: completely neutral adjustment state
        if (is_neutral_lut && is_neutral_sat && is_neutral_vibrance && is_neutral_clarity &&
            is_neutral_hsl && is_neutral_vintage && is_neutral_drama && is_neutral_grain &&
            is_neutral_bloom && is_neutral_glow && is_neutral_chromatic && is_neutral_lens_blur &&
            is_neutral_vignette && is_neutral_structure && is_neutral_sharpening) {
            if (src->data == dst->data) {
                return LUMAFIX_SUCCESS;
            }
            const bool ok = pool.parallel_for_rows(height, 128, cancel_gen, expected_gen, [&](int32_t y0, int32_t y1) {
                for (int32_t y = y0; y < y1; y++) {
                    const uint8_t* src_row = src->data + static_cast<size_t>(y) * static_cast<size_t>(src_stride);
                    uint8_t* dst_row = dst->data + static_cast<size_t>(y) * static_cast<size_t>(dst_stride);
                    std::memcpy(dst_row, src_row, static_cast<size_t>(min_stride));
                }
            });
            return ok ? LUMAFIX_SUCCESS : static_cast<LumaFixStatus>(1);
        }

        // Fast-path 1: Tone-only (3 1D LUT lookups per pixel)
        if (is_neutral_sat && is_neutral_vibrance && is_neutral_clarity && is_neutral_hsl &&
            is_neutral_vintage && is_neutral_drama && is_neutral_grain &&
            is_neutral_bloom && is_neutral_glow && is_neutral_chromatic && is_neutral_lens_blur &&
            is_neutral_vignette && is_neutral_structure && is_neutral_sharpening) {
            const bool ok = pool.parallel_for_rows(height, 64, cancel_gen, expected_gen, [&](int32_t y0, int32_t y1) {
                for (int32_t y = y0; y < y1; y++) {
                    const uint8_t* src_row = src->data + static_cast<size_t>(y) * static_cast<size_t>(src_stride);
                    uint8_t* dst_row = dst->data + static_cast<size_t>(y) * static_cast<size_t>(dst_stride);
                    for (int32_t x = 0; x < width; x++) {
                        const uint8_t* s = src_row + (x * channels);
                        uint8_t* d = dst_row + (x * channels);
                        d[0] = r_lut[s[0]];
                        d[1] = g_lut[s[1]];
                        d[2] = b_lut[s[2]];
                        if (channels == 4) d[3] = s[3];
                    }
                }
            });
            return ok ? LUMAFIX_SUCCESS : static_cast<LumaFixStatus>(1);
        }

        // Fast-path 2: Tone + Saturation / Monochrome only
        if (is_neutral_vibrance && is_neutral_clarity && is_neutral_hsl &&
            is_neutral_vintage && is_neutral_drama && is_neutral_grain &&
            is_neutral_bloom && is_neutral_glow && is_neutral_chromatic && is_neutral_lens_blur &&
            is_neutral_vignette && is_neutral_structure && is_neutral_sharpening) {
            const float sat_factor = bw_mode ? 0.0f : clamp_float((saturation + 100.0f) / 100.0f, 0.0f, 3.0f);
            const bool ok = pool.parallel_for_rows(height, 48, cancel_gen, expected_gen, [&](int32_t y0, int32_t y1) {
                for (int32_t y = y0; y < y1; y++) {
                    const uint8_t* src_row = src->data + static_cast<size_t>(y) * static_cast<size_t>(src_stride);
                    uint8_t* dst_row = dst->data + static_cast<size_t>(y) * static_cast<size_t>(dst_stride);

                    if (bw_mode && is_neutral_lut && channels == 4) {
                        simd::monochrome_row_rgba8(src_row, dst_row, width);
                        continue;
                    }

                    for (int32_t x = 0; x < width; x++) {
                        const uint8_t* s = src_row + (x * channels);
                        uint8_t* d = dst_row + (x * channels);

                        const uint8_t r_tone = r_lut[s[0]];
                        const uint8_t g_tone = g_lut[s[1]];
                        const uint8_t b_tone = b_lut[s[2]];

                        const float lum = 0.2126f * r_tone + 0.7152f * g_tone + 0.0722f * b_tone;
                        if (bw_mode) {
                            const uint8_t gray = clamp_u8(static_cast<int>(std::round(lum)));
                            d[0] = gray;
                            d[1] = gray;
                            d[2] = gray;
                        } else {
                            float effective_sat = sat_factor;
                            if (sat_factor > 1.0f) {
                                const float skin_prob = compute_skin_probability(
                                    static_cast<float>(r_tone) / 255.0f,
                                    static_cast<float>(g_tone) / 255.0f,
                                    static_cast<float>(b_tone) / 255.0f
                                );
                                effective_sat = 1.0f + (sat_factor - 1.0f) * (1.0f - 0.55f * skin_prob);
                            }
                            d[0] = clamp_u8(static_cast<int>(std::round(lum + (r_tone - lum) * effective_sat)));
                            d[1] = clamp_u8(static_cast<int>(std::round(lum + (g_tone - lum) * effective_sat)));
                            d[2] = clamp_u8(static_cast<int>(std::round(lum + (b_tone - lum) * effective_sat)));
                        }
                        if (channels == 4) d[3] = s[3];
                    }
                }
            });
            return ok ? LUMAFIX_SUCCESS : static_cast<LumaFixStatus>(1);
        }

        // --- General Unified Native Pipeline (Parallel Fused Pixel Pass) ---
        HslHueLut hsl_lut;
        if (!is_neutral_hsl) {
            hsl_lut.build(params->hsl);
        }

        const float sat_factor = bw_mode ? 0.0f : clamp_float((saturation + 100.0f) / 100.0f, 0.0f, 3.0f);
        const float vib_factor = vibrance / 100.0f;
        const float clarity_factor = (clarity / 100.0f) * 0.7f;
        const float vintage_factor = vintage / 100.0f;
        const float drama_factor = drama / 100.0f;
        const float grain_intensity = (grain / 100.0f) * 38.0f;

        const float vig_cx = vig_cx_norm * static_cast<float>(width);
        const float vig_cy = vig_cy_norm * static_cast<float>(height);
        const float vig_max_dist = std::sqrt(vig_cx * vig_cx + vig_cy * vig_cy);
        const float vig_rad = (vig_radius_param / 100.0f) * vig_max_dist;
        const float vig_rad2 = vig_rad * vig_rad;
        const float vig_feather = std::max(1.0f, (vig_feather_param / 100.0f) * vig_max_dist);
        const float vig_intensity = vig_amount_param / 100.0f;

        const bool ok_fused = pool.parallel_for_rows(height, 32, cancel_gen, expected_gen, [&](int32_t y0, int32_t y1) {
            for (int32_t y = y0; y < y1; y++) {
                const uint8_t* src_row = src->data + static_cast<size_t>(y) * static_cast<size_t>(src_stride);
                uint8_t* dst_row = dst->data + static_cast<size_t>(y) * static_cast<size_t>(dst_stride);

                const float dy = static_cast<float>(y) - vig_cy;
                const float dy2 = dy * dy;

                for (int32_t x = 0; x < width; x++) {
                    const uint8_t* s = src_row + (x * channels);
                    uint8_t* d = dst_row + (x * channels);

                    // Stage 1: Tone LUT lookup
                    uint8_t r = is_neutral_lut ? s[0] : r_lut[s[0]];
                    uint8_t g = is_neutral_lut ? s[1] : g_lut[s[1]];
                    uint8_t b = is_neutral_lut ? s[2] : b_lut[s[2]];

                    // Stage 2: Vibrance
                    if (!is_neutral_vibrance) {
                        const float r_f = static_cast<float>(r);
                        const float g_f = static_cast<float>(g);
                        const float b_f = static_cast<float>(b);
                        const float max_val = std::max({r_f, g_f, b_f});
                        const float min_val = std::min({r_f, g_f, b_f});
                        const float sat = (max_val == 0.0f) ? 0.0f : (max_val - min_val) / max_val;
                        const float sat_weight = clamp_float(1.0f - sat, 0.0f, 1.0f);

                        const float skin_prob = compute_skin_probability(r_f / 255.0f, g_f / 255.0f, b_f / 255.0f);
                        const float skin_protection = (vib_factor > 0.0f) ? (1.0f - 0.65f * skin_prob) : 1.0f;

                        const float amt = vib_factor * sat_weight * 1.25f * skin_protection;
                        const float lum = 0.2126f * r_f + 0.7152f * g_f + 0.0722f * b_f;
                        r = clamp_u8(static_cast<int>(std::round(r_f + (r_f - lum) * amt)));
                        g = clamp_u8(static_cast<int>(std::round(g_f + (g_f - lum) * amt)));
                        b = clamp_u8(static_cast<int>(std::round(b_f + (b_f - lum) * amt)));
                    }

                    // Stage 3: Clarity
                    if (!is_neutral_clarity) {
                        const float r_f = static_cast<float>(r);
                        const float g_f = static_cast<float>(g);
                        const float b_f = static_cast<float>(b);
                        const float lum = 0.2126f * r_f + 0.7152f * g_f + 0.0722f * b_f;
                        const float mid_weight = 1.0f - clamp_float(std::abs(lum - 128.0f) / 128.0f, 0.0f, 1.0f);
                        const float delta = (lum - 128.0f) * clarity_factor * mid_weight;
                        r = clamp_u8(static_cast<int>(std::round(r_f + delta)));
                        g = clamp_u8(static_cast<int>(std::round(g_f + delta)));
                        b = clamp_u8(static_cast<int>(std::round(b_f + delta)));
                    }

                    // Stage 3.5: HSL Color Mixer (LUT-accelerated)
                    if (!is_neutral_hsl) {
                        hsl_lut.apply_pixel(r, g, b);
                    }

                    // Stage 4: Saturation & B/W Monochrome
                    if (!is_neutral_sat) {
                        const float r_f = static_cast<float>(r);
                        const float g_f = static_cast<float>(g);
                        const float b_f = static_cast<float>(b);
                        const float lum = 0.2126f * r_f + 0.7152f * g_f + 0.0722f * b_f;
                        if (bw_mode) {
                            const uint8_t gray = clamp_u8(static_cast<int>(std::round(lum)));
                            r = gray;
                            g = gray;
                            b = gray;
                        } else {
                            float effective_sat = sat_factor;
                            if (sat_factor > 1.0f) {
                                const float skin_prob = compute_skin_probability(r_f / 255.0f, g_f / 255.0f, b_f / 255.0f);
                                effective_sat = 1.0f + (sat_factor - 1.0f) * (1.0f - 0.55f * skin_prob);
                            }
                            r = clamp_u8(static_cast<int>(std::round(lum + (r_f - lum) * effective_sat)));
                            g = clamp_u8(static_cast<int>(std::round(lum + (g_f - lum) * effective_sat)));
                            b = clamp_u8(static_cast<int>(std::round(lum + (b_f - lum) * effective_sat)));
                        }
                    }

                    // Stage 5: Vintage
                    if (!is_neutral_vintage) {
                        r = clamp_u8(static_cast<int>(std::round(static_cast<float>(r) * (1.0f - vintage_factor * 0.15f) + vintage_factor * 35.0f)));
                        g = clamp_u8(static_cast<int>(std::round(static_cast<float>(g) * (1.0f - vintage_factor * 0.10f) + vintage_factor * 25.0f)));
                        b = clamp_u8(static_cast<int>(std::round(static_cast<float>(b) * (1.0f - vintage_factor * 0.25f) + vintage_factor * 15.0f)));
                    }

                    // Stage 6: Drama
                    if (!is_neutral_drama) {
                        const float r_f = static_cast<float>(r);
                        const float g_f = static_cast<float>(g);
                        const float b_f = static_cast<float>(b);
                        const float lum = 0.2126f * r_f + 0.7152f * g_f + 0.0722f * b_f;
                        const float diff = lum - 128.0f;
                        const float mult = 1.0f + drama_factor * 0.75f * (diff / 128.0f);
                        r = clamp_u8(static_cast<int>(std::round(r_f * mult)));
                        g = clamp_u8(static_cast<int>(std::round(g_f * mult)));
                        b = clamp_u8(static_cast<int>(std::round(b_f * mult)));
                    }

                    // Stage 7: Film Grain (deterministic spatial hash, parallel-safe)
                    if (!is_neutral_grain) {
                        const uint32_t h = spatial_hash_u32(x, y);
                        const int rand_byte = static_cast<int>(h & 0xFFu);
                        const float noise = ((static_cast<float>(rand_byte) - 128.0f) / 128.0f) * grain_intensity;
                        r = clamp_u8(static_cast<int>(std::round(static_cast<float>(r) + noise)));
                        g = clamp_u8(static_cast<int>(std::round(static_cast<float>(g) + noise)));
                        b = clamp_u8(static_cast<int>(std::round(static_cast<float>(b) + noise)));
                    }

                    // Stage 8: Vignette
                    if (!is_neutral_vignette) {
                        const float dx = static_cast<float>(x) - vig_cx;
                        const float dist2 = dx * dx + dy2;
                        if (dist2 > vig_rad2) {
                            const float dist = std::sqrt(dist2);
                            const float t_vig = clamp_float((dist - vig_rad) / vig_feather, 0.0f, 1.0f);
                            const float factor = clamp_float(1.0f + vig_intensity * t_vig * t_vig, 0.0f, 2.0f);
                            r = clamp_u8(static_cast<int>(std::round(static_cast<float>(r) * factor)));
                            g = clamp_u8(static_cast<int>(std::round(static_cast<float>(g) * factor)));
                            b = clamp_u8(static_cast<int>(std::round(static_cast<float>(b) * factor)));
                        }
                    }

                    d[0] = r;
                    d[1] = g;
                    d[2] = b;
                    if (channels == 4) {
                        d[3] = s[3];
                    }
                }
            }
        });
        if (!ok_fused) return static_cast<LumaFixStatus>(1);

        // Stage 9: Structure
        if (!is_neutral_structure && height > 2 && width > 2) {
            if (!apply_structure_native(dst->data, width, height, dst_stride, channels, structure, cancel_gen, expected_gen)) {
                return static_cast<LumaFixStatus>(1);
            }
        }

        // Stage 9.5: Sharpening
        if (!is_neutral_sharpening && height > 2 && width > 2) {
            if (!apply_native_sharpening(dst->data, width, height, dst_stride, channels, sharpening, cancel_gen, expected_gen)) {
                return static_cast<LumaFixStatus>(1);
            }
        }

        // Stage 10: Highlight Bloom
        if (!is_neutral_bloom) {
            if (!apply_fast_diffusion(dst->data, width, height, dst_stride, channels,
                                      clamp_float(params->effects.bloom, 0.0f, 100.0f) / 100.0f, true, cancel_gen, expected_gen)) {
                return static_cast<LumaFixStatus>(1);
            }
        }

        // Stage 11: Soft Diffusion Glow
        if (!is_neutral_glow) {
            if (!apply_fast_diffusion(dst->data, width, height, dst_stride, channels,
                                      clamp_float(params->effects.glow, 0.0f, 100.0f) / 100.0f, false, cancel_gen, expected_gen)) {
                return static_cast<LumaFixStatus>(1);
            }
        }

        // Stage 12: Chromatic Aberration
        if (!is_neutral_chromatic) {
            if (!apply_chromatic_aberration_native(dst->data, width, height, dst_stride, channels,
                                                   clamp_float(params->effects.chromatic_aberration, 0.0f, 100.0f), cancel_gen, expected_gen)) {
                return static_cast<LumaFixStatus>(1);
            }
        }

        // Stage 13: Lens Blur
        if (!is_neutral_lens_blur) {
            if (!apply_lens_blur_native(dst->data, width, height, dst_stride, channels,
                                        clamp_float(params->effects.lens_blur, 0.0f, 100.0f), cancel_gen, expected_gen)) {
                return static_cast<LumaFixStatus>(1);
            }
        }

        return LUMAFIX_SUCCESS;
    } catch (...) {
        return LUMAFIX_ERROR_UNKNOWN;
    }
}

} // namespace lumafix
