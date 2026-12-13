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
    // The one program the strip names: the last to use the connection, with
    // its own rate, which is a different program from the day's biggest.
    lastAppName: 'chrome.exe',
    lastAppBps: 900000,
  );

  List<TrafficBucket> buckets() => List<TrafficBucket>.generate(
        24,
        (int i) => TrafficBucket(startSecond: i * 5, down: 1000 * (i + 1), up: 200 * i),
      );

  testWidgets('shows the live figures, the last program and no chrome', (WidgetTester tester) async {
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
              ),
            ),
          ),
        ),
      ),
    );

    expect(find.text('1.85'), findsOneWidget); // Mbps, trimmed
    expect(find.text('240'), findsOneWidget); // Kbps
    /* One line, and it is the last program: no Show all, no list, no link. */
    expect(find.text('chrome.exe'), findsOneWidget);
    expect(find.text('Show all'), findsNothing);
    expect(find.byType(InkWell), findsNothing);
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
                rtl: true,
                compact: true,
              ),
            ),
          ),
        ),
      ),
    );
    expect(tester.takeException(), isNull);
    expect(find.text('chrome.exe'), findsOneWidget);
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
