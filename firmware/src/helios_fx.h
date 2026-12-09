/* SPDX-License-Identifier: GPL-3.0-only
 * The delay lines and the ping-pong echo are OberVave's (Copyright (C) 2026 zvenson, firmware/src/obv_fx.h v3.8:
 * line_t, line_read_q16, the delay in fx_process), reduced to the echo for Helios. */
/* Helios: the echo (specs/voice.md: echo time, feedback, tone, mix), and DELAY THROW (specs/stage-ui.md).
 *
 * A ping-pong delay: the voice enters the left line, the feedback crosses to the other side through a one-pole
 * low-pass (TONE), so each repeat is darker than the one before. The time moves like a tape: the read point slews
 * to a new TIME at half a sample per sample (the pitch bends, never a click). Up to 743 ms a side.
 *
 * The lo-fi character (an Erebus's echo is a cheap delay chip, not a studio delay), fixed, no knob:
 *   - each repeat thinner too: a one-pole high-pass at ~55 Hz in the feedback, so long tails do not boom;
 *   - each repeat dirtier: what goes onto the line goes through a tanh driven x2 (clean at a quarter of full scale,
 *     rounded above; a thrown echo grits), and is cut to 11 bits towards zero (a fine grain that grows with each pass,
 *     and a tail that ends in silence, not in a hum of the last bits);
 *   - the motor wanders: the read point drifts by up to 0.15 % of the time (two slow waves, 0.37 and 0.61 Hz: ~3 cents
 *     of wow at most), so the repeats are never quite in tune with the dry.
 *
 * The send is MIX (0..127: a quarter at 32); the return is fixed. DELAY THROW (REC held, cv_fx_throw) opens the send
 * all the way and sets the feedback to cv_throw_fb's (0.6 .. 1.4; past ~1.1 the echo runs away into a self-oscillation
 * the loop's tanh holds: the filters in the loop take a little each pass); let go, they return and the tail decays on its own. Both glide over ~6 ms.
 */
#pragma once

#define DLY_MAX 32768u                          /* a side of the delay: 743 ms */
typedef struct { int16_t *b; uint32_t len, w; } line_t;   /* w: where the next sample goes */
static int16_t fx_mem[2u * DLY_MAX] __attribute__((section(".pool")));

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
static inline __attribute__((always_inline)) int32_t line_read_q16(const line_t *l, int32_t back_q16)
{
    uint32_t b = (uint32_t)back_q16 >> 16;
    int32_t f = (back_q16 >> 8) & 255, a = line_read(l, b), c = line_read(l, b + 1u);
    return a + (((c - a) * f) >> 8);
}

static line_t dl = {fx_mem, DLY_MAX, 0}, dr = {fx_mem + DLY_MAX, DLY_MAX, 0};
static int32_t dly_cur = 16537 << 16;           /* Q16 samples: where the read is (it slews to the target) */
static int32_t dly_lpl, dly_lpr, dly_send, dly_fb;   /* the feedback's low-pass states; send and feedback now, Q15 */
static int32_t dly_hpl, dly_hpr;                /* the feedback's high-pass states (its low-pass at ~55 Hz), Q8 */
static uint32_t wow_a, wow_b;                   /* the wow's two phases */
static int32_t wow_d;                           /* the wow's offset to the read now, Q16 samples */
static uint32_t dly_active;                     /* frames the echo still runs after its send closed (its tail) */
static volatile uint32_t cv_fx_throw;           /* (main loop) REC held: DELAY THROW */
static volatile uint32_t cv_throw_fb = 100;     /* (main loop) the feedback while thrown, 0..127: 0.6 .. 1.4 (~1.23) */
static inline int32_t throw_fb_q15(uint32_t v) { return 19661 + (int32_t)v * 206; }
static volatile int32_t cv_ui_echo;             /* (ISR -> screen) the echo's level this block, peak, 0..32767 */

static inline int32_t par_sin(uint32_t ph)      /* a parabola for a sine, -32767..32767 (smooth enough for a wow) */
{
    int32_t x = (int32_t)ph >> 16, ax = x < 0 ? -x : x;
    return (x * (32768 - ax)) >> 13;
}
/* the feedback's way onto the line: a tanh driven x 2, then 11 bits, cut towards zero */
static inline __attribute__((always_inline)) int32_t tape(int32_t v)
{
    v = softclip(clampi(v, -32768, 32767) * 2) >> 1;
    return v < 0 ? -(-v & ~31) : v & ~31;
}
static uint32_t fx_dly_samples(uint32_t v)      /* TIME 0..127 -> 10 ms .. 735 ms, finer at the short end */
{
    return 441u + ((v * v * 2007u) >> 10);
}

/* the echo on out (stereo, the voice in both channels), n frames */
static void fx_echo(int32_t *out, uint32_t n)
{
    const uint8_t *pv = cv_p->v;
    uint32_t i, thr = cv_fx_throw;
    int32_t time = (int32_t)(fx_dly_samples(pv[CP_DLY_TIME]) << 16), t = pv[CP_DLY_TONE];
    int32_t send_t = thr ? 32767 : pv[CP_DLY_MIX] * 258, fb_t = thr ? throw_fb_q15(cv_throw_fb) : pv[CP_DLY_FB] * 250;
    int32_t tone_k = clampi(((t * t) >> 6) + 8, 8, 256);
    int32_t send = dly_send, fb = dly_fb, pk = 0, wstep;
    if (send_t || send) dly_active = 30u * FS;  /* (the tail of a 0.97 feedback lasts a while: 30 s, then it sleeps) */
    else if (dly_active > n) dly_active -= n;
    else dly_active = 0;
    if (!dly_active) { dly_lpl = dly_lpr = dly_hpl = dly_hpr = 0; cv_ui_echo = 0; return; }
    wow_a += 36031u * n;                        /* (0.37 and 0.61 Hz) */
    wow_b += 59405u * n;
    {   /* the wow's target at the block's end, reached in a line over the block */
        int32_t w = (par_sin(wow_a) + (par_sin(wow_b) >> 1)) / 3;   /* -16383..16383 */
        int32_t tgt = (int32_t)(((int64_t)(dly_cur >> 8) * 98 * w) >> 22);   /* x 0.0015 of the time, Q16 */
        wstep = (tgt - wow_d) / (int32_t)n;
    }
    for (i = 0; i < n; i++) {
        int32_t wl, wr, x = (out[2u * i] + out[2u * i + 1u]) >> 1;   /* (both sides: the chorus may differ them) */
        send += (send_t - send) >> 8;           /* ~6 ms */
        if (send_t - send < 256 && send - send_t < 256) send = send_t;
        fb += (fb_t - fb) >> 8;
        if (dly_cur < time) { dly_cur += 1 << 15; if (dly_cur > time) dly_cur = time; }
        else if (dly_cur > time) { dly_cur -= 1 << 15; if (dly_cur < time) dly_cur = time; }
        wow_d += wstep;
        wl = line_read_q16(&dl, dly_cur + wow_d);
        wr = line_read_q16(&dr, dly_cur + wow_d);
        dly_lpl += ((wr - dly_lpl) * tone_k) >> 8;
        dly_lpr += ((wl - dly_lpr) * tone_k) >> 8;
        dly_hpl += ((dly_lpl << 8) - dly_hpl) >> 7;   /* (~55 Hz) */
        dly_hpr += ((dly_lpr << 8) - dly_hpr) >> 7;
        line_write(&dl, tape(((clampi(x, -32767, 32767) * send) >> 15) + ((clampi(dly_lpl - (dly_hpl >> 8), -32767, 32767) * fb) >> 15)));
        line_write(&dr, tape((clampi(dly_lpr - (dly_hpr >> 8), -32767, 32767) * fb) >> 15));   /* (x 1.4 at most: 31 bits) */
        out[2u * i] += wl;
        out[2u * i + 1u] += wr;
        wl = wl < 0 ? -wl : wl;
        if (wl > pk) pk = wl;
    }
    dly_send = send;
    dly_fb = fb;
    cv_ui_echo = pk;
}
