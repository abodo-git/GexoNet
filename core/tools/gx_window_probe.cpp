/* gx_window_probe: launches the app and counts the windows it actually puts on
 * screen, because a flag that exists and a view that renders are both
 * compatible with a rectangle nobody ever starts.
 *
 *   gx_window_probe <exe> [args...]
 *
 * Prints {"processes":n,"windows":n,"widget":n} where "widget" counts windows
 * that are topmost and have no caption, which is what the rectangle is.
 */

#ifdef _WIN32

#include <windows.h>
#include <tlhelp32.h>

/* The flag that asks a window to paint itself into a bitmap. It is in the
 * Windows 8.1 SDK and later; the value is fixed by the API, so defining it for
 * an older header changes nothing about the call. */
#ifndef PW_RENDERFULLCONTENT
#define PW_RENDERFULLCONTENT 0x00000002
#endif

#include "common/json_field.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

struct Found {
  int processes = 0;
  int windows = 0;
  int widget = 0;
  std::string detail;
};

bool IsDescendant(DWORD process_id, DWORD root_id, const std::vector<std::pair<DWORD, DWORD>>& parents) {
  DWORD current = process_id;
  for (int guard = 0; guard < 32; ++guard) {
    if (current == root_id) return true;
    DWORD parent = 0;
    for (const auto& entry : parents) {
      if (entry.first == current) {
        parent = entry.second;
        break;
      }
    }
    if (parent == 0 || parent == current) return false;
    current = parent;
  }
  return false;
}

std::vector<std::pair<DWORD, DWORD>> SnapshotParents() {
  std::vector<std::pair<DWORD, DWORD>> parents;
  HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snapshot == INVALID_HANDLE_VALUE) return parents;
  PROCESSENTRY32W entry;
  entry.dwSize = sizeof(entry);
  if (Process32FirstW(snapshot, &entry)) {
    do {
      parents.emplace_back(entry.th32ProcessID, entry.th32ParentProcessID);
    } while (Process32NextW(snapshot, &entry));
  }
  CloseHandle(snapshot);
  return parents;
}


/* Counting visible topmost frameless windows cannot tell a rectangle that is
 * hidden from one that was never started, and it cannot tell either from a
 * rectangle switched to the desktop layer instead of always-on-top. The
 * visibility check names the window instead, and reports the three states
 * separately. */
struct RectWindows {
  int exists = 0;
  int visible = 0;
  int hidden = 0;
};

RectWindows RectangleWindows(DWORD root) {
  const auto parents = SnapshotParents();
  struct Ctx {
    DWORD root;
    const std::vector<std::pair<DWORD, DWORD>>* parents;
    RectWindows found;
  } ctx{root, &parents, RectWindows{}};
  EnumWindows(
      [](HWND window, LPARAM param) -> BOOL {
        Ctx* state = reinterpret_cast<Ctx*>(param);
        wchar_t title[64] = {0};
        if (::GetWindowTextW(window, title, 64) <= 0) return TRUE;
        if (std::wstring(title) != L"gexonet-rectangle") return TRUE;
        DWORD owner = 0;
        ::GetWindowThreadProcessId(window, &owner);
        if (!IsDescendant(owner, state->root, *state->parents)) return TRUE;
        ++state->found.exists;
        if (::IsWindowVisible(window)) {
          ++state->found.visible;
        } else {
          ++state->found.hidden;
        }
        return TRUE;
      },
      reinterpret_cast<LPARAM>(&ctx));
  return ctx.found;
}

int CountProcesses(DWORD root) {
  const auto parents = SnapshotParents();
  int count = 0;
  for (const auto& entry : parents) {
    if (IsDescendant(entry.first, root, parents)) ++count;
  }
  return count;
}

/* Calls the core the way the app does, from the DLL beside the exe, so the
 * probe exercises the very commands the close button and the switch send
 * instead of imitating their effect. */
/* A photograph of a window, for the checks that have to look at what it drew.
 *
 * A count of windows says a window exists; it says nothing about whether
 * anything was painted into it. PrintWindow asks the window to paint itself
 * into a bitmap, which is what a composited window needs. A blank image is the
 * failure that looks like success, so the result carries how many distinct
 * colours came back and which route produced them, and a blank print is
 * retried by copying the screen where the window is.
 */
int DistinctColours(const unsigned char* bits, int width, int height) {
  unsigned int seen[64];
  int count = 0;
  for (int y = 0; y < height; y += 5) {
    const unsigned char* row = bits + static_cast<size_t>(y) * width * 4;
    for (int x = 0; x < width; x += 5) {
      const unsigned char* pixel = row + static_cast<size_t>(x) * 4;
      const unsigned int key = (static_cast<unsigned int>(pixel[0]) << 16) |
                               (static_cast<unsigned int>(pixel[1]) << 8) |
                               static_cast<unsigned int>(pixel[2]);
      bool known = false;
      for (int i = 0; i < count; ++i) {
        if (seen[i] == key) { known = true; break; }
      }
      if (!known) {
        /* count saturates at the array's size. It used to keep growing while
         * only the WRITE was capped, so the lookup above ran past the end of
         * `seen` and read the stack beyond it - which is the access violation
         * that killed the probe on the English banner frame five times, always
         * on the frame with the most colours on it (the amber band, its words,
         * and the card behind them). The instrument said "blit returned true,
         * counting colours" and then nothing, which is exactly where this is. */
        if (count < 64) {
          seen[count] = key;
          ++count;
        }
      }
    }
  }
  return count;
}

bool WriteBmp(const std::string& path, const unsigned char* rgba, int width, int height) {
  const int row_bytes = ((width * 3) + 3) & ~3;
  const int image_size = row_bytes * height;
  BITMAPFILEHEADER file_header;
  memset(&file_header, 0, sizeof(file_header));
  file_header.bfType = 0x4D42;
  file_header.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
  file_header.bfSize = file_header.bfOffBits + image_size;
  BITMAPINFOHEADER header;
  memset(&header, 0, sizeof(header));
  header.biSize = sizeof(header);
  header.biWidth = width;
  header.biHeight = height;
  header.biPlanes = 1;
  header.biBitCount = 24;
  header.biCompression = BI_RGB;
  header.biSizeImage = image_size;
  FILE* file = nullptr;
  if (::fopen_s(&file, path.c_str(), "wb") != 0 || file == nullptr) return false;
  std::fwrite(&file_header, sizeof(file_header), 1, file);
  std::fwrite(&header, sizeof(header), 1, file);
  std::vector<unsigned char> row(static_cast<size_t>(row_bytes), 0);
  for (int y = height - 1; y >= 0; --y) {
    const unsigned char* source = rgba + static_cast<size_t>(y) * width * 4;
    for (int x = 0; x < width; ++x) {
      row[static_cast<size_t>(x) * 3 + 0] = source[static_cast<size_t>(x) * 4 + 0];
      row[static_cast<size_t>(x) * 3 + 1] = source[static_cast<size_t>(x) * 4 + 1];
      row[static_cast<size_t>(x) * 3 + 2] = source[static_cast<size_t>(x) * 4 + 2];
    }
    std::fwrite(row.data(), row.size(), 1, file);
  }
  std::fclose(file);
  return true;
}

/* A screen capture reads pixels, so it is only worth something when the window
 * is the thing at those pixels. This proves that before anything is trusted, and
 * returns an empty string only when every part holds: the window is visible, it
 * is topmost, it is the size the card is meant to be, it lies wholly on the
 * desktop, and the window that owns each of five points inside the rectangle is
 * this window and not something drawn in front of it. */
std::string UnobscuredProblem(HWND window, const RECT& rect) {
  char problem[256];
  if (!::IsWindowVisible(window)) return "the window is not visible";
  const LONG_PTR extended = ::GetWindowLongPtrW(window, GWL_EXSTYLE);
  if ((extended & WS_EX_TOPMOST) == 0) return "the window is not topmost";
  const int width = rect.right - rect.left;
  const int height = rect.bottom - rect.top;
  if (width != 320 || height != 190) {
    std::snprintf(problem, sizeof(problem),
                  "the window is %dx%d, not the 320x190 the card is", width, height);
    return problem;
  }
  const int left = ::GetSystemMetrics(SM_XVIRTUALSCREEN);
  const int top = ::GetSystemMetrics(SM_YVIRTUALSCREEN);
  const int right = left + ::GetSystemMetrics(SM_CXVIRTUALSCREEN);
  const int bottom = top + ::GetSystemMetrics(SM_CYVIRTUALSCREEN);
  if (rect.left < left || rect.top < top || rect.right > right || rect.bottom > bottom) {
    std::snprintf(problem, sizeof(problem),
                  "the window at %ld,%ld %ldx%ld is not wholly on the desktop",
                  static_cast<long>(rect.left), static_cast<long>(rect.top),
                  static_cast<long>(width), static_cast<long>(height));
    return problem;
  }
  const POINT probes[5] = {
      {rect.left + width / 2, rect.top + height / 2},
      {rect.left + width / 4, rect.top + height / 4},
      {rect.right - width / 4, rect.top + height / 4},
      {rect.left + width / 4, rect.bottom - height / 4},
      {rect.right - width / 4, rect.bottom - height / 4},
  };
  for (const POINT& probe : probes) {
    HWND owner = ::WindowFromPoint(probe);
    if (owner != nullptr) owner = ::GetAncestor(owner, GA_ROOT);
    if (owner != window) {
      std::snprintf(problem, sizeof(problem),
                    "the window at %ld,%ld is not this card", static_cast<long>(probe.x),
                    static_cast<long>(probe.y));
      return problem;
    }
  }
  return std::string();
}

/* Returns true when a picture was written. The JSON in |detail| says where,
 * how big, which route painted it and how many distinct colours it holds, so a
 * blank window is reported as blank rather than as a success. */
bool CaptureWindow(HWND window, const std::string& path, std::string* detail) {
  std::fprintf(stderr, "capture: reading the rectangle\n");
  std::fflush(stderr);
  RECT rect = {};
  if (!::GetWindowRect(window, &rect)) {
    *detail = "{\"capture\":\"failed\",\"reason\":\"the window has no rectangle\"}";
    return false;
  }
  const int width = rect.right - rect.left;
  const int height = rect.bottom - rect.top;
  if (width <= 0 || height <= 0) {
    *detail = "{\"capture\":\"failed\",\"reason\":\"the window has no size\"}";
    return false;
  }

  BITMAPINFO info;
  memset(&info, 0, sizeof(info));
  info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = width;
  info.bmiHeader.biHeight = -height; /* top-down: row 0 is the top of the window */
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  info.bmiHeader.biCompression = BI_RGB;

  HDC screen = ::GetDC(nullptr);
  HDC memory = ::CreateCompatibleDC(screen);
  void* bits = nullptr;
  HBITMAP bitmap = ::CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
  if (bitmap == nullptr || bits == nullptr) {
    ::DeleteDC(memory);
    ::ReleaseDC(nullptr, screen);
    *detail = "{\"capture\":\"failed\",\"reason\":\"no bitmap\"}";
    return false;
  }
  HGDIOBJ previous = ::SelectObject(memory, bitmap);
  /* Screen first: it reads pixels and never runs another process's code.
   * PrintWindow does the opposite - it sends WM_PRINTCLIENT to the target, so the
   * target's paint handler runs HERE, in the probe's own process and thread, with
   * another process's DirectWrite factory, fonts and brushes. On 16 Dec that took
   * the probe down with an access violation (0xC0000005) while photographing the
   * banner. It stays only as a last resort, for a window a screen capture cannot
   * trust, and it says so when it runs. */
  std::fprintf(stderr, "capture: proving the window is at those pixels\n");
  std::fflush(stderr);
  const std::string problem = UnobscuredProblem(window, rect);
  std::fprintf(stderr, "capture: proof done (%s)\n",
               problem.empty() ? "unobscured" : problem.c_str());
  std::fflush(stderr);
  int colours = 0;
  const char* route = "screen";
  bool captured = false;
  if (problem.empty()) {
    /* Two markers, not one: the crash on 16 Dec sat between the unobscured proof
     * and the pixel read, and that gap held two calls. Splitting it costs one
     * line and saves a run. The flush is there for a different reason - GDI
     * batches, and reading the DIB without it can return the previous frame. */
    std::fprintf(stderr, "capture: blitting %dx%d from %ld,%ld\n", width, height,
                 static_cast<long>(rect.left), static_cast<long>(rect.top));
    std::fflush(stderr);
    captured = ::BitBlt(memory, 0, 0, width, height, screen, rect.left, rect.top, SRCCOPY) != FALSE;
    ::GdiFlush();
    std::fprintf(stderr, "capture: blit returned %s, counting colours\n",
                 captured ? "true" : "false");
    std::fflush(stderr);
    colours = DistinctColours(static_cast<const unsigned char*>(bits), width, height);
    std::fprintf(stderr, "capture: %d colours\n", colours);
    std::fflush(stderr);
    /* Fewer than two colours is a blank rectangle, not a picture of the card. */
    if (!captured || colours < 2) {
      *detail = "{\"capture\":\"failed\",\"route\":\"screen\",\"reason\":\"the screen "
                "capture came back blank\"}";
      ::SelectObject(memory, previous);
      ::DeleteObject(bitmap);
      ::DeleteDC(memory);
      ::ReleaseDC(nullptr, screen);
      return false;
    }
  } else {
    std::fprintf(stderr,
                 "capture: screen route refused (%s); falling back to PrintWindow, which runs "
                 "the app's paint code in this process\n",
                 problem.c_str());
    captured = ::PrintWindow(window, memory, PW_RENDERFULLCONTENT) != FALSE;
    colours = DistinctColours(static_cast<const unsigned char*>(bits), width, height);
    route = "printwindow";
    if (!captured || colours < 2) {
      char failed[512];
      std::snprintf(failed, sizeof(failed),
                    "{\"capture\":\"failed\",\"route\":\"printwindow\",\"unobscured\":false,"
                    "\"problem\":\"%s\",\"reason\":\"neither route produced a picture of the "
                    "card\"}",
                    problem.c_str());
      *detail = failed;
      ::SelectObject(memory, previous);
      ::DeleteObject(bitmap);
      ::DeleteDC(memory);
      ::ReleaseDC(nullptr, screen);
      return false;
    }
  }
  std::fprintf(stderr, "capture: pixels read, writing %s\n", path.c_str());
  std::fflush(stderr);
  ::GdiFlush();
  const bool written =
      WriteBmp(path, static_cast<const unsigned char*>(bits), width, height);
  ::SelectObject(memory, previous);
  ::DeleteObject(bitmap);
  ::DeleteDC(memory);
  ::ReleaseDC(nullptr, screen);

  char buffer[768];
  std::snprintf(buffer, sizeof(buffer),
                "{\"capture\":\"%s\",\"width\":%d,\"height\":%d,\"route\":\"%s\","
                "\"unobscured\":%s,\"colours\":%d,\"written\":%s}",
                path.c_str(), width, height, route, problem.empty() ? "true" : "false", colours,
                written ? "true" : "false");
  *detail = buffer;
  return written && colours >= 2;
}

struct CoreCall {
  HMODULE lib = nullptr;
  char* (*request)(const char*, const char*) = nullptr;
  char* (*query)(const char*, const char*) = nullptr;
  void (*release)(char*) = nullptr;

  bool Open(const std::string& exe) {
    std::wstring path(exe.begin(), exe.end());
    const size_t slash = path.find_last_of(L"\\/");
    if (slash != std::wstring::npos) path = path.substr(0, slash + 1);
    path += L"gexonet_core.dll";
    lib = ::LoadLibraryW(path.c_str());
    if (!lib) return false;
    request = reinterpret_cast<char* (*)(const char*, const char*)>(
        ::GetProcAddress(lib, "gexonet_request"));
    query = reinterpret_cast<char* (*)(const char*, const char*)>(
        ::GetProcAddress(lib, "gexonet_query"));
    release = reinterpret_cast<void (*)(char*)>(::GetProcAddress(lib, "gexonet_free_string"));
    return request != nullptr && query != nullptr;
  }

  std::string Call(const char* method, const char* params) {
    if (!request) return std::string();
    char* reply = request(method, params);
    if (!reply) return std::string();
    std::string text(reply);
    if (release) release(reply);
    return text;
  }

  /* Queries go through their own export, which is the one the screen uses. */
  std::string Ask(const char* method, const char* params) {
    if (!query) return std::string();
    char* reply = query(method, params);
    if (!reply) return std::string();
    std::string text(reply);
    if (release) release(reply);
    return text;
  }
};

}  // namespace


/* Hide, check, restore twice, check: the three states the old counter could not
 * tell apart, plus whether the meter kept measuring while nothing was on
 * screen, plus whether a second restore leaves a second rectangle. */
int RunVisibility(DWORD root, const std::string& exe, std::string* out) {
  CoreCall core;
  const bool core_loaded = core.Open(exe);

  const RectWindows shown = RectangleWindows(root);
  const int processes_before = CountProcesses(root);

  /* What the card's close button sends. */
  const std::string hide = core.Call("widget.hide_self", "{}");
  Sleep(1500);
  const RectWindows after_hide = RectangleWindows(root);
  const int processes_hidden = CountProcesses(root);
  const std::string settings_after_hide = core.Ask("widget.settings", "{}");

  /* Monitoring must not notice. The dashboard publishes its live figures to the
   * same setting the rectangle reads, so two reads a few seconds apart say
   * whether it was still measuring with the rectangle off screen. */
  /* The dashboard publishes these figures on a five-second timer whose first
   * fire is five seconds after it starts, so a single read here assumed a
   * record that may not exist yet. On a fast runner it did not: the read came
   * back with no publish time at all, both numbers read -1, and the check
   * failed a healthy build while the second read, six seconds later, was
   * perfectly healthy. Wait for the record to appear before measuring that it
   * moves, and report how long that took. */
  const DWORD live_wait_start = ::GetTickCount();
  std::string live_before;
  long long ts_before = -1;
  for (int attempt = 0; attempt < 40; ++attempt) {
    live_before = core.Ask("settings.get", "{\"key\":\"live\"}");
    ts_before = gx::NumberAfterKey(live_before, "ts");
    if (ts_before > 0) break;
    Sleep(500);
  }
  const DWORD live_waited_ms = ::GetTickCount() - live_wait_start;
  const bool live_before_published = ts_before > 0;
  Sleep(6000);
  const std::string live_after = core.Ask("settings.get", "{\"key\":\"live\"}");
  const long long bytes_before = gx::NumberAfterKey(live_before, "bytes");
  const long long bytes_after = gx::NumberAfterKey(live_after, "bytes");
  /* The publish timestamp is the proof that the meter is still running: it
   * moves on every tick whether or not anything used the network. Byte growth
   * is reported beside it, but requiring it made this check depend on ambient
   * traffic, and a quiet runner then failed a healthy build. */
  /* The escaped key, not the bare letters: "ts" also matches the tail of
   * "events", and reading that gave a per-second event count instead of the
   * publish time. */
  const long long ts_after = gx::NumberAfterKey(live_after, "ts");
  const bool publisher_alive = ts_after > ts_before && ts_before > 0;

  /* What the Settings switch sends, twice. */
  int restore_exists[2] = {0, 0};
  int restore_visible[2] = {0, 0};
  for (int i = 0; i < 2; ++i) {
    core.Call("widget.settings.set", "{\"rectangle_visible\":1}");
    Sleep(2500);
    const RectWindows again = RectangleWindows(root);
    restore_exists[i] = again.exists;
    restore_visible[i] = again.visible;
  }
  const int processes_restored = CountProcesses(root);
  const bool switch_says_hidden =
      settings_after_hide.find("\"rectangle_visible\":false") != std::string::npos;
  const bool switch_readable =
      settings_after_hide.find("\"rectangle_visible\":") != std::string::npos;

  char buffer[1600];
  std::snprintf(
      buffer, sizeof(buffer),
      "{\"core\":\"%s\",\"shown\":{\"exists\":%d,\"visible\":%d,\"hidden\":%d},"
      "\"hide_reply\":\"%s\",\"after_hide\":{\"exists\":%d,\"visible\":%d,\"hidden\":%d},"
      "\"switch_readable\":%s,\"switch_says_hidden\":%s,"
      "\"processes\":[%d,%d,%d],\"bytes\":[%lld,%lld],\"ts\":[%lld,%lld],"
      "\"live_waited_ms\":%lu,\"live_before_published\":%s,"
      "\"publisher_alive\":%s,\"live_changed\":%s,"
      "\"restore_1\":{\"exists\":%d,\"visible\":%d},"
      "\"restore_2\":{\"exists\":%d,\"visible\":%d}}",
      core_loaded ? "loaded" : "missing",
      shown.exists, shown.visible, shown.hidden, hide.c_str(), after_hide.exists,
      after_hide.visible, after_hide.hidden, switch_readable ? "true" : "false",
      switch_says_hidden ? "true" : "false", processes_before, processes_hidden,
      processes_restored, bytes_before, bytes_after, ts_before, ts_after,
      static_cast<unsigned long>(live_waited_ms),
      live_before_published ? "true" : "false",
      publisher_alive ? "true" : "false",
      live_before != live_after && !live_before.empty() ? "true" : "false",
      restore_exists[0], restore_visible[0], restore_exists[1], restore_visible[1]);
  *out = buffer;

  if (!core_loaded) return 2;
  if (shown.exists != 1 || shown.visible != 1) return 1;
  if (hide.find("\"hidden\":true") == std::string::npos) return 1;
  /* No visible rectangle, whatever the implementation did with the process:
   * hiding the window and closing it are both fine, and the JSON says which
   * happened. */
  if (after_hide.visible != 0) return 1;
  if (after_hide.exists > 1) return 1;
  /* The switch that brings it back has to agree that it is gone. */
  if (!switch_says_hidden) return 1;
  if (!publisher_alive) return 1;
  if (restore_exists[0] != 1 || restore_visible[0] != 1) return 1;
  /* Restoring twice must leave exactly one rectangle, not two. */
  if (restore_exists[1] != 1 || restore_visible[1] != 1) return 1;
  if (processes_restored > processes_before) return 1;
  return 0;
}

int main(int argc, char** argv) {
  if (argc < 2) {
    std::printf("usage: gx_window_probe <exe> [args...] [--lifecycle] "
                "[--expect-widget-after-close 0|1] [--capture out.bmp]\n");
    return 2;
  }

  /* The lifecycle mode: close the window and count what is left. A flag that
   * exists, a view that renders and a rectangle that appears are all compatible
   * with an app that keeps measuring after he closed it, which is what he
   * objected to. */
  bool lifecycle = false;
  bool visibility = false;
  int expect_widget_after_close = -1;
  /* Which act to drive: the same window messages the tray items send, so the
   * check exercises Exit and Stop rather than the X. */
  int action = 0;  // 0 = close the window, 1 = Exit, 2 = Stop monitoring and exit
  /* Where to write a photograph of the rectangle, when the check has to look
   * at what the window drew rather than only that it exists. */
  std::string capture_path;
  /* A photograph of a rectangle that is ALREADY running, with no launch and no
   * kill: the capture step changes the settings under one process and photographs
   * it between changes, so no frame can meet the previous launch shutting down. */
  std::string attach_path;
  std::vector<std::string> app_args;
  for (int i = 1; i < argc; ++i) {
    const std::string arg(argv[i]);
    if (arg == "--visibility") {
      visibility = true;
    } else if (arg == "--lifecycle") {
      lifecycle = true;
    } else if (arg == "--expect-widget-after-close" && i + 1 < argc) {
      expect_widget_after_close = std::atoi(argv[++i]);
    } else if (arg == "--capture" && i + 1 < argc) {
      capture_path = argv[++i];
    } else if (arg == "--attach" && i + 1 < argc) {
      attach_path = argv[++i];
    } else if (arg == "--action" && i + 1 < argc) {
      const std::string which(argv[++i]);
      if (which == "exit") action = 1;
      if (which == "stop") action = 2;
    } else {
      app_args.push_back(arg);
    }
  }
  if (!attach_path.empty()) {
    /* The rectangle of an app that is already running: the window is created with
     * the title "gexonet-rectangle" (app/windows/runner/native_card.cpp), and it
     * is found by that name rather than by shape or by being a descendant of a
     * process this program started - it started none. */
    /* A crash in this program prints nothing at all - not even the JSON - so
     * each step says it started on stderr and flushes. Two runs died on the
     * banner frame with an access violation and no output, and a crash report
     * that says "somewhere in the attach path" costs another run to narrow. */
    std::fprintf(stderr, "attach: looking for the rectangle window\n");
    std::fflush(stderr);
    HWND widget = ::FindWindowW(nullptr, L"gexonet-rectangle");
    if (widget == nullptr) {
      std::printf("{\"capture\":\"failed\",\"reason\":\"no running rectangle window\"}\n");
      return 1;
    }
    /* The card repaints on its own one-second timer; give it a full pass after
     * the settings changed. */
    std::fprintf(stderr, "attach: found it, waiting for the card to repaint\n");
    std::fflush(stderr);
    ::Sleep(1200);
    std::fprintf(stderr, "attach: capturing\n");
    std::fflush(stderr);
    std::string detail;
    if (!CaptureWindow(widget, attach_path, &detail)) {
      std::printf("%s\n", detail.c_str());
      return 1;
    }
    std::printf("%s\n", detail.c_str());
    return 0;
  }
  if (app_args.empty()) return 2;

  std::wstring command;
  {
    const std::string exe(app_args[0]);
    std::wstring wide(exe.begin(), exe.end());
    command = L"\"" + wide + L"\"";
    for (size_t i = 1; i < app_args.size(); ++i) {
      const std::string arg(app_args[i]);
      command += L" " + std::wstring(arg.begin(), arg.end());
    }
  }

  STARTUPINFOW startup;
  memset(&startup, 0, sizeof(startup));
  startup.cb = sizeof(startup);
  PROCESS_INFORMATION process;
  memset(&process, 0, sizeof(process));
  std::vector<wchar_t> mutable_command(command.begin(), command.end());
  mutable_command.push_back(L'\0');
  if (!CreateProcessW(nullptr, mutable_command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr,
                      &startup, &process)) {
    std::printf("{\"error\":\"could not start the app (error %lu)\"}\n", GetLastError());
    return 1;
  }
  const DWORD root = process.dwProcessId;

  int windows = 0;
  int widget = 0;
  int processes = 0;
  int windows_all = 0;
  int captioned = 0;
  std::vector<std::string> window_detail;
  /* Give the app time to open its windows and start the rectangle. */
  for (int attempt = 0; attempt < 40; ++attempt) {
    Sleep(500);
    const auto parents = SnapshotParents();
    windows = 0;
    widget = 0;
    processes = 0;
    for (const auto& entry : parents) {
      if (IsDescendant(entry.first, root, parents)) ++processes;
    }
    struct Counter {
      DWORD root;
      const std::vector<std::pair<DWORD, DWORD>>* parents;
      int windows;
      int widget;
      /* Every window the process owns, visible or not, and the ones with a
       * caption: a window that was hidden and a window that was destroyed both
       * stop counting as visible, and the two need different fixes. */
      int all;
      int captioned;
      std::vector<std::string>* detail;
    } counter{root, &parents, 0, 0, 0, 0, &window_detail};

    EnumWindows(
        [](HWND window, LPARAM param) -> BOOL {
          Counter* state = reinterpret_cast<Counter*>(param);
          DWORD owner = 0;
          GetWindowThreadProcessId(window, &owner);
          if (!IsDescendant(owner, state->root, *state->parents)) return TRUE;
          const LONG style = GetWindowLongW(window, GWL_STYLE);
          const LONG ex_style = GetWindowLongW(window, GWL_EXSTYLE);
          ++state->all;
          /* Every window this process owns, named: when a window that should
           * be there is not counted, the next question is what is there
           * instead, and a list of class names and titles answers it without
           * another guess. */
          {
            wchar_t class_name[128] = {0};
            wchar_t title[128] = {0};
            ::GetClassNameW(window, class_name, 128);
            ::GetWindowTextW(window, title, 128);
            char narrow_class[256] = {0};
            char narrow_title[256] = {0};
            ::WideCharToMultiByte(CP_UTF8, 0, class_name, -1, narrow_class, 256, nullptr,
                                  nullptr);
            ::WideCharToMultiByte(CP_UTF8, 0, title, -1, narrow_title, 256, nullptr,
                                  nullptr);
            char line[600];
            std::snprintf(line, sizeof(line), "%s|%s|%s", narrow_class, narrow_title,
                          ::IsWindowVisible(window) ? "visible" : "hidden");
            state->detail->push_back(line);
          }
          if (!IsWindowVisible(window)) return TRUE;
          ++state->windows;
          if ((style & WS_CAPTION) == WS_CAPTION) ++state->captioned;
          const bool frameless = (style & WS_CAPTION) != WS_CAPTION;
          const bool topmost = (ex_style & WS_EX_TOPMOST) != 0;
          if (frameless && topmost) ++state->widget;
          return TRUE;
        },
        reinterpret_cast<LPARAM>(&counter));
    windows = counter.windows;
    widget = counter.widget;
    windows_all = counter.all;
    captioned = counter.captioned;
    /* Both windows, not just the rectangle: the dashboard is shown a moment
     * after it is created, so a count taken the instant the rectangle appears
     * measures a dashboard that is not on screen yet and reads it as missing. */
    if (widget > 0 && counter.captioned > 0) break;
  }

  /* The photograph, taken while the app is still running: the probe kills
   * whatever it started before it prints anything. */
  std::string capture_json;
  int capture_code = 0;
  if (!capture_path.empty()) {
    const auto parents = SnapshotParents();
    struct WidgetFinder {
      DWORD root;
      const std::vector<std::pair<DWORD, DWORD>>* parents;
      HWND widget;
    } finder{root, &parents, nullptr};
    EnumWindows(
        [](HWND window, LPARAM param) -> BOOL {
          WidgetFinder* state = reinterpret_cast<WidgetFinder*>(param);
          if (!::IsWindowVisible(window)) return TRUE;
          DWORD owner = 0;
          ::GetWindowThreadProcessId(window, &owner);
          if (!IsDescendant(owner, state->root, *state->parents)) return TRUE;
          const LONG style = ::GetWindowLongW(window, GWL_STYLE);
          const LONG ex_style = ::GetWindowLongW(window, GWL_EXSTYLE);
          if ((style & WS_CAPTION) != WS_CAPTION && (ex_style & WS_EX_TOPMOST) != 0) {
            state->widget = window;
            return FALSE;
          }
          return TRUE;
        },
        reinterpret_cast<LPARAM>(&finder));
    /* The window has just appeared and the first frame is not on screen yet;
     * photographing it immediately would photograph the empty background.
     *
     * Three and a half seconds, not one and a half: the card reads the figures
     * the dashboard publishes, the dashboard publishes once at start and then
     * every five seconds, and the card only draws a figure whose record is five
     * seconds old or newer. At a second and a half the photograph regularly
     * caught the record from the previous launch and drew a dash - four mode
     * frames with no number in them were photographed that way. */
    if (finder.widget != nullptr) ::Sleep(3500);
    if (finder.widget == nullptr) {
      capture_json = "{\"capture\":\"failed\",\"reason\":\"no rectangle window to photograph\"}";
      capture_code = 1;
    } else if (!CaptureWindow(finder.widget, capture_path, &capture_json)) {
      capture_code = 1;
    }
  }

  std::string visibility_json;
  int visibility_code = 0;
  if (visibility) {
    visibility_code = RunVisibility(root, std::string(app_args[0]), &visibility_json);
  }

  const int widget_before = widget;
  int widget_after_close = -1;
  int processes_after_close = -1;
  int close_sent = 0;

  if (lifecycle) {
    /* Close the dashboard the way the X does, then see what is left. */
    struct Finder {
      DWORD root;
      const std::vector<std::pair<DWORD, DWORD>>* parents;
      HWND dashboard;
    } finder{root, nullptr, nullptr};
    const auto parents = SnapshotParents();
    finder.parents = &parents;
    EnumWindows(
        [](HWND window, LPARAM param) -> BOOL {
          Finder* state = reinterpret_cast<Finder*>(param);
          if (!IsWindowVisible(window)) return TRUE;
          DWORD owner = 0;
          GetWindowThreadProcessId(window, &owner);
          if (!IsDescendant(owner, state->root, *state->parents)) return TRUE;
          const LONG style = GetWindowLongW(window, GWL_STYLE);
          /* The dashboard is the one with a caption; the rectangle has none. */
          if ((style & WS_CAPTION) == WS_CAPTION) {
            state->dashboard = window;
            return FALSE;
          }
          return TRUE;
        },
        reinterpret_cast<LPARAM>(&finder));
    if (finder.dashboard) {
      if (action == 0) {
        close_sent = PostMessageW(finder.dashboard, WM_CLOSE, 0, 0) ? 1 : 0;
      } else {
        /* WM_APP + 2 is the message the tray's Exit and Stop items send. */
        close_sent = PostMessageW(finder.dashboard, WM_APP + 2, static_cast<WPARAM>(action),
                                  0)
                         ? 1
                         : 0;
      }
    }
    for (int attempt = 0; attempt < 20; ++attempt) {
      Sleep(500);
      const auto now_parents = SnapshotParents();
      processes_after_close = 0;
      for (const auto& entry : now_parents) {
        if (IsDescendant(entry.first, root, now_parents)) ++processes_after_close;
      }
      int remaining = 0;
      struct Counter2 {
        DWORD root;
        const std::vector<std::pair<DWORD, DWORD>>* parents;
        int widget;
      } counter2{root, &now_parents, 0};
      EnumWindows(
          [](HWND window, LPARAM param) -> BOOL {
            Counter2* state = reinterpret_cast<Counter2*>(param);
            if (!IsWindowVisible(window)) return TRUE;
            DWORD owner = 0;
            GetWindowThreadProcessId(window, &owner);
            if (!IsDescendant(owner, state->root, *state->parents)) return TRUE;
            const LONG style = GetWindowLongW(window, GWL_STYLE);
            const LONG ex_style = GetWindowLongW(window, GWL_EXSTYLE);
            if ((style & WS_CAPTION) != WS_CAPTION && (ex_style & WS_EX_TOPMOST) != 0) {
              ++state->widget;
            }
            return TRUE;
          },
          reinterpret_cast<LPARAM>(&counter2));
      remaining = counter2.widget;
      widget_after_close = remaining;
      /* Stop as soon as the answer is settled: nothing left, or still there
       * after a second of grace. */
      if (remaining == 0 || attempt >= 3) break;
    }
  }

  /* Whatever the mode proved, leave nothing of ours running. */
  {
    const DWORD root_pid = process.dwProcessId;
    wchar_t kill[64];
    swprintf_s(kill, L"/PID %lu /T /F", root_pid);
    std::wstring cmd = L"taskkill.exe " + std::wstring(kill);
    STARTUPINFOW si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi;
    memset(&pi, 0, sizeof(pi));
    std::vector<wchar_t> mutable_kill(cmd.begin(), cmd.end());
    mutable_kill.push_back(L'\0');
    if (CreateProcessW(nullptr, mutable_kill.data(), nullptr, nullptr, FALSE,
                       CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
      WaitForSingleObject(pi.hProcess, 5000);
      CloseHandle(pi.hThread);
      CloseHandle(pi.hProcess);
    }
  }
  TerminateProcess(process.hProcess, 0);
  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);

  if (!capture_path.empty()) {
    std::printf("%s\n", capture_json.c_str());
    return capture_code;
  }
  if (visibility) {
    std::printf("%s\n", visibility_json.c_str());
    return visibility_code;
  }
  if (lifecycle) {
    std::printf("{\"processes\":%d,\"windows\":%d,\"widget\":%d,\"close_sent\":%d,"
                "\"widget_after_close\":%d,\"processes_after_close\":%d}\n",
                processes, windows, widget_before, close_sent, widget_after_close,
                processes_after_close);
    if (widget_before == 0 || !close_sent) return 1;
    if (expect_widget_after_close >= 0 && widget_after_close != expect_widget_after_close) {
      return 1;
    }
    return 0;
  }

  std::string detail_json = "[";
  for (size_t i = 0; i < window_detail.size(); ++i) {
    if (i > 0) detail_json += ",";
    detail_json += "\"" + window_detail[i] + "\"";
  }
  detail_json += "]";
  std::printf("{\"processes\":%d,\"windows\":%d,\"widget\":%d,\"windows_all\":%d,"
              "\"dashboard_visible\":%d,\"windows_detail\":%s}\n",
              processes, windows, widget, windows_all, captioned, detail_json.c_str());
  return widget > 0 ? 0 : 1;
}

#else

#include <cstdio>

int main() { std::printf("{\"error\":\"window probing is Windows only\"}\n"); return 2; }

#endif
