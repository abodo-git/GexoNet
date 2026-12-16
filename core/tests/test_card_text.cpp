#include "win/card_text.h"

#include "test_util.h"

/* The card's banner: which events are news, and how the line is composed in
 * each language. Both are pure functions, so both are held to their boundary
 * here rather than by looking at a photograph of a card. */

using gx::text::AlertIsNews;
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
