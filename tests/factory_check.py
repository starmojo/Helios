#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The factory sounds and INIT (firmware/src/helios.c, specs/presets.md) on the host: runs tests/scripts/factory.txt,
each sound loaded and C4 held 1.5 s, and reads build/host/dinghy.wav. Each must load under its name, sound (RMS of its loudest quarter
second over -40 dB), never clip, carry no DC, and sit within 10 dB of HeliOS's level (02 to 15 against 01, so a preset change
does not jump). INIT must be a plain start: its level as well, and the filter open: its brightest harmonic over 6 kHz within
12 dB of its brightest under 1.1 kHz, each times its number (a saw's 1/k undone). Two in-tune saws at a free-running phase
apart make a comb that nulls some harmonics (a power share over 2 kHz fell from -8 to -17 dB as the phases fell, a check
on the 10th harmonic fell into a null): the brightest of a band is a comb's peak, where the filter's own response shows
(open: -2 .. -9 dB; the filter at 2.6 kHz: ~-30)."""
import math
import struct
import subprocess
import sys
import wave

FS = 44100
F0 = 261.63
NAMES = ["HeliOS", "FAT BASS", "GLIDE BASS", "CROSS MOD", "DRONE", "THROW LEAD", "METAL BITE", "ACID", "SOFT PAD",
         "PLUCK", "BELLS", "ORGAN", "WOBBLE", "WIND", "STRINGS", "INIT"]


def harm(x, k):
    c = 2 * math.cos(2 * math.pi * k * F0 / FS)
    s1 = s2 = 0.0
    for v in x:
        s1, s2 = v + c * s1 - s2, s1
    return max(s1 * s1 + s2 * s2 - c * s1 * s2, 0.0)


def top_over_bottom(x):
    """the brightest harmonic 23..60 (6 .. 15.7 kHz) against the brightest 1..4, each x k, dB: INIT is periodic in C4"""
    lv = {k: harm(x, k) * k * k for k in list(range(1, 5)) + list(range(23, 61))}
    return 10 * math.log10(max(lv[k] for k in range(23, 61)) / max(lv[k] for k in range(1, 5)) + 1e-20)


def main():
    r = subprocess.run(["sh", "tests/run_host.sh", "tests/scripts/factory.txt"], capture_output=True, text=True)
    if r.returncode:
        print(r.stdout, r.stderr)
        return 1
    fail = 0
    loaded = [l for l in r.stdout.splitlines() if " ms  LOADED " in l or " ms  INIT " in l]
    got = [l.split(": preset")[0].split(" ", 4)[-1] for l in loaded]
    ok = len(got) == len(NAMES) and all(g.endswith(n) or (n == "INIT" and g.startswith("INIT")) for g, n in zip(got, NAMES))
    fail |= not ok
    print(f"loaded in order: {ok and 'ok' or 'FAIL ' + repr(got)}")
    with wave.open("build/host/dinghy.wav") as w:
        n = w.getnframes()
        left = struct.unpack(f"<{2 * n}h", w.readframes(n))[0::2]
    lv = []
    for i, name in enumerate(NAMES):
        t0 = 100 + 3200 * i + 200
        x = left[t0 * FS // 1000:(t0 + 1500) * FS // 1000]
        win = FS // 4                              # (the loudest quarter second: a pluck is loud only at its start)
        rms = max(20 * math.log10(math.sqrt(sum(v * v for v in x[a:a + win]) / win) / 32767 + 1e-12)
                  for a in range(0, len(x) - win + 1, win // 2))
        peak = max(abs(v) for v in x) / 32767
        dc = sum(x) / len(x) / 32767
        lv.append(rms)
        ok = rms > -40 and peak < 0.99 and abs(dc) < 0.01 and abs(rms - lv[0]) <= 10
        fail |= not ok
        print(f"{i + 1:02} {name:11} rms {rms:6.1f} dB  peak {peak:.2f}  dc {dc:+.4f}  {'ok' if ok else 'FAIL'}")
    t0 = 100 + 3200 * 15 + 200 + 500
    x = left[t0 * FS // 1000:(t0 + 500) * FS // 1000]
    tb = top_over_bottom(x)
    ok = tb >= -12
    fail |= not ok
    print(f"INIT: its brightest harmonic over 6 kHz {tb:+.1f} dB against its brightest under 1.1 kHz (open filter) "
          f"{'ok' if ok else 'FAIL'}")
    print("factory: " + ("FAIL" if fail else "ok"))
    return fail


if __name__ == "__main__":
    sys.exit(main())
