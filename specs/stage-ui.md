# Stage UI on the M-VAVE FM-1

## Live performance

Helios starts on HOME, ready to play: K1 cutoff, K2 resonance, K3 ENV AMT, K4 PITCH. PRESETS and ALGORITHM set the two oscillator footages independently while playing the [voice](voice.md).

HOLD, REC (DELAY THROW or the tremolo) and SYNC work from any page without changing pages; ARP opens its page. ENV, LFO, FX and EDIT each open their first page with one press and step to the next with each press after, round to the first; SELECT turns between a mode's pages. HOME returns to the performance view. Page changes never interrupt sounding notes or change the sound.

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
| K1–K4 | The page's four parameters. One step a detent when slow, ×2 past 15 detents a second, ×4 past 30; a fresh turn after a quarter second's rest starts at one step; a choice (a wave, a shape) steps one at a time. |
| SELECT | Between the pages of the current mode; on GLO's pages, between its tabs. With SEL held: the presets. On HOME: the quick panel (below). |
| HOME | The performance view: CUTOFF, RESO, ENV AMT (FILTER MOD's K1), PITCH. PITCH bends both oscillators up to ±12 semitones (64 steps, 0.19 semitone a step, eased over ~45 ms), added to MIDI's bend and the SMK-37's wheel; it stays where it is turned and is not part of a preset. HOME pressed on HOME: back to HOME's own knobs and PITCH to none. |
| ENV | AMP ENVELOPE: attack, decay, sustain, release. Again FILTER ENVELOPE: the filter's. Again FILTER MOD, what moves the cutoff: ENV AMT (the filter envelope's amount, ±63), KEY TRK, VEL CUT and VEL AMP (velocity to the cutoff and the level; SMK-37 only, as the FM-1's keys have no velocity; a preset's values still act on MIDI notes). Again CHARACTER: FILTER (24 DB ladder or 12 DB SVF), X-MOD, VINTAGE, DETUNE (OSC2, cents). |
| LFO | LFO: rate, shape, depth, target (PITCH, CUT, PWM, AMP; each target keeps its own depth, and opening the page picks the first one in use). Again CHORUS: rate, depth, mix. Again PHASER: rate, depth, reso, mix. Again TREMOLO: rate, depth, shape, spread. |
| FX | ECHO: time, repeats, tone, mix. Again HALL REVERB: size (shown as its RT60), tone, mix, motion. |
| EDIT | OSCILLATORS: wave 1, wave 2 (OFF, SAW, PULSE, BOTH), width (both pulses, as a duty %), blend. Again GLIDE NOISE: glide 1, glide 2 (OFF or 5 ms – 5 s), noise. Again HARMONICS: DRIVE, BIAS, SAG ([voice](voice.md#drive-stage)). |
| GLO | The settings, on the whole screen: GLOBAL (MIDI channel, clock sync, tempo, click); again, or SELECT: BACKLIGHT (brightness and area). |
| PLAY/STOP | HOLD (below). The PLAY LED shows it. |
| REC | Held: DELAY THROW, or the tremolo if FX + REC chose it (FX held, REC pressed: toggles, kept in flash; FX then steps its pages on release). The REC LED follows the button. |
| SEQ | SYNC: OSC2 hard-synced to OSC1; the SEQ LED shows it. |
| ARP | The [arpeggiator](voice.md#arpeggiator): pressed while it is off, it turns on and opens ARPEGGIATOR; pressed on that page, it turns off; pressed on another page while on, it only opens the page. The page: MODE, RATE, OCTAVES, GATE; kept in flash with the settings, not in a preset. It is off at every start. The ARP LED shows it on. |
| SAVE | Opens the name page (K1 the place, K2 the letter, K3 the preset to store into); held 0.8 s: stores the sound there. With SEL held: into the preset picked. See [Presets](presets.md). |
| SEL | Held: the preset browser; SELECT or PRESETS picks, release loads. On GLOBAL, a tap steps VIBE LINK. |
| Keybed | Notes at the current octave. |

ENV, LFO, FX, EDIT, GLO and HOME light their LEDs on their pages.

## Quick panel

On HOME, SELECT steps K1–K4 through other pages' knobs while the sun stays: HOME's own, AMP ENVELOPE, FILTER ENVELOPE, CHARACTER, OSCILLATORS, ECHO, HALL REVERB, round both ways. FILTER MOD, LFO, CHORUS, PHASER, TREMOLO, GLIDE NOISE and HARMONICS are a mode button away. A row of seven moon phases over the knobs shows where SELECT stands; turning SELECT (or HOME on HOME) shows the panel's page name at the top for 1.5 s. HOME pressed on HOME goes back to HOME's own. The place is kept while on other pages, in RAM only: every start is on HOME's own.

## Gestures

- **HOLD** sustains released notes from the keys, USB MIDI and TRS MIDI, the last two struck (the voice plays two): a third note struck ends the oldest one HOLD kept, so the last two sound and only their keys stay lit. Keys still down keep their notes and join under the paraphonic rules. Turning HOLD off releases every held note that has no key or sustain pedal down. HOLD is off at power-on.
- **HOLD with ARP** keeps the whole chord: the arpeggio needs every note. A key struck while no key is down starts a new chord; a key struck while others are down joins it.
- **DELAY THROW**, REC held: the echo's send opens fully, its feedback climbs by a quarter a repeat towards the throw's own (default ~1.7, past 1 after about three repeats from FEEDBACK 50), and a tape's hiss goes onto the line, so the echo runs away into a self-oscillation even with nothing played. On HOME, K3 and K4 become REPEATS (the throw's feedback, 60–200 %) and TIME (the echo's own; the oscillation's pitch follows it, an octave up at half the time) while REC is held. On release the send and feedback return and the tail dies away. The stored send and feedback do not change; REPEATS is kept until power-off, not in presets.
- **Tremolo on REC**: while held, the tremolo dips by its own depth (default 127, kept until power-off); on HOME, K3 and K4 become its DEPTH and RATE.
- SYNC, HOLD and DELAY THROW stay visible on their LEDs across page changes.

## Settings

The settings take the whole screen: tabs on top, a row per knob ([screen](screen.md#strip-and-settings)). They are kept in flash.

- **GLOBAL:** K1 MIDI channel, K2 clock sync (AUTO, INT), K3 tempo, K4 the click on the beat. Below: the version, the audio block's worst time of the last 2 s (red over 2900 µs) and VIBE LINK (SEL steps it). The transport runs from an incoming MIDI clock.
- **BACKLIGHT** (FM-1): K1 BRIGHT, the panel's backlight 0–100 % (a pulse of up to 4 µs a scan, `fm1_led_bg`); K2 AREA: ALL, PAGES (HOME, SEL, ENV, LFO, FX, EDIT, GLO, SAVE), KEYS, or STAGE (OCT−, OCT+, PLAY, REC, SEQ, ARP). Lit LEDs keep their full brightness. Default: off.
- **SCALE GUIDE** (FM-1, OCT− + OCT+): K1 the guide on or off, K2 ROOT (C to B), K3 MODE (major, natural, harmonic and melodic minor, major and minor pentatonic, dorian, phrygian, lydian, mixolydian, locrian; Meldream's masks). With the guide on, the keys of the scale take the backlight in place of AREA's keys, at BRIGHT; at BRIGHT 0 nothing shows. Membership is by the sounding pitch, the octave included. Lighting only: every key still plays. The page shows the scale's name and an octave with its keys in gold, the root gilt.

## MIDI

Dinghy's `kit_midi.h`: channel, notes, pitch bend, mod wheel (vibrato), sustain, CC 7 volume, all notes off, program change for presets, the MIDI clock. Helios adds CC 74 cutoff, CC 71 resonance, CC 5 both glides. A wider CC map is open; the FM-1 stock map uses CC 70–93 for its effects in V16 and may be worth matching. [V15 MIDI reference and V16 comparison](https://www.boog.ie/guides/fm-1/effects)

## Hardware validation

- Play a phrase. Sweep cutoff and resonance on HOME, change both footages, and throw the delay without changing pages. Hold a note while opening FX and returning with HOME; the sound continues.
- Change OSC1 and OSC2 footage from several pages. Check all four registers and the octave.
- Open ENV, LFO, FX, EDIT and GLO with their buttons. Check each K1–K4 label against what it edits and that SELECT changes pages within the mode.
- Play with one hand on the keybed. Check reach to PLAY/STOP, REC, SEQ and ARP and that their LEDs are visible in low light. Run the arpeggio under HOLD and change MODE and RATE while it plays.
- BACKLIGHT: BRIGHT 30 % with each AREA; labels readable in the dark, lit LEDs still clearly brighter. SCALE GUIDE: a guide on, its keys lit across octave changes; every key still sounds.
