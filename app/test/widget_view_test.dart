import 'dart:convert';

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/l10n/app_localizations.dart';
import 'package:gexonet/widget_view.dart';

import 'support/fake_core.dart';

void main() {
  Future<void> pumpWidgetCard(WidgetTester tester, FakeCore core) async {
    await tester.pumpWidget(
      MaterialApp(
        localizationsDelegates: AppLocalizations.localizationsDelegates,
        supportedLocales: AppLocalizations.supportedLocales,
        home: WidgetCard(core: core),
      ),
    );
    await tester.pump(const Duration(milliseconds: 100));
  }

  testWidgets('the rectangle shows the figures the dashboard published',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 42500000,
      'up_bps': 3100000,
      'top_app_bps': 18400000,
      'events': 1200,
      'bytes': 3000000000,
      'ts': 1700000000,
      'top_name': 'chrome.exe',
    });
    await pumpWidgetCard(tester, core);
    await tester.pump(const Duration(milliseconds: 100));

    expect(find.textContaining('42.5'), findsWidgets);
    expect(find.textContaining('chrome.exe'), findsWidgets);
    // Colour alone cannot say which number is down and which is up.
    expect(find.text('Down'), findsOneWidget);
    expect(find.text('Up'), findsOneWidget);
    // The chart is the reason the rectangle exists: it must draw columns, not
    // just numbers.
    final CustomPaint chart = tester.widgetList<CustomPaint>(find.byType(CustomPaint))
        .firstWhere((CustomPaint p) => p.painter != null);
    expect(chart.painter, isNotNull);
  });

  testWidgets('with nothing published it draws zeroes and does not crash',
      (WidgetTester tester) async {
    await pumpWidgetCard(tester, FakeCore());
    expect(find.byType(WidgetCard), findsOneWidget);
    expect(tester.takeException(), isNull);
  });

  testWidgets('a budget that fires while he is looking at the rectangle says so',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore(limitEvents: <Map<String, dynamic>>[
      <String, dynamic>{'kind': 'reached'},
    ]);
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 1000000,
      'up_bps': 100000,
      'top_app_bps': 500000,
      'events': 10,
      'bytes': 1000000,
      'ts': 1700000000,
      'top_name': 'chrome.exe',
    });
    await pumpWidgetCard(tester, core);
    await tester.pump(const Duration(milliseconds: 200));
    expect(find.textContaining('budget you set has been reached'), findsOneWidget);
  });
}
