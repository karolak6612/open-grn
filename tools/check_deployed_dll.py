"""Report whether a deployed granny.dll contains diagnostic logging.

Checks binary string markers for diagnostic logging builds.

Usage:
    python tools/check_deployed_dll.py path/to/granny.dll
"""
import os
import sys

MARKERS = [
    (b"=== granny.dll log start ===", "log header"),
    (b"granny.log", "log filename"),
    (b"GRANNY_LOG_MASK", "category mask env var"),
    (b"GRANNY_LOG_PATH", "log path env var"),
]


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    path = sys.argv[1]
    if not os.path.isfile(path):
        print("not found: %s" % path)
        return 2

    blob = open(path, "rb").read()
    print("file : %s" % path)
    print("size : %d bytes" % len(blob))

    found = [(m, label) for m, label in MARKERS if m in blob]
    for m, label in MARKERS:
        print("  %-26s %s" % (label, "present" if (m, label) in found else "ABSENT"))

    if len(found) == len(MARKERS):
        print("\nVERDICT: logging build.")
        return 0
    if not found:
        print("\nVERDICT: standard release build (logging disabled).")
        return 1
    print("\nVERDICT: partial marker match.")
    return 1


if __name__ == "__main__":
    sys.exit(main())
