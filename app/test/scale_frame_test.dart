import 'dart:io' show Platform;

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/app_state.dart';
import 'package:gexonet/layout/window_floor.dart';
import 'package:gexonet/core/network_core.dart';
import 'package:gexonet/main.dart';

import 'support/fake_core.dart';

Future<void> loadRealFonts() async {
  final FontLoader latin = FontLoader('GexoLatin')
    ..addFont(rootBundle.load('assets/fonts/IBMPlexSans-Regular.ttf'));
  final FontLoader arabic = FontLoader('GexoArabic')
    ..addFont(rootBundle.load('assets/fonts/IBMPlexSansArabic-Regular.ttf'));
  await latin.load();
  await arabic.load();
}

void main() {
  /* Compared where it was made: Skia rasterises text differently on Windows and
   * Linux, which is enough to fail a pixel test and not enough to be a
   * regression. The same reason the goldens in golden_test.dart carry this
   * skip, and forgetting it here is what turned the Windows job red. */
  testWidgets('arabic at 225 percent, at the floor',
      skip: !Platform.isLinux, (WidgetTester tester) async {
    await loadRealFonts();
    const double scale = 2.25;
    tester.view.physicalSize = Size(windowFloorFor(scale).width, 900);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.reset);
    tester.platformDispatcher.textScaleFactorTestValue = scale;
    addTearDown(tester.platformDispatcher.clearTextScaleFactorTestValue);
    final FakeCore core = FakeCore(
      nowSeconds: DateTime(2026, 12, 11, 14, 30).millisecondsSinceEpoch ~/ 1000,
      apps: <Map<String, dynamic>>[
        /* The rows and the total have to be a state the app can produce: the
         * note is the screen's own subtraction, so a fixture whose rows are
         * larger than its total draws a note it would never draw in life. */
        <String, dynamic>{'app_id': 1, 'name': 'chrome.exe', 'bytes': 430000000},
        <String, dynamic>{'app_id': 2, 'name': 'steam.exe', 'bytes': 200000000},
      ],
    );
    /* The clock is pinned for the same reason the core's is: today's totals come
     * from a window that starts at local midnight, so a golden drawn against
     * the wall clock changes every time the day or the hour moves — which is
     * how this frame went red on CI at 0.24 percent. */
    final AppState state =
        AppState(core, clock: () => DateTime(2026, 12, 11, 14, 30));
    await state.loadStatus();
    await state.refresh();
    state.localeCode = 'ar';
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    await expectLater(find.byType(GexoNetApp), matchesGoldenFile('goldens/shell_ar_225.png'));
  });

  testWidgets('the dashboard says the meter stopped and shows what it could not name',
      skip: !Platform.isLinux,
      (WidgetTester tester) async {
    await loadRealFonts();
    tester.view.physicalSize = const Size(900, 560);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.reset);
    final FakeCore core = FakeCore(
      nowSeconds: DateTime(2026, 12, 11, 14, 30).millisecondsSinceEpoch ~/ 1000,
      apps: <Map<String, dynamic>>[
        <String, dynamic>{'app_id': 1, 'name': 'chrome.exe', 'bytes': 3100000000},
        <String, dynamic>{'app_id': 2, 'name': 'steam.exe', 'bytes': 1200000000},
      ],
    );
    final AppState state =
        AppState(core, clock: () => DateTime(2026, 12, 11, 14, 30));
    await state.loadStatus();
    await state.refresh();
    /* The card saw more than the meter could name. The dashboard shows the
     * card's figure and the difference under it. */
    state.snapshot = const LiveSnapshot(
      downBps: 0,
      upBps: 0,
      topAppId: 0,
      topAppBps: 0,
      events: 0,
      bytes: 0,
      lostEvents: 0,
      decodeFailures: 0,
      lateEvents: 0,
      lateBytes: 0,
      adapterDownBytes: 800000000,
      adapterUpBytes: 40000000,
      adapterUnattributedBytes: 210000000,
      etwEnded: true,
    );
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    await expectLater(find.byType(GexoNetApp),
        matchesGoldenFile('goldens/dashboard_unattributed_stopped.png'));
  });
}
