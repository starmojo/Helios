#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Helios's chorus and phaser (firmware/src/helios_mod.h) on the host: runs tests/scripts/mod.txt (the voice alone,
MOD's CHORUS and PHASER pages) and checks, on a held C4:
  - with the chorus's buttons off and the phaser's AMOUNT at 0 the output is mono bit for bit (left == right), before and after they were used;
  - the chorus's buttons 2 and 3 and the phaser's AMOUNT 100 each make it stereo (left / right correlation under 0.98) at about the dry level
    (within -6 .. +4 dB);
  - nothing clipped;
  - the rotary takes a voice past full scale as it is (tests/scripts/rotary_loud.txt: rotary_loud)."""
import math
import os
import struct
import subprocess
import sys
import wave

FS = 44100
PARTS = [("dry", 400, 1600, "mono"), ("chorus", 2800, 3800, "wide"), ("phaser", 5000, 6000, "wide"),
         ("dry again", 7200, 8200, "mono")]   # (name, from, to ms, what it must be)


def rms_db(x):
    return 10 * math.log10(sum(v * v for v in x) / len(x) / 32767 ** 2 + 1e-20)


def rotary_loud(env):
    """the rotary takes the voice past full scale (DRIVE x10, RESO all the way: ~1.5 x) as it is: its level over the
    dry one, loud, within 0.7 dB of the same sound's quiet (AMP SUSTAIN down) (an input cut at full scale: 1.4 dB)"""
    out = subprocess.run(["sh", "tests/run_host.sh", "tests/scripts/rotary_loud.txt"], capture_output=True, text=True,
                         env=env)
    if out.returncode:
        print(out.stdout, out.stderr)
        return 1
    with wave.open("build/host/dinghy.wav") as w:
        n = w.getnframes()
        lr = struct.unpack(f"<{2 * n}h", w.readframes(n))

    def lvl(a):                                 # (past the attack: 200 ms in, to the release)
        x = lr[2 * ((a + 200) * FS // 1000):2 * ((a + 1200) * FS // 1000)]
        return rms_db(x)
    loud, quiet = lvl(2500) - lvl(600), lvl(6500) - lvl(4600)
    ok = abs(loud - quiet) <= 0.7
    print(f"rotary   : its level over the dry one {loud:+.1f} dB loud, {quiet:+.1f} dB quiet {'ok' if ok else 'FAIL'}")
    return not ok


def main():
    env = dict(os.environ, HOST_CFLAGS="-DHELIOS_DRY")
    out = subprocess.run(["sh", "tests/run_host.sh", "tests/scripts/mod.txt"], capture_output=True, text=True, env=env)
    if out.returncode:
        print(out.stdout, out.stderr)
        return 1
    with wave.open("build/host/dinghy.wav") as w:
        n = w.getnframes()
        lr = struct.unpack(f"<{2 * n}h", w.readframes(n))
    left, right = lr[0::2], lr[1::2]
    fail = 0
    dry = None
    for name, a, b, want in PARTS:
        l, r = left[a * FS // 1000:b * FS // 1000], right[a * FS // 1000:b * FS // 1000]
        lv = (rms_db(l) + rms_db(r)) / 2
        if dry is None:
            dry = lv
        if want == "mono":
            diff = sum(1 for x, y in zip(l, r) if x != y)
            ok = diff == 0 and lv > -40
            print(f"{name:9}: {lv:6.1f} dBFS, {diff} samples differ left / right {'ok' if ok else 'FAIL'}")
        else:
            c = sum(x * y for x, y in zip(l, r)) / math.sqrt(sum(x * x for x in l) * sum(y * y for y in r) + 1e-9)
            ok = c < 0.98 and -6 <= lv - dry <= 4
            print(f"{name:9}: {lv:6.1f} dBFS ({lv - dry:+.1f} dB), left / right correlation {c:+.3f} "
                  f"{'ok' if ok else 'FAIL'}")
        fail |= not ok
    clipped = sum(1 for v in lr if abs(v) >= 32767)
    fail |= clipped > 0
    print(f"{clipped} clipped {'ok' if not clipped else 'FAIL'}")
    fail |= rotary_loud(env)
    print("mod: " + ("FAIL" if fail else "ok"))
    return 1 if fail else 0


if __name__ == "__main__":
    sys.exit(main())
