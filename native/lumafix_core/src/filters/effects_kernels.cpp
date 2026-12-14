#include "effects_kernels.h"
#include "../color/skin_detect.h"
#include "../core/buffer_pool.h"
#include "../core/simd_utils.h"
#include "../core/thread_pool.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace lumafix {

bool apply_structure_native(
    uint8_t* data, int32_t width, int32_t height, int32_t stride, int32_t channels,
    float strength, const std::atomic<uint64_t>* cancel_gen, uint64_t expected_gen
) {
    if (strength <= 0.001f || width < 3 || height < 3) return true;

    const float factor = (strength / 100.0f) * 0.8f;
    const size_t row_bytes = static_cast<size_t>(width) * static_cast<size_t>(channels);
    ScopedScratchBuffer src_copy(static_cast<size_t>(height) * row_bytes);

    for (int32_t y = 0; y < height; ++y) {
        std::memcpy(src_copy.data() + static_cast<size_t>(y) * row_bytes,
                    data + static_cast<size_t>(y) * static_cast<size_t>(stride),
                    row_bytes);
    }

    const uint8_t* src_base = src_copy.data();
    return ThreadPool::instance().parallel_for_rows(
        height - 2, 32, cancel_gen, expected_gen,
        [&](int32_t y0_off, int32_t y1_off) {
            const int32_t y_start = y0_off + 1;
            const int32_t y_end = y1_off + 1;
            for (int32_t y = y_start; y < y_end; ++y) {
                const uint8_t* row_up = src_base + static_cast<size_t>(y - 1) * row_bytes;
                const uint8_t* row = src_base + static_cast<size_t>(y) * row_bytes;
                const uint8_t* row_down = src_base + static_cast<size_t>(y + 1) * row_bytes;
                uint8_t* dst_row = data + static_cast<size_t>(y) * static_cast<size_t>(stride);

                for (int32_t x = 1; x < width - 1; ++x) {
                    const uint8_t* p = row + x * channels;
                    const uint8_t* p_left = row + (x - 1) * channels;
                    const uint8_t* p_right = row + (x + 1) * channels;
                    const uint8_t* p_up = row_up + x * channels;
                    const uint8_t* p_down = row_down + x * channels;
                    uint8_t* out = dst_row + x * channels;

                    const float avg_r = (p_left[0] + p_right[0] + p_up[0] + p_down[0]) * 0.25f;
                    const float avg_g = (p_left[1] + p_right[1] + p_up[1] + p_down[1]) * 0.25f;
                    const float avg_b = (p_left[2] + p_right[2] + p_up[2] + p_down[2]) * 0.25f;

                    out[0] = clamp_u8(static_cast<int>(std::round(p[0] + (p[0] - avg_r) * factor)));
                    out[1] = clamp_u8(static_cast<int>(std::round(p[1] + (p[1] - avg_g) * factor)));
                    out[2] = clamp_u8(static_cast<int>(std::round(p[2] + (p[2] - avg_b) * factor)));
                }
            }
        }
    );
}

bool apply_native_sharpening(
    uint8_t* data, int32_t width, int32_t height, int32_t stride, int32_t channels,
    float strength, const std::atomic<uint64_t>* cancel_gen, uint64_t expected_gen
) {
    if (strength <= 0.001f || width < 3 || height < 3) return true;

    const float factor = (strength / 100.0f) * 0.75f;
    const size_t row_bytes = static_cast<size_t>(width) * static_cast<size_t>(channels);
    ScopedScratchBuffer src_copy(static_cast<size_t>(height) * row_bytes);

    for (int32_t y = 0; y < height; ++y) {
        std::memcpy(src_copy.data() + static_cast<size_t>(y) * row_bytes,
                    data + static_cast<size_t>(y) * static_cast<size_t>(stride),
                    row_bytes);
    }

    const uint8_t* src_base = src_copy.data();
    return ThreadPool::instance().parallel_for_rows(
        height - 2, 32, cancel_gen, expected_gen,
        [&](int32_t y0_off, int32_t y1_off) {
            const int32_t y_start = y0_off + 1;
            const int32_t y_end = y1_off + 1;
            for (int32_t y = y_start; y < y_end; ++y) {
                const uint8_t* prev_row = src_base + static_cast<size_t>(y - 1) * row_bytes;
                const uint8_t* curr_row = src_base + static_cast<size_t>(y) * row_bytes;
                const uint8_t* next_row = src_base + static_cast<size_t>(y + 1) * row_bytes;
                uint8_t* dst_row = data + static_cast<size_t>(y) * static_cast<size_t>(stride);

                for (int32_t x = 1; x < width - 1; ++x) {
                    const uint8_t* center = curr_row + x * channels;
                    const uint8_t* left = curr_row + (x - 1) * channels;
                    const uint8_t* right = curr_row + (x + 1) * channels;
                    const uint8_t* up = prev_row + x * channels;
                    const uint8_t* down = next_row + x * channels;
                    uint8_t* out = dst_row + x * channels;

                    const float skin_prob = compute_skin_probability(
                        static_cast<float>(center[0]) / 255.0f,
                        static_cast<float>(center[1]) / 255.0f,
                        static_cast<float>(center[2]) / 255.0f
                    );
                    const float effective_factor = factor * (1.0f - 0.45f * skin_prob);

                    for (int32_t c = 0; c < 3; ++c) {
                        const int c_val = center[c];
                        const int laplacian = (c_val * 4) - (left[c] + right[c] + up[c] + down[c]);
                        if (std::abs(laplacian) <= 2) {
                            continue;
                        }
                        const int sharpened = static_cast<int>(std::round(static_cast<float>(c_val) + static_cast<float>(laplacian) * effective_factor));
                        out[c] = clamp_u8(sharpened);
                    }
                }
            }
        }
    );
}

bool apply_fast_diffusion(
    uint8_t* data, int32_t width, int32_t height, int32_t stride, int32_t channels,
    float factor, bool highlight_only, const std::atomic<uint64_t>* cancel_gen, uint64_t expected_gen
) {
    if (factor <= 0.001f || width < 4 || height < 4) return true;

    const float blend_weight = factor * 0.5f;
    const int32_t dw = std::max(4, width / 4);
    const int32_t dh = std::max(4, height / 4);
    const size_t down_bytes = static_cast<size_t>(dw) * static_cast<size_t>(dh) * static_cast<size_t>(channels);

    ScopedScratchBuffer down_buf(down_bytes);
    ScopedScratchBuffer blurred_buf(down_bytes);
    uint8_t* down = down_buf.data();
    uint8_t* blurred = blurred_buf.data();

    for (int32_t dy = 0; dy < dh; ++dy) {
        const int32_t sy = (dy * height) / dh;
        const uint8_t* srow = data + static_cast<size_t>(sy) * static_cast<size_t>(stride);
        uint8_t* drow = down + static_cast<size_t>(dy) * static_cast<size_t>(dw * channels);
        for (int32_t dx = 0; dx < dw; ++dx) {
            const int32_t sx = (dx * width) / dw;
            const uint8_t* sp = srow + sx * channels;
            uint8_t* dp = drow + dx * channels;

            const float lum = 0.2126f * sp[0] + 0.7152f * sp[1] + 0.0722f * sp[2];
            if (highlight_only && lum < 155.0f) {
                dp[0] = 0;
                dp[1] = 0;
                dp[2] = 0;
            } else {
                dp[0] = sp[0];
                dp[1] = sp[1];
                dp[2] = sp[2];
            }
            if (channels == 4) dp[3] = sp[3];
        }
    }

    std::memcpy(blurred, down, down_bytes);
    for (int32_t y = 1; y < dh - 1; ++y) {
        for (int32_t x = 1; x < dw - 1; ++x) {
            for (int32_t c = 0; c < 3; ++c) {
                int sum = 0;
                for (int ky = -1; ky <= 1; ++ky) {
                    for (int kx = -1; kx <= 1; ++kx) {
                        sum += down[static_cast<size_t>(((y + ky) * dw + (x + kx)) * channels + c)];
                    }
                }
                blurred[static_cast<size_t>((y * dw + x) * channels + c)] = static_cast<uint8_t>(sum / 9);
            }
        }
    }

    return ThreadPool::instance().parallel_for_rows(
        height, 32, cancel_gen, expected_gen,
        [&](int32_t y0, int32_t y1) {
            for (int32_t y = y0; y < y1; ++y) {
                const int32_t dy = (y * dh) / height;
                uint8_t* row = data + static_cast<size_t>(y) * static_cast<size_t>(stride);
                const uint8_t* brow = blurred + static_cast<size_t>(dy) * static_cast<size_t>(dw * channels);
                for (int32_t x = 0; x < width; ++x) {
                    const int32_t dx = (x * dw) / width;
                    uint8_t* p = row + x * channels;
                    const uint8_t* bp = brow + dx * channels;

                    p[0] = clamp_u8(static_cast<int>(p[0] + bp[0] * blend_weight));
                    p[1] = clamp_u8(static_cast<int>(p[1] + bp[1] * blend_weight));
                    p[2] = clamp_u8(static_cast<int>(p[2] + bp[2] * blend_weight));
                }
            }
        }
    );
}

bool apply_chromatic_aberration_native(
    uint8_t* data, int32_t width, int32_t height, int32_t stride, int32_t channels,
    float strength, const std::atomic<uint64_t>* cancel_gen, uint64_t expected_gen
) {
    if (strength <= 0.001f || width < 8) return true;
    const int offset = std::max(1, static_cast<int>(std::round((strength / 100.0f) * 12.0f)));
    const size_t row_bytes = static_cast<size_t>(width) * static_cast<size_t>(channels);

    return ThreadPool::instance().parallel_for_rows(
        height, 32, cancel_gen, expected_gen,
        [&](int32_t y0, int32_t y1) {
            std::vector<uint8_t> temp_row(row_bytes);
            for (int32_t y = y0; y < y1; ++y) {
                uint8_t* row = data + static_cast<size_t>(y) * static_cast<size_t>(stride);
                std::memcpy(temp_row.data(), row, row_bytes);

                for (int32_t x = 0; x < width; ++x) {
                    const int rx = std::max(0, x - offset);
                    const int bx = std::min(width - 1, x + offset);
                    row[x * channels + 0] = temp_row[static_cast<size_t>(rx * channels + 0)];
                    row[x * channels + 2] = temp_row[static_cast<size_t>(bx * channels + 2)];
                }
            }
        }
    );
}

bool apply_lens_blur_native(
    uint8_t* data, int32_t width, int32_t height, int32_t stride, int32_t channels,
    float strength, const std::atomic<uint64_t>* cancel_gen, uint64_t expected_gen
) {
    if (strength <= 0.001f || width < 4 || height < 4) return true;
    const int32_t radius = std::max<int32_t>(1, static_cast<int32_t>(std::round((strength / 100.0f) * 8.0f)));
    const size_t row_bytes = static_cast<size_t>(width) * static_cast<size_t>(channels);

    ScopedScratchBuffer temp_buf(static_cast<size_t>(height) * row_bytes);
    uint8_t* temp = temp_buf.data();

    // Pass 1: O(N) sliding-window horizontal blur in parallel row strips
    const bool ok_h = ThreadPool::instance().parallel_for_rows(
        height, 32, cancel_gen, expected_gen,
        [&](int32_t y0, int32_t y1) {
            for (int32_t y = y0; y < y1; ++y) {
                const uint8_t* src_row = data + static_cast<size_t>(y) * static_cast<size_t>(stride);
                uint8_t* dst_row = temp + static_cast<size_t>(y) * row_bytes;
                simd::box_blur_row_sliding(src_row, dst_row, width, channels, radius);
            }
        }
    );
    if (!ok_h) return false;

    // Pass 2: O(N) row-major cache-friendly vertical blur parallelized across column strips
    const int32_t num_col_strips = std::min<int32_t>(width, ThreadPool::instance().thread_count() * 2);
    const int32_t strip_w = (width + num_col_strips - 1) / num_col_strips;

    return ThreadPool::instance().parallel_for_rows(
        num_col_strips, 1, cancel_gen, expected_gen,
        [&](int32_t s0, int32_t s1) {
            for (int32_t s = s0; s < s1; ++s) {
                const int32_t x_start = s * strip_w;
                const int32_t x_end = std::min(width, x_start + strip_w);
                const int32_t local_w = x_end - x_start;
                if (local_w <= 0) continue;

                std::vector<int32_t> sum_r(static_cast<size_t>(local_w), 0);
                std::vector<int32_t> sum_g(static_cast<size_t>(local_w), 0);
                std::vector<int32_t> sum_b(static_cast<size_t>(local_w), 0);

                // Initialize running column sums for y = 0: [0 .. min(height-1, radius)]
                const int32_t init_end = std::min(height - 1, radius);
                for (int32_t ky = 0; ky <= init_end; ++ky) {
                    const uint8_t* trow = temp + static_cast<size_t>(ky) * row_bytes + static_cast<size_t>(x_start * channels);
                    for (int32_t lx = 0; lx < local_w; ++lx) {
                        const uint8_t* p = trow + lx * channels;
                        sum_r[static_cast<size_t>(lx)] += p[0];
                        sum_g[static_cast<size_t>(lx)] += p[1];
                        sum_b[static_cast<size_t>(lx)] += p[2];
                    }
                }

                for (int32_t y = 0; y < height; ++y) {
                    const int32_t start_y = std::max<int32_t>(0, y - radius);
                    const int32_t end_y = std::min<int32_t>(height - 1, y + radius);
                    const int32_t count = end_y - start_y + 1;

                    uint8_t* drow = data + static_cast<size_t>(y) * static_cast<size_t>(stride) + static_cast<size_t>(x_start * channels);
                    for (int32_t lx = 0; lx < local_w; ++lx) {
                        uint8_t* out_p = drow + lx * channels;
                        out_p[0] = static_cast<uint8_t>(sum_r[static_cast<size_t>(lx)] / count);
                        out_p[1] = static_cast<uint8_t>(sum_g[static_cast<size_t>(lx)] / count);
                        out_p[2] = static_cast<uint8_t>(sum_b[static_cast<size_t>(lx)] / count);
                    }

                    const int32_t leaving_y = y - radius;
                    if (leaving_y >= 0) {
                        const uint8_t* lrow = temp + static_cast<size_t>(leaving_y) * row_bytes + static_cast<size_t>(x_start * channels);
                        for (int32_t lx = 0; lx < local_w; ++lx) {
                            const uint8_t* p = lrow + lx * channels;
                            sum_r[static_cast<size_t>(lx)] -= p[0];
                            sum_g[static_cast<size_t>(lx)] -= p[1];
                            sum_b[static_cast<size_t>(lx)] -= p[2];
                        }
                    }

                    const int32_t entering_y = y + 1 + radius;
                    if (entering_y < height) {
                        const uint8_t* erow = temp + static_cast<size_t>(entering_y) * row_bytes + static_cast<size_t>(x_start * channels);
                        for (int32_t lx = 0; lx < local_w; ++lx) {
                            const uint8_t* p = erow + lx * channels;
                            sum_r[static_cast<size_t>(lx)] += p[0];
                            sum_g[static_cast<size_t>(lx)] += p[1];
                            sum_b[static_cast<size_t>(lx)] += p[2];
                        }
                    }
                }
            }
        }
    );
}

} // namespace lumafix
