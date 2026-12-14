import 'dart:convert';
import 'dart:math' as math;

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/app_state.dart';
import 'package:gexonet/core/models.dart';
import 'package:gexonet/format/units.dart';
import 'package:gexonet/l10n/app_localizations.dart';
import 'package:gexonet/l10n/app_localizations_en.dart';
import 'package:gexonet/main.dart';
import 'package:flutter_localizations/flutter_localizations.dart';
import 'package:gexonet/theme/gexo_colors.dart';
import 'package:gexonet/widget_view.dart';

import 'support/fake_core.dart';

/// UX properties that can be measured without a screen: contrast, overflow at
/// the sizes the rectangle actually uses, numerals and direction in Arabic, and
/// whether a control says what it does to a screen reader.
///
/// What cannot be measured here, and needs a desktop: real rendering, real
/// clicks, tray behaviour, DPI switching on a live window, and how any of it
/// feels.

double _luminance(Color c) {
  double channel(double v) =>
      v <= 0.03928 ? v / 12.92 : math.pow((v + 0.055) / 1.055, 2.4).toDouble();
  return 0.2126 * channel(c.r) + 0.7152 * channel(c.g) + 0.0722 * channel(c.b);
}

double contrast(Color a, Color b) {
  final double la = _luminance(a);
  final double lb = _luminance(b);
  final double hi = la > lb ? la : lb;
  final double lo = la > lb ? lb : la;
  return (hi + 0.05) / (lo + 0.05);
}

void main() {
  test('the text on the card meets the contrast a reader needs', () {
    // The card paints over a dark desktop, so its own colour is the background.
    const Color bg = Color(0xFF1B1D21);
    final double primary = contrast(GexoColors.primaryText, bg);
    final double secondary = contrast(GexoColors.secondaryText, bg);
    final double down = contrast(GexoColors.down, bg);
    final double up = contrast(GexoColors.up, bg);
    // ignore: avoid_print
    print('contrast: primary ${primary.toStringAsFixed(2)}:1, '
        'secondary ${secondary.toStringAsFixed(2)}:1, '
        'down ${down.toStringAsFixed(2)}:1, up ${up.toStringAsFixed(2)}:1');
    expect(primary, greaterThan(4.5), reason: 'body text needs 4.5:1');
    expect(secondary, greaterThan(4.5), reason: 'the small labels need 4.5:1');
    // The big figures are large text: 3:1 is the bar they have to clear.
    expect(down, greaterThan(3.0));
    expect(up, greaterThan(3.0));
  });

  testWidgets('a very long program name does not overflow the card',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 42500000000,
      'up_bps': 3100000000,
      'top_app_bps': 18400000000,
      'events': 1200,
      'bytes': 3000000000000,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000 + 3600,
      'top_name': 'a-very-long-program-name-that-keeps-going-and-going.exe',
    });
    await tester.pumpWidget(MaterialApp(
      localizationsDelegates: AppLocalizations.localizationsDelegates,
      supportedLocales: AppLocalizations.supportedLocales,
      home: WidgetCard(core: core),
    ));
    await tester.pump(const Duration(milliseconds: 200));
    expect(tester.takeException(), isNull,
        reason: 'the rectangle must not throw a layout overflow');
  });

  /* The strip used to carry a close button and a Show all link. He asked for a
   * strip that displays and nothing else, so the thing to measure is now the
   * absence: no target smaller than 24x24 because there is no target at all,
   * and nothing focusable to land on. */
  testWidgets('the strip has no target to hit', (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    await tester.pumpWidget(MaterialApp(
      localizationsDelegates: AppLocalizations.localizationsDelegates,
      supportedLocales: AppLocalizations.supportedLocales,
      home: WidgetCard(core: core),
    ));
    await tester.pump(const Duration(milliseconds: 200));
    expect(find.byType(InkWell), findsNothing);
    expect(find.byType(IconButton), findsNothing);
    expect(find.byType(TextButton), findsNothing);
  });

  testWidgets('the strip says what it is without a control to explain it',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    final SemanticsHandle handle = tester.ensureSemantics();
    await tester.pumpWidget(MaterialApp(
      localizationsDelegates: AppLocalizations.localizationsDelegates,
      supportedLocales: AppLocalizations.supportedLocales,
      home: WidgetCard(core: core),
    ));
    await tester.pump(const Duration(milliseconds: 200));
    /* The label that used to sit on the close button is gone with the button.
     * What remains must not announce a control: a screen reader on the strip
     * should find numbers and one program, not buttons. */
    expect(find.bySemanticsLabel(RegExp('Hide live usage')), findsNothing);
    handle.dispose();
  });

  testWidgets('every screen survives the text sizes Windows offers',
      (WidgetTester tester) async {
    /* Windows' text size slider runs from 100 to 225 percent and scales every
     * label in the app, not only the rectangle. Each screen is built at each
     * size with twelve programs and forty budgets behind it, because the rows
     * that overflow are the ones with content in them. */
    for (final double scale in <double>[1.0, 1.25, 1.5, 1.75, 2.0, 2.25]) {
      final AppState state = AppState(FakeCore(
        nowSeconds: DateTime(2026, 12, 11, 14, 30).millisecondsSinceEpoch ~/ 1000,
        apps: List<Map<String, dynamic>>.generate(
            12,
            (int i) => <String, dynamic>{
                  'app_id': i + 1,
                  'name': 'program-number-$i.exe',
                  'bytes': 1000000000 * (i + 1),
                }),
        limits: List<Map<String, dynamic>>.generate(
            40,
            (int i) => <String, dynamic>{
                  'id': i + 1,
                  'scope': 1,
                  'app_id': i + 1,
                  'period': i % 2,
                  'bytes': (i + 1) * 500000000,
                  'warn_percent': 80,
                  'on_reach': 1,
                  'anchor_day': 1,
                  'enabled': true,
                }),
      ));
      await state.loadStatus();
      await state.refresh();
      tester.platformDispatcher.textScaleFactorTestValue = scale;
      addTearDown(tester.platformDispatcher.clearTextScaleFactorTestValue);
      await tester.pumpWidget(GexoNetApp(state: state));
      await tester.pumpAndSettle();
      expect(tester.takeException(), isNull,
          reason: 'the first screen must not overflow at text scale $scale');

      for (final String tab in <String>['Limits', 'Block programs', 'History', 'Live usage']) {
        // The rail label and, once a screen is open, its own heading share the
        // same word; the rail's is the first of them.
        await tester.tap(find.text(tab).first);
        await tester.pumpAndSettle();
        expect(tester.takeException(), isNull,
            reason: 'the $tab screen must not overflow at text scale $scale');
      }

      // The settings screen, measured rather than only checked: the row grows
      // with the text, and the rail's own controls have to stay clickable.
      expect(find.byType(SwitchListTile), findsWidgets,
          reason: 'the switches still have to be on the screen');
      final Size row = tester.getSize(find.byType(SwitchListTile).first);
      // The last switch is below the fold at the larger sizes, so it has to be
      // reachable by scrolling rather than only present in the widget list.
      final String lastSwitch = AppLocalizationsEn().stayAfterExit;
      await tester.scrollUntilVisible(find.text(lastSwitch), 200,
          maxScrolls: 40, scrollable: find.byType(Scrollable).first);
      expect(find.text(lastSwitch), findsOneWidget,
          reason: 'the last settings switch has to be reachable at $scale');
      final Size quit = tester.getSize(find.widgetWithText(TextButton, 'Quit'));
      // ignore: avoid_print
      print('text scale $scale: settings row ${row.width}x${row.height}, '
          'quit button ${quit.width}x${quit.height}');
      expect(quit.height, greaterThanOrEqualTo(24.0),
          reason: 'the rail buttons still have to be clickable at $scale');

      await tester.pumpWidget(const SizedBox.shrink());
      await tester.pumpAndSettle();
      state.dispose();
    }
  });

  testWidgets('a long limits list builds, and the last budget can be reached',
      (WidgetTester tester) async {
    // The core puts no cap on how many budgets a user can have, and an app
    // budget per program grows the list one row at a time. These two cases are
    // a year of per-app budgets and a shorter list at Windows' 150 percent.
    for (final (double scale, int count) in <(double, int)>[(1.0, 200), (1.5, 40)]) {
      tester.platformDispatcher.textScaleFactorTestValue = scale;
      addTearDown(tester.platformDispatcher.clearTextScaleFactorTestValue);
      final List<Map<String, dynamic>> rows = List<Map<String, dynamic>>.generate(
          count,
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
              });
      final AppState state = AppState(FakeCore(
        nowSeconds: DateTime(2026, 12, 11, 14, 30).millisecondsSinceEpoch ~/ 1000,
        limits: rows,
      ));
      await state.loadStatus();
      await state.refresh();
      await tester.pumpWidget(GexoNetApp(state: state));
      await tester.pumpAndSettle();
      await tester.tap(find.text('Limits'));
      await tester.pumpAndSettle();
      expect(tester.takeException(), isNull,
          reason: 'the limits screen must not overflow at text scale $scale');

      final int builtFirst = find.byType(ListTile).evaluate().length;
      // The row isolates the size from the sentence around it, so the expected
      // string carries the same isolates.
      /* The last row is a program limit (the fixture alternates scope), so it
       * names its program rather than the period. The program it names is the
       * one the fixture gave it: app id count, seen by the dashboard as
       * "program-<id>". */
      final String last = AppLocalizationsEn().limitSummary(
          'One program', '\u2066${formatBytes(count * 500000000)}\u2069');
      await tester.scrollUntilVisible(find.text(last), 400,
          maxScrolls: 400, scrollable: find.byType(Scrollable).first);
      expect(find.text(last), findsOneWidget,
          reason: 'the last of $count budgets has to be reachable by scrolling');
      // ignore: avoid_print
      print('limits at text scale $scale: $count budgets, $builtFirst rows built '
          'before scrolling, last row reachable');

      await tester.pumpWidget(const SizedBox.shrink());
      state.dispose();
    }
  });

  testWidgets('a long history list builds without breaking', (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    // A year of browsing leaves hundreds of programs; the screen has to build
    // with them rather than assume a handful.
    state.apps = List<AppUsage>.generate(
        400,
        (int i) => AppUsage(
            appId: i + 1, name: 'program-number-$i-with-a-long-name.exe', bytes: 1000000 * (i + 1)));
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    expect(tester.takeException(), isNull,
        reason: 'a long program list must not throw or overflow');
    state.dispose();
  });

  testWidgets('the Arabic build shows Latin numerals and reads right to left',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    core.settings['locale'] = 'ar';
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 42500000,
      'up_bps': 3100000,
      'top_app_bps': 18400000,
      'events': 1200,
      'bytes': 3000000000,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000 + 3600,
      'top_name': 'chrome.exe',
    });
    await tester.pumpWidget(MaterialApp(
      locale: const Locale('ar'),
      localizationsDelegates: const <LocalizationsDelegate<dynamic>>[
        ...AppLocalizations.localizationsDelegates,
        GlobalMaterialLocalizations.delegate,
        GlobalWidgetsLocalizations.delegate,
        GlobalCupertinoLocalizations.delegate,
      ],
      supportedLocales: AppLocalizations.supportedLocales,
      home: WidgetCard(core: core),
    ));
    await tester.pump(const Duration(milliseconds: 200));

    final Iterable<String> texts = tester
        .widgetList<Text>(find.byType(Text))
        .map((Text t) => t.data ?? '')
        .where((String s) => s.isNotEmpty);
    for (final String s in texts) {
      expect(RegExp(r'[٠-٩۰-۹]').hasMatch(s), isFalse,
          reason: 'Arabic build printed Arabic-Indic digits in "$s"');
    }
    expect(
        Directionality.of(tester.element(find.byType(WidgetCard))), TextDirection.rtl,
        reason: 'an Arabic build has to lay out right to left');
  });
}
