#include "common/local_day.h"

#include "common/local_time.h"

namespace gx {

namespace {

constexpr int64_t kSecondsPerDay = 86400;

int64_t FloorDay(int64_t seconds) {
  const int64_t d = seconds / kSecondsPerDay;
  return (seconds < 0 && seconds % kSecondsPerDay != 0) ? d - 1 : d;
}

}  // namespace

std::vector<LocalDay> LocalDaysCovering(int64_t from_utc, int64_t to_utc) {
  std::vector<LocalDay> days;
  if (to_utc <= from_utc) return days;
  /* Start from the local date that contains from_utc, then walk one day at a
   * time, each boundary resolved in its own right. Days that end before
   * from_utc are skipped rather than counted, which is what happens when the
   * offset moved backwards and the containing day began an hour earlier. */
  const int64_t from_local = from_utc + OffsetAtUtc(from_utc);
  int64_t day_index = FloorDay(from_local);
  for (int guard = 0; guard < 400; ++guard) {
    const int64_t start = LocalToUtcSeconds(day_index * kSecondsPerDay);
    const int64_t next = LocalToUtcSeconds((day_index + 1) * kSecondsPerDay);
    ++day_index;
    if (next <= from_utc) continue;
    if (start >= to_utc) break;
    LocalDay day;
    day.start_utc = start;
    day.end_utc = next;
    days.push_back(day);
  }
  return days;
}

std::vector<MinuteRow> FoldIntoLocalDays(const std::vector<MinuteRow>& rows,
                                         const std::vector<LocalDay>& days) {
  std::vector<MinuteRow> out;
  for (const LocalDay& day : days) {
    for (const MinuteRow& row : rows) {
      if (row.ts_minute < day.start_utc || row.ts_minute >= day.end_utc) continue;
      bool merged = false;
      for (MinuteRow& target : out) {
        if (target.ts_minute == day.start_utc && target.app_id == row.app_id &&
            target.dir == row.dir) {
          target.bytes += row.bytes;
          target.packets += row.packets;
          merged = true;
          break;
        }
      }
      if (!merged) {
        MinuteRow copy = row;
        copy.ts_minute = day.start_utc;
        out.push_back(copy);
      }
    }
  }
  return out;
}

}  // namespace gx
