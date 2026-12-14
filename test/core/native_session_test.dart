import 'dart:io';
import 'dart:typed_data';
import 'package:flutter_test/flutter_test.dart';
import 'package:lumafix/core/models/edit_state.dart';
import 'package:lumafix/core/native_engine/lumafix_ffi.dart';
import 'package:lumafix/core/native_engine/native_preview_worker.dart';

void main() {
  late LumaFixNativeEngine engine;

  setUpAll(() {
    const dylibPath = 'native/lumafix_core/build/liblumafix_core.dylib';
    expect(File(dylibPath).existsSync(), isTrue);
    LumaFixNativeEngine.tryLoad(customLibraryPath: dylibPath);
    engine = LumaFixNativeEngine.instance!;
  });

  tearDownAll(() async {
    await NativePreviewWorker.instance.dispose();
  });

  group('NativeRenderSession Ownership & Safety', () {
    test('Repeated create and destroy (50 cycles) succeeds cleanly', () {
      const w = 64;
      const h = 64;
      final src = Uint8List(w * h * 4);
      for (int i = 0; i < src.length; i += 4) {
        src[i] = 120;
        src[i + 1] = 140;
        src[i + 2] = 160;
        src[i + 3] = 255;
      }

      for (int i = 0; i < 50; i++) {
        final session = engine.createSession(
          rgbaBytes: src,
          width: w,
          height: h,
        );
        final out = session.render(
          EditState.identity().copyWith(
            tune: const TuneAdjustments(exposure: 10.0),
          ),
          generation: i + 1,
        );
        expect(out, isNotNull);
        expect(out!.length, equals(src.length));
        session.dispose();
        session.dispose(); // Idempotent double-dispose must be safe
      }
    });

    test('Use-after-dispose throws StateError', () {
      final src = Uint8List(16 * 16 * 4)..fillRange(0, 16 * 16 * 4, 128);
      final session = engine.createSession(
        rgbaBytes: src,
        width: 16,
        height: 16,
      );
      session.dispose();
      expect(session.isDisposed, isTrue);
      expect(
        () => session.render(EditState.identity(), generation: 1),
        throwsStateError,
      );
      expect(
        () => session.updateSource(rgbaBytes: src, width: 16, height: 16),
        throwsStateError,
      );
    });

    test('Session render matches stateless processPipelineRgba8', () {
      const w = 48;
      const h = 32;
      final src = Uint8List(w * h * 4);
      for (int i = 0; i < src.length; i += 4) {
        src[i] = (i * 3) % 256;
        src[i + 1] = (i * 7) % 256;
        src[i + 2] = (i * 11) % 256;
        src[i + 3] = 255;
      }

      final state = EditState.identity().copyWith(
        tune: const TuneAdjustments(
          exposure: 20.0,
          contrast: 15.0,
          vibrance: 25.0,
          clarity: 15.0,
        ),
        vignette: const VignetteAdjustments(amount: -30.0),
      );

      final stateless = engine.processPipelineRgba8(
        rgbaBytes: src,
        width: w,
        height: h,
        state: state,
      );

      final session = engine.createSession(
        rgbaBytes: src,
        width: w,
        height: h,
      );
      try {
        final sessionOut = session.render(state, generation: 1);
        expect(sessionOut, equals(stateless));
      } finally {
        session.dispose();
      }
    });

    test('Generation cancellation returns null for stale generation', () {
      final src = Uint8List(32 * 32 * 4)..fillRange(0, 32 * 32 * 4, 100);
      final session = engine.createSession(
        rgbaBytes: src,
        width: 32,
        height: 32,
      );
      try {
        session.cancel(10);
        final stale = session.render(EditState.identity(), generation: 5);
        expect(stale, isNull);

        final current = session.render(EditState.identity(), generation: 10);
        expect(current, isNotNull);
      } finally {
        session.dispose();
      }
    });
  });

  group('NativePreviewWorker Background Execution', () {
    test('Concurrent rapid renders coalesce without stale output', () async {
      const w = 120;
      const h = 80;
      final src = Uint8List(w * h * 4);
      for (int i = 0; i < src.length; i += 4) {
        src[i] = 100;
        src[i + 1] = 100;
        src[i + 2] = 100;
        src[i + 3] = 255;
      }

      final futures = <Future<Uint8List?>>[];
      for (int i = 1; i <= 10; i++) {
        final state = EditState.identity().copyWith(
          tune: TuneAdjustments(exposure: i * 5.0),
        );
        futures.add(
          NativePreviewWorker.instance.render(
            rgbaBytes: src,
            width: w,
            height: h,
            state: state,
          ),
        );
      }

      final results = await Future.wait(futures);
      // The final request (exposure: +50.0) must always complete non-null
      final last = results.last;
      expect(last, isNotNull);
      expect(last![0], greaterThan(150));

      // Earlier requests were either cancelled (null) or completed before cancel
      for (int i = 0; i < results.length - 1; i++) {
        expect(results[i] == null || results[i]!.length == src.length, isTrue);
      }
    });
  });
}
