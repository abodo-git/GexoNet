/* gx_probe: runs the measurement core for N seconds and prints one JSON object.
 *
 * This is the tool that produces the M1 gate numbers on a real Windows
 * machine: per-process bytes, the adapter delta over the same window, lost ETW
 * events, decode failures, CPU time and working set. It prints numbers and
 * makes no judgement; tools/check_gate.py does the comparing.
 *
 * Usage: gx_probe.exe [--seconds N]
 */

#ifdef _WIN32

#include <windows.h>
#include <psapi.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "common/adapter_sample.h"
#include "common/aggregator.h"
#include "common/etw_decode.h"
#include "common/speed_meter.h"
#include "win/adapter_sampler.h"
#include "win/etw_consumer.h"
#include "win/process_map.h"

namespace {

int64_t NowMs() {
  using namespace std::chrono;
  return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

std::string JsonEscape(const std::string& in) {
  std::string out;
  for (unsigned char c : in) {
    if (c == '"' || c == '\\') {
      out += '\\';
      out += static_cast<char>(c);
    } else if (c < 0x20) {
      char buf[8];
      std::snprintf(buf, sizeof(buf), "\\u%04x", c);
      out += buf;
    } else {
      out += static_cast<char>(c);
    }
  }
  return out;
}

struct PidTotals {
  uint64_t down = 0;
  uint64_t up = 0;
};

}  // namespace

int main(int argc, char** argv) {
  int seconds = 20;
  for (int i = 1; i < argc; ++i) {
    if (std::strcmp(argv[i], "--seconds") == 0 && i + 1 < argc) {
      seconds = std::atoi(argv[++i]);
    }
  }
  if (seconds < 1) seconds = 1;

  gx::Aggregator aggregator(60);
  gx::SpeedMeter meter(0.3);
  std::mutex lock;
  std::map<uint32_t, PidTotals> per_pid;
  std::map<uint32_t, gx::ProcessInfo> names;
  std::map<uint32_t, int> name_attempts;

  gx::EtwConsumer etw;
  std::string etw_error;
  const bool started = etw.start(
      [&](int64_t ts_sec, const gx::NetEvent& e) {
        std::lock_guard<std::mutex> guard(lock);
        aggregator.add(ts_sec, e.pid, e.dir, e.size);
        PidTotals& slot = per_pid[e.pid];
        if (e.dir == gx::Direction::Down) {
          slot.down += e.size;
        } else {
          slot.up += e.size;
        }
        /* A short-lived process can be gone before the first lookup, so keep
         * trying while it is still sending. */
        if (names.find(e.pid) == names.end() && name_attempts[e.pid] < 8) {
          ++name_attempts[e.pid];
          gx::ProcessInfo info;
          if (gx::queryProcess(e.pid, &info)) names.emplace(e.pid, info);
        }
      },
      &etw_error);

  std::vector<gx::AdapterSample> samples;
  std::string adapter_error;
  const auto adapterTotals = [](const std::vector<gx::AdapterSample>& in, uint64_t* rx,
                                uint64_t* tx, int* count) {
    *rx = 0;
    *tx = 0;
    *count = 0;
    for (const auto& s : in) {
      if (s.loopback || s.tunnel) continue;
      *rx += s.in_octets;
      *tx += s.out_octets;
      ++*count;
    }
  };

  uint64_t rx_start = 0, tx_start = 0, rx_end = 0, tx_end = 0;
  int iface_count = 0;
  gx::sampleAdapters(&samples, &adapter_error);
  adapterTotals(samples, &rx_start, &tx_start, &iface_count);

  const int64_t t0 = NowMs();
  while (NowMs() - t0 < static_cast<int64_t>(seconds) * 1000) {
    std::vector<gx::AdapterSample> tick;
    gx::sampleAdapters(&tick, &adapter_error);
    meter.update(tick, NowMs());
    std::this_thread::sleep_for(std::chrono::seconds(1));
  }
  gx::sampleAdapters(&samples, &adapter_error);
  adapterTotals(samples, &rx_end, &tx_end, &iface_count);
  const int64_t elapsed_ms = NowMs() - t0;

  if (started) etw.stop();
  const gx::EtwStats stats = etw.stats();

  PROCESS_MEMORY_COUNTERS_EX mem = {};
  GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&mem),
                       sizeof(mem));
  FILETIME created = {}, exited = {}, kernel = {}, user = {};
  GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user);
  const uint64_t kernel_ms =
      ((static_cast<uint64_t>(kernel.dwHighDateTime) << 32) | kernel.dwLowDateTime) / 10000ULL;
  const uint64_t user_ms =
      ((static_cast<uint64_t>(user.dwHighDateTime) << 32) | user.dwLowDateTime) / 10000ULL;

  uint64_t attributed_down = 0;
  uint64_t attributed_up = 0;
  {
    std::lock_guard<std::mutex> guard(lock);
    for (const auto& kv : per_pid) {
      attributed_down += kv.second.down;
      attributed_up += kv.second.up;
    }
  }

  std::printf("{\n");
  std::printf("  \"seconds\": %.2f,\n", static_cast<double>(elapsed_ms) / 1000.0);
  std::printf("  \"etw\": {\"started\": %s, \"error\": \"%s\", \"events\": %llu, \"bytes\": %llu, "
              "\"lost\": %llu, \"decode_failures\": %llu, \"skipped_empty\": %llu},\n",
              started ? "true" : "false", JsonEscape(etw_error).c_str(),
              static_cast<unsigned long long>(stats.events),
              static_cast<unsigned long long>(stats.bytes),
              static_cast<unsigned long long>(stats.lost),
              static_cast<unsigned long long>(stats.decode_failures),
              static_cast<unsigned long long>(stats.skipped_empty));
  std::printf("  \"adapter\": {\"interfaces\": %d, \"rx_delta\": %llu, \"tx_delta\": %llu, "
              "\"error\": \"%s\"},\n",
              iface_count,
              static_cast<unsigned long long>(rx_end - rx_start),
              static_cast<unsigned long long>(tx_end - tx_start),
              JsonEscape(adapter_error).c_str());
  std::printf("  \"attributed\": {\"down\": %llu, \"up\": %llu},\n",
              static_cast<unsigned long long>(attributed_down),
              static_cast<unsigned long long>(attributed_up));
  std::printf("  \"cpu_ms\": %llu,\n",
              static_cast<unsigned long long>(kernel_ms + user_ms));
  std::printf("  \"working_set_kb\": %llu,\n",
              static_cast<unsigned long long>(mem.WorkingSetSize / 1024ULL));
  std::printf("  \"processes\": [");
  bool first = true;
  {
    std::lock_guard<std::mutex> guard(lock);
    for (const auto& kv : per_pid) {
      auto name = names.find(kv.first);
      const std::string display =
          name == names.end() ? std::string() : name->second.display_name;
      const std::string path =
          name == names.end() ? std::string() : name->second.image_path;
      std::printf("%s\n    {\"pid\": %u, \"name\": \"%s\", \"path\": \"%s\", "
                  "\"down\": %llu, \"up\": %llu}",
                  first ? "" : ",", kv.first, JsonEscape(display).c_str(),
                  JsonEscape(path).c_str(),
                  static_cast<unsigned long long>(kv.second.down),
                  static_cast<unsigned long long>(kv.second.up));
      first = false;
    }
  }
  std::printf("\n  ]\n}\n");
  return 0;
}

#else

#include <cstdio>

int main() {
  std::printf("{\"etw\": {\"started\": false, \"error\": \"gx_probe is Windows only\"}}\n");
  return 0;
}

#endif
