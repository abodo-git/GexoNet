#ifndef GX_TEST_UTIL_H
#define GX_TEST_UTIL_H

#include <functional>
#include <sstream>
#include <string>
#include <vector>

namespace gxtest {

struct Case {
  std::string name;
  std::function<void()> fn;
};

std::vector<Case>& cases();
extern int failures;
extern int checks;

void fail(const char* file, int line, const std::string& message);

struct Reg {
  Reg(const char* name, std::function<void()> fn) { cases().push_back(Case{name, fn}); }
};

}  // namespace gxtest

#define TEST(name)                                              \
  static void name();                                           \
  static gxtest::Reg reg_##name(#name, name);                   \
  static void name()

#define CHECK(cond)                                                          \
  do {                                                                       \
    ++gxtest::checks;                                                        \
    if (!(cond)) gxtest::fail(__FILE__, __LINE__, std::string("CHECK ") + #cond); \
  } while (0)

#define CHECK_EQ(a, b)                                                       \
  do {                                                                       \
    ++gxtest::checks;                                                        \
    const auto gx_a = (a);                                                   \
    const auto gx_b = (b);                                                   \
    if (!(gx_a == gx_b)) {                                                   \
      std::ostringstream os;                                                 \
      os << "CHECK_EQ " << #a << " == " << #b << " (" << gx_a << " vs "      \
         << gx_b << ")";                                                     \
      gxtest::fail(__FILE__, __LINE__, os.str());                            \
    }                                                                        \
  } while (0)

#endif
