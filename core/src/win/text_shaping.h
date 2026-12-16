#ifndef GX_WIN_TEXT_SHAPING_H
#define GX_WIN_TEXT_SHAPING_H

#include <windows.h>

#include <string>

/* Shaped text, one implementation for both callers: the card draws with it and
 * the check measures with it.
 *
 * The reason it is one file and not two: a check that carries its own copy of
 * the setup proves the copy, while the thing it is supposed to guard can rot
 * underneath it. The card and gx_text_probe link this file, so the layout the
 * probe measures is the layout the card draws.
 *
 * It is DirectWrite and not GDI because GDI draws Arabic one character at a
 * time in visual order: disconnected glyphs, no ligatures, no bidi. That is what
 * the card did until the Arabic reference frame showed it.
 */
namespace gx {
namespace text {

/* Where a line of text sits inside its box. */
enum class Align {
  Start,  /* the edge the reading starts from: left in English, right in Arabic */
  End,    /* the other edge */
};

/* The two bundled faces. Called once with the paths the app ships; later calls
 * are ignored, so the first caller wins and the faces never change under a
 * running window. */
void Configure(const std::wstring& latin_font, const std::wstring& arabic_font);

/* True when both faces loaded and each one can draw its own script. A caller
 * that gets false should say so rather than draw nothing: a face without the
 * script draws boxes, which looks like a font that was found. */
bool Ready();

/* What each face resolved to: its family name, the scripts it covers, and the
 * file it came from. One line, for the trace: it is the difference between "the
 * files opened" and "these are the faces on screen". */
std::wstring Describe();

/* Draws |text| inside |box| on |dc|, sized in pixels, vertically centred, in the
 * reading direction of the language. |background| is what the box already
 * holds, so the shaped bitmap can be blitted without a box of its own colour. */
bool Draw(HDC dc, const std::wstring& text, const RECT& box, int pixels, bool arabic,
          bool right_to_left, COLORREF colour, Align align, COLORREF background);

/* What the layout actually draws for |text|: the shaped glyph count, and the x
 * positions of two characters, for a caller that wants to prove the shaping and
 * the direction rather than look at a picture. */
struct Measurement {
  bool ok = false;
  unsigned shaped_glyphs = 0;
  float first_x = 0;
  float second_x = 0;
  /* Where the line itself landed inside the box it was given: a caller that
   * asked for one edge can read whether it got it, instead of looking at a
   * picture and deciding the line "looks" right. */
  float line_left = 0;
  float line_width = 0;
  std::string error;
};

Measurement Measure(const std::wstring& text, unsigned first_index, unsigned second_index,
                    bool right_to_left);

/* How wide |text| is at |pixels|, in device pixels, laid out on one line.
 *
 * The card centres its block as a block and keeps the text left-aligned inside
 * it, which is only possible if it knows how wide the widest line is. Guessing
 * from character counts would be a second model of the shaper's layout, and the
 * two would disagree the first time a font changed. */
int TextWidth(const std::wstring& text, int pixels, bool arabic, bool right_to_left);

/* The same measurement in a box of the caller's size and at the caller's edge:
 * the card's lines are not all laid out in the same box, and the question of
 * which edge a line sits on only has an answer inside the box it is drawn in. */
Measurement MeasureIn(const std::wstring& text, unsigned first_index, unsigned second_index,
                      bool right_to_left, Align align, int width, int height, int pixels);

/* Which character sits at the left end of the line as it is drawn.
 *
 * This is a hit test on the line rather than on a cluster: asking where one
 * character is answers with the edge of its cluster, which is why comparing two
 * of those said the day's word and its digits were at the same x. Asking which
 * character is at a point inside the line answers the question the frame asks -
 * what is at that end - and it can disagree with the string, which is the whole
 * point of measuring it. */
struct EndCharacter {
  bool ok = false;
  unsigned index = 0;      /* logical index of the character at that end */
  float line_left = 0;
  float line_width = 0;
  std::string error;
};

EndCharacter CharacterAtLeftEnd(const std::wstring& text, bool right_to_left, Align align,
                                int width, int height, int pixels);

}  // namespace text
}  // namespace gx

#endif  // GX_WIN_TEXT_SHAPING_H
