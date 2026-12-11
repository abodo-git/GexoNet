#ifndef GX_WIN_ADAPTER_SAMPLER_H
#define GX_WIN_ADAPTER_SAMPLER_H

#include <cstdint>
#include <string>
#include <vector>

namespace gx {

/* One interface as the stack reports it. Octet counters are exact 64-bit
 * totals maintained by Windows, which is what makes them the ground truth the
 * per-process numbers are checked against. */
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

/* Reads every interface that is up. Returns false and fills error on failure. */
bool sampleAdapters(std::vector<AdapterSample>* out, std::string* error);

}  // namespace gx

#endif
