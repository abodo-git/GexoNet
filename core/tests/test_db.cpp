#include "common/aggregator.h"
#include "store/db.h"
#include "test_util.h"

#include <sqlite3.h>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

using gx::AppRecord;
using gx::Database;
using gx::Direction;
using gx::MinuteRow;

namespace {

std::string TempDbPath(const char* name) {
  auto dir = std::filesystem::temp_directory_path() / "gexonet-tests";
  std::filesystem::create_directories(dir);
  auto path = dir / (std::string(name) + ".db");
  std::filesystem::remove(path);
  std::filesystem::remove(path.string() + "-wal");
  std::filesystem::remove(path.string() + "-shm");
  return path.string();
}

bool OpenFresh(Database* db, const char* name, std::string* error) {
  if (!db->open(TempDbPath(name), error)) return false;
  return db->migrate(error);
}

AppRecord App(const char* path, const char* name) {
  AppRecord a;
  a.exe_path = path;
  a.display_name = name;
  a.company = "Test";
  a.first_seen = 1765450000;
  return a;
}

MinuteRow Row(int64_t ts, uint32_t app, Direction dir, uint64_t bytes) {
  MinuteRow r;
  r.ts_minute = ts;
  r.app_id = app;
  r.dir = dir;
  r.bytes = bytes;
  r.packets = 1;
  return r;
}

double MsSince(std::chrono::steady_clock::time_point start) {
  return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
      .count();
}

}  // namespace

TEST(db_migrates_a_fresh_file) {
  Database db;
  std::string error;
  CHECK(OpenFresh(&db, "fresh", &error));
  if (!error.empty()) std::printf("    error: %s\n", error.c_str());
  CHECK_EQ(db.schemaVersion(), Database::kSchemaVersion);
  CHECK(db.integrityCheck(&error));
}

TEST(db_migrate_is_idempotent) {
  Database db;
  std::string error;
  CHECK(OpenFresh(&db, "idem", &error));
  CHECK(db.migrate(&error));
  CHECK(db.migrate(&error));
  CHECK_EQ(db.schemaVersion(), Database::kSchemaVersion);
}

TEST(db_apps_upsert_by_path) {
  Database db;
  std::string error;
  CHECK(OpenFresh(&db, "apps", &error));
  AppRecord a = App("C:\\Program Files\\App\\app.exe", "App");
  CHECK(db.upsertApp(&a, &error));
  const int64_t first_id = a.id;
  CHECK(first_id > 0);

  AppRecord again = App("C:\\Program Files\\App\\app.exe", "App renamed");
  CHECK(db.upsertApp(&again, &error));
  CHECK_EQ(again.id, first_id); /* same program, no duplicate row */
  /* One real program plus the marker row id 0 that the unattributed bytes
   * resolve against, and no duplicates of either. */
  CHECK_EQ(db.rowCount("apps"), static_cast<int64_t>(2));
}

TEST(db_minute_rows_accumulate_on_conflict) {
  Database db;
  std::string error;
  CHECK(OpenFresh(&db, "rows", &error));
  const int64_t t = 1765450000 - (1765450000 % 60);
  CHECK(db.writeMinuteRows({Row(t, 1, Direction::Down, 1000), Row(t, 1, Direction::Up, 500)},
                           &error));
  CHECK(db.writeMinuteRows({Row(t, 1, Direction::Down, 250)}, &error));
  CHECK_EQ(db.totalBytes(t, t + 60), static_cast<uint64_t>(1750));

  std::vector<gx::AppTotal> top;
  CHECK(db.topApps(t, t + 60, 10, &top, &error));
  CHECK_EQ(top.size(), static_cast<size_t>(1));
  if (!top.empty()) CHECK_EQ(top[0].bytes, static_cast<uint64_t>(1750));
}

TEST(db_rollups_match_the_minute_rows_and_rebuild_cleanly) {
  Database db;
  std::string error;
  CHECK(OpenFresh(&db, "rollup", &error));
  const int64_t hour = 1765440000 - (1765440000 % 3600);
  std::vector<MinuteRow> rows;
  for (int i = 0; i < 60; ++i) {
    rows.push_back(Row(hour + i * 60, 1, Direction::Down, 100));
    rows.push_back(Row(hour + i * 60, 1, Direction::Up, 50));
  }
  CHECK(db.writeMinuteRows(rows, &error));
  CHECK(db.rebuildRollups(hour, hour + 3600, 0, &error));
  CHECK(db.rebuildRollups(hour, hour + 3600, 0, &error)); /* twice: no doubling */

  CHECK_EQ(db.rowCount("samples_hour"), static_cast<int64_t>(2));
  CHECK_EQ(db.rowCount("samples_day"), static_cast<int64_t>(2));

  std::vector<MinuteRow> series;
  CHECK(db.appSeries(1, hour, hour + 3600, 86400, &series, &error));
  uint64_t total = 0;
  for (const auto& r : series) total += r.bytes;
  CHECK_EQ(total, static_cast<uint64_t>(9000));
}

/* The rectangle's half hour is the machine's traffic, not one row of it. Asking
 * the series for no program used to ask for app_id 0, which is the unattributed
 * row, and the chart drew an empty half hour on a busy machine. */
TEST(db_series_without_a_program_is_every_program) {
  Database db;
  std::string error;
  CHECK(OpenFresh(&db, "series_all", &error));
  const int64_t t = 1765450000 - (1765450000 % 60);
  CHECK(db.writeMinuteRows({Row(t, 1, Direction::Down, 1000),
                            Row(t, 2, Direction::Down, 2000),
                            Row(t, 0, Direction::Down, 4000),
                            Row(t, 2, Direction::Up, 500)},
                           &error));

  std::vector<MinuteRow> series;
  CHECK(db.appSeries(-1, t, t + 60, 60, &series, &error));
  uint64_t down = 0;
  uint64_t up = 0;
  for (const auto& row : series) {
    if (row.dir == Direction::Down) {
      down += row.bytes;
    } else {
      up += row.bytes;
    }
  }
  CHECK_EQ(down, static_cast<uint64_t>(7000));
  CHECK_EQ(up, static_cast<uint64_t>(500));

  /* A program that is named is still only that program, and 0 is the
   * unattributed row rather than a synonym for everything. */
  std::vector<MinuteRow> one;
  CHECK(db.appSeries(2, t, t + 60, 60, &one, &error));
  uint64_t two = 0;
  for (const auto& row : one) two += row.bytes;
  CHECK_EQ(two, static_cast<uint64_t>(2500));

  std::vector<MinuteRow> unattributed;
  CHECK(db.appSeries(0, t, t + 60, 60, &unattributed, &error));
  uint64_t zero = 0;
  for (const auto& row : unattributed) zero += row.bytes;
  CHECK_EQ(zero, static_cast<uint64_t>(4000));
}

TEST(db_settings_round_trip) {
  Database db;
  std::string error;
  CHECK(OpenFresh(&db, "settings", &error));
  CHECK(db.setSetting("language", "ar", &error));
  CHECK(db.setSetting("language", "en", &error));
  std::string value;
  CHECK(db.getSetting("language", &value, &error));
  CHECK_EQ(value, std::string("en"));
  CHECK(!db.getSetting("missing", &value, &error));
}

TEST(db_data_survives_close_and_reopen) {
  const std::string path = TempDbPath("persist");
  const int64_t t = 1765450000 - (1765450000 % 60);
  {
    Database db;
    std::string error;
    CHECK(db.open(path, &error));
    CHECK(db.migrate(&error));
    CHECK(db.writeMinuteRows({Row(t, 1, Direction::Down, 4242)}, &error));
  }
  {
    Database db;
    std::string error;
    CHECK(db.open(path, &error));
    CHECK(db.migrate(&error));
    CHECK_EQ(db.totalBytes(t, t + 60), static_cast<uint64_t>(4242));
    CHECK(db.integrityCheck(&error));
  }
}

TEST(db_queries_stay_fast_over_thirty_days) {
  Database db;
  std::string error;
  CHECK(OpenFresh(&db, "volume", &error));

  const int64_t day = 86400;
  const int64_t start = 1765440000 - (1765440000 % day);
  const int kDays = 30;
  const int kApps = 6;

  auto insert_start = std::chrono::steady_clock::now();
  std::vector<MinuteRow> batch;
  batch.reserve(4096);
  for (int d = 0; d < kDays; ++d) {
    for (int minute = 0; minute < 1440; ++minute) {
      for (int app = 1; app <= kApps; ++app) {
        batch.push_back(Row(start + d * day + minute * 60, app, Direction::Down, 1000 + app));
        batch.push_back(Row(start + d * day + minute * 60, app, Direction::Up, 200 + app));
        if (batch.size() >= 4000) {
          CHECK(db.writeMinuteRows(batch, &error));
          batch.clear();
        }
      }
    }
  }
  if (!batch.empty()) CHECK(db.writeMinuteRows(batch, &error));
  const double insert_ms = MsSince(insert_start);
  const int64_t rows = db.rowCount("samples_minute");
  std::printf("    inserted %lld rows in %.0f ms\n", static_cast<long long>(rows), insert_ms);

  auto t0 = std::chrono::steady_clock::now();
  std::vector<gx::AppTotal> top;
  CHECK(db.topApps(start, start + kDays * day, 10, &top, &error));
  const double top_ms = MsSince(t0);

  t0 = std::chrono::steady_clock::now();
  std::vector<MinuteRow> series;
  CHECK(db.appSeries(3, start, start + kDays * day, 3600, &series, &error));
  const double series_ms = MsSince(t0);

  t0 = std::chrono::steady_clock::now();
  CHECK(db.rebuildRollups(start, start + kDays * day, 0, &error));
  const double rollup_ms = MsSince(t0);

  std::printf("    topApps %.1f ms, hourly series %.1f ms (%zu buckets), rollup %.1f ms\n",
              top_ms, series_ms, series.size(), rollup_ms);

  CHECK_EQ(top.size(), static_cast<size_t>(kApps));
  CHECK(top_ms < 300.0);
  CHECK(series_ms < 300.0);
  CHECK(rollup_ms < 5000.0);
}

/* A real SQLite failure, not a stubbed one: a second connection on the same
 * disposable file holds the write lock, so the first connection's write really
 * fails, the way a locked or full disk does. The file lives in the temp
 * directory; no user history is involved. */
TEST(db_write_fails_while_another_connection_holds_the_write_lock) {
  Database db;
  std::string error;
  const std::string path = TempDbPath("locked");
  CHECK(db.open(path, &error));
  CHECK(db.migrate(&error));

  const int64_t minute = 1765450000 - (1765450000 % 60);
  CHECK(db.writeMinuteRows(std::vector<MinuteRow>{Row(minute, 1, Direction::Down, 100)},
                           &error));

  sqlite3* other = nullptr;
  CHECK_EQ(sqlite3_open(path.c_str(), &other), SQLITE_OK);
  CHECK_EQ(sqlite3_exec(other, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr), SQLITE_OK);

  const bool wrote =
      db.writeMinuteRows(std::vector<MinuteRow>{Row(minute, 1, Direction::Down, 900)}, &error);
  CHECK_EQ(wrote, false);
  CHECK(!error.empty());

  CHECK_EQ(sqlite3_exec(other, "ROLLBACK", nullptr, nullptr, nullptr), SQLITE_OK);
  sqlite3_close(other);

  /* The retry, the way the flush does it: the same rows again. */
  CHECK(db.writeMinuteRows(std::vector<MinuteRow>{Row(minute, 1, Direction::Down, 900)},
                           &error));
  /* Exactly once. The failed attempt left nothing behind, so the retry adds its
   * 900 to the first 100 and not twice. */
  CHECK_EQ(db.totalBytes(minute, minute + 60), static_cast<uint64_t>(1000));
}

/* The whole loop the meter runs: drain, fail, put back, retry. */
TEST(db_pending_rows_from_a_failed_flush_are_stored_exactly_once) {
  Database db;
  std::string error;
  const std::string path = TempDbPath("pending");
  CHECK(db.open(path, &error));
  CHECK(db.migrate(&error));

  const int64_t minute = 1765450000 - (1765450000 % 60);
  gx::Aggregator agg(60);
  agg.add(minute + 10, 3, Direction::Down, 700);
  agg.add(minute + 20, 3, Direction::Up, 300);
  const std::vector<MinuteRow> rows = agg.drainClosed(minute + 60);
  CHECK_EQ(rows.size(), static_cast<size_t>(2));

  sqlite3* other = nullptr;
  CHECK_EQ(sqlite3_open(path.c_str(), &other), SQLITE_OK);
  CHECK_EQ(sqlite3_exec(other, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr), SQLITE_OK);
  CHECK_EQ(db.writeMinuteRows(rows, &error), false);
  /* The rows are back in memory and counted as waiting. */
  agg.restore(rows, minute + 60);
  CHECK_EQ(agg.unsavedBytes(), static_cast<uint64_t>(1000));

  CHECK_EQ(sqlite3_exec(other, "ROLLBACK", nullptr, nullptr, nullptr), SQLITE_OK);
  sqlite3_close(other);

  /* The next flush retries them. */
  const std::vector<MinuteRow> retry = agg.drainClosed(minute + 120);
  CHECK_EQ(retry.size(), static_cast<size_t>(2));
  CHECK(db.writeMinuteRows(retry, &error));
  agg.clearUnsaved();
  CHECK_EQ(agg.unsavedBytes(), static_cast<uint64_t>(0));

  /* Stored once: 700 down and 300 up, not twice either of them. */
  CHECK_EQ(db.totalBytes(minute, minute + 60), static_cast<uint64_t>(1000));
}

/* The list and the total come from the same rows. If they can ever disagree,
 * a user reads a day total that no program explains, which is exactly what a
 * wrong diagnosis of mine claimed had already happened. It had not; this keeps
 * it that way. */
TEST(db_program_list_adds_up_to_the_record_for_the_same_window) {
  Database db;
  std::string error;
  CHECK(OpenFresh(&db, "tally", &error));
  const int64_t minute = 1765450000 - (1765450000 % 60);

  CHECK(db.writeMinuteRows(std::vector<MinuteRow>{Row(minute, 1, Direction::Down, 700),
                                                  Row(minute, 0, Direction::Down, 5000),
                                                  Row(minute, 0, Direction::Up, 1000)},
                           &error));
  std::vector<gx::AppTotal> tops;
  CHECK(db.topApps(minute, minute + 60, 10, &tops, &error));
  uint64_t listed = 0;
  bool saw_unattributed = false;
  for (const gx::AppTotal& t : tops) {
    listed += t.bytes;
    if (t.app_id == 0) saw_unattributed = true;
  }
  CHECK(saw_unattributed);
  CHECK_EQ(listed, db.totalBytes(minute, minute + 60));

  /* And the id resolves to a row, so a screen that looks it up is not blank. */
  CHECK(db.appNames(&tops, &error));
  bool resolved = false;
  for (const gx::AppTotal& t : tops) {
    if (t.app_id == 0) resolved = !t.name.empty();
  }
  CHECK(resolved);
}

/* A session-0 row is a service, and the list has to say so: the app prints one
 * label for all of Windows' services together, and it can only do that from a
 * flag that survived the database rather than from an English name that a
 * different Windows build translates. */
TEST(db_the_program_list_says_which_rows_are_services) {
  Database db;
  std::string error;
  CHECK(OpenFresh(&db, "serviceflag", &error));
  const int64_t minute = 1765450000 - (1765450000 % 60);

  gx::AppRecord service;
  service.exe_path = "C:\\Windows\\System32\\svchost.exe";
  service.display_name = "Host Process for Windows Services";
  service.first_seen = minute;
  service.is_system = true;
  CHECK(db.upsertApp(&service, &error));

  gx::AppRecord program;
  program.exe_path = "C:\\Program Files\\Browser\\browser.exe";
  program.display_name = "Browser";
  program.first_seen = minute;
  program.is_system = false;
  CHECK(db.upsertApp(&program, &error));

  CHECK(db.writeMinuteRows(std::vector<MinuteRow>{
                               Row(minute, static_cast<uint32_t>(service.id), Direction::Down, 900),
                               Row(minute, static_cast<uint32_t>(program.id), Direction::Down, 100)},
                           &error));
  std::vector<gx::AppTotal> tops;
  CHECK(db.topApps(minute, minute + 60, 10, &tops, &error));
  CHECK(db.appNames(&tops, &error));
  bool saw_service = false, saw_program = false;
  for (const gx::AppTotal& t : tops) {
    if (t.name == "Host Process for Windows Services") {
      saw_service = t.is_system;
    }
    if (t.name == "Browser") {
      saw_program = !t.is_system;
    }
  }
  CHECK(saw_service);
  CHECK(saw_program);
}

/* The version 3 migration removes the duplicated machine-total rows, and it
 * only does so when every one of them reconciles with the program rows for the
 * same minute. */
TEST(db_migration_removes_duplicated_rows_only_when_they_reconcile) {
  Database db;
  std::string error;
  const std::string path = TempDbPath("dedupe");
  CHECK(db.open(path, &error));
  CHECK(db.migrate(&error));
  const int64_t minute = 1765450000 - (1765450000 % 60);

  /* A file as the old build wrote it: program rows plus a machine total that
   * equals their sum. */
  CHECK(db.writeMinuteRows(std::vector<MinuteRow>{Row(minute, 1, Direction::Down, 700),
                                                  Row(minute, 1, Direction::Up, 300)},
                           &error));
  CHECK(db.writeMinuteRows(std::vector<MinuteRow>{Row(minute, 0, Direction::Down, 1000)},
                           &error));
  CHECK_EQ(db.totalBytes(minute, minute + 60), static_cast<uint64_t>(2000));
  /* Pretend the file came from the older schema. */
  CHECK(db.exec("DELETE FROM schema_info", &error));
  CHECK(db.exec("INSERT INTO schema_info(version) VALUES(2)", &error));

  CHECK(db.migrate(&error));
  CHECK_EQ(db.schemaVersion(), Database::kSchemaVersion);
  /* Stored once now: the machine total is gone and the program rows remain. */
  CHECK_EQ(db.totalBytes(minute, minute + 60), static_cast<uint64_t>(1000));
}
