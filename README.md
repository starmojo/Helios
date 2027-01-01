<p align="center"><img src="assets/logo.svg" width="96" alt="Helios"></p>

# Helios

**Every CPU cycle of the M-VAVE FM-1 poured into one huge analog-style voice — fat bass, biting leads, self-oscillating echo and shimmer drones, played live with your hands.**

Instead of stretching the chip thin across eight polyphonic voices, Helios dedicates both cores to one massive
paraphonic instrument in the spirit of a Dreadbox Erebus: 8-tap band-limited oscillators with wavefolding and phase
distortion, Q24-precision filters (24 dB ladder with per-stage saturation, 18 dB diode, 12 dB LP/HP/BP/Notch),
antialiased drive with asymmetric bias and bipolar feedback, and a full studio FX chain (Dimension chorus, MXR phaser,
harmonic tremolo, setBfree Leslie rotary, stereo BBD/tape echo that self-oscillates from ~80 %, and a Dattorro hall
with octave-up shimmer freeze) into the full 24-bit DAC. On the screen a gold sun moves with the sound: the filter is a
moon over it, the oscillators are comets on their octaves' orbits and the effects are stars.

<p align="center"><img src="docs/helios.png" width="240" alt="Helios's HOME screen: a gold sun with its corona, the filter's moon over it, two oscillators on their orbits, two stars for the echo and the hall, four knobs below"></p>

[Watch it played](https://starmojo.github.io/Helios/video/helios.mp4): two minutes, from a drone to a dance at 150 BPM, every sound and every picture of its screen from Helios itself.

> **Helios 1.6** runs on the M-VAVE FM-1 (SMK-37 packages are also built and verified on the host). Installing custom
> firmware is reversible at any time — the way back to stock or another firmware is always open (see [Install](#install)).

## Install

Take `helios-X.Y.fwsc` from the [releases](https://github.com/starmojo/Helios/releases) and install it with the
[FM-1 Firmware Hub](https://thefirmwarehub.com) in Chrome or Edge, or with Python over USB:

```sh
python3 tools/fm1_install.py helios-1.6.fwsc     # asks before it writes, restarts into Helios
python3 tools/fm1_install.py --info              # what runs on the connected FM-1
```

To go back to the official firmware, or to another one, use the Firmware Hub. If Helios does not start, hold **OCT−**
while switching on: the USB rescue, no sound, only the updater.

| Package | For |
| --- | --- |
| `helios-X.Y.fwsc` | M-VAVE FM-1 |
| `helios-X.Y-smk37.fwsc`, `-smk37-elite`, `-smk37-mke` | M-VAVE SMK-37 Pro, SMK-37 Elite, MKE-P37 (not yet tried on a keyboard) |

**Your data:** Helios keeps its 32 presets and settings under its own tag in flash (`HLOS`). It does not read what
other firmwares saved, and they do not read its presets; switching firmwares may overwrite them, so back up what you
made on your current firmware before switching.

## Play

| Control | What it does |
| --- | --- |
| Keys | One key plays both oscillators. With HOLD off, two or more keys give OSC1 the lowest and OSC2 the latest held key above OSC1. The oscillators share a filter and envelopes; TRIG (EDIT, SUB FEEDBACK) says whether a key struck over a held one attacks again (LEGATO, MULTI or FILT). |
| K1–K4 | The four parameters of the page on screen. They speed up when turned fast. |
| HOME | The sun and its four controls: CUTOFF, RESO, ENV AMT and PITCH. Press HOME again from these controls to center PITCH (up to ±12 semitones). |
| SELECT on HOME | A quick panel: K1–K4 become another page's knobs (amp envelope, filter envelope, character, oscillators, echo, hall) while the sun stays. The moons at the bottom show which. |
| SELECT elsewhere | Between the pages of the mode on screen. |
| PRESETS / ALGORITHM | OSC1's / OSC2's footage: 32′ 16′ 8′ 4′. |
| OCT− / OCT+ | Octave ±3. Both together: the scale guide, which lights a scale's keys (on the SMK-37: the octave back to 0). |
| ENV | AMP ENVELOPE → FILTER ENVELOPE → FILTER MOD, a page a press. |
| LFO | LFO → CHORUS → PHASER → TREMOLO → ROTARY. |
| FX | ECHO → HALL REVERB → MASTER. |
| EDIT | OSCILLATORS → CHARACTER → GLIDE NOISE → HARMONICS → SUB FEEDBACK. |
| GLO | Settings: GLOBAL (MIDI channel, clock sync, tempo, K4 HOME animation), then BACKLIGHT (brightness and which buttons glow), then OUTPUT (STEREO, or MONO for one cable). |
| PLAY | On the sequencer's page: start / stop. Elsewhere, HOLD: the first note stays on OSC1 as a bass drone. OSC2 plays and holds the latest other note. Strike either held note again: it ends when you let go (a new bass, without turning HOLD off). With ARP on, HOLD keeps the whole chord. |
| REC, held | DELAY THROW: the echo opens fully and its feedback climbs, repeat by repeat, into self-oscillation, even with nothing played; on HOME, K3 sets the repeats and K4 the time (turn it for a tape-pitch bend). Let go: it howls on a moment and its tail fades over a few seconds. |
| FX + PLAY | Hold FX and tap PLAY on quarter notes. The second tap sets the internal tempo (40-240 BPM) for ARP and SEQ. Pause over two seconds to start again. An external clock takes priority. |
| FX + REC | Steps what REC does: the delay throw, the tremolo (full depth while held; on HOME, K3 its depth, K4 its rate) or FREEZE. Each has its own look: DELAY THROW turns the sun, its rays, the corona and the comets red; the tremolo makes a halo breathe round the sun with rings rippling out; FREEZE whitens the sun and the comets and brings out stars. The moon shows its face in the look's colour. Release REC and the picture fades back over about a second. |
| REC in FREEZE mode | Play a note and hold REC with it (or strike the note within 0.3 s): the hall holds it as a pad for as long as REC is held, at any HALL MIX. Later notes sound dry over the pad. Release REC and the pad decays. On the stopped SEQ page REC still enters a rest. |
| SEQ | The sequencer's page; SEQ again goes back. On that page PLAY starts and stops it. See [The sequencer](#the-sequencer). |
| ARP | The arpeggiator on, and its page. ARP on its page: off. |
| SEL held + SELECT | Pick a preset. Release SEL to load it, press SAVE to store the sound there, or press HOME to cancel. |
| SAVE | Name the sound (K1 position, K2 letter, K3 the preset to store into); hold SAVE to store. |

## The sound

![Signal path. OSC1 and OSC2 meet in BLEND; SUB and NOISE join after it. Then DRIVE, FILTER, AMP, CHORUS, PHASER, TREMOLO, ROTARY, ECHO, HALL, MASTER and the output. FEEDBACK returns the filter output to DRIVE.](assets/signal-path.svg)

Solid lines carry sound, dashed lines modulate. The small text names the button that opens the block's page.

One voice: the filter, the amplifier and their envelopes are shared by both oscillators, as on a paraphonic analog
synth. The pages and their knobs, in the order of the signal:

| Page | Knob | What it does |
| --- | --- | --- |
| OSCILLATORS (EDIT) | WAVE 1, WAVE 2 | OFF, SAW, PULSE, BOTH (saw + pulse), SINE or TRI for either oscillator. |
| | WIDTH | Shapes every wave around 50 % (pure classic waves): pulse duty on PULSE/BOTH; double-saw or hollow morph on SAW; smooth wavefolder on TRI; zero-DC phase distortion on SINE. |
| | BLEND | 0 OSC1 alone, 64 both at full level, 127 OSC2 alone. |
| CHARACTER (EDIT) | FILTER | 24 DB (four-pole ladder with per-stage warmth), 12 DB (two-pole SVF low-pass), HP (12 dB high-pass), BP (12 dB band-pass), NOTCH (12 dB notch) or DIODE (18 dB three-pole asymmetric diode ladder). |
| | X-MOD | OSC2 modulates OSC1's frequency: bells, growl, clang. |
| | VINTAGE | Each oscillator's slow drift and its own small mistuning, as on old analog oscillators; and every note is a little different: its tuning, its brightness and its envelopes' times move a touch from note to note. |
| | DETUNE | OSC2 against OSC1, ±50 cents. |
| GLIDE NOISE (EDIT) | GLIDE1, GLIDE2 | Each oscillator's glide, OFF or 5 ms – 5 s. In a two-key interval each line glides on its own, at its own time: under HOLD the bass can drift slowly while the melody snaps. |
| | COLOR | The noise: WHITE (bright hiss) or PINK (darker, rumbling), at the same level. |
| | NOISE | The noise's level in the mix. |
| HARMONICS (EDIT) | DRIVE | The gain into the saturation before the filter, ×1–×16. The two oscillators meet there, so an interval grows sum and difference tones. |
| | BIAS | Tilts the saturation's curve: even harmonics come in, and with them the interval's root below the chord. |
| | SYNC | OSC2 hard-synced to OSC1: it restarts on each of OSC1's cycles, so OSC1 sets the pitch and OSC2's note (the second key, or its footage) moves a bright, vocal formant. OFF or ON. |
| | FILT FM | OSC2 shakes the filter's cutoff at audio rate: growl and grit, and with RESO up the resonance sings in time with the note. OSC2 works even when BLEND hides it. OFF: the filter as it was. |
| HOME | CUTOFF | The filter's cutoff, shown in Hz (before the envelope, the keys and the LFO move it). |
| | RESO | The resonance, in %. The peak grows from the middle of the turn; from about 90 % the filter sings on its own, a tone at the cutoff over the notes. |
| | ENV AMT | Envelope amount: how far the filter envelope moves the cutoff, ±63. Up, each note opens and closes the filter (brighter attacks); down, it closes it (darker attacks); 0, the envelope does nothing. On the sun, the moon's corona grows wider and brighter with it. |
| | PITCH | A bend of both oscillators, ±12 semitones; it stays where you leave it. |
| FILTER ENVELOPE (ENV) | ATK, DEC, SUS, OSC2 | The filter envelope's shape, plus OSC2 (K4): bipolar envelope amount (±24 semitones) to OSC2's pitch for sync sweeps and FM attacks. Its release is the amp's. |
| FILTER MOD (ENV) | ENV AMT, KEY TRK | What moves the cutoff: the envelope amount (the same as HOME's K3); key tracking, how far the cutoff follows the keys (higher notes brighter). On the SMK-37 also VEL CUT and VEL AMP: velocity to the cutoff and to the level. |
| AMP ENVELOPE (ENV) | ATK, DEC, SUS, REL | The level's envelope; REL is the filter's release too. Both envelopes start on the first key and run on while any key is down. |
| LFO | RATE, SHAPE | 0.05–30 Hz; TRI, SAW, RAMP, SQR, S+H, RND. |
| | TARGET, DEPTH | How far the LFO moves its TARGET: PITCH, CUT, or PWM (modulates WIDTH on every active wave). |
| CHORUS (LFO) | MODE 1, MODE 2, MODE 3, MODE 4 | A dimension chorus with four switches, as on TC Electronic's 3rd Dimension (after the Boss Dimension C and the Roland Dimension D): 1 just a bit, up to 4, the most; any of them together for more; all off is no chorus. Two copies swaying against each other, left and right, around a still middle. It makes the voice stereo. |
| PHASER (LFO) | RATE, TYPE, SCRIPT, AMOUNT (K4) | After the MXR Phase 95: TYPE 45 (two stages, one notch: gentle) or 90 (four, two notches: deeper); SCRIPT ON the early script-logo pedal (no feedback, smooth), OFF the block-logo one (feedback: deeper notches, ringing peaks). AMOUNT the blend and the sweep's width together, from a breath to the whole effect. |
| TREMOLO (LFO) | RATE, SHAPE, HARMONIC, DEPTH | 0.5–20 Hz; SINE, CHOP (on, off) or SAW (the level falls and jumps back up); HARMONIC on: the lows and the highs pulse against each other, as in the old brown amps, so the tone moves more than the level; how deep. |
| ROTARY (LFO) | SPEED, BALANCE, DRIVE, AMOUNT (K4) | A Leslie: setBfree's, as [setBfree-fm1](https://github.com/R-Jeb/setBfree-fm1) runs it on this chip. A horn for the treble and a drum for the bass turn in front of two mics; the swirl, the swell and the shimmer come from their distance to each mic, the horn's beam and the cabinet's reflections. SPEED turns the horn from 0.5 to 8 Hz (setBfree's slow 0.67 Hz near the start, its fast 7.06 Hz near the end), and it spins up and down to it as a real one would. BALANCE is horn against drum, EVEN in the middle. DRIVE pushes the cabinet's amp into a warm overdrive without making it louder. AMOUNT is how much of it you hear: at 127 the Leslie alone. The Doppler, reflections and spin times are setBfree's. |
| SUB FEEDBACK (EDIT) | SUB (K1) | A sine one octave below OSC1, before the shared drive and filter. Independent of BLEND. OFF, or OSC1 off, mutes it. On screen the sun sinks deeper into its well. |
| | FEEDBACK (K2) | Bipolar return from the filter output to DRIVE (OFF at centre): positive values thicken and boost sub-harmonics, negative values invert phase for bite and edge. On screen a gold (positive) or sand (negative) spiral disc winds round the sun. |
| | TRIG (K3) | What a key does while another is held. LEGATO: pitch only. MULTI: both envelopes start again. FILT: only the filter envelope restarts from its current level, so a melody over a held bass gets a clean pluck without pumping the bass. ARP and SEQ have GATE instead. |
| ECHO (FX) | TIME, REPEATS, TONE, MIX | A 16-bit BBD/tape delay from 10 ms to 1.5 s with dual-tap stereo spread in STEREO output (collapses cleanly to mono in MONO). REPEATS (in %) starts self-oscillating around 80 % (held smoothly by tape saturation). TONE softens the first repeat and each pass through the feedback loop. Turning TIME bends the repeats' pitch like a tape motor. |
| HALL REVERB (FX) | SIZE, AIR, MIX (K4) | A warm hall: decay 0.9–9.4 s; AIR from dark and still to bright and alive (the damping and the tail's sway together, plus octave-up shimmer in FREEZE); the blend. |
| MASTER (FX) | FILTER, DRIVE, COMP, MIX | The whole output, echo and hall too; settings, not part of a preset, so they stay when you change sounds. FILTER: a DJ filter, OFF in the middle, turn left for a low-pass down to ~55 Hz, right for a high-pass up to ~6 kHz. DRIVE: saturation; OFF is the sound as it was, up it gets warmer and denser at an even level. COMP: a compressor; up, quiet tails come up and the sound gets denser. MIX: how much of the compressed sound, the rest dry: below 100 % the attacks stay as played. |
| ARPEGGIATOR (ARP) | MODE, RATE, OCTAVES, GATE | UP, DOWN, UP+DN, RANDOM or PLAYED; 1/4 to 1/32 of the tempo (or of a MIDI clock); 1–4 octaves; the step's length, from staccato to tied. |
| SEQUENCER (SEQ) | TEMPO, STEPS, GATE, RATE | The tempo in BPM (the same as GLOBAL's); the pattern's length, 1–16 steps; the step's length, from staccato to tied; 1/4 to 1/32 of the tempo. |

## The sequencer

One pattern of up to 16 steps, kept in flash and the same for every preset: change the sound, the tune plays on.
It comes with a bass line in C.

- **Play / stop:** SEQ opens its page, PLAY there starts it from step 1 or stops it; SEQ again goes back to where you
  were, and it plays on. The SEQ light is on while it plays. With a MIDI clock coming in, SEQ arms it and the DAW's start and stop run it.
- **Lights:** the keys light up with the notes it plays.
- **Transpose:** while it plays, a key moves the whole pattern: its first note goes to the key you strike.
- **Write a pattern:** on its page, with the sequencer stopped. Each key you strike goes into the step under the cursor, and the cursor
  moves on when you let go; strike two keys together for a two-note step (OSC1 the lower, OSC2 the higher). REC puts a
  rest and moves on; SELECT moves the cursor; hold REC for 1.2 s to clear every step. STEPS sets the length.
- The sequencer and the arpeggiator take turns: starting one stops the other.

## Presets

32 presets with names. 01 is HeliOS, the sound at first power-on; 02–15 come with Helios: FAT BASS, GLIDE BASS,
CROSS MOD, DRONE, THROW LEAD, METAL BITE, ACID, SOFT PAD, PLUCK, BELLS, ORGAN, WOBBLE, WIND, STRINGS.

- **Start from scratch:** pick an empty preset (`---`, 16–32): it loads INIT, two plain saws (BLEND in the middle) with the filter open and
  every modulation and effect at zero. Build the sound, then hold SAVE to store it there.

- **Load:** hold SEL, turn SELECT (or PRESETS), let go of SEL.
- **Store:** SAVE, name the sound, hold SAVE (into its own preset unless K3 picked another); or hold SEL, pick a
  preset, press SAVE.
- An edited sound shows `*` after its name on HOME. Edits that were not stored are lost at power-off.
- MIDI program change *n* loads preset *n* + 1.

A preset holds the whole sound. The octave, MIDI channel, tempo, the arpeggiator's settings, the sequencer's pattern, MASTER, the output,
what REC does, the backlight and the scale guide are settings: they stay as they are when a preset loads, and are
kept at power-off once the FM-1 has been silent for 2 s after the last change.

## MIDI and audio

For headphones choose STEREO under GLO / OUTPUT. For a mono pedal chain choose MONO and start with MASTER low. MONO narrows the rotary and sends the average of both channels to each side. USB records the same output mode and volume.

MIDI over USB and the TRS jack: notes, pitch bend, mod wheel (vibrato), sustain pedal, CC 7 volume, CC 74 cutoff,
CC 71 resonance, CC 5 both glides, program change, and the MIDI clock (GLOBAL's SYNC: the tempo, the arpeggiator and the
sequencer follow it, and its start and stop run the sequencer). The FM-1 is also a USB audio input to record from.

## Try it in the browser

The same firmware, compiled to WebAssembly, plays in Chrome, Edge or Firefox with the computer keyboard, the mouse or a
MIDI keyboard: [starmojo.github.io/Helios/emu](https://starmojo.github.io/Helios/emu/), built from `main` on every push
(`.github/workflows/pages.yml`). Print [the cheat sheet](https://starmojo.github.io/Helios/cheat/) double-sided for a control reference on the front and 20 illustrated sound controls and effects on the back. In the emulator, hold **8** (FX) and tap **Space** for tempo or **Enter** to cycle REC modes. Release both, then hold **Enter** to play the selected effect.

Bugs and wishes: [issues](https://github.com/starmojo/Helios/issues).
To run it yourself:

```sh
python3 -m venv .venv-zig && .venv-zig/bin/pip install ziglang   # once (Windows: .venv-zig/Scripts)
sh web/emu/build.sh                                               # -> build/emu/
python3 -m http.server -d build/emu 8790                          # http://localhost:8790/
```

The film is that firmware played by a score, [web/video/score.js](web/video/score.js). To render it again (Node 22 and Edge or Chrome):

```sh
npm i --prefix build/video/mux --ignore-scripts mediabunny@1.66.8  # once: writes the mp4
node tools/make_video.mjs                                         # -> build/video/helios.mp4, helios-portrait.mp4
```

## Build

Linux on x86-64 (on Windows: WSL with Ubuntu; on macOS: Docker), Python 3 with Pillow, the JieLi toolchain and three
files of the JieLi AC79 SDK:

```sh
pip3 install Pillow mido python-rtmidi
tools/get_toolchain.sh                      # JieLi's clang for the chip, to ~/.jieli/toolchain
git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 \
    https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK

sh build.sh                                 # the FM-1: build/helios.fwsc
BOARD=smk37 sh build.sh                     # the SMK-37 (MODEL=elite, MODEL=mke for the others)
sh tests/run_tests.sh                       # every host test
```

`tests/run_host.sh [script]` runs the firmware on your computer, with the sound as `build/host/dinghy.wav` and the
screen as PNGs. For developers, the specifications start at [SPEC.md](SPEC.md).

## License

GPL-3.0-only: you may change and share it, and whoever gets the firmware gets its source. Details, credits and
third-party parts in [LICENSING.md](LICENSING.md).

Helios is built on [Dinghy](https://github.com/zvenson/dinghy) by zvenson, on the platform of
[Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita (Hügelton Instruments) as
[SLOOP](https://github.com/isod89/sloop-fm1) (isod89) carries it. The voice, the chorus and the hall's tank come
from [OberVave](https://github.com/zvenson/obervave) (zvenson), the lights and the browser emulator from Meldream, the
design and the phaser from [Terracotta](https://github.com/starmojo/Terracotta). "Erebus" is Dreadbox's; Helios is inspired by it,
not made or endorsed by Dreadbox.
