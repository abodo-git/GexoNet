/* Checks the C ABI from the outside, the way the Flutter side calls it. On a
 * non-Windows host the core reports "Windows only" instead of pretending to
 * sample, and every string it hands out is the caller's to free. */
#include "gexonet_core.h"

#include "test_util.h"

#include <cstdlib>
#include <cstring>
#include <string>

/* Point the runtime at a throwaway database before main() runs, so these tests
 * never touch a real profile. */
namespace {
struct DbPathEnv {
  DbPathEnv() {
#ifdef _WIN32
    _putenv_s("GEXONET_DB_PATH", "gexonet-abi-test.db");
#else
    setenv("GEXONET_DB_PATH", "/tmp/gexonet-abi-test.db", 1);
#endif
  }
};
const DbPathEnv kDbPathEnv;
}  // namespace

namespace {

std::string Take(char* s) {
  if (!s) return std::string();
  std::string out(s);
  gexonet_free_string(s);
  return out;
}

}  // namespace

TEST(abi_reports_its_version) { CHECK_EQ(gexonet_abi_version(), GEXONET_ABI_VERSION); }

TEST(abi_start_either_samples_or_says_why) {
  char* error = nullptr;
  const int32_t rc = gexonet_start("{}", nullptr, nullptr, &error);
  if (rc == 0) {
    /* Elevated Windows: the core really started, which is the good outcome. */
    gexonet_stop();
    CHECK(true);
    return;
  }
  /* Anywhere it cannot sample, the reason must be readable, never silent. */
  const std::string message = Take(error);
  CHECK(!message.empty());
  CHECK(message.find("error") != std::string::npos);
}

TEST(abi_live_snapshot_is_json_with_the_fields_the_ui_reads) {
  const std::string json = Take(gexonet_query("snapshot.live", nullptr));
  CHECK(json.find("\"down_bps\"") != std::string::npos);
  CHECK(json.find("\"up_bps\"") != std::string::npos);
  CHECK(json.find("\"top_app_id\"") != std::string::npos);
  CHECK(json.find("\"lost_events\"") != std::string::npos);
  /* Whether Windows ended the ETW session under us: without it the rates decay
   * to zero and the window reports an idle machine instead of a stopped meter. */
  CHECK(json.find("\"etw_ended\":false") != std::string::npos);
}

TEST(abi_unimplemented_calls_say_so) {
  /* Firewall execution lands in M7; until then the call states that plainly. */
  const std::string json = Take(gexonet_request("history.purge", "{}"));
  CHECK(json.find("not_implemented") != std::string::npos);
  CHECK(json.find("history.purge") != std::string::npos);
}

TEST(abi_limits_round_trip_through_the_store) {
  const std::string created = Take(gexonet_request(
      "limits.upsert",
      "{\"scope\":0,\"period\":0,\"bytes\":1000000,\"warn_percent\":80,\"on_reach\":1}"));
  CHECK(created.find("\"id\"") != std::string::npos);
  const std::string listed = Take(gexonet_query("limits.list", "{}"));
  CHECK(listed.find("\"limits\"") != std::string::npos);
  CHECK(listed.find("\"bytes\":1000000") != std::string::npos);
}

TEST(abi_a_limit_without_a_budget_is_refused) {
  const std::string json =
      Take(gexonet_request("limits.upsert", "{\"scope\":0,\"bytes\":0}"));
  CHECK(json.find("error") != std::string::npos);
}

/* A field that is present but wrong is refused, and the reply names the field
 * and both bounds. Clamping would leave the caller believing it set a value it
 * did not, and a budget that quietly became something nobody chose is the
 * difference between a warning at 80 percent and one that never fires. */
TEST(abi_a_limit_field_out_of_range_is_refused_by_name) {
  const struct {
    const char* params;
    const char* field;
    const char* bounds;
  } cases[] = {
      {"{\"scope\":0,\"bytes\":1000,\"warn_percent\":250}", "warn_percent", "between 1 and 100"},
      {"{\"scope\":0,\"bytes\":1000,\"warn_percent\":0}", "warn_percent", "between 1 and 100"},
      {"{\"scope\":0,\"bytes\":1000,\"anchor_day\":40}", "anchor_day", "between 1 and 31"},
      {"{\"scope\":0,\"bytes\":1000,\"period\":7}", "period", "0 or 1"},
      {"{\"scope\":0,\"bytes\":1000,\"on_reach\":9}", "on_reach", "0, 1 or 2"},
      {"{\"scope\":3,\"bytes\":1000}", "scope", "0 or 1"},
  };
  const std::string before = Take(gexonet_query("limits.list", "{}"));
  for (const auto& c : cases) {
    const std::string reply = Take(gexonet_request("limits.upsert", c.params));
    CHECK(reply.find("\"error\"") != std::string::npos);
    CHECK(reply.find(c.field) != std::string::npos);
    CHECK(reply.find(c.bounds) != std::string::npos);
  }
  /* And a refused value changed nothing: the list is the same as before the
   * six attempts, not merely missing one substring. */
  const std::string after = Take(gexonet_query("limits.list", "{}"));
  CHECK_EQ(before, after);
}

/* A per-program budget with no program would be stored and would never fire,
 * which is the worst shape here: the person set a limit and believes they are
 * protected. Refused by name, and the same request with a program is stored. */
TEST(abi_a_per_program_limit_needs_a_program) {
  const std::string refused =
      Take(gexonet_request("limits.upsert", "{\"scope\":1,\"bytes\":1000}"));
  CHECK(refused.find("\"error\"") != std::string::npos);
  CHECK(refused.find("app_id") != std::string::npos);
  const std::string stored = Take(gexonet_request(
      "limits.upsert", "{\"scope\":1,\"app_id\":7,\"bytes\":2000}"));
  CHECK(stored.find("\"id\"") != std::string::npos);
}

TEST(abi_settings_round_trip) {
  const std::string saved = Take(
      gexonet_request("settings.update", "{\"key\":\"language\",\"value\":\"ar\"}"));
  CHECK(saved.find("\"saved\":true") != std::string::npos);
  const std::string read = Take(gexonet_query("settings.get", "{\"key\":\"language\"}"));
  CHECK(read.find("\"value\":\"ar\"") != std::string::npos);
}

TEST(abi_a_rule_windows_refused_is_not_recorded) {
  /* This program is not one Windows has seen and, on Linux, there is no Windows
   * Firewall at all: the rule cannot be applied, so it must not be recorded. A
   * row here would be a switch in the blocked position that blocks nothing. */
  const std::string set =
      Take(gexonet_request("rules.set", "{\"app_id\":7,\"direction\":0,\"action\":1}"));
  CHECK(set.find("\"applied\":false") != std::string::npos);
  CHECK(set.find("\"error\":\"\"") == std::string::npos);
  const std::string listed = Take(gexonet_query("rules.list", "{}"));
  CHECK(listed.find("\"app_id\":7") == std::string::npos);
  const std::string cleared = Take(gexonet_request("rules.clear", "{}"));
  CHECK(cleared.find("\"cleared\":true") != std::string::npos);
  const std::string after = Take(gexonet_query("rules.list", "{}"));
  CHECK(after.find("\"rules\":[]") != std::string::npos);
}

TEST(abi_stop_is_safe_when_never_started) {
  gexonet_stop();
  gexonet_stop();
  CHECK(true);
}

TEST(abi_db_stats_opens_and_migrates) {
  const std::string json = Take(gexonet_query("db.stats", nullptr));
  /* The version moves as the schema does; what the ABI promises is that the
   * stats answer carries it, not a particular number. */
  CHECK(json.find("\"schema_version\":") != std::string::npos);
  CHECK(json.find("\"minute_rows\"") != std::string::npos);
}

TEST(abi_history_queries_answer_on_an_empty_database) {
  const std::string top = Take(gexonet_query("history.top_apps", "{\"from\":0,\"to\":60}"));
  CHECK(top.find("\"apps\":[]") != std::string::npos);
  const std::string series =
      Take(gexonet_query("history.series", "{\"app_id\":1,\"from\":0,\"to\":60}"));
  CHECK(series.find("\"points\":[]") != std::string::npos);
}
