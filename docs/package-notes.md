# GexoNet: what you are installing, and how to take it off again

GexoNet measures how much internet each program on the machine uses, keeps that
history, warns or blocks when a budget is reached, and shows **live usage** in a
small window on the desktop: down and up right now, today's total, the peak in
the last thirty minutes with its window named, the last thirty minutes as
columns, and the program using the most. It says **Measurement stopped** when
Windows ends the tracing session it reads, and **Not recorded yet** when a write
has failed and the record is behind. The interface is in Arabic and English,
and the language button at the bottom of the left rail switches between them;
the choice is remembered.

## What you should see after installing

The dashboard opens, and live usage appears on the desktop with the figures
above. **Closing the dashboard window hides it; it does not quit the app.** The
live usage stays on screen and measurement carries on, which is the point of it.
To bring the dashboard back, start GexoNet again from the Start Menu: it finds the
window already running instead of starting a second meter. To stop everything,
use **Quit** at the bottom of the dashboard's rail: live usage closes with it.

## What the installer puts on the machine

- `C:\Program Files\GexoNet\` holds the app (`gexonet.exe`) and the native
  measuring core (`gexonet_core.dll`). Nothing else is installed: no driver, no
  Windows service, no browser extension.
- A Start Menu entry and, if you leave the box ticked, a desktop shortcut.
- One scheduled task named **GexoNet measurement service**. This is what starts
  the meter when you log in. It runs with the rights the measurement needs, so
  you are not asked for permission every time. You can see it in Task Scheduler
  under Task Scheduler Library; deleting it stops GexoNet starting at login and
  nothing else.
- Your history lives in `%LOCALAPPDATA%\GexoNet\` (one SQLite file), and the
  live usage window's size and position in `HKCU\Software\GexoNet`.

## Why it asks for administrator rights

Measuring per-program traffic uses a Windows kernel tracing session
(Microsoft-Windows-Kernel-Network), and Windows only lets an administrator start
one. The same is true for writing a Windows Firewall rule when you block a
program. That is the whole reason for the elevated start: without it there is
no per-program measurement at all, only a total.

The app itself does not request elevation in its own manifest. The installer
asks once, and the logon task **GexoNet measurement service** is what starts the
meter with those rights afterwards, so there is no prompt at every launch.

If you start `gexonet.exe` directly, or from the Start Menu entry, Windows does
not elevate it. The window then says so at the top, in the language you chose,
with a button that asks the logon task to start the meter properly and closes
the unelevated window. It never shows zeros as if they were measurements.

## How to remove it

Settings > Apps > GexoNet > Uninstall, or "Uninstall GexoNet" in the Start Menu
folder. The uninstaller:

1. deletes the scheduled task **GexoNet measurement service**;
2. removes every Windows Firewall rule the app wrote (they are all named
   `GexoNet-...` and grouped under `GexoNet`, so none is left behind);
3. deletes the program files and the shortcuts.

Your history is deliberately left in `%LOCALAPPDATA%\GexoNet\` in case you want
it. Delete that folder, and the `HKCU\Software\GexoNet` key, to remove every
trace.

## What is measured, and what only you can check

Measured automatically on every push, on a real Windows machine:

- per-program bytes against the adapter's own counter: 50,075,847 bytes
  attributed against 50,000,000 measured, 0.15% apart, 0 lost events, 0 decode
  failures, 3,745 events over 90.4 s;
- the firewall: a rule written for a harmless program, listed back from the
  firewall (1 rule), removed, listed again (0 rules), with the build failing if
  either listing disagrees;
- the database: 518,400 rows inserted in 235 ms, the per-program query in
  82.7 ms, the hourly series in 32.4 ms, a 9.5 MB file;
- the window in both languages, as images compared on every Linux run.

These three depend on your machine and your screen, so only you can check them.
Each takes under a minute:

1. **Fullscreen hiding.** Play a fullscreen video, then start a game in
   fullscreen. Live usage should disappear in both, and come back when you
   leave fullscreen, in the same place and the same size.
2. **It keeps measuring while hidden.** Note the total, watch a video in
   fullscreen for a few minutes, then leave fullscreen. The total should have
   grown by roughly the video's size.
3. **Blocking.** On the Access screen, block a program you can do without for a
   minute, then open Windows Defender Firewall with Advanced Security > Outbound
   Rules and look for `GexoNet-<id>-out`. The rule should be there, outbound
   only, for that one program. Switch it off again and the rule should be gone.
   "Remove all GexoNet rules" clears every rule the app ever wrote.

If any of the three behaves differently, that is a bug worth reporting, and the
numbers above say what the rest of the system was doing at the time.
