#ifndef GX_COMMON_BYTES_H
#define GX_COMMON_BYTES_H

#include <cstdint>

namespace gx {

/* Direction is the index into every two-element per-flow array in the core. */
enum class Direction : uint8_t { Down = 0, Up = 1 };

constexpr int kDirectionCount = 2;

inline int dirIndex(Direction d) { return static_cast<int>(d); }

}  // namespace gx

#endif
