#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The ladder's resonance (helios_dsp.h, lad_coef; helios_voice.h) on the host, dry: runs tests/scripts/reso.txt, one
saw (C4's key, OSC1 at HeliOS's 16': 131 Hz) through the 24 dB ladder, and reads build/host/dinghy.wav:
  - RESO all the way rings: a harmonic near the cutoff stands 12 dB or more above the saw's own slope (1/n), at
    HeliOS's DRIVE and at DRIVE x10 (the author missed the peak: a loud input filled the loop's tanh and drowned it);
  - RESO all the way sings: a quarter or more of the sound is off the saw's harmonics (the filter's own tone), at
    HeliOS's DRIVE and at DRIVE x10; at HeliOS's RESO 30, under 15 % (VINTAGE's drift smears the lines a little);
  - nothing clips."""
import math
import os
import struct
import subprocess
import sys
import wave

FS = 44100
F0 = 130.81
SEG = {"reso 30": (700, 1700), "reso 127": (2100, 3000), "hot 127": (3500, 4400)}


def power(xs, f):
    """the Goertzel power of xs (windowed) at f, the best within +-0.6 % (VINTAGE's drift)"""
    n = len(xs)
    best = 0.0
    for k in range(-2, 3):
        ff = f * (1 + 0.003 * k)
        c = 2 * math.cos(2 * math.pi * ff / FS)
        s1 = s2 = 0.0
        for v in xs:
            s1, s2 = v + c * s1 - s2, s1
        best = max(best, max(s1 * s1 + s2 * s2 - c * s1 * s2, 0.0))
    return best


def main():
    env = dict(os.environ, HOST_CFLAGS="-DHELIOS_DRY")
    r = subprocess.run(["sh", "tests/run_host.sh", "tests/scripts/reso.txt"], capture_output=True, text=True, env=env)
    if r.returncode:
        print(r.stdout, r.stderr)
        return 1
    with wave.open("build/host/dinghy.wav") as w:
        n = w.getnframes()
        left = struct.unpack(f"<{2 * n}h", w.readframes(n))[0::2]
    lv = {}
    for k, (a, b) in SEG.items():
        x = left[a * FS // 1000:b * FS // 1000]
        x = x[:8192]
        m = sum(x) / len(x)
        nn = len(x)
        win = [0.5 - 0.5 * math.cos(2 * math.pi * i / (nn - 1)) for i in range(nn)]
        xs = [(v - m) * win[i] for i, v in enumerate(x)]
        total = sum(v * v for v in xs)
        hs = [power(xs, F0 * h) for h in range(1, int(8000 / F0) + 1)]
        harm = sum(hs) * 3 / nn                          # (a line of amplitude A: |X|^2 = (A N / 4)^2 through the Hann
                                                         # window, its energy in xs A^2 / 2 * 3 N / 8)
        db = [10 * math.log10(p / hs[0] + 1e-12) + 20 * math.log10(h + 1) for h, p in enumerate(hs)]
        lv[k] = {"boost": max(db[1:]), "at": db.index(max(db[1:])) + 1, "off": max(0.0, 1 - harm / total),
                 "peak": max(abs(v) for v in x) / 32767}
        print(f"{k:9} the peak {lv[k]['boost']:5.1f} dB over the saw's slope (harmonic {lv[k]['at']})  "
              f"off the harmonics {100 * lv[k]['off']:5.1f} %  peak {lv[k]['peak']:.2f}")
    fail = 0

    def check(ok, what):
        nonlocal fail
        fail |= not ok
        print(f"{what} {'ok' if ok else 'FAIL'}")

    check(lv["reso 127"]["boost"] >= 12 and lv["hot 127"]["boost"] >= 12, "RESO all the way: a peak of 12 dB or more, at DRIVE x10 too")
    check(lv["reso 127"]["off"] >= 0.25 and lv["hot 127"]["off"] >= 0.25, "RESO all the way: the filter sings, at DRIVE x10 too")
    check(lv["reso 30"]["off"] < 0.15, "RESO 30 (HeliOS's): next to no tone of its own")
    check(all(v["peak"] < 0.99 for v in lv.values()), "nothing clips")
    print("reso: " + ("FAIL" if fail else "ok"))
    return fail


if __name__ == "__main__":
    sys.exit(main())
