import 'dart:convert';
import 'dart:io' show Platform;

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/l10n/app_localizations.dart';
import 'package:gexonet/widget_view.dart';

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
  /* The strip's own window in Arabic, drawn by the same widget the widget
   * process uses, so the words on it are the ones he sees. Compared on Linux
   * only: Skia rasterises text differently on Windows, which is not a
   * regression. */
  testWidgets('the strip in an Arabic window', skip: !Platform.isLinux,
      (WidgetTester tester) async {
    await loadRealFonts();
    tester.view.physicalSize = const Size(520, 150);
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
      'last_app_name': 'chrome.exe',
      'last_app_bps': 500000,
    });
    await tester.pumpWidget(MaterialApp(
      localizationsDelegates: AppLocalizations.localizationsDelegates,
      supportedLocales: AppLocalizations.supportedLocales,
      home: WidgetCard(core: core, clock: () => DateTime(2026, 12, 11, 14, 30)),
    ));
    await tester.pump(const Duration(milliseconds: 200));
    await expectLater(
        find.byType(WidgetCard), matchesGoldenFile('goldens/strip_ar.png'));
  });

  testWidgets('the strip says the meter stopped, in Arabic', skip: !Platform.isLinux,
      (WidgetTester tester) async {
    await loadRealFonts();
    tester.view.physicalSize = const Size(520, 150);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.reset);
    final FakeCore core =
        FakeCore(nowSeconds: DateTime(2026, 12, 11, 14, 30).millisecondsSinceEpoch ~/ 1000);
    core.settings['locale'] = 'ar';
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 0,
      'up_bps': 0,
      'bytes': 0,
      'today_down_bytes': 0,
      'today_up_bytes': 0,
      'etw_ended': 1,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000 + 3600,
      'last_app_name': '',
      'last_app_bps': 0,
    });
    await tester.pumpWidget(MaterialApp(
      localizationsDelegates: AppLocalizations.localizationsDelegates,
      supportedLocales: AppLocalizations.supportedLocales,
      home: WidgetCard(core: core, clock: () => DateTime(2026, 12, 11, 14, 30)),
    ));
    await tester.pump(const Duration(milliseconds: 200));
    await expectLater(
        find.byType(WidgetCard), matchesGoldenFile('goldens/strip_ar_stopped.png'));
  });
}
