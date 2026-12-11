import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/chart/minute_buckets.dart';
import 'package:gexonet/core/network_core.dart';
import 'package:gexonet/widgets/traffic_card.dart';

void main() {
  const LiveSnapshot snapshot = LiveSnapshot(
    downBps: 1850000,
    upBps: 240000,
    topAppId: 4,
    topAppBps: 900000,
    events: 10,
    bytes: 98765432,
    lostEvents: 0,
    decodeFailures: 0,
    lateEvents: 0,
    lateBytes: 0,
  );

  List<TrafficBucket> buckets() => List<TrafficBucket>.generate(
        24,
        (int i) => TrafficBucket(startSecond: i * 5, down: 1000 * (i + 1), up: 200 * i),
      );

  testWidgets('shows the live figures, the top program and no chrome', (WidgetTester tester) async {
    await tester.pumpWidget(
      MaterialApp(
        home: Scaffold(
          body: Center(
            child: SizedBox(
              width: 320,
              height: 200,
              child: TrafficCard(
                buckets: buckets(),
                snapshot: snapshot,
                topProgramName: 'chrome.exe',
              ),
            ),
          ),
        ),
      ),
    );

    expect(find.text('1.85'), findsOneWidget); // Mbps, trimmed
    expect(find.text('240'), findsOneWidget); // Kbps
    expect(find.text('chrome.exe'), findsOneWidget);
    expect(find.byType(CustomPaint), findsWidgets);
    // No frame, no title bar: no AppBar and no Card widget in the rectangle.
    expect(find.byType(AppBar), findsNothing);
    expect(find.byType(Card), findsNothing);
  });

  testWidgets('renders right to left without overflow', (WidgetTester tester) async {
    await tester.pumpWidget(
      MaterialApp(
        home: Scaffold(
          body: Center(
            child: SizedBox(
              width: 220,
              height: 130,
              child: TrafficCard(
                buckets: buckets(),
                snapshot: snapshot,
                topProgramName: 'كروم',
                rtl: true,
                compact: true,
              ),
            ),
          ),
        ),
      ),
    );
    expect(tester.takeException(), isNull);
    expect(find.text('كروم'), findsOneWidget);
  });

  testWidgets('an empty window still lays out', (WidgetTester tester) async {
    await tester.pumpWidget(
      MaterialApp(
        home: Scaffold(
          body: SizedBox(
            width: 200,
            height: 120,
            child: TrafficCard(
              buckets: const <TrafficBucket>[],
              snapshot: LiveSnapshot.empty,
            ),
          ),
        ),
      ),
    );
    expect(tester.takeException(), isNull);
    expect(find.text('0'), findsWidgets);
  });
}
