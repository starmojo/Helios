# Voice

Helios targets the sound and playing response of a two-oscillator Dreadbox Erebus. The working reference is the Erebus Reissue. Its defining features are independent oscillator pitch, two-note paraphony, a resonant low-pass filter, hard sync, and a lo-fi echo. [Dreadbox Erebus Reissue](https://dreadbox-fx.com/erebus-re/) · [Erebus Reissue owner's manual](https://files.kraftmusic.com/media/ownersmanual/Dreadbox_Erebus_Owners_Manual.pdf)

## Signal path

**OSC1 + OSC2 (+ noise) → blend → drive → filter → soft knee → amplifier → chorus → phaser → tremolo → echo → hall → output**

One voice. The filter, the amplifier and their envelopes are shared by both oscillators; that is what makes the instrument paraphonic rather than polyphonic.

## Character

Helios is an Erebus: the voice must be **fat** on its own and **cut through a mix** when asked to.

- Fat: both oscillators at full level with headroom, never a normalised thin sum; each oscillator drifts on its own and has its own small tuning offset, so a unison or an interval beats as two analog oscillators would; a drive stage before the filter; the filter saturates (a tanh in the ladder's loop, a soft band-pass state in the SVF) and keeps its bass as the resonance rises.
- In a mix: drive and the soft output stage add upper harmonics instead of clipping; the factory sound peaks near −3 dBFS with no clipped samples, and the level does not drop when a second key joins (`tests/phrase_check.py`).

## Note assignment

- One held key: both oscillators follow it, each at its own footage and detune.
- Two or more held keys (paraphonic legato): OSC1 follows the lowest held key, OSC2 the highest. Releasing either key moves that oscillator to the next lowest or highest key still held.
- The envelopes start on the first key and release after the last key is lifted. A new key while others are held does not retrigger them (legato).
- Keys, USB MIDI and TRS MIDI share one held-note stack. Sustain (CC 64) and HOLD keep released notes in the stack.
- Glide applies to each oscillator's own target, so a paraphonic interval glides as two lines. Footage and detune are offsets applied on top of the gliding base pitch, so a new note never dips. A glide starts from where the oscillator is, also after a release.
- All notes off empties the stack in order with the other note events: a key struck after it still plays.
- Key tracking follows the middle of the two oscillators' gliding pitches.

Implemented in `firmware/src/helios_notes.h` (the stack, a ring from the main loop to the audio ISR, which owns the stack) and `helios_voice.h`; tested by `tests/notes_test.c`.

## Oscillators

PolyBLEP saw and pulse (OberVave's), each oscillator OFF, SAW, PULSE or BOTH (saw + pulse). One pulse width for both (WIDTH, EDIT). Footage 32′ 16′ 8′ 4′ on PRESETS (OSC1) and ALGORITHM (OSC2). OSC2: DETUNE ±50 cents (CHARACTER), hard sync to OSC1 (SEQ), the noise on its side of the mix. X-MOD: OSC2 modulates OSC1's frequency (linear FM). VINTAGE: each oscillator's slow drift and fixed offset, and a small cutoff offset. BLEND: 0 OSC1 alone, 64 both at full level, 127 OSC2 alone. HOME's PITCH bends both by up to ±12 semitones (64 steps, eased over ~45 ms), added to MIDI's bend and the SMK-37's wheel; it is not part of a preset.

## Drive stage

The two oscillators meet in the drive stage, before the filter (`helios_voice.h`; the research in [nonlinear-interaction](../docs/research/nonlinear-interaction.md)). It is one curve on their sum, so it makes difference and sum tones that neither oscillator has. EDIT's third page, HARMONICS, holds its three knobs:

- **DRIVE** (×1–×16, shown with a tenth below ×10): the gain into the curve, a tanh. HeliOS's 28 is ×1.7.
- **BIAS** (0–100 %): tilts the curve off its middle, so the even orders come in, and with them f₂ − f₁, the interval's root below the chord. The tilt is set before the gain (0.5 × DRIVE's gain, at most 1.0), so a hard drive does not drown it. The curve is shifted back through 0, and its slope there is made up in full at ×1 and less as the drive squares the wave off.
- **SAG** (0–100 %): the gain sinks (up to 35 %) and the bias rises (up to 0.25) with the level at the curve's input, as a tired supply would. Two followers of the peak: fast (~1.5 ms up, ~95 ms down) for the bias, slow (~190 ms) for the gain.

The curve has first-order antiderivative anti-aliasing (ADAA, `tanh_adaa` in `helios_dsp.h`): about 10 dB less aliasing for about 20 instructions a sample. A DC blocker (~14 Hz) follows the curve, and a second one follows the knee after the filter, which bends a tilted wave unevenly and makes DC again.

There is no per-oscillator curve: the ladder's tanh and the knee after the filter are curves on the sum too, so a clean path for each oscillator would make no fewer difference tones.

`tests/harm_check.py` plays a minor third of two squares (odd harmonics only, so f₂ − f₁ can come only from a tilted curve): BIAS all the way brings f₂ − f₁ up by 20 dB or more at HeliOS's DRIVE and at ×10; DC stays under 1 % of the peak; SAG all the way still plays.

## Filter

FILTER (CHARACTER) picks the slope: 24 DB, a four-pole ladder, or 12 DB, a two-pole state-variable filter (Simper's trapezoidal SVF). Both from OberVave's `obv_dsp.h`.

- **The ladder:** four trapezoidal one-poles with the resonance fed back around all four (as the CEM3320), the feedback solved for the linear loop (zero delay), a tanh on the first stage's input. RESO sets the feedback k from 0 to 4.8; past 4 (RESO ~106) the filter self-oscillates, a tone at the cutoff that the tanh keeps round. The input goes into the loop lower as the resonance rises (1 − k/8: half at k = 4) and the output comes up by (1 + k/4) over that, so the bass stays while a loud input does not fill the tanh and drown the resonance: from RESO ~116 the filter sings over a full-level note. At RESO 0 the ladder is plain.
- **The SVF:** damping from 2 down to slightly below 0 across RESO, so it too self-oscillates at the top; its band-pass state passes a soft saturation, so the oscillation settles.
- **The cutoff:** CUTOFF, plus the filter envelope × ENV AMT (±63; FILTER MOD's K1 and HOME's K3), KEY TRK (following the middle of the two pitches), velocity (VEL CUT, SMK-37), the LFO's CUT depth and VINTAGE's offset and drift. CUTOFF and RESO are slewed over ~23 ms, so a fast turn does not zip.
- After the filter, a soft knee (linear to half scale, tanh above) and a DC blocker.

`tests/reso_check.py` plays one saw through the ladder: at RESO 127 a harmonic near the cutoff stands 12 dB or more over the saw's own slope and a quarter or more of the sound is the filter's own tone, at HeliOS's DRIVE and at ×10; at RESO 44 there is next to none.

## Envelopes and LFO

- **Envelopes:** the filter's and the amp's ADSR, RC-style curves (OberVave's), 0.5 ms to 10 s. Velocity to the level (VEL AMP) on the SMK-37; the FM-1's keys have no velocity, so its pages hide VEL CUT and VEL AMP, while a preset's values still act on MIDI notes.
- **LFO:** RATE 0.05–30 Hz; SHAPE TRI, SAW, RAMP, SQR, S+H, RND. Four destinations, each with its own depth: PITCH, CUT, PWM, AMP; TARGET picks which depth K3 edits, and opening the page picks the first one in use. The mod wheel adds vibrato.

## Effects

- **Chorus** (`helios_mod.h`, OberVave's): two taps a quarter turn apart around 12 ms, a triangle sweep, Hermite reads; RATE 0.1–5.9 Hz, DEPTH ±0.8–5.7 ms, MIX the wet (0 to a half on top of the dry). It makes the mono voice stereo.
- **Phaser** (Terracotta's): four first-order all-pass stages a side, the breaks swept on a triangle within 150 Hz–4.8 kHz, the right side a quarter of the sweep behind; RATE 0.05–30 Hz, DEPTH the sweep's width (a third to all of the range), RESO the feedback (0–0.47), MIX the blend up to (dry + all-passed) / 2.
- **Tremolo:** the level dipped by a wave, RATE 0.5–20 Hz, DEPTH to silence at 127, SHAPE SINE, SQR (a soft square) or SAW (a chop), SPREAD the right side's phase (0 a tremolo, 127 against the left: an auto-pan). The gains slew over ~0.7 ms, so a square does not click. After chorus and phaser, before the echo, so the repeats keep the pulse.
- At DEPTH 0 or MIX 0 a modulation effect does not run and the output is the dry voice bit for bit (`tests/mod_check.py`).
- **Echo** (`helios_fx.h`, OberVave's delay line rewritten): mono, up to 743 ms; the echo takes (L + R) / 2.
  - TIME moves like a BBD's clock or a tape motor: a new TIME is reached in a straight glide over one new echo's length, so the line plays at old / new times its pitch while it glides, and a self-oscillation lands an octave up at half the time.
  - In the feedback, after TONE's low-pass: a one-pole at about a fifth of the clock a 4096-stage BBD would need for the time (378 ms: ~2.2 kHz, 100 ms: ~8 kHz), then a one-pole high-pass at ~70 Hz, so each repeat is darker and a little thinner; onto the line through a tanh driven ×2 (a normal send stays clean, a thrown echo grits), cut to 11 bits towards zero (a grain that grows with each pass, and a tail that ends in exact silence).
  - The read point wanders by up to 0.15 % of the time (0.37 and 0.61 Hz, ~3 cents of wow) and flutters by 0.025 % at 6.3 Hz; it is read with a Catmull-Rom cubic through four samples.
  - DELAY THROW (REC held) opens the send fully and raises the feedback towards the throw's own (0.6–2.0, default ~1.7; past ~1.1 the loop self-oscillates, held by its tanh) by a quarter a repeat, as a pedal's knob turned up, and puts a tape's hiss (~−42 dBFS) on the line, so the loop howls even with nothing played; it falls back over ~6 ms on release, the stored values untouched.
  - `tests/echo_check.py`: the repeats are mono, each quieter, darker and thinner, and the end is silent.
- **Hall** (`helios_hall.h`): Dattorro's figure-of-eight tank (from OberVave's integer port), set for warmth: moderate diffusion (0.70, 0.70, 0.60, 0.60 in, 0.70 and 0.50 in the tank), the tank's two allpasses swaying (0.61 and 0.83 Hz over a shared 0.23 Hz wander), the input band-limited to ~7 kHz, the highs damped in the loop. At 22.05 kHz with the paper's lengths × 1.4, 20 ms of pre-delay, the rumble below ~120 Hz cut. SIZE sets RT60 = 0.5 s × 2^(SIZE/30) (0.5–9.4 s, calibrated by `tests/hall_check.py`), TONE the damping (~1.2–10 kHz), MIX squared, MOTION how far the tank sways (0 still; 127 ±0.73 ms). The tail ends in exact silence. 47 kB of the pool.

## Arpeggiator

While ARP is on, the held-note stack (keys, MIDI, the pedal, HOLD) makes an arpeggio and the voice plays one of its notes at a time, both oscillators on it at their footages. ARP off, the voice takes the stack as above. The controls follow Meldream's ARP, so the two play alike.

- **MODE:** UP, DOWN, UP+DN (the top and bottom notes once), RANDOM, PLAYED (the order the keys were struck). UP, DOWN and UP+DN go by pitch.
- **RATE:** 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32 of a quarter at GLOBAL's tempo, or a MIDI clock's when one leads. Default 1/16.
- **OCTAVES:** 1–4: the held notes, then the same an octave up, and so on (above note 127, an octave down).
- **GATE:** 1–100 % of a step. Under 100 the voice's gate closes before the next step, so every step strikes the envelopes again; 100 ties the steps (legato, the glides apply). Default 50 %.
- **Timing:** the first key starts the arpeggio at once, from its first note; the steps follow every step's length after it. While a master's transport runs (MIDI START), the steps fall on its 24-a-quarter ticks instead; a grid step less than half a step after the last is skipped, so a key struck just before the beat does not flam. The step is checked once a control block (16 frames, 0.36 ms) and its remainder carried, so it does not drift.
- **The pattern:** a new or released key changes the arpeggio at the next step; the step counter restarts only when every key is let go. All keys let go: silent at once (the release rings).
- **HOLD with ARP** keeps the whole chord ([stage UI](stage-ui.md#gestures)).
- The arpeggio's notes are not sent over MIDI; the keys still are.
- MODE, RATE, OCTAVES and GATE are settings (kept in flash), not part of a preset; ARP on is not kept.

Implemented in `firmware/src/helios_arp.h` (pure C, run by `cv_block` in the audio ISR) with the tempo and the grid from `helios.c`; tested by `tests/notes_test.c` and `tests/arp_check.py`.

## Parameters

| Block | Parameters |
| --- | --- |
| OSC1 | Wave (off, saw, pulse, both), pulse width, footage 32′ 16′ 8′ 4′, glide |
| OSC2 | Wave, footage, detune ±50 cents, glide, hard sync to OSC1, X-MOD into OSC1 |
| Mixer | Blend, noise, VINTAGE |
| Drive (HARMONICS) | Drive ×1–×16, bias, sag |
| Filter | Slope (24 / 12 dB), cutoff, resonance, envelope amount (±63), key tracking, velocity (SMK-37) |
| Filter envelope | Attack, decay, sustain, release |
| Amp envelope | Attack, decay, sustain, release, velocity (SMK-37) |
| LFO | Rate, shape (TRI, SAW, RAMP, SQR, S+H, RND), a depth each to pitch, cutoff, pulse width, level |
| Modulation | Chorus: rate, depth, mix; phaser: rate, depth, feedback, mix; tremolo: rate, depth, shape, spread |
| Echo | Time, feedback, tone, mix |
| Hall | Size, tone, mix, motion |

A preset stores every parameter in this table ([Presets](presets.md)).

## Implementation notes

- Fixed point only: no `float`, no 64-bit division ([chip rules](../docs/RULES.md)). The audio block is 5.8 ms; voice and effects stay under half of it. GLOBAL shows the worst block of the last 2 s in µs (red over 2900).
- The engine is OberVave 3.8's: its DSP blocks (`helios_dsp.h` from `obv_dsp.h`; Helios changed the ladder's input and output gains and added the drive curve) and its voice arithmetic reduced to one voice with two pitches, two glides and two drifts. The tables are generated by `tools/gen_tables.py`.
- On the host, `app_audio` costs ~1330 x86 instructions a sample for HeliOS with two keys (`valgrind --tool=callgrind --toggle-collect='app_audio*'`). Chorus and phaser at full amount add ~365; at amount 0 they cost nothing. If the device's block time runs over half, the hall moves to the second core (`hal/fm1_cpu1.*`), as OberVave does.

## Factory sound

`HeliOS` (Terracotta's `TERRACOTTA`, renamed): saw at 8′ and square at 16′, OSC2 detuned by 8 cents, light drive, cutoff about two thirds open with moderate resonance, a short filter envelope, a quarter of echo and a little hall. `CV_HELIOS` in `helios_voice.h`: LP24, cutoff 80, resonance 44, drive 28; echo time 91 (~370 ms), feedback 50, tone 70, mix 32; hall size 75 (~2.8 s), tone 64, mix 36 (about 8 % wet).

## Validation

- Play a single note, add a second, and release either note. Check pitch assignment with one, two and three keys held, and sweep cutoff while both notes sound.
- Glide between two paraphonic intervals: each oscillator glides on its own line, with no dip at the start.
- Listen to a dry detuned bass, a hard-sync lead with a filter sweep, and a short phrase through the lo-fi echo; compare with the Erebus reference at matched output level. `python3 tests/validation.py` renders the three on the host (`build/host/val-bass.wav`, `val-sync.wav`, `val-echo.wav`); the comparison is by ear.
- On the device: GLOBAL's audio time under 2900 µs with everything on and a chord held.
