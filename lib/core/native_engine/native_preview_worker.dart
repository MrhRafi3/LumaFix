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

  final Duration shutdownTimeout;

  NativePreviewWorker({
    this.shutdownTimeout = const Duration(milliseconds: 500),
  });

  Isolate? _isolate;
  SendPort? _workerSendPort;
  ReceivePort? _receivePort;
  Completer<SendPort?>? _readyCompleter;
  Future<void>? _initFuture;
  Future<void>? _disposeFuture;

  bool _isDisposing = false;
  bool _isDisposed = false;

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
    final readyCompleter = Completer<SendPort?>();
    _readyCompleter = readyCompleter;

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

    final sendPort = await readyCompleter.future;
    _readyCompleter = null;
    if (sendPort != null && !_isDisposing && !_isDisposed) {
      _workerSendPort = sendPort;
    }
    if (!completer.isCompleted) {
      completer.complete();
    }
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
  /// Returns `null` if cancelled by a newer [render] call or if shutdown begins mid-flight.
  /// Throws [StateError] if called after [dispose] has been initiated.
  Future<Uint8List?> render({
    required Uint8List rgbaBytes,
    required int width,
    required int height,
    required EditState state,
  }) async {
    if (_isDisposing || _isDisposed) {
      throw StateError('NativePreviewWorker has been disposed');
    }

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

    final completer = Completer<Uint8List?>();
    _pending[gen] = completer;

    await _ensureStarted();

    // If dispose() was called while _ensureStarted() was awaiting, abort safely.
    if (_isDisposing || _isDisposed || _workerSendPort == null) {
      _pending.remove(gen);
      if (!completer.isCompleted) {
        completer.complete(null);
      }
      return completer.future;
    }

    final sourceChanged =
        !identical(_lastSourceIdentity, rgbaBytes) ||
        _lastWidth != width ||
        _lastHeight != height;

    if (sourceChanged) {
      _lastSourceIdentity = rgbaBytes;
      _lastWidth = width;
      _lastHeight = height;
    }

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

  /// Gracefully disposes the worker isolate and its native session.
  ///
  /// Idempotent: concurrent or repeated calls await the same shutdown future.
  /// Waits up to [_shutdownTimeout] for the worker isolate to destroy its native
  /// `LumaFixSession` before falling back to `Isolate.kill`.
  Future<void> dispose() {
    if (_disposeFuture != null) return _disposeFuture!;
    _disposeFuture = _performDispose();
    return _disposeFuture!;
  }

  Future<void> _performDispose() async {
    if (_isDisposed) return;
    _isDisposing = true;

    _cancelNativeInFlight(++_generation);
    if (_readyCompleter != null && !_readyCompleter!.isCompleted) {
      _readyCompleter!.complete(null);
    }
    for (final c in _pending.values) {
      if (!c.isCompleted) c.complete(null);
    }
    _pending.clear();

    final sendPort = _workerSendPort;
    _workerSendPort = null;

    bool acknowledged = false;
    if (sendPort != null) {
      final ackPort = ReceivePort();
      try {
        sendPort.send(_WorkerShutdown(ackPort.sendPort));
        final ack = await ackPort.first.timeout(shutdownTimeout);
        acknowledged = (ack == true);
      } catch (_) {
        acknowledged = false;
      } finally {
        ackPort.close();
      }
    }

    _initFuture = null;
    _rawSessionAddress = 0;
    _lastSourceIdentity = null;

    _receivePort?.close();
    _receivePort = null;

    if (!acknowledged) {
      _isolate?.kill(priority: Isolate.immediate);
    }
    _isolate = null;
    _isDisposed = true;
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
  final SendPort ackPort;
  const _WorkerShutdown(this.ackPort);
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
  bool cleanedUp = false;

  port.listen((message) {
    if (message is _WorkerShutdown) {
      if (!cleanedUp) {
        cleanedUp = true;
        try {
          session?.dispose();
        } finally {
          session = null;
          port.close();
          message.ackPort.send(true);
        }
      }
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
