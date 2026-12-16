#pragma once

#include <cstdint>
#include <string>

namespace gx {

/* What the strip may look like, and what it refuses to look like.
 *
 * He asked to choose the colours himself. The one thing a product must not do
 * with that freedom is let him choose a pair he cannot read, so a pair that is
 * too close in luminance is refused when it is saved, by number, naming the two
 * colours and the ratio they measured. A warning he can click past is a warning
 * that will be clicked past on the day it matters.
 *
 * Contrast is the WCAG 2.1 ratio: (L1 + 0.05) / (L2 + 0.05), where L is relative
 * luminance. 4.5 is the floor for body text, 3.0 for a graphical object such as
 * a bar or a line, which is the standard's own split. */

struct Rgb {
  int r = 0;
  int g = 0;
  int b = 0;
};

/* "#RRGGBB" or "RRGGBB", case-insensitive. False when it is anything else. */
bool ParseHexColour(const std::string& text, Rgb* out);

/* The WCAG 2.1 contrast ratio, from 1.0 (identical) to 21.0 (black on white). */
double ContrastRatio(const Rgb& a, const Rgb& b);

/* How the chart is drawn. Shape and density are his to choose, so these differ
 * in what is drawn rather than in one style's thickness. */
enum class BarStyle : int { Columns = 0, SlimColumns = 1, Dots = 2 };

/* There is no "what the strip shows" beside the mode. «الوضع» asks which of the
 * three questions the strip is answering, and what it draws - the chart, the
 * day's totals, the figure that leads - is decided by that answer at the point
 * of drawing. A stored StripView was a second copy of the same fact, kept in
 * step by a writer that ran on first-run completion and by a radio on the
 * settings screen, and the two copies could disagree: a mode that wants a chart
 * with a stored view that refuses one drew no chart and said nothing.
 */

/* The three questions the strip can answer, in the order the audiences put them:
 * why the internet is slow, how much of the package is left, and what this
 * month came to. Each one decides what the strip draws, including what it must
 * never draw - the speed does not appear in «الباقي», the totals do not appear
 * in «سبب البطء». */
enum class StripMode : int { WhySlow = 0, WhatsLeft = 1, MonthsAccount = 2 };

struct Appearance {
  StripMode mode = StripMode::WhySlow;
  BarStyle bars = BarStyle::Columns;
  std::string background = "#1B1D21";
  std::string text = "#F2F3F5";
  std::string down = "#2F9E8F";
  std::string up = "#D98324";
};

/* Empty when the appearance is allowed, or a code naming what was refused and
 * the number behind it:
 *   contrast:<field>_on_background:<ratio>:<floor>   e.g. contrast:down_on_background:2.1:3.0
 *   mode:range, bars:range, colour:<field>
 * A code rather than a sentence, because the window is Arabic half the time and
 * the core's English must never reach a screen. Nothing is clamped: a colour
 * that is quietly changed is a colour he believes he chose. */
std::string CheckAppearance(const Appearance& appearance);

}  // namespace gx
