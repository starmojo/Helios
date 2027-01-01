#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Helios's echo (firmware/src/helios_fx.h) on the host: runs tests/scripts/echo.txt (the voice alone, one short C4
into the echo at FEEDBACK 100, MIX 100) and checks its repeats, one echo time apart:
  - in STEREO output they are stereo dual-tap (both channels carry every repeat at similar level, slightly offset);
  - each is quieter, darker (less of its energy in the treble) and thinner (less of it in the bass, the loop's
    high-pass) than the one before; once the loop's band has shaped the repeats (the chip's low-pass, darker with a
    longer time, gets there in a few passes, as a BBD's echo does), a repeat may keep the treble share of the one
    before (within 2 %) but never brightens, and stays darker than the first;
  - nothing clipped, and the tail ends in silence (exact zeros, not a hum of the last bits) well before the throw;
  - DELAY THROW (REC held 4 s, its feedback past 1): the echo keeps itself going (the last second as loud as the one
    before, or louder), never clips; let go, it does not stop at once (an aftertaste: the half second after REC as
    loud as the last one held, within 6 dB, and still sounding 3 s on) and dies away to silence before the end."""
import math
import os
import struct
import subprocess
import sys
import wave

FS = 44100
T = 441 + (63 * 63 * 4171 >> 10)                 # TIME 63 (377 ms), samples
HIT = 1000 * FS // 1000


def energy(x):
    return sum(v * v for v in x) + 1e-9


def share_hi(x):                                 # a one-pole high-pass at ~3 kHz: the treble
    k, s, y = 1 - math.exp(-2 * math.pi * 3000 / FS), 0.0, []
    for v in x:
        s += (v - s) * k
        y.append(v - s)
    return energy(y) / energy(x)


def share_lo(x):                                 # a one-pole low-pass at ~150 Hz: the bass
    k, s, y = 1 - math.exp(-2 * math.pi * 150 / FS), 0.0, []
    for v in x:
        s += (v - s) * k
        y.append(s)
    return energy(y) / energy(x)


def main():
    env = dict(os.environ, HOST_CFLAGS="-DHELIOS_DRY")
    out = subprocess.run(["sh", "tests/run_host.sh", "tests/scripts/echo.txt"], capture_output=True, text=True, env=env)
    if out.returncode:
        print(out.stdout, out.stderr)
        return 1
    with wave.open("build/host/dinghy.wav") as w:
        n = w.getnframes()
        lr = struct.unpack(f"<{2 * n}h", w.readframes(n))
    left, right = lr[0::2], lr[1::2]
    fail = 0
    reps = []
    for k in range(1, 7):
        a, b = HIT + k * T - T // 8, HIT + (k + 1) * T - T // 8
        l, r = left[a:b], right[a:b]
        dbl = 10 * math.log10(energy(l) / len(l) / 32767 ** 2)
        dbr = 10 * math.log10(energy(r) / len(r) / 32767 ** 2)
        stereo = (l != r) and abs(dbl - dbr) < 3.0
        reps.append((stereo, dbl, share_hi(l), share_lo(l)))
    for k, (stereo, db, hi, lo) in enumerate(reps, 1):
        ok = stereo
        if k > 1:
            p = reps[k - 2]
            ok = ok and db < p[1] and hi <= p[2] * 1.02 and hi < reps[0][2] and lo < p[3]
        fail |= not ok
        print(f"repeat {k} {'stereo' if stereo else 'not-stereo'}: {db:6.1f} dBFS, treble {hi:.4f}, bass {lo:.4f} {'ok' if ok else 'FAIL'}")
    dry = left[HIT - T // 8:HIT + T - T // 8]
    ok = reps[0][2] < share_hi(dry)
    fail |= not ok
    print(f"first repeat treble {reps[0][2]:.4f} below dry {share_hi(dry):.4f} {'ok' if ok else 'FAIL'}")
    clipped = sum(1 for v in lr if abs(v) >= 32767)
    first = lr[:2 * 14500 * FS // 1000]
    last = max(i for i, v in enumerate(first) if v) // 2 if any(first) else 0
    ok = not clipped and last < 13500 * FS // 1000
    fail |= not ok
    print(f"{clipped} clipped, the tail's last sound at {last * 1000 // FS} ms (before 13500) {'ok' if ok else 'FAIL'}")
    def lvl(a, b):
        x = left[a * FS // 1000:b * FS // 1000] + right[a * FS // 1000:b * FS // 1000]
        return 10 * math.log10(energy(x) / len(x) / 32767 ** 2)
    l1, l2 = lvl(17000, 18000), lvl(18000, 19000)
    ok = l2 >= l1 - 1 and l2 > -40
    fail |= not ok
    print(f"THROW: {l1:6.1f} then {l2:6.1f} dBFS while REC is held: it runs on by itself {'ok' if ok else 'FAIL'}")
    l3, l4 = lvl(19200, 19700), lvl(22000, 22500)
    ok = l3 >= l2 - 6 and l4 > -60
    fail |= not ok
    print(f"let go: {l3:6.1f} dBFS the half second after, {l4:6.1f} dBFS 3 s on: an aftertaste {'ok' if ok else 'FAIL'}")
    end = max(i for i, v in enumerate(lr) if v) // 2
    ok = end < n - FS
    fail |= not ok
    print(f"let go: the last sound at {end * 1000 // FS} ms of {n * 1000 // FS} {'ok' if ok else 'FAIL'}")
    print("echo: " + ("FAIL" if fail else "ok"))
    return 1 if fail else 0


if __name__ == "__main__":
    sys.exit(main())
