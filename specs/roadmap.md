# Release

Helios runs on an FM-1 (installed with `tools/fm1_install.py` and played). Everything in the specifications is built and passes the host tests (`sh tests/run_tests.sh`). 0.9 is the latest release (2026-12-13), a beta.

## HOME animation

On FM-1 and SMK-37, GLO → GLOBAL → K4 selects [one of four HOME animations](screen.md#home). The choice is global. New installations and upgrades start with ORIGINAL.

## Not checked on a device

- Check all four HOME animations during playback and after a power cycle on FM-1 and SMK-37.
- Listen to SUB OSC, SINE, TRI and the new ECHO on FM-1.

Released without these (the author's call for a beta); each is worth doing before the next release:

- **On a physical FM-1:** save, power cycle and reload; back up and restore; USB rescue; return to stock firmware.
- **The Firmware Hub:** an interrupted update. (Done with `tools/fm1_install.py`, 2026-12-11: Helios left for another firmware, Meldream 1.0.2, and for the stock V15, `FM-1_015`; the released `helios-0.1.fwsc` installed from each, `FM-1_9601` running.)
- **Sound:** the [voice validation](voice.md#validation) phrases against the Erebus reference, by ear.
- **CPU:** read on the device (the author, 2026-12-12, everything on with the rotary, a chord held): ~2900 µs on core 0 (at its limit: half of the 5.8 ms block), ~800 µs on the second core (the hall's tank). The rotary alone is ~1500 µs of core 0 (setBfree-fm1's figure). The hall's half-bands (0.6) add ~100 host instructions a sample to the second core's job, not yet read on the device. Oversampling the voice (docs/research/nonlinear-interaction.md §4.4) waits for room on core 0; moving the rotary to the second core would make it, at one block (5.8 ms) of latency on its sound.
- **Screen:** the [stage UI](stage-ui.md#hardware-validation) and [screen](screen.md#validation) checks on the device, the colours on a newer panel.
- **SMK-37:** its packages have not run on a keyboard (the release notes say so).

A tag `vX.Y` on GitHub builds, tests and publishes the packages (`.github/workflows/release.yml` hands it to the Firmware Hub's shared workflow `zvenson/fm1-build@v1`, which builds, tests, attests and releases `helios-X.Y*.fwsc`, so the hub can show "Built from source on GitHub"); the release's notes are the CHANGELOG's `## Helios X.Y – date` section. `fmhub.json` and `docs/card.png` are the hub's card; the `verify` code comes with the submission.

## Identity

- **Package:** `FM-1_96XY`, `SMK-37 Pro_96XY` (and the Elite's, the MKE-P37's), X.Y the release (0.1: `FM-1_9601`), `00` a build of your own (`tools/build.py`: `BOARD_PREFIX`, `PRODUCT`). Four digits keep the `FM-1_9` form the installers resume. Taken by others on the hub: `900` SLOOP, `91N` Felucca, `93N` sloopDX, `9537`/`9538` OberVave, `963x`–`969x` Shine On, `97N` zp12, `98N`, `99N` Dinghy, and Meldream's own. The hub's submission page checks an identity again before listing.
- **Data:** `STORE_MAGIC` `HLOS` (0x534F4C48), defined in `helios.c` before `store.h`, so a Dinghy's settings or blobs are not read and Helios starts fresh; the SMK-37 `DATA_FAMILY` `HELIOS` (a store of another family is cleared once at boot); the backup tag `HL` (`BACKUP_TAG0/1`).
- **Names:** `helios.fwsc`, `helios-X.Y.fwsc`; `SCREEN_COLOUR` `C_GOLD` (RGB 212, 175, 55; RGB565 `0xD566`) and `SCREEN_BY` `BY FILIPP D.` (the maker, under the name) on the loader screen; the logo `assets/logo.svg` from `tools/gen_logo.py`.
- **Credits:** every source in `LICENSING.md` ([Sources](sources.md)).

## Risks

- **CPU on the device.** On the host the audio costs ~1330 instructions a sample with two keys (sloopDX's engines, which fit the chip, ~1000–1500). The device read ~1935 µs with ARP, hall and echo on, the hall on core 0. The second core's start, its self-test and GLOBAL's times with it are not yet checked on a device: if it does not start, GLOBAL says ONE CORE and the sound is the same.
- **Stage frame time.** Helios draws the stage every 50 ms and the strip only when a value changes; drawing must not delay MIDI (`LCD_IDLE`). Not measured on a device.
- **Presets across releases.** Parameters are appended only, so older presets load; a later release may still change a sound's character.
