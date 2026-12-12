#include "common/limits.h"

#include <algorithm>

namespace gx {

namespace {

constexpr int64_t kSecondsPerDay = 86400;

/* Days since 1970-01-01 to a civil date, and back. Howard Hinnant's algorithm,
 * exact for every date the clock can produce. */
int64_t DaysFromCivil(int64_t y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + static_cast<int64_t>(doe) - 719468;
}

void CivilFromDays(int64_t z, int64_t* y, unsigned* m, unsigned* d) {
  z += 719468;
  const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = static_cast<unsigned>(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const int64_t yy = static_cast<int64_t>(yoe) + era * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  *d = doy - (153 * mp + 2) / 5 + 1;
  *m = mp + (mp < 10 ? 3 : -9);
  *y = yy + (*m <= 2);
}

unsigned DaysInMonth(int64_t year, unsigned month) {
  static const unsigned kDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (month == 2) {
    const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    return leap ? 29 : 28;
  }
  return kDays[month - 1];
}

}  // namespace

int64_t LimitEvaluator::periodStart(LimitPeriod period, int64_t now_local, int anchor_day) {
  const int64_t day_index = now_local >= 0 ? now_local / kSecondsPerDay
                                           : (now_local - kSecondsPerDay + 1) / kSecondsPerDay;
  if (period == LimitPeriod::Day) return day_index * kSecondsPerDay;

  int64_t year = 0;
  unsigned month = 0;
  unsigned day = 0;
  CivilFromDays(day_index, &year, &month, &day);

  const int anchor = std::clamp(anchor_day, 1, 28);
  int64_t start_year = year;
  unsigned start_month = month;
  if (static_cast<int>(day) < anchor) {
    /* This month's period has not begun yet: it started last month. */
    if (start_month == 1) {
      start_month = 12;
      start_year -= 1;
    } else {
      start_month -= 1;
    }
  }
  const unsigned clamped =
      std::min<unsigned>(static_cast<unsigned>(anchor), DaysInMonth(start_year, start_month));
  return DaysFromCivil(start_year, start_month, clamped) * kSecondsPerDay;
}

LimitVerdict LimitEvaluator::evaluate(const LimitRule& rule, uint64_t used, LimitState* state,
                                      int64_t now_local) {
  if (!rule.enabled || rule.bytes == 0) return LimitVerdict::Ok;

  const int64_t start = periodStart(rule.period, now_local, rule.anchor_day);
  if (state && state->period_start != start) {
    /* New period: the flags reset with it. */
    state->period_start = start;
    state->warned = false;
    state->reached = false;
  }

  if (used >= rule.bytes) {
    if (state && state->reached) return LimitVerdict::Ok;
    if (state) {
      state->reached = true;
      state->warned = true;
    }
    return LimitVerdict::Reached;
  }

  const int percent = rule.warn_percent <= 0 ? 0 : rule.warn_percent;
  if (percent > 0 && used * 100 >= rule.bytes * static_cast<uint64_t>(percent)) {
    if (state && state->warned) return LimitVerdict::Ok;
    if (state) state->warned = true;
    return LimitVerdict::Warn;
  }

  return LimitVerdict::Ok;
}

}  // namespace gx
