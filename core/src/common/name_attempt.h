#ifndef GX_COMMON_NAME_ATTEMPT_H
#define GX_COMMON_NAME_ATTEMPT_H

#include <cstdint>

namespace gx {

/* A pid whose name cannot be read is tried again later, not written off.
 *
 * The old rule gave a pid eight tries and then stopped. A protected process, or
 * one that was briefly busy at startup, failed those eight and then kept every
 * byte it moved for the rest of its life in the unattributed row: the total
 * stayed right, but the program it belonged to showed less than it used and
 * nothing ever tried again. Time is the right throttle rather than a count,
 * because a program that becomes readable should be named as soon as it is. */
inline constexpr int64_t kNameRetryMs = 2000;

inline bool ShouldAttemptName(int attempts, int64_t last_attempt_ms, int64_t now_ms) {
  if (attempts <= 0) return true;
  return now_ms - last_attempt_ms >= kNameRetryMs;
}

}  // namespace gx

#endif
