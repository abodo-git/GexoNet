/// Plain data the screens show. Parsed once, so a screen never touches raw
/// JSON and a missing field is a zero rather than a crash.
library;

import '../chart/minute_buckets.dart';

class AppUsage {
  const AppUsage({
    required this.appId,
    required this.name,
    required this.bytes,
    this.isService = false,
  });

  final int appId;
  final String name;
  final int bytes;

  /// True for a row the core saw in session 0: Windows' own services and system
  /// processes. Several of them share one executable, so the row is not one
  /// program a person started, and the screens say so instead of printing a
  /// process name in a list headed "programs".
  final bool isService;

  /// A row whose program could not be identified. The record keeps its bytes
  /// under app id 0, and the window labels them in the user's language rather
  /// than printing the English word "Unknown" in an Arabic build. It reads as a
  /// category, not as a program called Unknown.
  bool get isUnattributed => appId == 0;

  factory AppUsage.fromJson(Map<String, dynamic> json) => AppUsage(
        appId: (json['app_id'] as num?)?.toInt() ?? 0,
        // Empty on purpose: the screen substitutes the localized label, so the
        // data never carries a name it made up.
        name: (json['name'] as String?)?.trim() ?? '',
        bytes: (json['bytes'] as num?)?.toInt() ?? 0,
        isService: json['is_system'] == true,
      );
}

class LimitView {
  const LimitView({
    required this.id,
    required this.scope,
    required this.appId,
    required this.period,
    required this.bytes,
    required this.warnPercent,
    required this.onReach,
    required this.anchorDay,
    required this.enabled,
    this.appName = '',
  });

  final int id;
  final int scope; // 0 total, 1 app
  final int appId;
  final int period; // 0 day, 1 month
  final int bytes;
  final int warnPercent;
  final int onReach; // 0 none, 1 alert, 2 block
  final int anchorDay;

  /// The program a scope-1 limit is about, read with the limit. Empty for a
  /// limit on the whole line. It travels with the limit rather than being looked
  /// up from today's list of programs, so a quiet program's limit still names
  /// it.
  final String appName;
  final bool enabled;

  factory LimitView.fromJson(Map<String, dynamic> json) => LimitView(
        id: (json['id'] as num?)?.toInt() ?? 0,
        scope: (json['scope'] as num?)?.toInt() ?? 0,
        appId: (json['app_id'] as num?)?.toInt() ?? 0,
        period: (json['period'] as num?)?.toInt() ?? 0,
        bytes: (json['bytes'] as num?)?.toInt() ?? 0,
        warnPercent: (json['warn_percent'] as num?)?.toInt() ?? 80,
        onReach: (json['on_reach'] as num?)?.toInt() ?? 1,
        anchorDay: (json['anchor_day'] as num?)?.toInt() ?? 1,
        appName: (json['app_name'] as String?) ?? '',
        enabled: json['enabled'] as bool? ?? true,
      );
}

class RuleView {
  const RuleView({
    required this.id,
    required this.appId,
    required this.direction,
    required this.action,
    required this.source,
  });

  final int id;
  final int appId;
  final int direction;
  final int action; // 0 allow, 1 block
  final String source;

  factory RuleView.fromJson(Map<String, dynamic> json) => RuleView(
        id: (json['id'] as num?)?.toInt() ?? 0,
        appId: (json['app_id'] as num?)?.toInt() ?? 0,
        direction: (json['direction'] as num?)?.toInt() ?? 0,
        action: (json['action'] as num?)?.toInt() ?? 0,
        source: json['source'] as String? ?? 'manual',
      );
}

/// One program's traffic hour by hour over the last day. The total is the sum
/// of the hours it carries, so a row cannot claim more than its own columns.
class AppHourUsage {
  const AppHourUsage({
    required this.appId,
    required this.name,
    required this.bytes,
    required this.hours,
  });

  final int appId;
  final String name;
  final int bytes;
  final List<TrafficBucket> hours;
}
