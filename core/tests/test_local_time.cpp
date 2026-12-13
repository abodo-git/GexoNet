#include "common/local_time.h"
#include "test_util.h"

#include <ctime>

/* These cases only mean anything in a zone whose offset moves during the year.
 * The CI job runs the core tests a second time with TZ=Africa/Cairo for that
 * reason; in a fixed-offset zone the second one returns early rather than
 * passing for the wrong reason. */
namespace {

int64_t DaysFromCivil(int64_t y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + static_cast<int64_t>(doe) - 719468;
}

/* Local midnight as "seconds since 1970 local", which is the shape the limit
 * evaluator works in. */
int64_t LocalMidnight(int year, int month, int day) {
  return DaysFromCivil(year, static_cast<unsigned>(month), static_cast<unsigned>(day)) * 86400;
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

}  // namespace

TEST(local_time_round_trips_in_any_zone) {
  /* A local time in the middle of a day converts back to the same wall clock. */
  const int64_t local = LocalMidnight(2026, 6, 15) + 12 * 3600;
  const int64_t utc = gx::LocalToUtcSeconds(local);
  std::tm back{};
  std::time_t t = static_cast<std::time_t>(utc);
#ifdef _WIN32
  localtime_s(&back, &t);
#else
  localtime_r(&t, &back);
#endif
  CHECK_EQ(back.tm_hour, 12);
  CHECK_EQ(back.tm_mday, 15);
}

TEST(local_time_uses_the_offset_of_that_day_not_of_today) {
  if (!ZoneHasDaylightSaving()) return;
  /* The day the clocks go forward, local midnight is still on the winter
   * offset, so the UTC instant is an hour earlier than the summer offset would
   * say. That hour is the one a daily budget used to count twice. */
  const int64_t local_midnight = LocalMidnight(2026, 4, 24);
  const int64_t utc = gx::LocalToUtcSeconds(local_midnight);
  const int64_t with_summer_offset = local_midnight - 3 * 3600;
  CHECK(utc != with_summer_offset);
  /* At that local midnight the winter offset (+2) was still in force, so the
   * real UTC instant is an hour later than the summer offset would put it. */
  CHECK_EQ(utc - with_summer_offset, static_cast<int64_t>(3600));
}
