import 'dart:convert';

import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/app_state.dart';
import 'package:gexonet/core/network_core.dart';

import 'support/fake_core.dart';

void main() {
  final DateTime midday = DateTime(2026, 12, 14, 12, 0);

  test('this month is the month, not the biggest program in it', () async {
    /* The dashboard printed history.top_apps(limit 1) under «هذا الشهر»: the
     * largest single program's bytes, presented as the month's total. This test
     * says what the number means, so the same mistake cannot come back wearing
     * another label. */
    final FakeCore core = FakeCore(
      nowSeconds: midday.millisecondsSinceEpoch ~/ 1000,
      apps: <Map<String, dynamic>>[
        <String, dynamic>{'app_id': 1, 'name': 'chrome.exe', 'bytes': 3100000000},
        <String, dynamic>{'app_id': 2, 'name': 'steam.exe', 'bytes': 1200000000},
        <String, dynamic>{'app_id': 3, 'name': 'OneDrive.exe', 'bytes': 400000000},
      ],
    );
    final AppState state = AppState(core, clock: () => midday);
    await state.loadStatus();
    await state.refresh();

    final int monthStart = DateTime(2026, 12, 1).millisecondsSinceEpoch ~/ 1000;
    final Map<String, dynamic> reply = await core.query('history.series',
        <String, Object?>{'from': monthStart, 'to': midday.millisecondsSinceEpoch ~/ 1000 + 60, 'granularity': 86400});
    final int expected = ((reply['points'] as List<dynamic>?) ?? <dynamic>[])
        .fold<int>(0, (int sum, dynamic p) => sum + ((p as Map<String, dynamic>)['bytes'] as int));

    expect(state.monthBytes, expected);
    expect(state.monthBytes, isNot(state.apps.first.bytes),
        reason: 'the biggest program is not the month');
    expect(state.monthBytes, greaterThan(state.apps.first.bytes));
  });

  test('the dashboard and the strip report the same today', () async {
    /* Two windows open at once must not disagree about the same day. Today is
     * one number, read from one place: the series bucket that starts at local
     * midnight. */
    final FakeCore core = FakeCore(
      nowSeconds: midday.millisecondsSinceEpoch ~/ 1000,
      apps: <Map<String, dynamic>>[
        <String, dynamic>{'app_id': 1, 'name': 'chrome.exe', 'bytes': 3100000000},
      ],
    );
    final AppState state = AppState(core, clock: () => midday);
    await state.loadStatus();
    await state.refresh();

    expect(state.todayBytes, state.todayDownBytes + state.todayUpBytes);
    final int fromRows = state.apps.fold<int>(0, (int sum, dynamic a) => sum + (a.bytes as int));
    expect(state.todayBytes, isNot(fromRows),
        reason: 'today is the series total, not the sum of the rows it lists; '
            'the rows are the top thirty programs and the series is the day');
  });

  test('today is the card\'s figure, and the gap is shown rather than hidden', () async {
    /* The decision: «today» is what the network card saw, because that is the
     * number a person compares with Windows' own screen. What the meter could
     * name is a subset of it, and the difference is a line under the total
     * rather than a total that quietly excludes megabytes. */
    final FakeCore core = FakeCore(nowSeconds: midday.millisecondsSinceEpoch ~/ 1000);
    final AppState state = AppState(core, clock: () => midday);
    await state.loadStatus();
    await state.refresh();
    final int fromSeries = state.todayDownBytes + state.todayUpBytes;

    // The card has now been read, and it saw more than the meter could name.
    state.snapshot = LiveSnapshot(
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
      adapterDownBytes: fromSeries + 2000,
      adapterUpBytes: 1000,
      adapterUnattributedBytes: 3000,
    );
    await state.publishLive();

    expect(state.snapshot.hasAdapterFigures, isTrue);
    // One number for today, and it is the card's.
    final Map<String, dynamic> published =
        jsonDecode(core.settings['live'] as String) as Map<String, dynamic>;
    expect(published['today_down_bytes'], fromSeries + 2000);
    expect(published['today_up_bytes'], 1000);
    expect(state.snapshot.adapterBytes, fromSeries + 3000);
    expect(state.snapshot.adapterUnattributedBytes, 3000);
  });

  test('the mode travels with the figures it decides', () async {
    final FakeCore core = FakeCore();
    final AppState state = AppState(core);
    state.mode = 1;
    await state.publishLive();
    final Map<String, dynamic> published =
        jsonDecode(core.settings['live'] as String) as Map<String, dynamic>;
    // The strip is a separate process and cannot read the settings database on
    // every tick, so a mode the figures do not carry is a mode the strip never
    // sees: the chart would be drawn in a mode that has none.
    expect(published['mode'], 1);
  });
}
