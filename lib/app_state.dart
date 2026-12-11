import 'dart:async';

import 'package:flutter/foundation.dart';

import 'core/models.dart';
import 'core/network_core.dart';

/// Everything the screens read, refreshed from the core.
class AppState extends ChangeNotifier {
  AppState(this.core);

  final NetworkCore core;

  LiveSnapshot snapshot = LiveSnapshot.empty;
  List<AppUsage> apps = const <AppUsage>[];
  List<LimitView> limits = const <LimitView>[];
  List<RuleView> rules = const <RuleView>[];
  String? error;
  bool started = false;

  StreamSubscription<LiveSnapshot>? _ticks;

  Future<void> start() async {
    try {
      await core.start();
      started = true;
      _ticks = core.ticks.listen((LiveSnapshot s) {
        snapshot = s;
        notifyListeners();
      });
      await refresh();
    } catch (e) {
      error = e.toString();
      notifyListeners();
    }
  }

  Future<void> refresh() async {
    try {
      final int now = DateTime.now().millisecondsSinceEpoch ~/ 1000;
      final DateTime today = DateTime.now();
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
      final Map<String, dynamic> month =
          await core.query('history.top_apps', <String, Object?>{
        'from': monthStart,
        'to': now + 60,
        'limit': 1,
      });
      final List<dynamic> raw = (top['apps'] as List<dynamic>?) ?? <dynamic>[];
      apps = raw
          .map((dynamic e) => AppUsage.fromJson(e as Map<String, dynamic>))
          .where((AppUsage a) => a.bytes > 0)
          .toList(growable: false);
      final List<dynamic> monthRows = (month['apps'] as List<dynamic>?) ?? <dynamic>[];
      monthBytes = monthRows.isEmpty
          ? 0
          : (monthRows.first as Map<String, dynamic>)['bytes'] as int? ?? 0;
      todayBytes = apps.fold<int>(0, (int sum, AppUsage a) => sum + a.bytes);

      final Map<String, dynamic> limitJson = await core.query('limits.list');
      limits = ((limitJson['limits'] as List<dynamic>?) ?? <dynamic>[])
          .map((dynamic e) => LimitView.fromJson(e as Map<String, dynamic>))
          .toList(growable: false);

      final Map<String, dynamic> ruleJson = await core.query('rules.list');
      rules = ((ruleJson['rules'] as List<dynamic>?) ?? <dynamic>[])
          .map((dynamic e) => RuleView.fromJson(e as Map<String, dynamic>))
          .toList(growable: false);
      error = null;
    } catch (e) {
      error = e.toString();
    }
    notifyListeners();
  }

  int todayBytes = 0;
  int monthBytes = 0;

  Future<void> addLimit({
    required int period,
    required int bytes,
    required int warnPercent,
    required int onReach,
    int anchorDay = 1,
  }) async {
    await core.request('limits.upsert', <String, Object?>{
      'scope': 0,
      'period': period,
      'bytes': bytes,
      'warn_percent': warnPercent,
      'on_reach': onReach,
      'anchor_day': anchorDay,
    });
    await refresh();
  }

  Future<void> deleteLimit(int id) async {
    await core.request('limits.delete', <String, Object?>{'id': id});
    await refresh();
  }

  Future<void> setRule({required int appId, required bool blocked}) async {
    await core.request('rules.set', <String, Object?>{
      'app_id': appId,
      'direction': 0,
      'action': blocked ? 1 : 0,
    });
    await refresh();
  }

  @override
  void dispose() {
    _ticks?.cancel();
    super.dispose();
  }
}
