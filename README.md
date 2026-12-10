<p align="center"><img src="assets/logo.svg" width="96" alt="Helios"></p>

# Helios

**A live synth for the M-VAVE FM-1: one fat, paraphonic voice, played with your hands.**

Helios turns the FM-1 into a single instrument in the spirit of a two-oscillator Erebus. Two oscillators with their
own pitch and hard sync go through one resonant filter: one key plays both, two keys split them. A lo-fi echo you can
throw into self-oscillation, a hall, a chorus, a phaser and a tremolo are always under your fingers. On the screen a gold sun
moves with the sound: the oscillators are planets on their octaves' orbits and the effects are stars.

<p align="center"><img src="docs/helios.png" width="240" alt="Helios's HOME screen: a gold sun with its corona, the filter's moon over it, two planets on their orbits, two stars for the echo and the hall, the knobs CUT RES PITCH FINE below"></p>

> **Status: beta (0.1).** Helios runs on the FM-1. The SMK-37 packages are built and checked on the host but not yet
> tried on a keyboard. The sound and the controls may still change, and a later release may not read this one's
> presets ([CHANGELOG](CHANGELOG.md), [roadmap](specs/roadmap.md)). Installing firmware is at your own risk; the way
> back is always open (see [Install](#install)).

## Play

| Control | What it does |
| --- | --- |
| Keys | One key: both oscillators. Two or more: OSC1 the lowest, OSC2 the highest, one filter and envelope for both (legato). |
| K1–K4 on HOME | Cutoff, resonance, PITCH (a bend of up to ±12 semitones that stays where it is turned; HOME again: back to none), OSC2's detune. |
| PRESETS / ALGORITHM | OSC1's / OSC2's footage: 32′ 16′ 8′ 4′. |
| OCT− / OCT+ | Octave ±3 (on release); both together: the scale guide's page (again: HOME; on the SMK-37: the octave back to 0). |
| ENV | The amp's envelope (attack, decay, sustain, release); again: the filter's; again: envelope amount, key tracking (and velocity on the SMK-37); again: CHARACTER, the filter's slope (24 or 12 dB), X-MOD (OSC2 modulating OSC1's frequency) and VINTAGE (the oscillators' drift). |
| LFO | Rate, shape, depth and destination; again: chorus (rate, depth, mix); again: phaser (rate, depth, feedback, mix); again: tremolo (rate, depth, shape, spread). |
| FX | Echo: time, feedback, tone, mix; again: hall size, tone, mix, mod. |
| EDIT | Waves (saw, pulse, both, off), pulse width, the oscillators' mix; again: both glides, noise, drive. (Sync: SEQ.) |
| SELECT | Between a mode's pages. On HOME: a quick panel, K1–K4 become the amp or filter envelope, the character, the oscillators, the echo or the hall, the sun staying (seven moons show where); HOME again: back to CUTOFF RESO PITCH DETUNE. With SEL held: the presets. |
| GLO | The settings, as a list with tabs: GLOBAL (MIDI channel, clock sync, tempo, click); again, or SELECT: BACKLIGHT. The scale guide (lights the keys of a scale; every key still plays) is OCT− + OCT+. |
| PLAY | HOLD: the notes ring on after you let go. |
| REC (held) | DELAY THROW: the echo opens fully and its feedback climbs, repeat by repeat, into oscillation; on HOME, K3 and K4 then set its repeats and time. Let go: the tail dies away. Or the tremolo, full depth while held (K3 its depth, K4 its rate). |
| FX + REC | REC's job: the echo's throw or the tremolo (kept). |
| SEQ | SYNC: OSC2 hard-synced to OSC1. |
| ARP | KILL: everything stops at once. |
| SEL held + SELECT or PRESETS | Pick a preset (32; 01–07 come with sounds); let go of SEL to load it, or press SAVE meanwhile to store the sound there. |
| SAVE | Name the sound (K1 letter, K2 which, K3 into which preset); hold SAVE to store it, by default into its own preset. |

MIDI over USB and the TRS jack: notes, pitch bend, mod wheel, sustain, CC 7 volume, CC 74 cutoff, CC 71 resonance,
CC 5 glide, program change for the presets, and the MIDI clock. The FM-1 is also a USB audio input to record from.

The full control map is in [specs/stage-ui.md](specs/stage-ui.md), the sound in [specs/voice.md](specs/voice.md), the
screen in [specs/screen.md](specs/screen.md), the presets in [specs/presets.md](specs/presets.md).

## Try it in the browser

The same firmware, compiled to WebAssembly, plays in Chrome, Edge or Firefox with the computer keyboard, the mouse or a
MIDI keyboard:

```sh
python3 -m venv .venv-zig && .venv-zig/bin/pip install ziglang   # once (Windows: .venv-zig/Scripts)
sh web/emu/build.sh                                               # -> build/emu/
python3 -m http.server -d build/emu 8790                          # http://localhost:8790/
```

## Install

Take `helios-X.Y.fwsc` from the [releases](https://github.com/starmojo/Helios/releases) and install it with the
[FM-1 Firmware Hub](https://thefirmwarehub.com) in Chrome or Edge, or with Python over USB:

```sh
python3 tools/fm1_install.py helios-0.1.fwsc     # asks before it writes, restarts into Helios
python3 tools/fm1_install.py --info              # what runs on the connected FM-1
```

Back to the official firmware, or to another one, with the Firmware Hub. If Helios does not start, hold **OCT−**
while switching on: the USB rescue, no sound, only the updater.

Packages: `helios-X.Y.fwsc` for the FM-1 (identity `FM-1_96XY`, so 0.1 is `FM-1_9601`; a build of your own is
`helios.fwsc`, `FM-1_9600`), `helios-X.Y-smk37.fwsc` (and `-elite`, `-mke`) for the M-Vave SMK-37 family.

**Your data:** Helios keeps its presets and settings under its own tag in flash. It does not read what other firmwares
saved, and they do not read its presets; another firmware may overwrite them. Back up what you made on the firmware
you are on before you switch to Helios. There is no backup page for Helios's presets yet: write down a sound you want
to keep before you switch away.

## Build

Linux on x86-64 (on Windows: WSL with Ubuntu; on macOS: Docker), Python 3 with Pillow, the JieLi toolchain and three
files of the JieLi AC79 SDK:

```sh
pip3 install Pillow mido python-rtmidi
tools/get_toolchain.sh                      # JieLi's clang for the chip, to ~/.jieli/toolchain
git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 \
    https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK

BOARD=smk37 sh build.sh                     # the SMK-37 packages (MODEL=elite, MODEL=mke for the others)
sh build.sh                                 # the FM-1 last: build/helios.fwsc
sh tests/run_tests.sh                       # every host test
```

The build fails on what would brick or break an FM-1 firmware: a 64-bit division, a call into the chip ROM, too much
RAM, a register touched outside `hal/` ([docs/RULES.md](docs/RULES.md)).

Without an FM-1: `tests/run_host.sh [script]` runs the firmware on your computer, the sound as
`build/host/dinghy.wav` and the screen as PNGs; `python3 tests/stage_check.py` renders the screen's states to
`build/host/stage-sheet.png`; `python3 tests/validation.py` renders the listening phrases.

**Releases:** a tag `vX.Y` on GitHub builds, tests and publishes the packages with a build attestation
(`.github/workflows/release.yml`); the notes are the CHANGELOG's `## Helios X.Y – date` section.

## How it is made

```
firmware/src/helios.c         the app: pages, gestures, presets, settings, the screen
firmware/src/helios_voice.h   the voice (OberVave's engine reduced to one paraphonic voice), helios_notes.h the keys
firmware/src/helios_mod.h     chorus, phaser, tremolo; helios_fx.h the echo; helios_hall.h the hall
firmware/src/helios_sun.h     the sun on HOME
firmware/src/platform.c, hal/ Dinghy's platform (Felucca / SLOOP): boot, USB, MIDI, updates, audio, storage
firmware/src/kit_*.h          OberVave's basics: clock sync, MIDI, FM-1 Mirror, backup, VIBE LINK
web/emu/                      the browser emulator
```

Start with [SPEC.md](SPEC.md): it maps the specifications. The platform's own documentation is Dinghy's:
[API](docs/API.md), [rules for the chip](docs/RULES.md), [SMK-37](docs/SMK37.md),
[newer FM-1 screen](docs/NEWER-FM1-SCREEN.md).

## License

GPL-3.0-only: you may change and share it, and whoever gets the firmware gets its source. Details, credits and
third-party parts in [LICENSING.md](LICENSING.md).

Helios is built on [Dinghy](https://github.com/zvenson/dinghy) by zvenson, on the platform of
[Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita (Hügelton Instruments) as
[SLOOP](https://github.com/isod89/sloop-fm1) (isod89) carries it. The voice and the chorus come from
[OberVave](https://github.com/zvenson/obervave) (zvenson), the hall and the lights from Meldream, the design and the
phaser from [Terracotta](https://github.com/starmojo/Terracotta). "Erebus" is Dreadbox's; Helios is inspired by it,
not made or endorsed by Dreadbox.
