# Voice

Chronos targets the sound and playing response of a two-oscillator Dreadbox Erebus. The working reference is the Erebus Reissue. Its defining features are independent oscillator pitch, two-note paraphony, a resonant low-pass filter, hard sync, and a lo-fi echo. [Dreadbox Erebus Reissue](https://dreadbox-fx.com/erebus-re/) · [Erebus Reissue owner's manual](https://files.kraftmusic.com/media/ownersmanual/Dreadbox_Erebus_Owners_Manual.pdf)

## Signal path

**OSC1 + OSC2 (+ noise) → mixer → drive → resonant filter → amplifier → chorus/phaser → echo → reverb → output**

One voice. The filter, the amplifier and their envelopes are shared by both oscillators; that is what makes the instrument paraphonic rather than polyphonic.

## Note assignment

- One held key: both oscillators follow it, each at its own footage and detune.
- Two or more held keys (paraphonic legato): OSC1 follows the lowest held key, OSC2 the highest. Releasing either key moves that oscillator to the next lowest or highest key still held.
- The envelopes start on the first key and release after the last key is lifted. A new key while others are held does not retrigger them (legato).
- Keys, USB MIDI and TRS MIDI share one held-note stack. Sustain (CC 64) and HOLD keep released notes in the stack.
- Glide applies to each oscillator's own target, so a paraphonic interval glides as two lines. Footage, transpose and detune are offsets applied on top of the gliding base pitch. (Terracotta applied them before the glide and dipped in pitch at each new note; do not repeat that.)

## Parameters

| Block | Parameters |
| --- | --- |
| OSC1 | Waveform (saw, square, triangle; pulse width on square), footage 32′ 16′ 8′ 4′, glide time |
| OSC2 | Waveform, footage, fine detune (±50 cents), glide time, hard sync to OSC1 |
| Mixer | OSC1/OSC2 blend, noise level, drive |
| Filter | Cutoff, resonance, envelope depth (bipolar), key tracking (0, half, full) |
| Filter envelope | Attack, decay, sustain, release |
| Amp envelope | Attack, release (sustain full, decay unused), or follow the filter envelope |
| LFO | Rate, shape (triangle, square, sample and hold), depth to pitch, cutoff, or OSC2 pitch only |
| Modulation | Chorus (depth, rate, mix), phaser (rate, depth, feedback) |
| Echo | Time, feedback, tone, mix; each repeat darker and dirtier (lo-fi character) |
| Reverb | Size, damping, mix |

Ranges and curves follow the OberVave engine where Chronos takes it over (see [Sources](sources.md)); musical ranges are tuned in phase 3 against the reference.

## Implementation notes

- Fixed point only: no `float`, no 64-bit division ([chip rules](../docs/RULES.md)). Stay under half of the 5.8 ms audio block.
- Start from OberVave's voice engine (`obv_engine.h`): two PolyBLEP oscillators with hard sync, X-MOD and noise; Simper's state-variable filter with key tracking and drive; RC-style ADSRs; glide. Reduce it to one voice and add the paraphonic assignment above. Check its LP24 topology in the source: OberVave's README calls it two cascaded SVFs, its 3.3 release notes a four-pole ladder.
- Echo: start from FMEL-1's `mel_fx.c` tape echo ("repeats darker and dirtier each time") or OberVave's ping-pong delay with tape-like slew; pick by ear in phase 3. Reverb: OberVave's Dattorro plate or FMEL-1's HALL.
- If chorus, echo and reverb do not fit beside the voice, move the reverb to the second core as OberVave 3.8 does (`hal/fm1_cpu1.*`).

## Factory sound

`TERRACOTTA`, carried over from Terracotta: saw at 8′ and square at 16′, OSC2 detuned by 8 cents, light drive, cutoff about two thirds open with moderate resonance, short filter envelope, and a quarter of echo. It will not sound identical to Terracotta's render, because the oscillators and filter change; match it by ear.

## Validation

- Play a single note, add a second, and release either note. Check pitch assignment with one, two and three keys held, and sweep cutoff while both notes sound.
- Glide between two paraphonic intervals: each oscillator glides on its own line, with no dip at the start.
- Listen to a dry detuned bass, a hard-sync lead with a filter sweep, and a short phrase through the lo-fi echo. Compare with the Erebus reference at matched output level.
- Measure the audio block with `fm1_ticks()`: voice and effects under half of 5.8 ms.
