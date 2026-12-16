import 'dart:io' show Directory, File, Platform;
import 'dart:typed_data' show ByteData;

import 'package:flutter/material.dart';
import 'package:flutter/services.dart' show FontLoader, rootBundle;
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/chart/minute_buckets.dart';
import 'package:gexonet/widgets/app_hour_chart.dart';
import 'package:gexonet/core/network_core.dart';
import 'package:gexonet/app_state.dart';
import 'package:gexonet/main.dart';
import 'dart:convert';

import 'package:gexonet/l10n/app_localizations.dart';
import 'package:gexonet/widget_view.dart';
import 'package:gexonet/widgets/language_button.dart';
import 'package:gexonet/widgets/traffic_card.dart';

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
  const LiveSnapshot snapshot = LiveSnapshot(
    downBps: 42500000,
    upBps: 3100000,
    topAppId: 7,
    topAppBps: 18400000,
    // Named, so the goldens show the program line with a subject: a line
    // drawn without one is the defect this fixture used to hide.
    lastAppName: 'chrome.exe',
    lastAppBps: 18400000,
    events: 1000,
    bytes: 12884901888,
    lostEvents: 0,
    decodeFailures: 0,
    lateEvents: 0,
    lateBytes: 0,
  );

  List<TrafficBucket> buckets() => List<TrafficBucket>.generate(24, (int i) {
        final int wave = (i % 6) * 900000;
        return TrafficBucket(startSecond: i * 5, down: 1500000 + wave, up: 300000 + i * 20000);
      });

  Future<void> pump(WidgetTester tester, {required bool rtl, required bool compact, required double w, required double h}) {
    return tester.pumpWidget(
      MaterialApp(
        home: Directionality(
          textDirection: rtl ? TextDirection.rtl : TextDirection.ltr,
          child: Scaffold(
            backgroundColor: const Color(0xFF3A3F46),
            body: Center(
              child: SizedBox(
                width: w,
                height: h,
                child: TrafficCard(
                  buckets: buckets(),
                  snapshot: snapshot,
                  rtl: rtl,
                  compact: compact,
                  downLabel: rtl ? 'تنزيل' : 'Down',
                  upLabel: rtl ? 'رفع' : 'Up',
                  totalLabel: rtl ? 'اليوم' : 'Today',
                  peakLabel: rtl ? 'أسرع' : 'Fastest',
                  todayLabel: rtl ? 'اليوم' : 'Today',
                  todayDownBytes: 2600000000,
                  todayUpBytes: 400000000,
                ),
              ),
            ),
          ),
        ),
      ),
    );
  }

  /* Goldens are compared where they were made. Skia rasterises text
   * differently on Windows and Linux, about 0.4% of pixels, which is enough to
   * fail a pixel test and not enough to be a regression. They run on Linux in
   * CI on every push, so Arabic shaping is still on trial each time; the
   * Windows job builds the runner instead. */
  testWidgets('golden english normal', skip: !Platform.isLinux, (WidgetTester tester) async {
    await loadRealFonts();
    await pump(tester, rtl: false, compact: false, w: 320, h: 190);
    await expectLater(find.byType(TrafficCard), matchesGoldenFile('goldens/card_en.png'));
  });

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

  testWidgets('golden rectangle', skip: !Platform.isLinux, (WidgetTester tester) async {
    await loadRealFonts();
    // The size the rectangle opens at, so this picture is the thing a person
    // sees rather than a fixture size nobody ever has.
    tester.view.physicalSize = const Size(320, 190);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.reset);
    // The fake's minute series is derived from its clock, so the clock is
    // pinned or the columns shift when the hour changes.
    final FakeCore core =
        FakeCore(nowSeconds: DateTime(2026, 12, 11, 14, 30).millisecondsSinceEpoch ~/ 1000);
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 42500000,
      'up_bps': 3100000,
      'top_app_bps': 18400000,
      'events': 1200,
      'bytes': 3000000000,
      'today_down_bytes': 2600000000,
      'today_up_bytes': 400000000,
      // The rectangle treats an old publication as history and shows a dash, so
      // this golden is of the live case and the publication has to be live. It
      // is set in the future rather than at now, so the image does not depend on
      // when the test runs.
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000 + 3600,
      'top_name': 'chrome.exe',
    });
    await tester.pumpWidget(MaterialApp(
      localizationsDelegates: AppLocalizations.localizationsDelegates,
      supportedLocales: AppLocalizations.supportedLocales,
      home: WidgetCard(core: core, clock: () => DateTime(2026, 12, 11, 14, 30)),
    ));
    await tester.pump(const Duration(milliseconds: 200));
    await expectLater(find.byType(WidgetCard), matchesGoldenFile('goldens/rectangle.png'));
  });

  /* A series with a shape. The other card goldens draw a series where every
   * minute carries the same traffic, so the chart is a flat wall: it can show
   * that columns exist, and nothing about the chart's own shape - a peak marker
   * drawn against it lands on the top edge and is invisible. This fixture has
   * one loud minute in a quiet half hour. */
  for (final String locale in <String>['en', 'ar']) {
    testWidgets('golden rectangle with a peak, $locale', skip: !Platform.isLinux,
        (WidgetTester tester) async {
      await loadRealFonts();
      tester.view.physicalSize = const Size(320, 190);
      tester.view.devicePixelRatio = 1.0;
      addTearDown(tester.view.reset);
      final FakeCore core = FakeCore(
          nowSeconds: DateTime(2026, 12, 11, 14, 30).millisecondsSinceEpoch ~/ 1000,
          minutePattern: const <int>[
        120000, 90000, 400000, 250000, 1200000, 300000, 90000, 60000,
        180000, 240000, 90000, 120000, 3000000, 600000, 240000, 120000,
        90000, 400000, 2400000, 120000, 90000, 60000, 300000, 120000,
        180000, 90000, 60000, 240000, 120000, 90000,
      ]);
      core.settings['live'] = jsonEncode(<String, dynamic>{
        'down_bps': 42500000,
        'up_bps': 3100000,
        'top_app_bps': 18400000,
        'events': 1200,
        'bytes': 3000000000,
        'today_down_bytes': 2600000000,
        'today_up_bytes': 400000000,
        'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000 + 3600,
        'top_name': 'chrome.exe',
      });
      await tester.pumpWidget(MaterialApp(
        localizationsDelegates: AppLocalizations.localizationsDelegates,
        supportedLocales: AppLocalizations.supportedLocales,
        home: WidgetCard(core: core, clock: () => DateTime(2026, 12, 11, 14, 30)),
      ));
      await tester.pump(const Duration(milliseconds: 200));
      await expectLater(find.byType(WidgetCard),
          matchesGoldenFile('goldens/rectangle_peak_$locale.png'));
    });
  }

  testWidgets('golden rectangle at its minimum size', skip: !Platform.isLinux,
      (WidgetTester tester) async {
    await loadRealFonts();
    // The smallest the window can be dragged to: 180 by 100, where the compact
    // layout is the one that has to hold.
    tester.view.physicalSize = const Size(180, 100);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.reset);
    final FakeCore core =
        FakeCore(nowSeconds: DateTime(2026, 12, 11, 14, 30).millisecondsSinceEpoch ~/ 1000);
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 42500000,
      'up_bps': 3100000,
      'top_app_bps': 18400000,
      'events': 1200,
      'bytes': 3000000000,
      'today_down_bytes': 2600000000,
      'today_up_bytes': 400000000,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000 + 3600,
      'top_name': 'chrome.exe',
    });
    await tester.pumpWidget(MaterialApp(
      localizationsDelegates: AppLocalizations.localizationsDelegates,
      supportedLocales: AppLocalizations.supportedLocales,
      home: WidgetCard(core: core, clock: () => DateTime(2026, 12, 11, 14, 30)),
    ));
    await tester.pump(const Duration(milliseconds: 200));
    await expectLater(find.byType(WidgetCard), matchesGoldenFile('goldens/rectangle_min.png'));
  });

  /* The rectangle in Arabic, at the two sizes the window actually opens at.
   *
   * It had no reference frame in Arabic at all: every rectangle golden was
   * English, so the one window that is usually on screen had nothing to check
   * its Arabic against, and the card's Arabic is not a translation of the
   * English layout - it is the same card read right to left, with the numbers
   * where an Arabic reader looks for them. These two images are that reference.
   * They are also the specification the native card is drawn against. */
  testWidgets('golden rectangle in Arabic', skip: !Platform.isLinux,
      (WidgetTester tester) async {
    await loadRealFonts();
    tester.view.physicalSize = const Size(320, 190);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.reset);
    final FakeCore core =
        FakeCore(nowSeconds: DateTime(2026, 12, 11, 14, 30).millisecondsSinceEpoch ~/ 1000);
    core.settings['locale'] = 'ar';
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 42500000,
      'up_bps': 3100000,
      'top_app_bps': 18400000,
      'events': 1200,
      'bytes': 3000000000,
      'today_down_bytes': 2600000000,
      'today_up_bytes': 400000000,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000 + 3600,
      'top_name': 'chrome.exe',
    });
    await tester.pumpWidget(MaterialApp(
      localizationsDelegates: AppLocalizations.localizationsDelegates,
      supportedLocales: AppLocalizations.supportedLocales,
      home: WidgetCard(core: core, clock: () => DateTime(2026, 12, 11, 14, 30)),
    ));
    await tester.pump(const Duration(milliseconds: 200));
    await expectLater(
        find.byType(WidgetCard), matchesGoldenFile('goldens/rectangle_ar.png'));
  });

  testWidgets('golden rectangle at its minimum size in Arabic', skip: !Platform.isLinux,
      (WidgetTester tester) async {
    await loadRealFonts();
    tester.view.physicalSize = const Size(180, 100);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.reset);
    final FakeCore core =
        FakeCore(nowSeconds: DateTime(2026, 12, 11, 14, 30).millisecondsSinceEpoch ~/ 1000);
    core.settings['locale'] = 'ar';
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 42500000,
      'up_bps': 3100000,
      'top_app_bps': 18400000,
      'events': 1200,
      'bytes': 3000000000,
      'today_down_bytes': 2600000000,
      'today_up_bytes': 400000000,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000 + 3600,
      'top_name': 'chrome.exe',
    });
    await tester.pumpWidget(MaterialApp(
      localizationsDelegates: AppLocalizations.localizationsDelegates,
      supportedLocales: AppLocalizations.supportedLocales,
      home: WidgetCard(core: core, clock: () => DateTime(2026, 12, 11, 14, 30)),
    ));
    await tester.pump(const Duration(milliseconds: 200));
    await expectLater(
        find.byType(WidgetCard), matchesGoldenFile('goldens/rectangle_min_ar.png'));
  });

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
  testWidgets('golden english minimum', skip: !Platform.isLinux, (WidgetTester tester) async {
    await loadRealFonts();
    await pump(tester, rtl: false, compact: true, w: 180, h: 100);
    await expectLater(find.byType(TrafficCard), matchesGoldenFile('goldens/card_min_en.png'));
  });

  testWidgets('golden arabic minimum', skip: !Platform.isLinux, (WidgetTester tester) async {
    await loadRealFonts();
    await pump(tester, rtl: true, compact: true, w: 180, h: 100);
    await expectLater(find.byType(TrafficCard), matchesGoldenFile('goldens/card_min_ar.png'));
  });

  testWidgets('golden english wide', skip: !Platform.isLinux, (WidgetTester tester) async {
    await loadRealFonts();
    await pump(tester, rtl: false, compact: false, w: 520, h: 150);
    await expectLater(find.byType(TrafficCard), matchesGoldenFile('goldens/card_wide_en.png'));
  });

  testWidgets('golden arabic wide', skip: !Platform.isLinux, (WidgetTester tester) async {
    await loadRealFonts();
    await pump(tester, rtl: true, compact: false, w: 520, h: 150);
    await expectLater(find.byType(TrafficCard), matchesGoldenFile('goldens/card_wide_ar.png'));
  });

  testWidgets('golden arabic compact', skip: !Platform.isLinux, (WidgetTester tester) async {
    await loadRealFonts();
    await pump(tester, rtl: true, compact: true, w: 240, h: 130);
    await expectLater(find.byType(TrafficCard), matchesGoldenFile('goldens/card_ar.png'));
  });
}
