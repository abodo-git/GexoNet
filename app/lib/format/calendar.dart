/// Local calendar days, not fixed-length days.
///
/// A day is not always 86400 seconds: on the day a daylight-saving change
/// happens it is 23 or 25 hours. Anything that subtracts a multiple of 86400
/// from a midnight lands an hour off on those days, so the week window and
/// "yesterday" would include or drop an hour of somebody's traffic twice a
/// year. These helpers do the arithmetic on the calendar instead.
library;

/// Midnight at the start of the local day containing [now], as unix seconds.
int startOfDaySeconds(DateTime now) =>
    DateTime(now.year, now.month, now.day).millisecondsSinceEpoch ~/ 1000;

/// Midnight at the start of the local day [days] calendar days before [now].
///
/// `DateTime(y, m, d - n)` normalises across month and year boundaries and
/// resolves to the local midnight of that date, whatever the offset did in
/// between.
int startOfDaysAgoSeconds(DateTime now, int days) =>
    DateTime(now.year, now.month, now.day - days).millisecondsSinceEpoch ~/ 1000;
