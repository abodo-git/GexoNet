import 'dart:async';

import 'package:gexonet/core/network_core.dart';

/// A core that answers from memory, so the screens can be tested without
/// Windows, ETW or a database.
class FakeCore implements NetworkCore {
  FakeCore({
    this.apps = const <Map<String, dynamic>>[],
    this.limits = const <Map<String, dynamic>>[],
    this.rules = const <Map<String, dynamic>>[],
    this.elevated = true,
    this.taskExists = true,
    this.startError,
    this.limitEvents = const <Map<String, dynamic>>[],
  });

  final List<Map<String, dynamic>> apps;
  final List<Map<String, dynamic>> limits;
  final List<Map<String, dynamic>> rules;
  bool elevated;
  bool taskExists;
  final String? startError;
  final List<Map<String, dynamic>> limitEvents;
  final List<String> requests = <String>[];
  final Map<String, String> settings = <String, String>{};
  final StreamController<LiveSnapshot> _ticks = StreamController<LiveSnapshot>.broadcast();

  @override
  Future<void> start() async {
    if (startError != null) throw Exception(startError);
  }

  @override
  Future<void> stop() async {}

  @override
  Stream<LiveSnapshot> get ticks => _ticks.stream;

  @override
  Future<LiveSnapshot> snapshot() async => const LiveSnapshot(
        downBps: 1000000,
        upBps: 200000,
        topAppId: 1,
        topAppBps: 400000,
        events: 10,
        bytes: 1000,
        lostEvents: 0,
        decodeFailures: 0,
        lateEvents: 0,
        lateBytes: 0,
      );

  @override
  Future<Map<String, dynamic>> query(String method,
      [Map<String, Object?> params = const <String, Object?>{}]) async {
    switch (method) {
      case 'history.top_apps':
        return <String, dynamic>{'apps': apps};
      case 'limits.list':
        return <String, dynamic>{'limits': limits};
      case 'rules.list':
        return <String, dynamic>{'rules': rules};
      case 'app.status':
        return <String, dynamic>{'elevated': elevated, 'task': taskExists};
      case 'limits.events':
        return <String, dynamic>{
          'events': <Map<String, dynamic>>[
            for (final Map<String, dynamic> e in limitEvents)
              <String, dynamic>{
                'id': 1,
                'limit_id': 1,
                'period_start': 0,
                'bytes_used': 5000000000,
                'kind': e['kind'],
                'fired_at': DateTime.now().millisecondsSinceEpoch ~/ 1000,
              },
          ],
        };
      case 'history.series':
        final int now = DateTime.now().millisecondsSinceEpoch ~/ 1000;
        final int granularity = (params['granularity'] as int?) ?? 60;
        if (granularity >= 86400) {
          return <String, dynamic>{
            'points': <Map<String, dynamic>>[
              for (int d = 0; d < 7; ++d) ...<Map<String, dynamic>>[
                <String, dynamic>{'ts': now - d * 86400, 'dir': 0, 'bytes': 900000000 + d * 10000000},
                <String, dynamic>{'ts': now - d * 86400, 'dir': 1, 'bytes': 80000000},
              ],
            ],
          };
        }
        if (granularity >= 3600) {
          return <String, dynamic>{
            'points': <Map<String, dynamic>>[
              for (int h = 0; h < 24; ++h) ...<Map<String, dynamic>>[
                <String, dynamic>{'ts': now - h * 3600, 'dir': 0, 'bytes': 40000000 + h * 1000000},
                <String, dynamic>{'ts': now - h * 3600, 'dir': 1, 'bytes': 3000000},
              ],
            ],
          };
        }
        return <String, dynamic>{
          'points': <Map<String, dynamic>>[
            for (int i = 0; i < 20; ++i) ...<Map<String, dynamic>>[
              <String, dynamic>{
                'ts': now - i * 60,
                'dir': 0,
                'bytes': 40000000 + i * 3000000,
              },
              <String, dynamic>{
                'ts': now - i * 60,
                'dir': 1,
                'bytes': 3000000 + i * 400000,
              },
            ],
          ],
        };
      case 'settings.get':
        return <String, dynamic>{'value': settings[params['key'] as String? ?? '']};
      case 'snapshot.live':
        final LiveSnapshot s = await snapshot();
        return <String, dynamic>{
          'down_bps': s.downBps,
          'up_bps': s.upBps,
          'top_app_id': s.topAppId,
          'top_app_bps': s.topAppBps,
          'events': s.events,
          'bytes': s.bytes,
          'lost_events': 0,
          'decode_failures': 0,
          'late_events': 0,
          'late_bytes': 0,
        };
    }
    return <String, dynamic>{};
  }

  @override
  Future<Map<String, dynamic>> request(String method,
      [Map<String, Object?> params = const <String, Object?>{}]) async {
    requests.add(method);
    if (method == 'settings.update') {
      settings[params['key'] as String? ?? ''] = params['value'] as String? ?? '';
      return <String, dynamic>{'saved': true};
    }
    return <String, dynamic>{'ok': true};
  }
}
