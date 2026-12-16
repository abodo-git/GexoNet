#include "win/card_text.h"

#include <cwchar>

namespace gx {
namespace text {
namespace {

/* Drops the trailing zeros a fixed-point number does not need, so 42.50 reads
 * 42.5 and 42.00 reads 42. */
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

}  // namespace

std::wstring IsolateFigure(const std::wstring& figure, bool right_to_left) {
  if (!right_to_left) return figure;
  return L"\u200E" + figure + L"\u200E";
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

std::wstring TodayLine(const std::wstring& today, long long bytes, bool right_to_left) {
  /* The figure is isolated here, in the one place both lines are built, because
   * the fault this replaces was a fix applied to two call sites out of four:
   * the headline rates were made one run and the totals and program line were
   * left as two, which read "KB 781" on the Arabic card. */
  const std::wstring figure = IsolateFigure(FormatBytes(bytes), right_to_left);
  return right_to_left ? today + L" " + figure : figure + L" " + today;
}

std::wstring ProgramLine(const std::wstring& name, double bits_per_second,
                         bool right_to_left) {
  const std::wstring figure = IsolateFigure(FormatRate(bits_per_second), right_to_left);
  /* Two compositions, one fact each: the English reference reads the name first
   * and the Arabic one reads the figure first. This line is Latin text in both,
   * so it keeps the order it is written in - the difference is the order, not
   * the direction, and a direction fix would leave it exactly as it is. */
  if (right_to_left) {
    std::wstring line = figure;
    if (!name.empty()) {
      line += L"  ";
      line += name;
    }
    return line;
  }
  std::wstring line = name;
  if (!line.empty()) line += L"  ";
  line += figure;
  return line;
}

std::wstring AlertLine(const std::wstring& name, const std::wstring& kind, bool right_to_left) {
  /* The four words the store writes, and nothing invented on top of them: what
   * the person needs from a banner is which program and what happened, and the
   * rest belongs on the screen where the limit can be changed. The Arabic here
   * is provisional, like the card's other three lines: it needs the audiences'
   * word before it is the card's word. */
  std::wstring label;
  if (kind == L"warn") {
    label = right_to_left ? L"\u064A\u0642\u0627\u0631\u0628 \u0627\u0644\u062D\u062F"
                          : L"is near its limit";
  } else if (kind == L"reached") {
    label = right_to_left ? L"\u0628\u0644\u063A \u0627\u0644\u062D\u062F"
                          : L"reached its limit";
  } else if (kind == L"blocked") {
    label = right_to_left ? L"\u0645\u062D\u062C\u0648\u0628" : L"is blocked";
  } else if (kind == L"block_failed") {
    label = right_to_left ? L"\u0644\u0645 \u064A\u064F\u062D\u062C\u0628"
                          : L"could not be blocked";
  } else {
    label = right_to_left ? L"\u062D\u062F\u0651 \u0627\u0644\u0627\u0633\u062A\u0647\u0644\u0627\u0643"
                          : L"hit a limit";
  }
  std::wstring subject = name;
  if (subject.empty()) subject = right_to_left ? L"\u0647\u0630\u0627 \u0627\u0644\u062C\u0647\u0627\u0632"
                                               : L"This PC";
  /* The Arabic reads label then subject: in a right-to-left line the label is
   * the first thing read, and the program's Latin name follows it. */
  return right_to_left ? label + L" " + subject : subject + L" " + label;
}

bool FigureIsCurrent(long long published_at, long long now) {
  if (published_at <= 0) return false;
  const long long age = now - published_at;
  return age >= 0 && age <= 5;
}

bool AlertIsNews(long long fired_at, long long now) {
  if (fired_at <= 0) return false;
  const long long age = now - fired_at;
  /* A clock that moved backwards is not evidence of a fresh event. */
  return age >= 0 && age <= 120;
}

}  // namespace text
}  // namespace gx
