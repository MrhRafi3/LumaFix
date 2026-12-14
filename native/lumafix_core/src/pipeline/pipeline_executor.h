#ifndef LUMAFIX_PIPELINE_EXECUTOR_H
#define LUMAFIX_PIPELINE_EXECUTOR_H

#include "lumafix_engine.h"
#include <atomic>
#include <cstdint>

namespace lumafix {

LumaFixStatus execute_pipeline_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixPipelineParameters* params,
    const LumaFixToneCurves* curves,
    const std::atomic<uint64_t>* cancel_gen = nullptr,
    uint64_t expected_gen = 0
);

} // namespace lumafix

#endif // LUMAFIX_PIPELINE_EXECUTOR_H
