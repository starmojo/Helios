/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 zvenson (OberVave, firmware/src/obv_dsp.h v3.8); taken for Helios without the unused svf_lp(),
 * and changed there: the ladder's gains, the drive curve, the 8-tap BLEP, the filters' precision, the sine's
 * table */
/* OberVave DSP building blocks, all fixed point (no FPU, no 64-bit division on the chip).
 * Oscillators: naive saw / pulse with band-limited step corrections applied as discontinuity events, four samples
 * late (Helios, 2026-12-14; OberVave's 2-point polyBLEP, one sample late, aliased -28 dB on a saw at C7: an 8-tap
 * table, docs/research/hifi-voice.md 2.2): a jump of height H at fraction t before the current sample (t = 0..32767 ~
 * 0..1 sample) adds H x BLEP8(j + t) to the samples j = -4..3 around it. A natural wrap and a hard-sync reset are the
 * same event, so one piece of code serves both. SINE and TRI keep OberVave's 2-point corrections (their corners and
 * a reset's jump), on the two newest samples. */
#pragma once
#include "helios_tables.h"

static inline int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

/* tanh(x / 32768) * 32767, interpolated (unity slope at 0): x = +-32768 -> 0.76 full scale, +-65536 -> 0.96 */
static inline __attribute__((always_inline)) int32_t softclip(int32_t x)
{
    int32_t a = x < 0 ? -x : x, i = a >> 8, y;
    if (i >= 256)
        y = TANH_Q15[256];
    else
        y = TANH_Q15[i] + (((TANH_Q15[i + 1] - TANH_Q15[i]) * (a & 255)) >> 8);
    return x < 0 ? -y : y;
}

/* a soft knee: linear to +-32768, tanh above, +-65535 at most: the rails of the mixer and the filter (nothing in a
 * voice clips hard; the originals' op-amps round off too) */
static inline __attribute__((always_inline)) int32_t sat_knee(int32_t x)
{
    int32_t a = x < 0 ? -x : x;
    if (a <= 32768) return x;
    a = 32768 + softclip(a - 32768);
    return x < 0 ? -a : a;
}

/* ---- the drive stage's curve with first-order antiderivative anti-aliasing (Parker, Zavalishin, Le Bivic, DAFx-16;
 * docs/research/nonlinear-interaction.md): the output is the mean of tanh between this input and the last,
 * (F(u) - F(u0)) / (u - u0) with F = log cosh, so a hard drive aliases ~10 dB less for ~20 instructions. Q15 in and
 * out like softclip; past the table (|u| = 2) tanh stays at tanh(2), so F grows on at that slope */
typedef struct { int32_t u0, f0; } adaa_t;

static inline __attribute__((always_inline)) int32_t logcosh_q15(int32_t u)
{
    int32_t a = u < 0 ? -u : u, i = a >> 8;
    if (i >= 256) return LOGCOSH_Q15[256] + ((((a - 65536) >> 4) * TANH_Q15[256]) >> 11);
    return LOGCOSH_Q15[i] + (((LOGCOSH_Q15[i + 1] - LOGCOSH_Q15[i]) * (a & 255)) >> 8);
}

static inline __attribute__((always_inline)) int32_t tanh_adaa(adaa_t *s, int32_t u)
{
    int32_t f = logcosh_q15(u), d = u - s->u0, df = f - s->f0, y;
    if (d > 64 || d < -64) {                    /* (32-bit division only: |df| <= |d| as |tanh| <= 1, so with |d| under
                                                 * 2^16 the shifted df fits) */
        while (d >= 65536 || d <= -65536) { d >>= 1; df >>= 1; }
        y = clampi((df * 32768) / d, -32767, 32767);
    } else y = softclip((u + s->u0) >> 1);      /* (nearly still: tanh at the midpoint) */
    s->u0 = u;
    s->f0 = f;
    return y;
}

/* tanh(x / 65536) * 65534: the ladder's loop */
static inline __attribute__((always_inline)) int32_t sat_tanh(int32_t x) { return softclip(x >> 1) * 2; }   /* (* 2: a shift of a negative is undefined in C) */

static inline uint32_t xorshift(uint32_t *st)
{
    uint32_t s = *st;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    *st = s;
    return s;
}

/* Q8 semitones (0 = MIDI 0, 8.18 Hz) -> phase step per frame; 12 octave values x 256 fine steps */
static inline uint32_t pitch_inc(int32_t p)
{
    uint32_t n, o;
    p = clampi(p, 0, 131 * 256 + 255);
    n = (uint32_t)p >> 8;
    o = n / 12u;
    return (uint32_t)(((uint64_t)INC_C9[n - o * 12u] * FINE_Q16[p & 255]) >> (26u - o));
}

/* ---- oscillators */
#define OSC_LATE 4u                             /* the output is this many samples after the phase */
typedef struct {
    uint32_t ph;                                /* phase, wraps */
    uint32_t n;                                 /* the sample count: the ring's place */
    int32_t r[8];                               /* the samples n-4 .. n+3 (& 7): the wave and its corrections so far;
                                                 * n-4's is complete and goes out */
} osc_t;

static int32_t sine(uint32_t ph)                /* a full cycle over 2^32 -> -32767..32767: the table, read between its
                                                 * steps (harmonics at -106 dB; OberVave's refined parabola, which this
                                                 * replaced, -62 dB: docs/research/hifi-voice.md 2.5) */
{
    uint32_t i = ph >> 22;
    int32_t a = SINE_Q15[i];
    return a + (((SINE_Q15[i + 1u] - a) * (int32_t)((ph >> 6) & 0xFFFFu)) >> 16);
}

#define OSC_SINE 4u
#define OSC_TRI 5u
#define OSC_SAW 1u
#define OSC_PLS 2u
#define PW_CENTER ((64u << 25) + (1u << 24))    /* WIDTH 64 (50 %): pure SAW / SINE / TRI; pw == 0 also stays pure */

/* Signed shape deviation from center WIDTH 64 (-31999 .. +31488; 0 at WIDTH 64 or pw == 0) */
static inline __attribute__((always_inline)) int32_t osc_shape(uint32_t pw)
{
    return pw ? (int32_t)(pw >> 16) - (int32_t)(PW_CENTER >> 16) : 0;
}

static inline __attribute__((always_inline)) int32_t osc_naive(uint32_t ph, uint32_t pw, uint32_t wave)   /* -98304 .. 98303 */
{
    int32_t v = 0, s = osc_shape(pw);
    if (wave == OSC_SINE) {
        if (!s) return sine(ph);
        if (s > 0) {                            /* self-PM toward a warm band-limited saw (odd function: zero DC) */
            int32_t m = (s * sine(ph)) >> 15;
            return sine(ph + (uint32_t)(m * 49152));
        } else {                                /* 2nd-harmonic PM toward a hollow reed / bell (odd: zero DC) */
            int32_t m = ((-s) * sine(ph << 1)) >> 15;
            return sine(ph + (uint32_t)(m * 49152));
        }
    }
    if (wave == OSC_TRI) {
        int32_t x = (int32_t)(ph - 0x40000000u) >> 15;
        int32_t tri = 32768 - (x < 0 ? -x : x);
        if (!s) return tri;
        {                                       /* smooth Buchla-style sine wavefolder: symmetric (+), asymmetric (-) */
            int32_t m = s < 0 ? -s : s;
            int32_t g = 32768 + m * 3;          /* x1 .. x3.93 (2 full folds at the ends) */
            int32_t f;
            if (s > 0) f = sine((uint32_t)(tri * g));
            else {
                uint32_t b = (uint32_t)m << 14; /* phase bias up to pi/4: adds even harmonics */
                f = sine((uint32_t)(tri * g) + b) - (sine(b) >> 1);
                f = clampi(f, -32767, 32767);
            }
            if (m < 8192) f = tri + (((f - tri) * m) >> 13);   /* seamless transition from pure TRI near center */
            return f;
        }
    }
    if (wave == OSC_SAW && s) {                 /* WIDTH != 64 on SAW: band-limited double-saw (+) or hollow morph (-) */
        int32_t m = s < 0 ? -s : s, mix1 = 32768 - (m >> 2), mix2 = s > 0 ? m : -m;
        uint32_t off = (uint32_t)m << 16;
        int32_t a = (int32_t)(ph >> 16) - 32768, b = (int32_t)((ph + off) >> 16) - 32768;
        return (int32_t)(((int64_t)a * mix1 + (int64_t)b * mix2) >> 15);
    }
    if (wave & OSC_SAW)
        v = (int32_t)(ph >> 16) - 32768;
    if (wave & OSC_PLS)                         /* saw(ph) - saw(ph + pw): a pulse with mean 0 */
        v += (int32_t)(ph >> 16) - (int32_t)((ph + pw) >> 16);
    return v;
}

/* a jump of H (any size up to +-200000) at t (0..32767; past it, 32767) before sample n: the 8-tap table, read between
 * its phases */
static inline __attribute__((always_inline)) void osc_blep(osc_t *o, int32_t h, int32_t t)
{
    const int16_t *a, *b;
    uint32_t j;
    int32_t f;
    t = clampi(t, 0, 32767);
    a = BLEP8 + 8 * (t >> 9);
    b = a + 8;
    f = t & 511;
    for (j = 0; j < 8u; j++) {
        int32_t v = a[j] + (((b[j] - a[j]) * f) >> 9);
        o->r[(o->n + j - 4u) & 7u] += (int32_t)(((int64_t)h * v) >> 15);
    }
}

/* the 2-point event (SINE, TRI): a jump of H at t (0..32767) before the current sample */
static inline __attribute__((always_inline)) void osc_event(int32_t *prev, int32_t *cur, int32_t h, int32_t t)
{
    int32_t u = 32767 - t, h16 = h >> 4;
    *prev += (h16 * ((t * t) >> 15)) >> 12;   /* H/2 * t^2: h16 = H/16, t^2 in Q15, so >> 12 */
    *cur -= (h16 * ((u * u) >> 15)) >> 12;
}

/* Integrated BLEP for a change in slope (Q15 units/sample). */
static inline void osc_corner(int32_t *out, int32_t *cur, int32_t delta, uint32_t t)
{
    int32_t a = (int32_t)(t > 32767u ? 32767u : t), b = 32768 - a;
    delta /= 6;
    *out += (delta * ((((a * a) >> 15) * a) >> 15)) >> 15;
    *cur += (delta * ((((b * b) >> 15) * b) >> 15)) >> 15;
}

/* At most one triangle corner per segment (inc < half a cycle). */
static inline void tri_segment(int32_t *out, int32_t *cur, uint32_t start, uint32_t end, uint32_t d, uint32_t after)
{
    uint32_t corner = ((start + 0x40000000u) & 0x80000000u) + 0x40000000u;
    if (corner - start <= end - start)
        osc_corner(out, cur, (corner >> 31 ? 2 : -2) * (int32_t)d, (end - corner) / d + after);
}

/* one sample: advance by inc (d = inc >> 15, hw = the height of a wrap of ph: -65536 per saw component,
 * both precomputed per block), return the output OSC_LATE samples on. reset_t >= 0: a hard-sync reset to phase 0
 * happened reset_t before the current sample (0..32767 = 0..1 sample). Inlined by force: it is the inner loop. */
static inline __attribute__((always_inline)) int32_t osc_step(osc_t *o, uint32_t inc, uint32_t d, uint32_t pw,
                                                              uint32_t wave, int32_t hw, int32_t reset_t)
{
    uint32_t old = o->ph, ph = old + inc, n = o->n;
    int32_t cur, *prev = &o->r[(n - 1u) & 7u], out, s = osc_shape(pw);
    if (wave >= OSC_SINE && d) {
        uint32_t t = reset_t < 0 ? 0u : (uint32_t)reset_t;
        uint32_t at = ph - d * t;
        if (reset_t >= 0) ph = d * t;
        cur = osc_naive(ph, pw, wave);
        if (wave == OSC_TRI && !s) tri_segment(prev, &cur, old, at, d, t);
        if (reset_t >= 0) {
            osc_event(prev, &cur, osc_naive(0, pw, wave) - osc_naive(at, pw, wave), reset_t);
            if (wave == OSC_TRI && !s) {
                if ((at + 0x40000000u) >> 31) osc_corner(prev, &cur, 2 * (int32_t)d, t);
                tri_segment(prev, &cur, 0, ph, d, 0);
            } else if (wave == OSC_SINE && !s) {
                int32_t slope = (int32_t)d * 201 / 128;  /* pi/2 */
                osc_corner(prev, &cur, (int32_t)(((int64_t)slope * (32767 - sine(at + 0x40000000u))) >> 15), t);
            }
        }
        o->r[n & 7u] += cur;
    } else if (wave == OSC_SAW && s && d) {     /* shaped SAW: two 8-tap BLEP saws at phase offset off */
        int32_t m = s < 0 ? -s : s, h1 = -2 * (32768 - (m >> 2)), h2 = s > 0 ? -2 * m : 2 * m;
        uint32_t off = (uint32_t)m << 16;
        if (reset_t < 0) {
            o->r[n & 7u] += osc_naive(ph, pw, wave);
            if (ph < inc) osc_blep(o, h1, (int32_t)(ph / d));
            if (ph + off < inc) osc_blep(o, h2, (int32_t)((ph + off) / d));
        } else {
            uint32_t at = ph - d * (uint32_t)reset_t;
            ph = d * (uint32_t)reset_t;
            o->r[n & 7u] += osc_naive(ph, pw, wave);
            if (at < old) osc_blep(o, h1, (int32_t)(at / d) + reset_t);
            if (at + off < old + off) osc_blep(o, h2, (int32_t)((at + off) / d) + reset_t);
            osc_blep(o, osc_naive(0, pw, wave) - osc_naive(at, pw, wave), reset_t);
        }
    } else if (reset_t < 0 || !d) {
        o->r[n & 7u] += osc_naive(ph, pw, wave);
        if (ph < inc && d && hw)                /* wrapped: the saw(s) drop */
            osc_blep(o, hw, (int32_t)(ph / d));
        if ((wave & OSC_PLS) && ph + pw < inc && d)   /* the subtracted saw wraps: the pulse rises */
            osc_blep(o, 65536, (int32_t)((ph + pw) / d));
    } else {
        uint32_t at = ph - d * (uint32_t)reset_t;   /* the phase at the reset instant */
        ph = d * (uint32_t)reset_t;             /* reset, then reset_t on */
        o->r[n & 7u] += osc_naive(ph, pw, wave);
        if (at < old && hw)                     /* ph wrapped on the way to the reset */
            osc_blep(o, hw, (int32_t)(at / d) + reset_t);
        if ((wave & OSC_PLS) && at + pw < old + pw)   /* ph + pw wrapped on the way to the reset */
            osc_blep(o, 65536, (int32_t)((at + pw) / d) + reset_t);
        osc_blep(o, osc_naive(0, pw, wave) - osc_naive(at, pw, wave), reset_t);
    }
    o->ph = ph;
    out = o->r[(n - OSC_LATE) & 7u];
    o->r[(n - OSC_LATE) & 7u] = 0;              /* (it becomes n + 4) */
    o->n = n + 1u;
    return out;
}

/* ---- the filters' arithmetic (Helios, 2026-12-14: docs/research/hifi-voice.md 2.1). Coefficients in Q24 from Q24
 * tables, states with 8 bits more than the signal, products in 64 bits: in Q12 (OberVave's) a cutoff under ~100 Hz
 * stepped by a semitone or more and sat low (-295 cents at 50 Hz), the ladder's G^2..G^4 truncated (to 0 under
 * 0.25 / 0.7 / 1.5 kHz) and the low notes' response was off by tens of dB, and a tail's states stuck up to 1256 LSB
 * off 0. Now the cutoff is within a cent and a tail ends within a few LSB. */
static inline int32_t cut_g24(const uint32_t *tab, int32_t cut)   /* a Q24 table at cut (Q8 semitones, 0 .. 136),
                                                                     * between steps */
{
    int32_t i, g;
    cut = clampi(cut, 0, 136 << 8);
    i = cut >> 8;
    g = (int32_t)tab[i];
    if (i < 136) g += (int32_t)((((int64_t)tab[i + 1] - g) * (cut & 255)) >> 8);
    return g;
}

static inline int32_t recip24(uint32_t den16)   /* 1 / x in Q24, x in Q16 (1 .. ~64): two 32-bit divisions */
{
    uint32_t q = 0x80000000u / den16, r = 0x80000000u - q * den16;
    return (int32_t)((q << 9) + (r << 9) / den16);
}

/* ---- trapezoidal state-variable filter (A. Simper): a1 a2 Q24, a3 Q30 (g^2: tiny at a low cutoff), states x 256 */
typedef struct { int32_t a1, a2, a3, k; } svf_coef_t;
typedef struct { int32_t ic1, ic2; } svf_state_t;

/* cut: Q8 semitones (0..136 << 8); k: damping Q12 (2.0 = 8192; ~0 self-oscillates) */
static inline void svf_coef(svf_coef_t *c, int32_t cut, int32_t k)
{
    int32_t g = cut_g24(SVF_G24, cut);
    int32_t den = 65536 + (int32_t)(((int64_t)g * (g + (k << 12))) >> 32);   /* 1 + g (g + k), Q16 */
    if (den < 1024) den = 1024;
    c->a1 = recip24((uint32_t)den);
    c->a2 = (int32_t)(((int64_t)c->a1 * g) >> 24);
    c->a3 = (int32_t)(((int64_t)c->a2 * g) >> 18);
    c->k = k;
}

/* one sample; *lp, *bp, *hp out. The band-pass state passes a soft saturation: resonance stays warm and bounded
 * (self-oscillation settles instead of running away). Signals within +-150000 */
static inline __attribute__((always_inline)) void svf_step(const svf_coef_t *c, svf_state_t *s, int32_t in, int32_t *lp, int32_t *bp, int32_t *hp)
{
    int32_t x = in * 256, v3 = x - s->ic2;
    int32_t v1 = (int32_t)(((int64_t)c->a1 * s->ic1 + (int64_t)c->a2 * v3) >> 24);
    int32_t v2 = s->ic2 + (int32_t)(((int64_t)c->a2 * s->ic1) >> 24) + (int32_t)(((int64_t)c->a3 * v3) >> 30);
    int32_t n1 = 2 * v1 - s->ic1;
    s->ic1 = (uint32_t)(n1 + (24576 << 8)) < (49152u << 8) ? n1 : softclip(n1 >> 9) * 512;   /* linear below +-0.75, then soft */
    s->ic2 = 2 * v2 - s->ic2;
    *lp = (v2 + 128) >> 8;
    *bp = (v1 + 128) >> 8;
    *hp = (x - (int32_t)(((int64_t)c->k * v1) >> 12) - v2 + 128) >> 8;
}

/* ---- the 24 dB ladder: four trapezoidal one-poles with the resonance fed back around all four (as the CEM3320 of the
 * later eight-voices), a tanh in the loop so the resonance compresses and self-oscillation stays round. The feedback
 * is solved for the linear loop (zero delay), the tanh then sits on the first stage's input: the usual cheap and
 * stable approximation. Helios, 2026-12-10 (the author missed the peak and the self-oscillation): the input goes
 * into the loop lower as the resonance rises (1 - k/8: half at k = 4) and the output comes up by (1 + k/4) over
 * that, so the bass stays (as with OberVave's input gain 1 + k/2, which this replaces) while a loud input no longer
 * fills the tanh and drowns the resonance: at full input the ringing at the cutoff stands ~20 dB higher than with
 * 1 + k/2 in, and past k ~4.4 the filter sings over a full-level chord (scratchpad simulation, tests/reso_check.py
 * on the voice). At k = 0 nothing changes. */
typedef struct { int32_t G, G2, G3, G4, k, inv, gin, out; } lad_coef_t;   /* G.. inv Q24, k Q10 (4.0 = 4096 self-oscillates),
                                                 * gin Q12, out Q10 */
typedef struct { int32_t s[4]; } lad_state_t;   /* x 256 */

static inline void lad_coef(lad_coef_t *c, int32_t cut, int32_t k10)
{
    int32_t G = cut_g24(LAD_G24, cut);
    c->G = G;
    c->G2 = (int32_t)(((int64_t)G * G) >> 24);
    c->G3 = (int32_t)(((int64_t)c->G2 * G) >> 24);
    c->G4 = (int32_t)(((int64_t)c->G3 * G) >> 24);
    c->k = k10;
    c->inv = recip24((uint32_t)(65536 + ((k10 * (c->G4 >> 8)) >> 10)));   /* 1 / (1 + k G^4) */
    c->gin = 4096 - (k10 >> 1);                /* 1 - k/8 into the loop, */
    c->out = (int32_t)(((uint32_t)(4096 + k10) << 10) / (uint32_t)c->gin);   /* (1 + k/4) / that out: the bass stays */
}

/* one pole's step from u (x 256) on state st: the pole's output, x 256 */
#define LAD_POLE(u, st) (v = (int32_t)(((int64_t)((u) - (st)) * G) >> 24), y = v + (st), (st) = y + v, y)

/* Gentle per-stage transistor saturation (linear inside -20480 .. +16384 so quiet/linear cutoff accuracy and silent
 * tails stay exact; adds slight even-order warmth to hot driven and resonant peaks, filtered by poles 3 and 4) */
static inline __attribute__((always_inline)) int32_t lad_stage_sat(int32_t y256)
{
    int32_t y = y256 >> 8;
    if (y > 16384) return (16384 + (softclip((y - 16384) >> 1) << 1)) << 8;
    if (y < -20480) return (-20480 - (softclip((-y - 20480) >> 1) << 1)) << 8;
    return y256;
}

static inline __attribute__((always_inline)) int32_t lad_step(const lad_coef_t *c, lad_state_t *s, int32_t in)
{
    int32_t G = c->G, *st = s->s, v, y, u;
    int32_t S1 = st[0] - (int32_t)(((int64_t)G * st[0]) >> 24), S2 = st[1] - (int32_t)(((int64_t)G * st[1]) >> 24);
    int32_t S3 = st[2] - (int32_t)(((int64_t)G * st[2]) >> 24), S4 = st[3] - (int32_t)(((int64_t)G * st[3]) >> 24);
    int32_t x = (in * c->gin) >> 12;
    int32_t acc = (int32_t)(((int64_t)c->G3 * S1 + (int64_t)c->G2 * S2 + (int64_t)G * S3) >> 24) + S4;
    int32_t y4 = (int32_t)(((int64_t)((int32_t)(((int64_t)c->G4 * x) >> 16) + acc) * c->inv) >> 24);   /* the loop's
                                                 * output, linear, x 256 */
    u = sat_tanh(x - (int32_t)(((int64_t)c->k * clampi(y4, -131072 * 256, 131071 * 256)) >> 18));
    y = LAD_POLE(u * 256, st[0]);
    y = lad_stage_sat(LAD_POLE(y, st[1]));
    y = LAD_POLE(y, st[2]);
    y = LAD_POLE(y, st[3]);
    return (int32_t)(((int64_t)y * c->out) >> 18);   /* (x 256 and out Q10 off) */
}

/* 18 dB/oct 3-pole asymmetric diode filter (MS-20 / TB-303 inspired): taps pole 3 for an 18 dB slope, drives the
 * input hotter and clips the feedback asymmetrically (harder on positive peaks, softer on negative) so it bites and
 * screams differently from the smooth 24 dB ladder. Zero-delay loop uses c->k / c->inv directly for exact stability. */
static inline __attribute__((always_inline)) int32_t lad_diode_step(const lad_coef_t *c, lad_state_t *s, int32_t in)
{
    int32_t G = c->G, *st = s->s, v, y, y3, u, fb;
    int32_t S1 = st[0] - (int32_t)(((int64_t)G * st[0]) >> 24), S2 = st[1] - (int32_t)(((int64_t)G * st[1]) >> 24);
    int32_t S3 = st[2] - (int32_t)(((int64_t)G * st[2]) >> 24), S4 = st[3] - (int32_t)(((int64_t)G * st[3]) >> 24);
    int32_t x = (in * c->gin) >> 12;
    int32_t acc = (int32_t)(((int64_t)c->G3 * S1 + (int64_t)c->G2 * S2 + (int64_t)G * S3) >> 24) + S4;
    int32_t y4 = (int32_t)(((int64_t)((int32_t)(((int64_t)c->G4 * x) >> 16) + acc) * c->inv) >> 24);
    fb = (int32_t)(((int64_t)c->k * clampi(y4, -131072 * 256, 131071 * 256)) >> 18);
    fb = fb > 0 ? softclip(fb) : sat_tanh(fb);  /* asymmetric diode clip in feedback */
    u = sat_tanh(x + (x >> 1) - fb);
    y = LAD_POLE(u * 256, st[0]);
    y = lad_stage_sat(LAD_POLE(y, st[1]));
    y3 = LAD_POLE(y, st[2]);
    (void)LAD_POLE(y3, st[3]);                  /* 4th pole kept running for the feedback loop */
    return (int32_t)(((int64_t)y3 * c->out) >> 18);   /* 3-pole (18 dB/oct) tap */
}
