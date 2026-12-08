/* SPDX-License-Identifier: GPL-3.0-only
 * The hall is Felucca's HALL (firmware/src/fx.c, Copyright (C) 2026 Leo Kuroshita, Hügelton Instruments: its lines,
 * diffusers, Paley matrix, drift and gains) as Meldream carries it in integers at half the rate
 * (starmojo/meldream, firmware/src/mel_fx.c: rv_hall, rv_hall_gains, exp2_neg), reduced to the hall for Chronos. */
/* Chronos: the reverb (specs/voice.md: size, tone, mix), the last effect before the output stage.
 *
 *   in       the voice and its echo, mono; the bass below ~450 Hz halved on the way in (a long tail keeps the low end
 *            clear: the dry stays fat, the hall does not turn to mud)
 *   the hall at 22.05 kHz (every other sample; the tail stops near 10 kHz, as a room's air does): 2 allpass diffusers,
 *            then 8 lines (mutually prime, 21 .. 34 ms) that all feed each other through a Paley conference matrix
 *            (every line the 7 others, +-1, none itself); lines 1 2 4 7 read through slow sines (the resonances drift
 *            instead of ringing), 0 3 5 6 through TONE's low-pass; every line's gain from its length, so all decay alike
 *   SIZE     the decay: RT60 = 0.5 s x 2^(SIZE / 30), 0.5 .. 9.4 s (ChronOS: 75, ~2.8 s)
 *   TONE     the low-pass in the lines: 0 dark, 127 bright
 *   MIX      squared (fine where it is little): the wet up, the dry down; 127 all wet
 * Stereo out: the lines' sums, two ways. A product that feeds back is rounded towards zero, so the tail ends in
 * silence (a loop of floors holds an offset for ever). 25 s after its input fell silent it sleeps. */
#pragma once

static const uint16_t HL_LEN[8] = {467, 509, 547, 593, 631, 673, 709, 743}, HL_AP[2] = {131, 307};
#define HL_MEM 5310u                            /* the lines and the diffusers, end to end (10.6 kB) */
static int16_t hl_mem[HL_MEM] __attribute__((section(".pool")));
typedef struct { uint16_t o, n, i; } hll_t;     /* a line in hl_mem: where, how long, where it writes next */
static hll_t hll[10];
static int32_t hl_lp[8], hl_hp, hl_x, hl_ol, hl_or, hl_gsize = -1;
static int16_t hl_g[8];                         /* the lines' gains (Q14) for SIZE */
static uint32_t hl_drift[8];                    /* lines 1 2 4 7: how far short of their end they read, 1/256 samples */
static uint32_t hl_ph, hl_dn, hl_odd, hl_active;
static volatile uint32_t cv_ui_hall;            /* (ISR -> screen) the hall's level this block, peak */

static inline int32_t tz(int32_t m, uint32_t sh) { return (m + ((m >> 31) & ((1 << sh) - 1))) >> sh; }   /* towards 0 */
static inline int32_t hl_tap(const hll_t *l, uint32_t k)   /* written k samples ago, 1 .. n */
{
    return hl_mem[l->o + (l->i >= k ? l->i - k : l->i + l->n - k)];
}
static inline int32_t hl_tapf(const hll_t *l, uint32_t k8)   /* k8 / 256 samples ago, between two */
{
    int32_t a = hl_tap(l, k8 >> 8), b = hl_tap(l, (k8 >> 8) + 1u);
    return a + (((b - a) * (int32_t)(k8 & 255u)) >> 8);
}
static inline int32_t hl_end(const hll_t *l) { return hl_mem[l->o + l->i]; }   /* written n samples ago: the
                                                 * next to be overwritten */
static inline void hl_push(hll_t *l, int32_t x)
{
    hl_mem[l->o + l->i] = (int16_t)(x > 32767 ? 32767 : x < -32768 ? -32768 : x);
    if (++l->i >= l->n) l->i = 0;
}
static inline int32_t hl_ap(hll_t *l, int32_t z, int32_t x, int32_t g)   /* an allpass, z its line's end, g Q15 */
{
    int32_t v = x - tz(z * g, 15);
    hl_push(l, v);
    return z + tz(v * g, 15);
}
static void hl_init(void)                       /* the lines laid out, all silent */
{
    uint32_t k, o = 0;
    for (k = 0; k < 10u; k++) {
        hll[k].o = (uint16_t)o;
        hll[k].n = k < 8u ? HL_LEN[k] : HL_AP[k - 8u];
        hll[k].i = 0;
        o += hll[k].n;
    }
    for (k = 0; k < HL_MEM; k++) hl_mem[k] = 0;
    for (k = 0; k < 8u; k++) hl_lp[k] = 0;
    hl_hp = hl_x = hl_ol = hl_or = 0;
    hl_dn = 0;
}
static uint32_t exp2_neg(uint32_t x)            /* 2^-x, x Q16 (0 .. 16): Q15 (Felucca's: 2^u by a cubic) */
{
    uint32_t i = x >> 16, u = 32768u - ((x & 0xFFFFu) >> 1), p = 2579u;
    p = ((p * u) >> 15) + 7409u;
    p = ((p * u) >> 15) + 22780u;
    p = ((p * u) >> 15) + 32768u;
    return i < 15u ? p >> (i + 1u) : 0u;
}
static void hl_gains(int32_t s)                 /* SIZE s (0 .. 127): RT60 = 0.5 s x 2^(s / 30); a line of D samples
                                                 * loses 60 dB in RT60 x 22050 / D passes; at most 0.99, over sqrt(7) */
{
    uint32_t q = exp2_neg((uint32_t)s * 65536u / 30u), k, g;
    for (k = 0; k < 8u; k++) {
        g = exp2_neg((HL_LEN[k] * 59u * q) >> 15);
        hl_g[k] = (int16_t)(((g > 32440u ? 32440u : g) * 6193u) >> 15);
    }
}
static uint32_t hl_rt60_ms(uint32_t s)          /* (the screen) SIZE's RT60, ms: 500 x 2^(s / 30) */
{
    return 500u * 32768u / exp2_neg(s * 65536u / 30u);
}

/* one step (half rate): x in, the left and right out */
static void hl_step(int32_t x, int32_t kd, int32_t *ol, int32_t *or_)
{
    int32_t y[8], t, p0, p1, p2, p3, p4, p5, p6;
    uint32_t k;
    x = hl_ap(&hll[8], hl_end(&hll[8]), x, 22938);   /* the diffusers: 0.7, 0.625 */
    x = hl_ap(&hll[9], hl_end(&hll[9]), x, 20480);
    hl_ph += 72944u;                            /* (0.37 Hz, 0.74 on the odd lines) */
    if (!(hl_dn++ & 31u))                       /* every 32 steps (1.5 ms; the first one too): the drift is slow,
                                                 * its sines need not run each step */
        for (k = 1; k < 8u; k++)
            if (!((0x69u >> k) & 1u))
                hl_drift[k] = ((HL_LEN[k] - 10u) << 8) + (uint32_t)((sine(hl_ph * (1u + (k & 1u)) + k * 0x2C000000u) * 8) >> 7);
    for (k = 0; k < 8u; k++) {
        int32_t e, g = hl_g[k];
        if ((0x69u >> k) & 1u) {                /* 0 3 5 6: TONE's low-pass at the line's end */
            e = hl_end(&hll[k]);
            hl_lp[k] += tz((e - hl_lp[k]) * kd, 15);
            e = hl_lp[k];
        } else                                  /* 1 2 4 7: read 2 .. 18 samples short of its end, drifting */
            e = hl_tapf(&hll[k], hl_drift[k]);
        y[k] = e > 15 || e < -15 ? (e * g + 8192) >> 14 : tz(e * g, 14);   /* (loud: to the nearest, the tail
                                                 * decays as it should; quiet: towards zero, it ends in silence) */
    }
    *ol = y[0] + y[3] + y[4] - y[7];
    *or_ = y[1] + y[2] + y[5] + y[6];
    /* the matrix: C = [0 1; -1 Q], Q (7 x 7) the quadratic character mod 7 (+1 at distances 1 2 4, -1 at 3 5 6) */
    t = y[1] + y[2] + y[3] + y[4] + y[5] + y[6] + y[7];
    p0 = y[2] + y[3] + y[5], p1 = y[3] + y[4] + y[6], p2 = y[4] + y[5] + y[7], p3 = y[5] + y[6] + y[1];
    p4 = y[6] + y[7] + y[2], p5 = y[7] + y[1] + y[3], p6 = y[1] + y[2] + y[4];
    y[0] += t;
    hl_push(&hll[0], t + x);                    /* (+ the input: signs spread over the rows) */
    hl_push(&hll[1], 2 * p0 + y[1] - y[0] + x);
    hl_push(&hll[2], 2 * p1 + y[2] - y[0] + x);
    hl_push(&hll[3], 2 * p2 + y[3] - y[0] + x);
    hl_push(&hll[4], 2 * p3 + y[4] - y[0] + x);
    hl_push(&hll[5], 2 * p4 + y[5] - y[0] + x);
    hl_push(&hll[6], 2 * p5 + y[6] - y[0] + x);
    hl_push(&hll[7], 2 * p6 + y[7] - y[0] - x);
}

/* the hall on out (stereo), n frames */
static void fx_hall(int32_t *out, uint32_t n)
{
    const uint8_t *pv = cv_p->v;
    int32_t m = pv[CP_REV_MIX], mixq = m * m * 32767 / 16129, dry = 32767 - mixq, wetk = mixq >> 4;
    int32_t kd = 32767 - (127 - (int32_t)pv[CP_REV_TONE]) * 180, pk = 0;
    uint32_t i;
    if (!hll[0].n) hl_init();
    if (hl_gsize != pv[CP_REV_SIZE]) { hl_gsize = pv[CP_REV_SIZE]; hl_gains(hl_gsize); }
    if (!mixq) { hl_active = 0; cv_ui_hall = 0; return; }   /* (off: its tail stops; it starts silent again) */
    for (i = 0; i < n; i++) {
        int32_t l = out[2u * i], r = out[2u * i + 1u], in, wl, wr, y;
        in = tz(l + r, 1u);
        hl_hp += tz((in - hl_hp) * 1059, 14u);  /* (450 Hz) */
        in = tz(in - tz(hl_hp, 1u), 1u);        /* the bass halved, then the whole halved */
        if (in) hl_active = 25u * FS;
        else if (hl_active) hl_active--;
        if (!hl_active) { hl_ol = hl_or = 0; continue; }   /* (asleep: the input has been silent 25 s) */
        if ((hl_odd ^= 1u) != 0u) {             /* every other sample: the two in, one step, the half way out */
            hl_step((hl_x + in) >> 1, kd, &wl, &wr);
            y = wl, wl = tz(hl_ol + wl, 1u), hl_ol = y;
            y = wr, wr = tz(hl_or + wr, 1u), hl_or = y;
        } else {
            hl_x = in;
            wl = hl_ol;
            wr = hl_or;
        }
        out[2u * i] = tz(tz(l, 1u) * (dry >> 1), 13u) + tz(wl * wetk * 3, 12u);   /* (wet x 1.5: all wet as loud as dry) */
        out[2u * i + 1u] = tz(tz(r, 1u) * (dry >> 1), 13u) + tz(wr * wetk * 3, 12u);
        y = wl < 0 ? -wl : wl;
        if (y > pk) pk = y;
    }
    cv_ui_hall = (uint32_t)pk;
}
