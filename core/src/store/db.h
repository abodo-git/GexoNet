#ifndef GX_STORE_DB_H
#define GX_STORE_DB_H

#include <cstdint>
#include <string>
#include <vector>

#include "common/aggregator.h"

struct sqlite3;

namespace gx {

struct AppRecord {
  int64_t id = 0; /* filled in by upsertApp */
  std::string exe_path;
  std::string display_name;
  std::string company;
  std::string package_id;
  int64_t first_seen = 0;
  bool is_system = false;
};

struct AppTotal {
  uint32_t app_id = 0;
  uint64_t bytes = 0;
  std::string name; /* filled by appNames */
  bool is_system = false; /* filled by appNames: a session-0 process */
};

/* A stored firewall intent. The Windows side turns it into a rule; the table is
 * the record of what we asked for, so a revert works even after a crash. */
struct RuleRecord {
  int64_t id = 0;
  int64_t app_id = 0;
  int direction = 0; /* 0 = out, 1 = in */
  int action = 0;    /* 0 = allow, 1 = block */
  std::string source;
  int64_t created_at = 0;
};

struct LimitRecord {
  int64_t id = 0;
  int scope = 0;   /* 0 = total, 1 = app */
  int64_t app_id = 0;
  int period = 0;  /* 0 = day, 1 = month */
  int64_t bytes = 0;
  int warn_percent = 80;
  int on_reach = 1; /* 0 none, 1 alert, 2 block */
  int anchor_day = 1;
  bool enabled = true;
  /* The program a scope-1 limit is about, read with the row. It is a property of
   * the limit, not of the day's traffic, so it travels with the limit rather
   * than being looked up from a list that changes as programs come and go.
   * Empty for a limit on the whole line. */
  std::string app_name;
};

struct LimitEventRow {
  int64_t id = 0;
  int64_t limit_id = 0;
  int64_t period_start = 0;
  uint64_t bytes_used = 0;
  std::string kind; /* "warn", "reached", "blocked", "block_failed" */
  int64_t fired_at = 0;
  /* Which program the event was about, written when it happened. The id links
   * and groups; the name is the record, because an event is a fact about the
   * past and the past does not get renamed - a name resolved at read time would
   * rename itself if the file at that path were later replaced. Both are 0 and
   * empty for a limit on the whole line. */
  int64_t app_id = 0;
  std::string app_name;
};

/* Local history. SQLite in WAL mode, one file under the app's data directory.
 *
 * Nothing here deletes data on its own: no retention limit by default, as
 * decided. Minute rows are the source of truth; hour and day rows are rollups
 * rebuilt from them, so a crash in the middle of a rollup cannot corrupt
 * history. Every write of a minute's rows is one transaction. */
class Database {
 public:
  static constexpr int kSchemaVersion = 4;

  Database();
  ~Database();
  Database(const Database&) = delete;
  Database& operator=(const Database&) = delete;

  bool open(const std::string& path, std::string* error);
  void close();
  bool isOpen() const { return db_ != nullptr; }

  /* Creates or upgrades the schema. Safe to call on every start. */
  bool migrate(std::string* error);
  int schemaVersion() const;

  /* Apps are identified by image path, so calling this for a program already
   * known returns the existing id instead of a duplicate row. */
  bool upsertApp(AppRecord* app, std::string* error);

  bool writeMinuteRows(const std::vector<MinuteRow>& rows, std::string* error);

  /* Recomputes hour and day rollups covering the range. day_offset_seconds
   * shifts the day boundary so local days can be used instead of UTC. */
  bool rebuildRollups(int64_t from_ts, int64_t to_ts, int64_t day_offset_seconds,
                      std::string* error);

  bool topApps(int64_t from_ts, int64_t to_ts, int limit, std::vector<AppTotal>* out,
               std::string* error) const;

  /* Rows for one app, aggregated to granularity_seconds (60, 3600 or 86400). */
  /* app_id < 0 means every program, summed per bucket; 0 is the unattributed
   * row itself, which is a row like any other and must keep meaning itself. */
  bool appSeries(int64_t app_id, int64_t from_ts, int64_t to_ts, int64_t granularity_seconds,
                 std::vector<MinuteRow>* out, std::string* error) const;

  uint64_t totalBytes(int64_t from_ts, int64_t to_ts) const;

  /* Flushes the write-ahead log so the database file on disk is whole. Called
   * before the one-time backup a migration takes. */
  bool checkpoint(std::string* error);

  /* Names for a set of app ids, so a list of numbers becomes a list of programs. */
  bool appNames(std::vector<AppTotal>* totals, std::string* error) const;

  /* Image path for one app id, empty when it is not known. */
  std::string appPath(int64_t app_id) const;

  /* A limit that fired: warn or reached, once per period, with the reading that
   * caused it. Written by the runtime so the window can show it later. */
  bool insertLimitEvent(int64_t limit_id, int64_t period_start, uint64_t bytes_used,
                        const std::string& kind, int64_t fired_at, int64_t app_id,
                        const std::string& app_name, std::string* error);
  bool recentLimitEvents(int limit, std::vector<LimitEventRow>* out, std::string* error) const;

  bool upsertLimit(LimitRecord* limit, std::string* error);
  bool deleteLimit(int64_t id, std::string* error);
  bool listLimits(std::vector<LimitRecord>* out, std::string* error) const;

  bool upsertRule(RuleRecord* rule, std::string* error);
  bool clearRules(std::string* error);
  bool listRules(std::vector<RuleRecord>* out, std::string* error) const;

  bool setSetting(const std::string& key, const std::string& value, std::string* error);
  bool getSetting(const std::string& key, std::string* value, std::string* error) const;

  bool integrityCheck(std::string* error) const;

  /* Runs one statement. Exposed for migrations and for tests that have to build
   * an older schema on purpose. */
  bool exec(const char* sql, std::string* error);
  int64_t rowCount(const char* table) const;

 private:
  bool tableExists(const char* name) const;

  /* Whether a table already has a column. A migration step that adds one asks
   * this first: a fresh file is created with the current schema, so the ALTER
   * would fail on a column that is already there. */
  bool hasColumn(const char* table, const char* column) const;

  sqlite3* db_ = nullptr;
};

}  // namespace gx

#endif
