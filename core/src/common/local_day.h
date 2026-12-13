#ifndef GX_COMMON_LOCAL_DAY_H
#define GX_COMMON_LOCAL_DAY_H

#include <cstdint>
#include <ctime>
#include <vector>

#include "common/aggregator.h"

namespace gx {

/* One local calendar day, as a half-open range of UTC seconds. */
struct LocalDay {
  int64_t start_utc = 0;
  int64_t end_utc = 0;
};

/* The offset in force at a UTC instant, in seconds. */
inline int64_t OffsetAtUtc(int64_t utc_seconds) {
  std::time_t t = static_cast<std::time_t>(utc_seconds);
  std::tm local{};
#ifdef _WIN32
  if (localtime_s(&local, &t) != 0) return 0;
#else
  if (localtime_r(&t, &local) == nullptr) return 0;
#endif
  local.tm_isdst = -1;
  const std::time_t back = std::mktime(&local);
  if (back == static_cast<std::time_t>(-1)) return 0;
  return static_cast<int64_t>(back) - utc_seconds;
}

/* Local calendar days covering [from_utc, to_utc), each boundary resolved with
 * the offset that was in force on that day.
 *
 * A day is not 86400 seconds on the two days a year the offset moves, so a
 * single offset applied to a whole range puts a day's boundary an hour out:
 * that is how the seven-day chart came to print Thursday twice. */
std::vector<LocalDay> LocalDaysCovering(int64_t from_utc, int64_t to_utc);

/* Folds rows already bucketed by an hour (or finer) into the local days that
 * contain them. A row belongs to exactly one day; nothing is duplicated and
 * nothing is dropped. */
std::vector<MinuteRow> FoldIntoLocalDays(const std::vector<MinuteRow>& rows,
                                         const std::vector<LocalDay>& days);

}  // namespace gx

#endif
