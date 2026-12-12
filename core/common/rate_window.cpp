#include "common/rate_window.h"

namespace gx {

RateWindow::RateWindow(int64_t window_seconds) : window_seconds_(window_seconds) {
  if (window_seconds_ <= 0) window_seconds_ = 60;
}

int64_t RateWindow::span(int64_t seconds) const {
  const int64_t s = seconds < 0 ? window_seconds_ : seconds;
  return s <= 0 ? 1 : s;
}

void RateWindow::add(int64_t ts_sec, uint32_t app_id, Direction dir, uint64_t bytes) {
  seconds_[ts_sec][app_id][dirIndex(dir)] += bytes;
}

uint64_t RateWindow::bytesIn(uint32_t app_id, Direction dir, int64_t now_sec,
                             int64_t seconds) const {
  const int64_t s = span(seconds);
  const int64_t first = now_sec - s + 1;
  uint64_t total = 0;
  auto it = seconds_.lower_bound(first);
  while (it != seconds_.end() && it->first <= now_sec) {
    auto a = it->second.find(app_id);
    if (a != it->second.end()) total += a->second[dirIndex(dir)];
    ++it;
  }
  return total;
}

double RateWindow::rate(uint32_t app_id, Direction dir, int64_t now_sec,
                        int64_t seconds) const {
  const int64_t s = span(seconds);
  return static_cast<double>(bytesIn(app_id, dir, now_sec, s)) / static_cast<double>(s);
}

bool RateWindow::topApp(int64_t now_sec, uint32_t* app_id, uint64_t* bytes,
                        int64_t seconds) const {
  const int64_t s = span(seconds);
  const int64_t first = now_sec - s + 1;
  std::map<uint32_t, uint64_t> totals;
  auto it = seconds_.lower_bound(first);
  while (it != seconds_.end() && it->first <= now_sec) {
    for (const auto& app : it->second) {
      totals[app.first] += app.second[0] + app.second[1];
    }
    ++it;
  }
  bool found = false;
  uint32_t best_app = 0;
  uint64_t best_bytes = 0;
  for (const auto& t : totals) {
    if (!found || t.second > best_bytes) {
      found = true;
      best_app = t.first;
      best_bytes = t.second;
    }
  }
  if (found) {
    if (app_id) *app_id = best_app;
    if (bytes) *bytes = best_bytes;
  }
  return found;
}

void RateWindow::prune(int64_t now_sec, int64_t keep_seconds) {
  const int64_t s = span(keep_seconds);
  const int64_t first = now_sec - s + 1;
  auto it = seconds_.begin();
  while (it != seconds_.end() && it->first < first) it = seconds_.erase(it);
}

}  // namespace gx
