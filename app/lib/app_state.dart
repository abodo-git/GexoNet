import 'dart:async';
import 'dart:io' show exit;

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

  /// Interface language: "en" or "ar". Stored in settings so it survives a
  /// restart, and the whole window flips direction with it.
  String localeCode = 'en';

  /// False when Windows did not give this process the rights the measurement
  /// needs. The window says so instead of showing a meter that counts nothing.
  bool elevated = true;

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
      await loadLocale();
    } catch (e) {
      error = e.toString();
      notifyListeners();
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
      await core.request('app.relaunch_elevated');
    } catch (e) {
      error = e.toString();
      notifyListeners();
      return;
    }
    exit(0);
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

      final Map<String, dynamic> status = await core.query('app.status');
      elevated = status['elevated'] as bool? ?? true;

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

  /// Null when the last rule change reached Windows Firewall, a message when it
  /// did not, so the switch cannot claim something the firewall never accepted.
  String? lastRuleError;

  Future<void> setRule({required int appId, required bool blocked}) async {
    final Map<String, dynamic> reply = await core.request('rules.set', <String, Object?>{
      'app_id': appId,
      'direction': 0, // outbound only: never inbound, never a blanket block
      'action': blocked ? 1 : 0,
    });
    final bool applied = reply['applied'] as bool? ?? false;
    lastRuleError = applied
        ? null
        : (reply['error'] as String?)?.isNotEmpty == true
            ? reply['error'] as String
            : 'Windows Firewall did not accept the change';
    await refresh();
  }

  /// One action that removes every rule this app ever wrote.
  Future<void> revertRules() async {
    final Map<String, dynamic> reply = await core.request('firewall.revert_all');
    final bool applied = reply['applied'] as bool? ?? false;
    lastRuleError = applied ? null : (reply['error'] as String? ?? 'could not remove the rules');
    await refresh();
  }

  @override
  void dispose() {
    _ticks?.cancel();
    super.dispose();
  }
}
