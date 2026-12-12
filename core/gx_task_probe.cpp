/* gx_task_probe: exercises the logon task the installer creates, because that
 * task is the only elevated way the meter starts.
 *
 *   gx_task_probe report <file>          write this process's elevation to a file
 *   gx_task_probe create <exe> <args>    create the task, at logon, highest
 *   gx_task_probe query                  print the task as Task Scheduler sees it
 *   gx_task_probe run                    ask the task to run now
 *   gx_task_probe delete                 delete the task
 *
 * The report command is what the task itself runs: if the process the task
 * starts is not elevated, the file says so and the run fails.
 */

#ifdef _WIN32

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr wchar_t kTaskName[] = L"GexoNet measurement service";

std::wstring Wide(const std::string& text) {
  if (text.empty()) return std::wstring();
  const int need = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
  if (need <= 1) return std::wstring();
  std::wstring out(static_cast<size_t>(need - 1), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, out.data(), need);
  return out;
}

bool Elevated() {
  HANDLE token = nullptr;
  if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
  TOKEN_ELEVATION elevation;
  DWORD size = sizeof(elevation);
  const BOOL ok = GetTokenInformation(token, TokenElevation, &elevation, size, &size);
  CloseHandle(token);
  return ok && elevation.TokenIsElevated != 0;
}

/* Runs schtasks with these arguments, inheriting the console so the CI log shows
 * exactly what Task Scheduler said. */
int Run(const std::wstring& arguments) {
  wchar_t directory[MAX_PATH] = {0};
  const UINT length = GetSystemDirectoryW(directory, MAX_PATH);
  const std::wstring schtasks =
      length ? std::wstring(directory, length) + L"\\schtasks.exe" : std::wstring(L"schtasks.exe");
  std::wstring command = L"\"" + schtasks + L"\" " + arguments;
  STARTUPINFOW startup;
  std::memset(&startup, 0, sizeof(startup));
  startup.cb = sizeof(startup);
  PROCESS_INFORMATION process;
  std::memset(&process, 0, sizeof(process));
  std::vector<wchar_t> mutable_command(command.begin(), command.end());
  mutable_command.push_back(L'\0');
  if (!CreateProcessW(nullptr, mutable_command.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr,
                      &startup, &process)) {
    std::printf("could not start schtasks (error %lu)\n", GetLastError());
    return -1;
  }
  WaitForSingleObject(process.hProcess, 30000);
  DWORD code = 1;
  GetExitCodeProcess(process.hProcess, &code);
  CloseHandle(process.hProcess);
  CloseHandle(process.hThread);
  return static_cast<int>(code);
}

}  // namespace

int main(int argc, char** argv) {
  const std::string command = argc > 1 ? argv[1] : "";

  if (command == "report") {
    /* With no path, the report lands next to this program. A scheduled task
     * starts with the system directory as its working directory and its command
     * line is re-parsed by Task Scheduler, so the fewer arguments it has to
     * carry, the fewer ways it can arrive wrong. */
    std::wstring path;
    if (argc > 2) {
      path = Wide(argv[2]);
    } else {
      wchar_t self[MAX_PATH] = {0};
      if (GetModuleFileNameW(nullptr, self, MAX_PATH) == 0) {
        std::printf("{\"report\":false}\n");
        return 1;
      }
      std::wstring full(self);
      const size_t slash = full.find_last_of(L"\\");
      path = (slash == std::wstring::npos ? std::wstring() : full.substr(0, slash + 1)) +
             L"gx_task_report.json";
    }
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
      std::printf("{\"report\":false}\n");
      return 1;
    }
    const std::string body =
        std::string("{\"elevated\":") + (Elevated() ? "true" : "false") + "}";
    DWORD written = 0;
    WriteFile(file, body.data(), static_cast<DWORD>(body.size()), &written, nullptr);
    CloseHandle(file);
    std::printf("{\"report\":true,\"elevated\":%s}\n", Elevated() ? "true" : "false");
    return 0;
  }

  if (command == "create" && argc > 3) {
    std::wstring target = Wide(argv[2]);
    std::wstring arguments;
    for (int i = 3; i < argc; ++i) {
      if (!arguments.empty()) arguments += L" ";
      arguments += Wide(argv[i]);
    }
    const std::wstring action = L"\"" + target + L"\" " + arguments;
    const int code = Run(L"/Create /TN \"" + std::wstring(kTaskName) +
                         L"\" /SC ONLOGON /RL HIGHEST /TR \"" + action + L"\" /F");
    std::printf("{\"created\":%s,\"exit\":%d}\n", code == 0 ? "true" : "false", code);
    return code == 0 ? 0 : 1;
  }

  if (command == "query") {
    const int code = Run(L"/Query /TN \"" + std::wstring(kTaskName) + L"\"");
    std::printf("{\"exists\":%s,\"exit\":%d}\n", code == 0 ? "true" : "false", code);
    return code == 0 ? 0 : 1;
  }

  if (command == "run") {
    const int code = Run(L"/Run /TN \"" + std::wstring(kTaskName) + L"\"");
    std::printf("{\"ran\":%s,\"exit\":%d}\n", code == 0 ? "true" : "false", code);
    return code == 0 ? 0 : 1;
  }

  if (command == "delete") {
    const int code = Run(L"/Delete /TN \"" + std::wstring(kTaskName) + L"\" /F");
    std::printf("{\"deleted\":%s,\"exit\":%d}\n", code == 0 ? "true" : "false", code);
    return code == 0 ? 0 : 1;
  }

  std::printf("usage: gx_task_probe report|create|query|run|delete ...\n");
  return 2;
}

#else

#include <cstdio>

int main() { std::printf("{\"error\":\"the logon task is Windows only\"}\n"); return 2; }

#endif
