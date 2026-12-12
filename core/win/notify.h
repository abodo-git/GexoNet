#ifndef GX_WIN_NOTIFY_H
#define GX_WIN_NOTIFY_H

#include <string>

namespace gx {

/* Shows a Windows notification: a tray balloon carrying a title and a line of
 * text. The dashboard is usually closed and the rectangle is small, so a budget
 * that fires has to reach the user where they are, which means the shell's own
 * notification area rather than a corner of our own window.
 *
 * Returns false with a reason when the shell would not take it, because a
 * notification that was never shown must not be reported as shown. */
bool ShowNotification(const std::string& title, const std::string& body, std::string* error);

}  // namespace gx

#endif
