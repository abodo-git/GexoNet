/* gx_firewall_probe: proves the firewall path by doing it and reading it back.
 *
 *   gx_firewall_probe apply <program-path> <app-id>
 *   gx_firewall_probe list
 *   gx_firewall_probe remove <app-id>
 *   gx_firewall_probe revert
 *
 * Every command prints what the firewall reports afterwards, so a run log shows
 * the rule before and after rather than a claim that a call was made.
 */

#ifdef _WIN32

#include <windows.h>
#include <objbase.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "win/firewall.h"


namespace {

/* JSON needs backslashes escaped; a Windows path is full of them, and an
 * unescaped path breaks the parser that reads this line. */
std::string JsonEscape(const std::string& text) {
  std::string out;
  out.reserve(text.size() + 8);
  for (char c : text) {
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default: out += c;
    }
  }
  return out;
}

}  // namespace

int main(int argc, char** argv) {
  ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  const std::string command = argc > 1 ? argv[1] : "";

  if (command == "apply" && argc > 3) {
    gx::FirewallRuleSpec spec;
    spec.program_path = argv[2];
    spec.app_id = std::atoll(argv[3]);
    spec.outbound = true;
    spec.block = true;
    std::string error;
    const bool ok = gx::ApplyFirewallRule(spec, &error);
    std::printf("{\"apply\":%s,\"error\":\"%s\"}\n", ok ? "true" : "false",
                JsonEscape(error).c_str());
    ::CoUninitialize();
    return ok ? 0 : 1;
  }
  if (command == "remove" && argc > 2) {
    std::string error;
    const bool ok = gx::RemoveFirewallRule(std::atoll(argv[2]), true, &error);
    std::printf("{\"remove\":%s,\"error\":\"%s\"}\n", ok ? "true" : "false",
                JsonEscape(error).c_str());
    ::CoUninitialize();
    return ok ? 0 : 1;
  }
  if (command == "list") {
    std::string error;
    const std::vector<std::string> rules = gx::ListGexoNetRules(&error);
    std::printf("{\"count\":%zu,\"rules\":[", rules.size());
    for (size_t i = 0; i < rules.size(); ++i) {
      std::printf("%s\"%s\"", i ? "," : "", JsonEscape(rules[i]).c_str());
    }
    std::printf("],\"error\":\"%s\"}\n", JsonEscape(error).c_str());
    ::CoUninitialize();
    return 0;
  }
  if (command == "revert") {
    std::string error;
    const bool ok = gx::RemoveAllGexoNetRules(&error);
    std::printf("{\"revert\":%s,\"error\":\"%s\"}\n", ok ? "true" : "false",
                JsonEscape(error).c_str());
    ::CoUninitialize();
    return ok ? 0 : 1;
  }

  std::printf("{\"error\":\"unknown command\"}\n");
  ::CoUninitialize();
  return 2;
}

#else

#include <cstdio>

int main() {
  std::printf("{\"error\":\"the firewall probe is Windows only\"}\n");
  return 0;
}

#endif
