/* gx_window_probe: launches the app and counts the windows it actually puts on
 * screen, because a flag that exists and a view that renders are both
 * compatible with a rectangle nobody ever starts.
 *
 *   gx_window_probe <exe> [args...]
 *
 * Prints {"processes":n,"windows":n,"widget":n} where "widget" counts windows
 * that are topmost and have no caption, which is what the rectangle is.
 */

#ifdef _WIN32

#include <windows.h>
#include <tlhelp32.h>

#include <cstdio>
#include <string>
#include <vector>

namespace {

struct Found {
  int processes = 0;
  int windows = 0;
  int widget = 0;
  std::string detail;
};

bool IsDescendant(DWORD process_id, DWORD root_id, const std::vector<std::pair<DWORD, DWORD>>& parents) {
  DWORD current = process_id;
  for (int guard = 0; guard < 32; ++guard) {
    if (current == root_id) return true;
    DWORD parent = 0;
    for (const auto& entry : parents) {
      if (entry.first == current) {
        parent = entry.second;
        break;
      }
    }
    if (parent == 0 || parent == current) return false;
    current = parent;
  }
  return false;
}

std::vector<std::pair<DWORD, DWORD>> SnapshotParents() {
  std::vector<std::pair<DWORD, DWORD>> parents;
  HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snapshot == INVALID_HANDLE_VALUE) return parents;
  PROCESSENTRY32W entry;
  entry.dwSize = sizeof(entry);
  if (Process32FirstW(snapshot, &entry)) {
    do {
      parents.emplace_back(entry.th32ProcessID, entry.th32ParentProcessID);
    } while (Process32NextW(snapshot, &entry));
  }
  CloseHandle(snapshot);
  return parents;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    std::printf("usage: gx_window_probe <exe> [args...]\n");
    return 2;
  }

  std::wstring command;
  {
    const std::string exe(argv[1]);
    std::wstring wide(exe.begin(), exe.end());
    command = L"\"" + wide + L"\"";
    for (int i = 2; i < argc; ++i) {
      const std::string arg(argv[i]);
      command += L" " + std::wstring(arg.begin(), arg.end());
    }
  }

  STARTUPINFOW startup;
  memset(&startup, 0, sizeof(startup));
  startup.cb = sizeof(startup);
  PROCESS_INFORMATION process;
  memset(&process, 0, sizeof(process));
  std::vector<wchar_t> mutable_command(command.begin(), command.end());
  mutable_command.push_back(L'\0');
  if (!CreateProcessW(nullptr, mutable_command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr,
                      &startup, &process)) {
    std::printf("{\"error\":\"could not start the app (error %lu)\"}\n", GetLastError());
    return 1;
  }
  const DWORD root = process.dwProcessId;

  int windows = 0;
  int widget = 0;
  int processes = 0;
  /* Give the app time to open its windows and start the rectangle. */
  for (int attempt = 0; attempt < 40; ++attempt) {
    Sleep(500);
    const auto parents = SnapshotParents();
    windows = 0;
    widget = 0;
    processes = 0;
    for (const auto& entry : parents) {
      if (IsDescendant(entry.first, root, parents)) ++processes;
    }
    struct Counter {
      DWORD root;
      const std::vector<std::pair<DWORD, DWORD>>* parents;
      int windows;
      int widget;
    } counter{root, &parents, 0, 0};

    EnumWindows(
        [](HWND window, LPARAM param) -> BOOL {
          Counter* state = reinterpret_cast<Counter*>(param);
          if (!IsWindowVisible(window)) return TRUE;
          DWORD owner = 0;
          GetWindowThreadProcessId(window, &owner);
          if (!IsDescendant(owner, state->root, *state->parents)) return TRUE;
          ++state->windows;
          const LONG style = GetWindowLongW(window, GWL_STYLE);
          const LONG ex_style = GetWindowLongW(window, GWL_EXSTYLE);
          const bool frameless = (style & WS_CAPTION) != WS_CAPTION;
          const bool topmost = (ex_style & WS_EX_TOPMOST) != 0;
          if (frameless && topmost) ++state->widget;
          return TRUE;
        },
        reinterpret_cast<LPARAM>(&counter));
    windows = counter.windows;
    widget = counter.widget;
    if (widget > 0) break;
  }

  TerminateProcess(process.hProcess, 0);
  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);

  std::printf("{\"processes\":%d,\"windows\":%d,\"widget\":%d}\n", processes, windows, widget);
  return widget > 0 ? 0 : 1;
}

#else

#include <cstdio>

int main() { std::printf("{\"error\":\"window probing is Windows only\"}\n"); return 2; }

#endif
