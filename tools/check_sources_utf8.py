#!/usr/bin/env python3
"""Checks that every source file the compiler reads is UTF-8, and that the build
tells the compiler so.

This exists because the card drew Arabic as empty boxes for a whole morning
while the font, the shaping and the check were all correct: the Arabic words were
wide literals in a UTF-8 file with no byte order mark, and MSVC assumed the
system code page and compiled them into code points no font has.

The failure is a fact about files, so it is checked as one:

  1. every .c/.cc/.cpp/.h/.hpp under the directories given is valid UTF-8;
  2. a file that contains non-ASCII bytes either starts with a byte order mark or
     is compiled by a build that passes /utf-8 - because without one of those the
     compiler is free to assume the system code page.

  tools/check_sources_utf8.py --root . --cmake app/windows/runner/CMakeLists.txt
                              --cmake core/CMakeLists.txt

Exit codes: 0 every file is safe, 1 a file is not, 2 nothing could be read.
"""

import argparse
import os
import sys


def read_bytes(path):
    with open(path, "rb") as handle:
        return handle.read()


def is_utf8(data):
    try:
        data.decode("utf-8")
        return True
    except UnicodeDecodeError:
        return False


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", default=".")
    parser.add_argument("--cmake", action="append", default=[],
                        help="a CMakeLists that may pass /utf-8 for the files it builds")
    args = parser.parse_args()

    utf8_flag = False
    for path in args.cmake:
        if os.path.exists(path):
            text = read_bytes(path).decode("utf-8", "replace")
            if "/utf-8" in text:
                utf8_flag = True

    suffixes = (".c", ".cc", ".cpp", ".h", ".hpp")
    checked = 0
    problems = []
    for base, _dirs, files in os.walk(args.root):
        if os.sep + "build" in base or os.sep + "ephemeral" in base:
            continue
        for name in sorted(files):
            if not name.endswith(suffixes):
                continue
            path = os.path.join(base, name)
            data = read_bytes(path)
            checked += 1
            if not is_utf8(data):
                problems.append(f"{path}: not valid UTF-8")
                continue
            has_non_ascii = any(byte > 0x7F for byte in data)
            if not has_non_ascii:
                continue
            if data.startswith(b"\xef\xbb\xbf") or utf8_flag:
                continue
            problems.append(
                f"{path}: non-ASCII bytes with no byte order mark, and no build passes /utf-8")

    if checked == 0:
        print("no source files found; the check measured nothing")
        return 2
    print(f"checked {checked} source files; /utf-8 in the build: {utf8_flag}")
    for problem in problems:
        print(problem)
    if problems:
        print(f"::error::{len(problems)} source file(s) could be read by the compiler as the "
              f"system code page, which turns every non-ASCII literal into rubbish")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
