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
};

/* Local history. SQLite in WAL mode, one file under the app's data directory.
 *
 * Nothing here deletes data on its own: no retention limit by default, as
 * decided. Minute rows are the source of truth; hour and day rows are rollups
 * rebuilt from them, so a crash in the middle of a rollup cannot corrupt
 * history. Every write of a minute's rows is one transaction. */
class Database {
 public:
  static constexpr int kSchemaVersion = 1;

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
  bool appSeries(uint32_t app_id, int64_t from_ts, int64_t to_ts, int64_t granularity_seconds,
                 std::vector<MinuteRow>* out, std::string* error) const;

  uint64_t totalBytes(int64_t from_ts, int64_t to_ts) const;

  bool setSetting(const std::string& key, const std::string& value, std::string* error);
  bool getSetting(const std::string& key, std::string* value, std::string* error) const;

  bool integrityCheck(std::string* error) const;
  int64_t rowCount(const char* table) const;

 private:
  bool exec(const char* sql, std::string* error);
  bool tableExists(const char* name) const;

  sqlite3* db_ = nullptr;
};

}  // namespace gx

#endif
