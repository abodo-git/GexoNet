#ifndef GX_WIN_PROCESS_MAP_H
#define GX_WIN_PROCESS_MAP_H

#include <cstdint>
#include <string>
#include <vector>

namespace gx {

/* What the core needs to know about a process to name it in the UI. */
struct ProcessInfo {
  uint32_t pid = 0;
  uint64_t create_time = 0; /* FILETIME of process creation, the identity */
  std::string image_path;
  std::string display_name; /* version-resource description, else file name */
  std::string company;
  std::string package_id;   /* packaged (Store) apps only */
  /* Session 0 is where Windows runs its services and its own system processes;
   * a program a person launched is never there. It is the only honest test the
   * machine gives for "this is not one program the user started". */
  bool is_service = false;
};

/* Fills out for one pid. Returns false when the process has already exited or
 * cannot be opened; that is a normal race, not an error. */
bool queryProcess(uint32_t pid, ProcessInfo* out);

/* Every live pid, cheaply, so a poller can notice a process while it is still
 * alive. Names are resolved separately, only for pids not seen before. */
std::vector<uint32_t> ListProcessIds();

/* The creation time of one process, which is its identity: a pid alone can be
 * reused by another program. Cheap - no image path, no version resource. */
bool ProcessCreateTime(uint32_t pid, uint64_t* out);

}  // namespace gx

#endif
