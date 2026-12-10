/* SPDX-License-Identifier: GPL-3.0-only */
/* Nonlinear stages in Helios's arithmetic (int32, Q15 audio, a 257-entry tanh table as firmware/src/helios_dsp.h),
 * for docs/research/nonlinear-interaction.md: each variant runs one second of two summed saws through the stage; the
 * cost is counted with callgrind (instructions a sample on the host: a proxy, the chip's core is not x86).
 *   cc -O2 -o build/research/nl_bench docs/research/nonlinear/bench.c -lm
 *   valgrind --tool=callgrind --callgrind-out-file=/dev/null build/research/nl_bench <variant>   (0 = the loop alone)
 * The variants are reference sketches for the report, not Helios code. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define FS 44100
static int16_t TANH_Q15[257];                   /* tanh(i / 128), as tools/gen_tables.py makes it */
static int32_t LOGCOSH[257];                    /* log cosh(i / 128) in Q15: tanh's antiderivative, for ADAA */

static inline int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

static inline int32_t softclip(int32_t x)       /* tanh(x / 32768) * 32767 (Helios's, unchanged) */
{
    int32_t a = x < 0 ? -x : x, i = a >> 8, y;
    if (i >= 256) y = TANH_Q15[256];
    else y = TANH_Q15[i] + (((TANH_Q15[i + 1] - TANH_Q15[i]) * (a & 255)) >> 8);
    return x < 0 ? -y : y;
}

/* 1. cubic soft clip: x - x^3/3 inside +-1 (Q15), 2/3 outside */
static inline int32_t cubic(int32_t x)
{
    int32_t x2;
    if (x >= 32768) return 21845;
    if (x <= -32768) return -21845;
    x2 = (x * x) >> 15;
    return x - (((x2 * x) >> 15) * 10923 >> 15);
}

/* 2. asymmetric: tanh(x + b) - tanh(b), b a Q15 bias (a block's constant) and tb = softclip(b) */
static inline int32_t asym(int32_t x, int32_t b, int32_t tb) { return softclip(x + b) - tb; }

/* log cosh from its table, odd-symmetric argument, linear past the table (log cosh x ~ |x| - log 2) */
static inline int32_t logcosh(int32_t x)
{
    int32_t a = x < 0 ? -x : x, i = a >> 8;
    if (i >= 256) return LOGCOSH[256] + (a - 65536) - ((a - 65536) >> 5);   /* (slope ~tanh(2)) */
    return LOGCOSH[i] + (((LOGCOSH[i + 1] - LOGCOSH[i]) * (a & 255)) >> 8);
}

/* 3. first-order ADAA of tanh: (F(x) - F(x0)) / (x - x0), the midpoint's tanh when they are close */
static int32_t adaa_x0, adaa_f0;
static inline int32_t tanh_adaa(int32_t x)
{
    int32_t f = logcosh(x), d = x - adaa_x0, df = f - adaa_f0, y;
    if (d > 64 || d < -64) {                    /* (32-bit only, as the chip wants: |df| <= |d| since |tanh| <= 1, so
                                                 * with |d| under 2^16 the shifted df fits) */
        while (d >= 65536 || d <= -65536) { d >>= 1; df >>= 1; }
        y = clampi((df << 15) / d, -32767, 32767);
    } else y = softclip((x + adaa_x0) >> 1);
    adaa_x0 = x; adaa_f0 = f;
    return y;
}

/* 4. 2x oversampling: a 23-tap half-band FIR (Kaiser 7: -39 dB from 0.33 fs, -0.1 dB to 0.17 fs of the 88.2 kHz
 * rate) up and down, the curve at 88.2 kHz. A half-band's every other tap is 0 but the centre (0.5), so each phase
 * costs six symmetric pairs. HB: h[0], h[2] .. h[10] in Q16 */
static const int32_t HB[6] = {-11, 159, -689, 2062, -5441, 20306};
/* the delay lines are rings written twice (at w and w + N), so a window of N reads straight, no shifting, no modulo */
static int32_t up_r[24], dn_r[48];
static uint32_t up_w, dn_w;
static inline int32_t os2_tanh(int32_t x)
{
    const int32_t *z, *d;
    int32_t j, a, b;
    int64_t acc = 0;
    up_w = up_w ? up_w - 1u : 11u;
    up_r[up_w] = up_r[up_w + 12u] = x;
    z = up_r + up_w;                            /* z[0] newest .. z[11] */
    for (j = 0; j < 6; j++) acc += (int64_t)HB[j] * (z[j] + z[11 - j]);
    b = softclip((int32_t)(acc >> 15));         /* the new in-between sample (x 2: the zeros stuffed) */
    a = softclip(z[5]);                         /* the centre tap: x itself, five samples late */
    dn_w = dn_w >= 2u ? dn_w - 2u : 22u;        /* (two in: b, then a, newest first) */
    dn_r[dn_w + 1u] = dn_r[dn_w + 25u] = b;
    dn_r[dn_w] = dn_r[dn_w + 24u] = a;
    d = dn_r + dn_w;
    acc = (int64_t)d[11] << 15;                 /* (0.5 in Q16) */
    for (j = 0; j < 6; j++) acc += (int64_t)HB[j] * (d[2 * j] + d[22 - 2 * j]);
    return (int32_t)(acc >> 16);
}

/* 5. sag + dynamic bias around the shared curve: a follower of |x| (one-pole, separate attack and release), the
 * bias rises with it, the gain sags with it (per sample here; per 16-frame block in a real build) */
static int32_t env_f;
static inline int32_t sag_bias(int32_t x)
{
    int32_t a = x < 0 ? -x : x, b, g, tb;
    env_f += (a - env_f) >> (a > env_f ? 4 : 11);
    b = 3277 + (env_f >> 3);                    /* 0.1 + env / 8 */
    g = 32768 - (env_f >> 2);                   /* 1 - env / 4 */
    tb = softclip(b);
    return softclip(((x * (g >> 3)) >> 12) + b) - tb;
}

int main(int argc, char **argv)
{
    int v = argc > 1 ? atoi(argv[1]) : 0, i;
    uint32_t p1 = 0, p2 = 0, i1 = (uint32_t)(110.0 / FS * 4294967296.0), i2 = (uint32_t)(164.81 / FS * 4294967296.0);
    int64_t sum = 0;
    for (i = 0; i <= 256; i++) {
        TANH_Q15[i] = (int16_t)(32767 * tanh(i / 128.0));
        LOGCOSH[i] = (int32_t)(32768 * log(cosh(i / 128.0)));
    }
    if (v < 0) {                                /* -1: the oversampler passes a quiet 1 kHz sine at unity gain, and
                                                 * ADAA a quiet one at unity too (both nearly linear there) */
        double s1 = 0, s2 = 0, s3 = 0;
        for (i = 0; i < FS; i++) {
            int32_t x = (int32_t)(2000 * sin(2 * M_PI * 1000.0 * i / FS)), a = os2_tanh(x), b = tanh_adaa(x);
            if (i > 100) { s1 += (double)x * x; s2 += (double)a * a; s3 += (double)b * b; }
        }
        printf("os2 gain %.3f dB, adaa gain %.3f dB\n", 10 * log10(s2 / s1), 10 * log10(s3 / s1));
        return 0;
    }
    for (i = 0; i < FS; i++) {
        int32_t x = (((int32_t)(p1 >> 16) - 32768) + ((int32_t)(p2 >> 16) - 32768)) * 3 / 2, y;   /* drive x1.5 */
        p1 += i1; p2 += i2;
        switch (v) {
        case 1: y = softclip(x); break;                 /* Helios's tanh (sat_in) */
        case 2: y = cubic(x); break;
        case 3: y = asym(x, 11469, 11069); break;       /* bias 0.35 */
        case 4: y = tanh_adaa(x); break;
        case 5: y = os2_tanh(x); break;
        case 6: y = sag_bias(x); break;
        case 7: y = softclip(x + 4096) - softclip(4096) + (softclip(x >> 1) >> 2); break;   /* asym + a second subtle stage */
        default: y = x;
        }
        sum += y;
    }
    printf("%lld\n", (long long)sum);           /* (keeps the loop) */
    return 0;
}
