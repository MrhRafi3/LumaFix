import 'dart:ffi' as ffi;
import 'dart:io';
import 'dart:typed_data';
import 'package:ffi/ffi.dart';
import 'package:flutter/foundation.dart';
import '../models/edit_state.dart';

/// Engine execution mode for LumaFix image engine.
enum EngineMode {
  /// Automatically uses native C++ when available and compatible, falling back to Dart.
  auto,

  /// Forces native C++ execution only; fails if unavailable.
  nativeOnly,

  /// Forces pure Dart execution; native engine is bypassed.
  dartOnly,
}

/// Status codes matching LumaFixStatus in lumafix_engine.h
class LumaFixStatusCode {
  static const int cancelled = 1;
  static const int success = 0;
  static const int errorNullPointer = -1;
  static const int errorInvalidDimensions = -2;
  static const int errorInvalidStride = -3;
  static const int errorUnsupportedFormat = -4;
  static const int errorInvalidParameter = -5;
  static const int errorBufferTooSmall = -6;
  static const int errorUnknown = -99;
}

/// Pixel format enum matching LumaFixPixelFormat
class LumaFixPixelFormat {
  static const int rgba8888 = 0;
  static const int bgra8888 = 1;
  static const int rgb888 = 2;
}

/// Image buffer struct matching LumaFixImageBuffer in lumafix_engine.h
final class LumaFixImageBuffer extends ffi.Struct {
  external ffi.Pointer<ffi.Uint8> data;

  @ffi.Int32()
  external int width;

  @ffi.Int32()
  external int height;

  @ffi.Int32()
  external int strideBytes;

  @ffi.Int32()
  external int format;
}

/// Tone adjustment parameters struct matching LumaFixToneParameters
final class LumaFixToneParameters extends ffi.Struct {
  @ffi.Float()
  external double exposure;

  @ffi.Float()
  external double contrast;

  @ffi.Float()
  external double saturation;
}

/// Single control point on a 2D spline curve
final class LumaFixCurvePoint extends ffi.Struct {
  @ffi.Float()
  external double x;

  @ffi.Float()
  external double y;
}

/// Control point channel containing an array of points and point count
final class LumaFixCurveChannel extends ffi.Struct {
  external ffi.Pointer<LumaFixCurvePoint> points;

  @ffi.Int32()
  external int pointCount;
}

/// Quad-channel tone curves struct matching LumaFixToneCurves
final class LumaFixToneCurves extends ffi.Struct {
  external LumaFixCurveChannel rgb;
  external LumaFixCurveChannel red;
  external LumaFixCurveChannel green;
  external LumaFixCurveChannel blue;
}

/// Advanced tone parameters struct matching LumaFixAdvancedToneParameters
final class LumaFixAdvancedToneParameters extends ffi.Struct {
  @ffi.Float()
  external double exposure;

  @ffi.Float()
  external double contrast;

  @ffi.Float()
  external double saturation;

  @ffi.Float()
  external double brightness;

  @ffi.Float()
  external double warmth;

  @ffi.Float()
  external double tint;

  @ffi.Float()
  external double highlights;

  @ffi.Float()
  external double shadows;

  @ffi.Float()
  external double whites;

  @ffi.Float()
  external double blacks;

  @ffi.Float()
  external double ambiance;
}

/// Vignette parameters struct matching LumaFixVignetteParameters
final class LumaFixVignetteParameters extends ffi.Struct {
  @ffi.Float()
  external double amount;

  @ffi.Float()
  external double radius;

  @ffi.Float()
  external double feather;

  @ffi.Float()
  external double centerX;

  @ffi.Float()
  external double centerY;
}

/// Single color band HSL adjustments matching LumaFixHslBand
final class LumaFixHslBand extends ffi.Struct {
  @ffi.Float()
  external double hue;

  @ffi.Float()
  external double saturation;

  @ffi.Float()
  external double luminance;
}

/// 8-channel HSL Color Mixer matching LumaFixHslParameters
final class LumaFixHslParameters extends ffi.Struct {
  external LumaFixHslBand red;
  external LumaFixHslBand orange;
  external LumaFixHslBand yellow;
  external LumaFixHslBand green;
  external LumaFixHslBand aqua;
  external LumaFixHslBand blue;
  external LumaFixHslBand purple;
  external LumaFixHslBand magenta;
}

/// Effects parameters struct matching LumaFixEffectsParameters
final class LumaFixEffectsParameters extends ffi.Struct {
  @ffi.Int32()
  external int bwMode;

  @ffi.Float()
  external double grain;

  @ffi.Float()
  external double vintage;

  @ffi.Float()
  external double drama;

  @ffi.Float()
  external double bloom;

  @ffi.Float()
  external double glow;

  @ffi.Float()
  external double chromaticAberration;

  @ffi.Float()
  external double lensBlur;
}

/// Unified pipeline parameters struct matching LumaFixPipelineParameters
final class LumaFixPipelineParameters extends ffi.Struct {
  external LumaFixAdvancedToneParameters tone;

  @ffi.Float()
  external double vibrance;

  @ffi.Float()
  external double clarity;

  external LumaFixHslParameters hsl;

  external LumaFixEffectsParameters effects;

  external LumaFixVignetteParameters vignette;

  @ffi.Float()
  external double structure;

  @ffi.Float()
  external double sharpening;
}

// C function signatures
typedef _GetVersionC = ffi.Uint32 Function();
typedef _GetVersionDart = int Function();

typedef _StatusToStringC = ffi.Pointer<Utf8> Function(ffi.Int32 status);
typedef _StatusToStringDart = ffi.Pointer<Utf8> Function(int status);

typedef _ProcessToneC =
    ffi.Int32 Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      ffi.Pointer<LumaFixToneParameters> params,
    );
typedef _ProcessToneDart =
    int Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      ffi.Pointer<LumaFixToneParameters> params,
    );

typedef _ProcessAdvancedToneC =
    ffi.Int32 Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      ffi.Pointer<LumaFixAdvancedToneParameters> params,
      ffi.Pointer<LumaFixToneCurves> curves,
    );
typedef _ProcessAdvancedToneDart =
    int Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      ffi.Pointer<LumaFixAdvancedToneParameters> params,
      ffi.Pointer<LumaFixToneCurves> curves,
    );

typedef _ProcessPipelineC =
    ffi.Int32 Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      ffi.Pointer<LumaFixPipelineParameters> params,
      ffi.Pointer<LumaFixToneCurves> curves,
    );
typedef _ProcessPipelineDart =
    int Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      ffi.Pointer<LumaFixPipelineParameters> params,
      ffi.Pointer<LumaFixToneCurves> curves,
    );

typedef _ProcessVibranceC =
    ffi.Int32 Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      ffi.Float vibrance,
    );
typedef _ProcessVibranceDart =
    int Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      double vibrance,
    );

typedef _ProcessClarityC =
    ffi.Int32 Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      ffi.Float clarity,
    );
typedef _ProcessClarityDart =
    int Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      double clarity,
    );

typedef _ProcessMonochromeC =
    ffi.Int32 Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      ffi.Float saturation,
      ffi.Int32 bwMode,
    );
typedef _ProcessMonochromeDart =
    int Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      double saturation,
      int bwMode,
    );

typedef _ProcessVignetteC =
    ffi.Int32 Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      ffi.Pointer<LumaFixVignetteParameters> params,
    );
typedef _ProcessVignetteDart =
    int Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      ffi.Pointer<LumaFixVignetteParameters> params,
    );

typedef _ProcessHslC =
    ffi.Int32 Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      ffi.Pointer<LumaFixHslParameters> params,
    );
typedef _ProcessHslDart =
    int Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      ffi.Pointer<LumaFixHslParameters> params,
    );

typedef _SegmentPersonC =
    ffi.Int32 Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<ffi.Uint8> outMask,
      ffi.Int32 outWidth,
      ffi.Int32 outHeight,
    );
typedef _SegmentPersonDart =
    int Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<ffi.Uint8> outMask,
      int outWidth,
      int outHeight,
    );

final class LumaFixSessionOpaque extends ffi.Opaque {}

typedef _SessionCreateC =
    ffi.Int32 Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<ffi.Pointer<LumaFixSessionOpaque>> outSession,
    );
typedef _SessionCreateDart =
    int Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<ffi.Pointer<LumaFixSessionOpaque>> outSession,
    );

typedef _SessionUpdateSourceC =
    ffi.Int32 Function(
      ffi.Pointer<LumaFixSessionOpaque> session,
      ffi.Pointer<LumaFixImageBuffer> src,
    );
typedef _SessionUpdateSourceDart =
    int Function(
      ffi.Pointer<LumaFixSessionOpaque> session,
      ffi.Pointer<LumaFixImageBuffer> src,
    );

typedef _SessionRenderC =
    ffi.Int32 Function(
      ffi.Pointer<LumaFixSessionOpaque> session,
      ffi.Pointer<LumaFixPipelineParameters> params,
      ffi.Pointer<LumaFixToneCurves> curves,
      ffi.Uint64 generation,
      ffi.Pointer<LumaFixImageBuffer> outView,
    );
typedef _SessionRenderDart =
    int Function(
      ffi.Pointer<LumaFixSessionOpaque> session,
      ffi.Pointer<LumaFixPipelineParameters> params,
      ffi.Pointer<LumaFixToneCurves> curves,
      int generation,
      ffi.Pointer<LumaFixImageBuffer> outView,
    );

typedef _SessionCancelC =
    ffi.Int32 Function(
      ffi.Pointer<LumaFixSessionOpaque> session,
      ffi.Uint64 newGeneration,
    );
typedef _SessionCancelDart =
    int Function(
      ffi.Pointer<LumaFixSessionOpaque> session,
      int newGeneration,
    );

typedef _SessionDestroyC =
    ffi.Void Function(ffi.Pointer<LumaFixSessionOpaque> session);
typedef _SessionDestroyDart =
    void Function(ffi.Pointer<LumaFixSessionOpaque> session);

/* ============================================================================
 * Stage D: Geometry, Portrait, Selective Masks & Histogram FFI Structs
 * ============================================================================ */

final class LumaFixGeometryParameters extends ffi.Struct {
  @ffi.Int32()
  external int rotationQuarterTurns;

  @ffi.Float()
  external double rotationAngle;

  @ffi.Int32()
  external int flipHorizontal;

  @ffi.Int32()
  external int flipVertical;

  @ffi.Float()
  external double cropLeft;

  @ffi.Float()
  external double cropTop;

  @ffi.Float()
  external double cropRight;

  @ffi.Float()
  external double cropBottom;
}

final class LumaFixBlemishSpot extends ffi.Struct {
  @ffi.Float()
  external double x;

  @ffi.Float()
  external double y;

  @ffi.Float()
  external double radius;
}

final class LumaFixPortraitParameters extends ffi.Struct {
  @ffi.Float()
  external double skinSmooth;

  @ffi.Float()
  external double skinBrighten;

  external ffi.Pointer<LumaFixBlemishSpot> blemishes;

  @ffi.Int32()
  external int blemishCount;
}

final class LumaFixMaskToneParameters extends ffi.Struct {
  @ffi.Float()
  external double exposure;

  @ffi.Float()
  external double brightness;

  @ffi.Float()
  external double contrast;

  @ffi.Float()
  external double highlights;

  @ffi.Float()
  external double shadows;

  @ffi.Float()
  external double whites;

  @ffi.Float()
  external double blacks;

  @ffi.Float()
  external double warmth;

  @ffi.Float()
  external double tint;

  @ffi.Float()
  external double saturation;

  @ffi.Float()
  external double vibrance;

  @ffi.Float()
  external double clarity;

  @ffi.Float()
  external double texture;

  @ffi.Float()
  external double dehaze;

  external LumaFixHslParameters hsl;
}

final class LumaFixMaskDescriptor extends ffi.Struct {
  @ffi.Int32()
  external int type;

  @ffi.Int32()
  external int inverted;

  @ffi.Int32()
  external int isVisible;

  @ffi.Float()
  external double opacity;

  @ffi.Float()
  external double density;

  external ffi.Pointer<ffi.Uint8> maskBytes;

  @ffi.Int32()
  external int maskWidth;

  @ffi.Int32()
  external int maskHeight;

  @ffi.Float()
  external double linearStartX;

  @ffi.Float()
  external double linearStartY;

  @ffi.Float()
  external double linearEndX;

  @ffi.Float()
  external double linearEndY;

  @ffi.Float()
  external double radialCenterX;

  @ffi.Float()
  external double radialCenterY;

  @ffi.Float()
  external double radialRadiusX;

  @ffi.Float()
  external double radialRadiusY;

  @ffi.Float()
  external double radialFeather;

  external LumaFixMaskToneParameters adjustments;
}

typedef _ComputeGeometryDimsC =
    ffi.Int32 Function(
      ffi.Int32 srcWidth,
      ffi.Int32 srcHeight,
      ffi.Pointer<LumaFixGeometryParameters> params,
      ffi.Pointer<ffi.Int32> outWidth,
      ffi.Pointer<ffi.Int32> outHeight,
    );
typedef _ComputeGeometryDimsDart =
    int Function(
      int srcWidth,
      int srcHeight,
      ffi.Pointer<LumaFixGeometryParameters> params,
      ffi.Pointer<ffi.Int32> outWidth,
      ffi.Pointer<ffi.Int32> outHeight,
    );

typedef _TransformGeometryC =
    ffi.Int32 Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      ffi.Pointer<LumaFixGeometryParameters> params,
    );
typedef _TransformGeometryDart =
    int Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      ffi.Pointer<LumaFixGeometryParameters> params,
    );

typedef _ResizeRgba8C =
    ffi.Int32 Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
    );
typedef _ResizeRgba8Dart =
    int Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
    );

typedef _ProcessPortraitC =
    ffi.Int32 Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      ffi.Pointer<LumaFixPortraitParameters> params,
    );
typedef _ProcessPortraitDart =
    int Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      ffi.Pointer<LumaFixPortraitParameters> params,
    );

typedef _PaintBrushStrokeC =
    ffi.Int32 Function(
      ffi.Pointer<ffi.Uint8> buffer,
      ffi.Int32 width,
      ffi.Int32 height,
      ffi.Float x0,
      ffi.Float y0,
      ffi.Float x1,
      ffi.Float y1,
      ffi.Float radius,
      ffi.Float hardness,
      ffi.Float opacity,
      ffi.Int32 isErase,
    );
typedef _PaintBrushStrokeDart =
    int Function(
      ffi.Pointer<ffi.Uint8> buffer,
      int width,
      int height,
      double x0,
      double y0,
      double x1,
      double y1,
      double radius,
      double hardness,
      double opacity,
      int isErase,
    );

typedef _ApplyMasksC =
    ffi.Int32 Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      ffi.Pointer<LumaFixMaskDescriptor> masks,
      ffi.Int32 maskCount,
      ffi.Int32 showOverlay,
    );
typedef _ApplyMasksDart =
    int Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<LumaFixImageBuffer> dst,
      ffi.Pointer<LumaFixMaskDescriptor> masks,
      int maskCount,
      int showOverlay,
    );

typedef _ComputeHistogramC =
    ffi.Int32 Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<ffi.Uint32> outR256,
      ffi.Pointer<ffi.Uint32> outG256,
      ffi.Pointer<ffi.Uint32> outB256,
      ffi.Pointer<ffi.Uint32> outLuma256,
    );
typedef _ComputeHistogramDart =
    int Function(
      ffi.Pointer<LumaFixImageBuffer> src,
      ffi.Pointer<ffi.Uint32> outR256,
      ffi.Pointer<ffi.Uint32> outG256,
      ffi.Pointer<ffi.Uint32> outB256,
      ffi.Pointer<ffi.Uint32> outLuma256,
    );

/// Safe, high-level Dart FFI wrapper for LumaFix native C++ engine.
class LumaFixNativeEngine {
  /// Global engine execution mode.
  static EngineMode engineMode = EngineMode.auto;

  /// Cached active library path used across isolate boundaries.
  static String? activeLibraryPath;

  /// Cached singleton instance of the native engine.
  static LumaFixNativeEngine? _instance;

  /// Gets the currently loaded native engine instance, if available.
  static LumaFixNativeEngine? get instance => _instance;

  /// Returns true if the native engine is loaded and engineMode permits native execution.
  static bool get isAvailable =>
      _instance != null && engineMode != EngineMode.dartOnly;

  /// Tries to load the native engine dynamic library safely.
  /// Returns `true` if successful, `false` otherwise without throwing.
  static bool tryLoad({String? customLibraryPath}) {
    try {
      _instance = LumaFixNativeEngine.load(
        customLibraryPath: customLibraryPath,
      );
      if (kDebugMode) {
        final ver = _instance!.getVersion();
        final major = (ver >> 16) & 0xFF;
        final minor = (ver >> 8) & 0xFF;
        final patch = ver & 0xFF;
        debugPrint(
          '[LUMAFIX-NATIVE] Dynamic library loaded: "$activeLibraryPath" (core v$major.$minor.$patch, mode: $engineMode)',
        );
      }
      return true;
    } catch (e) {
      if (kDebugMode) {
        debugPrint(
          '[LUMAFIX-NATIVE] Dynamic library load failed: $e (path: "$customLibraryPath")',
        );
      }
      // In production or test environments where native dylib is absent, fall back gracefully
      _instance = null;
      return false;
    }
  }

  /// Sets the active native engine instance directly (used for testing or custom lifecycles).
  static void setInstance(LumaFixNativeEngine? engine) {
    _instance = engine;
  }

  final ffi.DynamicLibrary _dylib;
  late final _GetVersionDart _getVersion;
  late final _StatusToStringDart _statusToString;
  late final _ProcessToneDart _processTone;
  late final _ProcessAdvancedToneDart _processAdvancedTone;
  late final _ProcessPipelineDart _processPipeline;
  late final _ProcessVibranceDart _processVibrance;
  late final _ProcessClarityDart _processClarity;
  late final _ProcessMonochromeDart _processMonochrome;
  late final _ProcessVignetteDart _processVignette;
  late final _ProcessHslDart _processHsl;
  late final _SegmentPersonDart _segmentPerson;
  late final _SessionCreateDart _sessionCreate;
  late final _SessionUpdateSourceDart _sessionUpdateSource;
  late final _SessionRenderDart _sessionRender;
  late final _SessionCancelDart _sessionCancel;
  late final _SessionDestroyDart _sessionDestroy;
  late final _ComputeGeometryDimsDart _computeGeometryDims;
  late final _TransformGeometryDart _transformGeometry;
  late final _ResizeRgba8Dart _resizeRgba8;
  late final _ProcessPortraitDart _processPortrait;
  late final _PaintBrushStrokeDart _paintBrushStroke;
  late final _ApplyMasksDart _applyMasks;
  late final _ComputeHistogramDart _computeHistogram;

  LumaFixNativeEngine._(this._dylib) {
    _getVersion = _dylib.lookupFunction<_GetVersionC, _GetVersionDart>(
      'lumafix_get_version',
    );
    _statusToString = _dylib
        .lookupFunction<_StatusToStringC, _StatusToStringDart>(
          'lumafix_status_to_string',
        );
    _processTone = _dylib.lookupFunction<_ProcessToneC, _ProcessToneDart>(
      'lumafix_process_tone_rgba8',
    );
    _processAdvancedTone = _dylib
        .lookupFunction<_ProcessAdvancedToneC, _ProcessAdvancedToneDart>(
          'lumafix_process_advanced_tone_rgba8',
        );
    _processPipeline = _dylib
        .lookupFunction<_ProcessPipelineC, _ProcessPipelineDart>(
          'lumafix_process_pipeline_rgba8',
        );
    _processVibrance = _dylib
        .lookupFunction<_ProcessVibranceC, _ProcessVibranceDart>(
          'lumafix_process_vibrance_rgba8',
        );
    _processClarity = _dylib
        .lookupFunction<_ProcessClarityC, _ProcessClarityDart>(
          'lumafix_process_clarity_rgba8',
        );
    _processMonochrome = _dylib
        .lookupFunction<_ProcessMonochromeC, _ProcessMonochromeDart>(
          'lumafix_process_monochrome_rgba8',
        );
    _processVignette = _dylib
        .lookupFunction<_ProcessVignetteC, _ProcessVignetteDart>(
          'lumafix_process_vignette_rgba8',
        );
    _processHsl = _dylib.lookupFunction<_ProcessHslC, _ProcessHslDart>(
      'lumafix_process_hsl_rgba8',
    );
    _segmentPerson = _dylib.lookupFunction<_SegmentPersonC, _SegmentPersonDart>(
      'lumafix_segment_person_rgba8',
    );
    _sessionCreate = _dylib.lookupFunction<_SessionCreateC, _SessionCreateDart>(
      'lumafix_session_create',
    );
    _sessionUpdateSource = _dylib
        .lookupFunction<_SessionUpdateSourceC, _SessionUpdateSourceDart>(
          'lumafix_session_update_source',
        );
    _sessionRender = _dylib.lookupFunction<_SessionRenderC, _SessionRenderDart>(
      'lumafix_session_render',
    );
    _sessionCancel = _dylib.lookupFunction<_SessionCancelC, _SessionCancelDart>(
      'lumafix_session_cancel',
    );
    _sessionDestroy = _dylib
        .lookupFunction<_SessionDestroyC, _SessionDestroyDart>(
          'lumafix_session_destroy',
        );
    _computeGeometryDims = _dylib
        .lookupFunction<_ComputeGeometryDimsC, _ComputeGeometryDimsDart>(
          'lumafix_compute_geometry_dimensions',
        );
    _transformGeometry = _dylib
        .lookupFunction<_TransformGeometryC, _TransformGeometryDart>(
          'lumafix_transform_geometry_rgba8',
        );
    _resizeRgba8 = _dylib.lookupFunction<_ResizeRgba8C, _ResizeRgba8Dart>(
      'lumafix_resize_rgba8',
    );
    _processPortrait = _dylib
        .lookupFunction<_ProcessPortraitC, _ProcessPortraitDart>(
          'lumafix_process_portrait_rgba8',
        );
    _paintBrushStroke = _dylib
        .lookupFunction<_PaintBrushStrokeC, _PaintBrushStrokeDart>(
          'lumafix_paint_brush_stroke_u8',
        );
    _applyMasks = _dylib.lookupFunction<_ApplyMasksC, _ApplyMasksDart>(
      'lumafix_apply_masks_rgba8',
    );
    _computeHistogram = _dylib
        .lookupFunction<_ComputeHistogramC, _ComputeHistogramDart>(
          'lumafix_compute_histogram_rgba8',
        );
  }

  /// Loads the LumaFix native engine dynamic library.
  /// If [customLibraryPath] is omitted, standard build locations are checked.
  factory LumaFixNativeEngine.load({String? customLibraryPath}) {
    ffi.DynamicLibrary dylib;
    if (customLibraryPath != null && customLibraryPath.isNotEmpty) {
      dylib = ffi.DynamicLibrary.open(customLibraryPath);
      activeLibraryPath = customLibraryPath;
    } else if (Platform.isIOS) {
      // Static-linked symbols in Runner executable via -force_load, or embedded framework fallback
      try {
        final proc = ffi.DynamicLibrary.process();
        if (proc.providesSymbol('lumafix_get_version')) {
          dylib = proc;
          activeLibraryPath = 'process';
        } else {
          dylib = ffi.DynamicLibrary.open(
            'lumafix_core.framework/lumafix_core',
          );
          activeLibraryPath = 'lumafix_core.framework/lumafix_core';
        }
      } catch (_) {
        dylib = ffi.DynamicLibrary.open(
          'lumafix_core.framework/lumafix_core',
        );
        activeLibraryPath = 'lumafix_core.framework/lumafix_core';
      }
    } else if (Platform.isMacOS) {
      final exeDir = File(Platform.resolvedExecutable).parent.path;
      final defaultPaths = [
        'native/lumafix_core/build/liblumafix_core.dylib',
        '../native/lumafix_core/build/liblumafix_core.dylib',
        '$exeDir/../Frameworks/liblumafix_core.dylib',
        'liblumafix_core.dylib',
      ];
      String? foundPath;
      for (final p in defaultPaths) {
        if (File(p).existsSync()) {
          foundPath = p;
          break;
        }
      }
      final resolved = foundPath ?? 'liblumafix_core.dylib';
      dylib = ffi.DynamicLibrary.open(resolved);
      activeLibraryPath = resolved;
    } else if (Platform.isLinux || Platform.isAndroid) {
      const libName = 'liblumafix_core.so';
      dylib = ffi.DynamicLibrary.open(libName);
      activeLibraryPath = libName;
    } else if (Platform.isWindows) {
      const libName = 'lumafix_core.dll';
      dylib = ffi.DynamicLibrary.open(libName);
      activeLibraryPath = libName;
    } else {
      throw UnsupportedError(
        'Unsupported operating system for LumaFixNativeEngine: ${Platform.operatingSystem}',
      );
    }

    return LumaFixNativeEngine._(dylib);
  }

  /// Returns the version integer encoded as (major << 16) | (minor << 8) | patch.
  int getVersion() => _getVersion();

  /// Returns human-readable status string for an error code.
  String getStatusString(int status) {
    final ptr = _statusToString(status);
    return ptr.toDartString();
  }

  /// Calls the low-level C ABI function `lumafix_process_tone_rgba8`.
  int processToneRaw({
    required ffi.Pointer<LumaFixImageBuffer> src,
    required ffi.Pointer<LumaFixImageBuffer> dst,
    required ffi.Pointer<LumaFixToneParameters> params,
  }) {
    return _processTone(src, dst, params);
  }

  /// Calls the low-level C ABI function `lumafix_process_advanced_tone_rgba8`.
  int processAdvancedToneRaw({
    required ffi.Pointer<LumaFixImageBuffer> src,
    required ffi.Pointer<LumaFixImageBuffer> dst,
    required ffi.Pointer<LumaFixAdvancedToneParameters> params,
    ffi.Pointer<LumaFixToneCurves>? curves,
  }) {
    return _processAdvancedTone(
      src,
      dst,
      params,
      curves ?? ffi.Pointer.fromAddress(0),
    );
  }

  /// Calls the low-level C ABI function `lumafix_process_pipeline_rgba8`.
  int processPipelineRaw({
    required ffi.Pointer<LumaFixImageBuffer> src,
    required ffi.Pointer<LumaFixImageBuffer> dst,
    required ffi.Pointer<LumaFixPipelineParameters> params,
    ffi.Pointer<LumaFixToneCurves>? curves,
  }) {
    return _processPipeline(
      src,
      dst,
      params,
      curves ?? ffi.Pointer.fromAddress(0),
    );
  }

  /// Calls the low-level C ABI function `lumafix_process_vibrance_rgba8`.
  int processVibranceRaw({
    required ffi.Pointer<LumaFixImageBuffer> src,
    required ffi.Pointer<LumaFixImageBuffer> dst,
    required double vibrance,
  }) {
    return _processVibrance(src, dst, vibrance);
  }

  /// Calls the low-level C ABI function `lumafix_process_clarity_rgba8`.
  int processClarityRaw({
    required ffi.Pointer<LumaFixImageBuffer> src,
    required ffi.Pointer<LumaFixImageBuffer> dst,
    required double clarity,
  }) {
    return _processClarity(src, dst, clarity);
  }

  /// Calls the low-level C ABI function `lumafix_process_monochrome_rgba8`.
  int processMonochromeRaw({
    required ffi.Pointer<LumaFixImageBuffer> src,
    required ffi.Pointer<LumaFixImageBuffer> dst,
    required double saturation,
    required int bwMode,
  }) {
    return _processMonochrome(src, dst, saturation, bwMode);
  }

  /// Calls the low-level C ABI function `lumafix_process_vignette_rgba8`.
  int processVignetteRaw({
    required ffi.Pointer<LumaFixImageBuffer> src,
    required ffi.Pointer<LumaFixImageBuffer> dst,
    required ffi.Pointer<LumaFixVignetteParameters> params,
  }) {
    return _processVignette(src, dst, params);
  }

  /// Calls the low-level C ABI function `lumafix_process_hsl_rgba8`.
  int processHslRaw({
    required ffi.Pointer<LumaFixImageBuffer> src,
    required ffi.Pointer<LumaFixImageBuffer> dst,
    required ffi.Pointer<LumaFixHslParameters> params,
  }) {
    return _processHsl(src, dst, params);
  }

  static void _copyHslBand(LumaFixHslBand dst, HslChannelAdjustment src) {
    dst.hue = src.hue;
    dst.saturation = src.saturation;
    dst.luminance = src.luminance;
  }

  static ffi.Pointer<LumaFixCurvePoint> _allocateCurvePoints(
    List<CurvePoint> points,
  ) {
    if (points.isEmpty) return ffi.Pointer.fromAddress(0);
    final ptr = calloc<LumaFixCurvePoint>(points.length);
    for (int i = 0; i < points.length; i++) {
      ptr[i].x = points[i].x;
      ptr[i].y = points[i].y;
    }
    return ptr;
  }

  /// High-level utility: processes raw RGBA8 image bytes through the native engine.
  /// Caller provides [rgbaBytes], [width], and [height].
  /// Supports Exposure, Contrast, Saturation, Brightness, Warmth, Tint, Highlights,
  /// Shadows, Whites, Blacks, Ambiance, and Tone Curves.
  /// If [inPlace] is true, [rgbaBytes] is modified in-place and returned.
  Uint8List processRgba8({
    required Uint8List rgbaBytes,
    required int width,
    required int height,
    double exposure = 0.0,
    double contrast = 0.0,
    double saturation = 0.0,
    double brightness = 0.0,
    double warmth = 0.0,
    double tint = 0.0,
    double highlights = 0.0,
    double shadows = 0.0,
    double whites = 0.0,
    double blacks = 0.0,
    double ambiance = 0.0,
    ToneCurves? curves,
    bool inPlace = false,
    int numChannels = 4,
  }) {
    if (width <= 0 || height <= 0 || width > 65536 || height > 65536) {
      throw ArgumentError(
        'Invalid image dimensions for native processing: ${width}x$height',
      );
    }
    if (numChannels != 3 && numChannels != 4) {
      throw ArgumentError(
        'Only 3-channel (RGB) or 4-channel (RGBA) buffers are supported: $numChannels',
      );
    }

    final totalBytes = width * height * numChannels;
    if (rgbaBytes.lengthInBytes < totalBytes) {
      throw ArgumentError(
        'Input byte array length (${rgbaBytes.lengthInBytes}) is smaller than required ($totalBytes) for ${width}x$height x $numChannels channels',
      );
    }

    // Allocate native buffers using calloc
    final srcDataPtr = calloc<ffi.Uint8>(totalBytes);
    final dstDataPtr = inPlace ? srcDataPtr : calloc<ffi.Uint8>(totalBytes);
    if (srcDataPtr.address == 0 || dstDataPtr.address == 0) {
      if (srcDataPtr.address != 0) calloc.free(srcDataPtr);
      if (!inPlace && dstDataPtr.address != 0) calloc.free(dstDataPtr);
      throw OutOfMemoryError();
    }

    // Copy input bytes into native memory via high-speed memory block copy
    final nativeView = srcDataPtr.asTypedList(totalBytes);
    nativeView.setRange(0, totalBytes, rgbaBytes);

    final srcBuf = calloc<LumaFixImageBuffer>();
    final dstBuf = inPlace ? srcBuf : calloc<LumaFixImageBuffer>();
    final advParams = calloc<LumaFixAdvancedToneParameters>();

    ffi.Pointer<LumaFixToneCurves> curvesPtr = ffi.Pointer.fromAddress(0);
    ffi.Pointer<LumaFixCurvePoint> rgbPts = ffi.Pointer.fromAddress(0);
    ffi.Pointer<LumaFixCurvePoint> redPts = ffi.Pointer.fromAddress(0);
    ffi.Pointer<LumaFixCurvePoint> greenPts = ffi.Pointer.fromAddress(0);
    ffi.Pointer<LumaFixCurvePoint> bluePts = ffi.Pointer.fromAddress(0);

    final format = (numChannels == 3)
        ? LumaFixPixelFormat.rgb888
        : LumaFixPixelFormat.rgba8888;
    final stride = width * numChannels;

    try {
      srcBuf.ref.data = srcDataPtr;
      srcBuf.ref.width = width;
      srcBuf.ref.height = height;
      srcBuf.ref.strideBytes = stride;
      srcBuf.ref.format = format;

      if (!inPlace) {
        dstBuf.ref.data = dstDataPtr;
        dstBuf.ref.width = width;
        dstBuf.ref.height = height;
        dstBuf.ref.strideBytes = stride;
        dstBuf.ref.format = format;
      }

      advParams.ref.exposure = exposure;
      advParams.ref.contrast = contrast;
      advParams.ref.saturation = saturation;
      advParams.ref.brightness = brightness;
      advParams.ref.warmth = warmth;
      advParams.ref.tint = tint;
      advParams.ref.highlights = highlights;
      advParams.ref.shadows = shadows;
      advParams.ref.whites = whites;
      advParams.ref.blacks = blacks;
      advParams.ref.ambiance = ambiance;

      if (curves != null && !curves.isIdentity) {
        curvesPtr = calloc<LumaFixToneCurves>();
        rgbPts = _allocateCurvePoints(curves.rgb);
        redPts = _allocateCurvePoints(curves.red);
        greenPts = _allocateCurvePoints(curves.green);
        bluePts = _allocateCurvePoints(curves.blue);

        curvesPtr.ref.rgb.points = rgbPts;
        curvesPtr.ref.rgb.pointCount = curves.rgb.length;
        curvesPtr.ref.red.points = redPts;
        curvesPtr.ref.red.pointCount = curves.red.length;
        curvesPtr.ref.green.points = greenPts;
        curvesPtr.ref.green.pointCount = curves.green.length;
        curvesPtr.ref.blue.points = bluePts;
        curvesPtr.ref.blue.pointCount = curves.blue.length;
      }

      final status = _processAdvancedTone(srcBuf, dstBuf, advParams, curvesPtr);
      if (status != LumaFixStatusCode.success) {
        throw StateError(
          'lumafix_process_advanced_tone_rgba8 failed with code $status: ${getStatusString(status)}',
        );
      }

      // Copy processed bytes back to Dart via fast block copy
      final resultView = dstDataPtr.asTypedList(totalBytes);
      if (inPlace) {
        rgbaBytes.setRange(0, totalBytes, resultView);
        return rgbaBytes;
      } else {
        final outList = Uint8List(totalBytes);
        outList.setRange(0, totalBytes, resultView);
        return outList;
      }
    } finally {
      if (rgbPts.address != 0) calloc.free(rgbPts);
      if (redPts.address != 0) calloc.free(redPts);
      if (greenPts.address != 0) calloc.free(greenPts);
      if (bluePts.address != 0) calloc.free(bluePts);
      if (curvesPtr.address != 0) calloc.free(curvesPtr);

      calloc.free(advParams);
      if (!inPlace) {
        calloc.free(dstBuf);
        calloc.free(dstDataPtr);
      }
      calloc.free(srcBuf);
      calloc.free(srcDataPtr);
    }
  }

  /// High-level utility: executes the unified native image processing pipeline on raw image bytes.
  /// Seamlessly passes Tone, Curves, Vibrance, Clarity, B&W, Vintage, Drama, Grain, Vignette,
  /// and Structure directly to the C++ core in a single call.
  /// Supports in-place processing for zero extra heap memory allocations.
  Uint8List processPipelineRgba8({
    required Uint8List rgbaBytes,
    required int width,
    required int height,
    required EditState state,
    bool inPlace = false,
    int numChannels = 4,
  }) {
    if (width <= 0 || height <= 0 || width > 65536 || height > 65536) {
      throw ArgumentError(
        'Invalid image dimensions for native pipeline: ${width}x$height',
      );
    }
    if (numChannels != 3 && numChannels != 4) {
      throw ArgumentError(
        'Only 3-channel (RGB) or 4-channel (RGBA) buffers are supported: $numChannels',
      );
    }

    final totalBytes = width * height * numChannels;
    if (rgbaBytes.lengthInBytes < totalBytes) {
      throw ArgumentError(
        'Input byte array length (${rgbaBytes.lengthInBytes}) is smaller than required ($totalBytes) for ${width}x$height x $numChannels channels',
      );
    }

    final srcDataPtr = calloc<ffi.Uint8>(totalBytes);
    final dstDataPtr = inPlace ? srcDataPtr : calloc<ffi.Uint8>(totalBytes);
    if (srcDataPtr.address == 0 || dstDataPtr.address == 0) {
      if (srcDataPtr.address != 0) calloc.free(srcDataPtr);
      if (!inPlace && dstDataPtr.address != 0) calloc.free(dstDataPtr);
      throw OutOfMemoryError();
    }

    final nativeView = srcDataPtr.asTypedList(totalBytes);
    nativeView.setRange(0, totalBytes, rgbaBytes);

    final srcBuf = calloc<LumaFixImageBuffer>();
    final dstBuf = inPlace ? srcBuf : calloc<LumaFixImageBuffer>();
    final pipelineParams = calloc<LumaFixPipelineParameters>();

    ffi.Pointer<LumaFixToneCurves> curvesPtr = ffi.Pointer.fromAddress(0);
    ffi.Pointer<LumaFixCurvePoint> rgbPts = ffi.Pointer.fromAddress(0);
    ffi.Pointer<LumaFixCurvePoint> redPts = ffi.Pointer.fromAddress(0);
    ffi.Pointer<LumaFixCurvePoint> greenPts = ffi.Pointer.fromAddress(0);
    ffi.Pointer<LumaFixCurvePoint> bluePts = ffi.Pointer.fromAddress(0);

    final format = (numChannels == 3)
        ? LumaFixPixelFormat.rgb888
        : LumaFixPixelFormat.rgba8888;
    final stride = width * numChannels;

    try {
      srcBuf.ref.data = srcDataPtr;
      srcBuf.ref.width = width;
      srcBuf.ref.height = height;
      srcBuf.ref.strideBytes = stride;
      srcBuf.ref.format = format;

      if (!inPlace) {
        dstBuf.ref.data = dstDataPtr;
        dstBuf.ref.width = width;
        dstBuf.ref.height = height;
        dstBuf.ref.strideBytes = stride;
        dstBuf.ref.format = format;
      }

      // Populate unified pipeline parameters via shared helper
      fillPipelineParameters(pipelineParams.ref, state);

      final curves = state.curves;
      if (!curves.isIdentity) {
        curvesPtr = calloc<LumaFixToneCurves>();
        rgbPts = _allocateCurvePoints(curves.rgb);
        redPts = _allocateCurvePoints(curves.red);
        greenPts = _allocateCurvePoints(curves.green);
        bluePts = _allocateCurvePoints(curves.blue);

        curvesPtr.ref.rgb.points = rgbPts;
        curvesPtr.ref.rgb.pointCount = curves.rgb.length;
        curvesPtr.ref.red.points = redPts;
        curvesPtr.ref.red.pointCount = curves.red.length;
        curvesPtr.ref.green.points = greenPts;
        curvesPtr.ref.green.pointCount = curves.green.length;
        curvesPtr.ref.blue.points = bluePts;
        curvesPtr.ref.blue.pointCount = curves.blue.length;
      }

      final status = _processPipeline(
        srcBuf,
        dstBuf,
        pipelineParams,
        curvesPtr,
      );
      if (status != LumaFixStatusCode.success) {
        throw StateError(
          'lumafix_process_pipeline_rgba8 failed with code $status: ${getStatusString(status)}',
        );
      }

      final resultView = dstDataPtr.asTypedList(totalBytes);
      if (inPlace) {
        rgbaBytes.setRange(0, totalBytes, resultView);
        return rgbaBytes;
      } else {
        final outList = Uint8List(totalBytes);
        outList.setRange(0, totalBytes, resultView);
        return outList;
      }
    } finally {
      if (rgbPts.address != 0) calloc.free(rgbPts);
      if (redPts.address != 0) calloc.free(redPts);
      if (greenPts.address != 0) calloc.free(greenPts);
      if (bluePts.address != 0) calloc.free(bluePts);
      if (curvesPtr.address != 0) calloc.free(curvesPtr);

      calloc.free(pipelineParams);
      if (!inPlace) {
        calloc.free(dstBuf);
        calloc.free(dstDataPtr);
      }
      calloc.free(srcBuf);
      calloc.free(srcDataPtr);
    }
  }

  /// Segments human subject(s) from [rgbaBytes] and returns an 8-bit alpha mask of size [outWidth]x[outHeight].
  ///
  /// On macOS/iOS: Hardware-accelerated Apple Vision Neural Engine.
  /// On other platforms: Portable on-device skin-tone chrominance, spatial saliency, and boundary refinement.
  Uint8List segmentPersonRgba8({
    required Uint8List rgbaBytes,
    required int width,
    required int height,
    int? outWidth,
    int? outHeight,
  }) {
    if (width <= 0 || height <= 0 || width > 65536 || height > 65536) {
      throw ArgumentError(
        'Invalid image dimensions for person segmentation: ${width}x$height',
      );
    }
    final outW = outWidth ?? width;
    final outH = outHeight ?? height;
    final totalSrcBytes = width * height * 4;
    final totalMaskBytes = outW * outH;

    final srcBuf = calloc<LumaFixImageBuffer>();
    final srcDataPtr = calloc<ffi.Uint8>(totalSrcBytes);
    final maskDataPtr = calloc<ffi.Uint8>(totalMaskBytes);

    try {
      srcDataPtr.asTypedList(totalSrcBytes).setRange(0, totalSrcBytes, rgbaBytes);
      srcBuf.ref.data = srcDataPtr;
      srcBuf.ref.width = width;
      srcBuf.ref.height = height;
      srcBuf.ref.strideBytes = width * 4;
      srcBuf.ref.format = LumaFixPixelFormat.rgba8888;

      final status = _segmentPerson(srcBuf, maskDataPtr, outW, outH);
      if (status != LumaFixStatusCode.success) {
        throw StateError(
          'lumafix_segment_person_rgba8 failed with code $status: ${getStatusString(status)}',
        );
      }

      final outList = Uint8List(totalMaskBytes);
      outList.setRange(0, totalMaskBytes, maskDataPtr.asTypedList(totalMaskBytes));
      return outList;
    } finally {
      calloc.free(maskDataPtr);
      calloc.free(srcBuf);
      calloc.free(srcDataPtr);
    }
  }

  /// Creates a persistent native render session for [rgbaBytes] ([width]x[height]).
  /// Caller must call [NativeRenderSession.dispose] when done.
  NativeRenderSession createSession({
    required Uint8List rgbaBytes,
    required int width,
    required int height,
    int numChannels = 4,
  }) {
    if (width <= 0 || height <= 0 || width > 65536 || height > 65536) {
      throw ArgumentError('Invalid image dimensions: ${width}x$height');
    }
    if (numChannels != 3 && numChannels != 4) {
      throw ArgumentError('Only 3 or 4 channels supported: $numChannels');
    }
    final totalBytes = width * height * numChannels;
    if (rgbaBytes.lengthInBytes < totalBytes) {
      throw ArgumentError('Input byte array too small for ${width}x$height');
    }

    final srcDataPtr = calloc<ffi.Uint8>(totalBytes);
    final srcBuf = calloc<LumaFixImageBuffer>();
    final outSessionPtr = calloc<ffi.Pointer<LumaFixSessionOpaque>>();
    try {
      srcDataPtr.asTypedList(totalBytes).setRange(0, totalBytes, rgbaBytes);
      srcBuf.ref.data = srcDataPtr;
      srcBuf.ref.width = width;
      srcBuf.ref.height = height;
      srcBuf.ref.strideBytes = width * numChannels;
      srcBuf.ref.format = (numChannels == 3)
          ? LumaFixPixelFormat.rgb888
          : LumaFixPixelFormat.rgba8888;

      final st = _sessionCreate(srcBuf, outSessionPtr);
      if (st != LumaFixStatusCode.success || outSessionPtr.value.address == 0) {
        throw StateError(
          'lumafix_session_create failed with code $st: ${getStatusString(st)}',
        );
      }
      return NativeRenderSession._(
        this,
        outSessionPtr.value,
        width,
        height,
        numChannels,
      );
    } finally {
      calloc.free(outSessionPtr);
      calloc.free(srcBuf);
      calloc.free(srcDataPtr);
    }
  }

  /// Transforms [rgbaBytes] according to [geometry] (rotation, straighten, flips, crop).
  ({Uint8List bytes, int width, int height}) transformGeometryRgba8({
    required Uint8List rgbaBytes,
    required int width,
    required int height,
    required GeometryAdjustments geometry,
    int numChannels = 4,
  }) {
    if (geometry.isIdentity) {
      return (bytes: Uint8List.fromList(rgbaBytes), width: width, height: height);
    }
    final format = (numChannels == 3)
        ? LumaFixPixelFormat.rgb888
        : LumaFixPixelFormat.rgba8888;
    final geoParams = calloc<LumaFixGeometryParameters>();
    final outWPtr = calloc<ffi.Int32>();
    final outHPtr = calloc<ffi.Int32>();
    final srcBuf = calloc<LumaFixImageBuffer>();
    final dstBuf = calloc<LumaFixImageBuffer>();
    final srcBytes = width * height * numChannels;
    final srcDataPtr = calloc<ffi.Uint8>(srcBytes);
    ffi.Pointer<ffi.Uint8> dstDataPtr = ffi.Pointer.fromAddress(0);

    try {
      geoParams.ref.rotationQuarterTurns = geometry.rotationQuarterTurns;
      geoParams.ref.rotationAngle = geometry.rotationAngle;
      geoParams.ref.flipHorizontal = geometry.flipHorizontal ? 1 : 0;
      geoParams.ref.flipVertical = geometry.flipVertical ? 1 : 0;
      geoParams.ref.cropLeft = geometry.cropLeft;
      geoParams.ref.cropTop = geometry.cropTop;
      geoParams.ref.cropRight = geometry.cropRight;
      geoParams.ref.cropBottom = geometry.cropBottom;

      final dimSt = _computeGeometryDims(
        width,
        height,
        geoParams,
        outWPtr,
        outHPtr,
      );
      if (dimSt != LumaFixStatusCode.success) {
        throw StateError('lumafix_compute_geometry_dimensions failed: $dimSt');
      }
      final outW = outWPtr.value;
      final outH = outHPtr.value;
      final dstBytes = outW * outH * numChannels;
      dstDataPtr = calloc<ffi.Uint8>(dstBytes);

      srcDataPtr.asTypedList(srcBytes).setRange(0, srcBytes, rgbaBytes);
      srcBuf.ref.data = srcDataPtr;
      srcBuf.ref.width = width;
      srcBuf.ref.height = height;
      srcBuf.ref.strideBytes = width * numChannels;
      srcBuf.ref.format = format;

      dstBuf.ref.data = dstDataPtr;
      dstBuf.ref.width = outW;
      dstBuf.ref.height = outH;
      dstBuf.ref.strideBytes = outW * numChannels;
      dstBuf.ref.format = format;

      final st = _transformGeometry(srcBuf, dstBuf, geoParams);
      if (st != LumaFixStatusCode.success) {
        throw StateError('lumafix_transform_geometry_rgba8 failed: $st');
      }

      final outList = Uint8List(dstBytes);
      outList.setRange(0, dstBytes, dstDataPtr.asTypedList(dstBytes));
      return (bytes: outList, width: outW, height: outH);
    } finally {
      if (dstDataPtr.address != 0) calloc.free(dstDataPtr);
      calloc.free(srcDataPtr);
      calloc.free(dstBuf);
      calloc.free(srcBuf);
      calloc.free(outHPtr);
      calloc.free(outWPtr);
      calloc.free(geoParams);
    }
  }

  /// Resizes [rgbaBytes] from [srcWidth]x[srcHeight] to [dstWidth]x[dstHeight].
  Uint8List resizeRgba8({
    required Uint8List rgbaBytes,
    required int srcWidth,
    required int srcHeight,
    required int dstWidth,
    required int dstHeight,
    int numChannels = 4,
  }) {
    final format = (numChannels == 3)
        ? LumaFixPixelFormat.rgb888
        : LumaFixPixelFormat.rgba8888;
    final srcBytes = srcWidth * srcHeight * numChannels;
    final dstBytes = dstWidth * dstHeight * numChannels;
    final srcDataPtr = calloc<ffi.Uint8>(srcBytes);
    final dstDataPtr = calloc<ffi.Uint8>(dstBytes);
    final srcBuf = calloc<LumaFixImageBuffer>();
    final dstBuf = calloc<LumaFixImageBuffer>();

    try {
      srcDataPtr.asTypedList(srcBytes).setRange(0, srcBytes, rgbaBytes);
      srcBuf.ref.data = srcDataPtr;
      srcBuf.ref.width = srcWidth;
      srcBuf.ref.height = srcHeight;
      srcBuf.ref.strideBytes = srcWidth * numChannels;
      srcBuf.ref.format = format;

      dstBuf.ref.data = dstDataPtr;
      dstBuf.ref.width = dstWidth;
      dstBuf.ref.height = dstHeight;
      dstBuf.ref.strideBytes = dstWidth * numChannels;
      dstBuf.ref.format = format;

      final st = _resizeRgba8(srcBuf, dstBuf);
      if (st != LumaFixStatusCode.success) {
        throw StateError('lumafix_resize_rgba8 failed: $st');
      }
      final outList = Uint8List(dstBytes);
      outList.setRange(0, dstBytes, dstDataPtr.asTypedList(dstBytes));
      return outList;
    } finally {
      calloc.free(dstBuf);
      calloc.free(srcBuf);
      calloc.free(dstDataPtr);
      calloc.free(srcDataPtr);
    }
  }

  /// Applies portrait retouching (blemish heal, bilateral skin smooth, brighten).
  Uint8List processPortraitRgba8({
    required Uint8List rgbaBytes,
    required int width,
    required int height,
    required PortraitAdjustments portrait,
    bool inPlace = false,
    int numChannels = 4,
  }) {
    final totalBytes = width * height * numChannels;
    final format = (numChannels == 3)
        ? LumaFixPixelFormat.rgb888
        : LumaFixPixelFormat.rgba8888;
    final dataPtr = calloc<ffi.Uint8>(totalBytes);
    final buf = calloc<LumaFixImageBuffer>();
    final pParams = calloc<LumaFixPortraitParameters>();
    ffi.Pointer<LumaFixBlemishSpot> spotsPtr = ffi.Pointer.fromAddress(0);

    try {
      dataPtr.asTypedList(totalBytes).setRange(0, totalBytes, rgbaBytes);
      buf.ref.data = dataPtr;
      buf.ref.width = width;
      buf.ref.height = height;
      buf.ref.strideBytes = width * numChannels;
      buf.ref.format = format;

      pParams.ref.skinSmooth = portrait.skinSmooth;
      pParams.ref.skinBrighten = portrait.skinBrighten;
      pParams.ref.blemishCount = portrait.blemishes.length;

      if (portrait.blemishes.isNotEmpty) {
        spotsPtr = calloc<LumaFixBlemishSpot>(portrait.blemishes.length);
        for (int i = 0; i < portrait.blemishes.length; i++) {
          spotsPtr[i].x = portrait.blemishes[i].x;
          spotsPtr[i].y = portrait.blemishes[i].y;
          spotsPtr[i].radius = portrait.blemishes[i].radius;
        }
      }
      pParams.ref.blemishes = spotsPtr;

      final st = _processPortrait(buf, buf, pParams);
      if (st != LumaFixStatusCode.success) {
        throw StateError('lumafix_process_portrait_rgba8 failed: $st');
      }

      final view = dataPtr.asTypedList(totalBytes);
      if (inPlace) {
        rgbaBytes.setRange(0, totalBytes, view);
        return rgbaBytes;
      }
      final outList = Uint8List(totalBytes);
      outList.setRange(0, totalBytes, view);
      return outList;
    } finally {
      if (spotsPtr.address != 0) calloc.free(spotsPtr);
      calloc.free(pParams);
      calloc.free(buf);
      calloc.free(dataPtr);
    }
  }

  /// Paints a brush/erase stroke segment into an 8-bit grayscale mask [buffer] in-place.
  void paintBrushStrokeU8({
    required Uint8List buffer,
    required int width,
    required int height,
    required double x0,
    required double y0,
    required double x1,
    required double y1,
    required double radius,
    required double hardness,
    required double opacity,
    required bool isErase,
  }) {
    final total = width * height;
    final ptr = calloc<ffi.Uint8>(total);
    try {
      ptr.asTypedList(total).setRange(0, total, buffer);
      final st = _paintBrushStroke(
        ptr,
        width,
        height,
        x0,
        y0,
        x1,
        y1,
        radius,
        hardness,
        opacity,
        isErase ? 1 : 0,
      );
      if (st != LumaFixStatusCode.success) {
        throw StateError('lumafix_paint_brush_stroke_u8 failed: $st');
      }
      buffer.setRange(0, total, ptr.asTypedList(total));
    } finally {
      calloc.free(ptr);
    }
  }

  /// Applies selective masks (brush, subject, linear, radial) and optional rubylith overlay.
  Uint8List applyMasksRgba8({
    required Uint8List rgbaBytes,
    required int width,
    required int height,
    required List<SelectiveMask> masks,
    bool showOverlay = false,
    bool inPlace = false,
    int numChannels = 4,
  }) {
    if (masks.isEmpty) {
      return inPlace ? rgbaBytes : Uint8List.fromList(rgbaBytes);
    }

    final totalBytes = width * height * numChannels;
    final format = (numChannels == 3)
        ? LumaFixPixelFormat.rgb888
        : LumaFixPixelFormat.rgba8888;
    final dataPtr = calloc<ffi.Uint8>(totalBytes);
    final buf = calloc<LumaFixImageBuffer>();
    final maskDescs = calloc<LumaFixMaskDescriptor>(masks.length);
    final allocatedMaskBuffers = <ffi.Pointer<ffi.Uint8>>[];

    try {
      dataPtr.asTypedList(totalBytes).setRange(0, totalBytes, rgbaBytes);
      buf.ref.data = dataPtr;
      buf.ref.width = width;
      buf.ref.height = height;
      buf.ref.strideBytes = width * numChannels;
      buf.ref.format = format;

      for (int i = 0; i < masks.length; i++) {
        final m = masks[i];
        maskDescs[i].type = m.type.index;
        maskDescs[i].inverted = m.inverted ? 1 : 0;
        maskDescs[i].isVisible = m.isVisible ? 1 : 0;
        maskDescs[i].opacity = m.opacity;
        maskDescs[i].density = m.density;

        if (m.maskBytes != null &&
            m.maskBytes!.isNotEmpty &&
            m.maskWidth != null &&
            m.maskHeight != null) {
          final mPtr = calloc<ffi.Uint8>(m.maskBytes!.length);
          mPtr.asTypedList(m.maskBytes!.length).setRange(0, m.maskBytes!.length, m.maskBytes!);
          allocatedMaskBuffers.add(mPtr);
          maskDescs[i].maskBytes = mPtr;
          maskDescs[i].maskWidth = m.maskWidth!;
          maskDescs[i].maskHeight = m.maskHeight!;
        } else {
          maskDescs[i].maskBytes = ffi.Pointer.fromAddress(0);
          maskDescs[i].maskWidth = 0;
          maskDescs[i].maskHeight = 0;
        }

        maskDescs[i].linearStartX = m.linearData.startX;
        maskDescs[i].linearStartY = m.linearData.startY;
        maskDescs[i].linearEndX = m.linearData.endX;
        maskDescs[i].linearEndY = m.linearData.endY;

        maskDescs[i].radialCenterX = m.radialData.centerX;
        maskDescs[i].radialCenterY = m.radialData.centerY;
        maskDescs[i].radialRadiusX = m.radialData.radiusX;
        maskDescs[i].radialRadiusY = m.radialData.radiusY;
        maskDescs[i].radialFeather = m.radialData.feather;

        final adj = m.adjustments;
        maskDescs[i].adjustments.exposure = adj.exposure;
        maskDescs[i].adjustments.brightness = adj.brightness;
        maskDescs[i].adjustments.contrast = adj.contrast;
        maskDescs[i].adjustments.highlights = adj.highlights;
        maskDescs[i].adjustments.shadows = adj.shadows;
        maskDescs[i].adjustments.whites = adj.whites;
        maskDescs[i].adjustments.blacks = adj.blacks;
        maskDescs[i].adjustments.warmth = adj.warmth;
        maskDescs[i].adjustments.tint = adj.tint;
        maskDescs[i].adjustments.saturation = adj.saturation;
        maskDescs[i].adjustments.vibrance = adj.vibrance;
        maskDescs[i].adjustments.clarity = adj.clarity;
        maskDescs[i].adjustments.texture = adj.texture;
        maskDescs[i].adjustments.dehaze = adj.dehaze;

        _copyHslBand(maskDescs[i].adjustments.hsl.red, adj.hsl.red);
        _copyHslBand(maskDescs[i].adjustments.hsl.orange, adj.hsl.orange);
        _copyHslBand(maskDescs[i].adjustments.hsl.yellow, adj.hsl.yellow);
        _copyHslBand(maskDescs[i].adjustments.hsl.green, adj.hsl.green);
        _copyHslBand(maskDescs[i].adjustments.hsl.aqua, adj.hsl.aqua);
        _copyHslBand(maskDescs[i].adjustments.hsl.blue, adj.hsl.blue);
        _copyHslBand(maskDescs[i].adjustments.hsl.purple, adj.hsl.purple);
        _copyHslBand(maskDescs[i].adjustments.hsl.magenta, adj.hsl.magenta);
      }

      final st = _applyMasks(
        buf,
        buf,
        maskDescs,
        masks.length,
        showOverlay ? 1 : 0,
      );
      if (st != LumaFixStatusCode.success) {
        throw StateError('lumafix_apply_masks_rgba8 failed: $st');
      }

      final view = dataPtr.asTypedList(totalBytes);
      if (inPlace) {
        rgbaBytes.setRange(0, totalBytes, view);
        return rgbaBytes;
      }
      final outList = Uint8List(totalBytes);
      outList.setRange(0, totalBytes, view);
      return outList;
    } finally {
      for (final ptr in allocatedMaskBuffers) {
        calloc.free(ptr);
      }
      calloc.free(maskDescs);
      calloc.free(buf);
      calloc.free(dataPtr);
    }
  }

  /// Computes 256-bin R, G, B, and Luminance histograms natively.
  ({Uint32List r, Uint32List g, Uint32List b, Uint32List luma})
  computeHistogramRgba8({
    required Uint8List rgbaBytes,
    required int width,
    required int height,
    int numChannels = 4,
  }) {
    final totalBytes = width * height * numChannels;
    final format = (numChannels == 3)
        ? LumaFixPixelFormat.rgb888
        : LumaFixPixelFormat.rgba8888;
    final dataPtr = calloc<ffi.Uint8>(totalBytes);
    final buf = calloc<LumaFixImageBuffer>();
    final rPtr = calloc<ffi.Uint32>(256);
    final gPtr = calloc<ffi.Uint32>(256);
    final bPtr = calloc<ffi.Uint32>(256);
    final lPtr = calloc<ffi.Uint32>(256);

    try {
      dataPtr.asTypedList(totalBytes).setRange(0, totalBytes, rgbaBytes);
      buf.ref.data = dataPtr;
      buf.ref.width = width;
      buf.ref.height = height;
      buf.ref.strideBytes = width * numChannels;
      buf.ref.format = format;

      final st = _computeHistogram(buf, rPtr, gPtr, bPtr, lPtr);
      if (st != LumaFixStatusCode.success) {
        throw StateError('lumafix_compute_histogram_rgba8 failed: $st');
      }

      return (
        r: Uint32List.fromList(rPtr.asTypedList(256)),
        g: Uint32List.fromList(gPtr.asTypedList(256)),
        b: Uint32List.fromList(bPtr.asTypedList(256)),
        luma: Uint32List.fromList(lPtr.asTypedList(256)),
      );
    } finally {
      calloc.free(lPtr);
      calloc.free(bPtr);
      calloc.free(gPtr);
      calloc.free(rPtr);
      calloc.free(buf);
      calloc.free(dataPtr);
    }
  }

  static void fillPipelineParameters(
    LumaFixPipelineParameters dst,
    EditState state,
  ) {
    final t = state.tune;
    dst.tone.exposure = t.exposure;
    dst.tone.contrast = t.contrast;
    dst.tone.saturation = t.saturation;
    dst.tone.brightness = t.brightness;
    dst.tone.warmth = t.warmth;
    dst.tone.tint = t.tint;
    dst.tone.highlights = t.highlights;
    dst.tone.shadows = t.shadows;
    dst.tone.whites = t.whites;
    dst.tone.blacks = t.blacks;
    dst.tone.ambiance = t.ambiance;

    dst.vibrance = t.vibrance;
    dst.clarity = t.clarity;

    final hsl = state.hsl;
    _copyHslBand(dst.hsl.red, hsl.red);
    _copyHslBand(dst.hsl.orange, hsl.orange);
    _copyHslBand(dst.hsl.yellow, hsl.yellow);
    _copyHslBand(dst.hsl.green, hsl.green);
    _copyHslBand(dst.hsl.aqua, hsl.aqua);
    _copyHslBand(dst.hsl.blue, hsl.blue);
    _copyHslBand(dst.hsl.purple, hsl.purple);
    _copyHslBand(dst.hsl.magenta, hsl.magenta);

    final e = state.effects;
    dst.effects.bwMode = e.bwMode ? 1 : 0;
    dst.effects.grain = e.grain;
    dst.effects.vintage = e.vintage;
    dst.effects.drama = e.drama;
    dst.effects.bloom = e.bloom;
    dst.effects.glow = e.glow;
    dst.effects.chromaticAberration = e.chromaticAberration;
    dst.effects.lensBlur = e.lensBlur;

    final v = state.vignette;
    dst.vignette.amount = v.amount;
    dst.vignette.radius = v.radius;
    dst.vignette.feather = v.feather;
    dst.vignette.centerX = v.centerX;
    dst.vignette.centerY = v.centerY;

    dst.structure = state.details.structure;
    dst.sharpening = state.details.sharpening;
  }
}

/// Safe Dart wrapper around an opaque native `LumaFixSession` handle.
/// Eliminates per-frame source copies and intermediate native heap allocations.
class NativeRenderSession {
  final LumaFixNativeEngine _engine;
  ffi.Pointer<LumaFixSessionOpaque> _handle;
  int _width;
  int _height;
  int _numChannels;
  bool _disposed = false;

  // Reusable small parameter structs owned by this session
  final ffi.Pointer<LumaFixPipelineParameters> _paramsPtr =
      calloc<LumaFixPipelineParameters>();
  final ffi.Pointer<LumaFixImageBuffer> _outViewPtr =
      calloc<LumaFixImageBuffer>();

  NativeRenderSession._(
    this._engine,
    this._handle,
    this._width,
    this._height,
    this._numChannels,
  );

  bool get isDisposed => _disposed;
  int get width => _width;
  int get height => _height;
  int get numChannels => _numChannels;
  int get rawHandleAddress => _handle.address;

  void _ensureNotDisposed() {
    if (_disposed || _handle.address == 0) {
      throw StateError('NativeRenderSession has been disposed');
    }
  }

  /// Replaces the source image in the native session.
  void updateSource({
    required Uint8List rgbaBytes,
    required int width,
    required int height,
    int numChannels = 4,
  }) {
    _ensureNotDisposed();
    final totalBytes = width * height * numChannels;
    if (rgbaBytes.lengthInBytes < totalBytes) {
      throw ArgumentError('Input byte array too small for ${width}x$height');
    }
    final srcDataPtr = calloc<ffi.Uint8>(totalBytes);
    final srcBuf = calloc<LumaFixImageBuffer>();
    try {
      srcDataPtr.asTypedList(totalBytes).setRange(0, totalBytes, rgbaBytes);
      srcBuf.ref.data = srcDataPtr;
      srcBuf.ref.width = width;
      srcBuf.ref.height = height;
      srcBuf.ref.strideBytes = width * numChannels;
      srcBuf.ref.format = (numChannels == 3)
          ? LumaFixPixelFormat.rgb888
          : LumaFixPixelFormat.rgba8888;
      final st = _engine._sessionUpdateSource(_handle, srcBuf);
      if (st != LumaFixStatusCode.success) {
        throw StateError(
          'lumafix_session_update_source failed with code $st: ${_engine.getStatusString(st)}',
        );
      }
      _width = width;
      _height = height;
      _numChannels = numChannels;
    } finally {
      calloc.free(srcBuf);
      calloc.free(srcDataPtr);
    }
  }

  /// Lock-free cancellation for any in-flight render with generation < [newGeneration].
  void cancel(int newGeneration) {
    if (_disposed || _handle.address == 0) return;
    _engine._sessionCancel(_handle, newGeneration);
  }

  /// Renders [state] for monotonic [generation]. Returns `null` if cancelled by a newer generation.
  Uint8List? render(EditState state, {required int generation}) {
    _ensureNotDisposed();
    LumaFixNativeEngine.fillPipelineParameters(_paramsPtr.ref, state);

    ffi.Pointer<LumaFixToneCurves> curvesPtr = ffi.Pointer.fromAddress(0);
    ffi.Pointer<LumaFixCurvePoint> rgbPts = ffi.Pointer.fromAddress(0);
    ffi.Pointer<LumaFixCurvePoint> redPts = ffi.Pointer.fromAddress(0);
    ffi.Pointer<LumaFixCurvePoint> greenPts = ffi.Pointer.fromAddress(0);
    ffi.Pointer<LumaFixCurvePoint> bluePts = ffi.Pointer.fromAddress(0);

    try {
      final curves = state.curves;
      if (!curves.isIdentity) {
        curvesPtr = calloc<LumaFixToneCurves>();
        rgbPts = LumaFixNativeEngine._allocateCurvePoints(curves.rgb);
        redPts = LumaFixNativeEngine._allocateCurvePoints(curves.red);
        greenPts = LumaFixNativeEngine._allocateCurvePoints(curves.green);
        bluePts = LumaFixNativeEngine._allocateCurvePoints(curves.blue);

        curvesPtr.ref.rgb.points = rgbPts;
        curvesPtr.ref.rgb.pointCount = curves.rgb.length;
        curvesPtr.ref.red.points = redPts;
        curvesPtr.ref.red.pointCount = curves.red.length;
        curvesPtr.ref.green.points = greenPts;
        curvesPtr.ref.green.pointCount = curves.green.length;
        curvesPtr.ref.blue.points = bluePts;
        curvesPtr.ref.blue.pointCount = curves.blue.length;
      }

      final st = _engine._sessionRender(
        _handle,
        _paramsPtr,
        curvesPtr,
        generation,
        _outViewPtr,
      );
      if (st == LumaFixStatusCode.cancelled) {
        return null;
      }
      if (st != LumaFixStatusCode.success) {
        throw StateError(
          'lumafix_session_render failed with code $st: ${_engine.getStatusString(st)}',
        );
      }

      final totalBytes = _width * _height * _numChannels;
      final outList = Uint8List(totalBytes);
      outList.setRange(0, totalBytes, _outViewPtr.ref.data.asTypedList(totalBytes));
      return outList;
    } finally {
      if (rgbPts.address != 0) calloc.free(rgbPts);
      if (redPts.address != 0) calloc.free(redPts);
      if (greenPts.address != 0) calloc.free(greenPts);
      if (bluePts.address != 0) calloc.free(bluePts);
      if (curvesPtr.address != 0) calloc.free(curvesPtr);
    }
  }

  /// Safely destroys the native session. Idempotent.
  void dispose() {
    if (_disposed) return;
    _disposed = true;
    if (_handle.address != 0) {
      _engine._sessionDestroy(_handle);
      _handle = ffi.Pointer.fromAddress(0);
    }
    calloc.free(_paramsPtr);
    calloc.free(_outViewPtr);
  }
}
