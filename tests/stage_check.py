#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Chronos's stage controls on the host (specs/stage-ui.md): runs tests/run_host.sh tests/scripts/tunnel.txt and
checks the voice's trace (chronos.c, host builds: "osc LO HI held N"):
  - HOLD (PLAY) keeps both notes sounding after the keys are let go;
  - KILL (ARP) ends them at once (within a control block or two);
then tiles every shot the script asks for into build/host/tunnel-sheet.png (specs/screen.md#validation: idle, one
note, two notes, HOLD, SYNC, DELAY THROW, KILL, footages, octave and transpose, GLOBAL) to look at."""
import re
import subprocess
import sys
from pathlib import Path

from PIL import Image

SCRIPT = "tests/scripts/tunnel.txt"
KEYS_UP, KILL = 1600, 2800                      # (the script: the keys let go under HOLD; ARP tapped)


def main():
    for p in Path("build/host").glob("dinghy-*.png"):
        p.unlink()
    r = subprocess.run(["sh", "tests/run_host.sh", SCRIPT], capture_output=True, text=True)
    if r.returncode:
        print(r.stdout, r.stderr)
        return 1
    trace = [(int(m.group(1)), int(m.group(2))) for m in re.finditer(r"^\s*(\d+) ms  osc \d+ \d+ held (\d+)", r.stdout, re.M)]
    held = lambda t: [h for ms, h in trace if ms <= t][-1]
    fail = 0
    ok = held(KEYS_UP + 50) == 2 and held(KILL - 1) == 2
    fail |= not ok
    print(f"HOLD: keys let go at {KEYS_UP} ms, held {held(KEYS_UP + 50)} after, {held(KILL - 1)} until KILL "
          f"{'ok' if ok else 'FAIL'}")
    ok = held(KILL + 12) == 0
    fail |= not ok
    print(f"KILL at {KILL} ms: held {held(KILL + 12)} 12 ms later {'ok' if ok else 'FAIL'}")
    shots = [int(m.group(1)) for m in re.finditer(r"^(\d+) shot", Path(SCRIPT).read_text(), re.M)]
    sheet = Image.new("RGB", (240 * 5, 240 * ((len(shots) + 4) // 5)))
    for i, t in enumerate(shots):
        sheet.paste(Image.open(f"build/host/dinghy-{t}.png").resize((240, 240)), ((i % 5) * 240, (i // 5) * 240))
    sheet.save("build/host/tunnel-sheet.png")
    print(f"{len(shots)} shots -> build/host/tunnel-sheet.png")
    print("stage: " + ("FAIL" if fail else "ok"))
    return 1 if fail else 0


if __name__ == "__main__":
    sys.exit(main())
