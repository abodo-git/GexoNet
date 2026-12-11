#include "common/rate_window.h"
#include "test_util.h"

#include <cmath>

using gx::Direction;
using gx::RateWindow;

TEST(rate_window_reports_bytes_per_second) {
  RateWindow w(60);
  w.add(1000, 1, Direction::Down, 10000);
  CHECK(std::fabs(w.rate(1, Direction::Down, 1000, 10) - 1000.0) < 1e-9);
  CHECK_EQ(w.bytesIn(1, Direction::Down, 1000, 10), static_cast<uint64_t>(10000));
}

TEST(rate_window_slides_with_time) {
  RateWindow w(60);
  w.add(995, 1, Direction::Down, 1000);
  CHECK_EQ(w.bytesIn(1, Direction::Down, 1000, 10), static_cast<uint64_t>(1000));
  CHECK_EQ(w.bytesIn(1, Direction::Down, 1010, 10), static_cast<uint64_t>(0));
  CHECK_EQ(w.bytesIn(1, Direction::Down, 1004, 10), static_cast<uint64_t>(1000));
}

TEST(rate_window_picks_the_top_program) {
  RateWindow w(60);
  w.add(100, 1, Direction::Down, 500);
  w.add(100, 2, Direction::Up, 400);
  w.add(101, 2, Direction::Up, 400);
  uint32_t app = 0;
  uint64_t bytes = 0;
  CHECK(w.topApp(101, &app, &bytes, 60));
  CHECK_EQ(app, static_cast<uint32_t>(2));
  CHECK_EQ(bytes, static_cast<uint64_t>(800));
}

TEST(rate_window_breaks_ties_by_app_id) {
  RateWindow w(60);
  w.add(100, 5, Direction::Down, 100);
  w.add(100, 9, Direction::Down, 100);
  uint32_t app = 0;
  CHECK(w.topApp(100, &app, nullptr, 60));
  CHECK_EQ(app, static_cast<uint32_t>(5));
}

TEST(rate_window_prune_bounds_memory) {
  RateWindow w(60);
  for (int i = 0; i < 600; ++i) w.add(1000 + i, 1, Direction::Down, 10);
  CHECK_EQ(w.bucketCount(), static_cast<size_t>(600));
  w.prune(1599, 60);
  CHECK_EQ(w.bucketCount(), static_cast<size_t>(60));
}

TEST(rate_window_empty_has_no_top_app) {
  RateWindow w(60);
  CHECK(!w.topApp(100, nullptr, nullptr));
}
