#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""HOME's quick panel on the host (helios.c; specs/stage-ui.md): runs tests/scripts/quick.txt, where SELECT on HOME
steps K1..K4 through other pages' knobs, and reads the parameters the host prints at the end ("params ..."): each K1
turn must land on the quick panel's page (HOME's cutoff, AMP's attack, ECHO's time, TREMOLO's rate), SELECT goes round both
ways (back past HOME: GLIDE; on past GLIDE: HOME) and HOME pressed on HOME returns to HOME's own knobs
and PITCH (K3, a bend that stays) to none; K1..K4 speed up when spun fast (x2, x4) and step one a detent when
turned slowly."""
import re
import subprocess
import sys

# HeliOS's values (firmware/src/helios_voice.h) plus the script's turns
WANT = {"HOME cutoff": 80 + 3 - 1, "ECHO time": 91 + 10, "AMP attack": 2 + 5, "TREMOLO rate": 67 + 7, "HOME reso": 44 + 35 + 5,
        "GLIDE glide2": 0 + 2, "HOME pitch": 64 + 20}


def main():
    r = subprocess.run(["sh", "tests/run_host.sh", "tests/scripts/quick.txt"], capture_output=True, text=True)
    m = re.search(r"params cutoff (\d+) time (\d+) attack (\d+) trem (\d+) reso (\d+) glide (\d+) bend (\d+)", r.stdout)
    if r.returncode or not m:
        print(r.stdout, r.stderr)
        print("quick: FAIL")
        return 1
    fail = 0
    for (name, want), got in zip(WANT.items(), (int(g) for g in m.groups())):
        ok = got == want
        fail |= not ok
        print(f"{name:14} {got:4} (want {want}) {'ok' if ok else 'FAIL'}")
    print("quick: " + ("FAIL" if fail else "ok"))
    return fail


if __name__ == "__main__":
    sys.exit(main())
