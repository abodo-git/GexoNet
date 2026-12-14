#include "common/adapter_day.h"

namespace gx {

bool AdapterDayCounter::observe(const std::vector<AdapterSample>& samples,
                               int64_t day_start_sec) {
  if (samples.empty()) return false;
  if (day_start_sec != day_start_) {
    /* A new day: what was counted belongs to the day that ended. */
    day_start_ = day_start_sec;
    down_ = 0;
    up_ = 0;
    last_.clear();
  }

  std::map<std::string, Last> seen;
  for (const AdapterSample& s : samples) {
    /* Loopback is this machine talking to itself and a tunnel's octets are
     * counted again on the interface underneath it, so counting either would
     * report traffic the network never carried. */
    if (s.loopback || s.tunnel) continue;
    Last& entry = seen[s.id];
    entry.in = s.in_octets;
    entry.out = s.out_octets;

    auto previous = last_.find(s.id);
    if (previous == last_.end()) continue; /* first sighting: nothing to diff yet */
    /* A counter that went backwards was reset by the driver or by the
     * interface coming back up. Its current value is what has moved since,
     * which is the only reading that cannot be a negative number. */
    down_ += s.in_octets >= previous->second.in ? s.in_octets - previous->second.in : s.in_octets;
    up_ += s.out_octets >= previous->second.out ? s.out_octets - previous->second.out
                                                : s.out_octets;
  }
  /* An interface that has gone away keeps nothing: its traffic is already
   * counted, and holding it would double count when it comes back. */
  last_.swap(seen);
  baseline_set_ = true;
  return true;
}

uint64_t UnattributedBytes(uint64_t adapter_bytes, uint64_t attributed_bytes) {
  return adapter_bytes > attributed_bytes ? adapter_bytes - attributed_bytes : 0;
}

}  // namespace gx
