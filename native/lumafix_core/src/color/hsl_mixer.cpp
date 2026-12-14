#include "hsl_mixer.h"

namespace lumafix {

bool is_hsl_neutral(const LumaFixHslParameters* hsl) {
    if (hsl == nullptr) return true;
    const LumaFixHslBand* bands[8] = {
        &hsl->red, &hsl->orange, &hsl->yellow, &hsl->green,
        &hsl->aqua, &hsl->blue, &hsl->purple, &hsl->magenta
    };
    for (int i = 0; i < 8; i++) {
        if (std::abs(bands[i]->hue) > 1e-4f ||
            std::abs(bands[i]->saturation) > 1e-4f ||
            std::abs(bands[i]->luminance) > 1e-4f) {
            return false;
        }
    }
    return true;
}

void HslHueLut::build(const LumaFixHslParameters& hsl) {
    static const float center_hues[8] = {
        0.0f, 30.0f, 60.0f, 120.0f, 180.0f, 240.0f, 280.0f, 320.0f
    };
    static const float half_widths[8] = {
        35.0f, 28.0f, 38.0f, 48.0f, 42.0f, 42.0f, 32.0f, 32.0f
    };
    const LumaFixHslBand* bands[8] = {
        &hsl.red, &hsl.orange, &hsl.yellow, &hsl.green,
        &hsl.aqua, &hsl.blue, &hsl.purple, &hsl.magenta
    };

    constexpr float kPi = 3.141592653589793f;
    for (int k = 0; k < kSize; ++k) {
        const float h = static_cast<float>(k) * 0.5f;
        float total_weight = 0.0f;
        float sum_dh = 0.0f;
        float sum_ds = 0.0f;
        float sum_dl = 0.0f;

        for (int i = 0; i < 8; ++i) {
            float d = std::abs(h - center_hues[i]);
            if (d > 180.0f) d = 360.0f - d;
            if (d < half_widths[i]) {
                const float weight = 0.5f * (1.0f + std::cos(kPi * d / half_widths[i]));
                total_weight += weight;
                sum_dh += weight * (bands[i]->hue * 0.45f);
                sum_ds += weight * (bands[i]->saturation / 100.0f);
                sum_dl += weight * (bands[i]->luminance / 100.0f * 0.5f);
            }
        }

        if (total_weight > 1e-4f) {
            const float norm = 1.0f / std::max(1.0f, total_weight);
            d_h[k] = sum_dh * norm;
            d_s[k] = sum_ds * norm;
            d_l[k] = sum_dl * norm;
        } else {
            d_h[k] = 0.0f;
            d_s[k] = 0.0f;
            d_l[k] = 0.0f;
        }
    }
}

} // namespace lumafix
