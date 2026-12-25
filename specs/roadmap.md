# Release

Helios runs on an FM-1 (installed with `tools/fm1_install.py` and played). Everything in the specifications is built and passes the host tests (`sh tests/run_tests.sh`). 1.5 is the latest release (2026-12-25), a beta.

## HOME animation

On FM-1 and SMK-37, GLO → GLOBAL → K4 selects [one of four HOME animations](screen.md#home). The choice is global. New installations and upgrades start with ORIGINAL.

## Not checked on a device

- Check FX + PLAY against a drummer, confirm that every ray turns red on DELAY THROW, that the fades and the moon's face stay smooth with the filter closed, and listen for changes in the frozen hall tail on long holds. Check the FEEDBACK return with high DRIVE and RESO, two-note intervals and SUB. Measure CPU on the device.

- Check all four HOME animations during playback and after a power cycle on FM-1 and SMK-37.
- Listen to SUB, SINE, TRI and the new ECHO on FM-1.
- Since 0.9 (1.0): the rotary on the second core (read on an FM-1, the author, 2026-12-14: ~2000 µs on each core with the rotary and the effects on). Play the rotary with the hall on an SMK-37 (one core: both cores' work, ~4000 µs of its 5.8 ms block). By ear: the rotary's wet one block (5.8 ms) behind its dry.

Released without these (the author's call for a beta); each is worth doing before the next release:

- **On a physical FM-1:** save, power cycle and reload; back up and restore; USB rescue; return to stock firmware.
- **The Firmware Hub:** an interrupted update. (Done with `tools/fm1_install.py`, 2026-12-11: Helios left for another firmware, Meldream 1.0.2, and for the stock V15, `FM-1_015`; the released `helios-0.1.fwsc` installed from each, `FM-1_9601` running.)
- **Sound:** the [voice validation](voice.md#validation) phrases against the Erebus reference, by ear.
- **CPU:** read on the device (the author, 2026-12-12, everything on with the rotary, a chord held): ~2900 µs on core 0 (at its limit: half of the 5.8 ms block), ~800 µs on the second core (the hall's tank). The rotary alone is ~1500 µs of core 0 (setBfree-fm1's figure). The hall's half-bands (0.6) add ~100 host instructions a sample to the second core's job, not yet read on the device. Since then the rotary went to the second core (one block, 5.8 ms, behind its dry): read again (the author, 2026-12-14, the rotary and the effects on): ~2000 µs on each core ([voice](voice.md#implementation-notes)).
- **Screen:** the [stage UI](stage-ui.md#hardware-validation) and [screen](screen.md#validation) checks on the device, the colours on a newer panel.
- **SMK-37:** its packages have not run on a keyboard (the release notes say so).

A tag `vX.Y` on GitHub builds, tests and publishes the packages (`.github/workflows/release.yml` hands it to the Firmware Hub's shared workflow `zvenson/fm1-build@v1`, which builds, tests, attests and releases `helios-X.Y*.fwsc`, so the hub can show "Built from source on GitHub"); the release's notes are the CHANGELOG's `## Helios X.Y – date` section. `fmhub.json` and `docs/card.png` are the hub's card; the `verify` code comes with the submission.

## The film

`fmhub.json`'s `video` is the film on the hub's card: `web/video/helios.mp4`, 1920 x 1080, two minutes, served by GitHub Pages. A 9:16 cut for social media is rendered beside it in `build/video/` and not kept in Git.

- Every sound is the firmware's own output, played through the panel only (keys, buttons, encoder detents, MASTER), with no processing after it: the film must not promise what an FM-1 cannot do.
- The whole FM-1 is always in the picture, its screen beside it, large. A caption, in the firmware's letters, names a function and says one checkable thing about it, then goes: the sun and the sound carry the film.
- The camera stands still: no zooms, no cuts on the beat. A page stays up long enough to be read (the shortest, the scale guide and the presets, just under two seconds), a knob turns slowly enough to be followed, and the pages a hand only passes on its way are not shown.
- Sound and picture share the emulator's clock, a chunk of audio at a time, so they cannot drift and the same sources give the same performance.
- `web/video/score.js` follows the parameters' order (`CP_*`), the knobs' acceleration, the settings' layout and the preset bank's format. A change to any of them needs a new render and a look at it.

## Identity

- **Package:** `FM-1_96XY`, `SMK-37 Pro_96XY` (and the Elite's, the MKE-P37's), X.Y the release (0.1: `FM-1_9601`), `00` a build of your own (`tools/build.py`: `BOARD_PREFIX`, `PRODUCT`). Four digits keep the `FM-1_9` form the installers resume. Taken by others on the hub: `900` SLOOP, `91N` Felucca, `93N` sloopDX, `9537`/`9538` OberVave, `963x`–`969x` Shine On, `97N` zp12, `98N`, `99N` Dinghy, and Meldream's own. The hub's submission page checks an identity again before listing.
- **Data:** `STORE_MAGIC` `HLOS` (0x534F4C48), defined in `helios.c` before `store.h`, so a Dinghy's settings or blobs are not read and Helios starts fresh; the SMK-37 `DATA_FAMILY` `HELIOS` (a store of another family is cleared once at boot); the backup tag `HL` (`BACKUP_TAG0/1`).
- **Names:** `helios.fwsc`, `helios-X.Y.fwsc`; `SCREEN_COLOUR` `C_GOLD` (RGB 212, 175, 55; RGB565 `0xD566`) and `SCREEN_BY` `BY FILIPP D.` (the maker, under the name) on the loader screen; the logo `assets/logo.svg` from `tools/gen_logo.py`.
- **Credits:** every source in `LICENSING.md` ([Sources](sources.md)).

## Risks

- **CPU on the device.** On the host the audio costs ~1100 instructions a sample with two keys, ~440 of them on the second core (sloopDX's engines, which fit the chip, ~1000–1500). The device read ~1935 µs with ARP, hall and echo on, the hall on core 0 (0.6). The second core starts on an FM-1 and GLOBAL shows both times (2026-12-14: ~2000 µs each with the rotary and the effects on); if it does not start, GLOBAL says ONE CORE and the sound is the same, all of it on core 0. With one core (the SMK-37, or a second core that did not start) the rotary and the hall on at once come near the block: ~4000 µs of 5.8 ms, the FM-1's two cores added (not yet read on an SMK-37).
- **Stage frame time.** Helios draws the stage every 50 ms and the strip only when a value changes; drawing must not delay MIDI (`LCD_IDLE`). Not measured on a device.
- **Presets across releases.** Parameters are appended only, so older presets load; a later release may still change a sound's character.
