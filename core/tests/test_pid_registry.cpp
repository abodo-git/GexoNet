#include "common/pid_registry.h"
#include "test_util.h"

using gx::PidRegistry;

TEST(pid_registry_keeps_one_app_per_process_instance) {
  PidRegistry r;
  CHECK_EQ(r.resolve(4242, 1000, 11), static_cast<uint32_t>(11));
  CHECK_EQ(r.resolve(4242, 1000, 99), static_cast<uint32_t>(11)); /* same instance */
  CHECK_EQ(r.size(), static_cast<size_t>(1));
}

TEST(pid_registry_treats_a_reused_pid_as_a_new_process) {
  PidRegistry r;
  CHECK_EQ(r.resolve(4242, 1000, 11), static_cast<uint32_t>(11));
  CHECK_EQ(r.resolve(4242, 2000, 22), static_cast<uint32_t>(22)); /* pid reused */
  CHECK_EQ(r.replacements(), static_cast<uint64_t>(1));
  uint32_t app = 0;
  uint64_t created = 0;
  CHECK(r.lookup(4242, &app, &created));
  CHECK_EQ(app, static_cast<uint32_t>(22));
  CHECK_EQ(created, static_cast<uint64_t>(2000));
}

TEST(pid_registry_retire_forgets_the_instance) {
  PidRegistry r;
  r.resolve(7, 100, 3);
  r.retire(7);
  CHECK_EQ(r.size(), static_cast<size_t>(0));
  uint32_t app = 0;
  CHECK(!r.lookup(7, &app, nullptr));
  CHECK_EQ(r.resolve(7, 200, 4), static_cast<uint32_t>(4));
}
