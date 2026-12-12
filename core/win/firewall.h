#ifndef GX_WIN_FIREWALL_H
#define GX_WIN_FIREWALL_H

#include <cstdint>
#include <string>
#include <vector>

namespace gx {

/* One per-program rule, as the plan describes it: a name we can find again, the
 * program's full path, a direction and an action, in the GexoNet group. */
struct FirewallRuleSpec {
  int64_t app_id = 0;
  std::string program_path;
  bool outbound = true;
  bool block = true;
};

/* Creates or updates the rule in Windows Firewall. Needs administrator rights;
 * returns false with a readable reason when it cannot. */
bool ApplyFirewallRule(const FirewallRuleSpec& spec, std::string* error);

/* Removes the rule for one program and direction. */
bool RemoveFirewallRule(int64_t app_id, bool outbound, std::string* error);

/* Removes every rule in the GexoNet group: the one-click way back to a working
 * network. */
bool RemoveAllGexoNetRules(std::string* error);

/* Every rule this app owns, as "name -> program", read back from the firewall.
 * This is how the app proves a rule exists or is gone instead of assuming it. */
std::vector<std::string> ListGexoNetRules(std::string* error);

/* True when this build can change the firewall at all. */
bool FirewallAvailable();

}  // namespace gx

#endif
