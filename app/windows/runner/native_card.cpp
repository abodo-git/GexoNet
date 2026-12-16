#include "native_card.h"

#include "win/card_text.h"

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
/* The chart's window: half an hour of minutes, and the span counting has to have
 * been running for before the chart has a shape to draw. */
constexpr long long kChartWindowSeconds = 30 * 60;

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
  /* The banner: set only while a limit event is news, and it carries the whole
   * line rather than the parts, because the card draws it in one call. */
  bool alert = false;
  long long alert_id = 0;
  std::wstring alert_text;
  /* Which of the three questions the strip is answering, and the figures the
   * second and third need. All of them are published by the Dart side in the
   * same live snapshot: the mode under "mode", the package under
   * "package_bytes" and "remaining_bytes", the month under "month_bytes" and
   * the renewal under "renew_day". Nothing here is computed twice. */
  int mode = 0;
  long long package_bytes = -1;
  long long remaining_bytes = -1;
  long long month_bytes = 0;
  long long renew_day = 0;
  /* When the figures were published, from the snapshot's own clock: the card
   * draws a dash rather than a number it cannot vouch for. */
  long long published_at = 0;
  /* Counting started less than one chart window ago, so the half hour has no
   * shape yet. The rule is the clock and not the number of bars: a quiet half
   * hour is a full window with nothing in it, and it draws. */
  bool collecting = false;
};

/* Whether a banner that came up is still up: thirty seconds from the first paint
 * that showed it, per event id. A repaint does not restart the clock, and a new
 * event starts it again. */
bool AlertStillShowing(long long event_id) {
  static long long shown_id = 0;
  static long long shown_at = 0;
  const long long now = static_cast<long long>(std::time(nullptr));
  if (event_id != shown_id || shown_at == 0) {
    shown_id = event_id;
    shown_at = now;
  }
  return now - shown_at <= 30;
}

/* The newest limit event, if it is news.
 *
 * The store keeps every event; the card shows only one that has just happened,
 * because a card is where the numbers are and not a place to catch up on
 * history. The rule lives in AlertIsNews so a test can hold it to the boundary
 * without waiting for a limit to fire. */
void ReadAlert(Core* core, Figures* figures, bool rtl) {
  figures->alert = false;
  const std::string reply = core->Ask("limits.events", "{\"limit\":1}");
  if (reply.empty()) return;
  const long long fired_at = gx::NumberAfterKey(reply, "fired_at");
  const long long now = static_cast<long long>(std::time(nullptr));
  if (!gx::text::AlertIsNews(fired_at, now)) return;
  const long long id = gx::NumberAfterKey(reply, "id");
  figures->alert_id = id;
  figures->alert_text = gx::text::AlertLine(TextAfterKey(reply, "app_name"),
                                            TextAfterKey(reply, "kind"), rtl);
  figures->alert = true;
}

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
  /* The mode is a setting he wrote, so it is read from the settings table
   * itself. Reading it only out of the published figures made this window's
   * mode depend on another process having published since the setting changed:
   * the strip painted from the previous photo's record and drew «حساب الشهر»
   * for every mode, which is what four identical mode frames were. */
  const std::string mode_setting = core->Ask("settings.get", "{\"key\":\"mode\"}");
  const long long stored_mode = gx::NumberAfterKey(mode_setting, "value");
  figures->mode = (stored_mode >= 0 && stored_mode <= 2)
                      ? static_cast<int>(stored_mode)
                      : static_cast<int>(gx::NumberAfterKey(live, "mode"));
  figures->package_bytes = gx::NumberAfterKey(live, "package_bytes");
  figures->remaining_bytes = gx::NumberAfterKey(live, "remaining_bytes");
  figures->published_at = gx::NumberAfterKey(live, "ts");
  figures->month_bytes = gx::NumberAfterKey(live, "month_bytes");
  figures->renew_day = gx::NumberAfterKey(live, "renew_day");
  /* When counting started, so the chart can tell a half hour with a shape from
   * the first minutes of a new install: a bar at one edge of a wide empty box
   * reads as a broken chart, not a young one. */
  const std::string since_setting = core->Ask("settings.get", "{\"key\":\"counting_since\"}");
  /* Read as text and parsed, not scanned for the first number: the value is a
   * JSON string, and an EMPTY one would make a number scan walk past it and
   * pick up whatever number came next in the reply. */
  const std::wstring since_text = TextAfterKey(since_setting, "value");
  const long long counting_since = since_text.empty() ? 0 : std::wcstoll(since_text.c_str(), nullptr, 10);
  const long long now_seconds = static_cast<long long>(std::time(nullptr));
  figures->collecting = counting_since > 0 && now_seconds - counting_since < kChartWindowSeconds;
  const std::string locale = core->Ask("settings.get", "{\"key\":\"locale\"}");
  figures->rtl = locale.find("\"ar\"") != std::string::npos ||
                 locale.find("\\\"ar\\\"") != std::string::npos;
  /* The package and the day it renews are rows in the limits table, and they do
   * not depend on anything the dashboard measures. Reading them here means a
   * paused dashboard costs the card the month's figure - which only the dashboard
   * can measure - and not the package and the renewal date as well. Same rule as
   * the mode: read the source, and let the published copy be the fallback. */
  {
    const std::string limits = core->Ask("limits.list", "{}");
    /* A query that succeeds and returns no rows is an ANSWER: there is no limit.
     * Only a query that fails leaves the published copy in charge. Without this
     * distinction a deleted row could not produce a limit-free card - the copy in
     * the dashboard's record kept drawing the figure the row no longer justified,
     * which is exactly what the no-limit frames showed on 16 Dec: the row was
     * cleared two seconds earlier and the card still drew "120 GB Left".
     * The same shape as the mode read: a fallback has to be distinguishable from
     * an answer, or a stale value outlives the row that justified it. */
    const bool answered =
        !limits.empty() && limits.find("\"error\"") == std::string::npos;
    long long package_bytes = -1;
    long long anchor_day = 0;
    size_t at = 0;
    while ((at = limits.find('{', at)) != std::string::npos) {
      const size_t end = limits.find('}', at);
      if (end == std::string::npos) break;
      const std::string row = limits.substr(at, end - at + 1);
      at = end + 1;
      const long long scope = gx::NumberAfterKey(row, "scope");
      const long long period = gx::NumberAfterKey(row, "period");
      const long long bytes = gx::NumberAfterKey(row, "bytes");
      /* scope 0 is the whole line, period 1 is a month, and a disabled limit is
       * not a package: a row that is switched off must not become one here. */
      if (scope != 0 || period != 1 || bytes <= 0) continue;
      if (row.find("\"enabled\":true") == std::string::npos) continue;
      package_bytes = bytes;
      anchor_day = gx::NumberAfterKey(row, "anchor_day");
      break;
    }
    if (answered) {
      /* The table answers for all three: no row means no package, no renewal day
       * and no remaining figure, whatever the published copy still says. */
      figures->package_bytes = package_bytes;
      figures->renew_day = anchor_day > 0 ? anchor_day : 0;
      if (package_bytes <= 0) {
        figures->remaining_bytes = -1;
      } else if (figures->published_at > 0 && figures->month_bytes >= 0) {
        /* The remaining figure still needs the month's measured total, so it is
         * worked out from the last record when the dashboard has stopped
         * publishing; the record can be old, and the card says how old. */
        const long long left = package_bytes - figures->month_bytes;
        figures->remaining_bytes = left < 0 ? 0 : (left > package_bytes ? package_bytes : left);
      } else {
        figures->remaining_bytes = -1;
      }
    }
  }

  /* One line when the answer changes, so a photograph can be tied to what the
   * card was told: the mode it read, the mode it drew, what the published copy
   * says, how old the record is, and the two numbers the limit decides. It is
   * written AFTER every field it reports is read - the first version of this sat
   * beside the mode and printed an age taken from the previous tick, which read
   * as "the record is 1,797,434,547 seconds old" and failed a run on its own
   * arithmetic. */
  {
    static int traced_setting = -99;
    static int traced_drawn = -99;
    static long long traced_remaining = -99;
    static int traced_collecting = -1;
    if (static_cast<int>(stored_mode) != traced_setting ||
        figures->mode != traced_drawn ||
        figures->remaining_bytes != traced_remaining ||
        (figures->collecting ? 1 : 0) != traced_collecting) {
      traced_collecting = figures->collecting ? 1 : 0;
      traced_setting = static_cast<int>(stored_mode);
      traced_drawn = figures->mode;
      traced_remaining = figures->remaining_bytes;
      char line[240];
      const long long age =
          static_cast<long long>(std::time(nullptr)) - figures->published_at;
      std::snprintf(line, sizeof(line),
                    "card mode setting=%d drawn=%d live=%lld age=%lld remaining=%lld "
                    "collecting=%d",
                    static_cast<int>(stored_mode), figures->mode,
                    gx::NumberAfterKey(live, "mode"), age, figures->remaining_bytes,
                    figures->collecting ? 1 : 0);
      Trace(line);
    }
  }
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

/* The month, one point per local day, for «حساب الشهر»: the same series query
 * the half hour uses, at a day of granularity, which the core folds into the
 * local days the person actually has. */
struct Days {
  std::vector<double> down;
  std::vector<double> up;
  /* The biggest program of the month, read from the same range as the chart: a
   * label that says "most used this month" over today's program is a small lie
   * the person would act on, and the two come from one query so they cannot
   * disagree. */
  std::wstring top_name;
  long long top_bytes = 0;
};
Days g_days;

/* The month so far, one point per local day: from the first of the month to now,
 * at a day of granularity. Only read in «حساب الشهر», because a mode that does not
 * draw a chart should not pay for one. */
void ReadDays(Core* core, Days* days) {
  days->down.assign(31, 0.0);
  days->up.assign(31, 0.0);
  if (core->query == nullptr) return;
  /* The first of the month in local time, from the clock the core folds with. */
  const long long now = static_cast<long long>(std::time(nullptr));
  std::tm local = {};
#if defined(_WIN32)
  localtime_s(&local, reinterpret_cast<const time_t*>(&now));
#endif
  std::tm first = local;
  first.tm_mday = 1;
  first.tm_hour = 0;
  first.tm_min = 0;
  first.tm_sec = 0;
  const long long from = static_cast<long long>(std::mktime(&first));
  char params[160];
  std::snprintf(params, sizeof(params),
                "{\"from\":%lld,\"to\":%lld,\"granularity\":86400}", from, now);
  char top_params[160];
  std::snprintf(top_params, sizeof(top_params),
                "{\"from\":%lld,\"to\":%lld,\"limit\":1}", from, now);
  const std::string top_reply = core->Ask("history.top_apps", top_params);
  if (!top_reply.empty()) {
    days->top_bytes = gx::NumberAfterKey(top_reply, "bytes");
    days->top_name = TextAfterKey(top_reply, "name");
  }
  const std::string reply = core->Ask("history.series", params);
  if (reply.empty()) return;
  size_t position = 0;
  int index = 0;
  while ((position = reply.find('{', position)) != std::string::npos && index < 31) {
    const size_t end = reply.find('}', position);
    if (end == std::string::npos) break;
    const std::string object = reply.substr(position, end - position + 1);
    const long long dir = gx::NumberAfterKey(object, "dir");
    const long long bytes = gx::NumberAfterKey(object, "bytes");
    if (bytes > 0) {
      if (dir == 1) {
        days->up[static_cast<size_t>(index)] += static_cast<double>(bytes);
      } else {
        days->down[static_cast<size_t>(index)] += static_cast<double>(bytes);
      }
    }
    position = end + 1;
    ++index;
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
/* The banner's own colour: dark amber, so the line reads against it without
 * borrowing the download or upload colour and implying a direction. */
const COLORREF kAlert = RGB(0x4A, 0x33, 0x18);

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

/* The same, on something other than the card's own colour.
 *
 * The shaper blits a bitmap the size of the box, filled with the colour the box
 * already holds. On the banner that fill was the card colour, so drawing the
 * banner's words painted the card colour over the band and left the amber only
 * in the margins: the frame showed words on a dark band, which is why the text
 * count read 56 where the band was meant to be amber. */
void DrawTextOn(HDC dc, const std::wstring& text, RECT box, int pixels, COLORREF colour,
                COLORREF background, gx::text::Align align, bool arabic) {
  gx::text::Draw(dc, text, box, pixels, arabic, arabic, colour, align, background);
}

/* The columns of a chart: download at the bottom, upload stacked on it, scaled to
 * the busiest bar. One function for the half hour and for the month, so the two
 * charts cannot drift into two drawings of the same idea. */
void DrawBars(HDC dc, RECT chart, const std::vector<double>& down,
              const std::vector<double>& up) {
  if (chart.bottom <= chart.top || chart.right <= chart.left) return;
  HBRUSH floor_brush = ::CreateSolidBrush(RGB(0x2A, 0x2D, 0x32));
  ::FillRect(dc, &chart, floor_brush);
  ::DeleteObject(floor_brush);
  const size_t count = down.size() < up.size() ? down.size() : up.size();
  if (count == 0) return;
  double peak = 0;
  for (size_t i = 0; i < count; ++i) {
    const double total = down[i] + up[i];
    if (total > peak) peak = total;
  }
  if (!(peak > 0)) return;
  const double bar_width = static_cast<double>(chart.right - chart.left) /
                           static_cast<double>(count);
  const int span = chart.bottom - chart.top;
  HBRUSH down_brush = ::CreateSolidBrush(kDown);
  HBRUSH up_brush = ::CreateSolidBrush(kUp);
  for (size_t i = 0; i < count; ++i) {
    if (down[i] + up[i] <= 0) continue;
    const int left = chart.left + static_cast<int>(static_cast<double>(i) * bar_width);
    const int bar = std::max(1, static_cast<int>(bar_width) - 1);
    const int total_height = std::max(1, static_cast<int>((down[i] + up[i]) / peak * span));
    const int down_height = std::max(1, static_cast<int>(down[i] / peak * span));
    RECT down_rect = {left, chart.bottom - down_height, left + bar, chart.bottom};
    ::FillRect(dc, &down_rect, down_brush);
    if (up[i] > 0) {
      RECT up_rect = {left, chart.bottom - total_height, left + bar,
                      chart.bottom - down_height};
      ::FillRect(dc, &up_rect, up_brush);
    }
  }
  ::DeleteObject(down_brush);
  ::DeleteObject(up_brush);
}

/* The banner, last in every mode and in the band the shift leaves empty. */
void DrawBanner(HDC dc, const Figures& figures, bool rtl, int width, int margin,
                int banner_height) {
  if (banner_height <= 0) return;
  RECT strip = {0, 0, width, banner_height};
  HBRUSH banner = ::CreateSolidBrush(kAlert);
  ::FillRect(dc, &strip, banner);
  ::DeleteObject(banner);
  RECT text = {margin, 0, width - margin, banner_height};
  DrawTextOn(dc, figures.alert_text, text, 10, kText, kAlert, gx::text::Align::Start, rtl);
}

/* How old the published record is, as the card says it, or empty when it is
 * current or when there is no record at all. The words are the same shape in both
 * languages: a number and a unit, small, beside the figure it qualifies. */
std::wstring StaleMark(const Figures& figures, bool rtl) {
  const long long now = static_cast<long long>(std::time(nullptr));
  if (figures.published_at <= 0) return std::wstring();
  const long long age = now - figures.published_at;
  if (age <= 5 || age < 0) return std::wstring();
  if (age < 60) {
    return rtl ? std::to_wstring(age) + L"\u062B" : std::to_wstring(age) + L" s";
  }
  if (age < 3600) {
    const long long minutes = age / 60;
    return rtl ? std::to_wstring(minutes) + L"\u062F" : std::to_wstring(minutes) + L" min";
  }
  const long long hours = age / 3600;
  return rtl ? std::to_wstring(hours) + L"\u0633" : std::to_wstring(hours) + L" h";
}

/* The day a monthly package renews, drawn as the date it next lands on.
 *
 * The table stores an anchor day and nothing else, so the month is worked out
 * here: the next occurrence, this month when the day has not passed, otherwise
 * next month, clamped to the month's own length. A bare "3" on a card that shows
 * a month total reads as a fragment - the reader has to work out what the 3 is
 * for - and the fix belongs in the line, not in the reader. */
std::wstring RenewalDate(long long anchor_day, const std::wstring& word, bool rtl) {
  const std::wstring dash = L"\u2014";
  if (anchor_day <= 0) return word + L"  " + dash;
  std::time_t now = std::time(nullptr);
  std::tm local = {};
#ifdef _WIN32
  localtime_s(&local, &now);
#else
  localtime_r(&now, &local);
#endif
  int year = local.tm_year + 1900;
  int month = local.tm_mon + 1;
  const int today = local.tm_mday;
  auto days_in = [](int y, int m) {
    static const int lengths[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) return 29;
    return lengths[m - 1];
  };
  if (today > anchor_day) {
    month += 1;
    if (month > 12) {
      month = 1;
      year += 1;
    }
  }
  const int length = days_in(year, month);
  int day = anchor_day > length ? length : static_cast<int>(anchor_day);
  if (day < 1) day = 1;
  static const wchar_t* const english[12] = {L"Jan", L"Feb", L"Mar", L"Apr", L"May", L"Jun",
                                             L"Jul", L"Aug", L"Sep", L"Oct", L"Nov", L"Dec"};
  static const wchar_t* const arabic[12] = {
      L"\u064A\u0646\u0627\u064A\u0631", L"\u0641\u0628\u0631\u0627\u064A\u0631",
      L"\u0645\u0627\u0631\u0633",       L"\u0623\u0628\u0631\u064A\u0644",
      L"\u0645\u0627\u064A\u0648",       L"\u064A\u0648\u0646\u064A\u0648",
      L"\u064A\u0648\u0644\u064A\u0648", L"\u0623\u063A\u0633\u0637\u0633",
      L"\u0633\u0628\u062A\u0645\u0628\u0631", L"\u0623\u0643\u062A\u0648\u0628\u0631",
      L"\u0646\u0648\u0641\u0645\u0628\u0631", L"\u062F\u064A\u0633\u0645\u0628\u0631"};
  const std::wstring month_name = rtl ? arabic[month - 1] : english[month - 1];
  return word + L"  " + gx::text::IsolateFigure(std::to_wstring(day), rtl) + L" " + month_name;
}

/* «الباقي»: the one number this mode exists for, large, and it never gives way.
 * Under it the three facts that make it mean something - the package, what today
 * has used, and when it renews - and no speed anywhere, because a person reading
 * this mode is asking a different question. */
void PaintWhatsLeft(HDC dc, const Figures& figures, bool rtl, int width, int height,
                    int margin, int shift) {
  const std::wstring label = rtl ? L"\u0627\u0644\u0628\u0627\u0642\u064A" : L"Left";
  const std::wstring package_word = rtl ? L"\u0627\u0644\u0628\u0627\u0642\u0629" : L"Package";
  const std::wstring renew_word = rtl ? L"\u064A\u062A\u062C\u062F\u062F \u0641\u064A" : L"Renews on";
  const std::wstring today = rtl ? L"\u0627\u0644\u064A\u0648\u0645" : L"Today";
  const std::wstring dash = L"\u2014";

  /* Three states, and the card says which one it is in rather than showing a dash
   * for all of them:
   *   a figure, when there is a limit to subtract from - dimmed with its age
   *     beside it when the record is older than five seconds, because a figure
   *     that is merely old is still the last thing known and a dash for a record
   *     thirty seconds old reads as a failure when the truth is a pause;
   *   "No monthly limit yet" when there is a record and no limit;
   *   "No data yet" when the card has never had a record at all. */
  const bool has_limit = figures.remaining_bytes >= 0;
  const bool has_record = figures.published_at > 0;
  const std::wstring stale = StaleMark(figures, rtl);
  const std::wstring remaining =
      has_limit ? gx::text::IsolateFigure(gx::text::FormatBytes(figures.remaining_bytes), rtl)
                : dash;
  const std::wstring no_limit_sentence =
      rtl ? L"\u0644\u0627 \u062D\u062F\u0651 \u0634\u0647\u0631\u064A \u0628\u0639\u062F"
          : L"No monthly limit yet";
  const std::wstring no_data_sentence =
      rtl ? L"\u0644\u0627 \u0628\u064A\u0627\u0646\u0627\u062A \u0628\u0639\u062F"
          : L"No data yet";

  /* The figure is the reason this mode exists, so it takes the room: 26 pixels in
   * the small window, 34 once the card is tall enough to hold the block. The first
   * attempt at filling this card spread the three facts to the top and the bottom
   * and left the figure at 26, and the frame read as four unrelated lines
   * scattered down a dark card - the empty space was gone and the shape was worse.
   * The block stays a block; it is the figure that grows. */
  const bool tall = height >= 150;
  int figure_pixels = tall ? 34 : 26;
  int figure_box = figure_pixels + 14;
  const int line_height = 14;
  int gap_between_facts = tall ? 22 : 4;

  /* The block's own height, and therefore where it sits. The two states have
   * different heights - a figure and three facts against a sentence and one fact -
   * so each is centred on its own height. Measured before this: the no-limit face
   * put everything in the top half, rows 27 to 106 of 190, 42 percent, with the
   * rest empty below; the same fraction now sits with the space split above and
   * below, which is the difference between a block that sits in the card and
   * content that stopped early. */
  int block_height = 0;
  if (has_limit) {
    const int fixed = 4 * line_height + 3 * gap_between_facts;
    if (figure_box + fixed > height - 12) {
      gap_between_facts = 2;
      const int room = height - 12 - (4 * line_height + 3 * gap_between_facts);
      /* Never larger than the roomy size: a tighter gap must not turn into a
       * bigger figure, which is what the first version of this did at 150 px. */
      figure_box = std::max(24, std::min(figure_box, room));
      figure_pixels = std::max(14, figure_box - 14);
    }
    block_height = figure_box + 4 * line_height + 3 * gap_between_facts;
  } else {
    /* The label answers the sentence, so it goes above it: «الباقي» on its own
     * over «لا حدّ شهري بعد» reads as a question and its answer, where the
     * sentence under the label's old place argued with it. */
    block_height = line_height + 6 + figure_box + gap_between_facts + line_height;
  }
  const int block_top =
      (height - block_height > 12 + shift) ? (height - block_height) / 2 : 6 + shift;

  const std::wstring package_line =
      figures.package_bytes > 0
          ? package_word + L"  " +
                gx::text::IsolateFigure(gx::text::FormatBytes(figures.package_bytes), rtl)
          : package_word + L"  " + dash;
  const std::wstring today_line =
      gx::text::TodayLine(today, figures.today_down + figures.today_up, rtl);
  const std::wstring renew_line = RenewalDate(figures.renew_day, renew_word, rtl);
  const std::wstring sentence = has_record ? no_limit_sentence : no_data_sentence;

  /* The block is centred as a block, and the text inside it stays left-aligned.
   * The frames of 16 Dec showed why: with a limit the card drew five lines at
   * x12 with the right 60 percent of it empty, which reads as a card that
   * stopped early, and the no-limit face sat at the same padding only because
   * both used one margin. The block's width is measured with the shaper - the
   * same call that draws it - so a font change cannot move the block off centre
   * the way a character-count estimate would. */
  int block_width = gx::text::TextWidth(has_limit ? remaining : sentence,
                                        has_limit ? figure_pixels : 14, rtl, rtl);
  block_width = std::max(block_width, gx::text::TextWidth(label, 10, rtl, rtl));
  block_width = std::max(block_width, gx::text::TextWidth(today_line, 10, rtl, rtl));
  if (has_limit) {
    block_width = std::max(block_width, gx::text::TextWidth(package_line, 10, rtl, rtl));
    block_width = std::max(block_width, gx::text::TextWidth(renew_line, 10, rtl, rtl));
  }
  const int inner = width - 2 * margin;
  if (block_width > inner) block_width = inner;
  if (block_width <= 0) block_width = inner;
  const int block_left = margin + (inner - block_width) / 2;
  const int block_right = block_left + block_width;

  if (has_limit) {
    RECT big = {block_left, block_top, block_right, block_top + figure_box};
    DrawTextIn(dc, remaining, big, figure_pixels, stale.empty() ? kText : kMuted,
               gx::text::Align::Start, rtl);
    if (!stale.empty()) {
      /* The age mark stays at the card's own edge: it belongs to the record, not
       * to the block, and putting it inside a narrow block would push it against
       * the figure it is meant to qualify. */
      RECT age_box = {margin, block_top + figure_box, width - margin,
                      block_top + figure_box + line_height};
      DrawTextIn(dc, stale, age_box, 10, kMuted, gx::text::Align::End, rtl);
    }
    RECT label_box = {block_left, block_top + figure_box, block_right,
                      block_top + figure_box + line_height};
    DrawTextIn(dc, label, label_box, 10, kMuted, gx::text::Align::Start, rtl);
    const int first_top = block_top + figure_box + line_height + gap_between_facts;
    const int step = line_height + gap_between_facts;
    const int tops[3] = {first_top, first_top + step, first_top + 2 * step};
    const std::wstring lines[3] = {package_line, today_line, renew_line};
    for (int i = 0; i < 3; ++i) {
      RECT box = {block_left, tops[i], block_right, tops[i] + line_height};
      DrawTextIn(dc, lines[i], box, 10, kText, gx::text::Align::Start, rtl);
    }
    return;
  }

  /* No limit, or no record: the label first, then the sentence in the figure's
   * own box, then today's use. */
  RECT label_box = {block_left, block_top, block_right, block_top + line_height};
  DrawTextIn(dc, label, label_box, 10, kMuted, gx::text::Align::Start, rtl);
  RECT sentence_box = {block_left, block_top + line_height + 6, block_right,
                       block_top + line_height + 6 + figure_box};
  DrawTextIn(dc, sentence, sentence_box, 14, has_record ? kText : kMuted,
             gx::text::Align::Start, rtl);
  const int facts_top = block_top + line_height + 6 + figure_box + gap_between_facts;
  RECT today_box = {block_left, facts_top, block_right, facts_top + line_height};
  DrawTextIn(dc, today_line, today_box, 10, kText, gx::text::Align::Start, rtl);
  if (!stale.empty()) {
    RECT age_box = {margin, facts_top, width - margin, facts_top + line_height};
    DrawTextIn(dc, stale, age_box, 10, kMuted, gx::text::Align::End, rtl);
  }
}

/* «حساب الشهر»: what the month came to, the biggest program of it, and the month
 * itself day by day. No speed, and no other devices - the meter counts this PC
 * and a line about other devices would be a line about a thing it cannot see. */
void PaintMonthsAccount(HDC dc, const Figures& figures, bool rtl, int width, int height,
                        int margin, int shift) {
  const std::wstring label = rtl ? L"\u0647\u0630\u0627 \u0627\u0644\u0634\u0647\u0631" : L"This month";
  const std::wstring top_word = rtl ? L"\u0623\u0643\u062B\u0631 \u0628\u0631\u0646\u0627\u0645\u062C" : L"Most used";
  /* The same rule as «الباقي»: the month so far is the last thing known, so it
   * stays when the record is old, dimmed and with its age beside it. Only a card
   * that has never had a record says it has none. */
  const std::wstring stale = StaleMark(figures, rtl);
  const bool has_record = figures.published_at > 0;
  const std::wstring month =
      has_record ? gx::text::IsolateFigure(gx::text::FormatBytes(figures.month_bytes), rtl)
                 : std::wstring();
  RECT big = {margin, 6 + shift, width - margin, 46 + shift};
  if (has_record) {
    DrawTextIn(dc, month, big, 26, stale.empty() ? kText : kMuted,
               gx::text::Align::Start, rtl);
    if (!stale.empty()) {
      RECT age_box = {margin, 44 + shift, width - margin, 58 + shift};
      DrawTextIn(dc, stale, age_box, 10, kMuted, gx::text::Align::End, rtl);
    }
  } else {
    const std::wstring no_data =
        rtl ? L"\u0644\u0627 \u0628\u064A\u0627\u0646\u0627\u062A \u0628\u0639\u062F"
            : L"No data yet";
    DrawTextIn(dc, no_data, big, 14, kMuted, gx::text::Align::Start, rtl);
  }
  RECT label_box = {margin, 46 + shift, width - margin, 60 + shift};
  DrawTextIn(dc, label, label_box, 10, kMuted, gx::text::Align::Start, rtl);
  const std::wstring top_line =
      g_days.top_name.empty()
          ? top_word
          : top_word + L"  " + g_days.top_name + L"  " +
                gx::text::IsolateFigure(gx::text::FormatBytes(g_days.top_bytes), rtl);
  RECT top_box = {margin, 62 + shift, width - margin, 76 + shift};
  DrawTextIn(dc, top_line, top_box, 10, kText, gx::text::Align::Start, rtl);
  RECT chart = {margin, 80 + shift, width - margin, height - 3};
  DrawBars(dc, chart, g_days.down, g_days.up);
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
  auto figure = [](const std::wstring& value, bool rtl_card) {
    return gx::text::IsolateFigure(value, rtl_card);
  };
  /* The banner takes the top of the card for thirty seconds when a limit event
   * is news. The figures move down by exactly its height rather than being drawn
   * over: a banner painted last covers the speeds, and one painted first is
   * erased by them - the frame showed an amber edge and no words at all, which
   * is what a layer order looks like in a photograph. The chart keeps its place
   * and loses nothing, because the shift is taken out of the space above it. */
  const bool banner_up = figures.alert && AlertStillShowing(figures.alert_id);
  const int banner_height = banner_up ? 20 : 0;
  const int shift = banner_height;

  /* Which question this strip is answering. Each mode draws its own body and
   * nothing of the others': a mode that shows the speed must not show the
   * totals, and a mode about the month must not show today's rate. */
  if (figures.mode == 1) {
    PaintWhatsLeft(dc, figures, rtl, width, height, margin, shift);
    DrawBanner(dc, figures, rtl, width, margin, banner_height);
    return;
  }
  if (figures.mode == 2) {
    PaintMonthsAccount(dc, figures, rtl, width, height, margin, shift);
    DrawBanner(dc, figures, rtl, width, margin, banner_height);
    return;
  }

  RECT down_rate = {down_left, 4 + shift, down_left + column, 38 + shift};
  DrawTextIn(dc, figure(gx::text::FormatRate(figures.down_bps), rtl), down_rate, 24, kDown,
             gx::text::Align::Start, rtl);
  RECT up_rate = {up_left, 4 + shift, up_left + column, 38 + shift};
  DrawTextIn(dc, figure(gx::text::FormatRate(figures.up_bps), rtl), up_rate, 24, kUp,
             gx::text::Align::End, rtl);

  /* Written as escapes on purpose: a wide literal in a source file is decoded
   * with whatever encoding the compiler assumes, and a file without a byte order
   * mark is assumed to be the system's. That turned every Arabic word into a
   * sequence of code points no font has, which drew as empty boxes while the
   * face itself was correct and covered Arabic. */
  const std::wstring down_label = rtl ? L"\u062A\u0646\u0632\u064A\u0644" : L"Down";
  const std::wstring up_label = rtl ? L"\u0631\u0641\u0639" : L"Up";
  RECT down_name = {down_left, 40 + shift, down_left + column, 54 + shift};
  DrawTextIn(dc, down_label, down_name, 9, kMuted, gx::text::Align::Start, rtl);
  RECT up_name = {up_left, 40 + shift, up_left + column, 54 + shift};
  DrawTextIn(dc, up_label, up_name, 9, kMuted, gx::text::Align::End, rtl);

  const std::wstring today = rtl ? L"\u0627\u0644\u064A\u0648\u0645" : L"Today";
  /* The day's total and the word for it on one line, in the order each language
   * reads: "2.6 GB Today" and "اليوم 2.6 GB". They were two boxes, one under the
   * other, which put a line on the card the reference frame does not have. */
  const std::wstring down_today_text =
      gx::text::TodayLine(today, figures.today_down, rtl);
  const std::wstring up_today_text =
      gx::text::TodayLine(today, figures.today_up, rtl);
  RECT down_today = {down_left, 55 + shift, down_left + column, 71 + shift};
  DrawTextIn(dc, down_today_text, down_today, 10, kText, gx::text::Align::Start, rtl);
  RECT up_today = {up_left, 55 + shift, up_left + column, 71 + shift};
  DrawTextIn(dc, up_today_text, up_today, 10, kText, gx::text::Align::End, rtl);

  /* The columns. Each one is the minute's download at the bottom in the down
   * colour with its upload stacked on top in the up colour, scaled to the
   * busiest minute in the window, so the shape of the half hour is readable at
   * a glance. A window where nothing moved draws the floor and no columns. */
  RECT chart = {margin, 92, width - margin, height - 22};
  if (figures.collecting) {
    /* The columns are not drawn at all: a bar at one edge of an empty box is
     * what a new install showed, and it read as a broken chart rather than a
     * young one. The sentence takes the chart's place, in the chart's own
     * colour and size, so nothing else on the card moves. */
    const std::wstring collecting_word =
        rtl ? L"\u0645\u0627 \u0632\u0627\u0644 \u064A\u062C\u0645\u0639"
            : L"Still collecting";
    DrawTextIn(dc, collecting_word, chart, 10, kMuted, gx::text::Align::Start, rtl);
  } else {
    DrawBars(dc, chart, buckets.down, buckets.up);
  }

  /* The program and its speed, in the order the reference frame shows them:
   * the name first in English, and in Arabic the same pair read right to left,
   * which puts the speed first. */
  const std::wstring peak =
      gx::text::ProgramLine(figures.peak_name, figures.peak_bps, rtl);
  RECT peak_box = {margin, height - 22, width - margin, height - 3};
  /* The program line sits at the far end in English and the near end in
   * Arabic, which is the same corner of the card in both. */
  DrawTextIn(dc, peak, peak_box, 10, kText, gx::text::Align::Start, rtl);

  /* Last, and in the band the shift above left empty, so nothing paints over it
   * and it paints over nothing. */
  DrawBanner(dc, figures, rtl, width, margin, banner_height);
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
      ReadAlert(&g_core, &g_figures, g_figures.rtl);
      ReadBuckets(&g_core, &g_buckets);
      if (g_figures.mode == 2) ReadDays(&g_core, &g_days);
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
        ReadAlert(&g_core, &g_figures, g_figures.rtl);
        ReadBuckets(&g_core, &g_buckets);
        if (g_figures.mode == 2) ReadDays(&g_core, &g_days);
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
