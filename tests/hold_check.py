#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Check the voice's OSC1, OSC2 and held-note trace throughout tests/scripts/hold.txt."""
import re
import subprocess
import sys


def main():
    r = subprocess.run(["sh", "tests/run_host.sh", "tests/scripts/hold.txt"], capture_output=True, text=True)
    if r.returncode:
        print(r.stdout, r.stderr)
        return 1
    states = [tuple(map(int, m.groups()))
              for m in re.finditer(r"^\s*(\d+) ms  osc (\d+) (\d+) held (\d+)$", r.stdout, re.M)]
    fail = 0
    for t, expected, what in (
        (600, (48, 48, 1), "released MIDI C3 stays"),
        (900, (48, 64, 2), "C3 and E4 stay"),
        (1200, (48, 67, 2), "G4 replaces E4"),
        (1450, (48, 64, 3), "newest E4 takes OSC2 while G4 is down"),
        (1650, (48, 64, 2), "releasing the older key leaves E4 latched"),
        (1900, (48, 43, 2), "a melody below the bass leaves OSC1 on C3"),
        (2050, (48, 43, 2), "the bass struck again keeps its role while down"),
        (2150, (43, 43, 1), "the bass let go ends it; the melody stays"),
        (2350, (64, 43, 2), "the next note is the new bass, the melody stays on OSC2"),
        (2450, (64, 64, 1), "HOLD off leaves the key still down"),
        (2600, (0, 0, 0), "releasing that key closes the gate"),
        (2950, (60, 67, 2), "HOLD started over a chord keeps its outer notes"),
        (3100, (0, 0, 0), "MIDI All Notes Off clears the latch"),
        (3300, (62, 62, 1), "new bass after All Notes Off"),
        (3500, (0, 0, 0), "HOLD off releases the bass"),
        (3950, (48, 55, 2), "a new bass and melody under HOLD"),
        (4150, (48, 48, 1), "the melody struck again and let go: OSC2 back on the bass"),
        (4350, (0, 0, 0), "the bass struck again and let go: silence"),
        (4500, (50, 50, 1), "HOLD still on: the next note is pinned"),
        (4700, (0, 0, 0), "HOLD off releases it"),
    ):
        state = next((s[1:] for s in reversed(states) if s[0] <= t), None)
        ok = state == expected
        fail |= not ok
        print(f"{t:5} ms  {what}: {state} {'ok' if ok else f'FAIL, want {expected}'}")
    print("hold: " + ("FAIL" if fail else "ok"))
    return fail


if __name__ == "__main__":
    sys.exit(main())
