#include "common/aggregator.h"
#include "test_util.h"

using gx::Aggregator;
using gx::Direction;
using gx::MinuteRow;

namespace {

const MinuteRow* findRow(const std::vector<MinuteRow>& rows, uint32_t app, Direction dir) {
  for (const auto& r : rows) {
    if (r.app_id == app && r.dir == dir) return &r;
  }
  return nullptr;
}

}  // namespace

TEST(aggregator_sums_transfers_in_one_minute) {
  Aggregator a;
  const int64_t t = 1765450000; /* arbitrary fixed second */
  a.add(t, 7, Direction::Down, 1000);
  a.add(t + 5, 7, Direction::Down, 500);
  a.add(t + 6, 7, Direction::Up, 200);

  const auto rows = a.currentMinute(t + 10);
  CHECK_EQ(rows.size(), static_cast<size_t>(2));
  const MinuteRow* down = findRow(rows, 7, Direction::Down);
  CHECK(down != nullptr);
  if (down) {
    CHECK_EQ(down->bytes, static_cast<uint64_t>(1500));
    CHECK_EQ(down->packets, static_cast<uint64_t>(2));
  }
  const MinuteRow* up = findRow(rows, 7, Direction::Up);
  CHECK(up != nullptr);
  if (up) CHECK_EQ(up->bytes, static_cast<uint64_t>(200));
}

TEST(aggregator_separates_apps_and_directions) {
  Aggregator a;
  const int64_t t = 1765450000;
  a.add(t, 1, Direction::Down, 10);
  a.add(t, 1, Direction::Up, 20);
  a.add(t, 2, Direction::Down, 30);
  CHECK_EQ(a.bytesIn(1, Direction::Down, t), static_cast<uint64_t>(10));
  CHECK_EQ(a.bytesIn(1, Direction::Up, t), static_cast<uint64_t>(20));
  CHECK_EQ(a.bytesIn(2, Direction::Down, t), static_cast<uint64_t>(30));
  CHECK_EQ(a.bytesIn(3, Direction::Down, t), static_cast<uint64_t>(0));
}

TEST(aggregator_drains_only_closed_minutes) {
  Aggregator a(60);
  const int64_t minute = 1765450000 - (1765450000 % 60);
  a.add(minute + 1, 1, Direction::Down, 100);
  a.add(minute + 61, 1, Direction::Down, 200); /* next minute */

  auto closed = a.drainClosed(minute + 30);
  CHECK_EQ(closed.size(), static_cast<size_t>(0)); /* current minute stays live */

  closed = a.drainClosed(minute + 60);
  CHECK_EQ(closed.size(), static_cast<size_t>(1));
  if (!closed.empty()) {
    CHECK_EQ(closed[0].ts_minute, minute);
    CHECK_EQ(closed[0].bytes, static_cast<uint64_t>(100));
  }
  CHECK_EQ(a.bytesIn(1, Direction::Down, minute + 61), static_cast<uint64_t>(200));
}

TEST(aggregator_counts_late_events_instead_of_misfiling_them) {
  Aggregator a(60);
  const int64_t minute = 1765450000 - (1765450000 % 60);
  a.add(minute + 10, 1, Direction::Down, 100);
  a.drainClosed(minute + 60); /* that minute is now closed */
  a.add(minute + 20, 1, Direction::Down, 999); /* late arrival */

  CHECK_EQ(a.lateEvents(), static_cast<uint64_t>(1));
  CHECK_EQ(a.lateBytes(), static_cast<uint64_t>(999));
  CHECK_EQ(a.bytesIn(1, Direction::Down, minute + 60), static_cast<uint64_t>(0));
}

TEST(aggregator_handles_out_of_order_within_a_minute) {
  Aggregator a(60);
  const int64_t minute = 1765450000 - (1765450000 % 60);
  a.add(minute + 50, 4, Direction::Up, 300);
  a.add(minute + 10, 4, Direction::Up, 100); /* older, same minute */
  CHECK_EQ(a.bytesIn(4, Direction::Up, minute + 55), static_cast<uint64_t>(400));
}

TEST(aggregator_rolls_over_many_minutes_without_growing) {
  Aggregator a(60);
  const int64_t start = 1765450000 - (1765450000 % 60);
  for (int i = 0; i < 120; ++i) {
    a.add(start + i * 60 + 1, 1, Direction::Down, 1000);
    a.drainClosed(start + i * 60 + 30);
  }
  CHECK_EQ(a.liveRowCount(), static_cast<size_t>(1)); /* only the open minute */
}

TEST(aggregator_restore_keeps_a_failed_flush_and_retries_it) {
  Aggregator a(60);
  const int64_t minute = 1765450000 - (1765450000 % 60);
  a.add(minute + 10, 1, Direction::Down, 500);
  const std::vector<MinuteRow> drained = a.drainClosed(minute + 60);
  CHECK_EQ(drained.size(), static_cast<size_t>(1));

  /* The write failed. Put them back: nothing is lost, and the next drain hands
   * them over again, which is what the retry needs. */
  a.restore(drained, minute + 60);
  CHECK_EQ(a.unsavedBytes(), static_cast<uint64_t>(500));
  const std::vector<MinuteRow> again = a.drainClosed(minute + 120);
  CHECK_EQ(again.size(), static_cast<size_t>(1));
  if (!again.empty()) CHECK_EQ(again[0].bytes, static_cast<uint64_t>(500));

  /* A successful write clears the backlog. */
  a.restore(again, minute + 120);
  a.clearUnsaved();
  CHECK_EQ(a.unsavedBytes(), static_cast<uint64_t>(0));
}

TEST(aggregator_gives_up_on_minutes_too_old_to_retry_and_counts_them) {
  Aggregator a(60);
  const int64_t minute = 1765450000 - (1765450000 % 60);
  MinuteRow old;
  old.ts_minute = minute;
  old.app_id = 2;
  old.dir = Direction::Up;
  old.bytes = 900;
  old.packets = 1;

  /* Three hours later the database still has not opened: retrying this minute
   * is pointless, but the meter must not grow without bound and must not
   * pretend nothing was lost. */
  a.restore(std::vector<MinuteRow>{old}, minute + 3 * 3600, 7200);
  CHECK_EQ(a.unsavedBytes(), static_cast<uint64_t>(0));
  CHECK_EQ(a.discardedBytes(), static_cast<uint64_t>(900));
  CHECK_EQ(a.liveRowCount(), static_cast<size_t>(0));
}
