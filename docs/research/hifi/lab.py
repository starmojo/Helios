#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A hi-fi, more distinctive Helios voice: the experiments behind docs/research/hifi-voice.md.

The third study, after docs/research/nonlinear/lab.py and docs/research/paraphonic/lab.py, whose analysis, plots and
floating-point Helios path it reuses. Unlike them, part A measures Helios's own fixed-point code: bench.c includes
firmware/src/helios_dsp.h, so its "current" variants are the firmware's oscillators, curves and filters. Writes:
  docs/research/hifi/fig/*.svg          the report's figures
  docs/research/hifi/results.json       every number the report quotes
  build/research/hifi-*.wav             audio examples (-18 dBFS RMS, 16-bit, 44.1 kHz)
Run from the repository or anywhere:  python docs/research/hifi/lab.py [exp_name ...]   (a few minutes)

The bench is built with cc; on Windows without one it is built and run through WSL (wsl -e). Callgrind (exp_cpu) needs
valgrind, natively or in WSL; without it that experiment is skipped and says so."""
import importlib.util
import json
import math
import os
import re
import shutil
import subprocess
import sys
import wave
from pathlib import Path

import numpy as np
from scipy import signal

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
_spec = importlib.util.spec_from_file_location("para_lab", HERE.parent / "paraphonic" / "lab.py")
pa = importlib.util.module_from_spec(_spec)      # (the second study's path; it loads the first study's toolbox as nl)
_spec.loader.exec_module(pa)
nl = pa.nl
FIG = HERE / "fig"
nl.FIG = FIG                                     # (the plotters write here)
FS = nl.FS
OUT = ROOT / "build" / "research"
BENCH = "build/research/hifi_bench"
TMP = f"build/research/hifi_tmp{os.getpid()}.raw"      # (one pair a process: experiments can run side by side)
TMPIN = f"build/research/hifi_in{os.getpid()}.raw"
RES = {}
RNG = np.random.default_rng(11)
FULL = 98304                                     # the filter's input full scale (the drive curve's 98301)

# ---------------------------------------------------------------------------------------------------------------- the bench

WSL = shutil.which("cc") is None


def sh(cmd, **kw):
    """Run a command in the repository's root, through WSL when there is no native cc."""
    return subprocess.run((["wsl", "-e"] if WSL else []) + cmd, cwd=ROOT, check=True, capture_output=True, text=True,
                          **kw)


def build():
    OUT.mkdir(parents=True, exist_ok=True)
    b, c = ROOT / BENCH, HERE / "bench.c"
    if b.exists() and b.stat().st_mtime > max(c.stat().st_mtime, (ROOT / "firmware/src/helios_dsp.h").stat().st_mtime):
        return
    sh(["cc", "-O2", "-Wall", "-Wno-unused-function", "-Ifirmware/src", "-Ifirmware/gen", "-o", BENCH,
        "docs/research/hifi/bench.c", "-lm"])


def bench(mode, *args, inp=None):
    if inp is not None:
        np.asarray(inp, "<i4").tofile(ROOT / TMPIN)
        args = (TMPIN,) + tuple(args)
    sh(["./" + BENCH, mode, TMP] + [str(a) for a in args])
    return np.fromfile(ROOT / TMP, "<i4").astype(float)


# the firmware's pitch, for the exact frequency of a note (tools/gen_tables.py's INC_C9 and FINE_Q16)
_TAB = (ROOT / "firmware" / "gen" / "helios_tables.h").read_text()


def _arr(name):
    m = re.search(name + r"\[[^\]]*\]\s*=\s*\{([^}]*)\}", _TAB)
    return [int(v) for v in re.findall(r"-?\d+", m.group(1))]


INC_C9, FINE_Q16, SVF_G = _arr("INC_C9"), _arr("FINE_Q16"), _arr("SVF_G")


def pitch_inc(p):
    p = min(max(int(p), 0), 131 * 256 + 255)
    n = p >> 8
    o = n // 12
    return (INC_C9[n - o * 12] * FINE_Q16[p & 255]) >> (26 - o)


def note_hz(note):
    return pitch_inc(round(note * 256)) * FS / 2 ** 32


def q8(hz):
    return int(round((12 * math.log2(hz / 440) + 69) * 256))

# ---------------------------------------------------------------------------------------------------------------- analysis


def tail2s(y):
    return y[-nl.N:]


def harm_mask(f0, width):
    hs = np.arange(1, int(FS / 2 / f0) + 1) * f0
    return nl.mask_at(hs, width)


def alias(y, f0, width=3.0):
    """Shares of the power of the last 2 s off the harmonics of f0 (in a periodic signal: aliasing), in dB: all of
    it, and below 5 kHz; the strongest such component against the strongest harmonic (dBc)."""
    P = nl.power(tail2s(y))
    band = nl.FREQ > 20
    h = harm_mask(f0, width)
    tot = P[band].sum()
    off = band & ~h
    lo = off & (nl.FREQ < 5000)
    worst = P[off].max() / P[band & h].max()
    return {"all_db": round(10 * math.log10(P[off].sum() / tot + 1e-30), 1),
            "below5k_db": round(10 * math.log10(P[lo].sum() / tot + 1e-30), 1),
            "worst_dbc": round(10 * math.log10(worst + 1e-30), 1)}


def harm_levels(y, f0, width=3.0):
    """The power of each harmonic of f0 (summed over its mask), the last 2 s."""
    P = nl.power(tail2s(y))
    df = nl.FREQ[1]
    out = []
    for k in range(1, int(FS / 2 / f0) + 1):
        i = int(round(k * f0 / df))
        w = int(width / df) + 1
        out.append(P[max(0, i - w):i + w + 1].sum())
    return np.array(out)


def hf_loss(y, ref, f0, lo=10000, hi=16000):
    """How much quieter the harmonics between lo and hi are in y than in ref, relative to each's fundamental (dB)."""
    a, b = harm_levels(y, f0), harm_levels(ref, f0)
    k = np.arange(1, len(a) + 1) * f0
    m = (k >= lo) & (k <= hi)
    if not m.any():
        return None
    return round(10 * math.log10((a[m].sum() / a[0]) / (b[m].sum() / b[0])), 2)


def naive_ref(wave_id, f0, n):
    """The band-limited ideal of the firmware's naive waveform (its Fourier series to Nyquist), for HF loss."""
    m = 4096
    ph = np.arange(m) / m
    saw = ph - 0.5
    cyc = {1: saw, 2: saw - ((ph + 0.5) % 1.0 - 0.5), 3: 2 * saw - ((ph + 0.5) % 1.0 - 0.5),
           5: 0.5 - np.abs(((ph - 0.25) % 1.0) - 0.5), 4: np.sin(2 * np.pi * ph)}[wave_id]
    C = np.fft.rfft(cyc) / m
    t = np.arange(n) / FS
    y = np.zeros(n)
    for k in range(1, min(len(C), int(FS / 2 / f0) + 1)):
        y += 2 * np.abs(C[k]) * np.cos(2 * np.pi * k * f0 * t + np.angle(C[k]))
    return y


def wav_out(name, y):
    nl.write_wav(name, np.asarray(y, float) / FULL)


def r1(v):
    return round(float(v), 1)

# ---------------------------------------------------------------------------------------------------------------- A1 oscillators

WAVES = {"saw": 1, "pulse": 2, "both": 3, "sine": 4, "tri": 5}
KERNS = {0: "now (2-point)", 2: "4-point B-spline", 3: "8-tap sinc"}
ONOTES = [36, 48, 60, 72, 84, 96, 103]


def exp_osc():
    n = nl.N + 4096
    tab = {}
    for wname, w in WAVES.items():
        tab[wname] = {}
        for kern in (KERNS if w <= 3 else {0: KERNS[0]}):
            row = {}
            for note in ONOTES:
                f0 = note_hz(note)
                y = bench("osc", w, note, kern, n)
                a = alias(y, f0)
                a["hf_loss_db"] = hf_loss(y, naive_ref(w, f0, n), f0) if w != 4 else None
                row[str(note)] = a
                if wname == "saw" and note == 96:
                    wav_out(f"hifi-saw-C7-k{kern}.wav", tail2s(y))
            tab[wname][KERNS[kern]] = row
    RES["osc"] = tab
    xs = np.array(ONOTES, float)
    ser = [(xs, [tab["saw"][KERNS[k]][str(nn)]["all_db"] for nn in ONOTES], f"saw, {KERNS[k]}") for k in KERNS]
    ser += [(xs, [tab["pulse"][KERNS[0]][str(nn)]["all_db"] for nn in ONOTES], "pulse, now"),
            (xs, [tab["tri"][KERNS[0]][str(nn)]["all_db"] for nn in ONOTES], "tri, now"),
            (xs, [tab["sine"][KERNS[0]][str(nn)]["all_db"] for nn in ONOTES], "sine, now")]
    nl.svg_plot("osc_alias.svg", ser, "Aliasing of the oscillators (power off the harmonics, share of the total)",
                "MIDI note (60 = C4, 96 = C7)", "aliasing (dB)", (36, 103), (-140, -10))
    # hard sync (OSC2's saw 17.3 semitones over OSC1's); X-MOD (OSC1, OSC2 an octave up, XMOD 80)
    sync, xm = {}, {}
    for note in (48, 60, 72, 84):
        f1 = note_hz(note)
        sync[str(note)] = {}
        for kern in KERNS:
            y = bench("osc", 1, note + 17.3, kern, n, note, 1)
            sync[str(note)][KERNS[kern]] = alias(y, f1)
            if note == 72:
                wav_out(f"hifi-sync-C5-k{kern}.wav", tail2s(y))
        # X-MOD: the pitch OSC1 really plays (the one whose harmonics hold the most power), against its note
        y = bench("osc", 1, note, 0, n, note + 12, 0, (80 * 80) >> 7)
        P = nl.power(tail2s(y))
        cand = f1 * 2 ** (np.linspace(-40, 40, 801) / 1200)
        best = float(cand[np.argmax([P[harm_mask(c, 1.5)].sum() for c in cand])])
        xm[str(note)] = r1(1200 * math.log2(best / f1))
    RES["osc_sync"] = sync
    RES["xmod_pitch_cents"] = xm

# ---------------------------------------------------------------------------------------------------------------- A2 filters


def exp_coef():
    """The cutoff each filter really gets for every Q8 step of the cutoff (the firmware's coefficients)."""
    sh(["./" + BENCH, "coef", "build/research/hifi_coef.txt"])
    d = np.loadtxt(ROOT / "build/research/hifi_coef.txt")
    cut, G, G2, G3, G4, inv, a1, a2, a3 = d.T
    nom = np.minimum(440 * 2 ** ((cut / 256 - 69) / 12), 0.45 * FS)
    g_l = G / (4096 - G)
    f_l = np.arctan(g_l) * FS / np.pi
    g_s = a2 / a1
    f_s = np.arctan(g_s) * FS / np.pi
    err_l = 1200 * np.log2(np.maximum(f_l, 1e-3) / nom)
    err_s = 1200 * np.log2(np.maximum(f_s, 1e-3) / nom)
    out = {}
    for hz in (13, 20, 30, 50, 80, 120, 200, 300, 500, 1000, 2000, 5000, 10000):
        m = (nom >= hz / 2 ** (1 / 24)) & (nom <= hz * 2 ** (1 / 24))   # the semitone around hz
        fl = np.unique(f_l[m])
        step = 1200 * np.log2(fl[1:] / fl[:-1]).max() if len(fl) > 1 else 100.0
        i = int(np.argmin(np.abs(nom - hz)))
        Ge = math.tan(math.pi * nom[i] / FS) / (1 + math.tan(math.pi * nom[i] / FS))
        out[str(hz)] = {"G_lsb": int(G[i]), "ladder_err_cents": r1(np.abs(err_l[m]).max()),
                        "ladder_step_cents": r1(step), "svf_err_cents": r1(np.abs(err_s[m]).max()),
                        "G2_err_pct": r1(100 * (G2[i] / 4096 - Ge ** 2) / Ge ** 2),
                        "G3_err_pct": r1(100 * (G3[i] / 4096 - Ge ** 3) / Ge ** 3),
                        "G4_err_pct": r1(100 * (G4[i] / 4096 - Ge ** 4) / Ge ** 4),
                        "svf_a3_lsb": int(a3[i])}
    RES["coef"] = out
    nl.svg_plot("cutoff_error.svg", [(nom, err_l, "ladder (24 DB)"), (nom, err_s, "SVF (12 DB, HP)")],
                "The cutoff the filters get, against the one asked for (firmware coefficients, Q12)",
                "cutoff asked for (Hz)", "error (cents)", (13, 20000), (-500, 100), xlog=True)


def tf_ref(ftype, hz, k, f):
    """The linear filter's response, analytic: the trapezoidal (bilinear, prewarped) ladder and SVF."""
    g = math.tan(math.pi * hz / FS)
    z1 = np.exp(-2j * np.pi * f / FS)
    s = (1 - z1) / (1 + z1) / g
    if ftype == 0:
        kk = k / 1024
        H1 = 1 / (1 + s)
        return (1 + kk / 4) * H1 ** 4 / (1 + kk * H1 ** 4)
    return 1 / (s * s + (k / 4096) * s + 1)


def k_of(ftype, reso):
    r = reso * 4096 // 127
    rs = r + ((r * (4096 - r)) >> 12) * 41 // 100
    return rs * 4557 // 4096 if ftype == 0 else 8192 - rs * 8400 // 4096


TF_HZ = [20, 30, 50, 80, 120, 200, 300, 500, 800, 1200, 2000, 3000, 5000, 8000]
FILTS = {0: "now (Q12)", 1: "Q24 coefficients", 2: "Q24 + 8-bit states", 3: "Q12 coefficients + 8-bit states"}


def exp_tf():
    """Each filter's measured response to quiet noise (nearly linear) against the analytic one."""
    x = RNG.normal(0, 3000, 8 * FS).round()
    tab = {}
    for ftype, fname in ((0, "ladder"), (1, "svf")):
        tab[fname] = {}
        for reso in (0, 30, 100):
            k = k_of(ftype, reso)
            for filt in (0, 2):
                key = f"reso {reso}, {FILTS[filt]}"
                row = {}
                pk_err = []
                for hz in TF_HZ:
                    y = bench("filt", ftype, q8(hz), k, filt, inp=x)
                    f, pxy = signal.csd(x, y, FS, nperseg=32768)
                    _, pxx = signal.welch(x, FS, nperseg=32768)
                    H = pxy / pxx
                    Hr = tf_ref(ftype, hz, k, f)
                    m = (f > max(hz / 4, 8)) & (f < min(2 * hz, 0.45 * FS))
                    e = 20 * np.log10(np.abs(H[m]) / np.abs(Hr[m]))
                    row[str(hz)] = {"mean_abs_db": round(float(np.abs(e).mean()), 2),
                                    "max_abs_db": round(float(np.abs(e).max()), 2)}
                    if reso == 100:
                        mm = (f > hz / 2) & (f < 2 * hz)
                        fp, fr = f[mm][np.argmax(np.abs(H[mm]))], f[mm][np.argmax(np.abs(Hr[mm]))]
                        row[str(hz)]["peak_cents"] = r1(1200 * math.log2(fp / fr))
                        row[str(hz)]["peak_db"] = round(float(20 * np.log10(np.abs(H[mm]).max() / np.abs(Hr[mm]).max())), 2)
                tab[fname][key] = row
    RES["tf"] = tab
    xs = np.array(TF_HZ, float)
    ser = []
    for filt in (0, 2):
        for reso in (0, 100):
            ser.append((xs, [tab["ladder"][f"reso {reso}, {FILTS[filt]}"][str(h)]["max_abs_db"] for h in TF_HZ],
                        f"ladder RESO {reso}, {FILTS[filt]}"))
    nl.svg_plot("tf_error.svg", ser, "The ladder's response against the ideal (largest error, fc/4 .. 2 fc)",
                "cutoff (Hz)", "error (dB)", (20, 8000), (0, 40), xlog=True)


def exp_floor():
    """The fixed-point filters' own error on a real note: the firmware against the same filter with 8 more bits in
    its states (the same coefficients, so only the arithmetic's precision differs), and the low-cutoff tail."""
    n = 3 * FS
    saw = bench("osc", 1, 33, 0, n) * 3       # A1, 55 Hz, a saw at the filter's full input
    tab = {}
    for ftype, fname in ((0, "ladder"), (1, "svf")):
        tab[fname] = {}
        for reso in (0, 30, 90):
            k = k_of(ftype, reso)
            for lvl in (1.0, 0.1):
                row = {}
                for hz in (40, 80, 150, 300, 600, 1200, 4000):
                    x = (saw * lvl).round()
                    y0 = bench("filt", ftype, q8(hz), k, 0, inp=x)
                    y3 = bench("filt", ftype, q8(hz), k, 3, inp=x)
                    e = (y0 - y3)[FS:]
                    e = e - e.mean()                    # (a DC offset: the blocker after the knee takes it)
                    s = y3[FS:] - y3[FS:].mean()
                    row[str(hz)] = {"snr_db": r1(10 * math.log10(np.mean(s ** 2) / max(np.mean(e ** 2), 1e-9))),
                                    "err_dbfs": r1(10 * math.log10(max(np.mean(e ** 2), 1e-9) / 65536 ** 2))}
                    if fname == "ladder" and reso == 30 and lvl == 0.1 and hz == 80:
                        wav_out("hifi-ladder-80Hz-quiet-now.wav", y0[FS:] * 10)
                        wav_out("hifi-ladder-80Hz-quiet-8bit.wav", y3[FS:] * 10)
                        wav_out("hifi-ladder-80Hz-quiet-error.wav", e * 10)
                tab[fname][f"reso {reso}, level {lvl:g}"] = row
    RES["floor"] = tab
    # the tail: half a second of the saw, then silence; what is left after a second
    tail = {}
    burst = np.concatenate([saw[:FS // 2], np.zeros(2 * FS)]).round()
    for ftype, fname in ((0, "ladder"), (1, "svf")):
        for reso in (0, 30, 90):
            for hz in (50, 100, 200):
                for filt in (0, 3):
                    y = bench("filt", ftype, q8(hz), k_of(ftype, reso), filt, inp=burst)
                    z = y[int(1.5 * FS):]
                    tail[f"{fname} reso {reso} {hz} Hz {FILTS[filt]}"] = {
                        "dc_lsb": r1(z.mean()), "ac_rms_lsb": r1(z.std()), "peak_lsb": int(np.abs(z).max())}
    RES["tail"] = tail
    xs = np.array([40, 80, 150, 300, 600, 1200, 4000], float)
    nl.svg_plot("filter_snr.svg",
                [(xs, [tab[f][f"reso {r}, level {l:g}"][str(int(h))]["snr_db"] for h in xs], f"{f}, RESO {r}, {l:g}x")
                 for f in ("ladder", "svf") for r in (30,) for l in (1.0, 0.1)],
                "The filters' arithmetic error on a 55 Hz saw (signal over error)", "cutoff (Hz)", "SNR (dB)",
                (40, 4000), (0, 120), xlog=True)

# ---------------------------------------------------------------------------------------------------------------- A3 control rate


def exp_ctl():
    n = FS
    saw = (bench("osc", 1, 45, 0, n) * 3).round()   # 110 Hz
    tab = {}
    for reso in (30, 100):
        ys = {u: bench("sweep", 0, k_of(0, reso), u, 120 * 256, 48 * 256, 0.030 * FS, inp=saw) for u in (0, 1, 2)}
        seg = slice(0, int(0.15 * FS))
        s = ys[1][seg]
        row = {}
        for u, name in ((0, "per block (now)"), (2, "per block, ramped")):
            e = (ys[u] - ys[1])[seg]
            E = np.abs(np.fft.rfft(e * signal.windows.hann(len(e)))) ** 2
            S = np.abs(np.fft.rfft(s * signal.windows.hann(len(s)))) ** 2
            fq = np.fft.rfftfreq(len(e), 1 / FS)
            near = np.zeros(len(fq), bool)
            for m in range(1, 8):
                near |= np.abs(fq - m * FS / 16) < 150
            row[name] = {"err_db": r1(10 * math.log10(e.var() / s.var())),
                         "err_near_2756_db": r1(10 * math.log10(E[near].sum() / S.sum() + 1e-30))}
        tab[f"filter envelope 30 ms, RESO {reso}"] = row
    zips = {}
    for what, wname, top in ((0, "DRIVE 0 -> 40 (x1 -> x2.5)", 40), (1, "BLEND 0 -> 127", 127)):
        zips[wname] = {}
        for u, name in ((0, "stepped at the block (now)"), (1, "a line across the block"), (2, "23 ms slew"),
                        (3, "held still (the floor)")):
            y = bench("zip", what, u, top)[int(0.2 * FS):int(1.2 * FS) if what == 0 else int(4.2 * FS)]
            P = np.abs(np.fft.rfft(y * signal.windows.blackmanharris(len(y)))) ** 2
            fq = np.fft.rfftfreq(len(y), 1 / FS)
            h = np.zeros(len(fq), bool)
            for k in range(1, int(FS / 2 / 110)):
                h |= np.abs(fq - 110 * k) < 6        # (the window's main lobe: +-4 bins of 1 Hz)
            band = fq > 20
            hi = band & ~h & (fq > 2000)
            zips[wname][name] = {"off_harm_db": r1(10 * math.log10(P[band & ~h].sum() / P[band].sum())),
                                 "off_harm_above2k_db": r1(10 * math.log10(P[hi].sum() / P[band].sum()))}
            if what == 0 and u in (0, 2):
                wav_out(f"hifi-zip-drive-{'now' if u == 0 else 'slew'}.wav", y)
    tab["knob turned at 30 steps a second, 110 Hz sine"] = zips
    RES["ctl"] = tab

# ---------------------------------------------------------------------------------------------------------------- A4 the tone path


CHAIN_V = [("now", 0, 0, 0, 1), ("no knee", 0, 2, 0, 1), ("knee ADAA", 0, 1, 0, 1), ("8-tap BLEP", 3, 0, 0, 1),
           ("4-point BLEP", 2, 0, 0, 1), ("8-tap BLEP + knee ADAA", 3, 1, 0, 1), ("2x", 0, 0, 0, 2),
           ("2x + 8-tap BLEP + knee ADAA", 3, 1, 0, 2)]
CNOTES = [48, 60, 72, 84, 91, 96]


def chain(note, drive, reso, cut, kern, knee, filt, os_, w1=1, w2=2, n2=None, xq=0, sync=0, n=nl.N + 4096,
          ftype=0):
    n2 = note - 12 if n2 is None else n2
    return bench("chain", n, note, n2, w1, w2, drive, reso, cut, ftype, kern, knee, filt, os_, xq, sync)


def exp_chain():
    """HeliOS's oscillators (a saw at 8', a pulse at 16') through the voice's tone path, at its DRIVE and at x10,
    the filter open or at 4.2 kHz: where the aliasing comes from, and what each fix takes away."""
    tab = {}
    for drive in (28, 100):
        for cut, cname in ((136 * 256, "open"), (108 * 256, "4.2 kHz")):
            key = f"DRIVE {drive}, cutoff {cname}"
            tab[key] = {}
            for name, kern, knee, filt, os_ in CHAIN_V:
                row = {}
                for note in CNOTES:
                    f0 = note_hz(note - 12)
                    y = chain(note, drive, 30, cut, kern, knee, filt, os_)
                    row[str(note)] = alias(y, f0)
                    if drive == 28 and cname == "open" and note == 91 and name in ("now", "2x + 8-tap BLEP + knee ADAA"):
                        wav_out(f"hifi-chain-G6-{'now' if name == 'now' else 'fixed'}.wav", tail2s(y))
                tab[key][name] = row
            # what 2x's half-band takes off the top (harmonics 12..16 kHz, against 1x)
            y1 = chain(72, drive, 30, cut, 0, 0, 0, 1)
            y2 = chain(72, drive, 30, cut, 0, 0, 0, 2)
            tab[key]["2x: the top 12-16 kHz against 1x (dB)"] = hf_loss(y2, y1, note_hz(60), 12000, 16000)
    RES["chain"] = tab
    xs = np.array(CNOTES, float)
    k = "DRIVE 28, cutoff open"
    nl.svg_plot("chain_alias.svg",
                [(xs, [tab[k][nm][str(nn)]["all_db"] for nn in CNOTES], nm) for nm, *_ in CHAIN_V],
                "HeliOS's tone path (saw 8' + pulse 16', DRIVE 28, filter open): aliasing", "MIDI note of OSC1",
                "aliasing (dB)", (48, 96), (-90, -10))
    # a sync lead on the same path (X-MOD: not periodic, exp_osc's xmod_pitch_cents says why)
    lead = {}
    for name, kern, knee, filt, os_ in CHAIN_V:
        if name in ("now", "8-tap BLEP", "8-tap BLEP + knee ADAA", "2x", "2x + 8-tap BLEP + knee ADAA"):
            lead[name] = {
                "SYNC, OSC2 +17.3 st, C5": alias(chain(72, 28, 30, 136 * 256, kern, knee, filt, os_, 1, 1,
                                                       72 + 17.3, 0, 1), note_hz(72))}
    RES["chain_leads"] = lead


def exp_sine():
    tab = {}
    for kind, name in ((0, "now (parabola)"), (1, "1024-entry table")):
        y = bench("sine", kind)
        P = np.abs(np.fft.rfft(y * signal.windows.blackmanharris(len(y)))) ** 2
        fq = np.fft.rfftfreq(len(y), 1 / FS)

        def at(f):
            i = int(round(f / fq[1]))
            return P[i - 4:i + 5].sum()
        f1 = at(1000)
        hs = {str(k): r1(10 * math.log10(at(1000 * k) / f1 + 1e-30)) for k in range(2, 8)}
        thd = sum(at(1000 * k) for k in range(2, 20)) / f1
        tab[name] = {"harmonics_dbc": hs, "thd_db": r1(10 * math.log10(thd + 1e-30))}
    RES["sine"] = tab

# ---------------------------------------------------------------------------------------------------------------- A6 cost


def exp_cpu():
    have = shutil.which("valgrind") if not WSL else subprocess.run(
        ["wsl", "-e", "sh", "-c", "command -v valgrind"], capture_output=True, text=True).stdout.strip()
    if not have:
        RES["cpu"] = "valgrind not found: not measured"
        print("   valgrind not found: exp_cpu skipped")
        return
    n = 44100
    out = {}
    variants = CHAIN_V + [("Q24 + 8-bit states (filter)", 0, 0, 2, 1), ("all: 2x, 8-tap BLEP, knee ADAA, Q24 filter", 3, 1, 2, 2)]
    for name, kern, knee, filt, os_ in variants:
        cg = "build/research/hifi_cg.out"
        sh(["valgrind", "--tool=callgrind", "--callgrind-out-file=" + cg, "--toggle-collect=run_chain",
            "./" + BENCH, "chain", "/dev/null", str(n), "72", "60", "1", "2", "28", "30", str(136 * 256), "0",
            str(kern), str(knee), str(filt), str(os_)])
        txt = (ROOT / cg).read_text()
        m = re.search(r"^summary:\s*(\d+)", txt, re.M) or re.search(r"^totals:\s*(\d+)", txt, re.M)
        out[name] = round(int(m.group(1)) / n)
    RES["cpu"] = out


def exp_output():
    """The output stage's own check (tests/audio_out_test.c, unchanged): its lines as they print."""
    sh(["cc", "-O1", "-Wall", "-Wno-unused-function", "-Ifirmware/src", "-o", "build/research/hifi_audio_out",
        "tests/audio_out_test.c", "-lm"])
    r = sh(["./build/research/hifi_audio_out"])
    RES["output"] = [ln.strip() for ln in r.stdout.splitlines() if ln.strip()]

# ---------------------------------------------------------------------------------------------------------------- A whole voice


def exp_voice():
    """The whole firmware on the host (tests/run_host.sh, dry): a C7 saw, OSC2 off, the filter open. Its aliasing
    against the bench's tone path at the same settings: the bench measures what the instrument plays."""
    env_cmd = ["env", "HOST_CFLAGS=-DHELIOS_DRY", "sh", "tests/run_host.sh", "docs/research/hifi/scripts/c7.txt"]
    sh(env_cmd)
    with wave.open(str(ROOT / "build/host/dinghy.wav")) as w:
        nfr = w.getnframes()
        x = np.frombuffer(w.readframes(nfr), "<i2").astype(float)[0::2]
    seg = x[int(1.5 * FS):int(1.5 * FS) + nl.N]
    f0 = note_hz(96)
    # VINTAGE moves the note by a cent or so: find the pitch that puts the most power on the harmonics
    P = nl.power(seg)
    cand = f0 * 2 ** (np.linspace(-6, 6, 241) / 1200)
    f0 = float(cand[np.argmax([P[harm_mask(c, 2)].sum() for c in cand])])
    voice = alias(seg, f0, width=30)           # (VINTAGE's drift spreads each harmonic over +-10 Hz or so)
    voice["f0_hz"] = round(f0, 2)
    b = chain(96, 28, 30, 136 * 256, 0, 0, 0, 1, 1, 0, 96)
    RES["voice_check"] = {"host firmware, C7 saw": voice, "bench tone path, same": alias(b, note_hz(96), width=30)}

# ---------------------------------------------------------------------------------------------------------------- B1 ring


IVS = [("one key", 1.0), ("unison +8 c", 2 ** (8 / 1200)), ("m2", 2 ** (1 / 12)), ("M2", 2 ** (2 / 12)),
       ("m3", 2 ** (3 / 12)), ("M3", 2 ** (4 / 12)), ("4th", 2 ** (5 / 12)), ("tritone", 2 ** (6 / 12)),
       ("5th", 2 ** (7 / 12)), ("m6", 2 ** (8 / 12)), ("M6", 2 ** (9 / 12)), ("m7", 2 ** (10 / 12)),
       ("octave", 2.0)]
F1 = 110.0


def ring_in(a, b, lvl):
    """The mixer with the ring modulator on the noise's fader: a + b + lvl x (a x b) at an oscillator's level."""
    return a + b + lvl * (a * b) * 2


def exp_ring():
    n = nl.N
    tab = {}
    for name, r in IVS:
        a = nl.osc("saw", F1, n) * 0.5
        b = nl.osc("saw", F1 * r, n, ph=0.13) * 0.5
        cp = nl.partials("saw", F1) + nl.partials("saw", F1 * r)
        row = {}
        for label, x, bias in (("plain", a + b, 0.0), ("BIAS 0.6", a + b, 0.6), ("RING 0.5", ring_in(a, b, 0.5), 0.0),
                               ("RING 1", ring_in(a, b, 1.0), 0.0)):
            y = pa.helios(x, 1.7, bias)
            row[label] = {k: round(v, 3 if k == "rough" else 1) for k, v in nl.analyse(pa.level(y), cp, F1).items()}
        tab[name] = row
    RES["ring"] = tab
    names = [k for k, _ in IVS]
    xs = np.arange(len(names))
    nl.svg_plot("ring_sub.svg", [(xs, [tab[k][v]["sub_db"] for k in names], v) for v in ("plain", "BIAS 0.6", "RING 0.5", "RING 1")],
                "The sub (power below the lower note) by interval: 0 one key, 1 unison +8 c, 2 m2 ... 12 octave",
                "interval", "sub (dB of the total)", (0, 12), (-90, 0))
    # audio: a held A2, the upper key walking up, plain then with RING
    parts = {"plain": [], "ring": []}
    for _, r in IVS[1:]:
        a = nl.osc("saw", F1, int(0.7 * FS)) * 0.5
        b = nl.osc("saw", F1 * r, int(0.7 * FS), ph=0.13) * 0.5
        parts["plain"].append(pa.helios(a + b, 1.7))
        parts["ring"].append(pa.helios(ring_in(a, b, 1.0), 1.7))
    for k, v in parts.items():
        nl.write_wav(f"hifi-ring-walk-{k}.wav", np.concatenate(v))

# ---------------------------------------------------------------------------------------------------------------- B2 just intonation


JI = [("m2", 1, 16 / 15), ("M2", 2, 9 / 8), ("m3", 3, 6 / 5), ("M3", 4, 5 / 4), ("4th", 5, 4 / 3), ("tritone", 6, 45 / 32),
      ("5th", 7, 3 / 2), ("m6", 8, 8 / 5), ("M6", 9, 5 / 3), ("m7", 10, 9 / 5), ("m7 (7:4)", 10, 7 / 4), ("M7", 11, 15 / 8)]


def sub_wobble(y, f_hi):
    """How much the sub (the output low-passed under the lower note) swells: its envelope's 95th over 5th percentile,
    in dB, over the last 3 s."""
    sos = signal.butter(4, f_hi, "low", fs=FS, output="sos")
    s = signal.sosfiltfilt(sos, y)
    env = np.abs(signal.hilbert(s))
    env = signal.sosfiltfilt(signal.butter(2, 8, "low", fs=FS, output="sos"), env)[-3 * FS:]
    return r1(20 * math.log10(np.percentile(env, 95) / max(np.percentile(env, 5), 1e-9)))


def exp_just():
    n = 4 * FS
    tab = {}
    for name, st, ratio in JI:
        row = {"offset_cents": r1(1200 * math.log2(ratio) - 100 * st)}
        for label, r in (("ET", 2 ** (st / 12)), ("just", ratio)):
            a = nl.osc("saw", F1, n) * 0.5
            b = nl.osc("saw", F1 * r, n, ph=0.13) * 0.5
            cp = nl.partials("saw", F1) + nl.partials("saw", F1 * r)
            y = pa.helios(a + b, 1.7, 0.6)
            an = nl.analyse(pa.level(y[-nl.N:]), cp, F1)
            y1, y2 = pa.xmod_pair(F1, F1 * r, 0.4, nl.N)
            xr = nl.roughness(nl.power(0.5 * (y1 + y2)))
            row[label] = {"rough": round(an["rough"], 3), "sub_peak_db": r1(an["sub_peak_db"]),
                          "sub_wobble_db": sub_wobble(y, F1 * 0.9), "xmod_rough": round(xr, 3)}
            if name in ("M3", "5th"):
                nl.write_wav(f"hifi-just-{name}-{label}.wav", y)
        tab[name] = row
    RES["just"] = tab
    names = [k for k, *_ in JI]
    xs = np.arange(len(names))
    nl.svg_plot("just_xmod.svg", [(xs, [tab[k][t]["xmod_rough"] for k in names], f"X-MOD 0.4, {t}") for t in ("ET", "just")]
                + [(xs, [tab[k][t]["rough"] for k in names], f"BIAS 0.6, {t}") for t in ("ET", "just")],
                "Roughness, ET against just: 0 m2, 1 M2, 2 m3, 3 M3, 4 4th, 5 tritone, 6 5th ... 11 M7",
                "interval", "roughness (Sethares)", (0, len(names) - 1), (0, 0.6))

# ---------------------------------------------------------------------------------------------------------------- main


def main():
    FIG.mkdir(parents=True, exist_ok=True)
    build()
    only = sys.argv[1:]
    for f in (exp_osc, exp_coef, exp_tf, exp_floor, exp_ctl, exp_chain, exp_sine, exp_cpu, exp_output, exp_voice,
              exp_ring, exp_just):
        if only and f.__name__ not in only:
            continue
        print("..", f.__name__, flush=True)
        f()
    for p in (TMP, TMPIN):
        (ROOT / p).unlink(missing_ok=True)
    path = HERE / "results.json"
    if only:                                    # (one experiment's numbers alone, merged below)
        (OUT / f"hifi-results-{'-'.join(only)}.json").write_text(json.dumps(RES, indent=1))
    old = json.loads(path.read_text()) if only and path.exists() else {}
    old.update(RES)
    path.write_text(json.dumps(old, indent=1))
    print("figures:", FIG, " audio:", OUT)


if __name__ == "__main__":
    main()
