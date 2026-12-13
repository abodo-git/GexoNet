#ifndef GX_COMMON_TRANSFER_SINK_H
#define GX_COMMON_TRANSFER_SINK_H

#include <cstdint>

#include "common/aggregator.h"
#include "common/rate_window.h"

namespace gx {

/* The machine-wide row. It belongs to the live rates, which need a total to
 * show a speed, and never to the stored minutes: writing it there stored every
 * transfer twice - once against its program and once against this id - and
 * doubled every total, every history figure and every machine-wide budget. */
inline constexpr uint32_t kMachineTotalApp = 0;

/* One transfer, counted once for the record and twice for the live rates. */
inline void RecordTransfer(Aggregator* minutes, RateWindow* rates, int64_t ts_sec,
                           uint32_t app_id, Direction dir, uint64_t bytes) {
  if (minutes) minutes->add(ts_sec, app_id, dir, bytes);
  if (rates) {
    rates->add(ts_sec, app_id, dir, bytes);
    rates->add(ts_sec, kMachineTotalApp, dir, bytes);
  }
}

}  // namespace gx

#endif
