import 'dart:io';
import 'dart:typed_data';
import 'package:flutter_test/flutter_test.dart';
import 'package:image/image.dart' as img;
import 'package:lumafix/core/image_engine/image_pipeline.dart';
import 'package:lumafix/core/image_engine/mask_engine.dart';
import 'package:lumafix/core/image_engine/portrait_engine.dart';
import 'package:lumafix/core/models/edit_state.dart';
import 'package:lumafix/core/native_engine/lumafix_ffi.dart';
import 'package:lumafix/core/native_engine/native_preview_worker.dart';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  late LumaFixNativeEngine engine;

  setUpAll(() {
    const dylibPath = 'native/lumafix_core/build/liblumafix_core.dylib';
    expect(File(dylibPath).existsSync(), isTrue);
    LumaFixNativeEngine.tryLoad(customLibraryPath: dylibPath);
    engine = LumaFixNativeEngine.instance!;
  });

  tearDown(() {
    LumaFixNativeEngine.engineMode = EngineMode.auto;
  });

  tearDownAll(() async {
    await NativePreviewWorker.instance.dispose();
  });

  group('Stage D Native Geometry, Portrait, Masks & Histogram', () {
    test('Native geometry 90-deg rotation and crop preserves dimensions and pixels', () {
      const w = 20, h = 10;
      final src = Uint8List(w * h * 4);
      src[0] = 255;
      src[3] = 255;

      final res = engine.transformGeometryRgba8(
        rgbaBytes: src,
        width: w,
        height: h,
        geometry: const GeometryAdjustments(rotationQuarterTurns: 1),
      );
      expect(res.width, equals(10));
      expect(res.height, equals(20));
      // Top-left (0,0) rotated 90 CW -> (9, 0)
      expect(res.bytes[(9) * 4], equals(255));
      expect(res.bytes[(9) * 4 + 3], equals(255));
    });

    test('Native resize preserves corner pixels and alpha', () {
      const w = 16, h = 16;
      final src = Uint8List(w * h * 4);
      for (int i = 0; i < src.length; i += 4) {
        src[i] = 100;
        src[i + 1] = 150;
        src[i + 2] = 200;
        src[i + 3] = 180;
      }
      final out = engine.resizeRgba8(
        rgbaBytes: src,
        srcWidth: w,
        srcHeight: h,
        dstWidth: 32,
        dstHeight: 32,
      );
      expect(out.length, equals(32 * 32 * 4));
      expect(out[0], equals(100));
      expect(out[1], equals(150));
      expect(out[2], equals(200));
      expect(out[3], equals(180));
    });

    test('Native portrait retouching matches Dart PortraitEngine within 1 LSB on skin', () {
      const w = 32, h = 32;
      final dartImg = img.Image(width: w, height: h);
      final raw = Uint8List(w * h * 4);
      for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
          final r = 210 + ((x + y) % 2) * 8;
          const g = 150;
          const b = 120;
          dartImg.setPixelRgba(x, y, r, g, b, 255);
          final idx = (y * w + x) * 4;
          raw[idx] = r;
          raw[idx + 1] = g;
          raw[idx + 2] = b;
          raw[idx + 3] = 255;
        }
      }

      const portrait = PortraitAdjustments(skinSmooth: 60.0, skinBrighten: 20.0);
      PortraitEngine.applyPortrait(dartImg, portrait);
      final nativeOut = engine.processPortraitRgba8(
        rgbaBytes: raw,
        width: w,
        height: h,
        portrait: portrait,
      );

      int maxDiff = 0;
      for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
          final dp = dartImg.getPixel(x, y);
          final idx = (y * w + x) * 4;
          final dr = (dp.r.toInt() - nativeOut[idx]).abs();
          final dg = (dp.g.toInt() - nativeOut[idx + 1]).abs();
          final db = (dp.b.toInt() - nativeOut[idx + 2]).abs();
          if (dr > maxDiff) maxDiff = dr;
          if (dg > maxDiff) maxDiff = dg;
          if (db > maxDiff) maxDiff = db;
        }
      }
      expect(maxDiff, lessThanOrEqualTo(1));
    });

    test('Native selective mask + brush stroke matches Dart MaskEngine within 1 LSB', () {
      const w = 32, h = 32;
      final dartImg = img.Image(width: w, height: h);
      final raw = Uint8List(w * h * 4);
      for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
          dartImg.setPixelRgba(x, y, 100, 120, 140, 255);
          final idx = (y * w + x) * 4;
          raw[idx] = 100;
          raw[idx + 1] = 120;
          raw[idx + 2] = 140;
          raw[idx + 3] = 255;
        }
      }

      final brushBuf = Uint8List(w * h);
      MaskEngine.paintStrokeIntoBuffer(
        buffer: brushBuf,
        width: w,
        height: h,
        x0: 8,
        y0: 8,
        x1: 24,
        y1: 24,
        radius: 5,
        hardness: 0.5,
        opacity: 0.9,
        isErase: false,
      );

      final mask = SelectiveMask(
        id: 'm1',
        name: 'Brush',
        type: MaskType.brush,
        maskBytes: brushBuf,
        maskWidth: w,
        maskHeight: h,
        adjustments: const MaskToneAdjustments(
          exposure: 25.0,
          contrast: 15.0,
          warmth: 10.0,
        ),
      );

      MaskEngine.applyMasks(dartImg, [mask]);
      final nativeOut = engine.applyMasksRgba8(
        rgbaBytes: raw,
        width: w,
        height: h,
        masks: [mask],
      );

      int maxDiff = 0;
      for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
          final dp = dartImg.getPixel(x, y);
          final idx = (y * w + x) * 4;
          final dr = (dp.r.toInt() - nativeOut[idx]).abs();
          final dg = (dp.g.toInt() - nativeOut[idx + 1]).abs();
          final db = (dp.b.toInt() - nativeOut[idx + 2]).abs();
          if (dr > maxDiff) maxDiff = dr;
          if (dg > maxDiff) maxDiff = dg;
          if (db > maxDiff) maxDiff = db;
        }
      }
      expect(maxDiff, lessThanOrEqualTo(1));
    });

    test('Native histogram bin sums match pixel count', () {
      const w = 40, h = 30;
      final raw = Uint8List(w * h * 4);
      for (int i = 0; i < raw.length; i += 4) {
        raw[i] = (i * 3) % 256;
        raw[i + 1] = (i * 5) % 256;
        raw[i + 2] = (i * 7) % 256;
        raw[i + 3] = 255;
      }
      final hist = engine.computeHistogramRgba8(
        rgbaBytes: raw,
        width: w,
        height: h,
      );
      expect(hist.r.reduce((a, b) => a + b), equals(w * h));
      expect(hist.g.reduce((a, b) => a + b), equals(w * h));
      expect(hist.b.reduce((a, b) => a + b), equals(w * h));
      expect(hist.luma.reduce((a, b) => a + b), equals(w * h));
    });

    test('Full-resolution export with Geometry + Portrait + Masks succeeds in EngineMode.nativeOnly', () async {
      const w = 40, h = 30;
      final testImg = img.Image(width: w, height: h);
      for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
          testImg.setPixelRgba(x, y, 200, 145, 115, 255);
        }
      }
      final srcPng = Uint8List.fromList(img.encodePng(testImg));

      final state = EditState.identity().copyWith(
        geometry: const GeometryAdjustments(
          rotationQuarterTurns: 1,
          cropLeft: 0.1,
          cropTop: 0.1,
          cropRight: 0.9,
          cropBottom: 0.9,
        ),
        portrait: const PortraitAdjustments(skinSmooth: 40.0, skinBrighten: 15.0),
        tune: const TuneAdjustments(exposure: 15.0, vibrance: 20.0),
        masks: [
          SelectiveMask(
            id: 'rad1',
            name: 'Radial',
            type: MaskType.radialGradient,
            adjustments: const MaskToneAdjustments(exposure: 20.0),
          ),
        ],
      );

      LumaFixNativeEngine.engineMode = EngineMode.nativeOnly;
      final exported = await ImagePipeline.processImage(
        srcPng,
        state,
        outputPng: true,
      );
      final decoded = img.decodePng(exported);
      expect(decoded, isNotNull);
      expect(decoded!.width, greaterThan(0));
      expect(decoded.height, greaterThan(0));
    });
  });

  group('Legacy Vector-Only Brush Mask Compatibility & Fallback', () {
    test('1. Null maskBytes + nonempty brushPoints routes to Dart fallback and applies adjustment', () async {
      const w = 32, h = 32;
      final testImg = img.Image(width: w, height: h);
      for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
          testImg.setPixelRgba(x, y, 100, 100, 100, 255);
        }
      }
      final srcPng = Uint8List.fromList(img.encodePng(testImg));
      final rawRgba = testImg.convert(numChannels: 4).toUint8List();

      final legacyState = EditState.identity().copyWith(
        masks: [
          const SelectiveMask(
            id: 'legacy_brush',
            name: 'Legacy Brush',
            type: MaskType.brush,
            maskBytes: null,
            brushPoints: [MaskPoint(x: 0.5, y: 0.5, radius: 0.25, feather: 0.2)],
            adjustments: MaskToneAdjustments(exposure: 40.0),
          ),
        ],
      );

      expect(ImagePipeline.hasLegacyVectorBrushMask(legacyState), isTrue);
      expect(ImagePipeline.isNativeCompatible(legacyState), isFalse);

      // Preview routes to Dart fallback
      final frame = await ImagePipeline.renderPreviewFrame(
        previewBase: testImg,
        rawPreviewRgba8: rawRgba,
        state: legacyState,
      );
      expect(frame.isNative, isFalse);
      expect(frame.jpegBytes, isNotNull);
      frame.dispose();

      // Export routes to Dart fallback and actually brightens the center pixel
      final exported = await ImagePipeline.processImage(
        srcPng,
        legacyState,
        outputPng: true,
      );
      final outImg = img.decodePng(exported)!;
      expect(outImg.getPixel(16, 16).r, greaterThan(110));
      expect(outImg.getPixel(0, 0).r, equals(100));
    });

    test('2. Valid raster brush mask is native compatible and executes natively', () async {
      const w = 32, h = 32;
      final testImg = img.Image(width: w, height: h);
      for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
          testImg.setPixelRgba(x, y, 100, 100, 100, 255);
        }
      }
      final rawRgba = testImg.convert(numChannels: 4).toUint8List();
      final brushBuf = Uint8List(w * h);
      MaskEngine.paintStrokeIntoBuffer(
        buffer: brushBuf,
        width: w,
        height: h,
        x0: 8,
        y0: 16,
        x1: 24,
        y1: 16,
        radius: 5,
        hardness: 0.5,
        opacity: 1.0,
        isErase: false,
      );

      final rasterState = EditState.identity().copyWith(
        masks: [
          SelectiveMask(
            id: 'raster_brush',
            name: 'Raster Brush',
            type: MaskType.brush,
            maskBytes: brushBuf,
            maskWidth: w,
            maskHeight: h,
            adjustments: const MaskToneAdjustments(exposure: 30.0),
          ),
        ],
      );

      expect(ImagePipeline.hasLegacyVectorBrushMask(rasterState), isFalse);
      expect(ImagePipeline.isNativeCompatible(rasterState), isTrue);

      final frame = await ImagePipeline.renderPreviewFrame(
        previewBase: testImg,
        rawPreviewRgba8: rawRgba,
        state: rasterState,
      );
      expect(frame.isNative, isTrue);
      expect(frame.uiImage, isNotNull);
      frame.dispose();
    });

    test('3. Empty brush mask (null maskBytes, empty brushPoints) stays native and preserves pixels', () {
      final emptyBrushState = EditState.identity().copyWith(
        masks: [
          const SelectiveMask(
            id: 'empty_brush',
            name: 'Empty Brush',
            type: MaskType.brush,
            maskBytes: null,
            brushPoints: [],
            adjustments: MaskToneAdjustments(exposure: 30.0),
          ),
        ],
      );

      expect(ImagePipeline.hasLegacyVectorBrushMask(emptyBrushState), isFalse);
      expect(ImagePipeline.isNativeCompatible(emptyBrushState), isTrue);

      final raw = Uint8List(16 * 16 * 4)..fillRange(0, 16 * 16 * 4, 120);
      final out = engine.applyMasksRgba8(
        rgbaBytes: raw,
        width: 16,
        height: 16,
        masks: emptyBrushState.masks,
      );
      expect(out, equals(raw));
    });

    test('4 & 5. Mixed mask configurations select native vs Dart fallback accurately', () async {
      const w = 24, h = 24;
      final testImg = img.Image(width: w, height: h);
      for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
          testImg.setPixelRgba(x, y, 100, 110, 120, 255);
        }
      }
      final rawRgba = testImg.convert(numChannels: 4).toUint8List();
      final rasterBuf = Uint8List(w * h)..fillRange(0, w * h, 200);

      final mixedNativeState = EditState.identity().copyWith(
        masks: [
          SelectiveMask(
            id: 'r1',
            name: 'Raster',
            type: MaskType.brush,
            maskBytes: rasterBuf,
            maskWidth: w,
            maskHeight: h,
            adjustments: const MaskToneAdjustments(exposure: 10.0),
          ),
          const SelectiveMask(
            id: 'g1',
            name: 'Radial',
            type: MaskType.radialGradient,
            adjustments: MaskToneAdjustments(contrast: 15.0),
          ),
        ],
      );
      expect(ImagePipeline.isNativeCompatible(mixedNativeState), isTrue);
      final nativeFrame = await ImagePipeline.renderPreviewFrame(
        previewBase: testImg,
        rawPreviewRgba8: rawRgba,
        state: mixedNativeState,
      );
      expect(nativeFrame.isNative, isTrue);
      nativeFrame.dispose();

      final mixedLegacyState = mixedNativeState.copyWith(
        masks: [
          ...mixedNativeState.masks,
          const SelectiveMask(
            id: 'legacy2',
            name: 'Legacy',
            type: MaskType.brush,
            maskBytes: null,
            brushPoints: [MaskPoint(x: 0.5, y: 0.5)],
            adjustments: MaskToneAdjustments(exposure: 20.0),
          ),
        ],
      );
      expect(ImagePipeline.isNativeCompatible(mixedLegacyState), isFalse);
      final fallbackFrame = await ImagePipeline.renderPreviewFrame(
        previewBase: testImg,
        rawPreviewRgba8: rawRgba,
        state: mixedLegacyState,
      );
      expect(fallbackFrame.isNative, isFalse);
      fallbackFrame.dispose();
    });
  });
}
