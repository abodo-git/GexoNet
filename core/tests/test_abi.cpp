/* Checks the C ABI from the outside, the way the Flutter side calls it. On a
 * non-Windows host the core reports "Windows only" instead of pretending to
 * sample, and every string it hands out is the caller's to free. */
#include "gexonet_core.h"

#include "test_util.h"

#include <cstring>
#include <string>

namespace {

std::string Take(char* s) {
  if (!s) return std::string();
  std::string out(s);
  gexonet_free_string(s);
  return out;
}

}  // namespace

TEST(abi_reports_its_version) { CHECK_EQ(gexonet_abi_version(), GEXONET_ABI_VERSION); }

TEST(abi_start_fails_cleanly_off_windows) {
  char* error = nullptr;
  const int32_t rc = gexonet_start("{}", nullptr, nullptr, &error);
  CHECK(rc != 0);
  const std::string message = Take(error);
  CHECK(message.find("error") != std::string::npos);
  CHECK(message.find("Windows only") != std::string::npos);
}

TEST(abi_live_snapshot_is_json_with_the_fields_the_ui_reads) {
  const std::string json = Take(gexonet_query("snapshot.live", nullptr));
  CHECK(json.find("\"down_bps\"") != std::string::npos);
  CHECK(json.find("\"up_bps\"") != std::string::npos);
  CHECK(json.find("\"top_app_id\"") != std::string::npos);
  CHECK(json.find("\"lost_events\"") != std::string::npos);
}

TEST(abi_unimplemented_calls_say_so) {
  const std::string json = Take(gexonet_request("rules.set", "{}"));
  CHECK(json.find("not_implemented") != std::string::npos);
  CHECK(json.find("rules.set") != std::string::npos);
}

TEST(abi_stop_is_safe_when_never_started) {
  gexonet_stop();
  gexonet_stop();
  CHECK(true);
}
