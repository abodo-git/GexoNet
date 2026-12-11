import 'dart:convert';

import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/core/network_core.dart';

void main() {
  test('parses the exact payload the native core emits', () {
    const String payload =
        '{"down_bps":1850000,"up_bps":240000,"top_app_id":4242,"top_app_bps":900000,'
        '"events":12000,"bytes":98765432,"lost_events":0,"decode_failures":0,'
        '"late_events":3,"late_bytes":4096}';
    final LiveSnapshot s =
        LiveSnapshot.fromJson(jsonDecode(payload) as Map<String, dynamic>);
    expect(s.downBps, 1850000);
    expect(s.upBps, 240000);
    expect(s.topAppId, 4242);
    expect(s.topAppBps, 900000);
    expect(s.events, 12000);
    expect(s.bytes, 98765432);
    expect(s.lateEvents, 3);
    expect(s.lateBytes, 4096);
    expect(s.isDegraded, isTrue); // late events present
  });

  test('a healthy reading is not degraded', () {
    const LiveSnapshot healthy = LiveSnapshot(
      downBps: 1850000,
      upBps: 240000,
      topAppId: 4242,
      topAppBps: 900000,
      events: 12000,
      bytes: 98765432,
      lostEvents: 0,
      decodeFailures: 0,
      lateEvents: 0,
      lateBytes: 0,
    );
    expect(healthy.isDegraded, isFalse);
  });

  test('lost events or a late minute mark the reading as degraded', () {
    expect(
      const LiveSnapshot(
        downBps: 1,
        upBps: 1,
        topAppId: 0,
        topAppBps: 0,
        events: 1,
        bytes: 1,
        lostEvents: 4,
        decodeFailures: 0,
        lateEvents: 0,
        lateBytes: 0,
      ).isDegraded,
      isTrue,
    );
    expect(
      const LiveSnapshot(
        downBps: 1,
        upBps: 1,
        topAppId: 0,
        topAppBps: 0,
        events: 1,
        bytes: 1,
        lostEvents: 0,
        decodeFailures: 0,
        lateEvents: 1,
        lateBytes: 10,
      ).isDegraded,
      isTrue,
    );
  });
}
