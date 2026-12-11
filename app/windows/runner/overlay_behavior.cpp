#include "overlay_behavior.h"

#include <algorithm>
#include <cwchar>

#include <shellapi.h>

namespace overlay {

namespace {

constexpr wchar_t kRegKey[] = L"Software\\GexoNet\\Widget";

int ReadInt(HKEY key, const wchar_t* name, int fallback) {
  DWORD value = 0;
  DWORD size = sizeof(value);
  DWORD type = 0;
  if (::RegQueryValueExW(key, name, nullptr, &type, reinterpret_cast<LPBYTE>(&value), &size) !=
          ERROR_SUCCESS ||
      type != REG_DWORD) {
    return fallback;
  }
  return static_cast<int>(value);
}

void WriteInt(HKEY key, const wchar_t* name, int value) {
  const DWORD data = static_cast<DWORD>(value);
  ::RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&data), sizeof(data));
}

BOOL CALLBACK CollectMonitor(HMONITOR monitor, HDC, LPRECT, LPARAM data) {
  auto* out = reinterpret_cast<std::vector<gx::MonitorRect>*>(data);
  MONITORINFO info = {};
  info.cbSize = sizeof(info);
  if (::GetMonitorInfoW(monitor, &info)) {
    gx::MonitorRect rect;
    rect.x = info.rcWork.left;
    rect.y = info.rcWork.top;
    rect.width = info.rcWork.right - info.rcWork.left;
    rect.height = info.rcWork.bottom - info.rcWork.top;
    if ((info.dwFlags & MONITORINFOF_PRIMARY) != 0) {
      out->insert(out->begin(), rect); /* primary first */
    } else {
      out->push_back(rect);
    }
  }
  return TRUE;
}

HWND FindDesktopWorkerW() {
  HWND progman = ::FindWindowW(L"Progman", nullptr);
  if (!progman) return nullptr;
  // Ask Progman to spawn the WorkerW that hosts the desktop icons.
  ::SendMessageTimeoutW(progman, 0x052C, 0, 0, SMTO_NORMAL, 1000, nullptr);

  HWND worker = nullptr;
  ::EnumWindows(
      [](HWND top, LPARAM data) -> BOOL {
        HWND shell = ::FindWindowExW(top, nullptr, L"SHELLDLL_DefView", nullptr);
        if (shell) {
          HWND candidate = ::FindWindowExW(nullptr, top, L"WorkerW", nullptr);
          if (candidate) {
            *reinterpret_cast<HWND*>(data) = candidate;
            return FALSE;
          }
        }
        return TRUE;
      },
      reinterpret_cast<LPARAM>(&worker));
  return worker;
}

}  // namespace

std::vector<gx::MonitorRect> QueryMonitorRects() {
  std::vector<gx::MonitorRect> rects;
  ::EnumDisplayMonitors(nullptr, nullptr, CollectMonitor, reinterpret_cast<LPARAM>(&rects));
  if (rects.empty()) {
    /* No monitor reported: fall back to the whole virtual screen so the widget
     * still has somewhere legal to be. */
    gx::MonitorRect fallback;
    fallback.width = ::GetSystemMetrics(SM_CXSCREEN);
    fallback.height = ::GetSystemMetrics(SM_CYSCREEN);
    rects.push_back(fallback);
  }
  return rects;
}

void ApplyFramelessStyles(HWND window) {
  LONG_PTR style = ::GetWindowLongPtrW(window, GWL_STYLE);
  style &= ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU);
  style |= WS_POPUP;
  ::SetWindowLongPtrW(window, GWL_STYLE, style);

  LONG_PTR ex = ::GetWindowLongPtrW(window, GWL_EXSTYLE);
  ex |= WS_EX_TOOLWINDOW; /* no taskbar button, no Alt-Tab entry */
  ::SetWindowLongPtrW(window, GWL_EXSTYLE, ex);
  ::SetWindowPos(window, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
}

void SetAlwaysOnTop(HWND window, bool on_top) {
  ::SetWindowPos(window, on_top ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

bool SetOnDesktop(HWND window, bool on_desktop) {
  if (!on_desktop) {
    ::SetParent(window, nullptr);
    return true;
  }
  HWND worker = FindDesktopWorkerW();
  if (!worker) return false;
  ::SetParent(window, worker);
  return true;
}

void SetClickThrough(HWND window, bool click_through) {
  LONG_PTR ex = ::GetWindowLongPtrW(window, GWL_EXSTYLE);
  if (click_through) {
    ex |= WS_EX_LAYERED | WS_EX_TRANSPARENT;
  } else {
    ex &= ~(WS_EX_LAYERED | WS_EX_TRANSPARENT);
  }
  ::SetWindowLongPtrW(window, GWL_EXSTYLE, ex);
  if (click_through) {
    /* Fully opaque but hit-test transparent: the pixels stay, the mouse does
     * not stop here. */
    ::SetLayeredWindowAttributes(window, 0, 255, LWA_ALPHA);
  }
  ::SetWindowPos(window, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
}

namespace {

/* True when the window belongs to this process or to another copy of this
 * executable, such as the dashboard that started the widget. */
bool BelongsToThisProgram(HWND window) {
  DWORD owner = 0;
  ::GetWindowThreadProcessId(window, &owner);
  if (owner == 0) return false;
  if (owner == ::GetCurrentProcessId()) return true;

  wchar_t self_path[MAX_PATH] = {0};
  if (::GetModuleFileNameW(nullptr, self_path, MAX_PATH) == 0) return false;

  HANDLE process = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, owner);
  if (!process) return false;
  wchar_t other_path[MAX_PATH] = {0};
  DWORD size = MAX_PATH;
  const BOOL ok = ::QueryFullProcessImageNameW(process, 0, other_path, &size);
  ::CloseHandle(process);
  if (!ok) return false;
  return _wcsicmp(self_path, other_path) == 0;
}

}  // namespace

bool FullscreenInFront(HWND self) {
  QUERY_USER_NOTIFICATION_STATE state = QUNS_ACCEPTS_NOTIFICATIONS;
  if (SUCCEEDED(::SHQueryUserNotificationState(&state))) {
    if (state == QUNS_RUNNING_D3D_FULL_SCREEN || state == QUNS_PRESENTATION_MODE) {
      return true;
    }
  }

  /* Borderless fullscreen: a foreground window that covers its whole monitor
   * and is not the shell, the desktop or anything of ours. */
  HWND foreground = ::GetForegroundWindow();
  if (!foreground || foreground == self) return false;

  /* Our own windows are never the reason to hide the rectangle. The dashboard is
   * a separate process from the widget, and a maximised dashboard covers its
   * monitor, which used to hide the widget because of itself. */
  if (BelongsToThisProgram(foreground)) return false;

  wchar_t cls[64] = {0};
  if (::GetClassNameW(foreground, cls, 64) == 0) return false;
  if (std::wcscmp(cls, L"Progman") == 0 || std::wcscmp(cls, L"WorkerW") == 0 ||
      std::wcscmp(cls, L"Shell_TrayWnd") == 0 || std::wcscmp(cls, L"Windows.UI.Core.CoreWindow") == 0) {
    return false;
  }

  MONITORINFO info = {};
  info.cbSize = sizeof(info);
  const HMONITOR monitor = ::MonitorFromWindow(foreground, MONITOR_DEFAULTTONEAREST);
  if (!monitor || !::GetMonitorInfoW(monitor, &info)) return false;

  RECT rect = {};
  if (!::GetWindowRect(foreground, &rect)) return false;

  return rect.left <= info.rcMonitor.left && rect.top <= info.rcMonitor.top &&
         rect.right >= info.rcMonitor.right && rect.bottom >= info.rcMonitor.bottom;
}

bool UpdateFullscreenVisibility(HWND window, bool hide_on_fullscreen, bool hidden_now) {
  if (!hide_on_fullscreen) {
    if (hidden_now) ::ShowWindow(window, SW_SHOWNOACTIVATE);
    return false;
  }
  const bool fullscreen = FullscreenInFront(window);
  if (fullscreen && !hidden_now) {
    /* Hide, never close: measurement carries on and the geometry is untouched. */
    ::ShowWindow(window, SW_HIDE);
    return true;
  }
  if (!fullscreen && hidden_now) {
    ::ShowWindow(window, SW_SHOWNOACTIVATE);
    return false;
  }
  return hidden_now;
}

bool LoadHideOnFullscreen() {
  HKEY key = nullptr;
  if (::RegOpenKeyExW(HKEY_CURRENT_USER, kRegKey, 0, KEY_READ, &key) != ERROR_SUCCESS) {
    return true; /* hiding is the default the user asked for */
  }
  const bool hide = ReadInt(key, L"hide_on_fullscreen", 1) != 0;
  ::RegCloseKey(key);
  return hide;
}

void SaveHideOnFullscreen(bool hide) {
  HKEY key = nullptr;
  if (::RegCreateKeyExW(HKEY_CURRENT_USER, kRegKey, 0, nullptr, 0, KEY_WRITE, nullptr, &key,
                        nullptr) != ERROR_SUCCESS) {
    return;
  }
  WriteInt(key, L"hide_on_fullscreen", hide ? 1 : 0);
  ::RegCloseKey(key);
}

gx::WidgetPlacement LoadPlacement(const std::vector<gx::MonitorRect>& monitors) {
  gx::WidgetPlacement saved;
  HKEY key = nullptr;
  if (::RegOpenKeyExW(HKEY_CURRENT_USER, kRegKey, 0, KEY_READ, &key) == ERROR_SUCCESS) {
    saved.x = ReadInt(key, L"x", saved.x);
    saved.y = ReadInt(key, L"y", saved.y);
    saved.width = ReadInt(key, L"width", saved.width);
    saved.height = ReadInt(key, L"height", saved.height);
    saved.always_on_top = ReadInt(key, L"always_on_top", saved.always_on_top ? 1 : 0) != 0;
    saved.on_desktop = ReadInt(key, L"on_desktop", 0) != 0;
    saved.click_through = ReadInt(key, L"click_through", 0) != 0;
    ::RegCloseKey(key);
  }
  return gx::WidgetGeometry::restore(saved, monitors);
}

void SavePlacement(const gx::WidgetPlacement& placement) {
  HKEY key = nullptr;
  if (::RegCreateKeyExW(HKEY_CURRENT_USER, kRegKey, 0, nullptr, 0, KEY_WRITE, nullptr, &key,
                        nullptr) != ERROR_SUCCESS) {
    return;
  }
  WriteInt(key, L"x", placement.x);
  WriteInt(key, L"y", placement.y);
  WriteInt(key, L"width", placement.width);
  WriteInt(key, L"height", placement.height);
  WriteInt(key, L"always_on_top", placement.always_on_top ? 1 : 0);
  WriteInt(key, L"on_desktop", placement.on_desktop ? 1 : 0);
  WriteInt(key, L"click_through", placement.click_through ? 1 : 0);
  ::RegCloseKey(key);
}

}  // namespace overlay
