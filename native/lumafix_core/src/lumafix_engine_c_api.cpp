#include "lumafix_engine.h"
#include "lumafix_vision.h"
#include "analysis/histogram.h"
#include "color/skin_detect.h"
#include "core/thread_pool.h"
#include "geometry/geometry_ops.h"
#include "masks/mask_ops.h"
#include "pipeline/pipeline_executor.h"
#include "portrait/portrait_ops.h"

#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>
#include <vector>

uint32_t lumafix_get_version(void) {
    return (LUMAFIX_VERSION_MAJOR << 16) | (LUMAFIX_VERSION_MINOR << 8) | LUMAFIX_VERSION_PATCH;
}

const char* lumafix_status_to_string(LumaFixStatus status) {
    switch (status) {
        case LUMAFIX_SUCCESS:
            return "Success";
        case LUMAFIX_STATUS_CANCELLED:
            return "Operation cancelled";
        case LUMAFIX_ERROR_NULL_POINTER:
            return "Null pointer argument";
        case LUMAFIX_ERROR_INVALID_DIMENSIONS:
            return "Invalid image dimensions";
        case LUMAFIX_ERROR_INVALID_STRIDE:
            return "Invalid row stride (must be >= width * channels)";
        case LUMAFIX_ERROR_UNSUPPORTED_FORMAT:
            return "Unsupported pixel format (only RGBA8888 and RGB888 supported)";
        case LUMAFIX_ERROR_INVALID_PARAMETER:
            return "Invalid adjustment parameter (must not be NaN or infinite)";
        case LUMAFIX_ERROR_BUFFER_TOO_SMALL:
            return "Buffer capacity is smaller than required by dimensions and stride";
        default:
            return "Unknown error";
    }
}

LumaFixStatus lumafix_process_pipeline_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixPipelineParameters* params,
    const LumaFixToneCurves* curves
) {
    return lumafix::execute_pipeline_rgba8(src, dst, params, curves);
}

LumaFixStatus lumafix_process_advanced_tone_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixAdvancedToneParameters* params,
    const LumaFixToneCurves* curves
) {
    if (params == nullptr) {
        return LUMAFIX_ERROR_NULL_POINTER;
    }

    LumaFixPipelineParameters pipeline_params;
    std::memset(&pipeline_params, 0, sizeof(LumaFixPipelineParameters));
    pipeline_params.tone = *params;
    pipeline_params.vignette.radius = 50.0f;
    pipeline_params.vignette.feather = 50.0f;
    pipeline_params.vignette.center_x = 0.5f;
    pipeline_params.vignette.center_y = 0.5f;

    return lumafix_process_pipeline_rgba8(src, dst, &pipeline_params, curves);
}

LumaFixStatus lumafix_process_curves_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixToneParameters* tone_params,
    const LumaFixToneCurves* curves
) {
    if (tone_params == nullptr) {
        return LUMAFIX_ERROR_NULL_POINTER;
    }

    LumaFixAdvancedToneParameters adv_params;
    std::memset(&adv_params, 0, sizeof(LumaFixAdvancedToneParameters));
    adv_params.exposure = tone_params->exposure;
    adv_params.contrast = tone_params->contrast;
    adv_params.saturation = tone_params->saturation;

    return lumafix_process_advanced_tone_rgba8(src, dst, &adv_params, curves);
}

LumaFixStatus lumafix_process_tone_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixToneParameters* params
) {
    return lumafix_process_curves_rgba8(src, dst, params, nullptr);
}

LumaFixStatus lumafix_process_vibrance_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    float vibrance
) {
    LumaFixPipelineParameters p;
    std::memset(&p, 0, sizeof(LumaFixPipelineParameters));
    p.vibrance = vibrance;
    p.vignette.radius = 50.0f;
    p.vignette.feather = 50.0f;
    p.vignette.center_x = 0.5f;
    p.vignette.center_y = 0.5f;
    return lumafix_process_pipeline_rgba8(src, dst, &p, nullptr);
}

LumaFixStatus lumafix_process_clarity_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    float clarity
) {
    LumaFixPipelineParameters p;
    std::memset(&p, 0, sizeof(LumaFixPipelineParameters));
    p.clarity = clarity;
    p.vignette.radius = 50.0f;
    p.vignette.feather = 50.0f;
    p.vignette.center_x = 0.5f;
    p.vignette.center_y = 0.5f;
    return lumafix_process_pipeline_rgba8(src, dst, &p, nullptr);
}

LumaFixStatus lumafix_process_monochrome_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    float saturation,
    int32_t bw_mode
) {
    LumaFixPipelineParameters p;
    std::memset(&p, 0, sizeof(LumaFixPipelineParameters));
    p.tone.saturation = saturation;
    p.effects.bw_mode = bw_mode;
    p.vignette.radius = 50.0f;
    p.vignette.feather = 50.0f;
    p.vignette.center_x = 0.5f;
    p.vignette.center_y = 0.5f;
    return lumafix_process_pipeline_rgba8(src, dst, &p, nullptr);
}

LumaFixStatus lumafix_process_vignette_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixVignetteParameters* params
) {
    if (params == nullptr) {
        return LUMAFIX_ERROR_NULL_POINTER;
    }
    LumaFixPipelineParameters p;
    std::memset(&p, 0, sizeof(LumaFixPipelineParameters));
    p.vignette = *params;
    return lumafix_process_pipeline_rgba8(src, dst, &p, nullptr);
}

LumaFixStatus lumafix_process_hsl_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixHslParameters* params
) {
    if (params == nullptr) {
        return LUMAFIX_ERROR_NULL_POINTER;
    }
    LumaFixPipelineParameters p;
    std::memset(&p, 0, sizeof(LumaFixPipelineParameters));
    p.hsl = *params;
    p.vignette.radius = 50.0f;
    p.vignette.feather = 50.0f;
    p.vignette.center_x = 0.5f;
    p.vignette.center_y = 0.5f;
    return lumafix_process_pipeline_rgba8(src, dst, &p, nullptr);
}

LumaFixStatus lumafix_segment_person_rgba8(
    const LumaFixImageBuffer* src,
    uint8_t* out_mask,
    int32_t out_width,
    int32_t out_height
) {
    if (!src || !src->data || !out_mask) {
        return LUMAFIX_ERROR_NULL_POINTER;
    }
    if (src->width <= 0 || src->height <= 0 || out_width <= 0 || out_height <= 0) {
        return LUMAFIX_ERROR_INVALID_DIMENSIONS;
    }

#ifdef __APPLE__
    int vision_status = lumafix_apple_vision_segment_person(
        src->data,
        src->width,
        src->height,
        src->stride_bytes > 0 ? src->stride_bytes : src->width * 4,
        out_mask,
        out_width,
        out_height
    );
    if (vision_status == 0) {
        return LUMAFIX_SUCCESS;
    }
#endif

    // Portable on-device fallback portrait segmentation algorithm (multithreaded)
    const int32_t in_w = src->width;
    const int32_t in_h = src->height;
    const int32_t stride = src->stride_bytes > 0 ? src->stride_bytes : in_w * 4;

    std::vector<float> skin_map(static_cast<size_t>(out_width) * static_cast<size_t>(out_height), 0.0f);
    float sum_x = 0.0f;
    float sum_y = 0.0f;
    float total_skin = 0.0f;

    for (int32_t y = 0; y < out_height; ++y) {
        const int32_t src_y = (y * in_h) / out_height;
        const uint8_t* row = src->data + static_cast<size_t>(src_y) * static_cast<size_t>(stride);
        for (int32_t x = 0; x < out_width; ++x) {
            const int32_t src_x = (x * in_w) / out_width;
            const uint8_t* p = row + src_x * 4;
            const float prob = lumafix::compute_skin_probability(p[0] / 255.0f, p[1] / 255.0f, p[2] / 255.0f);
            skin_map[static_cast<size_t>(y * out_width + x)] = prob;
            if (prob > 0.2f) {
                sum_x += x * prob;
                sum_y += y * prob;
                total_skin += prob;
            }
        }
    }

    const float cx = (total_skin > 10.0f) ? (sum_x / total_skin) : (out_width * 0.5f);
    const float cy = (total_skin > 10.0f) ? (sum_y / total_skin) : (out_height * 0.4f);
    const float sigma_x = out_width * 0.32f;
    const float sigma_y = out_height * 0.38f;

    lumafix::ThreadPool::instance().parallel_for_rows(out_height, 32, [&](int32_t y0, int32_t y1) {
        for (int32_t y = y0; y < y1; ++y) {
            float dy = (y - cy) / sigma_y;
            if (dy > 0.0f) dy *= 0.65f;
            for (int32_t x = 0; x < out_width; ++x) {
                const float dx = (x - cx) / sigma_x;
                const float spatial_prior = std::exp(-0.5f * (dx * dx + dy * dy));
                const float skin_prob = skin_map[static_cast<size_t>(y * out_width + x)];
                const float subject_score = spatial_prior * 0.55f + skin_prob * 0.70f;
                if (subject_score > 0.35f) {
                    float alpha = (subject_score - 0.35f) / 0.40f;
                    if (alpha > 1.0f) alpha = 1.0f;
                    out_mask[y * out_width + x] = static_cast<uint8_t>(alpha * 255.0f);
                } else {
                    out_mask[y * out_width + x] = 0;
                }
            }
        }
    });

    return LUMAFIX_SUCCESS;
}

struct LumaFixSession {
    std::mutex render_mutex;
    std::atomic<uint64_t> cancel_generation{0};
    std::vector<uint8_t> src_storage;
    std::vector<uint8_t> dst_storage;
    int32_t width = 0;
    int32_t height = 0;
    int32_t stride_bytes = 0;
    int32_t format = LUMAFIX_PIXEL_FORMAT_RGBA8888;
};

static LumaFixStatus validate_and_copy_session_source(LumaFixSession* session, const LumaFixImageBuffer* src) {
    if (src == nullptr || src->data == nullptr) {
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
    const int64_t min_stride = static_cast<int64_t>(src->width) * static_cast<int64_t>(bpp);
    if (min_stride > INT32_MAX || static_cast<int64_t>(src->stride_bytes) < min_stride) {
        return LUMAFIX_ERROR_INVALID_STRIDE;
    }

    const int32_t tight_stride = static_cast<int32_t>(min_stride);
    const size_t total_bytes = static_cast<size_t>(tight_stride) * static_cast<size_t>(src->height);
    session->src_storage.resize(total_bytes);
    session->dst_storage.resize(total_bytes);

    for (int32_t y = 0; y < src->height; ++y) {
        std::memcpy(
            session->src_storage.data() + static_cast<size_t>(y) * static_cast<size_t>(tight_stride),
            src->data + static_cast<size_t>(y) * static_cast<size_t>(src->stride_bytes),
            static_cast<size_t>(tight_stride)
        );
    }

    session->width = src->width;
    session->height = src->height;
    session->stride_bytes = tight_stride;
    session->format = src->format;
    return LUMAFIX_SUCCESS;
}

LumaFixStatus lumafix_session_create(
    const LumaFixImageBuffer* src,
    LumaFixSession** out_session
) {
    try {
        if (src == nullptr || out_session == nullptr) {
            return LUMAFIX_ERROR_NULL_POINTER;
        }
        *out_session = nullptr;
        auto* session = new LumaFixSession();
        const LumaFixStatus st = validate_and_copy_session_source(session, src);
        if (st != LUMAFIX_SUCCESS) {
            delete session;
            return st;
        }
        *out_session = session;
        return LUMAFIX_SUCCESS;
    } catch (...) {
        return LUMAFIX_ERROR_UNKNOWN;
    }
}

LumaFixStatus lumafix_session_update_source(
    LumaFixSession* session,
    const LumaFixImageBuffer* src
) {
    try {
        if (session == nullptr || src == nullptr) {
            return LUMAFIX_ERROR_NULL_POINTER;
        }
        std::lock_guard<std::mutex> lock(session->render_mutex);
        return validate_and_copy_session_source(session, src);
    } catch (...) {
        return LUMAFIX_ERROR_UNKNOWN;
    }
}

LumaFixStatus lumafix_session_render(
    LumaFixSession* session,
    const LumaFixPipelineParameters* params,
    const LumaFixToneCurves* curves,
    uint64_t generation,
    LumaFixImageBuffer* out_view
) {
    try {
        if (session == nullptr || params == nullptr || out_view == nullptr) {
            return LUMAFIX_ERROR_NULL_POINTER;
        }
        if (session->cancel_generation.load(std::memory_order_acquire) > generation) {
            return LUMAFIX_STATUS_CANCELLED;
        }

        std::lock_guard<std::mutex> lock(session->render_mutex);
        if (session->cancel_generation.load(std::memory_order_acquire) > generation) {
            return LUMAFIX_STATUS_CANCELLED;
        }

        LumaFixImageBuffer src_buf;
        src_buf.data = session->src_storage.data();
        src_buf.width = session->width;
        src_buf.height = session->height;
        src_buf.stride_bytes = session->stride_bytes;
        src_buf.format = session->format;

        LumaFixImageBuffer dst_buf;
        dst_buf.data = session->dst_storage.data();
        dst_buf.width = session->width;
        dst_buf.height = session->height;
        dst_buf.stride_bytes = session->stride_bytes;
        dst_buf.format = session->format;

        const LumaFixStatus st = lumafix::execute_pipeline_rgba8(
            &src_buf,
            &dst_buf,
            params,
            curves,
            &session->cancel_generation,
            generation
        );
        if (st == LUMAFIX_SUCCESS) {
            *out_view = dst_buf;
        }
        return st;
    } catch (...) {
        return LUMAFIX_ERROR_UNKNOWN;
    }
}

LumaFixStatus lumafix_session_cancel(
    LumaFixSession* session,
    uint64_t new_generation
) {
    if (session == nullptr) {
        return LUMAFIX_ERROR_NULL_POINTER;
    }
    uint64_t cur = session->cancel_generation.load(std::memory_order_relaxed);
    while (cur < new_generation &&
           !session->cancel_generation.compare_exchange_weak(
               cur, new_generation, std::memory_order_release, std::memory_order_relaxed)) {
    }
    return LUMAFIX_SUCCESS;
}

void lumafix_session_destroy(LumaFixSession* session) {
    if (session == nullptr) {
        return;
    }
    // Signal any in-flight render to abort ASAP before waiting on render_mutex
    session->cancel_generation.store(UINT64_MAX, std::memory_order_release);
    {
        std::lock_guard<std::mutex> lock(session->render_mutex);
    }
    delete session;
}

LumaFixStatus lumafix_compute_geometry_dimensions(
    int32_t src_width,
    int32_t src_height,
    const LumaFixGeometryParameters* params,
    int32_t* out_width,
    int32_t* out_height
) {
    try {
        return lumafix::compute_geometry_dimensions(src_width, src_height, params, out_width, out_height);
    } catch (...) {
        return LUMAFIX_ERROR_UNKNOWN;
    }
}

LumaFixStatus lumafix_transform_geometry_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixGeometryParameters* params
) {
    try {
        return lumafix::transform_geometry_rgba8(src, dst, params);
    } catch (...) {
        return LUMAFIX_ERROR_UNKNOWN;
    }
}

LumaFixStatus lumafix_resize_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst
) {
    try {
        return lumafix::resize_rgba8(src, dst);
    } catch (...) {
        return LUMAFIX_ERROR_UNKNOWN;
    }
}

LumaFixStatus lumafix_process_portrait_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixPortraitParameters* params
) {
    try {
        return lumafix::process_portrait_rgba8(src, dst, params);
    } catch (...) {
        return LUMAFIX_ERROR_UNKNOWN;
    }
}

LumaFixStatus lumafix_paint_brush_stroke_u8(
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
) {
    try {
        return lumafix::paint_brush_stroke_u8(
            buffer, width, height, x0, y0, x1, y1, radius, hardness, opacity, is_erase
        );
    } catch (...) {
        return LUMAFIX_ERROR_UNKNOWN;
    }
}

LumaFixStatus lumafix_apply_masks_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixMaskDescriptor* masks,
    int32_t mask_count,
    int32_t show_overlay
) {
    try {
        return lumafix::apply_masks_rgba8(src, dst, masks, mask_count, show_overlay);
    } catch (...) {
        return LUMAFIX_ERROR_UNKNOWN;
    }
}

LumaFixStatus lumafix_compute_histogram_rgba8(
    const LumaFixImageBuffer* src,
    uint32_t* out_r256,
    uint32_t* out_g256,
    uint32_t* out_b256,
    uint32_t* out_luma256
) {
    try {
        return lumafix::compute_histogram_rgba8(src, out_r256, out_g256, out_b256, out_luma256);
    } catch (...) {
        return LUMAFIX_ERROR_UNKNOWN;
    }
}
