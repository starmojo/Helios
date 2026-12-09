# Screen: the sun

**Status** · 2026-12-09: the sun on HOME replaced the Art Deco tunnel (chosen over three other looks: an eclipse print, the moon's phases, an orrery), and the stage frame and ornaments are gone (the author: no extra ornament; a sun, gold and black). Built in `firmware/src/helios_sun.h` and `helios.c`; the graphs of SPACE (echo, hall), ENV, LFO and EDIT are built. `tests/stage_check.py` renders the states to `build/host/stage-sheet.png`. Later the same day (the author): the planets show the waves, the stars the effects, the moon's eclipse the filter (CUTOFF) and the corona the resonance; then the modulation moves the sun. Colours not checked on a panel.

Helios's look is **an engraving in gold on black**: a sun with a corona of fine rays, orbits with planets and a few stars, as on celestial charts. No frames, rules, chevrons or beads: the drawing is the sun and the graphs, and the text.

## Visual language

| Element | On the FM-1 |
| --- | --- |
| Ground | `C_GROUND` RGB 10, 9, 7, warm black, never pure black |
| Gold | `C_GOLD` RGB 212, 175, 55 for lines and the sun; `C_GILT` RGB 250, 222, 140 for highlights and what is live now |
| Sand, bronze | `C_SAND` RGB 214, 196, 150 for text; `C_BRONZE` RGB 92, 70, 32 for orbits, axes and what is dim |
| Lines | 1 px, like an engraving; a ray or a curve may get a dim line beside it, never a glow |

Everything is lines, rectangles, filled discs and points in fixed point; no bitmaps.

One style on every page (the author asked for a design review, 2026-12-09), the graphs drawn like HOME's engraving: an axis is a dim bronze rule with a tick every eighth of the width (on the phaser's, an octave a tick); a curve is a 2 px gold line, a second channel sand; hatching is dim bronze; what runs now is a gilt bead in a faint ring, as the sun's points are (no square markers). Text: titles gold, values and what is live gilt, labels sand, hints bronze. Drawn in the main loop only, about 20 frames a second; the audio interrupt only writes the `cv_ui_*` values the screen reads.

## The sun (HOME)

| Element | Driven by |
| --- | --- |
| Sun disc | Breathes with the amp level (radius 22 to 25 px) |
| Moon | The filter. CUTOFF places it: a dark disc over the sun when closed (a full eclipse), sliding off to the left on the sun's level as it opens (the author kept the level after trying an arc), clear and gone near the top. It does not travel with the filter envelope or the LFO (following them made it jump at the sun, the author found it dizzying); they light a glow round it instead: three thin gilt rings, faint at rest, full when they move the cutoff 40 steps or more, up fast and down slower, drawn under the sun's disc so they show only round the rims |
| Corona: fine rays (120) | The resonance: short and dim at 0, long and bright as RESO rises; a little longer with the amp level; colour from cutoff (bronze closed, gold open); OSC2's detune makes them shimmer at a beat |
| Long rays (24) | Length from the amp level. Straight for a pulse wave, swaying flames for a saw, alternating for saw + pulse (OSC1's wave, OSC2's when OSC1 is off) |
| Turn | The corona turns with the mean pitch: one turn in ~22 s at C4, twice as fast an octave up, C6 at most; nearly still in silence |
| Orbits | One per footage, 4′ innermost, 32′ outermost; dashed, the far half behind the sun |
| Planets | OSC1 and OSC2 on their footages' orbits, so the orbit is the octave; circling faster the higher they play (a turn in ~6 s at C4). The planet is the wave: a saw is a full disc with a ring around it, a pulse a disc lit from the left as far as its pulse width (a square: half), saw + pulse the lit part and the ring. Brighter the more of it MIX lets through, and while sounding; hidden when the oscillator is off |
| Flare | Each note struck sends a gilt ring out from the sun over 650 ms; notes struck together share one |
| Dust | The echo's repeats throw gold dust, fewer as it decays; DELAY THROW throws a burst |
| HOLD | The sun's rim and the long rays turn gilt |
| SYNC | The long rays flicker |
| KILL | Flares and dust cut at once |
| Stars | One per effect, shown while its mix is above 0, longer and brighter the higher: ECHO top left, with a trail of one to five dashes for FEEDBACK, swelling with the echo's level (DELAY THROW: full); HALL top right, in a dotted halo as wide as SIZE; CHORUS bottom left, two stars swaying apart at its rate; PHASER bottom right, turning with its sweep; TREMOLO top middle, shorter and darker as it dips the level (shown while DEPTH is above 0 or REC throws it). With every mix at 0 the sky is empty |
| Modulation | The LFO moves what it modulates, each by its depth: PITCH bobs the sun up and down (±5 px), CUT brightens the moon's glow (with the filter envelope, see Moon), PWM swings the pulse planets' lit part, AMP breathes the disc (±3 px). CHORUS sways the fine rays (±2°, a wave round the corona at its rate); PHASER sweeps two dark, short notches opposite each other round the corona with its sweep, wider with its amount; TREMOLO dims the disc towards bronze as it dips the level, and with SPREAD leans the sun up to 6 px to the louder side |

## Other pages

The stage shows a graph on black, x 14 to 226: gold curves, a bronze axis, and a gilt point for what runs now.

| Page | Graph |
| --- | --- |
| SPACE echo | A spiral galaxy, live (the author's idea, 2026-12-09; before it an orbit of beads that played once a note and went dark while the delay still sounded, a meteor shower that read badly, ripples, and a graph that played once a note). Research: delay displays (FabFilter Timeless, Logic's Delay Designer, Replika) put the repeats on a time axis, fading by the feedback, lit as they sound; here each arm is such an axis. Ten arms, drawn always as dim threads, curl out of one centre, the voice (0.6 turn each). Each note struck takes an arm: its own again if it is still lit there, else a free one, else the one whose note sounded longest ago (a retrigger; an arm stays taken while its note sounds and for the echo's life after, so a drone held for minutes keeps its arm and a key on top of it gets another; at most ten tails at once, so the drawing's cost is bounded). Pulses of light run out along the thread (the author: glowing threads, a pulse passing along): one at the strike and another every TIME while the note is held, as the line keeps taking it in (a 12.8 s past of each arm's note, every 50 ms, kept on both SPACE pages). A pulse reaches the k-th repeat's place as the k-th repeat sounds; it is a glowing stretch two px wide whose length follows TIME (6 to 30 px), gilt at the head and fading behind, the head as bright as FEEDBACK leaves that repeat, so the pulses die away on the way out (a throw's feedback while thrown: they carry on). Places along the arm: as many repeats as stay above -26 dB (3 to 12). A thread carrying a note is a little brighter, in TONE's colour; with MIX at 0 and no throw nothing goes in. (Beads with flash rings, tried first, turned to mush under a throw.) |
| SPACE hall | A sun's magnetic field (the author's idea, 2026-12-09; before it a ringed planet, chosen over Saturn's lit band and a dust ring): field lines loop from pole to pole on both sides of the sun (a dipole, r = L sin² θ, drawn half as tall again to fill the stage), the inner ones the early reflections, the outer ones the late, spread over 0.6 RT60, each lit by how loud the hall was that long ago, so after a note a bright band runs outward and the lines stay lit as long as the tail lasts. It lives while it sounds (the author: under a held note the lit rings just stood there): two crests roll outward through the lit lines, a round every 0.7 to 2.2 s by SIZE, a lit line dimming to a third between them; gilt grains flow along each lit line from the north pole to the south, the inner ones faster. Each knob shows as what it does to the sound (the author could not tell what TONE, MIX and MOD did): SIZE how many lines (5–17) and the crests' pace; TONE the late lines' colour and life, dark bronze dying sooner (up to half as bright at the outermost) as the highs die in a dark hall, pale sand and lasting when bright, the grains brighter; MIX how bright the field is at rest (1 to 5 of 16) and, through the hall's level, when it sounds; MOD is the grains (the author: no modulation, no particles): none at 0, then one to four a side on each lit line, faster as it rises (a turn from pole to pole about 1.5 to 10 s at 64), as the tank's delays sway. In the middle a sun, as on HOME (the author: the planet should be a sun too; the aurorae over its poles read oddly and went; short fine rays among the field lines looked like hair on a bald head): it stands still, a gold disc glowing with the voice, in a clear ring of sky the field lines rise out of, filled by a halo of thin rings 3 px apart, fainter outward, one when the hall is quiet, three and brighter as it sounds |
| ENV | The envelope: each stage as wide as its knob, the sustain a plateau, the voice's RC curves; a point rides it while it runs. AMP: from silence up to full. FILTER and DEPTH show what the envelope does to the filter (the author could not tell them from AMP, 2026-12-09): a dashed line across the middle is CUT, wherever CUT stands (the author: drawn at CUT's height the curve floated), and the curve rises from it by DEPTH as the voice adds it, in CUTOFF's steps (up: brighter; down at a negative DEPTH: darker; DEPTH's full reach, ±63 or 96 steps, is half the stage), so it grows as DEPTH is turned and lies flat on the line at 0. A bar at the left runs from DARK (bottom) to BRIGHT (top). (Tried and dropped the same day: a full-height shape with a gauge beside it, turned over at a negative DEPTH: it did not show DEPTH growing.) Key tracking and velocity are not drawn |
| MOD chorus | Its two taps over two of its cycles, the left gold, the right sand, as deep as DEPTH, brighter with MIX; a point at each |
| MOD phaser | The notches on a 50 Hz–12.8 kHz axis where the sweep has them now (left gold, right sand), deeper with MIX and FDBK; a bar under them for the sweep's range |
| MOD tremolo | The level over two cycles, the left gold, the right sand (SPREAD moves it against the left), from full (the faint line above) to silence (the axis); points where it is |
| LFO | Two cycles of the wave (four for S+H and random), as tall as the depth K4 picks; a point at the LFO's phase |
| EDIT (both pages) | OSC1 above, OSC2 below, over two of OSC1's cycles; OSC2 at its footage against OSC1's and restarted by OSC1 when SYNC is on; each brighter the louder MIX makes it |
| GLOBAL | The name, the version, the audio block's time, VIBE LINK |

## Overlay

On HOME: the sound's name at the upper left, the footages `8′ 16′` at the upper right (gilt for 1.2 s after a change), and HOLD, SYNC and THROW marks at the stage's bottom left (below the orbits), the MIDI source (USB or TRS) and CLOCK (an external MIDI clock) at its bottom right. On HOME the strip's title is at the left ("HOME", or the quick panel's page, "ECHO", in gilt) and SELECT's place at the right as the moon's phases (the author: moons rather than a ruler): one small moon a quick panel, HOME's own the full moon, then waning to new and waxing back, the one SELECT is on gilt, the others dim. The stage is 240 × 168; the strip below it, 72 px on every page: the page name in gold (a message such as SAVED in gilt in its place for 1.5 s) with the MIDI source (USB or TRS) at its left and SYNC at its right with an external clock, then K1–K4 labels in sand, values in gilt, a bar on a bronze line; no octave or transpose (the author). The strip was 116 px with a line of its own for the MIDI source; the author asked for the room for the drawings, so every page's drawing grew to the taller stage. The cost: the stage sends 40 % more pixels at the panel's 12 MHz (about 54 ms a frame against 40), so on the device it runs nearer 15 frames a second than 20 (not measured yet) ([stage UI](stage-ui.md#screen-layout)).

## Validation

- Host PNG renders (`tests/scripts/stage.txt`): idle, one note, a two-note glide, HOLD, SYNC, a DELAY THROW burst, KILL, footages, octave, GLOBAL, two saws with long rays, the effects' four stars, a closed filter (eclipse), a high resonance (corona), each page's graph, SAVE's name page.
- Check gold, sand and bronze on the physical panel: the newer FM-1 panels shift colour (see [newer FM-1 screen](../docs/NEWER-FM1-SCREEN.md)); gold must not turn green or brown.
- Browser emulator: the corona turns with the pitch and glide, flares follow the attacks, dust follows the echo.
- On hardware: frame time with `fm1_ticks()`, and that a chord or a fast CC stream is not delayed by drawing (Dinghy's `LCD_IDLE`).
