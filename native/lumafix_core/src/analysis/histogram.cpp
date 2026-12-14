#include "histogram.h"
#include "../core/thread_pool.h"

#include <cstring>
#include <mutex>

namespace lumafix {

LumaFixStatus compute_histogram_rgba8(
    const LumaFixImageBuffer* src,
    uint32_t* out_r256,
    uint32_t* out_g256,
    uint32_t* out_b256,
    uint32_t* out_luma256
) {
    if (!src || !src->data || !out_r256 || !out_g256 || !out_b256 || !out_luma256) {
        return LUMAFIX_ERROR_NULL_POINTER;
    }
    if (src->width <= 0 || src->height <= 0 || src->width > 65536 || src->height > 65536) {
        return LUMAFIX_ERROR_INVALID_DIMENSIONS;
    }
    if (src->format != LUMAFIX_PIXEL_FORMAT_RGBA8888 &&
        src->format != LUMAFIX_PIXEL_FORMAT_RGB888) {
        return LUMAFIX_ERROR_UNSUPPORTED_FORMAT;
    }

    const int32_t bpp = (src->format == LUMAFIX_PIXEL_FORMAT_RGB888) ? 3 : 4;
    if (src->stride_bytes < src->width * bpp) {
        return LUMAFIX_ERROR_INVALID_STRIDE;
    }

    std::memset(out_r256, 0, 256 * sizeof(uint32_t));
    std::memset(out_g256, 0, 256 * sizeof(uint32_t));
    std::memset(out_b256, 0, 256 * sizeof(uint32_t));
    std::memset(out_luma256, 0, 256 * sizeof(uint32_t));

    std::mutex merge_mutex;
    const int32_t width = src->width;
    const int32_t stride = src->stride_bytes;

    ThreadPool::instance().parallel_for_rows(src->height, 64, [&](int32_t y0, int32_t y1) {
        uint32_t lr[256] = {0};
        uint32_t lg[256] = {0};
        uint32_t lb[256] = {0};
        uint32_t ll[256] = {0};

        for (int32_t y = y0; y < y1; ++y) {
            const uint8_t* row = src->data + static_cast<size_t>(y) * static_cast<size_t>(stride);
            for (int32_t x = 0; x < width; ++x) {
                const uint8_t* p = row + x * bpp;
                const uint8_t r = p[0];
                const uint8_t g = p[1];
                const uint8_t b = p[2];
                // Rec. 709 integer approximation: (54*R + 183*G + 19*B + 128) >> 8
                const uint32_t luma = (54u * r + 183u * g + 19u * b + 128u) >> 8;
                lr[r]++;
                lg[g]++;
                lb[b]++;
                ll[luma > 255u ? 255u : luma]++;
            }
        }

        std::lock_guard<std::mutex> lock(merge_mutex);
        for (int i = 0; i < 256; ++i) {
            out_r256[i] += lr[i];
            out_g256[i] += lg[i];
            out_b256[i] += lb[i];
            out_luma256[i] += ll[i];
        }
    });

    return LUMAFIX_SUCCESS;
}

} // namespace lumafix
