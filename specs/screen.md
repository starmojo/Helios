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

Everything is lines, rectangles, filled discs and points in fixed point; no bitmaps. Drawn in the main loop only, about 20 frames a second; the audio interrupt only writes the `cv_ui_*` values the screen reads.

## The sun (HOME)

| Element | Driven by |
| --- | --- |
| Sun disc | Breathes with the amp level (radius 22 to 25 px) |
| Moon | The filter: a dark disc over the sun at CUTOFF 0 (a full eclipse); as the filter opens it swings off counter-clockwise on an arc (down, then out to the right; the author), clear of the sun from about CUTOFF 62, and gone a little after |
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
| Modulation | The LFO moves what it modulates, each by its depth: PITCH bobs the sun up and down (±5 px), CUT swings the moon along its arc (up to half of it, on top of CUTOFF's place), PWM swings the pulse planets' lit part, AMP breathes the disc (±3 px). CHORUS sways the fine rays (±2°, a wave round the corona at its rate); PHASER sweeps two dark, short notches opposite each other round the corona with its sweep, wider with its amount; TREMOLO dims the disc towards bronze as it dips the level, and with SPREAD leans the sun up to 6 px to the louder side |

## Other pages

The stage shows a graph on black, x 14 to 226: gold curves, a bronze axis, and a gilt point for what runs now.

| Page | Graph |
| --- | --- |
| SPACE (echo and hall) | Ripples, live (the author chose them over a scrolling tape and a room seen from above, 2026-12-09: the old graphs played once per note and stood still while the synth sounded). Each note struck sends a gilt ring out from the middle; the echo's repeats are gold rings from the middle too (the echo is mono), one every TIME, each as bright as the echo sounds then, so a held note, a long FEEDBACK or a throw keep them coming and they fade as the echo does. The hall is dust in a dashed halo as wide as SIZE, as dense as the hall sounds now, drifting faster with MOD, sand with TONE up, bronze down. The middle disc glows with the voice. ECHO's page shows the rings bright and the dust dim, HALL's the other way round |
| ENV | The envelope (AMP: the amp's; FILTER and DEPTH: the filter's): each stage as wide as its knob, the sustain a plateau, the voice's RC curves; a point rides it while it runs |
| MOD chorus | Its two taps over two of its cycles, the left gold, the right sand, as deep as DEPTH, brighter with MIX; a point at each |
| MOD phaser | The notches on a 50 Hz–12.8 kHz axis where the sweep has them now (left gold, right sand), deeper with MIX and FDBK; a bar under them for the sweep's range |
| MOD tremolo | The level over two cycles, the left gold, the right sand (SPREAD moves it against the left), from full (the faint line above) to silence (the axis); points where it is |
| LFO | Two cycles of the wave (four for S+H and random), as tall as the depth K4 picks; a point at the LFO's phase |
| EDIT (both pages) | OSC1 above, OSC2 below, over two of OSC1's cycles; OSC2 at its footage against OSC1's and restarted by OSC1 when SYNC is on; each brighter the louder MIX makes it |
| GLOBAL | The name, the version, the audio block's time, VIBE LINK |

## Overlay

On HOME: the sound's name at the upper left, the footages `8′ 16′` at the upper right (gilt for 1.2 s after a change), and HOLD, SYNC and THROW marks at the lower left. The strip below the stage on every page: the page name in gold, K1–K4 labels in sand, values in gilt, a bar on a bronze line, then the octave, transpose and MIDI source ([stage UI](stage-ui.md#screen-layout)).

## Validation

- Host PNG renders (`tests/scripts/stage.txt`): idle, one note, a two-note glide, HOLD, SYNC, a DELAY THROW burst, KILL, footages, octave and transpose, GLOBAL, two saws with long rays, the effects' four stars, a closed filter (eclipse), a high resonance (corona), each page's graph, SAVE's name page.
- Check gold, sand and bronze on the physical panel: the newer FM-1 panels shift colour (see [newer FM-1 screen](../docs/NEWER-FM1-SCREEN.md)); gold must not turn green or brown.
- Browser emulator: the corona turns with the pitch and glide, flares follow the attacks, dust follows the echo.
- On hardware: frame time with `fm1_ticks()`, and that a chord or a fast CC stream is not delayed by drawing (Dinghy's `LCD_IDLE`).
