# A hi-fi, more distinctive Helios voice

A research report for Helios, the third after [nonlinear oscillator interaction](nonlinear-interaction.md) and
[a paraphonic voice of its own](paraphonic-voice.md). The questions:

- what Helios's own code loses in sound quality, and what it would cost to win it back;
- which changes would make the paraphonic voice more distinctive.

The earlier studies measured floating-point models of the voice. This one measures **the firmware's own fixed-point
code**. [`hifi/bench.c`](hifi/bench.c) includes `firmware/src/helios_dsp.h` itself, so its "now" variants are the
firmware's oscillators, drive curve, ladder, SVF and knee, read at int32 resolution. A whole-firmware render on the
host agrees with the bench (§1).

**Status:** 2026-12-13, measured on Helios 0.9 (commit `cc4d887`). Every number comes from
[`hifi/lab.py`](hifi/lab.py): the numbers are in [`hifi/results.json`](hifi/results.json), the figures in
[`hifi/fig/`](hifi/fig/) and the audio in `build/research/hifi-*.wav`. Section 9 gives the commands.

**Implemented** 2026-12-14 (after 0.9, [voice](../../specs/voice.md)): §5.1 1–4, §5.2, and the rotary on the second
core. Built, tried on an FM-1 and taken out the same day at the author's word, never released: §5.3's JUST and §5.4's
2× and filter envelope restart (GLOBAL > SOUND: TUNING, F ENV). Not done: the two factory sounds of §5.3.
Where the firmware differs from the sketches here:

- X-MOD's source is OSC2's finished sample with its DC out (~0.9 Hz), the term rounded and limited evenly both ways,
  rather than an offset per XMOD value.
- `tests/voice_test.c` carries the bench's measures as host checks, on the firmware's code.

Since `helios_dsp.h` changed, the bench's "now" variants no longer build against the working tree: §9 runs the lab on
0.9's sources.

Every claim carries a tag:

- **[doc]**: documented, with a source;
- **[meas]**: measured here;
- **[hyp]**: an engineering hypothesis, not measured;
- **[new]**: an original proposal.

---

## 0. Findings in brief

1. **The filters lose the bass end** [meas]. Both filters hold their coefficients in Q12 (`SVF_G`, `lad_coef`).
   - **Cutoff:** below about 100 Hz the ladder lands 0.5–4.5 semitones *under* the cutoff asked for, always too
     dark, and it moves in steps of a semitone or more. At 120 Hz the error is still up to 85 cents. The SVF's error
     is about half the ladder's.
   - **Arithmetic noise:** the states' rounding adds distortion. On a full-level 55 Hz saw at HeliOS's RESO, the
     ladder's own error stands 46 dB under the signal at a 40 Hz cutoff, 54 dB under at 80 Hz and 65 dB under at
     300 Hz. With a quieter input (−20 dB) it is 22–49 dB under below 300 Hz.
   - **Resonance:** at RESO 100 the peak sits 24 cents low at 200 Hz and 12–16 cents low from 300 to 800 Hz.

   The fix: Q24 coefficients from a finer table, and states with 8 more bits (64-bit products). At RESO 0 and 30 it
   brings the response within 0.3 dB of the analytic filter from 20 Hz up, for about **+13 host instructions a
   sample**. It is the most
   important change in this report.
2. **The oscillators' aliasing is moderate and sits mostly above 5 kHz** [meas]. The 2-point polyBLEP saw aliases
   at −44 dB (C2) to −28 dB (C7) of its power, but only −65 to −82 dB below 5 kHz. An 8-tap windowed-sinc BLEP table:
   - lowers it by 5 dB in total and by 5–30 dB below 5 kHz (more on higher notes), where an alias is inharmonic and
     easiest to hear;
   - gives back 1.7 dB of the top octave that the 2-point kernel dulls;
   - costs about +48 host instructions a sample (the bench's ring of corrections; an event itself costs little).

   A 4-point B-spline BLEP lowers the aliasing more on paper, but it dulls 10–16 kHz by a further 2.3 dB.
3. **Over the whole tone path the drive curve leads at high DRIVE** [meas]. On HeliOS's oscillators (saw 8′ and
   pulse 16′) with the filter open, the path aliases at −38 to −47 dB at DRIVE 28 and −36 to −43 dB at DRIVE 100.
   - **The knee after the filter adds nothing measurable.** ADAA on it only *looks* better: the gain is its own
     two-sample mean, which dulls the top.
   - **2× oversampling** of oscillators, drive and filter gains 2–17 dB. It gains most with the filter at 4.2 kHz
     (−54…−59 → −60…−72 dB at DRIVE 28) and keeps 6 dB more of 12–16 kHz. It costs +448 host instructions a sample,
     more than the voice itself (366). On core 0 it fits only if the rotary moves to the second core.
4. **Control-rate stepping is minor** [meas].
   - Filter coefficients set once a 16-frame block leave spurs near multiples of 2756 Hz at −68 dBc (RESO 100,
     a 30 ms envelope sweep). Drawn as a line across the block, they drop to −83 dBc for 5 additions a sample.
   - DRIVE turned fast raises the off-harmonic content from −51.5 dB (held still) to −41.8 dB. A 23 ms slew, as
     CUTOFF already has, brings it to −44.8 dB.
   - BLEND's steps do not show.
5. **`sine()` (SINE, SUB OSC) has −62 dB of harmonic distortion** [meas], with H5 at −63.5 dBc. A 1024-entry
   interpolated table gets −108 dB at the same cost.
6. **X-MOD shifts OSC1's pitch** [meas], by −3.7, −3.5, −0.6 and +4.7 cents at C3, C4, C5 and C6 (XMOD 80, OSC2 an
   octave up). The cause is the rounding of `cv_render_block`'s modulation term: its mean is not zero. The earlier
   study's "the interval is the timbre" (paraphonic-voice §3.2) assumes the ratio holds, and this shift breaks it.
   Correcting the term's mean costs nothing.
7. **Just intonation of the interval is the strongest character change found** [meas, new]. OSC1 stays equal
   tempered; when two keys sound, OSC2 is retuned to the just ratio of the interval (−13.7 cents on a major third,
   +2 on a fifth).
   - **Under X-MOD**, thirds, sixths and sevenths become half as rough (major third 0.52 → 0.21, major sixth
     0.39 → 0.15).
   - **Under BIAS**, the fifth's sub is 3.5 dB stronger and steady, with no 1.2 dB swell.
   - **Seconds and the tritone** are unchanged.

   It needs no knob: a GLOBAL setting, EQUAL or JUST.
8. **A ring modulator on the noise's fader overlaps BIAS** [meas]. It is the ARP Odyssey's arrangement [doc]. Its
   sub and new partials come within 2–4 dB of BIAS 0.6, at a lower roughness. It is a documented, cheap option, but
   it adds little that Helios cannot already do.

**Recommendation (§5):** first, three hi-fi changes that keep the sound as it is meant to be: the filters' precision,
the sine table and the X-MOD pitch. Then the 8-tap BLEP, then JUST. The rest stays documented.

---

## 1. Method

- **The real code.** `bench.c` includes `helios_dsp.h` and `helios_tables.h` unchanged. Its tone path (`chain`)
  repeats `cv_render_block`'s arithmetic line for line: the oscillators at BLEND 64, DRIVE's gain into `tanh_adaa`,
  the DC blocker, `lad_step` or `svf_step`, `sat_knee`, and the second blocker. It leaves out the envelopes, the LFO
  and VINTAGE.
- **Two checks that the bench is the firmware.**
  - The bench's own event ring, with the 2-point kernel, reproduces `osc_step` **bit for bit**. This holds for a saw,
    for BOTH under SYNC, for a pulse under X-MOD and for the whole tone path (`cmp` on the outputs).
  - The whole firmware on the host (`tests/run_host.sh`, dry, `hifi/scripts/c7.txt`: HeliOS with OSC2 off, filter
    open, C7) aliases at **−36.1 dB**; the bench's tone path at the same settings gives **−38.3 dB**. The 2 dB gap,
    and the host's higher figure below 5 kHz (−43.9 against −57.3 dB), come from VINTAGE's drift, which spreads each
    harmonic over about ±10 Hz [meas].
- **Aliasing:** in a periodic signal, the share of power off the harmonics of its fundamental. The analysis uses 2 s,
  a Blackman–Harris window and a ±3 Hz mask (±30 Hz for the host render). It is measured in total and below 5 kHz.
- **HF loss:** the harmonics between 10 and 16 kHz, relative to the fundamental, against the ideal band-limited
  wave.
- **Filters:** three measurements:
  - the cutoff each Q8 step really gets, from the coefficients;
  - the response to quiet noise (RMS 3000 of 98304, nearly linear) against the analytic trapezoidal filter;
  - the arithmetic's own error: the firmware against the same filter with the same coefficients and 8 more state
    bits, on a 55 Hz saw, DC removed (the blocker after the knee takes it).
- **Cost:** callgrind, host instructions a sample, for `run_chain`. The chip's core is not x86. Section 2.7 scales
  the counts to the device with the readings in [Release](../../specs/roadmap.md) [hyp].
- **Part B** (§3) uses the earlier studies' floating-point Helios path (`paraphonic/lab.py`'s `helios`). Like those
  studies it compares at equal RMS and measures roughness with Sethares's model.

---

## 2. Hi-fi audit

### 2.1 The filters

**The cutoff they get** (`coef`; the firmware's coefficients at every Q8 step):

| asked for | G (Q12 LSB) | ladder: error | ladder: step | SVF: error | ladder G² / G³ / G⁴ error |
|---|---|---|---|---|---|
| 13 Hz | 3 | −355 … −452 c | ≥ 100 c | −86 … −183 c | −100 % (all 0) |
| 30 Hz | 8 | −105 … −202 c | ≥ 100 c | up to −93 c | −100 % |
| 50 Hz | 13 | −159 … −295 c | 139 c | up to −218 c | −100 % |
| 80 Hz | 22 | −45 … −141 c | ≥ 100 c | up to −93 c | −100 % |
| 120 Hz | 34 | −35 … −85 c | 52 c | up to −70 c | −100 % |
| 200 Hz | 57 | up to −41 c | 32 c | up to −42 c | −100 % |
| 500 Hz | 140 | up to −22 c | 13 c | up to −16 c | −18 % / −100 % / −100 % |
| 1 kHz | 272 | 8 c | 7 c | 7 c | −1 % / −18 % / −100 % |
| 5 kHz | 1110 | 2 c | 6 c | 1 c | −0.3 % / −0.6 % / −5 % |

![cutoff error](hifi/fig/cutoff_error.svg)

[meas]:

- **The bass end is always too dark, and it moves in steps.** `SVF_G` holds g = tan(π f / fs) in Q12, so at 50 Hz g
  is 13 LSB and one LSB is 8 %. The ladder divides again (G = g / (1 + g), floored). Below about 100 Hz a whole
  semitone of CUTOFF moves the ladder by one step or not at all, always under the cutoff asked for.
- **The ladder's resonance drifts with the cutoff.** G², G³ and G⁴ predict the zero-delay feedback, and they truncate
  to 0 below about 250 Hz, 700 Hz and 1.5 kHz. Measured with RESO 100 on quiet noise:

  | cutoff | 120 Hz | 200 Hz | 300 Hz | 500 Hz | 800 Hz | 1.2 kHz | 2 kHz |
  |---|---|---|---|---|---|---|---|
  | peak: frequency | −101 c | −24 c | −16 c | −14 c | −12 c | −4 c | −5 c |
  | peak: level | −16.9 dB | −2.6 dB | −0.7 dB | −0.4 dB | −0.2 dB | −0.15 dB | −0.4 dB |

  With Q24 coefficients and 8 more state bits, the same measurement finds the peak within 12 cents of the analytic
  ladder's from 20 Hz up. Its level is 0.2–3.6 dB low, and 9 dB low at 30 Hz, because the noise rung up at the peak
  meets the loop's tanh even at this level.

**The response to a quiet input** (`tf`; noise at −30 dB of the input's full scale; the largest error between fc/4
and 2 fc):

| cutoff | 20 Hz | 50 Hz | 80 Hz | 120 Hz | 200 Hz | 500 Hz | 2 kHz |
|---|---|---|---|---|---|---|---|
| ladder, RESO 0, now | 44 dB | 55 dB | 12.6 dB | 10.2 dB | 1.7 dB | 0.4 dB | 0.1 dB |
| ladder, RESO 0, Q24 + 8-bit states | 0.18 | 0.12 | 0.10 | 0.09 | 0.07 | 0.05 | 0.03 |
| SVF, RESO 0, now | 64 dB | 3.1 dB | 0.8 dB | 0.5 dB | 0.3 dB | 0.2 dB | 0.04 dB |
| SVF, RESO 0, Q24 + 8-bit states | 0.11 | 0.05 | 0.04 | 0.03 | 0.02 | 0.01 | 0.00 |

![response error](hifi/fig/tf_error.svg)

[meas] A quiet signal through a low cutoff barely moves the ladder's states. Each one-pole moves by
`((u − s) × G) >> 12`, which stays 0 while |u − s| × G < 4096: a deadband of 256 LSB at G = 16, about −52 dB of full
scale. Under 80 Hz the quiet input mostly does not get through, and the response is tens of dB wrong. In the voice
the filter's input is the drive's output, usually near full scale, so the next measurement is the one that counts in
playing.

**The arithmetic's own error at playing level** (`floor`; a 55 Hz saw at full and at −20 dB; signal over the error
the firmware adds over 8 more state bits, same coefficients):

| cutoff | 40 Hz | 80 Hz | 150 Hz | 300 Hz | 600 Hz | 1.2 kHz | 4 kHz |
|---|---|---|---|---|---|---|---|
| ladder RESO 30, full | 46 dB | 54 | 59 | 65 | 67 | 72 | 82 |
| ladder RESO 30, −20 dB | 22 | 49 | 44 | 44 | 53 | 59 | 67 |
| ladder RESO 90, full | 45 | 58 | 58 | 63 | 65 | 67 | 73 |
| SVF RESO 30, full | 36 | 49 | 52 | 61 | 77 | 83 | 94 |
| SVF RESO 90, full | 34 | 40 | 47 | 57 | 61 | 82 | 93 |

![filter SNR](hifi/fig/filter_snr.svg)

[meas] The error is periodic with the note, so it is distortion, not hiss. On a dark bass (cutoff 40–150 Hz) it sits
35–60 dB under the note. That is the range of an analog filter's own distortion, but it does not follow any musical
control. With a quieter input it comes up to 22–50 dB under. Listen to `hifi-ladder-80Hz-quiet-{now,8bit,error}.wav`
(the error alone, ×10).

**Tails** (`tail`; half a second of the saw, then silence): no limit cycles. The ladder and the SVF stop at a constant
offset, up to 1256 LSB (−34 dB of the output's full scale) at a 50 Hz cutoff. With 8 more state bits it is under
5 LSB. The DC blocker after the knee removes it, so it is harmless [meas].

**The fix** [new; a sketch in `bench.c`, `lq_step` and `sq_step`]:

- Coefficients in Q24: g, or G = g / (1 + g) directly, from a finer table generated by `tools/gen_tables.py`. A
  table of G needs no division at all. On the chip the per-block division `1 / (1 + k G⁴)` can stay 32-bit
  (Q24 numerator under 2³¹) [hyp].
- States with 8 more fractional bits, and each `(u − s) × G` as a 64-bit product, as `svf_step` already does for two
  of its products. The input and the tanh stay as they are; the tanh's output is shifted up.
- **Cost:** +13 host instructions a sample (`cpu`: 366 → 379).
- **The sound changes where it was wrong.** The bass cutoffs open by up to 1–4 semitones. A sound saved with a low
  CUTOFF has been set by ear against the old filter, so it will come out brighter. The factory sounds' cutoffs need a
  listen, and perhaps an offset, before this ships.

### 2.2 The oscillators

Aliasing (`osc`; total / below 5 kHz, dB of the power), and the top 10–16 kHz against the ideal wave:

| saw | C2 | C3 | C4 | C5 | C6 | C7 | G7 | 10–16 kHz |
|---|---|---|---|---|---|---|---|---|
| now (2-point polyBLEP) | −43.6 / −82 | −40.5 / −79 | −37.5 / −76 | −34.6 / −72 | −31.8 / −70 | −27.9 / −65 | −28.0 / −66 | −2.4 dB |
| 4-point B-spline | −53.6 / −88 | −50.5 / −85 | −47.5 / −89 | −44.7 / −91 | −42.1 / −101 | −37.7 / −97 | −39.2 / −97 | −4.7 dB |
| 8-tap windowed sinc | −48.5 / −87 | −45.4 / −85 | −42.5 / −89 | −39.9 / −91 | −37.5 / −98 | −33.1 / −95 | −36.2 / −95 | −0.7 dB |

![oscillator aliasing](hifi/fig/osc_alias.svg)

[meas]:

- **The 2-point kernel's aliases sit high.** Most of the alias power folds back near Nyquist, where the filter or the
  ear's masking takes it. Under 5 kHz it is −65 dB at C7 and better below. PULSE and BOTH are within 3 dB of SAW.
- **TRI and SINE are clean**: −49 to −91 dB (TRI's integrated BLEP corners), −74 to −89 dB.
- **SYNC** (OSC2 17.3 semitones above OSC1): −36 dB (C3) to −26 dB (C6) now. The 4-point kernel gives −46 to −36 dB,
  the 8-tap −41 to −31 dB. Below 5 kHz both reach −90 dB or better from C5 up, against −62 to −68 dB now.
- **The kernels trade aliasing against the top.** The cubic B-spline is a smooth low-pass: it removes the most
  aliasing [doc: Välimäki, Pekonen and Nam, ref. 1, found it perceptually alias-free up to high notes], but it
  takes 2.3 dB more off 10–16 kHz than today. The 8-tap table keeps the top within 0.7 dB of the ideal, 1.7 dB
  brighter than today, and still removes 5–30 dB below 5 kHz. For Helios, which aims to be bright and cut through
  a mix, the table is the better trade [hyp].

**The cost of either** is per event, not per sample: a wrap or a sync reset adds four or eight corrections. The
output comes two or four samples late (0.05–0.09 ms). The bench's ring of int64 corrections costs about +46 host
instructions a sample for two oscillators. A firmware version that keeps three to seven "open" samples, as `osc_t`
keeps one in `prev`, should cost less [hyp].

**X-MOD's pitch** (`xmod_pitch_cents`): OSC1 under XMOD 80 with OSC2 an octave up plays −3.7, −3.5, −0.6 and
+4.7 cents off its note at C3, C4, C5 and C6 [meas]. Its spectrum is therefore not harmonic, so this study gives no
aliasing figure for X-MOD.

The cause [hyp, from the code]: `(((o2n >> 8) * xq) >> 6)` floors twice, and the naive saw's mean is −0.5 LSB, so the
mean of the modulation is not 0. Near the top, the clamp to `inc1 >> 4` adds an asymmetry of its own. Subtracting
the mean, measured once per XMOD value or rounding instead of flooring, costs nothing. Without that correction a
fifth under X-MOD beats where the earlier study's model kept it smooth.

### 2.3 The tone path

HeliOS's oscillators (saw 8′, pulse 16′) through the whole path, RESO 30, aliasing total (dB) by OSC1's note
(`chain`):

| DRIVE 28, filter open | C3 | C4 | C5 | C6 | G6 | C7 |
|---|---|---|---|---|---|---|
| now | −38.4 | −43.1 | −47.2 | −47.3 | −46.0 | −44.9 |
| no knee | −38.4 | −43.2 | −47.3 | −47.4 | −46.0 | −44.9 |
| knee ADAA | −44.2 | −48.8 | −51.5 | −50.7 | −49.1 | −47.9 |
| 8-tap BLEP | −38.5 | −43.3 | −48.3 | −49.1 | −48.8 | −48.5 |
| 4-point BLEP | −38.5 | −43.5 | −49.1 | −51.7 | −53.2 | −53.4 |
| 2× | −57.9 | −44.4 | −47.8 | −48.0 | −47.2 | −46.8 |
| 2× + 8-tap BLEP + knee ADAA | −57.5 | −45.8 | −49.6 | −50.5 | −49.9 | −49.7 |

| other settings, now → 2× | C3 | C4 | C5 | C6 | G6 | C7 |
|---|---|---|---|---|---|---|
| DRIVE 28, filter 4.2 kHz | −54.6 → −72.0 | −58.3 → −62.0 | −58.8 → −63.8 | −56.4 → −62.7 | −54.7 → −61.0 | −53.9 → −59.8 |
| DRIVE 100, filter open | −42.8 → −45.2 | −42.9 → −44.6 | −41.3 → −44.1 | −38.6 → −42.3 | −36.8 → −40.7 | −35.5 → −39.5 |
| DRIVE 100, filter 4.2 kHz | −49.2 → −56.4 | −48.7 → −54.9 | −45.9 → −52.0 | −43.0 → −49.2 | −41.3 → −47.5 | −40.0 → −46.2 |

![tone path aliasing](hifi/fig/chain_alias.svg)

[meas]:

- **The knee contributes nothing**: removing it changes no figure by more than 0.2 dB at DRIVE 28, and at DRIVE 100
  it makes the figures 2 dB worse (the knee also compresses). "Knee ADAA" gains 3–6 dB only by its built-in
  two-sample mean, a gentle low-pass: an ADAA'd memoryless curve averages its input over one sample. Not worth it.
- **At HeliOS's DRIVE the oscillators set the level on high notes.** A better kernel gains from C5 up: the table
  1–4 dB, the B-spline 2–9 dB, more because it also darkens.
- **At DRIVE 100 the curve leads.** It already has ADAA (−10 dB, nonlinear-interaction §4.4), and no kernel helps.
  Only oversampling gains, 2–7 dB.
- **2× helps most where the filter is not wide open.** At 4.2 kHz it gains 4–17 dB, because the aliases it removes
  fall where the filter passes. With the filter open, 2× also keeps 6.2 dB more of 12–16 kHz: the 1× ladder's
  bilinear warping near Nyquist and the 2-point kernel dull it.
- **SYNC lead** (C5, OSC2 +17.3 semitones): now −42.3 dB, 8-tap BLEP −50.9, 8-tap BLEP with knee ADAA −57.2, 2×
  −42.8. For a sync lead the kernel matters more than the rate.

### 2.4 The control rate

`cv_block` sets the cutoff, the pitch, DRIVE, BLEND and X-MOD once a block of 16 frames (2756 blocks a second); only
the amplifier is drawn as a line across the block.

- **A fast filter envelope** (cutoff from 8.4 kHz to 130 Hz, τ 30 ms, a 110 Hz saw; `ctl`). Against coefficients
  set every sample, today's per-block coefficients leave:

  | | error, total | spurs near k × 2756 Hz |
  |---|---|---|
  | RESO 30, now | −43.3 dB | −82.7 dBc |
  | RESO 30, drawn as a line across the block | −46.9 dB | −84.5 dBc |
  | RESO 100, now | −20.7 dB | −68.1 dBc |
  | RESO 100, drawn as a line across the block | −31.2 dB | −83.2 dBc |

  The total error is mostly the sweep arriving up to 16 samples late, which is not a sound of its own. The spurs at
  −68 dBc with a high resonance are the audible part [meas]. A line across the block takes them to −83 dBc for five
  additions a sample on the ladder (`run_sweep`, upd 2).
- **A knob turned fast** (30 steps a second, the encoder's top speed with acceleration; a 110 Hz sine; the power off
  its harmonics):

  | | stepped at the block (now) | a line across the block | a 23 ms slew | held still |
  |---|---|---|---|---|
  | DRIVE 0 → 40 | −41.8 dB | −41.8 | −44.8 | −51.5 |
  | BLEND 0 → 127 | −32.0 | −32.0 | −32.0 | −32.2 |

  [meas] A drive step makes a small click (−10 dB over the still floor). A line across the block does not help,
  because the step is the knob's own, 1/127 at a time; a 23 ms slew, as CUTOFF has (`cut_sm`), takes 3 dB of it.
  BLEND's steps are lost in the curve's own off-harmonic content. A DRIVE slew is cheap (one line per block); X-MOD,
  NOISE and FILTER FM were not measured and probably behave like DRIVE [hyp].

### 2.5 The sine

`sine()` is a refined parabola: harmonics at −77.7 (H3), −63.5 (H5) and −70.2 dBc (H7), THD −62.2 dB [meas]. SINE and
SUB OSC are the waves people choose to be pure; a 1024-entry table read with linear interpolation gives −107.9 dB, for
a 2 kB table and the same few instructions. The sub oscillator under a bass at −62 dB THD is not audible in a mix
[hyp], but alone, or through DRIVE (which multiplies harmonics), it can be.

### 2.6 The output chain

Not studied again: `tests/audio_out_test.c` already covers it, and it passes [meas, its own output]:

- **24-bit codec path:** at MASTER −20 dB the rounding error is −143.3 dB, down from −95.1 dB before 0.6.
- **USB's 16 bits:** the strongest harmonic is −115.5 dB truncated and −130.9 dB with dither; the dither's hiss stays
  under −90 dBFS.

The output is not where Helios loses quality.

### 2.7 The cost, and room on the chip

Host instructions a sample for the tone path (`cpu`, two oscillators, ladder):

| variant | instructions | over now |
|---|---|---|
| now | 366 | — |
| filter: Q24 + 8-bit states | 379 | +13 |
| knee ADAA | 389 | +23 |
| 4-point BLEP (bench ring) | 412 | +46 |
| 8-tap BLEP (bench ring) | 414 | +48 |
| 2× (oscillators, drive, ladder, knee, a 23-tap half-band down) | 814 | +448 |
| 2× + 8-tap BLEP + knee ADAA + Q24 filter | 979 | +613 |

To the device [hyp]: the release notes read ~2900 µs of core 0 with everything on and the rotary, against ~2160 host
instructions a sample. That is about 5.2 ns per host instruction. The rotary alone is ~1500 µs for ~750, about
7.8 ns. With 5–8 ns per instruction and 256 frames a block:

- **Filter fix:** +17–27 µs a block. It fits.
- **8-tap BLEP:** +64–98 µs. It fits.
- **2×:** +0.6–0.9 ms. Core 0 is at its limit with the rotary, so 2× fits only if the rotary moves to the second core
  (~800 µs used of 5800). That move adds one block (5.8 ms) of latency to the rotary's sound, which is already
  proposed in the release notes.

---

## 3. Character

### 3.1 Just intonation of the interval [new]

**The idea.** With one key both oscillators follow it as now. With two keys, OSC1 stays equal tempered, and OSC2 is
retuned to the just ratio of the interval it plays over OSC1. Only two pitches sound, so the problems of adaptive
tuning for chords do not arise: no comma pump, nothing to choose between.

Precedents [doc]: Hermode Tuning in Logic Pro tunes thirds and fifths adaptively as music is played (ref. 3). The
nonlinear study found that Helios's shared curve *amplifies* the difference between just and equal temperament:
the ET fifth's sub beats at 0.38 Hz (nonlinear-interaction §1.4).

| interval | ratio | OSC2's offset | rough, ET → just (BIAS 0.6) | X-MOD 0.4: rough, ET → just | the sub: level, ET → just | the sub: swell, ET → just |
|---|---|---|---|---|---|---|
| m2 | 16:15 | +11.7 c | 0.219 → 0.222 | 0.397 → 0.395 | −22.9 → −23.3 dB | 7.4 → 5.9 dB |
| M2 | 9:8 | +3.9 c | 0.243 → 0.216 | 0.558 → **0.319** | −19.6 → −20.4 | 0.8 → 0.8 |
| m3 | 6:5 | +15.6 c | 0.242 → 0.191 | 0.524 → **0.239** | −18.5 → −17.7 | 0.2 → 0.1 |
| M3 | 5:4 | −13.7 c | 0.230 → **0.169** | 0.520 → **0.205** | −17.4 → −16.6 | 0.2 → 0.0 |
| 4th | 4:3 | −2.0 c | 0.140 → 0.135 | 0.200 → 0.168 | −18.0 → −16.3 | 0.5 → 0.0 |
| tritone | 45:32 | −9.8 c | 0.209 → 0.210 | 0.431 → 0.469 | −16.9 → −17.3 | 0.1 → 0.1 |
| 5th | 3:2 | +2.0 c | 0.093 → 0.090 | 0.130 → 0.109 | −20.3 → **−16.8** | 1.2 → **0.0** |
| m6 | 8:5 | +13.7 c | 0.190 → 0.156 | 0.349 → **0.199** | −16.8 → −16.7 | 0.1 → 0.0 |
| M6 | 5:3 | −15.6 c | 0.183 → **0.125** | 0.388 → **0.148** | −16.7 → −17.7 | 0.3 → 0.0 |
| m7 | 9:5 | +17.6 c | 0.181 → 0.152 | 0.418 → **0.190** | −16.7 → −16.8 | 0.1 → 0.1 |
| m7 | 7:4 | −31.2 c | 0.181 → 0.138 | 0.418 → **0.169** | −16.7 → −16.2 | 0.1 → 0.0 |
| M7 | 15:8 | −11.7 c | 0.162 → 0.159 | 0.257 → 0.246 | −16.8 → −17.3 | 0.6 → 0.4 |

![just against ET](hifi/fig/just_xmod.svg)

[meas] (`just`; two saws at 110 Hz and above, Helios's float path, DRIVE 1.7, BIAS 0.6; X-MOD as in
paraphonic-voice §3.2):

- **X-MOD is where it changes the most.** Under equal temperament, thirds, sixths and sevenths turn metallic under
  X-MOD, 3–4× the roughness of the clean pair. Just, they ring nearly as smoothly as a fourth. That turns X-MOD from
  "fifths and octaves are bells, everything else growls" into "every consonant interval is a bell, the dissonant
  ones growl". The paraphonic voice then *rewards harmony*, which no polyphonic synth with a shared tuning does.
- **Under BIAS, the fifth's sub comes up 3.5 dB and stops swelling**: the 2f₁ − f₂ and f₂ − f₁ products land on one
  frequency. The fourth gains 1.7 dB.
- **Seconds and the tritone stay rough**, as they should.

The risks:

- **Next to other instruments**, a just third is 14 cents flat of a piano's. As an option per sound, or a GLOBAL
  setting, this is the player's choice. Hermode's users accept the same trade.
- **A glide or a moving bass.** When OSC1 moves under a held OSC2 the offset changes, so OSC2 moves by up to 31 cents
  without a new key. It should glide with GLIDE 2, like the note itself. With HOLD (a drone bass and a melody) every
  melody note is retuned against the bass, which is the musical case.
- **The arpeggiator and one key**: one pitch, so nothing changes.
- **The sequencer's two-note steps**: retuned like two keys.

**Cost:** a table of twelve offsets (Q8), one lookup a block. **Control:** none on a page. A GLOBAL setting TUNING,
EQUAL or JUST (JUST with 9:5 for the minor seventh; 7:4 is the bluesier choice, the author's to make). Or a preset
byte, if the author wants it per sound, for example for the X-MOD factory sound.

### 3.2 A ring modulator in place of the noise [doc]

On the ARP Odyssey one slider of the audio mixer is labelled NOISE/RING MOD: it sets the level of the noise or of
the ring modulator (VCO1 × VCO2), whichever is chosen (refs. 4–6). In Helios that would be a third COLOR choice
(WHITE, PINK, RING), at the noise's level, before the drive. With two keys the ring modulator makes f₂ ± f₁ out of
every pair of harmonics.

| | m2 | m3 | M3 | 4th | tritone | 5th | m6 | m7 |
|---|---|---|---|---|---|---|---|---|
| plain: sub | −41.2 | −41.3 | −41.4 | −41.4 | −41.4 | −41.0 | −41.5 | −42.3 |
| BIAS 0.6: sub | −27.2 | −21.9 | −21.4 | −22.5 | −21.1 | −24.5 | −21.1 | −21.2 |
| RING at half: sub | −29.6 | −25.5 | −25.1 | −27.3 | −24.9 | −31.9 | −25.0 | −25.1 |
| RING full: sub | −24.0 | −19.5 | −19.1 | −21.0 | −18.8 | −25.0 | −18.9 | −19.0 |
| BIAS 0.6: rough | 0.220 | 0.243 | 0.230 | 0.140 | 0.209 | 0.095 | 0.191 | 0.181 |
| RING at half: rough | 0.204 | 0.230 | 0.219 | 0.131 | 0.199 | 0.089 | 0.180 | 0.172 |

(`ring`; the sub is the power below the lower note, dB of the total; DRIVE 1.7.)

![the sub by interval](hifi/fig/ring_sub.svg)

[meas]:

- **It overlaps BIAS.** The ring modulator at half level makes the same difference tones as BIAS 0.6, 2–7 dB weaker
  and a little smoother. At full level it is up to 3 dB stronger (on the fifth, equal).
- **It differs in two ways.** It needs no DRIVE, and it does not grow with the level (a ring modulator is bilinear,
  a curve is not).
- **With one key, at the unison or the octave, it adds nothing**: its products fall on existing harmonics, and the
  new partials stay at −54 dB of the power.

It is documented, cheap (one multiply) and needs no knob, but Helios already has the effect. Not recommended unless
the author wants the Odyssey's sound by name. `hifi-ring-walk-{plain,ring}.wav`.

### 3.3 The earlier study's open items, scored again

- **The Erebus third-key rule** (paraphonic-voice §5.2): still the cheapest documented change for paraphonic
  playing. A held bass becomes a drone under a melody that may fall as well as rise. Not built; unchanged here.
- **The filter envelope restarted from its level on a joining key** (paraphonic-voice §3.5, "if a control frees
  up"). SUB OSC now has K2–K4 free, but a filter articulation on the SUB OSC page would be hard to find. A GLOBAL
  setting (RETRIG: OFF, FILTER), or K4 of FILTER ENVELOPE's page, which has three knobs, would fit the stage map
  better [hyp].
- **The two factory sounds** (X-MOD on a fifth, a sync "vowel" over a held bass). The X-MOD sound depends on the
  pitch shift of §2.2: fix it first. With JUST (§3.1) the X-MOD sound plays thirds and sixths as well as fifths.

### 3.4 Not pursued

Per-cycle jitter of pitch or pulse width, as a part of VINTAGE, was planned but not measured. VINTAGE's drift
already spreads each harmonic over about ±10 Hz on the host (§1), which is the same kind of motion. A further layer
is unlikely to pass the knob rule [hyp].

---

## 4. Candidates

Each candidate is scored 1 (low) to 5 (high). "Firmware" scores how little it adds: 5 is a few lines, 1 is a new
block with a control. "Sound" means *the sound as intended*: a fix scores high when it removes an error.

| # | change | sound | hi-fi | unique | paraphonic | CPU | firmware | studied | verdict |
|---|---|---|---|---|---|---|---|---|---|
| 1 | filters: Q24 coefficients, 8 more state bits | 4 | 5 | 1 | 2 | 5 | 4 | §2.1 | **recommend** |
| 2 | X-MOD's mean corrected (OSC1 keeps its pitch) | 3 | 3 | 2 | 5 | 5 | 5 | §2.2 | **recommend** |
| 3 | `sine()` from a 1024-entry table | 2 | 3 | 1 | 1 | 5 | 5 | §2.5 | **recommend** |
| 4 | 8-tap windowed-sinc BLEP (saw, pulse, sync) | 3 | 4 | 1 | 1 | 4 | 3 | §2.2–2.3 | **recommend, second** |
| 5 | adaptive just intonation of OSC2 (GLOBAL TUNING) | 4 | 2 | 5 | 5 | 5 | 4 | §3.1 | **recommend** |
| 6 | DRIVE slewed like CUTOFF | 2 | 2 | 1 | 1 | 5 | 5 | §2.4 | yes, small |
| 7 | filter coefficients drawn across the block | 2 | 2 | 1 | 1 | 5 | 4 | §2.4 | yes, with #1 |
| 8 | 4-point B-spline BLEP | 2 | 3 | 1 | 1 | 4 | 3 | §2.2 | no: darkens; #4 instead |
| 9 | knee ADAA | 1 | 1 | 1 | 1 | 4 | 3 | §2.3 | no: the knee does not alias |
| 10 | 2× oversampling of the tone path | 3 | 4 | 1 | 2 | 1 | 2 | §2.3, 2.7 | only after the rotary moves to core 1 |
| 11 | ring modulator on COLOR | 3 | — | 3 | 4 | 5 | 4 | §3.2 | no: overlaps BIAS |
| 12 | the Erebus third-key rule | 3 | — | 2 | 5 | 5 | 5 | paraphonic §3.7 | still recommended there |
| 13 | filter envelope restart on a joining key | 4 | — | 2 | 4 | 5 | 3 | paraphonic §3.5 | a GLOBAL setting [hyp] |
| 14 | per-cycle jitter in VINTAGE | 1 | — | 2 | 1 | 5 | 4 | §3.4 | not measured, not proposed |

---

## 5. Recommendation

### 5.1 Hi-fi, the sound as meant

1. **The filters' precision (#1, with #7).**
   - In `tools/gen_tables.py`, add a table of G = g / (1 + g) in Q24 for each semitone, with a second-order term or
     finer steps, so that interpolation stays within a cent.
   - Make `lad_coef_t` and `svf_coef_t` Q24.
   - In `lad_step` and `svf_step`, keep the states with 8 more bits and use 64-bit products for `(u − s) × G`.
   - Draw the ladder's G, G² … and `inv` across the block.

   **Tests:**
   - a host check that the ladder's cutoff from 20 Hz to 2 kHz is within 10 cents and its arithmetic error at a
     50 Hz cutoff is 70 dB or more under the note (the bench's `floor` as a test);
   - `tests/reso_check.py` and `knob_check.py` for CUTOFF;
   - the factory sounds by ear, with offsets where a low cutoff opened.

   **Risk:** sounds with low cutoffs get brighter.
2. **X-MOD keeps OSC1's pitch (#2).** Correct the term's mean in `cv_render_block`, by rounding and an offset per
   XMOD value. **Test:** OSC1's pitch under XMOD 0–127 stays within 0.5 cents (the bench's `xmod_pitch_cents`).
3. **The sine table (#3).** `SINE_Q15[1025]` from `gen_tables.py`; `sine()` reads it. **Test:** THD under −100 dB;
   `tests/sub_test.c` still passes.
4. **DRIVE slewed (#6)**, as `cut_sm`.

### 5.2 Then, the aliasing (#4)

Replace `osc_event`'s 2-point kernel by an 8-tap residual table (64 phases, Q15, from `gen_tables.py`), with the
oscillator four samples late, keeping its open samples in `osc_t` as `prev` is kept today. TRI and SINE keep their
code.

**Tests:**

- this report's `osc` aliasing as a host check: −10 dB or better below 5 kHz against now, the top within 1 dB of the
  ideal;
- the sync lead;
- `tests/phrase_check.py`'s levels;
- GLOBAL's audio time on the device with a chord held.

### 5.3 Character

**JUST (#5).** A GLOBAL setting TUNING (EQUAL, JUST). With two pitches held, `cv_block` adds `JI8[(hi − lo) mod 12]`
to OSC2's *target* pitch, so the offset glides with GLIDE 2. The arpeggiator and single keys are unaffected.

**Tests:**

- `tests/notes_test.c`: the offsets for each interval, none with one key, a glide carrying the offset;
- a host check that under X-MOD a just third is smoother than an ET third, measured on the firmware's own output.

Then the two factory sounds of paraphonic-voice §5.3, voiced with JUST.

### 5.4 Later

- **2× oversampling (#10)**, after the rotary moves to the second core and the device's GLOBAL time shows the room.
- **The filter envelope restart (#13)** as a GLOBAL setting, if the author wants the articulation.

### Roadmap

1. Listen to `build/research/hifi-*.wav`.
2. 5.1 items 2–4: small, and they change nothing that was meant.
3. 5.1 item 1, with the factory sounds checked by ear.
4. 5.3 JUST, then the X-MOD factory sound.
5. 5.2, with a device CPU reading.
6. Stop. The rest stays documented.

---

## 6. Problems and mitigations

| problem | where | mitigation |
|---|---|---|
| presets set by ear against a too-dark bass cutoff | §2.1 | listen to the factory sounds; offsets only where needed; say so in the CHANGELOG |
| the 64-bit products cost more on the chip than on x86 | §2.1 | measure GLOBAL's time; the ladder needs four, the SVF already has two |
| an 8-tap kernel makes the oscillator four samples late | §2.2 | 0.09 ms; SYNC and X-MOD read the naive value, which is not delayed |
| a just third clashes with an ET instrument | §3.1 | a setting, EQUAL by default |
| OSC2 moves by a few cents when the bass moves under it | §3.1 | the offset rides on the target pitch, so it glides |

---

## 7. Limits of this study

- **The cost is host instructions.** The device factor (5–8 ns per instruction) comes from two readings and is
  approximate.
- **The prototypes are sketches.** The Q24 filters set their coefficients in double precision once a block; a
  firmware version needs the table. The BLEP ring is a simple int64 ring, not an optimised one.
- **The tone path leaves out VINTAGE, the envelopes and the LFO.** The host render shows VINTAGE's drift spreads
  the harmonics; the aliasing figures are for steady notes.
- **Response at RESO 100 below 120 Hz** was measured with quiet noise (it is the deadband's case). At playing level
  the `floor` figures apply.
- **Part B uses the floating-point path** of the earlier studies. Roughness is an indicator, and no listening tests
  were done.
- **The Odyssey's mixer** is documented as a NOISE/RING MOD slider; the switch between the two is documented for a
  software model of it, not seen in an original manual here.

---

## 8. Sources in the code

- the filters: `lad_coef`, `lad_step`, `svf_coef`, `svf_step` in `firmware/src/helios_dsp.h`; `SVF_G` in
  `tools/gen_tables.py`;
- the oscillators: `osc_event`, `osc_step`, `sine` in `helios_dsp.h`;
- the tone path, X-MOD and the control rate: `cv_render_block` and `cv_block` in `firmware/src/helios_voice.h`;
- the output: `firmware/src/audio_out.h` and `tests/audio_out_test.c`.

---

## 9. Reproducing

The lab measures 0.9's code; run it from a worktree at that commit (`hifi/` is not in it, so copy it over):

```
git worktree add ../helios-0.9 cc4d887 && cp -r docs/research/hifi ../helios-0.9/docs/research/ && cd ../helios-0.9
python docs/research/hifi/lab.py                 # ~10 min: results.json, figures, build/research/hifi-*.wav
python docs/research/hifi/lab.py exp_coef exp_tf # some experiments (exp_osc, exp_coef, exp_tf, exp_floor, exp_ctl,
                                                 # exp_chain, exp_sine, exp_cpu, exp_output, exp_voice, exp_ring,
                                                 # exp_just)
cc -O2 -Ifirmware/src -Ifirmware/gen -o build/research/hifi_bench docs/research/hifi/bench.c -lm   # the bench alone
```

It needs numpy and scipy. The bench is built with `cc`; on Windows without one, `lab.py` builds and runs it through
WSL. `exp_cpu` needs valgrind (natively or in WSL), and `exp_voice` needs `tests/run_host.sh`'s tools (cc, python3 with
Pillow). The paraphonic study's `lab.py` is loaded for the floating-point path.

---

## References

1. V. Välimäki, J. Pekonen, J. Nam, "Perceptually informed synthesis of bandlimited classical waveforms using
   integrated polynomial interpolation", *JASA* 131(1), 2012. https://mac.kaist.ac.kr/pubs/ValimakiPeknenNam-jasa2012.pdf
2. J. Nam, V. Välimäki, J. S. Abel, J. O. Smith, "Efficient antialiasing oscillator algorithms using low-order
   fractional delay filters", *IEEE TASLP* 18(4), 2010. https://mac.kaist.ac.kr/pubs/jnam-taslp2010.pdf
3. Apple, *Logic Pro User Guide: Hermode Tuning*. https://support.apple.com/guide/logicpro/lgcpa88a63e7/mac
4. ARP, *Odyssey* manual (Spanish edition), front panel: the audio mixer's NOISE/RING MOD slider.
   https://manualslib.mx/manual/168994/Arp-Odyssey.html?page=10
5. GForce, *Oddity2* manual, Audio Mixer: the noise / ring modulation source switch.
   https://gforcesoftware.notion.site/Audio-Mixer-76e29173991e483e9e2f696c6c8546be
6. Cherry Audio, *ODC-2800* manual, Mixer: the ring modulator from VCO 1 and VCO 2.
   https://docs.cherryaudio.com/cherry-audio/instruments/odc-2800-synthesizer/mixer
7. J. Dattorro, "The implementation of recursive digital filters for high-fidelity audio", *JAES* 36(11), 1988:
   why low-frequency recursive filters need more state precision than their signal.
8. V. Zavalishin, *The Art of VA Filter Design*, rev. 2.1.2, 2020: the trapezoidal (TPT) one-pole, ladder and SVF
   used here as the analytic reference.
9. J. D. Parker, V. Zavalishin, E. Le Bivic, "Reducing the aliasing of nonlinear waveshaping using continuous-time
   convolution", DAFx-16: ADAA, already in the drive stage.
10. W. A. Sethares, "Local consonance and the relationship between timbre and scale", *JASA* 94(3), 1993: the
   roughness model.
