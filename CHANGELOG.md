# Changelog

Every Helios release. The packages and their build attestations are on the
[releases page](https://github.com/starmojo/Helios/releases); the Firmware Hub installs them
([thefirmwarehub.com](https://thefirmwarehub.com)). Identity: FM-1_96XY (SMK-37 Pro_96XY, SMK-37 Elite_96XY,
MKE-P37_96XY) for release X.Y. Helios is built on [Dinghy](https://github.com/zvenson/dinghy) 0.6.1; the platform's
own history is in Dinghy's changelog.

## Unreleased

**The voice**

- PULL (HARMONICS, K3): the oscillators pull each other, as analog ones on one power supply do. Near a unison or
  an octave they lock into one tone; a little apart, they beat slower and unevenly. At 0 (every older preset from
  0.1, nearly) the voice is as before. It takes the chorus's old MODE byte.
- The factory SYNC LEAD is out: its OSC2, synced at 4′, squealed like a ring modulator on high notes. CROSS MOD,
  DRONE and THROW LEAD move up to 04–06; a bank that stored SYNC LEAD keeps it.
- The LFO's TARGET AMP is out (it was the tremolo again): an older preset with the LFO on AMP plays it on PITCH.
- VINTAGE also makes every note a little different: its tuning, cutoff and envelope times move a touch from note to
  note (at 0 nothing changes).
- FILTER (CHARACTER) has a third type, HP: the 12 dB filter's high-pass.
- MASTER, FX's third page: K1 a DJ filter (low-pass left, high-pass right, off in the middle), K2 a drive (warmer
  and denser at an even level), K3 a compressor and K4 its MIX (the dry signal blended back in, so the attacks stay)
  on the whole output. Settings, not a preset's (settings version 9).
  Its page is one beam through three stations: the drive heating a small sun; the compressor an iris in the middle,
  closing at every hit under a gauge of the dB it takes, MIX turning its blades to glass that lets the dry light
  through; a glass prism fanning the output's spectrum into rays, the filter darkening the ones it cuts.
- Every knob now shows on its page's picture: PULL (two oscillators drawn together), the LFO's TARGET (what it moves,
  moving), the rotary's DRIVE (ragged sound arcs), DETUNE (the beat's outline), KEY TRK and, on the SMK-37, VEL CUT
  and VEL AMP (a keyboard and two wedges under FILTER MOD's floor).
- The hall runs on the chip's second core (OberVave's, after X0X and Melodee), leaving the first more room for the
  voice and its effects; GLOBAL shows its time. It sounds the same: the block it runs late is taken off its
  pre-delay. If the second core does not start, the first does the work as before.

- The echo's TIME reaches 1.5 s (743 ms before), finer at the short end as before; its value now reads in seconds
  from 1 s ("1.25S"). The factory sounds keep their times; a preset stored before plays its echo about twice as long.
- DELAY THROW has an aftertaste: let go of REC, the feedback goes back down as a hand would turn it, so the howl goes
  on a moment and the tail fades over a few seconds (before: it fell back at once).
- While REC acts the sun is angry, not only red: it shakes, its rays burn redder, grow longer and lash as flames.

**Fixed**

- The rotary flattened a loud voice (DRIVE up, RESO up) before its cabinet: it now takes it as it is.
- The tremolo's HARMONIC no longer clicks when switched while a note plays.
- The rotary's DRIVE costs nothing while it stays still.

**Taken out**

- The click on the beat (GLOBAL K4) and VIBE LINK (the FM-1 as a VIBE FM's controller): not this instrument's.

**Documentation**

- Research: [a paraphonic voice of its own](docs/research/paraphonic-voice.md): when two notes in one path sound
  unlike a polyphonic synth, and which cheap mechanisms (pulled oscillators, the Erebus's third-key rule, X-MOD and
  SYNC as interval timbre) could give Helios its own. PULL came from it; the rest are proposals.

## Helios 0.1 – 2026-12-09

The first release of Helios: a live synth for the M-VAVE FM-1, one fat paraphonic voice in the spirit of a
two-oscillator Erebus, played with the hands. Built on Dinghy 0.6.1. A beta: the sound and the controls may still change,
and a later release may not read this one's presets.

**The voice**

- Two oscillators (saw, pulse, both, or off) with their own footage (32′ 16′ 8′ 4′ on PRESETS and ALGORITHM), OSC2's
  detune, hard sync (SEQ) and noise. One key plays both; two keys split them, OSC1 the lower, OSC2 the higher.
- One resonant filter, a four-pole ladder (24 dB) or a two-pole (12 dB), with its own envelope (attack, decay,
  sustain; its release is the amp's), envelope amount (ENV AMT) and key tracking; the resonance grows from the middle of
  RESO's turn, and from about 90 % it sings on its own, even over a loud note. The amp's ADSR; a glide.
- HARMONICS (EDIT's fourth page): the drive stage where the two oscillators meet. DRIVE (×1–×16) and BIAS (tilts the
  curve, so an interval grows its root below the chord, over the whole turn at any drive).
- CHARACTER (EDIT's second page, after OSCILLATORS): the filter's slope; X-MOD, OSC2 modulating OSC1's frequency, the clangy, growling
  side of the voice; VINTAGE, the oscillators' slow drift; DETUNE, OSC2's.
- An LFO (six shapes) with one DEPTH to one TARGET: pitch, cutoff, pulse width or the amp; a dimension chorus
  with four switches, as TC Electronic's 3rd Dimension has them (the Roland Dimension D's modes, any together); a phaser
  after the MXR Phase 95 (45 or 90, SCRIPT, one AMOUNT that grows from a breath to the whole effect); a tremolo (SINE,
  CHOP or SAW; HARMONIC, the lows and the highs pulsing against each other); a Leslie, setBfree's as R-Jeb's setBfree-fm1
  runs it on this chip (horn and drum, their Doppler, the horn's beam, the cabinet's reflections), on one page: SPEED
  (0.5–8 Hz, spinning up and down to it), BALANCE (EVEN in the middle), the amp's DRIVE, AMOUNT; a lo-fi echo whose time
  moves like a tape motor; a warm hall (SIZE 0.9–9.4 s, AIR from dark and still to bright and alive, MIX).
- Few knobs, each worth its place: every knob moves the sound over its whole turn, measured on every build
  (`tests/knob_check.py`: 3 dB or more, no first step that is the whole effect, not crowded into a corner). Knobs that
  barely changed the sound were folded together or taken out.
- The sound at power-on is HeliOS: saw and square, an octave apart. Six more come with it: FAT BASS, GLIDE BASS,
  SYNC LEAD, CROSS MOD, DRONE and THROW LEAD (presets 02–07).

**Playing**

- HOME: K1 CUTOFF, K2 RESO, K3 ENV AMT (how far the filter envelope moves the cutoff), K4 PITCH (a bend of up to
  ±12 semitones that stays where it is turned, and says so on the sun while it is off 0; HOME again resets it). CUTOFF
  reads in Hz, RESO in %. SELECT on HOME brings another page's four knobs under K1–K4 (the envelopes, the character, the
  oscillators, the echo, the hall) while the sun stays on screen; seven moons show which, and the page's name stays over
  them.
- The knobs speed up when turned fast.
- On every LFO and FX page the effect's MIX, AMOUNT or DEPTH is K4, as on ECHO; a page with fewer knobs leaves a gap
  (HALL's K3).
- OSCILLATORS draws the lower oscillator over two of its cycles, so OSC2's saw an octave down is no longer a straight
  line; WIDTH is dim while neither wave has a pulse.
- PLAY is HOLD (the last two notes struck ring on), REC held is DELAY THROW (the echo's feedback climbs repeat by repeat
  into self-oscillation, as a pedal's knob turned up; K3 and K4 set its repeats and time), a tremolo at full depth or
  the rotary's FAST (SLOW from a high SPEED) (FX + REC chooses which); the sun glows ember red while REC acts. SEQ is SYNC.
- ARP: an arpeggiator. UP, DOWN, UP+DN, RANDOM or PLAYED, 1/4 to 1/32 of the tempo (or a MIDI clock's grid), over
  1–4 octaves, with a GATE from a staccato to tied steps; with HOLD it keeps the whole chord.
- 32 presets with names: SEL held and SELECT (or PRESETS) to pick (the list takes the whole screen), SAVE to store;
  MIDI program change loads them.
- Pages and knobs have plain names: AMP ENVELOPE, FILTER ENVELOPE, FILTER MOD; ATK, DEC, SUS, REL. Dots after a
  page's name show where its mode's button goes next.
- MIDI over USB and the TRS jack: notes, pitch bend, mod wheel (vibrato), sustain pedal, CC 7 volume, CC 74 cutoff,
  CC 71 resonance, CC 5 glide, and the MIDI clock. The FM-1 is also a USB audio input.
- GLO: MIDI channel, clock sync, tempo, click; again the panel's backlight; again OUTPUT, STEREO or MONO (the sum on
  both jacks, for one cable: the rotary's mics together). OCT− and OCT+ together: a scale guide that
  lights a scale's keys.

**The screen**

- An engraving in gold on black. HOME is a sun: the filter is a moon sliding over it, its corona as wide and bright
  as ENV AMT, the resonance the sun's corona, the oscillators planets on their octaves' orbits, the effects stars (the
  tremolo a pulsar; the rotary turns the corona into a beacon).
- Every other page draws what it sets, as far as its knob sets it: the envelopes, the LFO's wave, the echo's repeats,
  the hall, the chorus, the phaser (a tone and its phase-shifted copy), the tremolo (the sound's
  outline, centred), the rotary's cabinet and mics, the glide's curve and the
  noise, the oscillators' waves.
- K1–K4 are knobs on the screen, a gold arc to the value; a choice (a wave, a shape, the filter's slope) is a row of
  cells. The settings are a list with tabs, one row a knob.

**Installing**

- `helios-0.1.fwsc` for the FM-1 (identity `FM-1_9601`); `helios-0.1-smk37.fwsc`, `-smk37-elite`, `-smk37-mke` for
  the SMK-37 family (built and checked on the host only, not yet tried on a keyboard).
- Helios keeps its presets and settings under its own tag: it does not read what other firmwares saved, and they do
  not read its presets. Back up before you switch.
- The way back is always open: install another firmware from the Firmware Hub; if Helios does not start, hold OCT−
  while switching on (the USB rescue).
