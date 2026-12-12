#ifndef GX_COMMON_RATE_WINDOW_H
#define GX_COMMON_RATE_WINDOW_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>

#include "common/bytes.h"

namespace gx {

/* Per-second ring of byte counts, used for the two live numbers the widget
 * shows: current speed, and the top program right now. Bounded memory: one
 * map entry per second, pruned as time moves on. */
class RateWindow {
 public:
  explicit RateWindow(int64_t window_seconds = 60);

  void add(int64_t ts_sec, uint32_t app_id, Direction dir, uint64_t bytes);

  /* Bytes per second for one app and direction over the last `seconds`
   * (default: the window). */
  double rate(uint32_t app_id, Direction dir, int64_t now_sec, int64_t seconds = -1) const;

  uint64_t bytesIn(uint32_t app_id, Direction dir, int64_t now_sec, int64_t seconds = -1) const;

  /* App with the most bytes (both directions) inside the window. Ties go to
   * the lower app id so the widget does not flicker between equal rows. */
  bool topApp(int64_t now_sec, uint32_t* app_id, uint64_t* bytes, int64_t seconds = -1) const;

  /* Drops seconds older than now_sec - keep_seconds. */
  void prune(int64_t now_sec, int64_t keep_seconds = -1);

  size_t bucketCount() const { return seconds_.size(); }

 private:
  int64_t span(int64_t seconds) const;

  int64_t window_seconds_;
  std::map<int64_t, std::map<uint32_t, std::array<uint64_t, kDirectionCount>>> seconds_;
};

}  // namespace gx

#endif
