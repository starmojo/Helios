# Chronos specifications

Chronos is a live-performance synthesizer for the M-VAVE FM-1. It is one instrument: an Erebus-inspired voice with two oscillators, two-note paraphony, a resonant filter and a degrading echo, played with immediate physical control. Its look is Art Deco in gold and sand: HOME is a gilded tunnel that moves with the sound.

Chronos is an application on [Dinghy](https://github.com/zvenson/dinghy) 0.6.1. This repository started as an unchanged copy of Dinghy (commit `14cda7a`); since phase 1 the app is `firmware/src/chronos.c` with the voice in `chronos_voice.h` and the held notes in `chronos_notes.h`; phase 2 added the echo (`chronos_fx.h`), the tunnel (`chronos_tunnel.h`) and the browser emulator (`web/emu/`). The design comes from Terracotta, an earlier attempt on Felucca ([starmojo/Terracotta](https://github.com/starmojo/Terracotta), branch `terracotta-strip`).

The name is the Greek personification of time: the voice's character lives in its time-based parts, the glide, the envelopes and the echo. The product name avoids Dreadbox's *Erebus* trademark; the README may describe the voice as Erebus-inspired.

## Specifications

- [Voice](specs/voice.md) — sound reference, signal path, note assignment, parameters, factory sound.
- [Stage UI](specs/stage-ui.md) — FM-1 panel, control map, pages, performance gestures.
- [Screen: the Art Deco tunnel](specs/screen.md) — visual language (gold, sand, black), the tunnel HOME and how it follows the voice.
- [Sources](specs/sources.md) — where each part comes from (OberVave, Meldream, Terracotta, others), licences, rejected bases.
- [Roadmap](specs/roadmap.md) — phases with exit criteria, identity, risks, preparation.

Platform documentation from Dinghy: [API](docs/API.md), [rules for the chip](docs/RULES.md), [make it yours](docs/MAKE-IT-YOURS.md), [SMK-37](docs/SMK37.md), [newer FM-1 screen](docs/NEWER-FM1-SCREEN.md).

## Scope

- **In:** one voice (two oscillators, paraphony), filter and envelopes, modulation, echo and reverb, the stage gestures (HOLD, KILL, DELAY THROW, SYNC), presets, the tunnel screen, MIDI, backup, and everything Dinghy's platform gives (updater, rescue, USB audio, storage).
- **Out:** sequencer, arpeggiator, song chains, projects, multiple parts and mixer, mod matrix, MIDI learn, menu systems. A single-voice sequencer or arpeggiator may return later if the stage needs it.
- **SMK-37:** the platform builds for it; velocity and its extra controls need their own design pass and are out of scope until the FM-1 release.
- **No compatibility** with Terracotta, Felucca, OberVave or Meldream data. Chronos has its own `STORE_MAGIC`.
