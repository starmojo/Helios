# Screen: the sun

Helios's look is **an engraving in gold on black**: a sun with a corona of fine rays, orbits with planets and a few stars, as on celestial charts. No frames, rules, chevrons or beads: the drawing is the sun and the graphs, and the text. Built in `firmware/src/helios_sun.h` and `firmware/src/helios_home.h` (HOME) and `helios.c` (the other pages, the strip, the settings).

## Visual language

| Element | On the FM-1 |
| --- | --- |
| Ground | `C_GROUND` RGB 10, 9, 7, warm black, never pure black |
| Gold | `C_GOLD` RGB 212, 175, 55 for lines and the sun; `C_GILT` RGB 250, 222, 140 for highlights and what is live now |
| Sand, bronze | `C_SAND` RGB 214, 196, 150 for text; `C_BRONZE` RGB 92, 70, 32 for orbits, axes and what is dim |
| Lines | 1 px, like an engraving; a ray or a curve may get a dim line beside it, never a glow |

Everything is lines, rectangles, filled discs and points in fixed point; no bitmaps.

One style on every page: an axis is a dim bronze rule with ticks suited to the graph; a curve is a 2 px gold line, a second channel sand; hatching is dim bronze; what runs now is a gilt bead in a faint ring. Text: titles gold, values and what is live gilt, labels sand, hints bronze. Drawn in the main loop only, about 20 frames a second; the audio interrupt publishes the values the screen reads. The MASTER spectrum and output meters collect data only while that page is visible.

## HOME

GLO → GLOBAL → K4 selects the animation on both boards. Press HOME to see it. The status text, quick panel, effect stars, echo dust and knob strip are shared across all four choices.

| K4 | Animation |
| --- | --- |
| ORIGINAL | The sun and orbiting oscillators described below. |
| HORIZON | A solar eclipse above mountain ridges. Ripples follow pitch and the reflection brightens as the filter opens. |
| EVENT HORIZON | A tilted disc around a dark centre. CUTOFF changes its brightness. RESO and ENV AMT broaden the arcs. |
| TWO WAVES | A central eclipse between oscillator traces. Each shows waveform, pulse width, footage and mix level. |

The choice belongs to the device settings (version 10). Settings save automatically once two seconds have passed since the last change, the voice is quiet and transport is stopped. Older settings and invalid selections use ORIGINAL.

### ORIGINAL

| Element | Driven by |
| --- | --- |
| Sun disc | Breathes with the amp level (radius 22 to 25 px) |
| Moon | The filter. CUTOFF places it: a dark disc over the sun when closed (a full eclipse), sliding off to the left on the sun's level as it opens, clear and gone near the top. It does not travel with the envelope or the LFO |
| Moon's corona | ENV AMT: thin gilt rings round the moon, 1 at 0 and 6 from ±40 on, brighter the larger the amount (quick at first, so a small amount shows), standing even with nothing played; they flare to full as the envelope and the LFO move the cutoff (40 steps or more), up fast and down slower. Drawn under the sun's disc, so they show round the rims |
| Eclipse (ORIGINAL) | The rays shorten as a moving gold corona emerges. Their brightness overlaps at partial eclipse, leaving the moon dark without a bright outline. |
| Corona: fine rays (120) | The resonance: short and dim at 0, long and bright as RESO rises; a little longer with the amp level; colour from cutoff (bronze closed, gold open); OSC2's detune makes them shimmer at a beat |
| Long rays (24) | Length from the amp level. Straight for a pulse wave, swaying flames for a saw, alternating for saw + pulse (OSC1's wave, OSC2's when OSC1 is off) |
| Turn | The corona turns with the mean pitch: one turn in ~22 s at C4, twice as fast an octave up, C6 at most; nearly still in silence |
| Orbits | One per footage, 4′ innermost, 32′ outermost; dashed, the far half behind the sun |
| Planets | OSC1 and OSC2 on their footages' orbits, so the orbit is the octave; circling faster the higher they play (a turn in ~6 s at C4). The planet is the wave: a saw is a full disc with a ring around it, a pulse a disc lit from the left as far as its pulse width, saw + pulse the lit part and the ring. Brighter the more of it BLEND lets through, and while sounding; hidden when the oscillator is off |
| Flare | Each note struck sends a gilt ring out from the sun over 650 ms; notes struck together share one |
| Dust | The echo's repeats throw gold dust, fewer as it decays; DELAY THROW throws a burst |
| HOLD | The sun's rim and the long rays turn gilt |
| SYNC | The long rays flicker |
| Stars | One per effect, shown while its mix is above 0, longer and brighter the higher: ECHO top left, with a trail of one to five dashes for REPEATS, swelling with the echo's level (DELAY THROW: full); HALL top right, in a dotted halo as wide as SIZE; CHORUS bottom left, two stars swaying apart at its rate; PHASER bottom right, turning with its sweep; TREMOLO top middle, a pulsar: two beams flashing with the level (with HARMONIC, one the lows', one the highs', in turn) (shown while DEPTH is above 0 or REC throws it; the sun itself no longer dips or leans, which at a fast rate made one seasick). With every mix at 0 the sky is empty |
| Modulation | The LFO moves what it modulates, each by its depth: PITCH bobs the sun up and down, CUT flares the moon's corona, PWM swings the pulse planets' lit part. CHORUS sways the fine rays (±2°, a wave round the corona at its rate); PHASER sweeps two dark, short notches round the corona, wider with its depth; ROTARY turns a beacon: the long rays lit gilt and longer on the horn's open side, dim behind, turning with it at an eighth of its speed (calm even FAST) |
| DELAY THROW | All solar rays and the eclipse corona turn red immediately, including the rotary highlights. Release restores the normal palette. |
| REC | Each gesture has its own look on every HOME picture, so they are never confused. DELAY THROW: the sun is angry: the disc ember red and shaking a pixel, its rays redder, half as long again and all flames, lashing faster and wider, the fine ones flickering (the author: red alone did not look angry); let go, it cools back to gold over about half a second. TREMOLO: a gilt halo breathes round the sun (with HARMONIC its upper and lower halves in turn) and two rings a cycle ripple out from it, all smooth, in step with the tremolo up to 2 Hz and at a calm 2 Hz of their own past it; the sun itself is not dimmed (the author: dimming it at 1.5 Hz flickered more than the screen could follow). FREEZE: the sun and its rays whiten to ice over 1.2 s while up to 64 stars come out one by one round it, twinkling; let go, they fade in half a second |

Over the sun: the preset's number and the sound's name at the upper left (`*` once edited), the footages `8′ 16′` at the upper right (gilt for 1.2 s after a change), HOLD, SYNC, SEQ (while the sequencer plays), THROW and PITCH (while HOME's PITCH is off 0: `PITCH +3.7`, so a bend left in is not forgotten) marks at the lower left, the MIDI source (USB or TRS) and CLOCK (an external MIDI clock) at the lower right, and on the stage's last line, just over the knobs, the quick panel's seven moons: HOME's own the full moon, then waning to new and waxing back, the one SELECT is on gilt, the others dim. Turning SELECT shows the panel's page name at the top in the middle for 1.5 s; while the panel is on another page than HOME's own, its short name (AMP ENV, FILTER ENV, CHARACTER, OSC, ECHO, HALL) stays over the moons in gilt, so the knobs' page is always said. HOME has no standing title.

## Other pages

The stage shows a graph on black, x 14 to 226: gold curves, a bronze axis, and a gilt point for what runs now.

**Every knob shows on its page's picture.** Turning any K on a page changes what its stage draws, at every value
and with no note playing too (a switch or a choice as plainly as a knob): the number on the strip alone is not
enough, a player looks at the picture. A knob that cannot be drawn honestly is a sign it does not belong on the
page. A new knob comes with its drawing, in the same change, and its row below says how it is drawn.

| Page | Graph |
| --- | --- |
| ECHO | A spiral galaxy, live. Ten arms, drawn always as dim threads, curl out of one centre, the voice (0.6 turn each); each arm is a time axis for the repeats. Each note struck takes an arm: its own again if it is still lit, else a free one, else the one whose note sounded longest ago; an arm stays taken while its note sounds and for the echo's life after (at most ten tails, so the cost is bounded). Pulses of light run out along the thread, one at the strike and another every TIME while the note is held; a pulse reaches the k-th repeat's place as that repeat sounds. A pulse is a glowing stretch 2 px wide whose length follows TIME (6 to 30 px), gilt at the head and fading behind, as bright as REPEATS leaves that repeat (a throw's feedback while thrown). Places along the arm: as many repeats as stay above −26 dB (3 to 12). A thread carrying a note is a little brighter, in TONE's colour; with MIX at 0 and no throw nothing goes in |
| HALL REVERB | A sun's magnetic field: field lines loop from pole to pole on both sides of a sun (a dipole, r = L sin² θ), the inner ones the early reflections, the outer ones the late, spread over 0.6 RT60, each lit by how loud the hall was that long ago, so after a note a bright band runs outward and the lines stay lit as long as the tail. Two crests roll outward through the lit lines, a round every 0.7 to 2.2 s by SIZE; gilt grains flow along each lit line from north to south. SIZE sets how many lines (5–17) and the crests' pace; AIR the late lines' colour and life (dark bronze and short when dark, pale sand and lasting when bright) and the grains (none at 0, up to four a side on each lit line, faster as it rises); MIX how bright the field is at rest and, through the hall's level, when it sounds. In the middle a still gold sun glowing with the voice, in a halo of thin rings, one when the hall is quiet, three and brighter as it sounds |
| MASTER | Light runs from the drive sun through the compressor's iris into a prism. GR reads the largest gain reduction before make-up and MIX since the last frame, and the iris gauge covers 0 to 18 dB. The DRY branch shows the uncompressed share below the iris. The prism shows ten output bands from 82 Hz to 8.9 kHz, with a dotted ray at the filter cutoff. The L/R meters below it show digital sample peaks after the output stage. |
| AMP ENVELOPE | One gold, lightly hatched curve from silence up to full. A, D, S and R label the phases. Attack, decay and release widths follow their knob positions, and sustain is a plateau of fixed width. The gilt point follows the live phase. |
| FILTER ENVELOPE, FILTER MOD | Two aligned plots share the same horizontal scale. ENV SHAPE shows the unscaled envelope, even when ENV AMT is zero. CUTOFF MOD shows its signed contribution on a dashed zero line, rising for positive amounts, falling for negative amounts and flat at zero. The gilt point follows the live phase on the applied curve. Filter release follows AMP REL. FILTER MOD also shows KEY TRK as a miniature keyboard and rising cutoff line. On the SMK-37, two wedges show VEL CUT and VEL AMP. |
| CHARACTER | Four labelled plots in two rows. Top left, K1 FILTER shows the selected response (24 DB, 12 DB or HP) with shading beneath it. CUTOFF moves the knee and RESO raises its peak. Top right, K2 X-MOD bends the slowly turning Lissajous figure (one turn in about 25 s). Bottom left, K3 VINTAGE sets the pitch drift along a horizontal line, still at zero. Bottom right, K4 DETUNE shows the signed offset in cents above OSC1 (gold) and OSC2 (sand). The two waves coincide at zero and slip faster as the offset grows. |
| LFO | Two cycles of the wave (four for S+H and random), as tall as DEPTH, gold; a flat bronze line at depth 0 (it moves nothing); a point at the LFO's phase, running over every cycle drawn. Under it TARGET, moving as the LFO moves it, and its name: PITCH a small sun bobbing, CUT the moon's corona flaring, PWM a pulse's width swinging |
| CHORUS | Two paths from the dry origin show the left and right taps on a 0 to 16 ms scale. Their endpoints follow the current delay in opposite directions, and the bands behind them show each tap's sweep range. With all modes off, the guides remain quiet. |
| PHASER | Left (gold) and right (sand) frequency-response curves over a logarithmic 80 Hz to 10 kHz scale. The notches move with the sweep and show the effect of TYPE, SCRIPT and AMOUNT. With AMOUNT at zero, the response is flat. |
| TREMOLO | The level over two cycles as a sound's outline, mirrored about the middle of the stage (full height the full level, the middle silence), gold and hatched; with HARMONIC the highs in sand against the lows; where it is now a gilt thread running along the outline, bright at its head and fading behind, over both cycles |
| ROTARY | The cabinet seen from above, the front down: the horn's wall, round all but its mouth, which turns (at a quarter of its speed, so FAST still reads; it keeps its own angle, so it goes all the way round); sound out of the mouth, further with AMOUNT; the drum's two vanes in the middle turning slower; BALANCE dims the one turned down; the two mics either side (together on MONO), lit as the mouth faces them; the back wall; the horn's live speed at the lower left during a change; DRIVE makes the sound's arcs ragged, more so the higher |
| GLIDE NOISE | Above, OSC1 (gold) and OSC2 (sand) approach the next pitch on a logarithmic 5 ms to 5 s scale. A gilt point marks each glide time at 95% of the transition. Times appear above the points, on separate rows when close and once when equal. OFF shows an immediate jump. Below, WHITE gives a dense flicker and PINK a wandering line with larger slow swings. The noise type sits above the trace. NOISE controls height and brightness, with a flat line at zero. |
| OSCILLATORS | One lane per oscillator, with its assigned note and footage. Both waveforms use a shared time scale; OSC2 restarts on OSC1's cycle with SYNC. While a note sounds, the waves run to the left as on a scope, slowed in proportion to pitch (C4 one period a second, at most four), and a gilt point at the right edge marks now: the real phase turns hundreds of times between frames, so shown directly it only flickers. On one note the faster lane keeps its true phase against the slower one, so DETUNE and VINTAGE drift it and a PULL lock holds it still. BLEND changes their brightness, and WIDTH changes the pulse's duty cycle. |
| FEEDBACK | A solar prominence rises from a curved, granular horizon. AMOUNT lifts and brightens 15 arches. Light travels along them while playing. The fine rays along the rim show the magnitude of the last 97 return samples, one per 16 audio frames. |
| HARMONICS | INPUT (thin sand) and OUTPUT (gold) share a slow scope. Bronze strokes every third pixel fill the gap between them. The input combines two sines at the oscillators' footages, with two OSC1 cycles across the screen moving at a quarter turn per second. DETUNE slides OSC2 against OSC1. SYNC restarts OSC2 on each OSC1 cycle. The output follows the voice's drive curve. DRIVE flattens peaks, BIAS makes the two halves asymmetric and FILT FM ripples the edge more as it moves away from zero. The strip shows the sync state. |
| SEQUENCER | The pattern's 16 steps as bars, higher for higher notes, as long as GATE; a two-note step a bar for each note, a rest none, the steps past STEPS dim. Playing: the step sounding gilt with a point over it. Stopped: the cursor's step gilt with a line under the axis, and `KEYS: STEP  REC: REST` as the hint. The tempo, RATE and the transposition (`+5` when not 0) on a line above. |
| ARPEGGIATOR | The arpeggio's next 16 steps as bars, higher for higher notes, as long as GATE; the step sounding now gilt with a point over it. The held notes make it (none held: C E G, dim, to show the pattern). The tempo and RATE on a line above. ARP off: the bars dim and "OFF: PRESS ARP" |
| SAVE AND NAME | The name, ten letters, the letter under edit underlined, and the preset it goes into |

The stage is 240 × 168. On every page but HOME its top 20 px are the top line: the page name in gold followed by a dot for each of its mode's pages, this one gilt (where the mode's button goes next; a message such as SAVED in gilt in their place for 1.5 s), the MIDI source (USB or TRS) at its left and SYNC at its right with an external clock. While SEL is held the stage lists seven presets and the strip shows how to load, save or cancel ([Presets](presets.md)).

## Strip and settings

The strip below the stage, 72 px on every page: K1–K4 in columns 60 px apart, each its name in sand above (seven letters at most, six beside another long one: ATK, DEC, SUS, REL; HARMONIC, eight, between two short ones), its value in gilt below (in units where they mean something: CUTOFF in Hz, RESO in %, times, rates), and between them a knob: a 270° track from 7:30 to 4:30, bronze, filled gold up to the value (DETUNE, ENV AMT and PITCH from 12 o'clock, a value either side of the middle), a shaded disc with a gilt pointer. A choice of at most twelve (the waves, the LFO's shape and target, the filter's type, the tremolo's shape, a switch (the chorus's MODE 1–4, HARMONIC, SCRIPT), the arpeggiator's mode, rate and octaves, the name's place) is a row of cells instead, the chosen one gilt. A knob that does nothing now is drawn dim, all bronze: WIDTH while neither wave has a pulse (it still turns, for when one does). The strip is drawn only when something on it changes.

The settings take the whole screen: GLOBAL | BACKLIGHT | OUTPUT as tabs (the open one gold; the SMK-37 has no BACKLIGHT), SCALE GUIDE as one; a 36 px row per knob: K n in bronze and the name in sand at the left, then a small knob and the value, two word buttons for a choice of two (the chosen one gold), or cells under the name with the chosen one's name at the right. GLOBAL's version, audio time and the second core's are under its rows. Settings show action confirmations at the bottom, below the tabs. The guide's octave of keys under its rows.

## Validation

- Host PNG renders (`python3 tests/stage_check.py` → `build/host/stage-sheet.png`, from `tests/scripts/stage.txt`): idle, one note, a two-note glide, HOLD, SYNC (set on HARMONICS), a DELAY THROW burst, HOLD off, footages, GLOBAL, two saws with long rays, the effects' stars, a closed filter (eclipse), a high resonance (corona), each page's graph, SAVE's name page, HARMONICS with SYNC, the SEQUENCER playing and stopped, the EDIT pages with a held note, GLIDE NOISE with both glides off and with different times, ROTARY and the three alternate HOME animations.
- Check gold, sand and bronze on the physical panel: the newer FM-1 panels shift colour (see [newer FM-1 screen](../docs/NEWER-FM1-SCREEN.md)); gold must not turn green or brown.
- On hardware: the frame time with `fm1_ticks()` (the stage sends about 54 ms of pixels at the panel's 12 MHz, so nearer 15 frames a second than 20; not measured), and that a chord or a fast CC stream is not delayed by drawing (Dinghy's `LCD_IDLE`).
