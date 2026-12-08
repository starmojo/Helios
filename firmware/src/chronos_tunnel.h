/* SPDX-License-Identifier: GPL-3.0-only
 * The tunnel's mechanics (portals growing 1.5x with depth, twist and tilt, travel speed from pitch, attack waves) are
 * Meldream's (starmojo/meldream, firmware/src/mel_tunnel.h); restyled in Art Deco and driven by the Chronos voice. */
/* Chronos: HOME's stage, 240 x 124, the Art Deco tunnel (specs/screen.md). Main loop only, about 20 frames a second;
 * the audio ISR only writes the cv_ui_* values it reads. Fixed point throughout.
 *
 *   travel        the oscillators' mean pitch: C4 two portals a second, each octave twice that, C6 at most; silence
 *                 drifts
 *   portals       Deco frames: a saw an octagon, a pulse a rectangle with clipped corners, saw + pulse a circle with
 *                 chevrons; morphed between OSC1's and OSC2's by MIX. Near portals gold, far ones bronze, the more so
 *                 the more closed the filter
 *   twist         OSC2's detune; spacing: the footage between the oscillators
 *   centre        the sunburst: two rings and a ring of rays (longer with resonance) that turn with the travel
 *   waves         each note struck sends a gilt band outward (650 ms), sparks at its front
 *   sparks        the echo's repeats throw them, fewer and dimmer as it decays; DELAY THROW a burst
 *   HOLD          the waves stay lit, the rings turn gilt; KILL cuts waves and sparks at once */
#pragma once

#define STAGE_H 124
#define C_GROUND RGB(10, 9, 7)
#define C_GOLD RGB(212, 175, 55)
#define C_GILT RGB(250, 222, 140)
#define C_SAND RGB(214, 196, 150)
#define C_BRONZE RGB(92, 70, 32)

static uint16_t mix565(uint32_t a, uint32_t b, uint32_t t)   /* a .. b, t 0..16 */
{
    uint32_t r = ((a >> 11) * (16u - t) + (b >> 11) * t) >> 4;
    uint32_t g = (((a >> 5) & 63u) * (16u - t) + ((b >> 5) & 63u) * t) >> 4;
    uint32_t bl = ((a & 31u) * (16u - t) + (b & 31u) * t) >> 4;
    return (uint16_t)(r << 11 | g << 5 | bl);
}
static int32_t sn(uint32_t ph, int32_t amp) { return (sine(ph) * amp) >> 15; }
static int32_t cs(uint32_t ph, int32_t amp) { return (sine(ph + 0x40000000u) * amp) >> 15; }

/* ---- the portal shapes: 36 points around, Q10 (1024 = the portal's radius) */
enum { SH_CIRCLE, SH_OCT, SH_RECT, SH_CHEV };
#define TP_N 36u
static void shape_poly(const int16_t (*v)[2], uint32_t nv, uint32_t j, int32_t *x, int32_t *y)
{
    uint32_t t = j * nv * 256u / TP_N, k = t >> 8, f = t & 255u, k1 = (k + 1u) % nv;
    *x = v[k][0] + (((int32_t)v[k1][0] - v[k][0]) * (int32_t)f >> 8);
    *y = v[k][1] + (((int32_t)v[k1][1] - v[k][1]) * (int32_t)f >> 8);
}
static void tunnel_point(uint32_t shape, uint32_t j, int32_t *x, int32_t *y)
{
    /* an octagon with one stepped edge (the saw's drop) */
    static const int16_t OCT[10][2] = {{1024, 0}, {724, 724}, {0, 1024}, {-724, 724}, {-1024, 0}, {-724, -724},
                                       {-180, -1024}, {-180, -860}, {180, -860}, {724, -724}};
    static const int16_t RECT[8][2] = {{1024, -560}, {1024, 560}, {840, 720}, {-840, 720}, {-1024, 560},
                                       {-1024, -560}, {-840, -720}, {840, -720}};
    uint32_t ph = j * (0xFFFFFFFFu / TP_N);
    switch (shape) {
    case SH_OCT: shape_poly(OCT, 10, j, x, y); return;
    case SH_RECT: shape_poly(RECT, 8, j, x, y); return;
    case SH_CHEV:                               /* a circle with a chevron above and below */
        *x = cs(ph, 1024); *y = sn(ph, 1024);
        if (j == 9u || j == 27u) *y = *y * 5 / 4;
        return;
    default: *x = cs(ph, 1024); *y = sn(ph, 1024); return;
    }
}
static uint32_t wave_shape(uint32_t w) { return w == CW_SAW ? SH_OCT : w == CW_PLS ? SH_RECT : w == CW_BOTH ? SH_CHEV : SH_CIRCLE; }

/* ---- sparks: gold dust (echo, DELAY THROW, the waves' fronts) */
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

/* ---- a gold line with bronze sides: polished metal, not neon (specs/screen.md) */
static void gold_stroke(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t side, uint16_t core, int wide)
{
    int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y1 - y0 : y0 - y1;
    if (wide) {
        if (dx >= dy) { cv_line(x0, y0 - 1, x1, y1 - 1, side); cv_line(x0, y0 + 1, x1, y1 + 1, side); }
        else { cv_line(x0 - 1, y0, x1 - 1, y1, side); cv_line(x0 + 1, y0, x1 + 1, y1, side); }
    }
    cv_line(x0, y0, x1, y1, core);
}

/* the four stepped chevrons at the stage's edges, pointing at the centre, fixed to the screen */
static void deco_chevrons(int32_t cy)
{
    int32_t k, x, y;
    for (k = 0; k < 3; k++) {
        uint16_t c = k == 0 ? C_GOLD : k == 1 ? mix565(C_BRONZE, C_GOLD, 8u) : C_BRONZE;
        x = 4 + k * 5;                          /* left and right, at the centre's height */
        cv_line(x, cy - 8, x + 7, cy, c); cv_line(x + 7, cy, x, cy + 8, c);
        cv_line(235 - x, cy - 8, 228 - x, cy, c); cv_line(228 - x, cy, 235 - x, cy + 8, c);
        y = 2 + k * 4;                          /* top and bottom, at the middle */
        cv_line(112, y, 120, y + 6, c); cv_line(120, y + 6, 128, y, c);
        cv_line(112, STAGE_H - 1 - y, 120, STAGE_H - 7 - y, c); cv_line(120, STAGE_H - 7 - y, 128, STAGE_H - 1 - y, c);
    }
}

static void deco_ring(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    uint32_t a;
    int32_t px = cx + r, py = cy;
    for (a = 1; a <= 32u; a++) {
        int32_t x = cx + cs(a * 0x08000000u, r), y = cy + sn(a * 0x08000000u, r);
        cv_line(px, py, x, y, c);
        px = x; py = y;
    }
}

/* the sunburst dial: rays (alternating long and short, longer with resonance) between two rings */
static void deco_sunburst(int32_t cx, int32_t cy, uint32_t turn, uint32_t reso, int gilt)
{
    uint32_t i;
    int32_t r0 = 9, r1 = 15 + (int32_t)reso * 14 / 127;
    uint16_t ring = gilt ? C_GILT : C_GOLD;
    for (i = 0; i < 48u; i++) {
        uint32_t a = turn + i * (0xFFFFFFFFu / 48u);
        int32_t r = i & 1u ? r1 * 3 / 4 : r1;
        cv_line(cx + cs(a, r0 + 2), cy + sn(a, r0 + 2), cx + cs(a, r), cy + sn(a, r), i & 1u ? C_BRONZE : C_GOLD);
    }
    deco_ring(cx, cy, r0, ring);
    deco_ring(cx, cy, r0 - 3, ring);
    cv_rect(cx - 1, cy - 1, 3, 3, C_GILT);
}

/* the tunnel's state between frames */
#define NWAVE 4u
static struct {
    uint32_t started, travel, last_frame, turn, attacks_seen, kills_seen;
    int32_t speed, twist, spacing;
    int32_t contour[TP_N][2];
    uint32_t wave[NWAVE];                       /* when each wave started (fm1_ms | 1), 0 free */
} tn;

/* one frame of the stage into the canvas (cv_begin(240, STAGE_H) done by the caller) */
static void tunnel_frame(uint32_t hold)
{
    const uint8_t *pv = cv_live.v;
    int32_t px[12][TP_N], py[12][TP_N];
    uint32_t light[12] = {0}, i, j, elapsed = fm1_ms - tn.last_frame, progress, radius;
    int32_t target = 6553, level = cv_ui_level, cx = 120 + sn(fm1_ms * 13000u, 3), cy = 62 + cs(fm1_ms * 11000u, 2);
    uint32_t mix = pv[CP_MIX], s1 = wave_shape(pv[CP_O1_WAVE]), s2 = wave_shape(pv[CP_O2_WAVE]);
    int32_t gold_n, foot = CV_FOOT_SEMI[pv[CP_O2_FOOT] & 3u] - CV_FOOT_SEMI[pv[CP_O1_FOOT] & 3u];

    if (!tn.started) { tn.speed = 6553; tn.spacing = 384; tn.last_frame = fm1_ms; elapsed = 0; }
    if (elapsed > 100u) elapsed = 100u;
    tn.last_frame = fm1_ms;
    if (cv_ui_kills != tn.kills_seen) {         /* KILL: waves and sparks cut, the travel drops to the drift */
        tn.kills_seen = cv_ui_kills;
        for (i = 0; i < NWAVE; i++) tn.wave[i] = 0;
        for (i = 0; i < NSPARK; i++) spark[i].life = 0;
        tn.speed = 6553;
    }
    while (tn.attacks_seen != cv_ui_attacks) {  /* notes struck: a wave each (four at most; together, one) */
        uint32_t k, last = 0;
        tn.attacks_seen++;
        for (k = 0; k < NWAVE; k++) if (tn.wave[k] && fm1_ms - tn.wave[k] < 30u) last = 1;
        if (last) continue;
        for (k = 0; k < NWAVE && tn.wave[k]; k++) ;
        if (k == NWAVE) { uint32_t o = 0; for (k = 1; k < NWAVE; k++) if (tn.wave[k] < tn.wave[o]) o = k; k = o; }
        tn.wave[k] = fm1_ms | 1u;
    }

    /* travel: two portals a second at C4, x2 an octave (pitch_inc is 2^(p/12): C4's / 194 = 2.0 in Q16) */
    if (level > 300) {
        int32_t p = clampi(cv_ui_pitch8, 24 * 256, 84 * 256);
        target = (int32_t)(pitch_inc(p) / 194u);
    }
    tn.speed += (target - tn.speed) * (int32_t)elapsed / (180 + (int32_t)elapsed);
    tn.travel = (tn.travel + (uint32_t)tn.speed * elapsed / 1000u) & 65535u;
    progress = tn.travel;
    tn.turn += (uint32_t)tn.speed * elapsed * 64u;   /* the sunburst's rays turn with the travel; at rest, nearly still */

    /* the shape (MIX morphs OSC1's into OSC2's), the twist (detune), the spacing (footage apart) */
    for (j = 0; j < TP_N; j++) {
        int32_t ax, ay, bx, by, x, y;
        tunnel_point(s1, j, &ax, &ay);
        tunnel_point(s2, j, &bx, &by);
        x = (ax * (127 - (int32_t)mix) + bx * (int32_t)mix) / 127;
        y = (ay * (127 - (int32_t)mix) + by * (int32_t)mix) / 127;
        if (!tn.started) { tn.contour[j][0] = x; tn.contour[j][1] = y; }
        tn.contour[j][0] += (x - tn.contour[j][0]) / 8;
        tn.contour[j][1] += (y - tn.contour[j][1]) / 8;
    }
    tn.twist += (((int32_t)pv[CP_O2_FINE] - 64) * 0x00C00000 - tn.twist) / 8;
    tn.spacing += ((352 + (foot < 0 ? -foot : foot) * 5) - tn.spacing) / 8;   /* Q8: 1.375 .. 1.52 */
    tn.started = 1;

    /* the waves: a gilt band outward through the portals */
    for (i = 0; i < NWAVE; i++) {
        uint32_t hit = tn.wave[i], age = (fm1_ms | 1u) - hit, gain;
        int32_t front;
        if (!hit) continue;
        if (age >= 650u && !hold) { tn.wave[i] = 0; continue; }
        if (age >= 650u) age = 649u;
        front = ((int32_t)age + 40) * 4 - (int32_t)(progress >> 8);
        gain = hold ? 10u : age < 250u ? 16u : (650u - age) * 16u / 400u;
        for (j = 0; j < 12u; j++) {
            int32_t d = front - (int32_t)j * 256;
            uint32_t g;
            if (d < 0) d = -d;
            if (d >= 320) continue;
            g = d <= 128 ? gain : (320u - (uint32_t)d) * gain / 192u;
            if (g > light[j]) light[j] = g;
        }
    }

    /* the portals: a cutoff of 0 leaves the far eight bronze, wide open none */
    gold_n = 4 + (int32_t)pv[CP_CUTOFF] * 8 / 127;
    radius = 1152u + ((progress * (uint32_t)(tn.spacing - 256) * 9u / 2u) >> 16);   /* (the next portal's size)*/
    for (i = 0; i < 12u; i++, radius = radius * (uint32_t)tn.spacing / 256u) {
        uint32_t angle = (uint32_t)sn(fm1_ms * 9000u, 0x05000000) + i * (uint32_t)tn.twist + progress * (uint32_t)(tn.twist / 65536);
        int32_t r = (int32_t)(radius / 256u), sa = sn(angle, 32767), ca = cs(angle, 32767);
        for (j = 0; j < TP_N; j++) {
            int32_t x = tn.contour[j][0] * r / 1024, y = tn.contour[j][1] * r / 1024;
            px[i][j] = cx + (x * ca - y * sa) / 32768;
            py[i][j] = cy + (x * sa + y * ca) / 32768;
        }
    }
    deco_chevrons(62);
    for (i = 0; i < 12u; i++) {
        int32_t depth = (int32_t)i - (12 - gold_n);   /* > 0: gold; the far ones bronze */
        uint16_t core = depth >= 0 ? C_GOLD : mix565(C_GROUND, C_BRONZE, (uint32_t)clampi(16 + depth * 3, 5, 16));
        uint16_t side = depth >= 0 ? C_BRONZE : mix565(C_GROUND, C_BRONZE, 5u);
        int wide = depth >= 0 && i > 3u;
        if (light[i]) { core = mix565(core, C_GILT, light[i]); side = mix565(side, C_GOLD, light[i] / 2u); }
        for (j = 0; j < TP_N; j++) {
            uint32_t nx = (j + 1u) % TP_N;
            int32_t x0 = px[i][j], y0 = py[i][j], x1 = px[i][nx], y1 = py[i][nx];
            if ((x0 < -2 && x1 < -2) || (x0 > 242 && x1 > 242) || (y0 < -2 && y1 < -2) || (y0 > STAGE_H + 2 && y1 > STAGE_H + 2))
                continue;
            gold_stroke(x0, y0, x1, y1, side, core, wide);
        }
        if (light[i] > 10u && (fm1_ms / 50u + i) % 3u == 0u)   /* sparks thrown off the wave's front */
            spark_add(px[i][(fm1_ms / 50u) % TP_N], py[i][(fm1_ms / 50u) % TP_N], 10u);
    }
    deco_sunburst(cx, cy, tn.turn, pv[CP_RESO], (int)hold);

    /* the echo's sparks: one per frame at a level, fewer as the repeats fade; DELAY THROW a burst */
    {
        static uint32_t throw_was;
        int32_t e = cv_ui_echo;
        if (cv_fx_throw && !throw_was) for (i = 0; i < 10u; i++) spark_add(cx, cy, 24u);
        throw_was = cv_fx_throw;
        if (e > 1500 && (uint32_t)e * 4u > (spark_rnd & 32767u)) spark_add(cx + sn(spark_rnd, 30), cy + cs(spark_rnd, 20), 8u + (uint32_t)e / 2048u);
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
