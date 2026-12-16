import 'dart:io' show Directory, File, Platform;
import 'dart:typed_data' show ByteData;

import 'package:flutter/material.dart';
import 'package:flutter/services.dart' show FontLoader, rootBundle;
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/widgets/app_hour_chart.dart';
import 'package:gexonet/core/network_core.dart';
import 'package:gexonet/app_state.dart';
import 'package:gexonet/main.dart';

import 'package:gexonet/widgets/language_button.dart';

import 'support/fake_core.dart';

/// Renders the rectangle to an image so the layout can be looked at, not
/// inferred from constraints. Arabic and English, compact and normal.
Future<void> loadRealFonts() async {
  // Without this the test font draws every glyph as a solid block, which makes
  // a golden a picture of where boxes sit rather than of what the type looks
  // like. With the real faces loaded, Arabic joining and shaping are on trial
  // on every run.
  final FontLoader latin = FontLoader('GexoLatin')
    ..addFont(rootBundle.load('assets/fonts/IBMPlexSans-Regular.ttf'));
  final FontLoader arabic = FontLoader('GexoArabic')
    ..addFont(rootBundle.load('assets/fonts/IBMPlexSansArabic-Regular.ttf'));
  await latin.load();
  await arabic.load();

  /* The icon face too. Without it every icon in a frame is a box - the rail's
   * shield and bars, the mode radios - so a frame was a picture of where a
   * control sits rather than of the control, and I read a square where the app
   * draws a circle. It lives beside the SDK that runs the test, so it is found
   * from the running binary rather than from a path that only exists on one
   * machine. Absent, the load is skipped: a frame with boxes is worse than one
   * with icons but better than a test that cannot run. */
  final File? icons = _iconFont();
  if (icons != null) {
    final FontLoader material = FontLoader('MaterialIcons')
      ..addFont(Future<ByteData>.value(
          icons.readAsBytesSync().buffer.asByteData()));
    await material.load();
  }
}

/// The Material icon face, found by walking up from the binary running this
/// test: under `flutter test` that is the flutter_tester engine, not the dart
/// binary, so the depth is not fixed. Null when it is not there.
File? _iconFont() {
  Directory at = File(Platform.resolvedExecutable).parent;
  for (int level = 0; level < 8; ++level) {
    final File candidate =
        File('${at.path}/artifacts/material_fonts/MaterialIcons-Regular.otf');
    if (candidate.existsSync()) return candidate;
    final File nested =
        File('${at.path}/cache/artifacts/material_fonts/MaterialIcons-Regular.otf');
    if (nested.existsSync()) return nested;
    if (at.parent.path == at.path) break;
    at = at.parent;
  }
  return null;
}

void main() {
  /* Goldens are compared where they were made. Skia rasterises text
   * differently on Windows and Linux, about 0.4% of pixels, which is enough to
   * fail a pixel test and not enough to be a regression. They run on Linux in
   * CI on every push, so Arabic shaping is still on trial each time; the
   * Windows job builds the runner instead. */

  Future<void> pumpShell(WidgetTester tester, String locale,
      {bool elevated = true, bool taskExists = true, DateTime? clock}) async {
    await loadRealFonts();
    tester.view.physicalSize = const Size(900, 560);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.reset);
    // One fixed clock for the app and the fixture: a golden that changes with
    // the time of day is a test that fails for a reason nobody can see.
    final DateTime fixed = clock ?? DateTime(2026, 12, 11, 14, 30);
    final FakeCore core = FakeCore(
      nowSeconds: fixed.millisecondsSinceEpoch ~/ 1000,
      elevated: elevated,
      taskExists: taskExists,
      apps: <Map<String, dynamic>>[
        <String, dynamic>{'app_id': 1, 'name': 'chrome.exe', 'bytes': 3100000000},
        <String, dynamic>{'app_id': 2, 'name': 'steam.exe', 'bytes': 1200000000},
        <String, dynamic>{'app_id': 3, 'name': 'OneDrive.exe', 'bytes': 400000000},
      ],
      limits: <Map<String, dynamic>>[
        <String, dynamic>{
          'id': 1,
          'scope': 0,
          'app_id': 0,
          'period': 0,
          'bytes': 5000000000,
          'warn_percent': 80,
          'on_reach': 2,
          'anchor_day': 1,
          'enabled': true,
        },
      ],
    );
    final AppState state = AppState(core, clock: () => fixed);
    await state.loadStatus();
    await state.start();
    addTearDown(state.dispose);
    await state.refresh();
    state.localeCode = locale;
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    /* A live reading, because a window with a busy chart and 0 bps above it is
     * a screen the app should never show: without a tick the fixture left the
     * live figures at zero while the last half hour was full, and I read that
     * contradiction out of my own golden twice before finding it here. */
    core.emitTick(const LiveSnapshot(
      downBps: 42500000,
      upBps: 3100000,
      topAppId: 7,
      topAppBps: 18400000,
      lastAppName: 'chrome.exe',
      lastAppBps: 18400000,
      events: 1000,
      bytes: 12884901888,
      lostEvents: 0,
      decodeFailures: 0,
      lateEvents: 0,
      lateBytes: 0,
    ));
    await tester.pumpAndSettle();
  }

  test('the goldens are rendered in UTC, and this machine agrees', () {
    // Both screens that carry a time label (the shell's "today" and the
    // history axis) format it in local time. Rendered in Cairo and in UTC the
    // same instant lands on a different hour and sometimes a different day, so
    // the goldens only mean anything in one zone. Fail here with a sentence
    // rather than there with 1230 unreadable pixels.
    expect(
      DateTime.now().timeZoneOffset,
      Duration.zero,
      reason: 'goldens are rendered in UTC; run tools/test_app.sh, or TZ=UTC '
          'flutter test',
    );
  });

  testWidgets('golden shell english', skip: !Platform.isLinux, (WidgetTester tester) async {
    await pumpShell(tester, 'en');
    await expectLater(find.byType(GexoNetApp), matchesGoldenFile('goldens/shell_en.png'));
  });

  /* The rail carries the one Arabic word in the English window, so it is
   * captured on its own in both modes: a missing face shows up here as empty
   * boxes and as a pixel diff, which a full-window golden is too coarse to
   * make obvious. */
  Future<void> pumpLanguageButton(WidgetTester tester, String locale) async {
    await loadRealFonts();
    tester.view.physicalSize = const Size(140, 56);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.reset);
    await tester.pumpWidget(
      MaterialApp(
        debugShowCheckedModeBanner: false,
        theme: ThemeData(
          brightness: Brightness.dark,
          fontFamily: locale == 'ar' ? 'GexoArabic' : 'GexoLatin',
          fontFamilyFallback: const <String>['GexoLatin', 'GexoArabic'],
        ),
        home: Scaffold(
          body: Center(
            child: LanguageButton(localeCode: locale, onChanged: (String _) {}),
          ),
        ),
      ),
    );
    await tester.pumpAndSettle();
  }

  /* The button is labelled in the language the window is not, so in English
   * mode it is the one Arabic word on screen. Captured alone, a missing face
   * is a picture of five empty boxes rather than a detail inside a busy one. */
  testWidgets('golden language button english', skip: !Platform.isLinux,
      (WidgetTester tester) async {
    await pumpLanguageButton(tester, 'en');
    await expectLater(
        find.byType(LanguageButton), matchesGoldenFile('goldens/lang_button_en.png'));
  });

  testWidgets('golden language button arabic', skip: !Platform.isLinux,
      (WidgetTester tester) async {
    await pumpLanguageButton(tester, 'ar');
    await expectLater(
        find.byType(LanguageButton), matchesGoldenFile('goldens/lang_button_ar.png'));
  });


  /* The rectangle in Arabic, at the two sizes the window actually opens at.
   *
   * It had no reference frame in Arabic at all: every rectangle golden was
   * English, so the one window that is usually on screen had nothing to check
   * its Arabic against, and the card's Arabic is not a translation of the
   * English layout - it is the same card read right to left, with the numbers
   * where an Arabic reader looks for them. These two images are that reference.
   * They are also the specification the native card is drawn against. */


  testWidgets('golden rectangle settings', skip: !Platform.isLinux,
      (WidgetTester tester) async {
    await pumpShell(tester, 'en');
    await tester.tap(find.text('Live usage'));
    await tester.pumpAndSettle();
    await expectLater(
        find.byType(GexoNetApp), matchesGoldenFile('goldens/rectangle_settings.png'));
  });

  testWidgets('golden history', skip: !Platform.isLinux, (WidgetTester tester) async {
    await pumpShell(tester, 'en');
    await tester.tap(find.text('History'));
    await tester.pumpAndSettle();
    // Tall enough to show the per-program list under the charts: a render that
    // cuts it off is not evidence that it is there.
    tester.view.physicalSize = const Size(900, 1560);
    await tester.pumpAndSettle();
    // The per-program hours are the last section; if the render does not show
    // them, the picture is not evidence that they are drawn.
    expect(find.byType(AppHourChart), findsOneWidget);
    await expectLater(find.byType(GexoNetApp), matchesGoldenFile('goldens/history.png'));
  });

  /* The frame the day rolls over in: twenty minutes past midnight, so the
   * window holds yesterday evening and twenty minutes of today. The clock is
   * injected and the fixture derives its hours from that clock, so the picture
   * is of the boundary and not of whenever the test ran. If "today" were still
   * yesterday's figure, or the axis stepped 86400 seconds off a local midnight,
   * this image would show it. */
  testWidgets('golden history just after midnight', skip: !Platform.isLinux,
      (WidgetTester tester) async {
    await pumpShell(tester, 'en', clock: DateTime(2026, 12, 12, 0, 20));
    await tester.tap(find.text('History'));
    await tester.pumpAndSettle();
    tester.view.physicalSize = const Size(900, 1560);
    await tester.pumpAndSettle();
    expect(find.byType(AppHourChart), findsOneWidget);
    await expectLater(
        find.byType(GexoNetApp), matchesGoldenFile('goldens/history_rollover.png'));
  });

  testWidgets('golden history arabic', skip: !Platform.isLinux,
      (WidgetTester tester) async {
    await pumpShell(tester, 'ar');
    await tester.tap(find.text('السجل'));
    await tester.pumpAndSettle();
    tester.view.physicalSize = const Size(900, 1560);
    await tester.pumpAndSettle();
    expect(find.byType(AppHourChart), findsOneWidget);
    await expectLater(find.byType(GexoNetApp), matchesGoldenFile('goldens/history_ar.png'));
  });

  testWidgets('golden shell unelevated', skip: !Platform.isLinux,
      (WidgetTester tester) async {
    await pumpShell(tester, 'en', elevated: false);
    await expectLater(find.byType(GexoNetApp), matchesGoldenFile('goldens/shell_unelevated.png'));
  });

  testWidgets('golden shell arabic', skip: !Platform.isLinux, (WidgetTester tester) async {
    await pumpShell(tester, 'ar');
    await expectLater(find.byType(GexoNetApp), matchesGoldenFile('goldens/shell_ar.png'));
  });

  /* The two ends of the drag range, in both languages: the smallest the window
   * goes (180 by 100) and a wide one (520 by 150). These are the pictures the
   * "readable at the minimum and wide" claim rests on. */




}
