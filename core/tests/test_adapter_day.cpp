#include "common/adapter_day.h"
#include "test_util.h"

using gx::AdapterDayCounter;
using gx::AdapterSample;
using gx::UnattributedBytes;

namespace {

AdapterSample iface(const char* id, uint64_t in, uint64_t out,
                    bool loopback = false, bool tunnel = false) {
  AdapterSample s;
  s.id = id;
  s.in_octets = in;
  s.out_octets = out;
  s.loopback = loopback;
  s.tunnel = tunnel;
  return s;
}

const int64_t kDay = 1765440000; /* an arbitrary local midnight */

}  // namespace

TEST(adapter_day_counts_nothing_on_the_first_reading) {
  /* The first reading is the baseline: the counters are totals since the
   * interface came up, and none of that happened today. */
  AdapterDayCounter c;
  CHECK(c.observe({iface("eth0", 900000, 40000)}, kDay));
  CHECK_EQ(c.downBytes(), static_cast<uint64_t>(0));
  CHECK_EQ(c.upBytes(), static_cast<uint64_t>(0));
  CHECK(c.hasBaseline());
}

TEST(adapter_day_counts_what_grows_between_readings) {
  AdapterDayCounter c;
  c.observe({iface("eth0", 900000, 40000)}, kDay);
  c.observe({iface("eth0", 900500, 40010)}, kDay);
  c.observe({iface("eth0", 901000, 40020)}, kDay);
  CHECK_EQ(c.downBytes(), static_cast<uint64_t>(1000));
  CHECK_EQ(c.upBytes(), static_cast<uint64_t>(20));
}

TEST(adapter_day_survives_a_counter_that_resets) {
  /* A driver reload puts the counter back to near zero. Subtracting anyway
   * would give a negative or an enormous number; the current value is what has
   * moved since the reset, and that is what is counted. */
  AdapterDayCounter c;
  c.observe({iface("eth0", 900000, 40000)}, kDay);
  c.observe({iface("eth0", 905000, 40100)}, kDay); /* +5000 in, +100 out */
  c.observe({iface("eth0", 300, 7)}, kDay);        /* reset */
  CHECK_EQ(c.downBytes(), static_cast<uint64_t>(5000 + 300));
  CHECK_EQ(c.upBytes(), static_cast<uint64_t>(100 + 7));
}

TEST(adapter_day_starts_again_at_a_new_day) {
  AdapterDayCounter c;
  c.observe({iface("eth0", 900000, 40000)}, kDay);
  c.observe({iface("eth0", 901000, 40010)}, kDay);
  CHECK_EQ(c.downBytes(), static_cast<uint64_t>(1000));
  /* Midnight: the same counters, a new day, and the figure starts at zero. */
  c.observe({iface("eth0", 901000, 40010)}, kDay + 86400);
  CHECK_EQ(c.downBytes(), static_cast<uint64_t>(0));
  CHECK_EQ(c.dayStart(), kDay + 86400);
  c.observe({iface("eth0", 901100, 40011)}, kDay + 86400);
  CHECK_EQ(c.downBytes(), static_cast<uint64_t>(100));
}

TEST(adapter_day_ignores_loopback_and_tunnels) {
  /* This machine talking to itself never touched the network, and a tunnel's
   * octets are counted again on the interface underneath it. */
  AdapterDayCounter c;
  c.observe({iface("lo", 0, 0, true), iface("vpn", 0, 0, false, true),
             iface("eth0", 1000, 100)},
            kDay);
  c.observe({iface("lo", 50000, 50000, true), iface("vpn", 90000, 90000, false, true),
             iface("eth0", 2000, 200)},
            kDay);
  CHECK_EQ(c.downBytes(), static_cast<uint64_t>(1000));
  CHECK_EQ(c.upBytes(), static_cast<uint64_t>(100));
}

TEST(adapter_day_reports_nothing_when_a_counter_is_missing) {
  AdapterDayCounter c;
  CHECK(!c.observe({}, kDay));
  CHECK(!c.hasBaseline());
}

TEST(unattributed_is_never_negative) {
  CHECK_EQ(UnattributedBytes(1000, 400), static_cast<uint64_t>(600));
  CHECK_EQ(UnattributedBytes(400, 1000), static_cast<uint64_t>(0));
  CHECK_EQ(UnattributedBytes(0, 0), static_cast<uint64_t>(0));
}
