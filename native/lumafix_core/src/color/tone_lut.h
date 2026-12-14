#ifndef LUMAFIX_COLOR_TONE_LUT_H
#define LUMAFIX_COLOR_TONE_LUT_H

#include "lumafix_engine.h"
#include <cstdint>

namespace lumafix {

void interpolate_curve_channel(const LumaFixCurveChannel* channel, uint8_t lut[256]);

void build_composite_tone_luts(
    const LumaFixAdvancedToneParameters& tone,
    const LumaFixToneCurves* curves,
    uint8_t r_lut[256],
    uint8_t g_lut[256],
    uint8_t b_lut[256],
    bool& out_is_neutral
);

} // namespace lumafix

#endif // LUMAFIX_COLOR_TONE_LUT_H
