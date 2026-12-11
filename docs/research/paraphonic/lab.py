#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Paraphonic voice: the experiments behind docs/research/paraphonic-voice.md.

The sequel to docs/research/nonlinear/lab.py, whose oscillators, analysis and plotting it reuses. Reproducible (seeded),
numpy and scipy only. Writes:
  docs/research/paraphonic/fig/*.svg, *.png     the report's figures
  docs/research/paraphonic/results.json         every number the report quotes
  build/research/para-*.wav                     level-matched audio (-18 dBFS RMS, 16-bit, 44.1 kHz)
Run from anywhere:  python docs/research/paraphonic/lab.py      (about two minutes)

The Helios path is modelled in floating point after firmware/src/helios_voice.h: two saws (or what the experiment
needs) -> DRIVE's gain into tanh(x + b) - tanh(b) -> a DC blocker -> the four-pole ladder with a tanh on its loop's
input, its input (1 - k/8) and output (1 + k/4) gains -> the soft knee. Every comparison is level-matched."""
import importlib.util
import json
import math
import sys
from pathlib import Path

import numpy as np
from scipy import signal

HERE = Path(__file__).resolve().parent
_spec = importlib.util.spec_from_file_location("nonlinear_lab", HERE.parent / "nonlinear" / "lab.py")
nl = importlib.util.module_from_spec(_spec)      # (the first study's toolbox)
_spec.loader.exec_module(nl)

FS = nl.FS
FIG = HERE / "fig"
nl.FIG = FIG                                     # (its plotters write here)
RES = {}
F1 = 110.0
RNG = np.random.default_rng(7)

# ---------------------------------------------------------------------------------------------------------------- the path


def drive(x, g=1.7, b=0.0):
    """DRIVE's curve: the tilt before the gain, the slope at 0 made up (as cv_block's comp, in full)."""
    tb = math.tanh(b)
    return (np.tanh(g * x + b) - tb) / (1 - tb * tb) / g


def dc_block(x, fc=14.0):
    R = 1 - 2 * math.pi * fc / FS
    y = np.empty_like(x)
    px = py = 0.0
    for n, v in enumerate(x):
        py = v - px + R * py
        px = v
        y[n] = py
    return y


class Ladder:
    """Helios's lad_step in floating point: four trapezoidal one-poles, the loop solved for its linear part, a tanh on
    the first stage's input; the input into the loop lower and the output higher as k rises."""

    def __init__(self, fc, k):
        self.s = [0.0] * 4
        self.set(fc, k)

    def set(self, fc, k):
        g = math.tan(math.pi * min(fc, 0.45 * FS) / FS)
        self.G, self.k = g / (1 + g), k

    def step(self, v0):
        G, k, s = self.G, self.k, self.s
        xin = v0 * (1 - k / 8)
        acc = G ** 3 * s[0] * (1 - G) + G ** 2 * s[1] * (1 - G) + G * s[2] * (1 - G) + s[3] * (1 - G)
        y4 = (G ** 4 * xin + acc) / (1 + k * G ** 4)
        u = math.tanh(xin - k * y4)
        for i in range(4):
            v = (u - s[i]) * G
            u = v + s[i]
            s[i] = u + v
        return u * (1 + k / 4)


def ladder(x, fc, k):
    L = Ladder(fc, k)
    return np.array([L.step(v) for v in x])


def knee(y):
    a = np.abs(y)
    return np.where(a < 0.5, y, np.sign(y) * (0.5 + 0.5 * np.tanh((a - 0.5) / 0.5)))


def k_of(reso):
    """RESO (0..127) -> the ladder's k, Helios's bent turn."""
    r = reso / 127
    return 4.45 * (r + 0.41 * r * (1 - r))


def helios(x, g=1.7, b=0.0, fc=1300.0, reso=30):
    return knee(ladder(dc_block(drive(x, g, b)), fc, k_of(reso)))


def linear_path(x, fc=1300.0, reso=30):
    """The same filter with no curve anywhere: the 'linear paraphonic' baseline."""
    k = k_of(reso)
    L = Ladder(fc, k)
    out = np.empty_like(x)
    G = L.G
    for n, v0 in enumerate(x):                   # (the ladder without its tanh)
        s = L.s
        xin = v0 * (1 - k / 8)
        acc = sum(G ** (3 - i) * s[i] * (1 - G) for i in range(4))
        y4 = (G ** 4 * xin + acc) / (1 + k * G ** 4)
        u = xin - k * y4
        for i in range(4):
            v = (u - s[i]) * G
            u = v + s[i]
            s[i] = u + v
        out[n] = u * (1 + k / 4)
    return out


def saw_naive(ph):
    return 2 * (ph % 1.0) - 1


def os_render(phase_fn, n, os=8):
    """Render a naive waveform at os x the rate and decimate: band-limited enough for these spectra."""
    y = phase_fn(np.arange(n * os) / (FS * os))
    return signal.resample_poly(y, 1, os)


def level(x):
    return x * (0.1 / nl.rms(x))

# ---------------------------------------------------------------------------------------------------------------- 1 coupling


def coupled_phases(f1, f2, K, n, dt=1 / FS):
    """Two relaxation (saw) oscillators that pull each other: each resets when its ramp reaches 1 + K x the other's
    output, as a comparator whose threshold the shared supply moves (pulse coupling). f1, f2 may be arrays (one run
    per element). Returns the cycles each counts over the second half of n steps (the first half settles)."""
    f1 = np.asarray(f1, float); f2 = np.asarray(f2, float)
    p1 = np.zeros(np.broadcast(f1, f2).shape); p2 = p1 + 0.37
    c1 = np.zeros_like(p1); c2 = np.zeros_like(p1)
    i1, i2 = f1 * dt, f2 * dt
    for k in range(n):
        if k == n // 2:
            m1, m2 = c1 + p1, c2 + p2
        s1, s2 = 2 * p1 - 1, 2 * p2 - 1
        p1 = p1 + i1; p2 = p2 + i2
        w1 = p1 >= 1 + K * s2
        w2 = p2 >= 1 + K * s1
        p1 = np.where(w1, p1 - 1 - K * s2, p1); c1 += w1
        p2 = np.where(w2, p2 - 1 - K * s1, p2); c2 += w2
    return c1 + p1 - m1, c2 + p2 - m2


def coupled_saws(f1, f2, K, n):
    """Audio of the coupled pair (PolyBLEP saws), f1 and f2 per sample arrays or scalars."""
    f1 = np.broadcast_to(np.asarray(f1, float), (n,)); f2 = np.broadcast_to(np.asarray(f2, float), (n,))
    p = [0.0, 0.37]
    out = np.empty((2, n))

    def blep(t, d):
        if t < d:
            t /= d; return t + t - t * t - 1
        if t > 1 - d:
            t = (t - 1) / d; return t * t + t + t + 1
        return 0.0
    for i in range(n):
        s = [2 * p[0] - 1, 2 * p[1] - 1]
        inc = [f1[i] / FS, f2[i] / FS]
        for o in (0, 1):
            p[o] += inc[o]
            th = 1 + K * s[1 - o]
            if p[o] >= th:
                p[o] -= th
            out[o, i] = 2 * p[o] - 1 - blep(p[o] % 1.0, inc[o])
    return out[0], out[1]


def exp_coupling():
    # The phase model runs at 32 steps a cycle (its results match 64 to a tenth of a cent) and long enough to average
    # several slow slips: a beat a few cents wide lasts seconds.
    spc = 32
    run = dict(dt=1 / (F1 * spc))
    Ks = [0.0, 0.0005, 0.001, 0.002]
    # (a) near unison: heard detune against set detune, in cents
    cents = np.linspace(-16, 16, 129)
    near = {}
    for K in Ks:
        c1, c2 = coupled_phases(F1, F1 * 2 ** (cents / 1200), K, 4000 * spc, **run)
        near[K] = 1200 * np.log2(c2 / c1)
    nl.svg_plot("coupling_unison.svg", [(cents, near[K], f"K = {K:g}") for K in Ks],
                "Pulled saws near unison: heard detune against set detune", "set detune (cents)",
                "heard detune (cents)", (-16, 16), (-16, 16))
    lock, heard = {}, {}
    for K in Ks:
        lk = np.abs(near[K]) < 0.05
        lock[str(K)] = round(float(cents[lk].max() - cents[lk].min()), 2) if lk.sum() > 1 else 0.0
        heard[str(K)] = {f"{c:g}": round(float(np.interp(c, cents, near[K])), 2) for c in (2, 4, 8, 12)}
    # (b) the staircase over unison..octave+: where the pair locks to a small ratio
    ratios = np.linspace(0.97, 2.06, 1091)
    stair = {}
    for K in (0.0, 0.001, 0.002):
        c1, c2 = coupled_phases(F1, F1 * ratios, K, 1500 * spc, **run)
        stair[K] = c2 / c1
    nl.svg_plot("coupling_staircase.svg",
                [(ratios, 1200 * np.log2(stair[K] / ratios), f"K = {K:g}") for K in (0.0, 0.001, 0.002)],
                "Pull toward small ratios (heard minus set, cents)", "set ratio f2/f1", "pull (cents)", (0.97, 2.06),
                (-12, 12))
    tongues = {}
    for K in (0.001, 0.002):
        r = {}
        for name, q in (("1:1", 1.0), ("2:1", 2.0), ("3:2", 1.5), ("4:3", 4 / 3), ("5:4", 1.25), ("5:3", 5 / 3)):
            m = np.abs(stair[K] - q) < q * 3e-5
            w = ratios[m]
            r[name] = round(float(1200 * math.log2(w.max() / w.min())), 1) if len(w) > 1 else 0.0
        tongues[str(K)] = r
    # (c) the beat's shape just outside the lock: power of the sum, 20 ms frames
    env = []
    for K, d in ((0.0, 4.0), (0.001, 4.0)):
        a, b = coupled_saws(F1, F1 * 2 ** (d / 1200), K, int(4 * FS))
        s = signal.lfilter(*signal.butter(2, 200 / (FS / 2)), a + b)
        e = np.sqrt(np.convolve(s ** 2, np.ones(882) / 882, "same"))[::441]
        env.append((np.arange(len(e)) * 0.01, 20 * np.log10(e / e.max() + 1e-9), f"K = {K:g}, set +{d:g} c"))
    nl.svg_plot("coupling_beat.svg", env, "The fundamental's beat at +4 cents: even, or dwelling in phase",
                "time (s)", "level (dB)", (0, 4), (-30, 1))
    # audio: a detune sweep through unison, and a fifth, each free and pulled, through the Helios path
    n = int(12 * FS)
    sweep = F1 * 2 ** (np.linspace(-12, 12, n) / 1200)
    for K, tag in ((0.0, "free"), (0.001, "pulled")):
        a, b = coupled_saws(F1, sweep, K, n)
        nl.write_wav(f"para-couple-unison-{tag}.wav", helios(0.5 * (a + b)))
        a, b = coupled_saws(F1, F1 * 1.5 * 2 ** (np.linspace(-15, 15, n) / 1200), K, n)
        nl.write_wav(f"para-couple-fifth-{tag}.wav", helios(0.5 * (a + b)))
    RES["coupling"] = {"lock_width_unison_cents": lock, "heard_cents_at_set": heard, "lock_width_cents": tongues}

# ---------------------------------------------------------------------------------------------------------------- 2 poly vs para


IVS = [("one key", 1.0), ("unison +7 c", 2 ** (7 / 1200)), ("m2", 2 ** (1 / 12)), ("m3", 2 ** (3 / 12)),
       ("M3", 2 ** (4 / 12)), ("4th", 2 ** (5 / 12)), ("tritone", 2 ** (6 / 12)), ("5th", 2 ** (7 / 12)),
       ("octave", 2.0)]


def exp_poly_vs_para():
    """The same two notes through: a polyphonic path (each note its own drive, ladder and knee), a linear paraphonic
    one (one filter, no curve) and Helios's (one curve, one nonlinear ladder, one knee). With one key the three play
    one note (the 'one key' row: both oscillators on it, as Helios does; the poly path gives it one voice)."""
    n = nl.N
    tab = {}
    for name, r in IVS:
        a = nl.osc("saw", F1, n) * 0.5
        b = nl.osc("saw", F1 * r, n, ph=0.13) * 0.5
        cp = nl.partials("saw", F1) + nl.partials("saw", F1 * r)
        row = {}
        for g, b_ in ((1.7, 0.0), (4.0, 0.0), (4.0, 0.6)):
            if name == "one key":
                poly = helios(a + b, g, b_)
            else:
                poly = helios(2 * a, g, b_) + helios(2 * b, g, b_)   # (each voice at a full oscillator's level)
            para = helios(a + b, g, b_)
            row[f"drive {g:g} bias {b_:g}"] = {
                "poly": {k: round(v, 3 if k == "rough" else 1) for k, v in nl.analyse(level(poly), cp, F1).items()},
                "para": {k: round(v, 3 if k == "rough" else 1) for k, v in nl.analyse(level(para), cp, F1).items()},
            }
        lin = linear_path(a + b)
        row["linear"] = {k: round(v, 3 if k == "rough" else 1) for k, v in nl.analyse(level(lin), cp, F1).items()}
        tab[name] = row
        if name in ("M3", "5th"):
            nl.write_wav(f"para-pvp-{name}-poly.wav", helios(2 * a, 4.0, 0.6) + helios(2 * b, 4.0, 0.6))
            nl.write_wav(f"para-pvp-{name}-para.wav", helios(a + b, 4.0, 0.6))
            nl.write_wav(f"para-pvp-{name}-linear.wav", lin)
    RES["poly_vs_para"] = tab

# ---------------------------------------------------------------------------------------------------------------- 3 X-MOD


XIVS = [("unison +7 c", 2 ** (7 / 1200)), ("m2", 2 ** (1 / 12)), ("M2", 2 ** (2 / 12)), ("m3", 2 ** (3 / 12)),
        ("M3", 2 ** (4 / 12)), ("4th", 2 ** (5 / 12)), ("tritone", 2 ** (6 / 12)), ("5th", 2 ** (7 / 12)),
        ("m6", 2 ** (8 / 12)), ("M6", 2 ** (9 / 12)), ("m7", 2 ** (10 / 12)), ("octave", 2.0), ("5th just", 1.5),
        ("M3 just", 1.25)]


def xmod_pair(f1, f2, d, n):
    """Helios's X-MOD: OSC2's saw moves OSC1's increment by up to d x itself (linear FM, deviation in proportion to
    OSC1's own frequency, so the index is d x f1 / f2), 8x oversampled."""
    os = 8
    t = np.arange(n * os) / (FS * os)
    p2 = (f2 * t + 0.13) % 1.0
    m = 2 * p2 - 1
    inst = f1 * np.maximum(1 + d * m, 1 / 16)
    p1 = np.cumsum(inst) / (FS * os)
    y1 = signal.resample_poly(2 * (p1 % 1.0) - 1, 1, os)
    y2 = signal.resample_poly(m, 1, os)
    return y1, y2


def exp_xmod():
    n = nl.N
    tab = {}
    for name, r in XIVS:
        row = {}
        cp = nl.partials("saw", F1) + nl.partials("saw", F1 * r)
        for d in (0.0, 0.15, 0.4):
            y1, y2 = xmod_pair(F1, F1 * r, d, n)
            y = 0.5 * (y1 + y2)
            P = nl.power(y)
            band = nl.FREQ > 12
            row[f"d {d:g}"] = {"rough": round(nl.roughness(P), 3),
                               "new_db": round(nl.analyse(y, cp, F1)["gen_db"], 1),
                               "centroid": round(float((nl.FREQ[band] * P[band]).sum() / P[band].sum()))}
        tab[name] = row
    RES["xmod"] = tab
    names = [k for k, _ in XIVS[:12]]
    x = np.arange(len(names))
    nl.svg_plot("xmod_rough.svg",
                [(x, [tab[k][f"d {d:g}"]["rough"] for k in names], f"X-MOD depth {d:g}") for d in (0.0, 0.15, 0.4)],
                "Roughness of two saws, OSC2 (high) into OSC1 (low): 0 unison .. 11 octave",
                "interval (0 = unison +7 c, 1 = m2 ... 11 = octave)", "roughness (Sethares)", (0, 11), (0, 1.2))
    # audio: a held low A, the upper note walking through the intervals
    seq = [r for _, r in XIVS[:12]]
    parts = []
    for r in seq:
        y1, y2 = xmod_pair(55.0, 55.0 * r, 0.4, int(0.7 * FS))
        parts.append(0.5 * (y1 + y2))
    nl.write_wav("para-xmod-walk.wav", helios(np.concatenate(parts), fc=2500))

# ---------------------------------------------------------------------------------------------------------------- 4 sync


def sync_pair(f1, f2, n):
    """OSC2 hard-synced to OSC1: it restarts at every OSC1 wrap, so it runs ratio cycles per OSC1 cycle."""
    os = 16
    t = np.arange(n * os) / (FS * os)
    p1 = (f1 * t) % 1.0
    p2 = (p1 * (f2 / f1)) % 1.0
    return signal.resample_poly(2 * p2 - 1, 1, os)


def exp_sync():
    n = nl.N
    ratios = 2 ** (np.arange(0, 25) / 12)
    peak, cen = [], []
    for r in ratios:
        y = sync_pair(F1, F1 * r, n)
        P = nl.power(y)
        h = np.array([P[nl.mask_at([F1 * k], 1.5)].sum() for k in range(1, 40)])
        peak.append(int(np.argmax(h[1:]) + 2))   # (the strongest harmonic above the fundamental: the formant)
        cen.append(float((np.arange(1, 40) * h).sum() / h.sum()))
    semis = np.arange(0, 25)
    nl.svg_plot("sync_formant.svg", [(semis, peak, "strongest harmonic (above the 1st)"),
                                     (semis, cen, "centroid (harmonic number)"),
                                     (semis, ratios, "f2 / f1")],
                "Sync: the upper key moves the formant, the pitch stays the lower key's", "interval (semitones)",
                "harmonic of f1", (0, 24), (0, 6))
    RES["sync"] = {"semitones": semis.tolist(), "peak_harmonic": peak, "centroid_harmonic": [round(c, 2) for c in cen]}
    # audio: a held A1, the upper key playing a line: one pitch, a moving vowel
    line = [12, 16, 19, 24, 19, 16, 14, 12, 7, 12]
    y = np.concatenate([sync_pair(55.0, 55.0 * 2 ** (s / 12), int(0.45 * FS)) for s in line])
    nl.write_wav("para-sync-line.wav", helios(y, fc=3000))

# ---------------------------------------------------------------------------------------------------------------- 5 glide


def glide_paths(a0, a1, secs, tau, rate):
    """Two pitch lines (semitones) from chord a0 to a1: one-pole (Helios: both arrive together) and constant rate (the
    smaller move lands first)."""
    t = np.arange(int(secs * FS)) / FS
    a0, a1 = np.array(a0, float), np.array(a1, float)
    exp = a1[:, None] + (a0 - a1)[:, None] * np.exp(-t / tau)[None, :]
    lin = np.empty_like(exp)
    for o in range(2):
        d = a1[o] - a0[o]
        lin[o] = a0[o] + np.sign(d) * np.minimum(np.abs(d), rate * t)
    return t, exp, lin


def exp_glide():
    res = {}
    for name, a0, a1 in (("C-E to D-G", (0, 4), (2, 7)), ("C-G to E-A", (0, 7), (4, 9)), ("A-C to G-E", (0, 3), (-2, 7))):
        t, e, l = glide_paths(a0, a1, 1.0, 0.12, 12.0)
        ie, il = e[1] - e[0], l[1] - l[0]
        fin = a1[1] - a1[0]
        res[name] = {"interval_settled_ms_one_pole": round(1000 * float(t[np.argmax(np.abs(ie - fin) < 0.1)]), 1),
                     "interval_settled_ms_constant_rate": round(1000 * float(t[np.argmax(np.abs(il - fin) < 0.1)]), 1),
                     "oscillators_arrive_ms_constant_rate": [round(1000 * abs(a1[o] - a0[o]) / 12.0, 1) for o in (0, 1)]}
        if name == "A-C to G-E":
            nl.svg_plot("glide_interval.svg", [(t, ie, "one-pole (Helios)"), (t, il, "constant rate, 12 st/s")],
                        f"The interval while gliding {name}", "time (s)", "interval (semitones)", (0, 0.8), (2, 10))
            for tag, p in (("onepole", e), ("rate", l)):
                f1 = 110 * 2 ** (np.concatenate([np.full(int(0.6 * FS), a0[0]), p[0]]) / 12)
                f2 = 110 * 2 ** (np.concatenate([np.full(int(0.6 * FS), a0[1]), p[1]]) / 12)
                a, b = coupled_saws(f1, f2, 0.0, len(f1))
                nl.write_wav(f"para-glide-{tag}.wav", helios(0.5 * (a + b), 3.0, 0.5))
    RES["glide"] = res

# ---------------------------------------------------------------------------------------------------------------- 6 feedback


def helios_fb(x, gfb, g=1.7, fc=1300.0, reso=30, hp=20.0):
    """Helios's path with the filter's output fed back to the drive's input through a DC-blocking high-pass and one
    sample of delay (the Minimoog's output-into-input trick, bounded by the curves already in the path)."""
    L = Ladder(fc, k_of(reso))
    R = 1 - 2 * math.pi * hp / FS
    y = np.empty_like(x)
    prev = hx = hy = 0.0
    dx = dy = 0.0
    Rd = 1 - 2 * math.pi * 14 / FS
    for n, v in enumerate(x):
        hy = prev - hx + R * hy; hx = prev        # (the loop's high-pass)
        u = math.tanh(g * (v + gfb * hy)) / g
        dy = u - dx + Rd * dy; dx = u            # (the drive's DC blocker)
        o = L.step(dy)
        prev = o
        a = abs(o)
        y[n] = o if a < 0.5 else math.copysign(0.5 + 0.5 * math.tanh((a - 0.5) / 0.5), o)
    return y


def exp_feedback():
    n = nl.N
    res = {}
    for name, r in (("5th", 2 ** (7 / 12)), ("M3", 2 ** (4 / 12)), ("one key", 1.0)):
        a = nl.osc("saw", F1, n) * 0.5
        b = nl.osc("saw", F1 * r, n, ph=0.13) * 0.5
        cp = nl.partials("saw", F1) + nl.partials("saw", F1 * r)
        row = {}
        for gfb in (-1.5, -0.8, 0.0, 0.4, 0.8, 1.2, 1.6):
            y = helios_fb(a + b, gfb)
            m = nl.analyse(level(y), cp, F1)
            tail = helios_fb(np.concatenate([a[:FS // 2] + b[:FS // 2], np.zeros(FS)]), gfb)[-FS // 2:]
            row[f"{gfb:g}"] = {"new_db": round(m["gen_db"], 1), "sub_db": round(m["sub_db"], 1),
                               "rough": round(m["rough"], 3), "centroid": round(m["centroid"]),
                               "crest_db": round(nl.db(np.abs(y).max() / nl.rms(y)), 1),
                               "rms_db": round(nl.db(nl.rms(y)), 1),
                               "tail_db": round(nl.db(nl.rms(tail) + 1e-12), 1)}
        # the same path with no feedback, its drive raised: does feedback give anything more drive does not?
        for g in (3.0, 6.0):
            y = helios_fb(a + b, 0.0, g=g)
            m = nl.analyse(level(y), cp, F1)
            row[f"0, drive {g:g}"] = {"new_db": round(m["gen_db"], 1), "sub_db": round(m["sub_db"], 1),
                                      "rough": round(m["rough"], 3), "centroid": round(m["centroid"]),
                                      "crest_db": round(nl.db(np.abs(y).max() / nl.rms(y)), 1)}
        res[name] = row
        if name == "5th":
            for gfb in (0.0, 1.2, -1.5):
                nl.write_wav(f"para-feedback-{gfb:g}.wav", helios_fb(a + b, gfb, fc=900, reso=60))
    RES["feedback"] = res

# ---------------------------------------------------------------------------------------------------------------- 7 the joining key


def env_ads(gates, a=0.002, d=0.30, s=0.3, mode="legato"):
    """The filter envelope over per-sample events. gates: [(t, kind)], kind 'first' (from silence) or 'join' (a key
    joins). legato: a joining key does nothing (Helios); current: it restarts the attack from where the envelope is;
    zero: it restarts from 0 (a multi-trigger)."""
    n = int(3.2 * FS)
    e = np.zeros(n)
    lvl, stage = 0.0, "idle"
    ev = {int(t * FS): k for t, k in gates}
    ka, kd = 1 / (a * FS), math.exp(-1 / (d * FS))
    for i in range(n):
        k = ev.get(i)
        if k == "first" or (k == "join" and mode != "legato"):
            stage = "att"
            if mode == "zero" and k == "join":
                lvl = 0.0
        if stage == "att":
            lvl += ka
            if lvl >= 1:
                lvl, stage = 1.0, "dec"
        elif stage == "dec":
            lvl = s + (lvl - s) * kd
        e[i] = lvl
    return e


def exp_join():
    """A held A2; E3 joins at 0.8 s, leaves at 1.6 s; C#3 joins at 2.4 s. OSC1 plays the lowest key, OSC2 the
    highest. Four ways to greet the joining key: legato (Helios now), the filter envelope restarted from its level,
    the amplitude restarted from 0 (a multi-trigger: Erebus's re-trigger, Odyssey-like), and OSC2 alone dipped and
    faded back in over 4 ms before the shared filter (a per-oscillator gate)."""
    n = int(3.2 * FS)
    t = np.arange(n) / FS
    f2 = np.where((t >= 0.8) & (t < 1.6), 164.81, np.where(t >= 2.4, 138.59, 110.0))
    a, b = coupled_saws(110.0, f2, 0.0, n)
    gates = [(0.0, "first"), (0.8, "join"), (2.4, "join")]
    res, curves = {}, []
    hp = signal.butter(2, 2000 / (FS / 2), "high")
    for mode in ("legato", "current", "zero", "osc gate"):
        fe = env_ads(gates, mode="current" if mode == "current" else "legato")
        amp = np.ones(n)
        g2 = np.ones(n)
        if mode == "zero":
            amp = env_ads(gates, a=0.003, d=10.0, s=1.0, mode="zero")
            fe = env_ads(gates, mode="zero")
        if mode == "osc gate":
            for tj in (0.8, 2.4):
                i0 = int(tj * FS)
                g2[i0:i0 + int(0.004 * FS)] = np.linspace(0, 1, int(0.004 * FS))
        x = 0.5 * (a + b * g2)
        L = Ladder(300.0, k_of(40))
        cut = 300.0 * 2 ** (4.5 * fe)
        y = np.empty(n)
        for i in range(n):
            if i % 16 == 0:
                L.set(cut[i], k_of(40))
            y[i] = L.step(math.tanh(1.7 * x[i]) / 1.7)
        y = knee(y) * amp
        h = signal.lfilter(*hp, y)
        e = np.sqrt(np.convolve(h ** 2, np.ones(220) / 220, "same"))
        ref = e[int(0.003 * FS):int(0.06 * FS)].max()          # the first key's onset
        r = {}
        for tj in (0.8, 2.4):
            i0 = int(tj * FS)
            r[f"{tj:g}"] = round(nl.db(e[i0:i0 + int(0.06 * FS)].max() / ref), 1)
        res[mode] = r
        curves.append((t[::100], 20 * np.log10(e[::100] / e.max() + 1e-6), mode))
        nl.write_wav(f"para-join-{mode.replace(' ', '')}.wav", y)
    nl.svg_plot("join_onsets.svg", curves, "Energy above 2 kHz: the joining keys at 0.8 s and 2.4 s", "time (s)",
                "dB", (0, 3.2), (-50, 1))
    RES["join"] = res

# ---------------------------------------------------------------------------------------------------------------- main


def main():
    FIG.mkdir(parents=True, exist_ok=True)
    only = sys.argv[1:]
    for f in (exp_coupling, exp_poly_vs_para, exp_xmod, exp_sync, exp_glide, exp_feedback, exp_join):
        if only and f.__name__ not in only:
            continue
        print("..", f.__name__, flush=True)
        f()
    path = HERE / "results.json"
    old = json.loads(path.read_text()) if only and path.exists() else {}
    old.update(RES)
    path.write_text(json.dumps(old, indent=1))
    print("figures:", FIG, " audio:", nl.OUT)


if __name__ == "__main__":
    main()
