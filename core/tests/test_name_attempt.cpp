#include "common/name_attempt.h"
#include "test_util.h"

/* A program that cannot be named must not stay unnamed for the rest of its
 * life: the record would keep its traffic in the unattributed row and the
 * program would show less than it used. */
TEST(name_attempt_retries_after_eight_failures) {
  /* The old rule stopped for good at eight. Time is the throttle now. */
  CHECK(gx::ShouldAttemptName(8, 1000, 1000 + gx::kNameRetryMs));
  CHECK(gx::ShouldAttemptName(80, 1000, 1000 + gx::kNameRetryMs));
}

TEST(name_attempt_waits_out_the_throttle) {
  CHECK(!gx::ShouldAttemptName(3, 5000, 5000));
  CHECK(!gx::ShouldAttemptName(3, 5000, 5000 + gx::kNameRetryMs - 1));
  CHECK(gx::ShouldAttemptName(3, 5000, 5000 + gx::kNameRetryMs));
}

TEST(name_attempt_tries_a_pid_it_has_never_seen) {
  CHECK(gx::ShouldAttemptName(0, 0, 1));
}
