#ifndef LUMAFIX_GEOMETRY_OPS_H
#define LUMAFIX_GEOMETRY_OPS_H

#include "lumafix_engine.h"

namespace lumafix {

LumaFixStatus compute_geometry_dimensions(
    int32_t src_width,
    int32_t src_height,
    const LumaFixGeometryParameters* params,
    int32_t* out_width,
    int32_t* out_height
);

LumaFixStatus transform_geometry_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixGeometryParameters* params
);

LumaFixStatus resize_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst
);

} // namespace lumafix

#endif // LUMAFIX_GEOMETRY_OPS_H
