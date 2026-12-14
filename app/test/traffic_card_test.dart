import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/chart/minute_buckets.dart';
import 'package:gexonet/core/network_core.dart';
import 'package:gexonet/widgets/traffic_card.dart';
import 'package:gexonet/widgets/traffic_columns.dart';

void main() {
  stripNothingYetTests();
  programLineNeedsASubjectTests();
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

/// Nothing measured is not a chart of zeros: the space carries words.
void stripNothingYetTests() {
  testWidgets('a strip with nothing measured draws words, not a row of zero columns',
      (WidgetTester tester) async {
    await tester.pumpWidget(MaterialApp(
      home: Scaffold(
        body: SizedBox(
          width: 520,
          height: 150,
          child: TrafficCard(
            buckets: <TrafficBucket>[
              for (int i = 0; i < 24; ++i)
                TrafficBucket(startSecond: i * 5, down: 0, up: 0),
            ],
            snapshot: const LiveSnapshot(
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
            ),
            rtl: false,
            compact: false,
            downLabel: 'Down',
            upLabel: 'Up',
            totalLabel: 'Today',
            peakLabel: 'Fastest',
            todayLabel: 'Today',
            nothingYetLabel: 'Nothing yet',
          ),
        ),
      ),
    ));
    await tester.pumpAndSettle();

    expect(find.text('Nothing yet'), findsOneWidget);
    // And no chart painter under it: a chart of nothing is a picture of a
    // measurement that did not happen.
    final Iterable<CustomPaint> paints = tester.widgetList<CustomPaint>(find.byType(CustomPaint));
    expect(paints.where((CustomPaint c) => c.painter is TrafficColumnPainter), isEmpty);
  });
}

/// A line with no subject is not a line: the strip draws the program row only
/// when there is a program to name, whatever the meter is doing.
void programLineNeedsASubjectTests() {
  const LiveSnapshot running = LiveSnapshot(
    downBps: 42500000,
    upBps: 3100000,
    topAppId: 7,
    topAppBps: 18400000,
    events: 10,
    bytes: 1000,
    lostEvents: 0,
    decodeFailures: 0,
    lateEvents: 0,
    lateBytes: 0,
  );

  Future<void> pump(WidgetTester tester, LiveSnapshot snapshot) => tester.pumpWidget(
        MaterialApp(
          home: Scaffold(
            body: SizedBox(
              width: 520,
              height: 150,
              child: TrafficCard(
                buckets: <TrafficBucket>[
                  for (int i = 0; i < 12; ++i)
                    TrafficBucket(startSecond: i * 5, down: 1000000, up: 200000),
                ],
                snapshot: snapshot,
                rtl: false,
                compact: false,
                downLabel: 'Down',
                upLabel: 'Up',
                totalLabel: 'Today',
                peakLabel: 'Fastest',
                todayLabel: 'Today',
              ),
            ),
          ),
        ),
      );

  testWidgets('a running strip with no program named draws no program row',
      (WidgetTester tester) async {
    await pump(tester, running);
    await tester.pumpAndSettle();
    // The header still says 42.5 Mbps; a "0 bps" line under it would contradict
    // the figure above it.
    expect(find.textContaining('42.5'), findsOneWidget);
    expect(find.text('0 bps'), findsNothing);
  });

  testWidgets('a named program draws its own rate', (WidgetTester tester) async {
    await pump(
        tester,
        const LiveSnapshot(
          downBps: 42500000,
          upBps: 3100000,
          topAppId: 7,
          topAppBps: 18400000,
          lastAppName: 'chrome.exe',
          lastAppBps: 18400000,
          events: 10,
          bytes: 1000,
          lostEvents: 0,
          decodeFailures: 0,
          lateEvents: 0,
          lateBytes: 0,
        ));
    await tester.pumpAndSettle();
    expect(find.text('chrome.exe'), findsOneWidget);
    expect(find.textContaining('18.4'), findsOneWidget);
  });
}
