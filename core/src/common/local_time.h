#ifndef GX_COMMON_LOCAL_TIME_H
#define GX_COMMON_LOCAL_TIME_H

#include <cstdint>
#include <ctime>

namespace gx {

/* Unix seconds for a local wall-clock time given as "seconds since 1970 local".
 *
 * A local day is not always 86400 seconds: on the days the offset moves it is
 * 23 or 25 hours. Subtracting the *current* offset from a period start is
 * therefore an hour out twice a year, which is how a daily budget came to count
 * an hour of the day before. mktime resolves the offset that was in force at
 * that local time, including whether daylight saving applied then. */
inline int64_t LocalToUtcSeconds(int64_t local_seconds) {
  std::time_t t = static_cast<std::time_t>(local_seconds);
  std::tm fields{};
  /* Read the number as a calendar date: that is what "seconds since 1970
   * local" means. gmtime gives the date and time of day without applying any
   * zone, and mktime then resolves that same wall clock in the local zone,
   * using the offset that was in force then. */
#ifdef _WIN32
  if (gmtime_s(&fields, &t) != 0) return local_seconds;
#else
  if (gmtime_r(&t, &fields) == nullptr) return local_seconds;
#endif
  fields.tm_isdst = -1;
  const std::time_t utc = std::mktime(&fields);
  if (utc == static_cast<std::time_t>(-1)) return local_seconds;
  return static_cast<int64_t>(utc);
}

}  // namespace gx

#endif
