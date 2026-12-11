#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Helios's hall (firmware/src/helios_hall.h) on the host: runs tests/scripts/hall.txt (the voice alone, the hall's
MIX turned up on the SPACE page) and checks, after a short C4:
  - the decay: RT60 measured from the tail (T30, x 2) within 25 % of SIZE's 0.9 s x 2^(SIZE / 37.6), at SIZE 62 and 30;
  - it is a stereo hall: left and right tails not alike (correlation under 0.5);
  - bypass clears the tank and the next note keeps its pre-delay;
  - nothing clipped, and the tail ends in silence (the last 0.5 s within +-1)."""
import math
import os
import struct
import subprocess
import sys
import wave

FS = 44100
PARTS = [(1150, 62), (8150, 30)]                 # (key let go, ms; SIZE then)


def rt60_ms(size):
    return 900 * 2 ** (size / 37.6)


def level_db(x):
    return 10 * math.log10(sum(v * v for v in x) / len(x) / 32767 ** 2 + 1e-20)


def measure(left, start_ms, span_ms):
    """T30: the slope of the level (20 ms windows) between -5 and -35 dB below where it starts, as a 60 dB time"""
    w = FS // 50
    a = (start_ms * FS) // 1000
    pts = [(k * 20, level_db(left[a + k * w:a + (k + 1) * w])) for k in range(span_ms // 20)]
    top = pts[0][1]
    use = [(t, d) for t, d in pts if top - 35 <= d <= top - 5]
    if len(use) < 5:
        return None, top
    n = len(use)
    mt = sum(t for t, _ in use) / n
    md = sum(d for _, d in use) / n
    slope = sum((t - mt) * (d - md) for t, d in use) / sum((t - mt) ** 2 for t, _ in use)   # dB / ms
    return -60 / slope, top


def main():
    env = dict(os.environ, HOST_CFLAGS="-DHELIOS_DRY")
    out = subprocess.run(["sh", "tests/run_host.sh", "tests/scripts/hall.txt"], capture_output=True, text=True, env=env)
    if out.returncode:
        print(out.stdout, out.stderr)
        return 1
    with wave.open("build/host/dinghy.wav") as w:
        n = w.getnframes()
        lr = struct.unpack(f"<{2 * n}h", w.readframes(n))
    left, right = lr[0::2], lr[1::2]
    fail = 0
    for up, size in PARTS:
        want = rt60_ms(size)
        got, top = measure(left, up + 500, int(min(want * 1.2, 5000)))
        ok = got is not None and abs(got - want) <= want * 0.25
        fail |= not ok
        print(f"SIZE {size:3}: RT60 {got or 0:6.0f} ms (want {want:5.0f} +-25 %), tail starts {top:5.1f} dBFS "
              f"{'ok' if ok else 'FAIL'}")
    a, b = (1700 * FS) // 1000, (3000 * FS) // 1000
    l, r = left[a:b], right[a:b]
    c = sum(x * y for x, y in zip(l, r)) / math.sqrt(sum(x * x for x in l) * sum(y * y for y in r) + 1e-9)
    ok = abs(c) < 0.5
    fail |= not ok
    print(f"stereo: left / right correlation of the tail {c:+.2f} {'ok' if ok else 'FAIL'}")
    for a, b, label in ((15560, 16000, "reenabled in silence"), (16000, 16014, "new note before the pre-delay")):
        part = lr[2 * (a * FS // 1000):2 * (b * FS // 1000)]
        peak = max(map(abs, part))
        ok = peak <= 1
        fail |= not ok
        print(f"{label}: peak {peak} {'ok' if ok else 'FAIL'}")
    clipped = sum(1 for v in lr if abs(v) >= 32767)
    end = lr[-2 * FS // 2:]
    last = max(abs(v) for v in end)
    ok = not clipped and last <= 1
    fail |= not ok
    print(f"{clipped} clipped, the last 0.5 s at most {last} {'ok' if ok else 'FAIL'}")
    print("hall: " + ("FAIL" if fail else "ok"))
    return 1 if fail else 0


if __name__ == "__main__":
    sys.exit(main())
