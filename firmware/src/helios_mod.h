/* SPDX-License-Identifier: GPL-3.0-only
 * The chorus's line and Hermite reads are OberVave's (Copyright (C) 2026 zvenson, firmware/src/obv_fx.h v3.8); the
 * phaser is Terracotta's (starmojo/Terracotta,
 * firmware/src/perform.c: four first-order all-pass stages a side, PH_A, the right side a quarter of the sweep behind,
 * (dry + all-passed) / 2), both reduced for Helios. */
/* Helios: chorus, phaser, tremolo and rotary, after the voice and before the echo (specs/voice.md). They make the
 * mono voice stereo.
 *
 *   CHORUS   a dimension chorus, as the TC Electronic 3rd Dimension has it (after the Boss DC-2 Dimension C, itself
 *            the Roland SDD-320 Dimension D's): four buttons, 1 just a bit .. 4 the most, any of them together (the
 *            author: four switches, simple). Two taps swept by one triangle in antiphase, left and right, each a BBD
 *            (an 80 Hz high-pass in, a dark filter out), mixed with the dry: L = dry + A, R = dry + B, so the sweep
 *            never moves the middle (the Dimension's "motionless" chorus). The buttons are the SDD-320's modes
 *            (Florian Anwander's table, florian-anwander.de/roland_string_choruses): 1 10 ms +-2.0 ms at 0.25 Hz,
 *            2 7.5 +-2.5 ms 0.25 Hz, 3 7.5 +-1.5 ms 0.5 Hz, 4 as 3 with the dry 10 dB down on its own side (-3.6 dB of
 *            a mono voice's); together: the delays' and rates' mean, the swings added as powers (two buttons more
 *            than either, all four +-3.8 ms: TC's "quite substantial"). None: off
 *   PHASER   after the MXR Phase 95: TYPE 45 (two all-pass stages: one notch) or 90 (four: two); SCRIPT on, the early
 *            script-logo pedal: no feedback, smooth; off, the block-logo one: feedback 0.45, the notches deeper and the
 *            peaks between them ringing. RATE (the LFO's scale, 0.05 .. 30 Hz); AMOUNT the blend (dry .. (dry +
 *            all-passed) / 2, full at 64) and the sweep's width (none .. all of 150 Hz .. 4.8 kHz) together
 *
 *   TREMOLO  RATE 0.5 .. 20 Hz; DEPTH how far the level dips (to silence at 127); SHAPE SINE, CHOP (a hard
 *            square: on, off) or SAW (the level falls through each cycle and jumps back up); HARMONIC on: the brownface amps' harmonic tremolo (as JHS's pedals have it): the sound
 *            split at 600 Hz (one pole, the two halves summing back to the whole), the lows dipping while the highs
 *            swell and the other way round, so the tone moves more than the level. REC held, when REC is set to the
 *            tremolo, dips by cv_trm_thr instead (DEPTH stays)
 *
 *   ROTARY   setBfree's Leslie, horn and drum (below fx_rot's comment)
 *
 * AMOUNT or DEPTH 0, the chorus's buttons all off: nothing runs (bit for bit the dry voice); one step up is a breath of it, not the whole effect
 * (DEPTH was a switch: 48 % of the phaser's change came on its first step). A mix glides (~6 ms); from 0 the state
 * starts from rest. */
#pragma once

static volatile uint32_t cv_mono;              /* (main loop) GLOBAL's OUTPUT is MONO: the rotary's mics together; the
                                                 * output stage sums the sides */

#define CHO_N 1024u                             /* the chorus's line: 23 ms (its taps reach 12 ms) */
#define PH_ST 4u                                /* all-pass stages a side at most: two notches */
static int16_t cho_mem[CHO_N] __attribute__((section(".pool")));
static line_t cho = {cho_mem, CHO_N, 0};
static uint32_t cho_ph, ph_ph;                  /* the sweeps' phases (the screen reads them) */
static int32_t cho_w, ph_w;                     /* the wet shares now, Q15 */
static int32_t ph_x[2][PH_ST], ph_y[2][PH_ST], ph_fb[2], cho_lp[2], cho_hp;
static int32_t cho_c, cho_sw, cho_gd = 32767;   /* the taps' middle and swing now (Q16 samples, glide), the dry's gain */
static uint32_t cho_inc;                        /* the sweep's step now */
/* the buttons' sets, by their bits (1 = button 1 .. 8 = button 4; the comment at the top: means and powers, worked out
 * from the SDD-320's modes): the taps' middle and swing in 1/16 sample, the sweep's phase step (2^32 Hz / 44100) */
static const uint16_t CHO_MID[16] = {0, 7056, 5292, 6174, 5292, 6174, 5292, 5880, 5292, 6174, 5292, 5880, 5292, 5880, 5292, 5733};
static const uint16_t CHO_SWG[16] = {0, 1411, 1764, 2259, 1058, 1764, 2057, 2495, 1058, 1764, 2057, 2495, 1497, 2057, 2313, 2710};
static const uint16_t CHO_INC[16] = {0, 24348, 24348, 24348, 48696, 36522, 36522, 32464, 48696, 36522, 36522, 32464, 48696, 40580, 40580, 36522};
static inline uint32_t cp_on(uint32_t v) { return v == 1u; }   /* a switch's byte (an older preset's other value: off) */
static uint32_t cho_bits(const uint8_t *pv)     /* the chorus's buttons down */
{
    return cp_on(pv[CP_CHO_1]) | cp_on(pv[CP_CHO_2]) << 1 | cp_on(pv[CP_CHO_3]) << 2 | cp_on(pv[CP_CHO_4]) << 3;
}
static uint32_t cho_vis(const uint8_t *pv)      /* how much chorus, 0 .. 127, for the screen (by its swing) */
{
    uint32_t b = cho_bits(pv);
    return b ? 40u + CHO_SWG[b] * 87u / 2710u : 0u;
}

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
/* the sweep's place: the break frequency's step 0 .. 65534 of 150 Hz .. 4.8 kHz (a triangle as wide as AMOUNT) */
static uint32_t ph_place(uint32_t ph, uint32_t amt)
{
    uint32_t t = ph >> 16, tr = t < 32768u ? t << 1 : (65535u - t) << 1;
    return (uint32_t)(32768 + ((int32_t)tr - 32768) * (int32_t)amt / 127);
}
static int32_t ph_wet(uint32_t amt) { return amt >= 64u ? 32767 : (int32_t)amt * 512; }   /* AMOUNT -> the blend, Q15 */
static int32_t ph_fbk(const uint8_t *pv) { return pv[CP_PHS_SCRIPT] == 1u ? 0 : 14746; }   /* SCRIPT off: 0.45 */
static int32_t ph_coef(uint32_t q) { uint32_t i = q >> 11; return PH_A[i] + (((PH_A[i + 1u] - PH_A[i]) * (int32_t)(q & 2047u)) >> 11); }

static inline int32_t ph_side(uint32_t c, int32_t x, int32_t a, int32_t fbk, uint32_t ns)
{
    int32_t xs = clampi(x >> 2, -32768, 32767), u = xs + ((ph_fb[c] * fbk + 16384) >> 15), y = u;
    uint32_t s;
    for (s = 0; s < ns; s++) {               /* y = a (u - y1) + u1 */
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
    uint32_t i, cb = cho_bits(pv), pa = pv[CP_PHS_AMT];
    int32_t cw_t = cb ? 23170 : 0, gd_t = cb & 8u ? 15467 : 23170, pw_t = ph_wet(pa);   /* the wet shares, Q15 (the
                                                 * chorus's dry and wet -3 dB each: the level of the dry alone; button
                                                 * 4: the dry -3.6 dB more) */
    if (cb) cho_inc = CHO_INC[cb];
    if (cw_t || cho_w) {
        int32_t c_t = cb ? (int32_t)CHO_MID[cb] << 12 : cho_c, s_t = cb ? (int32_t)CHO_SWG[cb] << 12 : cho_sw;
        if (!cho_w) {                           /* (from rest: the line full of the first sample, so the taps read on
                                                 * from it without a step) */
            int16_t v0 = (int16_t)clampi(out[0] >> 1, -32768, 32767);
            for (i = 0; i < CHO_N; i++) cho_mem[i] = v0;
            cho.w = 0; cho_hp = 0; cho_lp[0] = cho_lp[1] = v0; cho_c = c_t; cho_sw = s_t; cho_gd = 32767;
        }
        if (!cw_t) gd_t = 32767;
        for (i = 0; i < n; i++) {
            int32_t x = out[2u * i], t = tri_q(cho_ph), bl, br, y;
            cho_c += (c_t - cho_c) >> 14;       /* (a button: the taps glide there, ~0.4 s, a tape's slur
                                                 * of a few cents, no click) */
            cho_sw += (s_t - cho_sw) >> 14;
            bl = cho_c + (int32_t)(((int64_t)t * cho_sw) >> 11);
            br = cho_c - (int32_t)(((int64_t)t * cho_sw) >> 11);
            cho_w += (cw_t - cho_w) >> 8;
            if (cw_t - cho_w < 256 && cho_w - cw_t < 256) cho_w = cw_t;
            cho_gd += (gd_t - cho_gd) >> 8;
            if (gd_t - cho_gd < 256 && cho_gd - gd_t < 256) cho_gd = gd_t;
            cho_ph += cho_inc;
            cho_hp += ((x >> 1) - cho_hp) * 373 >> 15;   /* (the 80 Hz high-pass into the BBDs) */
            line_write(&cho, (x >> 1) - cho_hp);   /* (at a half: headroom in 16 bits) */
            cho_lp[0] += ((cho_read_h(bl) - cho_lp[0]) * 22300) >> 15;   /* (the BBD's filter: ~8 kHz) */
            cho_lp[1] += ((cho_read_h(br) - cho_lp[1]) * 22300) >> 15;
            y = (int32_t)(((int64_t)x * cho_gd) >> 15);
            out[2u * i] = y + (((cho_lp[0] << 1) * (cho_w >> 7)) >> 8);
            out[2u * i + 1u] = y + (((cho_lp[1] << 1) * (cho_w >> 7)) >> 8);
        }
        if (!cho_w) cho_gd = 32767;
    } else cho_ph += cho_inc * n;
    if (pw_t || ph_w) {
        uint32_t q = ph_ph + (n >> 1) * (LFO_INC[pv[CP_PHS_RATE] & 127u] / CTL);   /* (a block at a time, at its middle) */
        int32_t a0 = ph_coef(ph_place(q, pa)), a1 = ph_coef(ph_place(q - 0x40000000u, pa)), fbk = ph_fbk(pv);
        uint32_t ns = pv[CP_PHS_TYPE] == CPT_45 ? 2u : 4u;
        if (!ph_w) { memset(ph_x, 0, sizeof ph_x); memset(ph_y, 0, sizeof ph_y); ph_fb[0] = ph_fb[1] = 0; }
        for (i = 0; i < n; i++) {
            int32_t l = out[2u * i], r = out[2u * i + 1u];
            ph_w += (pw_t - ph_w) >> 8;
            if (pw_t - ph_w < 256 && ph_w - pw_t < 256) ph_w = pw_t;
            out[2u * i] = l + (((ph_side(0, l, a0, fbk, ns) - l) * (ph_w >> 7)) >> 8);
            out[2u * i + 1u] = r + (((ph_side(1, r, a1, fbk, ns) - r) * (ph_w >> 7)) >> 8);
        }
    }
    ph_ph += n * (LFO_INC[pv[CP_PHS_RATE] & 127u] / CTL);
}

/* ---- the tremolo: the level dipped by a wave, each side by its own phase; after the chorus and the phaser */
static uint32_t trm_ph;                         /* its phase (the screen reads it) */
static int32_t trm_d, trm_gl = 32767, trm_gh = 32767, trm_lo[2];   /* the depth now (glides); the lows' and the highs'
                                                 * gains now (Q15; one, HARMONIC off); the split's low-passes */
static int32_t trm_hm;                          /* HARMONIC's share now, Q15 (glides ~6 ms: switched while it pulses,
                                                 * the highs' gain does not jump) */
static volatile uint32_t cv_trm_throw;          /* (main loop) REC held, set to the tremolo */
static volatile uint32_t cv_trm_thr = 127;      /* (main loop) the depth while REC holds it, 0..127 */
static uint32_t mod_trm_hz100(uint32_t v) { return 50u + v * v * 1950u / 16129u; }   /* RATE -> Hz x 100: 0.5 .. 20 */
static int32_t trm_dip(uint32_t ph, uint32_t sh)   /* how far the wave dips the level now, 0..32767 */
{
    int32_t s;
    if (sh == CM_SAW) return (int32_t)(ph >> 17);   /* (the jump back: the gains' slew rounds it) */
    s = sine(ph);
    if (sh == CM_CHOP) s = clampi(s * 64, -32767, 32767);   /* (the gains' slew, ~0.7 ms, rounds its edges: no click) */
    return (32767 - s) >> 1;
}
static void fx_trem(int32_t *out, uint32_t n)
{
    const uint8_t *pv = cv_p->v;
    uint32_t i, c, sh = pv[CP_TRM_SHAPE], inc = mod_trm_hz100(pv[CP_TRM_RATE]) * 974u, harm = cp_on(pv[CP_TRM_HARM]);   /* (2^32 /
                                                 * 44100 / 100) */
    int32_t d_t = (int32_t)(cv_trm_throw ? cv_trm_thr : pv[CP_TRM_DEPTH]) * 258, hm_t = harm ? 32767 : 0;
    if (!d_t && !trm_d && trm_gl == 32767 && trm_gh == 32767) { trm_ph += inc * n; trm_hm = hm_t; return; }   /* (off: the dry) */
    for (i = 0; i < n; i++) {
        int32_t w, gl, gh;
        trm_d += (d_t - trm_d) >> 8;
        if (d_t - trm_d < 256 && trm_d - d_t < 256) trm_d = d_t;
        trm_hm += (hm_t - trm_hm) >> 8;
        if (hm_t - trm_hm < 256 && trm_hm - hm_t < 256) trm_hm = hm_t;
        trm_ph += inc;
        w = trm_dip(trm_ph, sh);
        gl = 32767 - ((w * trm_d) >> 15);
        gh = 32767 - (((32767 - w) * trm_d) >> 15);   /* (HARMONIC: the highs against the lows) */
        gh = gl + (((gh - gl) * trm_hm) >> 15);
        trm_gl += (gl - trm_gl) >> 5;           /* (~0.7 ms: a square or a saw's edge without a click) */
        trm_gh += (gh - trm_gh) >> 5;
        if (gl - trm_gl < 32 && trm_gl - gl < 32) trm_gl = gl;
        if (gh - trm_gh < 32 && trm_gh - gh < 32) trm_gh = gh;
        for (c = 0; c < 2u; c++) {
            int32_t x = out[2u * i + c], lo;
            trm_lo[c] += ((x - trm_lo[c]) >> 4) * 2797 >> 11;   /* (the split: one pole at 600 Hz, 0.0855) */
            lo = trm_lo[c];
            out[2u * i + c] = x + ((lo * ((trm_gl - 32767) >> 3)) >> 12) + (((x - lo) * ((trm_gh - 32767) >> 3)) >> 12);   /* (at
                                                 * 32767: the dry exactly) */
        }
    }
}

/* ---- the rotary: setBfree's Leslie (b_whirl/whirl.c, Copyright (C) Fredrik Kilander, Robin Gareus and others,
 * GPL-2.0-or-later) as R-Jeb's setBfree-fm1 runs it on this chip in integers (https://github.com/R-Jeb/setBfree-fm1,
 * firmware/src/organ_fx.h; the tables firmware/gen/helios_leslie.h from tools/gen_leslie.py and data/setbfree-whirl.txt,
 * dumped from setBfree by tools/dump_whirl.c). The author asked for it: it is the Leslie heard as the real one.
 *   The horn and the drum turn; each sends its sound to the left and the right mic on three paths (direct, a first and
 * a second reflection), each delayed by the rotor's distance to that mic now (a table by angle: the Doppler shift) and,
 * the horn's, filtered by its angle (a 5-tap filter by angle: it is a beam). The horn gets the part over ~300 Hz (two
 * biquads), the drum the whole and a low-pass after; a little of the horn's input leaks to both mics unturned. The
 * sound is put into the mics' lines where it will arrive (the delay in 1/256 sample, split over two samples) and read
 * as the lines pass.
 *   Helios adds, around it (one page, the author: SPEED, BALANCE, DRIVE, AMOUNT): the cabinet's amp (DRIVE) before it;
 * SPEED a dial from 0.5 to 8 Hz for the horn, even in octaves, in place of SLOW and FAST (setBfree's 0.67 Hz near 13,
 * its 7.06 Hz near 121), the drum at setBfree's ratio to it, both spinning up and down to a turned SPEED as to a
 * switched one; BALANCE the horn against the drum (EVEN at 64); AMOUNT the wet only (all at 127). The Doppler, the
 * reflections, the spin times and the width are setBfree's (the author: Doppler in the middle). There, with DRIVE 0
 * and BALANCE EVEN, it is setBfree's whirl at its defaults: checked against setBfree built from its source
 * (b_whirl/whirl.c) on the same note (specs/voice.md). BALANCE and the width glide (~6 ms): a turn never clicks. */
#include "helios_leslie.h"
#define LS_N 512u                               /* the lines to the mics, in samples */
#define LS_M (LS_N - 1u)
typedef struct { int32_t x1, x2, y1, y2; } bq_t;   /* y in Q27 */
static int32_t ls_hl[LS_N] __attribute__((section(".pool"))), ls_hr[LS_N] __attribute__((section(".pool")));
static int32_t ls_dl[LS_N] __attribute__((section(".pool"))), ls_dr[LS_N] __attribute__((section(".pool")));   /* Q19 */
static uint32_t ls_pos, ls_hph, ls_dph, ls_hinc = LES_HORN_SLOW, ls_dinc = LES_DRUM_SLOW;   /* the mics' place; the angles and
                                                 * their steps a frame */
static int32_t ls_h0[4], ls_h1[4], ls_h2[4];    /* the three horn signals' last four samples, Q14 */
static int32_t ls_z[4];                         /* the reflections' filters (0.4 x + 0.4 the last x) */
static bq_t ls_ha, ls_hb, ls_dfl, ls_dfr;       /* the horn's two filters; the drum's, left and right */
static uint32_t ls_on;                          /* the lines hold what is on its way (from rest: cleared) */
static uint32_t rot_vis, rot_dvis;              /* the screen's horn and drum: a quarter of their speeds, wrapping */
static int32_t rot_hz = 67 << 8;                /* the horn's speed now, Hz x 100, Q8 (the screen) */
static int32_t rot_w;                           /* the wet share now (Q15) */
static int32_t ls_sm[3];                        /* the horn's and drum's levels (BALANCE), the width (OUTPUT) now (x256: they glide) */
static volatile uint32_t cv_rot_throw;          /* (main loop) REC held, set to the rotary: the other speed */
static uint32_t rot_fast(const uint8_t *pv) { return (pv[CP_ROT_SPEED] >= 64u) != (cv_rot_throw != 0u); }   /* (REC: HOME's mark) */
static uint32_t rot_hinc(uint32_t v)            /* SPEED: the horn's step a frame, 0.5 Hz at 0 .. 8 Hz at 127, even in octaves */
{
    uint32_t x = v * 16384u / 127u;             /* (octaves over 0.5 Hz, Q12: 0 .. 4) */
    int32_t f = (int32_t)(x & 4095u) << 3;      /* (the fraction, Q15) */
    int32_t e = 32768 + ((f * (21512 + ((f * 11256) >> 15))) >> 15);   /* (2^f, within 0.2 %) */
    return (uint32_t)((48696u * (uint32_t)e) >> 15) << (x >> 12);   /* (48696: 0.5 Hz, 2^32 / 44100 / 2) */
}
static int32_t bq_run(bq_t *s, const int32_t *c, int32_t x)   /* Q19 in, Q19 out */
{
    int64_t a = ((int64_t)c[0] * x + (int64_t)c[1] * s->x1 + (int64_t)c[2] * s->x2) * 256 - (int64_t)c[3] * s->y1 - (int64_t)c[4] * s->y2;
    int32_t yh = (int32_t)(a >> 28);
    s->x2 = s->x1; s->x1 = x; s->y2 = s->y1; s->y1 = yh;
    return yh >> 8;
}
/* the sound x lands in a line where the mic reads it t / 256 samples from now */
static inline __attribute__((always_inline)) void ls_put(int32_t *buf, int32_t x, int32_t t)
{
    uint32_t r = ls_pos + (uint32_t)(t >> 8);
    int32_t q = (x * (t & 255)) >> 8;           /* (x Q19, under 2^22 even hot: x * 255 fits) */
    buf[r & LS_M] += x - q;
    buf[(r + 1u) & LS_M] += q;
}
/* where a path's delay is at angle ph: its table, read between entries */
static inline __attribute__((always_inline)) int32_t ls_disp(const uint16_t *disp, uint32_t ph)
{
    uint32_t ix = ph >> 22, fr = (ph >> 6) & 0xFFFFu;
    int32_t d0 = disp[ix], d1 = disp[(ix + 1u) & 1023u];
    return d0 + (((d1 - d0) * (int32_t)fr) >> 16);
}
/* one horn path: its delay by the angle, its beam (the angle's filter over the last five samples) */
static inline __attribute__((always_inline)) void ls_horn(int32_t *buf, uint32_t ph, uint32_t sp, const uint16_t *disp, const int16_t *bw,
                                                          int32_t xq, const int32_t *h)
{
    uint32_t k = ((ph + (1u << 21)) >> 22) & 1023u;
    const int16_t *b = bw + 5u * k;
    int32_t xa = (b[0] * xq + b[1] * h[0] + b[2] * h[1] + b[3] * h[2] + b[4] * h[3]) >> 10;   /* (Q15 x Q14 -> Q19) */
    ls_put(buf, xa, (int32_t)sp + ls_disp(disp, ph));
}
static inline __attribute__((always_inline)) void ls_drum(int32_t *buf, uint32_t ph, uint32_t sp, const uint16_t *disp, int32_t x)
{
    ls_put(buf, x, (int32_t)sp + ls_disp(disp, ph));
}
static void ls_hist(int32_t *h, int32_t xq) { h[3] = h[2]; h[2] = h[1]; h[1] = h[0]; h[0] = xq; }
static uint32_t ls_speed(uint32_t inc, uint32_t target, int32_t acc, int32_t dec)   /* a block of the speed's slow change */
{
    int32_t diff = (int32_t)target - (int32_t)inc, step;
    if (diff > -81 && diff < 81) return target; /* (0.05 rpm: there) */
    step = (int32_t)(((int64_t)diff * (diff > 0 ? acc : dec) + 32768) >> 16);
    if (!step) step = diff > 0 ? 1 : -1;
    return (uint32_t)((int32_t)inc + step);
}
static int32_t ls_refl(uint32_t k, int32_t x)    /* a reflection: 0.4 x + 0.4 (the last x) */
{
    int32_t y = (int32_t)(((int64_t)x * 13107 + (int64_t)ls_z[k] * 13107) >> 15);
    ls_z[k] = x;
    return y;
}
/* The rotary runs on the second core (c1_job, helios.c), one block late: fx_rot hands it each block's input (rot_send)
 * with that block's settings (rj_*), and mixes in what it made of the block before (rot_wet). So its sound is 5.8 ms
 * later than the dry's; only the job touches the cabinet's state (ls_*) while its part is out. */
#define ROT_NMAX 256u                           /* the audio block, frames (platform.c HALF_FRAMES) */
static int32_t rot_send[ROT_NMAX], rot_wet[2u * ROT_NMAX];   /* the cabinet's input (core 0 -> the job), the mics (back) */
static uint32_t rot_sn, rot_wn;                 /* the send's frames waiting; the wet's frames ready */
static int32_t rj_hl, rj_dl, rj_wd, rj_g, rj_gk;   /* the send's block's settings: BALANCE's levels, the width, DRIVE */
static uint32_t rj_dr, rj_hinc, rj_dinc;        /* (DRIVE's byte; the rotors' speeds) */

static void rot_run(uint32_t n)                 /* (the job) the cabinet over rot_send, into rot_wet */
{
    uint32_t i, dr = rj_dr;
    int32_t g = rj_g, gk = rj_gk;
    if (!ls_on) {                               /* (from rest: nothing on its way) */
        memset(ls_hl, 0, sizeof ls_hl); memset(ls_hr, 0, sizeof ls_hr); memset(ls_dl, 0, sizeof ls_dl); memset(ls_dr, 0, sizeof ls_dr);
        memset(ls_h0, 0, sizeof ls_h0); memset(ls_h1, 0, sizeof ls_h1); memset(ls_h2, 0, sizeof ls_h2); memset(ls_z, 0, sizeof ls_z);
        memset(&ls_ha, 0, sizeof ls_ha); memset(&ls_hb, 0, sizeof ls_hb); memset(&ls_dfl, 0, sizeof ls_dfl); memset(&ls_dfr, 0, sizeof ls_dfr);
        ls_sm[0] = rj_hl << 8; ls_sm[1] = rj_dl << 8; ls_sm[2] = rj_wd << 8;
        ls_on = 1;
    }
    for (i = 0; i < n; i++) {
        int32_t x = rot_send[i], xh, xq, leak, l, r, y, mm, sd;
        uint32_t o = ls_pos;
        ls_sm[0] += ((rj_hl << 8) - ls_sm[0]) >> 8; ls_sm[1] += ((rj_dl << 8) - ls_sm[1]) >> 8;   /* (a turned knob glides, ~6 ms: no click) */
        ls_sm[2] += ((rj_wd << 8) - ls_sm[2]) >> 8;
        if (dr) {                               /* the cabinet's amp: x - x^3 * 4/27 up to 1.5, flat past it */
            int32_t u = clampi((x * g) >> 8, -49151, 49151), h = u >> 1, q = (((h * h) >> 14) * h) >> 13;   /* (q: u^3, Q15) */
            x = ((u - ((q * 4855) >> 15)) * gk) >> 8;
        }
        x <<= 4;                                /* (Q15 -> Q19) */
        xh = bq_run(&ls_hb, LES_HB, bq_run(&ls_ha, LES_HA, x));   /* the horn: its filters, then its paths */
        leak = (int32_t)(((int64_t)xh * LES_LEAK) >> 15);
        xq = xh >> 5;
        ls_horn(ls_hl, ls_hph + LES_HPH[0], LES_HSP[0], LES_HN_FWD, LES_BBW, xq, ls_h0);
        ls_horn(ls_hr, ls_hph + LES_HPH[1], LES_HSP[1], LES_HN_BWD, LES_BFW, xq, ls_h0);
        ls_hist(ls_h0, xq);
        {                                       /* the reflections */
            xh = ls_refl(0, xh);
            xq = xh >> 5;
            ls_horn(ls_hl, ls_hph + LES_HPH[2], LES_HSP[2], LES_HN_BWD, LES_BFW, xq, ls_h1);
            ls_horn(ls_hr, ls_hph + LES_HPH[3], LES_HSP[3], LES_HN_FWD, LES_BBW, xq, ls_h1);
            ls_hist(ls_h1, xq);
            xh = ls_refl(1, xh);
            xq = xh >> 5;
            ls_horn(ls_hl, ls_hph + LES_HPH[4], LES_HSP[4], LES_HN_FWD, LES_BBW, xq, ls_h2);
            ls_horn(ls_hr, ls_hph + LES_HPH[5], LES_HSP[5], LES_HN_BWD, LES_BFW, xq, ls_h2);
            ls_hist(ls_h2, xq);
        }
        ls_drum(ls_dl, ls_dph + LES_DPH[0], LES_DSP[0], LES_DR_FWD, x);   /* the drum: the whole, only delayed */
        ls_drum(ls_dr, ls_dph + LES_DPH[1], LES_DSP[1], LES_DR_BWD, x);
        {
            x = ls_refl(2, x);
            ls_drum(ls_dl, ls_dph + LES_DPH[2], LES_DSP[2], LES_DR_BWD, x);
            ls_drum(ls_dr, ls_dph + LES_DPH[3], LES_DSP[3], LES_DR_FWD, x);
            x = ls_refl(3, x);
            ls_drum(ls_dl, ls_dph + LES_DPH[4], LES_DSP[4], LES_DR_FWD, x);
            ls_drum(ls_dr, ls_dph + LES_DPH[5], LES_DSP[5], LES_DR_BWD, x);
        }
        y = bq_run(&ls_dfl, LES_DF, ls_dl[o]);  /* what reaches the mics now: the drum through its low-pass, the horn, the leak */
        l = (int32_t)(((int64_t)y * (ls_sm[1] >> 8)) >> 15) + (int32_t)(((int64_t)ls_hl[o] * (ls_sm[0] >> 8)) >> 15) + leak;
        y = bq_run(&ls_dfr, LES_DF, ls_dr[o]);
        r = (int32_t)(((int64_t)y * (ls_sm[1] >> 8)) >> 15) + (int32_t)(((int64_t)ls_hr[o] * (ls_sm[0] >> 8)) >> 15) + leak;
        ls_hl[o] = ls_hr[o] = ls_dl[o] = ls_dr[o] = 0;
        ls_pos = (o + 1u) & LS_M;
        ls_hph += rj_hinc;
        ls_dph += rj_dinc;
        l >>= 4; r >>= 4;                       /* (Q19 -> Q15) */
        mm = (l + r) >> 1; sd = (int32_t)(((int64_t)(l - r) * (ls_sm[2] >> 8)) >> 16);   /* the side's share (MONO: none) */
        rot_wet[2u * i] = mm + sd;
        rot_wet[2u * i + 1u] = mm - sd;
    }
}

static void fx_rot(int32_t *out, uint32_t n)
{
    const uint8_t *pv = cv_p->v;
    uint32_t i, ra = pv[CP_ROT_AMT], dr = pv[CP_ROT_DRIVE], v = pv[CP_ROT_SPEED], ht, dt, wn;
    int32_t w_t = (int32_t)ra * 258, bal = pv[CP_ROT_BAL];   /* (the wet over the whole turn: setBfree alone at 127) */
    int32_t wd = cv_mono ? 0 : 32767;           /* (the width, Q15: setBfree's; none on MONO) */
    int32_t hl = LES_HORN_LEVEL * (bal < 64 ? bal : 64) / 64, dl = bal > 64 ? (127 - bal) * 520 : 32767;   /* BALANCE */
    int32_t g = 256 + (int32_t)(dr * dr * 7u * 256u / 16129u);   /* (DRIVE: x1 .. x8 into the amp, Q8) */
    static uint32_t dr_was = 0xFFFFFFFFu;
    static int32_t gk_was = 256;
    if (c1_wait_rot() != 0) rot_wn = 0;         /* the job's rotary part back first: the cabinet is core 0's again */
    wn = rot_wn;
    if (dr != dr_was) {                         /* (s: sqrt(g), Q8; gk its inverse: the level kept, roughly; only
                                                 * when DRIVE moves, not every block) */
        int32_t s;
        for (s = 256; (s + 1) * (s + 1) <= g * 256; s++) {}
        gk_was = 65536 / s;
        dr_was = dr;
    }
    if (cv_rot_throw) {                         /* REC held: setBfree's other speed, FAST from the lower half, SLOW from the upper */
        ht = v < 64u ? LES_HORN_FAST : LES_HORN_SLOW; dt = v < 64u ? LES_DRUM_FAST : LES_DRUM_SLOW;
    } else {                                    /* SPEED; the drum at setBfree's ratio to the horn (0.87) */
        ht = rot_hinc(v); dt = (uint32_t)(((uint64_t)ht * 28508u) >> 15);
    }
    ls_hinc = ls_speed(ls_hinc, ht, LES_HORN_ACC, LES_HORN_DEC);   /* (setBfree's spin-up and -down: turning SPEED too) */
    ls_dinc = ls_speed(ls_dinc, dt, LES_DRUM_ACC, LES_DRUM_DEC);
    rot_hz = (int32_t)(((uint64_t)ls_hinc * 4410000u) >> 24);   /* (Hz x 100, Q8) */
    rot_vis += (ls_hinc >> 2) * n;
    rot_dvis += (ls_dinc >> 2) * n;
    if (!w_t && !rot_w) { ls_hph += ls_hinc * n; ls_dph += ls_dinc * n; ls_on = 0; return; }   /* (off: the dry; they spin on) */
    rj_hl = hl; rj_dl = dl; rj_wd = wd; rj_g = g; rj_gk = gk_was; rj_dr = dr; rj_hinc = ls_hinc; rj_dinc = ls_dinc;
    for (i = 0; i < n; i++) {
        int32_t l = out[2u * i], r = out[2u * i + 1u];
        if (i < ROT_NMAX) rot_send[i] = clampi((l + r) >> 1, -65535, 65535);   /* (the voice reaches ~1.5 x full scale
                                                 * past its knee: a clamp at 1.0 flattened loud notes before the cabinet) */
        if (i >= wn) continue;                  /* (just on: nothing back yet, the dry as it is and the wet's share
                                                 * waits) */
        rot_w += (w_t - rot_w) >> 8;
        if (w_t - rot_w < 256 && rot_w - w_t < 256) rot_w = w_t;
        out[2u * i] += (((rot_wet[2u * i] - l) * (rot_w >> 7)) >> 8);
        out[2u * i + 1u] += (((rot_wet[2u * i + 1u] - r) * (rot_w >> 7)) >> 8);
    }
    rot_sn = n < ROT_NMAX ? n : ROT_NMAX;
}
