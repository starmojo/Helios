/* SPDX-License-Identifier: GPL-3.0-only */
/* Helios: HOME's stage, 240 x 168: a sun, gold on black, drawn like an engraving (specs/screen.md). Main loop only,
 * about 20 frames a second; the audio ISR only writes the cv_ui_* values it reads. Fixed point; lines, rectangles and
 * points only.
 *
 *   sun        a gold disc that breathes with the amp
 *   corona     fine rays all round, short and dim with no resonance, long and bright as it rises (bronze with the
 *              filter closed, gold open), shimmering at a beat with OSC2's detune; 24 long rays, longer with the amp:
 *              straight for a pulse, flames for a saw, both alternating. They turn with the pitch, nearly still in
 *              silence; SYNC makes the long rays flicker
 *   moon       the filter where it really is (CUTOFF, the filter envelope, the LFO's CUT): a dark disc over the sun
 *              when closed (a full eclipse), sliding off to the left on the sun's level as it opens; each note's
 *              envelope swings it off and lets it back as it decays
 *   orbits     one per footage (4' innermost, 32' outermost); OSC1 and OSC2 are comets on their footages' orbits,
 *              circling faster the higher they play. Head and tail are the wave's (comet_head, comet_tail), the tail
 *              longer the louder; brighter the more of it MIX lets through. Off: no comet
 *   sky        the MASTER knob: more stars, and brighter, the higher; none with it down (sky_stars)
 *   stars      one per effect, there while its mix is up, brighter the more: ECHO (top left) with a trail of its
 *              repeats (FEEDBACK), HALL (top right) in a halo (SIZE), CHORUS (bottom left) twins swaying apart at its
 *              rate, PHASER (bottom right) turning with its sweep, TREMOLO (top middle) a pulsar, its two beams
 *              flashing with the left and the right level (the author: the whole sun dipping and leaning at a fast
 *              rate made one seasick)
 *   modulation the LFO moves what its destinations are: PITCH bobs the sun up and down, CUT moves the moon, PWM
 *              swings the pulse comets' lit part and blocks.
 *              CHORUS sways the fine rays, PHASER sweeps two
 *              dark notches round the corona, ROTARY turns a beacon: the long rays lit and longer on the drum's open
 *              side, turning with it (an eighth of its speed: calm even FAST); each by its depth
 *   REC        each gesture its own look (the author: one look for all did not tell them apart). DELAY THROW: the
 *              sun is angry: the disc glows ember red, shaking, its rays, corona and flares red, longer and all of them
 *              flames, lashing faster and wider, the fine ones flickering (the author: red alone did not look angry);
 *              it cools back. TREMOLO: a gilt halo breathes round the sun and rings ripple out, smoothly, at the
 *              tremolo's rate up to 2 Hz, calmly at 2 Hz past it (the author: the whole sun dimming at 1.5 Hz flickered
 *              more than the screen could follow). FREEZE: the sun whitens to ice and stars come out one by one, twinkling
 *   flares     each note struck sends a gilt ring out from the sun (650 ms; notes struck together, one)
 *   dust       the echo's repeats throw gold dust, fewer as it decays; DELAY THROW a burst
 *   HOLD       the sun's rim and the long rays gilt; KILL cuts the flares and the dust at once */
#pragma once

#define STAGE_H 168                              /* the stage above the strip (240 - 72) */
#define C_GROUND RGB(10, 9, 7)
#define C_GOLD RGB(212, 175, 55)
#define C_GILT RGB(250, 222, 140)
#define C_SAND RGB(214, 196, 150)
#define C_BRONZE RGB(92, 70, 32)
#define C_MOON RGB(20, 18, 15)
#define C_EMBER RGB(226, 82, 40)                /* the sun while REC throws */
#define C_THROW RGB(255, 0, 0)
#define C_FURY RGB(255, 56, 24)                 /* its rays then: hotter than the disc */
#define C_FROST RGB(236, 244, 255)              /* the sun while REC freezes the hall */
#define C_ICE RGB(170, 205, 255)                /* the stars then */

static uint16_t mix565(uint32_t a, uint32_t b, uint32_t t)   /* a .. b, t 0..16 */
{
    uint32_t r = ((a >> 11) * (16u - t) + (b >> 11) * t) >> 4;
    uint32_t g = (((a >> 5) & 63u) * (16u - t) + ((b >> 5) & 63u) * t) >> 4;
    uint32_t bl = ((a & 31u) * (16u - t) + (b & 31u) * t) >> 4;
    return (uint16_t)(r << 11 | g << 5 | bl);
}
static int32_t sn(uint32_t ph, int32_t amp) { return (sine(ph) * amp) >> 15; }
static int32_t cs(uint32_t ph, int32_t amp) { return (sine(ph + 0x40000000u) * amp) >> 15; }
static uint32_t hash32(uint32_t x)
{
    x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16;
    return x;
}

/* a filled disc, shaded from top to bottom */
static void disc(int32_t cx, int32_t cy, int32_t r, uint16_t top, uint16_t bot)
{
    int32_t dy, w = r;
    for (dy = 0; dy <= r; dy++) {
        while (w > 0 && w * w > r * r - dy * dy) w--;
        cv_rect(cx - w, cy - dy, 2 * w + 1, 1, mix565(top, bot, (uint32_t)((r - dy) * 16 / (2 * r + 1))));
        if (dy) cv_rect(cx - w, cy + dy, 2 * w + 1, 1, mix565(top, bot, (uint32_t)((r + dy) * 16 / (2 * r + 1))));
    }
}

/* an ellipse of 48 segments: half 0 all of it, 1 the far (upper) half, 2 the near (lower) half; dash: every other;
 * no segment ends within ell_hole px of the sun's centre (the orbits' near halves pass in front of it, not over it) */
static int32_t ell_hole;
static void ellipse(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint16_t c, uint32_t half, uint32_t dash)
{
    uint32_t a;
    int32_t px = cx + rx, py = cy;
    for (a = 1; a <= 48u; a++) {
        uint32_t ph = a * 89478485u;            /* 2^32 / 48 */
        int32_t x = cx + cs(ph, rx), y = cy + sn(ph, ry), mid = sn(ph - 44739242u, 1024);
        int32_t dx = x - 120, dy = y - 84;      /* (SUN_X, SUN_Y) */
        if ((!dash || (a & 1u)) && (!half || (half == 1u) == (mid < 0)) && dx * dx + dy * dy >= ell_hole * ell_hole)
            cv_line(px, py, x, y, c);
        px = x; py = y;
    }
}

/* ---- dust: gold points (the echo, DELAY THROW) */
#define NSPARK 24u
static struct { int32_t x, y, vx, vy; uint32_t life; } spark[NSPARK];   /* Q8 position, Q8 px a frame */
static uint32_t spark_rnd = 0x2545F491u;
static void spark_add(int32_t x, int32_t y, uint32_t life)
{
    uint32_t i, best = 0, low = 0xFFFFFFFFu;
    for (i = 0; i < NSPARK; i++) if (spark[i].life < low) { low = spark[i].life; best = i; }
    spark_rnd ^= spark_rnd << 13; spark_rnd ^= spark_rnd >> 17; spark_rnd ^= spark_rnd << 5;
    spark[best].x = x << 8; spark[best].y = y << 8;
    spark[best].vx = cs(spark_rnd, 300); spark[best].vy = sn(spark_rnd, 240);
    spark[best].life = life;
}

/* the sun's state between frames */
#define NFLARE 4u
#define SUN_X 120
#define SUN_Y 84
#define ORB_RY(rx) ((rx) * 7 / 16)            /* an orbit's vertical radius (seen from above, tilted)*/
static const int16_t ORBIT_RX[4] = {112, 92, 72, 54};   /* by footage: 32' 16' 8' 4' (the vertical radius 7/16) */
static struct {
    uint32_t started, last_frame, turn, shimmer, attacks_seen, kills_seen, orbit[2];
    int32_t speed, glow, moon, halo, halo_n;      /* (halo: the moon's corona's brightness, 0..16 << 8; halo_n
                                                 * its rings, 1..6) */
    int32_t m_dy, m_moon, m_pw, m_tl, m_tr;   /* the modulation this frame: px, CUTOFF steps, PW steps, the
                                                 * tremolo's left and right level (0..32767, 32767 full) */
    int32_t red;                                /* the ember while REC throws, 0..16 << 8 */
    int32_t pulse, frost;                       /* REC's tremolo, REC's freeze: 0..16 << 8 */
    uint32_t breath;                            /* the tremolo look's phase: the tremolo's up to 2 Hz, its own past it */
    uint32_t flare[NFLARE];                     /* when each flare started (fm1_ms | 1), 0 free */
} sun;

static void planet_pos(uint32_t o, int32_t *x, int32_t *y)
{
    int32_t rx = ORBIT_RX[cv_live.v[o ? CP_O2_FOOT : CP_O1_FOOT] & 3u];
    *x = SUN_X + cs(sun.orbit[o], rx);
    *y = SUN_Y + sn(sun.orbit[o], ORB_RY(rx));
}
/* the other HOME pictures' small planet: its wave (a saw: a full disc and a ring; a pulse: lit from the left as far as its
 * duty; both: the two), lit 0..16 */
static void planet(int32_t x, int32_t y, uint32_t w, uint32_t pw, uint32_t lit)
{
    const int32_t r = 5;
    uint16_t c = mix565(C_BRONZE, C_GILT, lit), body = mix565(C_GROUND, C_GOLD, lit / 2u + 2u);
    int32_t dy, hw = r;
    if (w == CW_SAW || w == CW_BOTH) ellipse(x, y, 10, 3, c, 1, 0);   /* (the ring's far half, behind) */
    for (dy = -r; dy <= r; dy++) {              /* the body, row by row */
        int32_t d = dy < 0 ? -dy : dy, lw;
        hw = r;
        while (hw > 0 && hw * hw > r * r - d * d) hw--;
        cv_rect(x - hw, y + dy, 2 * hw + 1, 1, C_GROUND);
        lw = w == CW_TRI ? 2 * (r - d) + 1 : w == CW_SAW || w == CW_SINE ? 2 * hw + 1 : (2 * hw + 1) * (int32_t)(2u * pw + 1u) / 256;   /* (the duty: PW_DUTY) */
        if (lw > 0) cv_rect(x - (w == CW_TRI ? lw / 2 : hw), y + dy, lw, 1, body);
    }
    ellipse(x, y, r, r, c, 0, 0);
    if (w == CW_SAW || w == CW_BOTH) ellipse(x, y, 10, 3, c, 2, 0);   /* (the near half, in front) */
}
static int32_t root(int32_t v)                  /* the square root, up to 511 */
{
    int32_t d = 0, b;
    for (b = 256; b; b >>= 1) if ((d + b) * (d + b) <= v) d += b;
    return d;
}
/* a comet's cut head, r px, lit 0..16, dithered between ground, gold and gilt: a crystal of four facets, its edge turning
 * (cut 1), or a cratered moon lit from the left as far as the duty */
static void comet_rock(int32_t x, int32_t y, int32_t r, uint32_t cut, uint32_t pw, uint32_t lit)
{
    static const uint8_t BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    static const int8_t CRATER[5][3] = {{-5, -4, 3}, {3, 3, 4}, {-3, 6, 2}, {6, -4, 2}, {-9, 2, 2}};   /* (of 12) */
    int32_t dx, dy, k, shift = sn(fm1_ms * 700000u, r * 2 / 3);
    uint16_t edge = mix565(C_BRONZE, C_GILT, lit);
    for (dy = -r - 1; dy <= r + 1; dy++)
        for (dx = -r - 1; dx <= r + 1; dx++) {
            int32_t v, tone;
            if (cut) {
                int32_t ay = dy < 0 ? -dy : dy, out = (dx < 0 ? -dx : dx) * 5 / 4 + ay, e = shift * (r + 1 - ay) / (r + 1);
                if (out > r + 2) continue;
                if (out > r) { cv_pset(x + dx, y + dy, out > r + 1 ? C_GROUND : edge); continue; }
                if (dx == e || dy == 0) { cv_pset(x + dx, y + dy, edge); continue; }
                v = dx < e ? (dy < 0 ? 210 : 130) : (dy < 0 ? 90 : 40);
                if (x < SUN_X) v = 250 - v;     /* (lit on the sun's side) */
            } else {
                int32_t d2 = dx * dx + dy * dy, hw;
                if (d2 > (r + 1) * (r + 1)) continue;
                if (d2 > r * r + r / 2) { cv_pset(x + dx, y + dy, C_GROUND); continue; }   /* (clear of what is behind) */
                hw = root(r * r + r / 2 - dy * dy);
                v = (dx + hw) * 256 <= (2 * hw + 1) * (int32_t)(2u * pw + 1u) ? 150 + root((r * r + r - d2) * 4) / 2 * 60 / r : 14;
                for (k = 0; k < 5; k++) {
                    int32_t ex = dx * 12 / r - CRATER[k][0], ey = dy * 12 / r - CRATER[k][1], q = CRATER[k][2], f = ex * ex + ey * ey;
                    if (f <= q * q) v = v * 3 / 8;
                    else if (f <= (q + 1) * (q + 1) && ex + ey > 0) v = v * 5 / 4;
                }
            }
            tone = (clampi(v, 0, 255) * (int32_t)(4u + lit) / 20 + BAYER[(dy & 3) * 4 + (dx & 3)] * 2 - 15) / 16;
            tone = clampi(tone, 1, 15);
            cv_pset(x + dx, y + dy, tone < 9 ? mix565(C_GROUND, C_GOLD, (uint32_t)tone * 16u / 9u) : mix565(C_GOLD, C_GILT, (uint32_t)(tone - 8) * 2u));
        }
    if (!cut) ellipse(x, y, r, r, mix565(C_GROUND, C_GOLD, 4u + lit / 2u), 0, 0);
}
/* ORIGINAL's oscillators are comets. The head: a saw a solid spark, a pulse (and both) the moon, a sine a soft core in its
 * coma, a triangle the crystal */
static void comet_head(int32_t x, int32_t y, uint32_t w, uint32_t pw, uint32_t lit)
{
    uint16_t c = mix565(C_BRONZE, C_GILT, lit);
    if (w == CW_TRI) { comet_rock(x, y, 7, 1, pw, lit); return; }
    disc(x, y, 6, C_GROUND, C_GROUND);
    if (w & CW_PLS) { comet_rock(x, y, 5, 0, pw, lit); return; }
    if (w == CW_SINE) { ellipse(x, y, 6, 6, mix565(C_GROUND, C_GOLD, lit / 2u + 1u), 0, 0); disc(x, y, 3, c, c); return; }
    disc(x, y, 4, c, mix565(C_GROUND, C_GOLD, lit));
}
/* the tail, back along the orbit and a little away from the sun, longer the louder (a fifth of a turn to 0.36), the far or
 * the near part of it, nothing over the sun's disc. A saw a fan of sharp streaks; a pulse blocks running out, as long as
 * the duty; both, the fan in blocks; a sine two strands winding round each other; a triangle a wedge down to a point */
static void comet_tail(uint32_t o, uint32_t near, int32_t level)
{
    const uint8_t *pv = cv_live.v;
    const int32_t n = 120;
    uint32_t w = pv[o ? CP_O2_WAVE : CP_O1_WAVE], t = fm1_ms * 2600000u;
    int32_t duty = 2 * clampi(pv[o ? CP_O2_PW : CP_O1_PW] + sun.m_pw, 0, 127) + 1, gain = o ? cv_lvl2(pv[CP_MIX]) : cv_lvl1(pv[CP_MIX]);
    int32_t rx = ORBIT_RX[pv[o ? CP_O2_FOOT : CP_O1_FOOT] & 3u], g = clampi(sun.glow / 64, 0, 256), i, s;
    int32_t ns = w == CW_SAW || w == CW_BOTH ? 5 : w == CW_PLS ? 5 : w == CW_SINE ? 2 : 9;
    uint32_t step = (uint32_t)(200 + g * 170 / 256) * 4194304u / (uint32_t)n;   /* (a fifth of a turn .. 0.36) */
    int32_t light = (level > 300 ? 22 : 12) * (gain + CV_LVL / 2) / (CV_LVL * 3 / 2);
    uint16_t hue = o ? C_SAND : C_GILT;
    if (!w) return;
    for (s = 0; s < ns; s++) {
        int32_t px = 0, py = 0, was = 0, side = 2 * s - (ns - 1), end = n;   /* side: -(ns-1) .. ns-1 */
        if (w == CW_SAW || w == CW_BOTH) end = n * (12 - (side < 0 ? -side : side)) / 12 - (int32_t)(hash32((uint32_t)s + 9u) % 14u);
        for (i = 0; i <= end; i++) {
            uint32_t a = sun.orbit[o] - (uint32_t)i * step;
            int32_t u = i * 256 / n, d, x, y, ex, ey, on, l = light * (end - i) / end;
            if (w == CW_SINE) d = sn((uint32_t)i * 130000000u - t + (s ? 0x80000000u : 0u), 512 + u * 7);
            else if (w == CW_TRI) d = side * (256 - u) * 7 / 8;
            else if (w == CW_PLS) d = side * (180 + u) / 2;
            else d = side * (50 + u * 5 / 2);
            d = (d + u * 5) / 256;              /* (the sun's wind: outward) */
            x = SUN_X + cs(a, rx + d); y = SUN_Y + sn(a, ORB_RY(rx) + d);
            ex = x - SUN_X; ey = y - SUN_Y;
            on = (sn(a, 1024) >= 0) == (near != 0u) && (!near || ex * ex + ey * ey > 33 * 33);
            if ((w == CW_PLS || w == CW_BOTH) && (int32_t)(((uint32_t)i * 268435456u - t) >> 24) > duty) on = 0;   /* (16 steps a block) */
            if ((w == CW_PLS || w == CW_TRI) && side) l = l * (ns + 2 - (side < 0 ? -side : side)) / (ns + 2);
            if (on && was) cv_line(px, py, x, y, mix565(C_GROUND, i < 14 ? C_GILT : hue, (uint32_t)clampi(l, 0, 16)));
            px = x; py = y; was = on;
        }
    }
}
static void comets(uint32_t near, int32_t level)   /* the oscillators on their orbits, the far or the near ones */
{
    const uint8_t *pv = cv_live.v;
    uint32_t o;
    for (o = 0; o < 2u; o++) {
        int32_t x, y, l = o ? cv_lvl2(pv[CP_MIX]) : cv_lvl1(pv[CP_MIX]);
        uint32_t w = pv[o ? CP_O2_WAVE : CP_O1_WAVE];
        if (!w) continue;                       /* (an oscillator switched off) */
        if ((sn(sun.orbit[o], 1024) >= 0) != (near != 0u)) continue;
        planet_pos(o, &x, &y);
        comet_head(x, y, w, (uint32_t)clampi((int32_t)pv[o ? CP_O2_PW : CP_O1_PW] + sun.m_pw, 0, 127),
                   (uint32_t)(l * (level > 300 ? 14 : 7) / CV_LVL) + 2u);
    }
}

/* ---- the effects' stars: eight rays (four long, four short), there while the effect's mix is up */
static void star(int32_t x, int32_t y, int32_t len, uint32_t rot, uint16_t c)
{
    uint32_t k;
    for (k = 0; k < 8u; k++) {
        uint32_t a = rot + k * 0x20000000u;
        int32_t l = k & 1u ? len / 2 : len;
        cv_line(x, y, x + cs(a, l), y + sn(a, l), c);
    }
    cv_pset(x, y, C_GILT);
}
static uint16_t star_c(uint32_t mix) { return mix565(C_BRONZE, C_GILT, 4u + mix * 12u / 127u); }
static int32_t star_len(uint32_t mix) { return 3 + (int32_t)mix * 5 / 127; }
static void fx_stars(void)
{
    const uint8_t *pv = cv_live.v;
    uint32_t m, k;
    if ((m = pv[CP_DLY_MIX]) != 0u || cv_fx_throw) {   /* ECHO: its repeats trail off to the right */
        int32_t e = cv_ui_echo >> 12, n = 1 + pv[CP_DLY_FB] * 4 / 127;
        if (cv_fx_throw) m = 127u;
        star(24, 40, star_len(m) + e, 0x10000000u, star_c(m));
        for (k = 1; k <= (uint32_t)n; k++)
            cv_rect(24 + 6 + (int32_t)k * 6, 39, 3, 2, mix565(C_BRONZE, C_GOLD, 15u - k * 3u));
    }
    if ((m = pv[CP_REV_MIX]) != 0u) {           /* HALL: in a halo as wide as its SIZE */
        int32_t h = 6 + pv[CP_REV_SIZE] * 6 / 127;
        ellipse(216, 40, h, h, mix565(C_GROUND, C_BRONZE, 10u), 0, 1);
        star(216, 40, star_len(m), 0, star_c(m));
    }
    if ((m = cho_vis(pv)) != 0u) {   /* CHORUS: twins, swaying apart at its rate */
        int32_t d = 3 + sn(cho_ph, 1 + (int32_t)m * 3 / 127);
        star(24 - d, 132, star_len(m) - 1, 0, star_c(m));
        star(24 + d, 132, star_len(m) - 1, 0, star_c(m));
    }
    if ((m = pv[CP_PHS_AMT]) != 0u)   /* PHASER: turning with its sweep */
        star(216, 132, star_len(m), ph_ph >> 2, star_c(m));
    if ((m = cv_trm_throw ? cv_trm_thr : pv[CP_TRM_DEPTH]) != 0u) {   /* TREMOLO: a pulsar, a beam each side
                                                 * flashing with that side's level */
        int32_t s;
        for (s = 0; s < 2; s++) {
            int32_t lv = s ? sun.m_tr : sun.m_tl, len = 3 + lv * 13 / 32768, d = s ? 1 : -1;
            uint16_t c = mix565(C_BRONZE, C_GILT, (uint32_t)(2 + lv * 14 / 32768));
            cv_line(120 + d * 2, 12, 120 + d * (2 + len), 12, c);
            cv_line(120 + d * 2, 11, 120 + d * (1 + len * 2 / 3), 11, mix565(C_GROUND, c, 8u));
            cv_line(120 + d * 2, 13, 120 + d * (1 + len * 2 / 3), 13, mix565(C_GROUND, c, 8u));
        }
        s = (sun.m_tl + sun.m_tr) / 2;
        disc(120, 12, 1 + s * 2 / 32768, C_GILT, mix565(C_BRONZE, C_GILT, (uint32_t)(4 + s * 12 / 32768)));
        ellipse(120, 12, 5, 5, mix565(C_GROUND, C_BRONZE, (uint32_t)(4 + s * 8 / 32768)), 0, 1);
    }
}

/* ---- the drawing: helpers, then the look */
static uint32_t flare_age(uint32_t i)           /* a flare's age in ms, or 650 when there is none */
{
    return sun.flare[i] ? (fm1_ms | 1u) - sun.flare[i] : 650u;
}
static uint32_t flare_gain(uint32_t age, uint32_t top)   /* full for 250 ms, then fading out by 650 */
{
    return age >= 650u ? 0u : age < 250u ? top : (650u - age) * top / 400u;
}
static int32_t long_ray(uint32_t i, int32_t len)   /* a long ray: every other one shorter, SYNC flickers it */
{
    if (i & 1u) len = len * 5 / 8;
    if (cv_live.v[CP_SYNC]) len = len * (18 + (int32_t)(hash32(i * 977u + fm1_ms / 50u) & 15u)) / 26;
    return len;
}
static uint32_t ray_wave(void)                  /* the long rays' wave: OSC1's, OSC2's if OSC1 is off */
{
    uint32_t w = cv_live.v[CP_O1_WAVE];
    return w ? w : cv_live.v[CP_O2_WAVE];
}

static int32_t moon_off(int32_t r)              /* the moon on the sun's level by CUTOFF: over it when the filter is
                                                 * closed, 2r + 8 to the left (clear) when all open */
{
    return (2 * r + 8) * clampi(sun.moon / 256, 0, 127) / 127;
}

/* The same eclipse for ORIGINAL, HORIZON and TWO WAVES. */
static void sun_disc(int32_t cx, int32_t cy, int32_t r, uint32_t hold, uint32_t red, int compact)
{
    uint32_t i;
    int32_t moff = moon_off(r);
    if (compact || moff < 2 * r + 4) {                     /* its corona, under the sun's disc so it only shows round the rims:
                                                 * ENV AMT makes it wider and brighter, standing (the author: at a low
                                                 * amount nothing showed); it flares as the envelope and the LFO move
                                                 * the filter */
        int32_t h = sun.halo >> 8, n = sun.halo_n > 0 ? sun.halo_n : 1;
        for (i = (uint32_t)n; i > 0u; i--)
            ellipse(compact ? cx : cx - moff, cy - 1, r + 1 + 2 * (int32_t)i, r + 1 + 2 * (int32_t)i,
                    mix565(C_GROUND, cv_fx_throw ? C_THROW : C_GILT, (uint32_t)(h * (n + 1 - (int32_t)i) / n)), 0, 0);
    }
    disc(cx, cy, r, mix565(mix565(C_GILT, C_GOLD, 6u), C_EMBER, red), mix565(C_GOLD, C_EMBER, red));   /* the sun
                                                 * (ember red while REC throws), its rim, the moon */
    ellipse(cx, cy, r + 1, r + 1, cv_fx_throw ? C_THROW : hold ? C_GILT : mix565(mix565(C_GOLD, C_BRONZE, 8u), C_EMBER, red), 0, 0);
    if (compact) {
        /* Keep the shadow inside the dial, clear of the two waveforms. */
        int32_t dy, w = r;
        for (dy = 0; dy <= r; dy++) {
            while (w * w + dy * dy > r * r) w--;
            if (2 * w < moff) break;
            cv_rect(cx - w, cy + dy, 2 * w + 1 - moff, 1, C_MOON);
            if (dy) cv_rect(cx - w, cy - dy, 2 * w + 1 - moff, 1, C_MOON);
        }
    } else if (moff < 2 * r + 4) {
        disc(cx - moff, cy - 1, r + 1, C_MOON, C_GROUND);
        ellipse(cx - moff, cy - 1, r + 1, r + 1, mix565(C_GROUND, C_BRONZE, 6u), 0, 0);
    }
}

/* ORIGINAL: the rays give way to a corona rim point by rim point, as the moon covers them (specs/screen.md). */
static int32_t ease(int32_t t) { t = clampi(t, 0, 256); return t * t * (768 - 2 * t) / 65536; }   /* 0..256 */
static uint32_t lum565(uint32_t c) { return (c >> 11) * 4u + ((c >> 5) & 63u) * 3u + (c & 31u); }   /* (red counts: DELAY THROW) */
static void light_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)   /* cv_line, keeping what is brighter */
{
    int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int32_t dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1, err = dx + dy;
    uint32_t lum = lum565(c);
    for (;;) {
        int32_t y = y0 + cv_oy, e2 = 2 * err;
        if ((uint32_t)x0 < cv_w && (uint32_t)y < cv_h) {
            uint16_t *p = cv_px + (uint32_t)y * cv_w + (uint32_t)x0;
            if (lum > lum565(swap16(*p))) *p = swap16(c);
        }
        if (x0 == x1 && y0 == y1) break;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}
/* how far the moon, moff px to the left, has covered the sun's rim at angle a: 0..256, over a soft edge */
static int32_t rim_cover(uint32_t a, int32_t r, int32_t moff)
{
    int32_t x = cs(a, r * 16) + moff * 16, y = sn(a, r * 16), d2 = x * x + y * y, d = 0, b;   /* (Q4) */
    int32_t soft = clampi((2 * r + 4 - moff) * 8, 1, 26 * 16);
    for (b = 2048; b; b >>= 1) if ((d + b) * (d + b) <= d2) d += b;
    return ease((soft + r * 16 + 3 - d) * 256 / soft);   /* (3: the sines' rounding) */
}
static int32_t corona_reach(uint32_t a)         /* the corona's height at an angle: two slow lobes, smaller ripples */
{
    uint32_t t = fm1_ms * 500000u, slow = fm1_ms * 125000u, tilt = 0x10000000u + (uint32_t)(sn(t, 900) * 110000);
    return 20 + cs(2u * a + tilt, 12) + sn(5u * a + slow, 6) + sn(9u * a - t, 4) + sn(17u * a + t, 2);
}
static void eclipse_corona(int32_t cx, int32_t cy, int32_t r, int32_t moff)   /* fine, curved filaments, each its own */
{
    uint32_t i, t = fm1_ms * 500000u, slow = fm1_ms * 125000u;
    for (i = 0; i < 320u; i++) {
        uint32_t a = i * 13421772u, h = hash32(i);   /* one turn / 320 */
        int32_t e = rim_cover(a, r, moff), up = e * (512 - e) / 256, j;   /* (length and light come early) */
        int32_t len = (corona_reach(a) + (int32_t)(h % 10u)) * up / 256;
        int32_t bend = sn(2u * a + slow, 7) + sn(6u * a - t, 3);
        int32_t x = cx + cs(a, r + 1), y = cy + sn(a, r + 1);
        if (len <= 0) continue;
        for (j = 1; j <= 7; j++) {
            int32_t rr = r + 1 + len * j / 7;
            uint32_t angle = a + (uint32_t)(bend * j * j) * 350000u;
            int32_t xx = cx + cs(angle, rr), yy = cy + sn(angle, rr);
            uint32_t light = (uint32_t)((8 - j) * (int32_t)(11u + h % 7u) * up) / (7u * 256u);
            cv_line(x, y, xx, yy, mix565(C_GROUND, cv_fx_throw ? C_THROW : C_GILT, light > 16u ? 16u : light));
            x = xx; y = yy;
        }
    }
}
/* a ray where the rim is covered: no longer than the corona there, its light (returned, 0..16) going out */
static uint32_t ray_fade(uint32_t a, int32_t r, int32_t moff, int32_t *len)
{
    int32_t e = rim_cover(a, r, moff), to = corona_reach(a) + 4;
    if (!e) return 16u;
    if (to < *len) *len += (to - *len) * e / 256;
    return (uint32_t)(256 - ease(e * 5 / 4 - 64)) / 16u;
}

/* the look: the sun in the middle, fine rays and long ones, the footages' orbits with the oscillators as comets, the
 * effects' stars */
static void look_sun(uint32_t hold, int32_t g, int32_t level, int32_t *ox, int32_t *oy)
{
    const uint8_t *pv = cv_live.v;
    uint32_t i, w = ray_wave();
    int32_t cx = SUN_X, cy = SUN_Y + sun.m_dy, r = 27 + g * 3 / 256, fury = sun.red >> 8;   /* (REC: 0..16) */
    uint32_t ca = cho_vis(pv), pa = pv[CP_PHS_AMT], ra = pv[CP_ROT_AMT], red = (uint32_t)sun.red * 11u >> 12;
    uint32_t beacon = rot_vis >> 1;             /* (ROTARY: the drum's opening, at an eighth of its speed) */
    uint32_t nw = pa ? 0x05555555u + pa * 0x00155555u : 0u;   /* the phaser's notches: half as wide as 1/48 .. 1/16 turn */
    int32_t fine = (int32_t)pv[CP_O2_FINE] - 64, beat = fine < 0 ? -fine : fine;
    uint16_t ray = cv_fx_throw ? C_THROW : mix565(mix565(C_BRONZE, C_GOLD, 4u + pv[CP_CUTOFF] * 12u / 127u), C_EMBER, (uint32_t)fury * 3u / 4u);
    if (fury > 8) {                             /* REC: the sun shakes, a pixel each way */
        uint32_t h = hash32(fm1_ms / 50u);
        cx += (int32_t)(h % 3u) - 1;
        cy += (int32_t)(h / 3u % 3u) - 1;
    }
    int32_t moff = moon_off(r);
    uint32_t eclipse = moff < 2 * r + 4;        /* (the moon is there: sun_disc) */
    void (*line)(int32_t, int32_t, int32_t, int32_t, uint16_t) = eclipse ? light_line : cv_line;
    *ox = cx; *oy = cy;
    fx_stars();
    for (i = 0; i < 4u; i++)                    /* the orbits' far halves, then what is behind the sun */
        ellipse(SUN_X, SUN_Y, ORBIT_RX[i], ORB_RY(ORBIT_RX[i]), mix565(C_GROUND, C_BRONZE, 9u), 1, 1);
    for (i = 0; i < 2u; i++) comet_tail(i, 0, level);
    if (eclipse) eclipse_corona(cx, cy, r, moff);
    comets(0, level);                          /* (over the corona, which would eat them) */
    {                                           /* the fine rays, then the long ones */
        int32_t r0 = r + 2, base = 3 + g * 10 / 256 + (int32_t)pv[CP_RESO] * 32 / 127, len, amp = 3 + base / 4;
        uint16_t fr = mix565(C_GROUND, ray, 6u + pv[CP_RESO] * 10u / 127u), fd = mix565(C_GROUND, ray, 4u + pv[CP_RESO] * 5u / 127u);
        for (i = 0; i < 120u; i++) {
            uint32_t a = sun.turn + i * 35791394u, h = hash32(i), q, lit = 16u;   /* 2^32 / 120 */
            uint16_t c = h >> 3 & 1u ? fr : fd;
            len = base + (int32_t)(h & 3u) + (beat ? sn(sun.shimmer + i * 0x15555555u, amp) : 0)
                + (int32_t)(hash32(i ^ fm1_ms / 50u) & 15u) * fury / 16;   /* (REC: flickering) */
            if (len < 2) len = 2;
            if (ca) a += (uint32_t)((sine(cho_ph + i * 0x15555555u) >> 7) * (int32_t)ca * 740);   /* (CHORUS: +-2 deg) */
            q = a - (ph_ph >> 1);               /* PHASER: two notches opposite, turning with its sweep */
            if (nw && (q < nw || q > 0u - nw || q - 0x80000000u < nw || 0x80000000u - q < nw)) { c = mix565(C_GROUND, ray, 2u); len /= 3; }
            if (eclipse) lit = ray_fade(a, r, moff, &len);
            if (!lit || len <= 0) continue;
            line(cx + cs(a, r0), cy + sn(a, r0), cx + cs(a, r0 + len), cy + sn(a, r0 + len), mix565(C_GROUND, c, lit));
        }
        for (i = 0; w && i < 24u; i++) {
            uint32_t a = sun.turn + i * 178956970u + 89478485u, flame = w == CW_SAW || (w == CW_BOTH && (i & 1u)) || fury > 8, s, lit = 16u;
            int32_t px = cx + cs(a, r0), py = cy + sn(a, r0), face = ra ? cs(a - beacon, 32767) : 0;
            uint16_t spike = mix565(hold ? C_GILT : C_GOLD, C_FURY, (uint32_t)fury), side;
            len = long_ray(i, 17 + g * 32 / 256);
            len += len * fury / 32;                 /* (REC: half as long again) */
            if (ra) {                           /* the beacon: lit and longer facing the drum's opening, dim behind */
                len += face * (int32_t)ra / 127 * 8 / 32768;
                spike = face > 0 ? mix565(spike, C_GILT, (uint32_t)face * 16u / 32768u) : mix565(spike, C_BRONZE, (uint32_t)(-face) * ra / 127u * 12u / 32768u);
                if (len < 4) len = 4;
            }
            if (cv_fx_throw) spike = C_THROW;
            if (eclipse) lit = ray_fade(a, r, moff, &len);
            if (!lit || len < 2) continue;
            spike = mix565(C_GROUND, spike, lit);
            side = mix565(C_GROUND, ray, lit);
            if (!flame) {                       /* a straight ray, a dim one beside it */
                line(px, py, cx + cs(a + 0x00800000u, r0 + len * 3 / 4), cy + sn(a + 0x00800000u, r0 + len * 3 / 4), side);
                line(px, py, cx + cs(a, r0 + len), cy + sn(a, r0 + len), spike);
                continue;
            }
            for (s = 1; s <= 4u; s++) {         /* a flame: four segments, swaying */
                int32_t rr = r0 + len * (int32_t)s / 4, off = sn(fm1_ms * (1400000u + (uint32_t)fury * 250000u) + s * 0x50000000u + (i << 25),
                                                                  (s == 2u ? 3 : 2) + fury / 4);   /* (REC: lashing) */
                int32_t x = cx + cs(a, rr) - sn(a, off), y = cy + sn(a, rr) + cs(a, off);
                line(px, py, x, y, spike);
                if (s == 1u) line(px + 1, py, x + 1, y, side);   /* (thicker at the root) */
                px = x; py = y;
            }
        }
    }
    for (i = 0; i < NFLARE; i++) {              /* the flares: a gilt ring out from the sun */
        uint32_t age = flare_age(i);
        int32_t fr = r + 4 + (int32_t)age * 120 / 650;
        if (age < 650u) ellipse(cx, cy, fr, fr, mix565(C_GROUND, cv_fx_throw ? C_THROW : C_GILT, flare_gain(age, 14u)), 0, 0);
    }
    sun_disc(cx, cy, r, hold, red, 0);
    ell_hole = r + 3;
    for (i = 0; i < 4u; i++)                    /* the orbits' near halves, the comets in front */
        ellipse(SUN_X, SUN_Y, ORBIT_RX[i], ORB_RY(ORBIT_RX[i]), mix565(C_GROUND, C_BRONZE, 12u), 2, 1);
    ell_hole = 0;
    for (i = 0; i < 2u; i++) comet_tail(i, 1, level);
    comets(1, level);
}

#include "helios_home.h"

/* a sky star's place, by its hash (FREEZE and MASTER share them) */
static void star_pos(uint32_t h, int32_t *x, int32_t *y) { *x = 4 + (int32_t)(h % 232u); *y = 4 + (int32_t)((h >> 8) % (STAGE_H - 8u)); }

/* ---- REC's live looks over any HOME picture, after it is drawn */
#define LIVE_R 72                               /* how far round the sun they reach, px */
/* the pixels round the sun whitened by frost (the brighter, the more), falling off from the centre (0..16 << 8) */
static void live_tint(int32_t cx, int32_t cy, int32_t frost)
{
    int32_t x, y, x0 = cx - LIVE_R, x1 = cx + LIVE_R, y0 = cy - LIVE_R, y1 = cy + LIVE_R;
    if (x0 < 0) x0 = 0;
    if (x1 > (int32_t)cv_w - 1) x1 = (int32_t)cv_w - 1;
    if (y0 + cv_oy < 0) y0 = -cv_oy;
    if (y1 + cv_oy > (int32_t)cv_h - 1) y1 = (int32_t)cv_h - 1 - cv_oy;
    for (y = y0; y <= y1; y++) {
        uint16_t *row = cv_px + (uint32_t)(y + cv_oy) * cv_w;
        for (x = x0; x <= x1; x++) {
            int32_t d2 = (x - cx) * (x - cx) + (y - cy) * (y - cy), near;
            uint32_t c, lum;
            if (d2 >= LIVE_R * LIVE_R) continue;
            c = swap16(row[x]);
            if (c == C_GROUND) continue;
            near = 256 - d2 * 256 / (LIVE_R * LIVE_R);   /* (1 at the centre .. 0 at LIVE_R, Q8) */
            lum = (c >> 5) & 63u;               /* (the gold's brightness, 0..63; the moon and the dark stay) */
            if (lum >= 12u) {
                uint32_t t = (uint32_t)(frost * near >> 8) * lum * 2u / (63u * 256u);
                row[x] = swap16(mix565(c, C_FROST, t < 16u ? t : 16u));
            }
        }
    }
}
static void live_fx(int32_t cx, int32_t cy, int32_t r)
{
    uint32_t i;
    if (sun.frost >> 8) live_tint(cx, cy, sun.frost);
    if (sun.pulse >> 8) {                       /* TREMOLO: a halo breathing round the sun (with HARMONIC its lower
                                                 * half in turn with the upper), two rings a cycle rippling out; lines
                                                 * only, so the sun itself never flickers */
        uint32_t p = (uint32_t)sun.pulse >> 8, k;
        int32_t up = 16384 + sine(sun.breath) / 2, lo = cp_on(cv_live.v[CP_TRM_HARM]) ? 32767 - up : up;
        for (k = 0; k < 3u; k++) {
            int32_t ru = r + 2 + (int32_t)k * 3 + up * 5 / 32767, rl = r + 2 + (int32_t)k * 3 + lo * 5 / 32767;
            ellipse(cx, cy, ru, ru, mix565(C_GROUND, C_GILT, p * (uint32_t)up / 32767u * (3u - k) / 3u), 1, 0);
            ellipse(cx, cy, rl, rl, mix565(C_GROUND, C_GILT, p * (uint32_t)lo / 32767u * (3u - k) / 3u), 2, 0);
        }
        for (i = 0; i < 2u; i++) {
            uint32_t f = ((sun.breath >> 24) + i * 128u) & 255u;   /* (how far out, 0..255) */
            int32_t rr = r + 12 + (int32_t)f * 40 / 256;
            ellipse(cx, cy, rr, rr, mix565(C_GROUND, C_GILT, p * (256u - f) / 384u), 0, 0);
        }
    }
    if (sun.frost >> 8) {                       /* FREEZE: stars come out one by one, away from the sun, twinkling */
        uint32_t n = (uint32_t)sun.frost * 64u >> 12;   /* (0..64 as it whitens) */
        for (i = 0; i < n; i++) {
            uint32_t h = hash32(i * 0x9E3779B9u + 7u), tw = hash32(i ^ (fm1_ms / 120u) * 0x85EBCA6Bu);
            int32_t x, y, dx, dy;
            uint16_t c = mix565(C_GROUND, (tw & 3u) ? C_ICE : C_FROST, 9u + tw % 8u);
            star_pos(h, &x, &y);
            dx = x - cx; dy = y - cy;
            if (dx * dx + dy * dy < (r + 22) * (r + 22)) continue;
            cv_pset(x, y, c);
            if (h >> 28 < 10u && tw & 4u) {     /* (most of them a small cross, twinkling) */
                uint16_t d = mix565(C_GROUND, c, 8u);
                cv_pset(x - 1, y, d); cv_pset(x + 1, y, d); cv_pset(x, y - 1, d); cv_pset(x, y + 1, d);
            }
        }
    }
}

/* the sky behind any HOME picture: MASTER's level. The knob brings the stars out one after another and brightens them; the
 * first 64 are FREEZE's, which turns them to ice */
static void sky_stars(void)
{
    static int32_t knob;                        /* 0..511, linear in the knob's turn */
    int32_t now = root(master_q12 * 64), i, x, y;
    if (now - knob > 3 || knob - now > 3 || now < 4) knob = now;   /* (the ADC's jitter does not flicker the sky) */
    for (i = 0; i < 96; i++) {
        uint32_t h = hash32((uint32_t)i * 0x9E3779B9u + 7u);
        int32_t l = (knob - i * 4) / 10, top = 3 + knob / 50;
        uint16_t c;
        if (l <= 0) break;
        l = clampi((l < top ? l : top) + sn(fm1_ms * 1200000u + h, 2), 1, 16);   /* (a slow, slight twinkle) */
        star_pos(h, &x, &y);
        c = mix565(C_GROUND, C_SAND, (uint32_t)l);
        cv_pset(x, y, c);
        if (h >> 30 == 0u && l > 6) {           /* (a quarter of them larger) */
            uint16_t d = mix565(C_GROUND, c, 6u);
            cv_pset(x - 1, y, d); cv_pset(x + 1, y, d); cv_pset(x, y - 1, d); cv_pset(x, y + 1, d);
        }
    }
}

/* one frame of the stage into the canvas (cv_begin(240, STAGE_H) done by the caller) */
static void sun_frame(uint32_t hold, uint32_t home)
{
    const uint8_t *pv = cv_live.v;
    static uint32_t throw_was;
    uint32_t i, o, elapsed = fm1_ms - sun.last_frame;
    int32_t level = cv_ui_level, target = 6553, cx, cy, g, mt;
    int32_t fine = (int32_t)pv[CP_O2_FINE] - 64, beat = fine < 0 ? -fine : fine;

    mt = (int32_t)pv[CP_CUTOFF] * 256;          /* the moon's place: CUTOFF, Q8 (it glides there) */
    if (!sun.started) { sun.started = 1; elapsed = 0; sun.speed = target; sun.moon = mt; sun.orbit[1] = 0x90000000u; }
    if (elapsed > 100u) elapsed = 100u;
    sun.last_frame = fm1_ms;
    if (cv_ui_kills != sun.kills_seen) {        /* KILL: flares and dust cut */
        sun.kills_seen = cv_ui_kills;
        for (i = 0; i < NFLARE; i++) sun.flare[i] = 0;
        for (i = 0; i < NSPARK; i++) spark[i].life = 0;
    }
    for (i = 0; i < NFLARE; i++)                /* (a flare is over at 650 ms) */
        if (sun.flare[i] && (fm1_ms | 1u) - sun.flare[i] >= 650u) sun.flare[i] = 0;
    while (sun.attacks_seen != cv_ui_attacks) { /* notes struck: a flare each (four at most; together, one) */
        uint32_t k, last = 0;
        sun.attacks_seen++;
        for (k = 0; k < NFLARE; k++) if (sun.flare[k] && fm1_ms - sun.flare[k] < 30u) last = 1;
        if (last) continue;
        for (k = 0; k < NFLARE && sun.flare[k]; k++) ;
        if (k == NFLARE) { uint32_t q = 0; for (k = 1; k < NFLARE; k++) if (sun.flare[k] < sun.flare[q]) q = k; k = q; }
        sun.flare[k] = fm1_ms | 1u;
    }

    /* the turn: the mean pitch (pitch_inc is 2^(p/12): C4's / 194 = 2.0 in Q16), a turn in ~22 s at C4, x2 an
     * octave, C6 at most; the comets each by their own note, a turn in ~6 s at C4 */
    if (level > 300) target = (int32_t)(pitch_inc(clampi(cv_ui_pitch8, 24 * 256, 84 * 256)) / 194u);
    sun.speed += (target - sun.speed) * (int32_t)elapsed / (180 + (int32_t)elapsed);
    sun.turn += (uint32_t)sun.speed * elapsed * 3u / 2u;
    sun.shimmer += (uint32_t)beat * elapsed * 600000u;
    for (o = 0; o < 2u; o++) {
        uint32_t rate = 20000u;
        if (level > 300) {
            int32_t p = ((int32_t)cv_ui_note[o] + CV_FOOT_SEMI[pv[o ? CP_O2_FOOT : CP_O1_FOOT] & 3u]) * 256;
            rate = pitch_inc(clampi(p, 24 * 256, 84 * 256)) / 194u * 11u / 2u;
        }
        sun.orbit[o] += rate * elapsed;
    }
    sun.glow += (level - sun.glow) / (level > sun.glow ? 2 : 6);   /* (up fast, down slower) */
    sun.moon += (mt - sun.moon) / 4;
    g = clampi(sun.glow / 96, 0, 256);
    {                                           /* the modulation: the LFO by its destinations' depths, the tremolo */
        int32_t lfo = cv_lfo_shape(cv.lfo_ph, pv[CP_LFO_SHAPE]) / 256, td = (int32_t)(cv_trm_throw ? cv_trm_thr : pv[CP_TRM_DEPTH]);
        int32_t wl = trm_dip(trm_ph, pv[CP_TRM_SHAPE]), wr = cp_on(pv[CP_TRM_HARM]) ? 32767 - wl : wl, rt;   /* (HARMONIC: the
                                                 * lows' beam and the highs') */
        int32_t ld = (int32_t)pv[CP_LFO_DEPTH], dest = pv[CP_LFO_DEST];   /* (the LFO's one destination) */
        sun.m_dy = dest == CD_PITCH ? lfo * ld / 127 * 7 / 128 : 0;   /* (up to +-7 px) */
        sun.m_moon = (((cv.fe.level >> 9) * ((int32_t)pv[CP_FENV_AMT] - 64) * 390) >> 23)   /* the envelope and */
                   + (dest == CD_CUT ? (lfo * (ld * ld >> 7) * 97) >> 15 : 0);   /* the LFO, as the voice adds them
                                                 * to the cutoff (helios_voice.h), in CUTOFF steps: the moon's glow */
        {                                       /* the moon's corona: ENV AMT sets its standing width (1 ring at 0,
                                                 * 6 from +-40 on) and brightness (4 to 12 of 16), quick at first, so a
                                                 * small amount shows; the envelope and
                                                 * the LFO moving the cutoff add up to full at 40 steps; up fast,
                                                 * down slower */
            int32_t amt = (int32_t)pv[CP_FENV_AMT] - 64, a = sun.m_moon < 0 ? -sun.m_moon : sun.m_moon, ht;
            amt = amt < 0 ? -amt : amt;
            ht = clampi(4 + (amt > 40 ? 8 : amt * 8 / 40) + a * 13 / 40, 0, 16) * 256;
            sun.halo += (ht - sun.halo) / (ht > sun.halo ? 2 : 6);
            sun.halo_n = 1 + (amt > 40 ? 5 : amt * 5 / 40);
        }
        sun.m_pw = dest == CD_PWM ? lfo * ld / 127 * 60 / 128 : 0;
        sun.m_tl = 32767 - wl * td / 127;       /* (the pulsar's beams: each side's level) */
        sun.m_tr = 32767 - wr * td / 127;
        if (throw_was && !cv_fx_throw) sun.red = 0;
        rt = cv_fx_throw ? 16 << 8 : 0;        /* DELAY THROW: the ember, in fast, out slower */
        sun.red += (rt - sun.red) / (rt > sun.red ? 2 : 8);
        rt = cv_trm_throw ? 16 << 8 : 0;        /* TREMOLO: its pulse */
        sun.pulse += (rt - sun.pulse) / (rt > sun.pulse ? 2 : 6);
        if (mod_trm_hz100(pv[CP_TRM_RATE]) <= 200u) sun.breath = trm_ph;   /* (in step with the sound) */
        else sun.breath += 200u * 42950u * elapsed;   /* (2 Hz: 2^32 / 100 000 per ms per Hz x 100) */
        rt = (int32_t)elapsed * (16 << 8) / (cv_freeze ? 1200 : 500);   /* FREEZE: whitening in 1.2 s, gone in 0.5 */
        sun.frost = cv_freeze ? (sun.frost + rt < 16 << 8 ? sun.frost + rt : 16 << 8) : (sun.frost > rt ? sun.frost - rt : 0);
    }

    sky_stars();
    if (home == HOME_ORIGINAL) look_sun(hold, g, level, &cx, &cy);
    else {
        cx = SUN_X;
        cy = (home == HOME_HORIZON ? 76 : SUN_Y) + sun.m_dy;
        home_picture(home, hold, g, level, cy);
        fx_stars();
    }
    live_fx(cx, cy, home == HOME_ORIGINAL ? 27 + g * 3 / 256 : home == HOME_HORIZON ? 30 + g / 64
                    : home == HOME_EVENT ? 30 + g * 5 / 256 : 18 + g * 3 / 256);   /* (each picture's sun) */

    /* the echo's dust: one per frame at a level, fewer as the repeats fade; DELAY THROW a burst */
    {
        int32_t e = cv_ui_echo;
        if (cv_fx_throw && !throw_was) for (i = 0; i < 10u; i++) spark_add(cx, cy, 24u);
        throw_was = cv_fx_throw;
        if (e > 1500 && (uint32_t)e * 4u > (spark_rnd & 32767u)) spark_add(cx + sn(spark_rnd, 36), cy + cs(spark_rnd, 28), 8u + (uint32_t)e / 2048u);
    }
    for (i = 0; i < NSPARK; i++) {
        int32_t x, y;
        if (!spark[i].life) continue;
        spark[i].life--;
        spark[i].x += spark[i].vx; spark[i].y += spark[i].vy;
        x = spark[i].x >> 8; y = spark[i].y >> 8;
        if (spark[i].life > 12u) cv_rect(x, y, 2, 2, C_GILT);   /* (young: 2 x 2 gilt; then a gold point) */
        else cv_pset(x, y, spark[i].life > 6u ? C_GILT : C_GOLD);
    }
}
