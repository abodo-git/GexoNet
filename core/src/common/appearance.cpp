#include "common/appearance.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gx {

namespace {

int HexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

double Channel(int value) {
  const double s = static_cast<double>(value) / 255.0;
  return s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4);
}

double Luminance(const Rgb& c) {
  return 0.2126 * Channel(c.r) + 0.7152 * Channel(c.g) + 0.0722 * Channel(c.b);
}

std::string Sentence(const char* first, const char* second, double ratio, double floor) {
  char buf[256];
  std::snprintf(buf, sizeof(buf),
                "%s and %s are too close to tell apart: %.1f to 1, and %.1f is the least "
                "this needs. Nothing was changed.",
                first, second, ratio, floor);
  return std::string(buf);
}

}  // namespace

bool ParseHexColour(const std::string& text, Rgb* out) {
  std::string digits = text;
  if (!digits.empty() && digits.front() == '#') digits.erase(digits.begin());
  if (digits.size() != 6 || out == nullptr) return false;
  int values[6];
  for (size_t i = 0; i < 6; ++i) {
    values[i] = HexDigit(digits[i]);
    if (values[i] < 0) return false;
  }
  out->r = values[0] * 16 + values[1];
  out->g = values[2] * 16 + values[3];
  out->b = values[4] * 16 + values[5];
  return true;
}

double ContrastRatio(const Rgb& a, const Rgb& b) {
  const double first = Luminance(a);
  const double second = Luminance(b);
  const double lighter = std::max(first, second);
  const double darker = std::min(first, second);
  return (lighter + 0.05) / (darker + 0.05);
}

std::string CheckAppearance(const Appearance& appearance) {
  const int view = static_cast<int>(appearance.view);
  if (view < 0 || view > 2) return "the view has to be one of the three the strip offers";
  const int bars = static_cast<int>(appearance.bars);
  if (bars < 0 || bars > 2) return "the bars have to be one of the three shapes offered";

  Rgb background;
  Rgb text;
  Rgb down;
  Rgb up;
  if (!ParseHexColour(appearance.background, &background)) return "the background colour is not a colour";
  if (!ParseHexColour(appearance.text, &text)) return "the text colour is not a colour";
  if (!ParseHexColour(appearance.down, &down)) return "the download colour is not a colour";
  if (!ParseHexColour(appearance.up, &up)) return "the upload colour is not a colour";

  /* Text on the strip's own ground, at the standard's floor for body text. */
  const double text_ratio = ContrastRatio(text, background);
  if (text_ratio < 4.5) return Sentence("the text colour", "the background", text_ratio, 4.5);
  /* The two directions are drawn, not read, so the graphical floor applies. */
  const double down_ratio = ContrastRatio(down, background);
  if (down_ratio < 3.0) return Sentence("the download colour", "the background", down_ratio, 3.0);
  const double up_ratio = ContrastRatio(up, background);
  if (up_ratio < 3.0) return Sentence("the upload colour", "the background", up_ratio, 3.0);
  /* The two directions are not held to a luminance floor against each other.
   * Contrast ratio measures brightness alone, so it would reject the palette the
   * product already ships: its teal and its amber are 1.1 to 1 by luminance and
   * obviously different colours to a person. What keeps the two apart on the
   * strip is that each figure is named in words beside it, so colour is never
   * the only cue. That is a rule about the layout, and the layout test holds it. */
  return std::string();
}

}  // namespace gx
