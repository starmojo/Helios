# Licensing

Helios, like Dinghy under it, is free software under the GNU General Public License, version 3 only (`GPL-3.0-only`, full text in
`LICENSE`). You may use, study, change and share it. If you give someone a firmware built from it, give them its
complete source under the same licence too.

## Who made what

| | |
| --- | --- |
| The platform: `firmware/hal/`, `firmware/loader/`, `crt0.S`, `app.ld`, `firmware/src/` (`usb.c`, `ota.c`, `recovery.c`, `lcd.c`, `gfx.c`, `libc.c`, `bootguard.h`, `uac_fir.h`), `tools/` | Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments ([Felucca](https://github.com/hugelton/Felucca)), with the changes of [SLOOP](https://github.com/isod89/sloop-fm1) (isod89) |
| The SMK-37 board layer: `firmware/hal/smk_input.h`, `fm1_flash_map.h`, the SMK-37 parts of `fm1_cc.h`, `fm1_flash.h`, `fm1_lcd_hw.h`, `lcd.c`, `ota.c`, `bootguard.h`, `firmware/loader/`, `tools/fm1pkg_make.py`, `tools/fm1_install.py`, `tools/build.py`; `firmware/src/smk_wheel.h`; `tests/ota_test.c`, `ldr_test.c`, `install_test.py`, `smk_wheel_test.c`, `smk_pkg_test.py` | Copyright (C) 2026 M. Geisler (genkigenki/makkuro), from [genkigenki/sloop-fm1](https://github.com/genkigenki/sloop-fm1) branch `smk37` (the reference port of the [fm1-to-smk37](https://github.com/genkigenki/fm1-to-smk37) kit) |
| The TRS MIDI IN `firmware/src/midi_uart.c` | Felucca's, as sloopDX carries it, with the ring read by content from Felucca [Salt] 0.9-salt14 by ChanceTheMaker (found by keremimo) |
| The update loader's screen: `firmware/loader/ldr_screen.c`, `tests/ldr_screen_test.c` | Copyright (C) 2026 zvenson (from OberVave, the Firmware Hub's look); the idea, a loader that draws, its 5 x 7 letters and the order of things from [Skiff](https://github.com/illuminus5/skiff) by illuminus5, GPL-3.0 |
| From OberVave: the storage (blobs, slots), `LCD_IDLE`, the SMK-37 wiring of `platform.c`, `store.h`, the pad event queue in `smk_input.h`, `tests/smk_flash_test.c`, `tests/run_tests.sh`, the CI workflow | Copyright (C) 2026 zvenson |
| From OberVave (0.6): `firmware/src/kit_clock.h` (the MIDI clock lock), `kit_midi.h`, `kit_backup.h`, `kit_mirror.h` and the mirror hooks in `lcd.c`, `MIDI_RT_HOOK` in `usb.c` and `midi_uart.c`; `tests/clock_sync_test.py`, `tests/backup_test.c` | Copyright (C) 2026 zvenson; the backup asked for by dmochen (zvenson/obervave#15) |
| The app `firmware/src/helios.c` (Dinghy's `dinghy.c`), the wiring `platform.c`, the host mode `tests/`, the docs | zvenson, as [Dinghy](https://github.com/zvenson/dinghy); Helios's changes by the Helios authors |
| Helios's DSP building blocks `firmware/src/helios_dsp.h`, its tables `firmware/gen/helios_tables.h` and their generator `tools/gen_tables.py` | Copyright (C) 2026 zvenson, from [OberVave](https://github.com/zvenson/obervave) 3.8 (`obv_dsp.h`, `tools/gen_tables.py`), trimmed to what one voice uses and changed by Helios (the ladder's gains, the drive curve, the BLEP, the filters' precision, the sine's table) |
| Helios's voice `firmware/src/helios_voice.h` | the arithmetic Copyright (C) 2026 zvenson, from OberVave 3.8's `obv_engine.h`; reduced to one paraphonic voice for Helios by the Helios authors |
| Helios's held notes `firmware/src/helios_notes.h`, `tests/notes_test.c`, `tests/phrase_check.py` | the Helios authors; the paraphonic assignment after `terra_notes` in [Terracotta](https://github.com/starmojo/Terracotta) (GPL-3.0) |
| Helios's chorus and phaser `firmware/src/helios_mod.h`, `tests/mod_check.py` | the chorus (two taps a quarter turn apart, the triangle sweep, Hermite reads) Copyright (C) 2026 zvenson, from OberVave 3.8's `obv_fx.h`; the phaser (four all-pass stages a side, its coefficient table, the stereo offset) from [Terracotta](https://github.com/starmojo/Terracotta)'s `perform.c` (GPL-3.0); reduced to one amount each by the Helios authors |
| Helios's rotary (the Leslie in `firmware/src/helios_mod.h`), its tables `firmware/gen/helios_leslie.h`, their generator `tools/gen_leslie.py`, `tools/dump_whirl.c`, `data/setbfree-whirl.txt` | setBfree's `b_whirl/whirl.c` (Copyright (C) Fredrik Kilander, Robin Gareus and others, GPL-2.0-or-later) as [setBfree-fm1](https://github.com/R-Jeb/setBfree-fm1) by R-Jeb runs it on this chip in integers (`organ_fx.h`, `tools/gen_leslie.py`, `tools/dump_whirl.c`, `data/setbfree-whirl.txt`; GPL-3.0-only, its Leslie files GPL-2.0-or-later), the tables and the generator unchanged but for the reverb's part; the drive, RATE, INERTIA, DOPPLER, BALANCE, REFLECT, SPREAD and AMOUNT around it by the Helios authors |
| The second core: `firmware/hal/fm1_cpu1.h`, `fm1_cpu1.S`, `fm1_guard_pc_open` in `fm1_guard.h`, the `.c1_text` and `.lowram` sections of `firmware/app.ld`, `cpu1_boot` in `platform.c` | Copyright (C) 2026 Charles Vestal, from [X0X](https://github.com/charlesvestal/fm1-x0x), after Melodee's dual-core audio by Kerem Kilic ([melodee](https://github.com/keremimo/melodee)), via SLOOP (Andre Rezemini) and OberVave 3.8 (zvenson), GPL-3.0 |
| Helios's MASTER `firmware/src/helios_master.h`, `tests/master_check.py` | the DJ filter, the drive and the compressor (`master_process`, `log2_q16`, `exp2_q14`) Copyright (C) 2026 zvenson, from OberVave 3.8's `obv_fx.h`; reduced to FILTER, DRIVE and COMP by the Helios authors, who also set the drive's range and its level made up, and added the compressor's MIX |
| Helios's echo `firmware/src/helios_fx.h` | the delay line, its tape slew and the feedback's tone Copyright (C) 2026 zvenson, from OberVave 3.8's `obv_fx.h`; the ping-pong echo, DELAY THROW and the lo-fi character by the Helios authors |
| Helios's sun `firmware/src/helios_sun.h` | the Helios authors; it replaced a tunnel whose mechanics came from [Meldream](https://github.com/starmojo/meldream)'s `firmware/src/mel_tunnel.h` (GPL-3.0), and keeps its palette helpers and the sparks' particle list |
| The browser emulator `web/emu/` (`fm1_web.c`, `worklet.js`, `index.html`, `build.sh`), `tests/emu_check.mjs` | from Meldream's `web/emu/` (GPL-3.0), whose idea (the device clock driven by the audio the worklet asks for) is X0X's / Felucca's / FoMni's web/emu; adapted to Helios (its controls, the Deco palette, FM-1 only) by the Helios authors |
| Helios's hall `firmware/src/helios_hall.h` | J. Dattorro's figure-of-eight tank (JAES 1997: lengths, diffusions, output taps) as OberVave's `obv_fx.h` v3.8 carries it in integers, Copyright (C) 2026 zvenson (GPL-3.0); `exp2_neg` and the half-rate, mix and sleep scheme from Felucca's HALL (Copyright (C) 2026 Leo Kuroshita, Hügelton Instruments) as Meldream's `mel_fx.c` ports it (starmojo/meldream, GPL-3.0); the warm voicing (lengths, diffusion, sway, bandwidth, damping, pre-delay, rounding) by the Helios authors |
| Helios's lights and scale guide in `firmware/src/helios.c` (`lights_apply`, `fm1_led_backlight`, the scale masks), the emulator's backlight | from [Meldream](https://github.com/starmojo/meldream)'s `firmware/src/mel.c` LIGHTS and SCALE and its `web/emu/` (GPL-3.0) |
| `tests/stage_check.py`, `tests/hall_check.py`, `tests/lights_check.py`, `tests/hold_check.py`, `tests/quick_check.py` and their `tests/scripts/`; `fmhub.json`, `docs/card.png`, `docs/helios.png` | the Helios authors |
| Helios's film `web/video/`, `tools/make_video.mjs` | the Helios authors; the panel's places from the browser emulator, the letters from the firmware's font (Terminus: see below) |

## Third-party material

| What | Licence | Where |
| --- | --- | --- |
| The screen mirror: `firmware/src/screen_mirror/` (`screen_mirror.c`, `.h`), Copyright (c) 2026 Patrick F. Kellogg, for his [FM-1 Mirror](https://github.com/pfkellogg/fm1-mirror) app | MIT | `firmware/src/screen_mirror/LICENSE` |
| Terminus font 8x16 (ter-u16n), rendered into `firmware/gen/felucca_font.h` | SIL OFL 1.1 | `assets/fonts/Terminus-LICENSE.txt` |
| JieLi AC79 SDK: `uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin` are read from your SDK checkout at build time and placed in the package; no SDK files are in this tree | Apache-2.0 | <https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK> |

## The logo

`assets/logo.svg` / `logo.png` are Helios's own: the sun of HOME, drawn by `tools/gen_logo.py` (GPL-3.0-only, as the
rest). Dinghy's logo, which carries the designburg signet (Copyright (C) designburg, all rights reserved), is no longer
in this tree.

## Trademarks

"Felucca" and "Hügelton Instruments" are names of Hügelton Instruments; "M-VAVE", "FM-1", "SMK-37" and "MKE-P37"
belong to their owners; "Erebus" and "Dreadbox" are Dreadbox's. Helios is not made or endorsed by any of them.
