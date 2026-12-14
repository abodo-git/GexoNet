/// The interface the UI talks to. Nothing above this line knows about Windows,
/// ETW or FFI, which is what keeps a phone build possible later.
library;

/// One live reading: current speeds, the top program right now, and the health
/// counters the diagnostics screen shows.
class LiveSnapshot {
  const LiveSnapshot({
    required this.downBps,
    required this.upBps,
    required this.topAppId,
    required this.topAppBps,
    required this.events,
    required this.bytes,
    required this.lostEvents,
    required this.decodeFailures,
    required this.lateEvents,
    required this.lateBytes,
    this.nameCacheHits = 0,
    this.nameLookupsFailed = 0,
    this.pidReuses = 0,
    this.unattributedEvents = 0,
    this.persistFailures = 0,
    this.unsavedBytes = 0,
    this.discardedBytes = 0,
    this.etwEnded = false,
    this.adapterDownBytes = 0,
    this.adapterUpBytes = 0,
    this.adapterUnattributedBytes = 0,
    this.lastAppName = '',
    this.lastAppBps = 0,
  });

  final double downBps;
  final double upBps;
  final int topAppId;
  final double topAppBps;
  final int events;
  final int bytes;
  final int lostEvents;
  final int decodeFailures;
  final int lateEvents;
  final int lateBytes;

  /// Flushes whose write failed, and the bytes they hold in memory waiting for
  /// a retry. The live figures keep counting while the record is behind, so
  /// without this a saved total that is low looks like a quiet network.
  /// How many transfers were named from the cache rather than a live lookup,
  /// and how many lookups failed outright. The window does not show these; the
  /// diagnostics do, and so does the packaging check.
  final int nameCacheHits;
  final int nameLookupsFailed;

  /// Pids whose owner changed under a cached identity: a different process
  /// reused the pid, and its bytes had to go to its own row.
  final int pidReuses;
  final int unattributedEvents;

  final int persistFailures;
  final int unsavedBytes;

  /// Bytes given up on because the write kept failing for hours. They never
  /// reached the record and never will.
  final int discardedBytes;

  /// True when Windows ended the ETW session without being asked to. The rates
  /// then decay to zero and an idle machine looks exactly the same.
  final bool etwEnded;

  /// Today as the network card saw it, and how much of that the app could not
  /// name. The card's counters are the ground truth a person compares against
  /// Windows' own screen, so the figure shown as today is this one and the
  /// difference is a line under it rather than something hidden.
  final int adapterDownBytes;
  final int adapterUpBytes;
  final int adapterUnattributedBytes;

  /// Today as the card saw it, both directions together.
  int get adapterBytes => adapterDownBytes + adapterUpBytes;

  /// True when the card's counters have been read today, so a caller can tell
  /// "nothing has moved" from "nothing has been read".
  bool get hasAdapterFigures => adapterDownBytes + adapterUpBytes > 0;

  /// The most recent program to move bytes, and what it is doing now. The
  /// rectangle shows this one, not the biggest of the day.
  final String lastAppName;
  final double lastAppBps;

  /// True when the core reports anything that could make a number wrong. The
  /// UI shows this instead of quietly presenting a low total as the truth.
  bool get isDegraded =>
      lostEvents > 0 ||
      decodeFailures > 0 ||
      lateEvents > 0 ||
      persistFailures > 0 ||
      discardedBytes > 0;

  static double _num(Object? value) {
    if (value is num) return value.toDouble();
    if (value is String) return double.tryParse(value) ?? 0;
    return 0;
  }

  static int _int(Object? value) {
    if (value is int) return value;
    if (value is num) return value.toInt();
    if (value is String) return int.tryParse(value) ?? 0;
    return 0;
  }

  factory LiveSnapshot.fromJson(Map<String, dynamic> json) => LiveSnapshot(
        downBps: _num(json['down_bps']),
        upBps: _num(json['up_bps']),
        topAppId: _int(json['top_app_id']),
        topAppBps: _num(json['top_app_bps']),
        events: _int(json['events']),
        bytes: _int(json['bytes']),
        lostEvents: _int(json['lost_events']),
        decodeFailures: _int(json['decode_failures']),
        lateEvents: _int(json['late_events']),
        lateBytes: _int(json['late_bytes']),
        nameCacheHits: _int(json['name_cache_hits']),
        nameLookupsFailed: _int(json['name_lookups_failed']),
        pidReuses: _int(json['pid_reuses']),
        unattributedEvents: _int(json['unattributed_events']),
        persistFailures: _int(json['persist_failures']),
        unsavedBytes: _int(json['unsaved_bytes']),
        discardedBytes: _int(json['discarded_bytes']),
        etwEnded: json['etw_ended'] == true,
        adapterDownBytes: _int(json['adapter_down_bytes']),
        adapterUpBytes: _int(json['adapter_up_bytes']),
        adapterUnattributedBytes: _int(json['adapter_unattributed_bytes']),
        lastAppName: (json['last_app_name'] as String?) ?? '',
        lastAppBps: _num(json['last_app_bps']),
      );

  static const LiveSnapshot empty = LiveSnapshot(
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
  );
}

/// A read-only question for the core, answered with JSON.
abstract class NetworkCore {
  Future<void> start();
  Future<void> stop();

  /// One reading, asked for rather than waited for.
  Future<LiveSnapshot> snapshot();

  /// One reading per second while the core is running.
  Stream<LiveSnapshot> get ticks;

  /// Queries such as `db.stats`, `history.top_apps`, `history.series`.
  Future<Map<String, dynamic>> query(String method, [Map<String, Object?> params = const {}]);

  /// Mutations such as `rules.set`. Refused on a platform that cannot do them.
  Future<Map<String, dynamic>> request(String method, [Map<String, Object?> params = const {}]);
}
