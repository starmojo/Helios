# Screen: the sun

Helios's look is **an engraving in gold on black**: a sun with a corona of fine rays, orbits with planets and a few stars, as on celestial charts. No frames, rules, chevrons or beads: the drawing is the sun and the graphs, and the text. Built in `firmware/src/helios_sun.h` (HOME) and `helios.c` (the other pages, the strip, the settings).

## Visual language

| Element | On the FM-1 |
| --- | --- |
| Ground | `C_GROUND` RGB 10, 9, 7, warm black, never pure black |
| Gold | `C_GOLD` RGB 212, 175, 55 for lines and the sun; `C_GILT` RGB 250, 222, 140 for highlights and what is live now |
| Sand, bronze | `C_SAND` RGB 214, 196, 150 for text; `C_BRONZE` RGB 92, 70, 32 for orbits, axes and what is dim |
| Lines | 1 px, like an engraving; a ray or a curve may get a dim line beside it, never a glow |

Everything is lines, rectangles, filled discs and points in fixed point; no bitmaps.

One style on every page: an axis is a dim bronze rule with ticks suited to the graph; a curve is a 2 px gold line, a second channel sand; hatching is dim bronze; what runs now is a gilt bead in a faint ring. Text: titles gold, values and what is live gilt, labels sand, hints bronze. Drawn in the main loop only, about 20 frames a second; the audio interrupt publishes the values the screen reads. The MASTER spectrum and output meters collect data only while that page is visible.

## The sun (HOME)

| Element | Driven by |
| --- | --- |
| Sun disc | Breathes with the amp level (radius 22 to 25 px) |
| Moon | The filter. CUTOFF places it: a dark disc over the sun when closed (a full eclipse), sliding off to the left on the sun's level as it opens, clear and gone near the top. It does not travel with the envelope or the LFO |
| Moon's corona | ENV AMT: thin gilt rings round the moon, 1 at 0 and 6 from ±40 on, brighter the larger the amount (quick at first, so a small amount shows), standing even with nothing played; they flare to full as the envelope and the LFO move the cutoff (40 steps or more), up fast and down slower. Drawn under the sun's disc, so they show round the rims |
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
| REC | While REC acts (DELAY THROW, the tremolo, the rotary), the sun is angry: the disc ember red and shaking a pixel, its rays redder, half as long again and all flames, lashing faster and wider, the fine ones flickering (the author: red alone did not look angry); let go, it cools back to gold over about half a second |

Over the sun: the preset's number and the sound's name at the upper left (`*` once edited), the footages `8′ 16′` at the upper right (gilt for 1.2 s after a change), HOLD, SYNC, THROW and PITCH (while HOME's PITCH is off 0: `PITCH +3.7`, so a bend left in is not forgotten) marks at the lower left, the MIDI source (USB or TRS) and CLOCK (an external MIDI clock) at the lower right, and on the stage's last line, just over the knobs, the quick panel's seven moons: HOME's own the full moon, then waning to new and waxing back, the one SELECT is on gilt, the others dim. Turning SELECT shows the panel's page name at the top in the middle for 1.5 s; while the panel is on another page than HOME's own, its short name (AMP ENV, FILTER ENV, CHARACTER, OSC, ECHO, HALL) stays over the moons in gilt, so the knobs' page is always said. HOME has no standing title.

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
| AMP ENVELOPE | The envelope from silence up to full: each stage as wide as its knob, the sustain a plateau, the voice's RC curves; a point rides it while it runs |
| FILTER ENVELOPE, FILTER MOD | A dashed shape shows the envelope. A gold curve shows its actual effect above or below the CUTOFF baseline, and a bead marks the live envelope position. At zero ENV AMT the applied curve lies on the baseline. FILTER MOD also shows KEY TRK as a miniature keyboard and rising cutoff line. On the SMK-37, two wedges show VEL CUT and VEL AMP. |
| CHARACTER | Above, the filter's response around CUTOFF, its 0 dB line low enough that the resonance's peak stays clear of the top line, the three types (the one in use gold, with the resonance's peak, the others hatched) and its name, 24 DB, 12 DB or HP (at the left for HP, whose slope rises there); below, OSC1 at its pulse width bent by OSC2 as X-MOD sets it, and behind it, dim, the same drifted as VINTAGE sets it; around it, dotted in sand, DETUNE: OSC2's beat against OSC1 as the sound's outline, even at 0, swelling and dipping up to four times across at ±63 |
| LFO | Two cycles of the wave (four for S+H and random), as tall as DEPTH, gold; a flat bronze line at depth 0 (it moves nothing); a point at the LFO's phase, running over every cycle drawn. Under it TARGET, moving as the LFO moves it, and its name: PITCH a small sun bobbing, CUT the moon's corona flaring, PWM a pulse's width swinging |
| CHORUS | Two paths from the dry origin show the left and right taps on a 0 to 16 ms scale. Their endpoints follow the current delay in opposite directions, and the bands behind them show each tap's sweep range. With all modes off, the guides remain quiet. |
| PHASER | Left (gold) and right (sand) frequency-response curves over a logarithmic 80 Hz to 10 kHz scale. The notches move with the sweep and show the effect of TYPE, SCRIPT and AMOUNT. With AMOUNT at zero, the response is flat. |
| TREMOLO | The level over two cycles as a sound's outline, mirrored about the middle of the stage (full height the full level, the middle silence), gold and hatched; with HARMONIC the highs in sand against the lows; where it is now a gilt thread running along the outline, bright at its head and fading behind, over both cycles |
| ROTARY | The cabinet seen from above, the front down: the horn's wall, round all but its mouth, which turns (at a quarter of its speed, so FAST still reads; it keeps its own angle, so it goes all the way round); sound out of the mouth, further with AMOUNT; the drum's two vanes in the middle turning slower; BALANCE dims the one turned down; the two mics either side (together on MONO), lit as the mouth faces them; the back wall; the horn's live speed at the lower left during a change and the REC action at the lower right; DRIVE makes the sound's arcs ragged, more so the higher |
| GLIDE NOISE | Above, GLIDE: a note's pitch on its way to the next (the line over it) over 5 ms–5 s on a log scale, ticks at 10 ms, 100 ms and 1 s, a gilt point where it lands; OFF a jump. Below, NOISE: the hiss, as tall and bright as its level in the voice, flat at 0 |
| OSCILLATORS | One lane per oscillator, with its assigned note, footage and live phase. Both waveforms use a shared time scale; OSC2 restarts on OSC1's cycle with SYNC. BLEND changes their brightness, and WIDTH changes the pulse's duty cycle. |
| HARMONICS | The drive stage's curve: across, ±1 at its input times the gain; up, ±2 out. DRIVE steepens it, BIAS tilts it; the straight line it would be without the curve, dim; a gilt point at the sound's peak now. Under its right half, PULL: OSC1 (gold) and OSC2 (sand) as two discs, drawn closer and joined by more and brighter field lines the higher it is (one to four arcs either side), apart across a dashed gap at 0 |
| ARPEGGIATOR | The arpeggio's next 16 steps as bars, higher for higher notes, as long as GATE; the step sounding now gilt with a point over it. The held notes make it (none held: C E G, dim, to show the pattern). The tempo and RATE on a line above. ARP off: the bars dim and "OFF: PRESS ARP" |
| SAVE AND NAME | The name, ten letters, the letter under edit underlined, and the preset it goes into |

The stage is 240 × 168. On every page but HOME its top 20 px are the top line: the page name in gold followed by a dot for each of its mode's pages, this one gilt (where the mode's button goes next; a message such as SAVED in gilt in their place for 1.5 s), the MIDI source (USB or TRS) at its left and SYNC at its right with an external clock. While SEL is held the stage lists seven presets and the strip shows how to load, save or cancel ([Presets](presets.md)).

## Strip and settings

The strip below the stage, 72 px on every page: K1–K4 in columns 60 px apart, each its name in sand above (seven letters at most, six beside another long one: ATK, DEC, SUS, REL; HARMONIC, eight, between two short ones), its value in gilt below (in units where they mean something: CUTOFF in Hz, RESO in %, times, rates), and between them a knob: a 270° track from 7:30 to 4:30, bronze, filled gold up to the value (DETUNE, ENV AMT and PITCH from 12 o'clock, a value either side of the middle), a shaded disc with a gilt pointer. A choice of at most twelve (the waves, the LFO's shape and target, the filter's type, the tremolo's shape, a switch (the chorus's MODE 1–4, HARMONIC, SCRIPT), the arpeggiator's mode, rate and octaves, the name's place) is a row of cells instead, the chosen one gilt. A knob that does nothing now is drawn dim, all bronze: WIDTH while neither wave has a pulse (it still turns, for when one does). The strip is drawn only when something on it changes.

The settings take the whole screen: GLOBAL | BACKLIGHT | OUTPUT as tabs (the open one gold; the SMK-37 has no BACKLIGHT), SCALE GUIDE as one; a 36 px row per knob: K n in bronze and the name in sand at the left, then a small knob and the value, two word buttons for a choice of two (the chosen one gold), or cells under the name with the chosen one's name at the right. GLOBAL's version, audio time and the second core's are under its rows. Settings show action confirmations at the bottom, below the tabs. The guide's octave of keys under its rows.

## Validation

- Host PNG renders (`python3 tests/stage_check.py` → `build/host/stage-sheet.png`, from `tests/scripts/stage.txt`): idle, one note, a two-note glide, HOLD, SYNC, a DELAY THROW burst, HOLD off, footages, GLOBAL, two saws with long rays, the effects' stars, a closed filter (eclipse), a high resonance (corona), each page's graph, SAVE's name page.
- Check gold, sand and bronze on the physical panel: the newer FM-1 panels shift colour (see [newer FM-1 screen](../docs/NEWER-FM1-SCREEN.md)); gold must not turn green or brown.
- On hardware: the frame time with `fm1_ticks()` (the stage sends about 54 ms of pixels at the panel's 12 MHz, so nearer 15 frames a second than 20; not measured), and that a chord or a fast CC stream is not delayed by drawing (Dinghy's `LCD_IDLE`).
