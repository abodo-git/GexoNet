#include "native_card.h"

#include <windows.h>
#include <windowsx.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>

#include "common/json_field.h"
#include "overlay_behavior.h"
#include "win/desktop_settings.h"

namespace gxcard {
namespace {

/* The procedure the window had before this behaviour was put on it. Null for
 * the native card, which owns its window outright; set for a Flutter window
 * that this behaviour is subclassed onto. */
WNDPROC g_previous_proc = nullptr;

/* The width handle either side, in pixels. The rectangle has no frame, so the
 * hit test is the frame. */
constexpr int kWidthHandle = 6;

bool ClickThroughOn(HWND window) {
  return (::GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TRANSPARENT) != 0;
}

gx::WidgetPlacement PlacementOfWindow(HWND window) {
  RECT rect = {};
  ::GetWindowRect(window, &rect);
  gx::WidgetPlacement p;
  p.x = rect.left;
  p.y = rect.top;
  p.width = rect.right - rect.left;
  p.height = rect.bottom - rect.top;
  return p;
}

/* Saves where it is and how wide it is, keeping the switches it was given: the
 * placement read back carries them, and a drag must not reset a preference. */
void SaveWindowPlacement(HWND window) {
  const std::vector<gx::MonitorRect> monitors = overlay::QueryMonitorRects();
  gx::WidgetPlacement saved = overlay::LoadPlacement(monitors);
  const gx::WidgetPlacement now =
      gx::WidgetGeometry::restore(PlacementOfWindow(window), monitors);
  saved.x = now.x;
  saved.y = now.y;
  saved.width = now.width;
  saved.height = now.height;
  overlay::SavePlacement(saved);
}

/* The core, called from this process. The Flutter side of the app has already
 * loaded it, so LoadLibrary returns the module that is running: the figures the
 * dashboard publishes are read here, not measured again. */
using QueryFn = char* (*)(const char*, const char*);
using FreeFn = void (*)(char*);

struct Core {
  HMODULE module = nullptr;
  QueryFn query = nullptr;
  FreeFn release = nullptr;

  bool Open() {
    wchar_t path[MAX_PATH] = {0};
    if (::GetModuleFileNameW(nullptr, path, MAX_PATH) == 0) return false;
    std::wstring full(path);
    const size_t slash = full.find_last_of(L'\\');
    if (slash == std::wstring::npos) return false;
    full = full.substr(0, slash + 1) + L"gexonet_core.dll";
    module = ::LoadLibraryW(full.c_str());
    if (module == nullptr) return false;
    query = reinterpret_cast<QueryFn>(
        reinterpret_cast<void*>(::GetProcAddress(module, "gexonet_query")));
    release = reinterpret_cast<FreeFn>(
        reinterpret_cast<void*>(::GetProcAddress(module, "gexonet_free_string")));
    return query != nullptr && release != nullptr;
  }

  std::string Ask(const char* method, const char* params) const {
    if (query == nullptr) return std::string();
    char* reply = query(method, params);
    if (reply == nullptr) return std::string();
    std::string text(reply);
    if (release != nullptr) release(reply);
    return text;
  }
};

/* The text that follows a JSON key, in either the plain or the escaped shape.
 * The live reading arrives as a JSON string inside the reply, so its keys are
 * written \"like this\" - the same two shapes NumberAfterKey handles. */
std::wstring TextAfterKey(const std::string& json, const std::string& key) {
  const std::string shapes[2] = {std::string("\"") + key + "\":\"",
                                 std::string("\\\"") + key + "\\\":\\\""};
  for (const std::string& shape : shapes) {
    const size_t at = json.find(shape);
    if (at == std::string::npos) continue;
    size_t i = at + shape.size();
    std::string value;
    while (i < json.size()) {
      if (json[i] == '\\' && i + 1 < json.size() && json[i + 1] == '"') break;
      if (json[i] == '"') break;
      value.push_back(json[i]);
      ++i;
    }
    if (value.empty()) return std::wstring();
    const int wide = ::MultiByteToWideChar(CP_UTF8, 0, value.c_str(),
                                           static_cast<int>(value.size()), nullptr, 0);
    std::wstring out(static_cast<size_t>(wide), L'\0');
    ::MultiByteToWideChar(CP_UTF8, 0, value.c_str(), static_cast<int>(value.size()),
                          &out[0], wide);
    return out;
  }
  return std::wstring();
}

struct Figures {
  bool available = false;
  bool rtl = false;
  double down_bps = 0;
  double up_bps = 0;
  double peak_bps = 0;
  long long today_down = 0;
  long long today_up = 0;
  std::wstring peak_name;
};

/* One reading: the live figure the dashboard published, the day's two
 * directions, the program that last moved bytes, and which language the window
 * is read in. A reading that cannot be taken leaves the last figures on screen
 * rather than drawing zeroes over them. */
void ReadFigures(Core* core, Figures* figures) {
  if (core->module == nullptr) core->Open();
  if (core->query == nullptr) return;
  const std::string live = core->Ask("settings.get", "{\"key\":\"live\"}");
  if (live.empty()) return;
  const long long down = gx::NumberAfterKey(live, "down_bps");
  const long long up = gx::NumberAfterKey(live, "up_bps");
  const long long peak = gx::NumberAfterKey(live, "last_app_bps");
  const long long today_down = gx::NumberAfterKey(live, "today_down_bytes");
  const long long today_up = gx::NumberAfterKey(live, "today_up_bytes");
  figures->down_bps = down > 0 ? static_cast<double>(down) : 0;
  figures->up_bps = up > 0 ? static_cast<double>(up) : 0;
  figures->peak_bps = peak > 0 ? static_cast<double>(peak) : 0;
  figures->today_down = today_down > 0 ? today_down : 0;
  figures->today_up = today_up > 0 ? today_up : 0;
  figures->peak_name = TextAfterKey(live, "last_app_name");
  if (figures->peak_name.empty()) figures->peak_name = TextAfterKey(live, "top_name");
  const std::string locale = core->Ask("settings.get", "{\"key\":\"locale\"}");
  figures->rtl = locale.find("\"ar\"") != std::string::npos ||
                 locale.find("\\\"ar\\\"") != std::string::npos;
  figures->available = true;
}

/* The two faces the card is drawn in, added privately from the bundle the app
 * ships: the same faces the Dart card uses, so the two pictures are the same
 * typeface and not two that merely look alike. */
void EnsureFonts() {
  static bool added = false;
  if (added) return;
  added = true;
  wchar_t path[MAX_PATH] = {0};
  if (::GetModuleFileNameW(nullptr, path, MAX_PATH) == 0) return;
  std::wstring directory(path);
  const size_t slash = directory.find_last_of(L'\\');
  if (slash == std::wstring::npos) return;
  directory = directory.substr(0, slash + 1);
  const std::wstring latin =
      directory + L"data\\flutter_assets\\assets\\fonts\\IBMPlexSans-Regular.ttf";
  const std::wstring arabic =
      directory + L"data\\flutter_assets\\assets\\fonts\\IBMPlexSansArabic-Regular.ttf";
  ::AddFontResourceExW(latin.c_str(), FR_PRIVATE, nullptr);
  ::AddFontResourceExW(arabic.c_str(), FR_PRIVATE, nullptr);
}

void DrawTextIn(HDC dc, const std::wstring& text, RECT box, int points,
                COLORREF colour, UINT format, bool arabic) {
  const wchar_t* face = arabic ? L"IBM Plex Sans Arabic" : L"IBM Plex Sans";
  HFONT font = ::CreateFontW(-::MulDiv(points, ::GetDeviceCaps(dc, LOGPIXELSY), 72), 0, 0,
                             0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                             DEFAULT_PITCH, face);
  HGDIOBJ previous = ::SelectObject(dc, font);
  ::SetTextColor(dc, colour);
  ::SetBkMode(dc, TRANSPARENT);
  ::DrawTextW(dc, text.c_str(), -1, &box,
              format | DT_SINGLELINE | DT_NOPREFIX | DT_VCENTER);
  ::SelectObject(dc, previous);
  ::DeleteObject(font);
}

/* The same rule the Dart formatter uses, because the two pictures are meant to
 * be the same picture: bits per second for a speed, powers of 1000 for a total,
 * and one rounding rule everywhere - no decimals above a hundred, one above
 * ten, two below - with trailing zeros dropped so a round number reads round. */
std::wstring Trim(double value, int decimals) {
  wchar_t buffer[64];
  std::swprintf(buffer, 64, L"%.*f", decimals, value);
  std::wstring text(buffer);
  if (text.find(L'.') != std::wstring::npos) {
    while (!text.empty() && text.back() == L'0') text.pop_back();
    if (!text.empty() && text.back() == L'.') text.pop_back();
  }
  return text;
}

int DecimalsFor(double value) {
  if (value >= 100) return 0;
  if (value >= 10) return 1;
  return 2;
}

std::wstring FormatRate(double bits_per_second) {
  const wchar_t* units[5] = {L"bps", L"Kbps", L"Mbps", L"Gbps", L"Tbps"};
  if (!(bits_per_second > 0)) return L"0 bps";
  int index = 0;
  double value = bits_per_second;
  while (value >= 1000 && index < 4) {
    value /= 1000;
    ++index;
  }
  return Trim(value, DecimalsFor(value)) + L" " + units[index];
}

std::wstring FormatBytes(long long bytes) {
  const wchar_t* units[6] = {L"B", L"KB", L"MB", L"GB", L"TB", L"PB"};
  if (bytes <= 0) return L"0 B";
  int index = 0;
  double value = static_cast<double>(bytes);
  while (value >= 1000 && index < 5) {
    value /= 1000;
    ++index;
  }
  return Trim(value, DecimalsFor(value)) + L" " + units[index];
}

const COLORREF kCard = RGB(0x1D, 0x1F, 0x23);
const COLORREF kDown = RGB(0x2F, 0x9E, 0x8F);
const COLORREF kUp = RGB(0xC0, 0x7A, 0x28);
const COLORREF kText = RGB(0xE8, 0xE9, 0xEB);
const COLORREF kMuted = RGB(0x9A, 0xA0, 0xA8);

/* The card, laid out in the order the reference frame has it: the two speeds
 * with their names, the day's two directions under them, the column chart, and
 * the program that last moved bytes along the bottom. */
void Paint(HDC dc, const RECT& bounds, const Figures& figures) {
  const int width = bounds.right - bounds.left;
  const int height = bounds.bottom - bounds.top;
  if (width <= 0 || height <= 0) return;

  HBRUSH card = ::CreateSolidBrush(kCard);
  ::FillRect(dc, &bounds, card);
  ::DeleteObject(card);

  const bool rtl = figures.rtl;
  const UINT right = DT_RIGHT;
  const UINT left = DT_LEFT;
  const UINT near_edge = rtl ? right : left;
  const UINT far_edge = rtl ? left : right;

  const int margin = 12;
  const int column = (width - margin * 3) / 2;
  const int first_left = margin;
  const int second_left = margin * 2 + column;

  /* Which speed is the near column: in Arabic the download figure is read
   * first, so it sits where the reading starts. */
  const int down_left = rtl ? second_left : first_left;
  const int up_left = rtl ? first_left : second_left;
  const UINT down_edge = rtl ? far_edge : near_edge;
  const UINT up_edge = rtl ? near_edge : far_edge;

  if (!figures.available) {
    RECT box = {margin, 0, width - margin, height};
    DrawTextIn(dc, L"--", box, 26, kMuted, near_edge, rtl);
    return;
  }

  RECT down_rate = {down_left, 8, down_left + column, 44};
  DrawTextIn(dc, FormatRate(figures.down_bps), down_rate, 26, kDown, down_edge, rtl);
  RECT up_rate = {up_left, 8, up_left + column, 44};
  DrawTextIn(dc, FormatRate(figures.up_bps), up_rate, 26, kUp, up_edge, rtl);

  const std::wstring down_label = rtl ? L"تنزيل" : L"Down";
  const std::wstring up_label = rtl ? L"رفع" : L"Up";
  RECT down_name = {down_left, 46, down_left + column, 62};
  DrawTextIn(dc, down_label, down_name, 11, kMuted, down_edge, rtl);
  RECT up_name = {up_left, 46, up_left + column, 62};
  DrawTextIn(dc, up_label, up_name, 11, kMuted, up_edge, rtl);

  const std::wstring today = rtl ? L"اليوم" : L"Today";
  RECT down_today = {down_left, 64, down_left + column, 80};
  DrawTextIn(dc, FormatBytes(figures.today_down), down_today, 11, kText, down_edge, rtl);
  RECT up_today = {up_left, 64, up_left + column, 80};
  DrawTextIn(dc, FormatBytes(figures.today_up), up_today, 11, kText, up_edge, rtl);
  RECT down_today_label = {down_left, 82, down_left + column, 96};
  DrawTextIn(dc, today, down_today_label, 10, kMuted, down_edge, rtl);
  RECT up_today_label = {up_left, 82, up_left + column, 96};
  DrawTextIn(dc, today, up_today_label, 10, kMuted, up_edge, rtl);

  /* The chart's floor for now: the columns themselves are the next piece of
   * this card, and a frame without them is honest about what is drawn. */
  RECT chart = {margin, 100, width - margin, height - 26};
  if (chart.bottom > chart.top) {
    HBRUSH floor_brush = ::CreateSolidBrush(RGB(0x2A, 0x2D, 0x32));
    ::FillRect(dc, &chart, floor_brush);
    ::DeleteObject(floor_brush);
  }

  std::wstring peak = FormatRate(figures.peak_bps);
  if (!figures.peak_name.empty()) peak += L"  " + figures.peak_name;
  RECT peak_box = {margin, height - 24, width - margin, height - 4};
  DrawTextIn(dc, peak, peak_box, 12, kText, far_edge, rtl);
}

}  // namespace

void Trace(const char* what) {
  wchar_t temp[MAX_PATH] = {0};
  if (::GetTempPathW(MAX_PATH, temp) == 0) return;
  std::wstring path(temp);
  path += L"gexonet-runner.log";
  FILE* file = nullptr;
  if (::_wfopen_s(&file, path.c_str(), L"a") != 0 || file == nullptr) return;
  std::fprintf(file, "%llu %s\n",
               static_cast<unsigned long long>(::GetTickCount64()), what);
  std::fclose(file);
}

void SetPreviousProc(WNDPROC previous) { g_previous_proc = previous; }

LRESULT CALLBACK BehaviourProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
  switch (message) {
    case WM_ERASEBKGND:
      /* The paint covers every pixel, so Windows erasing first would only
       * flicker. */
      return 1;
    case WM_NCHITTEST: {
      if (ClickThroughOn(window)) return HTTRANSPARENT;
      const POINT cursor{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
      RECT rect = {};
      ::GetWindowRect(window, &rect);
      if (cursor.y >= rect.top && cursor.y < rect.bottom) {
        if (std::abs(cursor.x - rect.left) <= kWidthHandle) return HTLEFT;
        if (std::abs(cursor.x - (rect.right - 1)) <= kWidthHandle) return HTRIGHT;
      }
      if (cursor.x >= rect.left && cursor.x < rect.right &&
          (std::abs(cursor.y - rect.top) <= kWidthHandle ||
           std::abs(cursor.y - (rect.bottom - 1)) <= kWidthHandle)) {
        return HTBORDER;
      }
      break;
    }
    case WM_SIZING: {
      RECT* proposed = reinterpret_cast<RECT*>(lparam);
      const int edge = static_cast<int>(wparam);
      if (edge != WMSZ_LEFT && edge != WMSZ_RIGHT) return TRUE;
      RECT current = {};
      ::GetWindowRect(window, &current);
      const std::vector<gx::MonitorRect> monitors = overlay::QueryMonitorRects();
      const gx::WidgetPlacement resized = gx::WidgetGeometry::resizeFromEdge(
          PlacementOfWindow(window),
          edge == WMSZ_LEFT ? gx::WidgetGeometry::WidthEdge::Left
                            : gx::WidgetGeometry::WidthEdge::Right,
          proposed->right - proposed->left, monitors);
      proposed->left = resized.x;
      proposed->right = resized.x + resized.width;
      proposed->top = current.top;
      proposed->bottom = current.bottom;
      return TRUE;
    }
    case WM_EXITSIZEMOVE:
      SaveWindowPlacement(window);
      break;
    case WM_TIMER: {
      if (g_previous_proc != nullptr) break;
      /* One tick a second: read the published figures, get out of the way of
       * anything fullscreen, and repaint. */
      static Core core;
      static Figures figures;
      static bool hidden_for_fullscreen = false;
      ReadFigures(&core, &figures);
      hidden_for_fullscreen = overlay::UpdateFullscreenVisibility(
          window, overlay::LoadHideOnFullscreen(), hidden_for_fullscreen);
      ::InvalidateRect(window, nullptr, FALSE);
      return 0;
    }
    case WM_PAINT: {
      if (g_previous_proc != nullptr) break;
      PAINTSTRUCT paint = {};
      HDC dc = ::BeginPaint(window, &paint);
      RECT bounds = {};
      ::GetClientRect(window, &bounds);
      static Core core;
      static Figures figures;
      ReadFigures(&core, &figures);
      Paint(dc, bounds, figures);
      ::EndPaint(window, &paint);
      return 0;
    }
    case WM_CLOSE:
      /* Closing the native rectangle is hiding it, never ending the program. */
      if (g_previous_proc == nullptr) {
        ::ShowWindow(window, SW_HIDE);
        return 0;
      }
      break;
    default:
      break;
  }
  if (g_previous_proc != nullptr) {
    return ::CallWindowProcW(g_previous_proc, window, message, wparam, lparam);
  }
  return ::DefWindowProcW(window, message, wparam, lparam);
}

HWND CreateNative(std::string* error) {
  Trace("creating the rectangle window");
  EnsureFonts();
  const HINSTANCE instance = ::GetModuleHandleW(nullptr);
  WNDCLASSEXW window_class = {};
  window_class.cbSize = sizeof(window_class);
  window_class.style = CS_HREDRAW | CS_VREDRAW;
  window_class.lpfnWndProc = BehaviourProc;
  window_class.hInstance = instance;
  window_class.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
  window_class.lpszClassName = L"gexonet-card";
  if (::RegisterClassExW(&window_class) == 0 &&
      ::GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
    *error = "the window class could not be registered";
    return nullptr;
  }

  const std::vector<gx::MonitorRect> monitors = overlay::QueryMonitorRects();
  const gx::WidgetPlacement placement = overlay::LoadPlacement(monitors);
  HWND window = ::CreateWindowExW(WS_EX_TOOLWINDOW, L"gexonet-card",
                                  L"gexonet-rectangle", WS_POPUP, placement.x,
                                  placement.y, placement.width, placement.height,
                                  nullptr, nullptr, instance, nullptr);
  if (window == nullptr) {
    *error = "the window could not be created";
    return nullptr;
  }
  overlay::ApplyFramelessStyles(window);
  overlay::SetAlwaysOnTop(window, placement.always_on_top);
  overlay::SetOnDesktop(window, placement.on_desktop);
  overlay::SetClickThrough(window, placement.click_through);
  ::SetTimer(window, 1, 1000, nullptr);
  ::ShowWindow(window, SW_SHOW);
  ::UpdateWindow(window);
  Trace("rectangle window shown");
  return window;
}

}  // namespace gxcard
