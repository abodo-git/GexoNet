#ifndef GX_WIN_ETW_CONSUMER_H
#define GX_WIN_ETW_CONSUMER_H

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>

#include "common/etw_decode.h"

namespace gx {

struct EtwStats {
  uint64_t events = 0;
  uint64_t bytes = 0;
  uint64_t lost = 0;
  uint64_t decode_failures = 0; /* malformed payloads: a real defect */
  uint64_t skipped_empty = 0;   /* zero-byte transfers: expected, not a defect */
  /* True when Windows ended the session without being asked to. The consumer
   * thread is then gone, events stop arriving, and the rates decay to zero: the
   * meter would report "no traffic" while measuring nothing. */
  bool ended = false;
};

/* Real-time consumer for Microsoft-Windows-Kernel-Network.
 *
 * One session named GexoNet-KernelNetwork, real-time delivery, event-record
 * mode, provider keywords 0x30 (IPv4 and IPv6). Every data-transfer event is
 * decoded and handed to the callback with its second-resolution timestamp.
 *
 * Windows only. On any other platform start() fails with a clear error so the
 * portable build still links and its tests still run. */
class EtwConsumer {
 public:
  using Callback = std::function<void(int64_t ts_sec, const NetEvent&)>;

  EtwConsumer();
  ~EtwConsumer();
  EtwConsumer(const EtwConsumer&) = delete;
  EtwConsumer& operator=(const EtwConsumer&) = delete;

  /* Returns false and fills error on failure (no administrator rights, session
   * already owned by another process, provider not present). */
  bool start(Callback cb, std::string* error);
  void stop();
  bool running() const { return running_.load(); }
  EtwStats stats() const;

  /* Opaque, but public: the ETW callback is a plain C function and reaches the
   * object through this. */
  struct Impl;

 private:
  void handleRecord(const void* record);

  Impl* impl_ = nullptr;
  Callback cb_;
  std::atomic<bool> running_{false};
  std::atomic<bool> ended_{false};
  mutable EtwStats stats_;
};

}  // namespace gx

#endif
