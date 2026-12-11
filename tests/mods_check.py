#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""FILTER FM (helios_voice.h) on the host, dry: runs tests/scripts/mods.txt, C4 held (OSC1's saw at 8' heard alone,
OSC2's pulse at 16' only its modulator: a harmonic series on C3; VINTAGE 0), and reads build/host/dinghy.wav. A sound is
compared with HeliOS's by its first 48 harmonics (dB, each floored 40 dB under the loudest, the RMS of the
differences):
  - FILTER FM all the way: 6 dB or more off HeliOS's, its level within 6 dB of it (grit, not a boom);
  - FILTER FM all the way with RESO all the way, on the ladder, the 12 dB and the high-pass: never clips, never
    falls silent, no DC."""
import math
import os
import struct
import subprocess
import sys
import wave

FS = 44100
F0 = 130.81
NOTES = {"A": 200, "D": 1500, "E": 2800, "F": 4200, "G": 5600}


def harmonics(x):
    n = len(x)
    w = [0.5 - 0.5 * math.cos(2 * math.pi * i / (n - 1)) for i in range(n)]
    xs = [v * w[i] for i, v in enumerate(x)]
    out = []
    for k in range(1, 49):
        c = 2 * math.cos(2 * math.pi * k * F0 / FS)
        s1 = s2 = 0.0
        for v in xs:
            s1, s2 = v + c * s1 - s2, s1
        out.append(20 * math.log10(math.sqrt(max(s1 * s1 + s2 * s2 - c * s1 * s2, 0.0)) / (n / 4) / 32767 + 1e-12))
    top = max(out)
    return [max(v, top - 40) for v in out]


def dist(a, b):
    return math.sqrt(sum((p - q) ** 2 for p, q in zip(a, b)) / len(a))


def main():
    env = dict(os.environ, HOST_CFLAGS="-DHELIOS_DRY")
    r = subprocess.run(["sh", "tests/run_host.sh", "tests/scripts/mods.txt"], capture_output=True, text=True, env=env)
    if r.returncode:
        print(r.stdout, r.stderr)
        return 1
    with wave.open("build/host/dinghy.wav") as w:
        n = w.getnframes()
        left = struct.unpack(f"<{2 * n}h", w.readframes(n))[0::2]

    def seg(t0, a, b):
        return left[(t0 + a) * FS // 1000:(t0 + b) * FS // 1000]

    held = {k: harmonics(seg(t, 700, 850)) for k, t in NOTES.items() if k in "AD"}
    lvl = {}
    for k, t in NOTES.items():
        x = seg(t, 0, 1000)
        lvl[k] = {"rms": 20 * math.log10(math.sqrt(sum(v * v for v in x) / len(x)) / 32767 + 1e-12),
                  "peak": max(abs(v) for v in x) / 32767, "dc": sum(x) / len(x) / 32767}
        print(f"{k}  rms {lvl[k]['rms']:6.1f} dB  peak {lvl[k]['peak']:.2f}  dc {lvl[k]['dc']:+.4f}")
    d = dist(held["D"], held["A"])
    print(f"FILTER FM {d:5.1f} dB off HeliOS")
    fail = 0

    def check(ok, what):
        nonlocal fail
        fail |= not ok
        print(f"{what} {'ok' if ok else 'FAIL'}")

    check(d >= 6 and abs(lvl["D"]["rms"] - lvl["A"]["rms"]) <= 6, "FILTER FM: another sound at the same level")
    check(all(lvl[k]["peak"] < 0.99 and lvl[k]["rms"] > -40 and abs(lvl[k]["dc"]) < 0.01 for k in "DEFG"),
          "FILTER FM with RESO all the way, three filters: no clip, no silence, no DC")
    print("mods: " + ("FAIL" if fail else "ok"))
    return fail


if __name__ == "__main__":
    sys.exit(main())
