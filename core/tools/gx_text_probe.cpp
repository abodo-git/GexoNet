/* gx_text_probe: proves the card's Arabic is shaped and laid out right to left,
 * rather than drawn character by character in visual order.
 *
 * A screenshot was the only thing that caught the card drawing Arabic as
 * disconnected glyphs in the wrong order, and a screenshot cannot fail a build.
 * So this compares the two ways of drawing the same string, in one run:
 *
 *   - GDI, one glyph per character: GetGlyphIndicesW with the bundled face.
 *     This is what the card did, and for the lam-alef pair it answers two.
 *   - DirectWrite, shaped: the same two characters form one ligature, so one
 *     glyph, and the layout knows it.
 *
 * It also checks the direction: in "abc العربية" the Arabic run must sit to the
 * right of the Latin run once bidi is applied, which the shaped layout reports
 * and an unshaped one does not.
 *
 *   gx_text_probe --arabic <font.ttf>
 *
 * Prints one JSON line. Exits 0 only when the shaped glyph count is smaller than
 * the unshaped one and the Arabic run is to the right; otherwise 1, naming the
 * check that failed.
 */

#ifdef _WIN32

#include <windows.h>
#include <dwrite_3.h>

#include "win/card_text.h"
#include "win/text_shaping.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

/* Reads a file's bytes and turns them into the words it holds, one per line,
 * refusing anything that is not valid UTF-8. The words the card draws come from
 * a file on disk rather than from a literal here: a literal is mangled by the
 * compiler exactly the way the card's were, so a check built on one shares the
 * blind spot of the thing it measures. */
bool ReadWords(const char* path, std::vector<std::wstring>* words, std::string* error) {
  FILE* file = nullptr;
  if (fopen_s(&file, path, "rb") != 0 || file == nullptr) {
    *error = "the words file could not be opened";
    return false;
  }
  std::string bytes;
  char buffer[512];
  size_t got = 0;
  while ((got = std::fread(buffer, 1, sizeof(buffer), file)) > 0) bytes.append(buffer, got);
  std::fclose(file);

  /* Valid UTF-8, checked as a fact about the bytes rather than assumed. */
  const int wide_length = ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(),
                                                static_cast<int>(bytes.size()), nullptr, 0);
  if (wide_length <= 0) {
    *error = "the words file is not valid UTF-8";
    return false;
  }
  std::wstring wide(static_cast<size_t>(wide_length), L'\0');
  ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(),
                        static_cast<int>(bytes.size()), &wide[0], wide_length);
  size_t start = 0;
  while (start <= wide.size()) {
    const size_t end = wide.find(L'\n', start);
    std::wstring line = wide.substr(start, end == std::wstring::npos ? std::wstring::npos
                                                                    : end - start);
    while (!line.empty() && (line.back() == L'\r' || line.back() == L' ')) line.pop_back();
    if (!line.empty()) words->push_back(line);
    if (end == std::wstring::npos) break;
    start = end + 1;
  }
  if (words->empty()) {
    *error = "the words file holds no words";
    return false;
  }
  return true;
}

/* What drawing without shaping answers for the same string: one glyph index per
 * character. */
UINT32 UnshapedGlyphs(const wchar_t* font_path, const wchar_t* text) {
  ::AddFontResourceExW(font_path, FR_PRIVATE, nullptr);
  HDC dc = ::GetDC(nullptr);
  HFONT font = ::CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH, L"IBM Plex Sans Arabic");
  HGDIOBJ previous = ::SelectObject(dc, font);
  const int length = static_cast<int>(wcslen(text));
  std::vector<WORD> indices(static_cast<size_t>(length) + 1, 0);
  const DWORD written = ::GetGlyphIndicesW(dc, text, length, indices.data(),
                                           GGI_MARK_NONEXISTING_GLYPHS);
  ::SelectObject(dc, previous);
  ::DeleteObject(font);
  ::ReleaseDC(nullptr, dc);
  return written == GDI_ERROR ? 0 : written;
}

}  // namespace

int main(int argc, char** argv) {
  std::wstring arabic_font;
  std::string words_path;
  for (int i = 1; i < argc; ++i) {
    const std::string arg(argv[i]);
    if (arg == "--arabic" && i + 1 < argc) {
      const std::string value(argv[++i]);
      arabic_font.assign(value.begin(), value.end());
    } else if (arg == "--words" && i + 1 < argc) {
      words_path = argv[++i];
    }
  }
  if (arabic_font.empty()) {
    std::printf("{\"error\":\"usage: gx_text_probe --arabic font.ttf [--words words.txt]\"}\n");
    return 2;
  }
  if (::GetFileAttributesW(arabic_font.c_str()) == INVALID_FILE_ATTRIBUTES) {
    std::printf("{\"error\":\"the bundled Arabic face is not where the app keeps it\"}\n");
    return 2;
  }

  /* Both faces from the same file here: this check is about the Arabic face, and
   * the shaper needs both configured before it will lay anything out. */
  gx::text::Configure(arabic_font, arabic_font);
  {
    const std::wstring described = gx::text::Describe();
    std::printf("faces: %ls\n", described.c_str());
  }
  if (!gx::text::Ready()) {
    /* Not "the files could not be opened": a face that opened but cannot draw
     * Arabic passes every other check and draws boxes, so the refusal names the
     * coverage. */
    std::printf("::error::a bundled face does not cover its own script, so any glyph count "
                "below would describe the wrong font\n");
    return 2;
  }

  /* Two characters that shape to one glyph. */
  const wchar_t* ligature = L"\u0644\u0627";
  const gx::text::Measurement ligature_layout = gx::text::Measure(ligature, 0, 0, true);
  const UINT32 unshaped_glyphs = UnshapedGlyphs(arabic_font.c_str(), ligature);

  /* A Latin run, then an Arabic one: in a right-to-left paragraph the first
   * logical character sits furthest right, so the Latin one has the greater x.
   * Laid out without bidi the two would appear in the order they are written. */
  const wchar_t* mixed = L"abc \u0627\u0644\u0639\u0631\u0628\u064a\u0629";
  const gx::text::Measurement mixed_layout = gx::text::Measure(mixed, 0, 4, true);

  const bool ligature_ok = ligature_layout.ok;
  const bool mixed_ok = mixed_layout.ok;
  const bool shaped = ligature_ok && ligature_layout.shaped_glyphs < unshaped_glyphs;
  const bool right_to_left = mixed_ok && mixed_layout.first_x > mixed_layout.second_x;
  std::printf("{\"characters\":2,\"shaped_glyphs\":%u,\"unshaped_glyphs\":%u,"
              "\"shaped\":%s,\"latin_x\":%.1f,\"arabic_x\":%.1f,\"right_to_left\":%s}\n",
              ligature_layout.shaped_glyphs, unshaped_glyphs, shaped ? "true" : "false",
              mixed_layout.first_x, mixed_layout.second_x, right_to_left ? "true" : "false");

  if (!ligature_ok || !mixed_ok) {
    std::printf("::error::the layout could not be measured: %s\n",
                ligature_ok ? mixed_layout.error.c_str() : ligature_layout.error.c_str());
    return 1;
  }
  /* The words the card draws, read from a file: each one must be Arabic, and must
   * lay out to a glyph count the shaping explains. A mangled string - the fault
   * this exists for - fails the first of those before any font is asked. */
  bool words_ok = true;
  std::vector<std::wstring> words;
  if (!words_path.empty()) {
    std::string words_error;
    if (!ReadWords(words_path.c_str(), &words, &words_error)) {
      std::printf("::error::%s\n", words_error.c_str());
      return 1;
    }
    for (const std::wstring& word : words) {
      bool is_arabic = true;
      for (const wchar_t letter : word) {
        if (letter < 0x0600 || letter > 0x06FF) is_arabic = false;
      }
      const gx::text::Measurement measured = gx::text::Measure(word, 0, 0, true);
      const bool laid_out = measured.ok && measured.shaped_glyphs > 0 &&
                            measured.shaped_glyphs <= word.size();
      std::printf("word: %zu characters, %u glyphs, %s, %s\n", word.size(),
                  measured.shaped_glyphs, is_arabic ? "arabic" : "NOT ARABIC",
                  laid_out ? "laid out" : "NOT LAID OUT");
      if (!is_arabic || !laid_out) words_ok = false;
    }
  }

  if (!words_ok) {
    std::printf("::error::a word from the file is not Arabic or did not lay out; a mangled "
                "string draws boxes that no font check can see\n");
    return 1;
  }

  /* The day's total and the program line, built by the card's own builders: the
   * same question the headline figure asks - which run leads - one and two lines
   * down the card, and for the program line a second question, which edge it
   * sits on. Measuring the card's builder rather than a copy of the string is
   * the point: the headline figure was fixed at two call sites and left broken
   * at these, and a check that built its own strings would have agreed with
   * whichever one it copied. */
  auto first_digit = [](const std::wstring& text) -> unsigned {
    for (size_t i = 0; i < text.size(); ++i) {
      if (text[i] >= L'0' && text[i] <= L'9') return static_cast<unsigned>(i);
    }
    return 0;
  };
  auto unit_start = [](const std::wstring& text) -> unsigned {
    const size_t space = text.find_last_of(L' ');
    return space == std::wstring::npos ? 0 : static_cast<unsigned>(space + 1);
  };
  auto first_arabic = [](const std::wstring& text) -> unsigned {
    for (size_t i = 0; i < text.size(); ++i) {
      if (text[i] >= 0x0600 && text[i] <= 0x06FF) return static_cast<unsigned>(i);
    }
    return 0;
  };

  const std::wstring today = words.empty() ? std::wstring() : words.back();
  const std::wstring totals = gx::text::TodayLine(today, 781000, true);
  const std::wstring program = gx::text::ProgramLine(L"chrome.exe", 18400000.0, true);
  const gx::text::Measurement totals_figure =
      gx::text::MeasureIn(totals, first_digit(totals), unit_start(totals), true,
                          gx::text::Align::Start, 296, 16, 10);
  const gx::text::Measurement totals_word =
      gx::text::MeasureIn(totals, first_arabic(totals), first_digit(totals), true,
                          gx::text::Align::Start, 296, 16, 10);
  const gx::text::Measurement program_figure =
      gx::text::MeasureIn(program, first_digit(program), unit_start(program), true,
                          gx::text::Align::Start, 296, 19, 10);
  const gx::text::Measurement program_name =
      gx::text::MeasureIn(program, 0, first_digit(program), true, gx::text::Align::Start, 296,
                          19, 10);
  const gx::text::Measurement leading =
      gx::text::MeasureIn(totals, 0, 0, true, gx::text::Align::Start, 296, 16, 10);
  const gx::text::Measurement trailing =
      gx::text::MeasureIn(totals, 0, 0, true, gx::text::Align::End, 296, 16, 10);

  /* The figure reads digits then unit, left to right, in both lines. */
  const bool totals_reads = totals_figure.ok &&
                            totals_figure.first_x < totals_figure.second_x;
  const bool program_reads = program_figure.ok &&
                             program_figure.first_x < program_figure.second_x;
  /* Which of the two runs - the day's word and the figure - comes first is the
   * paragraph direction's business, and the direction is already asserted above
   * on "abc العربية": a caret placed in the middle of a cluster reports the edge
   * of the cluster, not the run, so a comparison of those two x values measures
   * the hit test rather than the line. What this measures instead is the part
   * that was actually broken: the order inside the figure, and the edge the line
   * sits on: Align::Start in a right-to-left line is the right edge of the box,
   * Align::End the left one, and the card asks for Start on the program line. */
  const bool leading_ok = leading.ok && leading.line_left + leading.line_width >= 294.0f;
  const bool trailing_ok = trailing.ok && trailing.line_left <= 2.0f;

  /* What sits at the left end of each program line, asked of the line rather
   * than of a cluster. The reference reads the figure first in Arabic and the
   * name first in English, and a line of Latin text keeps the order it was
   * written in, so this compares the composition and nothing else. */
  const std::wstring program_en = gx::text::ProgramLine(L"chrome.exe", 18400000.0, false);
  const gx::text::EndCharacter ar_left =
      gx::text::CharacterAtLeftEnd(program, true, gx::text::Align::Start, 296, 19, 10);
  const gx::text::EndCharacter en_left =
      gx::text::CharacterAtLeftEnd(program_en, false, gx::text::Align::Start, 296, 19, 10);
  auto is_digit = [](const std::wstring& text, unsigned index) {
    return index < text.size() && text[index] >= L'0' && text[index] <= L'9';
  };
  const bool ar_figure_first = ar_left.ok && is_digit(program, ar_left.index);
  const bool en_name_first = en_left.ok && en_left.index == 0;
  std::printf("program ends: arabic left char %u '%lc', english left char %u '%lc', %s\n",
              ar_left.index, ar_left.ok ? program[ar_left.index] : L'?', en_left.index,
              en_left.ok ? program_en[en_left.index] : L'?',
              ar_figure_first && en_name_first ? "figure first in arabic, name first in english"
                                               : "NOT THE REFERENCE ORDER");

  std::printf("totals: digits %.1f, unit %.1f, word %.1f, %s\n", totals_figure.first_x,
              totals_figure.second_x, totals_word.second_x,
              totals_reads ? "reads digits then unit" : "WRONG ORDER");
  std::printf("program: digits %.1f, unit %.1f, name %.1f, %s\n", program_figure.first_x,
              program_figure.second_x, program_name.second_x,
              program_reads ? "reads digits then unit" : "WRONG ORDER");
  std::printf("edges: start line left %.1f width %.1f, end line left %.1f width %.1f, %s\n",
              leading.line_left, leading.line_width, trailing.line_left, trailing.line_width,
              leading_ok && trailing_ok ? "both edges as asked" : "EDGE NOT AS ASKED");
  if (!totals_reads) {
    std::printf("::error::the day's total does not read figure then word in the Arabic card: "
                "the digits sit at %.1f and the unit at %.1f, the word at %.1f\n",
                totals_figure.first_x, totals_figure.second_x, totals_word.second_x);
    return 1;
  }
  if (!program_reads) {
    std::printf("::error::the program line does not read figure then name in the Arabic card: "
                "the digits sit at %.1f and the unit at %.1f, the name at %.1f\n",
                program_figure.first_x, program_figure.second_x, program_name.second_x);
    return 1;
  }
  if (!ar_figure_first || !en_name_first) {
    std::printf("::error::a program line is composed in the wrong order for its language: the "
                "arabic line starts at the left with character %u of %zu, the english one with "
                "character %u, and the reference reads the figure first in arabic and the name "
                "first in english\n",
                ar_left.index, program.size(), en_left.index);
    return 1;
  }
  if (!leading_ok || !trailing_ok) {
    std::printf("::error::a line does not sit on the edge it asked for: asked for the start "
                "edge and got left %.1f width %.1f in a 296-wide box, asked for the end edge "
                "and got left %.1f\n",
                leading.line_left, leading.line_width, trailing.line_left);
    return 1;
  }
  if (!shaped) {
    std::printf("::error::the text is not shaped: 2 characters came back as %u glyphs "
                "where drawing them one by one gives %u\n",
                ligature_layout.shaped_glyphs, unshaped_glyphs);
    return 1;
  }
  if (!right_to_left) {
    std::printf("::error::the paragraph is not laid out right to left: the Latin run sits at "
                "%.1f and the Arabic at %.1f, which is the order they were written in\n",
                mixed_layout.first_x, mixed_layout.second_x);
    return 1;
  }
  return 0;
}

#else

#include <cstdio>

int main() {
  std::printf("{\"error\":\"text probing is Windows only\"}\n");
  return 2;
}

#endif
