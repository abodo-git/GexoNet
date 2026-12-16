"""Two modes cannot produce the same pixels.

The card's three modes answer three different questions, so a photograph of one
mode and a photograph of another must differ. When they do not, either the mode
never reached the card or the card ignores it, and both are faults - which is why
this compares the frames instead of trusting the step that wrote the setting.

Usage: check_mode_frames.py <mode1.bmp> <mode2.bmp> [<mode1.bmp> <mode2.bmp> ...]

Exits 0 when every pair differs, 1 when a pair is identical, 2 when a frame could
not be read - "I could not look" is not "they are the same".
"""

import sys


def read(path):
    try:
        return open(path, "rb").read()
    except OSError as error:
        raise IOError("the frame could not be opened: %s" % error)


def main(argv):
    paths = argv[1:]
    if len(paths) < 2 or len(paths) % 2 != 0:
        print("::error::the mode frame check could not run: usage: "
              "check_mode_frames.py <mode1.bmp> <mode2.bmp> [pairs...]")
        return 2
    try:
        frames = [read(path) for path in paths]
    except IOError as error:
        print("::error::the mode frame check could not run: %s" % error)
        return 2
    identical = []
    for i in range(0, len(frames), 2):
        first, second = frames[i], frames[i + 1]
        same = first == second
        print("%s (%d bytes) against %s (%d bytes): %s"
              % (paths[i], len(first), paths[i + 1], len(second),
                 "IDENTICAL" if same else "different"))
        if same:
            identical.append((paths[i], paths[i + 1]))
    if identical:
        for first, second in identical:
            print("::error::two modes drew the same picture: %s and %s are identical, so the "
                  "mode never reached the card or the card ignores it" % (first, second))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
