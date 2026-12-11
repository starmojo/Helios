#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""PULL (helios_voice.h; docs/research/paraphonic-voice.md section 3.1) on the host, dry: runs tests/scripts/pull.txt,
one key with OSC2 a saw at 16', 8 cents off the octave below OSC1, VINTAGE 0, and reads build/host/dinghy.wav. Around
OSC1's fundamental (C4, 262 Hz) OSC2's second harmonic lies 1.2 Hz away, so the band's level swings about once a
second while the oscillators run free:
  - PULL 0: the band swings by 6 dB or more over two seconds (two free oscillators beat);
  - PULL 127: it swings by 1.5 dB or less (the pair locked into one tone), and the voice is as loud as before."""
import math
import os
import struct
import subprocess
import sys
import wave

FS = 44100
F = 261.63
SEG = {"free": (700, 2700), "pulled": (3300, 5300)}


def band_db(x, f):
    """the level at f over one frame (Goertzel, Hann window), dB of full scale"""
    n = len(x)
    c = 2 * math.cos(2 * math.pi * f / FS)
    s1 = s2 = 0.0
    for i, v in enumerate(x):
        s1, s2 = v * (0.5 - 0.5 * math.cos(2 * math.pi * i / (n - 1))) + c * s1 - s2, s1
    return 20 * math.log10(math.sqrt(max(s1 * s1 + s2 * s2 - c * s1 * s2, 0.0)) / (n / 4) / 32767 + 1e-12)


def main():
    env = dict(os.environ, HOST_CFLAGS="-DHELIOS_DRY")
    r = subprocess.run(["sh", "tests/run_host.sh", "tests/scripts/pull.txt"], capture_output=True, text=True, env=env)
    if r.returncode:
        print(r.stdout, r.stderr)
        return 1
    with wave.open("build/host/dinghy.wav") as w:
        n = w.getnframes()
        left = struct.unpack(f"<{2 * n}h", w.readframes(n))[0::2]
    fr = FS * 40 // 1000                          # (40 ms frames: the 1.2 Hz beat is many frames long)
    lv = {}
    for k, (a, b) in SEG.items():
        x = left[a * FS // 1000:b * FS // 1000]
        lev = [band_db(x[i:i + fr], F) for i in range(0, len(x) - fr, fr)]
        rms = math.sqrt(sum(v * v for v in x) / len(x)) / 32767
        lv[k] = {"swing": max(lev) - min(lev), "rms_db": 20 * math.log10(rms + 1e-12)}
        print(f"{k:7} the band at {F:.0f} Hz swings {lv[k]['swing']:5.1f} dB  level {lv[k]['rms_db']:6.1f} dBFS")
    fail = 0

    def check(ok, what):
        nonlocal fail
        fail |= not ok
        print(f"{what} {'ok' if ok else 'FAIL'}")

    check(lv["free"]["swing"] >= 6, "PULL 0: the free octave beats (6 dB or more)")
    check(lv["pulled"]["swing"] <= 1.5, "PULL 127: the octave locked (1.5 dB or less)")
    check(abs(lv["pulled"]["rms_db"] - lv["free"]["rms_db"]) < 3, "PULL 127: the level as before (within 3 dB)")
    print("pull: " + ("FAIL" if fail else "ok"))
    return fail


if __name__ == "__main__":
    sys.exit(main())
