#include "common/file_paths.h"

#include <filesystem>
#include <system_error>

namespace gx {

void EnsureParentDirectory(const std::string& path) {
  const size_t slash = path.find_last_of("/\\");
  if (slash == std::string::npos || slash == 0) return;
  std::error_code ignored;
  /* Every missing component, the way the old per-segment loop did, and no
   * process between us and the file system. */
  std::filesystem::create_directories(std::filesystem::path(path.substr(0, slash)), ignored);
}

}  // namespace gx
