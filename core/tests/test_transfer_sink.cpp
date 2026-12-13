#include "common/transfer_sink.h"
#include "test_util.h"

/* The record must hold each transfer once. A second copy under the machine
 * total doubled every stored figure and made a machine-wide budget fire at half
 * the real usage. */
TEST(transfer_sink_stores_each_transfer_once) {
  gx::Aggregator minutes(60);
  gx::RateWindow rates(60);
  const int64_t now = 1765450000 - (1765450000 % 60);

  gx::RecordTransfer(&minutes, &rates, now + 5, 7, gx::Direction::Down, 1000);
  gx::RecordTransfer(&minutes, &rates, now + 6, 7, gx::Direction::Up, 200);
  gx::RecordTransfer(&minutes, &rates, now + 7, 9, gx::Direction::Down, 300);

  const std::vector<gx::MinuteRow> rows = minutes.drainClosed(now + 60);
  uint64_t stored = 0;
  uint64_t machine_row = 0;
  for (const gx::MinuteRow& row : rows) {
    stored += row.bytes;
    if (row.app_id == gx::kMachineTotalApp) machine_row += row.bytes;
  }
  CHECK_EQ(stored, static_cast<uint64_t>(1500));
  CHECK_EQ(machine_row, static_cast<uint64_t>(0));

  /* The live figures still need a machine total, so the rates keep one. */
  CHECK(rates.bytesIn(gx::kMachineTotalApp, gx::Direction::Down, now + 7, 10) ==
        static_cast<uint64_t>(1300));
}
