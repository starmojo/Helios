#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The sequencer on the host (helios_seq.h, helios.c; specs/voice.md#sequencer): runs tests/scripts/seq.txt and reads
the voice's trace ("osc LO HI held N"). Four steps entered on its page while stopped (C4, a rest, C4 + G4 together,
E4) and STEPS down to 4 play round: C4, silence, C4 on OSC1 with G4 on OSC2, E4, a step every 125 ms (120 BPM, 1/16)
and each step let go at half (GATE 50 %); D4 struck while it plays moves the pattern up a whole tone; after a power
cycle the pattern is the same, from C4 again. The keys light the notes each step plays."""
import re
import subprocess
import sys


def main():
    r = subprocess.run(["sh", "tests/run_host.sh", "tests/scripts/seq.txt"], capture_output=True, text=True)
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

    def steps(t0, t1):
        return [(t, (lo, hi)) for t, lo, hi, n in tr if t0 <= t < t1 and n]

    play = steps(1500, 2500)
    pat = [(60, 60), (60, 67), (64, 64)]
    got = [p for t, p in play]
    k = pat.index(got[0]) if got and got[0] in pat else -1
    check(len(got) >= 6 and k == 0 and all(p == pat[i % 3] for i, p in enumerate(got)),
          f"C4, rest, C4 + G4, E4 round: {got[:6]}")
    starts = [t for t, p in play]
    gaps = [b - a for a, b in zip(starts, starts[1:])]
    # (a rest between C4 and C4 + G4: two steps there, one elsewhere)
    want = [250 if pat[i % 3] == (60, 60) else 125 for i in range(len(gaps))]
    check(gaps and all(abs(g - w) <= 6 for g, w in zip(gaps, want)), f"the steps on 125 ms: {gaps[:6]}")
    offs = [t for t, lo, hi, n in tr if 1500 <= t < 2500 and not n]
    check(len(offs) >= 5, f"GATE 50 %: each step let go ({len(offs)} gaps)")
    lit = {int(m.group(2), 16) for m in re.finditer(r"^\s*(\d+) ms  keys lit (0x[0-9a-f]+|0)", r.stdout, re.M)
           if 1550 <= int(m.group(1)) < 2450}
    want = {1 << 7, 1 << 7 | 1 << 14, 1 << 11, 0}   # (C4; C4 + G4; E4; dark in the gaps)
    check(lit == want, f"the keys light the steps' notes: {sorted(hex(x) for x in lit)}")
    up = [p for t, p in steps(2490, 3000)]
    check(up and set(up) <= {(62, 62), (62, 69), (66, 66)} and len(up) >= 3, f"D4: up a whole tone {up[:4]}")
    after = [p for t, p in steps(5100, 6500)]
    check(after[:3] == pat, f"after a power cycle: {after[:3]}")
    print("seq: " + ("FAIL" if fail else "ok"))
    return fail


if __name__ == "__main__":
    sys.exit(main())
