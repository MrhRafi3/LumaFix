#ifndef LUMAFIX_PORTRAIT_OPS_H
#define LUMAFIX_PORTRAIT_OPS_H

#include "lumafix_engine.h"

namespace lumafix {

LumaFixStatus process_portrait_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixPortraitParameters* params
);

} // namespace lumafix

#endif // LUMAFIX_PORTRAIT_OPS_H
