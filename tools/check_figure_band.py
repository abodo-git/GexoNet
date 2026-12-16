"""Compares the figure band of two card frames.

The band is rows 18-50 of the 320x190 card, the strip the leading figure is drawn
in. A no-limit frame that still shows the limit differs from the limit frame only
lower down (the "Today" line moves every second), so comparing whole pictures
passed while both drew "120 GB Left". This compares the band itself.

Exit codes: 0 the band differs, 1 the band is identical, 2 the frames could not
be read.
"""
import struct
import sys

BAND_TOP = 18
BAND_BOTTOM = 50


def read_bmp(path):
    with open(path, "rb") as handle:
        data = handle.read()
    if data[:2] != b"BM":
        raise ValueError("%s is not a BMP" % path)
    offset = struct.unpack_from("<I", data, 10)[0]
    width = struct.unpack_from("<i", data, 18)[0]
    height = struct.unpack_from("<i", data, 22)[0]
    depth = struct.unpack_from("<H", data, 28)[0]
    if depth != 24:
        raise ValueError("%s is %d bits per pixel, not 24" % (path, depth))
    stride = ((width * 3 + 3) // 4) * 4
    bottom_up = height > 0
    height = abs(height)
    rows = []
    for y in range(height):
        start = offset + y * stride
        rows.append(data[start:start + width * 3])
    if bottom_up:
        rows.reverse()
    return width, height, rows


def band(path):
    width, height, rows = read_bmp(path)
    top = max(0, min(BAND_TOP, height - 1))
    bottom = max(top, min(BAND_BOTTOM, height - 1))
    return width, rows[top:bottom + 1]


def main(argv):
    if len(argv) != 3:
        print("usage: check_figure_band.py <with-limit.bmp> <without-limit.bmp>")
        return 2
    try:
        width_a, band_a = band(argv[1])
        width_b, band_b = band(argv[2])
    except (OSError, ValueError, struct.error) as problem:
        print("could not read the frames: %s" % problem)
        return 2
    if width_a != width_b or len(band_a) != len(band_b):
        print("%s and %s are not the same shape" % (argv[1], argv[2]))
        return 2
    differing = sum(
        1
        for row_a, row_b in zip(band_a, band_b)
        for x in range(width_a)
        if row_a[x * 3:x * 3 + 3] != row_b[x * 3:x * 3 + 3]
    )
    print(
        "%s against %s, figure band rows %d-%d: %d differing pixels"
        % (argv[1], argv[2], BAND_TOP, BAND_BOTTOM, differing)
    )
    if differing == 0:
        print(
            "the figure band is identical, so the no-limit frame is still drawing a "
            "figure and no limit-free card was photographed"
        )
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
