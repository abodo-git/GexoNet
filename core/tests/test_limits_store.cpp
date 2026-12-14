#include <sqlite3.h>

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
using gx::MinuteRow;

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

/* A program limit carries the name of the program it is about.
 *
 * The name is a property of the limit, not of the day's traffic: reading it from
 * a list of programs that have transferred something today would leave a quiet
 * program's limit with no name, and the row would say "a particular program" -
 * a bug that reads like a policy. */
TEST(store_a_program_limit_carries_its_programs_name) {
  Database db;
  std::string error;
  CHECK(db.open(TempDb("limit-app-name"), &error));
  CHECK(db.migrate(&error));

  AppRecord app;
  app.exe_path = "C:\\Program Files\\Chrome\\chrome.exe";
  app.display_name = "Google Chrome";
  app.first_seen = 1;
  CHECK(db.upsertApp(&app, &error));

  LimitRecord limit;
  limit.scope = 1;
  limit.app_id = app.id;
  limit.period = 1;
  limit.bytes = 5000000000LL;
  limit.on_reach = 2;
  CHECK(db.upsertLimit(&limit, &error));

  std::vector<LimitRecord> limits;
  CHECK(db.listLimits(&limits, &error));
  CHECK_EQ(limits.size(), static_cast<size_t>(1));
  if (!limits.empty()) {
    CHECK_EQ(limits[0].app_name, std::string("Google Chrome"));
  }

  /* A limit on the whole line is about no program and carries no name. */
  LimitRecord total;
  total.scope = 0;
  total.period = 0;
  total.bytes = 1000;
  CHECK(db.upsertLimit(&total, &error));
  CHECK(db.listLimits(&limits, &error));
  bool saw_total = false;
  for (const LimitRecord& row : limits) {
    if (row.scope == 0) {
      saw_total = true;
      CHECK_EQ(row.app_name, std::string(""));
    }
  }
  CHECK(saw_total);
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

  /* A limit on one program, and a name written with the event: the record says
   * which program it was about at the time, not which program owns that id now. */
  CHECK(db.insertLimitEvent(limit.id, 100, 800, "warn", 1000, 7, "chrome.exe", &error));
  CHECK(db.insertLimitEvent(limit.id, 100, 1000, "reached", 1100, 0, "", &error));

  std::vector<LimitEventRow> events;
  CHECK(db.recentLimitEvents(10, &events, &error));
  CHECK_EQ(events.size(), static_cast<size_t>(2));
  /* Newest first: the window shows the last thing that happened, not the first. */
  CHECK_EQ(events[0].kind, std::string("reached"));
  CHECK_EQ(events[0].bytes_used, static_cast<uint64_t>(1000));
  CHECK_EQ(events[0].limit_id, limit.id);
  CHECK_EQ(events[1].kind, std::string("warn"));
  CHECK_EQ(events[0].app_id, static_cast<int64_t>(0));
  CHECK_EQ(events[0].app_name, std::string(""));
  CHECK_EQ(events[1].app_id, static_cast<int64_t>(7));
  CHECK_EQ(events[1].app_name, std::string("chrome.exe"));
}

/* The migration, against a database created by the OLD code.
 *
 * A migration test on a fresh file proves the schema, not the migration: it
 * never walks the path a person's existing database walks. This one builds a
 * version-3 file with rows already in it, opens it with the current code, and
 * checks that every row is still there, that the new columns exist with their
 * defaults, and that the events still read. */
TEST(store_migrates_a_version_three_file_and_keeps_its_limit_events) {
  const std::string path = TempDb("migrate-v3-limit-events");
  {
    /* The old shape, written by hand: this is what a file from the previous
     * build looks like on disk. */
    sqlite3* old_db = nullptr;
    CHECK_EQ(sqlite3_open(path.c_str(), &old_db), SQLITE_OK);
    const char* old_schema =
        "CREATE TABLE schema_info(version INTEGER NOT NULL);"
        "INSERT INTO schema_info(version) VALUES(3);"
        "CREATE TABLE limit_events(id INTEGER PRIMARY KEY, limit_id INTEGER NOT NULL,"
        " period_start INTEGER NOT NULL, bytes_used INTEGER NOT NULL, kind TEXT NOT NULL,"
        " fired_at INTEGER NOT NULL);"
        "INSERT INTO limit_events(limit_id, period_start, bytes_used, kind, fired_at)"
        " VALUES(1, 100, 800, 'warn', 1000);"
        "INSERT INTO limit_events(limit_id, period_start, bytes_used, kind, fired_at)"
        " VALUES(1, 100, 1000, 'reached', 1100);";
    char* message = nullptr;
    CHECK_EQ(sqlite3_exec(old_db, old_schema, nullptr, nullptr, &message), SQLITE_OK);
    sqlite3_close(old_db);
  }

  Database db;
  std::string error;
  CHECK(db.open(path, &error));
  CHECK(db.migrate(&error));

  std::vector<LimitEventRow> events;
  CHECK(db.recentLimitEvents(10, &events, &error));
  CHECK_EQ(events.size(), static_cast<size_t>(2));
  CHECK_EQ(events[0].kind, std::string("reached"));
  CHECK_EQ(events[0].bytes_used, static_cast<uint64_t>(1000));
  CHECK_EQ(events[1].kind, std::string("warn"));
  /* Every event written before per-program limits existed is about no program,
   * and the defaults say exactly that rather than a name nobody wrote. */
  CHECK_EQ(events[0].app_id, static_cast<int64_t>(0));
  CHECK_EQ(events[0].app_name, std::string(""));
  CHECK_EQ(events[1].app_id, static_cast<int64_t>(0));
  CHECK_EQ(events[1].app_name, std::string(""));
}

/* A minute belongs to exactly one local day, and the boundary minute belongs to
 * the new one. The window the app asks for is [local midnight, next local
 * midnight) in UTC seconds, so this is the store-level proof that a rollover
 * while the meter is running files the last minute of one day and the first of
 * the next in the right places, and that no minute is counted twice. */
namespace {

int64_t DaysFromCivilTest(int64_t y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + static_cast<int64_t>(doe) - 719468;
}

}  // namespace

TEST(store_a_minute_lands_in_the_local_day_it_belongs_to) {
  Database db;
  std::string error;
  CHECK(db.open(TempDb("rollover"), &error));
  CHECK(db.migrate(&error));

  AppRecord app;
  app.exe_path = "C:/Windows/System32/curl.exe";
  app.display_name = "curl";
  CHECK(db.upsertApp(&app, &error));
  const uint32_t app_id = static_cast<uint32_t>(app.id);

  /* 2026-12-11 00:00 local in a zone two hours ahead, as UTC seconds. */
  const int64_t local_midnight_utc =
      DaysFromCivilTest(2026, 12, 11) * 86400 - 2 * 3600;
  const int64_t last_minute_of_yesterday = local_midnight_utc - 60;
  const int64_t first_minute_of_today = local_midnight_utc;
  const int64_t last_minute_of_today = local_midnight_utc + 86340;

  std::vector<MinuteRow> rows;
  const auto add = [&](int64_t ts, uint64_t bytes) {
    MinuteRow r;
    r.ts_minute = ts;
    r.app_id = app_id;
    r.dir = gx::Direction::Down;
    r.bytes = bytes;
    r.packets = 1;
    rows.push_back(r);
  };
  add(last_minute_of_yesterday, 100);
  add(first_minute_of_today, 200);
  add(last_minute_of_today, 300);
  CHECK(db.writeMinuteRows(rows, &error));

  const uint64_t today =
      db.totalBytes(local_midnight_utc, local_midnight_utc + 86400);
  const uint64_t yesterday =
      db.totalBytes(local_midnight_utc - 86400, local_midnight_utc);
  CHECK_EQ(today, static_cast<uint64_t>(500));
  CHECK_EQ(yesterday, static_cast<uint64_t>(100));

  /* The per-program rows split the same way, so a program list for today is
   * not carrying yesterday's last minute. */
  std::vector<AppTotal> top;
  CHECK(db.topApps(local_midnight_utc, local_midnight_utc + 86400, 10, &top, &error));
  CHECK_EQ(top.size(), static_cast<size_t>(1));
  if (!top.empty()) CHECK_EQ(top[0].bytes, static_cast<uint64_t>(500));
  db.close();
}
