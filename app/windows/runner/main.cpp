#include <flutter/dart_project.h>
#include <flutter/flutter_view_controller.h>
#include <windows.h>
#include <shellapi.h>
#include <windowsx.h>

#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cwchar>
#include <cstring>
#include <vector>
#include <string>

#include "flutter_window.h"
#include "overlay_behavior.h"
#include "win/desktop_settings.h"
#include "win/firewall.h"
#include "utils.h"

/* Starts the rectangle as a second window in this process; defined below. */
bool StartWidgetWindow();

namespace {

/* The rectangle has no frame, so Windows has nothing to grab and the hit test is
 * the frame. Six pixels in from the left and right sides is the width handle:
 * the system draws the resize cursor there and runs the drag itself. The top and
 * bottom bands answer HTBORDER, which is a place that does nothing, because the
 * height follows the content and is not his to drag. Everywhere else stays a
 * client area, so the card's own close button and links keep their clicks
 * instead of turning the body into a title bar.
 *
 * Both edges work, so the side a person grabs is the side the edge is on,
 * whichever direction the window is reading in. */
constexpr int kWidthHandle = 6;
WNDPROC g_widget_previous_proc = nullptr;

bool ClickThroughOn(HWND window) {
  return (::GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TRANSPARENT) != 0;
}

gx::WidgetPlacement PlacementOfWindow(HWND window) {
  RECT rect = {};
  ::GetWindowRect(window, &rect);
  gx::WidgetPlacement p;
  p.x = rect.left;
  p.y = rect.top;
  p.width = rect.right - rect.left;
  p.height = rect.bottom - rect.top;
  return p;
}

/* Saves where it is and how wide it is, keeping the switches it was given: the
 * placement read back carries them, and a drag must not reset a preference. */
void SaveWindowPlacement(HWND window) {
  const std::vector<gx::MonitorRect> monitors = overlay::QueryMonitorRects();
  gx::WidgetPlacement saved = overlay::LoadPlacement(monitors);
  const gx::WidgetPlacement now = gx::WidgetGeometry::restore(PlacementOfWindow(window), monitors);
  saved.x = now.x;
  saved.y = now.y;
  saved.width = now.width;
  saved.height = now.height;
  overlay::SavePlacement(saved);
}

LRESULT CALLBACK WidgetWindowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
  switch (message) {
    case WM_NCHITTEST: {
      /* Ignoring the mouse is the one mode where the window must not answer at
       * all, or the width handle would take clicks it promised to pass on. */
      if (ClickThroughOn(window)) return HTTRANSPARENT;
      const POINT cursor{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
      RECT rect = {};
      ::GetWindowRect(window, &rect);
      if (cursor.y >= rect.top && cursor.y < rect.bottom) {
        if (std::abs(cursor.x - rect.left) <= kWidthHandle) return HTLEFT;
        if (std::abs(cursor.x - (rect.right - 1)) <= kWidthHandle) return HTRIGHT;
      }
      if (cursor.x >= rect.left && cursor.x < rect.right &&
          (std::abs(cursor.y - rect.top) <= kWidthHandle ||
           std::abs(cursor.y - (rect.bottom - 1)) <= kWidthHandle)) {
        return HTBORDER;
      }
      break;
    }
    case WM_SIZING: {
      RECT* proposed = reinterpret_cast<RECT*>(lparam);
      const int edge = static_cast<int>(wparam);
      if (edge != WMSZ_LEFT && edge != WMSZ_RIGHT) return TRUE;
      RECT current = {};
      ::GetWindowRect(window, &current);
      const std::vector<gx::MonitorRect> monitors = overlay::QueryMonitorRects();
      const gx::WidgetPlacement resized = gx::WidgetGeometry::resizeFromEdge(
          PlacementOfWindow(window),
          edge == WMSZ_LEFT ? gx::WidgetGeometry::WidthEdge::Left
                            : gx::WidgetGeometry::WidthEdge::Right,
          proposed->right - proposed->left, monitors);
      proposed->left = resized.x;
      proposed->right = resized.x + resized.width;
      /* The height is not part of the drag. */
      proposed->top = current.top;
      proposed->bottom = current.bottom;
      return TRUE;
    }
    case WM_EXITSIZEMOVE: {
      SaveWindowPlacement(window);
      break;
    }
    default:
      break;
  }
  return ::CallWindowProcW(g_widget_previous_proc, window, message, wparam, lparam);
}

}  // namespace

/* A line per lifecycle step, in a file the build check prints when a window
 * does not come back. Two windows in one process is exactly the shape where a
 * window that is hidden and a window that is destroyed look the same from
 * outside, and the log is what tells them apart without another guess. */
void TraceLog(const char* what) {
  wchar_t temp[MAX_PATH] = {0};
  if (::GetTempPathW(MAX_PATH, temp) == 0) return;
  std::wstring path(temp);
  path += L"gexonet-runner.log";
  FILE* file = nullptr;
  if (::_wfopen_s(&file, path.c_str(), L"a") != 0 || !file) return;
  std::fprintf(file, "%llu %s\n",
               static_cast<unsigned long long>(::GetTickCount64()), what);
  std::fclose(file);
}

namespace {

/* The rectangle's window and engine, when it is running in this process. Kept
 * for the life of the process: it is one window, and freeing it would leave a
 * dangling handle behind every caller that found it by name. */
FlutterWindow* g_widget_window = nullptr;


/* Which guard this process took: "global" when the machine-wide object could
 * be created, "local" when the privilege for one was not there. Recorded where
 * the build check can read it, because a guard nobody can observe is a claim
 * rather than a measurement. */
void RecordSingleInstanceScope(const wchar_t* scope) {
  HKEY key = nullptr;
  if (::RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\GexoNet", 0, nullptr, 0,
                        KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) {
    return;
  }
  ::RegSetValueExW(key, L"single_instance_guard", 0, REG_SZ,
                   reinterpret_cast<const BYTE*>(scope),
                   static_cast<DWORD>((wcslen(scope) + 1) * sizeof(wchar_t)));
  ::RegCloseKey(key);
}

}  // namespace

int APIENTRY wWinMain(_In_ HINSTANCE instance, _In_opt_ HINSTANCE prev,
                      _In_ wchar_t *command_line, _In_ int show_command) {
  // Attach to console when present (e.g., 'flutter run') or create a
  // new console when running with a debugger.
  if (!::AttachConsole(ATTACH_PARENT_PROCESS) && ::IsDebuggerPresent()) {
    CreateAndAttachConsole();
  }

  // Initialize COM, so that it is available for use in the library and/or
  // plugins.
  ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

  flutter::DartProject project(L"data");

  std::vector<std::string> command_line_arguments =
      GetCommandLineArguments();

  /* --widget runs the window as the rectangle: frameless, no taskbar entry,
   * geometry and mode restored from the last run. Without it the app is a
   * normal window, which is what the dashboard needs. */
  bool widget_mode = false;
  /* --no-widget exists for the build check that proves the rectangle is on
   * screen: with it, the check must fail. It is not a user setting. */
  bool start_widget = true;
  for (auto it = command_line_arguments.begin(); it != command_line_arguments.end();) {
    if (*it == "--widget") {
      widget_mode = true;
      it = command_line_arguments.erase(it);
    } else if (*it == "--no-widget") {
      start_widget = false;
      it = command_line_arguments.erase(it);
    } else {
      ++it;
    }
  }

  /* The uninstaller calls this so no firewall rule outlives the app. */
  bool revert_firewall = false;
  for (auto it = command_line_arguments.begin(); it != command_line_arguments.end();) {
    if (*it == "--revert-firewall") {
      revert_firewall = true;
      it = command_line_arguments.erase(it);
    } else {
      ++it;
    }
  }
  if (revert_firewall) {
    std::string error;
    const bool ok = gx::RemoveAllGexoNetRules(&error);
    std::printf("{\"revert\":%s,\"error\":\"%s\"}\n", ok ? "true" : "false", error.c_str());
    ::CoUninitialize();
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
  }

  /* --widget was consumed above to shape the window, and then it was gone: the
   * Dart side never saw it, so the rectangle's process drew the whole dashboard -
   * rail, tabs and all - inside the small window. The flag goes to Dart as well
   * now, because it is the only thing that says which of the two views to build. */
  if (widget_mode) command_line_arguments.push_back("--widget");
  project.set_dart_entrypoint_arguments(std::move(command_line_arguments));

  /* One meter at a time, machine-wide where possible: two sessions of the same
   * user (console and an RDP session, say) share one database, so a meter in
   * each session would write the same minutes twice and double every total.
   * A global object needs SeCreateGlobalPrivilege, which an ordinary user does
   * not always have, so the session-local object is the fallback: refusing to
   * start would be worse than the bug this closes. */
  HANDLE single = nullptr;
  bool already_running = false;
  /* Only the dashboard measures, so only the dashboard takes the guard: the
   * rectangle is a separate process that reads the published figures, and
   * letting it hold the object would stop the dashboard from starting. */
  if (!widget_mode) {
    single = ::CreateMutexW(nullptr, FALSE, L"Global\\GexoNetDashboard");
    bool used_global = single != nullptr;
    already_running = single != nullptr && ::GetLastError() == ERROR_ALREADY_EXISTS;
    if (!used_global) {
      /* The global object could not be created. It may still exist and belong to
       * a process of higher integrity, which is exactly when a second meter must
       * not start: only a missing object means there is no machine-wide guard to
       * honour. */
      HANDLE existing_global = ::OpenMutexW(SYNCHRONIZE, FALSE, L"Global\\GexoNetDashboard");
      if (existing_global != nullptr) {
        ::CloseHandle(existing_global);
        used_global = true;
        already_running = true;
      } else {
        single = ::CreateMutexW(nullptr, FALSE, L"Local\\GexoNetDashboard");
        already_running = single != nullptr && ::GetLastError() == ERROR_ALREADY_EXISTS;
      }
    }
    RecordSingleInstanceScope(used_global ? L"global" : L"local");
  }
  if (already_running) {
    TraceLog("second launch: the guard is taken, raising the running window");
    if (HWND existing = ::FindWindowW(nullptr, L"gexonet")) {
      ::ShowWindow(existing, SW_SHOW);
      ::SetForegroundWindow(existing);
    }
    ::CloseHandle(single);
    return EXIT_SUCCESS;
  }

  FlutterWindow window(project);
  Win32Window::Point origin(10, 10);
  Win32Window::Size size(1280, 720);

  gx::WidgetPlacement placement;
  std::vector<gx::MonitorRect> monitors;
  if (widget_mode) {
    monitors = overlay::QueryMonitorRects();
    placement = overlay::LoadPlacement(monitors);
    origin = Win32Window::Point(placement.x, placement.y);
    size = Win32Window::Size(placement.width, placement.height);
  }

  /* The rectangle and the dashboard were both called "gexonet", and relaunching
   * the app finds a window by that name to bring forward. With both named the
   * same it could raise the rectangle instead of the dashboard, which is no use
   * when the rectangle is ignoring the mouse. */
  if (!window.Create(widget_mode ? L"gexonet-rectangle" : L"gexonet", origin, size)) {
    return EXIT_FAILURE;
  }
  /* The rectangle is the product, so closing the dashboard hides it rather than
   * ending the app: measurement carries on and the rectangle stays on screen.
   * Quit is a button in the window, which ends the process and the rectangle
   * with it. */
  window.SetQuitOnClose(widget_mode);

  if (widget_mode) {
    HWND handle = window.GetHandle();
    overlay::ApplyFramelessStyles(handle);
    /* The hit test above becomes the frame the styles just removed. */
    g_widget_previous_proc = reinterpret_cast<WNDPROC>(::SetWindowLongPtrW(
        handle, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(WidgetWindowProc)));
    overlay::SetAlwaysOnTop(handle, placement.always_on_top);
    overlay::SetOnDesktop(handle, placement.on_desktop);
    overlay::SetClickThrough(handle, placement.click_through);
    /* A one second timer wakes the loop so the fullscreen check runs even when
     * nothing else is happening. */
    ::SetTimer(handle, 1, 1000, nullptr);
  }

  /* The rectangle is a second window in this process now, not a second copy of
   * the program: one entry in Task Manager, and nothing to outlive the
   * dashboard because there is no second process. */
  /* Read before starting anything, so a hidden rectangle never flashes on
   * screen at launch waiting for the first check a second later. */
  bool applied_visible = true;
  if (!widget_mode) {
    gx::DesktopSettings start_settings;
    std::string start_error;
    if (gx::LoadDesktopSettings(&start_settings, &start_error)) {
      applied_visible = start_settings.rectangle_visible;
    }
  }
  /* The rectangle's window and engine are created after the dashboard has
   * painted its first frame, not before the message loop starts. Creating a
   * second Flutter engine while the first is still coming up crashed inside
   * flutter_windows.dll on the first attempt; this gives the first engine its
   * first frame before the second exists, which is the difference the crash
   * report cannot tell us apart on its own. */
  bool widget_wanted = !widget_mode && start_widget && applied_visible;
  int loop_ticks = 0;

  /* Ctrl+Alt+L gives the rectangle its mouse back; Ctrl+Alt+G brings the
   * dashboard back after it was closed. Without the first, "ignore the mouse" is
   * a switch that can strand the rectangle: it takes no clicks, and the switch
   * that undoes it lives in a window he may have closed. Without the second that
   * window is only reachable by launching the app again. */
  const int kHotkeyMouseBack = 2;
  const int kHotkeyDashboard = 3;
  /* Both keys are registered by the dashboard, not one each: the rectangle's
   * process dies with the dashboard (job object), so the dashboard is always
   * alive when a key is needed, and one owner means one place that knows
   * whether the key was actually ours. */
  bool hotkey_mouse_back_ok = false;
  bool hotkey_dashboard_ok = false;
  if (!widget_mode) {
    hotkey_mouse_back_ok =
        ::RegisterHotKey(window.GetHandle(), kHotkeyMouseBack, MOD_CONTROL | MOD_ALT, 'L') != FALSE;
    hotkey_dashboard_ok =
        ::RegisterHotKey(window.GetHandle(), kHotkeyDashboard, MOD_CONTROL | MOD_ALT, 'G') != FALSE;
    /* Written down so the Rectangle screen can say "another program has this
     * key" at the moment it is true, instead of carrying a permanent warning
     * nobody reads. */
    gx::DesktopSettings hotkey_settings;
    std::string hotkey_error;
    if (gx::LoadDesktopSettings(&hotkey_settings, &hotkey_error)) {
      hotkey_settings.hotkey_mouse_back = hotkey_mouse_back_ok;
      hotkey_settings.hotkey_dashboard = hotkey_dashboard_ok;
      gx::SaveDesktopSettings(hotkey_settings, &hotkey_error);
    }
  }

  /* The tray. A program that can keep measuring after its window is closed owes
   * him a handle that is still visible when the window is not - otherwise the
   * only way to stop it is Task Manager, which is what he objected to. The icon
   * lives with the dashboard process, because the rectangle dies with it. */
  const UINT kTrayMessage = WM_APP + 1;
  const int kTrayOpen = 1;
  const int kTrayExit = 2;
  const int kTrayShowRectangle = 4;
  NOTIFYICONDATAW tray = {};
  bool tray_added = false;
  auto show_dashboard = [&window]() {
    ::ShowWindow(window.GetHandle(), SW_SHOW);
    ::SetForegroundWindow(window.GetHandle());
  };
  auto stop_everything = [&window]() {
    TraceLog("stopping everything");
    /* Destroying the dashboard ends the process, and the rectangle is in a job
     * object that ends with it: measurement and the rectangle both stop. */
    ::DestroyWindow(window.GetHandle());
  };
  /* Exit and Stop as named actions, so the tray items and the probe drive the
   * same code: a check that presses something else proves something else. */
  /* Exit always means everything stops: the meter, the dashboard and the
   * rectangle, which is in this process's job object. There used to be a setting
   * that made Exit only hide the window, and it made the word on the menu
   * untrue - the rectangle stayed on screen after a person had said exit. A
   * control whose name does not describe what it does is the defect; the
   * setting is gone rather than hidden. */
  auto do_exit = [&]() {
    TraceLog("exit asked");
    stop_everything();
  };
  auto do_stop = [&]() { stop_everything(); };
  /* The tray is a second way back to a hidden rectangle, next to the switch in
   * the window. It saves the choice as well as showing the window: the loop
   * hides the rectangle whenever the setting says hidden, so showing it
   * without saving would last under a second. */
  auto do_show_rectangle = [&]() {
    gx::DesktopSettings show_settings;
    std::string show_error;
    if (gx::LoadDesktopSettings(&show_settings, &show_error)) {
      show_settings.rectangle_visible = true;
      gx::SaveDesktopSettings(show_settings, &show_error);
    }
    if (HWND rectangle = ::FindWindowW(nullptr, L"gexonet-rectangle")) {
      ::ShowWindow(rectangle, SW_SHOW);
    } else {
      StartWidgetWindow();
    }
  };
  const UINT kGexoAction = WM_APP + 2;
  const WPARAM kActionExit = 1;
  const WPARAM kActionStop = 2;
  auto tray_menu = [&]() {
    HMENU menu = ::CreatePopupMenu();
    ::AppendMenuW(menu, MF_STRING, kTrayOpen, L"Open GexoNet");
    ::AppendMenuW(menu, MF_STRING, kTrayShowRectangle, L"Show rectangle");
    ::AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    ::AppendMenuW(menu, MF_STRING, kTrayExit, L"Exit");
    POINT cursor = {};
    ::GetCursorPos(&cursor);
    ::SetForegroundWindow(window.GetHandle());
    const int chosen = static_cast<int>(::TrackPopupMenu(
        menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, cursor.x, cursor.y, 0, window.GetHandle(),
        nullptr));
    ::DestroyMenu(menu);
    if (chosen == kTrayOpen) show_dashboard();
    if (chosen == kTrayShowRectangle) do_show_rectangle();
    if (chosen == kTrayExit) do_exit();
  };
  if (!widget_mode) {
    tray.cbSize = sizeof(tray);
    tray.hWnd = window.GetHandle();
    tray.uID = 1;
    tray.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    tray.uCallbackMessage = kTrayMessage;
    tray.hIcon = ::LoadIconW(nullptr, IDI_APPLICATION);
    wcscpy_s(tray.szTip, L"GexoNet");
    tray_added = ::Shell_NotifyIconW(NIM_ADD, &tray) != FALSE;
  }

  /* The rectangle can be hidden from the card's own close button and brought
   * back from the window, so the dashboard watches the setting and does the
   * showing, hiding and starting. Nothing here stops the meter. */
  ULONGLONG last_visible_check = 0;

  bool hidden_for_fullscreen = false;
  bool hide_on_fullscreen = widget_mode ? overlay::LoadHideOnFullscreen() : false;
  /* What is applied right now, so a setting changed from the dashboard can be
   * applied without restarting the rectangle. */
  bool applied_topmost = widget_mode && placement.always_on_top;
  bool applied_desktop = widget_mode && placement.on_desktop;
  bool applied_click_through = widget_mode && placement.click_through;
  /* What the core was last told about whether anything is on screen. */
  bool published_visible = true;
  ULONGLONG last_fullscreen_check = 0;

  ::MSG msg;
  TraceLog("the message loop starts");
  while (::GetMessage(&msg, nullptr, 0, 0)) {
    /* Closing the dashboard hides it; the app keeps measuring and the rectangle
     * stays where it is. */
    if (msg.message == WM_HOTKEY) {
      if (msg.wParam == kHotkeyMouseBack && !widget_mode) {
        gx::DesktopSettings settings;
        std::string settings_error;
        if (gx::LoadDesktopSettings(&settings, &settings_error)) {
          settings.click_through = false;
          /* Written back so the dashboard's switch and the rectangle both
           * agree; the rectangle reads this once a second. */
          gx::SaveDesktopSettings(settings, &settings_error);
          /* Bring the rectangle forward: he pressed the key to grab it. */
          if (HWND rectangle = ::FindWindowW(nullptr, L"gexonet-rectangle")) {
            ::SetForegroundWindow(rectangle);
          }
        }
      } else if (msg.wParam == kHotkeyDashboard && !widget_mode) {
        ::ShowWindow(window.GetHandle(), SW_SHOW);
        ::SetForegroundWindow(window.GetHandle());
      }
      continue;
    }
    if (!widget_mode && ::GetTickCount64() - last_visible_check >= 1000) {
      last_visible_check = ::GetTickCount64();
      /* Two seconds of the dashboard being up before the rectangle is made. */
      if (widget_wanted && ++loop_ticks >= 2 && g_widget_window == nullptr) {
        StartWidgetWindow();
      }
      gx::DesktopSettings visible_settings;
      std::string visible_error;
      if (gx::LoadDesktopSettings(&visible_settings, &visible_error) &&
          visible_settings.rectangle_visible != applied_visible) {
        applied_visible = visible_settings.rectangle_visible;
        if (applied_visible) {
          if (HWND rectangle = ::FindWindowW(nullptr, L"gexonet-rectangle")) {
            ::ShowWindow(rectangle, SW_SHOW);
          } else {
            StartWidgetWindow();
          }
        } else if (HWND rectangle = ::FindWindowW(nullptr, L"gexonet-rectangle")) {
          TraceLog("setting says hidden -> hiding the rectangle");
          ::ShowWindow(rectangle, SW_HIDE);
        }
      }
      /* Whether anything is on screen at all. The core skips waking the
       * window's isolate once a second while nothing is, and it reads this
       * value rather than being called: the runner knows about windows and the
       * core knows about timers, and a flag nothing reads is worse than no
       * flag. Written only when it changes, so the registry is not touched
       * every second. */
      const bool any_visible =
          ::IsWindowVisible(window.GetHandle()) != 0 ||
          ::IsWindowVisible(::FindWindowW(nullptr, L"gexonet-rectangle")) != 0;
      if (any_visible != published_visible) {
        published_visible = any_visible;
        gx::DesktopSettings publish_settings;
        std::string publish_error;
        if (gx::LoadDesktopSettings(&publish_settings, &publish_error)) {
          publish_settings.ui_visible = any_visible;
          gx::SaveDesktopSettings(publish_settings, &publish_error);
        }
      }
    }
    if (!widget_mode && msg.message == kGexoAction) {
      if (msg.wParam == kActionExit) do_exit();
      if (msg.wParam == kActionStop) do_stop();
      continue;
    }
    if (!widget_mode && msg.message == kTrayMessage && msg.hwnd == window.GetHandle()) {
      if (msg.lParam == WM_LBUTTONDBLCLK) show_dashboard();
      if (msg.lParam == WM_RBUTTONUP || msg.lParam == WM_CONTEXTMENU) tray_menu();
      continue;
    }
    if (!widget_mode && msg.message == WM_CLOSE && msg.hwnd == window.GetHandle()) {
      /* Closing the window is not Exit, and it never was: it hides the window
       * and measurement carries on, with the tray icon still there. Exit is the
       * separate act, and that is the one his setting governs. */
      TraceLog("dashboard close -> hide");
      ::ShowWindow(window.GetHandle(), SW_HIDE);
      continue;
    }
    if (widget_mode && ::GetTickCount64() - last_fullscreen_check >= 1000) {
      last_fullscreen_check = ::GetTickCount64();
      hidden_for_fullscreen = overlay::UpdateFullscreenVisibility(
          window.GetHandle(), hide_on_fullscreen, hidden_for_fullscreen);
      /* The dashboard writes these; the rectangle applies them as they change. */
      gx::DesktopSettings settings;
      std::string settings_error;
      if (gx::LoadDesktopSettings(&settings, &settings_error)) {
        if (settings.always_on_top != applied_topmost) {
          applied_topmost = settings.always_on_top;
          overlay::SetAlwaysOnTop(window.GetHandle(), applied_topmost);
        }
        if (settings.on_desktop != applied_desktop) {
          applied_desktop = settings.on_desktop;
          overlay::SetOnDesktop(window.GetHandle(), applied_desktop);
        }
        if (settings.click_through != applied_click_through) {
          applied_click_through = settings.click_through;
          overlay::SetClickThrough(window.GetHandle(), applied_click_through);
        }
        hide_on_fullscreen = settings.hide_on_fullscreen;
      }

      /* Remember the rectangle's place as it changes. Saving only at exit was
       * never enough: the widget is closed by the dashboard's job object, which
       * kills it without letting it run any last code, so a resized rectangle
       * forgot its size every time. */
      RECT now_rect = {};
      if (::GetWindowRect(window.GetHandle(), &now_rect)) {
        if (now_rect.left != placement.x || now_rect.top != placement.y ||
            now_rect.right - now_rect.left != placement.width ||
            now_rect.bottom - now_rect.top != placement.height) {
          placement.x = now_rect.left;
          placement.y = now_rect.top;
          placement.width = now_rect.right - now_rect.left;
          placement.height = now_rect.bottom - now_rect.top;
          overlay::SavePlacement(placement);
        }
      }
    }
    ::TranslateMessage(&msg);
    ::DispatchMessage(&msg);
  }

  if (widget_mode) {
    /* Remember where it ended up, so the next run opens in the same place. */
    RECT rect = {};
    if (::GetWindowRect(window.GetHandle(), &rect)) {
      placement.x = rect.left;
      placement.y = rect.top;
      placement.width = rect.right - rect.left;
      placement.height = rect.bottom - rect.top;
    }
    overlay::SavePlacement(placement);
  }

  TraceLog("the message loop ended");
  if (tray_added) {
    ::Shell_NotifyIconW(NIM_DELETE, &tray);
  }
  if (single) ::CloseHandle(single);
  ::CoUninitialize();
  return EXIT_SUCCESS;
}

/* Starts the rectangle: a second Flutter window in this process, running the
 * same program with the same flag the separate copy used to get.
 *
 * It used to be a second copy of the exe in a job object. That cost a whole
 * second entry in Task Manager and a second engine's memory for one small
 * window, which is what he objected to. There is nothing to kill on exit now:
 * the window and its engine belong to this process, so they end with it.
 *
 * Returns false when the window could not be created, so a caller can tell the
 * difference between "shown" and "asked for". */
bool StartWidgetWindow() {
  if (g_widget_window != nullptr) return true;
  TraceLog("creating the rectangle window");
  flutter::DartProject widget_project(L"data");
  widget_project.set_dart_entrypoint_arguments(std::vector<std::string>{"--widget"});

  auto* window = new FlutterWindow(widget_project);
  const std::vector<gx::MonitorRect> monitors = overlay::QueryMonitorRects();
  const gx::WidgetPlacement placement = overlay::LoadPlacement(monitors);
  if (!window->Create(L"gexonet-rectangle",
                      Win32Window::Point(placement.x, placement.y),
                      Win32Window::Size(placement.width, placement.height))) {
    delete window;
    return false;
  }
  /* Closing the rectangle is hiding it, never ending the program. */
  window->SetQuitOnClose(false);
  HWND handle = window->GetHandle();
  overlay::ApplyFramelessStyles(handle);
  /* The hit test that the styles just removed, on this window only. */
  g_widget_previous_proc = reinterpret_cast<WNDPROC>(::SetWindowLongPtrW(
      handle, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(WidgetWindowProc)));
  overlay::SetAlwaysOnTop(handle, placement.always_on_top);
  overlay::SetOnDesktop(handle, placement.on_desktop);
  overlay::SetClickThrough(handle, placement.click_through);
  /* The one-second timer the fullscreen check rides on. */
  ::SetTimer(handle, 1, 1000, nullptr);
  window->Show();
  g_widget_window = window;
  TraceLog("rectangle window shown");
  return true;
}
