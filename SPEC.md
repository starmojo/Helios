# Helios specifications

Helios is a live-performance synthesizer for the M-VAVE FM-1. It is one instrument: an Erebus-inspired voice with two oscillators, two-note paraphony, a resonant filter and a degrading echo, played with immediate physical control. Its look is an engraving in gold on black: HOME is a sun, the filter a moon eclipsing it, the resonance its corona, the oscillators planets on their octaves' orbits and the effects stars, all moving with the sound.

Helios is an application on [Dinghy](https://github.com/zvenson/dinghy) 0.6.1. The product name avoids Dreadbox's *Erebus* trademark; the README may describe the voice as Erebus-inspired.

## Code map

```text
firmware/src/helios.c         the app: pages, gestures, presets, settings, the screen
firmware/src/helios_voice.h   the voice; helios_notes.h the held notes; helios_arp.h the arpeggiator; helios_seq.h the sequencer
firmware/src/helios_dsp.h     oscillators, the drive curve, the filters (from OberVave's obv_dsp.h)
firmware/src/helios_mod.h     chorus, phaser, tremolo, rotary; helios_fx.h the echo; helios_hall.h the hall;
                              helios_master.h MASTER (the output filter and compressor)
firmware/src/helios_sun.h     the sun on HOME
firmware/src/audio_out.h      the last step to the DAC (24 bits, MASTER at full precision) and USB audio (dithered)
firmware/src/platform.c, hal/ Dinghy's platform: boot, USB, MIDI, updates, audio, storage; the second core
                              (hal/fm1_cpu1.*, from OberVave 3.8: the hall's tank runs there)
firmware/src/kit_*.h          Dinghy's kits: clock sync, MIDI, FM-1 Mirror, backup
tools/gen_tables.py           the generated tables, firmware/gen/helios_tables.h
web/emu/                      the browser emulator
web/cheat/                    the cheat sheet
web/video/                    the film: its score, its picture, the mp4; tools/make_video.mjs renders it
                              (all three on GitHub Pages: .github/workflows/pages.yml)
tests/                        host tests: tests/run_tests.sh runs them all
```

## Specifications

- [Voice](specs/voice.md) — sound reference, signal path, the knobs rule (every knob moves the sound), note assignment, each block's behaviour, the arpeggiator, the sequencer, the factory sound.
- [Stage UI](specs/stage-ui.md) — FM-1 panel, control map, pages, performance gestures.
- [Screen](specs/screen.md) — visual language (gold on black), the sun on HOME, the page graphs, the strip and the settings.
- [Presets](specs/presets.md) — the bank of 32 sounds, SAVE and the browser on SEL, the stored format.
- [Sources](specs/sources.md) — where each part comes from (OberVave, Meldream, Terracotta, others) and their licences.
- [Release](specs/roadmap.md) — identity, the checks not yet done on a device, open risks.

Research (proposals): [nonlinear oscillator interaction](docs/research/nonlinear-interaction.md), [a paraphonic voice of its own](docs/research/paraphonic-voice.md), [a hi-fi, more distinctive voice](docs/research/hifi-voice.md) (measured on the firmware's own fixed-point code).

Platform documentation from Dinghy: [API](docs/API.md), [rules for the chip](docs/RULES.md), [make it yours](docs/MAKE-IT-YOURS.md), [SMK-37](docs/SMK37.md), [newer FM-1 screen](docs/NEWER-FM1-SCREEN.md).

## Scope

- **In:** one voice (two oscillators, paraphony), filter and envelopes, modulation, echo and reverb, the stage gestures (HOLD, DELAY THROW), the arpeggiator, a simple step sequencer (one pattern of 16 steps), presets, the sun screen, MIDI, backup, and everything Dinghy's platform gives (updater, rescue, USB audio, storage).
- **Out:** a sequencer beyond one pattern (tracks, patterns, live recording), song chains, projects, multiple parts and mixer, mod matrix, MIDI learn, menu systems.
- **SMK-37:** the platform builds for it, with velocity on FILTER MOD; its extra controls need their own design pass.
- **No compatibility** with Terracotta, Felucca, OberVave or Meldream data. Helios has its own `STORE_MAGIC`.
