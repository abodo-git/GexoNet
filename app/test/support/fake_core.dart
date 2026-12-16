import 'dart:async';

import 'package:gexonet/core/network_core.dart';

/// A core that answers from memory, so the screens can be tested without
/// Windows, ETW or a database.
class FakeCore implements NetworkCore {
  FakeCore({
    this.apps = const <Map<String, dynamic>>[],
    List<Map<String, dynamic>> limits = const <Map<String, dynamic>>[],
    this.rules = const <Map<String, dynamic>>[],
    this.elevated = true,
    this.taskExists = true,
    this.startError,
    this.limitEvents = const <Map<String, dynamic>>[],
    this.nowSeconds,
    this.eventAgeSeconds = 0,
    this.failHistory = false,
    this.emptyHistory = false,
    /* A series with a shape. Without it every minute carries the same traffic and
     * the chart is a flat wall, which cannot show a peak - and a golden of a flat
     * chart cannot test anything about the chart's shape. */
    this.minutePattern,
    this.quietYesterday = false,
    this.refuseRules = false,
    this.refuseLimits = false,
  }) : initialLimits = limits;

  final List<Map<String, dynamic>> apps;
  late final List<Map<String, dynamic>> limits =
      List<Map<String, dynamic>>.of(initialLimits);
  final List<Map<String, dynamic>> initialLimits;
  final List<Map<String, dynamic>> rules;
  bool elevated;
  bool taskExists;
  final String? startError;
  final List<Map<String, dynamic>> limitEvents;

  /// A fixed clock, so a golden image does not depend on when it was rendered.
  final int? nowSeconds;

  /// How long ago the newest budget event happened, for the cases where the
  /// difference between "now" and "last night" is the whole question.
  final int eventAgeSeconds;

  /// The strip's appearance as the core would return it, and the sentence it
  /// refuses a change with when a test wants one.
  Map<String, dynamic> appearance = <String, dynamic>{
    'view': 2,
    'bars': 0,
    'background': '#1B1D21',
    'text': '#F2F3F5',
    'down': '#2F9E8F',
    'up': '#D98324',
  };
  String? appearanceRefusal;

  /// What Windows Firewall reports it has, as the core would return it.
  List<Map<String, dynamic>> firewallPresent = <Map<String, dynamic>>[];

  /// Set to make the firewall read itself fail, which is not the same as an
  /// empty firewall.
  String? firewallReadError;

  /// Makes the history reads fail, for the case where the database stops
  /// answering while the meter keeps measuring.
  bool failHistory;

  /// Makes the firewall refuse a rule, the way Windows does under policy.
  bool refuseRules;

  /// Makes the core refuse a budget, the way it refuses a field out of range.
  bool refuseLimits;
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

  /// Pushes one live tick, so a test can control when the figures arrive and
  /// when they stop.
  void emitTick(LiveSnapshot snapshot) => _ticks.add(snapshot);

  /// Set to make the fake report a failed save, the way a full disk does.
  int persistFailures = 0;
  int unsavedBytes = 0;
  int discardedBytes = 0;

  /// Windows ended the measurement session, for the screens that have to say
  /// why a figure is zero or a list is empty.
  bool etwEnded = false;

  /// A week with traffic but yesterday quiet, for the empty-day sentence.
  bool quietYesterday = false;

  /// Nothing ever recorded: the fixture of a machine that has just been
  /// switched on, which is what the first run is about.
  bool emptyHistory = false;

  /// Whether the first run has been answered. True by default, because every
  /// test that is not about the first run is about a window that has been used.
  bool welcomed = true;

  /// The mode the first run wrote, when a test cares.
  int? mode;

  @override
  Future<LiveSnapshot> snapshot() async => LiveSnapshot(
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
        etwEnded: etwEnded,
        persistFailures: persistFailures,
        unsavedBytes: unsavedBytes,
        discardedBytes: discardedBytes,
      );

  @override
  Future<Map<String, dynamic>> query(String method,
      [Map<String, Object?> params = const <String, Object?>{}]) async {
    if (failHistory && method.startsWith('history.')) {
      throw Exception('the database is not answering');
    }
    if (emptyHistory && method.startsWith('history.')) {
      return <String, dynamic>{
        'points': <Map<String, dynamic>>[],
        'apps': <Map<String, dynamic>>[],
        'hours': <Map<String, dynamic>>[],
        'rules': <Map<String, dynamic>>[],
      };
    }
    switch (method) {
      case 'history.top_apps':
        /* The per-program rows are a split of the same total the charts draw,
         * so the fixture cannot show 4.7 GB of programs under a 908 MB day. */
        final int from = (params['from'] as int?) ?? 0;
        final int to = (params['to'] as int?) ?? 0;
        final int total = _bytesBetween(from, to);
        return <String, dynamic>{
          'apps': <Map<String, dynamic>>[
            for (int i = 0; i < apps.length && i < 3; ++i)
              <String, dynamic>{
                'app_id': apps[i]['app_id'],
                'name': apps[i]['name'],
                'bytes': _share(total, i),
                'is_system': apps[i]['is_system'] == true,
              },
          ],
        };
      case 'history.by_app_hour':
        /* The same hours, split by the same shares as the totals and by
         * subtraction, so the three programs add up to the hour exactly: two
         * charts on one screen that disagree are worse than one chart. */
        final int from = (params['from'] as int?) ?? 0;
        final int to = (params['to'] as int?) ?? 0;
        final List<Map<String, dynamic>> hours = _hourPoints(from, to);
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
      case 'appearance.get':
        return <String, dynamic>{...appearance};
      case 'appearance.set':
        /* The core owns the rules (a pair of colours a person cannot read is
         * refused by number there). The fake refuses whatever a test tells it
         * to refuse, so the screen's handling of a refusal is on trial. */
        if (appearanceRefusal != null) {
          return <String, dynamic>{'saved': false, 'error': appearanceRefusal};
        }
        appearance = Map<String, dynamic>.from(method == 'appearance.set' ? params : const <String, dynamic>{});
        return <String, dynamic>{'saved': true, 'error': ''};
      case 'rules.list':
        return <String, dynamic>{'rules': rules};
      case 'firewall.present':
        /* The default is "the firewall has every rule the app wrote", which is
         * the healthy case; a test sets firewallPresent or firewallReadError to
         * exercise a rule that vanished or a firewall that cannot be read. */
        if (firewallReadError != null) {
          return <String, dynamic>{'error': firewallReadError};
        }
        return <String, dynamic>{'rules': firewallPresent};
      case 'widget.settings':
        return <String, dynamic>{
          'always_on_top': settings['always_on_top'] ?? true,
          'on_desktop': settings['on_desktop'] ?? false,
          'click_through': settings['click_through'] ?? false,
          'hide_on_fullscreen': settings['hide_on_fullscreen'] ?? true,
          'hotkey_mouse_back': settings['hotkey_mouse_back'] ?? true,
          'hotkey_dashboard': settings['hotkey_dashboard'] ?? true,
          'stay_after_exit': settings['stay_after_exit'] ?? false,
          'rectangle_visible': settings['rectangle_visible'] ?? true,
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
                // The program the event recorded, as the core writes it.
                'app_id': e['app_id'] ?? 0,
                'app_name': e['app_name'] ?? '',
                'fired_at': DateTime.now().millisecondsSinceEpoch ~/ 1000 - eventAgeSeconds,
              },
          ],
        };
      case 'history.series':
        if (quietYesterday) {
          final int now = nowSeconds ?? DateTime.now().millisecondsSinceEpoch ~/ 1000;
          final int from = (params['from'] as int?) ?? (now - 1800);
          final int to = (params['to'] as int?) ?? (now + 60);
          /* Yesterday quiet: only the day before yesterday and older carry
           * traffic, which is what a real quiet day looks like. */
          final List<Map<String, dynamic>> points = <Map<String, dynamic>>[];
          for (int ts = (from ~/ 86400) * 86400; ts < to; ts += 86400) {
            final bool isYesterday = ts <= now - 86400 && ts > now - 2 * 86400;
            if (isYesterday) continue;
            points.add(<String, dynamic>{'ts': ts, 'dir': 0, 'bytes': 5000000});
            points.add(<String, dynamic>{'ts': ts, 'dir': 1, 'bytes': 1000000});
          }
          return <String, dynamic>{'points': points};
        }
        final int now = nowSeconds ?? DateTime.now().millisecondsSinceEpoch ~/ 1000;
        final int granularity = (params['granularity'] as int?) ?? 60;
        final int from = (params['from'] as int?) ?? (now - 1800);
        final int to = (params['to'] as int?) ?? (now + 60);
        /* Every window is a slice of the same story, at whatever resolution was
         * asked for. The minute view divides an hour by sixty rather than
         * inventing its own numbers, so the last half hour and the last day are
         * the same traffic seen two ways. */
        final int step = granularity >= 3600 ? 3600 : 60;
        final Map<int, int> buckets = <int, int>{};
        for (int ts = (from ~/ step) * step; ts < to; ts += step) {
          if (ts < from) continue;
          /* A day bucket is a local calendar day, the same rule the core uses:
           * bucketing by 86400-second blocks puts a boundary an hour out on the
           * two days a year the offset moves, and the chart then prints the same
           * weekday twice. */
          final int bucket;
          if (granularity >= 86400) {
            final DateTime at = DateTime.fromMillisecondsSinceEpoch(ts * 1000);
            bucket = DateTime(at.year, at.month, at.day).millisecondsSinceEpoch ~/ 1000;
          } else {
            bucket = (ts ~/ granularity) * granularity;
          }
          final List<int>? pattern = minutePattern;
          final int index = buckets.length;
          final int bytes = (step != 3600 && pattern != null && index < pattern.length)
              ? pattern[index]
              : (step == 3600 ? _hourBytes(ts) : _hourBytes(ts) ~/ 60);
          buckets[bucket] = (buckets[bucket] ?? 0) + bytes;
        }
        return <String, dynamic>{
          'points': <Map<String, dynamic>>[
            for (final int bucket in buckets.keys.toList()..sort()) ...<Map<String, dynamic>>[
              <String, dynamic>{
                'ts': bucket,
                'dir': 0,
                'bytes': buckets[bucket]! * 9 ~/ 10,
              },
              <String, dynamic>{
                'ts': bucket,
                'dir': 1,
                'bytes': buckets[bucket]! - buckets[bucket]! * 9 ~/ 10,
              },
            ],
          ],
        };
      case 'settings.get':
        final String key = params['key'] as String? ?? '';
        if (key == 'welcomed') return <String, dynamic>{'value': welcomed ? '1' : ''};
        if (key == 'mode') return <String, dynamic>{'value': mode?.toString() ?? ''};
        return <String, dynamic>{'value': settings[key]};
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
          'persist_failures': s.persistFailures,
          'unsaved_bytes': s.unsavedBytes,
          'discarded_bytes': s.discardedBytes,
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
      settings['stay_after_exit'] = params['stay_after_exit'] == 1;
      settings['rectangle_visible'] = params['rectangle_visible'] == 1;
      return <String, dynamic>{'saved': true};
    }
    if (method == 'rules.set' && refuseRules) {
      return <String, dynamic>{
        'id': 0,
        'applied': false,
        'error': 'the firewall policy is managed',
      };
    }
    if (method == 'limits.upsert' && refuseLimits) {
      /* The core names the field and both bounds; the window's job is to show
       * that sentence, not to write its own. */
      return <String, dynamic>{'error': 'warn_percent must be between 1 and 100'};
    }
    if (method == 'limits.upsert') {
      /* Recorded where limits.list reads, so a test can prove the package step
       * wrote what the Limits screen would have written. An id in the request
       * updates that row, as the core does; without one the row is new. */
      final int? existing = (params['id'] as num?)?.toInt();
      if (existing != null && existing > 0) {
        final int at = limits.indexWhere((Map<String, dynamic> l) => l['id'] == existing);
        if (at >= 0) {
          limits[at] = <String, dynamic>{...limits[at], ...params};
          return <String, dynamic>{'id': existing};
        }
      }
      limits.add(<String, dynamic>{
        'id': limits.length + 1,
        ...params,
      });
      return <String, dynamic>{'id': limits.length};
    }
    if (method == 'settings.update') {
      final String key = params['key'] as String? ?? '';
      final String value = params['value'] as String? ?? '';
      settings[key] = value;
      if (key == 'welcomed') welcomed = value == '1';
      if (key == 'mode') mode = int.tryParse(value);
      return <String, dynamic>{'saved': true};
    }
    return <String, dynamic>{'ok': true};
  }

  /// One hour of traffic, decided by the hour of the day and nothing else.
  ///
  /// Everything the fixture shows is a window over this: the last twenty-four
  /// hours, the week, yesterday's headline, the per-program rows. Windows differ
  /// in what they cover, never in what happened, so two numbers on one screen can
  /// only disagree by as much as their windows do.
  /// When set, the minute buckets carry these bytes in order instead of the
  /// smooth hourly curve: a fixture with a peak in it.
  final List<int>? minutePattern;

  static int _hourBytes(int hourStartSecond) {
    final DateTime t = DateTime.fromMillisecondsSinceEpoch(hourStartSecond * 1000);
    final int slot = t.hour % 6;
    final int base = slot == 4
        ? 192000000 // a busy hour, four times a day
        : (slot == 0 || slot == 1 ? 48000000 : 4400000);
    /* And one day is not another. Seven identical days would make the week
     * chart the same picture whatever maximum it was drawn against, so the
     * fixture would stop being able to show a scaling bug at all. */
    const List<int> dayPercent = <int>[100, 45, 110, 90, 105, 40, 130]; // Mon..Sun
    return base * dayPercent[t.weekday - 1] ~/ 100;
  }

  /// Every whole hour that starts inside [from, to), which is how the app asks:
  /// on hour boundaries, so a window is a whole number of hours.
  static int _bytesBetween(int from, int to) {
    int total = 0;
    for (int ts = (from ~/ 3600) * 3600; ts < to; ts += 3600) {
      if (ts < from) continue;
      total += _hourBytes(ts);
    }
    return total;
  }

  static List<Map<String, dynamic>> _hourPoints(int from, int to) {
    final List<Map<String, dynamic>> points = <Map<String, dynamic>>[];
    for (int ts = (from ~/ 3600) * 3600; ts < to; ts += 3600) {
      if (ts < from) continue;
      points.add(<String, dynamic>{'ts': ts, 'bytes': _hourBytes(ts)});
    }
    return points;
  }

  /// 60%, then 25%, then the remainder, so three shares of one hour add up to
  /// the hour rather than to something near it.
  static int _share(int bytes, int index) {
    if (index == 0) return bytes * 60 ~/ 100;
    if (index == 1) return bytes * 25 ~/ 100;
    return bytes - bytes * 60 ~/ 100 - bytes * 25 ~/ 100;
  }
}
