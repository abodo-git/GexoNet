#ifndef RUNNER_OVERLAY_BEHAVIOR_H_
#define RUNNER_OVERLAY_BEHAVIOR_H_

#include <windows.h>

#include <vector>

#include "common/widget_geometry.h"

// The Windows side of the rectangle: frameless, always on top or on the
// desktop, click-through, and geometry that survives a restart.
//
// The decisions about where the widget may sit live in gx::WidgetGeometry,
// which is portable and tested. This file only asks Windows for the monitor
// list and applies the result, so a behaviour change is a style change here and
// a rule change there, never both in one place.
namespace overlay {

// Reads every monitor's work area in physical pixels, primary first.
std::vector<gx::MonitorRect> QueryMonitorRects();

// Strips the frame, keeps it out of the taskbar and out of Alt-Tab.
void ApplyFramelessStyles(HWND window);

// HWND_TOPMOST, or back to normal z-order.
void SetAlwaysOnTop(HWND window, bool on_top);

// Parents the window to the desktop's WorkerW host so it sits behind normal
// windows, the way desktop gadgets did. Passing false restores a normal window.
bool SetOnDesktop(HWND window, bool on_desktop);

// Makes clicks pass through to whatever is underneath.
void SetClickThrough(HWND window, bool click_through);

// Whether something fullscreen is in front, which is when the rectangle gets
// out of the way. Two checks, because Windows only announces one of them:
// SHQueryUserNotificationState reports exclusive Direct3D fullscreen and
// presentation mode, while the borderless fullscreen that most games and video
// players use is only visible as a foreground window covering its whole
// monitor.
bool FullscreenInFront(HWND self);

// Hides or shows without closing, so the measurement and the geometry survive.
// Returns the new hidden state.
bool UpdateFullscreenVisibility(HWND window, bool hide_on_fullscreen, bool hidden_now);

// Reads the setting, defaulting to hiding: the user asked for the rectangle to
// get out of the way of anything fullscreen.
bool LoadHideOnFullscreen();
void SaveHideOnFullscreen(bool hide);

// Geometry persistence: HKCU\Software\GexoNet\Widget. The settings table in the
// core owns user settings from M5; window state is kept where Windows keeps
// window state, and moves into the table when the settings screen exists.
gx::WidgetPlacement LoadPlacement(const std::vector<gx::MonitorRect>& monitors);
void SavePlacement(const gx::WidgetPlacement& placement);

}  // namespace overlay

#endif  // RUNNER_OVERLAY_BEHAVIOR_H_
