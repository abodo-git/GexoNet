#include "win/notify.h"

#ifdef _WIN32

#include <windows.h>
#include <shellapi.h>

#include <cstring>
#include <thread>

namespace gx {

namespace {

constexpr UINT kNotifyMessage = WM_APP + 1;
constexpr wchar_t kWindowClass[] = L"GexoNetNotifyWindow";

std::wstring Wide(const std::string& text) {
  if (text.empty()) return std::wstring();
  const int need = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
  if (need <= 1) return std::wstring();
  std::wstring out(static_cast<size_t>(need - 1), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, out.data(), need);
  return out;
}

LRESULT CALLBACK NotifyProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
  return DefWindowProcW(window, message, wparam, lparam);
}

/* One hidden window per process, so the tray icon has somewhere to live and the
 * balloon has a message target. */
HWND NotifyWindow() {
  static HWND window = nullptr;
  if (window) return window;

  WNDCLASSW existing;
  if (!GetClassInfoW(GetModuleHandleW(nullptr), kWindowClass, &existing)) {
    WNDCLASSW definition;
    std::memset(&definition, 0, sizeof(definition));
    definition.lpfnWndProc = NotifyProc;
    definition.hInstance = GetModuleHandleW(nullptr);
    definition.lpszClassName = kWindowClass;
    RegisterClassW(&definition);
  }
  window = CreateWindowExW(0, kWindowClass, L"GexoNet", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr,
                           GetModuleHandleW(nullptr), nullptr);
  return window;
}

NOTIFYICONDATAW MakeIcon(HWND window) {
  NOTIFYICONDATAW data;
  std::memset(&data, 0, sizeof(data));
  data.cbSize = sizeof(data);
  data.hWnd = window;
  data.uID = 1;
  data.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_INFO;
  data.uCallbackMessage = kNotifyMessage;
  data.hIcon = LoadIconW(nullptr, IDI_INFORMATION);
  wcscpy_s(data.szTip, L"GexoNet");
  return data;
}

}  // namespace

bool ShowNotification(const std::string& title, const std::string& body, std::string* error) {
  const HWND window = NotifyWindow();
  if (!window) {
    if (error) *error = "could not create the notification window";
    return false;
  }

  NOTIFYICONDATAW data = MakeIcon(window);
  const std::wstring wide_title = Wide(title);
  const std::wstring wide_body = Wide(body);
  wcsncpy_s(data.szInfoTitle, wide_title.c_str(), _TRUNCATE);
  wcsncpy_s(data.szInfo, wide_body.c_str(), _TRUNCATE);
  data.dwInfoFlags = NIIF_INFO;

  /* The icon exists only while the balloon does: a tray icon nobody asked for
   * would be a second surprise in a program that is supposed to be quiet. */
  if (!Shell_NotifyIconW(NIM_ADD, &data)) {
    if (error) *error = "the shell refused the notification icon";
    return false;
  }
  const BOOL shown = Shell_NotifyIconW(NIM_MODIFY, &data);
  /* Take the icon away from a separate thread: sleeping here would freeze the
   * caller, and the caller is the window that is drawing the rectangle. */
  std::thread([data]() {
    Sleep(6000);
    NOTIFYICONDATAW copy = data;
    Shell_NotifyIconW(NIM_DELETE, &copy);
  }).detach();
  if (!shown) {
    if (error) *error = "the shell accepted the icon but not the message";
    return false;
  }
  return true;
}

}  // namespace gx

#else

namespace gx {

bool ShowNotification(const std::string&, const std::string&, std::string* error) {
  if (error) *error = "notifications are Windows only";
  return false;
}

}  // namespace gx

#endif
