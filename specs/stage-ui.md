# Stage UI on the M-VAVE FM-1

## Live performance

Helios starts on HOME, ready to play: K1 cutoff, K2 resonance, K3 ENV AMT, K4 PITCH. PRESETS and ALGORITHM set the two oscillator footages independently while playing the [voice](voice.md).

HOLD and REC (DELAY THROW, the tremolo or FREEZE) work from any page without changing pages; ARP and SEQ open their pages. ENV, LFO, FX and EDIT each open their first page with one press and step to the next with each press after, round to the first (dots after the page's name show which of the mode's pages it is); SELECT turns between a mode's pages. HOME returns to the performance view. Page changes never interrupt sounding notes or change the sound.

## FM-1 panel

| Area | Physical layout |
| --- | --- |
| Left of display | MASTER potentiometer, SELECT, PRESETS and ALGORITHM encoders, OCT− and OCT+ buttons |
| Centre | 1.54-inch 240×240 colour TFT. All input is on physical controls. |
| Right of display | K1–K4 above two rows of six function buttons |
| Upper row, left to right | FX · SEL · ENV · LFO · EDIT · GLO |
| Lower row, left to right | HOME · SAVE · ARP · SEQ · PLAY/STOP · REC |
| Bottom | 27 backlit keys, about F3–G5 at the default octave |

Seven continuous encoders and 14 buttons. SELECT is the left encoder; SEL is the upper-row button. The panel's button and encoder names in code are in [API: keys, buttons, encoders](../docs/API.md#keys-buttons-encoders). [FM-1 user manual](https://m.media-amazon.com/images/I/A1f3AttkBFL.pdf)

## Control map

| Panel control | Helios behaviour |
| --- | --- |
| MASTER | Output level (the platform reads it). |
| PRESETS | OSC1 footage: each step selects the adjacent register of 32′, 16′, 8′, 4′. With SEL held: picks a preset. |
| ALGORITHM | OSC2 footage, the same four registers. |
| OCT− / OCT+ | Octave shift within ±3 on release, kept in flash. Both together (either first, no octave step) open SCALE GUIDE; again: back HOME. On the SMK-37, which has no key lights, both together reset the octave. Dinghy's USB rescue is OCT− held at power-on (the platform's boot scan). |
| K1–K4 | The page's four parameters. One step a detent when slow, ×2 past 15 detents a second, ×4 past 30; a fresh turn after a quarter second's rest starts at one step; a choice (a wave, a shape) steps one at a time. On every LFO and FX page, how much of the effect (MIX, AMOUNT, DEPTH) is K4, so the hand finds it without looking; a page with fewer knobs leaves a gap before it. The CHORUS page is the exception: four switches (MODE 1–4) and no amount, as on the pedal it follows. |
| SELECT | Between the pages of the current mode; on GLO's pages, between its tabs. With SEL held: the presets. On HOME: the quick panel (below). On SEQUENCER, stopped: the step entry's cursor, round. |
| HOME | Returns to the performance view and its base controls: CUTOFF (in Hz), RESO (in %), ENV AMT and PITCH. Press HOME again from these controls to center PITCH. PITCH bends both oscillators up to ±12 semitones (64 steps, eased over ~45 ms), in addition to MIDI bend and the SMK-37's wheel. It is not part of a preset. |
| ENV | AMP ENVELOPE: ATK, DEC, SUS, REL (REL the filter's release too). Again FILTER ENVELOPE: the filter's ATK, DEC, SUS, and OSC2 (filter envelope to OSC2 pitch, ±24 semitones). Again FILTER MOD, what moves the cutoff: ENV AMT (the filter envelope's amount, ±63), KEY TRK, VEL CUT and VEL AMP (velocity to the cutoff and the level; SMK-37 only, as the FM-1's keys have no velocity; a preset's values still act on MIDI notes). |
| LFO | LFO: rate, shape, target (PITCH, CUT, PWM: where the one depth goes, stored with the sound), depth. Again CHORUS: four switches, MODE 1–4 (ON, OFF; any together; all off is no chorus). Again PHASER: rate, type (45, 90), script (ON, OFF), K4 amount. Again TREMOLO: rate, shape (SINE, CHOP, SAW), harmonic (ON, OFF), depth. Again ROTARY, one page (the author): speed (the horn's, 0.5–8 Hz; no SLOW / FAST switch), balance (horn and drum, EVEN in the middle), drive, K4 amount. |
| FX | ECHO: time, repeats, tone, mix. Again HALL REVERB: size (shown as its RT60), air, K4 mix. Again MASTER, the whole output (settings, not a preset's): K1 FILTER (64 OFF, below a low-pass, above a high-pass, shown in Hz), K2 DRIVE (OFF or %), K3 COMP (OFF or %), K4 MIX (the compressor's dry and compressed, %; 100 % all compressed: the mix is K4, as on every page). |
| EDIT | OSCILLATORS: wave 1, wave 2 (OFF, SAW, PULSE, BOTH, SINE, TRI), width (pulse duty on PULSE/BOTH, double-saw/hollow morph on SAW, sine wavefolder on TRI, phase distortion on SINE), blend. Again CHARACTER: FILTER (24 DB ladder, 12 DB SVF, HP, BP, NOTCH, or DIODE 18 dB asymmetric ladder), X-MOD, VINTAGE, DETUNE (OSC2, cents). Again GLIDE NOISE: GLIDE1 (OSC1's glide) and GLIDE2 (OSC2's), each OFF or 5 ms – 5 s; COLOR (WHITE or PINK noise); NOISE (its level). Again HARMONICS: DRIVE, BIAS ([voice](voice.md#drive-stage)), SYNC (OSC2 hard-synced to OSC1: OFF, ON; part of the preset), FILT FM (OSC2 on the cutoff at audio rate, [voice](voice.md#filter)). Again SUB FEEDBACK: SUB (K1, OFF or %) and FEEDBACK (K2, bipolar −100 % to +100 %, OFF at centre); TRIG (K3), LEGATO, MULTI or FILT ([voice](voice.md#note-assignment)); K4 free. |
| GLO | The settings, on the whole screen: GLOBAL (MIDI channel, clock sync, tempo, HOME animation); again, or SELECT: BACKLIGHT (brightness and area, FM-1); again: OUTPUT (STEREO or MONO). On the SMK-37, SELECT goes from GLOBAL to OUTPUT and GLO leaves. |
| PLAY/STOP | HOLD (below). On SEQUENCER: starts or stops the sequencer instead (HOLD stays as it was). The PLAY LED shows HOLD, and on SEQUENCER the sequencer playing. |
| FX + PLAY | Tap quarter notes while holding FX. From tap two, set the ARP and SEQ tempo (40-240 BPM). A gap over 2 s starts a new series. PLAY flashes at the internal tempo while FX is held. An incoming clock shows EXT CLOCK and keeps control. HOLD, playback and the current page stay unchanged. |
| REC | Held: DELAY THROW, the tremolo or FREEZE. FX + REC selects the next mode (THROW → TREMOLO → FREEZE → THROW) and keeps the current page. The mode is saved in settings. The REC LED follows the gesture. On SEQUENCER while it is stopped, REC enters a rest instead ([Sequencer](#sequencer)). |
| SEQ | The [sequencer](#sequencer): opens SEQUENCER; pressed there, back to the page before. It never starts or stops it: PLAY/STOP does, on that page only. The page: TEMPO, STEPS, GATE, RATE. It is stopped at every start. The SEQ LED shows it playing. |
| ARP | The [arpeggiator](voice.md#arpeggiator): pressed while it is off, it turns on and opens ARPEGGIATOR; pressed on that page, it turns off; pressed on another page while on, it only opens the page. The page: MODE, RATE, OCTAVES, GATE; kept in flash with the settings, not in a preset. It is off at every start. The ARP LED shows it on. |
| SAVE | Opens the name page (K1 the place, K2 the letter, K3 the preset to store into); held 0.8 s: stores the sound there. With SEL held: into the preset picked. See [Presets](presets.md). |
| SEL | Held: the preset browser. SELECT or PRESETS picks, release loads, and HOME cancels. |
| Keybed | Notes at the current octave. |

ENV, LFO, FX, EDIT, GLO and HOME light their LEDs on their pages.

## Quick panel

On HOME, SELECT steps K1–K4 through other pages' knobs while the sun stays: HOME's own, AMP ENVELOPE, FILTER ENVELOPE, CHARACTER, OSCILLATORS, ECHO, HALL REVERB, round both ways. FILTER MOD, LFO, CHORUS, PHASER, TREMOLO, ROTARY, GLIDE NOISE, HARMONICS and MASTER are a mode button away. A row of seven moon phases over the knobs shows where SELECT stands. Turning SELECT shows the panel's page name at the top for 1.5 s. Pressing HOME returns to its base controls.

## Gestures

- **HOLD** pins the first note on OSC1 as a bass drone, even after the key is released. OSC2 starts on the bass note, then plays and holds the latest other note struck. If HOLD starts over a chord, the lowest note becomes the bass and the highest starts on OSC2. Striking the latched bass or melody again lets it go: it sounds while the key is down and ends when the key is released. A freed bass makes the next struck note the new bass, and the melody keeps OSC2; a freed melody returns OSC2 to the bass. With both freed, HOLD stays on and the next note becomes the bass. Turning HOLD off releases the two latched notes unless their keys or the sustain pedal still hold them. HOLD works from the keys, USB MIDI and TRS MIDI and is off at power-on.
- **HOLD with ARP** keeps the whole chord: the arpeggio needs every note. A key struck while no key is down starts a new chord; a key struck while others are down joins it.
- **DELAY THROW**, REC held: the echo's send opens fully, its feedback climbs by a quarter a repeat towards the throw's own (default ~1.7, past 1 after about three repeats from FEEDBACK 50), and a tape's hiss goes onto the line, so the echo runs away into a self-oscillation even with nothing played. On HOME, K3 and K4 become REPEATS (the throw's feedback, 60–200 %) and TIME (the echo's own; the oscillation's pitch follows it, an octave up at half the time) while REC is held. On release the send and feedback return and the tail dies away. The stored send and feedback do not change; REPEATS is kept until power-off, not in presets.
- **Tremolo on REC**: while held, the tremolo dips by its own depth (default 127, kept until power-off); on HOME, K3 and K4 become its DEPTH and RATE.
- **FREEZE on REC** holds the hall as a pad while REC is held. The hall still takes in 0.3 s of sound after REC goes down, so a note struck with REC, or just after it, is caught; after that new notes sound dry over the pad. While frozen the pad is at least half wet at any HALL MIX, including 0; after release it decays at SIZE and returns to MIX over about 1.5 s. The rotary is not a REC gesture (a stored ROTARY setting becomes DELAY THROW); its speed is SPEED on its page.
- HOLD, DELAY THROW and the sequencer stay visible on their LEDs (PLAY, REC, SEQ) across page changes; SYNC shows on HOME as a mark and in the sun's flickering rays.

## Sequencer

A simple step sequencer ([voice](voice.md#sequencer)): one pattern of up to 16 steps, kept in flash, the same for every preset.

- **The page, SEQUENCER:** K1 TEMPO (40–240 BPM, GLOBAL's tempo: one setting), K2 STEPS (1–16), K3 GATE (1–100 %), K4 RATE (1/4 … 1/32). STEPS and RATE step one at a time.
- **Play:** PLAY/STOP on its page (above); it plays on when the page is left. From step 1 on our own tempo; with a MIDI clock leading, SEQ arms it and the master's START and STOP run it.
- **Transpose:** while it plays, a note struck (the keys, MIDI) moves the pattern so its first note lands on that note; the notes struck do not sound. HOLD has nothing to do meanwhile.
- **Step entry**, on its page while it is stopped: a key writes its note into the step under the cursor and sounds as usual; keys struck together (while one is down) make a two-note step, the lowest and the highest; the cursor moves on, round within STEPS, when they are all let go. MIDI notes write too. REC writes a rest and moves on (no throw); REC held 1.2 s clears every step to a rest (`SEQ CLEARED`). SELECT moves the cursor. Lowering STEPS keeps the steps past it; raising it brings them back.
- **The keys light** the notes each step plays, on every page, dark in the step's gap and on a rest; a note off the keybed lights its key an octave or more in (the FM-1's 27 keys always hold one). On the SMK-37 the pads do the same.
- **ARP and SEQ** take turns: starting the sequencer turns ARP off, turning ARP on stops the sequencer.

## Settings

The settings take the whole screen: tabs on top, a row per knob ([screen](screen.md#strip-and-settings)). They are kept in flash.

- **GLOBAL:** K1 MIDI channel, K2 clock sync (AUTO, INT), K3 tempo, K4 HOME (ORIGINAL, HORIZON, EVENT HORIZON, TWO WAVES). The animation applies to every preset. Below: the version and the audio block's worst time of the last 2 s (red over 2900 µs); under it the second core's time on its last job, the rotary and the hall's tank (`2ND CORE … US`), or `ONE CORE` when it did not start. The click on the beat and VIBE LINK (the FM-1 as a VIBE FM's controller) are out (the author: not this instrument's); their settings bytes stay, unread. The transport runs from an incoming MIDI clock.
- **OUTPUT:** K1 STEREO or MONO. MONO sends the average of left and right to both channels and narrows the rotary to zero width. The USB recording follows this setting. Kept in flash (settings version 10 adds HOME to version 9's MASTER controls).
- **BACKLIGHT** (FM-1): K1 BRIGHT, the panel's backlight 0–100 % (a pulse of up to 4 µs a scan, `fm1_led_bg`); K2 AREA: ALL, PAGES (HOME, SEL, ENV, LFO, FX, EDIT, GLO, SAVE), KEYS, or STAGE (OCT−, OCT+, PLAY, REC, SEQ, ARP). Lit LEDs keep their full brightness. Default: off.
- **SCALE GUIDE** (FM-1, OCT− + OCT+): K1 the guide on or off, K2 ROOT (C to B), K3 MODE (major, natural, harmonic and melodic minor, major and minor pentatonic, dorian, phrygian, lydian, mixolydian, locrian; Meldream's masks). With the guide on, the keys of the scale take the backlight in place of AREA's keys, at BRIGHT; at BRIGHT 0 nothing shows. Membership is by the sounding pitch, the octave included. Lighting only: every key still plays. The page shows the scale's name and an octave with its keys in gold, the root gilt.

## MIDI

Dinghy's `kit_midi.h`: channel, notes, pitch bend, mod wheel (vibrato), sustain, CC 7 volume, all notes off, program change for presets, the MIDI clock. Helios adds CC 74 cutoff, CC 71 resonance, CC 5 both glides (GLIDE 1 and GLIDE 2 together). A wider CC map is open; the FM-1 stock map uses CC 70–93 for its effects in V16 and may be worth matching. [V15 MIDI reference and V16 comparison](https://www.boog.ie/guides/fm-1/effects)

## Hardware validation

- Play a phrase. Sweep cutoff and resonance on HOME, change both footages, and throw the delay without changing pages. Hold a note while opening FX and returning with HOME; the sound continues.
- Change OSC1 and OSC2 footage from several pages. Check all four registers and the octave.
- Open ENV, LFO, FX, EDIT and GLO with their buttons. Check each K1–K4 label against what it edits and that SELECT changes pages within the mode.
- Play with one hand on the keybed. Check reach to PLAY/STOP, REC, SEQ and ARP and that their LEDs are visible in low light. Run the arpeggio under HOLD and change MODE and RATE while it plays.
- SEQUENCER: write four steps (a rest, a two-note step), play it, transpose it from the keys, change TEMPO and GATE while it plays; power off and on: the pattern is kept. With a DAW's MIDI clock, its start and stop run it on the beat.
- BACKLIGHT: BRIGHT 30 % with each AREA; labels readable in the dark, lit LEDs still clearly brighter. SCALE GUIDE: a guide on, its keys lit across octave changes; every key still sounds.
