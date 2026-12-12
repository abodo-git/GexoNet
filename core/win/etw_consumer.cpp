#include "win/etw_consumer.h"

#ifdef _WIN32

#include <windows.h>
#include <evntcons.h>
#include <evntrace.h>

#include <cstdio>
#include <functional>
#include <thread>
#include <vector>

namespace gx {

namespace {

/* Microsoft-Windows-Kernel-Network */
const GUID kKernelNetworkProvider = {
    0x7dd42a49, 0x5329, 0x4832, {0x8d, 0xfd, 0x43, 0xd9, 0x79, 0x15, 0x3a, 0x88}};

/* 0x10 enables the IPv4 data events, 0x20 the IPv6 ones. */
constexpr ULONGLONG kKeywords = 0x10 | 0x20;

constexpr wchar_t kSessionName[] = L"GexoNet-KernelNetwork";

/* FILETIME ticks between 1601-01-01 and 1970-01-01, in seconds. */
constexpr int64_t kUnixEpochOffsetSeconds = 11644473600LL;

std::string Win32Error(const char* what, DWORD code) {
  char buf[256];
  std::snprintf(buf, sizeof(buf), "%s failed with Win32 error %lu", what,
                static_cast<unsigned long>(code));
  return std::string(buf);
}

}  // namespace

struct EtwConsumer::Impl {
  TRACEHANDLE session = 0;
  TRACEHANDLE trace = 0;
  std::vector<unsigned char> properties_buffer;
  std::thread pump;
  EtwConsumer* owner = nullptr;
  /* Set at start(); the ETW callback is a plain function, so it reaches the
   * object through this instead of touching private members. */
  std::function<void(const void*)> on_record;

  EVENT_TRACE_PROPERTIES* properties() {
    return reinterpret_cast<EVENT_TRACE_PROPERTIES*>(properties_buffer.data());
  }
};

namespace {

/* Builds a fresh EVENT_TRACE_PROPERTIES for the session name. The buffer must
 * outlive the call because LoggerNameOffset points inside it. */
void FillProperties(std::vector<unsigned char>* buffer, ULONG log_file_mode) {
  const size_t name_chars = (wcslen(kSessionName) + 1) * sizeof(wchar_t);
  buffer->assign(sizeof(EVENT_TRACE_PROPERTIES) + name_chars, 0);
  auto* p = reinterpret_cast<EVENT_TRACE_PROPERTIES*>(buffer->data());
  p->Wnode.BufferSize = static_cast<ULONG>(buffer->size());
  p->Wnode.Flags = WNODE_FLAG_TRACED_GUID;
  p->Wnode.ClientContext = 2; /* system time, so timestamps are FILETIME */
  p->LogFileMode = log_file_mode;
  p->BufferSize = 64; /* KB */
  p->MinimumBuffers = 8;
  p->MaximumBuffers = 64;
  p->FlushTimer = 1; /* seconds */
  p->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES);
}

void WINAPI EventRecordCallback(PEVENT_RECORD record) {
  if (!record || !record->UserContext) return;
  auto* impl = static_cast<EtwConsumer::Impl*>(record->UserContext);
  if (impl->on_record) impl->on_record(record);
}

}  // namespace

EtwConsumer::EtwConsumer() = default;

EtwConsumer::~EtwConsumer() { stop(); }

bool EtwConsumer::start(Callback cb, std::string* error) {
  if (running_.load()) return true;
  cb_ = std::move(cb);

  auto* impl = new Impl();
  impl->owner = this;
  impl->on_record = [this](const void* record) { handleRecord(record); };

  FillProperties(&impl->properties_buffer, EVENT_TRACE_REAL_TIME_MODE);
  ULONG rc = StartTraceW(&impl->session, kSessionName, impl->properties());
  if (rc == ERROR_ALREADY_EXISTS) {
    /* A previous run of this app left the session behind: reclaim it. */
    FillProperties(&impl->properties_buffer, EVENT_TRACE_REAL_TIME_MODE);
    ControlTraceW(0, kSessionName, impl->properties(), EVENT_TRACE_CONTROL_STOP);
    FillProperties(&impl->properties_buffer, EVENT_TRACE_REAL_TIME_MODE);
    rc = StartTraceW(&impl->session, kSessionName, impl->properties());
  }
  if (rc != ERROR_SUCCESS) {
    if (error) {
      *error = rc == ERROR_ACCESS_DENIED
                   ? std::string("starting the ETW session needs administrator rights")
                   : Win32Error("StartTrace", rc);
    }
    delete impl;
    return false;
  }

  rc = EnableTraceEx2(impl->session, &kKernelNetworkProvider,
                      EVENT_CONTROL_CODE_ENABLE_PROVIDER, TRACE_LEVEL_INFORMATION,
                      kKeywords, 0, 0, nullptr);
  if (rc != ERROR_SUCCESS) {
    if (error) *error = Win32Error("EnableTraceEx2", rc);
    FillProperties(&impl->properties_buffer, EVENT_TRACE_REAL_TIME_MODE);
    ControlTraceW(impl->session, kSessionName, impl->properties(), EVENT_TRACE_CONTROL_STOP);
    delete impl;
    return false;
  }

  EVENT_TRACE_LOGFILEW logfile = {};
  logfile.LoggerName = const_cast<LPWSTR>(kSessionName);
  logfile.ProcessTraceMode = PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD;
  logfile.EventRecordCallback = &EventRecordCallback;
  logfile.Context = impl;

  impl->trace = OpenTraceW(&logfile);
  if (impl->trace == INVALID_PROCESSTRACE_HANDLE) {
    if (error) *error = Win32Error("OpenTrace", GetLastError());
    FillProperties(&impl->properties_buffer, EVENT_TRACE_REAL_TIME_MODE);
    ControlTraceW(impl->session, kSessionName, impl->properties(), EVENT_TRACE_CONTROL_STOP);
    delete impl;
    return false;
  }

  impl_ = impl;
  running_.store(true);
  /* ProcessTrace blocks until CloseTrace is called from stop(). */
  impl->pump = std::thread([this, handle = impl->trace]() mutable {
    const ULONG code = ProcessTrace(&handle, 1, nullptr, nullptr);
    /* A deliberate stop closes the trace and this returns 0 with running_ clear.
     * Anything else means Windows ended the session under us. */
    if (running_.load() && code != ERROR_SUCCESS) ended_.store(true);
  });
  return true;
}

void EtwConsumer::handleRecord(const void* raw) {
  const auto* record = static_cast<const EVENT_RECORD*>(raw);
  const uint16_t id = record->EventHeader.EventDescriptor.Id;

  NetEvent event;
  const DecodeResult result = decodeNetEvent(
      id, static_cast<const uint8_t*>(record->UserData), record->UserDataLength, &event);
  if (result == DecodeResult::Empty) {
    ++stats_.skipped_empty;
    return;
  }
  if (result != DecodeResult::Ok) {
    if (result == DecodeResult::Malformed) ++stats_.decode_failures;
    return;
  }

  ++stats_.events;
  stats_.bytes += event.size;
  if (!cb_) return;

  /* ClientContext 2 gives FILETIME ticks; convert to unix seconds. */
  const int64_t ticks = record->EventHeader.TimeStamp.QuadPart;
  cb_(ticks / 10000000LL - kUnixEpochOffsetSeconds, event);
}

void EtwConsumer::stop() {
  if (!impl_) return;
  running_.store(false);

  CloseTrace(impl_->trace);
  if (impl_->pump.joinable()) impl_->pump.join();

  FillProperties(&impl_->properties_buffer, EVENT_TRACE_REAL_TIME_MODE);
  ControlTraceW(impl_->session, kSessionName, impl_->properties(),
                EVENT_TRACE_CONTROL_STOP);
  stats_.lost = impl_->properties()->EventsLost;

  delete impl_;
  impl_ = nullptr;
}

EtwStats EtwConsumer::stats() const {
  EtwStats copy = stats_;
  copy.ended = ended_.load();
  return copy;
}

}  // namespace gx

#else  /* !_WIN32 */

namespace gx {

struct EtwConsumer::Impl {};

EtwConsumer::EtwConsumer() = default;
EtwConsumer::~EtwConsumer() = default;

bool EtwConsumer::start(Callback cb, std::string* error) {
  cb_ = std::move(cb);
  if (error) *error = "the ETW consumer is Windows only";
  return false;
}

void EtwConsumer::stop() {}
EtwStats EtwConsumer::stats() const {
  EtwStats copy = stats_;
  copy.ended = ended_.load();
  return copy;
}

}  // namespace gx

#endif  /* _WIN32 */
