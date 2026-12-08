/* SPDX-License-Identifier: GPL-3.0-only
 * The delay lines and the ping-pong echo are OberVave's (Copyright (C) 2026 zvenson, firmware/src/obv_fx.h v3.8:
 * line_t, line_read_q16, the delay in fx_process), reduced to the echo for Chronos. */
/* Chronos: the echo (specs/voice.md: echo time, feedback, tone, mix), and DELAY THROW (specs/stage-ui.md).
 *
 * A ping-pong delay: the voice enters the left line, the feedback crosses to the other side through a one-pole
 * low-pass (TONE), so each repeat is darker than the one before. The time moves like a tape: the read point slews
 * to a new TIME at half a sample per sample (the pitch bends, never a click). Up to 743 ms a side.
 *
 * The send is MIX (0..127: a quarter at 32); the return is fixed. DELAY THROW (REC held, cv_fx_throw) opens the send
 * to 0.8 and raises the feedback to at least 0.82; let go, they return and the tail decays on its own. Both glide over ~6 ms.
 * The lo-fi character (each repeat dirtier) is phase 3. */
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
static uint32_t dly_active;                     /* frames the echo still runs after its send closed (its tail) */
static volatile uint32_t cv_fx_throw;           /* (main loop) REC held: DELAY THROW */
static volatile int32_t cv_ui_echo;             /* (ISR -> screen) the echo's level this block, peak, 0..32767 */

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
    int32_t send_t = thr ? 26000 : pv[CP_DLY_MIX] * 258, fb_t = pv[CP_DLY_FB] * 250, tone_k = clampi(((t * t) >> 6) + 8, 8, 256);
    int32_t send = dly_send, fb = dly_fb, pk = 0;
    if (thr && fb_t < 27000) fb_t = 27000;      /* (thrown: ~0.82, long repeats) */
    if (send_t || send) dly_active = 30u * FS;  /* (the tail of a 0.97 feedback lasts a while: 30 s, then it sleeps) */
    else if (dly_active > n) dly_active -= n;
    else dly_active = 0;
    if (!dly_active) { dly_lpl = dly_lpr = 0; cv_ui_echo = 0; return; }
    for (i = 0; i < n; i++) {
        int32_t wl, wr, x = out[2u * i];
        send += (send_t - send) >> 8;           /* ~6 ms */
        if (send_t - send < 256 && send - send_t < 256) send = send_t;
        fb += (fb_t - fb) >> 8;
        if (dly_cur < time) { dly_cur += 1 << 15; if (dly_cur > time) dly_cur = time; }
        else if (dly_cur > time) { dly_cur -= 1 << 15; if (dly_cur < time) dly_cur = time; }
        wl = line_read_q16(&dl, dly_cur);
        wr = line_read_q16(&dr, dly_cur);
        dly_lpl += ((wr - dly_lpl) * tone_k) >> 8;
        dly_lpr += ((wl - dly_lpr) * tone_k) >> 8;
        line_write(&dl, ((clampi(x, -32767, 32767) * send) >> 15) + ((dly_lpl * fb) >> 15));
        line_write(&dr, (dly_lpr * fb) >> 15);
        out[2u * i] += wl;
        out[2u * i + 1u] += wr;
        wl = wl < 0 ? -wl : wl;
        if (wl > pk) pk = wl;
    }
    dly_send = send;
    dly_fb = fb;
    cv_ui_echo = pk;
}
