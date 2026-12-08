# Stage UI on the M-VAVE FM-1

**Status** · Phase 2 built HOME, GLO and the performance buttons (see [what is built](#what-is-built)); the rest is the design baseline from Terracotta. Nothing here has been validated on hardware.

## Live performance

Chronos starts on HOME, ready to play. K1 controls cutoff, K2 resonance, K3 oscillator mix, K4 OSC2 detune. PRESETS and ALGORITHM set the two oscillator footages independently while playing the [voice](voice.md).

HOLD, DELAY THROW, SYNC and KILL work from any page without changing pages. ENV, LFO, FX and EDIT each open their primary page with one press; SELECT moves to the secondary page of the current mode where there is one. HOME returns to the performance view. Page changes never interrupt sounding notes or change the sound.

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

| Panel control | Chronos behaviour |
| --- | --- |
| MASTER | Output level (the platform reads it). |
| PRESETS | OSC1 footage: each step selects the adjacent register of 32′, 16′, 8′, 4′. |
| ALGORITHM | OSC2 footage, the same four registers. With OCT− or OCT+ held: transpose within ±12 semitones, OSC2 footage unchanged. |
| OCT− / OCT+ | Octave shift within ±3 on release. Both together reset octave and transpose. Dinghy's USB rescue is OCT− held at power-on (the platform's boot scan), so a reset gesture while running cannot reach it. |
| SELECT | Primary or secondary page of the current mode. |
| K1–K4 | The four parameters shown on the current page. |
| HOME | Performance view: cutoff, resonance, mix, detune. |
| ENV | Filter envelope: attack, decay, sustain, release. Secondary: envelope depth, key tracking, amp attack, amp release. |
| LFO | MOD: LFO rate, shape, depth, destination. Secondary: chorus and phaser. |
| FX | SPACE: echo time, feedback, tone, mix. Secondary: hall size, tone, mix. |
| EDIT | Oscillators: OSC1 wave, OSC2 wave, pulse width, noise. Secondary: OSC1 glide, OSC2 glide, sync, drive. |
| GLO | Global: MIDI channel, clock sync, brightness, and the kit's GLOBAL page from Dinghy. |
| PLAY/STOP | HOLD. Toggles note hold; the PLAY LED shows it. |
| REC | DELAY THROW, momentary. While held, the echo send and feedback are boosted; on release they return and the echo tail decays. The REC LED follows the button. |
| SEQ | SYNC. Toggles OSC2 hard sync (the same setting as on EDIT); the SEQ LED shows it. |
| ARP | KILL. Silences all notes and clears held notes at once. |
| SAVE | Hold to save the current sound to the selected preset slot. |
| SEL | Preset browser: SEL + PRESETS chooses a preset, release loads it. (Open: confirm on hardware that the gesture is reachable.) |
| Keybed | Notes at the current octave and transpose. |

## What is built

Phase 2 (2026-12-08), on the host and in the emulator only:

- HOME: K1 cutoff, K2 resonance, K3 mix, K4 OSC2 detune in cents. PRESETS, ALGORITHM, OCT−/OCT+ and transpose as in the control map; octave and transpose are kept in flash.
- PLAY = HOLD, REC = DELAY THROW, SEQ = SYNC, ARP = KILL, with their LEDs (PLAY, REC, SEQ; HOME and GLO light for the page).
- GLO: K1 MIDI channel, K2 clock sync, K3 tempo, K4 the click; SELECT pressed there steps VIBE LINK. Brightness is not in. The transport now runs only from an incoming MIDI clock, since PLAY is HOLD; tap tempo moved off REC with it.
- MIDI CC 74 cutoff, 71 resonance, 5 both glides.
- Phase 3 so far: FX opens SPACE · ECHO (K1 time, K2 feedback, K3 tone, K4 mix); FX again, or SELECT turned right, SPACE · HALL (K1 size shown as its RT60, K2 tone, K3 mix; K4 unused); SELECT turned left goes back to the echo. The FX LED lights on both.
- Not yet: ENV, LFO and EDIT pages (phase 3), SAVE and the preset browser on SEL (phase 4). Footages and the K1–K4 values are not stored until presets exist.

## Gestures

- **HOLD** sustains released notes from the keys, USB MIDI and TRS MIDI. New notes join the held stack under the paraphonic rules. Turning HOLD off releases every held note that has no key or sustain pedal down. HOLD is off at power-on.
- **KILL** turns HOLD off and clears the held-note stack from every source. The voice fades within one audio block; effect tails decay naturally. A key still down through KILL sounds again only after it is pressed again. The page and the stored settings stay.
- **DELAY THROW** works on any page and does not change the stored echo settings.
- **SYNC** state, HOLD and DELAY THROW stay visible on their LEDs across page changes.

## Screen layout

The top 124 rows are the stage: the [tunnel](screen.md) on HOME, a parameter graph on the other pages (envelope shape on ENV, LFO wave on LFO, echo repeats on FX, both waveforms on EDIT). Below it: the page name, K1–K4 labels and values, and value bars. The footage of the changed oscillator shows briefly when PRESETS or ALGORITHM turns, on any page.

## MIDI

Kit defaults from Dinghy (`kit_midi.h`): channel, pitch bend, mod wheel, sustain, CC 7, all notes off, program change for presets. A CC map for the voice parameters is open; the FM-1 stock map uses CC 70–93 for its effects in V16 and may be worth matching. [V15 MIDI reference and V16 comparison](https://www.boog.ie/guides/fm-1/effects)

## Hardware validation

- Play a phrase. Sweep cutoff and resonance on HOME, change both footages, and throw the delay without changing pages. Hold a note while opening FX and returning with HOME; the sound continues.
- Change OSC1 and OSC2 footage from several pages. Check all four registers, both transpose modifiers, the two-button reset, and that transpose leaves OSC2 footage alone.
- Open ENV, LFO, FX, EDIT and GLO with their buttons. Check each K1–K4 label against what it edits and that SELECT changes pages within the mode.
- Play with one hand on the keybed. Check reach to PLAY/STOP, REC, SEQ and ARP and that their LEDs are visible in low light. KILL a note held by HOLD.
- Check whether the unit has encoder push switches; nothing requires them.
