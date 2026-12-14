import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/app_state.dart';
import 'package:gexonet/core/models.dart';
import 'package:gexonet/format/units.dart';
import 'package:gexonet/main.dart';

import 'support/fake_core.dart';

/// The zero rule, one screen at a time: a figure may read zero only when the
/// screen says why, in the same view. Each of these is a place where it did
/// not.
void main() {
  programsNoneYetTests();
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

  /* The bytes no program row carries are explained on the total they are part
   * of. They are not a row in the list of programs: a list of programs that
   * contains something that is not a program teaches the reader the list means
   * something it does not, and it is the reason the rows did not add up. */
  testWidgets('traffic with no program is said on the total, not listed as a program',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore(apps: <Map<String, dynamic>>[
      <String, dynamic>{'app_id': 0, 'name': ''},
      <String, dynamic>{'app_id': 1, 'name': 'chrome.exe'},
    ]);
    final AppState state = await pump(tester, core);

    expect(state.todayUnattributed, greaterThan(0));
    /* The figure is the screen's own subtraction: what it draws as the total
     * minus what it draws for the rows. A reader who does the sum on the frame
     * lands on this number exactly. */
    final int rows = state.apps
        .where((AppUsage a) => !a.isUnattributed)
        .fold<int>(0, (int sum, AppUsage a) => sum + displayBytes(a.bytes));
    expect(state.todayUnattributedShown, displayBytes(state.todayFigure) - rows);
    expect(
        find.textContaining(
            '${formatBytes(state.todayUnattributedShown)} is traffic we could not name, so it is not in the list'),
        findsOneWidget);
    // The row that is not a program is gone from the list, and the program that
    // is one is still there.
    expect(find.text('Traffic whose program was not identified'), findsNothing);
    expect(find.text('chrome.exe'), findsWidgets);
  });

  testWidgets('a day with nothing unattributed carries no such sentence',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore(apps: <Map<String, dynamic>>[
      <String, dynamic>{'app_id': 1, 'name': 'chrome.exe'},
    ]);
    final AppState state = await pump(tester, core);

    expect(state.todayUnattributed, 0);
    expect(find.textContaining('could not name'), findsNothing);
  });

  testWidgets('the history screen says the same thing about yesterday, in Arabic',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore(apps: <Map<String, dynamic>>[
      <String, dynamic>{'app_id': 0, 'name': ''},
      <String, dynamic>{'app_id': 1, 'name': 'chrome.exe'},
    ]);
    final AppState state = await pump(tester, core, locale: 'ar');
    expect(state.yesterdayUnattributed, greaterThan(0));
    await tester.tap(find.text('السجل').first);
    await tester.pumpAndSettle();

    expect(
        find.textContaining(
            'من مجموع أمس ${formatBytes(state.yesterdayUnattributedShown)} حركة لم نعرف مصدرها'),
        findsOneWidget);
    expect(find.text('بيانات برنامج لم يُتعرَّف عليه'), findsNothing);
  });

  /* A row from session 0 is every service on the machine together, not one
   * program a person started. It says so in the user's language, and the name
   * Windows gave it is still there one hover away. */
  testWidgets('a services row says it is services, and keeps the system name in a tooltip',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore(apps: <Map<String, dynamic>>[
      <String, dynamic>{
        'app_id': 1,
        'name': 'Host Process for Windows Services',
        'is_system': true,
      },
      <String, dynamic>{'app_id': 2, 'name': 'chrome.exe'},
    ]);
    await pump(tester, core, locale: 'ar');

    expect(find.text('خدمات ويندوز'), findsWidgets);
    // The technical name is not printed as a row name, and it is not lost.
    expect(find.text('Host Process for Windows Services'), findsNothing);
    /* The tooltip carries both lines: the name the system gave the process,
     * and what the row actually covers. The row is scannable; the precision is
     * one hover away. */
    expect(
        find.byTooltip('Host Process for Windows Services\n'
            'خدمات ويندوز وعملياته النظامية، مجتمعة في صف واحد.'),
        findsOneWidget);
    // A normal program row is untouched.
    expect(find.text('chrome.exe'), findsWidgets);
  });

  testWidgets('the limits screen with no limits says what a limit is',
      (WidgetTester tester) async {
    await pump(tester, FakeCore());
    await tester.tap(find.text('Limits').first);
    await tester.pumpAndSettle();
    expect(find.textContaining('A limit warns you or blocks'), findsOneWidget);
  });
}

/// The program list on a machine that has not used the internet yet: the empty
/// list is a measurement, and it says since when.
void programsNoneYetTests() {
  testWidgets('the empty program list says since when counting has been on',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore(emptyHistory: true);
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.start();
    addTearDown(state.dispose);
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();

    expect(find.textContaining('counting has been on since'), findsOneWidget);
    // The time is written down once, so a restart does not reset the answer.
    expect(core.settings['counting_since'], isNotNull);
  });
}
