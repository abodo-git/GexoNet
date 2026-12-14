import 'dart:async';
import 'dart:convert' show jsonEncode;
import 'dart:io' as io show File, FileMode, Platform, exit;

import 'package:flutter/foundation.dart';

import 'chart/minute_buckets.dart';
import 'theme/appearance.dart';
import 'core/models.dart';
import 'core/network_core.dart';
import 'format/calendar.dart';
import 'format/units.dart';

/// Everything the screens read, refreshed from the core.
class AppState extends ChangeNotifier {
  AppState(this.core, {DateTime Function()? clock}) : _clock = clock ?? DateTime.now;

  final NetworkCore core;

  /// The clock the windows are measured against. Injected so a test can pin it
  /// and a golden image does not change with the time of day.
  final DateTime Function() _clock;

  LiveSnapshot snapshot = LiveSnapshot.empty;

  /// When the last live tick arrived. A figure with no tick behind it is the
  /// last thing the meter said, not the current speed, and the window has to be
  /// able to tell the difference.
  DateTime? _lastTickAt;

  /// True when the live figures are no longer being updated. Null until the
  /// first tick: before that there is no figure to call stale.
  bool get liveIsStale =>
      _lastTickAt != null &&
      _clock().difference(_lastTickAt!) > const Duration(seconds: 5);
  List<AppUsage> apps = const <AppUsage>[];
  List<LimitView> limits = const <LimitView>[];
  List<RuleView> rules = const <RuleView>[];

  /// The last half hour, one column per minute, so the dashboard shows how the
  /// traffic moved instead of only where it ended up.
  List<TrafficBucket> buckets = const <TrafficBucket>[];

  /// The last thing a budget did: warn, reached, blocked or a block Windows
  /// refused. The window says it, because a budget that fires silently is a
  /// budget the user cannot trust.
  Map<String, dynamic>? lastLimitEvent;

  /// How the rectangle behaves on the desktop. These were constants in the
  /// native code with no screen able to change them, which is not what he asked
  /// for: always on top or on the desktop was his choice to make.
  Map<String, dynamic> rectangleSettings = <String, dynamic>{
    'always_on_top': true,
    'on_desktop': false,
    'click_through': false,
    'hide_on_fullscreen': true,
    'hotkey_mouse_back': true,
    'hotkey_dashboard': true,
    'stay_after_exit': false,
    'rectangle_visible': true,
  };

  /// The last twenty-four hours, one column per hour, and the last week, one
  /// column per day. He asked to track consumption; these are the two questions
  /// he will actually ask it.
  List<TrafficBucket> last24Hours = const <TrafficBucket>[];
  List<TrafficBucket> last7Days = const <TrafficBucket>[];
  /// The last twenty-four hours per program, hour by hour, on the same hour
  /// boundaries as [last24Hours] so the two can be read against each other.
  List<AppHourUsage> appHours = const <AppHourUsage>[];
  /// A screen the window has been asked to open, set by the rectangle's
  /// "show all". Cleared as soon as the window has gone there.
  String? requestedScreen;
  int yesterdayBytes = 0;
  /// Midnight of the day the headline is about, so the screen can name it.
  int yesterdayStartSecond = 0;
  List<AppUsage> yesterdayApps = const <AppUsage>[];
  /// Why the meter could not start, as a key the window translates. The raw
  /// text from the core never reaches the screen; it goes to the log.
  String? errorKey;
  bool started = false;

  /// Interface language: "en" or "ar". Stored in settings so it survives a
  /// restart, and the whole window flips direction with it.
  String localeCode = 'en';

  /// False when Windows did not give this process the rights the measurement
  /// needs. The window says so instead of showing a meter that counts nothing.
  bool elevated = true;

  /// Whether the logon task that starts the elevated copy exists.
  bool taskExists = true;

  StreamSubscription<LiveSnapshot>? _ticks;
  Timer? _refresh;

  Future<void> start() async {
    try {
      await loadLocale();
      await loadStatus();
      if (!elevated) {
        // Measuring without the rights would mean a dashboard of zeros, so the
        // core is not started at all and the window says why.
        started = false;
        notifyListeners();
        return;
      }
      await core.start();
      started = true;
      /* When counting began, so the empty program list can say how long it has
       * been running instead of leaving a bare zero. Written once: a restart
       * does not reset the answer, because the record did not start over. */
      final Map<String, dynamic> sinceReply =
          await core.query('settings.get', <String, Object?>{'key': 'counting_since'});
      final String since = (sinceReply['value'] as String?) ?? '';
      if (since.isEmpty) {
        await core.request('settings.update',
            <String, Object?>{'key': 'counting_since', 'value': '${_clock().millisecondsSinceEpoch ~/ 1000}'});
        countingSinceSecond = _clock().millisecondsSinceEpoch ~/ 1000;
      } else {
        countingSinceSecond = int.tryParse(since) ?? 0;
      }
      _ticks = core.ticks.listen((LiveSnapshot s) {
        snapshot = s;
        _lastTickAt = _clock();
        notifyListeners();
      });
      await refresh();
      /* After the first read, before anything is drawn: a total limit that was
       * set to block is rewritten to a warning once, and the window says so. */
      await migrateTotalLimitsSetToBlock();
      /* History is read again on a timer: ticks carry the live figures only, so
       * without this the program list and the totals stay at their first,
       * empty read and the window says 0 B forever. */
      _refresh?.cancel();
      _refresh = Timer.periodic(const Duration(seconds: 5), (Timer _) {
        refresh();
        publishLive();
      });
    } catch (e) {
      _log(e);
      errorKey = 'startFailed';
      notifyListeners();
    }
  }

  /// The enabled monthly limit on the whole line, in bytes, or -1 when he has
  /// never set one. A mode whose headline depends on a limit must know the
  /// difference between "no limit" and "nothing left".
  int get _monthlyTotalLimit {
    for (final LimitView l in limits) {
      if (l.enabled && l.scope == 0 && l.period == 1) return l.bytes;
    }
    return -1;
  }

  /// The day the monthly limit renews on, from its anchor day, or 0 when there
  /// is no monthly limit to renew.
  int get _monthlyRenewDay {
    for (final LimitView l in limits) {
      if (l.enabled && l.scope == 0 && l.period == 1) return l.anchorDay;
    }
    return 0;
  }

  /// Writes the live figures where the rectangle can read them, so the widget
  /// process needs no session of its own.
  Future<void> publishLive() async {
    try {
      await core.request('settings.update', <String, Object?>{
        'key': 'live',
        'value': jsonEncode(<String, Object?>{
          'down_bps': snapshot.downBps,
          'up_bps': snapshot.upBps,
          'top_app_bps': snapshot.topAppBps,
          'events': snapshot.events,
          'bytes': todayBytes,
          // The day's two directions, apart. The strip shows a down total and
          // an up total, never one sum: a single number cannot tell him whether
          // he is downloading or uploading, which is the only thing a total on
          // that window is for. Read from the same daily series the History
          // chart draws, so the two screens cannot disagree.
          // The card's directions when it has been read, so the strip and the
          // dashboard show one number for today, and it is the card's.
          'today_down_bytes':
              snapshot.hasAdapterFigures ? snapshot.adapterDownBytes : todayDownBytes,
          'today_up_bytes':
              snapshot.hasAdapterFigures ? snapshot.adapterUpBytes : todayUpBytes,
          // The naming counters travel with the published figures so the
          // packaging check can read them from the record it already opens.
          'name_cache_hits': snapshot.nameCacheHits,
          'name_lookups_failed': snapshot.nameLookupsFailed,
          'pid_reuses': snapshot.pidReuses,
          'unattributed_events': snapshot.unattributedEvents,
          // The health counters travel too. When the packaging check finds a
          // transfer short, these are what say whether the events were lost,
          // arrived after the minute closed, or were counted under another
          // program: without them the shortfall is a number with no cause.
          'lost_events': snapshot.lostEvents,
          'decode_failures': snapshot.decodeFailures,
          'late_events': snapshot.lateEvents,
          'late_bytes': snapshot.lateBytes,
          'discarded_bytes': snapshot.discardedBytes,
          'etw_ended': snapshot.etwEnded,
          'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000,
          // The most recent program, not the day's biggest: the rectangle shows
          // one program and he asked for the last one to use the connection.
          'top_name': snapshot.lastAppName,
          // The same program under its own name, with its own rate, so the
          // strip can draw one line without borrowing the biggest program's
          // figure. top_name stays for the packaging check that reads it.
          'last_app_name': snapshot.lastAppName,
          'last_app_bps': snapshot.lastAppBps,
          /* «الباقي» needs the package, and the strip cannot ask for it on
           * every tick: the remaining figure, the package it is measured
           * against, and the day it renews travel with the rest. -1 means no
           * monthly limit is set, which is not the same as nothing left. */
          'month_bytes': monthBytes,
          'package_bytes': _monthlyTotalLimit,
          'remaining_bytes': _monthlyTotalLimit < 0
              ? -1
              : (_monthlyTotalLimit - monthBytes).clamp(0, _monthlyTotalLimit),
          'renew_day': _monthlyRenewDay,
          // Which of the three modes the strip is in. The strip is its own
          // process and cannot read the settings database cheaply every
          // second, so the mode travels with the figures it decides: «سبب
          // البطء» has no chart and no day totals, «حساب الشهر» has the chart.
          'mode': mode,
        }),
      });
    } catch (e) {
      _log(e);
    }
  }

  /// Reads the process's elevation and whether the logon task is there.
  Future<void> loadStatus() async {
    try {
      final Map<String, dynamic> rectangle = await core.query('widget.settings');
      if (rectangle['error'] == null) {
        rectangleSettings = <String, dynamic>{
          'always_on_top': rectangle['always_on_top'] as bool? ?? true,
          'on_desktop': rectangle['on_desktop'] as bool? ?? false,
          'click_through': rectangle['click_through'] as bool? ?? false,
          'hide_on_fullscreen': rectangle['hide_on_fullscreen'] as bool? ?? true,
          // Not preferences: whether the two keys were free to register. The
          // screen only mentions it when it is false.
          'hotkey_mouse_back': rectangle['hotkey_mouse_back'] as bool? ?? true,
          'hotkey_dashboard': rectangle['hotkey_dashboard'] as bool? ?? true,
          'stay_after_exit': rectangle['stay_after_exit'] as bool? ?? false,
          'rectangle_visible': rectangle['rectangle_visible'] as bool? ?? true,
        };
      }

      final Map<String, dynamic> status = await core.query('app.status');
      elevated = status['elevated'] as bool? ?? true;
      taskExists = status['task'] as bool? ?? true;
    } catch (e) {
      _log(e);
    }
  }

  /// Keeps the core's own words out of the window and in a file, where they are
  /// useful instead of alarming.
  void _log(Object error) {
    try {
      final String base = io.Platform.environment['LOCALAPPDATA'] ?? '.';
      final io.File file = io.File('$base/GexoNet/gexonet.log');
      file.parent.createSync(recursive: true);
      file.writeAsStringSync(
        '${DateTime.now().toIso8601String()}  $error\n',
        mode: io.FileMode.append,
        flush: true,
      );
    } catch (_) {
      // A log that cannot be written must not take the window down with it.
    }
  }

  Future<void> loadLocale() async {
    try {
      final Map<String, dynamic> reply =
          await core.query('settings.get', <String, Object?>{'key': 'locale'});
      final Object? value = reply['value'];
      if (value == 'ar' || value == 'en') {
        localeCode = value! as String;
        notifyListeners();
      }
    } catch (_) {
      // A missing or unreadable setting keeps the default language.
    }
  }

  /// Asks the logon task to start an elevated copy, then closes this one.
  Future<void> relaunchElevated() async {
    try {
      final Map<String, dynamic> reply = await core.request('app.relaunch_elevated');
      if (reply['started'] != true) {
        errorKey = 'relaunchFailed';
        notifyListeners();
        return;
      }
    } catch (e) {
      _log(e);
      errorKey = 'relaunchFailed';
      notifyListeners();
      return;
    }
    io.exit(0);
  }

  /// Changes one thing about the rectangle and saves it. The rectangle reads the
  /// same values every second, so it takes effect without a restart.
  Future<void> setRectangleSetting(String key, bool value) async {
    final Map<String, dynamic> next = Map<String, dynamic>.from(rectangleSettings);
    next[key] = value;
    // Always on top and on the desktop are exclusive: a window cannot be in
    // front of everything and behind everything at once.
    if (key == 'always_on_top' && value) next['on_desktop'] = false;
    if (key == 'on_desktop' && value) next['always_on_top'] = false;
    rectangleSettings = next;
    notifyListeners();
    try {
      await core.request('widget.settings.set', <String, Object?>{
        'always_on_top': next['always_on_top'] == true ? 1 : 0,
        'on_desktop': next['on_desktop'] == true ? 1 : 0,
        'click_through': next['click_through'] == true ? 1 : 0,
        'hide_on_fullscreen': next['hide_on_fullscreen'] == true ? 1 : 0,
        // Read by the runner when the window is closed, so it has to be saved
        // with the rest rather than kept in the window's memory.
        'stay_after_exit': next['stay_after_exit'] == true ? 1 : 0,
        'rectangle_visible': next['rectangle_visible'] == true ? 1 : 0,
      });
    } catch (e) {
      _log(e);
    }
  }

  /// Ends the app: the rectangle runs in a job object, so it goes with it.
  ///
  /// The core is stopped first, and that is not tidiness: the open minute lives
  /// in memory until something closes it, and quitting used to exit the process
  /// with that minute still in it. At a hundred megabits that is up to about
  /// 750 MB per quit, and it is why the app's totals could never be reconciled
  /// with Windows' own screen. stop() writes the closed minutes and the open
  /// one, and only then does the process go.
  Future<void> quit() async {
    try {
      await core.stop();
    } catch (e) {
      _log(e);
    }
    io.exit(0);
  }

  Future<void> setLocale(String code) async {
    localeCode = code;
    notifyListeners();
    try {
      await core.request('settings.update', <String, Object?>{
        'key': 'locale',
        'value': code,
      });
    } catch (e) {
      _log(e);
      errorKey = 'settingsFailed';
      notifyListeners();
    }
  }

  Future<void> refresh() async {
    try {
      final DateTime clockNow = _clock();
      final int now = clockNow.millisecondsSinceEpoch ~/ 1000;
      final DateTime today = clockNow;
      final int dayStart =
          DateTime(today.year, today.month, today.day).millisecondsSinceEpoch ~/ 1000;
      final int monthStart =
          DateTime(today.year, today.month, 1).millisecondsSinceEpoch ~/ 1000;

      final Map<String, dynamic> top =
          await core.query('history.top_apps', <String, Object?>{
        'from': dayStart,
        'to': now + 60,
        'limit': 30,
      });
      /* The month's total, from the same series everything else reads.
       *
       * It used to be history.top_apps with limit 1: the biggest single
       * program's bytes, printed under «هذا الشهر» as if it were the month. A
       * figure that is the wrong figure is worse than a missing one, and the
       * dashboard's month line is the one he was told to trust. */
      final Map<String, dynamic> monthSeries = await core.query('history.series',
          <String, Object?>{'from': monthStart, 'to': now + 60, 'granularity': 86400});
      final List<dynamic> raw = (top['apps'] as List<dynamic>?) ?? <dynamic>[];
      apps = raw
          .map((dynamic e) => AppUsage.fromJson(e as Map<String, dynamic>))
          .where((AppUsage a) => a.bytes > 0)
          .toList(growable: false);
      monthBytes = ((monthSeries['points'] as List<dynamic>?) ?? <dynamic>[]).fold<int>(
          0,
          (int sum, dynamic point) =>
              sum + (((point as Map<String, dynamic>)['bytes'] as num?)?.toInt() ?? 0));

      final Map<String, dynamic> series = await core.query('history.series',
          <String, Object?>{'from': now - 1800, 'to': now + 60, 'granularity': 60});
      buckets = bucketsFromSeries(series, nowSecond: now);

      final int hourStart = (now ~/ 3600) * 3600 - 23 * 3600;
      final Map<String, dynamic> hourly = await core.query('history.series',
          <String, Object?>{'from': hourStart, 'to': now + 60, 'granularity': 3600});
      last24Hours = bucketsFromRows(hourly,
          startSecond: hourStart, bucketSeconds: 3600, count: 24);

      final Map<String, dynamic> perApp = await core.query('history.by_app_hour',
          <String, Object?>{
        'from': hourStart,
        'to': now + 60,
        'limit': 5,
        'granularity': 3600,
      });
      final List<dynamic> perAppRows = (perApp['apps'] as List<dynamic>?) ?? <dynamic>[];
      appHours = perAppRows.map((dynamic e) {
        final Map<String, dynamic> row = e as Map<String, dynamic>;
        return AppHourUsage(
          appId: (row['app_id'] as num?)?.toInt() ?? 0,
          name: row['name'] as String? ?? '',
          bytes: (row['bytes'] as num?)?.toInt() ?? 0,
          hours: bucketsFromRows(
            <String, dynamic>{'points': row['points']},
            startSecond: hourStart,
            bucketSeconds: 3600,
            count: 24,
          ),
        );
      }).toList(growable: false);

      final int dayStartSeconds = startOfDaySeconds(today);
      /* Calendar days, not 6 x 86400: a day with a daylight-saving change is 23
       * or 25 hours long, and subtracting seconds put the week's first bucket
       * an hour off twice a year. */
      final int weekStart = startOfDaysAgoSeconds(today, 6);
      /* The seven local day starts, in order. A day is not always 86400
       * seconds, so the chart cannot work them out by adding up. */
      final List<int> weekStarts = <int>[
        for (int i = 6; i >= 0; --i) startOfDaysAgoSeconds(today, i),
      ];
      final Map<String, dynamic> daily = await core.query('history.series',
          <String, Object?>{'from': weekStart, 'to': now + 60, 'granularity': 86400});
      last7Days = bucketsFromRows(daily,
          startSecond: weekStart, bucketSeconds: 86400, count: 7, starts: weekStarts);

      final Map<String, dynamic> yesterday = await core.query('history.top_apps',
          <String, Object?>{
            'from': startOfDaysAgoSeconds(today, 1),
            'to': dayStartSeconds,
            'limit': 100
          });
      final List<dynamic> yesterdayRows =
          (yesterday['apps'] as List<dynamic>?) ?? <dynamic>[];
      yesterdayApps = yesterdayRows
          .map((dynamic e) => AppUsage.fromJson(e as Map<String, dynamic>))
          .where((AppUsage a) => a.bytes > 0)
          .toList(growable: false);
      /* Yesterday's total comes from the same daily series the chart draws, not
       * from the sum of the per-program rows: the two differ by whatever the
       * adapter counted that no program claimed, and a headline that disagrees
       * with the chart underneath it is a screen nobody can trust. */
      yesterdayBytes = last7Days.length >= 2 ? last7Days[last7Days.length - 2].total : 0;
      /* Today's own totals, read from a window that starts at local midnight.
       *
       * They used to be the last bucket of the seven-day series, which is only
       * today when today has traffic in it: on a day with nothing measured yet
       * the series ends yesterday, and the strip then reported yesterday's
       * total as today's. Asking for today explicitly makes an empty day a
       * zero rather than the day before it. */
      final Map<String, dynamic> todaySeries = await core.query('history.series',
          <String, Object?>{'from': dayStartSeconds, 'to': now + 60, 'granularity': 86400});
      final List<TrafficBucket> todayBuckets = bucketsFromRows(
        todaySeries,
        startSecond: dayStartSeconds,
        bucketSeconds: 86400,
        count: 1,
        starts: <int>[dayStartSeconds],
      );
      todayDownBytes = todayBuckets.isEmpty ? 0 : todayBuckets.first.down;
      todayUpBytes = todayBuckets.isEmpty ? 0 : todayBuckets.first.up;
      /* One definition of today for the whole product. The dashboard used to
       * add up the per-program rows and the strip added up the series, so the
       * two windows he has open at once could disagree about the same day. Both
       * now read this, which is the series. */
      /* Today is the card's figure when the card has been read: it is the
       * number a person can compare with Windows' own screen, and the traffic
       * the meter could not name is the difference, shown under it rather than
       * left out of the total. Before the first reading there is nothing to
       * compare, so the series total stands. */
      todayBytes = snapshot.hasAdapterFigures
          ? snapshot.adapterBytes
          : todayDownBytes + todayUpBytes;
      yesterdayStartSecond = last7Days.length >= 2
          ? last7Days[last7Days.length - 2].startSecond
          : dayStartSeconds;

      final Map<String, dynamic> appearanceJson = await core.query('appearance.get');
      appearance = Appearance.fromJson(appearanceJson);

      final Map<String, dynamic> limitJson = await core.query('limits.list');
      limits = ((limitJson['limits'] as List<dynamic>?) ?? <dynamic>[])
          .map((dynamic e) => LimitView.fromJson(e as Map<String, dynamic>))
          .toList(growable: false);

      final Map<String, dynamic> events = await core.query('limits.events',
          <String, Object?>{'limit': 5});
      final List<dynamic> rows = (events['events'] as List<dynamic>?) ?? <dynamic>[];
      final int dayAgo = now - 86400;
      lastLimitEvent = rows
          .cast<Map<String, dynamic>>()
          .where((Map<String, dynamic> e) => ((e['fired_at'] as num?)?.toInt() ?? 0) >= dayAgo)
          .fold<Map<String, dynamic>?>(null, (Map<String, dynamic>? best, Map<String, dynamic> e) =>
              best ?? e);

      final Map<String, dynamic> ruleJson = await core.query('rules.list');
      rules = ((ruleJson['rules'] as List<dynamic>?) ?? <dynamic>[])
          .map((dynamic e) => RuleView.fromJson(e as Map<String, dynamic>))
          .toList(growable: false);
      await _readFirstRun();
      final Map<String, dynamic> asked =
          await core.query('settings.get', <String, Object?>{'key': 'requested_screen'});
      final Object? wanted = asked['value'];
      if (wanted is String && wanted.isNotEmpty) {
        requestedScreen = wanted;
        // Cleared so a later refresh does not drag the window back to it.
        await core.request('settings.update',
            <String, Object?>{'key': 'requested_screen', 'value': ''});
      }
      errorKey = null;
    } catch (e) {
      _log(e);
      /* Not "could not start measuring": it is measuring, and telling him
       * nothing is being counted while the window shows numbers is a false
       * alarm about the one thing he relies on. */
      errorKey = 'historyFailed';
    }
    await adoptExistingHistory();
    notifyListeners();
  }

  int todayBytes = 0;
  int monthBytes = 0;

  /// Today's figure as the whole product shows it: the card's when the card has
  /// been read, the series otherwise. One definition, read by the dashboard, the
  /// published strip figures and the tests.
  int get todayFigure => snapshot.hasAdapterFigures ? snapshot.adapterBytes : todayBytes;

  /// The part of [todayFigure] that no program row accounts for: the card's own
  /// count of what it could not name once the card has been read, and otherwise
  /// the series row that carries no program. It is the difference the program
  /// list cannot show, so it is said under the total instead, and only when it
  /// is not zero.
  int get todayUnattributed => snapshot.hasAdapterFigures
      ? snapshot.adapterUnattributedBytes
      : apps
          .where((AppUsage a) => a.isUnattributed)
          .fold<int>(0, (int sum, AppUsage a) => sum + a.bytes);

  /// What the note under today's total carries: the figure the screen draws as
  /// the total, minus the figures it draws for the program rows, so a reader who
  /// subtracts the screen's own numbers lands on it exactly. Zero when there is
  /// no unattributed traffic at all - the note is not there then - and one
  /// megabyte when the true amount is above zero but the rounded figures cancel,
  /// because a note that vanishes is a worse lie than a small number.
  int get todayUnattributedShown {
    if (todayUnattributed <= 0) return 0;
    int rows = 0;
    for (final AppUsage app in apps) {
      if (!app.isUnattributed) rows += displayBytes(app.bytes);
    }
    final int remainder = displayBytes(todayFigure) - rows;
    return remainder > 0 ? remainder : 1000000;
  }

  /// The same difference for the day before, out of that day's rows.
  /// Yesterday's program rows, in the order the record shows them.
  List<AppUsage> get yesterdayPrograms => yesterdayApps
      .where((AppUsage a) => !a.isUnattributed)
      .toList(growable: false);

  /// The same figure as [todayUnattributedShown] for the day before, over the
  /// rows the record actually shows.
  int get yesterdayUnattributedShown {
    if (yesterdayUnattributed <= 0) return 0;
    int rows = 0;
    for (final AppUsage app in yesterdayPrograms.take(8)) {
      rows += displayBytes(app.bytes);
    }
    final int remainder = displayBytes(yesterdayBytes) - rows;
    return remainder > 0 ? remainder : 1000000;
  }

  int get yesterdayUnattributed => yesterdayApps
      .where((AppUsage a) => a.isUnattributed)
      .fold<int>(0, (int sum, AppUsage a) => sum + a.bytes);

  /// Today's totals, each direction on its own. Summing them is what the strip
  /// used to show; two directions cannot be read out of one number.
  /// Whether he has been through the first run, and which of the three modes
  /// he chose. Absent means the body is shown; an install that already has
  /// history counts as answered (see [adoptExistingHistory]).
  bool welcomed = false;
  int mode = -1;

  /// Local seconds when counting started, written once on the first start. Zero
  /// until it is known.
  int countingSinceSecond = 0;

  /// The mode a person picks in the first run, as the strip is drawn: «سبب
  /// البطء» and «الباقي» are the figures and the program; «حساب الشهر» adds the
  /// chart, which is what the month's account is for.
  static StripView viewForMode(int mode) =>
      mode == 2 ? StripView.all : StripView.figuresAndProgram;

  /// Read the two settings the first run writes.
  Future<void> _readFirstRun() async {
    final Map<String, dynamic> welcomedReply =
        await core.query('settings.get', <String, Object?>{'key': 'welcomed'});
    welcomed = (welcomedReply['value'] as String?) == '1';
    final Map<String, dynamic> modeReply =
        await core.query('settings.get', <String, Object?>{'key': 'mode'});
    final int? stored = int.tryParse((modeReply['value'] as String?) ?? '');
    mode = (stored != null && stored >= 0 && stored <= 2) ? stored : modeWhenUnset;
  }

  /// An install that has history was in use before the first run existed: it is
  /// not a new person, and asking again would be asking a question it already
  /// answered with months of data. It starts in «حساب الشهر», the mode that
  /// shows what the old build showed.
  Future<void> adoptExistingHistory() async {
    if (welcomed) return;
    /* A day before today is the honest test: a new install has been running for
     * minutes and already has today's bytes, so today's figures prove nothing.
     * Yesterday's prove the app was in use before this build asked the
     * question. */
    final bool hasHistory = yesterdayBytes > 0;
    if (!hasHistory) return;
    await core.request('settings.update', <String, Object?>{'key': 'mode', 'value': '2'});
    await core.request('settings.update', <String, Object?>{'key': 'welcomed', 'value': '1'});
    welcomed = true;
    mode = 2;
    notifyListeners();
  }

  /// «كيف يعمل» on the settings screen: the body comes back, with the mode he
  /// chose still selected, so nothing is lost by looking again.
  Future<void> reopenFirstRun() async {
    await core.request('settings.update', <String, Object?>{'key': 'welcomed', 'value': '0'});
    welcomed = false;
    notifyListeners();
  }

  /// «ابدأ»: the mode is written, the strip is drawn the way that mode asks, and
  /// the body never comes back on its own.
  Future<void> completeFirstRun(int chosen) async {
    await core.request('settings.update', <String, Object?>{'key': 'mode', 'value': '$chosen'});
    await core.request('settings.update', <String, Object?>{'key': 'welcomed', 'value': '1'});
    mode = chosen;
    welcomed = true;
    await saveAppearance(appearance.copyWith(view: viewForMode(chosen)));
    notifyListeners();
  }

  /// What the strip shows, how its bars are drawn, and its colours. Read from
  /// the core on every refresh so the window and the strip cannot disagree.
  Appearance appearance = Appearance.defaults;

  int todayDownBytes = 0;
  int todayUpBytes = 0;

  /// Save the strip's appearance. Returns null when the core took it, or the
  /// core's own sentence when it refused: a pair of colours that cannot be read
  /// together is refused by number, and a refused choice is not applied here
  /// either, so the window cannot show a colour the strip will not draw.
  Future<String?> saveAppearance(Appearance wanted) async {
    try {
      final Map<String, dynamic> reply =
          await core.query('appearance.set', wanted.toJson());
      final String refusal = (reply['error'] as String?) ?? '';
      if (reply['saved'] == true && refusal.isEmpty) {
        appearance = wanted;
        notifyListeners();
        return null;
      }
      return refusal.isEmpty ? 'the appearance was not saved' : refusal;
    } catch (e) {
      _log(e);
      return 'the appearance was not saved';
    }
  }

  /// Null when the budget was stored, or the core's own sentence saying which
  /// field it refused and what the range is. The caller shows that sentence and
  /// stays open: a refusal nobody reads is a silent failure, and the person
  /// would believe they set a budget they did not set.
  Future<String?> addLimit({
    required int period,
    required int bytes,
    required int warnPercent,
    required int onReach,
    int anchorDay = 1,
    /// 0 for the whole line, 1 for one program. A program limit is the only
    /// kind that can block: the core applies the block to the limit's own
    /// program, and the whole line has none.
    int scope = 0,
    int appId = 0,
  }) async {
    final Map<String, dynamic> reply = await core.request('limits.upsert', <String, Object?>{
      'scope': scope,
      'app_id': appId,
      'period': period,
      'bytes': bytes,
      'warn_percent': warnPercent,
      'on_reach': onReach,
      'anchor_day': anchorDay,
    });
    final Object? error = reply['error'];
    if (error != null) {
      _log(error.toString());
      return error.toString();
    }
    await refresh();
    return null;
  }

  /// The key that makes the migration below happen once and only once. A notice
  /// on every launch is a notice people learn to dismiss without reading.
  static const String limitBlockMigratedKey = 'limit_block_migrated';

  /// Set when this launch changed a total limit that was set to block. The
  /// screen shows one line saying GexoNet changed it, not the person.
  bool limitBlockMigrated = false;

  /// A total limit cannot block: the core applies a block to the limit's own
  /// program, and a total limit has none, so those rows fired block_failed and
  /// blocked nothing. The choice is gone from the screen; this rewrites the rows
  /// that already carry it, once, and says so.
  ///
  /// Only rows that are total-scoped with block set are touched. A per-program
  /// limit with block is legitimate, and a sweep that guesses by "looks wrong"
  /// would eat exactly the rows the feature is for.
  Future<void> migrateTotalLimitsSetToBlock() async {
    try {
      final Map<String, dynamic> done =
          await core.query('settings.get', <String, Object?>{'key': limitBlockMigratedKey});
      if ((done['value'] as String?) == '1') return;
      final List<LimitView> total = limits
          .where((LimitView l) => l.scope == 0 && l.onReach == 2)
          .toList(growable: false);
      for (final LimitView l in total) {
        // The same shape addLimit writes for a warning, so the row is one the
        // rest of the app already understands.
        await core.request('limits.upsert', <String, Object?>{
          'id': l.id,
          'scope': 0,
          'period': l.period,
          'bytes': l.bytes,
          'warn_percent': l.warnPercent,
          'on_reach': 1,
          'anchor_day': l.anchorDay,
        });
      }
      await core.request('settings.update', <String, Object?>{
        'key': limitBlockMigratedKey,
        'value': '1',
      });
      if (total.isNotEmpty) {
        limitBlockMigrated = true;
        await refresh();
      }
    } catch (e) {
      _log(e);
    }
  }

  Future<void> deleteLimit(int id) async {
    await core.request('limits.delete', <String, Object?>{'id': id});
    await refresh();
  }

  /// Null when the last rule change reached Windows Firewall, a message when it
  /// did not, so the switch cannot claim something the firewall never accepted.
  /// Why the last block or unblock did not happen, as a key the window
  /// translates. The core's own words go to the log, not to a screen that may
  /// be in Arabic.
  String? lastRuleErrorKey;

  /// The rules Windows Firewall really has, as "app id:out|in".
  ///
  /// Read from the firewall, not from the app's own table: a rule can vanish
  /// under us (a firewall reset, a group policy, a program that moved), and a
  /// screen that only reads its own table keeps saying blocked while the
  /// program talks. Empty when the read failed, which is why
  /// [firewallReadFailed] exists: "could not read" is not "all gone".
  Set<String> firewallPresent = <String>{};
  bool firewallReadFailed = false;

  /// True when he asked for a block and Windows no longer has the rule.
  bool ruleMissingInFirewall(RuleView rule) =>
      !firewallReadFailed &&
      rule.action == 1 &&
      !firewallPresent.contains('${rule.appId}:${rule.direction == 0 ? 'out' : 'in'}');

  /// Ask Windows which of our rules are still there. Called when the Access
  /// screen opens and after a change, not on the five-second tick: enumerating
  /// every firewall rule every five seconds is work nobody asked for.
  Future<void> checkFirewallRules() async {
    try {
      final Map<String, dynamic> reply = await core.query('firewall.present');
      final Object? error = reply['error'];
      if (error != null) {
        _log(error.toString());
        firewallReadFailed = true;
        firewallPresent = <String>{};
      } else {
        firewallReadFailed = false;
        firewallPresent = <String>{
          for (final dynamic e in (reply['rules'] as List<dynamic>?) ?? <dynamic>[])
            if (e is Map<String, dynamic>)
              '${(e['app_id'] as num?)?.toInt() ?? 0}:'
                  '${e['outbound'] == true ? 'out' : 'in'}',
        };
      }
    } catch (e) {
      _log(e);
      firewallReadFailed = true;
      firewallPresent = <String>{};
    }
    notifyListeners();
  }

  Future<void> setRule({required int appId, required bool blocked}) async {
    final Map<String, dynamic> reply = await core.request('rules.set', <String, Object?>{
      'app_id': appId,
      'direction': 0, // outbound only: never inbound, never a blanket block
      'action': blocked ? 1 : 0,
    });
    final bool applied = reply['applied'] as bool? ?? false;
    if (!applied) {
      // Kept for the log, never shown: it is the core's English.
      _log(reply['error'] ?? 'Windows Firewall did not accept the change');
    }
    lastRuleErrorKey = applied ? null : 'ruleRefused';
    await refresh();
  }

  /// One action that removes every rule this app ever wrote.
  Future<void> revertRules() async {
    final Map<String, dynamic> reply = await core.request('firewall.revert_all');
    final bool applied = reply['applied'] as bool? ?? false;
    if (!applied) _log(reply['error'] ?? 'could not remove the rules');
    await checkFirewallRules();
    lastRuleErrorKey = applied ? null : 'ruleRefused';
    await refresh();
  }

  @override
  void dispose() {
    _ticks?.cancel();
    /* The five-second refresh timer outlived the state: it kept calling
     * refresh() and notifyListeners() on a disposed object. Harmless only
     * because the process usually exits at the same moment. */
    _refresh?.cancel();
    super.dispose();
  }
}
