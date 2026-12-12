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
    this.nowSeconds,
  });

  final List<Map<String, dynamic>> apps;
  final List<Map<String, dynamic>> limits;
  final List<Map<String, dynamic>> rules;
  bool elevated;
  bool taskExists;
  final String? startError;
  final List<Map<String, dynamic>> limitEvents;

  /// A fixed clock, so a golden image does not depend on when it was rendered.
  final int? nowSeconds;
  final List<String> requests = <String>[];
  /// Strings for the app's own settings, and the rectangle's four switches,
  /// which are booleans.
  final Map<String, dynamic> settings = <String, dynamic>{};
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
        /* The per-program rows are a split of the same total the charts draw,
         * so the fixture cannot show 4.7 GB of programs under a 908 MB day. */
        final int from = (params['from'] as int?) ?? 0;
        final int to = (params['to'] as int?) ?? 0;
        final int total = _totalBetween(from, to);
        const List<double> weights = <double>[0.6, 0.25, 0.15];
        return <String, dynamic>{
          'apps': <Map<String, dynamic>>[
            for (int i = 0; i < apps.length && i < weights.length; ++i)
              <String, dynamic>{
                'app_id': apps[i]['app_id'],
                'name': apps[i]['name'],
                'bytes': (total * weights[i]).round(),
              },
          ],
        };
      case 'history.by_app_hour':
        /* The same hours, split by the same weights as the totals, and split by
         * subtraction so the three programs add up to the hour exactly: two
         * charts on one screen that disagree are worse than one chart. */
        final int now = nowSeconds ?? DateTime.now().millisecondsSinceEpoch ~/ 1000;
        final List<Map<String, dynamic>> hours = _hourly(now);
        return <String, dynamic>{
          'apps': <Map<String, dynamic>>[
            for (int i = 0; i < apps.length && i < 3; ++i)
              <String, dynamic>{
                'app_id': apps[i]['app_id'],
                'name': apps[i]['name'],
                'bytes': hours.fold<int>(0,
                    (int sum, Map<String, dynamic> h) => sum + _share(h['bytes'] as int, i)),
                'points': <Map<String, dynamic>>[
                  for (final Map<String, dynamic> h in hours)
                    <String, dynamic>{
                      'ts': h['ts'],
                      'bytes': _share(h['bytes'] as int, i),
                    },
                ],
              },
          ],
        };
      case 'limits.list':
        return <String, dynamic>{'limits': limits};
      case 'rules.list':
        return <String, dynamic>{'rules': rules};
      case 'widget.settings':
        return <String, dynamic>{
          'always_on_top': settings['always_on_top'] ?? true,
          'on_desktop': settings['on_desktop'] ?? false,
          'click_through': settings['click_through'] ?? false,
          'hide_on_fullscreen': settings['hide_on_fullscreen'] ?? true,
          'hotkey_mouse_back': settings['hotkey_mouse_back'] ?? true,
          'hotkey_dashboard': settings['hotkey_dashboard'] ?? true,
        };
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
        final int now = nowSeconds ?? DateTime.now().millisecondsSinceEpoch ~/ 1000;
        final int granularity = (params['granularity'] as int?) ?? 60;
        final int from = (params['from'] as int?) ?? (now - 1800);
        if (granularity >= 86400) {
          // Day totals are the sums of the same hours the 24-hour chart draws,
          // so the headline and the charts cannot disagree.
          final int todayStart = _dayStart(now);
          final List<int> perDay = List<int>.filled(7, 0);
          for (final Map<String, dynamic> point in _hourly(now)) {
            final int dayIndex = (todayStart - _dayStart(point['ts'] as int)) ~/ 86400;
            if (dayIndex < 0 || dayIndex > 6) continue;
            perDay[dayIndex] += point['bytes'] as int;
          }
          const List<int> earlier = <int>[1200000000, 400000000, 900000000, 250000000, 700000000];
          for (int d = 2; d < 7; ++d) {
            perDay[d] = earlier[d - 2];
          }
          return <String, dynamic>{
            'points': <Map<String, dynamic>>[
              for (int d = 0; d < 7; ++d) ...<Map<String, dynamic>>[
                <String, dynamic>{
                  'ts': todayStart - d * 86400,
                  'dir': 0,
                  'bytes': perDay[d] * 9 ~/ 10,
                },
                <String, dynamic>{
                  'ts': todayStart - d * 86400,
                  'dir': 1,
                  'bytes': perDay[d] - perDay[d] * 9 ~/ 10,
                },
              ],
            ],
          };
        }
        if (granularity >= 3600) {
          return <String, dynamic>{
            'points': <Map<String, dynamic>>[
              for (final Map<String, dynamic> point in _hourly(now))
                if ((point['ts'] as int) >= from) point,
            ],
          };
        }
        return <String, dynamic>{
          'points': <Map<String, dynamic>>[
            for (int i = 0; i < 20; ++i) ...<Map<String, dynamic>>[
              <String, dynamic>{'ts': now - i * 60, 'dir': 0, 'bytes': 40000000 + i * 3000000},
              <String, dynamic>{'ts': now - i * 60, 'dir': 1, 'bytes': 3000000 + i * 400000},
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
    if (method == 'widget.settings.set') {
      settings['always_on_top'] = params['always_on_top'] == 1;
      settings['on_desktop'] = params['on_desktop'] == 1;
      settings['click_through'] = params['click_through'] == 1;
      settings['hide_on_fullscreen'] = params['hide_on_fullscreen'] == 1;
      return <String, dynamic>{'saved': true};
    }
    if (method == 'settings.update') {
      settings[params['key'] as String? ?? ''] = params['value'] as String? ?? '';
      return <String, dynamic>{'saved': true};
    }
    return <String, dynamic>{'ok': true};
  }

  static int _dayStart(int second) {
    final DateTime t = DateTime.fromMillisecondsSinceEpoch(second * 1000);
    return DateTime(t.year, t.month, t.day).millisecondsSinceEpoch ~/ 1000;
  }

  /// Twenty-four hours with a shape: a busy hour every sixth, a quiet stretch
  /// between, so the columns can be read instead of a flat line.
  static List<Map<String, dynamic>> _hourly(int now) {
    final int hourStart = (now ~/ 3600) * 3600;
    final List<Map<String, dynamic>> points = <Map<String, dynamic>>[];
    for (int h = 0; h < 24; ++h) {
      final int ts = hourStart - h * 3600;
      final bool busy = h % 6 == 0;
      final bool quiet = h % 6 >= 3;
      final int down = busy ? 180000000 : (quiet ? 4000000 : 45000000);
      final int up = busy ? 12000000 : (quiet ? 400000 : 3000000);
      points.add(<String, dynamic>{'ts': ts, 'dir': 0, 'bytes': down});
      points.add(<String, dynamic>{'ts': ts, 'dir': 1, 'bytes': up});
    }
    return points;
  }

  /// The total the charts would report for this window, from the same hours.
  int _totalBetween(int from, int to) {
    final int now = nowSeconds ?? DateTime.now().millisecondsSinceEpoch ~/ 1000;
    final int span = to - from;
    if (span > 26 * 3600) {
      // A month-scale range: a steady figure, split by the same weights.
      return 40000000000;
    }
    int total = 0;
    for (final Map<String, dynamic> point in _hourly(now)) {
      final int ts = point['ts'] as int;
      if (ts < from || ts >= to) continue;
      total += point['bytes'] as int;
    }
    return total;
  }

  /// 60%, then 25%, then the remainder, so three shares of one hour add up to
  /// the hour rather than to something near it.
  static int _share(int bytes, int index) {
    if (index == 0) return bytes * 60 ~/ 100;
    if (index == 1) return bytes * 25 ~/ 100;
    return bytes - bytes * 60 ~/ 100 - bytes * 25 ~/ 100;
  }
}
