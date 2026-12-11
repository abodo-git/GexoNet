#include "common/pid_registry.h"

namespace gx {

uint32_t PidRegistry::resolve(uint32_t pid, uint64_t create_time, uint32_t app_id_hint) {
  auto it = entries_.find(pid);
  if (it != entries_.end()) {
    if (it->second.create_time == create_time) return it->second.app_id;
    /* Same pid, different process: the old instance is gone. */
    ++replacements_;
    it->second.create_time = create_time;
    it->second.app_id = app_id_hint;
    return app_id_hint;
  }
  entries_.emplace(pid, Entry{create_time, app_id_hint});
  return app_id_hint;
}

void PidRegistry::retire(uint32_t pid) { entries_.erase(pid); }

bool PidRegistry::lookup(uint32_t pid, uint32_t* app_id, uint64_t* create_time) const {
  auto it = entries_.find(pid);
  if (it == entries_.end()) return false;
  if (app_id) *app_id = it->second.app_id;
  if (create_time) *create_time = it->second.create_time;
  return true;
}

}  // namespace gx
