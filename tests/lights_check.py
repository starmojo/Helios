#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""GLOBAL's LIGHTS and the scale guide on the host (helios.c; specs/stage-ui.md): runs tests/scripts/lights.txt and
reads the backlight helios.c last set (host builds print "lights buttons B keys K ns N" at the end):
  - BRIGHT 60 % is a 2400 ns pulse;
  - the guide's page opens on OCT- + OCT+ together, as in Meldream, with no octave step: with the guide set there on
    (D minor pentatonic, octave 0: key 0 = F3), exactly the keys of D F G A C are lit;
  - AREA KEYS lights no button."""
import re
import subprocess
import sys

SCRIPT = "tests/scripts/lights.txt"
KEY0 = 53                                       # F3
SCALE = {2, 5, 7, 9, 0}                         # D F G A C


def main():
    r = subprocess.run(["sh", "tests/run_host.sh", SCRIPT], capture_output=True, text=True)
    m = re.search(r"lights buttons (\S+) keys (\S+) ns (\d+)", r.stdout)
    if r.returncode or not m:
        print(r.stdout, r.stderr)
        print("lights: FAIL")
        return 1
    buttons, keys, ns = int(m.group(1), 0), int(m.group(2), 0), int(m.group(3))
    want = sum(1 << k for k in range(27) if (KEY0 + k) % 12 in SCALE)
    fail = 0
    for ok, what in ((ns == 2400, f"BRIGHT 60 %: a {ns} ns pulse (want 2400)"),
                     (keys == want, f"the guide: keys {keys:#x} (want {want:#x}, D minor pentatonic)"),
                     (buttons == 0, f"AREA KEYS: buttons {buttons:#x} (want 0)")):
        print(f"{what:70} {'ok' if ok else 'FAIL'}")
        fail |= not ok
    print("lights: " + ("FAIL" if fail else "ok"))
    return fail


if __name__ == "__main__":
    sys.exit(main())
