#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Nonlinear oscillator interaction: the experiments behind docs/research/nonlinear-interaction.md.

Reproducible, no randomness that is not seeded. Needs numpy and scipy only (no plotting library: the figures are SVG and
PNG written here). Writes:
  docs/research/nonlinear/fig/*.svg, *.png      the figures the report shows
  docs/research/nonlinear/results.json          every number the report quotes
  build/research/*.wav                          level-matched audio examples (-18 dBFS RMS, 16-bit, 44.1 kHz)
Run from anywhere:  python docs/research/nonlinear/lab.py

The oscillators are additive (band-limited by construction), so every new partial in a spectrum comes from the
nonlinearity under test, and every non-harmonic partial in the aliasing test is aliasing. Comparisons are level-matched
(equal RMS) before any spectrum, roughness or audio is compared: louder must not pass for richer."""
import json
import math
import struct
import wave
import zlib
from pathlib import Path

import numpy as np
from scipy import signal

FS = 44100
HERE = Path(__file__).resolve().parent
FIG = HERE / "fig"
ROOT = HERE.parents[2]
OUT = ROOT / "build" / "research"
RES = {}

# ---------------------------------------------------------------------------------------------------------------- oscillators

def osc(kind, f, n, ph=0.0, pw=0.25, fs=FS):
    """A band-limited oscillator, peak-to-peak about 2 (partials up to 0.98 x Nyquist). ph: start phase in cycles."""
    t = np.arange(n) / fs
    w = 2 * np.pi * f * t + 2 * np.pi * ph
    y = np.zeros(n)
    kmax = max(1, int(fs * 0.49 // f))
    if kind == "sine":
        return np.sin(w)
    for k in range(1, kmax + 1):
        if kind == "saw":
            y += (2 / np.pi) * ((-1) ** (k + 1)) * np.sin(k * w) / k
        elif kind == "square" and k % 2:
            y += (4 / np.pi) * np.sin(k * w) / k
        elif kind == "tri" and k % 2:
            y += (8 / np.pi ** 2) * ((-1) ** ((k - 1) // 2)) * np.sin(k * w) / k ** 2
        elif kind == "pulse":
            y += (2 / (np.pi * k)) * np.sin(np.pi * k * pw) * np.cos(k * w - np.pi * k * pw) * 2
    pp = y.max() - y.min()
    return y * (2 / pp) - (y.max() + y.min()) / pp


def partials(kind, f, pw=0.25):
    kmax = int(FS * 0.49 // f)
    if kind == "sine":
        return [f]
    ks = range(1, kmax + 1)
    if kind in ("square", "tri"):
        ks = range(1, kmax + 1, 2)
    if kind == "pulse":
        ks = [k for k in ks if abs(math.sin(math.pi * k * pw)) > 1e-6]
    return [k * f for k in ks]

# ---------------------------------------------------------------------------------------------------------------- nonlinearities
# All have slope 1 at 0 (a small signal passes unchanged), so DRIVE alone sets how far into the curve a signal goes.

B_ASYM = 0.35                                   # the bias of the asymmetric curve (its even-order strength)


def asym(x, b=B_ASYM):
    return (np.tanh(x + b) - np.tanh(b)) / (1 - np.tanh(b) ** 2)


def cubic(x):
    return np.where(np.abs(x) < 1, x - x ** 3 / 3, np.sign(x) * 2 / 3)


def helios_lut(x):
    """Helios's softclip as built (firmware/src/helios_dsp.h): tanh from a 257-entry table up to |x| = 2, flat above."""
    return np.sign(x) * np.tanh(np.minimum(np.abs(x), 2.0))


def diode(x):
    """A diode pair's static curve with a series resistor, the usual closed-form stand-in: asinh (log-shaped, unbounded)."""
    return np.arcsinh(x)


NL = {
    "clean": lambda x: x,
    "tanh": np.tanh,
    "cubic": cubic,
    "atan": np.arctan,
    "diode (asinh)": diode,
    "asym tanh": asym,
    "hard clip": lambda x: np.clip(x, -1, 1),
    "fold (sin)": np.sin,
    "helios LUT": helios_lut,
}

# ---------------------------------------------------------------------------------------------------------------- analysis
N = 2 * FS                                      # 2 s: 0.5 Hz bins
WIN = signal.windows.blackmanharris(N)
FREQ = np.fft.rfftfreq(N, 1 / FS)


def power(y):
    Y = np.fft.rfft((y - y.mean()) * WIN)
    return np.abs(Y) ** 2


def mask_at(fs_list, width=3.0):
    m = np.zeros(len(FREQ), bool)
    df = FREQ[1]
    for f in fs_list:
        i = int(round(f / df))
        k = int(width / df) + 1
        m[max(0, i - k):i + k + 1] = True
    return m


def roughness(P):
    """Sethares's model (1993) over the spectrum's peaks above -60 dB: the summed Plomp-Levelt dissonance of every pair."""
    a = np.sqrt(P)
    pk, _ = signal.find_peaks(a, height=a.max() * 1e-3, distance=4)
    f, amp = FREQ[pk], a[pk] / np.sqrt((a[pk] ** 2).sum())
    d = 0.0
    for i in range(len(f)):
        df = np.abs(f[i + 1:] - f[i])
        s = 0.24 / (0.021 * np.minimum(f[i], f[i + 1:]) + 19)
        d += float((amp[i] * amp[i + 1:] * (np.exp(-3.5 * s * df) - np.exp(-5.75 * s * df))).sum())
    return d


def analyse(y, clean_partials, fmin):
    """Shares of the output's power (level-independent): new partials, those below the lowest fundamental (the 'sub'),
    the strongest sub component; roughness; centroid."""
    P = power(y)
    band = FREQ > 12
    tot = P[band].sum()
    old = mask_at(clean_partials)
    gen = P[band & ~old].sum() / tot
    subm = band & ~old & (FREQ < fmin * 0.97)
    sub = P[subm].sum() / tot
    if subm.any() and P[subm].max() > 0:
        i = np.argmax(np.where(subm, P, 0))
        sub_f, sub_db = float(FREQ[i]), 10 * math.log10(P[subm].max() / P[band].max() + 1e-30)
    else:
        sub_f, sub_db = 0.0, -200.0
    cen = float((FREQ[band] * P[band]).sum() / tot)
    return {"gen_db": 10 * math.log10(gen + 1e-15), "sub_db": 10 * math.log10(sub + 1e-15), "sub_f": sub_f,
            "sub_peak_db": sub_db, "rough": roughness(P), "centroid": cen}


def rms(y):
    return float(np.sqrt(np.mean(y ** 2)))


def db(x):
    return 20 * math.log10(max(x, 1e-12))

# ---------------------------------------------------------------------------------------------------------------- figures

COL = ["#222222", "#c0392b", "#2471a3", "#d68910", "#1e8449", "#7d3c98", "#16a085", "#a04000", "#5d6d7e"]


def svg_plot(name, series, title, xlabel, ylabel, xlim, ylim, xlog=False, w=720, h=360, legend=True):
    """series: [(x, y, label)] lines; a minimal plotter (axes, ticks, grid, legend)."""
    L, R, T, B = 64, 16, 34, 46
    pw, ph = w - L - R, h - T - B

    def X(x):
        if xlog:
            return L + pw * (math.log10(x) - math.log10(xlim[0])) / (math.log10(xlim[1]) - math.log10(xlim[0]))
        return L + pw * (x - xlim[0]) / (xlim[1] - xlim[0])

    def Y(y):
        return T + ph * (1 - (y - ylim[0]) / (ylim[1] - ylim[0]))

    o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" font-family="sans-serif" font-size="11">',
         f'<rect width="{w}" height="{h}" fill="white"/>',
         f'<text x="{w / 2}" y="18" text-anchor="middle" font-size="13" font-weight="bold">{title}</text>']
    if xlog:
        ticks = [t for t in (10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000) if xlim[0] <= t <= xlim[1]]
    else:
        st = (xlim[1] - xlim[0]) / 6
        mag = 10 ** math.floor(math.log10(st))
        st = min((1, 2, 2.5, 5, 10), key=lambda m: abs(m * mag - st)) * mag
        ticks = list(np.arange(math.ceil(xlim[0] / st) * st, xlim[1] + st * 0.01, st))
    for t in ticks:
        o.append(f'<line x1="{X(t):.1f}" y1="{T}" x2="{X(t):.1f}" y2="{T + ph}" stroke="#e5e5e5"/>')
        lab = f"{t / 1000:g}k" if xlog and t >= 1000 else f"{t:g}"
        o.append(f'<text x="{X(t):.1f}" y="{T + ph + 14}" text-anchor="middle">{lab}</text>')
    st = (ylim[1] - ylim[0]) / 5
    mag = 10 ** math.floor(math.log10(st))
    st = min((1, 2, 2.5, 5, 10), key=lambda m: abs(m * mag - st)) * mag
    for t in np.arange(math.ceil(ylim[0] / st) * st, ylim[1] + st * 0.01, st):
        o.append(f'<line x1="{L}" y1="{Y(t):.1f}" x2="{L + pw}" y2="{Y(t):.1f}" stroke="#e5e5e5"/>')
        o.append(f'<text x="{L - 6}" y="{Y(t) + 4:.1f}" text-anchor="end">{t:g}</text>')
    o.append(f'<rect x="{L}" y="{T}" width="{pw}" height="{ph}" fill="none" stroke="#888"/>')
    o.append(f'<text x="{L + pw / 2}" y="{h - 10}" text-anchor="middle">{xlabel}</text>')
    o.append(f'<text x="14" y="{T + ph / 2}" text-anchor="middle" transform="rotate(-90 14 {T + ph / 2})">{ylabel}</text>')
    o.append(f'<clipPath id="c"><rect x="{L}" y="{T}" width="{pw}" height="{ph}"/></clipPath><g clip-path="url(#c)">')
    for k, (xs, ys, lab) in enumerate(series):
        cols = {}                               # (a long series: its lowest and highest point a pixel column, in order)
        for x, y in zip(xs, ys):
            if (xlog and x <= 0) or not xlim[0] <= x <= xlim[1]:
                continue
            px, py = round(X(x)), Y(min(max(y, ylim[0] - 1e3), ylim[1] + 1e3))
            c = cols.setdefault(px, [py, py])
            c[0], c[1] = min(c[0], py), max(c[1], py)
        pts = " ".join(f"{px},{a:.1f} {px},{b:.1f}" if a != b else f"{px},{a:.1f}" for px, (a, b) in sorted(cols.items()))
        o.append(f'<polyline points="{pts}" fill="none" stroke="{COL[k % len(COL)]}" stroke-width="1.3"/>')
    o.append("</g>")
    if legend:
        for k, (_, _, lab) in enumerate(series):
            y = T + 14 + 15 * k
            o.append(f'<line x1="{L + pw - 150}" y1="{y - 4}" x2="{L + pw - 132}" y2="{y - 4}" stroke="{COL[k % len(COL)]}" stroke-width="2"/>')
            o.append(f'<text x="{L + pw - 128}" y="{y}">{lab}</text>')
    o.append("</svg>")
    (FIG / name).write_text("\n".join(o))


def png_gray(name, img):
    """img: rows x cols in 0..1 -> an 8-bit PNG with a dark-to-gold map (no library)."""
    rows, cols = img.shape
    v = np.clip(img, 0, 1)
    r = np.clip(v * 1.6, 0, 1); g = np.clip(v * 1.3 - 0.15, 0, 1); b = np.clip(v * 2.5 - 1.5, 0, 1)
    rgb = (np.stack([r, g, b], -1) * 255).astype(np.uint8)
    raw = b"".join(b"\x00" + rgb[i].tobytes() for i in range(rows))

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", cols, rows, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    (FIG / name).write_bytes(png)


def spectrogram_png(name, y, fmax=2000, top_db=80):
    f, t, S = signal.spectrogram(y, FS, window="blackmanharris", nperseg=8192, noverlap=8192 - 441)
    S = S[f <= fmax][::-1]
    S = 10 * np.log10(S / S.max() + 1e-20)
    img = (S + top_db) / top_db
    # stretch the low frequencies (where the difference tones live): log-frequency rows
    fr = f[f <= fmax][::-1]
    rows = 300
    lf = np.logspace(np.log10(20), np.log10(fmax), rows)[::-1]
    idx = np.clip(np.searchsorted(-fr, -lf), 0, len(fr) - 1)
    png_gray(name, img[idx])


def write_wav(name, y):
    OUT.mkdir(parents=True, exist_ok=True)
    y = y * (10 ** (-18 / 20) / rms(y))         # -18 dBFS RMS: every example equally loud
    fade = int(0.02 * FS)
    y[:fade] *= np.linspace(0, 1, fade); y[-fade:] *= np.linspace(1, 0, fade)
    pk = np.abs(y).max()
    if pk > 0.99:
        y *= 0.99 / pk
    with wave.open(str(OUT / name), "wb") as wv:
        wv.setnchannels(1); wv.setsampwidth(2); wv.setframerate(FS)
        wv.writeframes((y * 32767).astype("<i2").tobytes())

# ---------------------------------------------------------------------------------------------------------------- filters

def svf_lp(x, fc, q=0.707):
    """A. Simper's trapezoidal SVF, linear (as a reference VCF)."""
    g = math.tan(math.pi * fc / FS); k = 1 / q
    a1 = 1 / (1 + g * (g + k)); a2 = g * a1; a3 = g * a2
    ic1 = ic2 = 0.0
    y = np.empty_like(x)
    for n, v0 in enumerate(x):
        v3 = v0 - ic2
        v1 = a1 * ic1 + a2 * v3
        v2 = ic2 + a2 * ic1 + a3 * v3
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2
        y[n] = v2
    return y


def ladder_nl(x, fc, k=2.0):
    """A four-pole ladder with a tanh on the loop's input (Helios's lad_step in floating point: zero-delay linear
    solve, then the tanh on the first stage's input)."""
    g = math.tan(math.pi * fc / FS); G = g / (1 + g)
    s = [0.0] * 4
    y = np.empty_like(x)
    gin = 1 + k / 2
    for n, v0 in enumerate(x):
        xin = v0 * gin
        S = [si * (1 - G) for si in s]
        acc = G ** 3 * S[0] + G ** 2 * S[1] + G * S[2] + S[3]
        y4 = (G ** 4 * xin + acc) / (1 + k * G ** 4)
        u = math.tanh(xin - k * y4)
        for i in range(4):
            v = (u - s[i]) * G
            u = v + s[i]
            s[i] = u + v
        y[n] = u
    return y

# ---------------------------------------------------------------------------------------------------------------- experiments

INTERVALS = [
    ("unison +7 c", 2 ** (7 / 1200)), ("quarter tone", 2 ** (0.5 / 12)), ("m2 ET", 2 ** (1 / 12)),
    ("m3 ET", 2 ** (3 / 12)), ("m3 6:5", 6 / 5), ("M3 ET", 2 ** (4 / 12)), ("M3 5:4", 5 / 4),
    ("4th ET", 2 ** (5 / 12)), ("4th 4:3", 4 / 3), ("tritone ET", 2 ** (6 / 12)), ("7:5", 7 / 5),
    ("5th ET", 2 ** (7 / 12)), ("5th 3:2", 3 / 2), ("7:4", 7 / 4), ("octave 2:1", 2.0),
]
WAVES = ["sine", "tri", "saw", "square", "pulse"]
F1 = 110.0


def pair(kind, f1, ratio, drive, nl, ph2=0.13, n=N):
    a = osc(kind, f1, n) * 0.5
    b = osc(kind, f1 * ratio, n, ph=ph2) * 0.5
    return NL[nl](drive * (a + b))


def exp_transfer():
    x = np.linspace(-4, 4, 801)
    names = ["tanh", "cubic", "atan", "diode (asinh)", "asym tanh", "hard clip", "fold (sin)", "helios LUT"]
    svg_plot("transfer.svg", [(x, NL[k](x), k) for k in names], "Transfer functions (all of slope 1 at 0)",
             "input", "output", (-4, 4), (-2.2, 2.2), legend=True)
    # the harmonic signature of one sine at drive 2.5: harmonics 1..9 in dB
    sig = {}
    for k in names:
        P = power(NL[k](2.5 * osc("sine", F1, N)))
        h = [P[mask_at([F1 * m], 1.5)].sum() for m in range(1, 10)]
        sig[k] = [round(10 * math.log10(v / h[0] + 1e-20), 1) for v in h]
    RES["harmonics_sine_drive2.5"] = sig


def exp_intervals():
    """Every interval x wave x curve at a moderate drive: new partials, the sub, roughness (level-matched)."""
    out = {}
    for kind in WAVES:
        for name, r in INTERVALS:
            cp = partials(kind, F1) + partials(kind, F1 * r)
            for nl in ("clean", "tanh", "cubic", "atan", "asym tanh", "hard clip", "fold (sin)"):
                y = pair(kind, F1, r, 2.5, nl)
                out[f"{kind}|{name}|{nl}"] = analyse(y, cp, F1)
    RES["intervals"] = out


def exp_sub():
    """The implicit sub-oscillator: two sines, just ratios, symmetric vs asymmetric, across drive."""
    rows = {}
    for name, r in [("5th 3:2", 1.5), ("4th 4:3", 4 / 3), ("M3 5:4", 1.25), ("m3 6:5", 1.2), ("5th ET", 2 ** (7 / 12))]:
        for nl in ("tanh", "asym tanh"):
            series = []
            for d in (0.5, 1, 1.5, 2, 3, 4, 6):
                y = pair("sine", F1, r, d, nl)
                P = power(y)
                f0 = F1 * r - F1                # the difference tone
                lvl = P[mask_at([f0], 1.0)].sum() / P[mask_at([F1], 1.0)].sum()
                series.append((d, round(10 * math.log10(lvl + 1e-20), 1)))
            rows[f"{name}|{nl}"] = series
    RES["sub_vs_drive"] = rows
    svg_plot("sub_vs_drive.svg",
             [([d for d, _ in v], [l for _, l in v], k.replace("|", ", ")) for k, v in rows.items()
              if k.split("|")[0] in ("5th 3:2", "4th 4:3", "M3 5:4")],
             "Difference tone f2 - f1 against the lower fundamental (two sines)", "drive (x)", "dB re f1",
             (0.5, 6), (-90, 0))


def exp_phase():
    """A locked octave: the relative phase changes the spectrum only when a nonlinearity is there (free-running
    oscillators drift through it: slow timbre motion)."""
    res = {}
    phs = np.linspace(0, 1, 25)
    for nl in ("clean", "tanh", "asym tanh"):
        lv = []
        for p in phs:
            y = pair("sine", F1, 2.0, 2.5, nl, ph2=p)
            y = y / rms(y)
            P = power(y)
            lv.append(10 * math.log10(P[mask_at([2 * F1], 1.0)].sum() / P[FREQ > 12].sum()))
        res[nl] = [round(v, 2) for v in lv]
    RES["octave_phase"] = {"phase": [round(float(p), 3) for p in phs], **res}
    svg_plot("octave_phase.svg", [(phs, res[k], k) for k in res],
             "Octave (2:1) of sines: share of power at 2 f1 against OSC2's phase (level-matched)",
             "OSC2 phase (cycles)", "dB of total", (0, 1), (-12, 0))


def exp_aliasing():
    """A saw at 1661 Hz (G#6) driven x4 into tanh: aliasing (every non-harmonic partial) by method."""
    f = 1661.22
    x = osc("saw", f, N) * 0.9 * 4
    harm = mask_at([f * k for k in range(1, int(FS / 2 / f) + 2)], 3.0)

    def alias_db(y):
        P = power(y)
        band = FREQ > 12
        a = P[band & ~harm].sum() / P[band].sum()
        a5 = P[band & ~harm & (FREQ < 5000)].sum() / P[band].sum()
        return round(10 * math.log10(a), 1), round(10 * math.log10(a5 + 1e-20), 1)

    def adaa1(x):
        F = lambda v: np.log(np.cosh(v))
        x0 = np.concatenate([[x[0]], x[:-1]])
        d = x - x0
        safe = np.abs(d) > 1e-6
        y = np.where(safe, (F(x) - F(x0)) / np.where(safe, d, 1), np.tanh((x + x0) / 2))
        return y

    def os(x, m, fn):
        u = signal.resample_poly(x, m, 1, window=("kaiser", 8.0))
        return signal.resample_poly(fn(u), 1, m, window=("kaiser", 8.0))

    res = {
        "naive": alias_db(np.tanh(x)),
        "helios LUT (naive)": alias_db(helios_lut(x)),
        "ADAA1": alias_db(adaa1(x)),
        "2x OS": alias_db(os(x, 2, np.tanh)),
        "4x OS": alias_db(os(x, 4, np.tanh)),
        "8x OS": alias_db(os(x, 8, np.tanh)),
        "2x OS + ADAA1": alias_db(os(x, 2, adaa1)),
        "hard clip naive": alias_db(np.clip(x, -1, 1)),
    }
    RES["aliasing_saw_1661Hz_drive4"] = res
    # the spectrum, naive against 2x + ADAA1
    def spec_db(y):
        P = power(y); return 10 * np.log10(P / P.max() + 1e-20)
    sel = FREQ > 20
    svg_plot("aliasing.svg", [(FREQ[sel][::3], spec_db(np.tanh(x))[sel][::3], "naive tanh"),
                              (FREQ[sel][::3], spec_db(os(x, 2, adaa1))[sel][::3], "2x OS + ADAA1")],
             "Saw 1661 Hz, tanh at drive 4: aliasing between the harmonics", "Hz", "dB", (20, 22050), (-140, 0), xlog=True)


def exp_architectures():
    """A..E on a saw fifth (ET) at 110 Hz, cutoff 900 Hz, level-matched; plus three subtle stages against one strong."""
    n = N
    a = osc("saw", F1, n) * 0.5
    b = osc("saw", F1 * 2 ** (7 / 12), n, ph=0.13) * 0.5
    cp = partials("saw", F1) + partials("saw", F1 * 2 ** (7 / 12))
    fc = 900
    D = 3.0
    arch = {
        "clean": svf_lp(a + b, fc),
        "A shared pre": svf_lp(np.tanh(D * (a + b)), fc),
        "B per-oscillator": svf_lp(np.tanh(D * a) + np.tanh(D * b), fc),
        "C nonlinear VCF": ladder_nl(D * (a + b) * 0.5, fc, 2.0),
        "D post": np.tanh(D * svf_lp(a + b, fc)),
        "E hybrid": ladder_nl(np.tanh(D * (a + b)) * 0.5, fc, 2.0),
        "E asym hybrid": ladder_nl(asym(D * (a + b)) * 0.5, fc, 2.0),
        "1 strong (x6, pre)": svf_lp(np.tanh(6 * (a + b)), fc),
        "3 subtle (pre x1.8, ladder, post x1.8)": np.tanh(1.8 * ladder_nl(np.tanh(1.8 * (a + b)) * 0.5, fc, 2.0)),
    }
    wav = {"clean": "clean", "A shared pre": "A", "B per-oscillator": "B", "C nonlinear VCF": "C", "D post": "D",
           "E hybrid": "E", "E asym hybrid": "E-asym", "1 strong (x6, pre)": "one-strong",
           "3 subtle (pre x1.8, ladder, post x1.8)": "three-subtle"}
    res = {}
    for k, y in arch.items():
        y = y / rms(y)
        r = analyse(y, cp, F1)
        r["crest_db"] = round(db(np.abs(y).max() / rms(y)), 2)
        res[k] = {kk: (round(v, 2) if isinstance(v, float) else v) for kk, v in r.items()}
        write_wav(f"arch-{wav[k]}.wav", y.copy())
    RES["architectures"] = res
    # waveforms: one window of A, B, clean
    w = slice(FS // 2, FS // 2 + int(FS / F1 * 4))
    t = np.arange(w.stop - w.start) / FS * 1000
    svg_plot("arch_waveforms.svg", [(t, arch[k][w] / rms(arch[k]), k) for k in ("clean", "A shared pre", "B per-oscillator", "D post")],
             "Saw fifth through the filter: clean, A, B, D (level-matched)", "ms", "x RMS", (0, t[-1]), (-3.5, 3.5))
    sel = (FREQ > 20) & (FREQ < 3000)
    def sd(y):
        P = power(y / rms(y)); return 10 * np.log10(P / P[FREQ > 20].max() + 1e-20)
    svg_plot("arch_spectra.svg", [(FREQ[sel], sd(arch[k])[sel], k) for k in ("clean", "A shared pre", "B per-oscillator")],
             "Saw fifth (ET), cutoff 900 Hz: A puts difference tones under the chord, B does not", "Hz", "dB",
             (20, 3000), (-110, 0), xlog=True)


def exp_glide():
    """OSC2 glides from unison to an octave over 10 s, two saws: clean, B, A, asymmetric A. Spectrograms + audio."""
    n = 10 * FS
    t = np.arange(n) / FS
    a = osc("saw", F1, n) * 0.5
    cents = 1200 * t / t[-1]
    f2 = F1 * 2 ** (cents / 1200)
    ph = np.cumsum(f2) / FS
    kmax = int(FS * 0.45 // (2 * F1))
    b = sum((2 / np.pi) * ((-1) ** (k + 1)) * np.sin(2 * np.pi * k * ph) / k for k in range(1, kmax + 1)) * 0.5
    b *= 0.5 / np.abs(b).max()
    for name, y in [("clean", a + b), ("B-per-osc", np.tanh(3 * a) + np.tanh(3 * b)), ("A-shared", np.tanh(3 * (a + b))),
                    ("A-asym", asym(3 * (a + b)))]:
        y = svf_lp(y, 1500)
        write_wav(f"glide-{name}.wav", y.copy())
        spectrogram_png(f"glide_{name}.png", y)


def exp_dynamic():
    """A decaying sine through a static asymmetric curve and through one whose bias and gain follow the signal (dynamic
    bias, sag): the even harmonics' share and the level over the note, 10 ms frames."""
    n = FS
    t = np.arange(n) / FS
    env = np.minimum(t / 0.005, 1) * (0.35 + 0.65 * np.exp(-t / 0.25))
    x = 3.0 * env * np.sin(2 * np.pi * F1 * t)
    y_static = asym(x, 0.35)
    # dynamic: a follower of |x| (attack 2 ms, release 60 ms); bias rises with it, gain sags with a slower one
    e = np.zeros(n); es = np.zeros(n)
    ka, kr, ks = 1 - math.exp(-1 / (0.002 * FS)), 1 - math.exp(-1 / (0.06 * FS)), 1 - math.exp(-1 / (0.15 * FS))
    v = vs = 0.0
    for i in range(n):
        ax = abs(x[i])
        v += (ka if ax > v else kr) * (ax - v)
        vs += ks * (ax - vs)
        e[i], es[i] = v, vs
    bias = 0.1 + 0.25 * np.minimum(e / 2.0, 1)
    gain = 1 / (1 + 0.35 * es)
    y_dyn = (np.tanh(gain * x + bias) - np.tanh(bias))
    fr = int(0.01 * FS)
    def even_share(y):
        out = []
        for i in range(0, n - 4096, fr):
            seg = y[i:i + 4096] * np.hanning(4096)
            Pp = np.abs(np.fft.rfft(seg)) ** 2
            ff = np.fft.rfftfreq(4096, 1 / FS)
            h = lambda m: Pp[np.abs(ff - m * F1) < 12].sum()
            ev = sum(h(m) for m in (2, 4, 6, 8)); od = sum(h(m) for m in (3, 5, 7, 9))
            out.append(10 * math.log10(ev / (ev + od + 1e-20) + 1e-12))
        return out
    es_s, es_d = even_share(y_static), even_share(y_dyn)
    tt = [i / FS for i in range(0, n - 4096, fr)]
    RES["dynamic_even_share_db"] = {"t": [round(v, 3) for v in tt[::5]], "static": [round(v, 1) for v in es_s[::5]],
                                    "dynamic": [round(v, 1) for v in es_d[::5]]}
    svg_plot("dynamic_bias.svg", [(tt, es_s, "static asym (bias 0.35)"), (tt, es_d, "dynamic bias + sag")],
             "Even harmonics' share over a decaying note (sine, 110 Hz)", "s", "dB (even / (even+odd))", (0, tt[-1]), (-20, 0))


def summary_tables():
    """The report's compact tables from RES['intervals']."""
    iv = RES["intervals"]
    tab = {}
    for name, _ in INTERVALS:
        row = {}
        for nl in ("clean", "tanh", "asym tanh", "fold (sin)"):
            r = iv[f"saw|{name}|{nl}"]
            row[nl] = {"gen_db": round(r["gen_db"], 1), "sub_db": round(r["sub_db"], 1), "sub_f": round(r["sub_f"], 1),
                       "rough": round(r["rough"], 3)}
        tab[name] = row
    RES["table_saw"] = tab
    wv = {}
    for kind in WAVES:
        for nl in ("tanh", "asym tanh", "cubic", "hard clip", "fold (sin)"):
            g = [iv[f"{kind}|{name}|{nl}"]["gen_db"] for name, _ in INTERVALS]
            s = [iv[f"{kind}|{name}|{nl}"]["sub_db"] for name, _ in INTERVALS]
            rr = [iv[f"{kind}|{name}|{nl}"]["rough"] - iv[f"{kind}|{name}|clean"]["rough"] for name, _ in INTERVALS]
            wv[f"{kind}|{nl}"] = {"gen_db_mean": round(float(np.mean(g)), 1), "sub_db_mean": round(float(np.mean(s)), 1),
                                  "rough_delta_mean": round(float(np.mean(rr)), 3)}
    RES["table_waves"] = wv


def main():
    FIG.mkdir(parents=True, exist_ok=True)
    for f in (exp_transfer, exp_sub, exp_phase, exp_aliasing, exp_architectures, exp_dynamic, exp_glide, exp_intervals,
              summary_tables):
        print("..", f.__name__, flush=True)
        f()
    RES.pop("intervals")                        # (thousands of numbers: the tables keep what the report uses)
    (HERE / "results.json").write_text(json.dumps(RES, indent=1))
    print("figures:", FIG, " audio:", OUT)


if __name__ == "__main__":
    main()
