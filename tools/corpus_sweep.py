"""Run batch asset loading sweep over GRN assets.

Automates test execution across asset directories and packages.

Usage:
    python tools/corpus_sweep.py <granny.dll> [--limit N] [--out report.txt]
"""
import argparse
import os
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SWEEP = os.path.join(REPO, "build", "x86-debug", "tests", "test_corpus_sweep.exe")
PAK_SWEEP = os.path.join(REPO, "build", "x86-debug", "tests", "test_pak_sweep.exe")
ASSETS = os.path.join(REPO, "GRN_assets")


def build_list(limit):
    names = sorted(n for n in os.listdir(ASSETS) if n.lower().endswith(".grn"))
    if limit:
        names = names[:limit]
    listfile = os.path.join(REPO, "build", "corpus_list.txt")
    with open(listfile, "w", encoding="utf-8") as f:
        for n in names:
            f.write("GRN_assets/%s\n" % n)
    return listfile, names


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("dll", help="Path to granny.dll library")
    ap.add_argument("--limit", type=int, default=0, help="Maximum number of assets to process")
    ap.add_argument("--out", default=None, help="Output transcript path")
    ap.add_argument("--keep-open", action="store_true",
                    help="Keep models/sequences open across iterations")
    ap.add_argument("--pak", metavar="DIR", default=None,
                    help="Directory containing archive packages")
    ap.add_argument("--entity", action="store_true",
                    help="Instantiate as composite entity hierarchy")
    args = ap.parse_args()

    if args.pak:
        listfile, names = None, None
        total = 1 << 30
        print("sweeping PAK: %s" % args.pak)
    else:
        if not os.path.isdir(ASSETS):
            print("Asset directory not found: %s" % ASSETS)
            return 1
        listfile, names = build_list(args.limit)
        total = len(names)
        print("corpus: %d assets" % total)

    failures = []
    transcript = []
    start = 0
    restarts = 0
    while start < total:
        if args.pak:
            cmd = [PAK_SWEEP, args.dll, args.pak, str(start),
                   "2" if args.entity else "0"]
        else:
            cmd = [SWEEP, args.dll, listfile, str(start),
                   ("2" if args.entity else ("1" if args.keep_open else "0"))]
        proc = subprocess.run(cmd, cwd=REPO, capture_output=True, text=True,
                              errors="replace")
        out = proc.stdout
        transcript.append(out)

        last_idx, last_name = None, None
        for line in out.splitlines():
            if line.startswith("IDX "):
                parts = line.split(" ", 2)
                last_idx, last_name = int(parts[1]), parts[2]

        if args.pak:
            for line in out.splitlines():
                if line.startswith("PAK entries: "):
                    total = int(line.split(": ", 1)[1])
                    break
        if proc.returncode == 0 and "SWEEP COMPLETE" in out:
            break

        if last_idx is None:
            print("sweep failed to start (rc=%d): %s" % (proc.returncode, proc.stderr[:400]))
            break

        failures.append((last_idx, last_name, proc.returncode))
        print("  FAIL idx=%d rc=%d %s" % (last_idx, proc.returncode, last_name))
        start = last_idx + 1
        restarts += 1
        if restarts > 400:
            print("too many failures; stopping")
            break

    if args.out:
        with open(args.out, "w", encoding="utf-8") as f:
            f.write("".join(transcript))

    print("\n%d failed asset(s) out of %d" % (len(failures), total))
    for idx, name, rc in failures:
        print("  [%d] rc=%d %s" % (idx, rc, name))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
