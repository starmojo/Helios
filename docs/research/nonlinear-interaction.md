# Nonlinear oscillator interaction in a paraphonic voice

A research report for Helios. The question: can the nonlinear processing of the summed oscillators become the voice's
main source of expression, rather than a distortion added on top?

**Status:** 2026-12-10. The research came first; then the Balanced proposal was built (the author's choice) as EDIT's HARMONICS page, without INTERACTION: in the whole voice the ladder's tanh and the knee after the filter are curves on the sum too, so INTERACTION's per-oscillator end measured no cleaner (roadmap step 3; [voice](../../specs/voice.md#drive-stage)). BIAS is set before the gain there. Every number below comes from:

- [`nonlinear/lab.py`](nonlinear/lab.py): numpy and scipy, figures in [`nonlinear/fig/`](nonlinear/fig/), numbers in [`nonlinear/results.json`](nonlinear/results.json), audio in `build/research/`;
- [`nonlinear/bench.c`](nonlinear/bench.c): fixed-point stages and their cost.

Both are reproducible. Section 11 gives the commands.

---

## 0. Findings in brief

1. **New frequencies come only from shared processing.** A curve on each oscillator alone (architecture B) only reshapes the harmonics each oscillator already has: a saw already has every harmonic.
   - B adds partials at −55 dB of the total power.
   - The same curve on the sum (A) adds them at −14 dB, about 40 dB more.
   - Every partial that is not a harmonic of either oscillator comes from f(a + b) ≠ f(a) + f(b). This is intermodulation, and it is the thing to design around.
2. **The symmetry of the curve decides where the "sub" falls.**
   - A symmetric curve (tanh, cubic, clip, fold) makes only odd orders. Its strongest low product is **2f₁ − f₂**, which lies between 0 and f₁ for intervals under an octave.
   - An asymmetric curve adds even orders, whose first product is **f₂ − f₁**. For a just ratio (p+1):p that is exactly **f₁/p**: an octave below a fifth, a twelfth below a fourth, two octaves below a major third.
   - So a bias knob is effectively a sub-oscillator that follows the interval. With two saws at drive 2.5, the difference tones below f₁ rise from −38 dB (tanh) to −24…−28 dB (asymmetric) of the total power.
3. **Equal temperament makes the sub move.** In an ET fifth, f₂ − f₁ (54.81 Hz) and 2f₁ − f₂ (55.19 Hz) no longer coincide. They beat at 0.38 Hz, so the implied sub swells slowly.
   - In a just fifth they coincide, and their sum depends on the oscillators' relative phase.
   - Measured: the asymmetric difference tone of a 3:2 is not monotonic in drive (−20.6 → −27.3 → −17.8 dB), because the 2nd-order and 3rd-order products land on the same bin and interfere.
   - Free-running, drifting oscillators (Helios's VINTAGE) therefore make the nonlinear stage move by itself.
4. **Paraphony and nonlinearity are separate causes.**
   - Paraphony alone (one filter, one VCA, two pitches) shares the envelope and the filter's colour. It creates no new frequencies.
   - All the "interaction" is the nonlinearity's. Unison, octaves and near-octaves produce almost nothing new: their products fall on existing harmonics. Thirds, the tritone and seconds produce the most.
5. **Several gentle stages beat one hard stage.** Level-matched, a single ×6 drive before the filter gives the most new partials (−8.8 dB). But it squashes the crest factor to 2.9 dB (a dead, compressed sound), and its sub content is lower (−40 dB).
   - Three gentle stages (×1.8 before, the ladder's own tanh, ×1.8 after) give fewer new partials (−16.8 dB). They give more sub (−36 dB, peak −31 dB) and keep a 7.3 dB crest factor.
   - The asymmetric hybrid (E with bias) gives the strongest sub of all: −26.5 dB, with a peak at −21.6 dB.
6. **Helios is already architecture E**: mixer → DRIVE (×1…16) → tanh → ladder with a tanh in its loop (or an SVF with a saturating state) → soft knee → VCA. What it lacks:
   - asymmetry (no even orders, so no f₂ − f₁ sub);
   - any aliasing control: its table-based tanh aliases exactly like a naive tanh (−20.5 dB on a 1661 Hz saw at drive 4);
   - a control that separates "harmonics" from "interaction".
7. **Cheap fixes exist.** Instructions per sample on the host, fixed point:
   - first-order ADAA on the drive stage: +21, about 10 dB less aliasing;
   - a bias: +3 over the existing tanh;
   - sag and dynamic bias: about 50 per sample, or nearly free when run per 16-frame block;
   - 2× oversampling with a 23-tap half-band: +190, about 14 dB less aliasing, the cost of the whole echo. Not for the default path.

**Recommendation (the Balanced architecture, §10):**

- asymmetric drive, ADAA1, before the existing ladder;
- one INTERACTION control that fades between per-oscillator and shared curves;
- sag and bias that follow the level per block.

These come as four macros: **DRIVE, BIAS, INTERACTION, SAG**. Roughly +100 instructions per sample.

---

## 1. Theory

### 1.1 Why f(a + b) ≠ f(a) + f(b)

Write the curve as a power series, f(x) = c₁x + c₂x² + c₃x³ + … For a sum of two oscillators a = A cos ω₁t and b = B cos ω₂t:

- **Order 2:** c₂(a + b)² = c₂(a² + b² + **2ab**). The cross term is 2ab = AB[cos(ω₂−ω₁)t + cos(ω₂+ω₁)t]: a **difference tone** and a **sum tone**.
- **Order 3:** c₃(a + b)³ = c₃(a³ + b³ + **3a²b + 3ab²**). The cross terms make 2ω₁ ± ω₂ and 2ω₂ ± ω₁, the "cubic difference tones" 2f₁ − f₂ and 2f₂ − f₁.
- **Order n:** every mf₁ ± kf₂ with m + k = n, k ≥ 1, m ≥ 1.

f(a) + f(b) contains only the a², a³, b², b³… parts: harmonics of each oscillator. Everything with *both* a and b in it is **intermodulation (IM)**, and it exists only when one curve sees both oscillators. For a linear stage (cₙ = 0 for n > 1) the two sides are equal. That is why mixing is linear and saturation is not.

**What follows for the design:**

- **Symmetric curves** (odd functions: tanh, atan, cubic, clipping, sin-folding) have c₂ = c₄ = … = 0. Their IM products are all of odd total order: 2f₁ − f₂, 2f₂ − f₁, 3f₁ − 2f₂, …
- **Asymmetric curves** (a bias, a diode's one-sided knee, a transistor's exponential) add the even orders: f₂ − f₁ and f₁ + f₂ first. They also add DC, which a DC blocker must take out.
- **Amplitude dependence.** The n-th order grows like Aⁿ, so 10 dB more drive raises 3rd-order products by about 30 dB relative to the input, until the curve saturates and the growth flattens. This is why the products "bloom" with level. With an envelope on the drive, that bloom becomes an articulation.

### 1.2 The orders measured

One sine at drive 2.5 (harmonics 2…9 in dB relative to the fundamental; `results.json → harmonics_sine_drive2.5`):

| curve | H2 | H3 | H4 | H5 | H7 | H9 |
|---|---|---|---|---|---|---|
| tanh | — | −13.7 | — | −24.4 | −34.8 | −45.1 |
| cubic (x − x³/3) | — | −10.7 | — | −17.6 | −24.8 | −34.2 |
| atan | — | −16.3 | — | −27.5 | −37.2 | −46.2 |
| diode pair (asinh) | — | −21.3 | — | −34.7 | −45.9 | −55.9 |
| asymmetric tanh (bias 0.35) | −18.8 | −14.4 | −25.0 | −26.5 | −38.9 | −52.7 |
| hard clip | — | −11.6 | — | −20.8 | −36.1 | −36.8 |
| sine fold | — | −7.2 | — | −28.1 | −56.1 | −89.0 |
| Helios's LUT tanh (flat past 2) | — | −13.3 | — | −24.7 | −35.0 | −43.2 |

("—" means below −199 dB: exactly zero by symmetry.)

The curves differ most in how fast the high orders fall:

- The hard clip's corner and the cubic's corner at ±1 keep high orders strong. They are the brightest and the most prone to aliasing.
- asinh (the diode pair's static curve with a series resistor) is the gentlest: it keeps growing, like a logarithm.
- Helios's table stops at |x| = 2 and stays flat beyond it, a small corner. It adds a little at H9 (−43.2 against −45.1 dB).

![transfer functions](nonlinear/fig/transfer.svg)

### 1.3 The implicit sub-oscillator

For a just interval f₂/f₁ = p/q (in lowest terms), every product mf₁ ± kf₂ is a multiple of **f₀ = f₁/q**, the interval's virtual fundamental. The ear already infers this fundamental (residue pitch). The nonlinearity makes it physically present. Which order reaches it first:

| interval | f₂ − f₁ (2nd order) | 2f₁ − f₂ (3rd order) | lowest odd-order product at f₀ |
|---|---|---|---|
| fifth 3:2 | f₁/2 | **f₁/2** | 3rd |
| fourth 4:3 | f₁/3 | 2f₁/3 | 5th (3f₁ − 2f₂) |
| major third 5:4 | f₁/4 | 3f₁/4 | 7th |
| minor third 6:5 | f₁/5 | 4f₁/5 | 9th |

So a symmetric curve can make a strong sub only for the fifth. For narrower intervals it needs ever higher orders, which are weak at moderate drive. An asymmetric curve reaches f₀ at order 2 for every superparticular ratio.

Measured with two sines (difference tone relative to f₁; `sub_vs_drive`, figure below):

- **Major third 5:4:** tanh needs drive ×6 to reach −26.5 dB. The asymmetric curve gives −17.7 dB already at ×1.
- **Minor third 6:5:** tanh is at −93.9 dB at ×1 (effectively absent). The asymmetric curve is at −17.7 dB.

![difference tone against drive](nonlinear/fig/sub_vs_drive.svg)

**An implicit suboscillator:** yes, under these conditions:

- asymmetric drive;
- intervals of a fifth or narrower, played paraphonically;
- the sub's pitch is the chord's virtual root, not a fixed octave below.

With two saws, the strongest component below f₁ measured (`table_saw`):

| interval | tanh (symmetric) | asymmetric tanh |
|---|---|---|
| fifth 3:2 | 55 Hz (f₁/2) | 55 Hz (f₁/2) |
| fourth 4:3 | 73.5 Hz (2f₁/3) | **36.5 Hz (f₁/3)** |
| major third 5:4 | 82.5 Hz (3f₁/4) | **27.5 Hz (f₁/4)** |
| minor third 6:5 | 88 Hz (4f₁/5) | **22 Hz (f₁/5)** |
| harmonic 7th 7:4 | 27.5 Hz (f₁/4) | 82.5 Hz |
| tritone ET | 64.5 Hz | 45.5 Hz |

Below about 30 Hz the "sub" is felt more than heard, and a 70 Hz high-pass such as the echo's removes it. The musically strongest cases are the fifth and the fourth, then the major third in a low register.

### 1.4 Just and equal temperament

In ET the products no longer share a grid:

- **Fifth:** f₂ − f₁ = 54.81 Hz and 2f₁ − f₂ = 55.19 Hz for f₁ = 110 Hz. Two components 0.38 Hz apart: the sub **beats slowly**.
- **Major third:** the ET third is 14 cents sharp of 5:4. Its products scatter around f₁/4 and 3f₁/4, so the chord gains low roughness that the just third does not have.

Sethares's roughness model (an indicator, not a listening test; `table_saw`, tanh at drive 2.5, level-matched):

| interval | clean | tanh | asymmetric |
|---|---|---|---|
| M3 just | 0.124 | 0.174 | 0.191 |
| M3 ET | 0.133 | 0.191 | 0.234 |
| 5th just | 0.088 | 0.107 | 0.112 |
| 5th ET | 0.103 | 0.125 | 0.138 |

The nonlinearity *amplifies* the difference between just and ET intervals. A synth with strong shared saturation rewards just tuning, or a tuning offset on OSC2. Helios's DETUNE already gives that offset.

### 1.5 Phase

For locked ratios (an octave, a just fifth), several products fall on one frequency, and their sum depends on the oscillators' relative phase.

- Measured on an octave of two sines, the 2f₁ component's share of the power as OSC2's phase sweeps one cycle (`octave_phase`):
  - clean: constant (−3.01 dB);
  - tanh: 0.3 dB of variation;
  - asymmetric: 1.0 dB.
- In the fifth's sub against drive (§1.3), the interference is several dB.
- Free-running oscillators sweep through these phases continuously at the detune frequency, so a **static drive setting produces timbral motion by itself**. Helios's VINTAGE (a slow random walk on each oscillator) feeds this mechanism.

![octave phase](nonlinear/fig/octave_phase.svg)

### 1.6 Intervals and waveforms (summary)

Mean over the 15 intervals tested, drive 2.5 (`table_waves`): new partials and difference tones below f₁, in dB of the total power; roughness added over clean.

| wave | tanh: new / sub / Δrough | asymmetric: new / sub / Δrough | hard clip: new / sub |
|---|---|---|---|
| sine | −13.1 / −32.5 / +0.032 | −12.2 / −33.0 / +0.041 | −11.3 / −24.8 |
| triangle | −19.9 / −34.4 / +0.030 | −13.9 / −34.0 / +0.038 | −14.6 / −25.8 |
| saw | −18.6 / −42.6 / +0.036 | −17.1 / −32.1 / +0.059 | −17.3 / −37.7 |
| square | −28.9 / −60.1 / +0.014 | −14.4 / −27.0 / +0.046 | −26.6 / −55.7 |
| pulse 25 % | −27.9 / −56.9 / +0.026 | −17.7 / −28.4 / +0.074 | −25.6 / −52.7 |

- **Square waves resist symmetric curves.** A square is already "clipped", so tanh barely changes it (−28.9 dB of new partials). An asymmetric curve breaks its symmetry and makes 15–30 dB more IM.
- **Pulse width is an IM control.** A narrow pulse with an asymmetric curve is the roughest combination measured.
- **Sines and triangles make the cleanest, most "Tartini-like" difference tones.** A soft wave with an asymmetric drive is a sub generator without much grit.

---

## 2. Analog references (what is documented, and how well)

Only what a source supports is stated. "Not found" means the searches here did not find it, not that it is absent.

| instrument | documented nonlinearity | evidence |
|---|---|---|
| **Dreadbox Erebus** (reissue, V1/V2) | A 2-pole 12 dB/oct "pre-fed resonating" low-pass. Adding resonance raises the output level a lot: the resonance drives what follows. | Owner's manual [1] |
| **Erebus V3** | 2-pole state-variable, LP and HP. | V3 manual [2] |
| Erebus or Nyx mixer overdrive | **Not found.** Nyx V2's mixer allows "some negative amount"; nothing about overdrive. | Nyx manual [3] |
| **Moog Grandmother** | The mixer distorts slightly from about 1 o'clock, more with level, for OSC2 and noise alike. Mixer DC-coupled. A review attributes this to Moog's CP3 mixer and asymmetric clipping. | Manual (German edition) [4]; review [5] |
| **Moog Matriarch** | A CP3-based mixer that overdrives at higher levels. Oscillator levels set how hard the filter is driven. One user report: hard clipping, clean only below about 30 % with four voices. | Reviews and guides [6]; Moog forum [7] |
| **Minimoog** | An overload light on the mixer. The "feedback trick" (an output into the external input) gives pre-filter overload plus a feedback loop. Users describe it "fracturing into sub-harmonics". | Moog forum and Sweetwater [8] (user reports, not official documentation) |
| **ARP Odyssey** | 4023: 2-pole OTA-based. 4035: 4-pole transistor ladder (Moog-type). 4075 after the dispute. | Wikipedia, till.com, GForce [9] |
| **Korg MS-20** | Korg35 Sallen-Key with diodes in the resonance feedback. The loop gain falls as the diodes conduct, which limits the oscillation to about 2 Vpp. Asymmetric clipping in the feedback path. | Stinchcombe's study [10]; synth-diy [11]; model notes [12] |
| **Transistor ladder** (Moog) | Differential pairs: each stage's transfer is tanh-shaped. | Huovilainen, DAFx 2004 [13]; Levien [14] |
| **Sequential Pro 2** | **Not verified**: its manual's distortion and filter descriptions were not found. | — |

Two families emerge:

1. **Mixer / filter-input overload** (Moog CP3 mixers, the Minimoog overload, the ladder's input pair). Shared, pre-filter, often asymmetric: architecture A/E. This is the documented source of the "Moog mixer" sound and the one that makes IM between oscillators.
2. **Nonlinear resonance** (MS-20 diodes, the ladder's loop tanh, OTA filters). The resonance compresses and distorts. It is level-dependent, but it does little to the oscillators' interval, because the filter has already attenuated their upper partials.

Architecture C in §5 measures the difference.

---

## 3. Digital curves compared

Costs are host instructions per sample for the fixed-point sketches in `bench.c`, after the loop's own cost is taken out. Two saws at drive ×1.5.

| algorithm | math | harmonics | IM | musical behaviour | cost | aliasing | embedded fit |
|---|---|---|---|---|---|---|---|
| tanh (Helios's 257-entry table) | odd, bounded, smooth | odd, falling ~11 dB a step | odd orders | the reference: warm, compresses | 19 | high at high pitch (−20.5 dB, §4.4) | ✔ already there |
| cubic x − x³/3 | odd polynomial, corner at ±1 | strong H3, slow fall | strong 3rd order | gritty, loud products | 7 | bounded order inside ±1; the corner aliases | ✔ cheapest |
| atan | odd, unbounded-ish | gentler than tanh | less | soft | table, as tanh | lower | ✔ |
| diode pair (asinh, static) | odd, logarithmic, never flat | the gentlest | least | clean even when hot | table | lowest | ✔ |
| asymmetric tanh(x + b) − tanh(b) | even + odd | H2 at −18.8 dB (b = 0.35) | 2nd-order difference tones | thick, "tube/transistor", **the sub** | 22 (+3) | as tanh, plus DC | ✔ needs a DC blocker |
| hard clip | piecewise | strong high orders | strong | harsh, buzzy | 2 | the worst | ✗ alone |
| sine fold | periodic | non-monotonic in drive | complex, jumping | metallic, West-Coast | table | very high | experimental only |
| dynamic (sag, bias follows the level) | curve + follower | level-dependent H2 | level-dependent | breathes; attack differs from sustain | 66 per sample (≈ 25 if the follower runs per block) | as its curve | ✔ per block |
| hysteresis (Jiles–Atherton and similar) | curve with memory | even and odd, frequency-dependent | yes | "tape", smearing | ≫ 100 (an implicit solver) | needs oversampling | ✗ for this chip |
| nonlinear feedback (Minimoog trick) | the curve inside a loop | grows without bound until the curve limits it | strong, unstable near the edge | screams, sub-harmonic "fracture" | ~10 + a delay | as its curve | experimental, with a DC-blocking high-pass in the loop |
| ADAA1 on tanh | (F(xₙ) − F(xₙ₋₁)) / (xₙ − xₙ₋₁), F = log cosh | as tanh, a little low-pass (half-sample delay) | as tanh | as tanh | 40 (+21) | ≈10 dB lower | ✔ with a 32-bit divide (§8) |
| 2× oversampling (23-tap half-band) | the curve at 88.2 kHz | as the curve | as the curve | as the curve | 210 (+191) | ≈14 dB lower | marginal: as costly as the echo |

**More distortion is not more music.** The hard clip and the fold give the most new partials, but these are high-order products that alias and sound "digital". The asymmetric tanh gives fewer, lower-order products, and they are the ones that make the sub and the warmth. The cubic is the most efficient way to get 3rd-order IM per instruction, but its corner needs care.

---

## 4. Experiments

All comparisons are level-matched (equal RMS) before analysis. The audio examples are all at −18 dBFS RMS, so a difference in loudness cannot pass for a difference in character. The oscillators are additive, band-limited by construction: every new partial comes from the stage under test.

**Metrics:**

- **new:** the power share of partials that neither oscillator has;
- **sub:** the share of that below f₁;
- **sub peak:** the strongest component there, relative to the strongest partial;
- **roughness:** Sethares 1993 over the spectral peaks;
- **centroid:** in Hz;
- **crest:** peak/RMS.

Not measured: perceived loudness (K-weighting) and listening tests. These remain to be done by ear with the WAVs.

### 4.1 Architectures (two saws, ET fifth at 110 Hz, cutoff 900 Hz, drive ×3; `architectures`)

| | new | sub | sub peak | rough | centroid | crest |
|---|---|---|---|---|---|---|
| clean | −93.9 | −119 | — | 0.07 | 220 | 7.9 |
| **A** shared, before the filter | −13.7 | −37.0 | −32.9 @ 55 Hz | 0.08 | 218 | 4.6 |
| **B** per oscillator | −54.9 | −64.0 | −64.2 | 0.06 | 196 | 7.1 |
| **C** nonlinear ladder alone | −20.7 | −40.2 | −37.2 | 0.08 | 259 | 7.3 |
| **D** after the filter | −15.0 | −35.6 | −31.8 | 0.08 | 223 | 3.8 |
| **E** hybrid (A + C) | −13.0 | −33.3 | −28.1 | 0.09 | 278 | 6.9 |
| **E, asymmetric** | **−11.3** | **−26.5** | **−21.6** | 0.09 | 270 | 8.2 |
| one strong (×6, A) | −8.8 | −40.0 | −35.5 | 0.08 | 228 | **2.9** |
| three subtle (×1.8, ladder, ×1.8) | −16.8 | −36.2 | −31.1 | 0.08 | 291 | **7.3** |

- **B is nearly clean.** It changes the brightness (the centroid falls: tanh compresses each saw's peak) but adds almost no new frequency. To an ear it is "fatter oscillators", not "interaction".
- **A and D both intermodulate**, but D works on the filtered signal. Its products are fewer in the highs and its crest factor collapses (3.8 dB): D sounds like an amp, not a synth voice.
- **C, the ladder's own tanh, intermodulates less than A** (−20.7 dB), and its products sit near the cutoff and in the resonance (the centroid rises). This confirms §2: a nonlinear filter colours the resonance, while a nonlinear mixer makes the chord interact.
- **E keeps both effects. With a bias it has the strongest sub and the highest crest factor of the driven versions**: rich without being squashed.
- **One strong against three subtle:** the strong stage makes more products but loses dynamics (2.9 dB crest) and sub. The chain of mild stages keeps the transients and puts more energy where it is musical.

![waveforms](nonlinear/fig/arch_waveforms.svg)
![spectra](nonlinear/fig/arch_spectra.svg)

Audio: `build/research/arch-{clean,A,B,C,D,E,E-asym,one-strong,three-subtle}.wav`.

### 4.2 A glide from unison to the octave

OSC2 glides from unison to an octave over 10 s (two saws, drive ×3, filter at 1.5 kHz). Each spectrogram uses a log frequency axis from 20 Hz to 2 kHz.

| clean | B per oscillator | A shared | A asymmetric |
|---|---|---|---|
| ![](nonlinear/fig/glide_clean.png) | ![](nonlinear/fig/glide_B-per-osc.png) | ![](nonlinear/fig/glide_A-shared.png) | ![](nonlinear/fig/glide_A-asym.png) |

Clean and B show only the two harmonic series. A and A-asym show the difference tones fanning out below the fundamental and crossing it: the interval made audible as motion. Audio: `build/research/glide-*.wav`.

### 4.3 Static against dynamic bias

A decaying sine (110 Hz, drive 3 at the peak), even harmonics' share of the harmonic power per 10 ms (`dynamic_even_share_db`):

- **static bias 0.35:** −5.7 dB at the attack, −0.9 dB in the tail. As the level falls, the 2nd order dominates more: the timbre *changes over the note*, getting "woollier" as it decays.
- **dynamic bias** (rises with a fast follower) **plus sag** (gain falls with a slow one): −4.6 → −1.5 dB. **More constant** over the note, with a faster settling at the attack.

The analog-inspired dynamics are measurable, but their effect at these settings is small (≈1–4 dB on the even share). They are worth having where they are cheap (per block), and only as one macro (SAG), not as several knobs.

![dynamic bias](nonlinear/fig/dynamic_bias.svg)

### 4.4 Aliasing (saw at 1661 Hz, G♯6, drive ×4 into tanh; `aliasing_saw_1661Hz_drive4`)

| method | aliasing, all | below 5 kHz | host cost (fixed point) |
|---|---|---|---|
| naive tanh | −20.8 dB | −29.0 dB | 19 |
| Helios's LUT, naive | −20.5 | −28.6 | 19 |
| hard clip, naive | −19.8 | −27.6 | 2 |
| ADAA1 | −31.3 | −41.7 | 40 |
| 2× oversampling | −35.0 | −43.7 | 210 |
| 2× + ADAA1 | −40.2 | **−54.5** | ≈230 |
| 4× / 8× oversampling | −41.2 / −41.2 | −52.5 / −52.6 | ≫ 300 |

The 8× figure equals the 4× one because the band-limited saw's own partials near Nyquist then dominate the measurement. 4× is the practical ceiling of this test.

At bass and middle pitches (where Helios's paraphonic chords live) the aliases fall mostly above the band the ladder passes, so the problem is mainly in high leads with DRIVE up. **ADAA1 removes about half the aliasing in dB for 21 instructions.** It is the right first step. Oversampling is for an "HQ" option, if a device measurement shows the room.

![aliasing](nonlinear/fig/aliasing.svg)

### 4.5 Cost (fixed point, `bench.c`, callgrind on the host)

| stage | instructions per sample |
|---|---|
| Helios's tanh (`softclip`) | 19 |
| cubic soft clip | 7 |
| asymmetric tanh (bias as a block constant) | 22 |
| tanh + ADAA1 (log-cosh table, 32-bit divide) | 40 |
| 2× oversampled tanh (23-tap half-band) | 210 |
| sag + dynamic bias, per sample | 66 |
| asymmetric + a second subtle stage | 39 |

For scale, from Helios's own measurements:

- the voice: 260–320 instructions per sample;
- the echo: about 220;
- the whole `app_audio` grew from ~290 (phase 1) to over 400 with the effects.

The chip's ISA is not x86, so take these as ratios, not absolute times. Before shipping anything heavy, check GLOBAL's AUDIO reading on the device (target < 2900 µs of 5800).

---

## 5. Signal architectures

| | chain | what it does | verdict |
|---|---|---|---|
| A | osc → mix → **f** → VCF → VCA | IM between oscillators, filtered afterwards: the products are shaped by the cutoff like the oscillators | the core of "interaction" |
| B | osc → **f** each → mix → VCF → VCA | harmonics only, no new frequencies for saws and squares | "fatter oscillators", not interaction; useful as the INTERACTION = 0 end |
| C | osc → mix → **nonlinear VCF** → VCA | the resonance compresses and growls; IM mostly near the cutoff | Helios has it (ladder tanh, SVF state clip) |
| D | osc → mix → VCF → **f** → VCA | IM on the filtered signal, crest factor collapses | an amp's sound; already present mildly (`sat_knee`) |
| E | osc → mix → **f** → **nonlinear VCF** → VCA | both; the richest per unit of drive | **Helios today**, without bias or ADAA |

Mathematically, A and E differ from D in *where the products are filtered*:

- **A/E:** the filter shapes the products with the same curve as the oscillators, so the IM is bright when the filter is open and disappears when it closes. Closing the filter "cleans" the voice, which is the analog behaviour.
- **D:** the products are generated after the filter, so a closed filter still distorts. Its products are made from fewer partials, so they are low but very present.

**Multiple subtle stages** (§4.1) give more musically placed energy than one strong stage at equal or lower total IM, and preserve dynamics. Helios already has three: DRIVE, the ladder loop and the knee. The recommendation is to give them a shared character (bias) rather than add more stages.

---

## 6. Dynamics: useful, and not

| mechanism | effect | useful? |
|---|---|---|
| **Level** (inherent) | products grow ~n·dB per dB of drive | yes, free: put the envelope or velocity on DRIVE |
| **Oscillator balance** (MIX) | IM is strongest when both oscillators are at similar levels: the cross term 2ab is largest when a ≈ b | yes, free: MIX already becomes an "interaction" control under drive |
| **Phase** (free running) | slow motion on locked intervals | yes, free with VINTAGE |
| **Sag** (gain falls with a slow follower) | compression with recovery: a bloom after the attack | yes, per block, cheap |
| **Dynamic bias** (bias follows level) | even orders track the level; timbre more constant over a note (§4.3) | moderate; fold it into SAG |
| **Envelope or velocity on bias** | attack thicker than sustain, or the reverse | yes, cheap (per block); an articulation |
| **LFO on bias** | the sub and the even orders pulse | yes, a nice "breathing" sub; one routing |
| **Resonance-dependent drive** | Helios's ladder already raises its input with the resonance (1 + k/2) | already there |
| **Number of notes** | one key: both oscillators in unison, little IM; two keys: IM appears. Paraphony makes the interaction **depend on the playing**: a key added *is* a modulation | free, the defining property here |
| **Slew-rate limit** | a frequency-dependent distortion, hits the highs | low value: the filter removes them anyway |
| **Capacitor charge / recovery** | memory, "pumping" | covered by sag |
| **Frequency-dependent saturation** (a tilt before the curve, the inverse after) | the lows or the highs drive harder | moderate: a TONE macro, see §7 |
| **Hysteresis** | memory, smear | not for this chip (cost, aliasing) |

---

## 7. Parameters

The full set from the brief, and what each costs in controls:

| parameter | does | keep? |
|---|---|---|
| Drive | gain into the shared curve | **yes**: Helios has it (DRIVE, ×1–16) |
| Bias | asymmetry: even orders, the f₂ − f₁ sub | **yes**: the single most valuable addition |
| Character | curve selection or morph (tanh → asinh → cubic → fold) | partly: bias already changes the character most; a morph adds little and costs a table per curve |
| Interaction | crossfade B ↔ A: per-oscillator ↔ shared | **yes**: the one control that is specific to paraphony; harmonics stay, IM fades in |
| Sag | level-follower on gain and bias | **yes**, as one macro |
| Feedback | output → mixer | experimental only (stability, aliasing) |
| Tone | a pre-emphasis tilt into the curve (and de-emphasis after) | optional: overlaps the filter |
| Mix | dry/wet | no: the VCF after the curve is the "mix"; a dry path re-introduces the clean sum and cancels the point |

**Four macros**, fitting K1–K4 of one page (CHARACTER's K4 is free, or a new page):

1. **DRIVE:** as now.
2. **BIAS:** 0 = symmetric (today's sound), up = even orders and the sub. Internally, the bias b = 0…0.6 with a DC blocker after the curve and gain compensation by tanh'(b).
3. **INTERACTION:** 0 = f(a) + f(b) (harmonics only), 1 = f(a + b) (today's), so the current sound is at 1. Implementation: y = (1−i)·(f(ga) + f(gb)) + i·f(g(a + b)), level-matched by the ratio of their RMS (a per-block estimate) or by a fixed table measured offline.
4. **SAG:** 0 = static, up = gain sag + dynamic bias from one per-block follower (attack ~2 ms, release ~60 ms for bias; ~150 ms for gain).

Ranges that measured well:

- DRIVE ×1–6: beyond ×6 the crest factor collapses below 3 dB (§4.1);
- BIAS 0–0.5: above it the DC and H2 dominate and the curve turns one-sided;
- SAG: up to a third of the gain.

---

## 8. Implementation notes for Helios's chip

The constraints (docs/RULES.md): no FPU, no 64-bit division, 44.1 kHz, control blocks of 16 frames, the audio ISR.

- **ADAA1 in 32 bits.** |F(x) − F(x₀)| ≤ |x − x₀| because |tanh| ≤ 1. Shift both down until |x − x₀| < 2¹⁶ and the quotient (ΔF·2¹⁵)/Δx fits a 32-bit divide (`bench.c`, `tanh_adaa`). Below |Δx| = 64 (Q15), use tanh at the midpoint. F = log cosh comes from a second 257-entry table, linear past |x| = 2 (log cosh x → |x| − ln 2). The half-sample delay is harmless before a filter. Measured: unity gain at low level (+0.005 dB).
- **The LUT's range.** Helios's table ends at |x| = 2, where tanh = 0.964, and stays flat beyond, a small corner. With ADAA the antiderivative must continue (slope tanh(2)). Without ADAA, extending the table to 4 (or using 1 − 2e^(−2x) above 2) removes the corner at no cost.
- **Bias and DC.** y = tanh(gx + b) − tanh(b), with tanh(b) a per-block constant. Then a one-pole DC blocker, y = x − x₋₁ + R·y₋₁, R = 1 − 2π·10/44100 ≈ 32721/32768 in Q15. The DC blocker must come *before* the ladder: DC in the ladder shifts its loop's operating point and the resonance's symmetry. That might be a feature, but should be a choice.
- **Gain compensation.** Divide by tanh'(b) = 1 − tanh²(b) (per block) so the small-signal gain stays 1 whatever BIAS is. Then BIAS changes the colour, not the level.
- **INTERACTION.** Two more curve evaluations (f(ga), f(gb)), about +40 a sample. Smooth i per block, as `cut_sm` does.
- **Sag/bias follower per block.** The peak |x| of the block, a one-pole in Q15; it updates b and g once per 16 frames (Helios's convention for everything slow). About +2 a sample on average.
- **Parameter smoothing.** Ramp DRIVE's and BIAS's block values linearly across the 16 frames, as the amp does (`amp0` → `amp1`). An unsmoothed bias step is a click.
- **Feedback stability** (experimental only). A loop gain above 1 is bounded by the curve, but a DC-coupled loop can latch to a rail. Put a high-pass (~20 Hz) and a delay of at least one sample in the loop, and limit the loop gain to < 1.5.
- **Numerical range.** Helios's mixer sum reaches ±46600 for two saws at MIX 64 (`cv_lvl*`). With DRIVE ×16 that is ±745600 before `sat_in`'s scaling, within 32 bits, as it is now.

Reference code: `bench.c` contains `softclip` (Helios's), `cubic`, `asym`, `tanh_adaa` (32-bit), `os2_tanh` (23-tap half-band, ring buffers) and `sag_bias`. These are sketches to be ported into `helios_dsp.h` after review, not drop-in code.

---

## 9. Paraphony against nonlinearity

| property | paraphony (shared filter and VCA) | nonlinearity (shared curve) |
|---|---|---|
| shared envelope: the second key does not retrigger | ✔ | — |
| one cutoff colours both notes | ✔ | — |
| new frequencies (sum, difference, cubic tones) | ✗ | ✔ |
| the "sub" at the interval's root | ✗ | ✔ (asymmetric, ≤ fifth) |
| timbre depends on the interval played | weakly (key tracking) | **strongly** |
| timbre moves with the oscillators' phase | ✗ | ✔ |
| playing one key against two changes the timbre | only the pitch | **IM appears** |

Paraphony provides the *condition*: two pitches into one signal path. The nonlinearity provides the *interaction*. A polyphonic synth with per-voice saturation (B) cannot do this, which makes it Helios's natural territory.

---

## 10. Three proposed architectures

**Minimal** (≈ +5 instructions per sample):

- BIAS on the existing `sat_in`: a per-block constant, DC blocker, gain compensation.
- Extend the tanh table's range.

It gives the f₂ − f₁ sub and even-order warmth. Aliasing stays as today. One new knob (CHARACTER's free K4).

**Balanced** (≈ +100), the recommendation:

- Minimal, plus ADAA1 on `sat_in` (−10 dB of aliasing).
- INTERACTION (B ↔ A crossfade).
- SAG: a per-block follower on gain and bias.
- Velocity (SMK-37) or the filter envelope optionally on BIAS.

Four macros: DRIVE, BIAS, INTERACTION, SAG.

**Experimental** (≈ +300–400, only if the device has room):

- Balanced, plus 2× oversampling of the drive stage and the ladder together (the ladder's tanh then aliases less too).
- A Minimoog-style feedback path (post-filter → mixer, high-passed, gain < 1.5).
- A CHARACTER morph (asinh → tanh → cubic → fold).
- LFO → BIAS routing.

This is where self-oscillating, sub-harmonic "fracture" sounds live. It needs a device CPU measurement first.

### Roadmap (priority order)

1. Minimal: BIAS, DC blocker, table range. Measure on the device; listen to fifths, fourths and thirds with saws and pulses.
2. ADAA1 on `sat_in`. Check the aliasing on high leads with DRIVE up against the host numbers here.
3. INTERACTION. Decide by ear whether its 0 end (B) is useful or whether a fixed 1 is enough.
4. SAG.
5. A device CPU check; then decide on 2× oversampling (Experimental) or stop.
6. Optional: modulation routings (velocity or envelope → BIAS, LFO → BIAS).

Each step is a separate change with a test: a host spectrum check like `lab.py`'s on the firmware's own output, and the existing `tests/run_tests.sh`.

---

## 11. Reproducing

```
python docs/research/nonlinear/lab.py          # ~2 min: figures, results.json, build/research/*.wav
cc -O2 -o build/research/nl_bench docs/research/nonlinear/bench.c -lm
build/research/nl_bench -1                     # the oversampler's and ADAA's unity gain
valgrind --tool=callgrind --callgrind-out-file=/dev/null build/research/nl_bench <0..7>   # cost per variant
```

**Limits of this study:**

- The models are floating point; Helios's code is fixed point. Only the cost sketches are fixed point.
- The roughness model is an indicator.
- Loudness was matched by RMS, not by a perceptual weighting.
- No listening tests yet.
- The analog survey is limited to sources found here (§2).

---

## References

1. Dreadbox, *Erebus Reissue Owner's Manual*. https://cdn.shopify.com/s/files/1/0527/2557/9960/files/Erebus-Reissue-Owners-Manual.pdf
2. Dreadbox, *Erebus V3 Owner's Manual*. https://analoguehaven.com/dreadbox/erebus-v3/manual.pdf
3. Dreadbox, *Nyx V2 User Manual*. https://manualmachine.com/dreadbox/nyxv2/2547347-user-manual
4. Moog, *Grandmother* manual (German edition). https://www.manualslib.de/manual/728936/Moog-Grandmother.html
5. Moog, *Grandmother* owner's manual (English). https://analoguehaven.com/moog-music/grandmother/manual.pdf ; the CP3 / asymmetric-clipping attribution is a review's, quoted in search results and not checked against the original.
6. CDM, *Deep dive: master the Moog Matriarch*. https://cdm.link/2020/10/deep-dive-master-the-moog-matriarch/ ; Perfect Circuit, *Matriarch tips*. https://www.perfectcircuit.com/signal/matriarch-tips-tricks
7. Moog forum, *Matriarch – Clipping*. https://forum.moogmusic.com/viewtopic.php?p=179906
8. Moog forum, *Minimoog Model D overdrive trick*. https://forum.moogmusic.com/t/minimoog-model-d-overdrive-trick/9412 ; Sweetwater, *Feedback loop trick for Minimoogs*. https://www.sweetwater.com/insync/feedback-loop-trick-for-minimoogs/
9. *ARP Odyssey*, Wikipedia. https://en.wikipedia.org/wiki/ARP_Odyssey ; Till, *ARP 4023/4035/4075*. https://till.com/arptech/40235/index.html ; GForce, *ARP Odyssey*. https://www.gforcesoftware.com/blog/arp-odyssey
10. T. Stinchcombe, *A study of the Korg MS10 & MS20 filters*. timstinchcombe.co.uk/synth/MS20_study.pdf (via https://www.matrixsynth.com/2006/08/korg-ms20-filter-korg35.html)
11. synth-diy mailing list, 2001-10. https://synth-diy.org/pipermail/synth-diy/2001-October/043990.html
12. Brainmodular, *Audio Filter Korg MS-20*. https://www.brainmodular.com/manuals/hh7/en/modules/audio/filters/audio-filter-korg-ms20
13. A. Huovilainen, "Non-linear digital implementation of the Moog ladder filter", DAFx-04. https://dafx.de/paper-archive/2004/P_061.PDF
14. R. Levien, notes on the ladder filter. https://levien.com/ladder.pdf
15. J. D. Parker, V. Zavalishin, E. Le Bivic, "Reducing the aliasing of nonlinear waveshaping using continuous-time convolution", DAFx-16. https://dafx.de/paper-archive/details/vem_XXF5qBbfiWOH2RVVAA ; tutorial: https://ccrma.stanford.edu/~jatin/Notebooks/adaa.html
16. S. Bilbao, F. Esqueda, J. D. Parker, V. Välimäki, "Antiderivative antialiasing for memoryless nonlinearities", IEEE SPL 2017. https://core.ac.uk/download/322479137.pdf
17. W. A. Sethares, "Local consonance and the relationship between timbre and scale", JASA 94(3), 1993 (the roughness model).
18. A. Simper, *Linear trapezoidal integrated SVF* (Cytomic technical papers): the SVF model used in `lab.py` and in Helios.
