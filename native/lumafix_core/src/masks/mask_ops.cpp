#include "mask_ops.h"
#include "../color/hsl_mixer.h"
#include "../color/skin_detect.h"
#include "../core/thread_pool.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace lumafix {

static inline float distance_to_segment(
    float px, float py,
    float x1, float y1,
    float x2, float y2
) {
    const float dx = x2 - x1;
    const float dy = y2 - y1;
    const float len_sq = dx * dx + dy * dy;
    if (len_sq < 1e-6f) {
        const float ddx = px - x1;
        const float ddy = py - y1;
        return std::sqrt(ddx * ddx + ddy * ddy);
    }
    const float t = clamp_float(((px - x1) * dx + (py - y1) * dy) / len_sq, 0.0f, 1.0f);
    const float proj_x = x1 + t * dx;
    const float proj_y = y1 + t * dy;
    const float ddx = px - proj_x;
    const float ddy = py - proj_y;
    return std::sqrt(ddx * ddx + ddy * ddy);
}

LumaFixStatus paint_brush_stroke_u8(
    uint8_t* buffer,
    int32_t width,
    int32_t height,
    float x0,
    float y0,
    float x1,
    float y1,
    float radius,
    float hardness,
    float opacity,
    int32_t is_erase
) {
    if (!buffer) return LUMAFIX_ERROR_NULL_POINTER;
    if (width <= 0 || height <= 0) return LUMAFIX_ERROR_INVALID_DIMENSIONS;
    if (radius <= 0.0f || opacity <= 0.0f) return LUMAFIX_SUCCESS;

    const int32_t min_x = std::max<int32_t>(0, static_cast<int32_t>(std::floor(std::min(x0, x1) - radius - 1.0f)));
    const int32_t max_x = std::min<int32_t>(width - 1, static_cast<int32_t>(std::ceil(std::max(x0, x1) + radius + 1.0f)));
    const int32_t min_y = std::max<int32_t>(0, static_cast<int32_t>(std::floor(std::min(y0, y1) - radius - 1.0f)));
    const int32_t max_y = std::min<int32_t>(height - 1, static_cast<int32_t>(std::ceil(std::max(y0, y1) + radius + 1.0f)));

    const float clamped_hardness = clamp_float(hardness, 0.0f, 1.0f);
    const float inner_radius = radius * clamped_hardness;
    const float feather_dist = radius - inner_radius;
    const float clamped_opacity = clamp_float(opacity, 0.0f, 1.0f);

    for (int32_t y = min_y; y <= max_y; ++y) {
        const float py = static_cast<float>(y);
        const size_t row_off = static_cast<size_t>(y) * static_cast<size_t>(width);
        for (int32_t x = min_x; x <= max_x; ++x) {
            const float px = static_cast<float>(x);
            const float dist = distance_to_segment(px, py, x0, y0, x1, y1);
            if (dist > radius) continue;

            float falloff = 1.0f;
            if (dist > inner_radius && feather_dist > 1e-4f) {
                const float t = clamp_float((dist - inner_radius) / feather_dist, 0.0f, 1.0f);
                falloff = 1.0f - (t * t * (3.0f - 2.0f * t));
            }

            const float stamp_alpha = clamp_float(falloff * clamped_opacity, 0.0f, 1.0f);
            const size_t idx = row_off + static_cast<size_t>(x);
            const uint8_t current = buffer[idx];

            if (is_erase != 0) {
                buffer[idx] = clamp_u8(static_cast<int>(std::round(static_cast<float>(current) * (1.0f - stamp_alpha))));
            } else {
                const float curr_norm = static_cast<float>(current) / 255.0f;
                const float blended = curr_norm + stamp_alpha * (1.0f - curr_norm);
                buffer[idx] = clamp_u8(static_cast<int>(std::round(blended * 255.0f)));
            }
        }
    }

    return LUMAFIX_SUCCESS;
}

static inline float calculate_mask_alpha(
    const LumaFixMaskDescriptor& mask,
    float px,
    float py,
    int32_t width,
    int32_t height
) {
    if (mask.is_visible == 0) return 0.0f;

    float raw_alpha = 0.0f;
    const float norm_x = px / static_cast<float>(width);
    const float norm_y = py / static_cast<float>(height);

    if (mask.mask_bytes != nullptr && mask.mask_width > 0 && mask.mask_height > 0) {
        const int32_t mw = mask.mask_width;
        const int32_t mh = mask.mask_height;
        const float u = clamp_float(norm_x * static_cast<float>(mw - 1), 0.0f, static_cast<float>(mw - 1));
        const float v = clamp_float(norm_y * static_cast<float>(mh - 1), 0.0f, static_cast<float>(mh - 1));

        const int32_t x0 = static_cast<int32_t>(u);
        const int32_t y0 = static_cast<int32_t>(v);
        const int32_t x1 = std::min(x0 + 1, mw - 1);
        const int32_t y1 = std::min(y0 + 1, mh - 1);
        const float fx = u - static_cast<float>(x0);
        const float fy = v - static_cast<float>(y0);

        const uint8_t a00 = mask.mask_bytes[y0 * mw + x0];
        const uint8_t a10 = mask.mask_bytes[y0 * mw + x1];
        const uint8_t a01 = mask.mask_bytes[y1 * mw + x0];
        const uint8_t a11 = mask.mask_bytes[y1 * mw + x1];

        const float top = a00 * (1.0f - fx) + a10 * fx;
        const float bot = a01 * (1.0f - fx) + a11 * fx;
        raw_alpha = (top * (1.0f - fy) + bot * fy) / 255.0f;
    } else if (mask.type == LUMAFIX_MASK_BRUSH || mask.type == LUMAFIX_MASK_SUBJECT) {
        // Brush/Subject masks require a rasterized `mask_bytes` alpha buffer;
        // legacy vector-only brushPoints are routed to Dart MaskEngine fallback.
        raw_alpha = 0.0f;
    } else if (mask.type == LUMAFIX_MASK_LINEAR_GRADIENT) {
        const float vx = mask.linear_end_x - mask.linear_start_x;
        const float vy = mask.linear_end_y - mask.linear_start_y;
        const float len_sq = vx * vx + vy * vy;
        if (len_sq >= 1e-6f) {
            const float t = ((norm_x - mask.linear_start_x) * vx + (norm_y - mask.linear_start_y) * vy) / len_sq;
            raw_alpha = clamp_float(t, 0.0f, 1.0f);
        }
    } else if (mask.type == LUMAFIX_MASK_RADIAL_GRADIENT) {
        const float rx = clamp_float(mask.radial_radius_x, 0.01f, 2.0f);
        const float ry = clamp_float(mask.radial_radius_y, 0.01f, 2.0f);
        const float feather = clamp_float(mask.radial_feather, 0.01f, 1.0f);

        const float dx = (norm_x - mask.radial_center_x) / rx;
        const float dy = (norm_y - mask.radial_center_y) / ry;
        const float dist = std::sqrt(dx * dx + dy * dy);
        const float inner = 1.0f - feather;
        if (dist <= inner) {
            raw_alpha = 1.0f;
        } else if (dist < 1.0f) {
            raw_alpha = clamp_float(1.0f - (dist - inner) / feather, 0.0f, 1.0f);
        }
    }

    if (mask.inverted != 0) {
        raw_alpha = 1.0f - raw_alpha;
    }
    raw_alpha *= clamp_float(mask.density, 0.0f, 1.0f);
    return clamp_float(raw_alpha * mask.opacity, 0.0f, 1.0f);
}

static inline bool is_mask_tone_identity(const LumaFixMaskToneParameters& t) {
    return std::abs(t.exposure) < 1e-4f &&
           std::abs(t.brightness) < 1e-4f &&
           std::abs(t.contrast) < 1e-4f &&
           std::abs(t.highlights) < 1e-4f &&
           std::abs(t.shadows) < 1e-4f &&
           std::abs(t.whites) < 1e-4f &&
           std::abs(t.blacks) < 1e-4f &&
           std::abs(t.warmth) < 1e-4f &&
           std::abs(t.tint) < 1e-4f &&
           std::abs(t.saturation) < 1e-4f &&
           std::abs(t.vibrance) < 1e-4f &&
           std::abs(t.clarity) < 1e-4f &&
           std::abs(t.texture) < 1e-4f &&
           std::abs(t.dehaze) < 1e-4f &&
           is_hsl_neutral(&t.hsl);
}

LumaFixStatus apply_masks_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixMaskDescriptor* masks,
    int32_t mask_count,
    int32_t show_overlay
) {
    if (!src || !dst || !src->data || !dst->data) {
        return LUMAFIX_ERROR_NULL_POINTER;
    }
    if (mask_count > 0 && !masks) {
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

    if (src->data != dst->data) {
        for (int32_t y = 0; y < h; ++y) {
            std::memcpy(dst->data + static_cast<size_t>(y) * static_cast<size_t>(dst->stride_bytes),
                        src->data + static_cast<size_t>(y) * static_cast<size_t>(src->stride_bytes),
                        min_row_bytes);
        }
    }

    if (mask_count <= 0) return LUMAFIX_SUCCESS;

    for (int32_t m = 0; m < mask_count; ++m) {
        const LumaFixMaskDescriptor& mask = masks[m];
        if (mask.is_visible == 0 || mask.opacity <= 0.0f) continue;

        const LumaFixMaskToneParameters& tone = mask.adjustments;
        const bool has_adjustments = !is_mask_tone_identity(tone);
        if (!has_adjustments && show_overlay == 0) continue;

        const float exp_factor = std::pow(2.0f, tone.exposure / 50.0f);
        const float brightness_off = (tone.brightness / 100.0f) * 50.0f;
        const float contrast_factor = 1.0f + (tone.contrast / 100.0f) * 0.8f;
        const float sat_factor = clamp_float((tone.saturation + 100.0f) / 100.0f, 0.0f, 3.0f);
        const float warmth_off = (tone.warmth / 100.0f) * 35.0f;
        const float tint_off = (tone.tint / 100.0f) * 30.0f;
        const float clarity_factor = (tone.clarity / 100.0f) * 0.7f;
        const float texture_factor = (tone.texture / 100.0f) * 0.4f;
        const float dehaze_factor = (tone.dehaze / 100.0f) * 0.3f;
        const float vibrance_factor = tone.vibrance / 100.0f;
        const bool has_hsl = !is_hsl_neutral(&tone.hsl);

        HslHueLut hsl_lut;
        if (has_hsl) {
            hsl_lut.build(tone.hsl);
        }

        ThreadPool::instance().parallel_for_rows(h, 32, [&](int32_t y0, int32_t y1) {
            for (int32_t y = y0; y < y1; ++y) {
                const float py = static_cast<float>(y);
                uint8_t* row = dst->data + static_cast<size_t>(y) * static_cast<size_t>(dst->stride_bytes);
                for (int32_t x = 0; x < w; ++x) {
                    const float alpha = calculate_mask_alpha(mask, static_cast<float>(x), py, w, h);
                    if (alpha <= 1e-4f) continue;

                    uint8_t* p = row + x * bpp;
                    const float r_orig = static_cast<float>(p[0]);
                    const float g_orig = static_cast<float>(p[1]);
                    const float b_orig = static_cast<float>(p[2]);
                    float r = r_orig, g = g_orig, b = b_orig;

                    if (has_adjustments) {
                        if (tone.exposure != 0.0f) {
                            r *= exp_factor;
                            g *= exp_factor;
                            b *= exp_factor;
                        }
                        if (tone.brightness != 0.0f) {
                            r += brightness_off;
                            g += brightness_off;
                            b += brightness_off;
                        }
                        if (tone.contrast != 0.0f) {
                            r = (r - 128.0f) * contrast_factor + 128.0f;
                            g = (g - 128.0f) * contrast_factor + 128.0f;
                            b = (b - 128.0f) * contrast_factor + 128.0f;
                        }

                        const float cur_lum = 0.2126f * r + 0.7152f * g + 0.0722f * b;
                        if (tone.highlights != 0.0f && cur_lum > 100.0f) {
                            const float off_h = (tone.highlights / 100.0f) * 40.0f * clamp_float((cur_lum - 100.0f) / 155.0f, 0.0f, 1.0f);
                            r += off_h; g += off_h; b += off_h;
                        }
                        if (tone.shadows != 0.0f && cur_lum < 155.0f) {
                            const float off_s = (tone.shadows / 100.0f) * 40.0f * clamp_float((155.0f - cur_lum) / 155.0f, 0.0f, 1.0f);
                            r += off_s; g += off_s; b += off_s;
                        }
                        if (tone.whites != 0.0f && cur_lum > 180.0f) {
                            const float off_w = (tone.whites / 100.0f) * 35.0f * clamp_float((cur_lum - 180.0f) / 75.0f, 0.0f, 1.0f);
                            r += off_w; g += off_w; b += off_w;
                        }
                        if (tone.blacks != 0.0f && cur_lum < 75.0f) {
                            const float off_b = (tone.blacks / 100.0f) * 35.0f * clamp_float((75.0f - cur_lum) / 75.0f, 0.0f, 1.0f);
                            r += off_b; g += off_b; b += off_b;
                        }

                        if (tone.warmth != 0.0f) {
                            r += warmth_off;
                            b -= warmth_off;
                        }
                        if (tone.tint != 0.0f) {
                            g -= tint_off;
                            r += tint_off * 0.5f;
                            b += tint_off * 0.5f;
                        }

                        if (tone.saturation != 0.0f || tone.vibrance != 0.0f) {
                            const float lum = 0.2126f * r + 0.7152f * g + 0.0722f * b;
                            if (tone.saturation != 0.0f) {
                                r = lum + (r - lum) * sat_factor;
                                g = lum + (g - lum) * sat_factor;
                                b = lum + (b - lum) * sat_factor;
                            }
                            if (tone.vibrance != 0.0f) {
                                const float max_c = std::max({r, g, b});
                                const float min_c = std::min({r, g, b});
                                const float sat = (max_c == 0.0f) ? 0.0f : (max_c - min_c) / max_c;
                                const float sat_w = clamp_float(1.0f - sat, 0.0f, 1.0f);
                                const float skin_p = compute_skin_probability(
                                    clamp_float(r / 255.0f, 0.0f, 1.0f),
                                    clamp_float(g / 255.0f, 0.0f, 1.0f),
                                    clamp_float(b / 255.0f, 0.0f, 1.0f)
                                );
                                const float skin_prot = (vibrance_factor > 0.0f) ? (1.0f - 0.65f * skin_p) : 1.0f;
                                const float amt = vibrance_factor * sat_w * 1.25f * skin_prot;
                                r += (r - lum) * amt;
                                g += (g - lum) * amt;
                                b += (b - lum) * amt;
                            }
                        }

                        if (tone.clarity != 0.0f) {
                            const float lum = 0.2126f * r + 0.7152f * g + 0.0722f * b;
                            const float mid_w = 1.0f - clamp_float(std::abs(lum - 128.0f) / 128.0f, 0.0f, 1.0f);
                            const float d = (lum - 128.0f) * clarity_factor * mid_w;
                            r += d; g += d; b += d;
                        }
                        if (tone.texture != 0.0f) {
                            const float lum = 0.2126f * r + 0.7152f * g + 0.0722f * b;
                            const float d = (lum - 128.0f) * texture_factor;
                            r += d; g += d; b += d;
                        }
                        if (tone.dehaze != 0.0f) {
                            const float sub = (tone.dehaze / 100.0f) * 10.0f;
                            r = (r - 128.0f) * (1.0f + dehaze_factor) + 128.0f - sub;
                            g = (g - 128.0f) * (1.0f + dehaze_factor) + 128.0f - sub;
                            b = (b - 128.0f) * (1.0f + dehaze_factor) + 128.0f - sub;
                        }

                        if (has_hsl) {
                            uint8_t ru = clamp_u8(static_cast<int>(std::round(r)));
                            uint8_t gu = clamp_u8(static_cast<int>(std::round(g)));
                            uint8_t bu = clamp_u8(static_cast<int>(std::round(b)));
                            hsl_lut.apply_pixel(ru, gu, bu);
                            r = static_cast<float>(ru);
                            g = static_cast<float>(gu);
                            b = static_cast<float>(bu);
                        }

                        r = r_orig * (1.0f - alpha) + r * alpha;
                        g = g_orig * (1.0f - alpha) + g * alpha;
                        b = b_orig * (1.0f - alpha) + b * alpha;
                    }

                    if (show_overlay != 0) {
                        const float ov = alpha * 0.45f;
                        r = r * (1.0f - ov) + 245.0f * ov;
                        g = g * (1.0f - ov) + 35.0f * ov;
                        b = b * (1.0f - ov) + 45.0f * ov;
                    }

                    p[0] = clamp_u8(static_cast<int>(std::round(r)));
                    p[1] = clamp_u8(static_cast<int>(std::round(g)));
                    p[2] = clamp_u8(static_cast<int>(std::round(b)));
                }
            }
        });
    }

    return LUMAFIX_SUCCESS;
}

} // namespace lumafix
