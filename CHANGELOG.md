# Changelog

Every Helios release. The packages and their build attestations are on the
[releases page](https://github.com/starmojo/Helios/releases); the Firmware Hub installs them
([thefirmwarehub.com](https://thefirmwarehub.com)). Identity: FM-1_96XY (SMK-37 Pro_96XY, SMK-37 Elite_96XY,
MKE-P37_96XY) for release X.Y. Helios is built on [Dinghy](https://github.com/zvenson/dinghy) 0.6.1; the platform's
own history is in Dinghy's changelog.

## Helios 0.1 – 2026-12-09

The first release of Helios: a live synth for the M-VAVE FM-1, one fat paraphonic voice in the spirit of a
two-oscillator Erebus, played with the hands. Built on Dinghy 0.6.1. A beta: the sound and the controls may still change,
and a later release may not read this one's presets.

**The voice**

- Two oscillators (saw, pulse, both, or off) with their own footage (32′ 16′ 8′ 4′ on PRESETS and ALGORITHM), OSC2's
  detune, hard sync (SEQ) and noise. One key plays both; two keys split them, OSC1 the lower, OSC2 the higher.
- One resonant filter, a four-pole ladder (24 dB) or a two-pole (12 dB), with its own ADSR, envelope amount (ENV AMT)
  and key tracking; near the top of RESO it sings on its own, even over a loud note. The amp's ADSR; a glide for each
  oscillator.
- HARMONICS (EDIT's third page): the drive stage where the two oscillators meet. DRIVE (×1–×16), BIAS (tilts the
  curve, so an interval grows its root below the chord) and SAG (the drive gives way as the level holds).
- CHARACTER (ENV's fourth page): the filter's slope; X-MOD, OSC2 modulating OSC1's frequency, the clangy, growling
  side of the voice; VINTAGE, the oscillators' slow drift; DETUNE, OSC2's.
- An LFO (six shapes) to pitch, cutoff, pulse width or the amp; a chorus, a phaser and a tremolo; a lo-fi echo whose
  time moves like a tape motor; a warm hall.
- The sound at power-on is HeliOS: saw and square, an octave apart. Six more come with it: FAT BASS, GLIDE BASS,
  SYNC LEAD, CROSS MOD, DRONE and THROW LEAD (presets 02–07).

**Playing**

- HOME: K1 CUTOFF, K2 RESO, K3 ENV AMT (how far the filter envelope moves the cutoff), K4 PITCH (a bend of up to
  ±12 semitones that stays where it is turned; HOME again resets it). SELECT on HOME brings another page's four knobs
  under K1–K4 (the envelopes, the character, the oscillators, the echo, the hall) while the sun stays on screen; seven
  moons show which.
- The knobs speed up when turned fast.
- PLAY is HOLD (the last two notes struck ring on), REC held is DELAY THROW (the echo's feedback climbs repeat by repeat
  into self-oscillation, as a pedal's knob turned up; K3 and K4 set its repeats and time) or a tremolo at full depth
  (FX + REC chooses which), SEQ is SYNC.
- ARP: an arpeggiator. UP, DOWN, UP+DN, RANDOM or PLAYED, 1/4 to 1/32 of the tempo (or a MIDI clock's grid), over
  1–4 octaves, with a GATE from a staccato to tied steps; with HOLD it keeps the whole chord.
- 32 presets with names: SEL held and SELECT (or PRESETS) to pick (the list takes the whole screen), SAVE to store;
  MIDI program change loads them.
- Pages and knobs have plain names: AMP ENVELOPE, FILTER ENVELOPE, FILTER MOD; ATTACK, DECAY, SUSTAIN, RELEASE.
- MIDI over USB and the TRS jack: notes, pitch bend, mod wheel (vibrato), sustain pedal, CC 7 volume, CC 74 cutoff,
  CC 71 resonance, CC 5 glide, and the MIDI clock. The FM-1 is also a USB audio input.
- GLO: MIDI channel, clock sync, tempo, click; again the panel's backlight. OCT− and OCT+ together: a scale guide that
  lights a scale's keys.

**The screen**

- An engraving in gold on black. HOME is a sun: the filter is a moon sliding over it, its corona as wide and bright
  as ENV AMT, the resonance the sun's corona, the oscillators planets on their octaves' orbits, the effects stars.
- Every other page draws what it sets: the envelopes, the LFO's wave, the echo's repeats, the hall, the chorus and
  phaser, the oscillators' waves.
- K1–K4 are knobs on the screen, a gold arc to the value; a choice (a wave, a shape, the filter's slope) is a row of
  cells. The settings are a list with tabs, one row a knob.

**Installing**

- `helios-0.1.fwsc` for the FM-1 (identity `FM-1_9601`); `helios-0.1-smk37.fwsc`, `-smk37-elite`, `-smk37-mke` for
  the SMK-37 family (built and checked on the host only, not yet tried on a keyboard).
- Helios keeps its presets and settings under its own tag: it does not read what other firmwares saved, and they do
  not read its presets. Back up before you switch.
- The way back is always open: install another firmware from the Firmware Hub; if Helios does not start, hold OCT−
  while switching on (the USB rescue).
