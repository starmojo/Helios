#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The drive stage (helios_voice.h; docs/research/nonlinear-interaction.md) on the host, dry: runs
tests/scripts/harm.txt, a minor third of two squares (A3 + C4, 220 and 262 Hz; odd harmonics only, so a symmetric
curve cannot make f2 - f1), and reads build/host/dinghy.wav:
  - BIAS all the way brings the even orders: the difference tone f2 - f1 (42 Hz, below the chord) rises by 20 dB or
    more, at HeliOS's DRIVE and at DRIVE x10 (the bias is set before the gain, so a hard drive does not drown it);
  - with BIAS up, DC stays under 1 % of the peak (the blockers after the curve and after the knee; CC 7 is down so
    the output stage's tanh, which bends a tilted wave unevenly too, stays out of it), and nothing clips;
  - BIAS keeps working over its whole turn: at DRIVE x10, BIAS 63 brings f2 - f1 up less than BIAS 127 does (the
    tilt used to stop at 1, past ~53 at DRIVE 64, and the knob's top half did nothing)."""
import math
import os
import struct
import subprocess
import sys
import wave

FS = 44100
F1, F2 = 220.0, 261.63
SEG = {"plain": (700, 1700), "bias": (2100, 3000), "hot": (3400, 4300), "half": (4800, 5700)}


def goertzel_db(x, f):
    n = len(x)
    w = [0.5 - 0.5 * math.cos(2 * math.pi * i / (n - 1)) for i in range(n)]
    xs = [v * w[i] for i, v in enumerate(x)]
    best = 0.0
    for k in range(-4, 5):
        ff = f * (1 + 0.002 * k)
        c = 2 * math.cos(2 * math.pi * ff / FS)
        s1 = s2 = 0.0
        for v in xs:
            s1, s2 = v + c * s1 - s2, s1
        best = max(best, math.sqrt(max(s1 * s1 + s2 * s2 - c * s1 * s2, 0.0)))
    return 20 * math.log10(best / (n / 4) / 32767 + 1e-12)


def main():
    env = dict(os.environ, HOST_CFLAGS="-DHELIOS_DRY")
    r = subprocess.run(["sh", "tests/run_host.sh", "tests/scripts/harm.txt"], capture_output=True, text=True, env=env)
    if r.returncode:
        print(r.stdout, r.stderr)
        return 1
    with wave.open("build/host/dinghy.wav") as w:
        n = w.getnframes()
        left = struct.unpack(f"<{2 * n}h", w.readframes(n))[0::2]
    lv = {}
    for k, (a, b) in SEG.items():
        x = left[a * FS // 1000:b * FS // 1000]
        lv[k] = {"diff": goertzel_db(x, F2 - F1), "cubic": goertzel_db(x, 2 * F1 - F2), "f1": goertzel_db(x, F1),
                 "dc": sum(x) / len(x) / 32767, "peak": max(abs(v) for v in x) / 32767}
        print(f"{k:7} f2-f1 {lv[k]['diff']:6.1f} dB  2f1-f2 {lv[k]['cubic']:6.1f} dB  f1 {lv[k]['f1']:6.1f} dB  "
              f"dc {lv[k]['dc']:+.4f}  peak {lv[k]['peak']:.2f}")
    fail = 0

    def check(ok, what):
        nonlocal fail
        fail |= not ok
        print(f"{what} {'ok' if ok else 'FAIL'}")

    check(lv["bias"]["diff"] - lv["bias"]["f1"] - (lv["plain"]["diff"] - lv["plain"]["f1"]) >= 20,
          "BIAS brings f2 - f1 up by 20 dB or more")
    check(lv["hot"]["diff"] - lv["hot"]["f1"] - (lv["plain"]["diff"] - lv["plain"]["f1"]) >= 20,
          "BIAS at DRIVE x10: f2 - f1 still 20 dB or more up")
    check(all(abs(lv[k]["dc"]) < 0.01 * lv[k]["peak"] for k in ("bias", "hot")), "BIAS: DC under 1 % of the peak")
    check(all(v["peak"] < 0.99 for v in lv.values()), "nothing clips")
    check(lv["hot"]["diff"] - lv["hot"]["f1"] > lv["half"]["diff"] - lv["half"]["f1"] + 3,
          "BIAS 127 over BIAS 63 at DRIVE x10: 3 dB more f2 - f1 (the whole turn works)")
    print("harm: " + ("FAIL" if fail else "ok"))
    return fail


if __name__ == "__main__":
    sys.exit(main())
