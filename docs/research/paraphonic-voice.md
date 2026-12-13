# A paraphonic voice of its own, without a heavier firmware

A research report for Helios, the sequel to [nonlinear oscillator interaction](nonlinear-interaction.md). The question:
which mechanisms make two notes in one shared path behave in a way that neither a polyphonic synth nor a plain Erebus
does? The constraint, the author's: **the firmware must not get more complicated.** A proposal that needs a new page,
a new knob, or more than a few dozen instructions a sample has to beat something already there.

**Status:** 2026-12-11. The research came first; then pulled oscillators (§5.1) were built as their own knob, PULL on
HARMONICS (the author's choice, rather than on VINTAGE: older presets keep their sound, and the range can reach a
deliberate lock), in the cycle-length form below; after 0.6 the author took PULL out again (no synth has such a
setting) and gave its place to SYNC. The rest are proposals. Every number
comes from [`paraphonic/lab.py`](paraphonic/lab.py) (numbers in [`paraphonic/results.json`](paraphonic/results.json),
figures in [`paraphonic/fig/`](paraphonic/fig/), audio in `build/research/para-*.wav`). Section 9 gives the commands.

Every claim carries a tag:

- **[doc]**: documented, with a source;
- **[meas]**: measured here;
- **[hyp]**: an engineering hypothesis, not measured;
- **[new]**: an original proposal.

---

## 0. Findings in brief

1. **Paraphony by itself is not more interesting than polyphony** [meas]. One key, a unison, an octave, a closed
   filter or a clean path: the paraphonic voice is the same as a polyphonic one, or poorer. It becomes distinctive
   only when three conditions meet: two *different* pitches, a *shared nonlinear* stage, and an interval that is not
   a near-unison or an octave. Then it makes about 33 dB more new partials than a polyphonic path with the same curves,
   and with BIAS a sub 30–37 dB stronger (§1).
2. **Helios already has the main mechanisms.** The shared asymmetric drive (DRIVE, BIAS), the nonlinear ladder, X-MOD
   and SYNC all make *the interval into timbre*. Measured here: X-MOD keeps fourths, fifths, octaves and just thirds
   smooth and makes seconds, ET thirds, the tritone, sixths and sevenths rough (§3.2); under SYNC the upper key moves a
   formant while the lower key keeps the pitch (§3.3). These are already a voice of its own. They need presets and a
   paragraph in the manual, not code.
3. **One new mechanism is worth its cost: pulled oscillators** [new, meas]. Each oscillator's reset is nudged by the
   other's level, as a comparator on a shared supply would be. Near unison and the octave the pair locks; a little
   outside, the beat slows and turns uneven (it dwells in phase, then slips). Nothing else in the voice does this, it
   acts only when two pitches meet, and it costs a multiply at each wrap. It can ride on VINTAGE, with no new knob (§3.1).
4. **One behaviour change costs nothing: the Erebus's third-key rule** [doc]. On the Erebus, with three or more keys
   held, OSC2 plays the *last* key struck above OSC1. Helios plays the highest and ignores a middle key. The Erebus rule
   turns a held bass into a drone under a melody played on top. It is a change of a few lines in `cn_assign` (§3.7).
5. **Not worth the firmware now:** a filter-output feedback path (it overlaps BIAS and DRIVE: sub and compression; §3.4);
   per-oscillator gates (a 4 ms gate on the joining oscillator is inaudible as an articulation; §3.5); a second glide
   law (a constant-rate glide changes only when the interval settles; §3.6); an interval- or density-dependent drive (the
   shared curve already does it; nonlinear-interaction §6).
6. **One articulation is worth a control if one is ever freed:** the filter envelope restarted from its level on a
   joining key. It lifts the joining note from −12 dB to 0 dB against the first note's attack, with no dip (§3.5). The
   Erebus has a keyboard re-trigger [doc]. Helios has no free control for it, so it waits.

**Recommendation (§5):** at most three changes, none with a knob:

1. pulled oscillators on VINTAGE;
2. the Erebus's third-key rule;
3. two factory sounds that play the interval as timbre (X-MOD on a fifth, SYNC with a held bass).

---

## 1. When paraphony is distinctive

The same two saws (110 Hz and the interval above it) went through three paths, each at the same RMS:

- **poly:** each note its own drive, ladder and knee, summed;
- **linear:** one ladder with no curve anywhere;
- **para:** Helios's path, one drive curve, one nonlinear ladder, one knee.

The columns are the power share of partials neither oscillator has ("new") and of those below the lower note ("sub").
With one key, poly and para play the same single voice. (`results.json → poly_vs_para`)

| interval | linear: new | poly ×4: new / sub | para ×4: new / sub | para ×4, BIAS 0.6: new / sub |
|---|---|---|---|---|
| one key | −130 | −50.5 / −69 | −50.5 / −69 | −50.2 / −67 |
| unison +7 c | −98 | −40.2 / −55 | −47.0 / −62 | −46.6 / −61 |
| m2 | −99 | −44.6 / −59 | **−10.8 / −38** | **−9.7 / −28** |
| m3 | −94 | −44.2 / −61 | **−10.8 / −38** | **−9.5 / −24** |
| M3 | −96 | −44.2 / −60 | **−10.8 / −38** | **−9.5 / −23** |
| 4th | −94 | −43.6 / −57 | **−11.1 / −38** | **−9.7 / −24** |
| tritone | −97 | −44.1 / −57 | **−10.8 / −38** | **−9.5 / −23** |
| 5th | −94 | −43.3 / −56 | **−11.4 / −38** | **−10.0 / −26** |
| octave | −129 | −42.3 / −54 | −46.0 / −65 | −45.9 / −68 |

[meas] What follows:

- **Paraphony without a curve adds nothing.** The linear path is two oscillators and a filter. Its only shared
  property is the envelope and the cutoff, which colour both notes alike.
- **With a curve, the interval decides.** From a second to a fifth the shared path makes about 33 dB more new partials
  than the polyphonic one. With BIAS the sub below the lower note is 30–37 dB stronger.
- **Unison and the octave are the exceptions.** The products of a near-unison or an octave fall on harmonics that
  already exist, so the paraphonic path makes *fewer* new partials than two separate saturated voices.
- **One key is the same instrument either way.** This is where most mono playing happens: Helios's character there
  comes from its oscillators, filter and drive, not from paraphony.

So the conditions under which a paraphonic architecture is worth more than a polyphonic one are narrow and specific:
two keys held, a shared curve driven enough to bend, and an interval between a second and a sixth. Helios's design
choices should serve that case, and must not damage the other ones.

---

## 2. Reference instruments

Only what a source states is listed. "Not found" means these searches did not find it.

| instrument | voices and assignment | envelopes | glide | what is shared | evidence |
|---|---|---|---|---|---|
| **Dreadbox Erebus (reissue)** | 1 key: both oscillators; 2 keys: OSC1 low, OSC2 high; 3+: OSC1 low, OSC2 **the last played note, as long as it is higher than OSC1** | filter ADSR, amp AR (log opening), keyboard re-trigger on the ADSR | **a glide rate for each oscillator** | filter and VCA; a "pre-fed" resonance always active at 1/6 of the input gain; resonance raises the output level | owner's manual §2.1, 2.3–2.5 [1] |
| Erebus (review) | "multi mode … retriggers the envelope on each note regardless of any legato" | | | | Sound On Sound [2] |
| **Dreadbox Nyx** | the same three-case rule as the Erebus | no retrigger on a second key | | one signal path; per-oscillator CV inputs | Nyx manual §2.1 [3]; MusicRadar [4] |
| **Moog Matriarch** | 2-note: oscillators 1+2 and 3+4 in pairs; 4-note: each new key its own oscillator | shared; first note and last release follow the envelope | | one filter section | reviews and Moog forum [5] |
| **ARP Odyssey** (Korg reissue) | duophonic: VCO-1 low-note priority, VCO-2 high-note priority | | | | Korg specifications [6]; SOS on duophony [7] |
| **Korg Mono/Poly** | four VCOs; poly mode assigns keys to oscillators | one envelope | | one 24 dB filter | SOS [8] |
| **Sequential Pro 3** | 3-voice paraphonic | "individually-gated envelopes per oscillator" | | one filter (a KVR listing says "share a common filter and envelopes": conflicting) | Sequential product page [9] |
| **Waldorf Pulse 2** | Para-8 / Para-4: only OSC 1's pulse oscillators, one or two per note; DCOs 2 and 3 off | | | one filter | manual excerpt, SOS [10] |
| **Arturia MicroFreak** | up to 4 voices, digital oscillators | one envelope copied per voice into digital VCAs ("Amp Mod"); each voice its own level | | one analog filter; cycling envelope mono | Arturia support [11] |
| **Moog Grandmother** | **monophonic** (no paraphonic mode found) | | | relevant for its overdriving mixer | nonlinear-interaction §2 |

[doc] What sets the paraphonic instruments apart:

- **Assignment is the main difference between them**, not the filter. Low/high (Odyssey, Erebus with two keys),
  "low + last above" (Erebus, Nyx with three or more), round-robin in order of striking (Matriarch's 4-note mode).
- **Articulation spans a range.** One shared envelope that never re-triggers (Nyx's second key), a re-trigger switch
  (Erebus, Matriarch's Multi Trig), a gate per oscillator (Pro 3) and an envelope copied per voice into VCAs before the
  shared filter (MicroFreak). The newer instruments move towards per-voice articulation, that is, towards polyphony.
- **The Erebus has two glides.** Helios had them and removed one: the second glide time measured under the knob rule's
  threshold (specs/voice.md, Knobs).
- **The Erebus's "pre-fed" resonance** keeps some resonance on always (1/6 of the input gain, by the manual). Helios's
  ladder has a resonance of 0 at RESO 0. Whether to copy it is a sound-matching question for the reference listening,
  not a paraphony one. [hyp] At HeliOS's RESO 30 the difference is probably small.

None of the sources describe interaction *between* the oscillators beyond sync and cross-mod, nor oscillator pulling.
The documented character of these instruments is assignment, articulation and a shared filter; the interaction
studied below comes from the circuits (nonlinear-interaction §2) and from physics, not from their manuals.

---

## 3. Mechanisms measured

### 3.1 Pulled oscillators

**The physics** [doc]. Two oscillators that share a supply or a substrate pull each other. The coupling injects one
oscillator's waveform into the other's timing, and near a simple ratio they lock (Adler [12]; Razavi on injection
locking and pulling [13]). For a relaxation oscillator, such as a saw core (a capacitor ramps to a comparator's
threshold, then resets), the injection acts mostly at the threshold. Mirollo and Strogatz showed that pulse-coupled
integrate-and-fire oscillators synchronise [14]. Synth-specific measurements of VCO pulling were not found: that it
happens in analog paraphonic synths is [hyp].

**The model** [new]. Each oscillator resets when its ramp reaches 1 + K × the other's output (a saw in −1…1), and
starts its next cycle from what is left over. K is the coupling. In the firmware this is a phase step at the wrap:
`ph -= K × other`.

**Near unison** (110 Hz, 6 s per point; `coupling`; figure: heard against set detune):

| K | lock width | heard at +2 c | +4 c | +8 c | +12 c |
|---|---|---|---|---|---|
| 0 | 0 | 2.0 | 4.0 | 8.0 | 12.0 |
| 0.0005 | 3 c | 1.6 | 3.8 | 7.9 | 12.0 |
| 0.001 | 6 c | **0 (locked)** | 2.7 | 7.6 | 11.6 |
| 0.002 | 12.5 c | 0 | 0 | 6.0 | 10.7 |

![heard detune](paraphonic/fig/coupling_unison.svg)

[meas]:

- Inside the lock the two oscillators run at one frequency and a fixed phase: no beat at all.
- Just outside it the beat is **slower and uneven**: the pair dwells near one phase, then slips through a cycle
  quickly. A free pair's beat is an even swell; a pulled pair's is a held tone with a "breath" now and then.
- Further out (≥ 2× the half-width) the coupling hardly shows: HeliOS's 8-cent OSC2 detune beats at 7.6 cents with
  K = 0.001.

![the beat at +4 cents](paraphonic/fig/coupling_beat.svg)

**Over the whole range** (the staircase; `lock_width_cents`, from a coarser 1.7-cent grid):

| K | 1:1 | 2:1 | 3:2 | 4:3 | 5:3 | 5:4 |
|---|---|---|---|---|---|---|
| 0.001 | 3.5 c | 3.5 c | 1.2 c | — | — | — |
| 0.002 | 10.4 c | 8.7 c | 3.5 c | 1.3 c | 1.0 c | — |

![the pull towards small ratios](paraphonic/fig/coupling_staircase.svg)

[meas] The octave locks almost as readily as the unison, the fifth at a third of that, and narrower ratios hardly at
all. So the pulling acts exactly where §1 found the shared curve weakest (unison and octave). The two mechanisms
complement each other:

- **unison and octave:** the oscillators pull;
- **thirds to sixths:** the curve intermodulates.

**Why it is musical** [hyp]: an analog-like detuned unison does not beat as a perfect sine of the detune: it hangs
and slips. VINTAGE today gives each oscillator its own random walk, which makes the detune *wander*; pulling makes the
pair *interact*. A ten-second sweep through unison and through a fifth, free and pulled, is in
`para-couple-{unison,fifth}-{free,pulled}.wav`.

**The risk** [meas]: inside the lock, a fat detuned unison goes thin, as one oscillator. With K tied to VINTAGE and at
most 0.001 (a lock 6 cents wide at VINTAGE 127; ~1.4 cents at HeliOS's VINTAGE 30), a set detune of 8 cents or more
keeps beating. VINTAGE's per-note draws (up to ±4 cents) may fall inside it: one note in a few would then sound locked.
That is an analog behaviour, but it should be heard before it ships.

**Cost:** a multiply and a subtraction at each wrap, for each oscillator (once a cycle: well under one instruction a
sample on average). The phase step leaves a tiny unsmoothed jump in the saw (K × 2 of full scale, under −54 dB at
K = 0.001); [hyp] below the drive's own aliasing.

### 3.2 X-MOD: the interval is the timbre

Helios's X-MOD is linear FM, OSC2 into OSC1, the deviation proportional to OSC1's own frequency
(`cv_render_block`). With OSC1 on the lower key and OSC2 on the upper, the FM ratio *is* the interval played, and the
index is d × f₁/f₂: the wider the interval, the gentler the FM. This follows from FM theory [15]: sidebands at
f₁ ± k·f₂ fall on one harmonic series only if f₂/f₁ is a ratio of small integers. Roughness of the two saws, with X-MOD
depth d (`xmod`):

| interval | d = 0 | d = 0.15 | d = 0.4 |
|---|---|---|---|
| unison +7 c | 0.127 | 0.108 | 0.097 |
| m2 | 0.125 | 0.292 | 0.397 |
| M2 | 0.140 | 0.342 | **0.558** |
| m3 | 0.141 | 0.337 | 0.524 |
| M3 (ET) | 0.134 | 0.319 | 0.520 |
| M3 (5:4) | 0.128 | 0.175 | 0.205 |
| 4th | 0.118 | 0.166 | **0.200** |
| tritone | 0.118 | 0.288 | 0.431 |
| 5th (ET) | 0.094 | 0.115 | **0.130** |
| 5th (3:2) | 0.089 | 0.104 | 0.109 |
| m6 | 0.107 | 0.252 | 0.349 |
| M6 | 0.102 | 0.252 | 0.388 |
| m7 | 0.102 | 0.253 | 0.418 |
| octave | 0.030 | 0.030 | 0.029 |

![X-MOD roughness by interval](paraphonic/fig/xmod_rough.svg)

[meas]:

- **Consonant under FM:** the fourth, the fifth and the octave. Their roughness barely rises. At the octave the
  sidebands land on the saw's own harmonics: the timbre changes with no new frequency at all.
- **Rough under FM:** seconds, ET thirds, the tritone, sixths and sevenths, 3–4× the clean pair.
- **The just third is twice as smooth as the ET one** under FM (0.205 against 0.520). OSC2's DETUNE can tune a third
  towards just: −14 cents makes a 5:4 out of an ET major third.

So X-MOD on Helios is an *interval-dependent* control: power chords stay clean and bell-like, a second or a tritone
turns metallic. Nothing has to be added for it. What is missing is a factory sound that shows it (§5).
`para-xmod-walk.wav`: a held A1, the upper key walking up from unison to the octave, X-MOD at 0.4.

### 3.3 SYNC: the upper key plays a formant

With OSC2 hard-synced to OSC1, OSC2 restarts at every OSC1 cycle, so the sound's period is OSC1's: **the pitch is the
lower key's**. What OSC2's own frequency sets is where the energy sits in the spectrum. With paraphony, OSC2 is the
upper key: the second key moves a formant over a fixed pitch. The centroid of the synced saw, in harmonics of the
lower key (`sync`):

| interval (semitones) | 0 | 3 | 6 | 9 | 12 | 15 | 18 | 21 | 24 |
|---|---|---|---|---|---|---|---|---|---|
| centroid (harmonic) | 2.6 | 2.5 | 2.9 | 3.9 | 4.5 | 4.5 | 5.8 | 6.0 | 7.4 |

![sync formant](paraphonic/fig/sync_formant.svg)

[meas] Over two octaves the centroid moves from the 2.6th to the 7.4th harmonic, nearly in proportion above the
octave. Held bass, moving upper key: one pitch, a vowel that talks. This is the classic sync sweep, but played from
the keyboard and quantised to the keys instead of swept by an envelope. `para-sync-line.wav` plays it.

A synced sound on Helios today responds to the second key this way already. The factory SYNC LEAD was taken out
because it "squealed like a ring modulator on high notes" (CHANGELOG): its OSC2 sat at 4′, two octaves up. A sound
built for this (OSC2 at the same footage, the filter half open, a held bass) is a different use of the same block.

### 3.4 Filter output back into the drive

The Minimoog's "feedback trick" (the output into the external input) is reported by users, not documented by Moog
(nonlinear-interaction §2). Modelled as Helios's path with the ladder's output fed back into the drive's input through
a 20 Hz high-pass and one sample of delay, gain g (`feedback`, two saws at 110 Hz, cutoff 1.3 kHz, RESO 30):

| | M3: new / sub | M3: centroid | M3: crest | 5th: sub | one key: centroid |
|---|---|---|---|---|---|
| g = −1.5 | −18.0 / −39.3 | 477 Hz | 10.8 dB | −39.1 | 297 |
| g = 0 (Helios) | −18.6 / −41.4 | 273 | 9.5 | −41.0 | 200 |
| g = +0.8 | −14.1 / −33.1 | 231 | 8.2 | −42.1 | 154 |
| g = +1.6 | −10.2 / −25.3 | 203 | 6.8 | −31.3 | 128 |
| g = 0, DRIVE ×3 | −12.9 / −37.8 | 270 | 8.1 | −37.6 | 191 |
| g = 0, DRIVE ×6 | −8.6 / −40.1 | 272 | 6.6 | −40.8 | 202 |

[meas]:

- **Positive feedback** darkens (the centroid falls by a quarter to a half), compresses (the crest falls) and, on a
  third, strengthens the sub by 16 dB. It never ran away: the tail after the input stopped was exact silence at every
  gain, because the loop gain at the frequencies it passes stays under 1 at this resonance.
- **Negative feedback** brightens and roughens (on a third, roughness 0.15 → 0.26).
- **Against what exists:** the sub it adds is what BIAS adds (nonlinear-interaction: −26.5 dB on a fifth); the
  compression is DRIVE's; the darkening is the cutoff's. It is a new *combination*, not a new behaviour.

Verdict: not worth a control. [hyp] At high resonance or with an echo in the loop it could do more (instability,
sub-harmonic "fracture"); that is the Experimental architecture of the first study, and needs a CPU budget first.
`para-feedback-{0,1.2,-1.5}.wav`.

### 3.5 The joining key: legato, re-trigger, or a gate per oscillator

A held A2; E3 joins at 0.8 s, leaves at 1.6 s; C♯3 joins at 2.4 s. The filter's envelope sweeps the ladder 4.5
octaves. Four ways to greet a joining key; the peak energy above 2 kHz in the 60 ms after it, against the first
note's attack (`join`):

| mode | E3 joins | C♯3 joins |
|---|---|---|
| legato (Helios) | −12.0 dB | −13.3 dB |
| the filter envelope restarted from its level | **0.0 dB** | **+0.2 dB** |
| both envelopes from 0 (a multi-trigger) | 0.0 | +0.2 |
| OSC2 gated: off, then up over 4 ms | −12.3 | −13.3 |

![onsets](paraphonic/fig/join_onsets.svg)

[meas]:

- In legato the joining note has no attack of its own: it appears inside the sustain. That is the classic
  paraphonic sound, and the second key is a *pitch* change, not a new note.
- Restarting the filter envelope from where it is gives the joining note a full attack, with no dip in the held
  note: a two-voice "pluck" through one filter. The amplitude restart from 0 sounds the same at the onset, but cuts the
  held note. That is the Erebus's re-trigger and the Odyssey's precision ("multi mode … retriggers the envelope on each
  note regardless of any legato" [2]).
- **A 4 ms gate per oscillator does nothing audible.** The MicroFreak's per-voice VCAs [11] matter because each voice
  has a whole envelope; a gate alone, before a shared filter, is not an articulation. Per-oscillator envelopes are a
  step towards polyphony, and need the state and a control.

So "restart the filter envelope from its level" is the one articulation worth having. It needs a switch, and Helios
has none to spare; it is listed in §5 as the first candidate if a control frees up.
`para-join-{legato,current,zero,oscgate}.wav`.

### 3.6 Glide: one time, or one rate

Helios glides each oscillator with a one-pole of one time constant, so both arrive together and the interval between
them changes smoothly from the old to the new one. A constant-rate glide (semitones a second) lands the smaller move
first. Measured on three chord changes, 120 ms against 12 semitones a second (`glide`):

| change | the interval settles: one-pole | constant rate | constant rate: the oscillators arrive |
|---|---|---|---|
| C–E → D–G | 276 ms | 242 ms | 167, 250 ms |
| C–G → E–A | 360 ms | 325 ms | 333, 167 ms |
| A–C → G–E | 491 ms | 325 ms | 167, 333 ms |

![interval while gliding](paraphonic/fig/glide_interval.svg)

[meas] With two lines both laws move the interval monotonically from the old one to the new; neither passes through a
third interval. The difference is timing: the constant rate makes the lines audibly separate (one lands first), the
one-pole keeps them parallel. Under the shared curve that means the difference tones sweep for a shorter or longer
time, not to different places. It does not earn a second law. (The Erebus's two glide rates [1] give the same
separation, and Helios removed its second glide under the knob rule.) `para-glide-{onepole,rate}.wav`.

### 3.7 Three keys and more

| held keys, in the order struck | Helios now | Erebus and Nyx [1][3] |
|---|---|---|
| A2 | both A2 | both A2 |
| A2, E3 | A2 / E3 | A2 / E3 |
| A2, E3, C♯3 | A2 / E3 (C♯3 changes nothing) | **A2 / C♯3** (the last, above OSC1) |
| A2, E3, C♯3; E3 let go | A2 / C♯3 | A2 / C♯3 |
| A2, E3, C♯3, B3 | A2 / B3 | A2 / B3 |

[doc] With the Erebus rule a held bass note is a drone, and the upper oscillator follows the melody played above it,
including the notes struck *below* the previous top note. With Helios's rule a melody over a drone only works while it
rises. The Erebus rule is the reference's behaviour (specs/voice.md names the Erebus reissue as the reference), costs
nothing, and makes the X-MOD and SYNC uses of §3.2–3.3 playable with one hand on a drone.

[hyp] A question for the change: whether "the last above OSC1" also applies when the last key is let go (the Erebus
manual does not say). Returning to the highest still held is the natural reading, and Helios's release rule already
does that.

**Key tracking** follows the middle of the two pitches. With a held bass and a melody, the cutoff then moves by half
the melody's steps. That is a reasonable compromise between "the bass stays dark" (the lowest) and "the lead stays
bright" (the highest). No change proposed.

---

## 4. Candidates

More than twenty mechanisms, each scored 1 (low) to 5 (high). "Firmware" scores how little it adds: 5 is no code or a
few lines, 1 is a new block with a control. Studied: the section where it was measured, here or in the first study (NI).

| # | mechanism | sound | unique | paraphonic | CPU | firmware | studied | verdict |
|---|---|---|---|---|---|---|---|---|
| 1 | shared asymmetric drive (DRIVE, BIAS) | 5 | 4 | 5 | 5 | — | NI | **built** |
| 2 | ADAA on the drive curve | 2 | 1 | 2 | 4 | — | NI | **built** |
| 3 | pulled oscillators (pulse coupling) on VINTAGE | 3 | 5 | 5 | 5 | 5 | §3.1 | **recommend** |
| 4 | the Erebus's third-key rule | 3 | 2 | 5 | 5 | 5 | §3.7 | **recommend** |
| 5 | X-MOD as interval timbre | 4 | 4 | 5 | 5 | 5 (exists) | §3.2 | **a factory sound** |
| 6 | SYNC with the upper key as a formant | 4 | 4 | 5 | 5 | 5 (exists) | §3.3 | **a factory sound** |
| 7 | filter envelope restart from its level on a joining key | 4 | 2 | 4 | 5 | 2 (a switch) | §3.5 | if a control frees up |
| 8 | full multi-trigger (both envelopes from 0) | 3 | 1 | 3 | 5 | 2 | §3.5 | no: cuts the held note |
| 9 | per-oscillator gate before the filter | 1 | 2 | 4 | 4 | 3 | §3.5 | no: inaudible |
| 10 | per-oscillator envelopes (MicroFreak, Pro 3) | 4 | 1 | 2 | 3 | 1 | §2 | no: towards polyphony |
| 11 | filter output → drive feedback | 3 | 2 | 3 | 4 | 2 | §3.4 | no: overlaps BIAS and DRIVE |
| 12 | INTERACTION (per-osc ↔ shared curve) | 2 | 3 | 5 | 3 | 2 | NI | dropped (NI status) |
| 13 | SAG / dynamic bias | 2 | 2 | 2 | 4 | 2 | NI §4.3 | no: 1–4 dB effect |
| 14 | constant-rate glide or two glide times | 2 | 1 | 3 | 5 | 2 | §3.6 | no: knob rule removed the second glide |
| 15 | note-count-dependent drive ("the chord blooms") | 2 | 3 | 5 | 5 | 4 | NI §6 | no: the curve already does it |
| 16 | interval-dependent bias | 2 | 4 | 5 | 5 | 3 | [hyp] | no: BIAS's sub already depends on the interval |
| 17 | key tracking by lowest / highest / last | 2 | 1 | 4 | 5 | 3 | §3.7 | no: the middle is a good compromise |
| 18 | Erebus "pre-fed" resonance at RESO 0 | 2 | 1 | 1 | 5 | 4 | §2 | a sound-matching question |
| 19 | correlated drift (a shared component) | 1 | 1 | 2 | 5 | 4 | [hyp] | no: it moves pitch, not the interval |
| 20 | supply sag on pitch (louder flattens both) | 1 | 3 | 3 | 5 | 4 | [hyp] | no evidence found; not proposed |
| 21 | OSC1 → OSC2 X-MOD as well (mutual FM) | 3 | 3 | 5 | 4 | 2 | [hyp] | no: a second depth or a mode |
| 22 | audio-rate LFO into the cutoff (Erebus LFO to 3 kHz [1]) | 3 | 2 | 2 | 5 | 2 | §2 | no: a range change to an LFO that knob rules fixed |
| 23 | round-robin assignment (Matriarch 4-note) | 2 | 1 | 3 | 5 | 3 | §2 | no: with two oscillators it is the Erebus rule, less musical |
| 24 | hysteresis / tape-like curve memory | 2 | 3 | 3 | 1 | 1 | NI §3 | no: cost, aliasing |
| 25 | 2× oversampling of the drive and ladder | 2 | 1 | 2 | 1 | 2 | NI §4.4 | only if a device measurement leaves room |

[hyp] Ranking by "a voice of its own per unit of firmware": 3, 4, 5, 6, then 7.

---

## 5. Recommendation

### 5.1 Pulled oscillators on VINTAGE [new]

- **What:** at each oscillator's wrap, step its phase back by K × the other oscillator's current naive output.
  **As built:** the same timing, without the step: at each wrap the oscillator sets the length of its next cycle to
  (1 + K × the other's output), its increment × (1 − K × s) until the next wrap. A phase step would put a small jump
  in the saw (and, past the start of the ramp, wrap it twice); a cycle a little longer has no jump. Simulated with the
  §3.1 model, it locks over the same widths (K = 0.001: ±3 cents; 0.002: ±7; 0.005: past ±12, the fifth and the
  octave too).
- **Control (built):** its own knob, PULL on HARMONICS, K = 0.005 × PULL / 127. (Proposed first: none, K = VINTAGE ×
  0.001 / 127. The author chose a knob: VINTAGE's presets keep their sound, and the top of the turn can lock on
  purpose.)
- **Off:** when SYNC is on (OSC2 is locked to OSC1 already) and when either oscillator is OFF.
- **Pseudocode**, in `cv_render_block` after the two `osc_step` calls (Q15 K, the outputs Q16-ish as `o->prev`):

  ```c
  /* per block: */
  int32_t kq = sy || !w1 || !w2 ? 0 : (int32_t)pv[CP_VINTAGE] * 33 / 127;   /* K in Q15: 0.001 = 33 */
  /* per sample, after s1 and s2: */
  if (kq) {
      if (cv.o1.ph < ie)    cv.o1.ph -= (uint32_t)((cv.o2.prev * kq) << 1);   /* K x OSC2's level, in phase units */
      if (cv.o2.ph < inc2)  cv.o2.ph -= (uint32_t)((cv.o1.prev * kq) << 1);
  }
  ```

  The scaling must be derived from `osc_naive`'s range when it is built: the point is a phase step of K cycles per
  unit of the other's output, at the wrap only.
- **Cost:** two compares a sample and two multiplies a cycle: under 3 instructions a sample [hyp]. As built (a
  64-bit multiply a sample for each oscillator's increment): about 20 host instructions a sample while PULL is up, none
  at 0 [meas, callgrind].
- **Tests:** a host check that VINTAGE 0 is bit for bit; that two oscillators set 1 cent apart at VINTAGE 127 lock
  (their beat in the output's envelope disappears) and 12 cents apart keep beating; `knob_check.py` for VINTAGE.
- **Risk:** a unison inside the lock loses its beat. Listen to HeliOS and the bass sounds at VINTAGE 30 and 127
  against `para-couple-*.wav` before shipping.

### 5.2 The Erebus's third-key rule [doc]

- **What:** in `cn_assign`, with three or more keys held, OSC2 plays the most recently struck key above the lowest
  one; with two keys, the higher as now. On a release, OSC2 goes back to the last struck key still held above the
  lowest.
- **Control:** none. A behaviour change, in the spec's Note assignment.
- **Cost:** a loop over at most 16 held notes once a control block, as now.
- **Tests:** `tests/notes_test.c` gains the cases of the §3.7 table; the arpeggiator is untouched (it plays one note).

### 5.3 Two factory sounds [meas]

Not code. Two presets that show what only a paraphonic Helios does, replacing two of the bank's weaker ones:

- **an X-MOD interval sound:** saws at 8′, X-MOD about 60, DRIVE moderate, BIAS up; fifths and fourths ring like
  bells, seconds and tritones growl;
- **a sync "vowel" sound:** OSC1 saw 16′, OSC2 saw 8′ synced, cutoff half open, some glide; hold a bass key, play the
  upper line.

Each preset change goes through `knob_check`-like listening and `tests/phrase_check.py`'s level rules.

### 5.4 Later, if a control frees up

The filter envelope's restart from its level on a joining key (§3.5): the one articulation the measurements support.

### Roadmap

1. Listen to the WAVs here; decide 5.1 and 5.2.
2. 5.2 (smallest, documented).
3. 5.1 with its host check; then the device's GLOBAL time with a chord held.
4. 5.3, by ear, against the Erebus reference.
5. Stop. Everything else in §4 stays documented, not built.

---

## 6. Evaluation methodology

For each change, against the current firmware and, for the mechanisms here, against a polyphonic and a linear path:

- **Signals:** one note; a unison detuned 0–12 cents; the octave; fourths, fifths, ET and just thirds; the tritone;
  chromatic seconds; a slow two-note chord change with glide; a joining and leaving key; OSC2 at a lower level than
  OSC1.
- **Measures:** the share of new partials and of the sub (the first study's `analyse`), Sethares roughness, the
  centroid, the crest factor; for coupling, the heard detune and the beat's envelope; for any curve, the aliasing of
  a saw at 1661 Hz; for CPU, callgrind on the host and GLOBAL's audio time on the device.
- **Level:** every comparison at equal RMS; listening at equal loudness.
- **Listening:** A/B against the current firmware and the Erebus reference, by ear, as the voice validation does.
- **Knob rule:** a change that moves a knob's sound runs `tests/knob_check.py` again.

---

## 7. Problems and mitigations

| problem | where | mitigation |
|---|---|---|
| a locked unison goes thin | §3.1 | K on VINTAGE at most 0.001: a 6-cent lock at the top, ~1.4 at HeliOS's |
| the phase step aliases | §3.1 | it is K × 2 of full scale at most (< −54 dB); check the 1661 Hz saw |
| a held note cut by re-triggering | §3.5 | restart from the level, never from 0 |
| the third-key rule surprises a player used to Helios | §3.7 | it is the reference's; the spec and the manual say so |
| feedback self-oscillates or latches | §3.4 | not proposed; a high-pass and one sample of delay in the loop if it ever is |
| X-MOD presets too rough on a held cluster | §3.2 | the voice has two oscillators: only the outer keys sound |

---

## 8. Limits of this study

- Floating-point models of Helios's path, not its fixed-point code; the coupling model is the simplest pulse coupling,
  not a circuit simulation of a VCO.
- The coupling's existence in analog paraphonic synths was not found documented; that it sounds analog is [hyp].
- Roughness is an indicator, the levels RMS-matched, not loudness-matched; no listening tests yet.
- The reference survey covers what the sources here state (§2); manuals for the Pro 3 and the Matriarch were not read
  in full.

---

## 9. Reproducing

```
python docs/research/paraphonic/lab.py                  # about two minutes: figures, results.json, build/research/para-*.wav
python docs/research/paraphonic/lab.py exp_coupling     # one experiment (exp_poly_vs_para, exp_xmod, exp_sync,
                                                        # exp_glide, exp_feedback, exp_join)
```

Needs numpy and scipy; it loads the first study's `nonlinear/lab.py` for the oscillators, the analysis and the plots.

---

## References

1. Dreadbox, *Erebus Reissue Owner's Manual* (§2.1 Paraphony, 2.3 Oscillators, 2.4 Filter, 2.5 Amplifier).
   https://cdn.shopify.com/s/files/1/0527/2557/9960/files/Erebus-Reissue-Owners-Manual.pdf
2. Sound On Sound, *Dreadbox Erebus* review. https://www.soundonsound.com/reviews/dreadbox-erebus
3. Dreadbox, *Nyx* owner's manual (§2.1 Paraphony). https://www.manualslib.com/manual/3568161/Dreadbox-Nyx.html?page=4
4. MusicRadar, *Dreadbox Nyx 2* review. https://www.musicradar.com/reviews/dreadbox-nyx-2
5. Perfect Circuit, *Moog Matriarch*. https://www.perfectcircuit.com/signal/moog-matriarch-spotlight ; Moog forum,
   *Matriarch: staccato playing in paraphonic modes*. https://forum.moogmusic.com/t/matriarch-staccato-playing-in-paraphonic-modes/21172
6. Korg, *ARP Odyssey specifications*. https://www.korg.com/us/products/synthesizers/arpodyssey/specifications.php
7. Sound On Sound, *Duophony*. https://www.soundonsound.com/techniques/duophony
8. Sound On Sound, *Korg Mono/Poly* (retro review). https://www.soundonsound.com/reviews/korg-monopoly
9. Sequential, *Pro 3*. https://sequential.com/hybrid-analog/pro-3/ ; KVR, *Pro 3*. https://www.kvraudio.com/product/pro-3-by-sequential
10. Waldorf, *Pulse 2 manual*. https://analoguehaven.com/waldorf-music/pulse-2/manual.pdf ; Sound On Sound,
    *Waldorf Pulse 2*. https://www.soundonsound.com/reviews/waldorf-pulse-2
11. Arturia support, *MicroFreak: general questions*. https://support.arturia.com/hc/de/articles/4405748052626-MicroFreak-Allgemeine-Fragen
12. R. Adler, "A study of locking phenomena in oscillators", *Proc. IRE* 34(6), 1946.
13. B. Razavi, "A study of injection locking and pulling in oscillators", *IEEE JSSC* 39(9), 2004.
14. R. E. Mirollo, S. H. Strogatz, "Synchronization of pulse-coupled biological oscillators", *SIAM J. Appl. Math.*
    50(6), 1990.
15. J. Chowning, "The synthesis of complex audio spectra by means of frequency modulation", *JAES* 21(7), 1973.
16. W. A. Sethares, "Local consonance and the relationship between timbre and scale", *JASA* 94(3), 1993.
