# Roadmap

**Status** · 2026-12-09: phases 1 and 2 passed their exits on the host (phase 2's HOME steps by hand in a browser are still open). Phase 3 is built: the voice, chorus, phaser, tremolo, the lo-fi echo, the hall (rebuilt warmer on 2026-12-09), every page with its graph, the sun on HOME; its exit needs the Erebus comparison by ear (`tests/validation.py` renders the phrases) and the audio block measured on a device. Phase 4 is built: presets, settings, the backup tag, the identity, the loader screen, the README, the CI release. Since 2026-12-09 Helios runs on the author's FM-1 (installed with `tools/fm1_install.py` and played); the rest of phase 4's exit and the Firmware Hub's checks (install from V15 and from another firmware, leave again, an interrupted update) are the steps before the first release, 0.1. The SMK-37 packages have not run on a keyboard. The project was renamed from Chronos to Helios on 2026-12-09. Each phase ends with its exit check; the author asked for phases 3 and 4 to go ahead before the earlier exits on hardware.

## Preparation

1. Install the toolchain from the [README](../README.md) (`tools/get_toolchain.sh`) and the JieLi AC79 SDK boot files the packaging needs. Terracotta's machine lacked `AC79_SDK`; [setup-fm1-toolchain](https://github.com/DimmKirr/setup-fm1-toolchain) shows the steps. On Windows: WSL Ubuntu with `cc`, Python 3 and Pillow; the toolchain to `~/.jieli/toolchain`, the SDK (`AC79NN_SDK_V1.2.1_2023-12-13`, a shallow clone from gitee) to `~/fw-AC79_AIoT_SDK`; `.gitattributes` keeps the scripts LF so they run from the Windows checkout.
2. Build unchanged Dinghy (`./build.sh`) and run `tests/run_host.sh` and `tests/run_tests.sh`. Record the results before changing anything.
3. Clone OberVave and Meldream next to this repository and read `obv_engine.h`, `obv_fx.h` and `mel_tunnel.h` ([Sources](sources.md)).
4. Optional: install OberVave or Meldream on a spare FM-1 through the hub to confirm the platform on the target hardware revision.

## Phase 1 — Sound on Dinghy

- **Build:**
  - rename the app: `firmware/src/helios.c` replaces `dinghy.c`;
  - `APP_NAME` and `SCREEN_NAME` = `HELIOS`;
  - `helios_voice.h`, OberVave's engine reduced to one voice;
  - `helios_notes.h`, the held-note stack and the paraphonic assignment ([voice](voice.md#note-assignment));
  - the keybed, MIDI through `kit_midi.h`, and the factory sound `HeliOS` as the default.
- **Exit:**
  - a host WAV of C4, then C4 + G4, then release C4 has OSC1 and OSC2 on the expected notes;
  - the audio block is measured with `fm1_ticks()` on the host model;
  - Dinghy's tests still pass.

## Phase 2 — Stage controls and the tunnel

- **Build:**
  - HOME with K1–K4;
  - both footage encoders, the octave;
  - HOLD, KILL, DELAY THROW (with a first echo);
  - `chronos_tunnel.h` from Meldream (replaced by the sun in phase 3), driven by the voice ([screen](screen.md));
  - the browser emulator from Meldream's `web/emu`.
- **Built** (2026-12-08): HOME's K1–K4, the footages, octave and transpose, HOLD, KILL, DELAY THROW, SYNC on SEQ, a ping-pong echo from OberVave's delay (`helios_fx.h`), the tunnel, GLOBAL inside the Deco frame, and `web/emu/` (`web/emu/build.sh`, Zig's clang). `tests/stage_check.py` renders the tunnel states to `build/host/tunnel-sheet.png` and checks HOLD and KILL in the voice's trace; `tests/emu_check.mjs` runs the wasm in Node.
- **Exit:**
  - the HOME steps of the [hardware validation](stage-ui.md#hardware-validation) pass in the emulator;
  - host PNGs of the stage states listed in the screen spec.

## Phase 3 — The Erebus voice

- **Build:**
  - hard sync on SEQ;
  - two glides;
  - filter ADSR, key tracking, LFO;
  - the lo-fi echo character, chorus, phaser, reverb (all built);
  - the ENV, LFO, FX, EDIT and GLO pages with their graphs;
  - the sun's sync flicker (built: the long rays flicker).
- **Exit:**
  - the [voice validation](voice.md#validation) phrases sound right against the Erebus reference;
  - the audio block stays under half of 5.8 ms;
  - otherwise, the reverb moves to the second core.

## Phase 4 — Storage and release

- **Build:**
  - presets in blobs, with a Helios format and SAVE (built: [Presets](presets.md));
  - settings (built: version 4, the earlier versions carried over);
  - `kit_backup.h` with a Helios tag (built: `HL`);
  - package identity (built: see [Identity](#identity));
  - the loader screen (built: HELIOS in gold);
  - the README rewritten for Helios (built);
  - a CI release (built: `.github/workflows/release.yml` hands a tag `vX.Y` to the Firmware Hub's shared workflow `zvenson/fm1-build@v1`, which builds, tests, attests and releases `helios-X.Y*.fwsc`, so the hub can show "Built from source on GitHub"; a second job puts `## Helios X.Y – date` from the CHANGELOG into the release's notes; not run on GitHub yet);
  - `fmhub.json` and `docs/card.png`, the hub's card (built; the `verify` code comes with the submission).
- **Exit:** on a physical FM-1, in order:
  1. install;
  2. play;
  3. save, power cycle and reload;
  4. back up and restore;
  5. USB rescue;
  6. return to stock firmware.

## Identity

- **Package (chosen 2026-12-09, changed the same day):** `FM-1_96XY`, `SMK-37 Pro_96XY` (and the Elite's, the MKE-P37's), X.Y the release (0.1: `FM-1_9601`), `00` a dev build (`tools/build.py`: `BOARD_PREFIX`, `PRODUCT`). The first choice, `FM-1_96N`, turned out taken on the Firmware Hub (its `catalog.json` on 2026-12-09: every `FM-1_96N` belongs to another firmware, Shine On holds `FM-1_963x`–`969x`; `FM-1_960x` and `961x` were free). Four digits keep the `FM-1_9` form the installers resume. Taken by others:
  - `900` SLOOP;
  - `91N` Felucca;
  - `93N` sloopDX;
  - `9537`, `9538` OberVave (3.7, 3.8);
  - `97N` zp12;
  - `98N`;
  - `99N` Dinghy;
  - Meldream's own identity.

  The hub's submission page checks an identity again before listing.
- **Data (chosen 2026-12-09):**
  - `STORE_MAGIC` `HLOS` (0x534F4C48), defined in `helios.c` before `store.h` (Dinghy's file keeps `DNGY` as its default): a Dinghy's settings or blobs are not read, Helios starts fresh;
  - the SMK-37 `DATA_FAMILY` `HELIOS`: an SMK-37 store of another family is cleared once at boot (the kit's convention);
  - the backup tag `HL` (`BACKUP_TAG0/1`): a backup page must know it to talk to Helios.
- **Names:**
  - `helios.fwsc`, `helios-X.Y.fwsc` (built);
  - `SCREEN_COLOUR` = `C_GOLD` (RGB 212, 175, 55; RGB565 `0xD566`) (built);
  - a logo of its own, replacing `assets/logo.svg` (built: `tools/gen_logo.py`, the sun);
  - the Firmware Hub list is unchecked for the name (a GitHub search on 2026-12-08 found no FM-1 firmware named Helios).
- **Credits:** add each source to `LICENSING.md`. Felucca, SLOOP and Dinghy are already there; add OberVave, Meldream, FMEL-1 and Terracotta when code is taken.

## Risks

- **No hardware run yet.** Neither Terracotta nor Helios has run on a physical FM-1. Dinghy 0.3 was tested on one; later Dinghy versions on the host and inside OberVave.
- **CPU.** One voice, echo, chorus and reverb should fit in half the block. On the host (callgrind, the phrase with HeliOS): ~290 instructions a sample for the whole audio block with the voice in phase 1, ~410 with the echo in phase 2, ~790 (-O2) to ~870 (-Os) with the hall in phase 3, of which the hall was ~375 (the warmer hall that replaced it: ~480) (sloopDX's engines, which fit the chip, ~1000-1500); chorus and phaser at full amount add ~365, the echo's lo-fi character ~90 (a held C4 with everything on: ~1290 in all; chorus and phaser at amount 0 cost nothing). Nothing is measured on a device yet. If the device's block time runs over half, the hall is the part to move to the second core. OberVave's second core is the fallback.
- **Stage frame time.** Not measured on hardware; drawing must not delay MIDI (`LCD_IDLE`). Helios draws the stage every 50 ms and the strip only when a value changes; neither is measured on a device.
- **OberVave coupling.** Resolved for the voice: its DSP blocks came over unchanged, the voice arithmetic was rewritten around one voice. The effects (`obv_fx.h`) read OberVave's patch and tempo and share the second core's job; the echo got the same treatment in phase 2 (its delay line, slew and tone kept, the rest rewritten on the Helios patch), the chorus got it in phase 3 (`helios_mod.h`, with Terracotta's phaser); the reverb is Felucca's hall instead.
- **Factory sound.** `HeliOS` (Terracotta's `TERRACOTTA`) will change character with the new oscillators and filter; tune by ear.
