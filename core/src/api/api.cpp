/* The C ABI. A thin shell over the pieces in src/common, src/win and src/store:
 * parse the call, do the work, hand back a JSON string the caller frees with
 * gexonet_free_string. */

#include "gexonet_core.h"

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif

#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "common/adapter_day.h"
#include "common/aggregator.h"
#include "common/appearance.h"
#include "common/rate_window.h"
#include "common/name_attempt.h"
#include "common/pid_registry.h"
#include "common/transfer_sink.h"
#include "win/adapter_sampler.h"
#include "store/db.h"
#include "common/limits.h"
#include "common/local_day.h"
#include "common/file_paths.h"
#include "common/local_time.h"
#include "win/etw_consumer.h"
#include "win/desktop_settings.h"
#include "common/rule_name.h"
#include "win/firewall.h"
#include "win/notify.h"
#include "win/process_map.h"


#ifdef _WIN32
/* True when this process already holds administrator rights. An unelevated
 * process cannot open the kernel traffic session, and a meter that reports zero
 * because it lacks permission is worse than one that says so. */
bool ProcessIsElevated() {
  HANDLE token = nullptr;
  if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
  TOKEN_ELEVATION elevation;
  DWORD size = sizeof(elevation);
  const BOOL ok = GetTokenInformation(token, TokenElevation, &elevation, size, &size);
  CloseHandle(token);
  return ok && elevation.TokenIsElevated != 0;
}
#endif

#ifdef _WIN32
/* Runs a program with these arguments, hidden, and returns its exit code (-1 if
 * it could not start). Used for the logon task, which is the elevated entry
 * point, so the app can tell "the task is missing" apart from "the task
 * refused". */
int RunHiddenAndWait(const std::wstring& exe, const std::wstring& arguments) {
  std::wstring command = L"\"" + exe + L"\" " + arguments;
  STARTUPINFOW startup;
  std::memset(&startup, 0, sizeof(startup));
  startup.cb = sizeof(startup);
  startup.dwFlags = STARTF_USESHOWWINDOW;
  startup.wShowWindow = SW_HIDE;
  PROCESS_INFORMATION process;
  std::memset(&process, 0, sizeof(process));
  std::vector<wchar_t> mutable_command(command.begin(), command.end());
  mutable_command.push_back(L'\0');
  if (!CreateProcessW(nullptr, mutable_command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                      nullptr, nullptr, &startup, &process)) {
    return -1;
  }
  WaitForSingleObject(process.hProcess, 20000);
  DWORD code = 1;
  GetExitCodeProcess(process.hProcess, &code);
  CloseHandle(process.hProcess);
  CloseHandle(process.hThread);
  return static_cast<int>(code);
}

std::wstring SystemProgram(const wchar_t* name) {
  wchar_t directory[MAX_PATH] = {0};
  const UINT length = GetSystemDirectoryW(directory, MAX_PATH);
  if (length == 0) return std::wstring(name);
  return std::wstring(directory, length) + L"\\" + name;
}

constexpr wchar_t kTaskName[] = L"GexoNet measurement service";

bool LogonTaskExists() {
  return RunHiddenAndWait(SystemProgram(L"schtasks.exe"),
                          L"/Query /TN \"" + std::wstring(kTaskName) + L"\"") == 0;
}
#endif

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

/* Pulls a string field out of a flat request object. */
std::string JsonStr(const char* json, const char* key, const std::string& fallback) {
  if (!json) return fallback;
  const std::string needle = std::string("\"") + key + "\"";
  const char* at = std::strstr(json, needle.c_str());
  if (!at) return fallback;
  at = std::strchr(at + needle.size(), ':');
  if (!at) return fallback;
  ++at;
  while (*at == ' ' || *at == '\t') ++at;
  if (*at != '"') return fallback;
  ++at;
  std::string out;
  while (*at && *at != '"') {
    if (*at == '\\' && at[1]) {
      ++at;
      if (*at == 'n') {
        out += '\n';
      } else if (*at == 't') {
        out += '\t';
      } else {
        out += *at;
      }
    } else {
      out += *at;
    }
    ++at;
  }
  return out;
}

/* A whole-file copy, so a migration that removes rows can be undone by hand. */
void CopyFileTo(const std::string& from, const std::string& to) {
  std::ifstream in(from, std::ios::binary);
  if (!in) return;
  std::ofstream out(to, std::ios::binary | std::ios::trunc);
  if (!out) return;
  out << in.rdbuf();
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
    name_poller_ = std::thread([this] { namePollLoop(); });
    return 0;
  }

  void stop() {
    std::lock_guard<std::mutex> lock(start_mutex_);
    if (!running_.exchange(false)) return;
    etw_.stop();
    if (name_poller_.joinable()) name_poller_.join();
    if (ticker_.joinable()) ticker_.join();
    /* The closed minutes first, then the one that is still open: quitting is
     * the last chance anything in memory has to reach the database. */
    flushClosedMinutes(nowSeconds());
    flushOpenMinute();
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

    const std::string top_name =
        has_top && app_names_.count(top_app) ? app_names_.at(top_app) : std::string();
    /* The most recent program, and what it is doing right now. */
    const std::string last_app_name =
        last_app_id_ != 0 && app_names_.count(last_app_id_) ? app_names_.at(last_app_id_)
                                                            : std::string();
    const double last_app_bps =
        last_app_id_ != 0 ? rates_.rate(last_app_id_, Direction::Down, now, 3) : 0.0;
    char buf[1536];
    std::snprintf(buf, sizeof(buf),
                  "{\"down_bps\":%.0f,\"up_bps\":%.0f,\"top_app_id\":%u,"
                  "\"top_app_name\":\"%s\","
                  "\"top_app_bps\":%.0f,\"events\":%llu,\"bytes\":%llu,"
                  "\"adapter_down_bytes\":%llu,\"adapter_up_bytes\":%llu,"
                  "\"adapter_unattributed_bytes\":%llu,"
                  "\"lost_events\":%llu,\"decode_failures\":%llu,"
                  "\"late_events\":%llu,\"late_bytes\":%llu,"
                  "\"persist_failures\":%llu,\"unsaved_bytes\":%llu,"
                  "\"discarded_bytes\":%llu,"
                  "\"name_lookups_ok\":%llu,\"name_lookups_failed\":%llu,"
                  "\"name_cache_hits\":%llu,\"name_cache_size\":%llu,\"pid_reuses\":%llu,"
                  "\"unattributed_events\":%llu,\"unattributed_bytes\":%llu,"
                  "\"etw_ended\":%s,"
                  "\"last_app_name\":\"%s\",\"last_app_bps\":%.0f}",
                  down, up, has_top ? top_app : 0u, JsonEscape(top_name).c_str(),
                  has_top ? static_cast<double>(top_bytes) / 10.0 : 0.0,
                  static_cast<unsigned long long>(stats.events),
                  static_cast<unsigned long long>(stats.bytes),
                  static_cast<unsigned long long>(adapter_down_),
                  static_cast<unsigned long long>(adapter_up_),
                  static_cast<unsigned long long>(
                      gx::UnattributedBytes(adapter_down_ + adapter_up_, attributed_today_)),
                  static_cast<unsigned long long>(stats.lost),
                  static_cast<unsigned long long>(stats.decode_failures),
                  static_cast<unsigned long long>(aggregator_.lateEvents()),
                  static_cast<unsigned long long>(aggregator_.lateBytes()),
                  static_cast<unsigned long long>(persist_failures_),
                  static_cast<unsigned long long>(aggregator_.unsavedBytes()),
                  static_cast<unsigned long long>(aggregator_.discardedBytes()),
                  static_cast<unsigned long long>(name_lookups_ok_),
                  static_cast<unsigned long long>(name_lookups_failed_),
                  static_cast<unsigned long long>(name_cache_hits_),
                  static_cast<unsigned long long>(name_cache_.size()),
                  static_cast<unsigned long long>(pid_reuses_),
                  static_cast<unsigned long long>(unattributed_events_),
                  static_cast<unsigned long long>(unattributed_bytes_),
                  stats.ended ? "true" : "false",
                  JsonEscape(last_app_name).c_str(), last_app_bps);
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

  void clearRules(std::string* error) {
    if (!ensureDb(error)) return;
    db_.clearRules(error);
  }

  std::string limitEvents(const char* params, std::string* error) {
    if (!ensureDb(error)) return std::string();
    const int64_t limit = JsonInt(params, "limit", 20);
    std::vector<gx::LimitEventRow> rows;
    {
      std::lock_guard<std::mutex> lock(db_mutex_);
      if (!db_.recentLimitEvents(static_cast<int>(limit), &rows, error)) return std::string();
    }
    std::string out = "{\"events\":[";
    for (size_t i = 0; i < rows.size(); ++i) {
      /* Room for a program name: a path or a long executable name must not be
      * what truncates the record. */
      char buf[600];
      std::snprintf(buf, sizeof(buf),
                    "%s{\"id\":%lld,\"limit_id\":%lld,\"period_start\":%lld,"
                    "\"bytes_used\":%llu,\"kind\":\"%s\",\"fired_at\":%lld,"
                    "\"app_id\":%lld,\"app_name\":\"%s\"}",
                    i ? "," : "", static_cast<long long>(rows[i].id),
                    static_cast<long long>(rows[i].limit_id),
                    static_cast<long long>(rows[i].period_start),
                    static_cast<unsigned long long>(rows[i].bytes_used), rows[i].kind.c_str(),
                    static_cast<long long>(rows[i].fired_at),
                    static_cast<long long>(rows[i].app_id),
                    JsonEscape(rows[i].app_name).c_str());
      out += buf;
    }
    out += "]}";
    return out;
  }

  std::string limitsList(std::string* error) {
    if (!ensureDb(error)) return std::string();
    std::vector<gx::LimitRecord> rows;
    if (!db_.listLimits(&rows, error)) return std::string();
    std::string out = "{\"limits\":[";
    for (size_t i = 0; i < rows.size(); ++i) {
      char buf[320];
      std::snprintf(buf, sizeof(buf),
                    "%s{\"id\":%lld,\"scope\":%d,\"app_id\":%lld,\"period\":%d,"
                    "\"bytes\":%lld,\"warn_percent\":%d,\"on_reach\":%d,"
                    "\"anchor_day\":%d,\"enabled\":%s,\"app_name\":\"%s\"}",
                    i ? "," : "", static_cast<long long>(rows[i].id), rows[i].scope,
                    static_cast<long long>(rows[i].app_id), rows[i].period,
                    static_cast<long long>(rows[i].bytes), rows[i].warn_percent,
                    rows[i].on_reach, rows[i].anchor_day, rows[i].enabled ? "true" : "false",
                    JsonEscape(rows[i].app_name).c_str());
      out += buf;
    }
    out += "]}";
    return out;
  }

  std::string limitsUpsert(const char* params, std::string* error) {
    if (!ensureDb(error)) return std::string();
    gx::LimitRecord limit;
    limit.id = JsonInt(params, "id", 0);
    limit.scope = static_cast<int>(JsonInt(params, "scope", 0));
    limit.app_id = JsonInt(params, "app_id", 0);
    limit.period = static_cast<int>(JsonInt(params, "period", 0));
    limit.bytes = JsonInt(params, "bytes", 0);
    limit.warn_percent = static_cast<int>(JsonInt(params, "warn_percent", 80));
    limit.on_reach = static_cast<int>(JsonInt(params, "on_reach", 1));
    limit.anchor_day = static_cast<int>(JsonInt(params, "anchor_day", 1));
    limit.enabled = JsonInt(params, "enabled", 1) != 0;
    if (limit.bytes <= 0) return std::string("{\"error\":\"a limit needs a byte budget\"}");
    /* Refused, not clamped. A clamped value is a value the caller believes it
     * set, and a budget that silently became something nobody chose is the
     * difference between a warning at 80 percent and one that never fires. Each
     * message names the field and both bounds, because the reader is fixing the
     * caller. */
    const auto refuse = [](const char* why) {
      return std::string("{\"error\":\"") + why + "\"}";
    };
    if (limit.scope != 0 && limit.scope != 1) return refuse("scope must be 0 or 1");
    /* A limit on a program with no program is a budget that can never fire, and
     * the person who set it believes they are covered. */
    if (limit.scope == 1 && limit.app_id <= 0) {
      return refuse("app_id must name a program when scope is 1");
    }
    if (limit.period != 0 && limit.period != 1) return refuse("period must be 0 or 1");
    if (limit.warn_percent < 1 || limit.warn_percent > 100) {
      return refuse("warn_percent must be between 1 and 100");
    }
    if (limit.on_reach < 0 || limit.on_reach > 2) {
      return refuse("on_reach must be 0, 1 or 2");
    }
    if (limit.anchor_day < 1 || limit.anchor_day > 31) {
      return refuse("anchor_day must be between 1 and 31");
    }
    if (!db_.upsertLimit(&limit, error)) return std::string();
    char buf[96];
    std::snprintf(buf, sizeof(buf), "{\"id\":%lld}", static_cast<long long>(limit.id));
    return std::string(buf);
  }

  std::string limitsDelete(const char* params, std::string* error) {
    if (!ensureDb(error)) return std::string();
    if (!db_.deleteLimit(JsonInt(params, "id", 0), error)) return std::string();
    return std::string("{\"deleted\":true}");
  }

  std::string rulesList(std::string* error) {
    if (!ensureDb(error)) return std::string();
    std::vector<gx::RuleRecord> rows;
    if (!db_.listRules(&rows, error)) return std::string();
    std::string out = "{\"rules\":[";
    for (size_t i = 0; i < rows.size(); ++i) {
      char buf[224];
      std::snprintf(buf, sizeof(buf),
                    "%s{\"id\":%lld,\"app_id\":%lld,\"direction\":%d,\"action\":%d,"
                    "\"source\":\"%s\"}",
                    i ? "," : "", static_cast<long long>(rows[i].id),
                    static_cast<long long>(rows[i].app_id), rows[i].direction, rows[i].action,
                    JsonEscape(rows[i].source).c_str());
      out += buf;
    }
    out += "]}";
    return out;
  }

  /* Records the intent. Applying it to Windows Firewall happens on the Windows
   * side in M7; recording first means a revert can always find it again. */
  std::string rulesSet(const char* params, std::string* error) {
    if (!ensureDb(error)) return std::string();
    gx::RuleRecord rule;
    rule.app_id = JsonInt(params, "app_id", 0);
    rule.direction = static_cast<int>(JsonInt(params, "direction", 0));
    rule.action = static_cast<int>(JsonInt(params, "action", 1));
    rule.source = JsonStr(params, "source", "manual");
    rule.created_at = nowSeconds();
    if (rule.app_id <= 0) return std::string("{\"error\":\"a rule needs a program\"}");

    /* Ask Windows first. A switch that says blocked while the program still
     * talks is worse than a switch that says it could not. */
    std::string firewall_error;
    bool applied = false;
    const std::string program_path = appPath(rule.app_id);
    if (program_path.empty()) {
      firewall_error = "the program has no known path";
    } else {
      gx::FirewallRuleSpec spec;
      spec.app_id = rule.app_id;
      spec.program_path = program_path;
      spec.outbound = rule.direction == 0;
      spec.block = rule.action == 1;
      if (spec.block) {
        applied = gx::ApplyFirewallRule(spec, &firewall_error);
      } else {
        applied = gx::RemoveFirewallRule(rule.app_id, spec.outbound, &firewall_error);
        if (!applied && !gx::FirewallAvailable()) applied = false;
      }
    }

    /* Nothing is recorded unless Windows took it. Recording a refused rule puts
     * the switch in the blocked position while the program keeps talking, which
     * is the one thing this screen must never do; and there is nothing to revert
     * later, because nothing was applied. */
    if (!applied) {
      char refused[512];
      std::snprintf(refused, sizeof(refused), "{\"id\":0,\"applied\":false,\"error\":\"%s\"}",
                    JsonEscape(firewall_error).c_str());
      return std::string(refused);
    }
    if (!db_.upsertRule(&rule, error)) return std::string();
    char buf[512];
    std::snprintf(buf, sizeof(buf), "{\"id\":%lld,\"applied\":true,\"error\":\"\"}",
                  static_cast<long long>(rule.id));
    return std::string(buf);
  }

  /* The path of a program we have already seen. */
  std::string appPath(int64_t app_id) {
    if (!db_.isOpen()) return std::string();
    return db_.appPath(app_id);
  }

  /* The window reads this on its next refresh and goes to that screen. Kept
   * here because the dispatch below has no database handle of its own. */
  void requestScreen(const std::string& name) {
    std::string ignored;
    if (!ensureDb(&ignored)) return;
    db_.setSetting("requested_screen", name, &ignored);
  }

  std::string settingsUpdate(const char* params, std::string* error) {
    if (!ensureDb(error)) return std::string();
    const std::string key = JsonStr(params, "key", "");
    const std::string value = JsonStr(params, "value", "");
    if (key.empty()) return std::string("{\"error\":\"a setting needs a key\"}");
    if (!db_.setSetting(key, value, error)) return std::string();
    return std::string("{\"saved\":true}");
  }

  /* The appearance lives in the same settings table as everything else, one
   * key per field, so a value saved by an older build still reads back with the
   * defaults for the fields it did not have. */
  bool loadAppearance(gx::Appearance* out, std::string* error) {
    if (!ensureDb(error)) return false;
    const auto read = [this](const char* key, std::string* value) {
      std::string ignored;
      return db_.getSetting(key, value, &ignored) && !value->empty();
    };
    std::string mode;
    if (read("strip_mode", &mode)) out->mode = static_cast<gx::StripMode>(std::atoi(mode.c_str()));
    std::string view;
    if (read("strip_view", &view)) out->view = static_cast<gx::StripView>(std::atoi(view.c_str()));
    std::string bars;
    if (read("strip_bars", &bars)) out->bars = static_cast<gx::BarStyle>(std::atoi(bars.c_str()));
    std::string colour;
    if (read("strip_background", &colour)) out->background = colour;
    if (read("strip_text", &colour)) out->text = colour;
    if (read("strip_down", &colour)) out->down = colour;
    if (read("strip_up", &colour)) out->up = colour;
    return true;
  }

  bool saveAppearance(const gx::Appearance& a, std::string* error) {
    if (!ensureDb(error)) return false;
    char mode[16];
    char view[16];
    char bars[16];
    std::snprintf(mode, sizeof(mode), "%d", static_cast<int>(a.mode));
    std::snprintf(view, sizeof(view), "%d", static_cast<int>(a.view));
    std::snprintf(bars, sizeof(bars), "%d", static_cast<int>(a.bars));
    /* All six or none: a half-saved appearance is a strip drawn in a mixture of
     * two people's choices. */
    std::string why;
    if (!db_.setSetting("strip_mode", mode, &why)) return false;
    if (!db_.setSetting("strip_view", view, &why)) return false;
    if (!db_.setSetting("strip_bars", bars, &why)) return false;
    if (!db_.setSetting("strip_background", a.background, &why)) return false;
    if (!db_.setSetting("strip_text", a.text, &why)) return false;
    if (!db_.setSetting("strip_down", a.down, &why)) return false;
    if (!db_.setSetting("strip_up", a.up, &why)) return false;
    return true;
  }

  std::string settingsGet(const char* params, std::string* error) {
    if (!ensureDb(error)) return std::string();
    const std::string key = JsonStr(params, "key", "");
    std::string value;
    if (!db_.getSetting(key, &value, error)) return std::string("{\"value\":null}");
    return "{\"value\":\"" + JsonEscape(value) + "\"}";
  }

  std::string topApps(const char* params, std::string* error) {
    if (!ensureDb(error)) return std::string();
    const int64_t from = JsonInt(params, "from", 0);
    const int64_t to = JsonInt(params, "to", nowSeconds());
    const int64_t limit = JsonInt(params, "limit", 20);
    std::vector<AppTotal> rows;
    if (!db_.topApps(from, to, static_cast<int>(limit), &rows, error)) return std::string();
    db_.appNames(&rows, error);
    std::string out = "{\"apps\":[";
    for (size_t i = 0; i < rows.size(); ++i) {
      char buf[256];
      std::snprintf(buf, sizeof(buf),
                    "%s{\"app_id\":%u,\"bytes\":%llu,\"name\":\"%s\",\"is_system\":%s}",
                    i ? "," : "", rows[i].app_id,
                    static_cast<unsigned long long>(rows[i].bytes),
                    JsonEscape(rows[i].name).c_str(),
                    rows[i].is_system ? "true" : "false");
      out += buf;
    }
    out += "]}";
    return out;
  }

  std::string series(const char* params, std::string* error) {
    if (!ensureDb(error)) return std::string();
    /* No app_id means every program: the chart that asks this question is the
     * rectangle's half hour, which is the machine's traffic and not one row of
     * it. An app_id that is given still means that program, 0 included. */
    const int64_t app_id = JsonInt(params, "app_id", -1);
    const int64_t from = JsonInt(params, "from", 0);
    const int64_t to = JsonInt(params, "to", nowSeconds());
    const int64_t granularity = JsonInt(params, "granularity", 3600);
    std::vector<MinuteRow> rows;
    if (granularity >= 86400) {
      /* Days are local calendar days, not 86400-second blocks: a single offset
       * applied to a week puts one boundary an hour out, and the chart then
       * prints the same weekday twice. Read the hours and fold them into the
       * days the user actually has. */
      std::vector<MinuteRow> hours;
      if (!db_.appSeries(app_id, from, to, 3600, &hours, error)) {
        return std::string();
      }
      rows = gx::FoldIntoLocalDays(hours, gx::LocalDaysCovering(from, to));
    } else if (!db_.appSeries(app_id, from, to, granularity, &rows, error)) {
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

  /* Which program spent the bytes, hour by hour. The ranking is asked first,
   * because the answer is the top few programs, not every program ever seen,
   * and then one series per program at the same hour boundaries the 24-hour
   * chart uses, so the two can be read against each other. */
  std::string appHours(const char* params, std::string* error) {
    if (!ensureDb(error)) return std::string();
    const int64_t from = JsonInt(params, "from", 0);
    const int64_t to = JsonInt(params, "to", nowSeconds());
    const int64_t limit = JsonInt(params, "limit", 5);
    const int64_t granularity = JsonInt(params, "granularity", 3600);
    std::vector<AppTotal> tops;
    if (!db_.topApps(from, to, static_cast<int>(limit), &tops, error)) return std::string();
    db_.appNames(&tops, error);
    std::string out = "{\"apps\":[";
    for (size_t i = 0; i < tops.size(); ++i) {
      std::vector<MinuteRow> rows;
      if (!db_.appSeries(tops[i].app_id, from, to, granularity, &rows, error)) {
        return std::string();
      }
      /* Sent and received are one number here: he asks what a program used. */
      std::vector<std::pair<int64_t, uint64_t> > buckets;
      for (size_t r = 0; r < rows.size(); ++r) {
        if (!buckets.empty() && buckets.back().first == rows[r].ts_minute) {
          buckets.back().second += rows[r].bytes;
        } else {
          buckets.push_back(std::make_pair(rows[r].ts_minute, rows[r].bytes));
        }
      }
      char head[320];
      std::snprintf(head, sizeof(head),
                    "%s{\"app_id\":%u,\"name\":\"%s\",\"bytes\":%llu,\"points\":[",
                    i ? "," : "", tops[i].app_id, JsonEscape(tops[i].name).c_str(),
                    static_cast<unsigned long long>(tops[i].bytes));
      out += head;
      for (size_t b = 0; b < buckets.size(); ++b) {
        char buf[128];
        std::snprintf(buf, sizeof(buf), "%s{\"ts\":%lld,\"bytes\":%llu}", b ? "," : "",
                      static_cast<long long>(buckets[b].first),
                      static_cast<unsigned long long>(buckets[b].second));
        out += buf;
      }
      out += "]}";
    }
    out += "]}";
    return out;
  }

 private:
  static constexpr uint32_t kAggregateApp = gx::kMachineTotalApp;

  /* Seconds to add to UTC to get local time, so a daily budget resets at the
   * user's midnight rather than at UTC midnight. */
  static int64_t localOffsetSeconds() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    std::tm utc{};
#ifdef _WIN32
    localtime_s(&local, &now);
    gmtime_s(&utc, &now);
#else
    localtime_r(&now, &local);
    gmtime_r(&now, &utc);
#endif
    return static_cast<int64_t>(std::mktime(&local) - std::mktime(&utc));
  }

  /* Local midnight for the day containing now_sec. Built from the local
   * calendar rather than by subtracting the current offset from the epoch,
   * because on the two days a year the offset moves those are different
   * instants and the day would start an hour early or late. */
  static int64_t localDayStartSeconds(int64_t now_sec) {
    const std::time_t t = static_cast<std::time_t>(now_sec);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    local.tm_hour = 0;
    local.tm_min = 0;
    local.tm_sec = 0;
    local.tm_isdst = -1;
    return static_cast<int64_t>(std::mktime(&local));
  }

  /* One reading of the interfaces, on the same five-second cadence as the
   * flush. Reading it every second would be a syscall per second for a number
   * that only changes the day's total. */
  void sampleAdapterDay(int64_t now) {
    std::vector<gx::AdapterSample> samples;
    std::string error;
    if (!gx::sampleAdapters(&samples, &error)) return;
    const int64_t day_start = localDayStartSeconds(now);
    std::lock_guard<std::mutex> lock(data_mutex_);
    if (!adapter_day_.observe(samples, day_start)) return;
    adapter_down_ = adapter_day_.downBytes();
    adapter_up_ = adapter_day_.upBytes();
  }

  static int64_t nowSeconds() {
    return static_cast<int64_t>(std::chrono::duration_cast<std::chrono::seconds>(
                                    std::chrono::system_clock::now().time_since_epoch())
                                    .count());
  }

  bool ensureDb(std::string* error) {
    std::lock_guard<std::mutex> lock(db_mutex_);
    if (db_.isOpen()) return true;
    db_path_ = DefaultDbPath();
    gx::EnsureParentDirectory(db_path_);
    if (!db_.open(db_path_, error)) return false;
    /* The version 3 migration removes rows, so the file is copied whole first,
     * once, before it runs. A migration that cannot prove its case leaves the
     * data alone and does not stop the app: the record keeps its old shape and
     * the error says what did not reconcile. */
    const int version = db_.schemaVersion();
    if (version > 0 && version < 3) {
      db_.checkpoint(nullptr);
      CopyFileTo(db_path_, db_path_ + ".pre-v3.bak");
    }
    std::string migrate_error;
    if (!db_.migrate(&migrate_error)) {
      std::fprintf(stderr, "gexonet: migration skipped: %s\n",
                   migrate_error.empty() ? "unknown reason" : migrate_error.c_str());
    }
    return true;
  }

  void onTransfer(int64_t ts_sec, const NetEvent& e) {
    std::lock_guard<std::mutex> lock(data_mutex_);
    /* A process can be gone before the first lookup, so retry while it sends. */
    /* A pid is not an identity. Windows reuses them, so a known pid is checked
     * against the creation time of the process that owns it now, and a
     * different creation time means a different program that must not inherit
     * the old one's row.
     *
     * The check is skipped for 200 ms after a verified look, because it costs
     * an open. Measured on a runner: 600 short-lived processes produced 416
     * distinct pids, 184 of them reused, and the shortest gap before a pid came
     * back was 1.05 s - so a 200 ms window cannot hide a reuse, and a two
     * second one could. */
    const auto known = apps_.find(e.pid);
    if (known != apps_.end()) {
      const auto now_point = std::chrono::steady_clock::now();
      const auto checked = identity_checked_.find(e.pid);
      const bool due =
          checked == identity_checked_.end() ||
          std::chrono::duration_cast<std::chrono::milliseconds>(now_point - checked->second)
                  .count() >= 200;
      if (due) {
        identity_checked_[e.pid] = now_point;
        uint64_t create_time = 0;
        if (gx::ProcessCreateTime(e.pid, &create_time) && create_time != known->second.create_time) {
          apps_.erase(known);
          name_cache_.erase(e.pid);
          pid_app_.erase(e.pid);
          name_attempts_.erase(e.pid);
          name_attempted_ms_.erase(e.pid);
          ++pid_reuses_;
        }
      }
    }
    const int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                               std::chrono::steady_clock::now().time_since_epoch())
                               .count();
    const auto last_try = name_attempted_ms_.find(e.pid);
    const int64_t last_ms = last_try == name_attempted_ms_.end() ? 0 : last_try->second;
    if (apps_.find(e.pid) == apps_.end() &&
        gx::ShouldAttemptName(name_attempts_[e.pid], last_ms, now_ms)) {
      /* Tried and failed a moment ago is not the same as given up on: the
       * attempt is throttled by time, so a program that becomes readable is
       * named, and one that never is keeps being tried rather than spending
       * the rest of its life in the unattributed row. */
      name_attempted_ms_[e.pid] = now_ms;
      ++name_attempts_[e.pid];
      ProcessInfo info;
      bool have = false;
      /* The poller sees processes while they are alive, so a short-lived one is
       * named from the cache even when its events arrive after it exited. */
      const auto cached = name_cache_.find(e.pid);
      if (cached != name_cache_.end()) {
        info = cached->second;
        have = true;
        ++name_cache_hits_;
      } else if (gx::queryProcess(e.pid, &info)) {
        have = true;
        ++name_lookups_ok_;
      }
      if (have) {
        apps_.emplace(e.pid, info);
        /* One row per program, so history survives the process exiting. */
        gx::AppRecord record;
        record.exe_path = info.image_path;
        record.display_name = info.display_name;
        record.company = info.company;
        record.package_id = info.package_id;
        record.is_system = info.is_service;
        record.first_seen = ts_sec;
        std::lock_guard<std::mutex> db_lock(db_mutex_);
        if (db_.isOpen() && db_.upsertApp(&record, nullptr)) {
          pid_app_[e.pid] = static_cast<uint32_t>(record.id);
          app_names_[static_cast<uint32_t>(record.id)] = info.display_name;
        }
      } else {
        /* The process was gone, or would not open. Counted so the window can
         * say how much traffic it could not name, and why. */
        ++name_lookups_failed_;
      }
    }
    const uint32_t app_id = pid_app_.count(e.pid) ? pid_app_[e.pid] : 0;
    if (app_id == 0) {
      ++unattributed_events_;
      unattributed_bytes_ += e.size;
    }
    /* The last program to move bytes, which is what the rectangle shows: he
     * asked for the most recent one, not the biggest of the day. */
    if (app_id != 0) {
      last_app_id_ = app_id;
      last_app_ts_ = ts_sec;
    }
    /* Provisional app identity is the pid until the app table is fed from the
     * process map; every byte is also counted in the machine aggregate. */
    /* Stored once, against the program that moved the bytes. The machine total
     * exists only for the live rates. */
    gx::RecordTransfer(&aggregator_, &rates_, ts_sec, app_id, e.dir, e.size);
  }

  /* The minute that is still open, written on the way out. Same failure rule as
   * the closed minutes: a write that fails puts the rows back and counts it,
   * rather than pretending the traffic was never there. */
  void flushOpenMinute() {
    const int64_t now = nowSeconds();
    std::vector<MinuteRow> rows;
    {
      std::lock_guard<std::mutex> lock(data_mutex_);
      rows = aggregator_.drainAll();
    }
    if (rows.empty()) return;
    std::string error;
    bool saved = false;
    {
      std::lock_guard<std::mutex> lock(db_mutex_);
      saved = db_.isOpen() && db_.writeMinuteRows(rows, &error);
    }
    if (!saved) {
      std::lock_guard<std::mutex> lock(data_mutex_);
      ++persist_failures_;
      return;
    }
    std::lock_guard<std::mutex> lock(db_mutex_);
    if (db_.isOpen()) db_.rebuildRollups(now - 7200, now + 60, 0, &error);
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
    bool saved = false;
    {
      std::lock_guard<std::mutex> lock(db_mutex_);
      saved = db_.isOpen() && db_.writeMinuteRows(rows, &error);
    }
    if (!saved) {
      /* The rows were taken out of live state before the write, so a failed
       * write used to end them: a full disk, a locked file or a database that
       * never opened lost the traffic silently while the live figures kept
       * counting. They go back now, the next flush retries, and the count is
       * published so the window can say the record is behind. */
      std::lock_guard<std::mutex> lock(data_mutex_);
      aggregator_.restore(rows, now);
      ++persist_failures_;
      return;
    }
    {
      std::lock_guard<std::mutex> lock(data_mutex_);
      aggregator_.clearUnsaved();
    }
    /* Rollups cover the last two hours each flush, so a late minute is still
     * folded in and a rebuild is always cheap. */
    std::lock_guard<std::mutex> lock(db_mutex_);
    if (db_.isOpen()) db_.rebuildRollups(now - 7200, now + 60, 0, &error);
  }

  /* Runs every enabled budget against the period's bytes. A warn fires once per
   * period and so does a reached, which is why the state is kept here. A limit
   * set to block applies the firewall rule for that one program when it is
   * reached, and records whether Windows accepted it. */
  void evaluateLimits(int64_t now) {
    std::vector<gx::LimitRecord> limits;
    std::string error;
    {
      std::lock_guard<std::mutex> lock(db_mutex_);
      if (!db_.isOpen()) return;
      if (!db_.listLimits(&limits, &error)) return;
    }
    const int64_t now_local = now + localOffsetSeconds();
    for (const gx::LimitRecord& record : limits) {
      if (!record.enabled) continue;
      gx::LimitRule rule;
      rule.id = record.id;
      rule.scope = record.scope == 1 ? gx::LimitScope::App : gx::LimitScope::Total;
      rule.app_id = static_cast<uint32_t>(record.app_id);
      rule.period = record.period == 1 ? gx::LimitPeriod::Month : gx::LimitPeriod::Day;
      rule.bytes = static_cast<uint64_t>(record.bytes);
      rule.warn_percent = record.warn_percent;
      rule.on_reach = record.on_reach == 2   ? gx::LimitAction::Block
                      : record.on_reach == 1 ? gx::LimitAction::Alert
                                             : gx::LimitAction::None;
      rule.anchor_day = record.anchor_day;
      rule.enabled = record.enabled;

      const int64_t period_start =
          gx::LimitEvaluator::periodStart(rule.period, now_local, rule.anchor_day);
      /* The offset in force at the period's own midnight, not today's: on a
       * day the clocks move, subtracting the current offset starts the period
       * an hour early or late and the budget counts the wrong hour. */
      const int64_t from = gx::LocalToUtcSeconds(period_start);
      uint64_t used = 0;
      {
        std::lock_guard<std::mutex> lock(db_mutex_);
        if (!db_.isOpen()) return;
        if (rule.scope == gx::LimitScope::App) {
          std::vector<gx::MinuteRow> rows;
          if (db_.appSeries(rule.app_id, from, now + 60, now - from + 60, &rows, &error)) {
            for (const gx::MinuteRow& row : rows) used += row.bytes;
          }
        } else {
          used = db_.totalBytes(from, now + 60);
        }
      }

      gx::LimitState& state = limit_states_[rule.id];
      if (state.period_start != period_start) {
        state = gx::LimitState();
        state.period_start = period_start;
      }
      const gx::LimitVerdict verdict = gx::LimitEvaluator::evaluate(rule, used, &state, now_local);
      if (verdict == gx::LimitVerdict::Ok) continue;

      const char* kind = verdict == gx::LimitVerdict::Warn ? "warn" : "reached";
      /* The program this event is about, written down as it is now: an event is
       * a fact about the past, and a name resolved at read time would rename
       * itself if the file at that path were later replaced. Empty for a limit
       * on the whole line, which is about no program. */
      const int64_t event_app_id =
          rule.scope == gx::LimitScope::App ? static_cast<int64_t>(rule.app_id) : 0;
      std::string event_app_name;
      if (event_app_id != 0) {
        const auto found = app_names_.find(static_cast<uint32_t>(event_app_id));
        if (found != app_names_.end()) event_app_name = found->second;
      }
      {
        std::lock_guard<std::mutex> lock(db_mutex_);
        if (!db_.isOpen()) return;
        db_.insertLimitEvent(rule.id, period_start, used, kind, now, event_app_id,
                             event_app_name, &error);
      }
      if (verdict != gx::LimitVerdict::Reached || rule.on_reach != gx::LimitAction::Block) continue;

      /* Blocking is the promise the budget makes, so it is applied here and the
       * result is written down: "blocked" only when Windows took the rule. */
      std::string app_path;
      {
        std::lock_guard<std::mutex> lock(db_mutex_);
        if (db_.isOpen()) app_path = db_.appPath(static_cast<int64_t>(rule.app_id));
      }
      bool applied = false;
      std::string block_error = "no program path for this limit";
      if (!app_path.empty()) {
        gx::FirewallRuleSpec spec;
        spec.app_id = rule.app_id;
        spec.program_path = app_path;
        spec.outbound = true;
        spec.block = true;
        applied = gx::ApplyFirewallRule(spec, &block_error);
      }
      std::lock_guard<std::mutex> lock(db_mutex_);
      if (!db_.isOpen()) return;
      db_.insertLimitEvent(rule.id, period_start, used, applied ? "blocked" : "block_failed",
                           now, event_app_id, event_app_name, &error);
    }
  }

  /* Names, while the processes that own them are still alive. A transfer event
   * can arrive after its process exited, and then nothing can ask Windows for
   * the name; this cache is the answer, and it costs one snapshot every 300 ms
   * plus a name lookup only for pids not seen before. */
  void namePollLoop() {
    while (running_.load()) {
      const std::vector<uint32_t> pids = gx::ListProcessIds();
      for (uint32_t pid : pids) {
        if (pid == 0 || pid == 4) continue;
        {
          std::lock_guard<std::mutex> lock(data_mutex_);
          if (apps_.count(pid) || name_cache_.count(pid)) continue;
        }
        gx::ProcessInfo info;
        if (!gx::queryProcess(pid, &info)) continue;
        std::lock_guard<std::mutex> lock(data_mutex_);
        name_cache_[pid] = info;
      }
      /* Two seconds, not three times a second. The snapshot is the most
       * expensive thing the idle loop did - a full process list, forever - and
       * the cache it fills is a convenience: an event names its own pid lazily
       * when the poller has not seen it, and a failed name is retried every two
       * seconds anyway (see name_attempt.h). A pid seen only inside a two
       * second window is named on its first event instead of by the poller, and
       * the cost drops six fold. */
      std::this_thread::sleep_for(std::chrono::milliseconds(2000));
    }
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
      /* The tick builds the live figures and hands them to the window. With no
       * window on screen nobody can see them, and waking the UI isolate once a
       * second to paint nothing is the cost this exists to avoid. The minute
       * flush below still runs: measuring is not what is being skipped. */
      if (cb_ && ui_visible_.load()) {
        const std::string payload = liveSnapshot();
        cb_("tick", payload.c_str(), user_);
      }
      if (++tick % 5 == 0) {
        /* What the runner last published about whether anything is on screen.
         * Read here rather than pushed, because the runner and the core do not
         * call each other and a value read once per five seconds is enough for
         * a decision made once per second. */
        gx::DesktopSettings visibility;
        std::string visibility_error;
        if (gx::LoadDesktopSettings(&visibility, &visibility_error)) {
          ui_visible_.store(visibility.ui_visible);
        }
        flushClosedMinutes(now);
        sampleAdapterDay(now);
        {
          /* What the meter could name today, from the rows it has written. The
           * difference against the card is the line under the total. */
          std::lock_guard<std::mutex> lock(db_mutex_);
          if (db_.isOpen()) {
            const uint64_t named = db_.totalBytes(localDayStartSeconds(now), now);
            std::lock_guard<std::mutex> data_lock(data_mutex_);
            attributed_today_ = named;
          }
        }
        /* Budgets are checked on the same cadence as the flush, against what
         * has actually been written, so a warn or a block follows real bytes
         * rather than an in-memory guess. */
        evaluateLimits(now);
      }
    }
  }

  /* Today as the network card saw it, and what the app could not name. The
   * card's counters are the ground truth a person compares against Windows'
   * own screen, so «today» is their figure and the difference is shown under
   * it rather than hidden. */
  gx::AdapterDayCounter adapter_day_;
  uint64_t adapter_down_ = 0;
  uint64_t adapter_up_ = 0;
  uint64_t attributed_today_ = 0;

  mutable std::mutex start_mutex_;
  mutable std::mutex data_mutex_;
  mutable std::mutex db_mutex_;
  std::atomic<bool> running_{false};
  EtwConsumer etw_;
  Aggregator aggregator_;
  RateWindow rates_{60};
  Database db_;
  std::string db_path_;
  std::map<uint32_t, uint32_t> pid_app_;      /* pid to app row */
  std::map<uint32_t, std::string> app_names_;
  /* Guarded by data_mutex_ like the rest of the live state. */
  uint32_t last_app_id_ = 0;
  int64_t last_app_ts_ = 0; /* app row to display name */
  std::map<uint32_t, ProcessInfo> apps_;
  std::map<uint32_t, int> name_attempts_;
  /* When each unresolved pid was last tried, so the retry is throttled by time
   * rather than given up on after a fixed number of tries. */
  std::map<uint32_t, int64_t> name_attempted_ms_;
  std::map<int64_t, gx::LimitState> limit_states_;
  uint64_t persist_failures_ = 0;
  uint64_t name_lookups_ok_ = 0;
  uint64_t name_cache_hits_ = 0;
  uint64_t pid_reuses_ = 0;
  uint64_t name_lookups_failed_ = 0;
  /* Whether a window is on screen, as the runner last published it. */
  std::atomic<bool> ui_visible_{true};

  uint64_t unattributed_events_ = 0;
  uint64_t unattributed_bytes_ = 0;
  std::thread ticker_;
  std::thread name_poller_;
  std::map<uint32_t, gx::ProcessInfo> name_cache_;
  std::map<uint32_t, std::chrono::steady_clock::time_point> identity_checked_;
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
  if (!method) return nullptr;
  const std::string m(method);
  std::string error;
  const auto reply = [](const std::string& json, const std::string& err) {
    return Dup(json.empty() ? "{\"error\":\"" + JsonEscape(err) + "\"}" : json);
  };
  if (m == "limits.upsert") return reply(Runtime::instance().limitsUpsert(params_json, &error), error);
  if (m == "limits.delete") return reply(Runtime::instance().limitsDelete(params_json, &error), error);
  if (m == "rules.set") return reply(Runtime::instance().rulesSet(params_json, &error), error);
  if (m == "rules.clear" || m == "firewall.revert_all") {
    std::string err;
    const bool removed = gx::RemoveAllGexoNetRules(&err);
    Runtime::instance().clearRules(&err);
    return Dup(removed ? "{\"cleared\":true,\"applied\":true}"
                       : "{\"cleared\":true,\"applied\":false,\"error\":\"" +
                             JsonEscape(err) + "\"}");
  }
  if (m == "settings.update") return reply(Runtime::instance().settingsUpdate(params_json, &error), error);
  if (m == "widget.settings.set") {
    gx::DesktopSettings settings;
    std::string read_error;
    gx::LoadDesktopSettings(&settings, &read_error);
    settings.always_on_top = JsonInt(params_json, "always_on_top", settings.always_on_top ? 1 : 0) != 0;
    settings.on_desktop = JsonInt(params_json, "on_desktop", settings.on_desktop ? 1 : 0) != 0;
    settings.click_through = JsonInt(params_json, "click_through", settings.click_through ? 1 : 0) != 0;
    settings.hide_on_fullscreen =
        JsonInt(params_json, "hide_on_fullscreen", settings.hide_on_fullscreen ? 1 : 0) != 0;
    settings.rectangle_visible =
        JsonInt(params_json, "rectangle_visible", settings.rectangle_visible ? 1 : 0) != 0;
    std::string why;
    if (!gx::SaveDesktopSettings(settings, &why)) {
      return Dup("{\"saved\":false,\"error\":\"" + JsonEscape(why) + "\"}");
    }
    return Dup("{\"saved\":true}");
  }
  /* The strip's appearance: what it shows, how the columns are drawn, and the
   * colours. The colours are his to choose and the one thing this must not do
   * with that freedom is let him choose a pair he cannot read, so a refused
   * pair is not saved at all and the sentence naming the two colours and the
   * ratio they measured goes back to the window. */
  if (m == "appearance.get") {
    gx::Appearance a;
    std::string get_error;
    if (!Runtime::instance().loadAppearance(&a, &get_error)) return reply(std::string(), get_error);
    char buf[512];
    std::snprintf(buf, sizeof(buf),
                  "{\"mode\":%d,\"view\":%d,\"bars\":%d,\"background\":\"%s\",\"text\":\"%s\","
                  "\"down\":\"%s\",\"up\":\"%s\"}",
                  static_cast<int>(a.mode), static_cast<int>(a.view), static_cast<int>(a.bars),
                  JsonEscape(a.background).c_str(), JsonEscape(a.text).c_str(),
                  JsonEscape(a.down).c_str(), JsonEscape(a.up).c_str());
    return Dup(buf);
  }
  if (m == "appearance.set") {
    gx::Appearance a;
    std::string get_error;
    if (!Runtime::instance().loadAppearance(&a, &get_error)) return reply(std::string(), get_error);
    a.mode = static_cast<gx::StripMode>(JsonInt(params_json, "mode", static_cast<int>(a.mode)));
    a.view = static_cast<gx::StripView>(JsonInt(params_json, "view", static_cast<int>(a.view)));
    a.bars = static_cast<gx::BarStyle>(JsonInt(params_json, "bars", static_cast<int>(a.bars)));
    a.background = JsonStr(params_json, "background", a.background);
    a.text = JsonStr(params_json, "text", a.text);
    a.down = JsonStr(params_json, "down", a.down);
    a.up = JsonStr(params_json, "up", a.up);
    const std::string refused = gx::CheckAppearance(a);
    if (!refused.empty()) {
      return Dup("{\"saved\":false,\"error\":\"" + JsonEscape(refused) + "\"}");
    }
    std::string save_error;
    if (!Runtime::instance().saveAppearance(a, &save_error)) return reply(std::string(), save_error);
    return Dup("{\"saved\":true}");
  }
  if (m == "app.notify") {
    const std::string title = JsonStr(params_json, "title", "GexoNet");
    const std::string body = JsonStr(params_json, "body", "");
    std::string why;
    const bool shown = gx::ShowNotification(title, body, &why);
    return Dup(shown ? "{\"shown\":true}"
                     : "{\"shown\":false,\"error\":\"" + JsonEscape(why) + "\"}");
  }
  if (m == "widget.hide_self") {
#ifdef _WIN32
    /* The close button on the card: hide the rectangle, not the meter. The
     * dashboard owns the measurement, so hiding this window costs nothing, and
     * the switch in the window brings it back. */
    /* The choice is saved, not just this window's state: the switch in the
     * window reads the same value, and a rectangle hidden here must not come
     * back the next time the app starts. */
    gx::DesktopSettings hidden_settings;
    std::string settings_error;
    bool saved = false;
    if (gx::LoadDesktopSettings(&hidden_settings, &settings_error)) {
      hidden_settings.rectangle_visible = false;
      saved = gx::SaveDesktopSettings(hidden_settings, &settings_error);
    }
    if (HWND rectangle = ::FindWindowW(nullptr, L"gexonet-rectangle")) {
      ::ShowWindow(rectangle, SW_HIDE);
      return Dup(saved ? "{\"hidden\":true,\"rectangle_visible\":false}"
                       : "{\"hidden\":true,\"saved\":false}");
    }
    return Dup(saved ? "{\"hidden\":false,\"rectangle_visible\":false,\"error\":\"the rectangle window was not found\"}"
                     : "{\"hidden\":false,\"error\":\"the rectangle window was not found\"}");
#else
    return Dup("{\"hidden\":false,\"error\":\"only Windows has a rectangle window\"}");
#endif
  }
  if (m == "app.show_dashboard") {
#ifdef _WIN32
    /* The rectangle is its own process and the dashboard may be closed to
     * nothing: raising it is what launching the app again does, so do exactly
     * that - show the running window, or start one if there is none. */
    /* He pressed "show all" on the rectangle, which is about the list of
     * programs, not about whatever screen the window was last left on. */
    Runtime::instance().requestScreen("usage");
    if (HWND existing = ::FindWindowW(nullptr, L"gexonet")) {
      ::ShowWindow(existing, SW_SHOW);
      ::SetForegroundWindow(existing);
      return Dup("{\"shown\":true,\"via\":\"existing window\"}");
    }
    wchar_t self[MAX_PATH] = {0};
    if (GetModuleFileNameW(nullptr, self, MAX_PATH) > 0) {
      const HINSTANCE started =
          ShellExecuteW(nullptr, L"open", self, nullptr, nullptr, SW_SHOWNORMAL);
      if (reinterpret_cast<INT_PTR>(started) > 32) {
        return Dup("{\"shown\":true,\"via\":\"started\"}");
      }
    }
    return Dup("{\"shown\":false,\"error\":\"no dashboard window and Windows would not "
               "start one\"}");
#else
    return Dup("{\"shown\":false,\"error\":\"only Windows has a dashboard window\"}");
#endif
  }
  if (m == "app.relaunch_elevated") {
#ifdef _WIN32
    /* Two routes, in order: ask the logon task, which starts an elevated copy
     * with no prompt; or, when the task is missing, ask Windows for elevation
     * directly. Either way the caller closes the unelevated window. */
    const std::wstring schtasks = SystemProgram(L"schtasks.exe");
    if (LogonTaskExists() &&
        RunHiddenAndWait(schtasks, L"/Run /TN \"" + std::wstring(kTaskName) + L"\"") == 0) {
      return Dup("{\"started\":true,\"via\":\"task\"}");
    }
    wchar_t self[MAX_PATH] = {0};
    if (GetModuleFileNameW(nullptr, self, MAX_PATH) > 0) {
      const HINSTANCE started =
          ShellExecuteW(nullptr, L"runas", self, nullptr, nullptr, SW_SHOWNORMAL);
      if (reinterpret_cast<INT_PTR>(started) > 32) {
        return Dup("{\"started\":true,\"via\":\"elevation prompt\"}");
      }
    }
    return Dup("{\"started\":false,\"error\":\"the logon task is missing and Windows did "
               "not allow an elevated start\"}");
#else
    return Dup("{\"started\":false,\"error\":\"only Windows has a logon task\"}");
#endif
  }
  return Dup(NotImplemented(method));
}

char* gexonet_query(const char* method, const char* params_json) {
  if (!method) return nullptr;
  const std::string m(method);
  std::string error;
  if (m == "widget.settings") {
    gx::DesktopSettings settings;
    std::string why;
    if (!gx::LoadDesktopSettings(&settings, &why)) {
      return Dup("{\"error\":\"" + JsonEscape(why) + "\"}");
    }
    /* Every switch the screen draws comes back from here. A field left out of
     * this reply is a switch drawn from a default: it shows a state nobody
     * saved, and the card's close button would hide the rectangle while the
     * switch that brings it back still said it was showing. */
    const auto flag = [](bool value) { return value ? "true" : "false"; };
    return Dup(std::string("{\"always_on_top\":") + flag(settings.always_on_top) +
               ",\"on_desktop\":" + flag(settings.on_desktop) +
               ",\"click_through\":" + flag(settings.click_through) +
               ",\"hide_on_fullscreen\":" + flag(settings.hide_on_fullscreen) +

               ",\"hotkey_mouse_back\":" + flag(settings.hotkey_mouse_back) +
               ",\"hotkey_dashboard\":" + flag(settings.hotkey_dashboard) +
               ",\"rectangle_visible\":" + flag(settings.rectangle_visible) +
               "}");
  }
  if (m == "app.status") {
#ifdef _WIN32
    const std::string elevated = ProcessIsElevated() ? "true" : "false";
    const std::string task = LogonTaskExists() ? "true" : "false";
    return Dup("{\"elevated\":" + elevated + ",\"task\":" + task + "}");
#else
    return Dup("{\"elevated\":true,\"task\":true}");
#endif
  }
  if (m == "snapshot.live") return Dup(Runtime::instance().liveSnapshot());
  if (m == "db.stats") {
    const std::string json = Runtime::instance().dbStats(&error);
    return Dup(json.empty() ? "{\"error\":\"" + JsonEscape(error) + "\"}" : json);
  }
  if (m == "history.top_apps") {
    const std::string json = Runtime::instance().topApps(params_json, &error);
    return Dup(json.empty() ? "{\"error\":\"" + JsonEscape(error) + "\"}" : json);
  }
  if (m == "limits.events") {
    const std::string json = Runtime::instance().limitEvents(params_json, &error);
    return Dup(json.empty() ? "{\"error\":\"" + JsonEscape(error) + "\"}" : json);
  }
  if (m == "limits.list") {
    const std::string json = Runtime::instance().limitsList(&error);
    return Dup(json.empty() ? "{\"error\":\"" + JsonEscape(error) + "\"}" : json);
  }
  if (m == "rules.list") {
    const std::string json = Runtime::instance().rulesList(&error);
    return Dup(json.empty() ? "{\"error\":\"" + JsonEscape(error) + "\"}" : json);
  }
  /* Which of the rules this app wrote are still in Windows Firewall.
   *
   * The screen reads its own table for what he asked for, and this for what
   * Windows actually has. A read that fails returns an error and no list, so a
   * firewall the app cannot read is never shown as "every rule is gone". */
  if (m == "firewall.present") {
    std::string list_error;
    const std::vector<std::string> found = gx::ListGexoNetRules(&list_error);
    if (!list_error.empty()) {
      return Dup("{\"error\":\"" + JsonEscape(list_error) + "\"}");
    }
    std::string out = "{\"rules\":[";
    bool first = true;
    for (const std::string& entry : found) {
      gx::RuleName parsed;
      if (!gx::ParseGexoNetRuleName(entry, &parsed)) continue;
      char buf[128];
      std::snprintf(buf, sizeof(buf), "%s{\"app_id\":%lld,\"outbound\":%s}", first ? "" : ",",
                    static_cast<long long>(parsed.app_id), parsed.outbound ? "true" : "false");
      out += buf;
      first = false;
    }
    out += "]}";
    return Dup(out);
  }
  if (m == "settings.get") {
    const std::string json = Runtime::instance().settingsGet(params_json, &error);
    return Dup(json.empty() ? "{\"error\":\"" + JsonEscape(error) + "\"}" : json);
  }
  if (m == "history.by_app_hour") {
    const std::string json = Runtime::instance().appHours(params_json, &error);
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
