#include "common/rule_name.h"

namespace gx {

namespace {

const char kPrefix[] = "GexoNet-";

bool ParseId(const std::string& text, int64_t* out) {
  if (text.empty()) return false;
  int64_t value = 0;
  for (const char c : text) {
    if (c < '0' || c > '9') return false;
    value = value * 10 + (c - '0');
    if (value > 1000000000LL) return false;
  }
  *out = value;
  return true;
}

}  // namespace

bool ParseGexoNetRuleName(const std::string& entry, RuleName* out) {
  if (!out) return false;
  const size_t arrow = entry.find(" -> ");
  const std::string name = arrow == std::string::npos ? entry : entry.substr(0, arrow);
  const std::string prefix(kPrefix);
  if (name.compare(0, prefix.size(), prefix) != 0) return false;
  const std::string rest = name.substr(prefix.size());
  const size_t dash = rest.rfind('-');
  if (dash == std::string::npos) return false;
  int64_t app_id = 0;
  if (!ParseId(rest.substr(0, dash), &app_id)) return false;
  const std::string direction = rest.substr(dash + 1);
  if (direction != "out" && direction != "in") return false;
  out->app_id = app_id;
  out->outbound = direction == "out";
  return true;
}

}  // namespace gx
