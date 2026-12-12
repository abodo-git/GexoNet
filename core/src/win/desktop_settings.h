#ifndef GX_WIN_DESKTOP_SETTINGS_H
#define GX_WIN_DESKTOP_SETTINGS_H

#include <string>

namespace gx {

/* How the rectangle behaves on the desktop. He asked to choose between always on
 * top and sitting on the desktop, so these are settings a screen has to reach,
 * not constants in the code. */
struct DesktopSettings {
  bool always_on_top = true;
  bool on_desktop = false;
  bool click_through = false;
  bool hide_on_fullscreen = true;
};

/* Reads them from HKCU\Software\GexoNet, where the rectangle's geometry also
 * lives. Missing values fall back to the defaults above. */
bool LoadDesktopSettings(DesktopSettings* out, std::string* error);
bool SaveDesktopSettings(const DesktopSettings& settings, std::string* error);

}  // namespace gx

#endif
