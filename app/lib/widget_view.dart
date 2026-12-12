import 'dart:async';
import 'dart:convert';

import 'package:flutter/material.dart';

import 'chart/minute_buckets.dart';
import 'core/network_core.dart';
import 'l10n/app_localizations.dart';
import 'widgets/traffic_card.dart';

/// The rectangle: the small always-on-top window that shows the live numbers.
/// It is its own process, started by the dashboard, and it reads the figures the
/// dashboard publishes rather than opening a second measurement session.
class WidgetApp extends StatelessWidget {
  const WidgetApp({super.key, required this.core});

  final NetworkCore core;

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      debugShowCheckedModeBanner: false,
      theme: ThemeData(
        useMaterial3: true,
        brightness: Brightness.dark,
        fontFamily: 'GexoLatin',
        fontFamilyFallback: const <String>['GexoLatin', 'GexoArabic'],
        scaffoldBackgroundColor: const Color(0xFF3A3F46),
      ),
      localizationsDelegates: AppLocalizations.localizationsDelegates,
      supportedLocales: AppLocalizations.supportedLocales,
      home: WidgetCard(core: core),
    );
  }
}

/// Polls the published figures once a second and draws the card.
class WidgetCard extends StatefulWidget {
  const WidgetCard({super.key, required this.core});

  final NetworkCore core;

  @override
  State<WidgetCard> createState() => _WidgetCardState();
}

class _WidgetCardState extends State<WidgetCard> {
  LiveSnapshot _snapshot = LiveSnapshot.empty;
  List<TrafficBucket> _buckets = const <TrafficBucket>[];
  String _topName = '';
  String _locale = 'en';
  Timer? _poll;

  @override
  void initState() {
    super.initState();
    _read();
    _poll = Timer.periodic(const Duration(seconds: 1), (Timer _) => _read());
  }

  @override
  void dispose() {
    _poll?.cancel();
    super.dispose();
  }

  Future<void> _read() async {
    try {
      final Map<String, dynamic> live =
          await widget.core.query('settings.get', <String, Object?>{'key': 'live'});
      final Object? raw = live['value'];
      final Map<String, dynamic> locale =
          await widget.core.query('settings.get', <String, Object?>{'key': 'locale'});
      final List<TrafficBucket> buckets = await _readBuckets();
      if (!mounted) return;
      setState(() {
        _buckets = buckets;
        _locale = locale['value'] == 'ar' ? 'ar' : 'en';
        if (raw is String && raw.isNotEmpty) {
          final Map<String, dynamic> values =
              jsonDecode(raw) as Map<String, dynamic>;
          _snapshot = LiveSnapshot(
            downBps: (values['down_bps'] as num?)?.toDouble() ?? 0,
            upBps: (values['up_bps'] as num?)?.toDouble() ?? 0,
            topAppId: 0,
            topAppBps: (values['top_app_bps'] as num?)?.toDouble() ?? 0,
            events: (values['events'] as num?)?.toInt() ?? 0,
            bytes: (values['bytes'] as num?)?.toInt() ?? 0,
            lostEvents: 0,
            decodeFailures: 0,
            lateEvents: 0,
            lateBytes: 0,
          );
          _topName = (values['top_name'] as String?) ?? '';
        }
      });
    } catch (_) {
      // A rectangle that cannot read yet shows the last numbers it had.
    }
  }

  /// The recent minutes as columns: the whole point of the rectangle, and the
  /// reason it is not just two numbers.
  Future<List<TrafficBucket>> _readBuckets() async {
    try {
      final int now = DateTime.now().millisecondsSinceEpoch ~/ 1000;
      final Map<String, dynamic> reply = await widget.core.query(
        'history.series',
        <String, Object?>{'from': now - 1800, 'to': now + 60, 'granularity': 60},
      );
      final List<dynamic> points = (reply['points'] as List<dynamic>?) ?? <dynamic>[];
      final Map<int, List<int>> bySecond = <int, List<int>>{};
      for (final dynamic raw in points) {
        final Map<String, dynamic> point = raw as Map<String, dynamic>;
        final int ts = (point['ts'] as num?)?.toInt() ?? 0;
        final int dir = (point['dir'] as num?)?.toInt() ?? 0;
        final int bytes = (point['bytes'] as num?)?.toInt() ?? 0;
        final List<int> pair = bySecond.putIfAbsent(ts, () => <int>[0, 0]);
        pair[dir == 1 ? 1 : 0] += bytes;
      }
      final List<TrafficPoint> traffic = bySecond.entries
          .map((MapEntry<int, List<int>> e) =>
              TrafficPoint(e.key, e.value[0], e.value[1]))
          .toList(growable: false);
      return bucketize(
        traffic,
        nowSecond: now,
        spec: const ChartSpec(window: Duration(minutes: 30), bucket: Duration(minutes: 1)),
      );
    } catch (_) {
      return _buckets;
    }
  }

  /// The recent minutes as columns: the whole point of the rectangle, and the
  /// reason it is not just two numbers.

  @override
  Widget build(BuildContext context) {
    final bool rtl = _locale == 'ar';
    final AppLocalizations? l10n = AppLocalizations.of(context);
    return Directionality(
      textDirection: rtl ? TextDirection.rtl : TextDirection.ltr,
      child: Scaffold(
        backgroundColor: const Color(0xFF3A3F46),
        body: TrafficCard(
          buckets: _buckets,
          totalLabel: l10n?.today ?? '',
          peakLabel: l10n?.peak ?? '',
          downLabel: l10n?.liveDown ?? '',
          upLabel: l10n?.liveUp ?? '',
          snapshot: _snapshot,
          topProgramName: _topName,
          rtl: rtl,
          compact: false,
        ),
      ),
    );
  }
}
