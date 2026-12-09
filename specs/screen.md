# Screen: the sun

**Status** · 2026-12-09: the sun on HOME replaced the Art Deco tunnel (chosen over three other looks: an eclipse print, the moon's phases, an orrery), and the stage frame and ornaments are gone (the author: no extra ornament; a sun, gold and black). Built in `firmware/src/helios_sun.h` and `helios.c`; the graphs of SPACE (echo, hall), ENV, LFO and EDIT are built. `tests/stage_check.py` renders the states to `build/host/stage-sheet.png`. Colours not checked on a panel.

Helios's look is **an engraving in gold on black**: a sun with a corona of fine rays, an eclipsing moon, orbits with planets, as on celestial charts and eclipse prints. No frames, rules, chevrons or beads: the drawing is the sun and the graphs, and the text.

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
| Fine rays (120) | Length from the amp level; colour from cutoff (bronze closed, gold open); OSC2's detune makes them shimmer at a beat |
| Long rays (24) | Length from resonance and the amp. Straight for a pulse wave, swaying flames for a saw, alternating for saw + pulse (OSC1's wave, OSC2's when OSC1 is off) |
| Turn | The corona turns with the mean pitch: one turn in ~22 s at C4, twice as fast an octave up, C6 at most; nearly still in silence |
| Moon | A dark disc over the sun; MIX slides it from beside the sun (OSC1 alone) to a full eclipse (OSC2 alone) |
| Orbits | One per footage, 4′ innermost, 32′ outermost; dashed, the far half behind the sun |
| Planets | OSC1 and OSC2 on their footages' orbits, circling faster the higher they play (a turn in ~6 s at C4); gilt while sounding; hidden when the oscillator is off |
| Flare | Each note struck sends a gilt ring out from the sun over 650 ms; notes struck together share one |
| Dust | The echo's repeats throw gold dust, fewer as it decays; DELAY THROW throws a burst |
| HOLD | The sun's rim and the long rays turn gilt |
| SYNC | The long rays flicker |
| KILL | Flares and dust cut at once |
| Stars | 28 still points in sand, dim |

## Other pages

The stage shows a graph on black, x 14 to 226: gold curves, a bronze axis, and a gilt point for what runs now.

| Page | Graph |
| --- | --- |
| SPACE echo | The dry hit, then the repeats left (up) and right (down) over 2 s, each the feedback's fraction of the one before; coloured by TONE, filling in as a struck note is heard |
| SPACE hall | The reflections dying away over 0.7 RT60 on a 7 s axis |
| ENV (both pages) | The envelope (filter, then amp): each stage as wide as its knob, the sustain a plateau, the voice's RC curves; a point rides it while it runs |
| LFO | Two cycles of the wave (four for S+H and random), as tall as the depth K4 picks; a point at the LFO's phase |
| EDIT (both pages) | OSC1 above, OSC2 below, over two of OSC1's cycles; OSC2 at its footage against OSC1's and restarted by OSC1 when SYNC is on; each brighter the louder MIX makes it |
| GLOBAL | The name, the version, the audio block's time, VIBE LINK |

## Overlay

On HOME: the sound's name at the upper left, the footages `8′ 16′` at the upper right (gilt for 1.2 s after a change), and HOLD, SYNC and THROW marks at the lower left. The strip below the stage on every page: the page name in gold, K1–K4 labels in sand, values in gilt, a bar on a bronze line, then the octave, transpose and MIDI source ([stage UI](stage-ui.md#screen-layout)).

## Validation

- Host PNG renders (`tests/scripts/stage.txt`): idle, one note, a two-note glide, HOLD, SYNC, a DELAY THROW burst, KILL, footages, octave and transpose, GLOBAL, a full eclipse with long rays, each page's graph.
- Check gold, sand and bronze on the physical panel: the newer FM-1 panels shift colour (see [newer FM-1 screen](../docs/NEWER-FM1-SCREEN.md)); gold must not turn green or brown.
- Browser emulator: the corona turns with the pitch and glide, flares follow the attacks, dust follows the echo.
- On hardware: frame time with `fm1_ticks()`, and that a chord or a fast CC stream is not delayed by drawing (Dinghy's `LCD_IDLE`).
