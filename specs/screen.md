# Screen: the Art Deco tunnel

**Status** · Phase 2 (2026-12-08): the tunnel on HOME, its overlay, the K1–K4 strip and GLOBAL's frame are built (`firmware/src/chronos_tunnel.h`, `chronos.c`) and rendered on the host (`tests/stage_check.py` → `build/host/tunnel-sheet.png`). Phase 3 so far: SPACE's two graphs in the frame (the echo's repeats left up, right down, each the feedback's fraction of the one before, over 2 s; the hall's reflections dying away over 0.7 RT60, on a 7 s axis), coloured by TONE and filling in as a struck note is heard. Not yet: the sync flicker, the ENV, LFO and EDIT graphs, the corner fans. Colours not checked on a panel.

Chronos's look is **Art Deco in gold and sand on black**: time as a machine-age ornament, the gilded sunburst and stepped frames of 1920s clocks, cinema facades and book covers. HOME is a tunnel the player travels through while playing; its portals are Deco frames and its centre is a sunburst dial. The other pages sit inside a stepped gold frame.

The tunnel's mechanics come from Meldream ([starmojo/meldream](https://github.com/starmojo/meldream), `firmware/src/mel_tunnel.h`), the author's own Dinghy app, where they already run on the same platform and graphics. Meldream's neon blue-violet look is replaced by the Deco palette below. Terracotta's red-figure style is dropped.

## Visual language

The references are an Art Deco poster frame (a tall panel with stepped double rules, chevrons pointing in from top and bottom, corner fans, and dotted beads along the sides) and an Art Deco sunburst (concentric gold rings, a ring of fine rays, a diamond of chevrons around it, and gold sparks on black).

| Element | Deco source | On the FM-1 |
| --- | --- | --- |
| Ground | Black lacquer, warm | `C_GROUND` RGB 10, 9, 7; never pure black, so the gold reads as metal |
| Lines | Gold leaf | `C_GOLD` RGB 212, 175, 55 for rules and portals; `C_GILT` RGB 250, 222, 140 for the brightest highlights |
| Fills and dim lines | Sand, bronze | `C_SAND` RGB 214, 196, 150 for text and quiet labels; `C_BRONZE` RGB 92, 70, 32 for far portals and inactive marks |
| Rules | Parallel thin lines | Always in pairs or triples, 1 px, 2 px apart; never a single heavy line |
| Chevrons | Stepped Vs | Nested V shapes, three or four deep, pointing at the centre |
| Sunburst | Rays from a disc | 48–72 rays of 1 px between two radii, alternating long and short |
| Fans | Corner quarter-circles of rays | Small fans in the frame's corners |
| Beads | Dotted vertical lines | Columns of 1×2 dots beside the side rules |
| Sparks | Gold dust | A few 1–2 px points of `C_GILT` that drift and fade |

Everything is drawn with lines, rectangles and points in fixed point; no bitmaps. Glow is not neon bloom: gold is drawn as a bright 1 px core with a dim bronze line on each side (two passes, 3 px and 1 px), which reads as polished metal rather than light. Text is the sand colour; values that change are gilt.

## The tunnel (HOME)

Mechanics from Meldream:

- **Geometry.** Twelve portals of 36 points each. Each portal is 1.5 times the size of the one before; all rotate by a *twist* that grows with depth and sway by a slow *tilt*. Perspective without 3D, in fixed point (`cs`/`sn` tables, Q10 contours).
- **Travel.** Speed follows the sounding pitch: C4 passes two portals per second, each octave doubles it, capped at C6. Glide moves the speed with the pitch. Silence slows to a drift.
- **Wave.** A note attack sends a wave from the centre outward over 650 ms. Notes that start together share one wave (four waves at most).
- **Cost.** Drawn in the main loop only, about 20 fps; never in the audio interrupt. Frame time on hardware has not been measured.

Deco styling:

- **Portals** are Deco frames, not plain rings: a stepped octagon, a circle with a chevron above and below, or a rectangle with clipped corners, chosen by the waveforms (see the mapping). Near portals are gold, far portals fade to bronze.
- **Centre** is the sunburst dial: two concentric gold rings and a ring of rays. The rays turn slowly with the travel, like a clock's seconds; at rest they stop.
- **Chevron diamond.** Four stepped chevrons point at the centre from left, right, top and bottom, fixed to the screen. They frame the tunnel as in the sunburst reference and do not move with it.
- **Attack wave** is a gilt band running out through the portals, with a few sparks thrown off at its front.

## Mapping to the Chronos voice

| Tunnel | Driven by |
| --- | --- |
| Travel speed | Mean pitch of the two oscillators, glide included, weighted by level |
| Portal shape | Morph between the OSC1 and OSC2 waveform shapes, weighted by the mixer blend (as Meldream's layer MIX). Saw: an octagon with one stepped edge; pulse: a rectangle with clipped corners; saw + pulse (the voice has no triangle): a circle with chevrons. Final shapes are a design task. |
| Twist | OSC2 detune: unison is straight, detune twists the tunnel |
| Portal spacing | Footage difference between the oscillators |
| Depth of gold | Filter cutoff: a closed filter fades more portals to bronze |
| Sunburst rays | Resonance: more resonance, longer rays |
| Attack wave | Note attack. Paraphonic second notes send their own wave. |
| HOLD | The waves stop fading; the sunburst rings turn gilt |
| Flicker | Hard sync on: the near portals jitter at a rate tied to OSC2's pitch (after phase 3) |
| Sparks | Echo: each repeat throws fewer, dimmer sparks; DELAY THROW throws a burst |
| KILL | All waves and sparks cut at once; travel drops to the drift |

## Other pages

The page graphs (envelope, LFO, echo repeats, waveforms) sit inside the frame from the poster reference, scaled to the 240×124 stage: a double gold rule around the stage, a nested chevron pointing in from the top centre, small corner fans, and bead columns on the left and right edges. Curves are gold, 2 px; grid and axes are bronze.

## Overlay

On the tunnel: the preset name at the upper left in sand on a black plate with a gold rule under it, the footages `16′ · 8′` at the upper right, small HOLD and SYNC marks when on, and a DELAY THROW mark while REC is held. The lower strip shows K1–K4 as on every page ([stage UI](stage-ui.md#screen-layout)): sand labels, gilt values, gold value bars between double rules.

## Porting

- Copy `mel_tunnel.h` as `chronos_tunnel.h`, with Meldream's helpers it uses: `mix565`, `rrect`, `tx`/`tw`, the 20 px font, `disc`, and `CV_MAX (240u * 124u)`. Replace `voice[]`, `PV(P_*)`, `MEL_POW2`, the instrument tables and the colours with the Chronos voice state and the Deco palette.
- New drawing: `deco_frame`, `deco_chevrons`, `deco_sunburst`, `deco_fan`, `deco_beads`, and the sparks (a small particle list updated in the main loop).
- The audio interrupt only writes the values the screen reads (pitch, level, attack time, echo repeats) into `volatile` variables, one writer each.
- Remove the Meldream effect icons column (x 210–237).

## Validation

- Host PNG renders: idle, one held note, a two-note glide, HOLD on, sync on, a DELAY THROW burst, each waveform pair, and each page inside the frame.
- Check gold, sand and bronze on the physical panel: the newer FM-1 panels shift colour (see [newer FM-1 screen](../docs/NEWER-FM1-SCREEN.md)); gold must not turn green or brown.
- Browser emulator: the tunnel moves with glide, waves follow the attacks, sparks follow the echo.
- On hardware: frame time with `fm1_ticks()`, and that a chord or a fast CC stream is not delayed by drawing (Dinghy's `LCD_IDLE`).
