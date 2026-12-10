/* SPDX-License-Identifier: GPL-3.0-only
 * How far apart renders of one phrase sound (tests/knob_check.py): each WAV's 5.0 .. 9.0 s cut into 2048-sample
 * frames (Hann, a hop of 1024), the power of each frame in third-octave bands from 50 Hz to 16 kHz in dB (floored at
 * -75 dBFS), for the middle (L + R) / 2 and the side (L - R) / 2. The distance of two renders: the mean |dB| difference
 * over the frames and bands either of them has above the floor, the middle's plus half the side's. Two renders of the
 * same patch are 0.000 dB apart (the host is deterministic); about 1 dB is the least an A/B shows, 3 dB plainly.
 *   knob_meter a.wav b.wav ...   prints the matrix of distances, a row a file */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FS 44100
#define N 2048
#define HOP 1024
#define T0 5.0
#define T1 9.0
#define FLOOR (-75.0)
#define NB 25                                   /* 50 Hz * 2^(k / 3), k 0..24: up to 12.7 kHz centres */
#define NF 170                                 /* frames in T0 .. T1: (4 s x FS - N) / HOP */

typedef struct { double b[2][NF][NB]; } feat_t;

static void fft(double *re, double *im, int n)  /* in place, radix 2 */
{
    int i, j, k, m;
    for (i = 1, j = 0; i < n; i++) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { double t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    for (m = 2; m <= n; m <<= 1) {
        double a = -2 * M_PI / m;
        for (k = 0; k < n; k += m)
            for (j = 0; j < m / 2; j++) {
                double wr = cos(a * j), wi = sin(a * j);
                double xr = re[k + j + m / 2] * wr - im[k + j + m / 2] * wi, xi = re[k + j + m / 2] * wi + im[k + j + m / 2] * wr;
                re[k + j + m / 2] = re[k + j] - xr; im[k + j + m / 2] = im[k + j] - xi;
                re[k + j] += xr; im[k + j] += xi;
            }
    }
}

static int load(const char *path, feat_t *f)
{
    static int16_t pcm[2 * FS * 12];
    static double re[N], im[N], win[N];
    uint8_t h[44];
    size_t n;
    int fr, c, i, k, a = (int)(T0 * FS);
    double ws = 0;
    FILE *fp = fopen(path, "rb");
    if (!fp || fread(h, 1, 44, fp) != 44) { perror(path); return -1; }   /* (tests/host.c writes a plain 44-byte header) */
    n = fread(pcm, 4, FS * 12, fp);
    fclose(fp);
    if (n < (size_t)(a + (NF - 1) * HOP + N)) { fprintf(stderr, "%s: too short\n", path); return -1; }
    for (i = 0; i < N; i++) { win[i] = 0.5 - 0.5 * cos(2 * M_PI * i / (N - 1)); ws += win[i] * win[i]; }
    for (c = 0; c < 2; c++)
        for (fr = 0; fr < NF; fr++) {
            for (i = 0; i < N; i++) {
                int s = a + fr * HOP + i;
                double l = pcm[2 * s] / 32768.0, r = pcm[2 * s + 1] / 32768.0;
                re[i] = (c ? (l - r) : (l + r)) / 2 * win[i];
                im[i] = 0;
            }
            fft(re, im, N);
            for (k = 0; k < NB; k++) {
                double fc = 50 * pow(2, k / 3.0), lo = fc / pow(2, 1 / 6.0), hi = fc * pow(2, 1 / 6.0), p = 0;
                int bin;
                for (bin = 1; bin < N / 2; bin++) {
                    double f0 = (double)bin * FS / N;
                    if (f0 >= lo && f0 < hi) p += re[bin] * re[bin] + im[bin] * im[bin];
                }
                p /= ws * N / 4;
                f->b[c][fr][k] = p > 0 ? fmax(10 * log10(p), FLOOR) : FLOOR;
            }
        }
    return 0;
}

static double dist(const feat_t *a, const feat_t *b)
{
    double d[2];
    int c, fr, k;
    for (c = 0; c < 2; c++) {
        double s = 0;
        long n = 0;
        for (fr = 0; fr < NF; fr++)
            for (k = 0; k < NB; k++) {
                double u = a->b[c][fr][k], v = b->b[c][fr][k];
                if (u > FLOOR + 1 || v > FLOOR + 1) { s += fabs(u - v); n++; }
            }
        d[c] = n ? s / n : 0;
    }
    return d[0] + 0.5 * d[1];
}

int main(int argc, char **argv)
{
    int n = argc - 1, i, j;
    feat_t *f = calloc((size_t)(n > 0 ? n : 1), sizeof *f);
    if (n < 2 || !f) { fprintf(stderr, "knob_meter a.wav b.wav ...\n"); return 2; }
    for (i = 0; i < n; i++) if (load(argv[1 + i], &f[i])) return 1;
    for (i = 0; i < n; i++) {
        for (j = 0; j < n; j++) printf("%s%.3f", j ? " " : "", dist(&f[i], &f[j]));
        printf("\n");
    }
    return 0;
}
