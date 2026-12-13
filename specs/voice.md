# Voice

Helios targets the sound and playing response of a two-oscillator Dreadbox Erebus. The working reference is the Erebus Reissue. Its defining features are independent oscillator pitch, two-note paraphony, a resonant low-pass filter, hard sync, and a lo-fi echo. [Dreadbox Erebus Reissue](https://dreadbox-fx.com/erebus-re/) · [Erebus Reissue owner's manual](https://files.kraftmusic.com/media/ownersmanual/Dreadbox_Erebus_Owners_Manual.pdf)

## Signal path

**OSC1 + OSC2 (+ noise) → blend → drive → filter → soft knee → amplifier → chorus → phaser → tremolo → rotary → echo → hall → output**

One voice. The filter, the amplifier and their envelopes are shared by both oscillators; that is what makes the instrument paraphonic rather than polyphonic.

## Knobs

Every knob moves the sound over its whole turn. Helios has few knobs, and each one is worth its place: an instrument where many settings change the sound a little is one to drown in. `tests/knob_check.py` plays the same phrase on HeliOS with each parameter at 0, 1, 4, 8, 16, 32, 48, 64, 96 and 127 (a few with another knob up, so they have something to act on: DECAY with SUSTAIN at 0, the filter's ATTACK with ENV AMT up, the LFO's, chorus's, phaser's and tremolo's knobs with their depth up, AIR with the hall's MIX up, BIAS with DRIVE up), and `tests/knob_meter.c` measures how far apart the renders sound: the mean difference of their third-octave band levels per 46 ms frame, in dB, the middle plus half the side (about 1 dB is the least an A/B shows, 3 dB plainly). Each knob must:

- **reach** 3 dB or more from 0 somewhere along its turn;
- not put more than 15 % of its change into the **first step**, 0 → 1 (a first step that is the whole effect leaves the rest of the turn useless);
- **spread** 10 % to 90 % of its change over 60 values or more. The envelopes' times are exempt: over most of their turn they act within one 46 ms frame (a click or a softness the band levels do not show).

A choice (a wave, a shape, the slope) has its options 1.5 dB or more apart. A knob that fails is reshaped or removed. Removed so far: the filter envelope's own release (0.3 dB under the amp's), the drive's SAG (1.2 dB), the hall's MOTION (folded into AIR), the chorus's and phaser's MIX (into AMOUNT), the tremolo's SPREAD (for HARMONIC, the author). The tremolo's SAW, once out, is back (1.9 dB from SINE and CHOP). The second glide, once out, is back as GLIDE 2 (the author: under HOLD the bass and the melody glide apart; 10.7 dB reach).

## Character

Helios is an Erebus: the voice must be **fat** on its own and **cut through a mix** when asked to.

- Fat: both oscillators at full level with headroom, never a normalised thin sum; each oscillator drifts on its own and has its own small tuning offset, so a unison or an interval beats as two analog oscillators would; a drive stage before the filter; the filter saturates (a tanh in the ladder's loop, a soft band-pass state in the SVF) and keeps its bass as the resonance rises.
- In a mix: drive and the soft output stage add upper harmonics instead of clipping; the factory sound peaks near −3 dBFS with no clipped samples, and the level does not drop when a second key joins (`tests/phrase_check.py`).

## Note assignment

- One held key: both oscillators follow it, each at its own footage and detune.
- Two or more held keys without HOLD (paraphonic legato): OSC1 follows the lowest held key, OSC2 the highest. Releasing either key moves that oscillator to the next lowest or highest key still held.
- With HOLD and no arpeggiator, OSC1's bass stays pinned and OSC2 takes the latest note other than the bass, even if it is below the bass. A latched bass or melody struck again ends when its key is released; until a new bass is struck, the remaining notes follow the rule for no HOLD. The shared envelopes remain legato. See [Stage UI](stage-ui.md#gestures).
- The envelopes start on the first key and release after the last key is lifted. A new key while others are held does not retrigger them (legato).
- Keys, USB MIDI and TRS MIDI share one held-note stack. Sustain (CC 64) and HOLD keep released notes in the stack.
- Each oscillator has its own glide, GLIDE 1 and GLIDE 2, toward its own target, so a paraphonic interval glides as two lines, each at its own time (CC 5 sets both). Footage and detune are offsets applied on top of the gliding base pitch, so a new note never dips. A glide starts from where the oscillator is, also after a release.
- All notes off empties the stack in order with the other note events: a key struck after it still plays.
- Key tracking follows the middle of the two oscillators' gliding pitches.

Implemented in `firmware/src/helios_notes.h` (the stack, a ring from the main loop to the audio ISR, which owns the stack) and `helios_voice.h`; tested by `tests/notes_test.c`.

## Oscillators

PolyBLEP saw and pulse (OberVave's), each oscillator OFF, SAW, PULSE, BOTH (saw + pulse), SINE or TRI. TRI uses integrated BLEP corrections at its corners. SUB OSC adds a sine one octave below OSC1 before the drive. It follows glide and pitch modulation before X-MOD, independently of BLEND. LEVEL 0 and OSC1 OFF mute the sub. One pulse width for both (WIDTH, EDIT). Footage 32′ 16′ 8′ 4′ on PRESETS (OSC1) and ALGORITHM (OSC2). OSC2: DETUNE ±50 cents (CHARACTER), hard sync to OSC1 (SYNC, on HARMONICS), the noise on its side of the mix. The noise is WHITE or PINK (COLOR, GLIDE NOISE): PINK is the white through Paul Kellet's three-pole economy filter (−3 dB an octave), scaled to the white's RMS, so COLOR changes the hiss's colour, not its level (1.9 dB apart in the knob check). X-MOD: OSC2 modulates OSC1's frequency (linear FM), with the phase step limited below Nyquist at extreme pitches. VINTAGE: each oscillator's slow drift and fixed offset, and a small cutoff offset; and every note struck from silence is a little different, as on an analog synth whose parts never sit still: its own draw of up to ±4 cents on each oscillator, ±1 semitone on the cutoff and ±10 % on the envelopes' times, all scaled by VINTAGE (at 0 none, bit for bit as before). A legato note keeps the draw. The draws come from a generator of their own, so the noise and the drifts are not moved by them, and a render on the host repeats exactly. BLEND: 0 OSC1 alone, 64 both at full level, 127 OSC2 alone. HOME's PITCH bends both by up to ±12 semitones (64 steps, eased over ~45 ms), added to MIDI's bend and the SMK-37's wheel; it is not part of a preset.

## Drive stage

The two oscillators meet in the drive stage, before the filter (`helios_voice.h`; the research in [nonlinear-interaction](../docs/research/nonlinear-interaction.md)). It is one curve on their sum, so it makes difference and sum tones that neither oscillator has. EDIT's fourth page, HARMONICS, holds its knobs, SYNC (K3, OSC2 hard-synced to OSC1: OFF or ON) and FILTER FM (K4), where OSC2 meets the filter ([Filter](#filter)).

- **DRIVE** (×1–×16, shown with a tenth below ×10): the gain into the curve, a tanh. HeliOS's 28 is ×1.7.
- **BIAS** (0–100 %): tilts the curve off its middle, so the even orders come in, and with them f₂ − f₁, the interval's root below the chord. The tilt is set before the gain, up to 0.5 × DRIVE's gain and at most 1.0, and BIAS spans that over its whole turn (a hard drive does not drown it, and the top of the turn is never dead). The curve is shifted back through 0, and its slope there is made up in full at ×1 and less as the drive squares the wave off.

The curve has first-order antiderivative anti-aliasing (ADAA, `tanh_adaa` in `helios_dsp.h`): about 10 dB less aliasing for about 20 instructions a sample. A DC blocker (~14 Hz) follows the curve, and a second one follows the knee after the filter, which bends a tilted wave unevenly and makes DC again.

There is no per-oscillator curve: the ladder's tanh and the knee after the filter are curves on the sum too, so a clean path for each oscillator would make no fewer difference tones.

`tests/harm_check.py` plays a minor third of two squares (odd harmonics only, so f₂ − f₁ can come only from a tilted curve): BIAS all the way brings f₂ − f₁ up by 20 dB or more at HeliOS's DRIVE and at ×10; DC stays under 1 % of the peak; at ×10, BIAS 127 brings 3 dB more of it than BIAS 63.

## Filter

FILTER (CHARACTER) picks the type: 24 DB, a four-pole ladder low-pass; 12 DB, a two-pole state-variable low-pass (Simper's trapezoidal SVF); or HP, the same SVF's high-pass output (12 dB an octave). Both filters from OberVave's `obv_dsp.h`. HP keeps everything else (resonance, ENV AMT, KEY TRK, the LFO, VINTAGE) as the 12 DB has it: a thin, resonant voice that sits above a bass part, or a sweep from the top down. MASTER's FILTER (below) is another thing: it filters the whole output, echo and hall too.

- **The ladder:** four trapezoidal one-poles with the resonance fed back around all four (as the CEM3320), the feedback solved for the linear loop (zero delay), a tanh on the first stage's input. RESO sets the feedback k from 0 to 4.45 along a bent turn, k = 4.45 (r + 0.41 r (1 − r)) for r = RESO / 127, so the peak grows from the middle (on a straight turn half the change came past RESO 99); from about 90 % (k ~4.17, as heard on the FM-1) the filter self-oscillates, and the top stays a tone rather than a scream (k 4.8 shrieked past 92 %), a tone at the cutoff that the tanh keeps round. The input goes into the loop lower as the resonance rises (1 − k/8: half at k = 4) and the output comes up by (1 + k/4) over that, so the bass stays while a loud input does not fill the tanh and drown the resonance: near the top the filter sings over a full-level note too. At RESO 0 the ladder is plain. The display shows RESO in %.
- **The SVF** (12 DB and HP): damping from 2 down to slightly below 0 across the same bent turn, so it too self-oscillates at the top; its band-pass state passes a soft saturation, so the oscillation settles.
- **The cutoff:** CUTOFF (MIDI note CUTOFF + 8, 13 Hz to 20 kHz, shown in Hz), plus the filter envelope × ENV AMT (±63; FILTER MOD's K1 and HOME's K3), KEY TRK (following the middle of the two pitches), velocity (VEL CUT, SMK-37), the LFO's CUT depth and VINTAGE's offset and drift. CUTOFF and RESO are slewed over ~23 ms, so a fast turn does not zip.
- **FILTER FM** (OFF, 1–100 %; HARMONICS K4): OSC2 moves the cutoff at audio rate, so the filter growls and its resonance sings in time with the note; OSC2 must sound in its own right (a wave, not OFF) but need not be heard (BLEND 0 keeps it only as the modulator, as X-MOD does). The voice works out two sets of the filter's coefficients each control block, the cutoff down by D and up by U, and mixes them every sample by OSC2's level, from its bottom to its top: D is 0–48 semitones, the knob squared; U = 12 log2(2 − 2^(−D/12)), ~12 D / (D + 8.5), at most an octave, so the mean of g, the filter's frequency coefficient, stays where the cutoff is and the knob adds grit rather than brightness. Mixing the coefficients is cheap (five multiplies a sample on the ladder, three on the SVF) and swings g linearly, as an analog filter's FM input does when it bypasses the exponential converter. At 0 the filter runs as before, bit for bit; on, it costs about 15 host instructions a sample (callgrind, one held note on the ladder).
- After the filter, a soft knee (linear to half scale, tanh above) and a DC blocker.

`tests/mods_check.py` holds C4 with OSC1 alone in the mix and OSC2 at 16′ as the modulator: FILTER FM all the way sounds 6 dB or more off HeliOS's spectrum (its first 48 harmonics) at a level within 6 dB, and with RESO all the way it stays bounded on the ladder, the 12 DB and the HP (no clip, no silence, no DC).

`tests/reso_check.py` plays one saw through the ladder: at RESO 127 a harmonic near the cutoff stands 12 dB or more over the saw's own slope and a quarter or more of the sound is the filter's own tone, at HeliOS's DRIVE and at ×10; at HeliOS's RESO 30 there is next to none.

## Envelopes and LFO

- **Envelopes:** the filter's ADS and the amp's ADSR, RC-style curves (OberVave's), 0.5 ms to 10 s; the filter's release is the amp's REL. Velocity to the level (VEL AMP) on the SMK-37; the FM-1's keys have no velocity, so its pages hide VEL CUT and VEL AMP, while a preset's values still act on MIDI notes.
- **LFO:** RATE 0.05–30 Hz; SHAPE TRI, SAW, RAMP, SQR, S+H, RND. One DEPTH to one TARGET, stored with the sound: PITCH (both oscillators), CUT, PWM (the pulse width: heard on PULSE and BOTH only). (Four depths, one shown at a time, confused: a depth left on another target kept playing.) AMP was a target and is out: it was the tremolo again (the author); PITCH 2 (OSC2 alone) took its place for a while and is out too (the author); a preset stored with either loads with PITCH, HeliOS's target. The mod wheel adds vibrato.

## Effects

- **Chorus** (`helios_mod.h`; OberVave's line and Hermite reads): a dimension chorus with four switches, as TC Electronic's 3rd Dimension has it (the author asked for its four buttons, simple), which follows the Boss DC-2 Dimension C, itself after the Roland SDD-320 Dimension D. Two taps swept by one triangle in antiphase, each a BBD (an 80 Hz high-pass in, a ~8 kHz low-pass out), mixed with the dry at -3 dB each: left = dry + A, right = dry + B, so the sum stays still while the sides move. Each button is one of the SDD-320's modes (Florian Anwander's measurements): 1 10 ms ± 2.0 ms at 0.25 Hz, 2 7.5 ± 2.5 ms at 0.25 Hz, 3 7.5 ± 1.5 ms at 0.5 Hz, 4 as 3 with the dry 10 dB down on its own side (for a mono voice -3.6 dB of the dry): from a few cents of pitch sway to the most. Buttons together, as on the TC pedal: the delays' and rates' mean and the swings added as powers, so more buttons are more chorus (all four ± 3.8 ms). All off: the chorus does not run. A button changes the taps over ~0.4 s, a few cents of slur, no click; from rest the line starts full of the first sample, so the taps read on without a step. The buttons took four retired bytes (`CP_CHO_1`..`4`); the old MODE and AMOUNT are retired.
- **Phaser** (Terracotta's), after the MXR Phase 95: first-order all-pass stages, the breaks swept on a triangle within 150 Hz–4.8 kHz, the right side a quarter of the sweep behind. TYPE 45: two stages a side, one notch; 90: four, two notches. SCRIPT ON: no feedback, the script-logo pedal's smooth sweep; OFF: feedback 0.45, the block-logo one's deeper notches and ringing peaks (SCRIPT took COLOR's byte). RATE 0.05–30 Hz; AMOUNT the blend (from nothing to (dry + all-passed) / 2 at 64) and the sweep's width (none to all of the range over the whole turn) together. AMOUNT was DEPTH, a switch: its first step brought 48 % of the change.
- **Tremolo:** the level dipped by a wave, RATE 0.5–20 Hz, DEPTH to silence at 127, SHAPE SINE, CHOP (a hard square: on, off) or SAW (the level falls through each cycle and jumps back up). HARMONIC (the author, after JHS's pedals; it took SPREAD's byte): the brownface amps' harmonic tremolo, the sound split at 600 Hz by one pole (the low half and the rest, which sum back to the whole), the lows dipping while the highs swell and the other way round, so the tone moves more than the level. Both sides alike (no auto-pan). The gains slew over ~0.7 ms, so CHOP and SAW do not click; HARMONIC switched while a note plays crossfades over ~6 ms. After chorus and phaser, before the echo, so the repeats keep the pulse.
- **Rotary**, setBfree's Leslie (`b_whirl/whirl.c`, GPL-2.0-or-later) as R-Jeb's [setBfree-fm1](https://github.com/R-Jeb/setBfree-fm1) runs it on this chip in integers: the author's choice, asked for by name. Its tables (`firmware/gen/helios_leslie.h`, from `tools/gen_leslie.py` over `data/setbfree-whirl.txt`, which `tools/dump_whirl.c` dumps from setBfree) are the source's, unchanged. The horn takes the part over ~300 Hz (two biquads), the drum the whole with a low-pass after it, and a little of the horn's input leaks to both mics unturned. Each rotor reaches each mic on three paths (direct, a first and a second reflection), each delayed by its distance now (a table by angle, read between entries: the Doppler shift); the horn's paths also go through a 5-tap filter chosen by the angle (its beam). The sound is written into the mics' lines where it will arrive (1/256 of a sample, split over two samples) and read as the lines pass. One page (the author): SPEED, BALANCE, DRIVE, AMOUNT. SPEED is a dial for the horn from 0.5 to 8 Hz, even in octaves, in place of SLOW and FAST (setBfree's 0.67 Hz near 13, the default, and its 7.06 Hz near 121); the drum turns at setBfree's ratio to it (0.87), and both approach a turned SPEED at setBfree's time constants (the horn ~0.16 s up, ~0.32 s down; the drum ~4.1 s and ~1.4 s), so a turn spins them up or down as a switch would; the phases run on through every change. BALANCE turns the horn down below the middle, the drum above (EVEN at 64). DRIVE is the cabinet's amp before it (a soft cubic x − 4x³/27, gain ×1 to ×8, its output scaled by 1/√gain so the level stays roughly put; the root is taken only when DRIVE moves). The rotary takes the voice as it is up to twice full scale (the voice reaches ~1.5× past its knee; a cut at full scale flattened loud notes before the cabinet: `tests/mod_check.py` plays a loud and a quiet copy of one sound through it). AMOUNT is the wet only, over its whole turn. The Doppler, the reflections, the spin times and the stereo width are setBfree's (the author: "Doppler in the middle"; knobs for RATE, INERTIA, DOPPLER, SPREAD and REFLECT were taken out); at AMOUNT 127, DRIVE 0 and BALANCE EVEN it is setBfree's whirl at its defaults. BALANCE and the width glide to their values in ~6 ms, so nothing clicks. Checked against setBfree built from its source (`whirlProc`, float) on the same held saw, SLOW then FAST: every band from 150 Hz to 9 kHz within ~0.5 dB of its level, its swing at a mic within ~1 dB. Two Leslies of Helios's own were tried in between and left out: setBfree's with each rotor's directivity added, and an LFO-driven horn and drum with walls (the author: "no signature sound"). REC, when FX + REC set it to the rotary, spins it to setBfree's FAST while held (to its SLOW from a SPEED past the middle). OUTPUT MONO sets the width to 0.
- At AMOUNT (the tremolo's DEPTH; the chorus with no button down) 0 a modulation effect does not run and the output is the dry voice bit for bit (`tests/mod_check.py`).
- **Echo** (`helios_fx.h`, OberVave's delay line rewritten): mono, TIME 10 ms–1.5 s (the author: 743 ms was too short; finer at the short end, HeliOS's 377 ms at 63); the echo takes (L + R) / 2.
  - TIME moves like a BBD's clock or a tape motor: a new TIME is reached in a straight glide over one new echo's length, so the line plays at old / new times its pitch while it glides, and a self-oscillation lands an octave up at half the time.
  - TONE, a one-pole low-pass on the first repeat and in the feedback, from dark up to twice the chip's bandwidth below (past that the chip alone darkened the repeats, and a quarter of TONE's turn did nothing). After it: a one-pole at about a fifth of the clock a 4096-stage BBD would need for the time (378 ms: ~2.2 kHz, 100 ms: ~8 kHz; past 743 ms no darker, ~1.1 kHz, so the long end stays an echo, not a rumble), then a one-pole high-pass at ~70 Hz, so each repeat is darker and a little thinner; onto the line through a tanh driven ×2 (a normal send stays clean, a thrown echo grits), stored at 16 bits with filter state rounding toward zero for a silent tail.
  - The read point wanders by up to 0.15 % of the time (0.37 and 0.61 Hz, ~3 cents of wow) and flutters by 0.025 % at 6.3 Hz; it is read with a Catmull-Rom cubic through four samples.
  - DELAY THROW (REC held) opens the send fully and raises the feedback towards the throw's own (0.6–2.0, default ~1.7; past ~1.1 the loop self-oscillates, held by its tanh) by a quarter a repeat, as a pedal's knob turned up, and puts a tape's hiss (~−42 dBFS) on the line, so the loop howls even with nothing played; let go, the send closes over ~6 ms but the feedback goes back down as a hand would turn it, an eighth a repeat while the loop still howls (past 1), then a sixteenth, to FEEDBACK: an aftertaste (the author: it ended at once), from ~1.7 at 377 ms ~2 s of howl and ~4 s of fading tail. The stored values are untouched.
  - `tests/echo_check.py`: the repeats are mono, each quieter, darker and thinner, and the end is silent.
- **Hall** (`helios_hall.h`): Dattorro's figure-of-eight tank (from OberVave's integer port), set for warmth: moderate diffusion (0.70, 0.70, 0.60, 0.60 in, 0.70 and 0.50 in the tank), the tank's two allpasses swaying (0.61 and 0.83 Hz over a shared 0.23 Hz wander), the input band-limited from ~7 kHz (AIR 0) to ~10 kHz (127), the highs damped in the loop. At 22.05 kHz with the paper's lengths × 1.4, reached and left through a 19-tap half-band (−3 dB at 10 kHz, −40 dB past 15 kHz: a two-sample mean and a line between steps let the top fold back and left images of a bright tail around 15–20 kHz, ~27 dB more of them past 15 kHz), 20 ms of pre-delay (5.8 ms of it the block the tank runs late: below; 0.4 ms the half-bands), the rumble below ~120 Hz cut. SIZE sets RT60 = 0.9 s × 2^(SIZE/37.6) (0.9–9.4 s, calibrated by `tests/hall_check.py`; from 0.5 s a third of the turn went by under a note's own length); AIR the damping (0 ~0.6 kHz, 127 open), the input's band and how far the tank sways (0 still; 127 ±0.73 ms) together, from dark and still to bright and alive; MIX squared. Changes to MIX are smoothed over up to 12 ms. Once MIX reaches zero, the tank clears before it can run again. The tail ends in exact silence. 47 kB of the pool.
- **MASTER** (`helios_master.h`, OberVave's `master_process`, reduced: no volume or limiter, as Helios's output stage soft-clips already): the last stage, after the hall and the MONO sum, before the output stage. FX's third page; settings, not a preset's, so a sweep does not jump when a preset loads. FILTER is one knob, a DJ's: 64 off; below it a low-pass from 18 kHz down to ~55 Hz, above it a high-pass from 20 Hz up to ~6 kHz (Q 1.1; one SVF a side, fed at a quarter so a voice past full scale stays linear). DRIVE 0 off; up, a tanh on the whole output after the filter and before the compressor (where OberVave has it), the gain into it from ×1 to ×8, exponential, and the level made up so a peak at −6 dBFS comes out where it went in: the quieter parts come up, the louder ones round off, warmer and denser at an even level (Novation Peak's distortion, OP-XY's saturator). OberVave's own make-up would halve the level at a small drive in Helios's scale, so the law is Helios's (at 127: the held note level with dry, the tail 6 dB closer, the slope 1.5 dB up: harmonics). COMP 0 off; up, the threshold (−4 to −24 dB) and the ratio (1 to ~6) together, the level made up: a level follower (3 ms up, 150 ms down) on the louder side, the gain set once a control block and drawn as a line between, so a quiet tail comes up and a loud attack stays put (a held note over its release tail: 18.5 dB dry, 7.5 dB at 127). MIX, the compressor's (Elektron's): 127 all compressed, less blends the dry signal back in, as parallel compression, one multiply on the gain once a block: the attacks stay as played, the tails still come up (16.1 dB at MIX 40). FILTER 64, DRIVE 0 and COMP 0: it does not run, the output bit for bit (`tests/master_check.py`).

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

## Sequencer

One pattern of up to 16 steps, simple enough to use without looking it up. A step is one note, two notes (struck together: the lower on OSC1, the higher on OSC2, as the paraphony plays two keys) or a rest. While it plays, the voice plays its steps instead of the held notes, and the keys transpose it.

- **TEMPO:** 40–240 BPM, the same setting as GLOBAL's TEMPO (one tempo for the arpeggiator and the sequencer). A MIDI clock's tempo leads when one comes.
- **STEPS:** 1–16, the pattern's length. Default 16.
- **GATE:** 1–100 % of a step. Under 100 each step strikes the envelopes again; 100 ties the steps (legato, the glides apply). A rest always lets go. Default 50 %.
- **RATE:** 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32, as the arpeggiator's. Default 1/16.
- **Timing:** the steps fall only on the transport's grid (`kit_clock.h`, 24 ticks a quarter). SEQ starts our own transport, from step 1; with a MIDI clock leading, SEQ arms the sequence and the master's START and STOP run it (from step 1 at each START). The transport stopped, it is silent.
- **Transposition:** a note struck while it plays (the keys, MIDI) moves the whole pattern so its first note (the first step that is not a rest) lands on the note struck. It stays until the next note, and a new start clears it. The notes struck do not sound themselves.
- **Step entry:** on its page while it is stopped ([stage UI](stage-ui.md#sequencer)).
- **ARP and SEQ** are one or the other: starting the sequencer turns the arpeggiator off, and turning ARP on stops the sequencer.
- **Storage:** the pattern, STEPS, GATE and RATE are kept in flash (blob 1), one pattern for every sound: a change of preset keeps the tune. They are saved as the settings are, two seconds after a change once nothing sounds and the transport is stopped. With nothing stored, a factory bass line in C plays. Playing is not kept: the sequencer is stopped at every start.
- The sequence's notes are not sent over MIDI; the keys still are.

Implemented in `firmware/src/helios_seq.h` (pure C, run by `cv_block` in the audio ISR) with the grid, the page and the storage in `helios.c`; tested by `tests/notes_test.c` and `tests/seq_check.py`.

## Parameters

| Block | Parameters |
| --- | --- |
| OSC1 | Wave (off, saw, pulse, both), pulse width, footage 32′ 16′ 8′ 4′ |
| OSC2 | Wave, footage, detune ±50 cents, hard sync to OSC1, X-MOD into OSC1, FILTER FM into the cutoff |
| Both | Glide (one each: GLIDE 1, GLIDE 2) |
| Mixer | Blend, noise (white or pink), VINTAGE |
| Drive (HARMONICS) | Drive ×1–×16, bias; SYNC on the same page |
| Filter | Type (24 dB, 12 dB, HP), cutoff, resonance, envelope amount (±63), key tracking, velocity (SMK-37) |
| Filter envelope | Attack, decay, sustain (the release: the amp's) |
| Amp envelope | Attack, decay, sustain, release, velocity (SMK-37) |
| LFO | Rate, shape (TRI, SAW, RAMP, SQR, S+H, RND), depth, target (pitch, cutoff, pulse width, OSC2's pitch), delay |
| Modulation | Chorus: MODE 1–4 (four switches); phaser: rate, type (45, 90), script, amount; tremolo: rate, shape (sine, chop, saw), harmonic, depth; rotary: speed, balance, drive, amount |
| Echo | Time, feedback, tone, mix |
| Hall | Size, air, mix |

A preset stores every parameter in this table ([Presets](presets.md)); MASTER's FILTER, DRIVE, MIX and COMP are settings.

## Implementation notes

- The output: MASTER's knob is applied at full precision into the DAC's 24 bits, USB audio's 16 bits are dithered (TPDF), `audio_out.h`, `tests/audio_out_test.c`: at MASTER −20 dB the DAC's rounding error is ~48 dB lower than with the 16-bit cut after the volume it replaced, which left the hall's and the releases' tails grainy at room volume.
- Fixed point only: no `float`, no 64-bit division ([chip rules](../docs/RULES.md)). The audio block is 5.8 ms; voice and effects stay under half of it. GLOBAL shows the worst block of the last 2 s in µs (red over 2900).
- The engine is OberVave 3.8's: its DSP blocks (`helios_dsp.h` from `obv_dsp.h`; Helios changed the ladder's input and output gains and added the drive curve) and its voice arithmetic reduced to one voice with two pitches, two glides (each its own time) and two drifts. The tables are generated by `tools/gen_tables.py`.
- On the host, `app_audio` costs ~1330 x86 instructions a sample for HeliOS with two keys (`valgrind --tool=callgrind --toggle-collect='app_audio*'`). Chorus and phaser at full amount add ~365, the rotary with DRIVE ~750 (everything on, two keys: ~2160; the device's time is not yet measured: setBfree-fm1 measures its Leslie at ~1580 µs a 256-frame block on the device, more than half Helios's target of 2900 µs alone); at amount 0 they cost nothing. The hall's tank runs on the second core (`hal/fm1_cpu1.*`, X0X's HAL as OberVave 3.8 carries it): started at power-on and proved with a job, it takes the tank over the last block's send while core 0 makes the voice and the other effects, so the hall sounds one block (5.8 ms) later, taken off its pre-delay (20 ms in all, as before). With no second core (the SMK-37, the host, or it did not answer or timed out) core 0 runs the same job at the same place: the same sound. GLOBAL shows the second core's time (`2ND CORE … US`) or `ONE CORE`. The device's times with the second core are not yet measured.

## Factory sound

`HeliOS` (Terracotta's `TERRACOTTA`, renamed): saw at 8′ and square at 16′, OSC2 detuned by 8 cents, light drive, cutoff about two thirds open with moderate resonance, a short filter envelope, a quarter of echo and a little hall. `CV_HELIOS` in `helios_voice.h`: LP24, cutoff 80 (1.3 kHz), resonance 30 (24 %), drive 28; echo time 63 (~377 ms), feedback 50, tone 91, mix 32; hall size 62 (~2.8 s), air 64, mix 36 (about 8 % wet).

## Validation

- Play a single note, add a second, and release either note. Check pitch assignment with one, two and three keys held, and sweep cutoff while both notes sound.
- Glide between two paraphonic intervals: each oscillator glides on its own line, with no dip at the start.
- Listen to a dry detuned bass, a hard-sync lead with a filter sweep, and a short phrase through the lo-fi echo; compare with the Erebus reference at matched output level. `python3 tests/validation.py` renders the three on the host (`build/host/val-bass.wav`, `val-sync.wav`, `val-echo.wav`); the comparison is by ear.
- On the device: GLOBAL's audio time under 2900 µs with everything on and a chord held.
