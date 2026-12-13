import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/format/calendar.dart';

/// Local calendar arithmetic, tested in a zone that has a daylight-saving
/// change. The CI job runs this file twice: once in UTC, where a day is always
/// 86400 seconds and the old code passed, and once in Africa/Cairo, where it
/// does not.
void main() {
  test('a day start is a local midnight', () {
    for (final DateTime now in <DateTime>[
      DateTime(2026, 4, 24, 13, 45),
      DateTime(2026, 10, 29, 2, 30),
      DateTime(2026, 12, 31, 23, 59),
      DateTime(2027, 1, 1, 0, 1),
    ]) {
      final DateTime start =
          DateTime.fromMillisecondsSinceEpoch(startOfDaySeconds(now) * 1000);
      /* The start of the local day is whatever local time that date begins at.
       * On the one morning a year the clocks jump at midnight, there is no
       * 00:00 that day and the day begins at 01:00; every other day it is a
       * midnight. */
      expect(start, DateTime(now.year, now.month, now.day),
          reason: 'start of ${now.toIso8601String()}');
      expect(start.hour, anyOf(0, 1));
    }
  });

  test('yesterday starts at the previous calendar midnight, whatever the offset did', () {
    for (final DateTime now in <DateTime>[
      DateTime(2026, 4, 24, 13, 45), // the day Egypt's DST begins in 2026 (23 hours)
      DateTime(2026, 10, 29, 13, 45), // and the day it ends (25 hours)
      DateTime(2026, 3, 1, 9, 0), // across a month boundary
      DateTime(2027, 1, 1, 9, 0), // across a year boundary
    ]) {
      final DateTime yesterdayStart =
          DateTime.fromMillisecondsSinceEpoch(startOfDaysAgoSeconds(now, 1) * 1000);
      final DateTime expected = DateTime(now.year, now.month, now.day - 1);
      expect(yesterdayStart, expected,
          reason: 'yesterday before ${now.toIso8601String()} is not the previous date');
      expect(yesterdayStart.hour, anyOf(0, 1));
    }
  });

  test('the seven-day window starts at a local midnight six days back', () {
    for (final DateTime now in <DateTime>[
      DateTime(2026, 4, 24, 13, 45),
      DateTime(2026, 10, 29, 13, 45),
      DateTime(2026, 1, 3, 8, 0),
    ]) {
      final DateTime start =
          DateTime.fromMillisecondsSinceEpoch(startOfDaysAgoSeconds(now, 6) * 1000);
      expect(start, DateTime(now.year, now.month, now.day - 6));
      expect(start.hour, anyOf(0, 1));
    }
  });

  test('a daylight-saving day is not 86400 seconds long, and that is the point', () {
    /* On the two days a year the offset moves, the naive subtraction and the
     * calendar answer differ by an hour. In a zone without DST they agree,
     * which is why this file is also run in Cairo. */
    /* The day after a change is where the subtraction shows: the previous day
     * was 23 or 25 hours, so 86400 seconds before this midnight is not that
     * day's midnight. */
    for (final DateTime dstStart in <DateTime>[
      DateTime(2026, 4, 25, 12),
      DateTime(2026, 10, 30, 12),
    ]) {
    final int calendar = startOfDaysAgoSeconds(dstStart, 1);
    final int naive = startOfDaySeconds(dstStart) - 86400;
    final Duration naiveDay = Duration(
        seconds: startOfDaySeconds(dstStart) - startOfDaysAgoSeconds(dstStart, 1));
    // ignore: avoid_print
    print('day before ${dstStart.toIso8601String()}: calendar start $calendar, '
        'naive start $naive, calendar day length ${naiveDay.inHours}h');
    expect(naiveDay.inHours, anyOf(23, 24, 25),
        reason: 'a local day is 23, 24 or 25 hours, never anything else');
    /* In a zone with a change on that day the two disagree by an hour, and the
     * naive one is the one that was wrong: it lands at 23:00 or 01:00 rather
     * than at midnight. */
    if (DateTime(dstStart.year, dstStart.month, dstStart.day).timeZoneOffset !=
        DateTime(dstStart.year, dstStart.month, dstStart.day - 1).timeZoneOffset) {
      expect(naive, isNot(calendar),
          reason: 'a daylight-saving day must show the naive arithmetic failing');
      expect(naiveDay.inHours, isNot(24));
    }
    }
  });
}
