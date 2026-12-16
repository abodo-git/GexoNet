import 'dart:async';
import 'dart:convert';
import 'dart:io' show Directory, File, FileMode, Platform;

import 'package:flutter/material.dart';

import 'chart/minute_buckets.dart';
import 'core/network_core.dart';
import 'format/units.dart';
import 'l10n/app_localizations.dart';
import 'theme/appearance.dart';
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
const ChartSpec cardSpec = ChartSpec(
  window: Duration(minutes: 30),
  bucket: Duration(minutes: 1),
);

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
  String _locale = 'en';

  /// A budget that fired while he was looking at the rectangle has to say so
  /// here: the dashboard is usually closed, and an alert nobody sees did not
  /// happen.
  String _alertKind = '';
  DateTime? _alertUntil;
  int _lastEventId = 0;

  /// Today's totals by direction, as last published.
  /// Which of the three modes the strip is in, as the dashboard published it.
  /// -1 until a dashboard says, which is drawn as the month mode: a strip that
  /// cannot read the mode must not lose its chart because of it.
  /// -1 until a dashboard publishes one. An older dashboard publishes none, and
  /// then the strip keeps drawing what it drew before rather than inventing a
  /// month figure it was never given: the default for a *missing setting* is
  /// decided once, in the dashboard, which publishes modeWhenUnset.
  int _mode = -1;

  /// Counting started less than a chart window ago, so the chart has no shape
  /// to show yet and says so instead of drawing a bar at one edge.
  bool _collecting = false;

  /// The program the newest limit event was about, as the core wrote it down at
  /// the time. Empty for a limit on the whole line, which is about no program.
  String _alertProgram = '';

  /// What «الباقي» and «حساب الشهر» draw, as the dashboard published it. -1 for
  /// the remaining figure means no monthly limit is set, which is a different
  /// fact from nothing being left, so it is drawn as a dash and a sentence and
  /// never as a zero.
  int _remainingBytes = -1;
  int _packageBytes = -1;
  int _monthBytes = 0;
  int _renewDay = 0;
  int _todayDownBytes = 0;
  int _todayUpBytes = 0;
  /// Windows ended the measurement session, or the record is behind. The strip
  /// is the only window he usually has open, so it has to be able to say both.
  bool _meterStopped = false;
  bool _recordBehind = false;

  /// What he chose the strip to look like, read from the core like the figures.
  Appearance _appearance = Appearance.defaults;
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
      final Map<String, dynamic> live = await widget.core.query(
        'settings.get',
        <String, Object?>{'key': 'live'},
      );
      final Object? raw = live['value'];
      final Map<String, dynamic> locale = await widget.core.query(
        'settings.get',
        <String, Object?>{'key': 'locale'},
      );
      final Map<String, dynamic> appearance = await widget.core.query('appearance.get');
      /* The mode is a setting he wrote, so the strip reads it from the settings
       * table itself. It used to arrive only inside the figures the dashboard
       * publishes, which made the strip's mode depend on another process
       * running and having published: a strip started on its own, or
       * photographed before the dashboard's first publish, drew mode -1 - the
       * month account - whatever mode was stored. That is why four photographs
       * of two different modes came out as four copies of one picture. */
      final Map<String, dynamic> storedModeReply = await widget.core.query(
        'settings.get',
        <String, Object?>{'key': 'mode'},
      );
      /* When counting started, so the chart can tell a half hour with a shape
       * from the first two minutes of a new install. */
      final Map<String, dynamic> sinceReply = await widget.core.query(
        'settings.get',
        <String, Object?>{'key': 'counting_since'},
      );
      final int countingSince = int.tryParse((sinceReply['value'] as String?) ?? '') ?? 0;
      final int nowForWindow =
          (widget.clock ?? DateTime.now)().millisecondsSinceEpoch ~/ 1000;
      final bool collecting =
          countingSince > 0 && nowForWindow - countingSince < cardSpec.window.inSeconds;
      final int? storedMode =
          int.tryParse((storedModeReply['value'] as String?) ?? '');
      final int modeSetting =
          (storedMode != null && storedMode >= 0 && storedMode <= 2) ? storedMode : -1;
      final List<TrafficBucket> buckets = await _readBuckets();
      final Map<String, dynamic> events = await widget.core.query(
        'limits.events',
        <String, Object?>{'limit': 1},
      );
      final List<dynamic> rows =
          (events['events'] as List<dynamic>?) ?? <dynamic>[];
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
          _alertProgram = (newest['app_name'] as String?) ?? '';
          _alertUntil = DateTime.now().add(const Duration(seconds: 30));
          _notify(_alertKind);
        }
      }
      /* What the strip decided, written down once per change. A photograph can
       * only say what was drawn; it cannot say whether the card was handed the
       * wrong mode or drew the right one wrongly, and those have different
       * fixes. The line carries both numbers: the setting it read and the mode
       * it resolved to. */
      if (!mounted) return;
      setState(() {
        _buckets = buckets;
        _locale = locale['value'] == 'ar' ? 'ar' : 'en';
        _appearance = Appearance.fromJson(appearance);
        /* Before the figures, because the figures block only runs when the
         * dashboard has published: with no dashboard at all the strip still
         * knows which mode it is in. */
        if (modeSetting >= 0) _mode = modeSetting;
        _collecting = collecting;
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
            // The one program the strip names, and what it is doing. Published
            // under its own name; top_name is the same program for the reader
            // that only knows that field.
            lastAppName:
                (values['last_app_name'] as String?) ??
                (values['top_name'] as String?) ??
                '',
            lastAppBps:
                (values['last_app_bps'] as num?)?.toDouble() ??
                (values['top_app_bps'] as num?)?.toDouble() ??
                0,
          );
          /* The day's two directions, published apart. Read with a zero
           * fallback so an older dashboard that only published the sum leaves
           * the strip drawing zeroes rather than throwing the figures away. */
          _meterStopped = (values['etw_ended'] as num?)?.toInt() == 1;
          _recordBehind = ((values['unsaved_bytes'] as num?)?.toInt() ?? 0) > 0 ||
              ((values['lost_events'] as num?)?.toInt() ?? 0) > 0;
          /* The stored setting wins over the published copy: it is what he
           * chose, and the copy only exists to save the strip a read. */
          _mode = modeSetting >= 0
              ? modeSetting
              : ((values['mode'] as num?)?.toInt() ?? -1);
          _remainingBytes = (values['remaining_bytes'] as num?)?.toInt() ?? -1;
          _packageBytes = (values['package_bytes'] as num?)?.toInt() ?? -1;
          _monthBytes = (values['month_bytes'] as num?)?.toInt() ?? 0;
          _renewDay = (values['renew_day'] as num?)?.toInt() ?? 0;
          _todayDownBytes = (values['today_down_bytes'] as num?)?.toInt() ?? 0;
          _todayUpBytes = (values['today_up_bytes'] as num?)?.toInt() ?? 0;
        }
      });
      _traceMode(modeSetting, _mode);
    } catch (_) {
      // A rectangle that cannot read yet shows the last numbers it had.
    }
  }

  /// The recent minutes as columns: the whole point of the rectangle, and the
  /// reason it is not just two numbers.
  Future<List<TrafficBucket>> _readBuckets() async {
    try {
      final int now =
          (widget.clock ?? DateTime.now)().millisecondsSinceEpoch ~/ 1000;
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

  /// The mode this process read and the mode it drew, written where the runner
  /// prints it beside each photograph: the first few reads, then a change, then
  /// a heartbeat. Absent on a platform without a temp folder, and never a reason
  /// to fail a draw.
  String _tracedMode = '';
  int _traceSeq = 0;
  void _traceMode(int setting, int drawn) {
    if (!Platform.isWindows) return;
    _traceSeq += 1;
    final String line = 'setting=$setting drawn=$drawn locale=$_locale';
    /* The first few reads, then only a change of mind, then a heartbeat once a
     * minute. A line without a time cannot say whether the read it records is
     * the current one, and a file that grows a line a second on his machine for
     * a week is not a log, it is a leak. */
    final bool worthWriting =
        _traceSeq <= 5 || line != _tracedMode || _traceSeq % 60 == 0;
    _tracedMode = line;
    if (!worthWriting) return;
    try {
      final String stamp = DateTime.now().toIso8601String();
      File('${Directory.systemTemp.path}\\gexonet-widget.log').writeAsStringSync(
        '$stamp #$_traceSeq $line\n',
        mode: FileMode.append,
      );
    } catch (_) {
      // A trace that cannot be written must not stop the card drawing.
    }
  }

  @override
  Widget build(BuildContext context) {
    final bool rtl = _locale == 'ar';
    final bool alerting =
        _alertKind.isNotEmpty &&
        _alertUntil != null &&
        DateTime.now().isBefore(_alertUntil!);
    /* The window is drawn in the language the settings hold, so every word it
     * carries comes from that language and not from the app's default. Without
     * this the card read Up, Down, Today and Peak in an Arabic window: the
     * delegates were there, but nothing told them which language to speak. */
    return Localizations.override(
      context: context,
      locale: Locale(_locale),
      /* The words are read BELOW the override, from the context inside it. Read
       * above it — which is what this did — the card asked the app's own
       * localizations, got the default language, and drew Up, Down and Today in
       * English inside an Arabic window while the override looked correct. A
       * localization that is applied to the tree but not consulted by the
       * widget that needs it is not applied at all. */
      child: Builder(
        builder: (BuildContext inner) {
          final AppLocalizations? l10n = AppLocalizations.of(inner);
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
                      padding: const EdgeInsets.symmetric(
                        horizontal: 8,
                        vertical: 4,
                      ),
                      child: Text(
                        _alertSentence(l10n),
                        style: const TextStyle(
                          color: Color(0xFFFFD180),
                          fontSize: 11,
                        ),
                      ),
                    ),
                  Expanded(
                    /* The card has had a compact layout since it was written and
               * nothing ever asked for it, so a rectangle dragged to its
               * smallest size drew the full layout and overflowed: 14 pixels at
               * 100 percent text and 16 at 175. Compact is chosen by the room
               * the window actually has, not by a constant. */
                    child: LayoutBuilder(
                      builder:
                          (BuildContext context, BoxConstraints constraints) {
                            final bool tight =
                                constraints.maxWidth < 260 ||
                                constraints.maxHeight < 170;
                            return TrafficCard(
                              buckets: _buckets,
                              totalLabel: l10n?.today ?? '',
                              peakLabel: l10n?.peak ?? '',
                              bucketSeconds: cardSpec.bucket.inSeconds,
                              downLabel: l10n?.liveDown ?? '',
                              upLabel: l10n?.liveUp ?? '',
                              /* «سبب البطء» is the speed now and the program
                               * using it, and its mode says it never shows
                               * usage totals: the day's figures are dropped
                               * here rather than in the card, which does not
                               * know which mode it is drawing. */
                              todayLabel: _mode == 0 ? '' : (l10n?.today ?? ''),
                              chartAllowed: _mode != 0 && _mode != 1,
                              /* The figure the mode exists for. «الباقي»
                               * leads with what is left and never with the
                               * speed; «حساب الشهر» leads with the month. */
                              headlineValue: _mode == 1
                                  ? (_remainingBytes < 0
                                      ? '—'
                                      : formatBytes(_remainingBytes).value)
                                  : (_mode == 2
                                      ? formatBytes(_monthBytes).value
                                      : ''),
                              headlineUnit: _mode == 1
                                  ? (_remainingBytes < 0
                                      ? ''
                                      : formatBytes(_remainingBytes).unit)
                                  : (_mode == 2
                                      ? formatBytes(_monthBytes).unit
                                      : ''),
                              headlineLabel: _mode == 1
                                  ? (l10n?.stripRemaining ?? '')
                                  : (_mode == 2 ? (l10n?.thisMonth ?? '') : ''),
                              headlineNote: _mode != 1
                                  ? ''
                                  : (_remainingBytes < 0
                                      ? (l10n?.stripNoLimit ?? '')
                                      : (_packageBytes < 0
                                          ? ''
                                          : l10n!.stripPackageLine(
                                              // The size is a Latin run inside
                                              // an Arabic sentence: unisolated
                                              // it reorders and the sentence
                                              // reads as the wrong package.
                                              '\u2066${formatBytes(_packageBytes)}\u2069',
                                              _renewDay))),
                              /* The peak of the last half hour is the chart's
                               * summary, so it goes where the chart goes: out
                               * of «سبب البطء» (which says it never shows
                               * history) and out of «الباقي» (which carries the
                               * package instead), and it stays in «حساب الشهر»,
                               * where the chart is. Unknown mode keeps it, as it
                               * always was. */
                              /* Not on the card face at any size. The peak was
                               * measured against the 64 px block it would need
                               * in both languages and did not fit (the figure
                               * alone wants 108 px), so the card keeps nothing
                               * and the peak lives in the detail view. That was
                               * applied to the wide row only, and the narrow
                               * row went on drawing the note as small type -
                               * a decision applied where it was measured and
                               * nowhere else. */
                              peakVisible: false,
                              stoppedLabel: l10n?.stripStopped ?? '',
                              chartBeforeStopLabel: l10n?.chartBeforeStop ?? '',
                              peakWindowLabel: l10n?.peakWindow ?? '',
                              behindLabel: l10n?.stripBehind ?? '',
                              meterStopped: _meterStopped,
                              recordBehind: _recordBehind,
                              appearance: _appearance,
                              nothingYetLabel: l10n?.stripNothingYet ?? '',
                              chartCollecting: _collecting,
                              collectingLabel: l10n?.stripCollecting ?? '',
          todayDownBytes: _todayDownBytes,
                              todayUpBytes: _todayUpBytes,
                              snapshot: _snapshot,
                              rtl: rtl,
                              compact: tight,
                              // Five seconds: the dashboard publishes every second, so anything
                              // older means it stopped, and the numbers are then history.
                              stale:
                                  _publishedAt == null ||
                                  DateTime.now().difference(_publishedAt!) >
                                      const Duration(seconds: 5),
                            );
                          },
                    ),
                  ),
                ],
              ),
            ),
          );
        },
      ),
    );
  }

  /// The shell's own notification, so a budget reaches him in a game or a
  /// fullscreen video, where the rectangle is hidden and the window is closed.
  Future<void> _notify(String kind) async {
    final AppLocalizations l10n = await AppLocalizations.delegate.load(
      Locale(_locale),
    );
    // The notification is read away from the window, so it speaks the same
    // language the window does.
    final String sentence = _limitSentence(l10n, kind);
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
    return _limitSentence(l10n, _alertKind);
  }

  /// One place where a limit event becomes a sentence. The two sentences that
  /// name a program take the name the event recorded; a total limit has none,
  /// and neither of those two kinds can come from one.
  String _limitSentence(AppLocalizations l10n, String kind) {
    /* An event written before the record carried a program name has none, and
     * «Windows is blocking ""» is not a sentence. The fallback says "that
     * program", which is what the app said before it knew the name. */
    final String program =
        _alertProgram.isEmpty ? l10n.limitThatProgram : _alertProgram;
    return switch (kind) {
      'warn' => l10n.limitWarn,
      'reached' => l10n.limitReached,
      'blocked' => l10n.limitBlocked(program),
      'block_failed' => l10n.limitBlockFailed(program),
      _ => '',
    };
  }
}
