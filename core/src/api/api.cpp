/* The C ABI. Everything here is a thin shell over the pieces in src/common
 * and src/win: parse the call, do the work, hand back a JSON string the caller
 * frees with gexonet_free_string. */

#include "gexonet_core.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>

#include "common/aggregator.h"
#include "common/rate_window.h"
#include "win/etw_consumer.h"

using gx::Aggregator;
using gx::Direction;
using gx::EtwConsumer;
using gx::EtwStats;
using gx::NetEvent;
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

/* One runtime per process. The Flutter side starts it once. */
class Runtime {
 public:
  static Runtime& instance() {
    static Runtime r;
    return r;
  }

  int32_t start(GxEventCallback cb, void* user, std::string* error) {
    std::lock_guard<std::mutex> lock(start_mutex_);
    if (running_.load()) return 0;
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
    std::lock_guard<std::mutex> data_lock(data_mutex_);
    aggregator_.drainClosed(nowSeconds()); /* flush the open minute */
  }

  std::string liveSnapshot() const {
    std::lock_guard<std::mutex> lock(data_mutex_);
    const int64_t now = nowSeconds();
    const double down = rates_.rate(kAggregateApp, Direction::Down, now, 3);
    const double up = rates_.rate(kAggregateApp, Direction::Up, now, 3);

    uint32_t top_app = 0;
    uint64_t top_bytes = 0;
    const bool has_top = rates_.topApp(now, &top_app, &top_bytes, 10);
    const EtwStats stats = etw_.stats();

    char buf[512];
    std::snprintf(buf, sizeof(buf),
                  "{\"down_bps\":%.0f,\"up_bps\":%.0f,\"top_app_id\":%u,"
                  "\"top_app_bps\":%.0f,\"events\":%llu,\"bytes\":%llu,"
                  "\"lost_events\":%llu,\"decode_failures\":%llu,"
                  "\"late_events\":%llu,\"late_bytes\":%llu}",
                  down, up, has_top ? top_app : 0u,
                  has_top ? static_cast<double>(top_bytes) / 10.0 : 0.0,
                  static_cast<unsigned long long>(stats.events),
                  static_cast<unsigned long long>(stats.bytes),
                  static_cast<unsigned long long>(stats.lost),
                  static_cast<unsigned long long>(stats.decode_failures),
                  static_cast<unsigned long long>(aggregator_.lateEvents()),
                  static_cast<unsigned long long>(aggregator_.lateBytes()));
    return std::string(buf);
  }

 private:
  static constexpr uint32_t kAggregateApp = 0; /* whole machine */

  static int64_t nowSeconds() {
    return static_cast<int64_t>(std::chrono::duration_cast<std::chrono::seconds>(
                                    std::chrono::system_clock::now().time_since_epoch())
                                    .count());
  }

  void onTransfer(int64_t ts_sec, const NetEvent& e) {
    std::lock_guard<std::mutex> lock(data_mutex_);
    /* Provisional app identity is the pid until the app table lands with
     * storage; every byte is also counted in the machine aggregate. */
    aggregator_.add(ts_sec, e.pid, e.dir, e.size);
    aggregator_.add(ts_sec, kAggregateApp, e.dir, e.size);
    rates_.add(ts_sec, e.pid, e.dir, e.size);
    rates_.add(ts_sec, kAggregateApp, e.dir, e.size);
  }

  void tickLoop() {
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
    }
  }

  mutable std::mutex start_mutex_;
  mutable std::mutex data_mutex_;
  std::atomic<bool> running_{false};
  EtwConsumer etw_;
  Aggregator aggregator_;
  RateWindow rates_{60};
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
  /* Firewall rules and limits land in M7 and M8; until then the call says so
   * rather than pretending to have done something. */
  return Dup(NotImplemented(method));
}

char* gexonet_query(const char* method, const char* params_json) {
  (void)params_json;
  if (!method) return nullptr;
  const std::string m(method);
  if (m == "snapshot.live") return Dup(Runtime::instance().liveSnapshot());
  if (m == "db.stats") {
    return Dup("{\"schema_version\":0,\"note\":\"storage lands in M3\"}");
  }
  return Dup(NotImplemented(method));
}

void gexonet_free_string(char* s) { std::free(s); }

}  // extern "C"
