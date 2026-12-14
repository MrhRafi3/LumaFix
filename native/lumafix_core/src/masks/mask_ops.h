#ifndef LUMAFIX_MASKS_MASK_OPS_H
#define LUMAFIX_MASKS_MASK_OPS_H

#include "lumafix_engine.h"

namespace lumafix {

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
);

LumaFixStatus apply_masks_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixMaskDescriptor* masks,
    int32_t mask_count,
    int32_t show_overlay
);

} // namespace lumafix

#endif // LUMAFIX_MASKS_MASK_OPS_H
