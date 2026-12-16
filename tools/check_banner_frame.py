"""Reads the banner band out of a captured card frame and says what is in it.

The card draws its banner in the top of the window: a band of the banner colour
with the event's words in it. Every text check in this repository measures the
string the card composes, not the pixels it ends up on, so a banner that is
drawn and then painted over passes all of them and shows nothing - which is what
happened, and what a frame caught and the checks did not.

Two counts, both against the colours the card draws with:
  - pixels of the banner colour: the band exists at all
  - pixels of the card's text colour: the band has words in it

A band with no words in it is the fault. This is not an image diff and needs no
reference: it asks whether the band carries the text colour at all.

Usage: check_banner_frame.py <frame.bmp> [--rows 20]

Three exits, because "I could not look" and "I looked and it is wrong" are
different facts and a caller that reports the first as the second is reporting a
measurement it never took:
  0  measured, both counts clear their floor
  1  measured, and the band or its words are missing
  2  could not measure at all: no file, not a BMP, nothing to read
"""

import struct
import sys

# What the card draws with, from app/windows/runner/native_card.cpp.
BANNER = (0x4A, 0x33, 0x18)
TEXT = (0xE8, 0xE9, 0xEB)
NEAR = 24          # antialiasing moves a pixel a little; a wrong colour moves it far
BANNER_FLOOR = 200  # the band is most of a row across, so this is a low bar
# A ten-pixel line of words is tens of pixels, not hundreds: the first frame that
# carried its words read 56, and the frame that carried none read 0. The floor
# sits between those two measurements rather than at a number picked from what a
# bigger font would have produced.
TEXT_FLOOR = 25


class CannotMeasure(Exception):
    """The frame could not be read, so nothing was measured."""


def read_rows(path):
    """The frame's pixels, top row first, as (r, g, b) tuples."""
    try:
        data = open(path, "rb").read()
    except OSError as error:
        raise CannotMeasure("the frame could not be opened: %s" % error)
    if len(data) < 54 or data[:2] != b"BM":
        raise CannotMeasure("the file is not a BMP, so there are no pixels to read")
    offset = struct.unpack("<I", data[10:14])[0]
    width, height = struct.unpack("<ii", data[18:26])
    stride = ((width * 3 + 3) // 4) * 4
    rows = []
    for y in range(abs(height)):
        base = offset + y * stride
        rows.append([tuple(reversed(data[base + x * 3:base + x * 3 + 3])) for x in range(width)])
    if height > 0:  # a BMP stores its rows bottom-up
        rows.reverse()
    return rows


def near(pixel, colour):
    return all(abs(pixel[i] - colour[i]) <= NEAR for i in range(3))


def main(argv):
    if len(argv) < 2:
        print("::error::the banner frame check could not run: usage: "
              "check_banner_frame.py <frame.bmp> [--rows N]")
        return 2
    path = argv[1]
    rows = 20
    if "--rows" in argv:
        rows = int(argv[argv.index("--rows") + 1])
    try:
        frame = read_rows(path)
    except CannotMeasure as error:
        print("::error::the banner frame check could not run: %s" % error)
        return 2
    band = frame[:rows]
    banner = sum(1 for row in band for pixel in row if near(pixel, BANNER))
    text = sum(1 for row in band for pixel in row if near(pixel, TEXT))
    print("%s: banner-colour pixels %d, text-colour pixels %d in the top %d rows"
          % (path, banner, text, rows))
    if banner < BANNER_FLOOR:
        print("::error::the banner band is not there: the top %d rows carry %d pixels of the "
              "banner colour" % (rows, banner))
        return 1
    if text < TEXT_FLOOR:
        print("::error::the banner band has no words in it: %d pixels of the text colour where a "
              "line of words is hundreds. The band is drawn and something is painted over it, or "
              "the text is drawn in a colour the band swallows" % text)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
