#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Every knob moves the sound over its whole turn (specs/voice.md#knobs). On the host, each sound parameter of the FM-1
is set to 0, 1, 4, 8, 16, 32, 48, 64, 96 and 127 in turn on HeliOS (some with another knob up, so they have something
to act on: CONTEXT), and the same phrase is played each time (F3, then C5, let go, the tail: 4 s). tests/knob_meter.c
says how far apart the renders sound (third-octave bands, dB). The rule, per knob:
  - REACH: the farthest value sounds 3 dB or more from 0 (a knob that does not reach 3 dB is not worth a place);
  - FIRST STEP: 0 -> 1 is at most 15 % of all the change along the turn (a first step that is the whole effect makes
    the rest of the turn useless: the phaser's DEPTH was 48 %);
  - SPREAD: 10 % to 90 % of the change lies over 60 values or more (not crowded into a corner of the turn).
A choice (a wave, a shape, the slope): any two of its options 1.5 dB or more apart.
EXEMPT says why a knob skips SPREAD: the envelopes' times act within the meter's 46 ms frames over most of their turn
(0.5 ms .. ~50 ms: heard as a click or a softness, not seen in a band's level), so their spread is the meter's, not
theirs. A report: python3 tests/knob_check.py -v prints every knob's numbers; knob names after it check just those
(python3 tests/knob_check.py -v VINTAGE "MASTER DRIVE")."""
import concurrent.futures
import os
import subprocess
import sys

OUT = "build/host/knob"
VALUES = [0, 1, 4, 8, 16, 32, 48, 64, 96, 127]
HOME, ENV, LFO, FX, EDIT = 8, 4, 5, 2, 6
REACH, FIRST, SPREAD, CHOICE = 3.0, 0.15, 60, 1.5

# name: (mode button, its presses, K 1..4, a choice's count or 0, CONTEXT: [(button, presses, K, value[, a choice's
# count: quicker])])
# K "dest": the LFO's TARGET cells (K3), the value the target; "depth": its DEPTH (K4)
CTX_LFO = [(LFO, 1, "dest", 1), (LFO, 1, 4, 64)]
P = {
    "CUTOFF": (HOME, 0, 1, 0, []),
    "RESO": (HOME, 0, 2, 0, []),
    "ENV AMT": (HOME, 0, 3, 0, []),
    "AMP ATTACK": (ENV, 1, 1, 0, []),
    "AMP DECAY": (ENV, 1, 2, 0, [(ENV, 1, 3, 0)]),     # (with SUSTAIN up, a decay has nowhere to go)
    "AMP SUSTAIN": (ENV, 1, 3, 0, []),
    "AMP RELEASE": (ENV, 1, 4, 0, []),
    "FILTER ATTACK": (ENV, 2, 1, 0, [(HOME, 0, 3, 110)]),   # (the filter's envelope as far as ENV AMT lets it go)
    "FILTER DECAY": (ENV, 2, 2, 0, [(ENV, 2, 3, 0)]),
    "FILTER SUSTAIN": (ENV, 2, 3, 0, []),
    "FENV > OSC2": (ENV, 2, 4, 0, []),
    "KEY TRK": (ENV, 3, 2, 0, []),
    "FILTER": (EDIT, 2, 1, 6, []),
    "X-MOD": (EDIT, 2, 2, 0, []),
    "VINTAGE": (EDIT, 2, 3, 0, []),
    "DETUNE": (EDIT, 2, 4, 0, []),
    "LFO RATE": (LFO, 1, 1, 0, CTX_LFO),
    "LFO SHAPE": (LFO, 1, 2, 6, CTX_LFO),
    "LFO > PITCH": (LFO, 1, "depth", 0, [(LFO, 1, "dest", 0)]),
    "LFO > CUT": (LFO, 1, "depth", 0, [(LFO, 1, "dest", 1)]),
    "LFO > PWM": (LFO, 1, "depth", 0, [(LFO, 1, "dest", 2)]),
    "CHORUS 1": (LFO, 2, 1, 2, []),
    "CHORUS 2": (LFO, 2, 2, 2, []),
    "CHORUS 3": (LFO, 2, 3, 2, []),
    "CHORUS 4": (LFO, 2, 4, 2, [(LFO, 2, 3, 1, 2)]),   # (on 3: 4 is 3 with less dry)
    "PHASER RATE": (LFO, 3, 1, 0, [(LFO, 3, 4, 64)]),
    "PHASER AMOUNT": (LFO, 3, 4, 0, []),
    "PHASER TYPE": (LFO, 3, 2, 2, [(LFO, 3, 4, 64)]),
    "PHASER SCRIPT": (LFO, 3, 3, 2, [(LFO, 3, 4, 64)]),
    "TREMOLO RATE": (LFO, 4, 1, 0, [(LFO, 4, 4, 64)]),
    "TREMOLO DEPTH": (LFO, 4, 4, 0, []),
    "TREMOLO SHAPE": (LFO, 4, 2, 3, [(LFO, 4, 4, 64)]),
    "TREMOLO HARMONIC": (LFO, 4, 3, 2, [(LFO, 4, 4, 127)]),
    "ROTARY SPEED": (LFO, 5, 1, 0, [(LFO, 5, 4, 127)]),
    "ROTARY BALANCE": (LFO, 5, 2, 0, [(LFO, 5, 4, 127)]),
    "ROTARY DRIVE": (LFO, 5, 3, 0, [(LFO, 5, 4, 127)]),
    "ROTARY AMOUNT": (LFO, 5, 4, 0, []),
    "ECHO TIME": (FX, 1, 1, 0, []),
    "ECHO REPEATS": (FX, 1, 2, 0, []),
    "ECHO TONE": (FX, 1, 3, 0, []),
    "ECHO MIX": (FX, 1, 4, 0, []),
    "HALL SIZE": (FX, 2, 1, 0, []),
    "HALL AIR": (FX, 2, 2, 0, [(FX, 2, 4, 100)]),   # (AIR colours the hall: heard as far as MIX lets it be)
    "HALL MIX": (FX, 2, 4, 0, []),
    "MASTER FILTER": (FX, 3, 1, 0, []),   # (64 is off: 0 the darkest low-pass, 127 the highest high-pass)
    "MASTER DRIVE": (FX, 3, 2, 0, []),
    "MASTER COMP": (FX, 3, 3, 0, []),
    "MASTER MIX": (FX, 3, 4, 0, [(FX, 3, 3, 127)]),   # (the compressor's: heard once it compresses)
    # Solo each wave. The factory 16-foot pulse also masks the sub at its own pitch.
    "WAVE 1": (EDIT, 1, 1, 6, [(EDIT, 1, 4, 0)]),
    "WAVE 2": (EDIT, 1, 2, 6, [(EDIT, 1, 4, 127)]),
    "WIDTH": (EDIT, 1, 3, 0, []),
    "BLEND": (EDIT, 1, 4, 0, []),
    "GLIDE 1": (EDIT, 3, 1, 0, []),
    "GLIDE 2": (EDIT, 3, 2, 0, []),
    "NOISE COLOR": (EDIT, 3, 3, 2, [(EDIT, 3, 4, 64)]),   # (heard as far as the noise's level lets it be)
    "NOISE": (EDIT, 3, 4, 0, []),
    "SUB LEVEL": (EDIT, 5, 1, 0, [(EDIT, 1, 4, 0)]),
    "FEEDBACK": (EDIT, 5, 2, 0, [(EDIT, 4, 1, 64)]),
    "DRIVE": (EDIT, 4, 1, 0, []),
    "BIAS": (EDIT, 4, 2, 0, [(EDIT, 4, 1, 64)]),   # (the tilt shows through a curve that bends)
    "SYNC": (EDIT, 4, 3, 2, []),   # (OSC2 restarting on OSC1's cycle: HeliOS's 16' pulse at 8')
    "FILTER FM": (EDIT, 4, 4, 0, []),
}
EXEMPT = {"AMP ATTACK": "time", "AMP DECAY": "time", "AMP RELEASE": "time", "FILTER ATTACK": "time",
          "FILTER DECAY": "time"}


def page(lines, t, btn, presses):
    lines.append(f"{t} btn {HOME}")
    t += 60
    if btn != HOME:
        for _ in range(presses):
            lines.append(f"{t} btn {btn}")
            t += 60
    return t


def turn(lines, t, k, v, count):
    """K k to v: down to 0, then up (a choice one step an event; a jump past 8 detents is taken as it is, and 300 ms
    apart every turn starts fresh, so a small value is not sped up)"""
    t += 300
    if count:
        for _ in range(count):
            lines.append(f"{t} enc {k + 1} -1")
            t += 60
        for _ in range(v):
            lines.append(f"{t} enc {k + 1} 1")
            t += 60
        return t + 300
    lines.append(f"{t} enc {k + 1} -127")
    t += 300
    if v:
        lines.append(f"{t} enc {k + 1} {v}")
        t += 300
    return t + 300


def script(name, v):
    btn, presses, k, count, ctx = P[name]
    lines, t = [], 100
    for (b, p, kk, vv, *cc) in ctx + [(btn, presses, k, v)]:
        t = page(lines, t, b, p)
        if kk == "dest":                         # (the target cells, one step an event)
            t = turn(lines, t, 3, vv, 4)
        elif kk == "depth":
            t = turn(lines, t, 4, vv, 0)
        else:
            t = turn(lines, t, kk, vv, count if (b, p, kk) == (btn, presses, k) else cc[0] if cc else 0)
    lines.append(f"{t} btn {HOME}")
    assert t < 4800, (name, t)
    lines += ["5000 keys 0x1", "5800 keys 0x80000", "6600 keys 0", "9000 end"]   # (F3, then C5; the tail)
    return "\n".join(lines) + "\n"


def tag(name, v):
    return name.replace(" ", "_").replace(">", "to") + f"__{v:03d}"


def render(job):
    base = os.path.join(OUT, job)
    if not os.path.exists(base + ".wav"):
        subprocess.run([os.path.join(OUT, "helios"), base, base + ".txt"], capture_output=True, check=True)
    for f in os.listdir(OUT):                   # (the host's screens: not wanted here)
        if f.startswith(job + "-") and f.endswith(".ppm"):
            try:
                os.remove(os.path.join(OUT, f))
            except FileNotFoundError:
                pass
    return job


def interp(cum, frac):
    """the value at which the change along the turn reaches frac of its whole"""
    tot = cum[-1]
    goal = frac * tot
    for i in range(1, len(cum)):
        if cum[i] >= goal:
            a, b = cum[i - 1], cum[i]
            return VALUES[i - 1] + (VALUES[i] - VALUES[i - 1]) * ((goal - a) / (b - a) if b > a else 0)
    return VALUES[-1]


def main():
    verbose = "-v" in sys.argv
    only = [a for a in sys.argv[1:] if not a.startswith("-")]   # (knob names: check just those)
    for name in [n for n in P if only and n not in only]:
        del P[name]
    os.makedirs(OUT, exist_ok=True)
    for f in os.listdir(OUT):
        os.remove(os.path.join(OUT, f))
    flags = ["-O2", "-w", "-DDINGHY_HOST", '-DAPP_VER="knob"', "-Ifirmware/hal", "-Ifirmware/src", "-Ifirmware/gen"]
    subprocess.run(["cc"] + flags + ["-o", os.path.join(OUT, "helios"), "firmware/src/helios.c"], check=True)
    subprocess.run(["cc", "-O2", "-o", os.path.join(OUT, "knob_meter"), "tests/knob_meter.c", "-lm"], check=True)
    jobs = {}
    for name, (_, _, _, count, _) in P.items():
        jobs[name] = [tag(name, v) for v in (range(count) if count else VALUES)]
        for v, j in zip(range(count) if count else VALUES, jobs[name]):
            with open(os.path.join(OUT, j + ".txt"), "w") as f:
                f.write(script(name, v))
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count() or 4) as ex:
        list(ex.map(render, [j for js in jobs.values() for j in js]))
    fail = 0
    print(f"{'knob':16} {'reach':>6} {'first':>6} {'10..90 %':>10}  (dB from 0; share of the change on 0 -> 1; where)")
    for name, js in jobs.items():
        r = subprocess.run([os.path.join(OUT, "knob_meter")] + [os.path.join(OUT, j + ".wav") for j in js],
                           capture_output=True, text=True, check=True)
        m = [[float(x) for x in row.split()] for row in r.stdout.strip().splitlines()]
        if P[name][3]:                           # a choice
            pairs = [m[i][j] for i in range(len(m)) for j in range(i + 1, len(m))]
            ok = min(pairs) >= CHOICE
            print(f"{name:16} options {min(pairs):5.2f} .. {max(pairs):5.2f} dB apart  {'ok' if ok else 'FAIL'}")
            fail |= not ok
            continue
        adj = [m[i][i + 1] for i in range(len(m) - 1)]
        cum = [0.0]
        for d in adj:
            cum.append(cum[-1] + d)
        reach, first = max(m[0]), adj[0] / cum[-1] if cum[-1] else 1.0
        lo, hi = interp(cum, 0.1), interp(cum, 0.9)
        why = []
        if reach < REACH:
            why.append(f"reach {reach:.1f} dB < {REACH}")
        if first > FIRST:
            why.append(f"the first step {first * 100:.0f} % > {FIRST * 100:.0f}")
        if hi - lo < SPREAD and name not in EXEMPT:
            why.append(f"crowded into {lo:.0f} .. {hi:.0f}")
        fail |= bool(why)
        if why or verbose:
            print(f"{name:16} {reach:6.1f} {first * 100:5.0f}% {lo:4.0f}..{hi:4.0f}  "
                  f"{'FAIL: ' + '; '.join(why) if why else 'ok'}{'  (spread: ' + EXEMPT[name] + ')' if name in EXEMPT else ''}")
    print("knob: " + ("FAIL" if fail else "ok"))
    return fail


if __name__ == "__main__":
    sys.exit(main())
