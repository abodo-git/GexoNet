#include "test_util.h"

#include <cstdio>

namespace gxtest {
int failures = 0;
int checks = 0;

std::vector<Case>& cases() {
  static std::vector<Case> v;
  return v;
}

void fail(const char* file, int line, const std::string& message) {
  ++failures;
  std::printf("    %s:%d: %s\n", file, line, message.c_str());
}
}  // namespace gxtest
