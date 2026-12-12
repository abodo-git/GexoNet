import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/app_state.dart';
import 'package:gexonet/chart/minute_buckets.dart';
import 'package:gexonet/core/models.dart';

import 'support/fake_core.dart';

/// Two charts on one screen: the whole machine's hours, and the same hours split
/// by program. If they disagree, one of them is lying, and the screen has no way
/// to tell him which.
void main() {
  test('the programs add up to the hours they were taken from', () async {
    // One clock for the app and the fixture, the same instant, or the fixture's
    // hours land outside the window the app asked for and the two charts
    // disagree for a reason nobody can see.
    final DateTime fixed = DateTime(2023, 11, 15, 14, 30);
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

    // Hour by hour, what the programs show is what the machine used. The
    // fixture splits each hour by subtraction, so this is exact.
    for (int hour = 0; hour < 24; ++hour) {
      final int fromApps = state.appHours
          .fold<int>(0, (int sum, AppHourUsage a) => sum + a.hours[hour].total);
      expect(fromApps, state.last24Hours[hour].total,
          reason: 'hour $hour: programs and machine disagree');
    }
  });
}
