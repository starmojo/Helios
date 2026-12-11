#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Helios's MASTER (firmware/src/helios_master.h, FX's third page) on the host, the voice alone (-DHELIOS_DRY), C4
over MIDI with a long AMP RELEASE: a note, then one with COMP 127, then FILTER all the way down, all the way up, and
back to 64, then DRIVE 127, then COMP 127 with MIX at 40, then all off. A second render plays the same with MASTER
never touched. Checks:
  - off (FILTER 64, DRIVE 0, COMP 0) is the input bit for bit: before MASTER was used and after it was set back;
  - COMP 127 brings the release's tail (300 .. 600 ms after the key) 3 dB or more closer to the held note;
  - FILTER 0 (a low-pass at ~55 Hz): 10 dB or more quieter, and darker (the level of the signal's slope down 10 dB more
    than the level); FILTER 127 (a high-pass at ~6 kHz): 10 dB or more quieter, and brighter;
  - DRIVE 127: the held note within 3 dB of the dry one (the level made up), its tail 3 dB or more closer (denser),
    brighter (the slope up 1 dB or more against the level: harmonics);
  - MIX 40: the tail lifted less than at MIX 127 and more than dry, 1 dB or more each way (the dry blended back in);
  - nothing clipped."""
import math
import os
import struct
import subprocess
import sys
import wave

FS = 44100
REL = ["50 btn 4", "80 enc 5 -127", "200 enc 5 90", "300 btn 8"]   # (ENV: AMP RELEASE to 90, a tail ~1 s; HOME)
PAGE = ["3000 btn 8", "3060 btn 2", "3120 btn 2", "3180 btn 2"]   # (HOME, then FX three times: MASTER)
TURNS = ["3300 enc 4 127", "6300 enc 4 -127", "6400 enc 2 -64", "8000 enc 2 127", "9600 enc 2 -63",   # (K3 COMP, K1 FILTER)
         "11400 enc 3 127", "13500 enc 3 -127", "13550 enc 4 127", "13600 enc 5 -87",   # (K2 DRIVE, K4 MIX)
         "15600 enc 4 -127", "15650 enc 5 87"]
NOTES = [("dry", 400, 127), ("comp", 3500, 127), ("low-pass", 6600, 127), ("high-pass", 8200, 127),
         ("off again", 9800, 127), ("drive", 11600, 127), ("mix", 13700, 127), ("all off", 15800, 127)]
# (name, from ms, velocity)
HOLD = 1200


def script(touch):
    lines = ["# tests/master_check.py: generated"]
    for _, t, v in NOTES:
        lines += [f"{t} midi 0x90 60 {v}", f"{t + HOLD} midi 0x80 60 0"]
    lines += REL + PAGE + (TURNS if touch else []) + ["17500 end"]
    return sorted(lines[1:], key=lambda s: int(s.split()[0]))


def render(touch, path):
    with open(path, "w") as f:
        f.write("\n".join(script(touch)) + "\n")
    env = dict(os.environ, HOST_CFLAGS="-DHELIOS_DRY")
    out = subprocess.run(["sh", "tests/run_host.sh", path], capture_output=True, text=True, env=env)
    if out.returncode:
        print(out.stdout, out.stderr)
        sys.exit(1)
    with wave.open("build/host/dinghy.wav") as w:
        n = w.getnframes()
        return struct.unpack(f"<{2 * n}h", w.readframes(n))


def part(lr, t):
    a, b = (t + 200) * FS // 1000, (t + HOLD) * FS // 1000   # (past the attack, up to the release)
    return lr[2 * a:2 * b]


def db(x):
    return 10 * math.log10(sum(v * v for v in x) / max(len(x), 1) / 32767 ** 2 + 1e-20)


def main():
    os.makedirs("build/host", exist_ok=True)
    ref = render(False, "build/host/master_ref.txt")
    lr = render(True, "build/host/master.txt")
    lvl = {name: db(part(lr, t)) for name, t, _ in NOTES}
    slope = {name: db([x - y for x, y in zip(part(lr, t)[2:], part(lr, t))]) for name, t, _ in NOTES}   # (L - L, R - R)
    fail = 0
    for name, t, _ in (NOTES[0], NOTES[4], NOTES[-1]):
        a, b = 2 * (t * FS // 1000), 2 * ((t + HOLD + 300) * FS // 1000)
        diff = sum(1 for x, y in zip(lr[a:b], ref[a:b]) if x != y)
        ok = diff == 0 and lvl[name] > -40
        print(f"{name:10}: {lvl[name]:6.1f} dBFS, {diff} samples differ from MASTER untouched {'ok' if ok else 'FAIL'}")
        fail |= not ok
    def tail(t):
        return db(lr[2 * ((t + HOLD + 300) * FS // 1000):2 * ((t + HOLD + 600) * FS // 1000)])
    dry, comp = lvl["dry"] - tail(NOTES[0][1]), lvl["comp"] - tail(NOTES[1][1])
    ok = dry - comp >= 3
    print(f"COMP 127  : the held note over its tail {dry:.1f} dB dry, {comp:.1f} dB compressed {'ok' if ok else 'FAIL'}")
    fail |= not ok
    for name, sign in (("low-pass", -1), ("high-pass", 1)):
        down = lvl["dry"] - lvl[name]
        tilt = (slope[name] - lvl[name]) - (slope["dry"] - lvl["dry"])
        ok = down >= 10 and sign * tilt >= 10
        print(f"{name:10}: {down:.1f} dB quieter, the slope {tilt:+.1f} dB against the level {'ok' if ok else 'FAIL'}")
        fail |= not ok
    drv = lvl["drive"] - tail(NOTES[5][1])
    tilt = (slope["drive"] - lvl["drive"]) - (slope["dry"] - lvl["dry"])
    ok = abs(lvl["drive"] - lvl["dry"]) <= 3 and dry - drv >= 3 and tilt >= 1
    print(f"DRIVE 127 : {lvl['drive'] - lvl['dry']:+.1f} dB against dry, the held note over its tail {drv:.1f} dB, "
          f"the slope {tilt:+.1f} dB {'ok' if ok else 'FAIL'}")
    fail |= not ok
    mix = lvl["mix"] - tail(NOTES[6][1])
    ok = dry - mix >= 1 and mix - comp >= 1
    print(f"MIX 40    : the held note over its tail {mix:.1f} dB (dry {dry:.1f}, all compressed {comp:.1f}) "
          f"{'ok' if ok else 'FAIL'}")
    fail |= not ok
    clipped = sum(1 for v in lr if abs(v) >= 32767)
    fail |= clipped > 0
    print(f"{clipped} clipped {'ok' if not clipped else 'FAIL'}")
    print("master: " + ("FAIL" if fail else "ok"))
    return 1 if fail else 0


if __name__ == "__main__":
    sys.exit(main())
