#pragma once

#include <string>

namespace gx {

/* Creates the directory that holds `path`, if it is not there yet.
 *
 * Best effort: the caller opens the file afterwards and reports the real error,
 * so this returns nothing. It takes the path apart with a path function rather
 * than a shell, because the path can contain anything a file name can, and a
 * shell would read some of those characters as its own. */
void EnsureParentDirectory(const std::string& path);

}  // namespace gx
