/* SPDX-License-Identifier: GPL-3.0-only
 * The chorus is OberVave's (Copyright (C) 2026 zvenson, firmware/src/obv_fx.h v3.8: two taps a quarter turn apart on
 * one line around 12 ms, a triangle sweep, Hermite reads); the phaser is Terracotta's (starmojo/Terracotta,
 * firmware/src/perform.c: four first-order all-pass stages a side, PH_A, the right side a quarter of the sweep behind,
 * (dry + all-passed) / 2), both reduced for Helios. */
/* Helios: chorus, phaser and tremolo, after the voice and before the echo (specs/voice.md). They make the mono voice
 * stereo.
 *
 *   CHORUS   RATE 0.1 .. 5.9 Hz; DEPTH (+-0.8 .. +-5.7 ms); MIX the wet's share (0 .. a half on top of the dry)
 *   PHASER   RATE (the LFO's scale, 0.05 .. 30 Hz); DEPTH the sweep's width (a third of 150 Hz .. 4.8 kHz up to all
 *            of it); FDBK the feedback (0 .. 0.47); MIX the blend (dry .. (dry + all-passed) / 2)
 *
 *   TREMOLO  RATE 0.5 .. 20 Hz; DEPTH how far the level dips (to silence at 127); SHAPE SINE, SQR (a soft square),
 *            SAW (falls, then back up: a chop); SPREAD the right side's phase: 0 with the left (a tremolo), 127 against
 *            it (an auto-pan). REC held, when REC is set to the tremolo, dips by cv_trm_thr instead (DEPTH stays)
 *
 * DEPTH or MIX 0: nothing runs (bit for bit the dry voice). A mix glides (~6 ms); from 0 the state starts from rest. */
#pragma once

#define CHO_N 1024u                             /* the chorus's line: 23 ms */
#define PH_ST 4u                                /* all-pass stages a side: two notches */
static int16_t cho_mem[CHO_N] __attribute__((section(".pool")));
static line_t cho = {cho_mem, CHO_N, 0};
static uint32_t cho_ph, ph_ph;                  /* the sweeps' phases (the screen reads them) */
static int32_t cho_w, ph_w;                     /* the wet shares now, Q15 */
static int32_t ph_x[2][PH_ST], ph_y[2][PH_ST], ph_fb[2];

/* the stages' coefficient a (Q14) for a break of 150 Hz * 2^(5 i / 32): a = (g - 1) / (g + 1), g = tan(pi f / fs) */
static const int16_t PH_A[33] = {
    -16038, -15998, -15955, -15906, -15853, -15793, -15727, -15653, -15572, -15481, -15381, -15270, -15147, -15012,
    -14862, -14696, -14514, -14313, -14092, -13849, -13582, -13290, -12970, -12621, -12240, -11825, -11375, -10886,
    -10356, -9784, -9166, -8500, -7783,
};

static inline int32_t tri_q(uint32_t ph)        /* a triangle -2048..2047 */
{
    int32_t t = (int32_t)(ph >> 19);
    return t < 4096 ? t - 2048 : 6143 - t;
}
/* 4-point Hermite for a tap that is always moving: no treble loss between the samples (the line a power of two: the
 * reads wrap by a mask) */
static inline __attribute__((always_inline)) int32_t cho_read_h(int32_t back_q16)
{
    uint32_t i = cho.w + CHO_N - ((uint32_t)back_q16 >> 16), m = CHO_N - 1u;
    int32_t f = (back_q16 >> 8) & 255, p0 = cho_mem[(i + 1u) & m], p1 = cho_mem[i & m], p2 = cho_mem[(i - 1u) & m];
    int32_t p3 = cho_mem[(i - 2u) & m];
    int32_t c1 = (p2 - p0) >> 1, c2 = p0 - ((5 * p1) >> 1) + 2 * p2 - (p3 >> 1), c3 = ((p3 - p0) >> 1) + ((3 * (p1 - p2)) >> 1);
    return p1 + ((f * (c1 + ((f * (c2 + ((f * c3) >> 8))) >> 8))) >> 8);
}
static uint32_t mod_cho_hz100(uint32_t v) { return 10u + ((v * v * 590u) >> 14); }   /* RATE -> Hz x 100 */
/* the sweep's place: the break frequency's step 0 .. 65534 of 150 Hz .. 4.8 kHz (a triangle, AMOUNT's width) */
static uint32_t ph_place(uint32_t ph, uint32_t amt)
{
    uint32_t t = ph >> 16, tr = t < 32768u ? t << 1 : (65535u - t) << 1, dep = 42u + amt * 85u / 127u;
    return (uint32_t)(32768 + ((int32_t)tr - 32768) * (int32_t)dep / 127);
}
static int32_t ph_coef(uint32_t q) { uint32_t i = q >> 11; return PH_A[i] + (((PH_A[i + 1u] - PH_A[i]) * (int32_t)(q & 2047u)) >> 11); }

static inline int32_t ph_side(uint32_t c, int32_t x, int32_t a, int32_t fbk)
{
    int32_t xs = clampi(x >> 2, -32768, 32767), u = xs + ((ph_fb[c] * fbk + 16384) >> 15), y = u;
    uint32_t s;
    for (s = 0; s < PH_ST; s++) {               /* y = a (u - y1) + u1 */
        y = clampi(ph_x[c][s] + ((a * (u - ph_y[c][s]) + 8192) >> 14), -65536, 65535);   /* (power-of-two rails: one SSAT; a x the step stays in 31 bits) */
        ph_x[c][s] = u;
        ph_y[c][s] = y;
        u = y;
    }
    ph_fb[c] = clampi(y, -32768, 32767);
    return (xs + y) << 1;                       /* (x + y) / 2, back at full scale */
}

/* chorus, then phaser, on out (stereo; the voice in both channels), n frames */
static void fx_mod(int32_t *out, uint32_t n)
{
    const uint8_t *pv = cv_p->v;
    uint32_t i, ca = pv[CP_CHO_AMT], pa = pv[CP_PHS_AMT];
    int32_t cw_t = ca ? (int32_t)pv[CP_CHO_MIX] * 129 : 0, pw_t = pa ? (int32_t)pv[CP_PHS_MIX] * 258 : 0;   /* the wet
                                                 * shares, Q15 */
    if (cw_t || cho_w) {
        uint32_t inc = mod_cho_hz100(pv[CP_CHO_RATE]) * 974u;   /* (2^32 / 44100 / 100) */
        int32_t dk = 16 * 67 + (int32_t)ca * 55;   /* x the triangle's +-2048: Q16 samples, +-0.8 .. +-5.7 ms */
        if (!cho_w) { memset(cho_mem, 0, sizeof cho_mem); cho.w = 0; }
        for (i = 0; i < n; i++) {
            int32_t x = out[2u * i], bl = (529 << 16) + tri_q(cho_ph) * dk, br = (529 << 16) + tri_q(cho_ph + 0x40000000u) * dk;
            cho_w += (cw_t - cho_w) >> 8;
            if (cw_t - cho_w < 256 && cho_w - cw_t < 256) cho_w = cw_t;
            cho_ph += inc;
            line_write(&cho, x >> 1);           /* (at a half: headroom in 16 bits) */
            out[2u * i] += ((cho_read_h(bl) << 1) * (cho_w >> 7)) >> 8;
            out[2u * i + 1u] += ((cho_read_h(br) << 1) * (cho_w >> 7)) >> 8;
        }
    } else cho_ph += mod_cho_hz100(pv[CP_CHO_RATE]) * 974u * n;
    if (pw_t || ph_w) {
        uint32_t q = ph_ph + (n >> 1) * (LFO_INC[pv[CP_PHS_RATE] & 127u] / CTL);   /* (a block at a time, at its middle) */
        int32_t a0 = ph_coef(ph_place(q, pa)), a1 = ph_coef(ph_place(q - 0x40000000u, pa)), fbk = (int32_t)pv[CP_PHS_FB] * 120;
        if (!ph_w) { memset(ph_x, 0, sizeof ph_x); memset(ph_y, 0, sizeof ph_y); ph_fb[0] = ph_fb[1] = 0; }
        for (i = 0; i < n; i++) {
            int32_t l = out[2u * i], r = out[2u * i + 1u];
            ph_w += (pw_t - ph_w) >> 8;
            if (pw_t - ph_w < 256 && ph_w - pw_t < 256) ph_w = pw_t;
            out[2u * i] = l + (((ph_side(0, l, a0, fbk) - l) * (ph_w >> 7)) >> 8);
            out[2u * i + 1u] = r + (((ph_side(1, r, a1, fbk) - r) * (ph_w >> 7)) >> 8);
        }
    }
    ph_ph += n * (LFO_INC[pv[CP_PHS_RATE] & 127u] / CTL);
}

/* ---- the tremolo: the level dipped by a wave, each side by its own phase; after the chorus and the phaser */
static uint32_t trm_ph;                         /* its phase (the screen reads it) */
static int32_t trm_d, trm_gl = 32767, trm_gr = 32767;   /* the depth now (glides), the two gains now (Q15) */
static volatile uint32_t cv_trm_throw;          /* (main loop) REC held, set to the tremolo */
static volatile uint32_t cv_trm_thr = 127;      /* (main loop) the depth while REC holds it, 0..127 */
static uint32_t mod_trm_hz100(uint32_t v) { return 50u + v * v * 1950u / 16129u; }   /* RATE -> Hz x 100: 0.5 .. 20 */
static int32_t trm_dip(uint32_t ph, uint32_t sh)   /* how far the wave dips the level now, 0..32767 */
{
    int32_t s;
    if (sh == CM_SAW) return (int32_t)(ph >> 17);   /* (the gains' slew rounds the jump back up) */
    s = sine(ph);
    if (sh == CM_SQR) s = clampi(s * 4, -32767, 32767);
    return (32767 - s) >> 1;
}
static void fx_trem(int32_t *out, uint32_t n)
{
    const uint8_t *pv = cv_p->v;
    uint32_t i, sh = pv[CP_TRM_SHAPE], inc = mod_trm_hz100(pv[CP_TRM_RATE]) * 974u;   /* (2^32 / 44100 / 100) */
    int32_t d_t = (int32_t)(cv_trm_throw ? cv_trm_thr : pv[CP_TRM_DEPTH]) * 258, sp = pv[CP_TRM_SPREAD];
    if (!d_t && !trm_d && trm_gl == 32767 && trm_gr == 32767) { trm_ph += inc * n; return; }   /* (off: the dry) */
    for (i = 0; i < n; i++) {
        int32_t wl, wr, gl, gr;
        trm_d += (d_t - trm_d) >> 8;
        if (d_t - trm_d < 256 && trm_d - d_t < 256) trm_d = d_t;
        trm_ph += inc;
        wl = trm_dip(trm_ph, sh);
        wr = wl + (((trm_dip(trm_ph + 0x80000000u, sh) - wl) * sp) >> 7);
        gl = 32767 - ((wl * trm_d) >> 15);
        gr = 32767 - ((wr * trm_d) >> 15);
        trm_gl += (gl - trm_gl) >> 5;           /* (~0.7 ms: a square or a saw's edge without a click) */
        trm_gr += (gr - trm_gr) >> 5;
        if (gl - trm_gl < 32 && trm_gl - gl < 32) trm_gl = gl;
        if (gr - trm_gr < 32 && trm_gr - gr < 32) trm_gr = gr;
        out[2u * i] += (out[2u * i] * ((trm_gl - 32767) >> 3)) >> 12;   /* (at 32767: the dry exactly) */
        out[2u * i + 1u] += (out[2u * i + 1u] * ((trm_gr - 32767) >> 3)) >> 12;
    }
}
