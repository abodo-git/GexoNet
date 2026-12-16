#ifndef RUNNER_NATIVE_CARD_H_
#define RUNNER_NATIVE_CARD_H_

#include <windows.h>

#include <string>

/* The rectangle, drawn natively.
 *
 * It used to be a second Flutter window in this process, which meant a second
 * engine, and a second engine in one process is not survivable: a window
 * changing visibility (a close that hides it, or a second launch raising the
 * dashboard) faulted flutter_windows.dll at 0xc0000005. The rectangle is a few
 * figures and a chart, so it does not need an engine at all: one engine for the
 * dashboard, one native window for the rectangle, same process.
 *
 * The figures come from where the Dart card read them. The dashboard publishes
 * its live reading into the setting the core owns, and this window asks the
 * core for that setting through the same C ABI, so there is still one
 * measurement session and two readers.
 */
namespace gxcard {

/* The window behaviour of the rectangle, shared by both shapes it can have:
 * the six-pixel width handles that stand in for a frame, the drag that saves
 * where it ended up, the one-second timer, and the paint. */
LRESULT CALLBACK BehaviourProc(HWND window, UINT message, WPARAM wparam,
                               LPARAM lparam);

/* The procedure the window had before this one was put on it, when the
 * rectangle is a Flutter window that this behaviour is subclassed onto.
 * Nullptr means there is nothing underneath: the native card's own window. */
void SetPreviousProc(WNDPROC previous);

/* Creates the rectangle natively, at the place and width it was last left at,
 * and returns its window. Returns nullptr and fills |error| when it cannot. */
HWND CreateNative(std::string* error);

/* One line per lifecycle step, in %TEMP%\gexonet-runner.log, which the build
 * check prints when a window does not come back. With two windows in one
 * process, a window that was hidden and a window that was destroyed look the
 * same from outside, and the log is what tells them apart without a guess. */
void Trace(const char* what);

}  // namespace gxcard

#endif  // RUNNER_NATIVE_CARD_H_
