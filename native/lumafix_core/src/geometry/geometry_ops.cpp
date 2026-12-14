#include "geometry_ops.h"
#include "../color/skin_detect.h"
#include "../core/buffer_pool.h"
#include "../core/thread_pool.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace lumafix {

static void compute_rotated_bounds(
    int32_t w,
    int32_t h,
    double angle_deg,
    int32_t& out_w,
    int32_t& out_h
) {
    // Normalize angle to [0, 360)
    double norm_deg = std::fmod(angle_deg, 360.0);
    if (norm_deg < 0.0) norm_deg += 360.0;

    if (std::abs(norm_deg) < 1e-4 || std::abs(norm_deg - 360.0) < 1e-4) {
        out_w = w;
        out_h = h;
        return;
    }
    if (std::abs(norm_deg - 90.0) < 1e-4 || std::abs(norm_deg - 270.0) < 1e-4) {
        out_w = h;
        out_h = w;
        return;
    }
    if (std::abs(norm_deg - 180.0) < 1e-4) {
        out_w = w;
        out_h = h;
        return;
    }

    constexpr double kPi = 3.14159265358979323846;
    const double rad = norm_deg * (kPi / 180.0);
    const double ca = std::abs(std::cos(rad));
    const double sa = std::abs(std::sin(rad));
    out_w = std::max<int32_t>(1, static_cast<int32_t>(std::round(w * ca + h * sa)));
    out_h = std::max<int32_t>(1, static_cast<int32_t>(std::round(w * sa + h * ca)));
}

static void compute_crop_rect(
    int32_t w,
    int32_t h,
    const LumaFixGeometryParameters& p,
    int32_t& cx,
    int32_t& cy,
    int32_t& cw,
    int32_t& ch
) {
    const float cl = clamp_float(p.crop_left, 0.0f, 1.0f);
    const float ct = clamp_float(p.crop_top, 0.0f, 1.0f);
    const float cr = clamp_float(p.crop_right, 0.0f, 1.0f);
    const float cb = clamp_float(p.crop_bottom, 0.0f, 1.0f);

    cx = std::clamp(static_cast<int32_t>(std::round(cl * w)), 0, std::max(0, w - 1));
    cy = std::clamp(static_cast<int32_t>(std::round(ct * h)), 0, std::max(0, h - 1));
    cw = std::clamp(static_cast<int32_t>(std::round((cr - cl) * w)), 1, std::max(1, w - cx));
    ch = std::clamp(static_cast<int32_t>(std::round((cb - ct) * h)), 1, std::max(1, h - cy));
}

LumaFixStatus compute_geometry_dimensions(
    int32_t src_width,
    int32_t src_height,
    const LumaFixGeometryParameters* params,
    int32_t* out_width,
    int32_t* out_height
) {
    if (!params || !out_width || !out_height) return LUMAFIX_ERROR_NULL_POINTER;
    if (src_width <= 0 || src_height <= 0 || src_width > 65536 || src_height > 65536) {
        return LUMAFIX_ERROR_INVALID_DIMENSIONS;
    }
    if (std::isnan(params->rotation_angle) || std::isinf(params->rotation_angle) ||
        std::isnan(params->crop_left) || std::isnan(params->crop_top) ||
        std::isnan(params->crop_right) || std::isnan(params->crop_bottom)) {
        return LUMAFIX_ERROR_INVALID_PARAMETER;
    }

    const int32_t turns = ((params->rotation_quarter_turns % 4) + 4) % 4;
    const double total_angle = static_cast<double>(turns) * 90.0 + static_cast<double>(params->rotation_angle);

    int32_t rot_w = src_width;
    int32_t rot_h = src_height;
    compute_rotated_bounds(src_width, src_height, total_angle, rot_w, rot_h);

    int32_t cx, cy, cw, ch;
    compute_crop_rect(rot_w, rot_h, *params, cx, cy, cw, ch);

    *out_width = cw;
    *out_height = ch;
    return LUMAFIX_SUCCESS;
}

LumaFixStatus transform_geometry_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixGeometryParameters* params
) {
    if (!src || !dst || !params || !src->data || !dst->data) {
        return LUMAFIX_ERROR_NULL_POINTER;
    }
    if (src->width <= 0 || src->height <= 0 || dst->width <= 0 || dst->height <= 0) {
        return LUMAFIX_ERROR_INVALID_DIMENSIONS;
    }
    if (src->format != dst->format ||
        (src->format != LUMAFIX_PIXEL_FORMAT_RGBA8888 && src->format != LUMAFIX_PIXEL_FORMAT_RGB888)) {
        return LUMAFIX_ERROR_UNSUPPORTED_FORMAT;
    }

    int32_t exp_w = 0, exp_h = 0;
    const LumaFixStatus dim_st = compute_geometry_dimensions(src->width, src->height, params, &exp_w, &exp_h);
    if (dim_st != LUMAFIX_SUCCESS) return dim_st;
    if (dst->width != exp_w || dst->height != exp_h) {
        return LUMAFIX_ERROR_INVALID_DIMENSIONS;
    }

    const int32_t bpp = (src->format == LUMAFIX_PIXEL_FORMAT_RGB888) ? 3 : 4;
    if (src->stride_bytes < src->width * bpp || dst->stride_bytes < dst->width * bpp) {
        return LUMAFIX_ERROR_INVALID_STRIDE;
    }

    const int32_t turns = ((params->rotation_quarter_turns % 4) + 4) % 4;
    const double total_angle = static_cast<double>(turns) * 90.0 + static_cast<double>(params->rotation_angle);

    int32_t rot_w = src->width;
    int32_t rot_h = src->height;
    compute_rotated_bounds(src->width, src->height, total_angle, rot_w, rot_h);

    int32_t crop_x = 0, crop_y = 0, crop_w = rot_w, crop_h = rot_h;
    compute_crop_rect(rot_w, rot_h, *params, crop_x, crop_y, crop_w, crop_h);

    // If src == dst, snapshot src first
    const uint8_t* src_ptr = src->data;
    int32_t src_stride = src->stride_bytes;
    const size_t tight_src_row = static_cast<size_t>(src->width) * static_cast<size_t>(bpp);
    ScopedScratchBuffer src_snapshot((src->data == dst->data) ? (static_cast<size_t>(src->height) * tight_src_row) : 0);
    if (src->data == dst->data) {
        for (int32_t y = 0; y < src->height; ++y) {
            std::memcpy(src_snapshot.data() + static_cast<size_t>(y) * tight_src_row,
                        src->data + static_cast<size_t>(y) * static_cast<size_t>(src->stride_bytes),
                        tight_src_row);
        }
        src_ptr = src_snapshot.data();
        src_stride = static_cast<int32_t>(tight_src_row);
    }

    const bool flip_h = params->flip_horizontal != 0;
    const bool flip_v = params->flip_vertical != 0;

    double norm_deg = std::fmod(total_angle, 360.0);
    if (norm_deg < 0.0) norm_deg += 360.0;

    const bool is_ortho_0 = std::abs(norm_deg) < 1e-4 || std::abs(norm_deg - 360.0) < 1e-4;
    const bool is_ortho_90 = std::abs(norm_deg - 90.0) < 1e-4;
    const bool is_ortho_180 = std::abs(norm_deg - 180.0) < 1e-4;
    const bool is_ortho_270 = std::abs(norm_deg - 270.0) < 1e-4;

    auto& pool = ThreadPool::instance();

    if (is_ortho_0 || is_ortho_90 || is_ortho_180 || is_ortho_270) {
        // Exact integer orthogonal rotation + flip + crop in one pass
        pool.parallel_for_rows(crop_h, 32, [&](int32_t y0, int32_t y1) {
            for (int32_t dy = y0; dy < y1; ++dy) {
                uint8_t* drow = dst->data + static_cast<size_t>(dy) * static_cast<size_t>(dst->stride_bytes);
                // Coordinate in flipped+rotated space
                int32_t ry = crop_y + dy;
                if (flip_v) ry = (rot_h - 1) - ry;

                for (int32_t dx = 0; dx < crop_w; ++dx) {
                    int32_t rx = crop_x + dx;
                    if (flip_h) rx = (rot_w - 1) - rx;

                    int32_t sx = rx;
                    int32_t sy = ry;
                    if (is_ortho_90) {
                        // 90 deg CW: (rx, ry) -> src(ry, src_h - 1 - rx)
                        sx = ry;
                        sy = src->height - 1 - rx;
                    } else if (is_ortho_180) {
                        sx = src->width - 1 - rx;
                        sy = src->height - 1 - ry;
                    } else if (is_ortho_270) {
                        // 270 deg CW: (rx, ry) -> src(src_w - 1 - ry, rx)
                        sx = src->width - 1 - ry;
                        sy = rx;
                    }

                    sx = std::clamp(sx, 0, src->width - 1);
                    sy = std::clamp(sy, 0, src->height - 1);
                    const uint8_t* sp = src_ptr + static_cast<size_t>(sy) * static_cast<size_t>(src_stride) + sx * bpp;
                    uint8_t* dp = drow + dx * bpp;
                    dp[0] = sp[0];
                    dp[1] = sp[1];
                    dp[2] = sp[2];
                    if (bpp == 4) dp[3] = sp[3];
                }
            }
        });
        return LUMAFIX_SUCCESS;
    }

    // Continuous angle rotation + flip + crop with bilinear interpolation
    constexpr double kPi = 3.14159265358979323846;
    const double rad = norm_deg * (kPi / 180.0);
    const float cos_a = static_cast<float>(std::cos(rad));
    const float sin_a = static_cast<float>(std::sin(rad));
    const float src_cx = (src->width - 1) * 0.5f;
    const float src_cy = (src->height - 1) * 0.5f;
    const float rot_cx = (rot_w - 1) * 0.5f;
    const float rot_cy = (rot_h - 1) * 0.5f;

    pool.parallel_for_rows(crop_h, 32, [&](int32_t y0, int32_t y1) {
        for (int32_t dy = y0; dy < y1; ++dy) {
            uint8_t* drow = dst->data + static_cast<size_t>(dy) * static_cast<size_t>(dst->stride_bytes);
            int32_t ry_i = crop_y + dy;
            if (flip_v) ry_i = (rot_h - 1) - ry_i;
            const float ry = static_cast<float>(ry_i) - rot_cy;

            for (int32_t dx = 0; dx < crop_w; ++dx) {
                int32_t rx_i = crop_x + dx;
                if (flip_h) rx_i = (rot_w - 1) - rx_i;
                const float rx = static_cast<float>(rx_i) - rot_cx;

                // Inverse rotation mapping
                const float sx = rx * cos_a + ry * sin_a + src_cx;
                const float sy = -rx * sin_a + ry * cos_a + src_cy;

                uint8_t* dp = drow + dx * bpp;
                if (sx < 0.0f || sx > static_cast<float>(src->width - 1) ||
                    sy < 0.0f || sy > static_cast<float>(src->height - 1)) {
                    dp[0] = 0;
                    dp[1] = 0;
                    dp[2] = 0;
                    if (bpp == 4) dp[3] = 0;
                    continue;
                }

                const int32_t x0 = static_cast<int32_t>(sx);
                const int32_t y0_s = static_cast<int32_t>(sy);
                const int32_t x1 = std::min(src->width - 1, x0 + 1);
                const int32_t y1_s = std::min(src->height - 1, y0_s + 1);
                const float fx = sx - static_cast<float>(x0);
                const float fy = sy - static_cast<float>(y0_s);
                const float w00 = (1.0f - fx) * (1.0f - fy);
                const float w10 = fx * (1.0f - fy);
                const float w01 = (1.0f - fx) * fy;
                const float w11 = fx * fy;

                const uint8_t* r0 = src_ptr + static_cast<size_t>(y0_s) * static_cast<size_t>(src_stride);
                const uint8_t* r1 = src_ptr + static_cast<size_t>(y1_s) * static_cast<size_t>(src_stride);
                const uint8_t* p00 = r0 + x0 * bpp;
                const uint8_t* p10 = r0 + x1 * bpp;
                const uint8_t* p01 = r1 + x0 * bpp;
                const uint8_t* p11 = r1 + x1 * bpp;

                for (int c = 0; c < bpp; ++c) {
                    const float val = p00[c] * w00 + p10[c] * w10 + p01[c] * w01 + p11[c] * w11;
                    dp[c] = clamp_u8(static_cast<int>(val + 0.5f));
                }
            }
        }
    });

    return LUMAFIX_SUCCESS;
}

LumaFixStatus resize_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst
) {
    if (!src || !dst || !src->data || !dst->data) {
        return LUMAFIX_ERROR_NULL_POINTER;
    }
    if (src->width <= 0 || src->height <= 0 || dst->width <= 0 || dst->height <= 0 ||
        src->width > 65536 || src->height > 65536 || dst->width > 65536 || dst->height > 65536) {
        return LUMAFIX_ERROR_INVALID_DIMENSIONS;
    }
    if (src->format != dst->format ||
        (src->format != LUMAFIX_PIXEL_FORMAT_RGBA8888 && src->format != LUMAFIX_PIXEL_FORMAT_RGB888)) {
        return LUMAFIX_ERROR_UNSUPPORTED_FORMAT;
    }

    const int32_t bpp = (src->format == LUMAFIX_PIXEL_FORMAT_RGB888) ? 3 : 4;
    if (src->stride_bytes < src->width * bpp || dst->stride_bytes < dst->width * bpp) {
        return LUMAFIX_ERROR_INVALID_STRIDE;
    }

    const int32_t sw = src->width;
    const int32_t sh = src->height;
    const int32_t dw = dst->width;
    const int32_t dh = dst->height;

    if (sw == dw && sh == dh) {
        if (src->data != dst->data) {
            const size_t row_bytes = static_cast<size_t>(sw) * static_cast<size_t>(bpp);
            for (int32_t y = 0; y < sh; ++y) {
                std::memcpy(dst->data + static_cast<size_t>(y) * static_cast<size_t>(dst->stride_bytes),
                            src->data + static_cast<size_t>(y) * static_cast<size_t>(src->stride_bytes),
                            row_bytes);
            }
        }
        return LUMAFIX_SUCCESS;
    }

    const float scale_x = (dw > 1) ? static_cast<float>(sw - 1) / static_cast<float>(dw - 1) : 0.0f;
    const float scale_y = (dh > 1) ? static_cast<float>(sh - 1) / static_cast<float>(dh - 1) : 0.0f;

    ThreadPool::instance().parallel_for_rows(dh, 32, [&](int32_t y0, int32_t y1) {
        for (int32_t dy = y0; dy < y1; ++dy) {
            const float sy = static_cast<float>(dy) * scale_y;
            const int32_t sy0 = static_cast<int32_t>(sy);
            const int32_t sy1 = std::min(sh - 1, sy0 + 1);
            const float fy = sy - static_cast<float>(sy0);

            const uint8_t* r0 = src->data + static_cast<size_t>(sy0) * static_cast<size_t>(src->stride_bytes);
            const uint8_t* r1 = src->data + static_cast<size_t>(sy1) * static_cast<size_t>(src->stride_bytes);
            uint8_t* drow = dst->data + static_cast<size_t>(dy) * static_cast<size_t>(dst->stride_bytes);

            for (int32_t dx = 0; dx < dw; ++dx) {
                const float sx = static_cast<float>(dx) * scale_x;
                const int32_t sx0 = static_cast<int32_t>(sx);
                const int32_t sx1 = std::min(sw - 1, sx0 + 1);
                const float fx = sx - static_cast<float>(sx0);

                const float w00 = (1.0f - fx) * (1.0f - fy);
                const float w10 = fx * (1.0f - fy);
                const float w01 = (1.0f - fx) * fy;
                const float w11 = fx * fy;

                const uint8_t* p00 = r0 + sx0 * bpp;
                const uint8_t* p10 = r0 + sx1 * bpp;
                const uint8_t* p01 = r1 + sx0 * bpp;
                const uint8_t* p11 = r1 + sx1 * bpp;
                uint8_t* dp = drow + dx * bpp;

                for (int c = 0; c < bpp; ++c) {
                    const float val = p00[c] * w00 + p10[c] * w10 + p01[c] * w01 + p11[c] * w11;
                    dp[c] = clamp_u8(static_cast<int>(val + 0.5f));
                }
            }
        }
    });

    return LUMAFIX_SUCCESS;
}

} // namespace lumafix
