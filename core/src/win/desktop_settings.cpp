#include "win/desktop_settings.h"

#ifdef _WIN32

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <string>

namespace gx {

namespace {

constexpr wchar_t kKey[] = L"Software\\GexoNet";

bool ReadInt(HKEY key, const wchar_t* name, int fallback, int* out) {
  DWORD value = 0;
  DWORD size = sizeof(value);
  DWORD type = 0;
  if (RegQueryValueExW(key, name, nullptr, &type, reinterpret_cast<LPBYTE>(&value), &size) !=
          ERROR_SUCCESS ||
      type != REG_DWORD) {
    *out = fallback;
    return false;
  }
  *out = static_cast<int>(value);
  return true;
}

void WriteInt(HKEY key, const wchar_t* name, int value) {
  const DWORD data = static_cast<DWORD>(value);
  RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&data), sizeof(data));
}

}  // namespace

bool LoadDesktopSettings(DesktopSettings* out, std::string* error) {
  if (!out) return false;
  HKEY key = nullptr;
  if (RegOpenKeyExW(HKEY_CURRENT_USER, kKey, 0, KEY_READ, &key) != ERROR_SUCCESS) {
    /* Nothing saved yet is not an error: the defaults are the answer. */
    return true;
  }
  int value = 0;
  ReadInt(key, L"always_on_top", out->always_on_top ? 1 : 0, &value);
  out->always_on_top = value != 0;
  ReadInt(key, L"on_desktop", out->on_desktop ? 1 : 0, &value);
  out->on_desktop = value != 0;
  ReadInt(key, L"click_through", out->click_through ? 1 : 0, &value);
  out->click_through = value != 0;
  ReadInt(key, L"hide_on_fullscreen", out->hide_on_fullscreen ? 1 : 0, &value);
  out->hide_on_fullscreen = value != 0;
  ReadInt(key, L"hotkey_mouse_back", out->hotkey_mouse_back ? 1 : 0, &value);
  out->hotkey_mouse_back = value != 0;
  ReadInt(key, L"hotkey_dashboard", out->hotkey_dashboard ? 1 : 0, &value);
  out->hotkey_dashboard = value != 0;
  ReadInt(key, L"stay_after_exit", out->stay_after_exit ? 1 : 0, &value);
  out->stay_after_exit = value != 0;
  ReadInt(key, L"rectangle_visible", out->rectangle_visible ? 1 : 0, &value);
  out->rectangle_visible = value != 0;
  RegCloseKey(key);
  return true;
}

bool SaveDesktopSettings(const DesktopSettings& settings, std::string* error) {
  HKEY key = nullptr;
  if (RegCreateKeyExW(HKEY_CURRENT_USER, kKey, 0, nullptr, 0, KEY_WRITE, nullptr, &key,
                      nullptr) != ERROR_SUCCESS) {
    if (error) *error = "could not open the settings key";
    return false;
  }
  WriteInt(key, L"always_on_top", settings.always_on_top ? 1 : 0);
  WriteInt(key, L"on_desktop", settings.on_desktop ? 1 : 0);
  WriteInt(key, L"click_through", settings.click_through ? 1 : 0);
  WriteInt(key, L"hide_on_fullscreen", settings.hide_on_fullscreen ? 1 : 0);
  WriteInt(key, L"hotkey_mouse_back", settings.hotkey_mouse_back ? 1 : 0);
  WriteInt(key, L"hotkey_dashboard", settings.hotkey_dashboard ? 1 : 0);
  WriteInt(key, L"stay_after_exit", settings.stay_after_exit ? 1 : 0);
  WriteInt(key, L"rectangle_visible", settings.rectangle_visible ? 1 : 0);
  RegCloseKey(key);
  return true;
}

}  // namespace gx

#else

#include <cstdio>
#include <cstdlib>
#include <string>

namespace gx {

bool LoadDesktopSettings(DesktopSettings*, std::string* error) {
  if (error) *error = "desktop settings are Windows only";
  return false;
}

bool SaveDesktopSettings(const DesktopSettings&, std::string* error) {
  if (error) *error = "desktop settings are Windows only";
  return false;
}

}  // namespace gx

#endif
