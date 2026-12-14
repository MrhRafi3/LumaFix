#ifndef LUMAFIX_ENGINE_H
#define LUMAFIX_ENGINE_H

#include <stdint.h>
#include <stddef.h>
#include "lumafix_export.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LUMAFIX_VERSION_MAJOR 1
#define LUMAFIX_VERSION_MINOR 2
#define LUMAFIX_VERSION_PATCH 0

/**
 * Standard status codes returned by all LumaFix C ABI functions.
 */
typedef enum LumaFixStatus {
    LUMAFIX_SUCCESS                     =  0,
    LUMAFIX_STATUS_CANCELLED            =  1,
    LUMAFIX_ERROR_NULL_POINTER          = -1,
    LUMAFIX_ERROR_INVALID_DIMENSIONS    = -2,
    LUMAFIX_ERROR_INVALID_STRIDE        = -3,
    LUMAFIX_ERROR_UNSUPPORTED_FORMAT    = -4,
    LUMAFIX_ERROR_INVALID_PARAMETER     = -5,
    LUMAFIX_ERROR_BUFFER_TOO_SMALL      = -6,
    LUMAFIX_ERROR_UNKNOWN               = -99,
} LumaFixStatus;

/**
 * Pixel formats supported by LumaFix buffers.
 * In Phase 1, LUMAFIX_PIXEL_FORMAT_RGBA8888 is the primary tested format.
 */
typedef enum LumaFixPixelFormat {
    LUMAFIX_PIXEL_FORMAT_RGBA8888       = 0,
    LUMAFIX_PIXEL_FORMAT_BGRA8888       = 1,
    LUMAFIX_PIXEL_FORMAT_RGB888         = 2,
} LumaFixPixelFormat;

/**
 * Image buffer descriptor with explicit stride for strided or padded memory layouts.
 *
 * Buffer ownership: Caller owns both `data` and the `LumaFixImageBuffer` struct.
 * C++ functions read from `src->data` and write to `dst->data` without freeing or reallocating.
 */
typedef struct LumaFixImageBuffer {
    uint8_t* data;
    int32_t width;
    int32_t height;
    int32_t stride_bytes;      /* Stride in bytes per row (e.g. width * 4) */
    int32_t format;            /* LumaFixPixelFormat */
} LumaFixImageBuffer;

/**
 * Tone adjustment parameters matching LumaFix EditState.tune semantics.
 *
 * All values are expressed on the range [-100.0f, 100.0f], where 0.0f is neutral/identity.
 */
typedef struct LumaFixToneParameters {
    float exposure;   /* -100.0f .. 100.0f (EV tone scaling factor) */
    float contrast;   /* -100.0f .. 100.0f (Midtone 128 expansion/compression) */
    float saturation; /* -100.0f .. 100.0f (Rec. 709 luminance saturation) */
} LumaFixToneParameters;

/**
 * Single control point on a 2D spline curve in normalized coordinates [0.0f .. 1.0f].
 */
typedef struct LumaFixCurvePoint {
    float x; /* Normalized input coordinate [0.0f .. 1.0f] */
    float y; /* Normalized output coordinate [0.0f .. 1.0f] */
} LumaFixCurvePoint;

/**
 * Control point channel containing an array of points and point count.
 */
typedef struct LumaFixCurveChannel {
    const LumaFixCurvePoint* points;
    int32_t point_count;
} LumaFixCurveChannel;

/**
 * Quad-channel tone curve descriptor matching LumaFix ToneCurves model.
 */
typedef struct LumaFixToneCurves {
    LumaFixCurveChannel rgb;
    LumaFixCurveChannel red;
    LumaFixCurveChannel green;
    LumaFixCurveChannel blue;
} LumaFixToneCurves;

/**
 * Advanced tone parameters matching LumaFix EditState.tune semantics.
 */
typedef struct LumaFixAdvancedToneParameters {
    float exposure;   /* -100.0f .. 100.0f (EV tone scaling factor) */
    float contrast;   /* -100.0f .. 100.0f (Midtone 128 expansion/compression) */
    float saturation; /* -100.0f .. 100.0f (Rec. 709 luminance saturation) */
    float brightness; /* -100.0f .. 100.0f (Linear luminance shift) */
    float warmth;     /* -100.0f .. 100.0f (Color temperature: +Red/-Blue) */
    float tint;       /* -100.0f .. 100.0f (Color tint: +Magenta/-Green) */
    float highlights; /* -100.0f .. 100.0f (Highlights recovery/boost for > 100) */
    float shadows;    /* -100.0f .. 100.0f (Shadows recovery/boost for < 155) */
    float whites;     /* -100.0f .. 100.0f (White point scaling for > 180) */
    float blacks;     /* -100.0f .. 100.0f (Black point scaling for < 75) */
    float ambiance;   /* -100.0f .. 100.0f (Midtone contrast and depth) */
} LumaFixAdvancedToneParameters;

/**
 * Vignette adjustment parameters matching LumaFix EditState.vignette semantics.
 */
typedef struct LumaFixVignetteParameters {
    float amount;   /* -100.0f .. 100.0f (0 = neutral/identity; negative = dark edge, positive = bright) */
    float radius;   /* 0.0f .. 100.0f (default 50.0f) */
    float feather;  /* 0.0f .. 100.0f (default 50.0f) */
    float center_x; /* 0.0f .. 1.0f (normalized center X, default 0.5f) */
    float center_y; /* 0.0f .. 1.0f (normalized center Y, default 0.5f) */
} LumaFixVignetteParameters;

/**
 * Single color band HSL adjustments matching LumaFix HslAdjustments semantics.
 */
typedef struct LumaFixHslBand {
    float hue;        /* -100.0f .. 100.0f (angular hue shift) */
    float saturation; /* -100.0f .. 100.0f (saturation multiplier) */
    float luminance;  /* -100.0f .. 100.0f (luminance offset) */
} LumaFixHslBand;

/**
 * 8-channel HSL Color Mixer matching LumaFix HslAdjustments model.
 */
typedef struct LumaFixHslParameters {
    LumaFixHslBand red;
    LumaFixHslBand orange;
    LumaFixHslBand yellow;
    LumaFixHslBand green;
    LumaFixHslBand aqua;
    LumaFixHslBand blue;
    LumaFixHslBand purple;
    LumaFixHslBand magenta;
} LumaFixHslParameters;

/**
 * Photographic style effects parameters matching LumaFix EditState.effects semantics.
 */
typedef struct LumaFixEffectsParameters {
    int32_t bw_mode;             /* 0 = standard color, 1 = B&W monochrome conversion */
    float grain;                 /* 0.0f .. 100.0f (photographic film grain synthesis) */
    float vintage;               /* 0.0f .. 100.0f (vintage film tone and lifted blacks) */
    float drama;                 /* 0.0f .. 100.0f (moody chiaroscuro contrast) */
    float bloom;                 /* 0.0f .. 100.0f (highlight bloom glow) */
    float glow;                  /* 0.0f .. 100.0f (soft diffusion mist glow) */
    float chromatic_aberration;  /* 0.0f .. 100.0f (color fringing offset) */
    float lens_blur;             /* 0.0f .. 100.0f (optical bokeh / defocus blur) */
} LumaFixEffectsParameters;

/**
 * Unified image pipeline parameters executing multiple compatible operations in one pass.
 *
 * Sequence:
 *   Tone & Curves -> Vibrance -> Clarity -> HSL Mixer -> Saturation & B/W -> Vintage -> Drama -> Grain -> Bloom/Glow -> Vignette -> Structure -> Lens Blur
 */
typedef struct LumaFixPipelineParameters {
    LumaFixAdvancedToneParameters tone;
    float vibrance;                     /* -100.0f .. 100.0f (skin-tone preserving saturation) */
    float clarity;                      /* -100.0f .. 100.0f (local midtone contrast) */
    LumaFixHslParameters hsl;
    LumaFixEffectsParameters effects;
    LumaFixVignetteParameters vignette;
    float structure;                    /* 0.0f .. 100.0f (local micro-contrast detail) */
    float sharpening;                   /* 0.0f .. 100.0f (edge-preserving high-frequency sharpening) */
} LumaFixPipelineParameters;

/**
 * Returns the version encoded as:
 * (major << 16) | (minor << 8) | patch
 */
LUMAFIX_API uint32_t lumafix_get_version(void);

/**
 * Returns a human-readable description for an LumaFixStatus code.
 */
LUMAFIX_API const char* lumafix_status_to_string(LumaFixStatus status);

/**
 * Processes an RGBA8 image buffer with Exposure, Contrast, and Saturation adjustments.
 *
 * Semantics:
 * - 1. Tone mapping: Exposure and Contrast are combined into a 256-entry 1D LUT matching
 *      Dart's LutGenerator formulation.
 * - 2. Saturation: Applied to tone-mapped pixels using Rec. 709 luminance weights:
 *      lum = 0.2126 * R + 0.7152 * G + 0.0722 * B
 *      Ch' = clamp_u8(round(lum + (Ch - lum) * satFactor))
 * - 3. Alpha channel: Completely preserved (src alpha copied to dst alpha).
 * - 4. In-place support: If `src->data == dst->data`, processing is performed in-place
 *      with zero intermediate buffer allocations.
 *
 * @param src Pointer to input image buffer (caller-owned).
 * @param dst Pointer to output image buffer (caller-owned, may point to src).
 * @param params Pointer to tone adjustment parameters.
 * @return LUMAFIX_SUCCESS on success, or a negative LumaFixStatus error code.
 */
LUMAFIX_API LumaFixStatus lumafix_process_tone_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixToneParameters* params
);

/**
 * Processes an RGBA8 image buffer with Tone Curves, Exposure, Contrast, and Saturation.
 *
 * @param src Pointer to input image buffer (caller-owned).
 * @param dst Pointer to output image buffer (caller-owned, may point to src).
 * @param tone_params Pointer to exposure, contrast, saturation parameters.
 * @param curves Pointer to tone curves descriptor (may be NULL for identity curves).
 * @return LUMAFIX_SUCCESS on success, or a negative LumaFixStatus error code.
 */
LUMAFIX_API LumaFixStatus lumafix_process_curves_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixToneParameters* tone_params,
    const LumaFixToneCurves* curves
);

/**
 * Processes an RGBA8 image buffer with complete advanced tone parameters and tone curves.
 *
 * @param src Pointer to input image buffer (caller-owned).
 * @param dst Pointer to output image buffer (caller-owned, may point to src).
 * @param params Pointer to advanced tone parameters (exposure, contrast, saturation,
 *               brightness, warmth, tint, highlights, shadows, whites, blacks, ambiance).
 * @param curves Pointer to tone curves descriptor (may be NULL for identity curves).
 * @return LUMAFIX_SUCCESS on success, or a negative LumaFixStatus error code.
 */
LUMAFIX_API LumaFixStatus lumafix_process_advanced_tone_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixAdvancedToneParameters* params,
    const LumaFixToneCurves* curves
);

/**
 * Processes an image buffer with skin-tone preserving Vibrance.
 *
 * @param src Pointer to input image buffer (caller-owned).
 * @param dst Pointer to output image buffer (caller-owned, may point to src).
 * @param vibrance Amount in range [-100.0f .. 100.0f].
 * @return LUMAFIX_SUCCESS on success, or a negative LumaFixStatus error code.
 */
LUMAFIX_API LumaFixStatus lumafix_process_vibrance_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    float vibrance
);

/**
 * Processes an image buffer with local midtone Clarity.
 *
 * @param src Pointer to input image buffer (caller-owned).
 * @param dst Pointer to output image buffer (caller-owned, may point to src).
 * @param clarity Amount in range [-100.0f .. 100.0f].
 * @return LUMAFIX_SUCCESS on success, or a negative LumaFixStatus error code.
 */
LUMAFIX_API LumaFixStatus lumafix_process_clarity_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    float clarity
);

/**
 * Processes an image buffer with Saturation and Monochrome B&W conversion.
 *
 * @param src Pointer to input image buffer (caller-owned).
 * @param dst Pointer to output image buffer (caller-owned, may point to src).
 * @param saturation Amount in range [-100.0f .. 100.0f].
 * @param bw_mode 1 for monochrome conversion, 0 for standard saturation.
 * @return LUMAFIX_SUCCESS on success, or a negative LumaFixStatus error code.
 */
LUMAFIX_API LumaFixStatus lumafix_process_monochrome_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    float saturation,
    int32_t bw_mode
);

/**
 * Processes an image buffer with radial Vignette falloff.
 *
 * @param src Pointer to input image buffer (caller-owned).
 * @param dst Pointer to output image buffer (caller-owned, may point to src).
 * @param params Pointer to vignette parameters.
 * @return LUMAFIX_SUCCESS on success, or a negative LumaFixStatus error code.
 */
LUMAFIX_API LumaFixStatus lumafix_process_vignette_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixVignetteParameters* params
);

/**
 * Processes an image buffer with the 8-channel HSL Color Mixer.
 *
 * @param src Pointer to input image buffer (caller-owned).
 * @param dst Pointer to output image buffer (caller-owned, may point to src).
 * @param params Pointer to HSL parameters.
 * @return LUMAFIX_SUCCESS on success, or a negative LumaFixStatus error code.
 */
LUMAFIX_API LumaFixStatus lumafix_process_hsl_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixHslParameters* params
);

/**
 * Unified image processing pipeline: executes multiple compatible adjustments in a single native call.
 *
 * Fuses Tone & Curves, Vibrance, Clarity, Saturation/B&W, Vintage, Drama, Grain, and Vignette
 * in a cache-friendly pixel pass with zero intermediate heap allocations, followed by Structure
 * when active. Preserves alpha channel and supports in-place processing (`src->data == dst->data`).
 *
 * @param src Pointer to input image buffer (caller-owned).
 * @param dst Pointer to output image buffer (caller-owned, may point to src).
 * @param params Pointer to unified pipeline parameters.
 * @param curves Pointer to quad-channel tone curves (may be NULL for identity).
 * @return LUMAFIX_SUCCESS on success, or a negative LumaFixStatus error code.
 */
LUMAFIX_API LumaFixStatus lumafix_process_pipeline_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixPipelineParameters* params,
    const LumaFixToneCurves* curves
);

/**
 * Segments the primary human subject from an RGBA8 image buffer, outputting an 8-bit grayscale alpha mask.
 *
 * On macOS / iOS: Uses hardware-accelerated Apple Vision neural person segmentation.
 * On Android / Linux / Windows / Fallback: Uses on-device skin-tone chrominance, spatial saliency,
 * and edge-preserving boundary refinement.
 *
 * @param src Pointer to input image buffer (caller-owned).
 * @param out_mask Pointer to pre-allocated output 8-bit alpha buffer of size out_width * out_height.
 * @param out_width Width of the output mask.
 * @param out_height Height of the output mask.
 * @return LUMAFIX_SUCCESS on success, or a negative LumaFixStatus error code.
 */
LUMAFIX_API LumaFixStatus lumafix_segment_person_rgba8(
    const LumaFixImageBuffer* src,
    uint8_t* out_mask,
    int32_t out_width,
    int32_t out_height
);

/**
 * Opaque persistent render session handle.
 * Holds an immutable source image buffer, reusable output buffer, and lock-free cancellation state.
 */
typedef struct LumaFixSession LumaFixSession;

/**
 * Creates a persistent render session by copying the source image buffer into native-owned memory.
 */
LUMAFIX_API LumaFixStatus lumafix_session_create(
    const LumaFixImageBuffer* src,
    LumaFixSession** out_session
);

/**
 * Replaces the source image buffer inside an existing session (reusing allocated storage when possible).
 */
LUMAFIX_API LumaFixStatus lumafix_session_update_source(
    LumaFixSession* session,
    const LumaFixImageBuffer* src
);

/**
 * Renders the pipeline into the session's reusable output buffer for the given monotonic `generation`.
 * If `lumafix_session_cancel` has been called with a higher generation, aborts and returns LUMAFIX_STATUS_CANCELLED.
 * On success, populates `out_view` with a read-only view of the session's output buffer (valid until next render or destroy).
 */
LUMAFIX_API LumaFixStatus lumafix_session_render(
    LumaFixSession* session,
    const LumaFixPipelineParameters* params,
    const LumaFixToneCurves* curves,
    uint64_t generation,
    LumaFixImageBuffer* out_view
);

/**
 * Lock-free cancellation: advances the session's generation so any in-flight render with
 * `generation < new_generation` aborts cleanly at the next row-strip boundary.
 */
LUMAFIX_API LumaFixStatus lumafix_session_cancel(
    LumaFixSession* session,
    uint64_t new_generation
);

/**
 * Safely destroys a session, waiting for any active render to abort before freeing memory.
 * Safe to call with NULL.
 */
LUMAFIX_API void lumafix_session_destroy(LumaFixSession* session);

/* ============================================================================
 * Stage D: Geometry, Portrait, Selective Masks & Histogram C ABI
 * ============================================================================ */

typedef struct LumaFixGeometryParameters {
    int32_t rotation_quarter_turns; /* 0, 1, 2, 3 */
    float rotation_angle;           /* Continuous straighten angle in degrees */
    int32_t flip_horizontal;        /* 0 or 1 */
    int32_t flip_vertical;          /* 0 or 1 */
    float crop_left;                /* Normalized [0.0 .. 1.0] */
    float crop_top;                 /* Normalized [0.0 .. 1.0] */
    float crop_right;               /* Normalized [0.0 .. 1.0] */
    float crop_bottom;              /* Normalized [0.0 .. 1.0] */
} LumaFixGeometryParameters;

LUMAFIX_API LumaFixStatus lumafix_compute_geometry_dimensions(
    int32_t src_width,
    int32_t src_height,
    const LumaFixGeometryParameters* params,
    int32_t* out_width,
    int32_t* out_height
);

LUMAFIX_API LumaFixStatus lumafix_transform_geometry_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixGeometryParameters* params
);

LUMAFIX_API LumaFixStatus lumafix_resize_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst
);

typedef struct LumaFixBlemishSpot {
    float x;      /* Normalized [0.0 .. 1.0] */
    float y;      /* Normalized [0.0 .. 1.0] */
    float radius; /* Normalized to image width */
} LumaFixBlemishSpot;

typedef struct LumaFixPortraitParameters {
    float skin_smooth;   /* 0.0 .. 100.0 */
    float skin_brighten; /* -50.0 .. 50.0 */
    const LumaFixBlemishSpot* blemishes;
    int32_t blemish_count;
} LumaFixPortraitParameters;

LUMAFIX_API LumaFixStatus lumafix_process_portrait_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixPortraitParameters* params
);

typedef struct LumaFixMaskToneParameters {
    float exposure;
    float brightness;
    float contrast;
    float highlights;
    float shadows;
    float whites;
    float blacks;
    float warmth;
    float tint;
    float saturation;
    float vibrance;
    float clarity;
    float texture;
    float dehaze;
    LumaFixHslParameters hsl;
} LumaFixMaskToneParameters;

typedef enum LumaFixMaskType {
    LUMAFIX_MASK_BRUSH = 0,
    LUMAFIX_MASK_SUBJECT = 1,
    LUMAFIX_MASK_LINEAR_GRADIENT = 2,
    LUMAFIX_MASK_RADIAL_GRADIENT = 3,
} LumaFixMaskType;

typedef struct LumaFixMaskDescriptor {
    int32_t type;        /* LumaFixMaskType */
    int32_t inverted;    /* 0 or 1 */
    int32_t is_visible;  /* 0 or 1 */
    float opacity;       /* 0.0 .. 1.0 */
    float density;       /* 0.0 .. 1.0 */
    const uint8_t* mask_bytes; /* Optional 8-bit raster alpha buffer */
    int32_t mask_width;
    int32_t mask_height;
    float linear_start_x;
    float linear_start_y;
    float linear_end_x;
    float linear_end_y;
    float radial_center_x;
    float radial_center_y;
    float radial_radius_x;
    float radial_radius_y;
    float radial_feather;
    LumaFixMaskToneParameters adjustments;
} LumaFixMaskDescriptor;

LUMAFIX_API LumaFixStatus lumafix_paint_brush_stroke_u8(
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

LUMAFIX_API LumaFixStatus lumafix_apply_masks_rgba8(
    const LumaFixImageBuffer* src,
    LumaFixImageBuffer* dst,
    const LumaFixMaskDescriptor* masks,
    int32_t mask_count,
    int32_t show_overlay
);

LUMAFIX_API LumaFixStatus lumafix_compute_histogram_rgba8(
    const LumaFixImageBuffer* src,
    uint32_t* out_r256,
    uint32_t* out_g256,
    uint32_t* out_b256,
    uint32_t* out_luma256
);

#ifdef __cplusplus
}
#endif

#endif /* LUMAFIX_ENGINE_H */

