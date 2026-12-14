import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:intl/intl.dart';
import 'package:gexonet/core/network_core.dart';
import 'package:gexonet/l10n/app_localizations.dart';
import 'package:gexonet/main.dart';
import 'package:gexonet/widgets/traffic_chart.dart';
import 'package:gexonet/app_state.dart';
import 'package:gexonet/chart/minute_buckets.dart';
import 'package:gexonet/core/models.dart';

import 'support/fake_core.dart';

/// Two charts on one screen: the whole machine's hours, and the same hours split
/// by program. If they disagree, one of them is lying, and the screen has no way
/// to tell him which.
void main() {
  tickAgreementTests();
  arabicCountsTests();
  measurementStoppedTests();
  ruleRefusalTests();
  degradedTests();
  historyFailureTests();
  noticeTimeTests();
  liveStalenessTests();
  test('the programs add up to the hours they were taken from', () async {
    // One clock for the app and the fixture, the same instant, or the fixture's
    // hours land outside the window the app asked for and the two charts
    // disagree for a reason nobody can see.
    final DateTime fixed = DateTime(2026, 12, 11, 14, 30);
    final FakeCore core = FakeCore(
      nowSeconds: fixed.millisecondsSinceEpoch ~/ 1000,
      apps: <Map<String, dynamic>>[
        <String, dynamic>{'app_id': 1, 'name': 'chrome.exe', 'bytes': 3100000000},
        <String, dynamic>{'app_id': 2, 'name': 'steam.exe', 'bytes': 1200000000},
        <String, dynamic>{'app_id': 3, 'name': 'OneDrive.exe', 'bytes': 400000000},
      ],
    );
    final AppState state = AppState(core, clock: () => fixed);
    await state.loadStatus();
    await state.refresh();

    expect(state.appHours, isNotEmpty);
    expect(state.last24Hours.length, 24);

    for (final AppHourUsage app in state.appHours) {
      final int summed =
          app.hours.fold<int>(0, (int sum, TrafficBucket b) => sum + b.total);
      expect(app.bytes, summed,
          reason: '${app.name} claims more than its own columns show');
      expect(app.hours.length, 24);
    }

    // The headline and the list under it are the same day: if they disagree,
    // the screen is calling one of them a lie.
    final int listed = state.yesterdayApps
        .fold<int>(0, (int sum, AppUsage a) => sum + a.bytes);
    expect(listed, state.yesterdayBytes,
        reason: 'the yesterday headline and the programs under it disagree');

    // And the two windows on the screen have to be the same order of magnitude.
    // They are different windows - a calendar day against a rolling twenty-four
    // hours - but a screen that says 4.4 MB one place and 1.2 GB another is
    // wrong whichever way it is explained. This is the check that would have
    // caught it: the fixture is periodic by the hour, so one full day of hours
    // is one full day of hours whichever window it is read through.
    final int window = state.last24Hours
        .fold<int>(0, (int sum, TrafficBucket b) => sum + b.total);
    // Different windows, so not the same number: a calendar day against a
    // rolling twenty-four hours that straddles two of them. Within a factor of
    // two is two windows; 270x is a lie.
    expect(state.yesterdayBytes, greaterThan(window ~/ 2),
        reason: 'yesterday and the last 24 hours are not the same traffic');
    expect(state.yesterdayBytes, lessThan(window * 2),
        reason: 'yesterday and the last 24 hours are not the same traffic');

    // No program can use more than the machine in the same hour, or the shared
    // axis the two charts are drawn against would be a lie in one of them.
    for (int hour = 0; hour < 24; ++hour) {
      for (final AppHourUsage app in state.appHours) {
        expect(app.hours[hour].total, lessThanOrEqualTo(state.last24Hours[hour].total),
            reason: '${app.name} claims more than the machine used in hour $hour');
      }
    }

    // The week has to contain more than one shape, or the week chart would look
    // the same whatever maximum it was drawn against.
    final List<int> week = <int>[
      for (final TrafficBucket b in state.last7Days) b.total,
    ];
    final int heaviest = week.reduce((int a, int b) => a > b ? a : b);
    final int lightest = week.reduce((int a, int b) => a < b ? a : b);
    expect(heaviest, greaterThanOrEqualTo(lightest * 2),
        reason: 'seven identical days cannot show a scaling bug');
    expect(axisMaximumFor(heaviest), greaterThanOrEqualTo(heaviest),
        reason: 'the week axis is below its own tallest bar');

    // Hour by hour, what the programs show is what the machine used. The
    // fixture splits each hour by subtraction, so this is exact.
    for (int hour = 0; hour < 24; ++hour) {
      final int fromApps = state.appHours
          .fold<int>(0, (int sum, AppHourUsage a) => sum + a.hours[hour].total);
      expect(fromApps, state.last24Hours[hour].total,
          reason: 'hour $hour: programs and machine disagree');
    }
  });

  testWidgets('the weekday beside a date is that date\'s own weekday',
      (WidgetTester tester) async {
    final DateTime fixed = DateTime(2026, 12, 11, 14, 30);
    final FakeCore core = FakeCore(
      nowSeconds: fixed.millisecondsSinceEpoch ~/ 1000,
      apps: <Map<String, dynamic>>[
        <String, dynamic>{'app_id': 1, 'name': 'chrome.exe', 'bytes': 3100000000},
      ],
    );
    final AppState state = AppState(core, clock: () => fixed);
    await state.loadStatus();
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    await tester.tap(find.text('History'));
    await tester.pumpAndSettle();

    final DateTime yesterday =
        DateTime.fromMillisecondsSinceEpoch(state.yesterdayStartSecond * 1000);
    // What the label has to say: the date's own weekday, computed here from the
    // date rather than trusted from the string on the screen.
    final String expected = DateFormat.MMMEd('en').format(yesterday);
    expect(find.textContaining(expected), findsOneWidget,
        reason: 'the headline does not name the day it is about');

    // And the date it names is yesterday, not some other day: a plausible
    // weekday beside the wrong date is the failure that reads as fine.
    final DateTime now = DateTime.fromMillisecondsSinceEpoch(
        fixed.millisecondsSinceEpoch ~/ 1000 * 1000);
    final DateTime midnight = DateTime(now.year, now.month, now.day);
    expect(yesterday.millisecondsSinceEpoch,
        midnight.subtract(const Duration(days: 1)).millisecondsSinceEpoch);
    expect(yesterday.weekday, DateTime.thursday,
        reason: '10 Dec 2026 is a Thursday; a label saying otherwise is wrong');
  });
}

/// The dashboard reads the live figures from a tick stream. When the ticks stop,
/// the numbers on screen are the last thing the meter said.
void liveStalenessTests() {
  test('a figure with no tick behind it is not presented as current', () async {
    DateTime now = DateTime(2026, 12, 11, 14, 30);
    final FakeCore core = FakeCore(nowSeconds: now.millisecondsSinceEpoch ~/ 1000);
    final AppState state = AppState(core, clock: () => now);
    await state.loadStatus();
    await state.start();
    // Before any tick there is nothing to call stale.
    expect(state.liveIsStale, isFalse);

    core.emitTick(const LiveSnapshot(
      downBps: 42500000,
      upBps: 3100000,
      topAppId: 1,
      topAppBps: 0,
      events: 0,
      bytes: 0,
      lostEvents: 0,
      decodeFailures: 0,
      lateEvents: 0,
      lateBytes: 0,
    ));
    await Future<void>.delayed(const Duration(milliseconds: 20));
    expect(state.liveIsStale, isFalse);

    // Ten seconds later, with no further tick, the figure is history.
    now = now.add(const Duration(seconds: 10));
    expect(state.liveIsStale, isTrue,
        reason: 'a figure with no tick behind it is not the current speed');
    state.dispose();
  });
}

/// The dashboard's budget notice says when the thing it describes happened.
void noticeTimeTests() {
  testWidgets('a budget notice carries the time it happened',
      (WidgetTester tester) async {
    final DateTime fixed = DateTime(2026, 12, 11, 14, 30);
    final FakeCore core = FakeCore(
      nowSeconds: fixed.millisecondsSinceEpoch ~/ 1000,
      limitEvents: <Map<String, dynamic>>[<String, dynamic>{'kind': 'reached'}],
      eventAgeSeconds: 3 * 3600,
    );
    final AppState state = AppState(core, clock: () => fixed);
    await state.loadStatus();
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();

    // "A budget you set has been reached" with no time is true all day.
    expect(find.textContaining('3 h ago'), findsOneWidget,
        reason: 'the notice does not say when the budget was reached');
  });
}

/// When the history read fails, the window must not say nothing is being
/// counted: it is counting, and the numbers on screen are the last that worked.
void historyFailureTests() {
  testWidgets('a failed history read says so, and does not claim the meter stopped',
      (WidgetTester tester) async {
    final DateTime fixed = DateTime(2026, 12, 11, 14, 30);
    final FakeCore core = FakeCore(
      nowSeconds: fixed.millisecondsSinceEpoch ~/ 1000,
      apps: <Map<String, dynamic>>[
        <String, dynamic>{'app_id': 1, 'name': 'chrome.exe', 'bytes': 3100000000},
      ],
    );
    final AppState state = AppState(core, clock: () => fixed);
    await state.loadStatus();
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();

    core.failHistory = true;
    await state.refresh();
    await tester.pumpAndSettle();

    expect(find.textContaining('last reading that worked'), findsOneWidget);
    expect(find.textContaining('could not start measuring'), findsNothing,
        reason: 'it is measuring; saying otherwise is a false alarm');
  });
}

/// A total that is low because events were dropped must not look like a total
/// that is low because the traffic was low.
void degradedTests() {
  testWidgets('the window says when the meter could not count everything',
      (WidgetTester tester) async {
    final DateTime fixed = DateTime(2026, 12, 11, 14, 30);
    final FakeCore core = FakeCore(
      nowSeconds: fixed.millisecondsSinceEpoch ~/ 1000,
      apps: <Map<String, dynamic>>[
        <String, dynamic>{'app_id': 1, 'name': 'chrome.exe', 'bytes': 1000},
      ],
    );
    final AppState state = AppState(core, clock: () => fixed);
    await state.loadStatus();
    await state.start();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();

    core.emitTick(const LiveSnapshot(
      downBps: 1000,
      upBps: 100,
      topAppId: 1,
      topAppBps: 0,
      events: 10,
      bytes: 1000,
      lostEvents: 42,
      decodeFailures: 3,
      lateEvents: 7,
      lateBytes: 900,
    ));
    await tester.pumpAndSettle();

    expect(find.textContaining('could not be counted'), findsOneWidget);
    expect(find.textContaining('42'), findsOneWidget);
    state.dispose();
  });
}

/// A block Windows refused must not leave the switch in the blocked position.
void ruleRefusalTests() {
  testWidgets('a refused block leaves the switch off and says why, in his language',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore(
      refuseRules: true,
      apps: <Map<String, dynamic>>[
        <String, dynamic>{'app_id': 1, 'name': 'chrome.exe', 'bytes': 3100000000},
      ],
    );
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Block programs'));
    await tester.pumpAndSettle();

    await tester.tap(find.byType(SwitchListTile).first);
    await tester.pumpAndSettle();

    // The switch reads from what was actually recorded, and nothing was.
    final SwitchListTile tile =
        tester.widget<SwitchListTile>(find.byType(SwitchListTile).first);
    expect(tile.value, isFalse, reason: 'a switch that says blocked blocks nothing');
    expect(find.textContaining('did not accept the change'), findsOneWidget);
    // And not the core's own English sentence: the window may be in Arabic.
    expect(find.textContaining('firewall policy is managed'), findsNothing);
    state.dispose();
  });
}

/// Windows can end the ETW session under the app. The rates then decay to zero,
/// and an idle machine looks exactly like a stopped meter.
void measurementStoppedTests() {
  testWidgets('a session Windows closed says so, instead of showing zero',
      (WidgetTester tester) async {
    final DateTime fixed = DateTime(2026, 12, 11, 14, 30);
    final FakeCore core = FakeCore(nowSeconds: fixed.millisecondsSinceEpoch ~/ 1000);
    final AppState state = AppState(core, clock: () => fixed);
    await state.loadStatus();
    await state.start();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();

    core.emitTick(const LiveSnapshot(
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
      etwEnded: true,
    ));
    await tester.pumpAndSettle();

    expect(find.textContaining('Measurement stopped'), findsOneWidget,
        reason: 'a stopped meter showing zero reads as an idle machine');
    state.dispose();
  });
}

/// Arabic counts in three forms, and the notice keeps the time inside the
/// sentence. "3 ساعة" is wrong Arabic; "3 ساعات" is what a person says.
void arabicCountsTests() {
  test('the Arabic time phrase agrees with its number', () async {
    final AppLocalizations ar = await AppLocalizations.delegate.load(const Locale('ar'));
    expect(ar.agoHours(1), contains('ساعة'));
    expect(ar.agoHours(2), contains('ساعتين'));
    expect(ar.agoHours(3), contains('ساعات'));
    expect(ar.agoHours(10), contains('ساعات'));
    expect(ar.agoHours(11), contains('ساعة'));
    expect(ar.agoHours(3), isNot(contains('3 ساعة')));
    expect(ar.agoDays(2), contains('يومين'));
    expect(ar.agoMinutes(5), contains('دقائق'));
  });
}

/// The two languages draw the same window, with the same numerals.
void tickAgreementTests() {
  testWidgets('English and Arabic draw the same hours, in Latin digits',
      (WidgetTester tester) async {
    final DateTime fixed = DateTime(2026, 12, 11, 14, 30);
    Future<List<String>> ticks(String locale) async {
      final FakeCore core = FakeCore(
        nowSeconds: fixed.millisecondsSinceEpoch ~/ 1000,
        apps: <Map<String, dynamic>>[
          <String, dynamic>{'app_id': 1, 'name': 'chrome.exe', 'bytes': 1000},
        ],
      );
      final AppState state = AppState(core, clock: () => fixed);
      await state.loadStatus();
      await state.refresh();
      state.localeCode = locale;
      await tester.pumpWidget(GexoNetApp(state: state));
      await tester.pumpAndSettle();
      await tester.tap(find.text(locale == 'ar' ? 'السجل' : 'History').first);
      await tester.pumpAndSettle();
      final Iterable<Text> texts = tester.widgetList<Text>(find.byType(Text));
      final List<String> found = <String>[
        for (final Text t in texts)
          if (t.data != null && RegExp(r'^\d{1,2}$').hasMatch(t.data!)) t.data!,
      ];
      state.dispose();
      return found;
    }

    final List<String> en = await ticks('en');
    final List<String> ar = await ticks('ar');
    // Same window, so the same hours: a tick set that differs between the two
    // languages means one of them is reading a different clock.
    expect(en.toSet(), ar.toSet(),
        reason: 'the two languages are showing different hours');
    // And no Arabic-Indic digit anywhere: the units on this screen are Latin.
    for (final String label in ar) {
      expect(RegExp(r'^[0-9]+$').hasMatch(label), isTrue,
          reason: 'mixed numeral systems on one screen');
    }
  });
}
