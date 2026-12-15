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
global, and **both registered by the dashboard process** (not one each by the
process that uses them): the rectangle's process dies with the dashboard through
the job object, so the dashboard is always alive when a key is needed, and one
owner means one place that knows whether the key was really ours.

- **Ctrl+Alt+L** turns ignoring the mouse off, saves it, and brings the rectangle
  forward so he can grab it at once. It only ever turns it off; the switch is the
  way to turn it on. The rectangle picks the change up within a second, because
  both windows read the same saved setting.
- **Ctrl+Alt+G** shows the dashboard again after it was closed. Closing the
  dashboard hides it and keeps measuring, so without a key the only way back was
  launching the app again.

When another program already owns one of the keys, registration fails and the
failure is written to the desktop settings, so the Rectangle screen can say
"another program has this key" at the moment it is true. Neither key is
registered in the rectangle's own process (widget mode), where it would only be
able to act on itself.

Both are in the Rectangle screen's own words, not only here, because a key
nobody can find is the same as no key.

## One name per window

The rectangle and the dashboard were both called `gexonet`. Launching the app
while it runs brings the existing window forward by that name, and with two
windows sharing it that could be the rectangle, which is the least useful window
to raise when the rectangle is ignoring the mouse. The rectangle is now
`gexonet-rectangle`; the dashboard keeps `gexonet`.

## Hiding the rectangle

The rectangle can be off screen without stopping anything. Two ways in, one
switch back:

- The small close button on the card hides the rectangle and saves the choice.
- The Rectangle screen's first switch, "Show the rectangle", does the same and
  brings it back.

Hiding is not stopping. The dashboard owns the measurement, so the rectangle
process keeps running, the meter keeps counting, and the switch reads the saved
value rather than a default, so it cannot claim the rectangle is showing while
it is not. A hidden rectangle is not started at launch: the runner reads the
setting before it starts anything, so there is no flash of a rectangle nobody
asked for.

What is exercised in CI: the same native commands the button and the switch
send, driven by `gx_window_probe --visibility`, which names the window
(`gexonet-rectangle`) instead of counting topmost frameless windows, so a
hidden window, a window that was never started and a window moved to the
desktop layer are three separate answers. It also proves the meter's published
byte count still climbs while the rectangle is hidden, and that restoring
twice leaves exactly one rectangle. What is not exercised: the actual mouse
click on the button, and the switch's tap in a real session. Both send the
commands the probe sends.

## Exit is unconditional

Exit in the tray menu stops the meter, closes the dashboard and closes the
rectangle. There is no setting that changes what it means.

There used to be one: a switch called «إنهاء» يُبقي «الاستهلاك المباشر» يعمل
made Exit hide the window and leave the rectangle on screen. He asked for the
opposite in his own words - closing the app for good from the tray deletes the
rectangle - and a menu item whose name does not describe what it does is the
defect, so the switch was removed from the window rather than left hidden. The
window's own close button is unchanged and still only hides: closing a window
is not exiting a program.
