import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/chart/minute_buckets.dart';
import 'package:gexonet/core/network_core.dart';
import 'package:gexonet/widgets/traffic_card.dart';

/// Renders the rectangle to an image so the layout can be looked at, not
/// inferred from constraints. Arabic and English, compact and normal.
void main() {
  const LiveSnapshot snapshot = LiveSnapshot(
    downBps: 42500000,
    upBps: 3100000,
    topAppId: 7,
    topAppBps: 18400000,
    events: 1000,
    bytes: 12884901888,
    lostEvents: 0,
    decodeFailures: 0,
    lateEvents: 0,
    lateBytes: 0,
  );

  List<TrafficBucket> buckets() => List<TrafficBucket>.generate(24, (int i) {
        final int wave = (i % 6) * 900000;
        return TrafficBucket(startSecond: i * 5, down: 1500000 + wave, up: 300000 + i * 20000);
      });

  Future<void> pump(WidgetTester tester, {required bool rtl, required bool compact, required double w, required double h}) {
    return tester.pumpWidget(
      MaterialApp(
        home: Directionality(
          textDirection: rtl ? TextDirection.rtl : TextDirection.ltr,
          child: Scaffold(
            backgroundColor: const Color(0xFF3A3F46),
            body: Center(
              child: SizedBox(
                width: w,
                height: h,
                child: TrafficCard(
                  buckets: buckets(),
                  snapshot: snapshot,
                  topProgramName: rtl ? 'كروم' : 'chrome.exe',
                  rtl: rtl,
                  compact: compact,
                ),
              ),
            ),
          ),
        ),
      ),
    );
  }

  testWidgets('golden english normal', (WidgetTester tester) async {
    await pump(tester, rtl: false, compact: false, w: 320, h: 190);
    await expectLater(find.byType(TrafficCard), matchesGoldenFile('goldens/card_en.png'));
  });

  testWidgets('golden arabic compact', (WidgetTester tester) async {
    await pump(tester, rtl: true, compact: true, w: 240, h: 130);
    await expectLater(find.byType(TrafficCard), matchesGoldenFile('goldens/card_ar.png'));
  });
}
