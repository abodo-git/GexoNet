#ifndef GX_WIN_PROCESS_MAP_H
#define GX_WIN_PROCESS_MAP_H

#include <cstdint>
#include <string>

namespace gx {

/* What the core needs to know about a process to name it in the UI. */
struct ProcessInfo {
  uint32_t pid = 0;
  uint64_t create_time = 0; /* FILETIME of process creation, the identity */
  std::string image_path;
  std::string display_name; /* version-resource description, else file name */
  std::string company;
  std::string package_id;   /* packaged (Store) apps only */
};

/* Fills out for one pid. Returns false when the process has already exited or
 * cannot be opened; that is a normal race, not an error. */
bool queryProcess(uint32_t pid, ProcessInfo* out);

}  // namespace gx

#endif
