/// The C ABI from core/include/gexonet_core.h, in Dart terms.
///
/// Kept in one file so the boundary is reviewable: if a signature here drifts
/// from the header, that is a bug in this file and nowhere else.
library;

import 'dart:ffi';

typedef GxEventCallbackNative = Void Function(Pointer<Char> eventName,
    Pointer<Char> payloadJson, Pointer<Void> user);
typedef GxEventCallbackDart = void Function(
    Pointer<Char> eventName, Pointer<Char> payloadJson, Pointer<Void> user);

typedef GexonetAbiVersionNative = Uint32 Function();
typedef GexonetAbiVersionDart = int Function();

typedef GexonetStartNative = Int32 Function(Pointer<Char> configJson,
    Pointer<NativeFunction<GxEventCallbackNative>> cb, Pointer<Void> user,
    Pointer<Pointer<Char>> errorJson);
typedef GexonetStartDart = int Function(Pointer<Char> configJson,
    Pointer<NativeFunction<GxEventCallbackNative>> cb, Pointer<Void> user,
    Pointer<Pointer<Char>> errorJson);

typedef GexonetStopNative = Void Function();
typedef GexonetStopDart = void Function();

typedef GexonetRequestNative = Pointer<Char> Function(
    Pointer<Char> method, Pointer<Char> paramsJson);
typedef GexonetRequestDart = Pointer<Char> Function(
    Pointer<Char> method, Pointer<Char> paramsJson);

typedef GexonetFreeStringNative = Void Function(Pointer<Char> value);
typedef GexonetFreeStringDart = void Function(Pointer<Char> value);

/// The version this Dart side expects. A mismatch is refused, not interpreted.
const int expectedAbiVersion = 1;

/// The library name per platform. Windows only for now; the phone build will
/// implement NetworkCore in Dart and never load a library.
const String coreLibraryName = 'gexonet_core.dll';
