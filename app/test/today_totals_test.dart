import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/app_state.dart';

import 'support/fake_core.dart';

void main() {
  test('today means since local midnight, and yesterday keeps its own figure', () async {
    /* Ten minutes past midnight: the meter has been running, so the day it is
       counting has just started. Whatever was measured yesterday must not be
       reported as today, and it must not be lost either: it stays on the
       previous day of the same series. */
    final DateTime justAfterMidnight = DateTime(2026, 12, 14, 0, 10);
    final FakeCore core = FakeCore(
      nowSeconds: justAfterMidnight.millisecondsSinceEpoch ~/ 1000,
      apps: <Map<String, dynamic>>[
        <String, dynamic>{'app_id': 1, 'name': 'chrome.exe', 'bytes': 3100000000},
      ],
    );
    final AppState state = AppState(core, clock: () => justAfterMidnight);
    await state.loadStatus();
    await state.refresh();

    /* Today's figures come from a window that starts at local midnight, so
       they are exactly the traffic inside that window — not the last bucket of
       the seven-day series, which is only today when today has traffic. */
    expect(state.last7Days.length, 7);
    final int midnightSecond = DateTime(2026, 12, 14).millisecondsSinceEpoch ~/ 1000;
    final Map<String, dynamic> reply = await core.query('history.series',
        <String, Object?>{'from': midnightSecond, 'to': justAfterMidnight.millisecondsSinceEpoch ~/ 1000 + 60, 'granularity': 86400});
    final int inWindow = ((reply['points'] as List<dynamic>?) ?? <dynamic>[])
        .fold<int>(0, (int sum, dynamic p) => sum + ((p as Map<String, dynamic>)['bytes'] as int));
    expect(state.todayDownBytes + state.todayUpBytes, inWindow);
    expect(state.yesterdayBytes, greaterThan(0),
        reason: 'a day boundary must not erase the day before it');
  });

  test('a day with nothing measured is zero, never the day before it', () async {
    /* The strip used to take the last bucket of the seven-day series. On a day
       with no traffic yet the series ends yesterday, so it drew yesterday's
       total under the word "today". A day with no traffic is a zero. */
    final DateTime midday = DateTime(2026, 12, 14, 12, 0);
    final int midnightSecond = DateTime(2026, 12, 14).millisecondsSinceEpoch ~/ 1000;
    final FakeCore core = _QuietToday(nowSeconds: midday.millisecondsSinceEpoch ~/ 1000);
    final AppState state = AppState(core, clock: () => midday);
    await state.loadStatus();
    await state.refresh();
    expect(state.todayDownBytes, 0);
    expect(state.todayUpBytes, 0);
    expect(state.yesterdayBytes, greaterThan(0),
        reason: 'the day before is still there; it just is not today');
    expect(midnightSecond, greaterThan(0));
  });

  test('the day total survives a restart', () async {
    /* The app is closed and opened again on the same day. The totals come from
       the core's stored history, not from anything held in memory, so a restart
       must not reset them. */
    final DateTime midday = DateTime(2026, 12, 14, 12, 0);
    final FakeCore core =
        FakeCore(nowSeconds: midday.millisecondsSinceEpoch ~/ 1000);
    final AppState first = AppState(core, clock: () => midday);
    await first.loadStatus();
    await first.refresh();
    final int beforeRestart = first.todayDownBytes + first.todayUpBytes;
    expect(beforeRestart, greaterThan(0));

    // Same stored history, a fresh process.
    final AppState second = AppState(core, clock: () => midday);
    await second.loadStatus();
    await second.refresh();
    expect(second.todayDownBytes + second.todayUpBytes, beforeRestart,
        reason: 'the day total is read from the stored history, not from memory');
  });
}

/// A core that has history, but nothing at all since local midnight.
class _QuietToday extends FakeCore {
  _QuietToday({required int nowSeconds}) : super(nowSeconds: nowSeconds);

  @override
  Future<Map<String, dynamic>> query(String method,
      [Map<String, Object?> params = const <String, Object?>{}]) async {
    final int from = (params['from'] as int?) ?? 0;
    final int midnight = DateTime(2026, 12, 14).millisecondsSinceEpoch ~/ 1000;
    if (method == 'history.series' && from >= midnight) {
      return <String, dynamic>{'points': <dynamic>[]};
    }
    return super.query(method, params);
  }
}
