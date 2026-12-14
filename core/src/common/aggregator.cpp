#include "common/aggregator.h"

namespace gx {

Aggregator::Aggregator(int64_t minute_seconds) : minute_seconds_(minute_seconds) {
  if (minute_seconds_ <= 0) minute_seconds_ = 60;
}

int64_t Aggregator::floorMinute(int64_t ts) const {
  int64_t m = ts / minute_seconds_;
  if (ts < 0 && ts % minute_seconds_ != 0) --m;
  return m * minute_seconds_;
}

void Aggregator::add(int64_t ts_sec, uint32_t app_id, Direction dir, uint64_t bytes) {
  int64_t m = floorMinute(ts_sec);
  if (m < drained_before_) {
    /* An event for a minute that is already stored. Two things land here: an
     * event that arrived a moment too late, and every event after the clock
     * moved backwards, which is a daylight-saving change or a manual one. The
     * minute cannot be reopened without storing those bytes twice, so they go
     * into the oldest minute that is still open. The bytes are real and the
     * total stays right; only the minute they are filed under is the nearest
     * one still available. They are still counted as late, so the record says
     * the clock moved rather than pretending the traffic arrived on time. */
    ++late_events_;
    late_bytes_ += bytes;
    m = drained_before_;
  }
  Key k{m, app_id, dir};
  auto it = rows_.find(k);
  if (it == rows_.end()) {
    MinuteRow row;
    row.ts_minute = m;
    row.app_id = app_id;
    row.dir = dir;
    row.bytes = bytes;
    row.packets = 1;
    rows_.emplace(k, row);
  } else {
    it->second.bytes += bytes;
    it->second.packets += 1;
  }
}

std::vector<MinuteRow> Aggregator::drainClosed(int64_t now_sec) {
  const int64_t cutoff = floorMinute(now_sec);
  std::vector<MinuteRow> out;
  auto it = rows_.begin();
  while (it != rows_.end() && it->first.ts_minute < cutoff) {
    out.push_back(it->second);
    it = rows_.erase(it);
  }
  if (cutoff > drained_before_) drained_before_ = cutoff;
  return out;
}

std::vector<MinuteRow> Aggregator::drainAll() {
  std::vector<MinuteRow> out;
  out.reserve(rows_.size());
  for (const auto& kv : rows_) out.push_back(kv.second);
  rows_.clear();
  return out;
}

std::vector<MinuteRow> Aggregator::currentMinute(int64_t now_sec) const {
  const int64_t cutoff = floorMinute(now_sec);
  std::vector<MinuteRow> out;
  for (const auto& kv : rows_) {
    if (kv.first.ts_minute == cutoff) out.push_back(kv.second);
  }
  return out;
}

uint64_t Aggregator::bytesIn(uint32_t app_id, Direction dir, int64_t now_sec) const {
  const int64_t cutoff = floorMinute(now_sec);
  auto it = rows_.find(Key{cutoff, app_id, dir});
  return it == rows_.end() ? 0 : it->second.bytes;
}

void Aggregator::restore(const std::vector<MinuteRow>& rows, int64_t now_sec,
                         int64_t keep_seconds) {
  const int64_t oldest = floorMinute(now_sec) - (keep_seconds > 0 ? keep_seconds : 7200);
  for (const MinuteRow& row : rows) {
    if (row.ts_minute < oldest) {
      /* Too old to be worth another try. Counted rather than forgotten, so the
       * window can say that some counted traffic never reached the record. */
      discarded_bytes_ += row.bytes;
      continue;
    }
    Key k{row.ts_minute, row.app_id, row.dir};
    auto it = rows_.find(k);
    if (it == rows_.end()) {
      rows_.emplace(k, row);
    } else {
      it->second.bytes += row.bytes;
      it->second.packets += row.packets;
    }
    unsaved_bytes_ += row.bytes;
  }
}

}  // namespace gx
