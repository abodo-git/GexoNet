#ifndef GX_COMMON_PID_REGISTRY_H
#define GX_COMMON_PID_REGISTRY_H

#include <cstddef>
#include <cstdint>
#include <map>

namespace gx {

/* Maps a process instance to a stable app id.
 *
 * A pid alone is not an identity: Windows reuses pids, so the key is the pair
 * (pid, creation time). A reused pid resolves to the app of the new process
 * rather than inheriting the old one's history. */
class PidRegistry {
 public:
  /* Returns the app id for this process instance. app_id_hint is used when the
   * instance is new; it is ignored for an instance already known. */
  uint32_t resolve(uint32_t pid, uint64_t create_time, uint32_t app_id_hint);

  /* Drops a pid whose process has exited. */
  void retire(uint32_t pid);

  bool lookup(uint32_t pid, uint32_t* app_id, uint64_t* create_time) const;

  size_t size() const { return entries_.size(); }
  uint64_t replacements() const { return replacements_; }

 private:
  struct Entry {
    uint64_t create_time;
    uint32_t app_id;
  };
  std::map<uint32_t, Entry> entries_;
  uint64_t replacements_ = 0;
};

}  // namespace gx

#endif
