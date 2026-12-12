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
#include <cstdlib>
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
    std::printf("usage: gx_window_probe <exe> [args...] [--lifecycle] "
                "[--expect-widget-after-close 0|1]\n");
    return 2;
  }

  /* The lifecycle mode: close the window and count what is left. A flag that
   * exists, a view that renders and a rectangle that appears are all compatible
   * with an app that keeps measuring after he closed it, which is what he
   * objected to. */
  bool lifecycle = false;
  int expect_widget_after_close = -1;
  /* Which act to drive: the same window messages the tray items send, so the
   * check exercises Exit and Stop rather than the X. */
  int action = 0;  // 0 = close the window, 1 = Exit, 2 = Stop monitoring and exit
  std::vector<std::string> app_args;
  for (int i = 1; i < argc; ++i) {
    const std::string arg(argv[i]);
    if (arg == "--lifecycle") {
      lifecycle = true;
    } else if (arg == "--expect-widget-after-close" && i + 1 < argc) {
      expect_widget_after_close = std::atoi(argv[++i]);
    } else if (arg == "--action" && i + 1 < argc) {
      const std::string which(argv[++i]);
      if (which == "exit") action = 1;
      if (which == "stop") action = 2;
    } else {
      app_args.push_back(arg);
    }
  }
  if (app_args.empty()) return 2;

  std::wstring command;
  {
    const std::string exe(app_args[0]);
    std::wstring wide(exe.begin(), exe.end());
    command = L"\"" + wide + L"\"";
    for (size_t i = 1; i < app_args.size(); ++i) {
      const std::string arg(app_args[i]);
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

  const int widget_before = widget;
  int widget_after_close = -1;
  int processes_after_close = -1;
  int close_sent = 0;

  if (lifecycle) {
    /* Close the dashboard the way the X does, then see what is left. */
    struct Finder {
      DWORD root;
      const std::vector<std::pair<DWORD, DWORD>>* parents;
      HWND dashboard;
    } finder{root, nullptr, nullptr};
    const auto parents = SnapshotParents();
    finder.parents = &parents;
    EnumWindows(
        [](HWND window, LPARAM param) -> BOOL {
          Finder* state = reinterpret_cast<Finder*>(param);
          if (!IsWindowVisible(window)) return TRUE;
          DWORD owner = 0;
          GetWindowThreadProcessId(window, &owner);
          if (!IsDescendant(owner, state->root, *state->parents)) return TRUE;
          const LONG style = GetWindowLongW(window, GWL_STYLE);
          /* The dashboard is the one with a caption; the rectangle has none. */
          if ((style & WS_CAPTION) == WS_CAPTION) {
            state->dashboard = window;
            return FALSE;
          }
          return TRUE;
        },
        reinterpret_cast<LPARAM>(&finder));
    if (finder.dashboard) {
      if (action == 0) {
        close_sent = PostMessageW(finder.dashboard, WM_CLOSE, 0, 0) ? 1 : 0;
      } else {
        /* WM_APP + 2 is the message the tray's Exit and Stop items send. */
        close_sent = PostMessageW(finder.dashboard, WM_APP + 2, static_cast<WPARAM>(action),
                                  0)
                         ? 1
                         : 0;
      }
    }
    for (int attempt = 0; attempt < 20; ++attempt) {
      Sleep(500);
      const auto now_parents = SnapshotParents();
      processes_after_close = 0;
      for (const auto& entry : now_parents) {
        if (IsDescendant(entry.first, root, now_parents)) ++processes_after_close;
      }
      int remaining = 0;
      struct Counter2 {
        DWORD root;
        const std::vector<std::pair<DWORD, DWORD>>* parents;
        int widget;
      } counter2{root, &now_parents, 0};
      EnumWindows(
          [](HWND window, LPARAM param) -> BOOL {
            Counter2* state = reinterpret_cast<Counter2*>(param);
            if (!IsWindowVisible(window)) return TRUE;
            DWORD owner = 0;
            GetWindowThreadProcessId(window, &owner);
            if (!IsDescendant(owner, state->root, *state->parents)) return TRUE;
            const LONG style = GetWindowLongW(window, GWL_STYLE);
            const LONG ex_style = GetWindowLongW(window, GWL_EXSTYLE);
            if ((style & WS_CAPTION) != WS_CAPTION && (ex_style & WS_EX_TOPMOST) != 0) {
              ++state->widget;
            }
            return TRUE;
          },
          reinterpret_cast<LPARAM>(&counter2));
      remaining = counter2.widget;
      widget_after_close = remaining;
      /* Stop as soon as the answer is settled: nothing left, or still there
       * after a second of grace. */
      if (remaining == 0 || attempt >= 3) break;
    }
  }

  /* Whatever the mode proved, leave nothing of ours running. */
  {
    const DWORD root_pid = process.dwProcessId;
    wchar_t kill[64];
    swprintf_s(kill, L"/PID %lu /T /F", root_pid);
    std::wstring cmd = L"taskkill.exe " + std::wstring(kill);
    STARTUPINFOW si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi;
    memset(&pi, 0, sizeof(pi));
    std::vector<wchar_t> mutable_kill(cmd.begin(), cmd.end());
    mutable_kill.push_back(L'\0');
    if (CreateProcessW(nullptr, mutable_kill.data(), nullptr, nullptr, FALSE,
                       CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
      WaitForSingleObject(pi.hProcess, 5000);
      CloseHandle(pi.hThread);
      CloseHandle(pi.hProcess);
    }
  }
  TerminateProcess(process.hProcess, 0);
  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);

  if (lifecycle) {
    std::printf("{\"processes\":%d,\"windows\":%d,\"widget\":%d,\"close_sent\":%d,"
                "\"widget_after_close\":%d,\"processes_after_close\":%d}\n",
                processes, windows, widget_before, close_sent, widget_after_close,
                processes_after_close);
    if (widget_before == 0 || !close_sent) return 1;
    if (expect_widget_after_close >= 0 && widget_after_close != expect_widget_after_close) {
      return 1;
    }
    return 0;
  }

  std::printf("{\"processes\":%d,\"windows\":%d,\"widget\":%d}\n", processes, windows, widget);
  return widget > 0 ? 0 : 1;
}

#else

#include <cstdio>

int main() { std::printf("{\"error\":\"window probing is Windows only\"}\n"); return 2; }

#endif
