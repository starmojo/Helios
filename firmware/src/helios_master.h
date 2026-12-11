/* SPDX-License-Identifier: GPL-3.0-only
 * The DJ filter, the drive and the compressor are OberVave's MASTER (Copyright (C) 2026 zvenson, firmware/src/obv_fx.h
 * v3.8: master_process, log2_q16, exp2_q14), reduced for Helios: no volume, no limiter (Helios's output stage
 * soft-clips already); the drive's gain and its level made up are Helios's, the compressor's MIX too (Elektron's). */
/* Helios: MASTER, the last stage before the output (specs/voice.md#effects), on FX's third page. Settings, not a
 * preset's: a sweep does not jump when a preset loads.
 *
 *   FILTER  one knob: 64 off; below it a low-pass from 18 kHz down to 60 Hz, above it a high-pass from 20 Hz up to
 *           6 kHz (Q 1.1), each side its own SVF (helios_dsp.h). In a band, the high-pass leaves the bass to the bass
 *           player; turned, it is a sweep over the voice, its echo and its hall together
 *   DRIVE   0 off; a tanh on the whole output after the filter, before the compressor (as OberVave's): the gain into
 *           it from x1 to x8, 3 octaves over the turn, and the level made up so a peak at
 *           -6 dBFS comes out where it went in: quieter parts come up, louder ones round off, warmer and denser at
 *           an even level (Novation Peak's global distortion, OP-XY's saturator: the commonest master stage)
 *   MIX     the compressor's: 127 all compressed (as before), less blends the dry back in (parallel compression,
 *           Elektron's master compressor): the attacks stay, the quiet tails still come up
 *   COMP    0 off; the threshold (-4 .. -24 dB) and the ratio (1 .. ~6) together, with the level made up: a level
 *           follower (3 ms up, 150 ms down) on the louder side, the gain in log2 once a control block, a line between
 *
 * FILTER at 64, DRIVE 0 and COMP 0: nothing runs, the output is the input bit for bit. */
#pragma once

static volatile uint32_t ms_filt = 64, ms_comp, ms_drive, ms_cmix = 127;   /* (main loop) the settings */
static volatile uint32_t ms_ana_on;             /* (main loop) the page is up */
static volatile int32_t ms_gr_peak;             /* (ISR -> screen) largest reduction before make-up and MIX, log2 Q16 */
static volatile uint32_t ms_out_peak[2];        /* (ISR -> screen) L/R sample peaks after the output stage, Q15 */
static svf_coef_t ms_c;
static svf_state_t ms_fl, ms_fr;
static int32_t ms_was = 0x7FFF, ms_env, ms_g = 1 << 14;   /* the filter's last setting; the level follower (Q23), the gain (Q14) */

static int32_t log2_q16(uint32_t x)             /* x > 0 -> log2(x) in Q16 (+-0.01) */
{
    int32_t e = 31, f;
    if (!x) return -(32 << 16);
    while (!(x >> e)) e--;
    f = (int32_t)(e >= 16 ? x >> (e - 16) : x << (16 - e)) - 65536;   /* the mantissa - 1, Q16 */
    return (e << 16) + f + (int32_t)(((int64_t)f * (65536 - f) * 22713) >> 32);   /* log2(1+f) ~ f + 0.3466 f (1-f) */
}
static int32_t exp2_q14(int32_t l)              /* 2^(l / 65536) in Q14, l within +-14 octaves */
{
    int32_t e = l >> 16, f = l & 0xFFFF, m;
    m = 16384 + ((f * 10756) >> 16) + (int32_t)(((int64_t)f * f * 5628) >> 32);   /* 2^f ~ 1 + 0.6565 f + 0.3435 f^2 */
    return e >= 0 ? (e > 14 ? 0x7FFFFFFF : m << e) : (e < -14 ? 0 : m >> -e);
}
static uint32_t ms_cut_hz(uint32_t v)           /* (the screen) FILTER's break, Hz: its note, as the SVF takes it */
{
    int32_t dj = (int32_t)v - 64, ad = dj < 0 ? -dj : dj, n = dj < 0 ? 34099 - ad * 395 : 3968 + ad * 395;   /* (Q8 notes) */
    return (uint32_t)exp2_q14(n * 64 / 3) / 2004u;   /* (MIDI 0: 8.176 Hz = 16384 / 2004 in Q14; n / 256 / 12
                                                 * octaves, Q16; no 64-bit division) */
}

static void fx_master(int32_t *out, uint32_t n)
{
    int32_t dj = (int32_t)ms_filt - 64, mode = dj <= -2 ? 1 : dj >= 2 ? 2 : 0, ad = dj < 0 ? -dj : dj;
    uint32_t cm = ms_comp, dv = ms_drive, mx = ms_cmix, i, b;
    int32_t dg = 0, dp = 0, gr = 0;
    if (!mode && !cm && !dv) { ms_was = 0x7FFF; ms_g = 1 << 14; ms_env = 0; return; }   /* (off: the input) */
    if (dv) {                                   /* DRIVE: the gain x1 .. x8 (Q12), and what makes a -6 dBFS peak up
                                                 * again (Q12) */
        dg = exp2_q14((int32_t)(dv * 3u * 65536u / 127u)) >> 2;
        dp = (int32_t)((4096u * 16384u) / (uint32_t)sat_tanh((16384 * dg) >> 12));
    }
    if (dj != ms_was) {                         /* LP 18 kHz .. 60 Hz, HP 20 Hz .. 6 kHz, Q 1.1 (OberVave's) */
        svf_coef(&ms_c, mode == 1 ? 34099 - ad * 395 : 3968 + ad * 395, 3724);
        if (!mode || (ms_was <= -2) != (dj <= -2) || ms_was == 0x7FFF) ms_fl.ic1 = ms_fl.ic2 = ms_fr.ic1 = ms_fr.ic2 = 0;
        ms_was = dj;
    }
    for (b = 0; b < n; b += CTL) {
        int32_t g0 = ms_g, g1 = 1 << 14;
        if (cm) {                               /* the gain at this block's end, from the level so far */
            int32_t ex = (int32_t)(65536u * 5u * cm / (127u + 5u * cm));   /* Q16: the ratio's 1 - 1/r, 0 .. 0.83 */
            int32_t thr = -(int32_t)((508u + 20u * cm) * 857u / 10u);      /* log2 Q16 of -4 .. -24 dB */
            int32_t lv = log2_q16((uint32_t)(ms_env >> 8) + 1u) - (15 << 16);   /* the level, log2 of full scale */
            int32_t gl = (int32_t)(((int64_t)(-thr) * ex * 29491) >> 32);  /* make-up: (1/thr)^(0.45 ex) */
            if (lv > thr) {
                int32_t reduction = (int32_t)(((int64_t)(lv - thr) * ex) >> 16);
                gl -= reduction;
                if (reduction > gr) gr = reduction;
            }
            g1 = exp2_q14(gl);
            if (mx < 127u) g1 = (1 << 14) + (g1 - (1 << 14)) * (int32_t)mx / 127;   /* MIX: the dry back in */
        }
        ms_g = g1;
        for (i = b; i < b + CTL && i < n; i++) {
            int32_t l = out[2u * i], r = out[2u * i + 1u], g = g0 + (((g1 - g0) * (int32_t)(i - b)) >> 4);
            if (mode) {                         /* (at a quarter: the band-pass state stays linear up to ~1.5 x full
                                                 * scale, Helios's voice past its knee) */
                int32_t lp, bp, hp;
                svf_step(&ms_c, &ms_fl, l >> 2, &lp, &bp, &hp); l = (mode == 1 ? lp : hp) << 2;
                svf_step(&ms_c, &ms_fr, r >> 2, &lp, &bp, &hp); r = (mode == 1 ? lp : hp) << 2;
            }
            if (dv) {                           /* DRIVE: tanh(x g / 2) x 2 (full scale's knee at 2), made up */
                l = (sat_tanh((int32_t)(((int64_t)l * dg) >> 12)) * dp) >> 12;
                r = (sat_tanh((int32_t)(((int64_t)r * dg) >> 12)) * dp) >> 12;
            }
            if (cm) {                           /* the level follower: 3 ms up, 150 ms down */
                int32_t al = l < 0 ? -l : l, ar = r < 0 ? -r : r, e = clampi(al > ar ? al : ar, 0, 65535) << 8;
                ms_env += e > ms_env ? (int32_t)(((int64_t)(e - ms_env) * 495) >> 16) : (int32_t)(((int64_t)(e - ms_env) * 10) >> 16);
                l = (int32_t)(((int64_t)l * g) >> 14); r = (int32_t)(((int64_t)r * g) >> 14);
            }
            out[2u * i] = l; out[2u * i + 1u] = r;
        }
    }
    if (ms_ana_on && gr > ms_gr_peak) ms_gr_peak = gr;
}

/* the page's prism (helios.c stage_master): the output split into MS_NB bands, ten band-passes 3/4 of an octave
 * apart (82 Hz .. 8.9 kHz), at half rate on the sum of the sides; each band's peak since the screen last took it.
 * Only while the page is up: nothing runs otherwise */
#define MS_NB 10
#define MS_N0 40                                /* the lowest band's note (82 Hz); MS_NS semitones apart */
#define MS_NS 9
static volatile uint32_t ms_band[MS_NB];        /* (ISR -> screen) each band's peak, the band-pass's output */
static svf_coef_t ms_bc[MS_NB];
static svf_state_t ms_bs[MS_NB];
static void ms_analyse(const int32_t *out, uint32_t n)
{
    static uint32_t ready;
    uint32_t i, k, pk[MS_NB] = {0};
    if (!ms_ana_on) return;
    if (!ready) {                               /* (at half rate a note is 12 semitones higher at full rate) */
        for (k = 0; k < MS_NB; k++) svf_coef(&ms_bc[k], (MS_N0 + (int32_t)k * MS_NS + 12) << 8, 2200);   /* (Q ~1.9) */
        ready = 1;
    }
    for (i = 0; i + 1u < n; i += 2u) {
        int32_t x = (out[2u * i] + out[2u * i + 1u] + out[2u * i + 2u] + out[2u * i + 3u]) >> 5, lp, bp, hp, a;   /* (a
                                                 * pair's mean, at an eighth: the band-pass's state stays linear) */
        for (k = 0; k < MS_NB; k++) {
            svf_step(&ms_bc[k], &ms_bs[k], x, &lp, &bp, &hp);
            a = bp < 0 ? -bp : bp;
            if ((uint32_t)a > pk[k]) pk[k] = (uint32_t)a;
        }
    }
    for (k = 0; k < MS_NB; k++)
        if (pk[k] > ms_band[k]) ms_band[k] = pk[k];
}

static void ms_meter(const int32_t *out, uint32_t n)
{
    uint32_t i, lmax = 0, rmax = 0;
    if (!ms_ana_on) return;
    for (i = 0; i < n; i++) {
        int32_t l = out[2u * i], r = out[2u * i + 1u];
        uint32_t pl = (uint32_t)(l < 0 ? -l : l), pr = (uint32_t)(r < 0 ? -r : r);
        if (pl > lmax) lmax = pl;
        if (pr > rmax) rmax = pr;
    }
    if (lmax > ms_out_peak[0]) ms_out_peak[0] = lmax;
    if (rmax > ms_out_peak[1]) ms_out_peak[1] = rmax;
}
