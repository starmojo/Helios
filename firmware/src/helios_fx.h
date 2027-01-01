/* SPDX-License-Identifier: GPL-3.0-only
 * The delay line and the echo are OberVave's (Copyright (C) 2026 zvenson, firmware/src/obv_fx.h v3.8: line_t,
 * line_read_q16 (here _q14), the delay in fx_process), reduced to a mono echo for Helios. */
/* Helios: the echo (specs/voice.md: echo time, feedback, tone, mix), and DELAY THROW (specs/stage-ui.md).
 *
 * A mono delay (the author plays Helios into one input: a ping-pong would lose every other repeat there), the same in
 * both channels: the feedback goes back onto the line through a one-pole low-pass (TONE), so each repeat is darker
 * than the one before. The time moves like a BBD's clock (or a tape's motor): a new TIME is reached in a straight glide
 * over one new echo's length, so what is on the line plays at old / new times its pitch while it glides and is recorded
 * so: halving TIME puts a self-oscillating throw an octave up, and it stays there, as on a delay pedal (the author: the
 * pitch should follow TIME musically). Two octaves up or down a pass at most, so a fast turn howls. (Before: a one-pole of ~190 ms, which bent
 * the pitch and let it slide back; before that a constant slew, a blip per detent.) Up to 1.5 s (the author; 743 ms
 * before).
 *
 * The lo-fi character (an Erebus's echo is a cheap delay chip, not a studio delay), fixed, no knob:
 *   - each repeat darker by the chip too: a one-pole low-pass after TONE's at about a fifth of the clock a 4096-stage
 *     BBD would need for this time (378 ms: ~2.2 kHz, 100 ms: ~8 kHz; no darker than at 743 ms, ~1.1 kHz, so the long
 *     end stays an echo, not a rumble), so a longer echo is darker and a held
 *     oscillation settles into the band where the loop's gain is highest (the author: as an analogue delay, the highs
 *     go, some frequencies take over);
 *   - each repeat thinner too: a one-pole high-pass at ~70 Hz in the feedback (a pedal's coupling), so long tails do
 *     not boom;
 *   - each repeat dirtier: what goes onto the line goes through a tanh driven x2 (clean at a quarter of full scale,
 *     rounded above; a thrown echo grits), with full 16-bit storage;
 *   - the motor wanders: the read point drifts by up to 0.15 % of the time (two slow waves, 0.37 and 0.61 Hz: ~3 cents
 *     of wow at most), and flutters by 0.025 % at 6.3 Hz (a few cents, quick: tape delays have both, wow and flutter),
 *     so the repeats are never quite in tune with the dry and a held oscillation lives;
 *   - read between samples with a cubic through four, so a gliding TIME stays clear.
 *
 * The send is MIX (0..127: a quarter at 32); the return is fixed. DELAY THROW (REC held, cv_fx_throw) opens the send
 * all the way and sets the feedback to cv_throw_fb's (0.6 .. 2.0, ~1.7 at first; past ~1.1 the echo runs away into a
 * self-oscillation the loop's tanh holds: the filters in the loop take a little each pass); let go, they return and the
 * tail decays on its own. While thrown the line gets a tape's hiss (~-42 dBFS), so the loop howls with nothing played,
 * as a pedal does (the author). The send glides over ~6 ms; the feedback climbs as a pedal's knob turned up (the
 * author: the oscillation should build, slower with a longer TIME): by a quarter a repeat, from FB 50 past 1 after ~3
 * repeats and at ~1.7 after ~6; from the hiss alone a 378 ms echo howls at full in ~5 s, a 100 ms one in ~1.5 s. Let
 * go, the send closes over ~6 ms but the feedback is turned back down as slowly as a hand would (the author: the throw
 * ended at once, with no aftertaste): by an eighth a repeat while the loop still howls (past 1), then by a sixteenth,
 * to FEEDBACK: from ~1.7 a 378 ms echo keeps howling ~2 s, then its tail fades over ~4 s more.
 */
#pragma once

#define DLY_MAX 66560u                          /* the delay line: 1.51 s (TIME's 1.5 s, the wow and the cubic's
                                                 * reach) */
typedef struct { int16_t *b; uint32_t len, w; } line_t;   /* w: where the next sample goes */
static int16_t fx_mem[DLY_MAX] __attribute__((section(".pool")));

static inline int32_t sat16(int32_t v) { return v > 32767 ? 32767 : v < -32767 ? -32767 : v; }
static inline __attribute__((always_inline)) int32_t line_read(const line_t *l, uint32_t back)   /* 1 <= back <= len */
{
    uint32_t i = l->w + l->len - back;
    if (i >= l->len) i -= l->len;
    return l->b[i];
}
static inline __attribute__((always_inline)) void line_write(line_t *l, int32_t v)
{
    l->b[l->w] = (int16_t)sat16(v);
    if (++l->w >= l->len) l->w = 0;
}
/* a read between samples, back_q14 >= 2 samples (Q14: 1.5 s of samples fits 31 bits): a cubic through four (Catmull-Rom; Helios, after tape delays that read
 * with Hermite: a gliding read stays clear, where a straight line between two dulls the highs as it moves) */
static inline __attribute__((always_inline)) int32_t line_read_q14(const line_t *l, int32_t back_q14)
{
    uint32_t b = (uint32_t)back_q14 >> 14;
    int32_t f = (back_q14 >> 3) & 2047;         /* (Q11: the sums below stay in 31 bits) */
    int32_t x0 = line_read(l, b - 1u), x1 = line_read(l, b), x2 = line_read(l, b + 1u), x3 = line_read(l, b + 2u);
    int32_t c1 = x2 - x0, c2 = 2 * x0 - 5 * x1 + 4 * x2 - x3, c3 = x3 - x0 + 3 * (x1 - x2);   /* (twice the coefficients) */
    return x1 + ((((((c3 * f) >> 11) + c2) * f >> 11) + c1) * f >> 12);
}

static line_t dl = {fx_mem, DLY_MAX, 0};
static int32_t dly_cur = 16608 << 14;           /* Q14 samples: where the read is (it glides to the target) */
static int32_t dly_tgt = 16608 << 14, dly_step; /* the time it glides to, and by how much a sample (Q14) */
static uint32_t dly_hiss = 1u;                  /* the tape's hiss (a throw's seed): a noise generator's state */
static int32_t dly_lp, dly_bbd, dly_send, dly_fb;   /* the feedback's low-passes (TONE, the chip's); send now, Q15;
                                                 * feedback now, Q23 */
static int32_t dly_hp;                          /* the feedback's high-pass state (its low-pass at ~70 Hz), Q8 */
static int32_t dly_lpr, dly_bbdr, dly_hpr;      /* right tap's matching BBD/tone/HP filters for stereo spread */
static uint32_t wow_a, wow_b, wow_c;            /* the wow's two phases, the flutter's */
static int32_t wow_d;                           /* the wow's offset to the read now, Q14 samples */
static uint32_t dly_active;                     /* frames the echo still runs after its send closed (its tail) */
static uint32_t dly_after;                      /* a throw let go: its feedback still on the way back down */
static volatile uint32_t cv_fx_throw;           /* (main loop) REC held: DELAY THROW */
static volatile uint32_t cv_throw_fb = 100;     /* (main loop) the feedback while thrown, 0..127: 0.6 .. 2.0 (~1.7) */
static inline int32_t throw_fb_q15(uint32_t v) { return 19661 + (int32_t)v * 361; }   /* 0.6 .. 2.0 */
/* REPEATS 0..127 -> Q15 feedback: 0..~0.95 up to ~75 %, crosses self-oscillation (~1.12) at ~80 % (102), up to ~1.74 at 127 */
static inline int32_t fx_dly_fb_q15(uint32_t v) { return (int32_t)(v * 200u + v * v * v / 65u); }
static volatile int32_t cv_ui_echo;             /* (ISR -> screen) the echo's level this block, peak, 0..32767 */

static inline int32_t par_sin(uint32_t ph)      /* a parabola for a sine, -32767..32767 (smooth enough for a wow) */
{
    int32_t x = (int32_t)ph >> 16, ax = x < 0 ? -x : x;
    return (x * (32768 - ax)) >> 13;
}
/* the feedback's way onto the line: a tanh driven x 2, full 16-bit delay storage */
static inline __attribute__((always_inline)) int32_t tape(int32_t v)
{
    v = softclip(clampi(v, -32768, 32767) * 2) >> 1;
    return v;
}
static uint32_t fx_dly_samples(uint32_t v)      /* TIME 0..127 -> 10 ms .. 1.5 s, finer at the short end */
{
    return 441u + ((v * v * 4171u) >> 10);
}

/* the echo on out (stereo, the voice in both channels), n frames */
static void fx_echo(int32_t *out, uint32_t n)
{
    const uint8_t *pv = cv_p->v;
    uint32_t i, thr = cv_fx_throw;
    int32_t time = (int32_t)(fx_dly_samples(pv[CP_DLY_TIME]) << 14), t = pv[CP_DLY_TONE];
    int32_t send_t = thr ? 32767 : pv[CP_DLY_MIX] * 258, fb_t = thr ? throw_fb_q15(cv_throw_fb) : fx_dly_fb_q15(pv[CP_DLY_FB]);
    int32_t bbd_k = clampi((int32_t)(1317632u / (((uint32_t)dly_cur >> 14) | 1u)), 40, 256);   /* the chip's bandwidth:
                                                 * a BBD of 4096 stages clocked for this time passes ~a fifth of its
                                                 * clock, so a longer echo is darker (378 ms: ~2.2 kHz, 100 ms: ~8 kHz);
                                                 * past 743 ms no darker (~1.1 kHz) */
    int32_t tone_k = clampi(8 + (2 * bbd_k - 8) * t * t / 16129, 8, 256);   /* TONE up to twice the chip's: past it the
                                                 * chip darkened the repeats alone and a quarter of the turn did nothing */
    int32_t send = dly_send, fb8 = dly_fb, fb = fb8 >> 8, pk = 0, wstep;
    int32_t up8 = (int32_t)((8192u << 8) / (((uint32_t)dly_cur >> 14) | 1u));   /* a quarter a repeat, a sample's
                                                 * share (Q23: >= 31 at the longest time) */
    if (send_t || send) dly_active = 30u * FS;  /* (the tail of a 0.97 feedback lasts a while: 30 s, then it sleeps) */
    else if (dly_active > n) dly_active -= n;
    else dly_active = 0;
    if (thr) dly_active = 30u * FS, dly_after = 1u;   /* (thrown: the hiss alone can start it) */
    if (!dly_active) { dly_lp = dly_bbd = dly_hp = dly_lpr = dly_bbdr = dly_hpr = 0; cv_ui_echo = 0; return; }
    if (time != dly_tgt) {                      /* TIME turned: glide there over one new echo's length, as a BBD's
                                                 * clock or a tape's motor does it: what is on the line plays at old /
                                                 * new times its pitch and is recorded so (half the time: an octave up,
                                                 * and the oscillation stays there); an octave up or down at most */
        dly_tgt = time;
        dly_step = clampi((time - dly_cur) / ((time >> 14) | 1), -49152, 12288);   /* (both < 2^31; two octaves up
                                                 * or down a pass: a fast turn howls) */
        if (!dly_step) dly_step = time > dly_cur ? 1 : -1;
    }
    wow_a += 36031u * n;                        /* (0.37 and 0.61 Hz) */
    wow_b += 59405u * n;
    wow_c += 613566u * n;                       /* (6.3 Hz: a tape's flutter) */
    {   /* the wow's target at the block's end, reached in a line over the block */
        int32_t w = (par_sin(wow_a) + (par_sin(wow_b) >> 1)) / 3 + par_sin(wow_c) / 12;   /* -19113..19113: the
                                                 * flutter a sixth of the wow's depth, a few cents but quick */
        int32_t tgt = (int32_t)(((int64_t)(dly_cur >> 8) * 98 * w) >> 22);   /* x 0.0015 of the time, Q14 */
        wstep = (tgt - wow_d) / (int32_t)n;
    }
    {
        uint32_t mono = cv_mono;
        int32_t spread = mono ? 0 : (clampi((dly_cur >> 14) >> 5, 0, 520) << 14);   /* ~3 % stereo tap offset, up to ~12 ms */
        for (i = 0; i < n; i++) {
            int32_t w, wr, x = (out[2u * i] + out[2u * i + 1u]) >> 1;   /* (both sides: the chorus may differ them) */
            send += (send_t - send) >> 8;           /* ~6 ms */
            if (send_t - send < 256 && send - send_t < 256) send = send_t;
            if (thr && fb < fb_t) { fb8 += up8; if (fb8 > fb_t << 8) fb8 = fb_t << 8; fb = fb8 >> 8; }   /* (thrown: it builds) */
            else if (!thr && dly_after && fb > fb_t) {   /* (let go: back down, an eighth a repeat while it howls, then a
                                                     * sixteenth) */
                fb8 -= fb > 32768 ? up8 >> 1 : up8 >> 2;
                if (fb8 <= fb_t << 8) { fb8 = fb_t << 8; dly_after = 0; }
                fb = fb8 >> 8;
            }
            else {
                if (fb_t - fb < 256 && fb - fb_t < 256) fb = fb_t;
                else fb += (fb_t - fb) >> 8;
                fb8 = fb << 8;
                if (!thr) dly_after = 0;
            }   /* (~6 ms, lands cleanly) */
            if (dly_cur != time) {                  /* the glide (above), to TIME and no further */
                dly_cur += dly_step;
                if (dly_step >= 0 ? dly_cur >= time : dly_cur <= time) dly_cur = time;
            }
            wow_d += wstep;
            w = line_read_q14(&dl, dly_cur + wow_d);
            /* Round the filter states toward zero so feedback cannot stick at -1. */
            dly_lp = (dly_lp * (256 - tone_k) + w * tone_k) / 256;
            dly_bbd = (dly_bbd * (256 - bbd_k) + dly_lp * bbd_k) / 256;
            dly_hp += ((dly_bbd * 256 - dly_hp) * 5) / 512;   /* (~70 Hz: the darker chip keeps the bass share,
                                                     * so the coupling cuts a little more, as a pedal's does) */
            {
                int32_t hiss = 0;
                if (thr || (fb > 34816 && send > 0)) {   /* tape hiss seed (~-50 dBFS) for DELAY THROW or REPEATS past ~80 % */
                    dly_hiss = dly_hiss * 1664525u + 1013904223u;
                    hiss = (int32_t)(dly_hiss >> 23) - 256;
                }
                w = dly_bbd - dly_hp / 256;  /* the first repeat also traverses the BBD filters */
                if (mono) {
                    wr = w;
                } else {                                /* stereo dual-tap: every repeat on both sides, ~3 % offset + opposite wow */
                    int32_t rb = dly_cur - spread - wow_d;
                    if (rb < (2 << 14)) rb = 2 << 14;
                    wr = line_read_q14(&dl, rb);
                    dly_lpr = (dly_lpr * (256 - tone_k) + wr * tone_k) / 256;
                    dly_bbdr = (dly_bbdr * (256 - bbd_k) + dly_lpr * bbd_k) / 256;
                    dly_hpr += ((dly_bbdr * 256 - dly_hpr) * 5) / 512;
                    wr = dly_bbdr - dly_hpr / 256;
                }
                line_write(&dl, tape(((clampi(x, -32767, 32767) * send) >> 15) + hiss + ((clampi(w, -32767, 32767) * (fb >> 1)) >> 14)));   /* (x 2 at most: 31 bits) */
            }
            out[2u * i] += w;
            out[2u * i + 1u] += wr;
            w = w < 0 ? -w : w;
            if (w > pk) pk = w;
        }
    }
    dly_send = send;
    dly_fb = fb8;
    cv_ui_echo = pk;
}
