import 'dart:async';
import 'dart:convert';

import 'package:flutter/material.dart';

import 'chart/minute_buckets.dart';
import 'core/models.dart';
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
      if (!mounted) return;
      setState(() {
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

  @override
  Widget build(BuildContext context) {
    final bool rtl = _locale == 'ar';
    return Directionality(
      textDirection: rtl ? TextDirection.rtl : TextDirection.ltr,
      child: Scaffold(
        backgroundColor: const Color(0xFF3A3F46),
        body: TrafficCard(
          buckets: const <TrafficBucket>[],
          snapshot: _snapshot,
          topProgramName: _topName,
          rtl: rtl,
          compact: false,
        ),
      ),
    );
  }
}
