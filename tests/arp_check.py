#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The arpeggiator on the host (helios_arp.h, helios.c; specs/voice.md#arpeggiator): runs tests/scripts/arp.txt and
reads the voice's trace ("osc LO HI held N"): with ARP on and C4 E4 G4 held, the voice plays C E G round (UP) a step
every 125 ms (120 BPM, 1/16); HOLD keeps the whole chord for it after the keys are let go; DOWN over two octaves walks
G5 .. C4; ARP off, the chord HOLD keeps sounds as before (OSC1 the lowest, OSC2 the highest)."""
import re
import subprocess
import sys


def main():
    r = subprocess.run(["sh", "tests/run_host.sh", "tests/scripts/arp.txt"], capture_output=True, text=True)
    if r.returncode:
        print(r.stdout, r.stderr)
        return 1
    tr = [(int(m.group(1)), int(m.group(2)), int(m.group(3)), int(m.group(4)))
          for m in re.finditer(r"^\s*(\d+) ms  osc (\d+) (\d+) held (\d+)", r.stdout, re.M)]
    fail = 0

    def check(ok, what):
        nonlocal fail
        fail |= not ok
        print(f"{what} {'ok' if ok else 'FAIL'}")

    up = [(t, lo) for t, lo, hi, n in tr if 500 <= t < 2600 and lo == hi]
    notes = [n for t, n in up]
    check(len(notes) >= 15 and all(n == (60, 64, 67)[i % 3] for i, n in enumerate(notes)),
          f"UP: C E G round, {len(notes)} steps {notes[:7]}")
    gaps = [b[0] - a[0] for a, b in zip(up, up[1:])]
    mean = sum(gaps) / len(gaps) if gaps else 0   # (the trace is the main loop's, a ms or a few late: the mean)
    check(gaps and 124 <= mean <= 126 and all(118 <= g <= 132 for g in gaps),
          f"a step every 125 ms: {mean:.1f} on average, {min(gaps)}..{max(gaps)} ms as traced")
    after = [lo for t, lo, hi, n in tr if 2200 <= t < 2600]
    check(len(after) >= 3 and set(after) == {60, 64, 67}, f"HOLD keeps the chord for it: {after}")
    down = [lo for t, lo, hi, n in tr if 2700 <= t < 3500]
    walk = [79, 76, 72, 67, 64, 60]
    k = walk.index(down[0]) if down and down[0] in walk else -1
    check(k >= 0 and all(n == walk[(k + i) % 6] for i, n in enumerate(down)), f"DOWN over two octaves: {down[:7]}")
    last = [(lo, hi) for t, lo, hi, n in tr if 3500 <= t < 4000]
    check(last and last[-1] == (60, 67), f"ARP off: the chord as before, OSC1 / OSC2 {last[-1] if last else None}")
    print("arp: " + ("FAIL" if fail else "ok"))
    return fail


if __name__ == "__main__":
    sys.exit(main())
