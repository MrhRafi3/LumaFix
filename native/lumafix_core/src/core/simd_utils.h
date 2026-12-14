#ifndef LUMAFIX_CORE_SIMD_UTILS_H
#define LUMAFIX_CORE_SIMD_UTILS_H

#include <cstdint>

#if defined(__ARM_NEON) || defined(__aarch64__)
#include <arm_neon.h>
#define LUMAFIX_HAS_NEON 1
#else
#define LUMAFIX_HAS_NEON 0
#endif

namespace lumafix {
namespace simd {

/**
 * Fast RGBA8888 <-> BGRA8888 row swizzle (ARM NEON accelerated, scalar fallback).
 */
inline void swizzle_rgba_bgra_row(const uint8_t* src, uint8_t* dst, int32_t width) {
    int32_t x = 0;
#if LUMAFIX_HAS_NEON
    for (; x + 16 <= width; x += 16) {
        uint8x16x4_t v = vld4q_u8(src + x * 4);
        uint8x16_t tmp = v.val[0];
        v.val[0] = v.val[2];
        v.val[2] = tmp;
        vst4q_u8(dst + x * 4, v);
    }
#endif
    for (; x < width; ++x) {
        const uint8_t* s = src + x * 4;
        uint8_t* d = dst + x * 4;
        d[0] = s[2];
        d[1] = s[1];
        d[2] = s[0];
        d[3] = s[3];
    }
}

/**
 * Fast horizontal box-blur pass for 32-bit/pixel RGBA8888 or 24-bit/pixel RGB888
 * using O(1) sliding window running sums.
 */
inline void box_blur_row_sliding(
    const uint8_t* src_row,
    uint8_t* dst_row,
    int32_t width,
    int32_t channels,
    int32_t radius
) {
    if (width <= 0) return;

    int32_t sum_r = 0;
    int32_t sum_g = 0;
    int32_t sum_b = 0;

    // Initialize window for x = 0: [0 .. min(width - 1, radius)]
    const int32_t init_end = (radius < width - 1) ? radius : (width - 1);
    for (int32_t kx = 0; kx <= init_end; ++kx) {
        const uint8_t* p = src_row + kx * channels;
        sum_r += p[0];
        sum_g += p[1];
        sum_b += p[2];
    }

    for (int32_t x = 0; x < width; ++x) {
        const int32_t start_x = (x - radius > 0) ? (x - radius) : 0;
        const int32_t end_x = (x + radius < width - 1) ? (x + radius) : (width - 1);
        const int32_t count = end_x - start_x + 1;

        uint8_t* d = dst_row + x * channels;
        d[0] = static_cast<uint8_t>(sum_r / count);
        d[1] = static_cast<uint8_t>(sum_g / count);
        d[2] = static_cast<uint8_t>(sum_b / count);
        if (channels == 4) {
            d[3] = src_row[x * 4 + 3];
        }

        // Slide window to x + 1
        const int32_t leaving = x - radius;
        if (leaving >= 0) {
            const uint8_t* p_out = src_row + leaving * channels;
            sum_r -= p_out[0];
            sum_g -= p_out[1];
            sum_b -= p_out[2];
        }
        const int32_t entering = x + 1 + radius;
        if (entering < width) {
            const uint8_t* p_in = src_row + entering * channels;
            sum_r += p_in[0];
            sum_g += p_in[1];
            sum_b += p_in[2];
        }
    }
}

/**
 * NEON-accelerated Rec.709 monochrome row conversion for RGBA8888.
 * Uses IEEE-754 float32x4_t matching std::round(0.2126*R + 0.7152*G + 0.0722*B).
 */
inline void monochrome_row_rgba8(const uint8_t* src_row, uint8_t* dst_row, int32_t width) {
    int32_t x = 0;
#if LUMAFIX_HAS_NEON
    const float32x4_t w_r = vdupq_n_f32(0.2126f);
    const float32x4_t w_g = vdupq_n_f32(0.7152f);
    const float32x4_t w_b = vdupq_n_f32(0.0722f);
    const float32x4_t half = vdupq_n_f32(0.5f);
    const float32x4_t v_zero = vdupq_n_f32(0.0f);
    const float32x4_t v_255 = vdupq_n_f32(255.0f);

    for (; x + 8 <= width; x += 8) {
        uint8x8x4_t px = vld4_u8(src_row + x * 4);
        uint16x8_t r16 = vmovl_u8(px.val[0]);
        uint16x8_t g16 = vmovl_u8(px.val[1]);
        uint16x8_t b16 = vmovl_u8(px.val[2]);

        float32x4_t r_lo = vcvtq_f32_u32(vmovl_u16(vget_low_u16(r16)));
        float32x4_t g_lo = vcvtq_f32_u32(vmovl_u16(vget_low_u16(g16)));
        float32x4_t b_lo = vcvtq_f32_u32(vmovl_u16(vget_low_u16(b16)));

        float32x4_t lum_lo = vmlaq_f32(vmlaq_f32(vmulq_f32(r_lo, w_r), g_lo, w_g), b_lo, w_b);
        lum_lo = vminq_f32(vmaxq_f32(vaddq_f32(lum_lo, half), v_zero), v_255);
        uint32x4_t u_lo = vcvtq_u32_f32(lum_lo);

        float32x4_t r_hi = vcvtq_f32_u32(vmovl_u16(vget_high_u16(r16)));
        float32x4_t g_hi = vcvtq_f32_u32(vmovl_u16(vget_high_u16(g16)));
        float32x4_t b_hi = vcvtq_f32_u32(vmovl_u16(vget_high_u16(b16)));

        float32x4_t lum_hi = vmlaq_f32(vmlaq_f32(vmulq_f32(r_hi, w_r), g_hi, w_g), b_hi, w_b);
        lum_hi = vminq_f32(vmaxq_f32(vaddq_f32(lum_hi, half), v_zero), v_255);
        uint32x4_t u_hi = vcvtq_u32_f32(lum_hi);

        uint16x8_t u16 = vcombine_u16(vqmovn_u32(u_lo), vqmovn_u32(u_hi));
        uint8x8_t gray = vqmovn_u16(u16);

        px.val[0] = gray;
        px.val[1] = gray;
        px.val[2] = gray;
        vst4_u8(dst_row + x * 4, px);
    }
#endif
    for (; x < width; ++x) {
        const uint8_t* s = src_row + x * 4;
        uint8_t* d = dst_row + x * 4;
        const float lum = 0.2126f * s[0] + 0.7152f * s[1] + 0.0722f * s[2];
        int g_i = static_cast<int>(lum + 0.5f);
        if (g_i < 0) g_i = 0;
        if (g_i > 255) g_i = 255;
        const uint8_t gray = static_cast<uint8_t>(g_i);
        d[0] = gray;
        d[1] = gray;
        d[2] = gray;
        d[3] = s[3];
    }
}

} // namespace simd
} // namespace lumafix

#endif // LUMAFIX_CORE_SIMD_UTILS_H
