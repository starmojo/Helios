/* SPDX-License-Identifier: GPL-3.0-only */
/* The codec's word and USB audio's 16 bits (firmware/src/audio_out.h): a quiet tone at a turned-down MASTER keeps its
 * resolution, full scale stays where it was, and the dithered 16 bits carry no distortion that follows the tone.
 *   cc -O1 -Ifirmware/src -o build/host/audio_out_test tests/audio_out_test.c -lm && build/host/audio_out_test */
#include <math.h>
#include <stdio.h>
#include "audio_out.h"

#define N 44100
#define F0 (1000.0 * 4096.0 / 44100.0)          /* (a bin-centred tone over 4096 samples: no leakage) */

static int fails;
static void check(int ok, const char *what) { printf("%s  %s\n", ok ? "ok  " : "FAIL", what); if (!ok) fails++; }

/* the error's level against the ideal, dB relative to the codec's full scale */
static double err_db(const double *y, const double *ideal, int n)
{
    double e = 0;
    int i;
    for (i = 0; i < n; i++) e += (y[i] - ideal[i]) * (y[i] - ideal[i]);
    return 10.0 * log10(e / n + 1e-30);
}

/* the strongest harmonic (2..9) of the tone in y, dB relative to the codec's full scale (a DFT at each) */
static double harm_db(const double *y, int n)
{
    double worst = -400;
    int h, i;
    for (h = 2; h <= 9; h++) {
        double re = 0, im = 0, w = 2.0 * M_PI * F0 * h / 4096.0, a;
        for (i = 0; i < n; i++) { re += y[i] * cos(w * i); im += y[i] * sin(w * i); }
        a = 20.0 * log10(2.0 * sqrt(re * re + im * im) / n + 1e-30);
        if (a > worst) worst = a;
    }
    return worst;
}

int main(void)
{
    static double ideal[N], y_old[N], y_new[N], u_trunc[N], u_dith[N];
    const int32_t m12 = 410;                    /* MASTER at -20 dB */
    const double fs = AUDIO_WORD_FS;
    uint32_t seed = 1u;
    int i;
    for (i = 0; i < N; i++) {
        double x = 0.05 * sin(2.0 * M_PI * F0 * i / 4096.0);   /* -26 dBFS out of the app */
        int32_t q = (int32_t)lrint(x * 32767.0), old = (q * m12) >> 12, w = audio_word(q, m12);
        ideal[i] = q * (double)m12 / 4096.0 / 32767.0;
        y_old[i] = (double)(old << 7) / fs;     /* (before: a 16-bit cut after the volume) */
        y_new[i] = w / fs;
        u_trunc[i] = (double)(w >> 7) / 32767.0;
        u_dith[i] = (double)audio_s16(w, &seed) / 32767.0;
    }
    {
        double eo = err_db(y_old, ideal, N), en = err_db(y_new, ideal, N);
        printf("codec, MASTER -20 dB: the error before %.1f dB, now %.1f dB\n", eo, en);
        check(en < eo - 20.0, "the codec's word keeps 20 dB more resolution at MASTER -20 dB");
    }
    check(audio_word(32767, 4096) == 32767 << 7 && audio_word(-32767, 4096) == -(32767 << 7), "full scale as before");
    check(audio_word(0, 4096) == 0, "silence is silence");
    check(audio_word(99999, 4096) == AUDIO_WORD_FS && audio_word(-99999, 4096) == -AUDIO_WORD_FS, "more than full scale is clipped");
    {
        double ht = harm_db(u_trunc, 4096 * 8), hd = harm_db(u_dith, 4096 * 8);
        printf("USB 16 bits: the strongest harmonic truncated %.1f dB, dithered %.1f dB\n", ht, hd);
        check(hd < ht - 6.0, "the dither takes the rounding's distortion away");
        check(err_db(u_dith, ideal, N) < -90.0, "the dither's hiss stays under -90 dBFS");
    }
    {
        int32_t lo = 0, hi = 0;
        for (i = 0; i < 100000; i++) {
            int32_t v = audio_s16(0x7FFFFFFF >> 8, &seed);
            if (v > hi) hi = v;
            v = audio_s16(-AUDIO_WORD_FS, &seed);
            if (v < lo) lo = v;
        }
        check(hi <= 32767 && lo >= -32768, "no wrap at the rails");
    }
    return fails != 0;
}
