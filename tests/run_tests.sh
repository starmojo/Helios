#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Dinghy's host tests (no hardware). Run from the repo root after building, the SMK-37 first, the FM-1 last
# (both boards write the same build/ intermediates; the tests expect the FM-1 binaries):
#   BOARD=smk37 sh build.sh; BOARD=smk37 MODEL=elite sh build.sh; BOARD=smk37 MODEL=mke sh build.sh; sh build.sh
#   sh tests/run_tests.sh
# The FM-1 app on the host (tests/run_host.sh), MIDI and the SMK-37 on the host (tests/scripts), the flash map, the
# update path (ota.c, the loader, tools/fm1_install.py; from the fm1-to-smk37 kit's reference layer,
# genkigenki/sloop-fm1 smk37) and the packages.
set -e
export AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}"   # (fm1pkg_make.py: the SDK files of a package)
cd "$(dirname "$0")/.."
OUT=build/host
mkdir -p "$OUT"
CC="${CC:-cc} -O1 -Wall -Wno-unused-function"
fail=0
run() { echo "== $1"; shift; "$@" || fail=1; }

[ -f build/helios.fwsc ] || { echo "run ./build.sh first"; exit 1; }

run "FM-1 app on the host: the default script plays, screens and sound" sh tests/run_host.sh
run "SMK-37 app on the host: the default script" env BOARD=smk37 sh tests/run_host.sh
run "FM-1 MIDI: USB, the TRS jack, a clock, the channel" sh tests/run_host.sh tests/scripts/midi.txt
run "SMK-37: velocity, a pad, an outer key, the pitch wheel" env BOARD=smk37 sh tests/run_host.sh tests/scripts/smk37.txt
run "FM-1 basics: GLOBAL page, HOLD, a MIDI clock, bend, sustain, CC 7, all notes off" sh tests/run_host.sh tests/scripts/basics.txt
run "MIDI clock sync: locked to a master for 5 minutes, no drift (kit_clock.h)" python3 tests/clock_sync_test.py
$CC -Ifirmware/src -o "$OUT/audio_out_test" tests/audio_out_test.c -lm
run "the codec's 24 bits and USB audio's dithered 16: MASTER keeps the resolution (audio_out.h)" "$OUT/audio_out_test"
$CC -Ifirmware/src -Ifirmware/gen -o "$OUT/notes_test" tests/notes_test.c
run "Helios notes: one, two, three keys, any let go; legato, the shared release, glide (helios_notes.h, helios_voice.h)" "$OUT/notes_test"
$CC -Ifirmware/src -Ifirmware/gen -o "$OUT/voice_test" tests/voice_test.c -lm
run "Helios voice arithmetic: the saw's aliasing, the filters' cutoff and quiet signals, the sine, X-MOD keeps the pitch (helios_dsp.h, helios_voice.h)" "$OUT/voice_test"
$CC -Ifirmware/hal -Ifirmware/src -Ifirmware/gen -o "$OUT/sub_test" tests/sub_test.c
run "Helios sub oscillator, new waves and old presets" "$OUT/sub_test"
$CC -Ifirmware/hal -Ifirmware/src -Ifirmware/gen -o "$OUT/performance_test" tests/performance_test.c
run "Helios tap tempo, feedback and hall freeze" "$OUT/performance_test"
run "Helios phrase: C4, C4 + G4, C4 let go: OSC1 / OSC2 in the trace and in the WAV, the level" python3 tests/phrase_check.py
run "Helios hall: RT60 at two sizes, stereo, no clip, the tail ends in silence (helios_hall.h)" python3 tests/hall_check.py
run "Helios echo: each repeat quieter, darker and thinner, the tail ends in silence; a throw let go leaves an aftertaste (helios_fx.h)" python3 tests/echo_check.py
run "Helios chorus, phaser, rotary: off is mono bit for bit, on is stereo at the dry level; a loud voice through the rotary uncut (helios_mod.h)" python3 tests/mod_check.py
run "Helios MASTER: off is bit for bit, FILTER low-pass and high-pass, COMP brings the quiet up, DRIVE at an even level, MIX between (helios_master.h)" python3 tests/master_check.py
run "Helios presets: SAVE held, SEL + PRESETS + SAVE, a program change, an empty preset (INIT), a power cycle (specs/presets.md)" python3 tests/presets_check.py
run "Helios factory sounds and INIT: each loads, sounds, never clips, at an even level (specs/presets.md)" python3 tests/factory_check.py
run "Helios lights: BRIGHT, AREA, the scale guide lights its keys (GLOBAL > LIGHTS, SCALE)" python3 tests/lights_check.py
run "Helios SPACE echo spiral: a drone keeps its arm, ten arms at most, then retriggers (helios.c)" python3 tests/arms_check.py
run "Helios HOLD: OSC1 keeps the bass while OSC2 follows the melody (helios.c)" python3 tests/hold_check.py
run "Helios arpeggiator: UP a step every 125 ms, HOLD keeps the chord, DOWN over two octaves, off (helios_arp.h)" python3 tests/arp_check.py
run "Helios sequencer: four steps entered, played round at 1/16 with a rest and a two-note step, a key transposes, kept over a power cycle (helios_seq.h)" python3 tests/seq_check.py
run "Helios drive stage: BIAS brings the interval's root (f2 - f1) 20 dB up at any DRIVE, no DC, over its whole turn (helios_voice.h)" python3 tests/harm_check.py
run "Helios FILTER FM: OSC2 shakes the cutoff at an even level, bounded at full RESO (helios_voice.h)" python3 tests/mods_check.py
run "Helios resonance: RESO all the way rings 12 dB over the saw and sings over a loud note (helios_dsp.h)" python3 tests/reso_check.py
run "Helios knobs: every knob moves the sound over its whole turn: 3 dB or more, no first step that is the whole effect, not crowded into a corner (tests/knob_check.py)" python3 tests/knob_check.py
run "Helios HOME quick panel: SELECT brings other pages' knobs under K1..K4 (helios.c)" python3 tests/quick_check.py
run "Helios stage: HOLD keeps, HOLD off lets go; the screen's states as PNGs (build/host/stage-sheet.png)" python3 tests/stage_check.py
if command -v node >/dev/null && [ -f build/emu/helios.wasm ]; then
    run "Helios in the browser emulator (build/emu/helios.wasm in Node): plays, HOLD, HOLD off, the screen" node tests/emu_check.mjs
else
    echo "== browser emulator: skipped (needs node and build/emu/helios.wasm: web/emu/build.sh)"
fi
$CC -Ifirmware/hal -Ifirmware/src -o "$OUT/backup_test" tests/backup_test.c
run "backup over SysEx: HELLO, READ, ERASE, WRITE, DONE, the region guard (kit_backup.h)" "$OUT/backup_test"

$CC -DBOARD_SMK37=1 -Ifirmware/hal -o "$OUT/smk_flash_test" tests/smk_flash_test.c
run "SMK-37 flash map: settings, blobs, owner tag, slots in the store; never the head, BTIF/USRTRIM, USR, key_mac" "$OUT/smk_flash_test"
$CC -o "$OUT/smk_wheel_test" tests/smk_wheel_test.c
run "SMK-37 pitch wheel: the bend is back to 0 at rest, however slowly the wheel was moved" "$OUT/smk_wheel_test"

$CC -o "$OUT/ota_test" tests/ota_test.c
run "M-UPGRADE entry (FM-1)" "$OUT/ota_test" build/helios.fwsc
head -c 60000 build/helios.bin > "$OUT/old_app.bin"
python3 tools/fm1pkg_make.py "$OUT/old_app.bin" build/loader/ota.bin "$OUT/old.fwsc" >/dev/null
$CC -DLDR_NAME=\"HELIOS\" -DLDR_BY=\"BY\ FILIPP\ D.\" -DLDR_COLOUR=0xD566u -o "$OUT/ldr_screen_test" tests/ldr_screen_test.c   # (as tools/build.py: SCREEN_NAME, SCREEN_BY, SCREEN_COLOUR)
run "update loader's screen (from Skiff): UPDATE MODE, WRITING and its bar, UPDATE FAILED" "$OUT/ldr_screen_test" "$OUT"
$CC -o "$OUT/ldr_test" tests/ldr_test.c
run "update loader (FM-1): other app -> this build" "$OUT/ldr_test" "$OUT/old.fwsc" build/helios.fwsc

# SMK-37: the OTA staging and the loader windows on SMK-layout packages (made here from the FM-1 binaries: only the
# layout and the protocol are under test), then the real SMK packages
python3 tools/fm1pkg_make.py --board smk37 build/helios.bin build/loader/ota.bin "$OUT/smk_new.fwsc" >/dev/null
python3 tools/fm1pkg_make.py --board smk37 "$OUT/old_app.bin" build/loader/ota.bin "$OUT/smk_old.fwsc" >/dev/null
run "SMK-37 package layout (fm1pkg_make --board smk37): PRCT 0x9D000, stock region table" \
    python3 tests/smk_pkg_test.py "$OUT/smk_new.fwsc" "SMK-37 Pro_900"
$CC -DBOARD_SMK37=1 -o "$OUT/ota_test_smk" tests/ota_test.c
run "M-UPGRADE entry, SMK-37 Pro (staging 0xBB000, parm ota-SMK-37 Pro_016)" "$OUT/ota_test_smk" "$OUT/smk_new.fwsc"
for m in 1 2; do
    $CC -DBOARD_SMK37=1 -DT_MODEL=$m -o "$OUT/ota_test_smk_m$m" tests/ota_test.c
    run "M-UPGRADE entry, SMK-37 model $m (1 Elite, 2 MKE-P37): identity and parm under its name" "$OUT/ota_test_smk_m$m" "$OUT/smk_new.fwsc"
done
$CC -DBOARD_SMK37=1 -o "$OUT/ldr_test_smk" tests/ldr_test.c
run "update loader, SMK-37: app area 0x4000-0x9CFFF, protected ranges untouched" "$OUT/ldr_test_smk" "$OUT/smk_old.fwsc" "$OUT/smk_new.fwsc"
found=0
for m in ":SMK-37 Pro_96" "-elite:SMK-37 Elite_96" "-mke:MKE-P37_96"; do
    for f in build/helios*-smk37${m%%:*}.fwsc; do
        [ -f "$f" ] || continue
        found=1
        v=$(echo "$f" | sed -n 's/.*helios-\([0-9]\)\.\([0-9]\).*/\1\2/p'); v=${v:-00}
        run "SMK-37 package $f: layout, identity ${m#*:}$v, the loader marker" python3 tests/smk_pkg_test.py "$f" "${m#*:}$v"
    done
done
[ "$found" = 1 ] || echo "(no SMK-37 packages in build/: BOARD=smk37 sh build.sh first)"

run "installer (tools/fm1_install.py): FM-1 and SMK-37, install and the update-mode resume check the model" python3 tests/install_test.py

[ "$fail" = 0 ] && echo "ALL TESTS PASSED" || echo "SOME TESTS FAILED"
exit "$fail"
