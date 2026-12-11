/// The Windows implementation of NetworkCore: loads the native core and speaks
/// to it over the C ABI.
library;

import 'dart:async';
import 'dart:convert';
import 'dart:ffi';
import 'dart:io';

import 'package:ffi/ffi.dart';

import 'ffi_bindings.dart';
import 'network_core.dart';

class CoreException implements Exception {
  const CoreException(this.message);
  final String message;
  @override
  String toString() => 'CoreException: $message';
}

class WindowsFfiCore implements NetworkCore {
  WindowsFfiCore({String libraryPath = coreLibraryName}) : _libraryPath = libraryPath;

  final String _libraryPath;
  final StreamController<LiveSnapshot> _ticks = StreamController<LiveSnapshot>.broadcast();
  late final GexonetAbiVersionDart _abiVersion;
  late final GexonetStartDart _start;
  late final GexonetStopDart _stop;
  late final GexonetRequestDart _request;
  late final GexonetRequestDart _query;
  late final GexonetFreeStringDart _free;
  NativeCallable<GxEventCallbackNative>? _callback;
  bool _loaded = false;

  @override
  Stream<LiveSnapshot> get ticks => _ticks.stream;

  void _load() {
    if (_loaded) return;
    final DynamicLibrary lib = Platform.isWindows
        ? DynamicLibrary.open(_libraryPath)
        : DynamicLibrary.process();
    _abiVersion = lib.lookupFunction<GexonetAbiVersionNative, GexonetAbiVersionDart>(
        'gexonet_abi_version');
    final int version = _abiVersion();
    if (version != expectedAbiVersion) {
      throw CoreException('core ABI is $version, this app expects $expectedAbiVersion');
    }
    _start = lib.lookupFunction<GexonetStartNative, GexonetStartDart>('gexonet_start');
    _stop = lib.lookupFunction<GexonetStopNative, GexonetStopDart>('gexonet_stop');
    _request =
        lib.lookupFunction<GexonetRequestNative, GexonetRequestDart>('gexonet_request');
    _query = lib.lookupFunction<GexonetRequestNative, GexonetRequestDart>('gexonet_query');
    _free =
        lib.lookupFunction<GexonetFreeStringNative, GexonetFreeStringDart>('gexonet_free_string');
    _loaded = true;
  }

  @override
  Future<void> start() async {
    _load();
    if (_callback != null) return;
    // listener, not isolate-local: the core calls back from its own threads.
    _callback = NativeCallable<GxEventCallbackNative>.listener(_onEvent);
    final Pointer<Char> config = '{}'.toNativeUtf8().cast<Char>();
    final Pointer<Pointer<Char>> errorOut = calloc<Pointer<Char>>();
    try {
      final int rc = _start(config, _callback!.nativeFunction, nullptr, errorOut);
      if (rc != 0) {
        throw CoreException(_takeString(errorOut.value) ?? 'the core refused to start (code $rc)');
      }
    } finally {
      calloc.free(config);
      calloc.free(errorOut);
    }
  }

  @override
  Future<void> stop() async {
    if (!_loaded) return;
    _stop();
    _callback?.close();
    _callback = null;
  }

  void _onEvent(Pointer<Char> name, Pointer<Char> payload, Pointer<Void> user) {
    final String event = name.cast<Utf8>().toDartString();
    if (event != 'tick') return;
    final Map<String, dynamic> json = _decode(payload.cast<Utf8>().toDartString());
    if (!_ticks.isClosed) _ticks.add(LiveSnapshot.fromJson(json));
  }

  @override
  Future<LiveSnapshot> snapshot() async {
    _load();
    return LiveSnapshot.fromJson(await query('snapshot.live'));
  }

  @override
  Future<Map<String, dynamic>> query(String method,
      [Map<String, Object?> params = const {}]) async {
    _load();
    return _decode(_call(_query, method, params));
  }

  @override
  Future<Map<String, dynamic>> request(String method,
      [Map<String, Object?> params = const {}]) async {
    _load();
    return _decode(_call(_request, method, params));
  }

  String _call(GexonetRequestDart fn, String method, Map<String, Object?> params) {
    final Pointer<Char> methodPtr = method.toNativeUtf8().cast<Char>();
    final Pointer<Char> paramsPtr = jsonEncode(params).toNativeUtf8().cast<Char>();
    try {
      final Pointer<Char> result = fn(methodPtr, paramsPtr);
      if (result == nullptr) throw CoreException('$method returned nothing');
      try {
        return result.cast<Utf8>().toDartString();
      } finally {
        _free(result);
      }
    } finally {
      calloc.free(methodPtr);
      calloc.free(paramsPtr);
    }
  }

  Map<String, dynamic> _decode(String json) {
    final Object? decoded = jsonDecode(json);
    if (decoded is Map<String, dynamic>) return decoded;
    throw CoreException('expected a JSON object, got ${decoded.runtimeType}');
  }

  String? _takeString(Pointer<Char> value) {
    if (value == nullptr) return null;
    try {
      return value.cast<Utf8>().toDartString();
    } finally {
      _free(value);
    }
  }
}
