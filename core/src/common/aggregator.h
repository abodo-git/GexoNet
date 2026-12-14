#ifndef GX_COMMON_AGGREGATOR_H
#define GX_COMMON_AGGREGATOR_H

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

#include "common/bytes.h"

namespace gx {

/* One stored row: bytes and packet count for one app, one direction, one
 * minute. This is the shape written to SQLite. */
struct MinuteRow {
  int64_t ts_minute = 0; /* unix seconds, floored to the minute */
  uint32_t app_id = 0;
  Direction dir = Direction::Down;
  uint64_t bytes = 0;
  uint64_t packets = 0;
};

/* Folds a stream of per-transfer events into minute rows.
 *
 * ETW events arrive with the kernel's timestamp and can land slightly out of
 * order, so events for a minute that has already been drained are counted as
 * late instead of silently dropped or misfiled into the current minute. */
class Aggregator {
 public:
  explicit Aggregator(int64_t minute_seconds = 60);

  void add(int64_t ts_sec, uint32_t app_id, Direction dir, uint64_t bytes);

  /* Every row for minutes strictly before the minute containing now_sec.
   * Removes those rows from live state. Safe to call every second. */
  std::vector<MinuteRow> drainClosed(int64_t now_sec);

  /* Every row, including the minute that is still open.
   *
   * drainClosed leaves the current minute in memory because it is not finished.
   * On quit there is no later tick to finish it: the process exits and that
   * minute is lost, which at a hundred megabits is up to about 750 MB per quit
   * and is exactly why the app's totals could never be reconciled with
   * Windows' own. Called once, on the way out. */
  std::vector<MinuteRow> drainAll();

  /* Rows for the minute containing now_sec, for the live widget. */
  std::vector<MinuteRow> currentMinute(int64_t now_sec) const;

  /* Bytes for one app and direction in the minute containing now_sec. */
  uint64_t bytesIn(uint32_t app_id, Direction dir, int64_t now_sec) const;

  /* Puts drained rows back after a write failed. A flush that could not be
   * saved is retried on the next tick instead of vanishing: a total that is
   * low because the disk refused the write must not look like a quiet
   * network. Minutes older than keep_seconds are given up on and counted, so a
   * database that never opens cannot grow the meter without bound. */
  void restore(const std::vector<MinuteRow>& rows, int64_t now_sec,
               int64_t keep_seconds = 7200);

  /* Bytes currently held in memory because their write failed, and bytes given
   * up on as too old to retry. */
  uint64_t unsavedBytes() const { return unsaved_bytes_; }
  uint64_t discardedBytes() const { return discarded_bytes_; }
  void clearUnsaved() { unsaved_bytes_ = 0; }

  uint64_t lateBytes() const { return late_bytes_; }
  uint64_t lateEvents() const { return late_events_; }
  size_t liveRowCount() const { return rows_.size(); }

 private:
  struct Key {
    int64_t ts_minute;
    uint32_t app_id;
    Direction dir;
    bool operator<(const Key& o) const {
      if (ts_minute != o.ts_minute) return ts_minute < o.ts_minute;
      if (app_id != o.app_id) return app_id < o.app_id;
      return static_cast<int>(dir) < static_cast<int>(o.dir);
    }
  };

  int64_t floorMinute(int64_t ts) const;

  int64_t minute_seconds_;
  std::map<Key, MinuteRow> rows_;
  int64_t drained_before_ = 0; /* minutes below this were already emitted */
  uint64_t late_bytes_ = 0;
  uint64_t late_events_ = 0;
  uint64_t unsaved_bytes_ = 0;
  uint64_t discarded_bytes_ = 0;
};

}  // namespace gx

#endif
