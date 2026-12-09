# Stage UI on the M-VAVE FM-1

**Status** · Phase 2 built HOME, GLO and the performance buttons (see [what is built](#what-is-built)); the rest is the design baseline from Terracotta. Nothing here has been validated on hardware.

## Live performance

Helios starts on HOME, ready to play. K1 controls cutoff, K2 resonance, K3 oscillator mix, K4 OSC2 detune. PRESETS and ALGORITHM set the two oscillator footages independently while playing the [voice](voice.md).

HOLD, REC (DELAY THROW or the tremolo), SYNC and KILL work from any page without changing pages. ENV, LFO, FX and EDIT each open their first page with one press and step to the next with each press after, round to the first; SELECT turns between a mode's pages. HOME returns to the performance view. Page changes never interrupt sounding notes or change the sound.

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
| PRESETS | OSC1 footage: each step selects the adjacent register of 32′, 16′, 8′, 4′. |
| ALGORITHM | OSC2 footage, the same four registers. (A transpose with OCT held was removed on 2026-12-09: the author keeps only the octave.) |
| OCT− / OCT+ | Octave shift within ±3 on release. Both together (either first, no octave step) open SCALE, the scale guide's page, as in Meldream (the author asked for it); again: back HOME. On the SMK-37, which has no key lights, both together reset the octave. The screen does not show the octave (the author removed it from the strip). Dinghy's USB rescue is OCT− held at power-on (the platform's boot scan), so a reset gesture while running cannot reach it. |
| K1–K4 | The page's four parameters. They speed up when turned fast (the author: CUT and RES took too long to sweep): one step a detent when slow, x2 past 15 detents a second, x4 past 30, a fresh turn after a quarter second's rest starts at one step; a choice (a wave, a shape) still steps one at a time. |
| SELECT | Between the pages of the current mode. On HOME: the quick panel (the author: other knobs under the hands without leaving the sun): it steps K1–K4 through HOME's own, AMP, FILTER, DEPTH, ECHO, HALL, LFO, CHORUS, PHASER, TREMOLO, OSC, GLIDE, round both ways (the author: from HOME's own one step back is GLIDE); HOME pressed on HOME goes back to HOME's own; the strip's title says which in gilt ("ECHO") and a row of moon phases beside it shows where SELECT stands; the stage stays the sun. Kept while on other pages, in RAM only: every start is on HOME's own. REC held still puts the throw's or the tremolo's two on K3 and K4. |
| HOME | Performance view: cutoff, resonance, PITCH, detune. PITCH (the author, 2026-12-09, in place of MIX, which went to EDIT · OSC) bends both oscillators up to ±12 semitones at its ends (the author: an octave; 64 steps, 0.19 semitone a step, eased over ~45 ms), added to MIDI's bend and the SMK-37's wheel; it stays where it is turned (the author chose that over a spring back), is not part of a preset, and HOME pressed on HOME brings it back to none. |
| ENV | AMP: the amp's attack, decay, sustain, release. Again FILTER: the filter's. Again DEPTH: envelope depth, key tracking, velocity to the filter, velocity to the amp (the last two on the SMK-37 only: the FM-1's keys have no velocity, so the author had them hidden there; a preset's values still act on MIDI notes). |
| LFO | MOD: LFO rate, shape, depth, destination. Again CHORUS: rate, depth, mix. Again PHASER: rate, depth, feedback, mix. Again TREMOLO: rate, depth, shape, spread. |
| FX | SPACE: echo time, feedback, tone, mix. Again: hall size, tone, mix, mod. |
| EDIT | Oscillators: OSC1 wave, OSC2 wave, pulse width, MIX (0 OSC1 alone, 64 both full, 127 OSC2 alone). Secondary: OSC1 glide, OSC2 glide, noise, drive. Sync is on SEQ only. |
| GLO | Global: MIDI channel, clock sync, tempo, click. Again: LIGHTS (backlight brightness and area). Again: SCALE (the scale guide; also OCT− + OCT+ together). FM-1 only for LIGHTS and SCALE. |
| PLAY/STOP | HOLD. Toggles note hold; the PLAY LED shows it. |
| REC | Momentary: DELAY THROW, or the tremolo if SEL + REC chose it (SEL + REC toggles, kept in flash, the strip says which). As the tremolo: while held it dips by its own depth (default 127, kept until power-off), and on HOME K3 and K4 become DEPTH and RATE (the tremolo's). As DELAY THROW: While held, the echo's send is fully open and its feedback goes past 1 (default ~1.23), so the echo runs away into a self-oscillation that the loop's saturation holds; on HOME, K3 and K4 become THR FB (the throw's feedback, 60–140 %) and TIME (the echo's time; the pitch bends as on tape) while REC is held, MIX and FINE again on release. On release the send and feedback return and the tail dies away. The REC LED follows the button. |
| SEQ | SYNC. Toggles OSC2 hard sync (the same setting as on EDIT); the SEQ LED shows it. |
| ARP | KILL. Silences all notes and clears held notes at once. |
| SAVE | Opens the name page (K1 letter, K2 which, K3 into which preset); held 0.8 s: stores the sound there, by default its own preset. With SEL held: into the preset PRESETS picked. See [Presets](presets.md). |
| SEL | Preset browser: SEL + PRESETS chooses a preset, release loads it. SEL + REC: what REC does. (Open: confirm on hardware that the gesture is reachable.) On GLOBAL, a tap steps VIBE LINK. |
| Keybed | Notes at the current octave. |

## What is built

Phase 2 (2026-12-08), on the host and in the emulator only:

- HOME: K1 cutoff, K2 resonance, K3 mix (PITCH since 2026-12-09), K4 OSC2 detune in cents. PRESETS, ALGORITHM and OCT−/OCT+ as in the control map; the octave is kept in flash.
- PLAY = HOLD, REC = DELAY THROW, SEQ = SYNC, ARP = KILL, with their LEDs (PLAY, REC, SEQ; HOME and GLO light for the page).
- GLO: K1 MIDI channel, K2 clock sync, K3 tempo, K4 the click; SELECT pressed there steps VIBE LINK. The transport now runs only from an incoming MIDI clock, since PLAY is HOLD; tap tempo moved off REC with it.
- MIDI CC 74 cutoff, 71 resonance, 5 both glides.
- Phase 3 so far: FX opens SPACE · ECHO (K1 time, K2 feedback, K3 tone, K4 mix); FX again, or SELECT turned right, SPACE · HALL (K1 size shown as its RT60, K2 tone, K3 mix; K4 unused); SELECT turned left goes back to the echo. The FX LED lights on both.
- Phase 3, 2026-12-09: ENV opens ENV · FILTER (K1–K4 the filter's attack, decay, sustain, release, shown in ms or s); ENV again or SELECT, ENV · DEPTH AMP (K1 envelope depth ±63, K2 key tracking, K3 amp attack, K4 amp release). LFO opens MOD · LFO: K1 rate in Hz, K2 shape (TRI, SAW, RAMP, SQR, S+H, RND), K3 the depth to the destination K4 picks (PITCH, CUT, PWM, AMP; each destination keeps its own depth, and opening the page picks the first one in use). EDIT opens EDIT · OSC (K1 OSC1 wave, K2 OSC2 wave: OFF, SAW, PULSE, BOTH; K3 both pulse widths as a duty %; K4 noise); EDIT again or SELECT, EDIT · GLIDE (K1 OSC1 glide, K2 OSC2 glide, OFF or 5 ms – 5 s; K3 SYNC, the same as SEQ; K4 drive). A choice steps one per detent. The ENV, LFO and EDIT LEDs light on their pages.
- 2026-12-09, from Meldream's LIGHTS and SCALE (FM-1 only; GLO cycles GLOBAL → LIGHTS → SCALE, SELECT turns between them, the GLO LED lights on all three):
  - **LIGHTS**: K1 BRIGHT, the panel's backlight 0–100 % (a pulse of up to 4 µs a scan on Dinghy's backlight layer, `fm1_led_bg`); K2 AREA: ALL, PAGES (HOME, SEL, ENV, LFO, FX, EDIT, GLO, SAVE), KEYS, or STAGE (OCT−, OCT+, PLAY, REC, SEQ, ARP). Lit LEDs keep their full brightness. Default: off (BRIGHT 0), as before.
  - **SCALE**: K1 the guide on or off, K2 ROOT (C to B), K3 MODE (major, natural, harmonic and melodic minor, major and minor pentatonic, dorian, phrygian, lydian, mixolydian, locrian; the masks are Meldream's). With the guide on, the keys of the scale take the backlight in place of AREA's keys, at BRIGHT; at BRIGHT 0 nothing shows on the panel. Membership is by the sounding pitch: the octave included (as Meldream). Lighting only: every key still plays. The stage shows the scale's name and an octave with its keys in gold, the root gilt.
  - Both are settings in flash (settings version 3; version 2's are kept, the new ones start off). Not taken: Meldream's idle wave across the keys, which needs a change in `hal/`; Meldream's OCT− + OCT+ chord for SCALE was taken later the same day (the author); on the FM-1 the octave is reset by stepping back.
- 2026-12-09: LFO again, or SELECT, opens MOD · CHORUS PHASER: K1 the chorus's rate (0.1–5.9 Hz), K2 CHORUS (its amount), K3 the phaser's rate (0.05–30 Hz), K4 PHASER (its amount); LFO again goes back to MOD · LFO. The graph: above, the chorus's two taps over two of its cycles with a point at each; below, the phaser's notches on a 50 Hz–12.8 kHz axis where the sweep has them now (left gold, right sand), and a bar under them for the sweep's range. Bronze when the amount is 0.
- Phase 4, 2026-12-09: presets ([Presets](presets.md)): SEL held shows the bank, PRESETS picks, letting go loads; SAVE with SEL held stores there, SAVE held alone into the sound's own preset; MIDI program changes load. HOME's overlay shows `01 HeliOS`, `*` when edited.
- 2026-12-09 (the author: ADSR not found, chorus and phaser hidden, a tremolo wanted, REC to choose its job): ENV has three pages, AMP (the amp's full ADSR), FILTER, DEPTH (depth, key tracking, velocity to filter and amp); LFO four, LFO, CHORUS (rate, depth, mix), PHASER (rate, depth, feedback, mix), TREMOLO; chorus and phaser each on its own page, their mix and the phaser's feedback their own knobs now (the author); HALL's K4 is MOD. A mode's button steps through its pages and round. SEL + REC sets REC to the echo's throw or the tremolo.

## Gestures

- **HOLD** sustains released notes from the keys, USB MIDI and TRS MIDI, the last two struck (the voice plays two): a third note struck ends what HOLD kept from before the one struck just before it, so the last two sound and only their keys stay lit (the author found every key staying lit and the first two sounding). Keys still down keep their notes and join under the paraphonic rules. Turning HOLD off releases every held note that has no key or sustain pedal down. HOLD is off at power-on.
- **KILL** turns HOLD off and clears the held-note stack from every source. The voice fades within one audio block; effect tails decay naturally. A key still down through KILL sounds again only after it is pressed again. The page and the stored settings stay.
- **DELAY THROW** works on any page. It does not change the stored send and feedback; TIME turned during a throw on HOME is the echo's own TIME and stays. THR FB is a performance value, kept until power-off, not in presets.
- **SYNC** state, HOLD and DELAY THROW stay visible on their LEDs across page changes.

## Screen layout

The top 168 rows are the stage: the [sun](screen.md) on HOME, a parameter graph on the other pages (envelope shape on ENV, LFO wave on LFO, echo repeats on FX, both waveforms on EDIT). Below it, 72 rows: the page name (with the MIDI source and SYNC beside it), K1–K4 labels and values, and value bars. The footage of the changed oscillator shows briefly when PRESETS or ALGORITHM turns, on any page.

## MIDI

Kit defaults from Dinghy (`kit_midi.h`): channel, pitch bend, mod wheel, sustain, CC 7, all notes off, program change for presets. A CC map for the voice parameters is open; the FM-1 stock map uses CC 70–93 for its effects in V16 and may be worth matching. [V15 MIDI reference and V16 comparison](https://www.boog.ie/guides/fm-1/effects)

## Hardware validation

- Play a phrase. Sweep cutoff and resonance on HOME, change both footages, and throw the delay without changing pages. Hold a note while opening FX and returning with HOME; the sound continues.
- Change OSC1 and OSC2 footage from several pages. Check all four registers and the two-button octave reset.
- Open ENV, LFO, FX, EDIT and GLO with their buttons. Check each K1–K4 label against what it edits and that SELECT changes pages within the mode.
- Play with one hand on the keybed. Check reach to PLAY/STOP, REC, SEQ and ARP and that their LEDs are visible in low light. KILL a note held by HOLD.
- Check whether the unit has encoder push switches; nothing requires them.
- GLO → LIGHTS: BRIGHT 30 % with each AREA; labels readable in the dark, lit LEDs still clearly brighter. GLO → SCALE: a guide on, its keys lit across octave changes; every key still sounds.
