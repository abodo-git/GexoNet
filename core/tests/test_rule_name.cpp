#include "common/rule_name.h"

#include "test_util.h"

using gx::ParseGexoNetRuleName;
using gx::RuleName;

/* A rule is named "GexoNet-<app id>-out" or "GexoNet-<app id>-in", and the
 * firewall list hands back "name -> program". Windows can lose a rule under us;
 * reading the names back is how the screen knows the rule is gone instead of
 * claiming a block that is not there. */
TEST(rule_name_parses_the_names_windows_hands_back) {
  RuleName parsed;
  CHECK(ParseGexoNetRuleName("GexoNet-12-out -> C:\\Program Files\\a.exe", &parsed));
  CHECK_EQ(parsed.app_id, static_cast<int64_t>(12));
  CHECK(parsed.outbound);

  CHECK(ParseGexoNetRuleName("GexoNet-7-in", &parsed));
  CHECK_EQ(parsed.app_id, static_cast<int64_t>(7));
  CHECK(!parsed.outbound);
}

TEST(rule_name_refuses_what_is_not_ours) {
  RuleName parsed;
  /* Another program's rule that happens to sit in our group is not a rule we
   * can claim exists: the id has to parse or the entry is not ours. */
  CHECK(!ParseGexoNetRuleName("Some other rule -> C:\\b.exe", &parsed));
  CHECK(!ParseGexoNetRuleName("GexoNet- -> C:\\c.exe", &parsed));
  CHECK(!ParseGexoNetRuleName("GexoNet-12-sideways", &parsed));
  CHECK(!ParseGexoNetRuleName("GexoNet-12x-out", &parsed));
  CHECK(!ParseGexoNetRuleName("", &parsed));
  /* A program path is not an id, however many digits it holds. */
  CHECK(!ParseGexoNetRuleName("GexoNet-C:\\1\\2.exe-out", &parsed));
}
