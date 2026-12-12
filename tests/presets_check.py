#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Helios's presets (firmware/src/helios.c, specs/presets.md) on the host: runs tests/scripts/presets.txt and reads
what the app prints (its messages, the boot, the flash writes). Checks: SAVE held stores the sound into its own preset;
a short SAVE (the name page) stores nothing; SEL + PRESETS + SAVE stores into another; a program change loads; an empty preset loads
INIT (its cutoff open); after a power cycle the last preset comes back with its sound; SEL + PRESETS, let go, loads; the name page renames and stores into the preset K3 picks."""
import re
import subprocess
import sys

WANT = [                                          # (what the output must hold, in this order)
    r"blob 0 saved",
    r"^ *14[0-9][0-9] ms  SAVED 01 HeliOS: preset 1 cutoff 50",   # (held 0.8 s: not at the press)
    r"blob 0 saved",
    r"SAVED 03 HeliOS: preset 3 cutoff 60",
    r"LOADED 01 HeliOS: preset 1 cutoff 50 glide2 40",
    r"settings 0 saved",
    r"INIT 20 ---: preset 20 cutoff 127",
    r"boot: preset 1 cutoff 50 glide2 40",
    r"LOADED 03 HeliOS: preset 3 cutoff 60",
    r"SAVED 04 IeliOS: preset 4 cutoff 60",
]


def main():
    out = subprocess.run(["sh", "tests/run_host.sh", "tests/scripts/presets.txt"], capture_output=True, text=True)
    if out.returncode:
        print(out.stdout, out.stderr)
        return 1
    lines = out.stdout.splitlines()
    at, fail = 0, 0
    for w in WANT:
        k = next((i for i in range(at, len(lines)) if re.search(w, lines[i])), None)
        ok = k is not None
        fail |= not ok
        print(f"{w:45} {'ok: ' + lines[k].strip() if ok else 'FAIL'}")
        if ok:
            at = k + 1
    saves = sum(1 for l in lines if "blob 0 saved" in l)
    ok = saves == 3
    fail |= not ok
    print(f"the bank written {saves} times (want 3: the short SAVEs and the loads write nothing) {'ok' if ok else 'FAIL'}")
    loads = sum(1 for line in lines if "ms  LOADED" in line)
    ok = loads == 2 and any("params cutoff 60 time 68" in line for line in lines)
    fail |= not ok
    print(f"HOME cancels and returns to ECHO: {loads} loads in the whole run {'ok' if ok else 'FAIL'}")
    print("presets: " + ("FAIL" if fail else "ok"))
    return 1 if fail else 0


if __name__ == "__main__":
    sys.exit(main())
