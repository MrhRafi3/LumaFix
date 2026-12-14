#include "portrait_ops.h"
#include "../color/skin_detect.h"
#include "../core/buffer_pool.h"
#include "../core/thread_pool.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace lumafix {

static void heal_blemish_inplace(
    uint8_t* data,
    int32_t width,
    int32_t height,
    int32_t stride,
    int32_t bpp,
    const LumaFixBlemishSpot& spot
) {
    const int32_t cx = std::clamp(static_cast<int32_t>(std::round(spot.x * width)), 0, width - 1);
    const int32_t cy = std::clamp(static_cast<int32_t>(std::round(spot.y * height)), 0, height - 1);
    const int32_t radius = std::clamp(static_cast<int32_t>(std::round(spot.radius * width)), 4, 50);
    const int32_t radius_sq = radius * radius;
    const int32_t outer_radius = static_cast<int32_t>(std::round(radius * 1.45f));
    const int32_t outer_radius_sq = outer_radius * outer_radius;

    const int32_t min_x = std::max(0, cx - outer_radius);
    const int32_t max_x = std::min(width - 1, cx + outer_radius);
    const int32_t min_y = std::max(0, cy - outer_radius);
    const int32_t max_y = std::min(height - 1, cy + outer_radius);

    double sum_r = 0.0, sum_g = 0.0, sum_b = 0.0;
    int32_t ring_count = 0;

    for (int32_t y = min_y; y <= max_y; ++y) {
        const int32_t dy = y - cy;
        const int32_t dy_sq = dy * dy;
        const uint8_t* row = data + static_cast<size_t>(y) * static_cast<size_t>(stride);
        for (int32_t x = min_x; x <= max_x; ++x) {
            const int32_t dx = x - cx;
            const int32_t d_sq = dx * dx + dy_sq;
            if (d_sq > radius_sq && d_sq <= outer_radius_sq) {
                const uint8_t* p = row + x * bpp;
                sum_r += p[0];
                sum_g += p[1];
                sum_b += p[2];
                ring_count++;
            }
        }
    }

    if (ring_count == 0) return;

    const float avg_r = static_cast<float>(sum_r / ring_count);
    const float avg_g = static_cast<float>(sum_g / ring_count);
    const float avg_b = static_cast<float>(sum_b / ring_count);
    constexpr float kHalfPi = 1.5707963267948966f;

    for (int32_t y = min_y; y <= max_y; ++y) {
        const int32_t dy = y - cy;
        const int32_t dy_sq = dy * dy;
        uint8_t* row = data + static_cast<size_t>(y) * static_cast<size_t>(stride);
        for (int32_t x = min_x; x <= max_x; ++x) {
            const int32_t dx = x - cx;
            const int32_t d_sq = dx * dx + dy_sq;
            if (d_sq <= radius_sq) {
                const float dist = std::sqrt(static_cast<float>(d_sq));
                const float t = clamp_float(dist / static_cast<float>(radius), 0.0f, 1.0f);
                const float angle = std::atan2(static_cast<float>(dy), static_cast<float>(dx));
                const int32_t bx = std::clamp(static_cast<int32_t>(std::round(cx + std::cos(angle) * (radius + 2))), 0, width - 1);
                const int32_t by = std::clamp(static_cast<int32_t>(std::round(cy + std::sin(angle) * (radius + 2))), 0, height - 1);
                const uint8_t* bp = data + static_cast<size_t>(by) * static_cast<size_t>(stride) + bx * bpp;

                const float healed_r = bp[0] * 0.45f + avg_r * 0.55f;
                const float healed_g = bp[1] * 0.45f + avg_g * 0.55f;
                const float healed_b = bp[2] * 0.45f + avg_b * 0.55f;

                const float w = std::cos(t * kHalfPi);
                const float blend = clamp_float(w * w, 0.0f, 1.0f);

                uint8_t* p = row + x * bpp;
                p[0] = clamp_u8(static_cast<int>(p[0] * (1.0f - blend) + healed_r * blend));
                p[1] = clamp_u8(static_cast<int>(p[1] * (1.0f - blend) + healed_g * blend));
                p[2] = clamp_u8(static_cast<int>(p[2] * (1.0f - blend) + healed_b * blend));
            }
        }
    }
}

LumaFixStatus process_portrait_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixPortraitParameters* params
) {
    if (!src || !dst || !params || !src->data || !dst->data) {
        return LUMAFIX_ERROR_NULL_POINTER;
    }
    if (src->width <= 0 || src->height <= 0 || dst->width != src->width || dst->height != src->height) {
        return LUMAFIX_ERROR_INVALID_DIMENSIONS;
    }
    if (src->format != dst->format ||
        (src->format != LUMAFIX_PIXEL_FORMAT_RGBA8888 && src->format != LUMAFIX_PIXEL_FORMAT_RGB888)) {
        return LUMAFIX_ERROR_UNSUPPORTED_FORMAT;
    }

    const int32_t w = src->width;
    const int32_t h = src->height;
    const int32_t bpp = (src->format == LUMAFIX_PIXEL_FORMAT_RGB888) ? 3 : 4;
    const size_t min_row_bytes = static_cast<size_t>(w) * static_cast<size_t>(bpp);

    if (src->stride_bytes < static_cast<int32_t>(min_row_bytes) ||
        dst->stride_bytes < static_cast<int32_t>(min_row_bytes)) {
        return LUMAFIX_ERROR_INVALID_STRIDE;
    }

    if (std::isnan(params->skin_smooth) || std::isinf(params->skin_smooth) ||
        std::isnan(params->skin_brighten) || std::isinf(params->skin_brighten)) {
        return LUMAFIX_ERROR_INVALID_PARAMETER;
    }

    // Copy src to dst if out-of-place
    if (src->data != dst->data) {
        for (int32_t y = 0; y < h; ++y) {
            std::memcpy(dst->data + static_cast<size_t>(y) * static_cast<size_t>(dst->stride_bytes),
                        src->data + static_cast<size_t>(y) * static_cast<size_t>(src->stride_bytes),
                        min_row_bytes);
        }
    }

    // 1. Blemish Healing
    if (params->blemishes != nullptr && params->blemish_count > 0) {
        for (int32_t i = 0; i < params->blemish_count; ++i) {
            heal_blemish_inplace(dst->data, w, h, dst->stride_bytes, bpp, params->blemishes[i]);
        }
    }

    // 2. Edge-preserving 5x5 YCbCr Bilateral Skin Smoothing
    if (params->skin_smooth > 0.001f) {
        const float strength = clamp_float(params->skin_smooth / 100.0f, 0.0f, 1.0f);
        ScopedScratchBuffer src_copy(static_cast<size_t>(h) * min_row_bytes);
        ScopedScratchBuffer luma_buf(static_cast<size_t>(w) * static_cast<size_t>(h));

        uint8_t* copy_ptr = src_copy.data();
        uint8_t* luma_map = luma_buf.data();

        // Snapshot + compute luma map in parallel
        ThreadPool::instance().parallel_for_rows(h, 32, [&](int32_t y0, int32_t y1) {
            for (int32_t y = y0; y < y1; ++y) {
                const uint8_t* drow = dst->data + static_cast<size_t>(y) * static_cast<size_t>(dst->stride_bytes);
                uint8_t* crow = copy_ptr + static_cast<size_t>(y) * min_row_bytes;
                std::memcpy(crow, drow, min_row_bytes);

                uint8_t* lrow = luma_map + static_cast<size_t>(y) * static_cast<size_t>(w);
                for (int32_t x = 0; x < w; ++x) {
                    const uint8_t* p = crow + x * bpp;
                    lrow[x] = clamp_u8(static_cast<int>(std::round(0.2989f * p[0] + 0.5870f * p[1] + 0.1140f * p[2])));
                }
            }
        });

        // Precompute 256-entry Gaussian range weight LUT (eliminates exp() inside 5x5 loop)
        constexpr float kSigmaRange = 28.0f;
        constexpr float kTwoSigmaSq = 2.0f * kSigmaRange * kSigmaRange;
        float range_lut[256];
        for (int d = 0; d < 256; ++d) {
            range_lut[d] = std::exp(-static_cast<float>(d * d) / kTwoSigmaSq);
        }

        ThreadPool::instance().parallel_for_rows(h, 32, [&](int32_t y0, int32_t y1) {
            for (int32_t y = y0; y < y1; ++y) {
                const uint8_t* crow = copy_ptr + static_cast<size_t>(y) * min_row_bytes;
                uint8_t* drow = dst->data + static_cast<size_t>(y) * static_cast<size_t>(dst->stride_bytes);
                const size_t row_off = static_cast<size_t>(y) * static_cast<size_t>(w);

                for (int32_t x = 0; x < w; ++x) {
                    const uint8_t* p = crow + x * bpp;
                    const int r = p[0], g = p[1], b = p[2];

                    const int y_val = luma_map[row_off + x];
                    const int cb = static_cast<int>(std::round(-0.1687f * r - 0.3313f * g + 0.5000f * b + 128.0f));
                    const int cr = static_cast<int>(std::round(0.5000f * r - 0.4187f * g - 0.0813f * b + 128.0f));

                    float skin_factor = 0.0f;
                    if (cb >= 75 && cb <= 138 && cr >= 130 && cr <= 180 && r > (g - 8)) {
                        const float d_cb = (cb - 108.0f) / 32.0f;
                        const float d_cr = (cr - 154.0f) / 26.0f;
                        const float d_norm = d_cb * d_cb + d_cr * d_cr;
                        if (d_norm < 1.0f) {
                            skin_factor = 1.0f - d_norm;
                        }
                    }
                    if (skin_factor <= 0.02f) continue;

                    const int l_left = (x > 0) ? luma_map[row_off + x - 1] : y_val;
                    const int l_right = (x < w - 1) ? luma_map[row_off + x + 1] : y_val;
                    const int l_up = (y > 0) ? luma_map[static_cast<size_t>(y - 1) * w + x] : y_val;
                    const int l_down = (y < h - 1) ? luma_map[static_cast<size_t>(y + 1) * w + x] : y_val;
                    const int grad_mag = std::abs(l_right - l_left) + std::abs(l_down - l_up);

                    const float edge_suppression = clamp_float(1.0f - (static_cast<float>(grad_mag) / 48.0f), 0.0f, 1.0f);
                    const float effective_blend = skin_factor * edge_suppression * strength;
                    if (effective_blend <= 0.01f) continue;

                    float weight_sum = 0.0f, r_sum = 0.0f, g_sum = 0.0f, b_sum = 0.0f;
                    for (int dy = -2; dy <= 2; ++dy) {
                        const int32_t ny = std::clamp(y + dy, 0, h - 1);
                        const uint8_t* nrow = copy_ptr + static_cast<size_t>(ny) * min_row_bytes;
                        const uint8_t* nlrow = luma_map + static_cast<size_t>(ny) * static_cast<size_t>(w);
                        for (int dx = -2; dx <= 2; ++dx) {
                            const int32_t nx = std::clamp(x + dx, 0, w - 1);
                            const uint8_t* np = nrow + nx * bpp;
                            const int diff = std::abs(y_val - static_cast<int>(nlrow[nx]));
                            const float rw = range_lut[diff];
                            r_sum += np[0] * rw;
                            g_sum += np[1] * rw;
                            b_sum += np[2] * rw;
                            weight_sum += rw;
                        }
                    }

                    if (weight_sum > 0.0f) {
                        uint8_t* tp = drow + x * bpp;
                        const float inv = 1.0f / weight_sum;
                        tp[0] = clamp_u8(static_cast<int>(std::round(r * (1.0f - effective_blend) + (r_sum * inv) * effective_blend)));
                        tp[1] = clamp_u8(static_cast<int>(std::round(g * (1.0f - effective_blend) + (g_sum * inv) * effective_blend)));
                        tp[2] = clamp_u8(static_cast<int>(std::round(b * (1.0f - effective_blend) + (b_sum * inv) * effective_blend)));
                    }
                }
            }
        });
    }

    // 3. Radiant Skin Brightening
    if (std::abs(params->skin_brighten) > 0.001f) {
        const float boost = (params->skin_brighten / 50.0f) * 25.0f;
        constexpr float kPi = 3.14159265358979323846f;

        ThreadPool::instance().parallel_for_rows(h, 48, [&](int32_t y0, int32_t y1) {
            for (int32_t y = y0; y < y1; ++y) {
                uint8_t* drow = dst->data + static_cast<size_t>(y) * static_cast<size_t>(dst->stride_bytes);
                for (int32_t x = 0; x < w; ++x) {
                    uint8_t* p = drow + x * bpp;
                    const int r = p[0], g = p[1], b = p[2];
                    const float y_luma = 0.2989f * r + 0.5870f * g + 0.1140f * b;
                    const float cb = -0.1687f * r - 0.3313f * g + 0.5000f * b + 128.0f;
                    const float cr = 0.5000f * r - 0.4187f * g - 0.0813f * b + 128.0f;

                    if (cb >= 75.0f && cb <= 140.0f && cr >= 130.0f && cr <= 180.0f && r > (g - 8)) {
                        const float d_cb = (cb - 108.0f) / 32.0f;
                        const float d_cr = (cr - 154.0f) / 26.0f;
                        const float d_norm = d_cb * d_cb + d_cr * d_cr;
                        if (d_norm < 1.0f) {
                            const float skin_weight = 1.0f - d_norm;
                            const float midtone = std::sin(clamp_float(y_luma / 255.0f, 0.0f, 1.0f) * kPi);
                            const float delta_y = boost * midtone * skin_weight;
                            p[0] = clamp_u8(static_cast<int>(std::round(r + delta_y)));
                            p[1] = clamp_u8(static_cast<int>(std::round(g + delta_y)));
                            p[2] = clamp_u8(static_cast<int>(std::round(b + delta_y)));
                        }
                    }
                }
            }
        });
    }

    return LUMAFIX_SUCCESS;
}

} // namespace lumafix
