#include "common/speed_meter.h"
#include "test_util.h"

#include <cmath>

using gx::AdapterSample;
using gx::SpeedMeter;

namespace {

AdapterSample nic(const char* id, uint64_t in, uint64_t out) {
  AdapterSample s;
  s.id = id;
  s.name = id;
  s.in_octets = in;
  s.out_octets = out;
  return s;
}

bool near(double a, double b, double tolerance = 1.0) { return std::fabs(a - b) <= tolerance; }

}  // namespace

TEST(speed_meter_needs_two_samples) {
  SpeedMeter m;
  std::vector<AdapterSample> s{nic("eth0", 1000, 500)};
  CHECK(!m.update(s, 1000));
  CHECK_EQ(m.totals().down_bps, 0.0);
  s[0].in_octets = 2000;
  CHECK(m.update(s, 2000));
}

TEST(speed_meter_converts_octets_to_bits_per_second) {
  SpeedMeter m(1.0); /* no smoothing, so the number is exact */
  std::vector<AdapterSample> s{nic("eth0", 0, 0)};
  m.update(s, 1000);
  s[0].in_octets = 125000;  /* 125 kB in one second */
  s[0].out_octets = 12500;
  CHECK(m.update(s, 2000));
  CHECK(near(m.totals().down_bps, 1000000.0)); /* 1 Mbit/s */
  CHECK(near(m.totals().up_bps, 100000.0));
}

TEST(speed_meter_ignores_loopback_in_the_total) {
  SpeedMeter m(1.0);
  AdapterSample loop = nic("loop", 0, 0);
  loop.loopback = true;
  std::vector<AdapterSample> s{nic("eth0", 0, 0), loop};
  m.update(s, 1000);
  s[0].in_octets = 125000;
  s[1].in_octets = 999999;
  CHECK(m.update(s, 2000));
  CHECK(near(m.totals().down_bps, 1000000.0));
  CHECK_EQ(m.totals().interfaces, 1);
}

TEST(speed_meter_reports_tunnels_without_double_counting) {
  SpeedMeter m(1.0);
  AdapterSample vpn = nic("vpn", 0, 0);
  vpn.tunnel = true;
  std::vector<AdapterSample> s{nic("eth0", 0, 0), vpn};
  m.update(s, 1000);
  s[0].in_octets = 125000;
  s[1].in_octets = 125000; /* the same traffic, seen again on the tunnel */
  CHECK(m.update(s, 2000));
  CHECK(near(m.totals().down_bps, 1000000.0));
  CHECK_EQ(m.totals().tunnels, 1);
}

TEST(speed_meter_treats_a_counter_reset_as_zero) {
  SpeedMeter m(1.0);
  std::vector<AdapterSample> s{nic("eth0", 5000000, 0)};
  m.update(s, 1000);
  s[0].in_octets = 100; /* driver reloaded, counters restarted */
  CHECK(m.update(s, 2000));
  CHECK(near(m.totals().raw_down_bps, 0.0));
  CHECK(m.totals().down_bps >= 0.0);
}

TEST(speed_meter_a_new_interface_does_not_spike) {
  SpeedMeter m(1.0);
  std::vector<AdapterSample> s{nic("eth0", 1000, 0)};
  m.update(s, 1000);
  s.push_back(nic("wifi", 900000000, 0)); /* joins with a lifetime total */
  s[0].in_octets = 2000;
  CHECK(m.update(s, 2000));
  CHECK(near(m.totals().raw_down_bps, 8000.0)); /* only eth0's delta */
}

TEST(speed_meter_smoothing_moves_towards_the_new_rate) {
  SpeedMeter m(0.5);
  std::vector<AdapterSample> s{nic("eth0", 0, 0)};
  m.update(s, 1000);
  s[0].in_octets = 125000; /* 1 Mbit/s */
  m.update(s, 2000);
  const double first = m.totals().down_bps;
  s[0].in_octets = 250000;
  m.update(s, 3000);
  const double second = m.totals().down_bps;
  CHECK(first > 0.0);
  CHECK(second > first);       /* moving towards 1 Mbit/s */
  CHECK(second < 1000000.0);   /* without jumping straight there */
}

TEST(speed_meter_tracks_totals_and_per_interface_rates) {
  SpeedMeter m(1.0);
  std::vector<AdapterSample> s{nic("eth0", 1000, 2000), nic("wifi", 500, 0)};
  m.update(s, 1000);
  s[0].in_octets = 2000;
  s[1].in_octets = 1500;
  m.update(s, 2000);
  CHECK_EQ(m.totals().total_in, static_cast<uint64_t>(3500));
  CHECK_EQ(m.trackedInterfaces(), static_cast<size_t>(2));
  double down = 0, up = 0;
  CHECK(m.interfaceRate("wifi", &down, &up));
  CHECK(near(down, 8000.0));
  CHECK(!m.interfaceRate("nope", &down, &up));
}
