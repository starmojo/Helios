#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""HOLD on the host (helios.c play(), host builds print "on N ..." with the notes on after each one struck): runs
tests/scripts/hold.txt and checks that HOLD keeps the last two notes struck, not every one (the author's bug: all
the keys stayed lit and the first two kept sounding), and that a key still down keeps its note."""
import re
import subprocess
import sys


def main():
    r = subprocess.run(["sh", "tests/run_host.sh", "tests/scripts/hold.txt"], capture_output=True, text=True)
    if r.returncode:
        print(r.stdout, r.stderr)
        return 1
    ons = [(int(m.group(1)), [int(n) for n in m.group(2).split()])
           for m in re.finditer(r"^\s*(\d+) ms  on((?: \d+)*)$", r.stdout, re.M)]
    fail = 0
    for t, notes in ons:
        if t >= 2500:
            break
        ok = len(notes) <= 2
        fail |= not ok
        print(f"{t:5} ms  on {notes} (two at most) {'ok' if ok else 'FAIL'}")
    four = [n for t, n in ons if t < 2500]
    ok = len(four) == 4 and len(four[3]) == 2 and four[3][0] == max(four[2])   # (keys going up: the 3rd and the 4th)
    fail |= not ok
    print(f"four keys: the last two stay, {four[-1] if four else []} {'ok' if ok else 'FAIL'}")
    held = [(t, n) for t, n in ons if t >= 2500]
    ok = len(ons) == 7 and len(held) == 3 and all(max(held[0][1]) in n for t, n in held) and all(len(n) <= 3 for t, n in held)
    fail |= not ok
    print(f"a key held: {held} (its note stays) {'ok' if ok else 'FAIL'}")
    print("hold: " + ("FAIL" if fail else "ok"))
    return fail


if __name__ == "__main__":
    sys.exit(main())
