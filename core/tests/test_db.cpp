#include "store/db.h"
#include "test_util.h"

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
  CHECK_EQ(db.rowCount("apps"), static_cast<int64_t>(1));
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
