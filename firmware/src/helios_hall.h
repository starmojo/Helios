/* SPDX-License-Identifier: GPL-3.0-only
 * The tank is J. Dattorro's figure of eight ("Effect Design, Part 1", JAES 1997: its lengths, diffusions and output
 * taps) as OberVave carries it in integers (Copyright (C) 2026 zvenson, firmware/src/obv_fx.h v3.8: rev_tick, ap_step,
 * ap_mod), reworked for Helios. exp2_neg is Felucca's (Copyright (C) 2026 Leo Kuroshita, Hugelton Instruments) as
 * Meldream carries it. */
/* Helios: the reverb (specs/voice.md: size, character, mix), the last effect before the output stage.
 *
 * It replaced (2026-12-09) an 8-line feedback matrix whose short lines (21 .. 34 ms) rang: metallic and flat. This is
 * the plate / hall family the classic studio units and their modern descendants are built on (a Lexicon 224-style
 * figure of eight, as Dattorro published it), set for warmth the way S. Costello describes on the Valhalla DSP blog:
 * moderate diffusion (high allpass gains ring), the tank's allpasses swaying slowly (the resonances move instead of
 * ringing), a reduced bandwidth, the highs damped inside the loop.
 *
 *   in       the voice and its echo, mono, at an eighth (12 dB of headroom in the lines, given back at the output); below ~120 Hz cut (no rumble in a long tail; the low mids stay,
 *            they are the warmth); 20 ms of pre-delay (the dry's attack stays clear; 5.8 ms of it the block the
 *            tank runs late, on the second core); a ~7 kHz low-pass
 *   at 22.05 kHz (every other sample): 4 input diffusers (0.70, 0.70, 0.60, 0.60), then the tank: two halves, each
 *            a swaying allpass (-0.70), a long line, the damping, the decay, an allpass (0.50), a line, into the
 *            other half. The paper's lengths x 1.4 in time: a hall rather than a plate (a loop ~0.5 s)
 *   SIZE     the decay: RT60 = 0.9 s x 2^(SIZE / 37.6), 0.9 .. 9.4 s (HeliOS: 62, ~2.8 s; from 0.5 s, a third of
 *            the turn went by under a short note's own length)
 *   CHAR     dark and still .. bright and alive: the damping in the loop (0 ~0.6 kHz .. 127 open) and how far the two
 *            tank allpasses sway (0 still, a plate's ring .. +-0.73 ms, lush, a slight chorus) together (each alone
 *            moved the sound 1 .. 2 dB over its whole turn)
 *   MIX      squared (fine where it is little): the wet up, the dry down; 127 all wet
 *   FREEZE   (REC held) the tank lossless and still; the send open 0.3 s more, then closed, so new notes stay dry over
 *            the pad; the wet at least half at any MIX, back to MIX over ~1.5 s after REC
 * Stereo out: Dattorro's seven taps a side. A product that feeds back is rounded towards zero, and the one-poles step
 * towards their input by a shrinking error, so the tail ends in exact silence. 25 s after its input fell silent it
 * sleeps. */
#pragma once

#define HV_L(x) ((x) * 1037u / 1000u)          /* the paper's 29761 Hz lengths, x 1.4 in time at 22.05 kHz */
#define HV_EXC 16u                              /* the tank's allpasses sway up to +-16 samples */
#define HL_NMAX 256u                            /* the audio block, frames (platform.c HALF_FRAMES) */
#define HV_PRE (441u - HL_NMAX / 2u - 9u)       /* 20 ms of pre-delay: the block the tank runs late (fx_hall), the
                                                 * half-bands' 18 samples (hl_tank), and the rest in its line (304 at
                                                 * half rate: 13.8 ms) */
enum { HV_IN1, HV_IN2, HV_IN3, HV_IN4, HV_AP1, HV_D1, HV_AP2, HV_D2, HV_AP3, HV_D3, HV_AP4, HV_D4, HV_PREL, HV_N };
#define HV_AP1N HV_L(672u)
#define HV_AP3N HV_L(908u)
static const uint16_t HV_LEN[HV_N] = {
    HV_L(142u), HV_L(107u), HV_L(379u), HV_L(277u),
    HV_AP1N + 2u * HV_EXC + 2u, HV_L(4453u), HV_L(1800u), HV_L(3720u),
    HV_AP3N + 2u * HV_EXC + 2u, HV_L(4217u), HV_L(2656u), HV_L(3163u), HV_PRE};
#define HV_MEM (HV_L(142u) + HV_L(107u) + HV_L(379u) + HV_L(277u) + HV_AP1N + HV_L(4453u) + HV_L(1800u) + HV_L(3720u) \
                + HV_AP3N + HV_L(4217u) + HV_L(2656u) + HV_L(3163u) + HV_PRE + 4u * HV_EXC + 4u)   /* (47 kB) */
#define HV_LOOP 13000u                          /* a half's effective length, samples (for the decay: the lines and
                                                 * allpasses are 11040; measured, tests/hall_check.py) */
#define HV_BW0 14100                            /* the input's low-pass, the step's share Q14: ~7 kHz at AIR 0, */
#define HV_BW1 15434                            /* ~10 kHz at 127 (AIR opens the input with the damping) */
/* the way to half rate and back: a 19-tap half-band (Kaiser, beta 6; Q15, the centre 1/2, the even taps 0): -0.5 dB
 * at 8 kHz, -3 dB at 10 kHz, -40 dB past 15 kHz. It replaced a two-sample mean and a line between steps, which let
 * the top fold back (-6 dB at 15 kHz into 7 kHz) and left images of the tail around 15 .. 20 kHz: grit over a
 * bright hall. On core 1 its cost is the job's */
static const int32_t HL_HB[5] = {10089, -2545, 837, -206, 17};   /* h[1], h[3] .. h[9]: their sum 1/4 (unity) */
static int16_t hv_mem[HV_MEM] __attribute__((section(".pool")));
static line_t hv[HV_N];
static int32_t hv_bw, hv_lpl, hv_lpr, hl_hp, hl_gsize = -1, hv_dec;
static int32_t hl_xh[32], hl_wh[2][16];         /* the half-bands' histories: the input at full rate, the wet at half */
static uint32_t hl_xi, hl_wi;
static uint32_t hv_ph1, hv_ph2, hv_ph3, hl_odd, hl_active;
static uint32_t hl_clear;                      /* tank samples still to clear with the effect bypassed */
static int32_t hl_mix;
static volatile uint32_t cv_freeze;            /* REC, sampled after the previous tank job finishes */
static uint32_t hl_frozen;
#define HL_CAP (FS * 3u / 10u)                  /* FREEZE: the send stays open 0.3 s after REC goes down, so a note
                                                 * struck with it (or just after) is caught; its last HL_CAP_FADE
                                                 * frames fade the send out (no click) */
#define HL_CAP_FADE 1024u
#define HL_FZ_TOP 65536                         /* FREEZE: the wet at least half whatever MIX (at the factory 36,
                                                 * ~8 %, the frozen pad went with the dry note, the author); Q2 of the
                                                 * mix: up in ~46 ms, down in ~1.5 s after REC */
static uint32_t hl_cap;                         /* frames of the capture left */
static int32_t hl_fz;                           /* the freeze's wet floor now, 0 .. HL_FZ_TOP (Q2 of the mix) */
static int32_t hl_e1, hl_e2;                    /* the sways now (1/256 samples): a line to the block end's */
static int32_t hl_fe1, hl_fe2, hl_dfe1, hl_dfe2;/* post-tank output tap sway during FREEZE (lossless tank) */
static uint32_t hl_sp;                          /* FREEZE octave-up shimmer grain phase (0..1023) */
static int32_t hl_shl, hl_shr, hl_shim;         /* FREEZE shimmer low-pass states and blend (Q12, from AIR) */
static volatile uint32_t cv_ui_hall;            /* (ISR -> screen) the hall's level this block, peak */

static inline int32_t tz(int32_t m, uint32_t sh) { return (m + ((m >> 31) & ((1 << sh) - 1))) >> sh; }   /* towards 0 */
static inline int32_t rz(int32_t m, uint32_t sh)   /* m >> sh to the nearest while it is loud (the tail decays as it
                                                 * should), towards 0 once it is quiet (it ends in silence) */
{
    int32_t r = (m + (1 << (sh - 1u))) >> sh;
    return r > 15 || r < -15 ? r : tz(m, sh);
}
static inline int32_t lp1(int32_t y, int32_t x, int32_t k)   /* a one-pole from y towards x by the share k (Q14): the
                                                 * error shrinks towards 0, so it lands on x exactly */
{
    return x + tz((y - x) * (16384 - k), 14);
}
static inline int32_t hv_end(const line_t *l) { return line_read(l, l->len); }   /* the oldest: the next overwritten */
static inline int32_t hv_ap(line_t *l, int32_t in, int32_t g, int32_t d)   /* Dattorro's allpass, d the node n ago,
                                                 * g Q15 signed; the line holds the node */
{
    int32_t v = in - rz(d * g, 15);
    line_write(l, v);
    return d + rz(clampi(v, -32767, 32767) * g, 15);
}
static inline int32_t hv_sway(const line_t *l, uint32_t base, int32_t e)   /* the node base + e / 256 samples ago */
{
    uint32_t back = (uint32_t)((int32_t)(base << 8) + e);
    int32_t a = line_read(l, back >> 8), b = line_read(l, (back >> 8) + 1u);
    return a + (((b - a) * (int32_t)(back & 255u)) >> 8);
}
static void hl_init(void)                       /* the lines laid out, all silent */
{
    uint32_t k, o = 0;
    for (k = 0; k < HV_N; k++) {
        hv[k].b = hv_mem + o;
        hv[k].len = HV_LEN[k];
        hv[k].w = 0;
        o += HV_LEN[k];
    }
    for (k = 0; k < HV_MEM; k++) hv_mem[k] = 0;
    hv_bw = hv_lpl = hv_lpr = hl_hp = hl_shl = hl_shr = 0;
    hl_fe1 = hl_fe2 = hl_dfe1 = hl_dfe2 = hl_shim = 0;
    hl_sp = 0;
    memset(hl_xh, 0, sizeof hl_xh);
    memset(hl_wh, 0, sizeof hl_wh);
}
static uint32_t exp2_neg(uint32_t x)            /* 2^-x, x Q16 (0 .. 16): Q15 (Felucca's: 2^u by a cubic) */
{
    uint32_t i = x >> 16, u = 32768u - ((x & 0xFFFFu) >> 1), p = 2579u;
    p = ((p * u) >> 15) + 7409u;
    p = ((p * u) >> 15) + 22780u;
    p = ((p * u) >> 15) + 32768u;
    return i < 15u ? p >> (i + 1u) : 0u;
}
static void hl_gains(int32_t s)                 /* SIZE s (0 .. 127): RT60 = 0.9 s x 2^(s / 37.6); a half of HV_LOOP
                                                 * samples loses 60 dB (2^-9.97) in RT60 x 22050 / HV_LOOP passes, and
                                                 * a half multiplies by the decay twice (Dattorro's: in, and after the
                                                 * damping) */
{
    uint32_t q = exp2_neg((uint32_t)s * 1743u);   /* 2^(-s / 37.6), Q15 */
    uint32_t c = 9966u * HV_LOOP / 19845u * 65536u / 1000u;   /* 9.966 x HV_LOOP / (0.9 x 22050), Q16 */
    uint32_t x = ((c >> 3) * q) >> 13;          /* x 2^(-s / 37.6), halved: the decay is taken twice */
    hv_dec = (int32_t)exp2_neg(x);
}
static uint32_t hl_rt60_ms(uint32_t s)          /* (the screen) SIZE's RT60, ms: 900 x 2^(s / 37.6) */
{
    return 900u * 32768u / exp2_neg(s * 1743u);
}

/* one step (half rate): x in, e1 and e2 the sways (1/256 samples), the left and right out */
static void hl_step(int32_t x, int32_t kd, int32_t kb, int32_t e1, int32_t e2, int32_t *ol, int32_t *or_)
{
    int32_t a, b, dec = hv_dec;
    line_t *const L = hv;
    line_write(&L[HV_PREL], x);
    hv_bw = lp1(hv_bw, hv_end(&L[HV_PREL]), kb);
    x = hv_ap(&L[HV_IN1], hv_bw, 22938, hv_end(&L[HV_IN1]));
    x = hv_ap(&L[HV_IN2], x, 22938, hv_end(&L[HV_IN2]));
    x = hv_ap(&L[HV_IN3], x, 19661, hv_end(&L[HV_IN3]));
    x = hv_ap(&L[HV_IN4], x, 19661, hv_end(&L[HV_IN4]));
    if (hl_frozen) {                            /* the loop lossless; the input stops through the send (fx_hall) */
        dec = 32768;
        kd = 16384;
    }
    /* the left half, fed by the right's end */
    a = x + rz(hv_end(&L[HV_D4]) * dec, 15);
    a = hv_ap(&L[HV_AP1], a, -22938, hv_sway(&L[HV_AP1], HV_AP1N + HV_EXC, e1));
    line_write(&L[HV_D1], a);
    hv_lpl = lp1(hv_lpl, hv_end(&L[HV_D1]), kd);
    b = hv_ap(&L[HV_AP2], rz(hv_lpl * dec, 15), 16384, hv_end(&L[HV_AP2]));
    line_write(&L[HV_D2], b);
    /* the right half, fed by the left's end */
    a = x + rz(hv_end(&L[HV_D2]) * dec, 15);
    a = hv_ap(&L[HV_AP3], a, -22938, hv_sway(&L[HV_AP3], HV_AP3N + HV_EXC, e2));
    line_write(&L[HV_D3], a);
    hv_lpr = lp1(hv_lpr, hv_end(&L[HV_D3]), kd);
    b = hv_ap(&L[HV_AP4], rz(hv_lpr * dec, 15), 16384, hv_end(&L[HV_AP4]));
    line_write(&L[HV_D4], b);
    /* the paper's output taps, x 0.81 (during FREEZE, post-tank tap sway + optional octave-up shimmer by AIR keep
     * the pad alive and crystalline while the tank loop itself remains 100 % lossless) */
    if (hl_frozen) {
        a = hv_sway(&L[HV_D3], HV_L(266u) + HV_EXC, hl_fe1) + line_read(&L[HV_D3], HV_L(2974u)) - line_read(&L[HV_AP4], HV_L(1913u))
          + hv_sway(&L[HV_D4], HV_L(1996u) + HV_EXC, -hl_fe2) - line_read(&L[HV_D1], HV_L(1990u)) - line_read(&L[HV_AP2], HV_L(187u))
          - line_read(&L[HV_D2], HV_L(1066u));
        b = hv_sway(&L[HV_D1], HV_L(353u) + HV_EXC, hl_fe2) + line_read(&L[HV_D1], HV_L(3627u)) - line_read(&L[HV_AP2], HV_L(1228u))
          + hv_sway(&L[HV_D2], HV_L(2673u) + HV_EXC, -hl_fe1) - line_read(&L[HV_D3], HV_L(2111u)) - line_read(&L[HV_AP4], HV_L(335u))
          - line_read(&L[HV_D4], HV_L(121u));
        if (hl_shim) {
            uint32_t p1 = hl_sp & 1023u, p2 = (hl_sp + 512u) & 1023u;
            int32_t w1 = (int32_t)(p1 < 512u ? p1 : 1023u - p1), w2 = 511 - w1;
            int32_t sl = (line_read(&L[HV_D1], 1200u - p1) * w1 + line_read(&L[HV_D1], 1200u - p2) * w2) >> 9;
            int32_t sr = (line_read(&L[HV_D3], 1200u - p1) * w1 + line_read(&L[HV_D3], 1200u - p2) * w2) >> 9;
            hl_sp++;
            hl_shl = lp1(hl_shl, sl, 9500);     /* silky ~5 kHz LP on the +1 octave shimmer */
            hl_shr = lp1(hl_shr, sr, 9500);
            a += tz(hl_shl * hl_shim, 12u);
            b += tz(hl_shr * hl_shim, 12u);
        }
    } else {
        a = line_read(&L[HV_D3], HV_L(266u)) + line_read(&L[HV_D3], HV_L(2974u)) - line_read(&L[HV_AP4], HV_L(1913u))
          + line_read(&L[HV_D4], HV_L(1996u)) - line_read(&L[HV_D1], HV_L(1990u)) - line_read(&L[HV_AP2], HV_L(187u))
          - line_read(&L[HV_D2], HV_L(1066u));
        b = line_read(&L[HV_D1], HV_L(353u)) + line_read(&L[HV_D1], HV_L(3627u)) - line_read(&L[HV_AP2], HV_L(1228u))
          + line_read(&L[HV_D2], HV_L(2673u)) - line_read(&L[HV_D3], HV_L(2111u)) - line_read(&L[HV_AP4], HV_L(335u))
          - line_read(&L[HV_D4], HV_L(121u));
    }
    *ol = tz(a * 13, 4);
    *or_ = tz(b * 13, 4);
}

/* ---- the tank on the second core (c1_job, helios.c): it works on the send of the block before, so its sound comes one
 * block (5.8 ms) later; that is taken off the pre-delay (HV_PRE), so the hall's time is as it was */
static int32_t hl_send[HL_NMAX], hl_wet[2u * HL_NMAX];   /* the tank's input (core 0 -> the job), its output (back) */
static uint32_t hl_sn, hl_wn;                   /* the send's frames waiting; the wet's frames ready */
static int32_t hl_kd, hl_kb, hl_de1, hl_de2;    /* the job's settings: the damping, the input's band, the sways' steps */

static void hl_tank(uint32_t n)                 /* (the job) the tank over hl_send, into hl_wet */
{
    uint32_t i, k;
    for (i = 0; i < n; i++) {
        int32_t in = hl_send[i];
        if (in || (hl_frozen && hl_active)) hl_active = 25u * FS;
        else if (hl_active) hl_active--;
        if (!hl_active) {                       /* (asleep: the input has been silent 25 s; the histories are silent too) */
            hl_wet[2u * i] = hl_wet[2u * i + 1u] = 0;
            continue;
        }
        hl_xh[hl_xi++ & 31u] = in;
        if ((hl_odd ^= 1u) != 0u) {             /* every other sample: the half-band down, one step, the half-band up
                                                 * between the wet's samples 4 and 5 ago */
            const int32_t *x = hl_xh;
            uint32_t c = hl_xi - 10u;           /* (the input's centre, 9 samples ago) */
            int32_t acc = x[c & 31u] * 16384, al = 0, ar = 0, wl, wr, *hl = hl_wh[0], *hr = hl_wh[1];
            for (k = 0; k < 5u; k++)            /* (the input within +-32767, fx_hall: the sum under 2^31) */
                acc += HL_HB[k] * (x[(c - 2u * k - 1u) & 31u] + x[(c + 2u * k + 1u) & 31u]);
            hl_e1 += hl_de1, hl_e2 += hl_de2;
            hl_fe1 += hl_dfe1, hl_fe2 += hl_dfe2;
            hl_step(tz(acc, 15u), hl_kd, hl_kb, hl_e1, hl_e2, &wl, &wr);
            hl_wi++;
            hl[hl_wi & 15u] = clampi(wl, -65535, 65535);   /* (a tank's peak is a sixth of that: the sums under 2^31) */
            hr[hl_wi & 15u] = clampi(wr, -65535, 65535);
            for (k = 0; k < 5u; k++) {          /* (the pairs either side of the gap between 5 and 4 ago) */
                uint32_t a = (hl_wi - 5u - k) & 15u, b = (hl_wi - 4u + k) & 15u;
                al += HL_HB[k] * (hl[a] + hl[b]);
                ar += HL_HB[k] * (hr[a] + hr[b]);
            }
            hl_wet[2u * i] = tz(al, 14u);       /* (x 2: the half-band's gain up, as a zero between) */
            hl_wet[2u * i + 1u] = tz(ar, 14u);
        } else {                                /* the wet's sample 4 ago, as it is */
            hl_wet[2u * i] = hl_wh[0][(hl_wi - 4u) & 15u];
            hl_wet[2u * i + 1u] = hl_wh[1][(hl_wi - 4u) & 15u];
        }
    }
}

/* the hall on out (stereo), n frames: the tank's last output mixed in, this block's send made for the next */
static void fx_hall(int32_t *out, uint32_t n)
{
    const uint8_t *pv = cv_p->v;
    int32_t m = pv[CP_REV_MIX], target = m * m * 32767 / 16129, mix = hl_mix;
    int32_t pk = 0, dry = 32767 - mix, fz = hl_fz, wet = mix > fz >> 2 ? mix : fz >> 2, wetk = wet >> 4;
    uint32_t i;
    if (c1_wait() != 0) hl_wn = 0;              /* the job back first: the tank is core 0's again (it did not
                                                 * finish: this block's wet is lost) */
    if (!hv[0].len) hl_init();
    if (cv_freeze && !hl_frozen) hl_cap = HL_CAP;
    hl_frozen = cv_freeze;                      /* (any MIX: the floor below makes it heard) */
    if (hl_clear) {
        uint32_t count = hl_clear < 4096u ? hl_clear : 4096u;
        hl_clear -= count;
        memset(hv_mem + hl_clear, 0, count * sizeof hv_mem[0]);
        if (hl_clear) return;
    }
    if (!mix && !target && !hl_fz && !hl_frozen) return;
    if (hl_gsize != pv[CP_REV_SIZE]) { hl_gsize = pv[CP_REV_SIZE]; hl_gains(hl_gsize); }
    {   /* the sways: 0.61 Hz and 0.83 Hz, a 0.23 Hz wander under both; their sines once a block, a line between (the
         * steps' sines were a tenth of the hall's time); for the job's next run */
        int32_t s3, ns = n > 1u ? (int32_t)(n >> 1) : 1, exc = (int32_t)pv[CP_REV_CHAR] * (int32_t)(HV_EXC * 256u) / 127;
        int32_t t1, t2;
        hv_ph1 += 118887u * (n >> 1), hv_ph2 += 161674u * (n >> 1), hv_ph3 += 44800u * (n >> 1);
        s3 = sine(hv_ph3);
        t1 = ((sine(hv_ph1) * 3 + s3) >> 2) * exc >> 15;
        t2 = ((sine(hv_ph2) * 3 - s3) >> 2) * exc >> 15;
        hl_de1 = (t1 - hl_e1) / ns;
        hl_de2 = (t2 - hl_e2) / ns;
        hl_dfe1 = (t1 - hl_fe1) / ns;
        hl_dfe2 = (t2 - hl_fe2) / ns;
        if (hl_frozen) {
            /* Stop the tank sway at whole samples to avoid interpolation loss; keep output tap sway + AIR shimmer alive. */
            hl_e1 = (hl_e1 + 128) & ~255;
            hl_e2 = (hl_e2 + 128) & ~255;
            hl_de1 = hl_de2 = 0;
            hl_shim = (int32_t)pv[CP_REV_CHAR] * 1400 / 127;   /* up to ~0.34x octave-up shimmer on the frozen pad */
        } else {
            hl_shim = 0;
        }
        hl_kd = 2600 + (int32_t)pv[CP_REV_CHAR] * 108;
        hl_kb = HV_BW0 + (int32_t)pv[CP_REV_CHAR] * (HV_BW1 - HV_BW0) / 127;
    }
    for (i = 0; i < n; i++) {
        int32_t l = out[2u * i], r = out[2u * i + 1u], in, wl = 0, wr = 0, y;
        if (mix != target || fz != (hl_frozen ? HL_FZ_TOP : 0)) {
            mix += clampi(target - mix, -64, 64);   /* full sweep in 512 frames */
            if (hl_frozen) fz += fz < HL_FZ_TOP - 32 ? 32 : HL_FZ_TOP - fz;
            else if (fz) fz--;
            if (!mix && !fz) break;
            dry = 32767 - mix;                  /* (the dry stays MIX's: new notes over the pad) */
            wet = mix > fz >> 2 ? mix : fz >> 2;
            wetk = wet >> 4;
        }
        in = tz(l + r, 1u);
        hl_hp = lp1(hl_hp, in, 280);            /* (120 Hz) */
        if (i < HL_NMAX) {                      /* the rumble out, then the whole at an eighth: 12 dB of headroom in
                                                 * the 16-bit lines (at a half, a self-oscillating filter, one pure tone
                                                 * the tank piles up, reached 1.6 x full scale and clipped, the author) */
            int32_t s = clampi(tz(in - hl_hp, 3u), -32767, 32767);
            if (hl_frozen) {                    /* FREEZE: the capture, then the send closed */
                if (hl_cap < HL_CAP_FADE) s = s * (int32_t)hl_cap / (int32_t)HL_CAP_FADE;
                if (hl_cap) hl_cap--;
            }
            hl_send[i] = s;
        }
        if (i < hl_wn) wl = hl_wet[2u * i], wr = hl_wet[2u * i + 1u];
        out[2u * i] = tz(tz(l, 1u) * (dry >> 1), 13u) + tz(wl * wetk * 3, 10u);   /* (wet x 1.5 and the input's x 4
                                                 * back: all wet as loud as dry) */
        out[2u * i + 1u] = tz(tz(r, 1u) * (dry >> 1), 13u) + tz(wr * wetk * 3, 10u);
        y = wl < 0 ? -wl : wl;
        if (y > pk) pk = y;
    }
    hl_mix = mix;
    hl_fz = fz;
    if (!mix && !fz && !hl_frozen) {
        /* The job has finished and no more input is queued. Clear the tank in bounded slices. */
        hl_clear = HV_MEM;
        hl_active = hl_odd = hl_sn = 0;
        hv_bw = hv_lpl = hv_lpr = hl_hp = hl_shl = hl_shr = 0;
        memset(hl_xh, 0, sizeof hl_xh);
        memset(hl_wh, 0, sizeof hl_wh);
        pk = 0;
    } else hl_sn = n < HL_NMAX ? n : HL_NMAX;
    cv_ui_hall = (uint32_t)pk << 2;             /* (the screen's scale, as before the headroom) */
}
