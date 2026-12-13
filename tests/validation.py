#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Renders the voice validation's listening phrases (specs/voice.md#validation) on the host, to compare by ear with
the Erebus reference at matched level. Not a test: nothing is checked here.
  build/host/val-bass.wav    a dry detuned bass: OSC2 +20 cents, a two-bar line at 120 BPM (MIDI)
  build/host/val-sync.wav    a dry hard-sync lead (SYNC on HARMONICS, OSC2 at 4' over OSC1 at 8') with a filter sweep: CC 74 up over 4 s, resonance 80
  build/host/val-echo.wav    a short phrase through the lo-fi echo (HeliOS as it is), then DELAY THROW (REC held)
Run from the repo root: python3 tests/validation.py"""
import os
import shutil
import subprocess
import sys

# FM-1 ids: buttons EDIT 6 (HARMONICS: K3 SYNC), HOME 8, REC 13 (DELAY THROW); encoders ALGORITHM 1 (OSC2 footage), HOME's K4 FINE 5


def notes(t0, step, seq, gate=0.8):
    """MIDI note lines: seq of (note or None), one a step of `step` ms from t0"""
    out = []
    for k, n in enumerate(seq):
        if n is None:
            continue
        t = t0 + k * step
        out += [f"{t} midi 0x90 {n} 100", f"{int(t + step * gate)} midi 0x80 {n} 0"]
    return out


def bass():
    line = [36, 36, 48, 36, 39, None, 36, 43, 36, 36, 46, 36, 34, None, 34, 31] * 2
    return ["100 enc 5 10"] + notes(500, 125, line, 0.6) + ["5000 end"]


def sync():
    s = ["100 btn 6", "105 btn 6", "110 btn 6", "115 btn 6", "118 enc 4 1", "119 btn 8", "120 enc 1 2", "150 midi 0xB0 71 80", "200 midi 0xB0 74 20"]
    s += [f"{600 + k * 50} midi 0xB0 74 {20 + k}" for k in range(81)]   # 20 -> 100 over 4 s
    s += notes(500, 500, [60, 63, 67, 72, 70, 67, 63, 60], 0.95) + ["5500 end"]
    return s


def echo():
    s = notes(300, 250, [60, 63, 67, None, 70, None, None, None], 0.5)
    s += ["3000 btndown 13"] + notes(3000, 250, [72, None, 67], 0.4) + ["4200 btnup 13", "12000 end"]
    return s


def main():
    os.makedirs("build/host", exist_ok=True)
    for name, lines, dry in (("bass", bass(), True), ("sync", sync(), True), ("echo", echo(), False)):
        path = f"build/host/val-{name}.txt"
        with open(path, "w", newline="\n") as f:
            f.write("\n".join(lines) + "\n")
        env = dict(os.environ, HOST_CFLAGS="-DHELIOS_DRY" if dry else "")
        r = subprocess.run(["sh", "tests/run_host.sh", path], capture_output=True, text=True, env=env)
        if r.returncode:
            print(r.stdout, r.stderr)
            return 1
        shutil.copy("build/host/dinghy.wav", f"build/host/val-{name}.wav")
        print(f"build/host/val-{name}.wav")
    return 0


if __name__ == "__main__":
    sys.exit(main())
