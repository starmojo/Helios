/* SPDX-License-Identifier: GPL-3.0-only */
/* Chronos: an Erebus-inspired live synth for the M-VAVE FM-1 (SPEC.md), on Dinghy's platform. One voice: two
 * oscillators played paraphonically (lowest key OSC1, highest OSC2), one filter and amplifier (chronos_voice.h, the
 * engine from OberVave; chronos_notes.h, the held notes), an echo (chronos_fx.h), a hall (chronos_hall.h), and HOME's Art Deco tunnel
 * (chronos_tunnel.h, the mechanics from Meldream). Below it, platform.c is Dinghy's (updates, the USB rescue, MIDI over
 * USB and the TRS jack, USB audio, keys, knobs, LEDs, the screen, flash storage; the FM-1 and the SMK-37), and the
 * kit_*.h files bring MIDI, the clock, the backup, VIBE LINK and FM-1 Mirror.
 *
 *   keys       play the voice (the factory sound ChronOS); the notes go out over USB-MIDI too, on the MIDI channel
 *   K1..K4     HOME: cutoff, resonance, the oscillators' mix, OSC2's detune. GLOBAL: MIDI channel, SYNC, tempo, click
 *   PRESETS    OSC1's footage (32' 16' 8' 4'); ALGORITHM OSC2's, or with OCT- / OCT+ held the transpose (+-12)
 *   OCT- OCT+  the octave on release (+-3); both together: octave and transpose back to 0 (both kept in flash)
 *   PLAY       HOLD: released notes keep sounding; off lets go of what no key or pedal holds (the PLAY LED)
 *   REC        DELAY THROW while held: the echo's send and feedback open (the REC LED)
 *   SEQ        SYNC: OSC2 hard-synced to OSC1 (the SEQ LED)
 *   ARP        KILL: HOLD off, every held note gone at once, the echo's tail left to ring
 *   HOME GLO   the pages: HOME the tunnel, GLO the GLOBAL page (SEL pressed there: VIBE LINK OFF > ON > CONTROL)
 *   FX         SPACE: K1..K4 the echo's time, feedback, tone, mix; FX again or SELECT turned: the hall's size, tone, mix
 *   MASTER     the volume (platform.c); MIDI CC 7 too
 *   MIDI in    notes from USB or the TRS jack into the same held notes as the keys, with velocity; pitch bend (+-2),
 *              the mod wheel (vibrato), the sustain pedal, all notes off; CC 74 cutoff, 71 resonance, 5 glide; a MIDI
 *              clock (24 a quarter, START / STOP) runs the transport and the click
 *   USB        audio into any DAW or phone (16-bit stereo, 44.1 / 48 kHz), FM-1 Mirror, the backup page
 *   SMK-37     the keys with velocity, the outer keys too, the pads (white keys F3..G5, lit while they sound), the
 *              pitch wheel bends +-2 semitones
 *
 * Rules of the road (the chip has no FPU and no libgcc): integers only, no float, no 64-bit division.
 * tests/host.c runs this file on a computer: the screen as a PNG, the sound as a WAV.
 * What platform.c and the kit offer: docs/API.md. The chip's rules: docs/RULES.md. */
#include <stdint.h>
#define APP_NAME "CHRONOS"                      /* the rescue and the crash screen say this */
#define CV_MAX (240u * 124u)                    /* the canvas: the stage, 240 x 124 (gfx.c) */
static void app_idle(void);
static void clock_rt(uint32_t st);
#define LCD_IDLE app_idle                       /* while the screen's DMA runs: MIDI in (platform.c) */
#define MIDI_RT_HOOK(st) clock_rt(st)           /* clock and transport as they arrive (usb.c, midi_uart.c): kit_clock.h */
#define LCD_MIRROR 1                            /* what is painted also goes to FM-1 Mirror: kit_mirror.h */
#if defined(DINGHY_HOST) && !defined(DINGHY_WEB)   /* (tests/host.c: printf) */
static void host_report(void);
#define HOST_REPORT host_report                 /* (tests/host.c, at the end of a run: the audio block's time) */
#endif
#include "platform.c"
#if BOARD_SMK37
#include "smk_wheel.h"
#endif

/* ---- the sound (runs in the audio ISR: keep it short, no flash, no screen) */
#include "chronos_voice.h"
#include "chronos_fx.h"
static volatile int32_t wheel_q12;              /* the SMK-37's pitch wheel, 1/4096 semitone (MIDI's bend: kit_midi.h) */
static volatile uint32_t click_on;              /* the click on the beat (the GLOBAL page) */
static uint32_t click_left, click_wait, click_inc, click_ph;
/* the audio block's time (fm1_ticks, docs/RULES.md: aim under 2900 us of the 5800): the last, the worst since the
 * main loop last took it, and a sum for the average (host: tests/host.c prints them) */
static volatile uint32_t cpu_us, cpu_pk, cpu_max, cpu_sum, cpu_n;

static int32_t sine(uint32_t ph)                /* a full cycle over 2^32 -> -32767..32767 (a refined parabola, ~0.1 %) */
{
    int32_t x = (int32_t)ph >> 16, ax = x < 0 ? -x : x, y, ay;
    y = (x * (32768 - ax)) >> 13;               /* 4x(1-|x|), Q15 */
    ay = y < 0 ? -y : y;
    y += ((((y * ay) >> 15) - y) * 7373) >> 15; /* + 0.225 (y|y| - y) */
    return y > 32767 ? 32767 : y < -32767 ? -32767 : y;
}

#include "chronos_hall.h"                      /* (it reads sine) */

/* 24 times a quarter while the transport runs (kit_clock.h, in the ISR): a beat clicks, the bar's first one higher */
static void app_tick(uint32_t tick, uint32_t ofs)
{
    if (tick % 24u || !click_on) return;
    click_wait = ofs;
    click_left = 265;                           /* 6 ms */
    click_ph = 0;
    click_inc = tick % 96u ? 155826907u : 233740360u;   /* 1.6 kHz, 2.4 kHz */
}
#define CLOCK_TICK(tick, ofs) app_tick(tick, ofs)
#include "kit_clock.h"

/* the kit's MIDI in (kit_midi.h) plays the same held notes as the keys: the pedal and the channel are already applied */
static void play(uint32_t note, uint32_t vel);
static void stop(uint32_t note);
static void all_off(void);
static void app_cc(uint32_t n, uint32_t v);
#define MIDI_NOTE(on, note, vel) ((on) ? play(note, vel) : stop(note))
#define MIDI_PANIC() all_off()
#define MIDI_CC(n, v) app_cc(n, v)
#include "kit_midi.h"

static void app_audio(int32_t *out, uint32_t n)
{
    uint32_t i, t0 = fm1_ticks(), us;
    int32_t vol;
    clock_audio(n);                             /* the transport first: its ticks for this block */
    cv_bend8 = (bend_q12() + wheel_q12) >> 4;   /* 1/4096 -> 1/256 semitone */
    cv_mod = midi_mod;
    cv_render(out, n);
    fx_echo(out, n);                            /* the echo after the voice, before the volume: its tail rides MASTER */
    fx_hall(out, n);                            /* then the hall, over the voice and its echo */
    vol = midi_vol_q15();
    for (i = 0; i < 2u * n; i++)                /* the output stage: CC 7, then a gentle tanh, never a hard clip */
        out[i] = softclip((int32_t)(((int64_t)clampi(out[i], -262144, 262143) * vol) >> 15));
    for (i = 0; i < n && click_left; i++) {     /* the click */
        int32_t s;
        if (click_wait) { click_wait--; continue; }
        click_ph += click_inc;
        s = sine(click_ph) * (int32_t)click_left / 1060;   /* (fades out) */
        out[2u * i] += s;
        out[2u * i + 1u] += s;
        click_left--;
    }
    us = (fm1_ticks() - t0) / FM1_TICKS_PER_US;
    cpu_us = us;
    if (us > cpu_pk) cpu_pk = us;
    if (us > cpu_max) cpu_max = us;
    cpu_sum += us;
    cpu_n++;
}

#include "chronos_tunnel.h"                     /* (it reads sine, the voice and the echo) */

/* ---- notes (main loop): what sounds and what HOLD keeps, by bit, into the voice's held notes (chronos_notes.h) */
static uint32_t note_on[4];                     /* posted on and not yet off */
static uint32_t latch[4];                       /* of those, let go while HOLD was on */
static uint32_t hold;

static void play(uint32_t note, uint32_t vel)
{
    uint32_t bit;
    if (note > 127u || !vel) return;
    bit = 1u << (note & 31u);
    note_on[note >> 5] |= bit;
    latch[note >> 5] &= ~bit;                   /* (struck again while held: a key holds it now) */
    cn_post(1, note, vel);
}
static void stop(uint32_t note)
{
    uint32_t bit;
    note &= 127u;
    bit = 1u << (note & 31u);
    if (!(note_on[note >> 5] & bit)) return;    /* (all notes off sends 128: only the held ones go on) */
    if (hold) { latch[note >> 5] |= bit; return; }
    note_on[note >> 5] &= ~bit;
    cn_post(0, note, 0);
}
static void all_off(void)
{
    uint32_t i;
    for (i = 0; i < 4u; i++) note_on[i] = latch[i] = 0;
    cn_post_panic();
}
static void hold_set(uint32_t on)               /* off: what only HOLD kept ends now */
{
    uint32_t i, k;
    hold = on;
    if (on) return;
    for (i = 0; i < 4u; i++)
        for (k = 0; k < 32u; k++)
            if (latch[i] >> k & 1u) { note_on[i] &= ~(1u << k); cn_post(0, i * 32u + k, 0); }
    latch[0] = latch[1] = latch[2] = latch[3] = 0;
}
static void kill(void)                          /* HOLD off, every held note gone (keys, MIDI, pedal), the voice cut */
{
    uint32_t i;
    hold = 0;
    for (i = 0; i < 4u; i++) note_on[i] = latch[i] = mk_sus[i] = 0;
    cn_post_kill();
}
static int quiet(void)                          /* nothing sounds, not even a release */
{
    return !(note_on[0] | note_on[1] | note_on[2] | note_on[3]) && cv_quiet();
}

static void app_cc(uint32_t n, uint32_t v)      /* the voice's CCs (the kit takes 1, 7, 64, 120, 123 itself) */
{
    if (n == 74u) cv_live.v[CP_CUTOFF] = (uint8_t)v;
    else if (n == 71u) cv_live.v[CP_RESO] = (uint8_t)v;
    else if (n == 5u) cv_live.v[CP_GLIDE1] = cv_live.v[CP_GLIDE2] = (uint8_t)v;
}

#if defined(DINGHY_HOST) && !defined(DINGHY_WEB)   /* (tests/host.c: printf) */
static void host_report(void)                   /* (this computer's time, not the chip's: see tests/host.c) */
{
    printf("audio  block %u us average, %u us worst over %u blocks (host clock; the chip's budget is 5800, aim < 2900)\n",
           cpu_n ? cpu_sum / cpu_n : 0u, cpu_max, cpu_n);
}
static void host_trace_osc(void)                /* each change of the oscillators' notes: tests/phrase_check.py reads it */
{
    static uint32_t was = ~0u;
    uint32_t now = cv_ui_n ? cv_ui_note[0] | cv_ui_note[1] << 8 | cv_ui_n << 16 : 0u;
    if (now == was) return;
    was = now;
    printf("%6u ms  osc %u %u held %u\n", fm1_ms, now & 0xFFu, now >> 8 & 0xFFu, now >> 16);
}
#else
#define host_trace_osc() ((void)0)
#endif

#include "kit_link.h"                           /* the FM-1 as the VIBE FM's controller */
#include "kit_mirror.h"                         /* FM-1 Mirror: the screen on a computer */
#define BACKUP_STOP() (kill(), clock_stop())
#include "kit_backup.h"                         /* the backup page: settings, blobs, slots to a file and back */

/* ---- what survives a power-off (add yours, up to SECTOR_MAX bytes) */
#define SET_VER 2u
static struct { uint8_t oct, ch, ver, sync_int, tempo, click, link, tr; } set = {0, 0, SET_VER, 0, 120, 0, 0, 0};

static void set_check(void)
{
    if ((int8_t)set.oct < -3 || (int8_t)set.oct > 3) set.oct = 0;
    if ((int8_t)set.tr < -12 || (int8_t)set.tr > 12) set.tr = 0;
    if (set.ch > 16u) set.ch = 0;
    if (set.tempo < 40u || set.tempo > 240u) set.tempo = 120;
    set.sync_int &= 1u; set.click &= 1u;
    if (set.link > 1u) set.link = 0;            /* (CONTROL is never where a power-on starts) */
}
static void set_load(void)
{
    if (settings_load(&set, sizeof set) || set.ver != SET_VER) {   /* 0.5 kept the octave and the channel only */
        struct { uint8_t oct, ch; } old;
        uint8_t oct = 0, ch = 0;
        if (!settings_load(&old, sizeof old)) oct = old.oct, ch = old.ch;
        set.oct = oct; set.ch = ch; set.ver = SET_VER; set.sync_int = 0; set.tempo = 120; set.click = 0; set.link = 0;
        set.tr = 0;
    }
    set_check();
}

/* ---- the screen: the stage (0..123: the tunnel on HOME, a Deco frame on GLOBAL), the strip below (page, K1..K4) */
static char *put(char *p, const char *a) { while (*a) *p++ = *a++; *p = 0; return p; }
static char *put_u(char *p, uint32_t v)
{
    char b[10];
    uint32_t n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *p++ = b[--n];
    *p = 0;
    return p;
}
static char *put_i(char *p, int32_t v)          /* with its sign: +3, -12, 0 */
{
    if (v) *p++ = v < 0 ? '-' : '+';
    return put_u(p, (uint32_t)(v < 0 ? -v : v));
}
#define KEY0 53u                                /* key 0 = F3 at octave 0 */
static const char *const FOOT_NAME[4] = {"32'", "16'", "8'", "4'"};

static void deco_rules(int32_t y)               /* a pair of gold rules across the screen, 2 px apart */
{
    cv_line(4, y, 235, y, C_GOLD);
    cv_line(4, y + 2, 235, y + 2, C_BRONZE);
}

/* HOME's overlay on the tunnel: the sound's name, the footages, HOLD / SYNC / THROW */
static void stage_overlay(uint32_t foot_lit)
{
    char s[16], *p;
    int32_t w;
    cv_rect(0, 0, 80, 20, C_BLACK);
    cv_text(4, 2, &FONT_S, "ChronOS", C_SAND);
    cv_line(4, 20, 76, 20, C_GOLD);
    p = put(s, FOOT_NAME[cv_live.v[CP_O1_FOOT] & 3u]);
    p = put(p, " ");
    put(p, FOOT_NAME[cv_live.v[CP_O2_FOOT] & 3u]);
    w = text_w(&FONT_S, s);
    cv_rect(232 - w, 0, w + 8, 20, C_BLACK);
    cv_text(236 - w, 2, &FONT_S, s, foot_lit ? C_GILT : C_SAND);
    w = 4;
    if (hold) { cv_rect(w - 2, 104, text_w(&FONT_S, "HOLD") + 4, 18, C_BLACK); w = cv_text(w, 105, &FONT_S, "HOLD", C_GILT) + 8; }
    if (cv_live.v[CP_SYNC]) { cv_rect(w - 2, 104, text_w(&FONT_S, "SYNC") + 4, 18, C_BLACK); w = cv_text(w, 105, &FONT_S, "SYNC", C_GILT) + 8; }
    if (cv_fx_throw) { cv_rect(w - 2, 104, text_w(&FONT_S, "THROW") + 4, 18, C_BLACK); cv_text(w, 105, &FONT_S, "THROW", C_GILT); }
}

static void deco_frame(void)                    /* the stage's frame on the pages: double rules, a chevron, beads */
{
    int32_t y;
    cv_rect(2, 2, 236, 1, C_GOLD); cv_rect(2, 121, 236, 1, C_GOLD);
    cv_rect(2, 2, 1, 120, C_GOLD); cv_rect(237, 2, 1, 120, C_GOLD);
    cv_rect(5, 5, 230, 1, C_BRONZE); cv_rect(5, 118, 230, 1, C_BRONZE);
    cv_rect(5, 5, 1, 114, C_BRONZE); cv_rect(234, 5, 1, 114, C_BRONZE);
    for (y = 0; y < 4; y++) {                   /* the chevron pointing in from the top, four deep */
        cv_line(104, 8 + y * 3, 120, 16 + y * 3, y ? C_BRONZE : C_GOLD);
        cv_line(136, 8 + y * 3, 120, 16 + y * 3, y ? C_BRONZE : C_GOLD);
    }
    for (y = 14; y < 110; y += 4) { cv_pset(9, y, C_BRONZE); cv_pset(230, y, C_BRONZE); }   /* the beads */
}

/* the graphs span 2 s (the echo) or 7 s (the hall) from x 14 to 226, coloured by TONE; after a note is struck they
 * fill in as it is heard (what is still to come dim) */
#define G_X0 14
#define G_W 212
static uint32_t t_hit;                          /* (main loop) when the last note was struck */
static void stage_echo(void)                    /* SPACE: the dry hit, then the repeats left (up) and right (down) */
{
    const uint8_t *pv = cv_live.v;
    int32_t t_ms = (int32_t)(fx_dly_samples(pv[CP_DLY_TIME]) * 10u / 441u), at = (int32_t)(fm1_ms - t_hit);
    int32_t h = 8 + pv[CP_DLY_MIX] * 40 / 127, fb = pv[CP_DLY_FB] * 250, k;
    uint16_t c = mix565(C_BRONZE, C_GOLD, 6u + pv[CP_DLY_TONE] * 10u / 127u);
    if (!t_hit || at < 0) at = 1 << 30;
    cv_rect(G_X0 - 2, 66, G_W + 4, 1, C_BRONZE);
    cv_rect(G_X0, 22, 3, 88, at < 120 ? C_GILT : C_SAND);   /* the dry */
    for (k = 1; h > 1; k++) {
        int32_t x = G_X0 + k * t_ms * G_W / 2000;
        if (x > G_X0 + G_W) break;
        if (k & 1) cv_rect(x, 66 - h, 3, h, at >= k * t_ms ? c : C_BRONZE);
        else cv_rect(x, 67, 3, h, at >= k * t_ms ? c : C_BRONZE);
        h = h * fb >> 15;                       /* each repeat the feedback's fraction of the one before */
    }
}
static void stage_hall(void)                    /* SPACE: the dry hit, then the reflections dying away over RT60 */
{
    const uint8_t *pv = cv_live.v;
    int32_t len = (int32_t)hl_rt60_ms(pv[CP_REV_SIZE]) * 7 / 10 * G_W / 7000;   /* (42 dB down at 0.7 RT60) */
    int32_t top = 10 + pv[CP_REV_MIX] * 60 / 127, at = (int32_t)(fm1_ms - t_hit), x;
    uint16_t c = mix565(C_BRONZE, C_GOLD, 4u + pv[CP_REV_TONE] * 12u / 127u);
    uint32_t r = 12345u;
    if (!t_hit || at < 0) at = 1 << 30;
    cv_rect(G_X0 - 2, 110, G_W + 4, 1, C_BRONZE);
    cv_rect(G_X0, 110 - 88, 3, 88, at < 120 ? C_GILT : C_SAND);   /* the dry */
    for (x = G_X0 + 6; x < G_X0 + 6 + len && x < G_X0 + G_W; x += 3) {
        int32_t e = top * (G_X0 + 6 + len - x) / (len ? len : 1), hh;
        r = r * 1103515245u + 12345u;
        hh = e * (int32_t)(40u + (r >> 25)) / 168;
        if (hh > 0) cv_rect(x, 110 - hh, 2, hh, at >= (x - G_X0) * 7000 / G_W ? c : C_BRONZE);
    }
}

static void draw_stage(uint32_t page, uint32_t foot_lit, uint32_t cpu_show)
{
    cv_begin(240, STAGE_H, C_GROUND);
    if (page == 0u) {
        tunnel_frame(hold);
        stage_overlay(foot_lit);
    } else if (page >= 2u) {                    /* SPACE: the echo, the hall */
        deco_frame();
        if (page == 2u) stage_echo(); else stage_hall();
    } else {                                    /* GLOBAL: the frame, the name, the version, the audio time */
        char s[32], *p;
        deco_frame();
        cv_text(120 - text_w(&FONT_L, "CHRONOS") / 2, 28, &FONT_L, "CHRONOS", C_GOLD);
        cv_text(120 - text_w(&FONT_S, "v" APP_VER) / 2, 60, &FONT_S, "v" APP_VER, C_SAND);
        p = put(s, "AUDIO ");
        p = put_u(p, cpu_show);
        put(p, " US");
        cv_text(120 - text_w(&FONT_S, s) / 2, 80, &FONT_S, s, cpu_show > 2900u ? RGB(255, 90, 60) : C_SAND);
#if !BOARD_SMK37
        p = put(s, "SEL VIBE LINK ");
        put(p, LINK_NAME[link_mode % 3u]);
        cv_text(120 - text_w(&FONT_S, s) / 2, 98, &FONT_S, s, C_SAND);
#endif
    }
    cv_blit(0, 0);
}

/* what K1..K4 edit on each page (GLOBAL's are settings: app_loop); NCP: nothing */
static const uint8_t KP[4][4] = {{CP_CUTOFF, CP_RESO, CP_MIX, CP_O2_FINE}, {NCP, NCP, NCP, NCP},
                                 {CP_DLY_TIME, CP_DLY_FB, CP_DLY_TONE, CP_DLY_MIX}, {CP_REV_SIZE, CP_REV_TONE, CP_REV_MIX, NCP}};

/* the strip: the page's name, K1..K4 (label, value, bar), then the octave, the transpose, the channel, the source */
static void draw_strip(uint32_t page)
{
    static const char *const LAB[4][4] = {{"CUT", "RES", "MIX", "FINE"}, {"MIDI", "SYNC", "TEMPO", "CLICK"},
                                          {"TIME", "FB", "TONE", "MIX"}, {"SIZE", "TONE", "MIX", ""}};
    static const char *const NAME[4] = {"HOME", "GLOBAL", "SPACE  ECHO", "SPACE  HALL"};
    char v[4][8], s[48], *p;
    uint32_t bar[4], k;
    int32_t oct = (int8_t)set.oct;
    if (page == 0u) {
        put_u(v[0], cv_live.v[CP_CUTOFF]); bar[0] = cv_live.v[CP_CUTOFF];
        put_u(v[1], cv_live.v[CP_RESO]); bar[1] = cv_live.v[CP_RESO];
        put_u(v[2], cv_live.v[CP_MIX]); bar[2] = cv_live.v[CP_MIX];
        put_i(v[3], ((int32_t)cv_live.v[CP_O2_FINE] - 64) * 200 / 256);   /* cents: a step is 2/256 semitone */
        bar[3] = cv_live.v[CP_O2_FINE];
    } else if (page >= 2u) {                    /* SPACE: the K's values raw, TIME in ms, SIZE as its RT60 */
        for (k = 0; k < 4u; k++) {
            bar[k] = KP[page][k] < NCP ? cv_live.v[KP[page][k]] : 0u;
            if (KP[page][k] < NCP) put_u(v[k], bar[k]); else v[k][0] = 0;
        }
        if (page == 2u) { p = put_u(v[0], fx_dly_samples(bar[0]) * 10u / 441u); put(p, "MS"); }
        else {
            uint32_t ms = hl_rt60_ms(bar[0]);
            p = put_u(v[0], ms / 1000u);
            *p++ = '.';
            *p++ = (char)('0' + ms / 100u % 10u);
            put(p, "S");
        }
    } else {
        if (set.ch) put_u(v[0], set.ch); else put(v[0], "OMNI");
        bar[0] = set.ch * 127u / 16u;
        put(v[1], set.sync_int ? "INT" : "AUTO"); bar[1] = set.sync_int ? 127u : 0u;
        put_u(v[2], set.tempo); bar[2] = (set.tempo - 40u) * 127u / 200u;
        put(v[3], set.click ? "ON" : "OFF"); bar[3] = set.click ? 127u : 0u;
    }
    cv_begin(240, 240 - STAGE_H, C_GROUND);
    deco_rules(1);
    cv_text(120 - text_w(&FONT_S, NAME[page]) / 2, 7, &FONT_S, NAME[page], C_GOLD);
    for (k = 0; k < 4u; k++) {
        int32_t x = 4 + (int32_t)k * 58, w;
        if (!LAB[page][k][0]) continue;         /* (a knob with nothing on this page) */
        cv_text(x + 28 - text_w(&FONT_S, LAB[page][k]) / 2, 28, &FONT_S, LAB[page][k], C_SAND);
        cv_text(x + 28 - text_w(&FONT_S, v[k]) / 2, 46, &FONT_S, v[k], C_GILT);
        cv_line(x + 2, 66, x + 54, 66, C_BRONZE);
        cv_line(x + 2, 72, x + 54, 72, C_BRONZE);
        w = (int32_t)(bar[k] * 53u / 127u);
        if (w) cv_rect(x + 2, 68, w, 3, C_GOLD);
    }
    p = put(s, "OCT ");
    p = put_i(p, oct);
    p = put(p, "  TR ");
    p = put_i(p, (int8_t)set.tr);
    p = put(p, "  ");
    if (midi_src) p = put(p, midi_src == 2u ? "TRS " : "USB ");
    if (clk_ext()) put(p, "SYNC");
    cv_text(120 - text_w(&FONT_S, s) / 2, 82, &FONT_S, s, C_SAND);
    deco_rules(110);
    cv_blit(0, STAGE_H);
}

/* ---- MIDI in: from the main loop, and from app_idle while the screen draws (idle_ok) */
static uint32_t idle_ok;
static void app_idle(void)
{
    if (idle_ok) midi_poll(1);
}

static void foot_step(uint32_t p, int32_t e)    /* a footage register up or down, 32' .. 4' */
{
    cv_live.v[p] = (uint8_t)clampi((int32_t)cv_live.v[p] + e, CFT_32, CFT_4);
}

/* the main loop's state between passes */
static uint32_t prev, t_change, dirty, page, frame_t, full = 1, cpu_t, cpu_show, foot_t, oct_dn, oct_used, hit_seen;
static uint8_t strip_drawn[12];                 /* what the strip shows now */
static uint8_t held[27];                        /* the note each key plays */
#if BOARD_SMK37
static const uint8_t WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};   /* white key -> key */
static uint8_t pad_note[16], ext_note[FM1_NKEY];
static smk_pw_t wheel;
#endif

static void app_init(void)
{
#if BOARD_SMK37
    smk_pad_events = 1;                         /* the pads as events (smk_pad_take): they play here, lit while they sound */
#endif
    cv_init();
#ifdef CHRONOS_DRY
    cv_live.v[CP_DLY_MIX] = 0;                  /* (host tests: the voice without its echo and hall) */
    cv_live.v[CP_REV_MIX] = 0;
#endif
    set_load();
    midi_ch = set.ch;
    clk_tempo = set.tempo;
    clock_set_sync(set.sync_int);
    click_on = set.click;
    link_set(set.link);
}

/* one pass of the main loop (the browser's emulator calls it once a millisecond: web/emu/fm1_web.c) */
static void app_loop(void)
{
    uint32_t k;
    uint32_t keys, down, up, rel, b, lit = 0;
    int32_t oct = (int8_t)set.oct, e;
    uint32_t base = (uint32_t)((int32_t)KEY0 + 12 * oct);
    if (mirror_poll()) full = 1;            /* FM-1 Mirror opened (or rows were lost): everything drawn again */
    if (backup_poll()) { platform_poll(); full = 1; return; }   /* a restore from the backup page: nothing else */
    platform_poll();
    clock_poll();
    host_trace_osc();

    if (link_mode == 2u) {                  /* VIBE LINK CONTROL: the panel is the VIBE's */
        int32_t o = oct;
        if (link_control(&o)) { full = 1; prev = fm1_in.notes; }
        if (o != oct) { set.oct = (uint8_t)clampi(o, -3, 3); dirty = 1; t_change = fm1_ms; }
        set.link = link_mode;
        midi_poll(0);                       /* (MIDI in still plays nothing here: the voice was stopped) */
        kill();
        return;
    }

    keys = fm1_in.notes;                    /* bit k: key k (0 = F3 .. 26 = G5) */
    down = keys & ~prev;
    up = prev & ~keys;
    prev = keys;
    for (k = 0; k < 27u; k++) {             /* (a key stops the note it started: the octave may change meanwhile) */
#if BOARD_SMK37
        uint32_t vel = fm1_in.key_vel[SMK_KEY_F3 + k];   /* the SMK's keys feel the velocity */
#else
        uint32_t vel = 100;
#endif
        if (down >> k & 1u) { held[k] = (uint8_t)(base + k); key_note(1, held[k], vel); }
        if (up >> k & 1u) key_note(0, held[k], 0);
    }
#if BOARD_SMK37
    while ((e = smk_extkey_take()) >= 0) {  /* the keys left and right of the FM-1's 27: key << 8 | velocity */
        uint32_t key = (uint32_t)e >> 8, vel = (uint32_t)e & 0x7Fu;
        if (key >= FM1_NKEY) continue;
        if (vel) { ext_note[key] = (uint8_t)(base + key - SMK_KEY_F3); key_note(1, ext_note[key], vel); }
        else if (ext_note[key]) { key_note(0, ext_note[key], 0); ext_note[key] = 0; }
    }
    while ((e = smk_pad_take()) >= 0) {     /* a pad: hardware pad << 8 | velocity (0 = let go) */
        uint32_t pad = ((uint32_t)e >> 8) & 15u, vel = (uint32_t)e & 0x7Fu;
        uint32_t w = pad < 8u ? pad + 8u : pad - 8u;   /* bottom row = white keys 1-8, top row 9-16 */
        if (vel) { pad_note[pad] = (uint8_t)(base + WHITE[w]); key_note(1, pad_note[pad], vel); }
        else if (pad_note[pad]) { key_note(0, pad_note[pad], 0); pad_note[pad] = 0; }
    }
    wheel_q12 = smk_pw_bend(&wheel, fm1_in.wheel[0], fm1_ms);   /* 1/4096 semitone */
#endif

    b = fm1_input_edges(&rel);              /* buttons pressed / let go since the last call (bit = button id) */
    link_buttons(b, rel);                   /* (VIBE LINK ON: they go out as well) */
    link_master();

    /* OCT- / OCT+: a step on release, unless ALGORITHM turned meanwhile; both together: octave and transpose 0 */
    oct_dn |= b & (1u << BTN_OCT_DOWN | 1u << BTN_OCT_UP);
    if ((oct_dn & (1u << BTN_OCT_DOWN | 1u << BTN_OCT_UP)) == (1u << BTN_OCT_DOWN | 1u << BTN_OCT_UP) && !oct_used) {
        set.oct = 0; set.tr = 0; oct_used = 1; dirty = 1; t_change = fm1_ms;
    }
    if (rel & (1u << BTN_OCT_DOWN | 1u << BTN_OCT_UP) & oct_dn) {
        if (!oct_used) {
            int32_t o = oct + (rel >> BTN_OCT_UP & 1u ? 1 : -1);
            if (o >= -3 && o <= 3) { set.oct = (uint8_t)o; dirty = 1; t_change = fm1_ms; }
        }
        oct_dn &= ~rel;
        if (!oct_dn) oct_used = 0;
    }
    if ((e = link_enc_take(ENC_ALGORITHM)) != 0) {
        if (oct_dn) {                       /* with an OCT held: the transpose */
            set.tr = (uint8_t)clampi((int8_t)set.tr + e, -12, 12);
            oct_used = 1; dirty = 1; t_change = fm1_ms;
        } else { foot_step(CP_O2_FOOT, e); foot_t = fm1_ms | 1u; }
    }
    if ((e = link_enc_take(ENC_PRESETS)) != 0) { foot_step(CP_O1_FOOT, e); foot_t = fm1_ms | 1u; }

    if (b & (1u << BTN_PLAY)) hold_set(!hold);
    if (b & (1u << BTN_ARP)) kill();
    if (b & (1u << BTN_SEQ)) cv_live.v[CP_SYNC] ^= 1u;
    cv_fx_throw = fm1_in.buttons >> BTN_REC & 1u;
    if (b & (1u << BTN_GLO)) page = page == 1u ? 0u : 1u;
    if (b & (1u << BTN_FX)) page = page == 2u ? 3u : 2u;   /* SPACE: the echo, again the hall */
    if (b & (1u << BTN_HOME)) page = 0;
    if ((e = link_enc_take(ENC_SELECT)) != 0 && page >= 2u) page = e > 0 ? 3u : 2u;   /* SELECT: within SPACE */
    if (cv_ui_attacks != hit_seen) { hit_seen = cv_ui_attacks; t_hit = fm1_ms | 1u; }
    if (page != 1u) {                       /* HOME: cutoff, resonance, mix, detune; SPACE: the echo, the hall */
        for (k = 0; k < 4u; k++)
            if ((e = link_enc_take(ENC_KNOB1 + k)) != 0 && KP[page][k] < NCP)
                cv_live.v[KP[page][k]] = (uint8_t)clampi((int32_t)cv_live.v[KP[page][k]] + e, 0, 127);
    } else {                                /* GLOBAL */
        int32_t c;
        uint32_t chg = 0;
        if ((e = link_enc_take(ENC_KNOB1)) != 0) { c = (int32_t)set.ch + e; set.ch = (uint8_t)clampi(c, 0, 16); chg = 1; }
        if ((e = link_enc_take(ENC_KNOB2)) != 0) { set.sync_int = e > 0; clock_set_sync(set.sync_int); chg = 1; }
        if ((e = link_enc_take(ENC_KNOB3)) != 0) { c = (int32_t)set.tempo + e; set.tempo = (uint8_t)clampi(c, 40, 240); clk_tempo = set.tempo; chg = 1; }
        if ((e = link_enc_take(ENC_KNOB4)) != 0) { set.click = e > 0; click_on = set.click; chg = 1; }
        if (b & (1u << BTN_SEL)) { link_set(link_mode + 1u); set.link = link_mode; chg = 1; }
        if (chg) { dirty = 1; t_change = fm1_ms; }
        if (link_mode == 2u) { kill(); return; }
    }
    midi_ch = set.ch;
    cv_transpose = (int8_t)set.tr;

    midi_poll(0);

    oct = (int8_t)set.oct;
    base = (uint32_t)((int32_t)KEY0 + 12 * oct);
    for (k = 0; k < 27u; k++)               /* what sounds, on the keys of this octave */
        if (base + k < 128u && note_on[(base + k) >> 5] >> ((base + k) & 31u) & 1u)
            lit |= 1u << k;
    for (k = 0; k < 27u; k++)
        fm1_led_key(KEY_LED(k), lit >> k & 1u);
    fm1_led_key(BTN_OCT_DOWN, oct < 0);
    fm1_led_key(BTN_OCT_UP, oct > 0);
    fm1_led_key(BTN_HOME, page == 0u);
    fm1_led_key(BTN_GLO, page == 1u);
    fm1_led_key(BTN_FX, page >= 2u);
    fm1_led_key(BTN_PLAY, hold);
    fm1_led_key(BTN_REC, cv_fx_throw);
    fm1_led_key(BTN_SEQ, cv_live.v[CP_SYNC] != 0u);
#if BOARD_SMK37
    for (k = 0; k < 16u; k++) {             /* a pad glows gold while its key sounds */
        uint32_t w = k < 8u ? k + 8u : k - 8u, on = lit >> WHITE[w] & 1u;
        padled_set(k, on ? 120 : 6, on ? 90 : 4, on ? 20 : 1);
    }
    padled_flush();                         /* (sends only what changed) */
#endif

    if (fm1_ms - cpu_t >= 2000u) { cpu_t = fm1_ms; cpu_show = cpu_pk; cpu_pk = 0; }   /* the worst of 2 s */
    idle_ok = 1;                            /* the drawing below may read MIDI meanwhile (LCD_IDLE) */
    if (full || fm1_ms - frame_t >= 50u) {  /* the stage, 20 frames a second (GLOBAL's frame: twice a second) */
        if (full || page != 1u || fm1_ms - frame_t >= 500u) {
            frame_t = fm1_ms;
            if (foot_t && fm1_ms - foot_t > 1200u) foot_t = 0;   /* a changed footage glows 1.2 s */
            draw_stage(page, foot_t != 0u, cpu_show);
        }
    }
    {
        uint8_t now[12] = {(uint8_t)page, 0, 0, 0, 0, set.oct, set.tr, set.ch, set.tempo,
                           (uint8_t)(set.sync_int | set.click << 1 | clk_ext() << 2), (uint8_t)midi_src, 1};
        for (k = 0; k < 4u; k++)                /* the values the K's show on this page */
            now[1u + k] = KP[page][k] < NCP ? cv_live.v[KP[page][k]] : 0u;
        if (full || memcmp(now, strip_drawn, sizeof now)) { memcpy(strip_drawn, now, sizeof now); draw_strip(page); }
    }
    full = 0;
    idle_ok = 0;

    if (dirty && quiet() && !clk_run && fm1_ms - t_change > 2000u) {   /* 2 s after the change, silent and stopped (an
                                             * erase stalls the sound and the clock) */
        set_check();
        settings_save(&set, sizeof set);
        dirty = 0;
    }
}

static void app_main(void)
{
    app_init();
    for (;;) app_loop();
}
