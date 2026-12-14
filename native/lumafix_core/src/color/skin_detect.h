#ifndef LUMAFIX_COLOR_SKIN_DETECT_H
#define LUMAFIX_COLOR_SKIN_DETECT_H

#include <algorithm>
#include <cmath>

namespace lumafix {

inline float clamp_float(float val, float min_val, float max_val) {
    if (val < min_val) return min_val;
    if (val > max_val) return max_val;
    return val;
}

inline double clamp_double(double val, double min_val, double max_val) {
    if (val < min_val) return min_val;
    if (val > max_val) return max_val;
    return val;
}

inline uint8_t clamp_u8(int val) {
    if (val < 0) return 0;
    if (val > 255) return 255;
    return static_cast<uint8_t>(val);
}

inline void rgb_to_hsl(float r, float g, float b, float& h, float& s, float& l) {
    const float max_c = std::max({r, g, b});
    const float min_c = std::min({r, g, b});
    const float delta = max_c - min_c;

    l = (max_c + min_c) * 0.5f;

    if (delta < 1e-5f) {
        h = 0.0f;
        s = 0.0f;
    } else {
        s = (l > 0.5f) ? (delta / (2.0f - max_c - min_c)) : (delta / (max_c + min_c));

        if (max_c == r) {
            h = (g - b) / delta + (g < b ? 6.0f : 0.0f);
        } else if (max_c == g) {
            h = (b - r) / delta + 2.0f;
        } else {
            h = (r - g) / delta + 4.0f;
        }
        h *= 60.0f;
    }
}

inline float hue_to_rgb(float p, float q, float t) {
    if (t < 0.0f) t += 1.0f;
    if (t > 1.0f) t -= 1.0f;
    if (t < 1.0f / 6.0f) return p + (q - p) * 6.0f * t;
    if (t < 1.0f / 2.0f) return q;
    if (t < 2.0f / 3.0f) return p + (q - p) * (2.0f / 3.0f - t) * 6.0f;
    return p;
}

inline void hsl_to_rgb(float h, float s, float l, float& r, float& g, float& b) {
    if (s < 1e-5f) {
        r = g = b = l;
    } else {
        h = h / 360.0f;
        if (h < 0.0f) h += 1.0f;
        if (h >= 1.0f) h -= 1.0f;

        const float q = (l < 0.5f) ? (l * (1.0f + s)) : (l + s - l * s);
        const float p = 2.0f * l - q;

        r = hue_to_rgb(p, q, h + 1.0f / 3.0f);
        g = hue_to_rgb(p, q, h);
        b = hue_to_rgb(p, q, h - 1.0f / 3.0f);
    }
}

/**
 * Returns skin tone probability in [0.0f, 1.0f] for normalized RGB inputs.
 * Fast early-exit for non-skin pixels (r <= g || g <= b).
 */
inline float compute_skin_probability(float r, float g, float b) {
    if (r <= g || g <= b || r < 0.15f || r > 0.98f) {
        return 0.0f;
    }

    float h, s, l;
    rgb_to_hsl(r, g, b, h, s, l);

    if (h < 10.0f || h > 50.0f) return 0.0f;
    if (s < 0.12f || s > 0.72f) return 0.0f;
    if (l < 0.15f || l > 0.92f) return 0.0f;

    const float hue_weight = clamp_float(1.0f - (std::abs(h - 28.0f) / 22.0f), 0.0f, 1.0f);
    const float sat_weight = clamp_float(1.0f - (std::abs(s - 0.38f) / 0.34f), 0.0f, 1.0f);
    const float lum_weight = clamp_float(1.0f - (std::abs(l - 0.55f) / 0.40f), 0.0f, 1.0f);

    return hue_weight * sat_weight * lum_weight;
}

} // namespace lumafix

#endif // LUMAFIX_COLOR_SKIN_DETECT_H
