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
  /* Whether the two keys could be registered. Not preferences: they are the
   * answer to "did the escape route exist", written by the process that tried
   * and read by the screen that mentions the keys. Default true so a machine
   * that has never written them does not claim a key is taken. */
  bool hotkey_mouse_back = true;
  bool hotkey_dashboard = true;
  /* What closing the window does. Off (the default) means closing stops the
   * meter and the rectangle; on means they keep running and Exit is the way to
   * stop them. */
  /* Whether the rectangle should be on screen at all. Off means hidden, not
   * gone: measurement carries on and the window can bring it back. */
  bool rectangle_visible = true;
  /* Whether any GexoNet window is on screen. The runner publishes it, the core
   * reads it to skip waking the window's isolate once a second to paint
   * nothing. It is not a user setting and no switch writes it. */
  bool ui_visible = true;
};

/* Reads them from HKCU\Software\GexoNet, where the rectangle's geometry also
 * lives. Missing values fall back to the defaults above. */
bool LoadDesktopSettings(DesktopSettings* out, std::string* error);
bool SaveDesktopSettings(const DesktopSettings& settings, std::string* error);

}  // namespace gx

#endif
