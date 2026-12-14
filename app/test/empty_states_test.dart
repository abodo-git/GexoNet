import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/app_state.dart';
import 'package:gexonet/main.dart';

import 'support/fake_core.dart';

/// The zero rule, one screen at a time: a figure may read zero only when the
/// screen says why, in the same view. Each of these is a place where it did
/// not.
void main() {
  Future<AppState> pump(WidgetTester tester, FakeCore core, {String locale = 'en'}) async {
    tester.view.physicalSize = const Size(1000, 700);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.reset);
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.start();
    addTearDown(state.dispose);
    await state.refresh();
    state.localeCode = locale;
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    return state;
  }

  testWidgets("a day with nothing in it says so under today's figure",
      (WidgetTester tester) async {
    await pump(tester, FakeCore(emptyHistory: true));
    expect(find.text('Nothing today yet.'), findsOneWidget);
  });

  testWidgets('the history screen with no record at all is one state, not two empty charts',
      (WidgetTester tester) async {
    await pump(tester, FakeCore(emptyHistory: true));
    await tester.tap(find.text('History').first);
    await tester.pumpAndSettle();

    expect(
        find.textContaining('No history yet. The record starts on the first day'),
        findsOneWidget);
    // No chart of zeros: a chart of nothing is a picture of a measurement that
    // did not happen.
    expect(find.text('Last 24 hours'), findsNothing);
    expect(find.text('Last 7 days'), findsNothing);
  });

  testWidgets('a quiet yesterday says the day was quiet', (WidgetTester tester) async {
    // History exists (the week has traffic) but yesterday had none.
    final FakeCore core = FakeCore()..quietYesterday = true;
    await pump(tester, core);
    await tester.tap(find.text('History').first);
    await tester.pumpAndSettle();

    expect(find.text('This PC used no internet that day.'), findsOneWidget);
    expect(find.text('Last 24 hours'), findsOneWidget);
  });

  testWidgets('the limits screen with no limits says what a limit is',
      (WidgetTester tester) async {
    await pump(tester, FakeCore());
    await tester.tap(find.text('Limits').first);
    await tester.pumpAndSettle();
    expect(find.textContaining('A limit warns you or blocks'), findsOneWidget);
  });
}
