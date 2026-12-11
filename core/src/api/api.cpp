/* The C ABI. A thin shell over the pieces in src/common, src/win and src/store:
 * parse the call, do the work, hand back a JSON string the caller frees with
 * gexonet_free_string. */

#include "gexonet_core.h"

#ifdef _WIN32
#include <windows.h>
#endif

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "common/aggregator.h"
#include "common/rate_window.h"
#include "store/db.h"
#include "win/etw_consumer.h"
#include "win/process_map.h"

using gx::Aggregator;
using gx::AppTotal;
using gx::Database;
using gx::Direction;
using gx::EtwConsumer;
using gx::EtwStats;
using gx::MinuteRow;
using gx::NetEvent;
using gx::ProcessInfo;
using gx::RateWindow;

namespace {

std::string JsonEscape(const std::string& in) {
  std::string out;
  out.reserve(in.size() + 8);
  for (unsigned char c : in) {
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if (c < 0x20) {
          char buf[8];
          std::snprintf(buf, sizeof(buf), "\\u%04x", c);
          out += buf;
        } else {
          out += static_cast<char>(c);
        }
    }
  }
  return out;
}

char* Dup(const std::string& s) {
  char* p = static_cast<char*>(std::malloc(s.size() + 1));
  if (!p) return nullptr;
  std::memcpy(p, s.c_str(), s.size() + 1);
  return p;
}

/* Deliberately small: the ABI carries flat objects of integers. A real JSON
 * parser belongs here once nested requests arrive. */
int64_t JsonInt(const char* json, const char* key, int64_t fallback) {
  if (!json) return fallback;
  const std::string needle = std::string("\"") + key + "\"";
  const char* at = std::strstr(json, needle.c_str());
  if (!at) return fallback;
  at = std::strchr(at + needle.size(), ':');
  if (!at) return fallback;
  ++at;
  while (*at == ' ' || *at == '\t') ++at;
  char* end = nullptr;
  const long long value = std::strtoll(at, &end, 10);
  return end == at ? fallback : static_cast<int64_t>(value);
}

std::string DefaultDbPath() {
  const char* override = std::getenv("GEXONET_DB_PATH");
  if (override && *override) return std::string(override);
#ifdef _WIN32
  const char* base = std::getenv("LOCALAPPDATA");
  if (base && *base) return std::string(base) + "\\GexoNet\\gexonet.db";
  return std::string("gexonet.db");
#else
  const char* home = std::getenv("HOME");
  if (home && *home) return std::string(home) + "/.gexonet/gexonet.db";
  return std::string("gexonet.db");
#endif
}

void EnsureParentDirectory(const std::string& path) {
  const size_t slash = path.find_last_of("/\\");
  if (slash == std::string::npos || slash == 0) return;
#ifdef _WIN32
  std::string dir = path.substr(0, slash);
  for (size_t i = 1; i <= dir.size(); ++i) {
    if (i == dir.size() || dir[i] == '\\' || dir[i] == '/') {
      const std::string part = dir.substr(0, i);
      if (!part.empty()) CreateDirectoryA(part.c_str(), nullptr);
    }
  }
#else
  const std::string dir = path.substr(0, slash);
  std::string command = "mkdir -p '" + dir + "'";
  if (std::system(command.c_str()) != 0) {
    /* The open below reports the real error; this is best effort. */
  }
#endif
}

class Runtime {
 public:
  static Runtime& instance() {
    static Runtime r;
    return r;
  }

  int32_t start(GxEventCallback cb, void* user, std::string* error) {
    std::lock_guard<std::mutex> lock(start_mutex_);
    if (running_.load()) return 0;
    if (!ensureDb(error)) return 2;

    cb_ = cb;
    user_ = user;
    if (!etw_.start([this](int64_t ts_sec, const NetEvent& e) { onTransfer(ts_sec, e); },
                    error)) {
      return 1;
    }
    running_.store(true);
    ticker_ = std::thread([this] { tickLoop(); });
    return 0;
  }

  void stop() {
    std::lock_guard<std::mutex> lock(start_mutex_);
    if (!running_.exchange(false)) return;
    etw_.stop();
    if (ticker_.joinable()) ticker_.join();
    flushClosedMinutes(nowSeconds());
  }

  std::string liveSnapshot() {
    std::lock_guard<std::mutex> lock(data_mutex_);
    const int64_t now = nowSeconds();
    const double down = rates_.rate(kAggregateApp, Direction::Down, now, 3);
    const double up = rates_.rate(kAggregateApp, Direction::Up, now, 3);

    uint32_t top_app = 0;
    uint64_t top_bytes = 0;
    const bool has_top = rates_.topApp(now, &top_app, &top_bytes, 10);
    const EtwStats stats = etw_.stats();

    const std::string top_name = has_top && apps_.count(top_app) ? apps_.at(top_app).display_name
                                                                  : std::string();
    char buf[768];
    std::snprintf(buf, sizeof(buf),
                  "{\"down_bps\":%.0f,\"up_bps\":%.0f,\"top_app_id\":%u,"
                  "\"top_app_name\":\"%s\","
                  "\"top_app_bps\":%.0f,\"events\":%llu,\"bytes\":%llu,"
                  "\"lost_events\":%llu,\"decode_failures\":%llu,"
                  "\"late_events\":%llu,\"late_bytes\":%llu}",
                  down, up, has_top ? top_app : 0u, JsonEscape(top_name).c_str(),
                  has_top ? static_cast<double>(top_bytes) / 10.0 : 0.0,
                  static_cast<unsigned long long>(stats.events),
                  static_cast<unsigned long long>(stats.bytes),
                  static_cast<unsigned long long>(stats.lost),
                  static_cast<unsigned long long>(stats.decode_failures),
                  static_cast<unsigned long long>(aggregator_.lateEvents()),
                  static_cast<unsigned long long>(aggregator_.lateBytes()));
    return std::string(buf);
  }

  std::string dbStats(std::string* error) {
    if (!ensureDb(error)) return std::string();
    char buf[512];
    std::snprintf(buf, sizeof(buf),
                  "{\"schema_version\":%d,\"minute_rows\":%lld,\"day_rows\":%lld,"
                  "\"path\":\"%s\"}",
                  db_.schemaVersion(), static_cast<long long>(db_.rowCount("samples_minute")),
                  static_cast<long long>(db_.rowCount("samples_day")),
                  JsonEscape(db_path_).c_str());
    return std::string(buf);
  }

  std::string topApps(const char* params, std::string* error) {
    if (!ensureDb(error)) return std::string();
    const int64_t from = JsonInt(params, "from", 0);
    const int64_t to = JsonInt(params, "to", nowSeconds());
    const int64_t limit = JsonInt(params, "limit", 20);
    std::vector<AppTotal> rows;
    if (!db_.topApps(from, to, static_cast<int>(limit), &rows, error)) return std::string();
    std::string out = "{\"apps\":[";
    for (size_t i = 0; i < rows.size(); ++i) {
      char buf[128];
      std::snprintf(buf, sizeof(buf), "%s{\"app_id\":%u,\"bytes\":%llu}", i ? "," : "",
                    rows[i].app_id, static_cast<unsigned long long>(rows[i].bytes));
      out += buf;
    }
    out += "]}";
    return out;
  }

  std::string series(const char* params, std::string* error) {
    if (!ensureDb(error)) return std::string();
    const int64_t app_id = JsonInt(params, "app_id", 0);
    const int64_t from = JsonInt(params, "from", 0);
    const int64_t to = JsonInt(params, "to", nowSeconds());
    const int64_t granularity = JsonInt(params, "granularity", 3600);
    std::vector<MinuteRow> rows;
    if (!db_.appSeries(static_cast<uint32_t>(app_id), from, to, granularity, &rows, error)) {
      return std::string();
    }
    std::string out = "{\"points\":[";
    for (size_t i = 0; i < rows.size(); ++i) {
      char buf[160];
      std::snprintf(buf, sizeof(buf), "%s{\"ts\":%lld,\"dir\":%d,\"bytes\":%llu}",
                    i ? "," : "", static_cast<long long>(rows[i].ts_minute),
                    static_cast<int>(rows[i].dir),
                    static_cast<unsigned long long>(rows[i].bytes));
      out += buf;
    }
    out += "]}";
    return out;
  }

 private:
  static constexpr uint32_t kAggregateApp = 0;

  static int64_t nowSeconds() {
    return static_cast<int64_t>(std::chrono::duration_cast<std::chrono::seconds>(
                                    std::chrono::system_clock::now().time_since_epoch())
                                    .count());
  }

  bool ensureDb(std::string* error) {
    std::lock_guard<std::mutex> lock(db_mutex_);
    if (db_.isOpen()) return true;
    db_path_ = DefaultDbPath();
    EnsureParentDirectory(db_path_);
    if (!db_.open(db_path_, error)) return false;
    if (!db_.migrate(error)) return false;
    return true;
  }

  void onTransfer(int64_t ts_sec, const NetEvent& e) {
    std::lock_guard<std::mutex> lock(data_mutex_);
    /* A process can be gone before the first lookup, so retry while it sends. */
    if (apps_.find(e.pid) == apps_.end() && name_attempts_[e.pid] < 8) {
      ++name_attempts_[e.pid];
      ProcessInfo info;
      if (gx::queryProcess(e.pid, &info)) apps_.emplace(e.pid, info);
    }
    /* Provisional app identity is the pid until the app table is fed from the
     * process map; every byte is also counted in the machine aggregate. */
    aggregator_.add(ts_sec, e.pid, e.dir, e.size);
    aggregator_.add(ts_sec, kAggregateApp, e.dir, e.size);
    rates_.add(ts_sec, e.pid, e.dir, e.size);
    rates_.add(ts_sec, kAggregateApp, e.dir, e.size);
  }

  void flushClosedMinutes(int64_t now) {
    std::vector<MinuteRow> rows;
    {
      std::lock_guard<std::mutex> lock(data_mutex_);
      rows = aggregator_.drainClosed(now);
      rates_.prune(now, 300);
    }
    if (rows.empty()) return;
    std::string error;
    {
      std::lock_guard<std::mutex> lock(db_mutex_);
      if (!db_.isOpen()) return;
      if (!db_.writeMinuteRows(rows, &error)) return;
    }
    /* Rollups cover the last two hours each flush, so a late minute is still
     * folded in and a rebuild is always cheap. */
    std::lock_guard<std::mutex> lock(db_mutex_);
    if (db_.isOpen()) db_.rebuildRollups(now - 7200, now + 60, 0, &error);
  }

  void tickLoop() {
    int tick = 0;
    while (running_.load()) {
      std::this_thread::sleep_for(std::chrono::seconds(1));
      if (!running_.load()) break;
      const int64_t now = nowSeconds();
      {
        std::lock_guard<std::mutex> lock(data_mutex_);
        rates_.prune(now, 300);
      }
      if (cb_) {
        const std::string payload = liveSnapshot();
        cb_("tick", payload.c_str(), user_);
      }
      if (++tick % 5 == 0) flushClosedMinutes(now);
    }
  }

  mutable std::mutex start_mutex_;
  mutable std::mutex data_mutex_;
  mutable std::mutex db_mutex_;
  std::atomic<bool> running_{false};
  EtwConsumer etw_;
  Aggregator aggregator_;
  RateWindow rates_{60};
  Database db_;
  std::string db_path_;
  std::map<uint32_t, ProcessInfo> apps_;
  std::map<uint32_t, int> name_attempts_;
  std::thread ticker_;
  GxEventCallback cb_ = nullptr;
  void* user_ = nullptr;
};

std::string NotImplemented(const char* method) {
  return std::string("{\"error\":\"not_implemented\",\"method\":\"") + JsonEscape(method) +
         "\"}";
}

}  // namespace

extern "C" {

uint32_t gexonet_abi_version(void) { return GEXONET_ABI_VERSION; }

int32_t gexonet_start(const char* config_json, GxEventCallback cb, void* user,
                      char** error_json) {
  (void)config_json;
  std::string error;
  const int32_t rc = Runtime::instance().start(cb, user, &error);
  if (rc != 0 && error_json) {
    *error_json = Dup("{\"error\":\"" + JsonEscape(error) + "\"}");
  }
  return rc;
}

void gexonet_stop(void) { Runtime::instance().stop(); }

char* gexonet_request(const char* method, const char* params_json) {
  (void)params_json;
  if (!method) return nullptr;
  /* Firewall rules and limits land in M7 and M8. Until then the call says so
   * rather than pretending to have done something. */
  return Dup(NotImplemented(method));
}

char* gexonet_query(const char* method, const char* params_json) {
  if (!method) return nullptr;
  const std::string m(method);
  std::string error;
  if (m == "snapshot.live") return Dup(Runtime::instance().liveSnapshot());
  if (m == "db.stats") {
    const std::string json = Runtime::instance().dbStats(&error);
    return Dup(json.empty() ? "{\"error\":\"" + JsonEscape(error) + "\"}" : json);
  }
  if (m == "history.top_apps") {
    const std::string json = Runtime::instance().topApps(params_json, &error);
    return Dup(json.empty() ? "{\"error\":\"" + JsonEscape(error) + "\"}" : json);
  }
  if (m == "history.series") {
    const std::string json = Runtime::instance().series(params_json, &error);
    return Dup(json.empty() ? "{\"error\":\"" + JsonEscape(error) + "\"}" : json);
  }
  return Dup(NotImplemented(method));
}

void gexonet_free_string(char* s) { std::free(s); }

}  // extern "C"
