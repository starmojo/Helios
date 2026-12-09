#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Helios's SPACE echo spiral on the host (specs/screen.md, SPACE echo): runs tests/scripts/arms.txt and checks the
arms the notes take (helios.c, host builds: "echo arm A note N"):
  - a drone held past the echo's life keeps its arm: a second key on top of it takes another (the author's bug);
  - twelve keys one after another take ten different arms, then retrigger the oldest; never more than ten."""
import re
import subprocess
import sys

SCRIPT = "tests/scripts/arms.txt"
DRONE, SECOND, STRUM = 1000, 9000, 16000


def main():
    r = subprocess.run(["sh", "tests/run_host.sh", SCRIPT], capture_output=True, text=True)
    if r.returncode:
        print(r.stdout, r.stderr)
        return 1
    arms = [(int(m.group(1)), int(m.group(2)), int(m.group(3)))
            for m in re.finditer(r"^\s*(\d+) ms  echo arm (\d+) note (\d+)", r.stdout, re.M)]
    fail = 0
    drone = [a for t, a, n in arms if DRONE <= t < DRONE + 100]
    second = [a for t, a, n in arms if SECOND <= t < SECOND + 100]
    ok = len(drone) == 1 and len(second) == 1 and drone[0] != second[0]
    fail |= not ok
    print(f"drone: arm {drone}, a second key {SECOND - DRONE} ms later: arm {second} {'ok' if ok else 'FAIL'}")
    strum = [a for t, a, n in arms if t >= STRUM]
    ok = len(strum) == 12 and len(set(strum[:10])) == 10 and all(0 <= a < 10 for a in strum) \
        and strum[10] in strum[:10] and strum[11] in strum[:10]
    fail |= not ok
    print(f"twelve keys: arms {strum} {'ok' if ok else 'FAIL'}")
    print("arms: " + ("FAIL" if fail else "ok"))
    return fail


if __name__ == "__main__":
    sys.exit(main())
