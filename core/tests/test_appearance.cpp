/* The colours are his to choose; a pair he cannot read is refused when it is
 * saved, by number. These are the numbers. */
#include "common/appearance.h"

#include "test_util.h"

#include <string>

namespace {

gx::Rgb Hex(const char* text) {
  gx::Rgb c;
  CHECK(gx::ParseHexColour(text, &c));
  return c;
}

}  // namespace

TEST(contrast_of_black_on_white_is_twenty_one_to_one) {
  const double ratio = gx::ContrastRatio(Hex("#000000"), Hex("#FFFFFF"));
  CHECK(ratio > 20.99 && ratio < 21.01);
}

TEST(contrast_of_a_colour_with_itself_is_one) {
  const double ratio = gx::ContrastRatio(Hex("#2F9E8F"), Hex("#2F9E8F"));
  CHECK(ratio > 0.99 && ratio < 1.01);
}

TEST(a_hex_colour_with_or_without_the_hash_is_read) {
  gx::Rgb a;
  gx::Rgb b;
  CHECK(gx::ParseHexColour("#2F9E8F", &a));
  CHECK(gx::ParseHexColour("2f9e8f", &b));
  CHECK_EQ(a.r, b.r);
  CHECK_EQ(a.g, b.g);
  CHECK_EQ(a.b, b.b);
  CHECK(!gx::ParseHexColour("2f9e8", &a));
  CHECK(!gx::ParseHexColour("#2f9ezz", &a));
  CHECK(!gx::ParseHexColour("", &a));
}

TEST(the_defaults_are_allowed) {
  const gx::Appearance appearance;
  CHECK_EQ(gx::CheckAppearance(appearance), std::string());
}

TEST(text_too_close_to_the_background_is_refused_by_number) {
  gx::Appearance appearance;
  appearance.text = "#2A2C30"; /* a shade off the default background */
  const std::string refusal = gx::CheckAppearance(appearance);
  CHECK(!refusal.empty());
  /* A code, not a sentence: the window writes the words in its own language.
   * It names the pair, the ratio measured and the floor. */
  CHECK(refusal.rfind("contrast:text_on_background:", 0) == 0);
  CHECK(refusal.find(":4.5") != std::string::npos);
}

TEST(a_download_colour_that_disappears_into_the_ground_is_refused) {
  gx::Appearance appearance;
  appearance.down = "#20242A";
  const std::string refusal = gx::CheckAppearance(appearance);
  CHECK(refusal.rfind("contrast:down_on_background:", 0) == 0);
  CHECK(refusal.find(":3.0") != std::string::npos);
}

TEST(the_two_directions_are_not_held_to_a_brightness_floor_against_each_other) {
  /* The shipped palette is 1.1 to 1 by luminance and obviously two colours, and
   * each figure is named in words beside it, so colour is never the only cue. */
  gx::Appearance appearance;
  const double shipped = gx::ContrastRatio(Hex("#2F9E8F"), Hex("#D98324"));
  CHECK(shipped < 1.5);
  CHECK_EQ(gx::CheckAppearance(appearance), std::string());
}

TEST(a_colour_that_is_not_a_colour_is_refused) {
  gx::Appearance appearance;
  appearance.up = "teal";
  CHECK_EQ(gx::CheckAppearance(appearance), std::string("colour:up"));
}

TEST(a_view_or_a_bar_shape_outside_the_offered_ones_is_refused) {
  gx::Appearance appearance;
  appearance.view = static_cast<gx::StripView>(7);
  CHECK(!gx::CheckAppearance(appearance).empty());
  gx::Appearance bars;
  bars.bars = static_cast<gx::BarStyle>(9);
  CHECK(!gx::CheckAppearance(bars).empty());
}

TEST(readable_colours_of_his_own_are_allowed) {
  gx::Appearance appearance;
  appearance.background = "#101010";
  appearance.text = "#F5F5F5";
  appearance.down = "#00C2A8";
  appearance.up = "#FFB000";
  CHECK_EQ(gx::CheckAppearance(appearance), std::string());
}

TEST(appearance_refuses_a_mode_outside_the_three) {
  gx::Appearance a;
  a.mode = gx::StripMode::WhatsLeft;
  CHECK(gx::CheckAppearance(a).empty());
  a.mode = static_cast<gx::StripMode>(3);
  CHECK(gx::CheckAppearance(a) == "mode:range");
  a.mode = static_cast<gx::StripMode>(-1);
  CHECK(gx::CheckAppearance(a) == "mode:range");
}
