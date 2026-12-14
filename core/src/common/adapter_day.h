#ifndef GX_COMMON_ADAPTER_DAY_H
#define GX_COMMON_ADAPTER_DAY_H

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "common/adapter_sample.h"

namespace gx {

/* Today's traffic as the network card saw it.
 *
 * Windows keeps an exact 64-bit octet counter per interface, and that counter
 * is the ground truth: it includes the traffic of services, of other sessions
 * and of anything the per-process measurement could not name. It is what a
 * person compares the app against when they look at Windows' own screen, which
 * is why «today» means this number and the difference from what the app could
 * name is shown rather than hidden.
 *
 * The counters are totals since the interface came up, so a day's figure is a
 * difference: the value now minus the value at local midnight. Two things make
 * that arithmetic worth its own unit, tested without Windows:
 *   - a counter can go backwards (driver reload, interface reset), and a
 *     subtraction that produces a negative or a huge number is worse than no
 *     number at all;
 *   - a day is a local calendar day, which is not always 86400 seconds.
 *
 * A period when the app was not running has no samples, so the figure is what
 * the card saw while the app was watching. It is never presented as more.
 */
class AdapterDayCounter {
 public:
  /* One reading of the interfaces. day_start_sec is the local midnight the
   * figure belongs to; a reading that belongs to a new day starts that day at
   * zero. Returns false when there was nothing to read. */
  bool observe(const std::vector<AdapterSample>& samples, int64_t day_start_sec);

  uint64_t downBytes() const { return down_; }
  uint64_t upBytes() const { return up_; }
  int64_t dayStart() const { return day_start_; }

  /* True once a day has a baseline, so a caller can tell "no traffic" from "not
   * watching yet". */
  bool hasBaseline() const { return baseline_set_; }

 private:
  struct Last {
    uint64_t in = 0;
    uint64_t out = 0;
  };

  uint64_t down_ = 0;
  uint64_t up_ = 0;
  int64_t day_start_ = 0;
  bool baseline_set_ = false;
  std::map<std::string, Last> last_;
};

/* The traffic that moved on the card but was not named by the meter, which is
 * what the dashboard shows under the total. Never negative: a figure larger
 * than the card's own would be the meter claiming more than the network did,
 * and the line says nothing rather than something impossible. */
uint64_t UnattributedBytes(uint64_t adapter_bytes, uint64_t attributed_bytes);

}  // namespace gx

#endif  // GX_COMMON_ADAPTER_DAY_H
