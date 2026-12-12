# The rectangle: the three things only he can see

Three behaviours are written, compiled and unit-tested but cannot be measured on a build machine with no desktop session. They are the first three things to check on a real machine, and each has one question attached.

## 1. Geometry across a restart

Move and resize the rectangle, close the app from the tray, start it again.

**Question:** does it come back in the same place, at the same size, on the same monitor?

The rules behind it are tested (`core/tests/test_widget_geometry.cpp`, seven cases): size clamps, a monitor that no longer exists sends it back to the primary, a partly offscreen widget keeps a grabbable corner. The storage is `HKCU\Software\GexoNet\Widget`.

## 2. Click-through

Turn click-through on, then click on the rectangle.

**Question:** does the click land on the window underneath, and does the rectangle ignore it?

It is a layered window with hit-test transparency at full opacity: the pixels stay, the mouse passes through.

## 3. Fullscreen

Play a fullscreen video, then a game. Then leave fullscreen.

**Question:** does the rectangle disappear in both, and come back afterwards in the same place?

Two checks run once a second. `SHQueryUserNotificationState` covers exclusive Direct3D fullscreen and presentation mode. Borderless fullscreen, which most games use, is caught by the second check: the foreground window covers its monitor and is not the shell or the desktop. It hides rather than closes, and the measurement keeps running while it is hidden, so the dashboard shows the traffic from those minutes.

Hiding is a setting and the default. If he would rather see the rectangle over a video, the setting turns it off.

## The two keys that undo the two ways this screen can strand him

Ignoring the mouse is the one setting that takes away the thing you would use to
change it back: the rectangle takes no clicks, and the switch that turns it off
lives in the dashboard, which he may have closed. So there are two keys, both
global, registered by the process that needs them:

- **Ctrl+Alt+L** (rectangle process) turns ignoring the mouse off, saves it, and
  brings the rectangle forward so he can grab it at once. It only ever turns it
  off; the switch is the way to turn it on.
- **Ctrl+Alt+G** (dashboard process) shows the dashboard again after it was
  closed. Closing the dashboard hides it and keeps measuring, so without a key
  the only way back was launching the app again.

Both are in the Rectangle screen's own words, not only here, because a key
nobody can find is the same as no key.

## One name per window

The rectangle and the dashboard were both called `gexonet`. Launching the app
while it runs brings the existing window forward by that name, and with two
windows sharing it that could be the rectangle, which is the least useful window
to raise when the rectangle is ignoring the mouse. The rectangle is now
`gexonet-rectangle`; the dashboard keeps `gexonet`.
