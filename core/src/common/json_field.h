#ifndef GX_COMMON_JSON_FIELD_H
#define GX_COMMON_JSON_FIELD_H

#include <cstddef>
#include <string>

namespace gx {

/* The number that follows a JSON key, matched as the key really appears in the
 * payload: plain ("ts":1) or escaped inside a JSON string (\"ts\":1).
 *
 * Searching for the bare letters is what broke the liveness check: "ts" also
 * matches the tail of "events", so a check that asked for the publish time got
 * a per-second event count instead, and reported time running backwards. The
 * regression test in tests/test_json_field.cpp fails if that comes back.
 *
 * Returns -1 when the key is absent or carries no number. */
inline long long NumberAfterKey(const std::string& json, const std::string& key) {
  const std::string shapes[2] = {std::string("\"") + key + "\":",
                                 std::string("\\\"") + key + "\\\":"};
  for (const std::string& shape : shapes) {
    const size_t at = json.find(shape);
    if (at == std::string::npos) continue;
    size_t i = at + shape.size();
    while (i < json.size() && (json[i] < '0' || json[i] > '9') && json[i] != '-') ++i;
    const bool negative = i < json.size() && json[i] == '-';
    if (negative) ++i;
    long long value = 0;
    bool any = false;
    while (i < json.size() && json[i] >= '0' && json[i] <= '9') {
      value = value * 10 + (json[i] - '0');
      ++i;
      any = true;
    }
    if (!any) return -1;
    return negative ? -value : value;
  }
  return -1;
}

}  // namespace gx

#endif
