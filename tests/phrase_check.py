#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Helios's phase 1 exit (specs/roadmap.md): the phrase C4, then C4 + G4, then let go of C4, on the host.

Runs tests/run_host.sh tests/scripts/phrase.txt and checks two things:
  - the voice's own trace (helios.c, host builds: "osc LO HI held N"): OSC1 / OSC2 on C4 / C4, C4 / G4, G4 / G4;
  - the sound itself (build/host/dinghy.wav): in each part, the oscillators' fundamentals are there and the ones
    that left are gone. HeliOS (the factory sound): OSC1 a saw at 8', OSC2 a square at 16' (an octave down).
Also the level: peaks under full scale, nothing clipped, no level drop when the second note joins.
The voice is checked dry (HOST_CFLAGS=-DHELIOS_DRY: the echo off, its repeats would carry the notes that left);
then the phrase again with HeliOS's echo: its tail rings after the last note, and nothing clips."""
import os
import math
import struct
import subprocess
import sys
import wave

FS = 44100
C3, G3, C4, G4 = 130.81, 196.00, 261.63, 392.00
# (from, to ms, oscillator notes in the trace, fundamentals that must sound, fundamentals that must be gone)
# ("gone" avoids the harmonics of what sounds: G4 is C3's third, G3's second is a near-square's trace; and the drive
# stage's products: with C4 + G3 sounding, 2 G3 - C4 = 130.4 Hz lies on C3, so there the trace alone says C3 is gone)
PARTS = [(700, 1200, (60, 60), (C3, C4), (G3,)),          # C4: OSC1 C4, OSC2 C3 (16')
         (1700, 2200, (60, 67), (C4, G3), ()),            # C4 + G4: OSC1 C4, OSC2 G3
         (2700, 3200, (67, 67), (G3, G4), (C3, C4))]      # G4 alone: OSC1 G4, OSC2 G3
STRONG_DB, GONE_DB = -24.0, -40.0                         # against the loudest of the fundamentals checked


def goertzel_db(x, f):
    """the level at f (the best of +-1.5 %: drift and detune), Hann-windowed, dB re full scale"""
    n = len(x)
    w = [0.5 - 0.5 * math.cos(2 * math.pi * i / (n - 1)) for i in range(n)]
    xs = [v * w[i] for i, v in enumerate(x)]
    best = 0.0
    for k in range(-6, 7):
        ff = f * (1 + 0.0025 * k)
        c = 2 * math.cos(2 * math.pi * ff / FS)
        s1 = s2 = 0.0
        for v in xs:
            s1, s2 = v + c * s1 - s2, s1
        best = max(best, math.sqrt(s1 * s1 + s2 * s2 - c * s1 * s2))
    return 20 * math.log10(best / (n / 4) / 32767 + 1e-12)


def render(cflags):
    env = dict(os.environ, HOST_CFLAGS=cflags)
    out = subprocess.run(["sh", "tests/run_host.sh", "tests/scripts/phrase.txt"], capture_output=True, text=True, env=env)
    if out.returncode:
        print(out.stdout, out.stderr)
        return None
    with wave.open("build/host/dinghy.wav") as w:
        n = w.getnframes()
        left = struct.unpack(f"<{2 * n}h", w.readframes(n))[0::2]
    return out, left


def rms_db(x):
    return 20 * math.log10(math.sqrt(sum(v * v for v in x) / len(x)) / 32767 + 1e-12)


def main():
    r = render("-DHELIOS_DRY")
    if not r:
        return 1
    out, left = r
    trace = []                                  # (ms, lo, hi, held)
    for line in out.stdout.splitlines():
        p = line.split()
        if len(p) == 7 and p[2] == "osc":
            trace.append((int(p[0]), int(p[3]), int(p[4]), int(p[6])))
    fail = 0
    rms_parts = []
    for a, b, notes, on, gone in PARTS:
        at = [t for t in trace if t[0] <= a]
        got = (at[-1][1], at[-1][2]) if at else None
        ok = got == notes
        fail |= not ok
        print(f"{a:5}-{b:5} ms  trace OSC1/OSC2 {got} (want {notes}) {'ok' if ok else 'FAIL'}")
        x = left[a * FS // 1000:b * FS // 1000]
        lv = {f: goertzel_db(x, f) for f in on + gone}
        top = max(lv.values())
        for f in on:
            ok = lv[f] - top >= STRONG_DB
            fail |= not ok
            print(f"      {f:7.2f} Hz {lv[f] - top:6.1f} dB  sounds  {'ok' if ok else 'FAIL'}")
        for f in gone:
            ok = lv[f] - top <= GONE_DB
            fail |= not ok
            print(f"      {f:7.2f} Hz {lv[f] - top:6.1f} dB  gone    {'ok' if ok else 'FAIL'}")
        pk = max(abs(v) for v in x)
        rms = math.sqrt(sum(v * v for v in x) / len(x))
        clipped = sum(1 for v in x if abs(v) >= 32767)
        rms_parts.append(rms)
        ok = pk < 32767 and not clipped
        fail |= not ok
        print(f"      level: peak {20 * math.log10(pk / 32767):5.1f} dBFS, rms {20 * math.log10(rms / 32767):5.1f} dBFS, "
              f"{clipped} clipped {'ok' if ok else 'FAIL'}")
    ok = rms_parts[1] >= rms_parts[0] * 0.7     # (-3 dB at most when the second note joins)
    fail |= not ok
    print(f"second note: rms {20 * math.log10(rms_parts[1] / rms_parts[0]):+.1f} dB {'ok' if ok else 'FAIL'}")
    dry_tail = rms_db(left[3700 * FS // 1000:4200 * FS // 1000])
    r = render("")                              # with the echo
    if not r:
        return 1
    wet = r[1]
    tail = rms_db(wet[3700 * FS // 1000:4200 * FS // 1000])
    clipped = sum(1 for v in wet if abs(v) >= 32767)
    pk = max(abs(v) for v in wet)
    ok = tail > -50 and tail > dry_tail + 20 and not clipped
    fail |= not ok
    print(f"echo: tail 400-900 ms after the last note {tail:5.1f} dBFS (dry {dry_tail:5.1f}), "
          f"peak {20 * math.log10(pk / 32767):5.1f} dBFS, {clipped} clipped {'ok' if ok else 'FAIL'}")
    print("phrase: " + ("FAIL" if fail else "ok"))
    return 1 if fail else 0


if __name__ == "__main__":
    sys.exit(main())
