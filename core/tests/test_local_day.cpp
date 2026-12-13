#include "common/local_day.h"
#include "common/local_time.h"
#include "test_util.h"

#include <ctime>

/* The seven-day chart reads Thursday twice when a day boundary is an hour out.
 * These cases are the gate for that: they only bite in a zone whose offset
 * moves, which is why CI runs the core tests again with TZ=Africa/Cairo. */
namespace {

int64_t DaysFromCivilTest(int64_t y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + static_cast<int64_t>(doe) - 719468;
}

bool ZoneHasDaylightSaving() {
  std::tm jan{};
  jan.tm_year = 2026 - 1900;
  jan.tm_mon = 0;
  jan.tm_mday = 1;
  jan.tm_isdst = -1;
  std::tm jul = jan;
  jul.tm_mon = 6;
  jul.tm_mday = 1;
  jul.tm_isdst = -1;
  const std::time_t a = std::mktime(&jan);
  const std::time_t b = std::mktime(&jul);
  if (a == static_cast<std::time_t>(-1) || b == static_cast<std::time_t>(-1)) return false;
  std::tm la{};
  std::tm lb{};
#ifdef _WIN32
  localtime_s(&la, &a);
  localtime_s(&lb, &b);
#else
  localtime_r(&a, &la);
  localtime_r(&b, &lb);
#endif
  return la.tm_isdst != lb.tm_isdst;
}

/* Local midnight for a civil date, as unix seconds. */
int64_t LocalMidnightUtc(int year, int month, int day) {
  const int64_t civil =
      DaysFromCivilTest(year, static_cast<unsigned>(month), static_cast<unsigned>(day)) * 86400;
  return gx::LocalToUtcSeconds(civil);
}

}  // namespace

TEST(local_days_cover_a_week_one_day_at_a_time) {
  const int64_t start = LocalMidnightUtc(2026, 12, 4);
  const int64_t end = LocalMidnightUtc(2026, 12, 11);
  const std::vector<gx::LocalDay> days = gx::LocalDaysCovering(start, end);
  CHECK_EQ(days.size(), static_cast<size_t>(7));
  if (days.size() == 7) {
    CHECK_EQ(days.front().start_utc, start);
    CHECK_EQ(days.back().end_utc, end);
    for (size_t i = 0; i + 1 < days.size(); ++i) {
      CHECK_EQ(days[i].end_utc, days[i + 1].start_utc);
      CHECK_EQ(days[i].end_utc - days[i].start_utc, static_cast<int64_t>(86400));
    }
  }
}

TEST(local_days_are_23_and_25_hours_across_a_change) {
  if (!ZoneHasDaylightSaving()) return;
  /* The week that contains the end of daylight saving. */
  const int64_t start = LocalMidnightUtc(2026, 10, 26);
  const int64_t end = LocalMidnightUtc(2026, 11, 2);
  const std::vector<gx::LocalDay> days = gx::LocalDaysCovering(start, end);
  CHECK_EQ(days.size(), static_cast<size_t>(7));
  int long_days = 0;
  int short_days = 0;
  for (const gx::LocalDay& day : days) {
    const int64_t hours = (day.end_utc - day.start_utc) / 3600;
    if (hours == 25) ++long_days;
    if (hours == 23) ++short_days;
    CHECK(hours == 24 || hours == 23 || hours == 25);
  }
  /* One day of the week is not 24 hours; which one depends on the zone. */
  CHECK_EQ(long_days + short_days, 1);
  /* And every boundary is a distinct instant, which is what stops the chart
   * printing the same weekday twice. */
  for (size_t i = 0; i + 1 < days.size(); ++i) {
    CHECK(days[i].start_utc < days[i + 1].start_utc);
  }
}

TEST(folding_puts_every_hour_in_exactly_one_day) {
  const int64_t start = LocalMidnightUtc(2026, 10, 26);
  const int64_t end = LocalMidnightUtc(2026, 11, 2);
  const std::vector<gx::LocalDay> days = gx::LocalDaysCovering(start, end);

  /* One hour row for every hour of the week, each holding 10 bytes. */
  std::vector<gx::MinuteRow> hours;
  for (int64_t ts = start; ts < end; ts += 3600) {
    gx::MinuteRow row;
    row.ts_minute = ts;
    row.app_id = 1;
    row.dir = gx::Direction::Down;
    row.bytes = 10;
    row.packets = 1;
    hours.push_back(row);
  }
  const std::vector<gx::MinuteRow> folded = gx::FoldIntoLocalDays(hours, days);
  CHECK_EQ(folded.size(), days.size());
  uint64_t total = 0;
  for (const gx::MinuteRow& row : folded) total += row.bytes;
  CHECK_EQ(total, static_cast<uint64_t>(hours.size()) * 10);
  /* The long day holds one more hour than the others, and the short one less. */
  for (const gx::MinuteRow& row : folded) {
    for (const gx::LocalDay& day : days) {
      if (row.ts_minute != day.start_utc) continue;
      const int64_t hours_in_day = (day.end_utc - day.start_utc) / 3600;
      CHECK_EQ(row.bytes, static_cast<uint64_t>(hours_in_day) * 10);
    }
  }
}
