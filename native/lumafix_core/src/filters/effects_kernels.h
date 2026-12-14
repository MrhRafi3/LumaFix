#ifndef LUMAFIX_FILTERS_EFFECTS_KERNELS_H
#define LUMAFIX_FILTERS_EFFECTS_KERNELS_H

#include <atomic>
#include <cstdint>

namespace lumafix {

bool apply_structure_native(
    uint8_t* data, int32_t width, int32_t height, int32_t stride, int32_t channels,
    float strength, const std::atomic<uint64_t>* cancel_gen, uint64_t expected_gen
);

bool apply_native_sharpening(
    uint8_t* data, int32_t width, int32_t height, int32_t stride, int32_t channels,
    float strength, const std::atomic<uint64_t>* cancel_gen, uint64_t expected_gen
);

bool apply_fast_diffusion(
    uint8_t* data, int32_t width, int32_t height, int32_t stride, int32_t channels,
    float factor, bool highlight_only, const std::atomic<uint64_t>* cancel_gen, uint64_t expected_gen
);

bool apply_chromatic_aberration_native(
    uint8_t* data, int32_t width, int32_t height, int32_t stride, int32_t channels,
    float strength, const std::atomic<uint64_t>* cancel_gen, uint64_t expected_gen
);

bool apply_lens_blur_native(
    uint8_t* data, int32_t width, int32_t height, int32_t stride, int32_t channels,
    float strength, const std::atomic<uint64_t>* cancel_gen, uint64_t expected_gen
);

} // namespace lumafix

#endif // LUMAFIX_FILTERS_EFFECTS_KERNELS_H
