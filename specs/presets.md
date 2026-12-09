# Presets

A preset is a whole sound: every voice parameter (the footages, the K1–K4 values of every page, SYNC, the effects) and its name. Octave, transpose, MIDI channel, tempo, lights and the scale guide are settings, not part of a preset.

## Gestures

| Gesture | Result |
| --- | --- |
| SEL held | The stage shows the bank: five presets, the one PRESETS points at in the middle, the loaded one marked. PRESETS no longer moves OSC1's footage while SEL is held. |
| SEL held + PRESETS | Picks a preset, 01–32. |
| SEL let go after PRESETS turned | Loads the picked preset. An empty one (`---`) loads nothing and says EMPTY. |
| SEL held + SAVE | Stores the live sound into the picked preset; letting go of SEL then loads nothing. |
| SAVE | Opens the name page (below); SAVE again goes back without storing. |
| SAVE held 0.8 s | Stores the live sound, with the name, into the preset the name page shows (its own preset unless K3 moved it), and goes back. |
| MIDI program change *n* | Loads preset *n* + 1, if it is not empty. |
| SEL tap on GLOBAL | Steps VIBE LINK, as before. Since presets, it steps on release, and only if PRESETS did not turn. |

The strip's last line confirms each action for 1.5 s: `SAVED 03 HeliOS`, `LOADED 01 HeliOS`, `EMPTY 05 ---`. HOME's overlay shows the preset's number and the live sound's name, with `*` once the sound differs from the stored preset.

Loading changes the sound under held notes; nothing is cut. Saving erases one flash sector (~50 ms): the audio may stall that long, which a SAVE press accepts (the settings, in contrast, wait for silence).

The preset loaded or saved last is a setting (settings version 4), loaded again at power-on. Live edits that were not saved are lost at power-off, as on most synths. An empty or missing bank starts with HeliOS in 01 and the rest empty.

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

A preset keeps 64 parameter bytes while the voice has fewer (`NCP`): the bytes past `NCP` are 0xFF. A byte above its parameter's range (0xFF included) loads as HeliOS has that parameter, so a parameter added later finds older presets at its factory value, and the bank's size, which `area_load` checks exactly, stays the same until 64 parameters run out. Removing or reordering `CP_*` breaks stored presets: append new parameters at the end only.

The backup page (`kit_backup.h`) carries the bank with the other blobs. The emulator keeps it in the browser's localStorage.

Tested by `tests/presets_check.py` (`tests/scripts/presets.txt`, with a power cycle: the host script's `boot`) and in `tests/emu_check.mjs`.
