# Changelog

Every Helios release. The packages and their build attestations are on the
[releases page](https://github.com/starmojo/Helios/releases); the Firmware Hub installs them
([thefirmwarehub.com](https://thefirmwarehub.com)). Identity: FM-1_96XY (SMK-37 Pro_96XY, SMK-37 Elite_96XY,
MKE-P37_96XY) for release X.Y. Helios is built on [Dinghy](https://github.com/zvenson/dinghy) 0.6.1; the platform's
own history is in Dinghy's changelog.

## Helios 1.7 – 2027-01-01

- Astrolabe UI & graphics refresh across the firmware: non-linear warm black-gold `GOLD_LUT` palette (eliminating greenish RGB565 midtones) with platinum (`C_PLAT`) second-channel contrast, integer anti-aliased line/circle/arc/disc primitives, canvas-blended `cv_text`, and compact proportional `FONT_XS` (7 px) and `FONT_M` (9 px) fonts (`tools/gen_ui_fonts.py` → `firmware/gen/helios_fonts.h`).
- Redesigned ROTARY (horological top-down Leslie blueprint with compass bezel, flared double acoustic horn, harmonic wavefront arcs and mic capture meters), ECHO (engraved 2.8-turn spiral chronograph with live repeat ticks visible at rest and tapering comet pulses), HALL REVERB (smooth anti-aliased dipole celestial sphere with fine 1-px AIR motes), and polished MASTER (faceted iris, smooth AA gauge/prism and platinum DRY branch).
- Unified observatory graph style (dotted grids, smooth translucent vertical gradient fill, engraved live reticles, corner-bracketed CHARACTER quadrants, beat-grouped ARP/SEQ grids), horological bezel knobs and brass choice plates in the strip, refined settings tabs/switches/preset browser, and translucent HOME HUD overlays with crisp `r=5` lunar phases.
- Browser emulator adds a 1-click `Play demo` paraphonic riff and six instant factory preset buttons (`HeliOS`, `Fat Bass`, `Acid`, `Metal Bite`, `Drone`, `Organ`) directly under the FM-1 panel, and updates the guide for 1.6 controls.
- Updated `fmhub.json` and `README.md` positioning to highlight the single-voice, dual-core architecture and 1.6 features, dropping the beta warning.

## Helios 1.6 – 2027-01-01

- WIDTH on OSCILLATORS now shapes every wave around its 50 % centre (pure classic waves at 64): double-saw (+) and hollow saw-pulse morph (−) on SAW with 8-tap BLEP, smooth symmetric/asymmetric sine wavefolder on TRI, and zero-DC phase distortion on SINE; LFO → PWM modulates WIDTH on every active wave.
- CHARACTER's FILTER adds BP (12 dB band-pass), NOTCH (12 dB SVF notch) and DIODE (18 dB three-pole asymmetric diode-feedback ladder), and the 24 dB ladder gains gentle per-stage asymmetric transistor saturation on hot driven and resonant peaks.
- FILTER ENVELOPE adds K4 OSC2: bipolar filter envelope modulation (±24 semitones) to OSC2 pitch for sync sweeps and FM attacks.
- FEEDBACK on SUB FEEDBACK is now bipolar around 64 (OFF): positive thickens and boosts sub-harmonics, negative inverts phase for brighter attacks and glassy edge.
- TRIG on SUB FEEDBACK adds FILT (filter-only retrigger on joining keys, keeping a held bass steady), and paraphonic note assignment adopts the Erebus third-key rule (OSC2 follows the latest held note above OSC1).
- ECHO adds dual-tap stereo spread with opposite-phase wow/flutter in STEREO output (collapsing cleanly to mono in MONO), REPEATS (shown in %) now crosses into tape/BBD self-oscillation from about 80 %, and HALL FREEZE adds lossless post-tank tap motion plus an octave-up shimmer controlled by AIR.
- A film of Helios played live, two minutes, for the Firmware Hub's card: a drone in C Phrygian, a heavy riff, DELAY THROW and FREEZE, then a dance through its pages. The whole FM-1 stays in the picture, its screen beside it. `node tools/make_video.mjs` renders it from the firmware in the emulator.

## Helios 1.5 – 2026-12-25

- REC's looks come and go smoothly. DELAY THROW reddens the sun over 0.4 s and cools over 1.2 s after release, on every HOME picture; before, the rays switched at once. TREMOLO and FREEZE fade out over the same 1.2 s.
- The comets, and the small planets on the other HOME pictures, burn red with DELAY THROW and turn to ice with FREEZE.
- While REC is held the moon shows its face, with seas, craters and rays: blood red for DELAY THROW, gold for TREMOLO, ice for FREEZE.

## Helios 1.4 – 2026-12-24

- SUB OSC and FEEDBACK share one EDIT page, SUB FEEDBACK (K1, K2), drawn as a gravity well: SUB sinks the sun into it, FEEDBACK winds a spiral disc round it. The sound and the presets are unchanged.
- TRIG on SUB FEEDBACK (K3): LEGATO as before, or MULTI, where every key struck starts the envelopes again, so a melody over a held bass keeps its attack. Stored with the preset; older presets and the factory sounds stay LEGATO.
- On the ORIGINAL home screen the corona follows the moon: it appears where the moon has covered the sun's edge, while the rays on the open side keep their full length. Stray cyan pixels round the full eclipse are gone.
- On the ORIGINAL home screen the oscillators are comets. The head and the tail show the wave: a fan for a saw, blocks for a pulse, two winding strands for a sine, a wedge for a triangle. The tail grows with the level.
- The MASTER knob lights the sky on every HOME picture: more and brighter stars the higher it is, a dark sky with it down.
- Notes on the panel's keys are read while a frame goes out to the screen, not only between frames. Only the changed rows of the stage are sent.
- The README and the FM-1 guide show the whole signal path as a diagram, with SUB, NOISE and the FEEDBACK loop where they join.

## Helios 1.3 – 2026-12-23

- FX + REC now cycles THROW, TREMOLO and FREEZE. ROTARY is no longer a REC mode; set its speed with SPEED on its page.
- FREEZE holds a note struck with REC or within 0.3 s after it. The pad stays audible at any HALL MIX, including 0, after the key is released, and new notes play dry over it.
- Each REC gesture has its own look: DELAY THROW keeps the red sun, TREMOLO breathes a halo round the sun with rippling rings, and FREEZE whitens the sun while stars come out.

## Helios 1.2 – 2026-12-23

- Tap the ARP and SEQ tempo with FX + PLAY. FX + REC now also selects FREEZE to sustain the hall tail.
- EDIT ends with FEEDBACK. K1 controls the signal returned from the filter to DRIVE, with solar arches showing AMOUNT and fine rays following the signal.
- The guide shows the FM-1 panel and its physical controls, with 21 illustrated sound controls and effects on the reverse.
- In the browser, hold 8 and tap Space for tempo or Enter to change REC mode.
- DELAY THROW turns the full solar corona and all rays red.
- On the ORIGINAL home screen, bright rays gradually blend into a gold corona as the moon covers the sun.

## Helios 1.1 – 2026-12-14

- ENV labels the amp envelope phases and separates the filter envelope shape from its signed cutoff modulation.

## Helios 1.0 – 2026-12-14

**Sound**

- Saw and pulse are band-limited more cleanly (20 dB less aliasing on a high saw), SINE and SUB OSC are pure.
- The filters are exact at low cutoffs (0.9 sat up to 3 semitones low at 50 Hz), sweep without steps, and their tails
  end in silence. Presets with a low cutoff may sound a little brighter.
- X-MOD keeps OSC1 in tune. DRIVE turns smoothly.
- The rotary runs on the second core: its sound comes 5.8 ms later, and core 0 has room for the rest.

**Documentation**

- Research: [a hi-fi, more distinctive voice](docs/research/hifi-voice.md): what Helios's own fixed-point code
  lost in quality and what gives the paraphonic interval more character; the sound changes above come from it.

## Helios 0.9 – 2026-12-13

- EDIT adds SINE and TRI for both oscillators. The new SUB OSC page controls a sine one octave below OSC1 with K1. Older presets open with SUB off.
- ECHO now filters the first repeat and stores all 16 bits. Existing presets with echo will sound darker on the first repeat, with a smoother tail.

## Helios 0.8 – 2026-12-13

- Choose the HOME animation with GLO → GLOBAL → K4 on FM-1 and SMK-37. ORIGINAL keeps the familiar sun.
  HORIZON adds mountains and a reflection on water. EVENT HORIZON bends a bright disc around a dark centre.
  TWO WAVES shows an oscillator on each side of the eclipse. The choice applies to every preset and survives
  a restart. Upgrades keep existing settings and start on ORIGINAL.
- Three EDIT pages have new graphs. CHARACTER gives each knob its own plot. GLIDE NOISE shows both glide
  times above the noise trace. HARMONICS overlays the input and output so you can see how the waveform changes.

## Helios 0.7 – 2026-12-13

- SEQ is a step sequencer: one pattern of up to 16 steps, kept in flash and the same for every preset, with TEMPO
  (BPM), STEPS, GATE and RATE on its page. SEQ opens the page (again: back), PLAY there starts or stops it; while it
  plays, a key transposes it. To write a pattern, stop it on its page: each key fills a step (two keys together, a two-note step), REC puts a rest, SELECT
  moves the cursor, REC held clears it. The keys light up with the notes it plays. It follows a MIDI clock and the DAW's start and stop. A bass line in C comes
  with it.
- SYNC moved from the SEQ button to EDIT → HARMONICS, K3. It is still part of the preset.
- PULL is gone: a setting no other synth has. Presets that used it play their oscillators free.

## Helios 0.6 – 2026-12-13

- Eight new factory sounds, 08–15: ACID, SOFT PAD, PLUCK, BELLS, ORGAN, WOBBLE, WIND, STRINGS. A bank from before gets each in its place if that place is empty; a stored preset is never touched.
- Cleaner output: the MASTER knob now turns the sound down at full precision into the DAC's 24 bits instead of cutting
  it to 16 bits after the volume, so quiet tails and releases no longer grain at room volume. USB audio stays 16-bit,
  now with dither.
- A clearer, more open hall: it goes to its half rate and back through proper half-band filters (no more folded-back
  top or images over a bright tail), and AIR opens its input from ~7 kHz up to ~10 kHz.
- THROW LEAD and BELLS have the chorus's MODE 1, for width.
- An empty preset (`---`) loads INIT: two plain saws, BLEND in the middle, with the filter open and every modulation and effect at zero, to build a sound from scratch and store it there. It used to load nothing (EMPTY).

## Helios 0.5 – 2026-12-12

- HARMONICS' K4, FILT FM: OSC2 shakes the filter's cutoff at audio rate, growl and grit at an even brightness; with RESO
  up the resonance sings in time with the note.
- CHARACTER: the filter's sign shows the three types one over the other, the one in use large; X-MOD is a figure eight
  that winds up as X-MOD grows, turning slowly, instead of a wave running down the column, which was hard to watch.
- HARMONICS: a slow scope, the oscillators' sum going in and what the drive stage makes of it; DRIVE, BIAS, PULL
  (FREE, PULLED, LOCKED) and FILT FM show on the wave.
- A seventh factory sound, METAL BITE: X-MOD over FILT FM's growl; it fills preset 07 if 07 is empty. Older presets keep their sound.

## Helios 0.4 – 2026-12-11

- CHARACTER: four signs, each over its knob: the filter's response, OSC1 bent by X-MOD, VINTAGE's wander, DETUNE's two
  threads crossing.
- GLIDE NOISE: GLIDE1 and GLIDE2, one glide per oscillator (CC 5 sets both); COLOR picks WHITE or PINK noise at the
  same level. Older presets keep their sound: OSC2 glides as OSC1, the noise stays white.
- OSCILLATORS: the waves run to the left as on a scope, slowed down, instead of a phase marker that flickered. On one
  note the two keep their true phase against each other, so DETUNE drifts them and a PULL lock holds them still.

## Helios 0.3 – 2026-12-11

- HOLD: striking the latched bass or melody again lets it go when the key is released, so the bass moves without
  turning HOLD off. A new bass keeps the latched melody on OSC2.
- OSCILLATORS: the phase marker visits every drawn cycle, not only the first (at 16'/16' it stayed on the left saw).

## Helios 0.2 – 2026-12-11

- HOLD pins a bass note to OSC1 while OSC2 follows the latest melody note. With ARP on, HOLD latches the chord.
- HALL smooths MIX changes and clears its tail after bypass. X-MOD bounds its phase step on high notes.
- HOME returns to its four base controls in one press and centers PITCH from there. HOME cancels preset browsing.
- ROTARY shows the active speed during a REC throw. Settings notices keep the tabs visible.
- OSCILLATORS shows assigned notes and phase, and FILTER ENVELOPE shows its effect on cutoff.
- CHORUS shows both taps' delay, and PHASER shows the stereo frequency response.
- MASTER shows gain reduction, the parallel dry path and output peaks.
- While Helios installs, the FM-1's update screen says who made it: BY FILIPP D. under the name.

**Documentation**

- Helios plays in the browser at [starmojo.github.io/Helios/emu](https://starmojo.github.io/Helios/emu/), with a
  printable [cheat sheet](https://starmojo.github.io/Helios/cheat/) of every control; both on the Firmware Hub's card.

## Helios 0.1 – 2026-12-11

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
  curve, so an interval grows its root below the chord, over the whole turn at any drive), and PULL: the oscillators
  pull each other, as analog ones on one power supply do; near a unison or an octave they lock into one tone, a little
  apart they beat slower and unevenly.
- CHARACTER (EDIT's second page, after OSCILLATORS): the filter, 24 dB, 12 dB or the 12 dB's high-pass; X-MOD, OSC2
  modulating OSC1's frequency, the clangy, growling side of the voice; VINTAGE, the oscillators' slow drift, every note
  also a little different in tuning, cutoff and envelope times; DETUNE, OSC2's.
- An LFO (six shapes) with one DEPTH to one TARGET: pitch, cutoff or pulse width; a dimension chorus
  with four switches, as TC Electronic's 3rd Dimension has them (the Roland Dimension D's modes, any together); a phaser
  after the MXR Phase 95 (45 or 90, SCRIPT, one AMOUNT that grows from a breath to the whole effect); a tremolo (SINE,
  CHOP or SAW; HARMONIC, the lows and the highs pulsing against each other); a Leslie, setBfree's as R-Jeb's setBfree-fm1
  runs it on this chip (horn and drum, their Doppler, the horn's beam, the cabinet's reflections), on one page: SPEED
  (0.5–8 Hz, spinning up and down to it), BALANCE (EVEN in the middle), the amp's DRIVE, AMOUNT; a lo-fi echo of up to 1.5 s
  whose time moves like a tape motor; a warm hall (SIZE 0.9–9.4 s, AIR from dark and still to bright and alive, MIX),
  on the chip's second core (OberVave's), leaving the first more room for the voice; GLOBAL shows its time.
- MASTER (FX's third page), on the whole output, settings, not a preset's: K1 a DJ filter (low-pass left, high-pass
  right, off in the middle), K2 a drive (warmer and denser at an even level), K3 a compressor, K4 its MIX (the dry
  blended back in, so the attacks stay).
- Few knobs, each worth its place: every knob moves the sound over its whole turn, measured on every build
  (`tests/knob_check.py`: 3 dB or more, no first step that is the whole effect, not crowded into a corner). Knobs that
  barely changed the sound were folded together or taken out.
- The sound at power-on is HeliOS: saw and square, an octave apart. Five more come with it: FAT BASS, GLIDE BASS,
  CROSS MOD, DRONE and THROW LEAD (presets 02–06).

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
  into self-oscillation, as a pedal's knob turned up; K3 and K4 set its repeats and time; let go, the howl goes on a
  moment and the tail fades over a few seconds), a tremolo at full depth or the rotary's FAST (SLOW from a high SPEED)
  (FX + REC chooses which); while REC acts the sun is angry: red, shaking, its rays lashing as flames. SEQ is SYNC.
- ARP: an arpeggiator. UP, DOWN, UP+DN, RANDOM or PLAYED, 1/4 to 1/32 of the tempo (or a MIDI clock's grid), over
  1–4 octaves, with a GATE from a staccato to tied steps; with HOLD it keeps the whole chord.
- 32 presets with names: SEL held and SELECT (or PRESETS) to pick (the list takes the whole screen), SAVE to store;
  MIDI program change loads them.
- Pages and knobs have plain names: AMP ENVELOPE, FILTER ENVELOPE, FILTER MOD; ATK, DEC, SUS, REL. Dots after a
  page's name show where its mode's button goes next.
- MIDI over USB and the TRS jack: notes, pitch bend, mod wheel (vibrato), sustain pedal, CC 7 volume, CC 74 cutoff,
  CC 71 resonance, CC 5 glide, and the MIDI clock. The FM-1 is also a USB audio input.
- GLO: MIDI channel, clock sync, tempo; again the panel's backlight; again OUTPUT, STEREO or MONO (the sum on
  both jacks, for one cable: the rotary's mics together). OCT− and OCT+ together: a scale guide that
  lights a scale's keys.

**The screen**

- An engraving in gold on black. HOME is a sun: the filter is a moon sliding over it, its corona as wide and bright
  as ENV AMT, the resonance the sun's corona, the oscillators planets on their octaves' orbits, the effects stars (the
  tremolo a pulsar; the rotary turns the corona into a beacon).
- Every other page draws what it sets, as far as its knob sets it: the envelopes, the LFO's wave, the echo's repeats,
  the hall, the chorus, the phaser (a tone and its phase-shifted copy), the tremolo (the sound's
  outline, centred), the rotary's cabinet and mics, the glide's curve and the
  noise, the oscillators' waves; MASTER one beam through a sun (the drive), an iris (the compressor, under a gauge
  of the dB it takes) and a glass prism (the output's spectrum, the filter darkening the rays it cuts). Every knob
  shows on its page's picture.
- K1–K4 are knobs on the screen, a gold arc to the value; a choice (a wave, a shape, the filter's slope) is a row of
  cells. The settings are a list with tabs, one row a knob.

**Installing**

- `helios-0.1.fwsc` for the FM-1 (identity `FM-1_9601`); `helios-0.1-smk37.fwsc`, `-smk37-elite`, `-smk37-mke` for
  the SMK-37 family (built and checked on the host only, not yet tried on a keyboard).
- Helios keeps its presets and settings under its own tag: it does not read what other firmwares saved, and they do
  not read its presets. Back up before you switch.
- The way back is always open: install another firmware from the Firmware Hub; if Helios does not start, hold OCT−
  while switching on (the USB rescue).

**Documentation**

- Research: [a paraphonic voice of its own](docs/research/paraphonic-voice.md): when two notes in one path sound
  unlike a polyphonic synth, and which cheap mechanisms could give Helios its own. PULL came from it; the rest are
  proposals.
