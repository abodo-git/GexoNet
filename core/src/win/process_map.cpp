#include "win/process_map.h"

#ifdef _WIN32

#include <windows.h>
#include <appmodel.h>
#include <tlhelp32.h>

#include <cstdio>
#include <vector>

namespace gx {

namespace {

std::string WideToUtf8(const wchar_t* w) {
  if (!w || !*w) return std::string();
  const int need = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
  if (need <= 1) return std::string();
  std::string out(static_cast<size_t>(need - 1), '\0');
  WideCharToMultiByte(CP_UTF8, 0, w, -1, out.data(), need, nullptr, nullptr);
  return out;
}

/* File description and company from the executable's version resource. */
void ReadVersionStrings(const std::wstring& path, std::string* description,
                        std::string* company) {
  DWORD ignored = 0;
  const DWORD size = GetFileVersionInfoSizeW(path.c_str(), &ignored);
  if (size == 0) return;
  std::vector<unsigned char> buf(size);
  if (!GetFileVersionInfoW(path.c_str(), 0, size, buf.data())) return;

  struct LANGANDCODEPAGE {
    WORD language;
    WORD code_page;
  } *translations = nullptr;
  UINT len = 0;
  if (!VerQueryValueW(buf.data(), L"\\VarFileInfo\\Translation",
                      reinterpret_cast<void**>(&translations), &len) ||
      len < sizeof(LANGANDCODEPAGE) || !translations) {
    return;
  }

  const auto query = [&](const wchar_t* field) -> std::string {
    wchar_t key[128];
    std::swprintf(key, 128, L"\\StringFileInfo\\%04x%04x\\%s", translations[0].language,
                  translations[0].code_page, field);
    wchar_t* value = nullptr;
    UINT value_len = 0;
    if (!VerQueryValueW(buf.data(), key, reinterpret_cast<void**>(&value), &value_len) ||
        !value || value_len == 0) {
      return std::string();
    }
    return WideToUtf8(value);
  };

  if (description) *description = query(L"FileDescription");
  if (company) *company = query(L"CompanyName");
}

}  // namespace

bool ProcessCreateTime(uint32_t pid, uint64_t* out) {
  if (!out) return false;
  HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (!h) return false;
  FILETIME created = {}, exited = {}, kernel = {}, user = {};
  const bool ok = GetProcessTimes(h, &created, &exited, &kernel, &user) != 0;
  CloseHandle(h);
  if (!ok) return false;
  *out = (static_cast<uint64_t>(created.dwHighDateTime) << 32) | created.dwLowDateTime;
  return true;
}

std::vector<uint32_t> ListProcessIds() {
  std::vector<uint32_t> pids;
  HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snapshot == INVALID_HANDLE_VALUE) return pids;
  PROCESSENTRY32W entry;
  entry.dwSize = sizeof(entry);
  if (Process32FirstW(snapshot, &entry)) {
    do {
      pids.push_back(static_cast<uint32_t>(entry.th32ProcessID));
    } while (Process32NextW(snapshot, &entry));
  }
  CloseHandle(snapshot);
  return pids;
}

bool queryProcess(uint32_t pid, ProcessInfo* out) {
  if (!out) return false;
  out->pid = pid;

  HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (!h) return false;

  FILETIME created = {}, exited = {}, kernel = {}, user = {};
  if (!GetProcessTimes(h, &created, &exited, &kernel, &user)) {
    CloseHandle(h);
    return false;
  }
  out->create_time = (static_cast<uint64_t>(created.dwHighDateTime) << 32) |
                     created.dwLowDateTime;

  DWORD session = 0;
  if (ProcessIdToSessionId(pid, &session)) out->is_service = session == 0;

  std::vector<wchar_t> path(32768);
  DWORD path_len = static_cast<DWORD>(path.size());
  if (!QueryFullProcessImageNameW(h, 0, path.data(), &path_len)) {
    CloseHandle(h);
    return false;
  }
  out->image_path = WideToUtf8(path.data());

  UINT32 package_len = 0;
  if (GetPackageFullName(h, &package_len, nullptr) == ERROR_INSUFFICIENT_BUFFER &&
      package_len > 0) {
    std::vector<wchar_t> package(package_len);
    if (GetPackageFullName(h, &package_len, package.data()) == ERROR_SUCCESS) {
      out->package_id = WideToUtf8(package.data());
    }
  }

  CloseHandle(h);

  std::wstring wide_path(path.data());
  ReadVersionStrings(wide_path, &out->display_name, &out->company);
  if (out->display_name.empty()) {
    const size_t slash = out->image_path.find_last_of("\\/");
    out->display_name =
        slash == std::string::npos ? out->image_path : out->image_path.substr(slash + 1);
  }
  return true;
}

}  // namespace gx

#else

namespace gx {
std::vector<uint32_t> ListProcessIds() { return std::vector<uint32_t>(); }
bool ProcessCreateTime(uint32_t, uint64_t*) { return false; }

bool queryProcess(uint32_t pid, ProcessInfo* out) {
  if (out) out->pid = pid;
  return false;
}
}  // namespace gx

#endif
