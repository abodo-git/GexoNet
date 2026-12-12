#include "common/speed_meter.h"

namespace gx {

SpeedMeter::SpeedMeter(double smoothing) : smoothing_(smoothing) {
  if (smoothing_ <= 0.0 || smoothing_ > 1.0) smoothing_ = 0.3;
}

bool SpeedMeter::update(const std::vector<AdapterSample>& samples, int64_t ts_ms) {
  bool computed = false;
  double raw_down = 0.0;
  double raw_up = 0.0;
  uint64_t total_in = 0;
  uint64_t total_out = 0;
  int interfaces = 0;
  int tunnels = 0;

  for (const auto& s : samples) {
    auto it = previous_.find(s.id);
    if (it == previous_.end()) {
      Previous p;
      p.in_octets = s.in_octets;
      p.out_octets = s.out_octets;
      p.ts_ms = ts_ms;
      previous_.emplace(s.id, p);
      if (s.tunnel) ++tunnels;
      if (!s.loopback && !s.tunnel) {
        total_in += s.in_octets;
        total_out += s.out_octets;
        ++interfaces;
      }
      continue;
    }

    Previous& p = it->second;
    const int64_t dt_ms = ts_ms - p.ts_ms;
    double down = 0.0;
    double up = 0.0;
    if (dt_ms > 0) {
      /* A counter that went backwards was reset (driver reload, adapter
       * re-enable). Treat the interval as zero instead of reporting a
       * negative or a huge spike. */
      const uint64_t d_in = s.in_octets >= p.in_octets ? s.in_octets - p.in_octets : 0;
      const uint64_t d_out = s.out_octets >= p.out_octets ? s.out_octets - p.out_octets : 0;
      const double seconds = static_cast<double>(dt_ms) / 1000.0;
      /* Octets to bits: everything downstream (widget, alerts, the reference
       * display) is in bits per second. */
      down = 8.0 * static_cast<double>(d_in) / seconds;
      up = 8.0 * static_cast<double>(d_out) / seconds;
      p.down_bps = p.has_rate ? smoothing_ * down + (1.0 - smoothing_) * p.down_bps : down;
      p.up_bps = p.has_rate ? smoothing_ * up + (1.0 - smoothing_) * p.up_bps : up;
      p.has_rate = true;
      p.in_octets = s.in_octets;
      p.out_octets = s.out_octets;
      p.ts_ms = ts_ms;
      computed = true;
    }

    if (s.tunnel) {
      ++tunnels;
      continue;
    }
    if (s.loopback) continue;

    total_in += s.in_octets;
    total_out += s.out_octets;
    ++interfaces;
    raw_down += down;
    raw_up += up;
  }

  totals_.raw_down_bps = raw_down;
  totals_.raw_up_bps = raw_up;
  if (computed) {
    totals_.down_bps = smoothing_ * raw_down + (1.0 - smoothing_) * totals_.down_bps;
    totals_.up_bps = smoothing_ * raw_up + (1.0 - smoothing_) * totals_.up_bps;
  }
  totals_.total_in = total_in;
  totals_.total_out = total_out;
  totals_.interfaces = interfaces;
  totals_.tunnels = tunnels;
  return computed;
}

bool SpeedMeter::interfaceRate(const std::string& id, double* down_bps,
                               double* up_bps) const {
  auto it = previous_.find(id);
  if (it == previous_.end()) return false;
  if (down_bps) *down_bps = it->second.down_bps;
  if (up_bps) *up_bps = it->second.up_bps;
  return true;
}

}  // namespace gx
