#ifndef GX_COMMON_ADAPTER_SAMPLE_H
#define GX_COMMON_ADAPTER_SAMPLE_H

#include <cstdint>
#include <string>

namespace gx {

/* One interface as the stack reports it. The octet counters are exact 64-bit
 * totals maintained by Windows, which is what makes them the ground truth the
 * per-process numbers are checked against. Plain data so the portable logic
 * can be tested without Windows. */
struct AdapterSample {
  std::string id;    /* adapter GUID as text */
  std::string name;  /* friendly name, UTF-8 */
  uint64_t in_octets = 0;
  uint64_t out_octets = 0;
  uint64_t link_in_bps = 0;
  uint64_t link_out_bps = 0;
  bool loopback = false;
  bool tunnel = false;
};

}  // namespace gx

#endif
