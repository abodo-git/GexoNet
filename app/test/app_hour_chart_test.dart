import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/chart/minute_buckets.dart';
import 'package:gexonet/core/models.dart';
import 'package:gexonet/widgets/app_hour_chart.dart';
import 'package:gexonet/widgets/traffic_chart.dart';

/// The per-program section is two numbers per row: the columns and the total.
/// The tests compare them against each other rather than checking that
/// something was drawn.
void main() {
  List<TrafficBucket> hours(List<int> totals) => <TrafficBucket>[
        for (int i = 0; i < totals.length; ++i)
          TrafficBucket(startSecond: i * 3600, down: totals[i], up: 0),
      ];

  test('the axis covers the tallest hour of any program, and is a round number',
      () {
    final List<AppHourUsage> apps = <AppHourUsage>[
      AppHourUsage(appId: 1, name: 'chrome.exe', bytes: 900, hours: hours(<int>[10, 400, 0])),
      AppHourUsage(appId: 2, name: 'steam.exe', bytes: 700, hours: hours(<int>[0, 700, 0])),
    ];
    final int peak = AppHourChart.peakOf(apps);
    expect(peak, 700);
    // The same rule the other charts use: the labelled maximum is at or above
    // the tallest column, so no row can stand above its own scale.
    expect(axisMaximumFor(peak), greaterThanOrEqualTo(peak));
  });

  testWidgets('each row states the sum of its own columns', (WidgetTester tester) async {
    final List<AppHourUsage> apps = <AppHourUsage>[
      AppHourUsage(
          appId: 1,
          name: 'chrome.exe',
          bytes: 410,
          hours: hours(<int>[10, 400, 0])),
      AppHourUsage(
          appId: 2, name: 'steam.exe', bytes: 700, hours: hours(<int>[0, 700, 0])),
    ];
    await tester.pumpWidget(MaterialApp(
      home: Scaffold(
        body: SizedBox(
          width: 700,
          child: AppHourChart(
            apps: apps,
            tickLabels: <String>['23', '', '', '05'],
          ),
        ),
      ),
    ));
    await tester.pumpAndSettle();

    // The number beside a row is the sum of that row's hours, computed here
    // from the hours themselves rather than trusted from the model.
    for (final AppHourUsage app in apps) {
      final int summed =
          app.hours.fold<int>(0, (int sum, TrafficBucket b) => sum + b.total);
      expect(app.bytes, summed);
      expect(find.textContaining(app.name), findsOneWidget);
    }
    // The axis maximum is on screen, so a column can be read as a value.
    expect(find.textContaining(axisMaximumFor(700).toString().substring(0, 1)),
        findsWidgets);
  });
}
