/* SPDX-License-Identifier: GPL-3.0-only */
/* Helios: the voice's arithmetic, measured on the firmware's own code (helios_dsp.h, helios_voice.h; the study
 * docs/research/hifi-voice.md): the oscillators' aliasing; the filters' cutoff, quiet signals and tails; the sine's
 * purity; X-MOD keeps OSC1's pitch.
 *   cc -O1 -Wall -Ifirmware/src -Ifirmware/gen -o build/host/voice_test tests/voice_test.c -lm && build/host/voice_test */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "helios_voice.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static cv_patch_t patch;

static void voice_reset(void)
{
    memset(&cv, 0, sizeof cv);
    cv_init();
    patch = CV_HELIOS;
    patch.v[CP_VINTAGE] = 0;
    cv_p = &patch;
    cv.pw1 = cv.pw2 = (64u << 25) + (1u << 24);   /* (HeliOS's WIDTH, as cv_block sets it) */
}

/* X-MOD: OSC2 an octave over OSC1 (a saw, HeliOS's pulse, both) moves OSC1's step; the mean of that step is the pitch
 * OSC1 plays, and it must stay its note's (the interval is the timbre: paraphonic-voice 3.2). Where the step is not
 * limited: the term within 15/16 of the step, XMOD up to ~115 for a saw or a pulse (their band-limited edges overshoot
 * ~9 %), ~85 for both (twice the swing); past that the limit bends the FM and the pitch with it (XMOD 120: up to +3
 * cents on a pulse at C7; 127: up to +12) */
static void test_xmod_pitch(void)
{
    static const uint32_t NOTES[] = {36, 60, 84, 96}, XMODS[] = {32, 80, 112};
    static const uint32_t WAVES[] = {CW_SAW, CW_PLS, CW_BOTH};
    uint32_t w, k, x;
    double worst = 0;
    for (w = 0; w < 3; w++)
        for (k = 0; k < sizeof NOTES / sizeof NOTES[0]; k++)
            for (x = 0; x < (WAVES[w] == CW_BOTH ? 2u : 3u); x++) {
                int32_t buf[2 * CTL];
                uint32_t b, ph;
                double sum = 0, c;
                voice_reset();
                patch.v[CP_O2_WAVE] = (uint8_t)WAVES[w];
                patch.v[CP_XMOD] = (uint8_t)XMODS[x];
                cv.inc1 = pitch_inc((int32_t)NOTES[k] * 256);
                cv.inc2 = pitch_inc((int32_t)(NOTES[k] + 12u) * 256);
                for (b = 0; b < 2048; b++) cv_render_block(buf);   /* (settled: the DC's follower too) */
                for (b = 0; b < 55125; b++) {   /* 20 s: OSC1's phase, unwrapped block by block (a window's
                                                 * part of a modulator's period moves the mean: at C2 over 1.5 s,
                                                 * ~0.9 cent; over 20 s, under 0.07) */
                    ph = cv.o1.ph;
                    cv_render_block(buf);
                    sum += (double)(uint32_t)(cv.o1.ph - ph);
                }
                c = 1200.0 * log2(sum / (55125.0 * CTL) / cv.inc1);
                if (fabs(c) > fabs(worst)) worst = c;
                CHECK(fabs(c) <= 0.5, "X-MOD %u, OSC2 wave %u, OSC1 at MIDI %u: OSC1 plays %+.2f cents off its note",
                      XMODS[x], WAVES[w], NOTES[k], c);
            }
    printf("X-MOD: OSC1's pitch within %.2f cents of its note (saw, pulse an octave up, XMOD 32..112; both, 32..80; C2..C7)\n",
           fabs(worst));
}

/* the power of x[0..n) at bin k (an exact DFT bin: the signal periodic in n) */
static double bin_power(const int32_t *x, uint32_t n, uint32_t k)
{
    double re = 0, im = 0;
    uint32_t i;
    for (i = 0; i < n; i++) {
        double a = 2.0 * M_PI * (double)((uint64_t)k * i % n) / n;
        re += x[i] * cos(a);
        im -= x[i] * sin(a);
    }
    return re * re + im * im;
}

/* sine() (SINE, SUB OSC, the hall's sways, the screen): its harmonics 2..10 under -100 dB of the fundamental */
static void test_sine(void)
{
    enum { N = 65536, K = 41 };                 /* (41 cycles in N: the phase's fractions over 64 places) */
    static int32_t x[N];
    uint32_t i, h;
    double p1, ph = 0;
    for (i = 0; i < N; i++) x[i] = sine((uint32_t)(i * (K << 16)));
    p1 = bin_power(x, N, K);
    for (h = 2; h <= 10; h++) ph += bin_power(x, N, K * h);
    CHECK(10 * log10(ph / p1) < -100, "sine(): harmonics at %.1f dB", 10 * log10(ph / p1));
    printf("sine(): harmonics 2..10 at %.1f dB\n", 10 * log10(ph / p1));
}

/* a filter's gain (dB) at f = K FS / N exactly, for a sine of amplitude amp, after 0.5 s to settle */
enum { FN = 65536 };
static double filt_gain(uint32_t ladder, int32_t cut8, int32_t k, uint32_t K, double amp)
{
    static int32_t y[FN];
    lad_coef_t lc;
    lad_state_t ls = {{0}};
    svf_coef_t sc;
    svf_state_t ss = {0, 0};
    uint32_t i;
    double re = 0, im = 0, w = 2.0 * M_PI * K / FN;
    if (ladder) lad_coef(&lc, cut8, k); else svf_coef(&sc, cut8, k);
    for (i = 0; i < 22050u + FN; i++) {
        int32_t x = (int32_t)lrint(amp * sin(w * i)), out, lp, bp, hp;
        if (ladder) out = lad_step(&lc, &ls, x);
        else { svf_step(&sc, &ss, x, &lp, &bp, &hp); out = lp; }
        if (i >= 22050u) y[i - 22050u] = out;
    }
    for (i = 0; i < FN; i++) { re += y[i] * cos(w * (i + 22050u)); im += y[i] * sin(w * (i + 22050u)); }
    return 20.0 * log10(2.0 * sqrt(re * re + im * im) / FN / amp);
}

/* the filters at their cutoff: the ladder (RESO 0) -12.04 dB (four poles at -3.01), the SVF (Q 0.5) -6.02 dB, both
 * exact at the cutoff (trapezoidal, prewarped); 10 cents off is 0.1 dB on the ladder, 0.05 on the SVF. A quiet input
 * (-50 dB) too, and a tail ends in silence (in Q12, OberVave's: -295 cents at 50 Hz, a quiet 50 Hz 55 dB off, states
 * stuck up to 1256 LSB: docs/research/hifi-voice.md 2.1) */
static void test_filters(void)
{
    static const double HZ[] = {20, 30, 50, 80, 120, 200, 500, 1000, 2000};
    uint32_t i, f;
    double worst[2] = {0, 0}, quiet = 0;
    for (f = 0; f < 2; f++)
        for (i = 0; i < sizeof HZ / sizeof HZ[0]; i++) {
            uint32_t K = (uint32_t)lrint(HZ[i] * FN / 44100.0);
            double fr = K * 44100.0 / FN, want = f ? -12.0412 : -6.0206;
            int32_t cut8 = (int32_t)lrint(256.0 * 12.0 * log2(fr / (440.0 * pow(2.0, -69.0 / 12.0))));
            double g = filt_gain(f, cut8, f ? 0 : 8192, K, 8000.0) - want;
            double q = filt_gain(f, cut8, f ? 0 : 8192, K, 100.0) - want;
            if (fabs(g) > fabs(worst[f])) worst[f] = g;
            if (fabs(q) > fabs(quiet)) quiet = q;
            CHECK(fabs(g) <= (f ? 0.1 : 0.05), "%s at %.1f Hz: %+.3f dB off its gain at the cutoff", f ? "ladder" : "SVF", fr, g);
            CHECK(fabs(q) <= 0.3, "%s at %.1f Hz, a quiet input: %+.3f dB off", f ? "ladder" : "SVF", fr, q);
        }
    printf("filters at their cutoff, 20 Hz .. 2 kHz: the ladder within %.3f dB, the SVF %.3f dB; a quiet input %.3f dB\n",
           fabs(worst[1]), fabs(worst[0]), fabs(quiet));
    {                                           /* a tail: a loud note at a 30 Hz cutoff, then 2 s of silence */
        lad_coef_t lc;
        lad_state_t ls = {{0}};
        svf_coef_t sc;
        svf_state_t ss = {0, 0};
        int32_t yl = 0, lp = 0, bp, hp, cut8 = (int32_t)lrint(256.0 * 12.0 * log2(30.0 / 8.1758));
        lad_coef(&lc, cut8, 2048);
        svf_coef(&sc, cut8, 4096);
        for (i = 0; i < 44100u * 3u; i++) {
            int32_t x = i < 22050u ? ((int32_t)(i * 300u % 65536u) - 32768) : 0;
            yl = lad_step(&lc, &ls, x);
            svf_step(&sc, &ss, x, &lp, &bp, &hp);
        }
        CHECK(yl > -3 && yl < 3 && lp > -3 && lp < 3, "a tail at a 30 Hz cutoff ends at ladder %d, SVF %d", yl, lp);
        printf("a tail at a 30 Hz cutoff, 2.5 s on: the ladder at %d, the SVF at %d\n", yl, lp);
    }
}

static void fft(double *re, double *im, uint32_t n)   /* in place, radix 2 */
{
    uint32_t i, j, k, m;
    for (i = 1, j = 0; i < n; i++) {
        for (k = n >> 1; j & k; k >>= 1) j ^= k;
        j |= k;
        if (i < j) { double t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    for (m = 2; m <= n; m <<= 1) {
        double a = -2.0 * M_PI / m;
        for (i = 0; i < n; i += m)
            for (k = 0; k < m / 2; k++) {
                double c = cos(a * k), sn = sin(a * k);
                double xr = re[i + k + m / 2] * c - im[i + k + m / 2] * sn, xi = re[i + k + m / 2] * sn + im[i + k + m / 2] * c;
                re[i + k + m / 2] = re[i + k] - xr; im[i + k + m / 2] = im[i + k] - xi;
                re[i + k] += xr; im[i + k] += xi;
            }
    }
}

/* the oscillators' aliasing (the study's measure, docs/research/hifi-voice.md 2.2): a saw at a note through osc_step,
 * the power off its harmonics under 5 kHz against the whole (Blackman-Harris, +-6 bins a harmonic), and its
 * harmonics from 10 to 16 kHz against an ideal saw's (dB, their mean) */
static void saw_alias(uint32_t note, double *alias5k, double *top)
{
    enum { N = 65536 };
    static double re[N], im[N];
    osc_t o;
    uint32_t i, inc = pitch_inc((int32_t)note * 256), k, nh = 0;
    double f0 = (double)inc * 44100.0 / 4294967296.0, tot = 0, off = 0, sum = 0;
    memset(&o, 0, sizeof o);
    for (i = 0; i < 4096u; i++) osc_step(&o, inc, inc >> 15, 0, CW_SAW, -65536, -1);
    for (i = 0; i < N; i++) {
        double x = 2.0 * M_PI * i / (N - 1);
        re[i] = osc_step(&o, inc, inc >> 15, 0, CW_SAW, -65536, -1)
              * (0.35875 - 0.48829 * cos(x) + 0.14128 * cos(2 * x) - 0.01168 * cos(3 * x));
        im[i] = 0;
    }
    fft(re, im, N);
    for (k = 1; k < N / 2; k++) {
        double p = re[k] * re[k] + im[k] * im[k], fk = k * 44100.0 / N, h = fk / f0;
        tot += p;
        if (fk < 5000 && fabs(h - lrint(h)) * f0 > 6 * 44100.0 / N) off += p;
    }
    for (k = 1; k * f0 < 16000; k++) {
        double pk = 0;
        int32_t b = (int32_t)lrint(k * f0 * N / 44100.0), j;
        if (k * f0 < 10000) continue;
        for (j = b - 6; j <= b + 6; j++) pk += re[j] * re[j] + im[j] * im[j];
        /* (an ideal saw's harmonic k: 65536 / (pi k); its power over the window's bins, one side: N^2 A^2 / 4 x the
         * window's mean square, 0.2580) */
        sum += 10 * log10(pk / (pow(65536.0 / (M_PI * k), 2) / 4.0 * N * N * 0.2580));
        nh++;
    }
    *alias5k = 10 * log10(off / tot);
    *top = nh ? sum / nh : 0;
}

/* the 8-tap BLEP: under 5 kHz a saw at C6 and C7 aliases at -85 dB or under (-90, -88; the 2-point polyBLEP: -70,
 * -65), and its top is within 1.5 dB of an ideal saw's (-0.9; 2-point: -2.6) */
static void test_blep(void)
{
    static const uint32_t NOTES[] = {84, 96};
    uint32_t i;
    for (i = 0; i < 2; i++) {
        double a, t;
        saw_alias(NOTES[i], &a, &t);
        CHECK(a <= -85, "saw at MIDI %u: aliasing under 5 kHz %.1f dB", NOTES[i], a);
        CHECK(fabs(t) <= 1.5, "saw at MIDI %u: its top %+.2f dB from an ideal saw's", NOTES[i], t);
        printf("saw at MIDI %u: aliasing under 5 kHz %.1f dB, its top (10..16 kHz) %+.2f dB from an ideal saw's\n",
               NOTES[i], a, t);
    }
}

/* WIDTH shapes SAW (double/hollow 8-tap BLEP), TRI (sine wavefolder) and SINE (zero-DC phase distortion);
 * centre (PW_CENTER) matches pw = 0 bit for bit, and both sides of centre are distinct and bounded */
static void test_wave_shape(void)
{
    static const uint32_t WAVES[] = {CW_SAW, CW_SINE, CW_TRI};
    uint32_t w, i, inc = pitch_inc(60 * 256);
    for (w = 0; w < 3; w++) {
        osc_t o0 = {0}, oc = {0}, ol = {0}, oh = {0};
        int32_t hw = WAVES[w] == CW_SAW ? -65536 : 0;
        int64_t dl = 0, dh = 0, d_lh = 0;
        for (i = 0; i < 1024; i++) {
            int32_t y0 = osc_step(&o0, inc, inc >> 15, 0, WAVES[w], hw, -1);
            int32_t yc = osc_step(&oc, inc, inc >> 15, PW_CENTER, WAVES[w], hw, -1);
            int32_t yl = osc_step(&ol, inc, inc >> 15, 16u << 25, WAVES[w], hw, -1);
            int32_t yh = osc_step(&oh, inc, inc >> 15, 112u << 25, WAVES[w], hw, -1);
            CHECK(y0 == yc, "wave %u: PW_CENTER differs from pw=0 at %u (%d vs %d)", WAVES[w], i, yc, y0);
            CHECK(yl > -80000 && yl < 80000 && yh > -80000 && yh < 80000, "wave %u: shaped sample out of range", WAVES[w]);
            dl += (int64_t)(yl - yc) * (yl - yc);
            dh += (int64_t)(yh - yc) * (yh - yc);
            d_lh += (int64_t)(yl - yh) * (yl - yh);
        }
        CHECK(dl > 1000000 && dh > 1000000 && d_lh > 1000000, "wave %u: WIDTH did not shape both sides", WAVES[w]);
    }
    /* DIODE 18 dB ladder: bounded on hot resonant input and settles to silence below self-oscillation */
    {
        lad_coef_t lc;
        lad_state_t ls = {{0}};
        int32_t y = 0, cut8 = (int32_t)lrint(256.0 * 12.0 * log2(200.0 / 8.1758));
        lad_coef(&lc, cut8, 2500);
        for (i = 0; i < 44100u * 3u; i++) {
            int32_t x = i < 22050u ? ((int32_t)(i * 300u % 65536u) - 32768) : 0;
            y = lad_diode_step(&lc, &ls, x);
            CHECK(y > -131072 && y < 131072, "DIODE out of bounds: %d", y);
        }
        CHECK(y > -5 && y < 5, "DIODE tail did not settle: %d", y);
    }
    printf("wave shaping (SAW/SINE/TRI) and DIODE filter: ok\n");
}

int main(void)
{
    test_blep();
    test_filters();
    test_sine();
    test_xmod_pitch();
    test_wave_shape();
    if (fails) { printf("voice: %d FAILED\n", fails); return 1; }
    puts("voice: ok");
    return 0;
}
