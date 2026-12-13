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
/// The window and column width the rectangle draws, in one place: the query,
/// the bucketizer and the peak's divisor all read it, so a change to one cannot
/// leave the others describing different data.
const ChartSpec cardSpec = ChartSpec(window: Duration(minutes: 30), bucket: Duration(minutes: 1));

class WidgetCard extends StatefulWidget {
  const WidgetCard({super.key, required this.core, this.clock});

  final NetworkCore core;

  /// The clock the window reads its own time from. Injectable so a golden image
  /// does not move with the wall clock: the columns are a thirty-minute window
  /// ending at now.
  final DateTime Function()? clock;

  @override
  State<WidgetCard> createState() => _WidgetCardState();
}

class _WidgetCardState extends State<WidgetCard> {
  LiveSnapshot _snapshot = LiveSnapshot.empty;
  List<TrafficBucket> _buckets = const <TrafficBucket>[];
  /// When the figures on screen were published by the dashboard. Older than a
  /// few seconds and they are history, not the current speed.
  DateTime? _publishedAt;
  String _topName = '';
  String _locale = 'en';
  /// A budget that fired while he was looking at the rectangle has to say so
  /// here: the dashboard is usually closed, and an alert nobody sees did not
  /// happen.
  String _alertKind = '';
  DateTime? _alertUntil;
  int _lastEventId = 0;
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
      final Map<String, dynamic> events = await widget.core.query(
        'limits.events',
        <String, Object?>{'limit': 1},
      );
      final List<dynamic> rows = (events['events'] as List<dynamic>?) ?? <dynamic>[];
      if (rows.isNotEmpty) {
        final Map<String, dynamic> newest = rows.first as Map<String, dynamic>;
        final int id = (newest['id'] as num?)?.toInt() ?? 0;
        final int firedAt = (newest['fired_at'] as num?)?.toInt() ?? 0;
        final int nowSecond = DateTime.now().millisecondsSinceEpoch ~/ 1000;
        /* Remembered whether or not it is announced, so the same event cannot
         * be announced twice. */
        final bool unseen = id > _lastEventId;
        _lastEventId = id;
        /* And only a recent one is announced. The newest event in the database
         * may be from last night; a rectangle that starts in the morning and
         * shouts "the budget you set has been reached" about it is telling him
         * something that is true and two hours late, which reads as broken. */
        final bool recent = firedAt > 0 && nowSecond - firedAt <= 120;
        if (unseen && recent) {
          _alertKind = (newest['kind'] as String?) ?? '';
          _alertUntil = DateTime.now().add(const Duration(seconds: 30));
          _notify(_alertKind);
        }
      }
      if (!mounted) return;
      setState(() {
        _buckets = buckets;
        _locale = locale['value'] == 'ar' ? 'ar' : 'en';
        if (raw is String && raw.isNotEmpty) {
          final Map<String, dynamic> values =
              jsonDecode(raw) as Map<String, dynamic>;
          final int published = (values['ts'] as num?)?.toInt() ?? 0;
          _publishedAt = published > 0
              ? DateTime.fromMillisecondsSinceEpoch(published * 1000)
              : null;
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
      final int now = (widget.clock ?? DateTime.now)().millisecondsSinceEpoch ~/ 1000;
      final Map<String, dynamic> reply = await widget.core.query(
        'history.series',
        <String, Object?>{
          'from': now - 1800,
          'to': now + 60,
          'granularity': cardSpec.bucket.inSeconds,
        },
      );
      return bucketsFromSeries(reply, nowSecond: now, spec: cardSpec);
    } catch (_) {
      return _buckets;
    }
  }

  /// Hide the card, and nothing else: the meter keeps running in the dashboard
  /// and the switch there brings the rectangle back.
  Future<void> _hideRectangle() async {
    try {
      await widget.core.request('widget.hide_self');
    } catch (_) {
      // Same as the other button: the rectangle is not the place for errors
      // about itself.
    }
  }

  /// The way from the rectangle into the window he sets things up in.
  Future<void> _openDashboard() async {
    try {
      await widget.core.request('app.show_dashboard');
    } catch (_) {
      // Nothing to say here: the rectangle is not the place for an error about
      // the window it could not open.
    }
  }

  @override
  Widget build(BuildContext context) {
    final bool rtl = _locale == 'ar';
    final AppLocalizations? l10n = AppLocalizations.of(context);
    final bool alerting =
        _alertKind.isNotEmpty && _alertUntil != null && DateTime.now().isBefore(_alertUntil!);
    return Directionality(
      textDirection: rtl ? TextDirection.rtl : TextDirection.ltr,
      child: Scaffold(
        backgroundColor: const Color(0xFF3A3F46),
        body: Column(
          children: <Widget>[
            if (alerting)
              Container(
                width: double.infinity,
                color: const Color(0xFF7A4B1E),
                padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 4),
                child: Text(
                  _alertSentence(l10n),
                  style: const TextStyle(color: Color(0xFFFFD180), fontSize: 11),
                ),
              ),
            Expanded(
              /* The card has had a compact layout since it was written and
               * nothing ever asked for it, so a rectangle dragged to its
               * smallest size drew the full layout and overflowed: 14 pixels at
               * 100 percent text and 16 at 175. Compact is chosen by the room
               * the window actually has, not by a constant. */
              child: LayoutBuilder(builder: (BuildContext context, BoxConstraints constraints) {
                final bool tight = constraints.maxWidth < 260 || constraints.maxHeight < 170;
                return TrafficCard(
          buckets: _buckets,
          totalLabel: l10n?.today ?? '',
          peakLabel: l10n?.peak ?? '',
          bucketSeconds: cardSpec.bucket.inSeconds,
          downLabel: l10n?.liveDown ?? '',
          upLabel: l10n?.liveUp ?? '',
          snapshot: _snapshot,
          topProgramName: _topName,
          rtl: rtl,
          compact: tight,
          // Five seconds: the dashboard publishes every second, so anything
          // older means it stopped, and the numbers are then history.
          stale: _publishedAt == null ||
              DateTime.now().difference(_publishedAt!) > const Duration(seconds: 5),
          showAllLabel: l10n?.showAll ?? '',
          onShowAll: _openDashboard,
          closeLabel: l10n?.hideRectangle ?? '',
          onClose: _hideRectangle,
                );
              }),
            ),
          ],
        ),
      ),
    );
  }

  /// The shell's own notification, so a budget reaches him in a game or a
  /// fullscreen video, where the rectangle is hidden and the window is closed.
  Future<void> _notify(String kind) async {
    final AppLocalizations l10n =
        await AppLocalizations.delegate.load(Locale(_locale));
    // The notification is read away from the window, so it speaks the same
    // language the window does.
    final String sentence = switch (kind) {
      'warn' => l10n.limitWarn,
      'reached' => l10n.limitReached,
      'blocked' => l10n.limitBlocked,
      'block_failed' => l10n.limitBlockFailed,
      _ => '',
    };
    if (sentence.isEmpty) return;
    try {
      await widget.core.request('app.notify', <String, Object?>{
        'title': 'GexoNet',
        'body': sentence,
      });
    } catch (_) {
      // A notification the shell refuses must not take the rectangle down.
    }
  }

  String _alertSentence(AppLocalizations? l10n) {
    if (l10n == null) return '';
    return switch (_alertKind) {
      'warn' => l10n.limitWarn,
      'reached' => l10n.limitReached,
      'blocked' => l10n.limitBlocked,
      'block_failed' => l10n.limitBlockFailed,
      _ => '',
    };
  }
}
