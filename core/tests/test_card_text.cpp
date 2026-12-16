#include "win/card_text.h"

#include "test_util.h"

/* The card's banner: which events are news, and how the line is composed in
 * each language. Both are pure functions, so both are held to their boundary
 * here rather than by looking at a photograph of a card. */

using gx::text::AlertIsNews;
using gx::text::FormatRate;
using gx::text::FigureIsCurrent;
using gx::text::AlertLine;

namespace {

constexpr long long kNoon = 1796990400;

}  // namespace

TEST(card_banner_is_news_for_two_minutes) {
  CHECK(AlertIsNews(kNoon, kNoon));
  CHECK(AlertIsNews(kNoon, kNoon + 120));
  CHECK(!AlertIsNews(kNoon, kNoon + 121));
}

TEST(card_banner_is_not_news_when_the_clock_went_backwards) {
  /* A record written by a process whose clock is ahead of this one is not
   * evidence of an event that just happened. */
  CHECK(!AlertIsNews(kNoon + 60, kNoon));
}

TEST(card_banner_ignores_an_event_with_no_time) {
  CHECK(!AlertIsNews(0, kNoon));
}

TEST(card_banner_names_the_program_in_english_name_first) {
  const std::wstring line = AlertLine(L"chrome.exe", L"reached", false);
  CHECK(line == L"chrome.exe reached its limit");
}

TEST(card_banner_names_the_program_in_arabic_label_first) {
  /* The label leads, and the program's Latin name follows it: in a
   * right-to-left line the first thing written is the first thing read. */
  const std::wstring line = AlertLine(L"chrome.exe", L"reached", true);
  CHECK(line.size() > 12);
  CHECK(line.substr(line.size() - 10) == L"chrome.exe");
  CHECK(line[0] != L'c');
}

TEST(card_banner_says_this_pc_when_the_limit_is_on_the_whole_line) {
  const std::wstring line = AlertLine(std::wstring(), L"warn", false);
  CHECK(line == L"This PC is near its limit");
}

TEST(card_program_line_always_separates_the_name_from_the_figure) {
  /* A name and its figure joined with nothing between them reads as one word:
   * "chrome.exe2047053871" is a program nobody has, and a person reading it has
   * no way to tell the name from the number. Whatever the name and whatever the
   * magnitude, there is a space between them. */
  const wchar_t* names[] = {L"chrome.exe", L"a", L"provjobd.exe2047053871",
                            L"very-long-program-name-with-dashes.exe"};
  const double rates[] = {0.0, 52.0, 1674.0, 18400000.0, 999000000000.0};
  for (const wchar_t* name : names) {
    for (const double rate : rates) {
      const std::wstring line = gx::text::ProgramLine(name, rate, false);
      const size_t at = line.find(name);
      CHECK(at == 0);
      const size_t name_end = std::wstring(name).size();
      CHECK(line.size() > name_end);
      CHECK(line[name_end] == L' ');
      /* And the figure itself is in there, in the order it was written. */
      const std::wstring figure = gx::text::FormatRate(rate);
      CHECK(line.find(figure) != std::wstring::npos);
    }
  }
}

TEST(card_figure_is_current_for_five_seconds) {
  CHECK(FigureIsCurrent(kNoon, kNoon));
  CHECK(FigureIsCurrent(kNoon, kNoon + 5));
  CHECK(!FigureIsCurrent(kNoon, kNoon + 6));
  /* No publication time at all, and a clock that went backwards, are both "not
   * current": a figure nobody published is not a figure. */
  CHECK(!FigureIsCurrent(0, kNoon));
  CHECK(!FigureIsCurrent(kNoon + 30, kNoon));
}
