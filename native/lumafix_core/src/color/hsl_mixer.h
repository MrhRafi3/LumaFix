#ifndef LUMAFIX_COLOR_HSL_MIXER_H
#define LUMAFIX_COLOR_HSL_MIXER_H

#include "lumafix_engine.h"
#include "skin_detect.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace lumafix {

bool is_hsl_neutral(const LumaFixHslParameters* hsl);

/**
 * Precomputed 720-entry (0.5 deg) Hue LUT for zero-trig per-pixel HSL mixing.
 */
struct HslHueLut {
    static constexpr int kSize = 720;
    float d_h[kSize];
    float d_s[kSize];
    float d_l[kSize];

    void build(const LumaFixHslParameters& hsl);

    inline void apply_pixel(uint8_t& r_u8, uint8_t& g_u8, uint8_t& b_u8) const {
        const float r = static_cast<float>(r_u8) / 255.0f;
        const float g = static_cast<float>(g_u8) / 255.0f;
        const float b = static_cast<float>(b_u8) / 255.0f;

        float h, s, l;
        rgb_to_hsl(r, g, b, h, s, l);

        if (s < 0.02f) {
            return;
        }

        // Linearly interpolate 0.5-deg LUT
        float pos = h * 2.0f;
        if (pos < 0.0f) pos = 0.0f;
        if (pos >= static_cast<float>(kSize)) pos -= static_cast<float>(kSize);
        const int idx0 = static_cast<int>(pos) % kSize;
        const int idx1 = (idx0 + 1) % kSize;
        const float frac = pos - static_cast<float>(static_cast<int>(pos));

        const float dh = d_h[idx0] + (d_h[idx1] - d_h[idx0]) * frac;
        const float ds = d_s[idx0] + (d_s[idx1] - d_s[idx0]) * frac;
        const float dl = d_l[idx0] + (d_l[idx1] - d_l[idx0]) * frac;

        h = h + dh;
        if (h < 0.0f) h += 360.0f;
        if (h >= 360.0f) h -= 360.0f;
        s = clamp_float(s * (1.0f + ds), 0.0f, 1.0f);
        l = clamp_float(l + dl, 0.0f, 1.0f);

        float out_r, out_g, out_b;
        hsl_to_rgb(h, s, l, out_r, out_g, out_b);

        r_u8 = clamp_u8(static_cast<int>(std::round(out_r * 255.0f)));
        g_u8 = clamp_u8(static_cast<int>(std::round(out_g * 255.0f)));
        b_u8 = clamp_u8(static_cast<int>(std::round(out_b * 255.0f)));
    }
};

} // namespace lumafix

#endif // LUMAFIX_COLOR_HSL_MIXER_H
