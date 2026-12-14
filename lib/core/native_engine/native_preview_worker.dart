import 'dart:async';
import 'dart:ffi' as ffi;
import 'dart:isolate';
import 'dart:typed_data';
import '../models/edit_state.dart';
import 'lumafix_ffi.dart';

/// Thrown when an in-flight preview render is superseded and cancelled by a newer generation.
class PreviewRenderCancelledException implements Exception {
  const PreviewRenderCancelledException();

  @override
  String toString() => 'PreviewRenderCancelledException';
}

/// Persistent background isolate worker owning a native [NativeRenderSession].
///
/// Eliminates UI-thread blocking, per-frame isolate spawning, and redundant
/// Dart-to-C source buffer copies during interactive slider drags.
class NativePreviewWorker {
  static final NativePreviewWorker instance = NativePreviewWorker();

  Isolate? _isolate;
  SendPort? _workerSendPort;
  ReceivePort? _receivePort;
  Future<void>? _initFuture;

  int _generation = 0;
  int _rawSessionAddress = 0;
  Uint8List? _lastSourceIdentity;
  int _lastWidth = 0;
  int _lastHeight = 0;

  final Map<int, Completer<Uint8List?>> _pending = {};

  /// Lock-free cancellation helper bound once when the library is available.
  SessionCancelDart? _cancelFn;

  Future<void> _ensureStarted() async {
    if (_workerSendPort != null) return;
    if (_initFuture != null) return _initFuture;

    final completer = Completer<void>();
    _initFuture = completer.future;

    _receivePort = ReceivePort();
    final readyCompleter = Completer<SendPort>();

    _receivePort!.listen((message) {
      if (message is SendPort) {
        if (!readyCompleter.isCompleted) {
          readyCompleter.complete(message);
        }
        return;
      }
      if (message is _WorkerResponse) {
        if (message.sessionAddress != 0) {
          _rawSessionAddress = message.sessionAddress;
        }
        final c = _pending.remove(message.generation);
        if (c != null && !c.isCompleted) {
          if (message.error != null) {
            c.completeError(StateError(message.error!));
          } else {
            c.complete(message.rgbaBytes);
          }
        }
      }
    });

    _isolate = await Isolate.spawn(
      _workerEntry,
      _WorkerInit(
        replyPort: _receivePort!.sendPort,
        customLibraryPath: LumaFixNativeEngine.activeLibraryPath,
      ),
      debugName: 'LumaFixNativePreviewWorker',
    );

    _workerSendPort = await readyCompleter.future;
    completer.complete();
  }

  void _cancelNativeInFlight(int newGeneration) {
    final addr = _rawSessionAddress;
    if (addr == 0) return;
    try {
      _cancelFn ??= _lookupCancelFn();
      final fn = _cancelFn;
      if (fn != null) {
        fn(ffi.Pointer<LumaFixSessionOpaque>.fromAddress(addr), newGeneration);
      }
    } catch (_) {
      // Best-effort lock-free cancellation
    }
  }

  static SessionCancelDart? _lookupCancelFn() {
    if (!LumaFixNativeEngine.isAvailable) return null;
    try {
      final path = LumaFixNativeEngine.activeLibraryPath;
      final dylib = (path == 'process')
          ? ffi.DynamicLibrary.process()
          : ffi.DynamicLibrary.open(path ?? 'liblumafix_core.dylib');
      return dylib.lookupFunction<
        ffi.Int32 Function(ffi.Pointer<LumaFixSessionOpaque>, ffi.Uint64),
        int Function(ffi.Pointer<LumaFixSessionOpaque>, int)
      >('lumafix_session_cancel');
    } catch (_) {
      return null;
    }
  }

  /// Renders [state] on the background worker isolate using a persistent [NativeRenderSession].
  /// Returns `null` if cancelled by a newer [render] call.
  Future<Uint8List?> render({
    required Uint8List rgbaBytes,
    required int width,
    required int height,
    required EditState state,
  }) async {
    final gen = ++_generation;

    // Cancel any in-flight native render immediately (lock-free)
    _cancelNativeInFlight(gen);

    // Fail/cancel any older pending Dart futures cleanly
    final staleKeys = _pending.keys.where((k) => k < gen).toList();
    for (final k in staleKeys) {
      final old = _pending.remove(k);
      if (old != null && !old.isCompleted) {
        old.complete(null);
      }
    }

    await _ensureStarted();

    final sourceChanged =
        !identical(_lastSourceIdentity, rgbaBytes) ||
        _lastWidth != width ||
        _lastHeight != height;

    if (sourceChanged) {
      _lastSourceIdentity = rgbaBytes;
      _lastWidth = width;
      _lastHeight = height;
    }

    final completer = Completer<Uint8List?>();
    _pending[gen] = completer;

    _workerSendPort!.send(
      _WorkerRequest(
        generation: gen,
        state: state,
        sourceRgba: sourceChanged ? rgbaBytes : null,
        width: width,
        height: height,
      ),
    );

    return completer.future;
  }

  /// Disposes the worker isolate and its native session.
  Future<void> dispose() async {
    _cancelNativeInFlight(++_generation);
    for (final c in _pending.values) {
      if (!c.isCompleted) c.complete(null);
    }
    _pending.clear();

    _workerSendPort?.send(const _WorkerShutdown());
    _workerSendPort = null;
    _initFuture = null;
    _rawSessionAddress = 0;
    _lastSourceIdentity = null;

    _receivePort?.close();
    _receivePort = null;
    _isolate?.kill(priority: Isolate.immediate);
    _isolate = null;
  }
}

typedef SessionCancelDart =
    int Function(ffi.Pointer<LumaFixSessionOpaque>, int);

class _WorkerInit {
  final SendPort replyPort;
  final String? customLibraryPath;
  const _WorkerInit({required this.replyPort, this.customLibraryPath});
}

class _WorkerRequest {
  final int generation;
  final EditState state;
  final Uint8List? sourceRgba;
  final int width;
  final int height;
  const _WorkerRequest({
    required this.generation,
    required this.state,
    required this.sourceRgba,
    required this.width,
    required this.height,
  });
}

class _WorkerShutdown {
  const _WorkerShutdown();
}

class _WorkerResponse {
  final int generation;
  final Uint8List? rgbaBytes;
  final int sessionAddress;
  final String? error;
  const _WorkerResponse({
    required this.generation,
    this.rgbaBytes,
    this.sessionAddress = 0,
    this.error,
  });
}

void _workerEntry(_WorkerInit init) {
  final port = ReceivePort();
  init.replyPort.send(port.sendPort);

  LumaFixNativeEngine.tryLoad(customLibraryPath: init.customLibraryPath);
  NativeRenderSession? session;

  port.listen((message) {
    if (message is _WorkerShutdown) {
      session?.dispose();
      session = null;
      port.close();
      return;
    }

    if (message is _WorkerRequest) {
      final engine = LumaFixNativeEngine.instance;
      if (engine == null) {
        init.replyPort.send(
          _WorkerResponse(
            generation: message.generation,
            error: 'Native engine not loaded in preview worker',
          ),
        );
        return;
      }

      try {
        if (message.sourceRgba != null) {
          if (session == null) {
            session = engine.createSession(
              rgbaBytes: message.sourceRgba!,
              width: message.width,
              height: message.height,
            );
          } else {
            session!.updateSource(
              rgbaBytes: message.sourceRgba!,
              width: message.width,
              height: message.height,
            );
          }
        }

        if (session == null) {
          init.replyPort.send(
            _WorkerResponse(
              generation: message.generation,
              error: 'Preview session not initialized',
            ),
          );
          return;
        }

        final out = session!.render(
          message.state,
          generation: message.generation,
        );
        init.replyPort.send(
          _WorkerResponse(
            generation: message.generation,
            rgbaBytes: out,
            sessionAddress: session!.rawHandleAddress,
          ),
        );
      } catch (e) {
        init.replyPort.send(
          _WorkerResponse(
            generation: message.generation,
            sessionAddress: session?.rawHandleAddress ?? 0,
            error: e.toString(),
          ),
        );
      }
    }
  });
}
