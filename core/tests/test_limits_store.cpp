#include "store/db.h"
#include "test_util.h"

#include <filesystem>
#include <string>
#include <vector>

using gx::AppRecord;
using gx::AppTotal;
using gx::Database;
using gx::LimitEventRow;
using gx::LimitRecord;
using gx::RuleRecord;

namespace {

std::string TempDb(const char* name) {
  auto dir = std::filesystem::temp_directory_path() / "gexonet-tests";
  std::filesystem::create_directories(dir);
  auto path = dir / (std::string(name) + ".db");
  std::filesystem::remove(path);
  std::filesystem::remove(path.string() + "-wal");
  std::filesystem::remove(path.string() + "-shm");
  return path.string();
}

}  // namespace

TEST(store_limit_round_trip) {
  Database db;
  std::string error;
  CHECK(db.open(TempDb("limits"), &error));
  CHECK(db.migrate(&error));

  LimitRecord limit;
  limit.scope = 0;
  limit.period = 0;
  limit.bytes = 5000000000LL;
  limit.warn_percent = 80;
  limit.on_reach = 2;
  limit.anchor_day = 15;
  CHECK(db.upsertLimit(&limit, &error));
  CHECK(limit.id > 0);

  std::vector<LimitRecord> limits;
  CHECK(db.listLimits(&limits, &error));
  CHECK_EQ(limits.size(), static_cast<size_t>(1));
  if (!limits.empty()) {
    CHECK_EQ(limits[0].bytes, static_cast<int64_t>(5000000000LL));
    CHECK_EQ(limits[0].on_reach, 2);
    CHECK_EQ(limits[0].anchor_day, 15);
    CHECK(limits[0].enabled);
  }

  limit.bytes = 1000; /* an edit, not a second row */
  CHECK(db.upsertLimit(&limit, &error));
  CHECK_EQ(db.rowCount("limits"), static_cast<int64_t>(1));

  CHECK(db.deleteLimit(limit.id, &error));
  CHECK_EQ(db.rowCount("limits"), static_cast<int64_t>(0));
}

TEST(store_rule_is_unique_per_app_and_direction) {
  Database db;
  std::string error;
  CHECK(db.open(TempDb("rules"), &error));
  CHECK(db.migrate(&error));

  RuleRecord rule;
  rule.app_id = 42;
  rule.direction = 0;
  rule.action = 1;
  rule.source = "manual";
  rule.created_at = 1000;
  CHECK(db.upsertRule(&rule, &error));

  RuleRecord same = rule;
  same.action = 0; /* allowed again: updates in place */
  CHECK(db.upsertRule(&same, &error));
  CHECK_EQ(db.rowCount("rules"), static_cast<int64_t>(1));

  std::vector<RuleRecord> rules;
  CHECK(db.listRules(&rules, &error));
  CHECK_EQ(rules.size(), static_cast<size_t>(1));
  if (!rules.empty()) CHECK_EQ(rules[0].action, 0);

  CHECK(db.clearRules(&error));
  CHECK_EQ(db.rowCount("rules"), static_cast<int64_t>(0));
}

TEST(store_names_apps_for_the_dashboard) {
  Database db;
  std::string error;
  CHECK(db.open(TempDb("names"), &error));
  CHECK(db.migrate(&error));

  AppRecord app;
  app.exe_path = "C:\\Program Files\\Chrome\\chrome.exe";
  app.display_name = "Google Chrome";
  app.company = "Google";
  app.first_seen = 1;
  CHECK(db.upsertApp(&app, &error));

  std::vector<AppTotal> totals;
  AppTotal known;
  known.app_id = static_cast<uint32_t>(app.id);
  known.bytes = 100;
  totals.push_back(known);
  AppTotal unknown;
  unknown.app_id = 999;
  unknown.bytes = 50;
  totals.push_back(unknown);

  CHECK(db.appNames(&totals, &error));
  CHECK_EQ(totals[0].name, std::string("Google Chrome"));
  CHECK_EQ(totals[1].name, std::string("Unknown"));
}

TEST(store_migrates_a_version_one_file_to_two) {
  const std::string path = TempDb("upgrade");
  {
    /* A version 1 database: schema_info says 1 and the newer tables are absent. */
    Database db;
    std::string error;
    CHECK(db.open(path, &error));
    CHECK(db.exec("CREATE TABLE IF NOT EXISTS schema_info(version INTEGER NOT NULL)", &error));
    CHECK(db.exec("DELETE FROM schema_info", &error));
    CHECK(db.exec("INSERT INTO schema_info(version) VALUES(1)", &error));
    CHECK_EQ(db.schemaVersion(), 1);
  }
  {
    Database db;
    std::string error;
    CHECK(db.open(path, &error));
    CHECK(db.migrate(&error));
    CHECK_EQ(db.schemaVersion(), Database::kSchemaVersion);
    LimitRecord limit;
    CHECK(db.upsertLimit(&limit, &error)); /* the new table exists */
  }
}

TEST(store_limit_events_are_kept_newest_first) {
  Database db;
  std::string error;
  CHECK(db.open(TempDb("limit-events"), &error));
  CHECK(db.migrate(&error));

  LimitRecord limit;
  limit.bytes = 1000;
  CHECK(db.upsertLimit(&limit, &error));

  CHECK(db.insertLimitEvent(limit.id, 100, 800, "warn", 1000, &error));
  CHECK(db.insertLimitEvent(limit.id, 100, 1000, "reached", 1100, &error));

  std::vector<LimitEventRow> events;
  CHECK(db.recentLimitEvents(10, &events, &error));
  CHECK_EQ(events.size(), static_cast<size_t>(2));
  /* Newest first: the window shows the last thing that happened, not the first. */
  CHECK_EQ(events[0].kind, std::string("reached"));
  CHECK_EQ(events[0].bytes_used, static_cast<uint64_t>(1000));
  CHECK_EQ(events[0].limit_id, limit.id);
  CHECK_EQ(events[1].kind, std::string("warn"));
}
