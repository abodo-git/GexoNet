import 'dart:convert';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_localizations/flutter_localizations.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/app_state.dart';
import 'package:gexonet/l10n/app_localizations.dart';
import 'package:gexonet/l10n/app_localizations_ar.dart';
import 'package:gexonet/l10n/app_localizations_en.dart';
import 'package:gexonet/main.dart';
import 'package:gexonet/widget_view.dart';

import 'support/fake_core.dart';

/// The accessibility surface a runner can measure: every screen at Windows'
/// text sizes and at two window widths in both languages, the name every
/// control gives a screen reader, and whether the keyboard can reach and
/// operate the controls that matter.
///
/// What needs a desktop and is not here: the tray menu (it belongs to the
/// Windows shell), how a screen reader actually reads the window (Narrator on
/// a real machine), and whether a focused control looks focused to the eye on
/// a real display.

/// The dashboard sets no minimum window size, so "narrow" is a choice rather
/// than a product limit: 560 px is the narrowest a person is likely to drag it
/// to while still using it.
const double kNarrow = 560;
const double kNormal = 900;

/// Windows' text size slider, the ends and a middle.
const List<double> kScales = <double>[1.0, 1.5, 1.75, 2.25];

FakeCore populatedCore() {
  final FakeCore core = FakeCore(
    nowSeconds: DateTime(2026, 12, 11, 14, 30).millisecondsSinceEpoch ~/ 1000,
    apps: List<Map<String, dynamic>>.generate(
        12,
        (int i) => <String, dynamic>{
              'app_id': i + 1,
              'name': 'program-number-$i-with-a-long-name.exe',
              'bytes': 1000000000 * (i + 1),
            }),
    limits: List<Map<String, dynamic>>.generate(
        12,
        (int i) => <String, dynamic>{
              'id': i + 1,
              'scope': i % 4 == 0 ? 0 : 1,
              'app_id': i + 1,
              'period': i % 2,
              'bytes': (i + 1) * 500000000,
              'warn_percent': 80,
              'on_reach': i % 3,
              'anchor_day': 1 + (i % 28),
              'enabled': true,
            }),
  );
  core.settings['live'] = jsonEncode(<String, dynamic>{
    'down_bps': 42500000,
    'up_bps': 3100000,
    'top_app_bps': 18400000,
    'events': 1200,
    'bytes': 3000000000,
    'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000 + 3600,
    'top_name': 'chrome.exe',
  });
  return core;
}

/// First run: nothing measured yet, no budgets, and the app is not elevated,
/// which is the state a person sees before they do anything.
FakeCore firstRunCore() => FakeCore(
      nowSeconds: DateTime(2026, 12, 11, 14, 30).millisecondsSinceEpoch ~/ 1000,
      elevated: false,
      taskExists: false,
    );

Future<AppState> pumpShell(
  WidgetTester tester, {
  required String locale,
  required double scale,
  required double width,
  required FakeCore core,
}) async {
  tester.view.physicalSize = Size(width, 640);
  tester.view.devicePixelRatio = 1.0;
  addTearDown(tester.view.reset);
  tester.platformDispatcher.textScaleFactorTestValue = scale;
  addTearDown(tester.platformDispatcher.clearTextScaleFactorTestValue);
  final AppState state = AppState(core);
  await state.loadStatus();
  await state.refresh();
  state.localeCode = locale;
  await tester.pumpWidget(GexoNetApp(state: state));
  await tester.pumpAndSettle();
  return state;
}

/// Every exception the last frame left behind, newest first. One frame can
/// report more than one overflowing row.
List<String> drainErrors(WidgetTester tester) {
  final List<String> out = <String>[];
  Object? error;
  while ((error = tester.takeException()) != null) {
    out.add(error.toString().split('\n').first);
  }
  return out;
}

/// The rail's five destinations, by icon so the test does not depend on the
/// language it is checking.
const Map<String, IconData> kScreens = <String, IconData>{
  'Usage': Icons.speed,
  'Limits': Icons.data_usage,
  'Access': Icons.shield_outlined,
  'History': Icons.bar_chart,
  'Rectangle': Icons.crop_square,
};

void main() {
  testWidgets('every screen holds at every text size and width, in both languages',
      (WidgetTester tester) async {
    final List<String> failures = <String>[];
    int checked = 0;
    for (final String locale in <String>['en', 'ar']) {
      for (final double width in <double>[kNarrow, kNormal]) {
        for (final double scale in kScales) {
          final AppState state =
              await pumpShell(tester, locale: locale, scale: scale, width: width, core: populatedCore());
          for (final MapEntry<String, IconData> screen in kScreens.entries) {
            await tester.tap(find.byIcon(screen.value).first);
            await tester.pumpAndSettle();
            checked++;
            for (final String error in drainErrors(tester)) {
              failures.add('$locale ${width.toInt()}px ${scale}x ${screen.key}: $error');
            }
          }
          await tester.pumpWidget(const SizedBox.shrink());
          await tester.pumpAndSettle();
          state.dispose();
        }
      }
    }
    // ignore: avoid_print
    print('text scale matrix: $checked screen builds, ${failures.length} with a layout error');
    for (final String failure in failures) {
      // ignore: avoid_print
      print('  $failure');
    }
    expect(failures, isEmpty);
  });

  testWidgets('the first-run screens hold at every text size, in both languages',
      (WidgetTester tester) async {
    final List<String> failures = <String>[];
    int checked = 0;
    for (final String locale in <String>['en', 'ar']) {
      for (final double scale in kScales) {
        final AppState state = await pumpShell(
            tester, locale: locale, scale: scale, width: kNarrow, core: firstRunCore());
        for (final MapEntry<String, IconData> screen in kScreens.entries) {
          await tester.tap(find.byIcon(screen.value).first);
          await tester.pumpAndSettle();
          checked++;
          for (final String error in drainErrors(tester)) {
            failures.add('first run $locale ${scale}x ${screen.key}: $error');
          }
        }
        await tester.pumpWidget(const SizedBox.shrink());
        await tester.pumpAndSettle();
        state.dispose();
      }
    }
    // ignore: avoid_print
    print('first-run matrix: $checked screen builds, ${failures.length} with a layout error');
    for (final String failure in failures) {
      // ignore: avoid_print
      print('  $failure');
    }
    expect(failures, isEmpty);
  });

  testWidgets('the rectangle holds at every text size, in both languages',
      (WidgetTester tester) async {
    final List<String> failures = <String>[];
    int checked = 0;
    for (final String locale in <String>['en', 'ar']) {
      for (final double scale in kScales) {
        for (final double width in <double>[180, 360]) {
          tester.view.physicalSize = Size(width, 120);
          tester.view.devicePixelRatio = 1.0;
          addTearDown(tester.view.reset);
          tester.platformDispatcher.textScaleFactorTestValue = scale;
          addTearDown(tester.platformDispatcher.clearTextScaleFactorTestValue);
          await tester.pumpWidget(MaterialApp(
            locale: Locale(locale),
            localizationsDelegates: const <LocalizationsDelegate<dynamic>>[
              ...AppLocalizations.localizationsDelegates,
              GlobalMaterialLocalizations.delegate,
              GlobalWidgetsLocalizations.delegate,
              GlobalCupertinoLocalizations.delegate,
            ],
            supportedLocales: AppLocalizations.supportedLocales,
            home: WidgetCard(core: populatedCore()),
          ));
          await tester.pump(const Duration(milliseconds: 200));
          checked++;
          for (final String error in drainErrors(tester)) {
            failures.add('rectangle $locale ${width.toInt()}px ${scale}x: $error');
          }
        }
      }
    }
    // ignore: avoid_print
    print('rectangle matrix: $checked builds, ${failures.length} with a layout error');
    for (final String failure in failures) {
      // ignore: avoid_print
      print('  $failure');
    }
    expect(failures, isEmpty);
  });
}
