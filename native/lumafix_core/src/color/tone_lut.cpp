#include "tone_lut.h"
#include "skin_detect.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace lumafix {

static bool is_identity_curve(const LumaFixCurvePoint* points, int32_t count) {
    if (count == 0 || points == nullptr) return true;
    if (count != 2) return false;
    return (std::abs(points[0].x - 0.0f) < 1e-4f) &&
           (std::abs(points[0].y - 0.0f) < 1e-4f) &&
           (std::abs(points[1].x - 1.0f) < 1e-4f) &&
           (std::abs(points[1].y - 1.0f) < 1e-4f);
}

void interpolate_curve_channel(const LumaFixCurveChannel* channel, uint8_t lut[256]) {
    if (channel == nullptr || channel->point_count == 0 || channel->points == nullptr ||
        is_identity_curve(channel->points, channel->point_count)) {
        for (int i = 0; i < 256; i++) {
            lut[i] = static_cast<uint8_t>(i);
        }
        return;
    }

    std::vector<LumaFixCurvePoint> sorted(channel->points, channel->points + channel->point_count);
    std::sort(sorted.begin(), sorted.end(), [](const LumaFixCurvePoint& a, const LumaFixCurvePoint& b) {
        return a.x < b.x;
    });

    const int n = static_cast<int>(sorted.size());
    if (n == 1) {
        const uint8_t val = clamp_u8(static_cast<int>(std::round(sorted[0].y * 255.0f)));
        for (int i = 0; i < 256; i++) lut[i] = val;
        return;
    }

    // 1. Secant slopes
    std::vector<double> deltas(n - 1, 0.0);
    std::vector<double> h(n - 1, 0.0);
    for (int k = 0; k < n - 1; k++) {
        h[k] = static_cast<double>(sorted[k + 1].x) - static_cast<double>(sorted[k].x);
        deltas[k] = (h[k] > 1e-6) ? (static_cast<double>(sorted[k + 1].y) - static_cast<double>(sorted[k].y)) / h[k] : 0.0;
    }

    // 2. Initial slopes at nodes
    std::vector<double> d(n, 0.0);
    d[0] = deltas[0];
    d[n - 1] = deltas[n - 2];
    for (int k = 1; k < n - 1; k++) {
        if (deltas[k - 1] * deltas[k] <= 0.0) {
            d[k] = 0.0;
        } else {
            d[k] = (deltas[k - 1] + deltas[k]) / 2.0;
        }
    }

    // 3. Fritsch-Carlson monotonicity constraint
    for (int k = 0; k < n - 1; k++) {
        if (std::abs(deltas[k]) < 1e-6) {
            d[k] = 0.0;
            d[k + 1] = 0.0;
        } else {
            const double alpha = d[k] / deltas[k];
            const double beta = d[k + 1] / deltas[k];
            const double sum_sq = alpha * alpha + beta * beta;
            if (sum_sq > 9.0) {
                const double tau = 3.0 / std::sqrt(sum_sq);
                d[k] = tau * alpha * deltas[k];
                d[k + 1] = tau * beta * deltas[k];
            }
        }
    }

    // 4. Evaluate Hermite cubic spline across all 256 LUT values
    for (int i = 0; i < 256; i++) {
        const double norm_x = static_cast<double>(i) / 255.0;

        if (norm_x <= static_cast<double>(sorted.front().x)) {
            lut[i] = clamp_u8(static_cast<int>(std::round(static_cast<double>(sorted.front().y) * 255.0)));
        } else if (norm_x >= static_cast<double>(sorted.back().x)) {
            lut[i] = clamp_u8(static_cast<int>(std::round(static_cast<double>(sorted.back().y) * 255.0)));
        } else {
            int idx = 0;
            while (idx < n - 1 && static_cast<double>(sorted[idx + 1].x) < norm_x) {
                idx++;
            }
            const double p0_x = static_cast<double>(sorted[idx].x);
            const double p0_y = static_cast<double>(sorted[idx].y);
            const double p1_x = static_cast<double>(sorted[idx + 1].x);
            const double p1_y = static_cast<double>(sorted[idx + 1].y);
            const double seg_h = p1_x - p0_x;

            if (seg_h < 1e-6) {
                lut[i] = clamp_u8(static_cast<int>(std::round(p0_y * 255.0)));
            } else {
                const double t = (norm_x - p0_x) / seg_h;
                const double h00 = (1.0 + 2.0 * t) * (1.0 - t) * (1.0 - t);
                const double h10 = t * (1.0 - t) * (1.0 - t);
                const double h01 = t * t * (3.0 - 2.0 * t);
                const double h11 = t * t * (t - 1.0);
                const double interpolated_y = h00 * p0_y + h10 * seg_h * d[idx] + h01 * p1_y + h11 * seg_h * d[idx + 1];
                lut[i] = clamp_u8(static_cast<int>(std::round(clamp_double(interpolated_y, 0.0, 1.0) * 255.0)));
            }
        }
    }
}

void build_composite_tone_luts(
    const LumaFixAdvancedToneParameters& tone,
    const LumaFixToneCurves* curves,
    uint8_t r_lut[256],
    uint8_t g_lut[256],
    uint8_t b_lut[256],
    bool& out_is_neutral
) {
    const double exposure = clamp_double(tone.exposure, -100.0, 100.0);
    const double contrast = clamp_double(tone.contrast, -100.0, 100.0);
    const double brightness = clamp_double(tone.brightness, -100.0, 100.0);
    const double warmth = clamp_double(tone.warmth, -100.0, 100.0);
    const double tint = clamp_double(tone.tint, -100.0, 100.0);
    const double highlights = clamp_double(tone.highlights, -100.0, 100.0);
    const double shadows = clamp_double(tone.shadows, -100.0, 100.0);
    const double whites = clamp_double(tone.whites, -100.0, 100.0);
    const double blacks = clamp_double(tone.blacks, -100.0, 100.0);
    const double ambiance = clamp_double(tone.ambiance, -100.0, 100.0);

    uint8_t rgb_curve[256];
    uint8_t r_curve[256];
    uint8_t g_curve[256];
    uint8_t b_curve[256];

    if (curves != nullptr) {
        interpolate_curve_channel(&curves->rgb, rgb_curve);
        interpolate_curve_channel(&curves->red, r_curve);
        interpolate_curve_channel(&curves->green, g_curve);
        interpolate_curve_channel(&curves->blue, b_curve);
    } else {
        for (int i = 0; i < 256; i++) {
            rgb_curve[i] = static_cast<uint8_t>(i);
            r_curve[i] = static_cast<uint8_t>(i);
            g_curve[i] = static_cast<uint8_t>(i);
            b_curve[i] = static_cast<uint8_t>(i);
        }
    }

    double exposure_factor = 1.0;
    if (exposure > 0.0) {
        exposure_factor = 1.0 + (exposure / 100.0) * 1.5;
    } else if (exposure < 0.0) {
        exposure_factor = 1.0 / (1.0 + (-exposure / 100.0) * 1.5);
    }

    const double c_val = contrast * 1.5;
    const double contrast_factor = (259.0 * (c_val + 255.0)) / (255.0 * (259.0 - c_val));
    const double brightness_shift = brightness * 1.28;
    const double warmth_shift = warmth * 0.45;
    const double tint_shift = tint * 0.45;

    for (int i = 0; i < 256; i++) {
        double base = static_cast<double>(i) * exposure_factor;

        if (whites != 0.0 && i > 180) {
            const double weight = clamp_double((static_cast<double>(i) - 180.0) / 75.0, 0.0, 1.0);
            base += whites * 0.5 * weight;
        }
        if (blacks != 0.0 && i < 75) {
            const double weight = clamp_double((75.0 - static_cast<double>(i)) / 75.0, 0.0, 1.0);
            base += blacks * 0.5 * weight;
        }
        if (highlights != 0.0 && i > 100) {
            const double t_h = (static_cast<double>(i) - 100.0) / 155.0;
            const double smooth_h = t_h * t_h * (3.0 - 2.0 * t_h);
            base += highlights * 0.6 * smooth_h;
        }
        if (shadows != 0.0 && i < 155) {
            const double t_s = (155.0 - static_cast<double>(i)) / 155.0;
            const double smooth_s = t_s * t_s * (3.0 - 2.0 * t_s);
            const double t_black = clamp_double(static_cast<double>(i) / 16.0, 0.0, 1.0);
            const double black_taper = t_black * t_black * (3.0 - 2.0 * t_black);
            base += shadows * 0.6 * smooth_s * black_taper;
        }

        base = contrast_factor * (base - 128.0) + 128.0 + brightness_shift;

        if (ambiance != 0.0) {
            const double mid_weight = 1.0 - (std::abs(static_cast<double>(i) - 128.0) / 128.0);
            base += ambiance * 0.4 * mid_weight;
        }

        const int clamped_base = clamp_u8(static_cast<int>(std::round(clamp_double(base, 0.0, 255.0))));
        const uint8_t curved_base = rgb_curve[clamped_base];

        const double r_val = clamp_double(static_cast<double>(curved_base) + warmth_shift + (tint_shift * 0.6), 0.0, 255.0);
        const double g_val = clamp_double(static_cast<double>(curved_base) - (tint_shift * 0.8), 0.0, 255.0);
        const double b_val = clamp_double(static_cast<double>(curved_base) - warmth_shift + (tint_shift * 0.6), 0.0, 255.0);

        r_lut[i] = r_curve[clamp_u8(static_cast<int>(std::round(r_val)))];
        g_lut[i] = g_curve[clamp_u8(static_cast<int>(std::round(g_val)))];
        b_lut[i] = b_curve[clamp_u8(static_cast<int>(std::round(b_val)))];
    }

    out_is_neutral = true;
    for (int i = 0; i < 256; i++) {
        if (r_lut[i] != i || g_lut[i] != i || b_lut[i] != i) {
            out_is_neutral = false;
            break;
        }
    }
}

} // namespace lumafix
