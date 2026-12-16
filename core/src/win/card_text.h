#ifndef GX_WIN_CARD_TEXT_H
#define GX_WIN_CARD_TEXT_H

#include <string>

/* The card's words for its numbers, in one place.
 *
 * The card draws these and gx_text_probe measures these, so the check cannot
 * measure a copy of the string while the card draws another: a figure that
 * reads "bps 0" on screen and "0 bps" in the check is the fault this exists to
 * make impossible, and a builder copied into the probe would hide it again.
 */
namespace gx {
namespace text {

/* A figure is Latin and reads left to right even in an Arabic card. Left to the
 * paragraph it is two runs - the digits and the unit - and a right-to-left
 * paragraph puts the unit to the left of the digits, which reads "bps 0". The
 * marks around it make the figure one left-to-right run, so it keeps the order
 * it is written in and still sits at the edge the reading starts from. English
 * is untouched: the marks are only added for a right-to-left card. */
std::wstring IsolateFigure(const std::wstring& figure, bool right_to_left);

/* Bits per second for a speed, powers of 1000 for a total, and one rounding rule
 * everywhere - no decimals above a hundred, one above ten, two below - with
 * trailing zeros dropped so a round number reads round. The Dart formatter uses
 * the same rule, because the two pictures are meant to be the same picture. */
std::wstring FormatRate(double bits_per_second);
std::wstring FormatBytes(long long bytes);

/* The day's total and the word for it, and the program that last moved bytes
 * with its speed. Both are one line, in the order the card reads. */
std::wstring TodayLine(const std::wstring& today, long long bytes, bool right_to_left);
std::wstring ProgramLine(const std::wstring& name, double bits_per_second,
                         bool right_to_left);

/* The banner: a limit event that just happened, and the two facts it carries -
 * which program, and what happened to it. |kind| is the store's own word for the
 * event: warn, reached, blocked, block_failed. A limit on the whole line has no
 * program, and the banner says "this PC" rather than naming nothing. */
std::wstring AlertLine(const std::wstring& name, const std::wstring& kind, bool right_to_left);

/* Whether a published figure is current. The strip is republished every second,
 * so five seconds without a publication means the numbers on it are the last
 * ones seen rather than the ones happening now, and a card that draws them
 * anyway is telling the person something it cannot know. */
bool FigureIsCurrent(long long published_at, long long now);

/* Whether an event is news. Two minutes: long enough that a card repainting on
 * the second after an event shows it, short enough that a card opened an hour
 * later does not announce something the person has long since dealt with. */
bool AlertIsNews(long long fired_at, long long now);

}  // namespace text
}  // namespace gx

#endif  // GX_WIN_CARD_TEXT_H
