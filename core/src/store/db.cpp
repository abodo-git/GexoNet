#include "store/db.h"

#include <sqlite3.h>

#include <ctime>

#include <cstdio>

namespace gx {

namespace {

const char* kSchema[] = {
    "CREATE TABLE IF NOT EXISTS schema_info(version INTEGER NOT NULL)",
    "CREATE TABLE IF NOT EXISTS apps("
    "  id INTEGER PRIMARY KEY,"
    "  exe_path TEXT NOT NULL UNIQUE,"
    "  display_name TEXT,"
    "  company TEXT,"
    "  package_id TEXT,"
    "  parent_app_id INTEGER,"
    "  first_seen INTEGER NOT NULL,"
    "  is_system INTEGER NOT NULL DEFAULT 0)",
    "CREATE TABLE IF NOT EXISTS samples_minute("
    "  ts_minute INTEGER NOT NULL,"
    "  app_id INTEGER NOT NULL,"
    "  direction INTEGER NOT NULL,"
    "  bytes INTEGER NOT NULL,"
    "  packets INTEGER NOT NULL,"
    "  PRIMARY KEY(ts_minute, app_id, direction)) WITHOUT ROWID",
    "CREATE TABLE IF NOT EXISTS samples_hour("
    "  ts_hour INTEGER NOT NULL,"
    "  app_id INTEGER NOT NULL,"
    "  direction INTEGER NOT NULL,"
    "  bytes INTEGER NOT NULL,"
    "  PRIMARY KEY(ts_hour, app_id, direction)) WITHOUT ROWID",
    "CREATE TABLE IF NOT EXISTS samples_day("
    "  ts_day INTEGER NOT NULL,"
    "  app_id INTEGER NOT NULL,"
    "  direction INTEGER NOT NULL,"
    "  bytes INTEGER NOT NULL,"
    "  PRIMARY KEY(ts_day, app_id, direction)) WITHOUT ROWID",
    "CREATE TABLE IF NOT EXISTS totals_minute("
    "  ts_minute INTEGER NOT NULL,"
    "  iface_id TEXT NOT NULL,"
    "  direction INTEGER NOT NULL,"
    "  bytes INTEGER NOT NULL,"
    "  PRIMARY KEY(ts_minute, iface_id, direction)) WITHOUT ROWID",
    "CREATE TABLE IF NOT EXISTS settings(key TEXT PRIMARY KEY, value TEXT NOT NULL)",
    /* Schema 2: limits, their fired events, and the firewall intents. */
    "CREATE TABLE IF NOT EXISTS limits("
    "  id INTEGER PRIMARY KEY,"
    "  scope INTEGER NOT NULL,"
    "  app_id INTEGER NOT NULL DEFAULT 0,"
    "  period INTEGER NOT NULL,"
    "  bytes INTEGER NOT NULL,"
    "  warn_percent INTEGER NOT NULL DEFAULT 80,"
    "  on_reach INTEGER NOT NULL DEFAULT 1,"
    "  anchor_day INTEGER NOT NULL DEFAULT 1,"
    "  enabled INTEGER NOT NULL DEFAULT 1)",
    "CREATE TABLE IF NOT EXISTS limit_events("
    "  id INTEGER PRIMARY KEY,"
    "  limit_id INTEGER NOT NULL,"
    "  period_start INTEGER NOT NULL,"
    "  bytes_used INTEGER NOT NULL,"
    "  kind TEXT NOT NULL,"
    "  fired_at INTEGER NOT NULL,"
    "  app_id INTEGER NOT NULL DEFAULT 0,"
    "  app_name TEXT NOT NULL DEFAULT '')",
    "CREATE TABLE IF NOT EXISTS rules("
    "  id INTEGER PRIMARY KEY,"
    "  app_id INTEGER NOT NULL,"
    "  direction INTEGER NOT NULL,"
    "  action INTEGER NOT NULL,"
    "  source TEXT NOT NULL,"
    "  created_at INTEGER NOT NULL,"
    "  UNIQUE(app_id, direction))",
};

bool BindInt64(sqlite3_stmt* st, int index, int64_t value) {
  return sqlite3_bind_int64(st, index, value) == SQLITE_OK;
}

bool BindText(sqlite3_stmt* st, int index, const std::string& value) {
  return sqlite3_bind_text(st, index, value.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK;
}

std::string SqlError(sqlite3* db, const char* what) {
  return std::string(what) + ": " + (db ? sqlite3_errmsg(db) : "no database");
}

}  // namespace

Database::Database() = default;

Database::~Database() { close(); }

bool Database::open(const std::string& path, std::string* error) {
  close();
  const int rc = sqlite3_open_v2(path.c_str(), &db_,
                                 SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE |
                                     SQLITE_OPEN_FULLMUTEX,
                                 nullptr);
  if (rc != SQLITE_OK) {
    if (error) *error = SqlError(db_, "opening the database");
    close();
    return false;
  }
  sqlite3_busy_timeout(db_, 5000);
  if (!exec("PRAGMA journal_mode=WAL", error)) return false;
  if (!exec("PRAGMA synchronous=NORMAL", error)) return false;
  if (!exec("PRAGMA foreign_keys=ON", error)) return false;
  return true;
}

void Database::close() {
  if (db_) {
    sqlite3_close(db_);
    db_ = nullptr;
  }
}

bool Database::exec(const char* sql, std::string* error) {
  if (!db_) {
    if (error) *error = "database is not open";
    return false;
  }
  char* message = nullptr;
  const int rc = sqlite3_exec(db_, sql, nullptr, nullptr, &message);
  if (rc != SQLITE_OK) {
    if (error) {
      *error = std::string("sql failed: ") + (message ? message : sqlite3_errmsg(db_));
    }
    sqlite3_free(message);
    return false;
  }
  return true;
}

bool Database::tableExists(const char* name) const {
  if (!db_) return false;
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_, "SELECT 1 FROM sqlite_master WHERE type='table' AND name=?1", -1,
                         &st, nullptr) != SQLITE_OK) {
    return false;
  }
  BindText(st, 1, name);
  const bool found = sqlite3_step(st) == SQLITE_ROW;
  sqlite3_finalize(st);
  return found;
}

bool Database::hasColumn(const char* table, const char* column) const {
  if (!db_) return false;
  std::string sql = std::string("PRAGMA table_info(") + table + ")";
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &st, nullptr) != SQLITE_OK) return false;
  bool found = false;
  while (sqlite3_step(st) == SQLITE_ROW) {
    const unsigned char* name = sqlite3_column_text(st, 1);
    if (name && std::string(reinterpret_cast<const char*>(name)) == column) {
      found = true;
      break;
    }
  }
  sqlite3_finalize(st);
  return found;
}

bool Database::checkpoint(std::string* error) {
  if (!db_) {
    if (error) *error = "database is not open";
    return false;
  }
  return exec("PRAGMA wal_checkpoint(TRUNCATE)", error);
}

bool Database::migrate(std::string* error) {
  if (!db_) {
    if (error) *error = "database is not open";
    return false;
  }
  for (const char* statement : kSchema) {
    if (!exec(statement, error)) return false;
  }
  if (!tableExists("schema_info")) return false;

  /* Id 0 is where bytes land when an event's pid had no program name (the
   * process started and exited between two lookups). It is not a program, but
   * screens resolve an id to a row, so without one the unattributed bytes have
   * nothing to show against. The path is a marker, not a name: the window
   * prints a localized label for this id and never the marker. */
  if (!exec("INSERT OR IGNORE INTO apps(id, exe_path, display_name, company, first_seen,"
            " is_system) VALUES(0, '(unattributed)', '', '', 0, 0)",
            error)) {
    return false;
  }

  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_, "SELECT version FROM schema_info", -1, &st, nullptr) != SQLITE_OK) {
    if (error) *error = SqlError(db_, "reading the schema version");
    return false;
  }
  const int current = sqlite3_step(st) == SQLITE_ROW ? sqlite3_column_int(st, 0) : 0;
  sqlite3_finalize(st);

  if (current == kSchemaVersion) return true;
  if (current > kSchemaVersion) {
    if (error) *error = "database was written by a newer version of GexoNet";
    return false;
  }

  /* Version 0 is a new file. Future versions add steps here, in order. */
  if (!exec("BEGIN IMMEDIATE", error)) return false;

  /* Version 3: earlier builds stored every transfer twice, once against its
   * program and once against the machine total under app id 0. Those rows are
   * removed only where every one of them reconciles exactly with the program
   * rows for the same minute; one minute that does not match stops the whole
   * migration and leaves the data untouched, because guessing which side is
   * right is not a repair. */
  bool removed_duplicates = false;
  if (current < 3) {
    sqlite3_stmt* check = nullptr;
    const char* check_sql =
        "SELECT COUNT(*) FROM (SELECT m.ts_minute FROM samples_minute m"
        " WHERE m.app_id = 0 AND m.bytes <> (SELECT COALESCE(SUM(x.bytes),0)"
        " FROM samples_minute x WHERE x.ts_minute = m.ts_minute AND x.app_id <> 0))";
    long long mismatched = -1;
    if (sqlite3_prepare_v2(db_, check_sql, -1, &check, nullptr) == SQLITE_OK) {
      if (sqlite3_step(check) == SQLITE_ROW) mismatched = sqlite3_column_int64(check, 0);
    }
    sqlite3_finalize(check);
    if (mismatched == 0) {
      if (!exec("DELETE FROM samples_minute WHERE app_id = 0", error) ||
          !exec("DELETE FROM samples_hour", error) || !exec("DELETE FROM samples_day", error)) {
        exec("ROLLBACK", nullptr);
        return false;
      }
      removed_duplicates = true;
    } else if (mismatched > 0) {
      /* Reported, never repaired by force. */
      exec("ROLLBACK", nullptr);
      if (error) {
        *error = "the stored minutes do not reconcile with the duplicated rows";
      }
      return false;
    }
  }
  /* Version 4: a limit event records which program it was about. The columns
   * are added with defaults, so every existing row survives untouched and reads
   * as "no program" - which is true of every event written before per-program
   * limits existed. Nothing is rewritten and no row is re-inserted. */
  if (current < 4) {
    /* A fresh file is created by kSchema above with both columns already in
     * place, so each one is added only when it is missing. Without this the
     * migration fails on its own new database with "duplicate column name". */
    if (!hasColumn("limit_events", "app_id") &&
        !exec("ALTER TABLE limit_events ADD COLUMN app_id INTEGER NOT NULL DEFAULT 0", error)) {
      exec("ROLLBACK", nullptr);
      return false;
    }
    if (!hasColumn("limit_events", "app_name") &&
        !exec("ALTER TABLE limit_events ADD COLUMN app_name TEXT NOT NULL DEFAULT ''", error)) {
      exec("ROLLBACK", nullptr);
      return false;
    }
  }
  if (!exec("DELETE FROM schema_info", error)) {
    exec("ROLLBACK", nullptr);
    return false;
  }
  char sql[128];
  std::snprintf(sql, sizeof(sql), "INSERT INTO schema_info(version) VALUES(%d)", kSchemaVersion);
  if (!exec(sql, error) || !exec("COMMIT", error)) {
    exec("ROLLBACK", nullptr);
    return false;
  }
  if (removed_duplicates) {
    /* The hour and day rollups were rebuilt from the doubled minutes, so they
     * are derived again from the corrected ones. */
    sqlite3_stmt* first = nullptr;
    long long oldest = 0;
    if (sqlite3_prepare_v2(db_, "SELECT COALESCE(MIN(ts_minute),0) FROM samples_minute", -1,
                           &first, nullptr) == SQLITE_OK) {
      if (sqlite3_step(first) == SQLITE_ROW) oldest = sqlite3_column_int64(first, 0);
    }
    sqlite3_finalize(first);
    if (oldest > 0) rebuildRollups(oldest, static_cast<int64_t>(std::time(nullptr)), 0, nullptr);
  }
  return true;
}

int Database::schemaVersion() const {
  if (!db_ || !tableExists("schema_info")) return 0;
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_, "SELECT version FROM schema_info", -1, &st, nullptr) != SQLITE_OK) {
    return 0;
  }
  const int version = sqlite3_step(st) == SQLITE_ROW ? sqlite3_column_int(st, 0) : 0;
  sqlite3_finalize(st);
  return version;
}

bool Database::upsertApp(AppRecord* app, std::string* error) {
  if (!db_ || !app) {
    if (error) *error = "database is not open";
    return false;
  }
  const char* sql =
      "INSERT INTO apps(exe_path, display_name, company, package_id, first_seen, is_system)"
      " VALUES(?1, ?2, ?3, ?4, ?5, ?6)"
      " ON CONFLICT(exe_path) DO UPDATE SET"
      "  display_name = excluded.display_name,"
      "  company = excluded.company,"
      "  package_id = excluded.package_id"
      " RETURNING id";
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_, sql, -1, &st, nullptr) != SQLITE_OK) {
    if (error) *error = SqlError(db_, "preparing the app upsert");
    return false;
  }
  BindText(st, 1, app->exe_path);
  BindText(st, 2, app->display_name);
  BindText(st, 3, app->company);
  BindText(st, 4, app->package_id);
  BindInt64(st, 5, app->first_seen);
  sqlite3_bind_int(st, 6, app->is_system ? 1 : 0);

  const int rc = sqlite3_step(st);
  if (rc != SQLITE_ROW) {
    if (error) *error = SqlError(db_, "upserting the app");
    sqlite3_finalize(st);
    return false;
  }
  app->id = sqlite3_column_int64(st, 0);
  sqlite3_finalize(st);
  return true;
}

bool Database::writeMinuteRows(const std::vector<MinuteRow>& rows, std::string* error) {
  if (!db_) {
    if (error) *error = "database is not open";
    return false;
  }
  if (rows.empty()) return true;

  const char* sql =
      "INSERT INTO samples_minute(ts_minute, app_id, direction, bytes, packets)"
      " VALUES(?1, ?2, ?3, ?4, ?5)"
      " ON CONFLICT(ts_minute, app_id, direction) DO UPDATE SET"
      "  bytes = bytes + excluded.bytes,"
      "  packets = packets + excluded.packets";
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_, sql, -1, &st, nullptr) != SQLITE_OK) {
    if (error) *error = SqlError(db_, "preparing the minute insert");
    return false;
  }
  if (!exec("BEGIN IMMEDIATE", error)) {
    sqlite3_finalize(st);
    return false;
  }
  for (const auto& row : rows) {
    sqlite3_reset(st);
    sqlite3_clear_bindings(st);
    BindInt64(st, 1, row.ts_minute);
    BindInt64(st, 2, static_cast<int64_t>(row.app_id));
    sqlite3_bind_int(st, 3, static_cast<int>(row.dir));
    BindInt64(st, 4, static_cast<int64_t>(row.bytes));
    BindInt64(st, 5, static_cast<int64_t>(row.packets));
    if (sqlite3_step(st) != SQLITE_DONE) {
      if (error) *error = SqlError(db_, "writing a minute row");
      sqlite3_finalize(st);
      exec("ROLLBACK", nullptr);
      return false;
    }
  }
  sqlite3_finalize(st);
  return exec("COMMIT", error);
}

bool Database::rebuildRollups(int64_t from_ts, int64_t to_ts, int64_t day_offset_seconds,
                              std::string* error) {
  if (!db_) {
    if (error) *error = "database is not open";
    return false;
  }
  const char* hour_sql =
      "INSERT INTO samples_hour(ts_hour, app_id, direction, bytes)"
      " SELECT (ts_minute/3600)*3600, app_id, direction, SUM(bytes)"
      " FROM samples_minute WHERE ts_minute >= ?1 AND ts_minute < ?2"
      " GROUP BY 1, 2, 3"
      " ON CONFLICT(ts_hour, app_id, direction) DO UPDATE SET bytes = excluded.bytes";
  const char* day_sql =
      "INSERT INTO samples_day(ts_day, app_id, direction, bytes)"
      " SELECT ((ts_minute - ?3)/86400)*86400 + ?3, app_id, direction, SUM(bytes)"
      " FROM samples_minute WHERE ts_minute >= ?1 AND ts_minute < ?2"
      " GROUP BY 1, 2, 3"
      " ON CONFLICT(ts_day, app_id, direction) DO UPDATE SET bytes = excluded.bytes";

  const auto run = [&](const char* sql) -> bool {
    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &st, nullptr) != SQLITE_OK) {
      if (error) *error = SqlError(db_, "preparing a rollup");
      return false;
    }
    BindInt64(st, 1, from_ts);
    BindInt64(st, 2, to_ts);
    if (std::string(sql) == day_sql) BindInt64(st, 3, day_offset_seconds);
    const int rc = sqlite3_step(st);
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE) {
      if (error) *error = SqlError(db_, "running a rollup");
      return false;
    }
    return true;
  };

  if (!exec("BEGIN IMMEDIATE", error)) return false;
  if (!run(hour_sql) || !run(day_sql)) {
    exec("ROLLBACK", nullptr);
    return false;
  }
  return exec("COMMIT", error);
}

bool Database::topApps(int64_t from_ts, int64_t to_ts, int limit, std::vector<AppTotal>* out,
                       std::string* error) const {
  if (!out) return false;
  out->clear();
  if (!db_) {
    if (error) *error = "database is not open";
    return false;
  }
  const char* sql =
      "SELECT app_id, SUM(bytes) AS total FROM samples_minute"
      " WHERE ts_minute >= ?1 AND ts_minute < ?2"
      " GROUP BY app_id ORDER BY total DESC LIMIT ?3";
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_, sql, -1, &st, nullptr) != SQLITE_OK) {
    if (error) *error = SqlError(db_, "preparing the top apps query");
    return false;
  }
  BindInt64(st, 1, from_ts);
  BindInt64(st, 2, to_ts);
  sqlite3_bind_int(st, 3, limit);
  while (sqlite3_step(st) == SQLITE_ROW) {
    AppTotal t;
    t.app_id = static_cast<uint32_t>(sqlite3_column_int64(st, 0));
    t.bytes = static_cast<uint64_t>(sqlite3_column_int64(st, 1));
    out->push_back(t);
  }
  sqlite3_finalize(st);
  return true;
}

bool Database::appSeries(int64_t app_id, int64_t from_ts, int64_t to_ts,
                         int64_t granularity_seconds, std::vector<MinuteRow>* out,
                         std::string* error) const {
  if (!out) return false;
  out->clear();
  if (!db_) {
    if (error) *error = "database is not open";
    return false;
  }
  if (granularity_seconds <= 0) granularity_seconds = 60;

  /* Every program when no program was named: the rectangle's half hour is the
   * machine's traffic, and asking for app_id 0 asked for the unattributed row
   * alone - which drew an empty chart on a busy machine. */
  const bool every_program = app_id < 0;
  const char* sql = every_program
      ? "SELECT (ts_minute/?2)*?2 AS bucket, direction, SUM(bytes), SUM(packets)"
        " FROM samples_minute WHERE ts_minute >= ?1 AND ts_minute < ?3"
        " GROUP BY bucket, direction ORDER BY bucket"
      : "SELECT (ts_minute/?3)*?3 AS bucket, direction, SUM(bytes), SUM(packets)"
        " FROM samples_minute WHERE app_id = ?1 AND ts_minute >= ?2 AND ts_minute < ?4"
        " GROUP BY bucket, direction ORDER BY bucket";
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_, sql, -1, &st, nullptr) != SQLITE_OK) {
    if (error) *error = SqlError(db_, "preparing the series query");
    return false;
  }
  if (every_program) {
    BindInt64(st, 1, from_ts);
    BindInt64(st, 2, granularity_seconds);
    BindInt64(st, 3, to_ts);
  } else {
    sqlite3_bind_int64(st, 1, app_id);
    BindInt64(st, 2, from_ts);
    BindInt64(st, 3, granularity_seconds);
    BindInt64(st, 4, to_ts);
  }
  while (sqlite3_step(st) == SQLITE_ROW) {
    MinuteRow row;
    row.ts_minute = sqlite3_column_int64(st, 0);
    row.app_id = app_id;
    row.dir = sqlite3_column_int(st, 1) == 0 ? Direction::Down : Direction::Up;
    row.bytes = static_cast<uint64_t>(sqlite3_column_int64(st, 2));
    row.packets = static_cast<uint64_t>(sqlite3_column_int64(st, 3));
    out->push_back(row);
  }
  sqlite3_finalize(st);
  return true;
}

uint64_t Database::totalBytes(int64_t from_ts, int64_t to_ts) const {
  if (!db_) return 0;
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_,
                         "SELECT COALESCE(SUM(bytes),0) FROM samples_minute"
                         " WHERE ts_minute >= ?1 AND ts_minute < ?2",
                         -1, &st, nullptr) != SQLITE_OK) {
    return 0;
  }
  BindInt64(st, 1, from_ts);
  BindInt64(st, 2, to_ts);
  uint64_t total = 0;
  if (sqlite3_step(st) == SQLITE_ROW) {
    total = static_cast<uint64_t>(sqlite3_column_int64(st, 0));
  }
  sqlite3_finalize(st);
  return total;
}

bool Database::appNames(std::vector<AppTotal>* totals, std::string* error) const {
  if (!db_ || !totals) {
    if (error) *error = "database is not open";
    return false;
  }
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_,
                         "SELECT display_name, exe_path, is_system FROM apps WHERE id = ?1",
                         -1, &st, nullptr) != SQLITE_OK) {
    if (error) *error = SqlError(db_, "preparing the app name lookup");
    return false;
  }
  for (auto& total : *totals) {
    sqlite3_reset(st);
    sqlite3_clear_bindings(st);
    BindInt64(st, 1, static_cast<int64_t>(total.app_id));
    if (sqlite3_step(st) == SQLITE_ROW) {
      const unsigned char* name = sqlite3_column_text(st, 0);
      const unsigned char* path = sqlite3_column_text(st, 1);
      total.name = name && *name ? reinterpret_cast<const char*>(name)
                                 : (path ? reinterpret_cast<const char*>(path) : "");
      total.is_system = sqlite3_column_int(st, 2) != 0;
    } else {
      total.name = total.app_id == 0 ? "All programs" : "Unknown";
    }
  }
  sqlite3_finalize(st);
  return true;
}

std::string Database::appPath(int64_t app_id) const {
  if (!db_) return std::string();
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_, "SELECT exe_path FROM apps WHERE id = ?1", -1, &st, nullptr) !=
      SQLITE_OK) {
    return std::string();
  }
  BindInt64(st, 1, app_id);
  std::string path;
  if (sqlite3_step(st) == SQLITE_ROW) {
    const unsigned char* text = sqlite3_column_text(st, 0);
    if (text) path = reinterpret_cast<const char*>(text);
  }
  sqlite3_finalize(st);
  return path;
}

bool Database::upsertLimit(LimitRecord* limit, std::string* error) {
  if (!db_ || !limit) {
    if (error) *error = "database is not open";
    return false;
  }
  /* id 0 means "new": NULLIF lets the row take a fresh id, while a real id
   * conflicts and updates in place, so an edit never adds a second row. */
  const char* sql =
      "INSERT INTO limits(id, scope, app_id, period, bytes, warn_percent, on_reach, anchor_day,"
      " enabled) VALUES(NULLIF(?1, 0), ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9)"
      " ON CONFLICT(id) DO UPDATE SET"
      "  scope = excluded.scope, app_id = excluded.app_id, period = excluded.period,"
      "  bytes = excluded.bytes, warn_percent = excluded.warn_percent,"
      "  on_reach = excluded.on_reach, anchor_day = excluded.anchor_day,"
      "  enabled = excluded.enabled"
      " RETURNING id";
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_, sql, -1, &st, nullptr) != SQLITE_OK) {
    if (error) *error = SqlError(db_, "preparing the limit write");
    return false;
  }
  BindInt64(st, 1, limit->id);
  sqlite3_bind_int(st, 2, limit->scope);
  BindInt64(st, 3, limit->app_id);
  sqlite3_bind_int(st, 4, limit->period);
  BindInt64(st, 5, limit->bytes);
  sqlite3_bind_int(st, 6, limit->warn_percent);
  sqlite3_bind_int(st, 7, limit->on_reach);
  sqlite3_bind_int(st, 8, limit->anchor_day);
  sqlite3_bind_int(st, 9, limit->enabled ? 1 : 0);
  const int rc = sqlite3_step(st);
  if (rc != SQLITE_ROW) {
    if (error) *error = SqlError(db_, "writing the limit");
    sqlite3_finalize(st);
    return false;
  }
  limit->id = sqlite3_column_int64(st, 0);
  sqlite3_finalize(st);
  return true;
}

bool Database::deleteLimit(int64_t id, std::string* error) {
  if (!db_) {
    if (error) *error = "database is not open";
    return false;
  }
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_, "DELETE FROM limits WHERE id = ?1", -1, &st, nullptr) != SQLITE_OK) {
    if (error) *error = SqlError(db_, "preparing the limit delete");
    return false;
  }
  BindInt64(st, 1, id);
  const int rc = sqlite3_step(st);
  sqlite3_finalize(st);
  if (rc != SQLITE_DONE) {
    if (error) *error = SqlError(db_, "deleting the limit");
    return false;
  }
  return true;
}

bool Database::insertLimitEvent(int64_t limit_id, int64_t period_start, uint64_t bytes_used,
                                const std::string& kind, int64_t fired_at, int64_t app_id,
                                const std::string& app_name, std::string* error) {
  if (!db_) {
    if (error) *error = "database is not open";
    return false;
  }
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_,
                         "INSERT INTO limit_events(limit_id, period_start, bytes_used, kind,"
                         " fired_at, app_id, app_name) VALUES(?,?,?,?,?,?,?)",
                         -1, &st, nullptr) != SQLITE_OK) {
    if (error) *error = SqlError(db_, "preparing the limit event");
    return false;
  }
  BindInt64(st, 1, limit_id);
  BindInt64(st, 2, period_start);
  BindInt64(st, 3, static_cast<int64_t>(bytes_used));
  BindText(st, 4, kind);
  BindInt64(st, 5, fired_at);
  BindInt64(st, 6, app_id);
  BindText(st, 7, app_name);
  const bool ok = sqlite3_step(st) == SQLITE_DONE;
  if (!ok && error) *error = SqlError(db_, "writing the limit event");
  sqlite3_finalize(st);
  return ok;
}

bool Database::recentLimitEvents(int limit, std::vector<LimitEventRow>* out,
                                 std::string* error) const {
  if (!out) return false;
  out->clear();
  if (!db_) {
    if (error) *error = "database is not open";
    return false;
  }
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_,
                         "SELECT id, limit_id, period_start, bytes_used, kind, fired_at,"
                         " app_id, app_name FROM limit_events ORDER BY id DESC LIMIT ?",
                         -1, &st, nullptr) != SQLITE_OK) {
    if (error) *error = SqlError(db_, "preparing the limit events");
    return false;
  }
  BindInt64(st, 1, limit <= 0 ? 20 : limit);
  while (sqlite3_step(st) == SQLITE_ROW) {
    LimitEventRow r;
    r.id = sqlite3_column_int64(st, 0);
    r.limit_id = sqlite3_column_int64(st, 1);
    r.period_start = sqlite3_column_int64(st, 2);
    r.bytes_used = static_cast<uint64_t>(sqlite3_column_int64(st, 3));
    const unsigned char* kind = sqlite3_column_text(st, 4);
    r.kind = kind ? reinterpret_cast<const char*>(kind) : "";
    r.fired_at = sqlite3_column_int64(st, 5);
    r.app_id = sqlite3_column_int64(st, 6);
    const unsigned char* name = sqlite3_column_text(st, 7);
    r.app_name = name ? reinterpret_cast<const char*>(name) : "";
    out->push_back(r);
  }
  sqlite3_finalize(st);
  return true;
}

bool Database::listLimits(std::vector<LimitRecord>* out, std::string* error) const {
  if (!out) return false;
  out->clear();
  if (!db_) {
    if (error) *error = "database is not open";
    return false;
  }
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_,
                         "SELECT l.id, l.scope, l.app_id, l.period, l.bytes,"
                         " l.warn_percent, l.on_reach, l.anchor_day, l.enabled,"
                         " COALESCE(a.display_name, '') FROM limits l"
                         " LEFT JOIN apps a ON a.id = l.app_id ORDER BY l.id",
                         -1, &st, nullptr) != SQLITE_OK) {
    if (error) *error = SqlError(db_, "preparing the limit list");
    return false;
  }
  while (sqlite3_step(st) == SQLITE_ROW) {
    LimitRecord r;
    r.id = sqlite3_column_int64(st, 0);
    r.scope = sqlite3_column_int(st, 1);
    r.app_id = sqlite3_column_int64(st, 2);
    r.period = sqlite3_column_int(st, 3);
    r.bytes = sqlite3_column_int64(st, 4);
    r.warn_percent = sqlite3_column_int(st, 5);
    r.on_reach = sqlite3_column_int(st, 6);
    r.anchor_day = sqlite3_column_int(st, 7);
    r.enabled = sqlite3_column_int(st, 8) != 0;
    const unsigned char* app_name = sqlite3_column_text(st, 9);
    r.app_name = app_name ? reinterpret_cast<const char*>(app_name) : "";
    out->push_back(r);
  }
  sqlite3_finalize(st);
  return true;
}

bool Database::upsertRule(RuleRecord* rule, std::string* error) {
  if (!db_ || !rule) {
    if (error) *error = "database is not open";
    return false;
  }
  const char* sql =
      "INSERT INTO rules(app_id, direction, action, source, created_at)"
      " VALUES(?1, ?2, ?3, ?4, ?5)"
      " ON CONFLICT(app_id, direction) DO UPDATE SET"
      "  action = excluded.action, source = excluded.source"
      " RETURNING id";
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_, sql, -1, &st, nullptr) != SQLITE_OK) {
    if (error) *error = SqlError(db_, "preparing the rule write");
    return false;
  }
  BindInt64(st, 1, rule->app_id);
  sqlite3_bind_int(st, 2, rule->direction);
  sqlite3_bind_int(st, 3, rule->action);
  BindText(st, 4, rule->source);
  BindInt64(st, 5, rule->created_at);
  const int rc = sqlite3_step(st);
  if (rc != SQLITE_ROW) {
    if (error) *error = SqlError(db_, "writing the rule");
    sqlite3_finalize(st);
    return false;
  }
  rule->id = sqlite3_column_int64(st, 0);
  sqlite3_finalize(st);
  return true;
}

bool Database::clearRules(std::string* error) {
  return exec("DELETE FROM rules", error);
}

bool Database::listRules(std::vector<RuleRecord>* out, std::string* error) const {
  if (!out) return false;
  out->clear();
  if (!db_) {
    if (error) *error = "database is not open";
    return false;
  }
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_,
                         "SELECT id, app_id, direction, action, source, created_at FROM rules"
                         " ORDER BY id",
                         -1, &st, nullptr) != SQLITE_OK) {
    if (error) *error = SqlError(db_, "preparing the rule list");
    return false;
  }
  while (sqlite3_step(st) == SQLITE_ROW) {
    RuleRecord r;
    r.id = sqlite3_column_int64(st, 0);
    r.app_id = sqlite3_column_int64(st, 1);
    r.direction = sqlite3_column_int(st, 2);
    r.action = sqlite3_column_int(st, 3);
    const unsigned char* text = sqlite3_column_text(st, 4);
    r.source = text ? reinterpret_cast<const char*>(text) : "";
    r.created_at = sqlite3_column_int64(st, 5);
    out->push_back(r);
  }
  sqlite3_finalize(st);
  return true;
}

bool Database::setSetting(const std::string& key, const std::string& value, std::string* error) {
  if (!db_) {
    if (error) *error = "database is not open";
    return false;
  }
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_,
                         "INSERT INTO settings(key, value) VALUES(?1, ?2)"
                         " ON CONFLICT(key) DO UPDATE SET value = excluded.value",
                         -1, &st, nullptr) != SQLITE_OK) {
    if (error) *error = SqlError(db_, "preparing the setting write");
    return false;
  }
  BindText(st, 1, key);
  BindText(st, 2, value);
  const int rc = sqlite3_step(st);
  sqlite3_finalize(st);
  if (rc != SQLITE_DONE) {
    if (error) *error = SqlError(db_, "writing the setting");
    return false;
  }
  return true;
}

bool Database::getSetting(const std::string& key, std::string* value, std::string* error) const {
  if (!db_ || !value) {
    if (error) *error = "database is not open";
    return false;
  }
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_, "SELECT value FROM settings WHERE key = ?1", -1, &st, nullptr) !=
      SQLITE_OK) {
    if (error) *error = SqlError(db_, "preparing the setting read");
    return false;
  }
  BindText(st, 1, key);
  const bool found = sqlite3_step(st) == SQLITE_ROW;
  if (found) {
    const unsigned char* text = sqlite3_column_text(st, 0);
    *value = text ? reinterpret_cast<const char*>(text) : "";
  }
  sqlite3_finalize(st);
  return found;
}

bool Database::integrityCheck(std::string* error) const {
  if (!db_) {
    if (error) *error = "database is not open";
    return false;
  }
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_, "PRAGMA integrity_check", -1, &st, nullptr) != SQLITE_OK) {
    if (error) *error = SqlError(db_, "preparing the integrity check");
    return false;
  }
  bool ok = false;
  if (sqlite3_step(st) == SQLITE_ROW) {
    const unsigned char* text = sqlite3_column_text(st, 0);
    ok = text && std::string(reinterpret_cast<const char*>(text)) == "ok";
    if (!ok && error) *error = text ? reinterpret_cast<const char*>(text) : "integrity check failed";
  }
  sqlite3_finalize(st);
  return ok;
}

int64_t Database::rowCount(const char* table) const {
  if (!db_ || !table) return -1;
  const std::string sql = std::string("SELECT COUNT(*) FROM ") + table;
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &st, nullptr) != SQLITE_OK) return -1;
  int64_t count = -1;
  if (sqlite3_step(st) == SQLITE_ROW) count = sqlite3_column_int64(st, 0);
  sqlite3_finalize(st);
  return count;
}

}  // namespace gx
