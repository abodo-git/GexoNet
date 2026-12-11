#ifndef GX_COMMON_SPEED_METER_H
#define GX_COMMON_SPEED_METER_H

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "common/adapter_sample.h"

namespace gx {

struct SpeedTotals {
  double down_bps = 0;      /* smoothed, what the widget shows */
  double up_bps = 0;
  double raw_down_bps = 0;  /* last interval, unsmoothed */
  double raw_up_bps = 0;
  uint64_t total_in = 0;    /* octets over the interfaces counted in the total */
  uint64_t total_out = 0;
  int interfaces = 0;       /* interfaces counted in the total */
  int tunnels = 0;          /* tunnel interfaces seen, reported but not summed */
};

/* Turns adapter octet counters into speed.
 *
 * Rules that keep the number honest: loopback never counts, tunnel interfaces
 * are reported separately so a VPN cannot be counted twice, a counter that
 * goes backwards is a reset rather than a negative rate, and an interface seen
 * for the first time contributes nothing until there is an interval to divide
 * by. The smoothed value is an exponential average so a 1 Hz sample does not
 * make the widget jitter. */
class SpeedMeter {
 public:
  explicit SpeedMeter(double smoothing = 0.3);

  /* Feeds one sample of all interfaces. Returns false when there is nothing to
   * compute yet (first sample, or no time passed). */
  bool update(const std::vector<AdapterSample>& samples, int64_t ts_ms);

  const SpeedTotals& totals() const { return totals_; }

  /* Per-interface rate for the details view. Returns false for an unknown id. */
  bool interfaceRate(const std::string& id, double* down_bps, double* up_bps) const;

  size_t trackedInterfaces() const { return previous_.size(); }

 private:
  struct Previous {
    uint64_t in_octets = 0;
    uint64_t out_octets = 0;
    int64_t ts_ms = 0;
    bool has_rate = false;
    double down_bps = 0;
    double up_bps = 0;
  };

  double smoothing_;
  std::map<std::string, Previous> previous_;
  SpeedTotals totals_;
};

}  // namespace gx

#endif
