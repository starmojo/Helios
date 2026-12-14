/* SPDX-License-Identifier: GPL-3.0-only */
/* Helios's own DSP code on the host, for docs/research/hifi-voice.md. It includes firmware/src/helios_dsp.h itself, so
 * the "current" variants below ARE the firmware's oscillators, drive curve, ladder, SVF and knee, at int32 resolution
 * (no 16-bit output in the way). The other variants are research sketches for the report, not Helios code.
 *   cc -O2 -Ifirmware/src -Ifirmware/gen -o build/research/hifi_bench docs/research/hifi/bench.c -lm
 *   build/research/hifi_bench <mode> OUT args...      (docs/research/hifi/lab.py runs it; OUT gets int32 samples)
 *   valgrind --tool=callgrind --toggle-collect='run_*' build/research/hifi_bench ...   (instructions a sample)
 * Modes:
 *   osc OUT wave note kern n [snote] [sync] [xq]   one oscillator (wave 1 saw, 2 pulse, 3 both, 4 sine, 5 tri) at MIDI
 *        note (fractional); kern 0 the firmware's osc_step, 1 the same 2-point BLEP rebuilt on the bench's event ring
 *        (a check: equal to 0 bit for bit), 2 a 4-point cubic B-spline BLEP, 3 an 8-tap windowed-sinc BLEP table.
 *        snote: OSC1's note; sync 1: the output is OSC2 hard-synced to OSC1; xq > 0: the output is OSC1, OSC2 (at
 *        snote) its linear FM as cv_render_block does it (xq = XMOD^2 >> 7)
 *   chain OUT n note1 note2 w1 w2 drive reso cutq8 ftype kern knee filt os [xq] [sync]
 *        the voice's tone path as cv_render_block runs it, without envelopes: two oscillators at BLEND 64, DRIVE's
 *        curve (ADAA), its DC blocker, the ladder (ftype 0) or the SVF (1), the knee, its DC blocker. knee 0 the
 *        firmware's, 1 ADAA on the knee's excess (a sketch), 2 none (x 0.5, linear). filt 0 the firmware's filter, 1 its
 *        coefficients in Q24 (states as now), 2 Q24 and states with 8 more bits, 3 the firmware's coefficients and states
 *        with 8 more bits (the states' share of the error alone). os 1 or 2: 2x oversampling of all of
 *        it, the oscillators run at 88.2 kHz, a 23-tap half-band down
 *   filt OUT IN ftype cutq8 k filt                an int32 input file through one filter at fixed coefficients
 *        (ftype 0 ladder, k = k10; 1 SVF, k = damping Q12)
 *   sweep OUT IN ftype k upd hi lo tau            the input through a filter whose cutoff falls from hi to lo (Q8)
 *        exponentially (tau in samples): upd 0 coefficients per 16-frame block (the firmware), 1 every sample (the
 *        reference), 2 per block, each coefficient drawn as a line across the block (a sketch)
 *   zip OUT what upd [top]                        a knob turned fast (30 steps a second) on a 110 Hz sine: what 0 DRIVE,
 *        1 BLEND, from 0 to top; upd 0 stepped at the block (the firmware), 1 a line across the block, 2 a 23 ms slew
 *        (as CUTOFF has), 3 held at top all along (the floor the curve makes by itself)
 *   sine OUT kind                                 1 s of a 1 kHz sine: kind 0 the firmware's sine(), 1 a 1024-entry
 *        table read with linear interpolation (a sketch)
 *   coef OUT                                      the ladder's and the SVF's coefficients for every cutoff step
 *   blep OUT                                      the 4-point and 8-tap kernels' residuals (for the report's figure) */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "helios_dsp.h"

#define FS 44100
/* the oscillators' levels from BLEND, as helios_voice.h (which needs the whole app to include) */
#define CV_LVL 91
static inline int32_t cv_lvl1(uint32_t mix) { return CV_LVL * (int32_t)(mix > 63u ? 127u - mix : 64u) >> 6; }
static inline int32_t cv_lvl2(uint32_t mix) { return CV_LVL * (int32_t)(mix < 64u ? mix : 64u) >> 6; }

/* ------------------------------------------------------------------------------------------------- output */
static int32_t *obuf;
static long on;
static void put(int32_t v) { obuf[on++] = v; }
static void save(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fwrite(obuf, 4, (size_t)on, f);
    fclose(f);
}
static int32_t *load(const char *path, long *n)
{
    FILE *f = fopen(path, "rb");
    int32_t *b;
    if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); *n = ftell(f) / 4; fseek(f, 0, SEEK_SET);
    b = malloc((size_t)*n * 4);
    if (fread(b, 4, (size_t)*n, f) != (size_t)*n) exit(1);
    fclose(f);
    return b;
}

/* ------------------------------------------------------------------------------------------------- BLEP kernels
 * A jump of h at t (Q15, 0..32767 = 0..1 sample) before the current sample n, as osc_event has it, corrects the
 * samples n+j by h * R_j(t). The firmware's 2-point kernel (the integrated linear B-spline) touches n-1 and n, so its
 * output is one sample late; the cubic B-spline touches n-2..n+1 (two late); the 8-tap table n-4..n+3 (four late). */
enum { K_FW, K_B2, K_B4, K_S8 };
#define S8_PH 64
static int32_t S8[S8_PH + 1][8];                /* R_j(t) for j = -4..3, t = i / 64, Q15 */

static double i0(double x)                      /* the modified Bessel function I0, by its series */
{
    double t = 1, sum = 1, q = x * x / 4;
    int k;
    for (k = 1; k < 40; k++) { t *= q / ((double)k * k); sum += t; }
    return sum;
}

static double s8_h(double u)                    /* a Kaiser-windowed sinc (beta 8), cutoff 0.45 of the rate, |u| < 4 */
{
    double x = u / 4;
    if (fabs(x) >= 1) return 0;
    return (u == 0 ? 0.9 : sin(M_PI * 0.9 * u) / (M_PI * u)) * i0(8 * sqrt(1 - x * x)) / i0(8);
}

static void s8_init(void)                       /* the kernel's running integral on a fine grid, read at x = j + t */
{
    enum { M = 4096 };
    static double C[8 * M + 1];
    int i, j, m;
    C[0] = 0;
    for (m = 0; m < 8 * M; m++) C[m + 1] = C[m] + s8_h(-4 + (m + 0.5) / M) / M;
    for (i = 0; i <= S8_PH; i++)
        for (j = -4; j < 4; j++) {
            double x = j + (double)i / S8_PH;
            S8[i][j + 4] = (int32_t)lrint(32768 * (C[(int)lrint((x + 4) * M)] / C[8 * M]
                                                   - (i < S8_PH ? x >= 0 : x > 0)));   /* (the last row: t -> 1 from below) */
        }
}

typedef struct {
    uint32_t ph;
    int32_t prev;                               /* this sample so far (the X-MOD source, as osc_t's prev) */
    int64_t ring[16];                           /* the samples, naive + corrections, around n */
    uint32_t n;
} posc_t;
static int KERN;

static void p_event(posc_t *o, int32_t h, int32_t t)
{
    int64_t *r = o->ring;
    uint32_t n = o->n;
    if (KERN != K_B2) t = clampi(t, 0, 32767);   /* (ph / d can reach 32768: osc_event takes it, a table does not) */
    if (KERN == K_B2) {                         /* osc_event exactly */
        int32_t u = 32767 - t, h16 = h >> 4;
        r[(n - 1) & 15] += (h16 * ((t * t) >> 15)) >> 12;
        r[n & 15] -= (h16 * ((u * u) >> 15)) >> 12;
    } else if (KERN == K_B4) {                  /* the cubic B-spline's integral less the step, at x = j + t */
        int64_t a = t, b = 32768 - t, a2 = a * a >> 15, a3 = a2 * a >> 15, a4 = a3 * a >> 15;
        int64_t b2 = b * b >> 15, b3 = b2 * b >> 15, b4 = b3 * b >> 15;
        int64_t rm2 = a4 / 24, rp1 = -b4 / 24;
        int64_t rm1 = (12 * 32768 - 16 * b + 8 * b3 - 3 * b4) / 24;
        int64_t r0 = -(12 * 32768 - 16 * a + 8 * a3 - 3 * a4) / 24;
        r[(n - 2) & 15] += (h * rm2) >> 15;
        r[(n - 1) & 15] += (h * rm1) >> 15;
        r[n & 15] += (h * r0) >> 15;
        r[(n + 1) & 15] += (h * rp1) >> 15;
    } else {                                    /* the table, read between its 64 phases */
        int32_t i = t >> 9, f = t & 511, j;
        for (j = 0; j < 8; j++) {
            int64_t v = S8[i][j] + (((int64_t)(S8[i + 1][j] - S8[i][j]) * f) >> 9);
            r[(n + (uint32_t)j - 4u) & 15] += (h * v) >> 15;
        }
    }
}

static uint32_t p_late(void) { return KERN == K_B2 ? 1u : KERN == K_B4 ? 2u : 4u; }

/* osc_step's saw and pulse branches, its events sent to p_event */
static int32_t posc_step(posc_t *o, uint32_t inc, uint32_t d, uint32_t pw, uint32_t wave, int32_t hw, int32_t reset_t)
{
    uint32_t old = o->ph, ph = old + inc, late = p_late();
    int32_t cur, out;
    if (reset_t < 0 || !d) {
        cur = osc_naive(ph, pw, wave);
        o->ring[o->n & 15] += cur;
        if (ph < inc && d) p_event(o, hw, (int32_t)(ph / d));
        if ((wave & OSC_PLS) && ph + pw < inc && d) p_event(o, 65536, (int32_t)((ph + pw) / d));
    } else {
        uint32_t at = ph - d * (uint32_t)reset_t;
        int32_t t;
        ph = d * (uint32_t)reset_t;
        cur = osc_naive(ph, pw, wave);
        o->ring[o->n & 15] += cur;
        if (at < old) { t = (int32_t)(at / d) + reset_t; p_event(o, hw, t > 32767 ? 32767 : t); }
        if ((wave & OSC_PLS) && at + pw < old + pw) { t = (int32_t)((at + pw) / d) + reset_t; p_event(o, 65536, t > 32767 ? 32767 : t); }
        p_event(o, osc_naive(0, pw, wave) - osc_naive(at, pw, wave), reset_t);
    }
    o->ph = ph;
    o->prev = (int32_t)o->ring[o->n & 15];      /* (as osc_step's: this sample with its corrections so far) */
    (void)cur;
    out = (int32_t)o->ring[(o->n - late) & 15];
    o->ring[(o->n - late) & 15] = 0;
    o->n++;
    return out;
}

/* one oscillator either way: the firmware's (kern 0) or the bench's ring */
typedef struct { osc_t f; posc_t p; } anyosc_t;
static int32_t any_step(anyosc_t *o, uint32_t inc, uint32_t d, uint32_t pw, uint32_t wave, int32_t hw, int32_t rt)
{
    if (KERN == K_FW || wave >= OSC_SINE) return osc_step(&o->f, inc, d, pw, wave, hw, rt);
    return posc_step(&o->p, inc, d, pw, wave, hw, rt);
}
static uint32_t any_ph(anyosc_t *o, uint32_t wave) { return KERN == K_FW || wave >= OSC_SINE ? o->f.ph : o->p.ph; }
static int32_t any_prev(anyosc_t *o, uint32_t wave) { return KERN == K_FW || wave >= OSC_SINE ? o->f.prev : o->p.prev; }

static uint32_t note_inc(double note) { return pitch_inc((int32_t)lrint(note * 256)); }
static int32_t wave_hw(uint32_t w) { return (w & OSC_SAW ? -65536 : 0) + (w & OSC_PLS ? -65536 : 0); }

/* X-MOD on OSC1's step, as cv_render_block */
static uint32_t xmod_inc(uint32_t inc1, int32_t o2n, uint32_t xq)
{
    int32_t base = (int32_t)inc1;
    int32_t m = (int32_t)(inc1 >> 8 > 0x200000u ? 0x200000u : inc1 >> 8) * (((o2n >> 8) * (int32_t)xq) >> 6);
    return (uint32_t)(base + clampi(m, (int32_t)(inc1 >> 4) - base, 0x7f000000 - base));
}

__attribute__((noinline)) void run_osc(uint32_t wave, double note, long n, double snote, int sync, uint32_t xq)
{
    anyosc_t a, b;
    uint32_t inc2 = note_inc(note), inc1 = note_inc(snote > 0 ? snote : note), pw = 1u << 31;
    int32_t hw = wave_hw(wave), hws = wave_hw(OSC_SAW);
    long i;
    memset(&a, 0, sizeof a); memset(&b, 0, sizeof b);
    for (i = 0; i < n; i++) {
        if (sync) {                             /* a: OSC1 (a saw, the master), b: OSC2, synced, the output */
            int32_t rt = -1;
            uint32_t d1 = inc1 >> 15;
            any_step(&a, inc1, d1, pw, OSC_SAW, hws, -1);
            if (any_ph(&a, OSC_SAW) < inc1 && d1) rt = (int32_t)(any_ph(&a, OSC_SAW) / d1);
            put(any_step(&b, inc2, inc2 >> 15, pw, wave, hw, rt));
        } else if (xq) {                        /* a: OSC1 at note, the output; b: OSC2 (a saw) at snote, the modulator */
            uint32_t ie = xmod_inc(note_inc(note), any_prev(&b, OSC_SAW), xq);
            put(any_step(&a, ie, ie >> 15, pw, wave, hw, -1));
            any_step(&b, inc1, inc1 >> 15, pw, OSC_SAW, hws, -1);
        } else put(any_step(&a, inc2, inc2 >> 15, pw, wave, hw, -1));
    }
}

/* ------------------------------------------------------------------------------------------------- filters, Q24
 * Coefficients from the exact tan (computed here in double, per block: on the chip a finer table of G = g / (1 + g)
 * would do, with no division), states with SH more bits; 64-bit products (allowed on the chip), no 64-bit division */
typedef struct { int64_t G, G2, G3, G4, inv; int32_t k, gin, out, sh; } lq_t;
static double cut_hz(int32_t cut, double fs)
{
    double f;
    cut = clampi(cut, 0, 136 << 8);
    f = 440.0 * pow(2, (cut / 256.0 - 69) / 12);
    return f < 0.45 * fs ? f : 0.45 * fs;
}
static void lq_coef(lq_t *c, int32_t cut, int32_t k10, int sh, double fs)
{
    double g = tan(M_PI * cut_hz(cut, fs) / fs), G = g / (1 + g), k = k10 / 1024.0;
    c->G = llrint(G * 16777216.0); c->G2 = llrint(G * G * 16777216.0);
    c->G3 = llrint(G * G * G * 16777216.0); c->G4 = llrint(G * G * G * G * 16777216.0);
    c->inv = llrint(16777216.0 / (1 + k * G * G * G * G));
    c->k = k10; c->gin = 4096 - (k10 >> 1);
    c->out = (int32_t)(((uint32_t)(4096 + k10) << 10) / (uint32_t)c->gin);
    c->sh = sh;
}
static int32_t lq_step(const lq_t *c, int64_t *st, int32_t in)
{
    int64_t G = c->G, S1 = st[0] - ((G * st[0]) >> 24), S2 = st[1] - ((G * st[1]) >> 24);
    int64_t S3 = st[2] - ((G * st[2]) >> 24), S4 = st[3] - ((G * st[3]) >> 24), v, y, U;
    int32_t x = (in * c->gin) >> 12, sh = c->sh;
    int64_t X = (int64_t)x << sh;
    int64_t acc = ((c->G3 * S1 + c->G2 * S2 + G * S3) >> 24) + S4;
    int64_t y4 = ((((c->G4 * X) >> 24) + acc) * c->inv) >> 24;
    int64_t fb = (c->k * y4) >> 10;
    int64_t lim = (int64_t)131071 * c->k >> 10 << sh;
    int64_t arg;
    fb = fb > lim ? lim : fb < -lim ? -lim : fb;
    arg = (X - fb) >> sh;
    U = (int64_t)sat_tanh((int32_t)arg) << sh;
    v = ((U - st[0]) * G) >> 24; y = v + st[0]; st[0] = y + v;
    v = ((y - st[1]) * G) >> 24; y = v + st[1]; st[1] = y + v;
    v = ((y - st[2]) * G) >> 24; y = v + st[2]; st[2] = y + v;
    v = ((y - st[3]) * G) >> 24; y = v + st[3]; st[3] = y + v;
    return (int32_t)(((y >> sh) * c->out) >> 10);
}

typedef struct { int64_t a1, a2, a3; int32_t k, sh; } sq_t;
static void sq_coef(sq_t *c, int32_t cut, int32_t k, int sh, double fs)
{
    double g = tan(M_PI * cut_hz(cut, fs) / fs), kk = k / 4096.0, den = 1 + g * (g + kk), a1;
    if (den < 1.0 / 64) den = 1.0 / 64;
    a1 = 1 / den;
    c->a1 = llrint(a1 * 16777216.0); c->a2 = llrint(a1 * g * 16777216.0); c->a3 = llrint(a1 * g * g * 16777216.0);
    c->k = k; c->sh = sh;
}
static void sq_step(const sq_t *c, int64_t *s, int32_t in, int32_t *lp, int32_t *hp)
{
    int sh = c->sh;
    int64_t I = (int64_t)in << sh, v3 = I - s[1], v1 = (c->a1 * s[0] + c->a2 * v3) >> 24;
    int64_t v2 = s[1] + ((c->a2 * s[0] + c->a3 * v3) >> 24), n1 = 2 * v1 - s[0], n1s = n1 >> sh;
    s[0] = (uint32_t)(n1s + 24576) < 49152u ? n1 : (int64_t)(softclip((int32_t)(n1s >> 1)) * 2) << sh;
    s[1] = 2 * v2 - s[1];
    *lp = (int32_t)(v2 >> sh);
    *hp = (int32_t)((I - ((c->k * v1) >> 12) - v2) >> sh);
}

/* one filter of either kind, any variant */
typedef struct {
    int ftype, filt;
    lad_coef_t lc; lad_state_t ls; svf_coef_t sc; svf_state_t ss;
    lq_t lq; sq_t sq; int64_t st[4];
} flt_t;
static void flt_coef(flt_t *f, int32_t cut, int32_t k, double fs)
{
    int sh = f->filt >= 2 ? 8 : 0;
    if (fs > FS) cut -= 12 * 256;               /* (an octave down the table is the same g at twice the rate) */
    if (f->filt == 3) {                         /* the firmware's own coefficients, the states with 8 more bits */
        if (f->ftype == 0) {
            lad_coef(&f->lc, cut, k);
            f->lq.G = (int64_t)f->lc.G << 12; f->lq.G2 = (int64_t)f->lc.G2 << 12; f->lq.G3 = (int64_t)f->lc.G3 << 12;
            f->lq.G4 = (int64_t)f->lc.G4 << 12; f->lq.inv = (int64_t)f->lc.inv << 12;
            f->lq.k = f->lc.k; f->lq.gin = f->lc.gin; f->lq.out = f->lc.out; f->lq.sh = sh;
        } else {
            svf_coef(&f->sc, cut, k);
            f->sq.a1 = (int64_t)f->sc.a1 << 11; f->sq.a2 = (int64_t)f->sc.a2 << 11; f->sq.a3 = (int64_t)f->sc.a3 << 11;
            f->sq.k = k; f->sq.sh = sh;
        }
        return;
    }
    if (f->ftype == 0) { if (f->filt) lq_coef(&f->lq, cut + (fs > FS ? 3072 : 0), k, sh, fs); else lad_coef(&f->lc, cut, k); }
    else { if (f->filt) sq_coef(&f->sq, cut + (fs > FS ? 3072 : 0), k, sh, fs); else svf_coef(&f->sc, cut, k); }
}
static int32_t flt_step(flt_t *f, int32_t x)
{
    int32_t lp, bp, hp;
    if (f->ftype == 0) return f->filt ? lq_step(&f->lq, f->st, x) : lad_step(&f->lc, &f->ls, x);
    if (f->filt) { sq_step(&f->sq, f->st, x, &lp, &hp); return lp; }
    svf_step(&f->sc, &f->ss, x, &lp, &bp, &hp);
    return lp;
}

/* ------------------------------------------------------------------------------------------------- the knee, ADAA'd
 * knee(x) = x + e(x), e the excess (0 inside +-32768, softclip(a - 32768) - (a - 32768) past it, odd). The mean of
 * e over [x0, x] by its antiderivative E (even): |e'| <= 1, so |E(x) - E(x0)| <= |x - x0| and the shift-to-32-bit
 * division of tanh_adaa works for it too (done here with 64-bit values, then the same 32-bit divide) */
static int64_t knee_E(int32_t x)
{
    int64_t a = x < 0 ? -(int64_t)x : x, b;
    if (a <= 32768) return 0;
    b = a - 32768;
    return (int64_t)32767 * logcosh_q15((int32_t)b) - b * b / 2;
}
typedef struct { int32_t x0; int64_t e0; } kadaa_t;
static int32_t knee_adaa(kadaa_t *s, int32_t x)
{
    int64_t e = knee_E(x), de = e - s->e0;
    int32_t d = x - s->x0, y;
    if (d > 64 || d < -64) {
        while (d >= 65536 || d <= -65536) { d >>= 1; de >>= 1; }
        y = (int32_t)(((de >> 0) * 1) / d);     /* (|de| <= |d|: fits a 32-bit divide after the shift) */
        y = ((x + s->x0) >> 1) + y;             /* the linear part's mean is the midpoint */
    } else y = sat_knee((x + s->x0) >> 1);
    s->x0 = x; s->e0 = e;
    return y;
}

/* ------------------------------------------------------------------------------------------------- 2x down
 * nonlinear/bench.c's 23-tap half-band (Kaiser 7), as a decimator: two in, one out */
static const int32_t HB[6] = {-11, 159, -689, 2062, -5441, 20306};
static int32_t dn_r[48];
static uint32_t dn_w;
static int32_t hb_down(int32_t b, int32_t a)    /* b then a, a the newer */
{
    const int32_t *d;
    int64_t acc;
    int j;
    dn_w = dn_w >= 2u ? dn_w - 2u : 22u;
    dn_r[dn_w + 1u] = dn_r[dn_w + 25u] = b;
    dn_r[dn_w] = dn_r[dn_w + 24u] = a;
    d = dn_r + dn_w;
    acc = (int64_t)d[11] << 15;
    for (j = 0; j < 6; j++) acc += (int64_t)HB[j] * (d[2 * j] + d[22 - 2 * j]);
    return (int32_t)(acc >> 16);
}

/* ------------------------------------------------------------------------------------------------- the tone path */
typedef struct {
    double note1, note2;
    uint32_t w1, w2, xq, sync;
    int32_t drive, reso, cut, ftype, knee, os;
} chain_t;

__attribute__((noinline)) void run_chain(const chain_t *p, long n, flt_t *f)
{
    double fs = FS * (double)p->os;
    anyosc_t a, b;
    adaa_t sh = {0, 0};
    kadaa_t ks = {0, 0};
    uint32_t inc1 = note_inc(p->note1) / (uint32_t)p->os, inc2 = note_inc(p->note2) / (uint32_t)p->os, pw = 1u << 31;
    uint32_t d1, d2 = inc2 >> 15;
    int32_t hw1 = wave_hw(p->w1), hw2 = wave_hw(p->w2), l1 = cv_lvl1(64), l2 = cv_lvl2(64), o2n = 0;
    int32_t drv = 4096 + (p->drive * p->drive * 15 * 4096 / 16129), dcx = 0, dcy = 0, dkx = 0, dky = 0, half = 0;
    int32_t r = p->reso * 4096 / 127, rs = r + ((r * (4096 - r)) >> 12) * 41 / 100;
    int32_t k = p->ftype == 0 ? rs * 4557 / 4096 : 8192 - rs * 8400 / 4096, dcs = p->os == 2 ? 10 : 9;
    long i;
    memset(&a, 0, sizeof a); memset(&b, 0, sizeof b);
    flt_coef(f, p->cut, k, fs);
    for (i = 0; i < n * p->os; i++) {
        int32_t s1, s2, u, yd, y, rt = -1;
        uint32_t ie = inc1;
        if (p->xq) ie = xmod_inc(inc1, o2n, p->xq);
        d1 = ie >> 15;
        s1 = any_step(&a, ie, d1, pw, p->w1, hw1, -1);
        if (p->sync && any_ph(&a, p->w1) < ie && d1) rt = (int32_t)(any_ph(&a, p->w1) / d1);
        s2 = any_step(&b, inc2, d2, pw, p->w2, hw2, rt);
        o2n = any_prev(&b, p->w2);
        u = (((((s1 * l1 + s2 * l2) >> 10) * drv) >> 9) * 85) >> 8;
        yd = ((tanh_adaa(&sh, u) - 0) * 4096) >> 12;
        yd *= 3;
        dcy += yd - dcx - (dcy >> dcs); dcx = yd;
        y = flt_step(f, dcy);
        y = p->knee == 0 ? sat_knee(y) : p->knee == 1 ? knee_adaa(&ks, y) : y / 2;
        dky += y - dkx - (dky >> dcs); dkx = y;
        if (p->os == 1) put(dky);
        else if (i & 1) put(hb_down(half, dky));
        else half = dky;
    }
}

/* ------------------------------------------------------------------------------------------------- modes */
static void run_filt(int32_t *in, long n, flt_t *f)
{
    long i;
    for (i = 0; i < n; i++) put(flt_step(f, in[i]));
}

static void run_sweep(int32_t *in, long n, int ftype, int32_t k, int upd, double hi, double lo, double tau)
{
    flt_t f;
    long i;
    memset(&f, 0, sizeof f);
    f.ftype = ftype;
    for (i = 0; i < n; i++) {
        if (upd == 1 || i % 16 == 0) {
            long t0 = upd == 1 ? i : i;
            int32_t cut = (int32_t)lrint(lo + (hi - lo) * exp(-(double)t0 / tau));
            if (upd == 2 && ftype == 0) {       /* this block's and the next's coefficients: a line between */
                lad_coef_t c0, c1;
                int32_t cn = (int32_t)lrint(lo + (hi - lo) * exp(-(double)(i + 16) / tau)), j;
                lad_coef(&c0, cut, k); lad_coef(&c1, cn, k);
                for (j = 0; j < 16 && i + j < n; j++) {
                    lad_coef_t c = c0;
                    c.G = c0.G + ((c1.G - c0.G) * j >> 4); c.G2 = c0.G2 + ((c1.G2 - c0.G2) * j >> 4);
                    c.G3 = c0.G3 + ((c1.G3 - c0.G3) * j >> 4); c.G4 = c0.G4 + ((c1.G4 - c0.G4) * j >> 4);
                    c.inv = c0.inv + ((c1.inv - c0.inv) * j >> 4);
                    put(lad_step(&c, &f.ls, in[i + j]));
                }
                i += 15;
                continue;
            }
            flt_coef(&f, cut, k, FS);
        }
        put(flt_step(&f, in[i]));
    }
}

static void run_zip(int what, int upd, long n, int top)
{
    uint32_t ph = 0, inc = (uint32_t)(110.0 / FS * 4294967296.0);
    adaa_t sh = {0, 0};
    double g_now = 0, g_sl = 0;
    int32_t g0 = 0, dcx = 0, dcy = 0;
    long i;
    for (i = 0; i < n; i++) {
        int32_t s, u, y, g, knob;
        if (i % 16 == 0) {
            g0 = (int32_t)g_now;
            knob = upd == 3 ? top : (int32_t)(i * 30 / FS);   /* 30 steps a second (3: held at the top, the floor) */
            if (knob > top) knob = top;
            g_now = what == 0 ? 4096 + (knob * knob * 15 * 4096 / 16129) : (double)cv_lvl2((uint32_t)knob);
        }
        if (upd == 0 || upd == 3) g = (int32_t)g_now;
        else if (upd == 1) g = g0 + (int32_t)((g_now - g0) * (i % 16) / 16);
        else { g_sl += (g_now - g_sl) / 1014.0; g = (int32_t)g_sl; }   /* (23 ms) */
        ph += inc;
        s = sine(ph);
        if (what == 0) u = ((((s * 91 * 2 >> 10) * g) >> 9) * 85) >> 8;   /* the sine as two saws at BLEND 64 would be */
        else u = ((((s * (182 - g) + sine(ph * 3) * g) >> 11) * 4096 >> 9) * 85) >> 8;   /* BLEND between two sines, at
                                                 * half level: the curve nearly straight */
        y = tanh_adaa(&sh, u) * 3;
        dcy += y - dcx - (dcy >> 9); dcx = y;
        put(dcy);
    }
}

static int16_t SIN1K[1025];
static void run_sine(int kind, long n)
{
    uint32_t ph = 0, inc = (uint32_t)(1000.0 / FS * 4294967296.0);
    long i;
    for (i = 0; i <= 1024; i++) SIN1K[i] = (int16_t)lrint(32767 * sin(2 * M_PI * i / 1024));
    for (i = 0; i < n; i++) {
        ph += inc;
        if (kind == 0) put(sine(ph));
        else {
            uint32_t j = ph >> 22, fr = (ph >> 6) & 65535;
            put(SIN1K[j] + (((SIN1K[j + 1] - SIN1K[j]) * (int32_t)fr) >> 16));
        }
    }
}

static void run_coef(FILE *o)
{
    int32_t cut;
    for (cut = 0; cut <= 136 * 256; cut += 8) {
        lad_coef_t l; svf_coef_t s;
        lad_coef(&l, cut, 0); svf_coef(&s, cut, 8192);
        fprintf(o, "%d %d %d %d %d %d %d %d %d\n", cut, l.G, l.G2, l.G3, l.G4, l.inv, s.a1, s.a2, s.a3);
    }
}

int main(int argc, char **argv)
{
    const char *m = argc > 1 ? argv[1] : "", *out = argc > 2 ? argv[2] : "/dev/null";
    obuf = malloc(4u * 44100u * 40u);
    s8_init();                                  /* (a few ms) */
    if (!strcmp(m, "osc")) {
        KERN = atoi(argv[5]);
        run_osc((uint32_t)atoi(argv[3]), atof(argv[4]), atol(argv[6]), argc > 7 ? atof(argv[7]) : 0,
                argc > 8 ? atoi(argv[8]) : 0, argc > 9 ? (uint32_t)atoi(argv[9]) : 0);
    } else if (!strcmp(m, "chain")) {
        chain_t p;
        flt_t f;
        memset(&f, 0, sizeof f);
        p.note1 = atof(argv[4]); p.note2 = atof(argv[5]); p.w1 = (uint32_t)atoi(argv[6]); p.w2 = (uint32_t)atoi(argv[7]);
        p.drive = atoi(argv[8]); p.reso = atoi(argv[9]); p.cut = atoi(argv[10]); p.ftype = atoi(argv[11]);
        KERN = atoi(argv[12]); p.knee = atoi(argv[13]); f.filt = atoi(argv[14]); p.os = atoi(argv[15]);
        p.xq = argc > 16 ? (uint32_t)atoi(argv[16]) : 0; p.sync = argc > 17 ? (uint32_t)atoi(argv[17]) : 0;
        f.ftype = p.ftype;
        run_chain(&p, atol(argv[3]), &f);
    } else if (!strcmp(m, "filt")) {
        long n;
        int32_t *in = load(argv[3], &n);
        flt_t f;
        memset(&f, 0, sizeof f);
        f.ftype = atoi(argv[4]); f.filt = atoi(argv[7]);
        flt_coef(&f, atoi(argv[5]), atoi(argv[6]), FS);
        run_filt(in, n, &f);
    } else if (!strcmp(m, "sweep")) {
        long n;
        int32_t *in = load(argv[3], &n);
        run_sweep(in, n, atoi(argv[4]), atoi(argv[5]), atoi(argv[6]), atof(argv[7]), atof(argv[8]), atof(argv[9]));
    } else if (!strcmp(m, "zip")) run_zip(atoi(argv[3]), atoi(argv[4]), 6 * FS, argc > 5 ? atoi(argv[5]) : 127);
    else if (!strcmp(m, "sine")) run_sine(atoi(argv[3]), FS);
    else if (!strcmp(m, "coef")) { FILE *o = fopen(out, "w"); run_coef(o); fclose(o); return 0; }
    else if (!strcmp(m, "blep")) {
        FILE *o = fopen(out, "w");
        int i, j;
        for (i = 0; i <= S8_PH; i++) {
            fprintf(o, "%d", i);
            for (j = 0; j < 8; j++) fprintf(o, " %d", S8[i][j]);
            fprintf(o, "\n");
        }
        fclose(o);
        return 0;
    } else { fprintf(stderr, "mode?\n"); return 1; }
    save(out);
    return 0;
}
