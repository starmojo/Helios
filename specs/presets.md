# Presets

A preset is a whole sound: every voice parameter (the footages, the K1–K4 values of every page, SYNC, the effects) and its name. Octave, MIDI channel, tempo, lights and the scale guide are settings, not part of a preset.

## Gestures

| Gesture | Result |
| --- | --- |
| SEL held | The stage shows the bank: seven presets, the one PRESETS points at in the middle, the loaded one marked. PRESETS no longer moves OSC1's footage while SEL is held. |
| SEL held + SELECT or PRESETS | Picks a preset, 01–32. |
| SEL let go after PRESETS turned | Loads the picked preset. An empty one (`---`) loads INIT and says so (below). |
| SEL held + HOME | Closes the browser and returns to the previous page with the current sound and edits. |
| SEL held + SAVE | Stores the live sound into the picked preset; letting go of SEL then loads nothing. |
| SAVE | Opens the name page (below); SAVE again goes back without storing. |
| SAVE held 0.8 s | Stores the live sound, with the name, into the preset the name page shows (its own preset unless K3 moved it), and goes back. |
| MIDI program change *n* | Loads preset *n* + 1, if it is not empty (an empty one loads nothing, INIT included: a DAW's program list should not reset the sound). |

The top line confirms each action for 1.5 s: `SAVED 03 HeliOS`, `LOADED 01 HeliOS`, `INIT 20 ---`. HOME's overlay shows the preset's number and the live sound's name, with `*` once the sound differs from the stored preset.

Loading changes the sound under held notes; nothing is cut. Saving erases one flash sector (~50 ms): the audio may stall that long, which a SAVE press accepts (the settings, in contrast, wait for silence).

The preset loaded or saved last is a setting, loaded again at power-on. Live edits that were not saved are lost at power-off, as on most synths. An empty or missing bank starts with HeliOS in 01. The factory sounds fill 02–15 whenever one of those presets is empty (at every start, in RAM until a SAVE writes the bank, so a device that already has a bank gets them too; a preset the player stored is never touched): 02 FAT BASS (two saws at 16′, drive, short filter decay), 03 GLIDE BASS (16′ and 32′, glide, resonant), 04 CROSS MOD (X-MOD 70, OSC2 at 4′), 05 DRONE (slow attack, LFO on the cutoff, X-MOD, chorus MODE 2, a long hall), 06 THROW LEAD (a long echo set up for DELAY THROW, chorus MODE 1), 07 METAL BITE (X-MOD over FILTER FM's growl; added in 0.5, so a bank from before gets it in 07 if 07 is empty). Added in 0.6, one for each corner of the voice (a bank from before gets each in its place if that place is empty): 08 ACID (one saw, the ladder near its whistle, a snappy filter envelope, slides), 09 SOFT PAD (two saws, the 12 dB filter, slow attacks, chorus MODE 1, a big hall), 10 PLUCK (a narrow pulse with a saw two octaves up, no sustain, an echo), 11 BELLS (X-MOD 85 from an off-tune pulse at 4′: partials off the harmonic series, a long fade, chorus MODE 1), 12 ORGAN (two squares an octave apart through the rotary), 13 WOBBLE (the LFO deep on a resonant cutoff), 14 WIND (no oscillator: pink noise through a ringing 12 dB filter that the keys tune, a random LFO on the cutoff), 15 STRINGS (two pulses with the LFO on their width, chorus MODE 2). SYNC LEAD was 04 and is out (the author: OSC2 synced at 4′ squealed like a ring modulator on high notes); a bank that stored it keeps it. Each is HeliOS with a few bytes changed (`FACTORY` in `helios.c`); their loudest moments sit within 10 dB of HeliOS's, so a change of preset does not jump.

INIT is what an empty preset loads: a plain start for a sound of one's own, with every colour at zero. two in-tune saws at 8′ with BLEND in the middle (both at full level), the ladder open (CUTOFF 127, RESO 0, the filter envelope's AMOUNT in the middle: none), an organ's envelope (attack 0, sustain full, a short release), no drive, X-MOD, PULL, FILTER FM, glide, LFO, VINTAGE or velocity, the echo, hall, chorus, phaser, tremolo and rotary off. It is named INIT and shows `*` (not yet stored): SAVE stores it into the empty preset it came from. The preset kept for power-on may be an empty one (picked, never stored): then INIT comes back. INIT is `FAC_INIT` in `helios.c`.

Names: a stored preset takes the live sound's name, so a sound stored into another preset keeps its name. The name page (`SAVE  NAME`) shows the name, ten letters, with the letter under edit underlined: K1 moves along it, K2 turns the letter (space, A–Z, a–z, 0–9, `- . ' # + /`), K3 picks the preset to store into. A renamed sound counts as edited (`*`). The name is drawn in the small font, which has lower case.

## Format

One bank of 32 presets in blob 0 (Dinghy's `blob_*`: one 4 KiB sector with its length, magic and CRC):

| Field | Size | Meaning |
| --- | --- | --- |
| magic | 4 | `PRE1` (0x31455250) |
| nv | 1 | parameter bytes per preset: 64 |
| n | 1 | presets: 32 |
| reserved | 2 | 0 |
| presets | 32 × 76 | each: 64 parameter bytes in `CP_*` order, then a 12-byte name, NUL-padded; an empty name is an empty preset |

A preset keeps 64 parameter bytes while the voice has fewer (`NCP`): the bytes past `NCP` are 0xFF. A byte above its parameter's range (0xFF included) loads as HeliOS has that parameter, so a parameter added later finds older presets at its factory value, and the bank's size, which `area_load` checks exactly, stays the same until 64 parameters run out. Removing or reordering `CP_*` breaks stored presets: append new parameters at the end only. A parameter taken out keeps its byte as `CP_OLD_*`, which nothing reads (the rotary's SPREAD; the others have been taken again, below); one that changed meaning keeps its place (the hall's TONE is AIR, the phaser's feedback COLOR and then SCRIPT, the phaser's DEPTH its AMOUNT, the tremolo's SPREAD its HARMONIC (on only at 1), the rotary's REFLECT the envelopes' TRIG (MULTI only at 1), GLIDE 1 GLIDE, the LFO's PITCH depth its DEPTH and its CUT depth TARGET). An old phaser COLOR past SCRIPT's range loads as HeliOS's SCRIPT ON; a tremolo SHAPE stored as SAW plays SAW again. Appended since: the phaser's TYPE, the rotary's SPEED, AMOUNT, RATE (retired since) and DRIVE. That fills the 64 bytes, so the rotary's BALANCE took a retired byte (the LFO's PWM depth); an older preset's value there loads as it is (in range, so not as HeliOS's): it shapes the rotary only once its AMOUNT is up. SPEED was SLOW / FAST (0 / 1) and is now a dial: an older preset's speed loads as the slowest, 0.5 Hz. The chorus's four switches (MODE 1–4) took four retired bytes (the second glide, SAG, the hall's MOTION, the rotary's INERTIA): an older preset's byte there loads as ON only if it held exactly 1, past 1 as HeliOS's OFF. The chorus's MODE byte was SWEEP for a while and then PULL, and is retired since PULL went out after 0.6 (`CP_OLD_PULL`): a preset that held a PULL keeps the byte, unread, and plays its oscillators free. The LFO's PITCH_TO, never on a page and always BOTH, was LFO DELAY for a while, retired before 0.1, and is now GLIDE 2 (`CP_GLIDE2`), stored as its value + 1: an older preset's 0 there loads as its GLIDE, so OSC2 glides as it did when one glide moved both (a dev build's LFO DELAY there loads as a glide one step shorter). The rotary's RATE byte, retired before 0.1, is now the noise's COLOR (`CP_NOISE_TYPE`): 0 is WHITE, the noise every older preset had, and a value past PINK loads as HeliOS's WHITE. The LFO's TARGET 3 was AMP, then PITCH 2, and is out: past TARGET's range, it loads as HeliOS's PITCH (none of the factory sounds used it). The FILTER type 2 (HP) is new; an older preset holds 0 or 1. The rotary's DOPPLER byte, retired before 0.1, is now FILTER FM (`CP_FFM`): 0, OFF, as every released preset holds it. A dev build's DOPPLER value there loads as a FILTER FM (no released build stored one). SUB LEVEL now occupies the old PULL byte. Values 128–254 store levels 1–127. Legacy values 0–127 and blank 255 load as OFF. SINE and TRI use waveform codes 4 and 5. FEEDBACK uses the retired chorus AMOUNT byte with the same encoding as SUB LEVEL. Old values 0-127 and blank 255 mean OFF. Two retired bytes remain. The sequencer's pattern is not part of a preset ([voice](voice.md#sequencer)).

The backup page (`kit_backup.h`) carries the bank with the other blobs. The emulator keeps it in the browser's localStorage.

Tested by `tests/presets_check.py` (`tests/scripts/presets.txt`, with a power cycle: the host script's `boot`), `tests/factory_check.py` (`tests/scripts/factory.txt`: every factory sound and INIT load under their names, sound, never clip, carry no DC, sit within 10 dB of HeliOS's level; INIT's filter is open) and in `tests/emu_check.mjs`.
