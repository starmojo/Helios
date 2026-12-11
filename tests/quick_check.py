#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""HOME's quick panel on the host (helios.c; specs/stage-ui.md): runs tests/scripts/quick.txt, where SELECT on HOME
steps K1..K4 through other pages' knobs, and reads the parameters the host prints at the end ("params ..."): each K1
turn must land on the quick panel's page (HOME's cutoff, AMP's attack, ECHO's time, OSC's blend), SELECT goes round both
ways (back past HOME: HALL; on past HALL: HOME). HOME always returns to its own knobs, and pressing it from
the base panel also centers PITCH; K1..K4 speed up when spun fast (x2, x4) and step one a detent when
turned slowly."""
import re
import subprocess
import sys

# HeliOS's values (firmware/src/helios_voice.h) plus the script's turns
WANT = {"HOME cutoff": 80 + 3 - 1 + 4, "ECHO time": 63 + 10, "AMP attack": 2 + 5, "OSC blend": 72 + 7, "HOME reso": 30 + 35 + 5,
        "HALL air": 64 + 2, "HOME pitch": 64 + 20 - 3}


def main():
    r = subprocess.run(["sh", "tests/run_host.sh", "tests/scripts/quick.txt"], capture_output=True, text=True)
    m = re.search(r"params cutoff (\d+) time (\d+) attack (\d+) blend (\d+) reso (\d+) hall air (\d+) bend (\d+)", r.stdout)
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
