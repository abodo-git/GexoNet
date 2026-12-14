#ifndef GX_COMMON_RULE_NAME_H
#define GX_COMMON_RULE_NAME_H

#include <cstdint>
#include <string>

namespace gx {

/* The firewall rule names GexoNet writes, read back from Windows.
 *
 * A rule is named "GexoNet-<app id>-out" or "GexoNet-<app id>-in". Windows can
 * lose a rule under us - a firewall reset, a group policy, an upgrade that
 * moves the program - and the app's own table would still say the program is
 * blocked. Reading the names back is how the screen can tell him the rule is
 * gone instead of claiming a block that is not there. The parsing lives here,
 * free of the Windows headers, so it is tested on every platform. */
struct RuleName {
  int64_t app_id = 0;
  bool outbound = true;
};

/* True when `entry` is a GexoNet rule name (the list also carries
 * "name -> program" entries; the name is everything before the arrow). */
bool ParseGexoNetRuleName(const std::string& entry, RuleName* out);

}  // namespace gx

#endif
