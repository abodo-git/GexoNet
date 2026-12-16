#include "native_card.h"

#include <windows.h>
#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>

#include "common/json_field.h"
#include "win/text_shaping.h"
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

/* The recent minutes as columns: the whole point of the rectangle, and the
 * reason it is not just two numbers. Thirty one-minute buckets ending now, the
 * same window and bucket the Dart card draws, filled from the same
 * history.series query - a quiet minute is an empty column, not a gap. */
struct Buckets {
  std::vector<double> down;
  std::vector<double> up;
};

constexpr int kBucketCount = 30;
constexpr long long kBucketSeconds = 60;

void ReadBuckets(Core* core, Buckets* buckets) {
  buckets->down.assign(kBucketCount, 0.0);
  buckets->up.assign(kBucketCount, 0.0);
  if (core->module == nullptr) core->Open();
  if (core->query == nullptr) return;
  const long long now = static_cast<long long>(std::time(nullptr));
  char params[160];
  std::snprintf(params, sizeof(params),
                "{\"from\":%lld,\"to\":%lld,\"granularity\":%lld}", now - 1800,
                now + 60, kBucketSeconds);
  const std::string reply = core->Ask("history.series", params);
  if (reply.empty()) {
    Trace("the series query answered nothing");
    return;
  }
  if (reply.size() < 400) {
    const std::string line = "the series reply: " + reply;
    Trace(line.c_str());
  } else {
    char line[96];
    std::snprintf(line, sizeof(line), "the series reply is %zu bytes",
                  reply.size());
    Trace(line);
  }
  const long long start = now - 1800 + 1;
  size_t position = 0;
  while ((position = reply.find('{', position)) != std::string::npos) {
    const size_t end = reply.find('}', position);
    if (end == std::string::npos) break;
    const std::string object = reply.substr(position, end - position + 1);
    const long long ts = gx::NumberAfterKey(object, "ts");
    const long long dir = gx::NumberAfterKey(object, "dir");
    const long long bytes = gx::NumberAfterKey(object, "bytes");
    if (ts > 0 && bytes > 0) {
      const long long index = (ts - start) / kBucketSeconds;
      if (index >= 0 && index < kBucketCount) {
        if (dir == 1) {
          buckets->up[static_cast<size_t>(index)] += static_cast<double>(bytes);
        } else {
          buckets->down[static_cast<size_t>(index)] += static_cast<double>(bytes);
        }
      }
    }
    position = end + 1;
  }
}

/* One card per process, so its figures live with the window rather than being
 * fetched again on every paint. */
Core g_core;
Figures g_figures;
Buckets g_buckets;
bool g_hidden_for_fullscreen = false;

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
  /* The faces go to the shared shaper, which the check measures and this window
   * draws through: one setup, so the numbers the check prints describe the card
   * and not a copy of it. */
  gx::text::Configure(latin, arabic);
  /* The faces, named, with what each covers: "loaded" said the files opened and
   * was true on a run that drew Arabic as empty boxes. */
  const std::wstring described = L"fonts: " + gx::text::Describe();
  /* Wide to narrow the way the platform does it, not by copying code units: a
   * byte per character turns every family name into the same rubbish. */
  const int needed = ::WideCharToMultiByte(CP_UTF8, 0, described.c_str(),
                                           static_cast<int>(described.size()), nullptr, 0,
                                           nullptr, nullptr);
  std::string narrow(static_cast<size_t>(needed > 0 ? needed : 0), '\0');
  if (needed > 0) {
    ::WideCharToMultiByte(CP_UTF8, 0, described.c_str(), static_cast<int>(described.size()),
                          &narrow[0], needed, nullptr, nullptr);
  }
  Trace(narrow.c_str());
}

const COLORREF kCard = RGB(0x1D, 0x1F, 0x23);
const COLORREF kDown = RGB(0x2F, 0x9E, 0x8F);
const COLORREF kUp = RGB(0xC0, 0x7A, 0x28);
const COLORREF kText = RGB(0xE8, 0xE9, 0xEB);
const COLORREF kMuted = RGB(0x9A, 0xA0, 0xA8);

/* The height is in pixels, not points: the window is measured in pixels, the
 * reference frames are pixels, and a font sized in points moves with the
 * monitor's scaling while the layout around it does not.
 *
 * The drawing itself is the shared shaper's, which is also what the check
 * measures - the reason there is one file for both and not two. */
void DrawTextIn(HDC dc, const std::wstring& text, RECT box, int pixels, COLORREF colour,
                gx::text::Align align, bool arabic) {
  gx::text::Draw(dc, text, box, pixels, arabic, arabic, colour, align, kCard);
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

/* The card, laid out in the order the reference frame has it: the two speeds
 * with their names, the day's two directions under them, the column chart, and
 * the program that last moved bytes along the bottom. */
void Paint(HDC dc, const RECT& bounds, const Figures& figures,
           const Buckets& buckets) {
  const int width = bounds.right - bounds.left;
  const int height = bounds.bottom - bounds.top;
  if (width <= 0 || height <= 0) return;

  HBRUSH card = ::CreateSolidBrush(kCard);
  ::FillRect(dc, &bounds, card);
  ::DeleteObject(card);

  const bool rtl = figures.rtl;
  const int margin = 12;
  const int column = (width - margin * 3) / 2;
  const int first_left = margin;
  const int second_left = margin * 2 + column;

  /* Which speed is the near column: in Arabic the download figure is read
   * first, so it sits where the reading starts. */
  const int down_left = rtl ? second_left : first_left;
  const int up_left = rtl ? first_left : second_left;
  /* The download figure sits where the reading starts and is aligned to that
   * edge, in both languages: left in English, right in Arabic. The reference
   * frames are the same picture read in two directions, not two layouts. */

  if (!figures.available) {
    RECT box = {margin, 0, width - margin, height};
    DrawTextIn(dc, L"--", box, 26, kMuted, gx::text::Align::Start, rtl);
    return;
  }

  /* The reference card's sizes, in its own units: a 24-pixel headline figure
   * and 9 to 10 pixels for the names, the day's totals and the program line. */
  /* A figure is Latin and reads left to right even in an Arabic card. Left to
   * the paragraph it is two runs - the digits and the unit - and a right-to-left
   * paragraph puts the unit to the left of the digits, which reads "bps 0". The
   * marks around it make the figure one left-to-right run, so it keeps the order
   * it is written in and still sits at the edge the reading starts from. */
  const std::wstring left_to_right_mark = L"\u200E";
  auto figure = [&left_to_right_mark](const std::wstring& rate, bool rtl_card) {
    return rtl_card ? left_to_right_mark + rate + left_to_right_mark : rate;
  };
  RECT down_rate = {down_left, 4, down_left + column, 38};
  DrawTextIn(dc, figure(FormatRate(figures.down_bps), rtl), down_rate, 24, kDown,
             gx::text::Align::Start, rtl);
  RECT up_rate = {up_left, 4, up_left + column, 38};
  DrawTextIn(dc, figure(FormatRate(figures.up_bps), rtl), up_rate, 24, kUp,
             gx::text::Align::End, rtl);

  /* Written as escapes on purpose: a wide literal in a source file is decoded
   * with whatever encoding the compiler assumes, and a file without a byte order
   * mark is assumed to be the system's. That turned every Arabic word into a
   * sequence of code points no font has, which drew as empty boxes while the
   * face itself was correct and covered Arabic. */
  const std::wstring down_label = rtl ? L"\u062A\u0646\u0632\u064A\u0644" : L"Down";
  const std::wstring up_label = rtl ? L"\u0631\u0641\u0639" : L"Up";
  RECT down_name = {down_left, 40, down_left + column, 54};
  DrawTextIn(dc, down_label, down_name, 9, kMuted, gx::text::Align::Start, rtl);
  RECT up_name = {up_left, 40, up_left + column, 54};
  DrawTextIn(dc, up_label, up_name, 9, kMuted, gx::text::Align::End, rtl);

  const std::wstring today = rtl ? L"\u0627\u0644\u064A\u0648\u0645" : L"Today";
  /* The day's total and the word for it on one line, in the order each language
   * reads: "2.6 GB Today" and "اليوم 2.6 GB". They were two boxes, one under the
   * other, which put a line on the card the reference frame does not have. */
  const std::wstring down_today_text = rtl
      ? today + L" " + FormatBytes(figures.today_down)
      : FormatBytes(figures.today_down) + L" " + today;
  const std::wstring up_today_text = rtl
      ? today + L" " + FormatBytes(figures.today_up)
      : FormatBytes(figures.today_up) + L" " + today;
  RECT down_today = {down_left, 55, down_left + column, 71};
  DrawTextIn(dc, down_today_text, down_today, 10, kText, gx::text::Align::Start, rtl);
  RECT up_today = {up_left, 55, up_left + column, 71};
  DrawTextIn(dc, up_today_text, up_today, 10, kText, gx::text::Align::End, rtl);

  /* The columns. Each one is the minute's download at the bottom in the down
   * colour with its upload stacked on top in the up colour, scaled to the
   * busiest minute in the window, so the shape of the half hour is readable at
   * a glance. A window where nothing moved draws the floor and no columns. */
  RECT chart = {margin, 92, width - margin, height - 22};
  if (chart.bottom > chart.top && chart.right > chart.left) {
    HBRUSH floor_brush = ::CreateSolidBrush(RGB(0x2A, 0x2D, 0x32));
    ::FillRect(dc, &chart, floor_brush);
    ::DeleteObject(floor_brush);

    double peak = 0;
    for (int i = 0; i < kBucketCount; ++i) {
      const double total = buckets.down[static_cast<size_t>(i)] +
                           buckets.up[static_cast<size_t>(i)];
      if (total > peak) peak = total;
    }
    if (peak > 0) {
      const double column_width =
          static_cast<double>(chart.right - chart.left) / kBucketCount;
      HBRUSH down_brush = ::CreateSolidBrush(kDown);
      HBRUSH up_brush = ::CreateSolidBrush(kUp);
      for (int i = 0; i < kBucketCount; ++i) {
        const double down = buckets.down[static_cast<size_t>(i)];
        const double up = buckets.up[static_cast<size_t>(i)];
        if (down + up <= 0) continue;
        const int column_left = chart.left + static_cast<int>(i * column_width);
        const int column_span = std::max(1, static_cast<int>(column_width) - 1);
        const int span = chart.bottom - chart.top;
        const int total_height =
            std::max(1, static_cast<int>((down + up) / peak * span));
        const int down_height = static_cast<int>(down / (down + up) * total_height);
        RECT down_rect = {column_left, chart.bottom - down_height, column_left + column_span,
                          chart.bottom};
        ::FillRect(dc, &down_rect, down_brush);
        if (up > 0) {
          RECT up_rect = {column_left, chart.bottom - total_height, column_left + column_span,
                          chart.bottom - down_height};
          ::FillRect(dc, &up_rect, up_brush);
        }
      }
      ::DeleteObject(down_brush);
      ::DeleteObject(up_brush);
    }
  }

  /* The program and its speed, in the order the reference frame shows them:
   * the name first in English, and in Arabic the same pair read right to left,
   * which puts the speed first. */
  std::wstring peak = figures.peak_name;
  if (!peak.empty()) peak += L"  ";
  peak += FormatRate(figures.peak_bps);
  RECT peak_box = {margin, height - 22, width - margin, height - 3};
  /* The program line sits at the far end in English and the near end in
   * Arabic, which is the same corner of the card in both. */
  DrawTextIn(dc, peak, peak_box, 10, kText, gx::text::Align::Start, rtl);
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
      /* One tick a second: read the published figures and the recent minutes,
       * get out of the way of anything fullscreen, and repaint. */
      ReadFigures(&g_core, &g_figures);
      ReadBuckets(&g_core, &g_buckets);
      g_hidden_for_fullscreen = overlay::UpdateFullscreenVisibility(
          window, overlay::LoadHideOnFullscreen(), g_hidden_for_fullscreen);
      ::InvalidateRect(window, nullptr, FALSE);
      return 0;
    }
    case WM_PAINT: {
      if (g_previous_proc != nullptr) break;
      PAINTSTRUCT paint = {};
      HDC dc = ::BeginPaint(window, &paint);
      RECT bounds = {};
      ::GetClientRect(window, &bounds);
      /* The first frame is painted before the first tick, so it reads once
       * rather than drawing a card of zeroes. */
      if (!g_figures.available) {
        ReadFigures(&g_core, &g_figures);
        ReadBuckets(&g_core, &g_buckets);
      }
      Paint(dc, bounds, g_figures, g_buckets);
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
