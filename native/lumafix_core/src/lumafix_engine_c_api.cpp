#include "lumafix_engine.h"
#include "lumafix_vision.h"
#include "color/skin_detect.h"
#include "core/thread_pool.h"
#include "pipeline/pipeline_executor.h"

#include <cmath>
#include <cstring>
#include <vector>

uint32_t lumafix_get_version(void) {
    return (LUMAFIX_VERSION_MAJOR << 16) | (LUMAFIX_VERSION_MINOR << 8) | LUMAFIX_VERSION_PATCH;
}

const char* lumafix_status_to_string(LumaFixStatus status) {
    switch (status) {
        case LUMAFIX_SUCCESS:
            return "Success";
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
