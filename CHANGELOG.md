# Changelog

Every Dinghy release. The packages and their build attestations are on the
[releases page](https://github.com/zvenson/dinghy/releases); the Firmware Hub installs them
([thefirmwarehub.com](https://thefirmwarehub.com)). Identity: FM-1_99Y (SMK-37 Pro_99Y) for release 0.Y.

## Helios – Unreleased

**Helios starts from Dinghy 0.6.1.** Specifications for the instrument, before any code changes:
[SPEC.md](SPEC.md), with the voice, the stage UI, the Art Deco tunnel screen, the sources (OberVave's engine, Meldream's tunnel,
Terracotta's design) and the roadmap in `specs/`.

**Phase 1: sound on Dinghy.** The sine example is gone; the keys and MIDI play the Helios voice.

- **One paraphonic voice from OberVave's engine** (`firmware/src/helios_voice.h`, `helios_dsp.h`): two PolyBLEP
  oscillators (saw, pulse, saw + pulse) with hard sync, X-MOD and noise, DRIVE into a tanh, the four-pole ladder
  (LP24) or the SVF (LP12), filter and amp ADSRs with RC curves, an LFO. One filter and amplifier for both oscillators;
  each oscillator has its own glide and its own drift.
- **Paraphony** (`helios_notes.h`): keys, USB and TRS MIDI share one held-note stack after the sustain pedal. One key:
  both oscillators; two or more: OSC1 the lowest, OSC2 the highest; a new key does not retrigger the envelopes; after
  the last key the pitches stay for the release. Footage, OSC2's detune, transpose, bend and the LFO are added after the
  glide, so a glide never dips.
- **HeliOS** (Terracotta's TERRACOTTA, renamed) is the sound at power-on (saw 8', square 16' +8 cents, LP24, light drive), peaking near -3 dBFS
  through a soft output stage. The echo came in phase 2.
- **The audio block's time** (`fm1_ticks()`) in GLOBAL's title, the worst of 2 s; the host prints its own. Measured on
  the host with callgrind: the whole `app_audio` ~290 instructions a sample with two keys held, the voice alone
  ~260-320 (Dinghy's sine: ~80; sloopDX's engines, which fit, ~1000-1500). Not yet measured on a device.
- Names: `firmware/src/helios.c`, `APP_NAME` and the loader's `SCREEN_NAME` = HELIOS. The packages, the identity
  (FM-1_990) and `STORE_MAGIC` stay Dinghy's until phase 4.
- Tests: `tests/notes_test.c` (one, two, three keys, any let go, panic, legato, release, glide) and
  `tests/phrase_check.py` (C4, C4 + G4, C4 let go: the oscillators in the trace and in the WAV, the level), both in
  `tests/run_tests.sh`.
- `.gitattributes`: LF line endings, so the scripts run from a Windows checkout in WSL.

**Phase 2: stage controls and the tunnel.** HOME is the Art Deco tunnel; the panel plays the voice live.

- **HOME**: K1 cutoff, K2 resonance, K3 the oscillators' mix, K4 OSC2's detune (cents). **PRESETS** = OSC1's footage,
  **ALGORITHM** = OSC2's (32' 16' 8' 4'); with OCT- or OCT+ held, ALGORITHM transposes (+-12). **OCT- / OCT+** step
  the octave on release (+-3, was +-2); both together reset octave and transpose. Octave and transpose are kept in flash
  (the transpose in the settings' spare byte; same `SET_VER`).
- **Performance buttons**, on any page, with their LEDs: **PLAY = HOLD** (notes from keys and MIDI stay after release;
  off lets go of what no key or pedal holds), **REC = DELAY THROW** (held: the echo's send and feedback open; let go,
  the tail rings), **SEQ = SYNC** (OSC2 hard-synced), **ARP = KILL** (HOLD off, every held note gone within a control
  block, the pedal's notes too; the echo's tail is left). PLAY no longer starts the transport and REC no longer taps the
  tempo: the transport runs from an incoming MIDI clock.
- **The echo** (`firmware/src/helios_fx.h`): OberVave's delay line with its tape slew and a low-pass in the feedback,
  as a ping-pong after the voice; HeliOS has it at about a quarter (time ~370 ms, feedback 50). It sleeps 30 s after
  its send closes. On the host, the whole audio block is now ~410 instructions a sample (callgrind, the phrase).
- **The tunnel** (`firmware/src/chronos_tunnel.h`, since replaced by the sun, the mechanics from Meldream's `mel_tunnel.h`): twelve portals in gold
  fading to bronze, their shape from the two waveforms morphed by MIX, the twist from the detune, the spacing from the
  footages, the depth of gold from the cutoff; a sunburst whose rays grow with resonance and turn with the travel; a
  wave per note struck; sparks from the echo and a burst on DELAY THROW; HOLD keeps the waves lit, KILL cuts them.
  The overlay: the sound's name, the footages, HOLD / SYNC / THROW. Below it, the page and K1–K4 with values and bars.
  GLOBAL sits in a stepped gold frame with the audio block's time. 20 frames a second, in the main loop.
- **MIDI CC** 74 cutoff, 71 resonance, 5 both glides.
- **The browser emulator** (`web/emu/`, from Meldream's): the firmware compiled to WebAssembly with Zig's clang and
  played from a page (mouse, computer keyboard, Web MIDI). `platform.c` is unchanged: the web build goes through
  `tests/host.c`. The main loop is now `app_init()` + `app_loop()`.
- Tests: `tests/stage_check.py` (HOLD keeps two notes after the keys are let go, KILL ends them; the tunnel's states to
  `build/host/tunnel-sheet.png`), `tests/emu_check.mjs` (the wasm in Node: plays, HOLD, KILL, the screen; skipped
  without node or a built emulator). `tests/phrase_check.py` checks the voice dry (`HOST_CFLAGS=-DHELIOS_DRY`) and the
  echo's tail separately.

**Renamed: Chronos is now Helios** (2026-12-09; the repository is [starmojo/Helios](https://github.com/starmojo/Helios)).
The sources (`helios.c`, `helios_*.h`, `helios_tables.h`), the name on the screen and the update loader's screen, the
factory sound (HeliOS), the emulator (`build/emu/helios.wasm`) and the documents follow. The package identity,
STORE_MAGIC and the output file names stay Dinghy's until phase 4.

**Phase 4, under way: presets.**

- **32 presets** in blob 0 ([specs/presets.md](specs/presets.md)): SEL held shows the bank on the stage and PRESETS
  picks one, letting go of SEL loads it; SAVE with SEL held stores the sound there; SAVE held 0.8 s stores it into its
  own preset; a MIDI program change loads. HOME's overlay shows the preset's number and name, `*` once edited, and the
  strip confirms (`SAVED 03 HeliOS`). The last preset comes back at power-on (settings version 4; version 3's kept). A
  preset keeps 64 parameter bytes, room for parameters to come (they load at HeliOS's values from older presets).
  On GLOBAL, SEL now steps VIBE LINK on release.
- The emulator keeps the bank in the browser (Shift = SEL, P = SAVE on the computer keyboard).
- **DELAY THROW to the edge**: REC held now opens the echo's send fully and its feedback past 1 (default ~1.23), so
  it self-oscillates, held by the loop's saturation; on HOME, K3 and K4 turn into the throw's feedback (60-140 %) and
  the echo's TIME while REC is held (the pitch bends like tape), MIX and FINE again when it is let go.
- **Naming a sound**: SAVE opens the name page (`SAVE  NAME`): K1 the letter, K2 which (space, A-Z, a-z, 0-9,
  `- . ' # + /`), K3 the preset to store into, its own by default; SAVE held 0.8 s stores and goes back, SAVE again
  goes back without storing. A renamed sound counts as edited.
- **Helios's own identity**: packages `helios.fwsc` (`helios-X.Y.fwsc` on a release) and `helios-smk37*.fwsc`,
  identity `FM-1_96N` / `SMK-37 Pro_96N` (N the release's minor, 0 a dev build), `STORE_MAGIC` "HLOS", the data
  family HELIOS, the backup tag HL. Nothing saved by Dinghy or another firmware is read.
- **The update loader's screen** says HELIOS in gold; **the CI release** builds and names the Helios packages.
- **A logo** (`assets/logo.svg`, `.png`, from `tools/gen_logo.py`): a gold sun with an orbit and a ringed planet;
  the README is rewritten for Helios, with a HOME screenshot (`docs/helios.png`).
- **The sun shows more of the sound**: the moon is the filter (it slides over the sun as CUTOFF closes, a full
  eclipse at 0), the corona's fine rays the resonance (short and dim at 0, long and bright as it rises), the long rays
  the amp; the planets show their wave (a ringed disc for a saw, a disc lit as far as the pulse width for a pulse);
  the effects are stars (ECHO, HALL, CHORUS, PHASER), shown while their mix is above 0.
- **A new reverb** (`helios_hall.h`, the author: the hall was metallic and flat): Dattorro's figure-of-eight tank (a
  Lexicon 224-style hall, as OberVave carries it) at 22.05 kHz with its lengths x 1.4, set for warmth after S.
  Costello's notes (Valhalla DSP blog): moderate diffusion, the tank's two allpasses swaying slowly, a ~7 kHz bandwidth,
  the highs damped in the loop, 20 ms of pre-delay, only the rumble below ~120 Hz cut. SIZE (RT60), TONE and MIX as
  before; HALL's K4 is new, MOD (how far the tank sways). 47 kB of the pool; ~110 instructions a sample more than the
  old hall on the host (~480 for the hall).
- **A tremolo** (`helios_mod.h`), on LFO's last page `MOD  TREMOLO`: RATE 0.5-20 Hz, DEPTH, SHAPE (SINE, SQR, SAW: a
  chop), SPREAD (0 a tremolo, 127 an auto-pan); after chorus and phaser, before the echo. Off it is the dry bit for bit.
- **The amp's full ADSR on the panel**: ENV opens `ENV  AMP` (attack, decay, sustain, release), again `ENV  FILTER`,
  again `ENV  DEPTH` (envelope depth, key tracking, velocity to the filter and to the amp). The voice had the amp's
  decay and sustain; the panel showed only attack and release.
- **SEL + REC** chooses what REC does while held (kept in the settings, version 5): the echo's throw, or the tremolo
  (thrown in at DEPTH 127 by default; on HOME, K3 and K4 then set that depth and the tremolo's RATE).
- **Modulation on the sun**: the LFO moves what it modulates (PITCH bobs the sun, CUT brightens the moon's glow, PWM the pulse
  planets' lit part, AMP the disc's size); CHORUS sways the fine rays, PHASER sweeps two dark notches round the corona,
  TREMOLO dims the disc and, with SPREAD, leans it to the louder side; the tremolo's star at the top.
- **Chorus and phaser apart**: `MOD  CHORUS` (rate, depth, mix) and `MOD  PHASER` (rate, depth, feedback, mix), each
  with its graph; until now they shared a page and one amount each. Older presets get the new knobs at their factory
  values.
- **SPACE shows the echo and the hall live** (the author: the old graphs played once a note and then stood still),
  each chosen from mock-ups: the echo is a spiral galaxy of dim threads: each note struck takes one of ten arms (the
  oldest is retriggered past ten) and pulses of light run out along it, a glowing stretch as long as TIME, one at the
  strike and another every TIME while the note is held, fading repeat by repeat (a meteor shower, then an orbit of
  beads, read badly; beads turned to mush under a throw); the hall a planet's magnetic field whose lines are moments
  of the tail, inner early, outer late, each lit by how loud the hall was that long ago; it lives while it sounds:
  crests roll outward through the lit lines and gilt grains flow along them, pole to pole (rings before it stood
  still); each knob shows as what it does (TONE the late lines' colour and life, MIX the field's brightness, MOD the
  grains: none at 0, more and faster as it rises); the planet stands still, banded, with aurorae over its poles.
- **The echo is mono** (the author plays Helios into one input, where the ping-pong lost every other repeat): one
  line, the same repeats in both channels, half the memory (64 kB of the pool back).
- **HOME's K3 is PITCH** (the author): a bend of up to +-12 semitones at its ends that stays where it is turned, eased
  over ~45 ms, added to MIDI's bend; HOME pressed on HOME brings it back. MIX moved to EDIT · OSC (K4, in place of
  NOISE); NOISE moved to EDIT · GLIDE (K3, in place of SYNC, which stays on SEQ).
- **K1..K4 speed up when turned fast** (the author: CUT and RES took too long): x2 past 15 detents a second, x4 past 30,
  one step a detent when slow; checked in `tests/quick_check.py`.
- **On the FM-1 the DEPTH page hides VEL F and VEL A** (its keys have no velocity; a preset's values still act on MIDI
  notes).
- **SELECT's place on HOME as the moon's phases** (the author): the strip's title moves left (HOME, or the quick
  panel's page in gilt) and a row of small moons, full for HOME's own, then waning, new, waxing, shows where SELECT is;
  the MIDI source and an external clock (CLOCK) move to the stage's bottom right on HOME.
- **HOME's quick panel** (the author): SELECT turned on HOME brings another page's knobs under K1..K4 (AMP, FILTER,
  DEPTH, ECHO, HALL, LFO, CHORUS, PHASER, TREMOLO, OSC, GLIDE) while the sun stays, round both ways; HOME pressed on
  HOME goes back to its own knobs; the strip names the page, "ECHO" and so on. `tests/quick_check.py`.
- **One style on every page** (a design review): axes are dim bronze rules with ticks, curves 2 px gold (a second
  channel sand), hatching dim, and what runs now a gilt bead in a faint ring instead of a square; HOME's HOLD, SYNC
  and THROW marks moved below the orbits.
- **ENV FILTER and DEPTH show the filter** (the author could not tell them from AMP): the curve starts from CUT (a
  dashed line across the middle) and rises by DEPTH as the voice adds it, brighter up and darker down, flat at DEPTH 0 with a word that
  says so; a bar from DARK to BRIGHT at the left.
- **More room for the drawings** (the author): the strip under the stage is 72 px (the page name with USB/TRS left
  and SYNC right, a message such as SAVED in the name's place, then K1..K4), so the stage is 240 x 168 and every page
  grew into it: the sun, its orbits (taller ellipses) and flares, the echo's galaxy (arms 70 px), the hall's field,
  the envelopes, waves, phaser, tremolo, oscillators, scale keys, presets, name and GLOBAL. The stage sends 40 % more
  pixels (about 54 ms a frame at 12 MHz instead of 40): nearer 15 frames a second on the device, not yet measured.
- **The hall's planet is a sun** (the author): a gold disc glowing with the voice in a clear ring of sky the field
  lines rise out of, a halo of thin rings that brightens and spreads with the hall; the aurorae over the poles are gone
  (fine rays, tried first, looked like hair among the lines).
- **OCT- + OCT+ together open the scale guide** (SCALE), as in Meldream (the author); again: back HOME. They no longer
  reset the octave on the FM-1 (the SMK-37, with no key lights, still does). `tests/scripts/lights.txt` opens it so.
- **TIME moves like a tape motor** (`helios_fx.h`, the author: turning TIME in a throw should swoop like a delay
  pedal): the read point eases to the new time with ~190 ms of inertia, at most an octave up or two down, instead of
  a constant half-sample slew that gave a short fixed blip per detent.
- **The transpose is gone** (the author keeps only the octave): ALGORITHM is OSC2's footage whether or not an OCT
  button is held, the strip shows neither the transpose nor the octave, both OCT buttons reset the octave; a transpose saved by an
  earlier build is dropped (its settings byte stays, always 0).
- **The moon glows with the filter**: CUTOFF places it on the sun's level, as before (an arc was tried); the filter
  envelope and the LFO's CUT light a glow round it, faint at rest, bright as they move the cutoff (the moon following
  them jumped at the sun and was dizzying).
- The modes now have up to four pages; a mode's button steps through them and round, SELECT within them.
- Fixed: HOLD kept every note struck (all keys stayed lit, and the voice, playing the lowest and the highest, stayed
  on the first two); it now keeps the last two struck, keys still down keep theirs (`tests/hold_check.py`).
- Fixed: on SPACE ECHO a second key on top of a held drone got no arm of its own (the drone's arm counted as free
  once its strike was older than the echo's life). `tests/arms_check.py`.
- Fixed: a footage's glow, and now the strip's messages, could end at once when started on an even millisecond.
- Tests: `tests/presets_check.py` (the host script's new `boot`: a power cycle with the flash kept; a rename), and a save in
  `tests/emu_check.mjs`; `tests/hall_check.py` holds the new reverb to the same RT60, stereo and silence checks;
  `tests/scripts/stage.txt` shoots the three ENV pages and the tremolo.

**Phase 3, under way: the hall, the lo-fi echo, SPACE, ENV, LFO, EDIT, chorus and phaser, and the sun.**

- **The sun on HOME** (`firmware/src/helios_sun.h`) replaces the Art Deco tunnel, and the stage frame, rules,
  chevrons and beads are gone: a gold sun drawn like an engraving on black. It breathes with the amp; 120 fine rays
  (cutoff: bronze to gold; OSC2's detune makes them shimmer) and 24 long rays (resonance: longer; straight for a pulse,
  flames for a saw) turn with the pitch; MIX slides a dark moon over it up to a full eclipse; OSC1 and OSC2 are planets
  on their footages' orbits; a struck note sends a flare; HOLD gilds the rim and the rays, SYNC makes them flicker; the
  echo throws dust. `tests/scripts/tunnel.txt` is now `stage.txt`, rendered to `build/host/stage-sheet.png`.
- **LIGHTS and the scale guide, from Meldream** (FM-1): GLO again opens LIGHTS (BRIGHT 0-100 %, AREA: all, the page
  buttons, the keys, or the stage buttons), again SCALE (the guide on, ROOT, one of 11 scales and modes: the scale's
  keys keep the backlight, by the sounding pitch; every key still plays). Saved in flash (settings version 3, version
  2's carried over). The emulator shows the backlight. Meldream's idle wave is not taken (it needs a hal/ change).
  `tests/lights_check.py` checks the pulse, the guide's keys and AREA.
- Three other looks were built and compared (an eclipse print, the moon's phases, an orrery); the author kept the
  sun above. The overlay's text sits on small black plates, so the rays may pass under it.
- **ENV, LFO and EDIT pages** with their graphs: ENV · FILTER (attack, decay, sustain, release) and ENV · DEPTH AMP
  (depth, key tracking, amp attack, amp release), the envelope drawn with a point riding it; MOD · LFO (rate in Hz,
  shape, the depth to the destination K4 picks: pitch, cutoff, pulse width, amp), its wave and phase; EDIT · OSC (both
  waves, pulse width, noise) and EDIT · GLIDE (both glides, SYNC, drive), the two waveforms with sync and footage. The
  ENV, LFO and EDIT LEDs light on their pages. Times show in ms or s, the LFO in Hz.

- **The echo's lo-fi character** (`helios_fx.h`), fixed, no knob: a ~55 Hz high-pass in the feedback beside TONE's
  low-pass, each pass onto the line through a tanh driven x2 and cut to 11 bits (a normal send stays clean, a thrown
  echo grits; the grain grows with each repeat; the tail ends in exact silence instead of a hum of the last bits), and
  a slow wow of up to 0.15 % of the time (~3 cents). ~90 instructions a sample more on the host. Tests:
  `tests/echo_check.py` (ping-pong; each repeat quieter, darker, thinner; the silent end).
- `tests/validation.py` renders the voice validation's three phrases on the host (a dry detuned bass, a hard-sync
  lead with a filter sweep, a phrase through the echo and DELAY THROW) for the comparison with the Erebus by ear.
- **Chorus and phaser** (`firmware/src/helios_mod.h`) after the voice, before the echo: OberVave's stereo chorus (two
  taps a quarter turn apart, 0.1-5.9 Hz) and Terracotta's phaser (four all-pass stages a side, the right a quarter of
  the sweep behind, 0.05-30 Hz). LFO again opens MOD · CHORUS PHASER: K1/K3 the rates, K2 CHORUS and K4 PHASER the
  amounts (each sets depth, mix and, for the phaser, feedback together), with a graph of the chorus's taps and the
  phaser's moving notches. At 0 they do not run (HeliOS: both 0, unchanged). The echo now takes both channels. Both at
  full add ~365 instructions a sample on the host. Tests: `tests/mod_check.py` (mono bit for bit when off, stereo at
  the dry level when on, no clip).

- **A hall reverb** (`firmware/src/helios_hall.h`): Felucca's HALL as Meldream carries it, at 22.05 kHz: two
  diffusers, eight lines feeding each other through a Paley matrix, four of them drifting, four through TONE's low-pass.
  SIZE sets RT60 = 0.5 s x 2^(SIZE / 30) (0.5 .. 9.4 s), TONE dark to bright, MIX squared up to all wet. It comes after
  the echo; the bass below ~450 Hz is halved on its way in, so the dry voice keeps the low end. It sleeps 25 s after its
  input fell silent. HeliOS has a little of it (~2.8 s, about 8 % wet).
- **FX = SPACE**: the echo's page (K1 time, K2 feedback, K3 tone, K4 mix) and, FX again or SELECT turned, the hall's
  (K1 size as its RT60, K2 tone, K3 mix), with their graphs (the repeats, the reflections), which
  fill in as a struck note is heard. The FX LED lights on them.
- On the host the whole audio block is ~790 instructions a sample (-O2; ~870 -Os), the hall ~375 of it; sloopDX's
  engines, which fit, ~1000-1500. Not measured on a device.
- Tests: `tests/hall_check.py` (RT60 at SIZE 75 and 30 within 25 %, a stereo tail, no clip, the tail ends in silence).

## 0.6.1 – 2026-11-26

**The newer FM-1s' screen.** The units with the FM-1 / M-VAVE logo under the screen (most with the UC25HQ80 flash,
0xB36014) showed washed-out colours, no reds, or a blank screen. Until now Dinghy sent the ST7789V only a reset, the
colour format, the scan direction and inversion; everything else stayed at the panel's own defaults, which the first
FM-1s happen to get right and the newer panels do not.

- **M-VAVE's own register values, in M-VAVE's order** (`firmware/src/lcd.c`): display off, sleep out, porch, gate,
  VCOM, the supplies (LCM, VDV/VRH), 60 Hz, both gamma curves, then pixel format, scan, one data line (E7) and full
  brightness (51), inversion, normal mode. The display clock stays at 12 MHz, M-VAVE's own.
- Found and measured by **Jake Handy** for h1 ([jakehandy/h1](https://github.com/jakehandy/h1), 0.3.1) – thank you.
- **Your fork:** take `lcd.c`'s new `LCD_SEQ` (the FM-1 branch). Nothing else changes; the first FM-1s look as before.
- **Any other FM-1 firmware** (fm1-base, Felucca forks): [docs/NEWER-FM1-SCREEN.md](docs/NEWER-FM1-SCREEN.md).

## 0.6 – 2026-11-24

The basics OberVave has grown, brought over as the kit: headers you include after `platform.c` when you want them.
`dinghy.c` uses all of them, so a fork starts with an instrument that behaves like one.

- **MIDI clock sync** (`kit_clock.h`): the clock and transport are taken where they arrive (`MIDI_RT_HOOK` in
  `usb.c` and `midi_uart.c`), never when the main loop gets round to them, so a redraw cannot move a beat. The master's
  tempo is measured in rendered frames and our beat held on its quarters by OberVave 3.5.4's PI loop: 5 minutes at odd
  tempos with jitter, no drift (`tests/clock_sync_test.py`). A tick 24 times a quarter in the audio ISR, to the
  frame (`CLOCK_TICK`). SYNC AUTO (a clock that comes in leads) or INTERNAL. START / CONTINUE from the top, STOP.
- **Our own tempo and transport**: PLAY starts and stops it, tap tempo, 40..240 BPM, kept in flash.
- **MIDI basics** (`kit_midi.h`): the channel (OMNI or 1..16, in and out), pitch bend (slewed, +-2 semitones),
  the mod wheel (a vibrato in Dinghy), the sustain pedal (CC 64), volume (CC 7), all notes off (CC 120 / 123),
  program change and every other CC handed to the app.
- **FM-1 Mirror** (`kit_mirror.h`, Patrick F. Kellogg's `screen_mirror`, MIT): the screen live and big on a computer.
- **Backup** (`kit_backup.h`): settings, blobs and slots to a file and back over SysEx, OberVave's protocol with a tag
  of the firmware's own (Dinghy: `DY`).
- **VIBE LINK** (`kit_link.h`, FM-1): the FM-1 as the VIBE FM's controller, beside the sound (ON) or instead of it
  (CONTROL).
- **The GLOBAL page** in `dinghy.c` (GLO): MIDI channel, SYNC, tempo, a click on the beat, REC = tap tempo, SELECT =
  VIBE LINK. 0.5's settings (octave, channel) come over.
- Tests: `tests/scripts/basics.txt`, `tests/clock_sync_test.py`, `tests/backup_test.c` in `tests/run_tests.sh`.
- USB audio is unchanged: the FM-1 is a 16-bit stereo audio input at 44.1 or 48 kHz for any DAW or phone.

## 0.5 – 2026-11-07

- Newer FM-1s' flash chip, the UC25HQ80 (JEDEC 0xB36014), beside the Puya (0x856014): before, a firmware built on
  Dinghy saved to RAM only on them.
- CI: only the release builds are attached and attested; the `.fwsc` files reach the release again.

## 0.4 – 2026-10-23

OberVave's platform: the TRS MIDI IN, clock and transport to the app, the MIDI channel, blobs and slots, `LCD_IDLE`,
the update loader's screen, the SMK-37 (Pro, Elite, MKE-P37), the test suite, and a CI release with attestation.
The README's "Build your own", step by step.

## 0.3 – 2026-10-09

A key stops the note it started (an octave change while it was held left it hanging); host mode runs a script file
and films at a frame rate. Tested on the FM-1: install, MIDI in, USB audio at 44.1 / 48 kHz, keys, screen, the octave
in flash, and back to another firmware through the hub.

## 0.2 – 2026-10-09

The logo (the designburg signet in dark purple) and lilac as the screen's accent; the credits (based on Felucca, its
platform as SLOOP carries it).

## 0.1 – 2026-10-09

The first: a 4-voice sine on Felucca's platform, as SLOOP carries it.
