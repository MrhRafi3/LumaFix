#ifndef LUMAFIX_ANALYSIS_HISTOGRAM_H
#define LUMAFIX_ANALYSIS_HISTOGRAM_H

#include "lumafix_engine.h"

namespace lumafix {

LumaFixStatus compute_histogram_rgba8(
    const LumaFixImageBuffer* src,
    uint32_t* out_r256,
    uint32_t* out_g256,
    uint32_t* out_b256,
    uint32_t* out_luma256
);

} // namespace lumafix

#endif // LUMAFIX_ANALYSIS_HISTOGRAM_H
