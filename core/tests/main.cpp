#include "test_util.h"

#include <cstdio>

int main() {
  int failed_cases = 0;
  for (const auto& c : gxtest::cases()) {
    const int before = gxtest::failures;
    c.fn();
    const bool ok = gxtest::failures == before;
    if (!ok) ++failed_cases;
    std::printf("%s  %s\n", ok ? "PASS" : "FAIL", c.name.c_str());
  }
  std::printf("\n%d cases, %d checks, %d failures\n",
              static_cast<int>(gxtest::cases().size()), gxtest::checks, gxtest::failures);
  return failed_cases == 0 ? 0 : 1;
}
