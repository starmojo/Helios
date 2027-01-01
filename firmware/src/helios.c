/* SPDX-License-Identifier: GPL-3.0-only */
/* Helios: an Erebus-inspired live synth for the M-VAVE FM-1 (SPEC.md), on Dinghy's platform. One voice: two
 * oscillators played paraphonically, one filter and amplifier (helios_voice.h, the
 * engine from OberVave; helios_notes.h, the held notes), an echo (helios_fx.h), a hall (helios_hall.h),
 * and HOME's sun (helios_sun.h). Below it, platform.c is Dinghy's (updates, the USB rescue, MIDI over
 * USB and the TRS jack, USB audio, keys, knobs, LEDs, the screen, flash storage; the FM-1 and the SMK-37), and the
 * kit_*.h files bring MIDI, the clock, the backup and FM-1 Mirror.
 *
 *   keys       play the voice (the factory sound HeliOS); the notes go out over USB-MIDI too, on the MIDI channel
 *   K1..K4     HOME: cutoff, resonance, ENV AMT, PITCH (SELECT there: other pages' knobs). GLOBAL: MIDI channel, SYNC, tempo
 *   PRESETS    OSC1's footage (32' 16' 8' 4'); ALGORITHM OSC2's
 *   OCT- OCT+  the octave on release (+-3, kept in flash); both together: SCALE GUIDE (the SMK-37: the octave to 0)
 *   PLAY       HOLD: released notes keep sounding; off lets go of what no key or pedal holds (the PLAY LED); on the
 *              sequencer's page, start / stop
 *   REC        FX + REC selects throw, tremolo or hall freeze. FX + PLAY taps tempo.
 *   SEQ        the step sequencer's page (TEMPO, STEPS, GATE, RATE), again: back; there PLAY starts / stops it
 *   ARP        the arpeggiator on and its page (MODE, RATE, OCTAVES, GATE); on its page, ARP off again
 *   HOME GLO   the pages: HOME the sun, GLO the settings (GLOBAL, BACKLIGHT, OUTPUT)
 *   FX         ECHO, HALL REVERB, MASTER (the DJ filter and the compressor), a page a press (SELECT too)
 *   ENV        AMP ENVELOPE, FILTER ENVELOPE, FILTER MOD
 *   LFO        LFO (rate, shape, target, depth), CHORUS, PHASER, TREMOLO, ROTARY
 *   EDIT       OSCILLATORS, CHARACTER, GLIDE NOISE, HARMONICS (the drive stage, SYNC), SUB FEEDBACK
 *   MASTER     the volume (platform.c); MIDI CC 7 too
 *   MIDI in    notes from USB or the TRS jack into the same held notes as the keys, with velocity; pitch bend (+-2),
 *              the mod wheel (vibrato), the sustain pedal, all notes off; CC 74 cutoff, 71 resonance, 5 glide; a MIDI
 *              clock (24 a quarter, START / STOP) runs the transport and the arpeggiator
 *   USB        audio into any DAW or phone (16-bit stereo, 44.1 / 48 kHz), FM-1 Mirror, the backup page
 *   SMK-37     the keys with velocity, the outer keys too, the pads (white keys F3..G5, lit while they sound), the
 *              pitch wheel bends +-2 semitones
 *
 * Rules of the road (the chip has no FPU and no libgcc): integers only, no float, no 64-bit division.
 * tests/host.c runs this file on a computer: the screen as a PNG, the sound as a WAV.
 * What platform.c and the kit offer: docs/API.md. The chip's rules: docs/RULES.md. */
#include <stdint.h>
#define APP_NAME "HELIOS"                      /* the rescue and the crash screen say this */
#define CV_MAX (240u * 168u)                    /* the canvas: the stage, 240 x 168 (gfx.c; STAGE_H) */
static void app_idle(void);
static void clock_rt(uint32_t st);
#define LCD_IDLE app_idle                       /* while the screen's DMA runs: the keys, MIDI in (platform.c) */
#define MIDI_RT_HOOK(st) clock_rt(st)           /* clock and transport as they arrive (usb.c, midi_uart.c): kit_clock.h */
#define LCD_MIRROR 1                            /* what is painted also goes to FM-1 Mirror: kit_mirror.h */
#define STORE_MAGIC 0x534F4C48u                 /* "HLOS": Helios's settings and blobs (store.h; Dinghy's "DNGY" is not read) */
#define BACKUP_TAG0 'H'                         /* the backup's SysEx tag (kit_backup.h): Helios "HL" */
#define BACKUP_TAG1 'L'
#if defined(DINGHY_HOST) && !defined(DINGHY_WEB)   /* (tests/host.c: printf) */
static void host_report(void);
#define HOST_REPORT host_report                 /* (tests/host.c, at the end of a run: the audio block's time) */
static void host_boot(void);
#define HOST_BOOT host_boot                     /* (tests/host.c "boot": a power cycle, the flash kept) */
#endif
#include "platform.c"
#if BOARD_SMK37
#include "smk_wheel.h"
#endif

/* ---- the second core (OberVave 3.8's scheme, its HAL hal/fm1_cpu1.h): one job each audio block, handed over at the
 * block's start (c1_start, below the effects): the rotary over the last block's input (fx_rot), then the hall's tank over
 * the last block's send (fx_hall). Both sound one block (5.8 ms) later; core 0 makes the voice and the other effects
 * meanwhile, and waits for the rotary's part at fx_rot (c1_wait_rot), for the rest at fx_hall (c1_wait). With no second
 * core (the SMK-37, the host, or it did not answer) core 0 runs the same job at the same place: the same numbers, the
 * same delay. Only the job touches the rotary's and the tank's state while its part is out. */
#if !defined(DINGHY_HOST) && FELUCCA_CPU1
#define C1_OK() (cpu1_state == CPU1_OK)
#define C1_RUN(fn, a) fm1_cpu1_run(fn, a)
#define C1_WAIT() fm1_cpu1_wait()
#define C1_LOST() (fm1_cpu1_hold(), cpu1_state = CPU1_FAILED)   /* (one core from here on) */
#define C1_TICKS() fm1_ticks()
#define C1_TPU FM1_TICKS_PER_US
#define C1_POST(w, v) ((void)fm1_cpu1_ld(w), fm1_cpu1_st(w, v))   /* (the load's csync: what the job wrote before
                                                                     * it, then the word) */
#define C1_SEEN(w) fm1_cpu1_ld(w)
#else
#define C1_OK() 0
#define C1_RUN(fn, a) 0
#define C1_WAIT() 0
#define C1_LOST() ((void)0)
#define C1_TICKS() 0u
#define C1_TPU 1u
#define C1_POST(w, v) (*(w) = (v))
#define C1_SEEN(w) (*(w))
#endif
static volatile uint32_t cv_c1_us;              /* (-> GLOBAL) the second core's time on its last job, us */
static volatile uint32_t c1_rot_n;              /* (core 1 -> 0) the last job whose rotary part is done */
static uint32_t c1_seq, c1_out, c1_lost;        /* the job's number; it is out; it was lost this block */

static int c1_wait_rot(void)                    /* the job's rotary part back: 0, or -1 lost (the block's wet too) */
{
    uint32_t t0 = C1_TICKS();
    if (!c1_out) return c1_lost ? -1 : 0;
    while (C1_SEEN(&c1_rot_n) != c1_seq)
        if (C1_TICKS() - t0 > 8000u * C1_TPU) {   /* (8 ms: far past any stretch, as fm1_cpu1_wait) */
            C1_LOST();
            c1_out = 0;
            c1_lost = 1;
            return -1;
        }
    return 0;
}
static int c1_wait(void)                        /* the whole job back: 0, or -1 lost */
{
    if (c1_out) {
        c1_out = 0;
        if (C1_WAIT() != 0) { C1_LOST(); c1_lost = 1; }
    }
    return c1_lost ? -1 : 0;
}

/* ---- the sound (runs in the audio ISR: keep it short, no flash, no screen) */
#include "helios_voice.h"
#include "helios_fx.h"
#include "helios_mod.h"                       /* the chorus, the phaser, the tremolo */
static volatile int32_t wheel_q12;              /* the SMK-37's pitch wheel, 1/4096 semitone (MIDI's bend: kit_midi.h) */
static volatile uint32_t knob_bend = 64;        /* (main loop) HOME's K4 PITCH, 0..127, 64 = none; it stays where it
                                                 * is turned (the author), HOME pressed on HOME brings it back */
/* the audio block's time (fm1_ticks, docs/RULES.md: aim under 2900 us of the 5800): the last, the worst since the
 * main loop last took it, and a sum for the average (host: tests/host.c prints them) */
static volatile uint32_t cpu_us, cpu_pk, cpu_max, cpu_sum, cpu_n;

#include "helios_hall.h"                      /* (it reads sine) */
#include "helios_master.h"                    /* MASTER: the DJ filter, the drive and the compressor, last */

static void c1_job(uint32_t seq)                /* (core 1, or here) the rotary, then the tank, on the last block */
{
    uint32_t t0 = C1_TICKS();
    if (rot_wn) rot_run(rot_wn);
    C1_POST(&c1_rot_n, seq);
    if (hl_wn) hl_tank(hl_wn);
    if (C1_OK()) cv_c1_us = (C1_TICKS() - t0) / C1_TPU;
}
static void c1_start(void)                      /* at the block's start, before the voice */
{
    c1_lost = 0;
    hl_wn = hl_sn; hl_sn = 0;
    rot_wn = rot_sn; rot_sn = 0;
    if (!hl_wn && !rot_wn) return;
    c1_seq++;
    if (C1_OK() && C1_RUN(c1_job, c1_seq)) c1_out = 1;
    else c1_job(c1_seq);
}

/* 24 times a quarter while the transport runs (kit_clock.h, in the ISR): the arpeggiator's and the sequencer's grid.
 * (The click on the beat is gone, the author: not this instrument's) */
static void app_tick(uint32_t tick, uint32_t ofs)
{
    if (cv_arp.on && tick % ARP_TICKS[cv_arp.rate % ARP_NRATE] == 0u) cv_arp_at = (int32_t)ofs;   /* (ARP: the
                                                 * master's grid, synced) */
    if (cv_seq.on && tick % ARP_TICKS[cv_seq.rate % ARP_NRATE] == 0u) cv_seq_at = (int32_t)ofs;   /* (SEQ: the
                                                 * transport's grid, always) */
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
static void pre_program(uint32_t n);
#define MIDI_PROGRAM(n) pre_program(n)         /* a program change loads preset n + 1 */
#include "kit_midi.h"

static void app_audio(int32_t *out, uint32_t n)
{
    uint32_t i, t0 = fm1_ticks(), us;
    int32_t vol;
    cv_arp_at = cv_seq_at = -1;
    clock_audio(n);                             /* the transport first: its ticks for this block */
    cv_arp.step_len = clock_quarter() * ARP_TICKS[cv_arp.rate % ARP_NRATE] / 24u;   /* (whole: kit_clock.h) */
    cv_arp.synced = clk_run;                    /* (a master's transport runs: its grid) */
    cv_seq.step_len = clock_quarter() * ARP_TICKS[cv_seq.rate % ARP_NRATE] / 24u;
    cv_seq.running = clk_run;
    {                                           /* HOME's PITCH: +-12 semitones at its ends, eased over ~45 ms */
        static int32_t kb;
        kb += (((int32_t)knob_bend - 64) * 196608 - kb) >> 3;   /* (Q8 of 1/4096 semitone: 64 steps = an octave) */
        cv_bend8 = (bend_q12() + wheel_q12 + (kb >> 8)) >> 4;   /* 1/4096 -> 1/256 semitone */
    }
    cv_mod = midi_mod;
    c1_start();                                 /* the rotary and the hall's tank on the last block, on the second core
                                                 * meanwhile */
    cv_render(out, n);
    fx_mod(out, n);                             /* the chorus and the phaser: the voice becomes stereo */
    fx_trem(out, n);                            /* the tremolo, before the echo: the repeats keep the pulse */
    fx_rot(out, n);                             /* the rotary: the drum after them, as a speaker would be */
    fx_echo(out, n);                            /* the echo after the voice, before the volume: its tail rides MASTER */
    fx_hall(out, n);                            /* then the hall, over the voice and its echo */
    if (cv_mono)                                /* OUTPUT MONO: both sides the sum (one cable, either jack) */
        for (i = 0; i < n; i++) out[2u * i] = out[2u * i + 1u] = (out[2u * i] + out[2u * i + 1u]) >> 1;
    fx_master(out, n);                          /* MASTER: the DJ filter and the compressor, over everything */
    ms_analyse(out, n);                         /* (its page's prism: only while it is up) */
    vol = midi_vol_q15();
    for (i = 0; i < 2u * n; i++)                /* the output stage: CC 7, then a gentle tanh, never a hard clip */
        out[i] = softclip((int32_t)(((int64_t)clampi(out[i], -262144, 262143) * vol) >> 15));
    ms_meter(out, n);
    us = (fm1_ticks() - t0) / FM1_TICKS_PER_US;
    cpu_us = us;
    if (us > cpu_pk) cpu_pk = us;
    if (us > cpu_max) cpu_max = us;
    cpu_sum += us;
    cpu_n++;
}

#include "helios_sun.h"                        /* (it reads sine, the voice and the echo) */

/* ---- notes (main loop): what sounds and what HOLD keeps, by bit, into the voice's held notes (helios_notes.h) */
static uint32_t note_on[4];                     /* posted on and not yet off */
static uint32_t latch[4];                       /* of those, let go while HOLD was on */
static uint32_t unlatch[4];                     /* HOLD's bass or melody struck again: let go, it ends and frees its oscillator */
static uint32_t hold;
static uint32_t hold_bass = CN_NO_NOTE, hold_melody = CN_NO_NOTE;

/* the sequencer's step entry (main loop): on its page while it is stopped (seq_rec), a note struck goes into the step
 * under the cursor, two struck together make a two-note step (the lowest and the highest), and the cursor moves on
 * when they are all let go. The keys and MIDI alike: play and stop below */
static uint32_t seq_rec, seq_cur, seq_dirty;    /* entry on; the cursor (0..STEPS-1); the pattern to flash */
static uint32_t seq_ent[4];                     /* the notes of the step being entered, still down */
static void seq_enter(uint32_t note)
{
    uint32_t c = seq_cur % SEQ_N, first = !(seq_ent[0] | seq_ent[1] | seq_ent[2] | seq_ent[3]);
    seq_ent[note >> 5] |= 1u << (note & 31u);
    if (first || cv_seq.lo[c] == SEQ_REST) cv_seq.lo[c] = cv_seq.hi[c] = (uint8_t)note;
    else if (note < cv_seq.lo[c]) cv_seq.lo[c] = (uint8_t)note;
    else if (note > cv_seq.hi[c]) cv_seq.hi[c] = (uint8_t)note;
    seq_dirty = 1;
}
static void seq_let_go(uint32_t note)
{
    uint32_t bit = 1u << (note & 31u);
    if (!(seq_ent[note >> 5] & bit)) return;
    seq_ent[note >> 5] &= ~bit;
    if (!(seq_ent[0] | seq_ent[1] | seq_ent[2] | seq_ent[3])) seq_cur = (seq_cur + 1u) % cv_seq.len;
}

static void release_latched(uint32_t bass, uint32_t melody)
{
    uint32_t n;
    for (n = 0; n < CN_NO_NOTE; n++) {
        uint32_t i = n >> 5, bit = 1u << (n & 31u);
        if ((latch[i] & bit) && n != bass && n != melody) {
            latch[i] &= ~bit;
            note_on[i] &= ~bit;
            cn_post(0, n, 0);
        }
    }
}

static void hold_assign(void)
{
    uint32_t n, bass = CN_NO_NOTE, melody = CN_NO_NOTE;
    if (hold && !cv_arp.on) {
        /* Starting over a chord uses its outer keys. */
        for (n = 0; n < CN_NO_NOTE; n++) {
            if (!(note_on[n >> 5] >> (n & 31u) & 1u)) continue;
            if (bass == CN_NO_NOTE) bass = n;
            else melody = n;
        }
        release_latched(bass, melody);
    }
    if (bass == hold_bass && melody == hold_melody) return;
    hold_bass = bass;
    hold_melody = melody;
    cn_post(CN_HOLD, bass, melody);
}

static void play(uint32_t note, uint32_t vel)
{
    uint32_t bit, event = 1u;
    if (note > 127u || !vel) return;
    if (seq_rec) seq_enter(note);
    if (hold && cv_arp.on) {                    /* ARP: HOLD keeps the chord; a key struck when no key is down starts
                                                 * a new one (what HOLD kept ends) */
        if (!((note_on[0] & ~latch[0]) | (note_on[1] & ~latch[1]) | (note_on[2] & ~latch[2]) | (note_on[3] & ~latch[3])))
            release_latched(note, CN_NO_NOTE);
    } else if (hold) {
        if ((latch[note >> 5] >> (note & 31u) & 1u) && (note == hold_bass || note == hold_melody))
            unlatch[note >> 5] |= 1u << (note & 31u);   /* (struck again: it sounds while the key is down) */
        else if (hold_bass == CN_NO_NOTE && note != hold_melody) {
            hold_bass = note;
            event = CN_BASS_ON;
        } else if (note != hold_bass) {
            hold_melody = note;
            release_latched(hold_bass, hold_melody);
            event = CN_MELODY_ON;
        }
    }
    bit = 1u << (note & 31u);
    note_on[note >> 5] |= bit;
    latch[note >> 5] &= ~bit;                   /* (struck again while held: a key holds it now) */
    cn_post(event, note, vel);
#if defined(DINGHY_HOST) && !defined(DINGHY_WEB)
    uint32_t k;
    printf("%6u ms  on", fm1_ms);
    for (k = 0; k < 128u; k++) if (note_on[k >> 5] >> (k & 31u) & 1u) printf(" %u", k);
    printf("\n");
#endif
}
static void stop(uint32_t note)
{
    uint32_t bit;
    note &= 127u;
    bit = 1u << (note & 31u);
    seq_let_go(note);
    if (!(note_on[note >> 5] & bit)) return;    /* (all notes off sends 128: only the held ones go on) */
    if (unlatch[note >> 5] & bit) {
        unlatch[note >> 5] &= ~bit;
        if (hold && !cv_arp.on && (note == hold_bass || note == hold_melody)) {   /* (its role freed: the next note
                                                 * struck is the bass; the melody falls back to the bass) */
            if (note == hold_bass) hold_bass = CN_NO_NOTE;
            else hold_melody = CN_NO_NOTE;
            note_on[note >> 5] &= ~bit;
            cn_post(0, note, 0);
            cn_post(CN_HOLD, hold_bass, hold_melody);
            return;
        }
    }
    if (hold && (cv_arp.on || note == hold_bass || note == hold_melody)) { latch[note >> 5] |= bit; return; }
    note_on[note >> 5] &= ~bit;
    cn_post(0, note, 0);
}
static void all_off(void)
{
    uint32_t i;
    for (i = 0; i < 4u; i++) note_on[i] = latch[i] = unlatch[i] = seq_ent[i] = 0;
    hold_bass = hold_melody = CN_NO_NOTE;
    cn_post_panic();
}
static void hold_set(uint32_t on)               /* off: what only HOLD kept ends now */
{
    hold = on;
    if (!on) release_latched(CN_NO_NOTE, CN_NO_NOTE);
    hold_assign();
}
static void kill(void)                          /* HOLD off, every held note gone (keys, MIDI, pedal), the voice cut */
{
    uint32_t i;
    hold = 0;
    hold_bass = hold_melody = CN_NO_NOTE;
    for (i = 0; i < 4u; i++) note_on[i] = latch[i] = unlatch[i] = mk_sus[i] = seq_ent[i] = 0;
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
    else if (n == 5u) cv_live.v[CP_GLIDE] = cv_live.v[CP_GLIDE2] = (uint8_t)v;   /* (both glides) */
}

#if defined(DINGHY_HOST) && !defined(DINGHY_WEB)   /* (tests/host.c: printf) */
static void host_report(void)                   /* (this computer's time, not the chip's: see tests/host.c) */
{
    printf("audio  block %u us average, %u us worst over %u blocks (host clock; the chip's budget is 5800, aim < 2900)\n",
           cpu_n ? cpu_sum / cpu_n : 0u, cpu_max, cpu_n);
    printf("lights buttons %#x keys %#x ns %u\n", host_bg_buttons, host_bg_keys, host_bg_ns);   /* (tests/lights_check.py) */
    printf("params cutoff %u time %u attack %u blend %u reso %u hall air %u bend %u\n", cv_live.v[CP_CUTOFF], cv_live.v[CP_DLY_TIME],
           cv_live.v[CP_AA], cv_live.v[CP_MIX], cv_live.v[CP_RESO], cv_live.v[CP_REV_CHAR],
           knob_bend);                          /* (tests/quick_check.py) */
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

#include "kit_mirror.h"                         /* FM-1 Mirror: the screen on a computer */
#define BACKUP_STOP() (kill(), cv_seq.on = 0, clock_stop())
#include "kit_backup.h"                         /* the backup page: settings, blobs, slots to a file and back */

/* ---- what survives a power-off (add yours, up to SECTOR_MAX bytes) */
#define NPRE 32u                                /* presets in the bank (blob 0) */
#define SET_VER 10u
/* 3 added the lights (bright 0..100 %, area: LIGHT_*) and the scale guide (on, root 0..11, mode: SCALE_MASK);
 * 4 the preset last loaded or saved (0..NPRE-1); 5 what REC does while held (0 the echo's throw, 1 the tremolo, 2 retired, 3 freeze);
 * 6 the arpeggiator's MODE, RATE, OCTAVES (1..4), GATE (1..100 %); 7 the OUTPUT (0 stereo, 1 mono); 8 MASTER's FILTER
 * (0..127, 64 off) and COMP (0..127, 0 off); 9 MASTER's DRIVE (0..127, 0 off) and the compressor's MIX (0..127, 127 all
 * compressed). 10 adds the HOME picture. click and link: reserved (the click and VIBE LINK are gone) */
typedef struct { uint8_t oct, ch, ver, sync_int, tempo, click, link, tr; } set2_t;
typedef struct { uint8_t oct, ch, ver, sync_int, tempo, click, link, tr, bright, area, scale, root, mode; } set3_t;
typedef struct { uint8_t oct, ch, ver, sync_int, tempo, click, link, tr, bright, area, scale, root, mode, preset; } set4_t;
typedef struct { uint8_t oct, ch, ver, sync_int, tempo, click, link, tr, bright, area, scale, root, mode, preset, rec; } set5_t;
typedef struct {
    uint8_t oct, ch, ver, sync_int, tempo, click, link, tr, bright, area, scale, root, mode, preset, rec;
    uint8_t arp_mode, arp_rate, arp_oct, arp_gate;
} set6_t;
typedef struct {
    uint8_t oct, ch, ver, sync_int, tempo, click, link, tr, bright, area, scale, root, mode, preset, rec;
    uint8_t arp_mode, arp_rate, arp_oct, arp_gate, out;
} set7_t;
typedef struct {
    uint8_t oct, ch, ver, sync_int, tempo, click, link, tr, bright, area, scale, root, mode, preset, rec;
    uint8_t arp_mode, arp_rate, arp_oct, arp_gate, out, m_filt, m_comp;
} set8_t;
typedef struct {
    uint8_t oct, ch, ver, sync_int, tempo, click, link, tr, bright, area, scale, root, mode, preset, rec;
    uint8_t arp_mode, arp_rate, arp_oct, arp_gate, out, m_filt, m_comp, m_drive, m_cmix;
} set9_t;
static struct {
    uint8_t oct, ch, ver, sync_int, tempo, click, link, tr, bright, area, scale, root, mode, preset, rec;
    uint8_t arp_mode, arp_rate, arp_oct, arp_gate, out, m_filt, m_comp, m_drive, m_cmix, home;
} set = {0, 0, SET_VER, 0, 120, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, ARP_UP, 3, 1, 50, 0, 64, 0, 0, 127, HOME_ORIGINAL};

static void set_check(void)
{
    if ((int8_t)set.oct < -3 || (int8_t)set.oct > 3) set.oct = 0;
    set.tr = 0;                                 /* (the transpose's old byte: gone, the author kept only the octave) */
    if (set.ch > 16u) set.ch = 0;
    if (set.tempo < 40u || set.tempo > 240u) set.tempo = 120;
    set.sync_int &= 1u; set.out &= 1u;
    if (set.home >= HOME_COUNT) set.home = HOME_ORIGINAL;
    set.click = set.link = 0;                   /* (reserved) */
    if (set.m_filt > 127u) set.m_filt = 64;
    if (set.m_comp > 127u) set.m_comp = 0;
    if (set.m_drive > 127u) set.m_drive = 0;
    if (set.m_cmix > 127u) set.m_cmix = 127;
    if (set.bright > 100u) set.bright = 0;
    if (set.area > 3u) set.area = 0;
    set.scale &= 1u;
    if (set.root > 11u) set.root = 0;
    if (set.mode > 10u) set.mode = 0;
    if (set.preset >= NPRE) set.preset = 0;
    if (set.rec == 2u || set.rec > 3u) set.rec = 0;
    if (set.arp_mode >= ARP_NMODE) set.arp_mode = ARP_UP;
    if (set.arp_rate >= ARP_NRATE) set.arp_rate = 3;
    if (set.arp_oct < 1u || set.arp_oct > 4u) set.arp_oct = 1;
    if (set.arp_gate < 1u || set.arp_gate > 100u) set.arp_gate = 50;
}
static void set_load(void)
{
    if (settings_load(&set, sizeof set) || set.ver != SET_VER) {
        set9_t v9;
        set8_t v8;
        set7_t v7;
        set6_t v6;
        set5_t v5;
        set4_t v4;
        set3_t v3;
        set2_t v2;
        struct { uint8_t oct, ch; } old;        /* 0.5 kept the octave and the channel only */
        memset(&set, 0, sizeof set);
        set.m_filt = 64;                        /* (MASTER: off) */
        set.m_cmix = 127;                       /* (the compressor all wet, as before MIX) */
        if (!settings_load(&v9, sizeof v9) && v9.ver == 9u) {
            memcpy(&set, &v9, sizeof v9);
            set.ver = SET_VER;
            set_check();
            return;
        }
        if (!settings_load(&v8, sizeof v8) && v8.ver == 8u) {   /* (DRIVE off) */
            memcpy(&set, &v8, sizeof v8);
            set.ver = SET_VER;
            set_check();
            return;
        }
        if (!settings_load(&v7, sizeof v7) && v7.ver == 7u) {
            memcpy(&set, &v7, sizeof v7);
            set.ver = SET_VER;
            set_check();
            return;
        }
        if (!settings_load(&v6, sizeof v6) && v6.ver == 6u) {   /* (the output: stereo) */
            memcpy(&set, &v6, sizeof v6);
            set.ver = SET_VER;
            set_check();
            return;
        }
        if (!settings_load(&v5, sizeof v5) && v5.ver == 5u) memcpy(&set, &v5, sizeof v5);
        else if (!settings_load(&v4, sizeof v4) && v4.ver == 4u) memcpy(&set, &v4, sizeof v4);   /* (REC: the throw) */
        else if (!settings_load(&v3, sizeof v3) && v3.ver == 3u) memcpy(&set, &v3, sizeof v3);   /* (the preset: 1) */
        else if (!settings_load(&v2, sizeof v2) && v2.ver == 2u) memcpy(&set, &v2, sizeof v2);   /* (the lights: off) */
        else {
            if (!settings_load(&old, sizeof old)) set.oct = old.oct, set.ch = old.ch;
            set.tempo = 120;
        }
        set.ver = SET_VER;
        set.arp_mode = ARP_UP; set.arp_rate = 3; set.arp_oct = 1; set.arp_gate = 50;   /* (new in 6: 1/16, half a step) */
    }
    set_check();
}

#define KEY0 53u                                /* key 0 = F3 at octave 0 */

/* ---- the lights and the scale guide (Meldream's LIGHTS and SCALE, starmojo/meldream firmware/src/mel.c): the
 * panel's backlight, BRIGHT 0..100 % on the AREA chosen, and with the guide on, the keys of a scale lit in its place
 * (they keep BRIGHT; sounding keys light fully as ever). Lighting only: every key plays as before. FM-1 only (the
 * SMK-37's keys have no LEDs). Dinghy's hal/ has the backlight layer (fm1_led_bg, fm1_led_bg_ns); Meldream's idle
 * wave needs a hal/ change and is not here. */
enum { LIGHT_ALL, LIGHT_PAGES, LIGHT_KEYS, LIGHT_STAGE };
static const char *const LIGHT_NAME[4] = {"ALL", "PAGES", "KEYS", "STAGE"};
static const char *const ROOT_NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const MODE_NAME[11] = {"MAJOR", "NAT MINOR", "HARM MINOR", "MELO MINOR", "MAJ PENT", "MIN PENT",
                                          "DORIAN", "PHRYGIAN", "LYDIAN", "MIXOLYDIAN", "LOCRIAN"};
static const uint16_t SCALE_MASK[11] = {0xAB5, 0x5AD, 0x9AD, 0xAAD, 0x295, 0x4A9, 0x6AD, 0x5AB, 0xAD5, 0x6B5, 0x56B};
static int in_scale(uint32_t pc)                /* pitch class pc (0 = C) in the chosen scale */
{
    return SCALE_MASK[set.mode % 11u] >> ((pc + 12u - set.root % 12u) % 12u) & 1u;
}
#if !defined(DINGHY_HOST)                       /* (the host and the emulator have their own: tests/host.c, fm1_web.c) */
#if !BOARD_SMK37
static void fm1_led_backlight(uint32_t buttons, uint32_t keys, uint32_t ns)   /* (Meldream's, on Dinghy's layer) */
{
    uint32_t p, r;
    for (p = 0; p < FM1_NCOL; p++) {
        uint8_t mask = 0;
        for (r = 1; r < 5u; r++) {
            int32_t id = FM1_KEYMAP[r][p];
            if (id >= 0 && (id < 14 ? (buttons >> id) & 1u : (keys >> (id - 14)) & 1u)) mask |= (uint8_t)(1u << r);
        }
        fm1_led_bg[p] = mask;
    }
    fm1_led_bg_ns = (uint16_t)ns;
}
#else
static void fm1_led_backlight(uint32_t buttons, uint32_t keys, uint32_t ns) { (void)buttons; (void)keys; (void)ns; }
#endif
#endif
/* PAGES: the buttons that open pages; STAGE: the octave and the live ones (HOLD, THROW, SEQ, ARP); KEYS: the keys,
 * or with the guide on, the scale's keys (the sounding pitch: the octave in) */
static void lights_apply(void)
{
    const uint32_t pages = 1u << BTN_HOME | 1u << BTN_SEL | 1u << BTN_ENV | 1u << BTN_LFO | 1u << BTN_FX |
                           1u << BTN_EDIT | 1u << BTN_GLO | 1u << BTN_SAVE;
    const uint32_t stage = 1u << BTN_OCT_DOWN | 1u << BTN_OCT_UP | 1u << BTN_PLAY | 1u << BTN_REC | 1u << BTN_SEQ |
                           1u << BTN_ARP;
    uint32_t a = set.area, keys = a == LIGHT_KEYS || a == LIGHT_ALL ? (1u << 27) - 1u : 0u, k;
    if (set.scale) {
        int32_t base = (int32_t)KEY0 + 12 * (int8_t)set.oct + 120;   /* (+120: never negative) */
        keys = 0;
        for (k = 0; k < 27u; k++)
            if (in_scale((uint32_t)(base + (int32_t)k) % 12u)) keys |= 1u << k;
    }
    fm1_led_backlight(a == LIGHT_PAGES ? pages : a == LIGHT_STAGE ? stage : a == LIGHT_ALL ? pages | stage : 0u, keys,
                      set.bright * 40u);
}

/* ---- the screen: the stage (0..123: the sun on HOME, a graph on the other pages), the strip below (page, K1..K4) */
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
static char *put_time(char *p, uint32_t us)     /* 0.5MS, 12MS, 1.2S */
{
    if (us < 10000u) { p = put_u(p, us / 1000u); *p++ = '.'; *p++ = (char)('0' + us / 100u % 10u); return put(p, "MS"); }
    if (us < 1000000u) { p = put_u(p, us / 1000u); return put(p, "MS"); }
    p = put_u(p, us / 1000000u);
    *p++ = '.';
    *p++ = (char)('0' + us / 100000u % 10u);
    return put(p, "S");
}
static uint32_t exp_us(uint32_t base, uint32_t x)   /* base (us, < 65536) x 2^(x / 65536), x < 16 octaves */
{
    return ((base * exp2_neg(65536u - (x & 0xFFFFu))) >> 14) << (x >> 16);   /* (exp2_neg: 2^(f - 1), Q15) */
}
#define ENV_US(v) exp_us(500u, (uint32_t)(v) * 7373u)    /* an envelope stage: 0.5 ms .. 10 s (tools/gen_tables.py) */
#define GLIDE_US(v) exp_us(5000u, (uint32_t)(v) * 5143u)  /* a glide: 5 ms .. 5 s */
static const char *const FOOT_NAME[4] = {"32'", "16'", "8'", "4'"};

/* the pages: HOME, GLOBAL, then each mode's first and second (its button again, or SELECT, goes between them) */
enum { PG_HOME, PG_GLO, PG_ECHO, PG_HALL, PG_MAST, PG_AENV, PG_FENV, PG_DEPTH, PG_LFO, PG_CHO, PG_PHS, PG_TREM, PG_ROT,
       PG_OSC, PG_CHAR, PG_GLIDE, PG_HARM, PG_SUBFB, PG_LIGHTS, PG_SCALE, PG_NAME, PG_ARP, PG_OUT, PG_SEQ, NPG };   /* (GLO's: GLOBAL, LIGHTS,
                                                 * OUTPUT; LIGHTS and SCALE the FM-1's only; NAME: SAVE's; ARP: the arpeggiator's, the ARP button; SEQ: the sequencer's) */
/* the modes: FX (ECHO, HALL, MASTER), ENV (AMP, FILTER, FILTER MOD), LFO (LFO, CHORUS, PHASER, TREMOLO, ROTARY), EDIT (OSC, CHARACTER, GLIDE, HARMONICS, SUB FEEDBACK) */
#define MODE_PAGE(p) ((p) >= PG_ECHO && (p) <= PG_SUBFB)
static uint32_t mode_first(uint32_t p) { return p >= PG_OSC ? PG_OSC : p >= PG_LFO ? PG_LFO : p >= PG_AENV ? PG_AENV : PG_ECHO; }
static uint32_t mode_last(uint32_t p) { return p >= PG_OSC ? PG_SUBFB : p >= PG_LFO ? PG_ROT : p >= PG_AENV ? PG_DEPTH : PG_MAST; }
static uint32_t mode_press(uint32_t page, uint32_t first)   /* a mode's button: its first page, again the next, round */
{
    if (MODE_PAGE(page) && mode_first(page) == first) return page == mode_last(page) ? first : page + 1u;
    return first;
}
#define GLO_PAGE(p) ((p) == PG_GLO || (p) == PG_LIGHTS || (p) == PG_SCALE || (p) == PG_OUT)
/* what K1..K4 edit on each page (GLOBAL's are settings: app_loop); NCP nothing */
#define KV_PW (NCP + 1)                         /* EDIT's K3: both oscillators' pulse width */
#define KV_TFB (NCP + 4)                        /* HOME's K3 while REC is held: DELAY THROW's feedback (cv_throw_fb) */
#define KV_TDEP (NCP + 5)                       /* HOME's K3 while REC holds the tremolo: its depth (cv_trm_thr) */
#define KV_BEND (NCP + 6)                       /* HOME's K4: PITCH, a bend that stays (knob_bend; not in a preset) */
#define KV_AMODE (NCP + 7)                      /* ARP's K1..K4: MODE, RATE, OCTAVES, GATE (settings: app_loop) */
#define KV_ARATE (NCP + 8)
#define KV_AOCT (NCP + 9)
#define KV_AGATE (NCP + 10)
#define KV_MFILT (NCP + 11)                     /* MASTER's K1 FILTER, K2 DRIVE, K3 COMP and K4 the compressor's MIX
                                                 * (settings, not a preset's) */
#define KV_MCOMP (NCP + 12)
#define KV_MDRIVE (NCP + 13)
#define KV_MMIX (NCP + 14)
#define KV_STEMPO (NCP + 15)                    /* SEQ's K1..K4: TEMPO (GLOBAL's), STEPS, GATE, RATE (app_loop) */
#define KV_SLEN (NCP + 16)
#define KV_SGATE (NCP + 17)
#define KV_SRATE (NCP + 18)
static const uint8_t KP[NPG][4] = {
    [PG_HOME] = {CP_CUTOFF, CP_RESO, CP_FENV_AMT, KV_BEND},   /* (the author: ENV AMT, the filter envelope's
                                                 * depth, on K3, PITCH on K4; DETUNE went to CHARACTER) */
    [PG_GLO] = {NCP, NCP, NCP, NCP},
    [PG_ECHO] = {CP_DLY_TIME, CP_DLY_FB, CP_DLY_TONE, CP_DLY_MIX},
    [PG_HALL] = {CP_REV_SIZE, CP_REV_CHAR, NCP, CP_REV_MIX},   /* (the author: the mix is always K4) */
    [PG_MAST] = {KV_MFILT, KV_MDRIVE, KV_MCOMP, KV_MMIX},   /* (the mix: K4, as everywhere) */
    [PG_AENV] = {CP_AA, CP_AD, CP_AS, CP_AR}, [PG_FENV] = {CP_FA, CP_FD, CP_FS, CP_FENV_O2},   /* (release: AMP's; K4: FENV -> OSC2 pitch) */
#if BOARD_SMK37
    [PG_DEPTH] = {CP_FENV_AMT, CP_KEYTRK, CP_VEL_FLT, CP_VEL_AMP},
#else                                           /* (the FM-1's keys have no velocity: VEL F and VEL A hidden, the author;
                                                 * a preset's values still act on MIDI notes) */
    [PG_DEPTH] = {CP_FENV_AMT, CP_KEYTRK, NCP, NCP},
#endif
    [PG_CHAR] = {CP_FTYPE, CP_XMOD, CP_VINTAGE, CP_O2_FINE},   /* (the author: the Erebus's character is its cross-modulation;
                                                 * the pulse width stays on EDIT only, the author) */
    [PG_LFO] = {CP_LFO_RATE, CP_LFO_SHAPE, CP_LFO_DEST, CP_LFO_DEPTH}, [PG_CHO] = {CP_CHO_1, CP_CHO_2, CP_CHO_3, CP_CHO_4},
    [PG_PHS] = {CP_PHS_RATE, CP_PHS_TYPE, CP_PHS_SCRIPT, CP_PHS_AMT},   /* (the author: as the MXR Phase 95's buttons) */
    [PG_TREM] = {CP_TRM_RATE, CP_TRM_SHAPE, CP_TRM_HARM, CP_TRM_DEPTH},   /* (the chorus: the 3rd
                                                 * Dimension's four buttons, the author) */
    [PG_ROT] = {CP_ROT_SPEED, CP_ROT_BAL, CP_ROT_DRIVE, CP_ROT_AMT},   /* (one page, the author) */
    [PG_OSC] = {CP_O1_WAVE, CP_O2_WAVE, KV_PW, CP_MIX}, [PG_GLIDE] = {CP_GLIDE, CP_GLIDE2, CP_NOISE_TYPE, CP_NOISE},
    [PG_SUBFB] = {CP_SUB, CP_FEEDBACK, CP_ENV_TRIG, NCP},
    [PG_HARM] = {CP_DRIVE, CP_BIAS, CP_SYNC, CP_FFM},   /* (where the oscillators meet: the drive stage,
                                                 * docs/research/nonlinear-interaction.md; SYNC here since the SEQ
                                                 * button became the sequencer, the author) */
    [PG_LIGHTS] = {NCP, NCP, NCP, NCP}, [PG_OUT] = {NCP, NCP, NCP, NCP}, [PG_SCALE] = {NCP, NCP, NCP, NCP}, [PG_NAME] = {NCP, NCP, NCP, NCP},
    [PG_ARP] = {KV_AMODE, KV_ARATE, KV_AOCT, KV_AGATE}, [PG_SEQ] = {KV_STEMPO, KV_SLEN, KV_SGATE, KV_SRATE}};
static const char *const LFO_TO_NAME[3] = {"PITCH", "CUT", "PWM"};
static const char *const FTYPE_NAME[6] = {"24 DB", "12 DB", "HP", "BP", "NOTCH", "DIODE"};
/* HOME's quick panel (the author: from HOME, SELECT should bring other knobs under the hands, the sun staying):
 * SELECT turned on HOME steps K1..K4 through these pages' knobs, HOME's own first, round both ways; HOME pressed on HOME
 * goes back to HOME's own; the moons say which. Seven, not every page (the author: thirteen moons were too many); the
 * rest are a mode button away. In RAM only: every start is on HOME's own */
static const uint8_t QUICK[] = {PG_HOME, PG_AENV, PG_FENV, PG_CHAR, PG_OSC, PG_ECHO, PG_HALL};
#define NQUICK (sizeof QUICK)
static uint32_t home_q;                         /* (main loop) the quick panel's place in QUICK */
/* the pages' names on the strip, in words (the author: friendlier than ENV  AMP) */
static const char *const PAGE_NAME[NPG] = {"HOME", "GLOBAL", "ECHO", "HALL REVERB", "MASTER", "AMP ENVELOPE", "FILTER ENVELOPE",
                                           "FILTER MOD", "LFO", "CHORUS", "PHASER", "TREMOLO", "ROTARY", "OSCILLATORS", "CHARACTER",
                                           "GLIDE NOISE", "HARMONICS", "SUB FEEDBACK", "BACKLIGHT", "SCALE GUIDE", "SAVE AND NAME", "ARPEGGIATOR", "OUTPUT",
                                           "SEQUENCER"};
static const char *const ARP_MODE_NAME[ARP_NMODE] = {"UP", "DOWN", "UP+DN", "RANDOM", "PLAYED"};   /* (Meldream's) */
static const char *const ARP_RATE_NAME[ARP_NRATE] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
#define QR_DX 16                                /* HOME's SELECT moons, centred over the knobs, under the sun (the author): their spacing, */
#define QR_X ((240 - QR_DX * ((int32_t)NQUICK - 1)) / 2)   /* the first one's centre, */
#define QR_Y (STAGE_H - 10)                     /* their line, the stage's last, just over the knobs (the author) */
#define MARK_Y (STAGE_H - 38)                   /* HOME's marks (HOLD, SYNC, THROW; USB, CLOCK) over the moons */
static uint32_t kpage(uint32_t page)            /* whose knobs K1..K4 are on this page */
{
    return page == PG_HOME ? QUICK[home_q] : page;
}

static uint32_t kparam(uint32_t page, uint32_t k)   /* the sound's parameter K k edits (NCP: none) */
{
    uint32_t p = KP[kpage(page)][k];
    if (page == PG_HOME && cv_fx_throw && k >= 2u) return k == 2u ? KV_TFB : CP_DLY_TIME;   /* (THROW: the echo's) */
    if (page == PG_HOME && cv_trm_throw && k >= 2u) return k == 2u ? KV_TDEP : CP_TRM_RATE;   /* (the tremolo's) */
    return p == KV_PW ? CP_O1_PW : p;
}
static uint32_t cp_max(uint32_t p)              /* a parameter's top: most are 0..127, a choice its count - 1 */
{
    return p == CP_O1_WAVE || p == CP_O2_WAVE ? CW_TRI : p == CP_SYNC ? 1u : p == CP_FTYPE ? CF_DIODE : p == CP_LFO_SHAPE ? CL_RND
         : p == CP_LFO_DEST ? CD_PWM : p == CP_TRM_SHAPE ? CM_SAW : p == CP_PHS_TYPE ? CPT_90 : p == CP_NOISE_TYPE ? CNZ_PINK
         : p == CP_ENV_TRIG ? CT_FILT
         : p == CP_PHS_SCRIPT || p == CP_TRM_HARM || p == CP_CHO_1 || p == CP_CHO_2 || p == CP_CHO_3 || p == CP_CHO_4 ? 1u : 127u;
}
static uint32_t kval(uint32_t page, uint32_t k) /* what K k stands at */
{
    uint32_t q = kparam(page, k);
    return q == KV_TFB ? cv_throw_fb : q == KV_TDEP ? cv_trm_thr : q == KV_BEND ? knob_bend
         : q == KV_AMODE ? set.arp_mode : q == KV_ARATE ? set.arp_rate : q == KV_AOCT ? set.arp_oct : q == KV_AGATE ? set.arp_gate
         : q == KV_MFILT ? set.m_filt : q == KV_MCOMP ? set.m_comp : q == KV_MDRIVE ? set.m_drive : q == KV_MMIX ? set.m_cmix
         : q == KV_STEMPO ? set.tempo : q == KV_SLEN ? cv_seq.len : q == KV_SGATE ? cv_seq.gate : q == KV_SRATE ? cv_seq.rate
         : q < NCP ? cv_live.v[q] : 0u;
}
/* K1..K4 speed up when turned fast (the author: CUT and RES took too long to sweep): by the detents a second over
 * the last turns, x1 slow (one step a detent, for fine work), x2 past 15 a second, x4 past 30; a choice still steps
 * one at a time (knob) */
static int32_t knob_accel(uint32_t k, int32_t e)
{
    static uint32_t last[4];
    static int32_t rate[4];                     /* detents a second, smoothed */
    uint32_t dt = fm1_ms - last[k], fresh = !last[k] || dt > 250u;
    int32_t a = e < 0 ? -e : e, r;
    last[k] = fm1_ms | 1u;
    if (fresh || a > 8) { rate[k] = 0; return e; }   /* (a fresh turn starts fine; a jump of more than a hand's
                                                 * spin in one go, a host script's, is taken as it is) */
    r = a * 1000 / (int32_t)(dt ? dt : 1u);
    rate[k] = (rate[k] + r) / 2;
    return rate[k] > 30 ? e * 4 : rate[k] > 15 ? e * 2 : e;
}
static void set_dirty(void);                    /* a setting changed: kept in flash once things rest (app_loop) */
static void knob(uint32_t page, uint32_t k, int32_t e)   /* K k turned by e: a choice steps one at a time */
{
    uint32_t q = kparam(page, k), max;
    if (q == KV_TFB) { cv_throw_fb = (uint32_t)clampi((int32_t)cv_throw_fb + e, 0, 127); return; }
    if (q == KV_TDEP) { cv_trm_thr = (uint32_t)clampi((int32_t)cv_trm_thr + e, 0, 127); return; }
    if (q == KV_BEND) { knob_bend = (uint32_t)clampi((int32_t)knob_bend + e, 0, 127); return; }
    if (q == KV_MFILT || q == KV_MCOMP || q == KV_MDRIVE || q == KV_MMIX) {   /* MASTER: settings (kept in flash once
                                                 * the knob rests: app_loop) */
        uint8_t *m = q == KV_MFILT ? &set.m_filt : q == KV_MCOMP ? &set.m_comp : q == KV_MDRIVE ? &set.m_drive : &set.m_cmix;
        *m = (uint8_t)clampi((int32_t)*m + e, 0, 127);
        ms_filt = set.m_filt; ms_comp = set.m_comp; ms_drive = set.m_drive; ms_cmix = set.m_cmix;
        set_dirty();
        return;
    }
    if (q >= NCP) return;
    max = cp_max(q);
    if (max < 127u) e = e > 0 ? 1 : -1;
    cv_live.v[q] = (uint8_t)clampi((int32_t)cv_live.v[q] + e, 0, (int32_t)max);
    if (KP[kpage(page)][k] == KV_PW) cv_live.v[CP_O2_PW] = cv_live.v[q];
}

/* K k's value as text, and where it stands (0..its top) */
static void put_hz(char *s, uint32_t c)        /* Hz x 100 -> "0.23HZ", "5.9HZ", "12HZ" */
{
    s = put_u(s, c / 100u);
    if (c < 1000u) {
        *s++ = '.';
        if (c < 100u) *s++ = (char)('0' + c / 10u % 10u);
        *s++ = (char)('0' + (c < 100u ? c : c / 10u) % 10u);
    }
    put(s, "HZ");
}
/* ---- presets: a bank of NPRE sounds in blob 0, the Helios format (specs/presets.md). A preset keeps PRE_NV
 * parameter bytes, more than NCP: a parameter added later is 0xFF in an older preset and loads as HeliOS has it, so
 * the bank's size (area_load wants it exact) does not change until PRE_NV runs out. An empty preset: no name. */
#define PRE_MAGIC 0x31455250u                   /* "PRE1" */
#define PRE_NV 64u
typedef struct { uint8_t v[PRE_NV]; char name[12]; } pre_t;
static struct { uint32_t magic; uint8_t nv, n, rsv[2]; pre_t p[NPRE]; } bank;
_Static_assert(NCP <= PRE_NV, "PRE_NV: room for every parameter");
_Static_assert(sizeof bank <= SECTOR_MAX, "the bank: one blob");
static uint32_t pre_max(uint32_t q)             /* a stored byte's top (above it: not a value, HeliOS's instead) */
{
    switch (q) {
    case CP_O1_FOOT: case CP_O2_FOOT: return CFT_4;
    case CP_FTYPE: return CF_DIODE;
    default: return cp_max(q);
    }
}
static uint32_t pre_bipolar_dec(uint32_t b)     /* retired byte -> bipolar 0..127 (64 = OFF); legacy 0..127 and 255 -> 64 */
{
    if (b >= 128u && b <= 191u) return b - 128u;
    if (b >= 192u && b <= 254u) return b - 127u;
    return 64u;
}
static uint8_t pre_bipolar_enc(uint32_t v)
{
    if (v == 64u) return 0;
    return (uint8_t)(v < 64u ? 128u + v : 127u + v);
}
static uint32_t pre_val(const pre_t *r, uint32_t q)
{
    if (q == CP_SUB) {                          /* old PULL values 0..127 and blank 255 mean off */
        uint32_t b = r->v[q];
        return b >= 128 && b < 255 ? b - 127 : 0;
    }
    if (q == CP_FEEDBACK || q == CP_FENV_O2) return pre_bipolar_dec(r->v[q]);
    if (q == CP_GLIDE2) {                       /* (stored + 1: 0, an older preset's, glides OSC2 as OSC1 did) */
        uint32_t b = r->v[q];
        return !b ? pre_val(r, CP_GLIDE) : b <= 128u ? b - 1u : CV_HELIOS.v[q];
    }
    return r->v[q] <= pre_max(q) ? r->v[q] : CV_HELIOS.v[q];
}
static void pre_store(pre_t *r, const cv_patch_t *c)
{
    memset(r, 0, sizeof *r);
    memset(r->v, 0xFF, sizeof r->v);
    memcpy(r->v, c->v, NCP);
    r->v[CP_SUB] = c->v[CP_SUB] ? (uint8_t)(127 + c->v[CP_SUB]) : 0;
    r->v[CP_FEEDBACK] = pre_bipolar_enc(c->v[CP_FEEDBACK]);
    r->v[CP_FENV_O2] = pre_bipolar_enc(c->v[CP_FENV_O2]);
    r->v[CP_GLIDE2] = (uint8_t)(c->v[CP_GLIDE2] + 1u);
    memcpy(r->name, c->name, sizeof c->name);
    if (!r->name[0]) memcpy(r->name, "HeliOS", 7);   /* (a name: an empty one means an empty preset) */
}
/* the factory sounds after HeliOS (specs/presets.md), each HeliOS with these bytes changed (a list ends at NCP) */
typedef struct { char name[11]; uint8_t e[24][2]; } fac_t;
#define FAC_N 14u
static const fac_t FACTORY[FAC_N] = {
    {"FAT BASS", {{CP_O1_FOOT, CFT_16}, {CP_O2_WAVE, CW_SAW}, {CP_O2_FOOT, CFT_16}, {CP_O2_FINE, 70}, {CP_MIX, 64},
                  {CP_DRIVE, 60}, {CP_CUTOFF, 50}, {CP_RESO, 20}, {CP_FENV_AMT, 96}, {CP_FD, 50}, {CP_FS, 20},
                  {CP_AA, 0}, {CP_AD, 60}, {CP_AS, 100}, {CP_AR, 30}, {CP_DLY_MIX, 0}, {CP_REV_MIX, 12}, {CP_VINTAGE, 40},
                  {NCP, 0}}},
    {"GLIDE BASS", {{CP_O1_FOOT, CFT_16}, {CP_O2_FOOT, CFT_32}, {CP_GLIDE, 50}, {CP_GLIDE2, 50}, {CP_DRIVE, 50},
                    {CP_CUTOFF, 46}, {CP_RESO, 52}, {CP_FENV_AMT, 100}, {CP_FD, 45}, {CP_FS, 10}, {CP_DLY_MIX, 10},
                    {CP_REV_MIX, 10}, {NCP, 0}}},
    {"CROSS MOD", {{CP_O2_FOOT, CFT_4}, {CP_XMOD, 70}, {CP_CUTOFF, 75}, {CP_RESO, 35}, {CP_FENV_AMT, 90}, {CP_FD, 60},
                   {CP_FS, 30}, {CP_DLY_MIX, 35}, {CP_REV_MIX, 40}, {NCP, 0}}},
    {"DRONE", {{CP_O1_FOOT, CFT_16}, {CP_O2_WAVE, CW_SAW}, {CP_O2_FOOT, CFT_16}, {CP_O2_FINE, 70}, {CP_XMOD, 30},
               {CP_AA, 90}, {CP_AS, 127}, {CP_AR, 100}, {CP_CUTOFF, 55}, {CP_RESO, 43}, {CP_FENV_AMT, 64},
               {CP_LFO_RATE, 20}, {CP_LFO_DEST, CD_CUT}, {CP_LFO_DEPTH, 50}, {CP_REV_SIZE, 106}, {CP_REV_MIX, 80}, {CP_CHO_2, 1}, {CP_VINTAGE, 70},
               {CP_DLY_MIX, 20}, {NCP, 0}}},
    {"THROW LEAD", {{CP_O2_WAVE, CW_SAW}, {CP_O2_FOOT, CFT_8}, {CP_O2_FINE, 72}, {CP_CUTOFF, 85}, {CP_RESO, 27},
                    {CP_GLIDE, 20}, {CP_GLIDE2, 20}, {CP_DLY_TIME, 69}, {CP_DLY_FB, 70}, {CP_DLY_TONE, 71},
                    {CP_DLY_MIX, 50}, {CP_REV_MIX, 30}, {CP_CHO_1, 1}, {NCP, 0}}},
    {"METAL BITE", {{CP_O1_FOOT, CFT_16}, {CP_O2_WAVE, CW_SAW}, {CP_O2_FOOT, CFT_8}, {CP_O2_FINE, 66},
                    {CP_XMOD, 40}, {CP_FFM, 70}, {CP_CUTOFF, 62}, {CP_RESO, 55}, {CP_FENV_AMT, 100}, {CP_FD, 70},
                    {CP_FS, 30}, {CP_DRIVE, 50}, {CP_DLY_MIX, 20}, {CP_REV_MIX, 20}, {NCP, 0}}},   /* (X-MOD and FILTER
                                                 * FM: metal over a growl) */
    /* added in 0.6: a sound for each corner of the voice */
    {"ACID", {{CP_O1_FOOT, CFT_16}, {CP_MIX, 0}, {CP_DRIVE, 70}, {CP_BIAS, 40}, {CP_CUTOFF, 30}, {CP_RESO, 100},
              {CP_FENV_AMT, 112}, {CP_FD, 38}, {CP_FS, 0}, {CP_AA, 0}, {CP_AD, 70}, {CP_AS, 90}, {CP_AR, 20},
              {CP_GLIDE, 35}, {CP_GLIDE2, 35}, {CP_DLY_MIX, 22}, {CP_REV_MIX, 8}, {NCP, 0}}},   /* (one saw, the ladder
                                                 * near its whistle, a snappy envelope, slides) */
    {"SOFT PAD", {{CP_O2_WAVE, CW_SAW}, {CP_O2_FOOT, CFT_8}, {CP_O2_FINE, 70}, {CP_MIX, 64}, {CP_DRIVE, 8},
                  {CP_FTYPE, CF_LP12}, {CP_CUTOFF, 58}, {CP_RESO, 12}, {CP_FENV_AMT, 76}, {CP_FA, 70}, {CP_FD, 90},
                  {CP_FS, 70}, {CP_AA, 75}, {CP_AD, 80}, {CP_AS, 120}, {CP_AR, 95}, {CP_CHO_1, 1}, {CP_VINTAGE, 50},
                  {CP_DLY_MIX, 14}, {CP_REV_SIZE, 100}, {CP_REV_MIX, 60}, {NCP, 0}}},
    {"PLUCK", {{CP_O1_WAVE, CW_PLS}, {CP_O1_PW, 40}, {CP_O2_WAVE, CW_SAW}, {CP_O2_FOOT, CFT_4}, {CP_O2_FINE, 66},
               {CP_MIX, 44}, {CP_DRIVE, 35}, {CP_CUTOFF, 56}, {CP_RESO, 40}, {CP_FENV_AMT, 108}, {CP_FD, 50},
               {CP_FS, 0}, {CP_AA, 0}, {CP_AD, 72}, {CP_AS, 0}, {CP_VOLUME, 127}, {CP_AR, 48}, {CP_DLY_TIME, 69}, {CP_DLY_FB, 45},
               {CP_DLY_MIX, 40}, {CP_REV_MIX, 30}, {NCP, 0}}},
    {"BELLS", {{CP_O1_WAVE, CW_SAW}, {CP_O2_WAVE, CW_PLS}, {CP_O2_FOOT, CFT_4}, {CP_O2_FINE, 100}, {CP_XMOD, 85},
               {CP_MIX, 20}, {CP_DRIVE, 30}, {CP_CUTOFF, 96}, {CP_RESO, 10}, {CP_FENV_AMT, 80}, {CP_FD, 70},
               {CP_FS, 20}, {CP_AA, 0}, {CP_AD, 95}, {CP_AS, 0}, {CP_VOLUME, 127}, {CP_AR, 85}, {CP_DLY_MIX, 25}, {CP_REV_SIZE, 100},
               {CP_REV_MIX, 55}, {CP_CHO_1, 1}, {NCP, 0}}},   /* (OSC2 off tune and two octaves up bends OSC1: partials off the
                                                 * series) */
    {"ORGAN", {{CP_O1_WAVE, CW_PLS}, {CP_O2_WAVE, CW_PLS}, {CP_O2_FOOT, CFT_4}, {CP_O2_FINE, 64}, {CP_MIX, 56},
               {CP_DRIVE, 20}, {CP_CUTOFF, 100}, {CP_RESO, 0}, {CP_FENV_AMT, 64}, {CP_AA, 0}, {CP_AD, 64},
               {CP_AS, 127}, {CP_AR, 12}, {CP_VINTAGE, 20}, {CP_ROT_AMT, 100}, {CP_ROT_DRIVE, 40}, {CP_DLY_MIX, 0},
               {CP_REV_MIX, 24}, {NCP, 0}}},   /* (two squares, an octave apart, through the rotary) */
    {"WOBBLE", {{CP_O1_FOOT, CFT_16}, {CP_O2_WAVE, CW_SAW}, {CP_O2_FOOT, CFT_16}, {CP_O2_FINE, 68}, {CP_MIX, 64},
                {CP_DRIVE, 60}, {CP_CUTOFF, 40}, {CP_RESO, 70}, {CP_FENV_AMT, 64}, {CP_LFO_SHAPE, CL_TRI},
                {CP_LFO_RATE, 75}, {CP_LFO_DEST, CD_CUT}, {CP_LFO_DEPTH, 105}, {CP_AA, 0}, {CP_AS, 127}, {CP_AR, 25},
                {CP_DLY_MIX, 0}, {CP_REV_MIX, 10}, {NCP, 0}}},
    {"WIND", {{CP_O1_WAVE, CW_OFF}, {CP_O2_WAVE, CW_OFF}, {CP_NOISE, 127}, {CP_NOISE_TYPE, CNZ_PINK},
              {CP_FTYPE, CF_LP12}, {CP_CUTOFF, 62}, {CP_RESO, 95}, {CP_FENV_AMT, 64}, {CP_KEYTRK, 127},
              {CP_LFO_SHAPE, CL_RND}, {CP_LFO_RATE, 18}, {CP_LFO_DEST, CD_CUT}, {CP_LFO_DEPTH, 80}, {CP_AA, 85},
              {CP_AS, 127}, {CP_AR, 100}, {CP_DLY_MIX, 0}, {CP_REV_SIZE, 110}, {CP_REV_MIX, 70}, {NCP, 0}}},   /* (no
                                                 * oscillator: noise through a ringing filter that the keys tune) */
    {"STRINGS", {{CP_O1_WAVE, CW_PLS}, {CP_O2_WAVE, CW_PLS}, {CP_O2_FOOT, CFT_8}, {CP_O2_FINE, 71}, {CP_MIX, 64},
                     {CP_DRIVE, 10}, {CP_LFO_RATE, 45}, {CP_LFO_DEST, CD_PWM}, {CP_LFO_DEPTH, 70}, {CP_CUTOFF, 66},
                     {CP_RESO, 10}, {CP_FENV_AMT, 70}, {CP_FA, 40}, {CP_AA, 45}, {CP_AS, 120}, {CP_AR, 75},
                     {CP_CHO_2, 1}, {CP_DLY_MIX, 10}, {CP_REV_MIX, 50}, {NCP, 0}}},
};
/* INIT: what an empty preset loads, a plain start for a sound of one's own: two in-tune saws at 8', BLEND in the middle
 * (both at full level), the filter open and still, an organ's envelope, no drive, no modulation, no effects */
static const fac_t FAC_INIT = {"INIT", {{CP_O1_WAVE, CW_SAW}, {CP_O1_FOOT, CFT_8}, {CP_O2_WAVE, CW_SAW}, {CP_O2_FOOT, CFT_8},
    {CP_O2_FINE, 64}, {CP_MIX, 64}, {CP_DRIVE, 0}, {CP_CUTOFF, 127}, {CP_RESO, 0}, {CP_FENV_AMT, 64}, {CP_FA, 0},
    {CP_FD, 64}, {CP_FS, 127}, {CP_AA, 0}, {CP_AD, 64}, {CP_AS, 127}, {CP_AR, 10}, {CP_VEL_AMP, 0}, {CP_VEL_FLT, 0},
    {CP_VINTAGE, 0}, {CP_DLY_MIX, 0}, {CP_REV_MIX, 0}, {NCP, 0}}};
static void fac_patch(cv_patch_t *c, const fac_t *f)   /* HeliOS with f's bytes, under f's name */
{
    uint32_t k;
    *c = CV_HELIOS;
    for (k = 0; k < 24u && f->e[k][0] < NCP; k++) c->v[f->e[k][0]] = f->e[k][1];
    memcpy(c->name, f->name, sizeof c->name);
}
static void bank_factory(void)                  /* an empty preset 02..15 gets its factory sound (RAM: stored with the
                                                 * next SAVE); one the player stored is never touched */
{
    uint32_t i;
    for (i = 0; i < FAC_N; i++) {
        cv_patch_t c;
        if (bank.p[1u + i].name[0]) continue;
        fac_patch(&c, &FACTORY[i]);
        pre_store(&bank.p[1u + i], &c);
    }
}
static void bank_load(void)                     /* the bank from flash, or a new one: HeliOS first, then the factory
                                                 * sounds, the rest empty */
{
    if (!blob_load(0, &bank, sizeof bank) && bank.magic == PRE_MAGIC && bank.nv == PRE_NV && bank.n == NPRE) {
        bank_factory();
        return;
    }
    memset(&bank, 0, sizeof bank);
    bank.magic = PRE_MAGIC;
    bank.nv = PRE_NV;
    bank.n = NPRE;
    pre_store(&bank.p[0], &CV_HELIOS);
    bank_factory();
}
static int pre_load(uint32_t i)                 /* preset i onto the live sound; -1: empty */
{
    uint32_t q;
    if (i >= NPRE || !bank.p[i].name[0]) return -1;
    for (q = 0; q < NCP; q++) cv_live.v[q] = (uint8_t)pre_val(&bank.p[i], q);
    memset(cv_live.name, 0, sizeof cv_live.name);
    memcpy(cv_live.name, bank.p[i].name, sizeof cv_live.name - 1u);
    return 0;
}
static int pre_save(uint32_t i)                 /* the live sound into preset i, the bank to flash (an erase: ~50 ms) */
{
    if (i >= NPRE) return -1;
    pre_store(&bank.p[i], &cv_live);
    return blob_save(0, &bank, sizeof bank);
}
static int pre_edited(void)                     /* the live sound differs from its preset */
{
    uint32_t q;
    const char *a = cv_live.name, *b = bank.p[set.preset].name;
    if (!b[0]) return 1;
    for (q = 0; q < sizeof cv_live.name - 1u && (a[q] || b[q]); q++)   /* (no libc on the device) */
        if (a[q] != b[q]) return 1;
    for (q = 0; q < NCP; q++)
        if (cv_live.v[q] != pre_val(&bank.p[set.preset], q)) return 1;
    return 0;
}
static char *put_pre(char *p, uint32_t i)       /* "07 HeliOS", "08 ---" */
{
    *p++ = (char)('0' + (i + 1u) / 10u);
    *p++ = (char)('0' + (i + 1u) % 10u);
    *p++ = ' ';
    return put(p, bank.p[i].name[0] ? bank.p[i].name : "---");
}

/* ---- the sequencer's pattern, STEPS, GATE and RATE in blob 1 (one pattern, not a preset's: a change of sound keeps
 * the tune). Kept as the settings are: once things rest (app_loop). Missing: the factory pattern, so SEQ plays at once */
#define SEQ_MAGIC 0x31514553u                   /* "SEQ1" */
typedef struct { uint32_t magic; uint8_t len, gate, rate, rsv; uint8_t lo[SEQ_N], hi[SEQ_N]; } seq_blob_t;
static const uint8_t SEQ_FAC[SEQ_N] = {36, 36, 48, SEQ_REST, 39, 36, 43, 46, 36, 36, 48, SEQ_REST, 51, 48, 43, 39};   /* (C2:
                                                 * a bass line, rests and an octave in it) */
static void seq_load(void)
{
    seq_blob_t b;
    uint32_t i;
    if (blob_load(1, &b, sizeof b) || b.magic != SEQ_MAGIC) {
        b.len = SEQ_N; b.gate = 50; b.rate = 3;   /* (16 steps of 1/16, half a step) */
        memcpy(b.lo, SEQ_FAC, SEQ_N);
        memcpy(b.hi, SEQ_FAC, SEQ_N);
    }
    cv_seq.len = b.len >= 1u && b.len <= SEQ_N ? b.len : SEQ_N;
    cv_seq.gate = b.gate >= 1u && b.gate <= 100u ? b.gate : 50u;
    cv_seq.rate = b.rate < ARP_NRATE ? b.rate : 3u;
    for (i = 0; i < SEQ_N; i++) {
        uint32_t lo = b.lo[i], hi = b.hi[i];
        cv_seq.lo[i] = lo > 127u ? SEQ_REST : (uint8_t)lo;
        cv_seq.hi[i] = lo > 127u || hi > 127u || hi < lo ? cv_seq.lo[i] : (uint8_t)hi;
    }
}
static void seq_store(void)
{
    seq_blob_t b;
    memset(&b, 0, sizeof b);
    b.magic = SEQ_MAGIC;
    b.len = (uint8_t)cv_seq.len; b.gate = (uint8_t)cv_seq.gate; b.rate = (uint8_t)cv_seq.rate;
    memcpy(b.lo, cv_seq.lo, SEQ_N);
    memcpy(b.hi, cv_seq.hi, SEQ_N);
    blob_save(1, &b, sizeof b);
}

/* SAVE's page: the live sound's name, a letter at a time (K1 where, K2 which), and the preset to store into (K3) */
static const char NAME_CH[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-.'#+/";
#define NAME_LEN (sizeof cv_live.name - 1u)     /* 10 letters */
static uint32_t name_pos, name_to, name_back;   /* (main loop) the cursor, the preset to store into, the page before */
static uint32_t name_ch(uint32_t i)             /* the letter at i as NAME_CH's index (anything else: a space) */
{
    uint32_t k;
    for (k = 1; k < sizeof NAME_CH - 1u; k++)
        if (NAME_CH[k] == cv_live.name[i]) return k;
    return 0u;
}
static void name_set(uint32_t i, uint32_t ch)   /* the letter at i; the name keeps no gaps of NULs before it */
{
    uint32_t k;
    for (k = 0; k < i; k++) if (!cv_live.name[k]) cv_live.name[k] = ' ';
    cv_live.name[i] = NAME_CH[ch];
    for (k = NAME_LEN; k-- > 0u && (cv_live.name[k] == ' ' || !cv_live.name[k]);) cv_live.name[k] = 0;   /* (trailing) */
    cv_live.name[NAME_LEN] = 0;
}

static char *put_bend(char *s, uint32_t v)      /* PITCH in semitones, a tenth: "+7.3" (64 steps = 12) */
{
    int32_t t = ((int32_t)v - 64) * 120 / 64, a = t < 0 ? -t : t;
    *s++ = t < 0 ? '-' : t ? '+' : ' ';
    s = put_u(s, (uint32_t)a / 10u);
    *s++ = '.'; *s++ = (char)('0' + a % 10); *s = 0;
    return s;
}
static void kval_text(char *s, uint32_t page, uint32_t k, uint32_t *at, uint32_t *top)
{
    static const char *const WAVE[] = {"OFF", "SAW", "PULSE", "BOTH", "SINE", "TRI"};
    static const char *const SHAPE[6] = {"TRI", "SAW", "RAMP", "SQR", "S+H", "RND"};
    static const char *const TSHAPE[3] = {"SINE", "CHOP", "SAW"};
    uint32_t q = kparam(page, k), v = kval(page, k), ms;
    *s = 0;
    *at = v;
    *top = 127u;
    if (q == KV_TFB) { put(put_u(s, (uint32_t)throw_fb_q15(v) * 100u >> 15), "%"); return; }
    if (q == KV_TDEP) { put_u(s, v); return; }
    if (q == KV_AMODE) { put(s, ARP_MODE_NAME[v % ARP_NMODE]); *top = ARP_NMODE - 1u; return; }
    if (q == KV_ARATE) { put(s, ARP_RATE_NAME[v % ARP_NRATE]); *top = ARP_NRATE - 1u; return; }
    if (q == KV_AOCT) { put_u(s, v); *at = v - 1u; *top = 3u; return; }
    if (q == KV_AGATE || q == KV_SGATE) { put(put_u(s, v), "%"); *top = 100u; return; }
    if (q == KV_STEMPO) { put_u(s, v); *at = v - 40u; *top = 200u; return; }
    if (q == KV_SLEN) { put_u(s, v); *at = v - 1u; *top = SEQ_N - 1u; return; }
    if (q == KV_SRATE) { put(s, ARP_RATE_NAME[v % ARP_NRATE]); *top = ARP_NRATE - 1u; return; }
    if (q == KV_MFILT) {                        /* the break where it is, or OFF in the middle */
        uint32_t hz = ms_cut_hz(v);
        if (v >= 63u && v <= 65u) put(s, "OFF");
        else if (hz < 1000u) put(put_u(put(s, v < 64u ? "LP " : "HP "), hz), "");
        else put(put_u(put(s, v < 64u ? "LP " : "HP "), hz / 1000u), "K");
        return;
    }
    if (q == KV_MCOMP || q == KV_MDRIVE || q == CP_SUB) { if (v) put(put_u(s, (v * 100u + 63u) / 127u), "%"); else put(s, "OFF"); return; }
    if (q == KV_MMIX) { put(put_u(s, (v * 100u + 63u) / 127u), "%"); return; }
    if (q == KV_BEND) { put_bend(s, v); return; }
    if (q >= NCP) { *at = 0; return; }
    *top = cp_max(q);
    switch (q) {
    case CP_O2_FINE: put_i(s, ((int32_t)v - 64) * 200 / 256); break;   /* cents: a step is 2/256 semitone */
    case CP_FENV_AMT: put_i(s, (int32_t)v - 64); break;
    case CP_CUTOFF: {                           /* the cutoff's own place in Hz, before the envelope, the keys and the
                                                 * LFO move it: note v + 8 (helios_voice.h), 13 Hz .. 20 kHz */
        static const uint16_t SEMI[12] = {10000, 10595, 11225, 11892, 12599, 13348, 14142, 14983, 15874, 16818, 17818, 18877};
        int32_t n = (int32_t)v - 61, o = n >= 0 ? n / 12 : -((11 - n) / 12);   /* (semitones from A4, floored octaves) */
        uint32_t hz = 440u * SEMI[n - o * 12] / 100u;   /* (Hz x 100 in A4's octave) */
        hz = o >= 0 ? hz << o : hz >> -o;
        if (hz < 100000u) put(put_u(s, (hz + 50u) / 100u), "HZ");
        else if (hz < 1000000u) { char *e = put_u(s, hz / 100000u); *e++ = '.'; put(put_u(e, hz / 10000u % 10u), "K"); }
        else put(put_u(s, (hz + 50000u) / 100000u), "K");
        break;
    }
    case CP_RESO: case CP_DLY_FB: put(put_u(s, (v * 100u + 63u) / 127u), "%"); break;
    case CP_DLY_TIME:                           /* ms; from a second on, seconds and hundredths: "1.25S" */
        ms = fx_dly_samples(v) * 10u / 441u;
        if (ms < 1000u) { put(put_u(s, ms), "MS"); break; }
        s = put_u(s, ms / 1000u);
        *s++ = '.';
        *s++ = (char)('0' + ms / 100u % 10u);
        *s++ = (char)('0' + ms / 10u % 10u);
        put(s, "S");
        break;
    case CP_REV_SIZE:
        ms = hl_rt60_ms(v);
        s = put_u(s, ms / 1000u);
        *s++ = '.';
        *s++ = (char)('0' + ms / 100u % 10u);
        put(s, "S");
        break;
    case CP_FA: case CP_FD: case CP_AA: case CP_AD: case CP_AR: put_time(s, ENV_US(v)); break;
    case CP_GLIDE: case CP_GLIDE2: if (v) put_time(s, GLIDE_US(v)); else put(s, "OFF"); break;
    case CP_NOISE_TYPE: put(s, v == CNZ_PINK ? "PINK" : "WHITE"); break;
    case CP_LFO_RATE: case CP_PHS_RATE:         /* LFO_INC is the phase step of a control block */
        put_hz(s, (uint32_t)(((uint64_t)LFO_INC[v] * 275625u) >> 32));   /* (44100 x 100 / 16 / 2^32) */
        break;
    case CP_CHO_1: case CP_CHO_2: case CP_CHO_3: case CP_CHO_4: case CP_TRM_HARM: put(s, cp_on(v) ? "ON" : "OFF"); break;
    case CP_PHS_TYPE: put(s, v == CPT_45 ? "45" : "90"); break;
    case CP_PHS_SCRIPT: put(s, v ? "ON" : "OFF"); break;
    case CP_FEEDBACK:
        if (v == 64u) put(s, "OFF");
        else {
            int32_t p = ((int32_t)v - 64) * 100 / (v > 64u ? 63 : 64);
            if (!p) p = v > 64u ? 1 : -1;
            put(put_i(s, p), "%");
        }
        break;
    case CP_FENV_O2:
        if (v == 64u) put(s, "OFF");
        else {
            int32_t st = ((int32_t)v - 64) * 24 / (v > 64u ? 63 : 64);
            if (!st) st = v > 64u ? 1 : -1;
            put(put_i(s, st), " ST");
        }
        break;
    case CP_ENV_TRIG: put(s, v == CT_MULTI ? "MULTI" : v == CT_FILT ? "FILT" : "LEGATO"); break;
    case CP_ROT_SPEED: put_hz(s, (uint32_t)(((uint64_t)rot_hinc(v) * 4410000u) >> 32)); break;   /* (the horn's) */
    case CP_ROT_DRIVE: put(put_u(s, (v * 100u + 63u) / 127u), "%"); break;
    case CP_ROT_BAL: if (v == 64u) put(s, "EVEN"); else put_u(put(s, v > 64u ? "HORN+" : "DRUM+"), v > 64u ? v - 64u : 64u - v); break;
    case CP_TRM_RATE: put_hz(s, mod_trm_hz100(v)); break;
    case CP_TRM_SHAPE: put(s, TSHAPE[v <= CM_SAW ? v : 0u]); break;
    case CP_LFO_SHAPE: put(s, SHAPE[v % 6u]); break;
    case CP_LFO_DEST: put(s, LFO_TO_NAME[v <= CD_PWM ? v : 0u]); break;
    case CP_O1_WAVE: case CP_O2_WAVE: put(s, WAVE[v]); break;
    case CP_O1_PW: put_u(s, (2u * v + 1u) * 100u / 256u); break;   /* the duty, % */
    case CP_SYNC: put(s, v ? "ON" : "OFF"); break;
    case CP_FTYPE: put(s, FTYPE_NAME[v <= CF_DIODE ? v : 0u]); break;   /* (filter slope / character) */
    case CP_BIAS: put(put_u(s, (v * 100u + 63u) / 127u), "%"); break;
    case CP_FFM: if (v) put(put_u(s, (v * 100u + 63u) / 127u), "%"); else put(s, "OFF"); break;
    case CP_DRIVE: {                            /* (the gain: X1.0 .. X16, a tenth below X10) */
        uint32_t t = (4096u + v * v * 15u * 4096u / 16129u) * 10u / 4096u;
        char *e = put_u(s, t / 10u);
        if (t < 100u) { *e++ = '.'; e = put_u(e, t % 10u); }
        put(e, "X");
        break;
    }
    default: put_u(s, v);
    }
}

static int32_t mark(int32_t x, const char *t)  /* a mark at the lower left, over the moons, softly darkened */
{
    int32_t w = text_w(&FONT_XS, t);
    cv_fade_rect(x - 2, MARK_Y + 6, w + 4, 11, 11u);
    return cv_text(x, MARK_Y + 8, &FONT_XS, t, C_GILT) + 7;
}
/* HOME's overlay on the sun: the sound's name, the footages, HOLD / SYNC / THROW */
static void stage_overlay(uint32_t foot_lit)
{
    char s[20], *p;
    int32_t w;
    p = put_pre(s, set.preset);
    memcpy(s + 3, cv_live.name, sizeof cv_live.name - 1u);
    s[3 + sizeof cv_live.name - 1u] = 0;
    for (p = s; *p; p++) {}
    if (pre_edited()) put(p, "*");
    w = text_w(&FONT_M, s);
    cv_fade_rect(2, 1, w + 8, 15, 11u);         /* translucent fade: orbits and rays show gently beneath */
    cv_text(6, 4, &FONT_M, s, C_SAND);
    p = put(s, FOOT_NAME[cv_live.v[CP_O1_FOOT] & 3u]);
    p = put(p, " ");
    put(p, FOOT_NAME[cv_live.v[CP_O2_FOOT] & 3u]);
    w = text_w(&FONT_M, s);
    cv_fade_rect(230 - w, 1, w + 8, 15, 11u);
    cv_text(234 - w, 4, &FONT_M, s, foot_lit ? C_GILT : C_SAND);
    w = 6;
    if (hold) w = mark(w, "HOLD");
    if (cv_live.v[CP_SYNC]) w = mark(w, "SYNC");
    if (cv_seq.on) w = mark(w, "SEQ");
    if (cv_fx_throw) w = mark(w, "THROW");
    if (cv_trm_throw) w = mark(w, "TREM");
    if (cv_freeze) w = mark(w, "FREEZE");
    if (knob_bend != 64u) {
        put_bend(put(s, "PITCH "), knob_bend);
        mark(w, s);
    }
    s[0] = 0; p = s;
    if (midi_src) p = put(p, midi_src == 2u ? "TRS" : "USB");
    if (clk_ext()) put(p, p != s ? "  CLOCK" : "CLOCK");
    if (s[0]) {
        w = text_w(&FONT_XS, s);
        cv_fade_rect(232 - w, MARK_Y + 6, w + 6, 11, 11u);
        cv_text(234 - w, MARK_Y + 8, &FONT_XS, s, C_SAND);
    }
}

/* the graphs, Astrolabe observatory style: dotted grid, crisp bronze axes, uniform AA gold curves (platinum 2nd
 * channel), smooth translucent gradient fill, and an engraved reticle on the live point */
#define G_X0 14
#define G_W 212
#define G_B (STAGE_H - 18)
#define G_H (STAGE_H - 40)
#define G_MID (STAGE_H / 2)
#define C_HATCH C_DIM
static void g_axis(int32_t y)
{
    int32_t k;
    cv_rect(G_X0 - 2, y, G_W + 4, 1, C_BRONZE);
    for (k = 0; k <= 8; k++) cv_rect(G_X0 + k * G_W / 8, y - 2, 1, 5, C_BRONZE);
}
static void g_grid_h(int32_t x0, int32_t w, int32_t y)   /* fine dotted horizontal guide */
{
    int32_t x;
    for (x = x0; x <= x0 + w; x += 4) cv_blend(x, y, C_DIM, 11u);
}
static void g_brackets(int32_t x, int32_t y, int32_t w, int32_t h)   /* 5 px engraved corner brackets */
{
    const int32_t L = 5;
    cv_rect(x, y, L, 1, C_DIM); cv_rect(x, y, 1, L, C_DIM);
    cv_rect(x + w - L, y, L, 1, C_DIM); cv_rect(x + w - 1, y, 1, L, C_DIM);
    cv_rect(x, y + h - 1, L, 1, C_DIM); cv_rect(x, y + h - L, 1, L, C_DIM);
    cv_rect(x + w - L, y + h - 1, L, 1, C_DIM); cv_rect(x + w - 1, y + h - L, 1, L, C_DIM);
}
static void g_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    cv_line_w(x0, y0, x1, y1, c);
}
static void g_bead(int32_t x, int32_t y)        /* engraved observatory reticle */
{
    cv_ring_aa(x, y, 5, C_GILT, 11u);
    cv_line_aa(x - 8, y, x - 6, y, C_BRONZE);
    cv_line_aa(x + 6, y, x + 8, y, C_BRONZE);
    disc(x, y, 2, C_GILT, C_GILT);
}
/* SPACE, live (the author chose these from mock-ups, 2026-12-09: the old graphs played once a note and then stood
 * still while the synth sounded).
 * ECHO: a spiral galaxy (the author's idea, 2026-12-09, after an orbit of beads, meteors and ripples): ten arms, dim
 * threads, curl out of one centre, the voice. Each note struck takes an arm (its own again if it is still lit there,
 * else a free one, else the one that sounded longest ago: a retrigger, so at most ten tails at once and the cost stays
 * bounded). Pulses of light run out along the thread: one at the strike and another every TIME while the note is
 * held, as the line keeps taking it in; a pulse reaches the k-th repeat's place as the k-th repeat sounds, a glowing
 * stretch as long as TIME (6 .. 30 px), its head as bright as FEEDBACK leaves that repeat, so the pulses fade on the
 * way out (a throw's feedback while thrown). A thread carrying a note is a little brighter, in TONE's colour; with MIX
 * at 0 (no throw) nothing goes in. (Beads with flash rings turned to mush under a throw.)
 * HALL: a sun's magnetic field (the author's idea, after rings): field lines loop from pole to pole on both
 * sides, the inner ones the early reflections, the outer ones the late (spread over 0.6 RT60), each lit by how loud
 * the hall was that long ago, so after a note a bright band runs outward and the lines stay lit as long as the tail
 * lasts. It lives while it sounds: two crests roll outward through the lit lines, slower in a bigger hall, and gilt
 * grains flow along them north to south, the inner ones faster. Each knob shows as what it does to the sound: SIZE
 * how many lines and the crests' pace; TONE the late lines' colour and life (dark: bronze, dying sooner, as the highs
 * do; bright: pale sand, lasting, the grains brighter); MIX how bright the whole field is; MOD the grains (the tank's
 * swaying delays: none at 0, up to four a side on each lit line, faster with it). In the middle a sun, as on HOME
 * (the author: a sun, not a planet; the aurorae over the poles read oddly and went; rays, among the field lines, looked like
 * hair): it stands still, glows with the voice, in a clear ring of sky the lines rise out of, filled by a halo of thin
 * rings that brightens and spreads with the hall. */
#define NBEAD 13u
#define NARM 10u
#define ESLOTS 256u                             /* the past, a slot each 50 ms: 12.8 s */
static uint32_t arm_bits[NARM][ESLOTS / 32u];   /* (main loop) whether each arm's note sounded into the echo, per slot */
static uint32_t arm_hit[NARM], arm_last[NARM]; /* when each was last struck (| 1), 0 free; when its note last sounded */
static uint8_t arm_note[NARM];
static uint32_t echo_pos, echo_t, echo_seen, echo_lo, echo_hi, echo_n, echo_life = 1000u;
static uint32_t arm_take(uint32_t note)         /* the arm for a note struck: its own if still lit, a free one, the one
                                                 * that sounded longest ago (a retrigger). Lit: its note sounded within
                                                 * the echo's life (a drone held for minutes keeps its arm) */
{
    uint32_t a, best = 0;
    for (a = 0; a < NARM; a++)
        if (arm_hit[a] && arm_note[a] == note && fm1_ms - arm_last[a] < echo_life) return a;
    for (a = 0; a < NARM; a++) {
        if (!arm_hit[a] || fm1_ms - arm_last[a] >= echo_life) return a;
        if (fm1_ms - arm_last[a] > fm1_ms - arm_last[best]) best = a;
    }
    return best;
}
static void arm_strike(uint32_t note)           /* a note struck: its arm, from now */
{
    uint32_t a = arm_take(note);
    arm_note[a] = (uint8_t)note; arm_hit[a] = arm_last[a] = fm1_ms | 1u;
#if defined(DINGHY_HOST) && !defined(DINGHY_WEB)
    printf("%6u ms  echo arm %u note %u\n", fm1_ms, a, note);   /* (tests/arms_check.py) */
#endif
}
static void echo_sample(void)                   /* (both SPACE pages, so the echo keeps its past on either) */
{
    const uint8_t *pv = cv_live.v;
    uint32_t a, k, on = pv[CP_DLY_MIX] || cv_fx_throw, lo = cv_ui_note[0], hi = cv_ui_note[1], n = cv_ui_n, m = 0;
    if (cv_ui_attacks != echo_seen) {           /* struck: the new note(s) take an arm, a pulse sets out */
        uint32_t nw = 0;
        echo_seen = cv_ui_attacks;
        if (on && n) {
            if (!echo_n || (lo != echo_lo && lo != echo_hi)) { arm_strike(lo); nw++; }
            if (hi != lo && (!echo_n || (hi != echo_lo && hi != echo_hi))) { arm_strike(hi); nw++; }
            if (!nw) arm_strike(lo);   /* (the same key again) */
        }
    }
    echo_lo = lo; echo_hi = hi; echo_n = n;
    if (on && n) for (a = 0; a < NARM; a++)     /* the arms whose notes sound now */
        if (arm_hit[a] && (arm_note[a] == lo || arm_note[a] == hi)) { m |= 1u << a; arm_last[a] = fm1_ms; }
    if (fm1_ms - echo_t > 500u) {               /* (back on the page: no past) */
        for (a = 0; a < NARM; a++) for (k = 0; k < ESLOTS / 32u; k++) arm_bits[a][k] = 0;
        echo_t = fm1_ms - 50u;
    }
    for (; fm1_ms - echo_t >= 50u; echo_t += 50u) {   /* a slot each 50 ms, however late the frame */
        echo_pos = (echo_pos + 1u) % ESLOTS;
        for (a = 0; a < NARM; a++) {
            uint32_t *w = &arm_bits[a][echo_pos >> 5], bit = 1u << (echo_pos & 31u);
            *w = m >> a & 1u ? *w | bit : *w & ~bit;
        }
    }
}
static uint32_t arm_ago(uint32_t a, uint32_t ms)   /* whether arm a's note was going in that long ago */
{
    uint32_t f = (ms + 25u) / 50u, s;
    if (f >= ESLOTS) return 0u;
    s = (echo_pos + ESLOTS - f) % ESLOTS;
    return arm_bits[a][s >> 5] >> (s & 31u) & 1u;
}
#define GAL_X 120
#define GAL_Y 92
/* Astrolabe chronograph spiral: u_q8 in 0..256 traces 2.8 turns elliptically from the central voice sun */
static void spiral_xy(int32_t u_q8, int32_t dr, int32_t *x, int32_t *y)
{
    uint32_t ph = (uint32_t)u_q8 * 46976205u - 0x33333333u;   /* 2.8 turns over 256 */
    int32_t rx = 10 + ((u_q8 * 86) >> 8) + dr;
    int32_t ry = 7 + ((u_q8 * 52) >> 8) + dr;
    *x = GAL_X + cs(ph, rx);
    *y = GAL_Y + sn(ph, ry);
}
static void stage_echo(void)
{
    const uint8_t *pv = cv_live.v;
    uint32_t a, i, nb, t_ms = fx_dly_samples(pv[CP_DLY_TIME]) * 10u / 441u, on = pv[CP_DLY_MIX] || cv_fx_throw;
    int32_t fb = cv_fx_throw ? throw_fb_q15(cv_throw_fb) : fx_dly_fb_q15(pv[CP_DLY_FB]), amp = 32767, amps[NBEAD], x, y, px = 0, py = 0;
    int32_t lvl = clampi(cv_ui_level / 1000, 0, 16), mix = cv_fx_throw ? 127 : (int32_t)pv[CP_DLY_MIX];
    int32_t tone = (int32_t)pv[CP_DLY_TONE], span_q8, tail_q8;
    uint16_t tc = cv_fx_throw ? C_EMBER : mix565(C_BRONZE, C_GOLD, 4u + (uint32_t)tone * 12u / 127u);
    char lb[16];
    echo_sample();
    amps[0] = 32767;
    for (nb = 1u; nb < NBEAD; nb++) {           /* how many repeats stay above -26 dB */
        amp = clampi((amp * (fb >> 3)) >> 12, 0, 32767);
        if (amp < 1638) break;
        amps[nb] = amp;
    }
    if (nb < 4u) for (i = nb; i < 4u; i++) amps[i] = amps[i - 1u] / 3;
    nb = nb < 4u ? 4u : nb;
    echo_life = t_ms * nb + 50u;
    span_q8 = clampi(156 + (int32_t)t_ms * 96 / 1500, 156, 252);   /* TIME spreads ticks across the chronograph */
    tail_q8 = 16 + (int32_t)t_ms * 26 / 1500;
    /* Engraved chronograph spiral always visible (scales with MIX, TONE and REPEATS) */
    for (i = 0u; i <= 128u; i++) {
        int32_t u = (int32_t)i * 256 / 128;
        spiral_xy(u, 0, &x, &y);
        if (i) {
            int32_t in_span = u <= span_q8;
            int32_t vis = in_span ? (256 - u * 130 / 256) : 112;
            uint32_t lum = (uint32_t)clampi(3 + (vis * (5 + mix * 8 / 127)) / 256, 2, 12);
            uint16_t c = in_span ? mix565(C_GROUND, tc, lum) : gold_lut(2 + (int32_t)(mix * 2 / 127));
            cv_line_aa(px, py, x, y, c);
        }
        px = x; py = y;
    }
    /* Graduated radial repeat ticks & beads along the spiral (visible even at rest) */
    for (i = 1u; i < nb; i++) {
        int32_t u = (int32_t)(i * (uint32_t)span_q8 / (nb - 1u));
        int32_t x0, y0, x1, y1, tx, ty;
        uint32_t fade = (uint32_t)clampi(amps[i] * 16 / 32767, 3, 16);
        uint32_t lit = on ? (uint32_t)clampi(5 + (int32_t)fade * (5 + mix * 8 / 127) / 16, 4, 16) : 5u;
        uint16_t c = mix565(C_GROUND, cv_fx_throw ? C_EMBER : mix565(C_BRONZE, tc, fade), lit);
        spiral_xy(u, -4, &x0, &y0);
        spiral_xy(u, 4, &x1, &y1);
        spiral_xy(u, 0, &tx, &ty);
        cv_line_aa(x0, y0, x1, y1, c);
        disc(tx, ty, fade > 9u && on ? 2 : 1, c, mix565(C_GROUND, c, 10u));
    }
    /* Live gliding comet pulses for all 10 note arms */
    for (a = 0u; a < NARM; a++) {
        uint32_t age = (fm1_ms | 1u) - arm_hit[a], fr = 0, pn = 0, pq[NBEAD];
        int32_t dr = (int32_t)(a % 3u) - 1;     /* slight radial separation for concurrent notes */
        if (arm_hit[a] && t_ms) {
            fr = (age % t_ms) * 256u / t_ms;
            for (i = 0; on && i + 1u < nb; i++) {
                uint32_t ago = (i * 256u + fr) * t_ms / 256u;
                if (ago > age) break;
                if (i == age / t_ms || arm_ago(a, ago)) pq[pn++] = i * 256u + fr;
            }
        }
        for (i = 0; i < pn; i++) {
            uint32_t k = pq[i] >> 8, f = pq[i] & 255u, s;
            int32_t A = amps[k] + (((k + 1u < nb ? amps[k + 1u] : amps[k]) - amps[k]) * (int32_t)f >> 8);
            int32_t up = (int32_t)(pq[i] * (uint32_t)span_q8 / (256u * (nb - 1u)));
            int32_t hb = 7 + A * 9 / 32767;
            uint16_t head_c = cv_fx_throw ? C_GILT : C_GILT;
            int32_t has = 0;
            for (s = 0u; s <= 14u; s++) {
                int32_t uu = up - tail_q8 * (int32_t)(14u - s) / 14;
                if (uu < 4) continue;
                spiral_xy(uu, dr, &x, &y);
                if (has) {
                    uint32_t lum = (uint32_t)(hb * (int32_t)s / 14);
                    uint16_t col = cv_fx_throw ? mix565(C_GROUND, s > 10u ? C_GILT : C_EMBER, lum) : gold_lut((int32_t)lum);
                    if (s > 9u && A > 12000) cv_line_w(px, py, x, y, col);
                    else cv_line_aa_a(px, py, x, y, col, 4u + (uint32_t)s * 12u / 14u);
                }
                px = x; py = y; has = 1;
            }
            spiral_xy(up, dr, &x, &y);
            disc(x, y, A > 18000 ? 3 : 2, head_c, cv_fx_throw ? C_EMBER : C_GOLD);
        }
    }
    /* Central engraved voice sun */
    cv_ring_aa(GAL_X, GAL_Y, 11, C_BRONZE, 12u);
    disc(GAL_X, GAL_Y, 8, mix565(C_GOLD, C_GILT, (uint32_t)lvl), mix565(C_BRONZE, C_GOLD, (uint32_t)lvl));
    cv_ring_aa(GAL_X, GAL_Y, 8, C_GILT, 6u + (uint32_t)lvl * 10u / 16u);
    /* Subtle bottom-corner chronograph readouts */
    put_time(lb, t_ms * 1000u);
    cv_text(10, STAGE_H - 12, &FONT_XS, lb, C_SAND);
    if (cv_fx_throw) put(lb, "THROW");
    else { put(put_u(lb, nb - 1u), " TAPS"); }
    cv_text(230 - text_w(&FONT_XS, lb), STAGE_H - 12, &FONT_XS, lb, cv_fx_throw ? C_EMBER : C_SAND);
}
#define HIST_N 128u                             /* the hall's level, a frame each (50 ms): 6.4 s back */
static uint8_t hall_hist[HIST_N];
static uint32_t hall_pos, hall_t;
#define HALL_R 17                               /* the sun's radius on the hall's page */
static uint32_t field_pt(int32_t L, uint32_t th, int32_t side, int32_t *x, int32_t *y)
{                                               /* a dipole's field line r = L sin^2 th (th 0 .. pi from the north pole),
                                                 * on the left (-1) or right (1); 0 inside the sun's halo */
    int32_t s = sine(th), r = (((s * s) >> 15) * L) >> 15;
    int32_t dx = (r * s) >> 15, dy = ((r * sine(th + 0x40000000u)) >> 15) * 5 / 4;
    *x = 120 + side * dx; *y = 94 - dy;
    return dx * dx + dy * dy > (HALL_R + 7) * (HALL_R + 7);
}
static void hall_sun(int32_t lvl, uint32_t h)   /* engraved Astrolabe sun + concentric AA corona rings */
{
    int32_t cy = 94, k, n = 1 + (int32_t)h / 6;
    disc(120, cy, HALL_R + 6, C_GROUND, C_GROUND);
    for (k = n; k >= 1; k--) {
        uint32_t a = (4u + h * 9u / 16u) * (uint32_t)(n + 1 - k) / (uint32_t)n;
        cv_ring_aa(120, cy, HALL_R + 2 + 3 * k, C_GOLD, a);
    }
    disc(120, cy, HALL_R, mix565(C_GOLD, C_GILT, 6u + (uint32_t)lvl * 10u / 16u),
         mix565(C_BRONZE, C_GOLD, 6u + (uint32_t)lvl * 10u / 16u));
    cv_ring_aa(120, cy, HALL_R, lvl > 4 ? C_GILT : C_GOLD, 14u);
}
static void stage_hall(void)
{
    const uint8_t *pv = cv_live.v;
    uint32_t i, nr = 5u + pv[CP_REV_SIZE] * 12u / 127u, span = hl_rt60_ms(pv[CP_REV_SIZE]) * 6u / 10u / 50u;
    uint32_t h = pv[CP_REV_MIX] ? (uint32_t)clampi((int32_t)cv_ui_hall * 16 / 2500, 0, 16) : 0u, k, cyc;
    uint32_t tone = pv[CP_REV_CHAR] * 16u / 127u, base = 2u + pv[CP_REV_MIX] * 5u / 127u;
    int32_t lvl = clampi(cv_ui_level / 1500, 0, 16), x, y, px = 0, py = 0, side;
    uint32_t ng = (pv[CP_REV_CHAR] + 31u) / 32u, gs = 2u + pv[CP_REV_CHAR] / 16u;
    uint16_t tc = mix565(C_BRONZE, C_PLAT, tone);   /* AIR shifts outer shells from warm bronze to airy platinum */
    echo_sample();
    if (fm1_ms - hall_t > 200u) for (k = 0; k < HIST_N; k++) hall_hist[k] = (uint8_t)h;
    hall_t = fm1_ms;
    hall_hist[hall_pos = (hall_pos + 1u) % HIST_N] = (uint8_t)h;
    if (span >= HIST_N) span = HIST_N - 1u;
    cyc = fm1_ms % (700u + pv[CP_REV_SIZE] * 12u) * 256u / (700u + pv[CP_REV_SIZE] * 12u);
    cv_line_aa_a(14, 94, 226, 94, C_DIM, 8u);   /* delicate equatorial reference axis */
    for (i = 0; i < nr; i++) {
        int32_t L = 32 + (int32_t)i * 78 / (int32_t)nr;
        uint32_t v = hall_hist[(hall_pos + HIST_N - (i * span / nr)) % HIST_N], j, crest = 0, in;
        uint16_t c;
        for (j = 0; j < 2u; j++) {
            uint32_t at = (cyc + j * 128u) & 255u, ri = i * 256u / nr, d = at > ri ? at - ri : ri - at;
            if (d > 128u) d = 256u - d;
            if (d < 40u && 16u - d * 16u / 40u > crest) crest = 16u - d * 16u / 40u;
        }
        v = v * (5u + crest * 11u / 16u) / 16u;
        v = v * (16u - (16u - tone) * i / nr / 2u) / 16u;
        c = mix565(gold_lut((int32_t)(base + v * (16u - base) / 16u)),
                   mix565(C_GROUND, tc, base + v * (16u - base) / 16u), i * 10u / nr);
        for (side = -1; side <= 1; side += 2) {
            in = 0;
            for (j = 1u; j < 44u; j++) {        /* smooth AA dipole shells */
                uint32_t ok = field_pt(L, j * (0x80000000u / 44u), side, &x, &y);
                if (ok && in) cv_line_aa_a(px, py, x, y, c, crest > 8u ? 15u : 12u);
                px = x; py = y; in = ok;
            }
            if (v > 2u || (ng && pv[CP_REV_MIX] > 16u)) for (j = 0; j < ng; j++) {   /* fine 1-px celestial AIR motes */
                uint32_t th = (i * 2654435769u + j * (4294967295u / ng) + fm1_ms * (2863311u / (i + 3u) * gs / 4u)) >> 1;
                uint32_t g = (v > 2u ? v + 3u : 4u) + tone / 3u;
                if (field_pt(L, th, side, &x, &y)) {
                    uint32_t ga = g > 16u ? 16u : g;
                    cv_blend(x, y, C_GILT, ga);
                    cv_blend(x, y - 1, C_GOLD, ga >> 1);
                }
            }
        }
    }
    hall_sun(lvl, h);
}
static int32_t e_neg(int32_t u)                 /* e^-u, u Q12 (0 .. 3): Q15 */
{
    return (int32_t)exp2_neg((uint32_t)u * 5909u >> 8);   /* (x log2 e, Q16) */
}
/* Fit the RC shapes to the drawn phases so their endpoints meet at the peak, sustain and zero. */
static int32_t env_graph_level(uint32_t phase, int32_t offset, int32_t width, int32_t sustain)
{
    int32_t t, tail, range;
    if (phase == 2u) return sustain;
    if (phase == 0u) {
        t = 5320 * offset / width;
        return (32768 - e_neg(t)) * 32767 / (32768 - e_neg(5320));
    }
    tail = e_neg(12288);
    t = e_neg(12288 * offset / width) - tail;
    range = 32768 - tail;
    if (phase == 1u) return sustain + (32767 - sustain) * t / range;
    return sustain * t / range;
}

/* The phase widths follow encoder positions, on the same compressed time scale on both plots. */
static void stage_env(uint32_t a, uint32_t d, uint32_t s, uint32_t r, const env_t *e, int32_t amount, uint32_t filter)
{
    static const char *const labels[] = {"A", "D", "S", "R"};
    int32_t widths[] = {12 + (int32_t)a * 44 / 127, 12 + (int32_t)d * 44 / 127, 40, 12 + (int32_t)r * 44 / 127};
    int32_t left = (240 - widths[0] - widths[1] - widths[2] - widths[3]) / 2;
    int32_t sustain = (int32_t)s * 32767 / 127;
    int32_t base = filter ? 120 : 146, reach = filter ? amount * 24 : 94 * 64;
    int32_t prev_y = base, prev_shape = 74, prev_o2 = base, live_x = 0, live_y = 0;
    int32_t o2_amt = filter ? (int32_t)cv_live.v[CP_FENV_O2] - 64 : 0;
    uint32_t live_stage = e->stage;
    int32_t live_level = e->level >> 9;

    if (filter) {
        const char *polarity = amount > 0 ? "+" : amount < 0 ? "-" : "0";
        cv_text(G_X0, 26, &FONT_XS, "ENV SHAPE", C_SAND);
        if (o2_amt) {
            const char *op = o2_amt > 0 ? "O2+" : "O2-";
            cv_text(G_X0 + G_W - text_w(&FONT_XS, op), 26, &FONT_XS, op, C_PLAT);
        }
        cv_text(G_X0, 82, &FONT_XS, "CUTOFF MOD", C_SAND);
        cv_text(G_X0 + G_W - 6, 82, &FONT_XS, polarity, C_GILT);
        cv_rect(G_X0, 74, G_W, 1, C_BRONZE);
        for (int32_t x = G_X0; x < G_X0 + G_W; x += 5) cv_rect(x, base, 2, 1, C_BRONZE);
    } else {
        int32_t gy, start = left;
        for (gy = 52; gy < base; gy += 24) g_grid_h(G_X0, G_W, gy);
        cv_rect(G_X0, base, G_W, 1, C_BRONZE);
        for (uint32_t phase = 0; phase < 4u; phase++) {
            cv_text(start + widths[phase] / 2 - 2, 31, &FONT_XS, labels[phase], C_SAND);
            if (phase) for (gy = 46; gy < base; gy += 3) cv_blend(start, gy, C_DIM, 13u);
            start += widths[phase];
        }
    }

    for (uint32_t phase = 0; phase < 4u; phase++) {
        int32_t width = widths[phase];
        for (int32_t offset = 0; offset <= width; offset++) {
            int32_t level = env_graph_level(phase, offset, width, sustain);
            int32_t y = base - level * reach / (32767 * 64);
            int32_t x = left + offset, prev_x = offset ? x - 1 : x;
            if (y < base - 1) cv_vfill(x, y + 1, base, C_GOLD, 4u);
            else if (y > base + 1) cv_vfill(x, base + 1, y, C_GOLD, 4u);
            if (filter) {
                int32_t shape = 74 - level * 32 / 32767;
                cv_vfill(x, shape + 1, 74, C_PLAT, 2u);
                cv_line_aa(prev_x, prev_shape, x, shape, C_PLAT);
                prev_shape = shape;
                if (o2_amt) {
                    int32_t yo2 = base - level * (o2_amt * 24) / (32767 * 64);
                    if (offset || phase) cv_line_aa(prev_x, prev_o2, x, yo2, C_PLAT);
                    prev_o2 = yo2;
                }
            }
            g_line(prev_x, prev_y, x, y, C_GOLD);
            prev_y = y;
            if (!live_x && live_stage == phase + E_ATT &&
                (phase == 2u ? offset == width / 2 :
                 offset == width || (phase == 0u ? level >= live_level : level <= live_level))) {
                live_x = x;
                live_y = y;
            }
        }
        left += width;
    }
    if (live_x) g_bead(live_x, live_y);
}
/* FILTER MOD's other knobs, under the floor at the right: KEY TRK a keyboard with the cutoff's line over it;
 * on the SMK-37 VEL CUT and VEL AMP two wedges */
static void stage_depth(void)
{
    const uint8_t *pv = cv_live.v;
    int32_t x0 = 172, w = 52, yb = STAGE_H - 4, kt = pv[CP_KEYTRK], k;
    for (k = 0; k <= 7; k++) cv_rect(x0 + k * w / 7, yb - 5, 1, 6, C_BRONZE);
    cv_rect(x0, yb, w + 1, 1, C_BRONZE);
    cv_line_aa(x0, yb - 8, x0 + w, yb - 8 - kt * 7 / 127, kt ? C_GILT : C_BRONZE);
    cv_text(x0 - 22, yb - 9, &FONT_XS, "KEY", kt ? C_SAND : C_BRONZE);
#if BOARD_SMK37
    {
        int32_t vc = pv[CP_VEL_FLT], va = pv[CP_VEL_AMP], xv = 112, j;
        for (j = 0; j <= 12; j++) {
            cv_rect(xv + j, yb - j * vc * 12 / (12 * 127), 1, j * vc * 12 / (12 * 127) + 1, vc ? C_GOLD : C_BRONZE);
            cv_rect(xv + 18 + j, yb - j * va * 12 / (12 * 127), 1, j * va * 12 / (12 * 127) + 1, va ? C_PLAT : C_BRONZE);
        }
        cv_text(xv - 22, yb - 9, &FONT_XS, "VEL", vc || va ? C_SAND : C_BRONZE);
    }
#endif
}
/* LFO: two cycles of its wave (four for random), dotted observatory grid, uniform AA gold curve, engraved target */
static void stage_lfo(void)
{
    const uint8_t *pv = cv_live.v;
    static uint32_t last, turns;
    uint32_t sh = pv[CP_LFO_SHAPE], cyc = sh >= CL_SH ? 4u : 2u, ph = cv.lfo_ph;
    int32_t amp = (int32_t)pv[CP_LFO_DEPTH] * 54 / 127, x, y, v, px = 0, py = G_MID;
    uint16_t c = pv[CP_LFO_DEPTH] ? C_GOLD : C_BRONZE;
    g_grid_h(G_X0, G_W, G_MID - 40);
    g_grid_h(G_X0, G_W, G_MID + 40);
    g_axis(G_MID);
    for (x = 0; x <= G_W; x += 2) {
        uint32_t ph = (uint32_t)x * cyc * (0xFFFFFFFFu / G_W), n = (uint32_t)x * cyc / G_W;
        if (sh >= CL_SH) {
            int32_t a0 = (int32_t)(hash32(n + 1u) >> 16) - 32768, b0 = (int32_t)(hash32(n + 2u) >> 16) - 32768;
            v = sh == CL_SH ? b0 : a0 + (((b0 - a0) * (int32_t)(ph >> 17)) >> 15);
        } else v = cv_lfo_shape(ph, sh);
        y = G_MID - v * amp / 32768;
        if (x) g_line(G_X0 + px, py, G_X0 + x, y, c);
        px = x; py = y;
    }
    if (ph < last) turns++;
    last = ph;
    x = (int32_t)(((turns % cyc) * 65536u + (ph >> 16)) * (uint32_t)G_W / (cyc * 65536u));
    y = G_MID - cv_lfo_shape(ph, sh) * amp / 32768;
    g_bead(G_X0 + x, y);
    {
        uint32_t dest = pv[CP_LFO_DEST];
        int32_t lv = cv_lfo_shape(ph, sh) * (int32_t)pv[CP_LFO_DEPTH] / 127, cx = 104, cy = 154, w;
        static const char *const TN[3] = {"PITCH", "CUT", "PWM"};
        if (dest == CD_PITCH) disc(cx, cy - lv * 4 / 32768, 4, C_GILT, C_GOLD);
        else if (dest == CD_CUT) {
            cv_ring_aa(cx, cy, 7, C_GILT, (uint32_t)clampi(8 + lv * 8 / 32768, 2, 16));
            disc(cx, cy, 5, C_SAND, C_BRONZE);
            disc(cx + 2, cy - 1, 4, C_GROUND, C_GROUND);
        } else {
            w = 10 + lv * 8 / 32768;
            cv_line_aa(cx - 10, cy + 4, cx - 10, cy - 4, C_GOLD); cv_line_aa(cx - 10, cy - 4, cx - 10 + w, cy - 4, C_GOLD);
            cv_line_aa(cx - 10 + w, cy - 4, cx - 10 + w, cy + 4, C_GOLD); cv_line_aa(cx - 10 + w, cy + 4, cx + 10, cy + 4, C_GOLD);
        }
        cv_text(cx + 14, cy - 3, &FONT_XS, TN[dest <= CD_PWM ? dest : 0u], pv[CP_LFO_DEPTH] ? C_SAND : C_BRONZE);
    }
}
/* CHORUS: the dry origin, two taps (gold L, platinum R) and their sweep ranges on a 0..16 ms scale. */
static void stage_cho(void)
{
    const uint8_t *pv = cv_live.v;
    uint32_t active = cho_bits(pv), ch;
    const int32_t start = 28, width = 168, middle = 84, max_delay_q4 = 11290;
    int32_t c = active ? cho_c : 0, s = active ? cho_sw : 0;
    int32_t offset = (int32_t)(((int64_t)tri_q(cho_ph) * s) >> 11);
    int32_t delays[] = {c + offset, c - offset};
    int32_t span_lo = start + clampi((c - s) >> 12, 0, max_delay_q4) * width / max_delay_q4;
    int32_t span_hi = start + clampi((c + s) >> 12, 0, max_delay_q4) * width / max_delay_q4;
    const char *const marks[] = {"0", "4", "8", "12", "16"};
    int32_t tick;
    for (tick = 0; tick <= 4; tick++) {
        int32_t x = start + tick * width / 4;
        for (int32_t y = 40; y < 134; y += 4) cv_blend(x, y, C_DIM, 11u);
        cv_text(x - text_w(&FONT_XS, marks[tick]) / 2, 144, &FONT_XS, marks[tick], C_SAND);
    }
    cv_text(228 - text_w(&FONT_XS, "MS"), 144, &FONT_XS, "MS", C_BRONZE);
    cv_rect(start, middle, width, 1, C_DIM);
    for (ch = 0; ch < 2u; ch++) {
        int32_t y = ch ? 116 : 52, dx, px = start, py = middle;
        int32_t x = start + clampi(delays[ch] >> 12, 0, max_delay_q4) * width / max_delay_q4;
        uint16_t line = ch ? C_PLAT : C_GOLD;
        g_grid_h(start, width, y);
        if (active) {
            cv_rect(span_lo, y - 6, span_hi - span_lo + 1, 13, mix565(C_GROUND, line, 2u));
            cv_rect(span_lo, y, span_hi - span_lo + 1, 1, mix565(C_GROUND, line, 8u));
            for (dx = 1; dx <= 32; dx++) {
                int32_t xx = start + (x - start) * dx / 32;
                int32_t yy = middle + (y - middle) * dx * (64 - dx) / 1024;
                cv_line_w(px, py, xx, yy, line);
                px = xx; py = yy;
            }
            cv_ring_aa(x, y, 6, line, 11u);
            disc(x, y, 3, C_GILT, line);
        }
        cv_text(14, y - 3, &FONT_XS, ch ? "R" : "L", active ? line : C_BRONZE);
    }
    cv_ring_aa(start, middle, 7, C_GOLD, 11u);
    disc(start, middle, 3, C_GILT, C_GOLD);
}
/* Q16 half-angle for the plot's 80 Hz to 10.24 kHz. The audio LFO sine loses too much precision near
 * the low end to place a deep notch. These fixed-point Taylor polynomials cover 0 to 0.73 radians. */
static void ph_graph_angle(uint32_t inc, int32_t *hc, int32_t *hs)
{
    int32_t angle = (int32_t)(((uint64_t)inc * 205887u + 0x80000000u) >> 32);   /* pi in Q16 */
    int32_t sq = (int32_t)(((uint32_t)angle * (uint32_t)angle + 32768u) >> 16);
    int32_t sp = 10923 - ((sq * (546 - ((sq * 13) >> 16))) >> 16);
    int32_t cp = 32768 - ((sq * (2731 - ((sq * 91) >> 16))) >> 16);
    *hs = angle - ((angle * ((sq * sp + 32768) >> 16) + 32768) >> 16);
    *hc = 65536 - ((sq * cp + 32768) >> 16);
}

/* Small-signal response of one side of the phaser. Complex values are Q14, feedback and mix are
 * Q15. The two-stage response is the square of a first-order all-pass, and 90 squares it again. */
static uint32_t ph_graph_power(int32_t a, int32_t hc, int32_t hs, int32_t fbk, int32_t wet, uint32_t stages)
{
    int32_t u = ((16384 + a) * hc + 8192) >> 14, v = ((16384 - a) * hs + 8192) >> 14;
    int32_t re, im, d, next;
    /* Normalize the half-angle vector before rounding the divisor at low cutoff. */
    while (u + v < 32768) { u *= 2; v *= 2; }
    u = (u + 2) >> 2;
    v = (v + 2) >> 2;
    d = (u * u + v * v + 8192) >> 14;
    re = (u * u - v * v) / d;
    im = (-2 * u * v) / d;
    for (; stages > 1u; stages >>= 1) {
        next = (re * re - im * im) >> 14;
        im = (2 * re * im) >> 14;
        re = next;
    }
    if (fbk) {
        int32_t zr = (int32_t)(((uint32_t)hc * hc - (uint32_t)hs * hs) >> 18);
        int32_t zi = (int32_t)((2u * hc * hs) >> 18);   /* z^-1 = zr - i zi */
        int32_t dr = 16384 - ((((re * zr + im * zi) >> 14) * fbk) >> 15);
        int32_t di = -((((im * zr - re * zi) >> 14) * fbk) >> 15);
        d = (dr * dr + di * di + 8192) >> 14;
        next = (re * dr + im * di) / d;
        im = (im * dr - re * di) / d;
        re = next;
    }
    re = 16384 + (((re - 16384) * wet) >> 16);  /* (dry + all-pass) / 2, blended with dry */
    im = (im * wet) >> 16;
    return (uint32_t)(re * re + im * im) >> 8;   /* squared magnitude, Q20 */
}

static void stage_phs(void)
{
    const uint8_t *pv = cv_live.v;
    const char *const marks[] = {"80", "320", "1.3K", "5K"};
    uint32_t ph = ph_ph, amt = pv[CP_PHS_AMT], stages = pv[CP_PHS_TYPE] == CPT_45 ? 2u : 4u;
    int32_t a[2] = {ph_coef(ph_place(ph, amt)), ph_coef(ph_place(ph - 0x40000000u, amt))};
    int32_t wet = ph_wet(amt), fbk = ph_fbk(pv), prev[2] = {52, 52}, x, ch, k;

    for (k = 0; k < 4; k++) {
        x = 20 + k * 56;
        for (int32_t y = 28; y < 136; y += 4) cv_blend(x, y, C_DIM, 11u);
        cv_text(x - text_w(&FONT_XS, marks[k]) / 2, 145, &FONT_XS, marks[k], C_SAND);
        cv_rect(18, 52 + k * 28, 198, 1, C_DIM);
    }
    cv_text(224 - text_w(&FONT_XS, "HZ"), 145, &FONT_XS, "HZ", C_BRONZE);
    if (!amt) {
        cv_rect(18, 52, 198, 1, C_BRONZE);
        return;
    }
    for (k = 0; k <= 98; k++) {
        int32_t hc, hs;
        ph_graph_angle(pitch_inc(10109 + k * 21504 / 98), &hc, &hs);
        x = 18 + k * 2;
        for (ch = 1; ch >= 0; ch--) {           /* R (platinum) behind L (gold) */
            uint32_t power = ph_graph_power(a[ch], hc, hs, fbk, wet, stages);
            int32_t log = log2_q16(power ? power : 1u) - (20 << 16);
            int32_t y = clampi(52 - ((log * 10) >> 16), 26, 136);
            if (k && !ch && y > 53) cv_vfill(x, 53, y, C_GOLD, 4u);
            if (k) {
                if (ch) cv_line_aa(x - 2, prev[ch], x, y, C_PLAT);
                else g_line(x - 2, prev[ch], x, y, C_GOLD);
            }
            prev[ch] = y;
        }
    }
    cv_text(224, 34, &FONT_XS, "L", C_GOLD);
    cv_text(224, 48, &FONT_XS, "R", C_PLAT);
}
/* TREMOLO: mirrored level outline over two cycles with smooth translucent fill and AA gilt live thread */
static void stage_trem(void)
{
    const uint8_t *pv = cv_live.v;
    uint32_t sh = pv[CP_TRM_SHAPE], c, d = cv_trm_throw ? cv_trm_thr : pv[CP_TRM_DEPTH];
    static uint32_t last, turns;
    int32_t hm = (int32_t)cp_on(pv[CP_TRM_HARM]), x, y, px = 0, py = 0, w, H = 58;
    g_grid_h(G_X0, G_W, G_MID - 36);
    g_grid_h(G_X0, G_W, G_MID + 36);
    cv_rect(G_X0 - 2, G_MID, G_W + 4, 1, C_BRONZE);
    for (c = 2u; c-- > 0u;) {
        int32_t s2;
        uint16_t line_c = d ? mix565(C_GROUND, c ? C_PLAT : C_GOLD, 11u) : C_BRONZE;
        for (s2 = -1; s2 <= 1; s2 += 2)
            for (x = 0; x <= G_W; x += 2) {
                uint32_t ph = (uint32_t)x * 2u * (0xFFFFFFFFu / G_W);
                w = trm_dip(ph, sh);
                if (c && hm) w = 32767 - w;
                y = G_MID + s2 * (H - w * (int32_t)d / 127 * H / 32767);
                if (!c && d) {
                    if (s2 < 0 && y < G_MID - 1) cv_vfill(G_X0 + x, y + 1, G_MID, C_GOLD, 3u);
                    if (s2 > 0 && y > G_MID + 1) cv_vfill(G_X0 + x, G_MID + 1, y, C_GOLD, 3u);
                }
                if (x) {
                    if (c && hm) cv_line_aa(G_X0 + px, py, G_X0 + x, y, line_c);
                    else if (!c) g_line(G_X0 + px, py, G_X0 + x, y, line_c);
                }
                px = x; py = y;
            }
    }
    if (trm_ph < last) turns++;
    last = trm_ph;
    if (!d) return;
    x = (int32_t)(((turns & 1u) * 65536u + (trm_ph >> 16)) * (uint32_t)G_W / 131072u);
    for (c = hm ? 2u : 1u; c-- > 0u;) {
        int32_t s2, k, L = 56;
        for (s2 = -1; s2 <= 1; s2 += 2)
            for (k = 0; k <= L; k += 2) {
                int32_t xx = x - k, yy;
                uint32_t ph;
                if (xx < 0) xx += G_W;
                ph = (uint32_t)xx * 2u * (0xFFFFFFFFu / G_W);
                w = trm_dip(ph, sh);
                if (c && hm) w = 32767 - w;
                yy = G_MID + s2 * (H - w * (int32_t)d / 127 * H / 32767);
                if (k && xx < px) {
                    uint16_t col = mix565(c ? C_PLAT : C_GOLD, C_GILT, (uint32_t)(16 - k * 16 / L));
                    if (k < L / 2) cv_line_w(G_X0 + xx, yy, G_X0 + px, py, col);
                    else cv_line_aa_a(G_X0 + xx, yy, G_X0 + px, py, col, (uint32_t)(16 - k * 12 / L));
                }
                px = xx; py = yy;
            }
    }
}
/* ROTARY: precision horological top-down blueprint of the Leslie cabinet.
 * Outer calibrated compass bezel, double flared acoustic horn (active bell + counterweight), central spinning bass
 * drum with platinum vanes, smooth AA acoustic wavefronts (harmonic ripple with DRIVE), and condenser mic capsules
 * with live capture-level arcs. */
static void stage_rot(void)
{
    const uint8_t *pv = cv_live.v;
    uint32_t ra = pv[CP_ROT_AMT], va = rot_vis + 0x40000000u, bal = pv[CP_ROT_BAL], k;
    uint32_t horn_lit = ra ? (bal < 64u ? 4u + bal * 12u / 64u : 16u) : 4u;
    uint32_t drum_lit = ra ? (bal > 64u ? 4u + (127u - bal) * 12u / 63u : 16u) : 4u;
    int32_t cx = 120, cy = 93, dr = (int32_t)pv[CP_ROT_DRIVE], side, s, j;
    char t[16];
    /* Outer calibrated compass ring + 36 degree ticks + dashed inner cabinet + back baffle */
    cv_ring_aa(cx, cy, 56, C_DIM, 16u);
    ellipse(cx, cy, 46, 46, C_BRONZE, 0, 1);
    for (k = 0; k < 36u; k++) {
        uint32_t a = k * 119304647u;            /* 2^32 / 36 */
        int32_t r1 = (k % 3u) ? 58 : 60;
        cv_line_aa(cx + cs(a, 56), cy + sn(a, 56), cx + cs(a, r1), cy + sn(a, r1), (k % 3u) ? C_DIM : C_BRONZE);
    }
    cv_rect(cx - 48, cy - 63, 96, 2, C_BRONZE);
    cv_rect(cx - 44, cy - 60, 88, 1, C_DIM);

    /* Smooth anti-aliased acoustic wavefronts out of the horn mouth (harmonic ripple with DRIVE) */
    for (k = 0; ra && k < 4u; k++) {
        int32_t rr = 38 + (int32_t)k * (4 + (int32_t)ra * 4 / 127), px = 0, py = 0;
        uint32_t fade = (16u - k * 2u) * (6u + ra * 10u / 127u) / 16u;
        uint16_t col = gold_lut((int32_t)clampi(7 + (int32_t)fade * 9 / 16, 4, 16));
        for (j = -14; j <= 14; j++) {
            uint32_t a = va + (uint32_t)j * 22000000u;
            int32_t env = 14 - (j < 0 ? -j : j);
            int32_t rip = dr ? (sn((uint32_t)(j + 14) * 320000000u + k * 0x50000000u + fm1_ms * 12000000u, dr * 3 / 127 + 1) * env) / 14 : 0;
            int32_t x = cx + cs(a, rr + rip), y = cy + sn(a, rr + rip);
            if (j > -14) {
                if (!k) cv_line_w(px, py, x, y, col);
                else cv_line_aa_a(px, py, x, y, col, fade);
            }
            px = x; py = y;
        }
    }

    /* Detailed double acoustic horn: active flared bell (side +1) + dark counterweight bell (side -1) */
    for (side = -1; side <= 1; side += 2) {
        uint32_t a = side > 0 ? va : va + 0x80000000u;
        int32_t ca = cs(a, 256), sa = sn(a, 256);   /* unit vector Q8; perp = (-sa, ca) */
        int32_t x_in_l, y_in_l, x_in_r, y_in_r, x_out_l, y_out_l, x_out_r, y_out_r;
        uint16_t rim = side > 0 ? mix565(C_BRONZE, C_GILT, horn_lit) : C_BRONZE;
        for (s = 14; s <= 35; s++) {
            int32_t u = s - 14;
            int32_t hw = 3 + (u * u * 11) / (21 * 21);
            int32_t bx = cx + ((ca * s) >> 8), by = cy + ((sa * s) >> 8);
            int32_t dx = (-sa * hw) >> 8, dy = (ca * hw) >> 8;
            int32_t lut_i = side > 0 ? (int32_t)(3u + horn_lit * (4u + (uint32_t)u * 8u / 21u) / 16u) : (2 + u / 8);
            cv_line_aa(bx - dx, by - dy, bx + dx, by + dy, gold_lut(lut_i));
        }
        x_in_l = cx + ((ca * 14 - sa * 3) >> 8); y_in_l = cy + ((sa * 14 + ca * 3) >> 8);
        x_in_r = cx + ((ca * 14 + sa * 3) >> 8); y_in_r = cy + ((sa * 14 - ca * 3) >> 8);
        x_out_l = cx + ((ca * 35 - sa * 14) >> 8); y_out_l = cy + ((sa * 35 + ca * 14) >> 8);
        x_out_r = cx + ((ca * 35 + sa * 14) >> 8); y_out_r = cy + ((sa * 35 - ca * 14) >> 8);
        cv_line_aa(x_in_l, y_in_l, x_out_l, y_out_l, rim);
        cv_line_aa(x_in_r, y_in_r, x_out_r, y_out_r, rim);
        if (side > 0) cv_line_w(x_out_l, y_out_l, x_out_r, y_out_r, rim);
        else cv_line_aa(x_out_l, y_out_l, x_out_r, y_out_r, rim);
    }

    /* Central bass drum rotor + platinum vanes + hub */
    disc(cx, cy, 15, RGB(42, 32, 18), C_PANEL);
    cv_ring_aa(cx, cy, 15, mix565(C_BRONZE, C_GOLD, drum_lit), 16u);
    cv_ring_aa(cx, cy, 11, C_DIM, 14u);
    for (k = 0; k < 2u; k++) {
        uint32_t a = rot_dvis + k * 0x80000000u;
        cv_line_w(cx + cs(a, 3), cy + sn(a, 3), cx + cs(a, 12), cy + sn(a, 12),
                  mix565(C_BRONZE, C_PLAT, drum_lit));
    }
    disc(cx, cy, 3, ra ? C_GILT : C_BRONZE, ra ? C_GOLD : C_DIM);

    /* Condenser mic capsules with live capture-level arcs (L/R stereo, or single front mic on MONO) */
    for (s = 0; s < (cv_mono ? 1 : 2); s++) {
        uint32_t ph = cv_mono ? 0x40000000u : (s ? 0u : 0x80000000u);   /* right=0, left=pi, mono=bottom */
        int32_t mx = cv_mono ? cx : cx + (s ? 78 : -78);
        int32_t my = cv_mono ? cy + 62 : cy;
        int32_t face = cs(va - ph, 32767);
        uint32_t lit = ra && face > 0 ? (uint32_t)(face * 16 / 32768) : 0u;
        uint16_t mc = mix565(C_BRONZE, C_GILT, lit);
        uint32_t span = 0x18000000u + lit * 0x02400000u;
        uint32_t base_a = cv_mono ? 0u : (s ? 0xC0000000u : 0x40000000u);   /* arc facing cabinet */
        disc(mx, my, 5, mc, C_DIM);
        cv_ring_aa(mx, my, 5, mc, 16u);
        cv_line_aa(mx + cs(ph, 6), my + sn(ph, 6), mx + cs(ph, 13), my + sn(ph, 13), mc);
        cv_arc_aa(mx, my, 10, base_a - span / 2u, span, 14u, mc, lit > 8u ? 1u : 0u, 10u + lit * 6u / 16u);
        cv_text(mx - text_w(&FONT_XS, cv_mono ? "M" : (s ? "R" : "L")) / 2,
                cv_mono ? my - 20 : my + 14, &FONT_XS, cv_mono ? "M" : (s ? "R" : "L"), mc);
    }
    {
        int32_t now = rot_hz >> 8;
        int32_t knob = (int32_t)(((uint64_t)rot_hinc(pv[CP_ROT_SPEED]) * 4410000u) >> 32);
        if (ra && (now - knob > 4 || knob - now > 4)) {
            put_hz(put(t, "NOW "), (uint32_t)now);
            cv_text(8, STAGE_H - 12, &FONT_XS, t, C_SAND);
        }
    }
}
/* MASTER: a drive sun, a compressor iris and a prism for the output spectrum.
 * GR closes the iris and its gauge over 18 dB, before make-up and MIX. The uncompressed share follows the DRY
 * path below the iris. The prism shows the filter break and the output's bands, with the L/R output peaks below. */
#define PR_CY 82                                /* the beam's height */
#define IR_X 80                                 /* the iris: its centre and radius */
#define IR_R 32
#define PR_X 162                                /* the prism: its apex (PR_X, PR_TOP), its base at PR_BOT, as wide */
#define PR_TOP 36
#define PR_BOT 122
static int32_t pr_face_x(int32_t y, int32_t side) { return PR_X + side * (y - PR_TOP) * 2 / 5; }   /* (its faces) */
static int32_t pr_end_y(int32_t f16) { return 134 - f16 * 102 / ((MS_NB - 1) * 16); }   /* (ray f16 / 16's end) */
static int32_t isqrt_s(int32_t v) { int32_t r = 0; while ((r + 1) * (r + 1) <= v) r++; return r; }   /* (small v) */
static void stage_master(void)
{
    static int32_t ray[MS_NB];                  /* each ray's brightness, 0 .. 16 x 16 (up fast, down slower) */
    static int32_t grs, meter[2];               /* displayed reduction (dB x 16) and output meter widths */
    int32_t dj = (int32_t)set.m_filt - 64, ad = dj < 0 ? -dj : dj, on = ad >= 2, k, j, x, y, gr, lit;
    int32_t n = dj < 0 ? 34099 - ad * 395 : 3968 + ad * 395;   /* (the cut, Q8 notes: helios_master.h) */
    int32_t sum = 0, cm = set.m_comp, mx = set.m_cmix, dv = set.m_drive, reduction, curve, g, ti, to, op, ro, ent;
    uint32_t t = fm1_ms, band[MS_NB], peak[2];
    char s[20];

    fm1_irq_off();
    reduction = ms_gr_peak;
    ms_gr_peak = 0;
    for (k = 0; k < MS_NB; k++) { band[k] = ms_band[k]; ms_band[k] = 0; }
    for (k = 0; k < 2; k++) { peak[k] = ms_out_peak[k]; ms_out_peak[k] = 0; }
    fm1_irq_on();

    for (k = 0; k < MS_NB; k++) {               /* the bands: 6 dB a step of 1 / 16 over 60 dB, from the analyser */
        uint32_t bp = band[k];
        int32_t b = bp ? clampi((log2_q16(bp) - (14 << 16) + (10 << 16)) * 16 / (10 << 16), 0, 16) * 16 : 0;
        ray[k] = b > ray[k] ? b : ray[k] - (ray[k] + 7) / 8;
        sum += ray[k];
    }
    for (k = 0; k < 2; k++) {
        int32_t level = peak[k] ? clampi((log2_q16(peak[k]) - (9 << 16)) * 180 / (6 << 16), 0, 180) : 0;
        meter[k] = level > meter[k] ? level : meter[k] - (meter[k] + 9) / 10;
    }
    lit = clampi(sum / (MS_NB * 16), 0, 16);
    g = reduction * 96 / 65536;
    grs = cm ? (g > grs ? g : grs - (grs > 10 ? 10 : grs)) : 0;
    curve = clampi(grs, 0, 18 * 16);
    op = meter[0] > meter[1] ? meter[0] : meter[1];
    gr = grs / 16;
    ti = 4 + clampi(op * 256 / 180 + grs * 16 / 36, 0, 256) * 20 / 256;   /* (the beam in: 4 .. 24 px) */
    ro = cm ? 4 + (IR_R - 8) * (18 * 16 - curve) / (18 * 16) : IR_R - 4;   /* (the iris's opening: 4 .. 28 px) */
    to = clampi(ti - curve * ti / (20 * 16), 2, ti);   /* (what passes) */
    if (to > 2 * ro - 1) to = 2 * ro - 1;

    /* the beams: in, soft at its edges, from the sun to the iris; out, what passed, to the prism */
    for (y = -ti / 2; y <= ti / 2; y++) {
        int32_t q = (y < 0 ? -y : y) * 16 / (ti / 2 + 1);   /* (a soft edge: falling as the square, 0 .. 16) */
        uint32_t e = (uint32_t)clampi((5 + lit * 9 / 16) * (256 - q * q) / 256, 1, 16);
        cv_line(22, PR_CY + y, IR_X - ro, PR_CY + y, mix565(C_GROUND, C_GOLD, e));
    }
    for (y = -to / 2; y <= to / 2; y++) {
        int32_t q = (y < 0 ? -y : y) * 16 / (to / 2 + 1);
        uint32_t e = (uint32_t)clampi((8 + lit * 8 / 16) * (256 - q * q / 2) / 256, 2, 16);
        cv_line(IR_X - ro, PR_CY + y, pr_face_x(PR_CY + y, -1), PR_CY + y, mix565(C_GROUND, C_GILT, e));
    }
    if (cm && mx < 127) {
        int32_t dx[] = {31, 47, 57, 110, 125, 145}, dy[] = {PR_CY, 112, 124, 124, 112, PR_CY};
        uint16_t dry = mix565(C_GROUND, C_PLAT, 6u + (uint32_t)(127 - mx) * 10u / 127u);
        for (j = 1; j < 6; j++)
            cv_line_aa(dx[j - 1], dy[j - 1], dx[j], dy[j], dry);
        cv_text(76, 127, &FONT_XS, "DRY", dry);
    }

    {   /* DRIVE: the sun, hotter, larger, in a corona as long as the drive, flickering */
        int32_t r = 7 + dv * 4 / 127;
        for (j = 0; j < 36; j++) {
            uint32_t a = (uint32_t)j * 0x071C71C7u + (t << 18) + (j & 1 ? 0x03000000u : 0u);
            int32_t len = r + 2 + (j & 1 ? 1 : 3) + (dv * (j & 1 ? 4 : 9) / 127) * (int32_t)(8u + (hash32((uint32_t)j * 7919u + t / 80u) & 7u)) / 12;
            cv_line_aa(22 + cs(a, r + 2), PR_CY + sn(a, r + 2), 22 + cs(a, len), PR_CY + sn(a, len),
                       mix565(C_GROUND, dv ? C_GILT : C_GOLD, (j & 1 ? 4u : 7u) + (uint32_t)dv * 7u / 127u));
        }
        disc(22, PR_CY, r, mix565(C_GOLD, C_GILT, 6u + (uint32_t)dv * 10u / 127u), mix565(C_GOLD, C_GILT, (uint32_t)dv * 12u / 127u));
        cv_ring_aa(22, PR_CY, r + 1, C_GOLD, 10u);
    }

    {   /* COMP: the iris. Its blades are shaded with warm Astrolabe LUT toward the opening. */
        int32_t R2 = IR_R * IR_R, o2 = ro * ro;
        uint32_t rot = cm ? (uint32_t)(IR_R - 4 - ro) * 0x01400000u : 0u;
        for (y = -IR_R; y <= IR_R; y++) for (x = -IR_R; x <= IR_R; x++) {
            int32_t d2 = x * x + y * y;
            if (d2 > R2 || d2 < o2) continue;
            {
                int32_t sh = 2 + 7 * (R2 - d2) / (R2 - o2 + 1) + ((x + y) > 0 ? 1 : 0);
                cv_pset(IR_X + x, PR_CY + y, gold_lut(cm ? sh : sh / 2));
            }
        }
        for (k = 0; k < 6; k++) {               /* each blade's edge: AA tangent line out to rim */
            uint32_t a = (uint32_t)k * 0x2AAAAAAAu + rot;
            int32_t L = isqrt_s(R2 - o2), tx = IR_X + cs(a, ro), ty = PR_CY + sn(a, ro);
            cv_line_aa(tx, ty, tx + cs(a + 0x40000000u, L), ty + sn(a + 0x40000000u, L),
                       cm ? C_GILT : C_BRONZE);
        }
        cv_ring_aa(IR_X, PR_CY, ro, cm ? (gr ? C_GILT : C_GOLD) : C_DIM, 16u);
        cv_ring_aa(IR_X, PR_CY, IR_R, cm ? C_GOLD : C_BRONZE, 16u);
        ellipse(IR_X, PR_CY, IR_R + 3, IR_R + 3, C_DIM, 0, 1);
        /* Smooth AA 0..18 dB gauge arc over the iris */
        cv_arc_aa(IR_X, PR_CY, IR_R + 7, 0xE0000000u, 0x40000000u, 24u, C_DIM, 1u, 16u);
        if (cm && curve) {
            uint32_t gspan = (uint32_t)curve * (0x40000000u / (18u * 16u));
            cv_arc_aa(IR_X, PR_CY, IR_R + 7, 0xE0000000u, gspan, 18u, C_GILT, 1u, 16u);
        }
        for (j = 0; j <= 4; j++) {
            uint32_t a = 0xE0000000u + (uint32_t)j * 0x10000000u;
            cv_line_aa(IR_X + sn(a, IR_R + 9), PR_CY - cs(a, IR_R + 9),
                       IR_X + sn(a, IR_R + 12), PR_CY - cs(a, IR_R + 12), j == 0 || j == 4 ? C_GOLD : C_BRONZE);
        }
        if (gr) {
            for (j = 0; j < gr * 2; j++) {
                uint32_t hh = hash32((uint32_t)j * 2654435761u), life = 300u + hh % 200u;
                uint32_t a = (t + hh) % life, side = hh >> 31;
                int32_t sy = (to / 2 + 1 + (int32_t)(hh >> 8) % (ti / 2 - to / 2 + 1)) * (side ? 1 : -1);
                int32_t dx = (int32_t)(a * (8u + (hh >> 4) % 16u) / life), dy = (int32_t)(a * ((hh >> 12) % 12u) / life);
                x = IR_X - isqrt_s(R2 - sy * sy) - 1 - dx;
                cv_blend(x, PR_CY + sy + (side ? dy : -dy), C_GILT, 16u - a * 14u / life);
            }
        }
        if (cm) {
            char *p = put(s, grs ? "GR -" : "GR ");
            p = put(put_u(p, (uint32_t)gr), ".");
            put(put_u(p, (uint32_t)(grs % 16) * 10u / 16u), " DB");
        } else put(s, "COMP OFF");
        cv_text(IR_X - text_w(&FONT_XS, s) / 2, 24, &FONT_XS, s, cm ? C_GILT : C_SAND);
    }

    /* FILTER: the prism, AA edges and smooth spectrum rays */
    for (y = PR_TOP + 1; y < PR_BOT; y++)
        cv_line(pr_face_x(y, -1) + 1, y, pr_face_x(y, 1) - 1, y, gold_lut(1 + (PR_BOT - y) * 2 / (PR_BOT - PR_TOP)));
    ent = pr_face_x(PR_CY, -1);
    for (k = 0; k < MS_NB; k++) {
        int32_t oy = PR_CY + (MS_NB - 1 - 2 * k) * 3 / 2, ox = pr_face_x(oy, 1), ey = pr_end_y(k * 16), ex = 234;
        int32_t nk = (MS_N0 + k * MS_NS) << 8, d = (nk - n) / 256, att = 0, b = ray[k] / 16;
        uint32_t tone = (uint32_t)k * 16u / (MS_NB - 1u);
        uint16_t col = mix565(C_GOLD, C_GILT, tone);
        if (on) att = dj < 0 ? (d > 0 ? d : 0) : (d < 0 ? -d : 0);
        cv_line_aa_a(ent, PR_CY, ox, oy, col, 3u + (uint32_t)b / 3u);
        if (att >= 18) {
            for (j = 0; j < 12; j += 2)
                cv_line_aa_a(ox + (ex - ox) * j / 12, oy + (ey - oy) * j / 12, ox + (ex - ox) * (j + 1) / 12,
                             oy + (ey - oy) * (j + 1) / 12, C_DIM, 10u);
        } else {
            uint32_t lum = (uint32_t)clampi(3 + b * 13 / 16 - att / 2, 2, 16);
            uint16_t c = mix565(C_GROUND, col, lum);
            if (b > 8) cv_line_w(ox, oy, ex, ey, c);
            else cv_line_aa(ox, oy, ex, ey, c);
            if (b > 4) cv_blend(ex, ey, C_GILT, (uint32_t)b);
        }
        if (b > 3 && att < 18) for (j = 0; j < 2; j++) {
            uint32_t ph = (t * (40u + (uint32_t)k * 6u) / 64u + (uint32_t)j * 512u + (uint32_t)k * 97u) % 1024u;
            cv_blend(ox + (ex - ox) * (int32_t)ph / 1024, oy + (ey - oy) * (int32_t)ph / 1024, C_GILT, (uint32_t)clampi(b, 0, 16));
        }
    }
    cv_line_aa(PR_X, PR_TOP, pr_face_x(PR_BOT, -1), PR_BOT, C_GILT);
    cv_line_aa(PR_X, PR_TOP, pr_face_x(PR_BOT, 1), PR_BOT, C_GOLD);
    cv_line_aa(pr_face_x(PR_BOT, -1), PR_BOT, pr_face_x(PR_BOT, 1), PR_BOT, C_BRONZE);
    cv_line_aa_a(PR_X, PR_TOP + 11, pr_face_x(PR_BOT - 5, -1) + 8, PR_BOT - 5, C_DIM, 12u);
    cv_line_aa_a(pr_face_x(PR_BOT - 5, -1) + 8, PR_BOT - 5, pr_face_x(PR_BOT - 5, 1) - 8, PR_BOT - 5, C_DIM, 12u);
    if (on) {
        int32_t f16 = clampi((n - (MS_N0 << 8)) * 16 / (MS_NS << 8), 0, (MS_NB - 1) * 16);
        int32_t oy = PR_CY + ((MS_NB - 1) * 16 - 2 * f16) * 3 / 32, ox = pr_face_x(oy, 1), ey = pr_end_y(f16);
        for (j = 2; j < 24; j += 2)
            cv_blend(ox + (234 - ox) * j / 24, oy + (ey - oy) * j / 24, C_GILT, 14u);
        g_bead(232, ey);
    }
    cv_text(10, 146, &FONT_XS, "OUT", C_SAND);
    for (k = 0; k < 2; k++) {
        int32_t yy = 144 + k * 10;
        cv_text(38, yy - 2, &FONT_XS, k ? "R" : "L", k ? C_PLAT : C_GOLD);
        for (x = 0; x < 180; x += 5) {
            uint16_t color = x < meter[k] ? (x > 163 ? C_GILT : k ? C_PLAT : C_GOLD) : C_DIM;
            cv_rect(50 + x, yy, 4, 3, color);
        }
    }
}
/* GLIDE NOISE: above, the glides: a note's pitch on its way up to the next (the line over it), over 5 ms .. 5 s on a
 * log scale (times above each landing), OSC1's gold, OSC2's sand, each with a gilt point where it lands (within
 * 5 %); OFF a jump at the start. Below, NOISE: the hiss, as tall and as bright as its level in the voice, flat at 0;
 * WHITE a dense flicker, PINK a line that wanders, its slow swings the larger (-3 dB an octave) */
static int32_t noise_layer(int32_t x, int32_t span, uint32_t seed)   /* a value every span px, joined straight */
{
    uint32_t i = (uint32_t)(x / span);
    int32_t a = (int32_t)(hash32(i * 2654435761u ^ seed) & 255u) - 128, b = (int32_t)(hash32((i + 1u) * 2654435761u ^ seed) & 255u) - 128;
    return a + (b - a) * (x % span) / span;
}
static void edit_label(int32_t x, int32_t y, const char *s, uint16_t color)
{
    int32_t half = text_w(&FONT_XS, s) / 2;
    cv_text(clampi(x, half + 4, 236 - half) - half, y, &FONT_XS, s, color);
}
static void stage_glide(void)
{
    const uint8_t *pv = cv_live.v;
    uint32_t ln = pv[CP_NOISE] * pv[CP_NOISE] >> 7, o, seed = (fm1_ms / 60u) * 40503u;
    int32_t x, y, px = 0, py = 0, mid = 136, hgt = (int32_t)ln * 22 / 127;
    uint16_t nc = mix565(C_BRONZE, C_PLAT, 4u + ln * 12u / 127u);
    int32_t mark[2], top, bot = 88;
    uint32_t same = pv[CP_GLIDE] == pv[CP_GLIDE2], stagger;
    mark[0] = G_X0 + pv[CP_GLIDE] * 5143 / 3081;
    mark[1] = G_X0 + pv[CP_GLIDE2] * 5143 / 3081;
    stagger = !same && mark[0] - mark[1] < 44 && mark[1] - mark[0] < 44;
    top = stagger ? 48 : 38;
    g_grid_h(G_X0, G_W, top);
    cv_rect(G_X0, bot, G_W + 1, 1, C_DIM);
    for (o = same ? 1u : 2u; o-- > 0;) {
        uint32_t gl = pv[o ? CP_GLIDE2 : CP_GLIDE], T = GLIDE_US(gl);
        uint16_t color = o ? C_PLAT : C_GOLD;
        char label[12];
        if (gl) put_time(label, T); else put(label, "OFF");
        edit_label(mark[o], 24 + (o && stagger ? 10 : 0), label, o ? C_PLAT : C_GILT);
        if (!gl) {
            cv_rect(G_X0, top, 2, bot - top + 1, color);
            continue;
        }
        for (x = 0; x <= G_W; x++) {
            uint32_t t = exp_us(5000u, (uint32_t)x * 3081u), r8 = t * 768u / T;
            int32_t e = r8 >= 2800u ? 0 : (int32_t)exp2_neg(r8 * 369u);
            y = bot - (32767 - e) * (bot - top) / 32767;
            if (x) {
                if (o) cv_line_aa(G_X0 + px, py, G_X0 + x, y, color);
                else g_line(G_X0 + px, py, G_X0 + x, y, color);
            }
            px = x; py = y;
            if (G_X0 + x >= mark[o]) break;
        }
    }
    for (o = 0; o < (same ? 1u : 2u); o++) g_bead(mark[o], top + (bot - top) / 20);
    edit_label(120, 99, pv[CP_NOISE_TYPE] == CNZ_PINK ? "PINK NOISE" : "WHITE NOISE", C_SAND);
    if (!ln) { g_axis(mid); return; }
    if (pv[CP_NOISE_TYPE] == CNZ_PINK) {
        for (x = 0; x <= G_W; x += 2) {
            int32_t v = (noise_layer(x, 48, seed) * 4 + noise_layer(x, 12, seed ^ 0x5bd1e995u) * 2 + noise_layer(x, 3, seed ^ 0x1b873593u)) / 5;
            y = mid - clampi(v * 3 / 2, -128, 127) * hgt / 128;
            if (x) g_line(G_X0 + px, py, G_X0 + x, y, nc);
            px = x; py = y;
        }
        return;
    }
    /* WHITE noise: crisp continuous AA waveform instead of harsh barcode bars */
    for (x = 0; x <= G_W; x += 2) {
        uint32_t h = hash32((uint32_t)x * 2654435761u ^ seed);
        int32_t a = (int32_t)(h & 255u) - 128;
        y = mid - a * hgt / 128;
        if (x) cv_line_aa(G_X0 + px, py, G_X0 + x, y, nc);
        px = x; py = y;
    }
}
/* OSCILLATORS: two lanes on a common time scale, with the assigned keys and footage. While a note sounds the waves
 * run to the left as on a scope, slowed down in proportion (C4 a period a second, an octave up twice as fast, at most
 * four), and the line at the right edge is now. The real phase cannot be shown: the oscillator turns hundreds of
 * times between two frames. What is real is how the two stand to each other on one note: the faster lane is moved by
 * its true phase against the slower one, so DETUNE and VINTAGE drift it. */
#define OSC_C4_INC_Q12 (pitch_inc(60 * 256) >> 12)
static void stage_osc(void)
{
    const uint8_t *pv = cv_live.v;
    static const char *const note_name[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    static uint32_t vph, last_ms;               /* the slowed phase of the lower oscillator; the last frame's time */
    uint32_t live = cv_ui_n, o, ph1 = cv.o1.ph, ph2 = cv.o2.ph, off[2];
    uint32_t inc[2] = {cv.inc1, cv.inc2}, pw[2] = {cv.pw1, cv.pw2}, step[2], cl[2], sync_ratio = 0, base;
    uint32_t dt = fm1_ms - last_ms;
    last_ms = fm1_ms;
    if (dt > 200u) dt = 200u;                   /* (back on this page: no leap) */
    if (!live || !inc[0] || !inc[1]) {
        inc[0] = pitch_inc((60 + CV_FOOT_SEMI[pv[CP_O1_FOOT] & 3u]) * 256);
        inc[1] = pitch_inc((60 + CV_FOOT_SEMI[pv[CP_O2_FOOT] & 3u]) * 256 + ((int32_t)pv[CP_O2_FINE] - 64) * 2);
        pw[0] = ((uint32_t)pv[CP_O1_PW] << 25) + (1u << 24);
        pw[1] = ((uint32_t)pv[CP_O2_PW] << 25) + (1u << 24);
    }
    base = (inc[0] < inc[1] ? inc[0] : inc[1]) >> 10;
    if (!base) base = 1u;
    for (o = 0; o < 2; o++) {
        cl[o] = (uint32_t)clampi((int32_t)((inc[o] >> 2) / base), 256, 2048);   /* (the speed against the lower, Q8) */
        step[o] = cl[o] * (40518559u >> 8);
    }
    if (pv[CP_SYNC]) sync_ratio = (uint32_t)clampi((int32_t)((inc[1] >> 2) / ((inc[0] >> 10) | 1u)), 1, 2048);
    if (live) {                                 /* (the lower one's turns a second, Q8: C4 1.0, at most 4.0; 2^32 / 1000
                                                 * / 256 = 16777 a millisecond; 32-bit: no 64-bit division on the chip) */
        uint32_t r8 = ((base << 10) >> 4) / (OSC_C4_INC_Q12 | 1u);
        vph += (r8 > 1024u ? 1024u : r8) * dt * 16777u;
    }
    for (o = 0; o < 2; o++) off[o] = (uint32_t)(((uint64_t)vph * cl[o]) >> 8);
    if (live && !sync_ratio && cv_ui_note[0] == cv_ui_note[1]) {   /* one note: the faster lane at its true phase */
        uint32_t f1 = pv[CP_O1_FOOT] & 3u, f2 = pv[CP_O2_FOOT] & 3u;
        if (f1 > f2) off[0] += ph1 - (ph2 << (f1 - f2));
        else off[1] += ph2 - (ph1 << (f2 - f1));
    }
    for (o = 0; o < 2; o++) {
        const int32_t x0 = 14, width = 212, mid = o ? 128 : 62;
        uint32_t wave = pv[o ? CP_O2_WAVE : CP_O1_WAVE], foot = pv[o ? CP_O2_FOOT : CP_O1_FOOT] & 3u;
        int32_t level = o ? cv_lvl2(pv[CP_MIX]) : cv_lvl1(pv[CP_MIX]);
        int32_t div = wave == CW_SAW || wave >= CW_SINE ? 32768 : wave == CW_PLS ? 65536 : 98304;
        uint16_t line = wave ? mix565(C_BRONZE, o ? C_PLAT : C_GOLD, 4u + (uint32_t)level * 12u / CV_LVL) : C_BRONZE;
        char label[15];
        char *end = put(label, o ? "OSC2" : "OSC1");
        int32_t x, last = mid;
        if (live && wave) {
            uint32_t note = cv_ui_note[o];
            end = put(put(end, "  "), note_name[note % 12u]);
            if (note < 12u) end = put(end, "-");
            put_u(end, note < 12u ? 1u : note / 12u - 1u);
        }
        cv_text(x0, mid - 34, &FONT_XS, label, wave ? C_GILT : C_BRONZE);
        cv_text(226 - text_w(&FONT_XS, FOOT_NAME[foot]), mid - 34, &FONT_XS, FOOT_NAME[foot], line);
        for (x = 0; x <= width; x += width / 4)
            for (int32_t gy = mid - 22; gy <= mid + 22; gy += 4) cv_blend(x0 + x, gy, C_DIM, 10u);
        g_grid_h(x0, width, mid);
        for (x = 0; x <= width; x++) {
            uint32_t ph = (uint32_t)x * step[o] + off[o];
            if (o && sync_ratio) ph = (uint32_t)(((uint64_t)((uint32_t)x * step[0] + off[0]) * sync_ratio) >> 8);
            int32_t y = wave ? clampi(mid - osc_naive(ph, pw[o], wave) * 21 / div, mid - 22, mid + 22) : mid;
            if (y < mid - 1) cv_vfill(x0 + x, y + 1, mid, line, 3u);
            if (x) {
                if (o) cv_line_aa(x0 + x - 1, last, x0 + x, y, line);
                else g_line(x0 + x - 1, last, x0 + x, y, line);
            }
            last = y;
        }
        if (live && wave && level) {
            cv_rect(x0 + width, mid - 22, 1, 45, mix565(C_GROUND, line, 9u));
            disc(x0 + width, last, 3, C_GILT, line);
        }
    }
}
/* SUB FEEDBACK: Astrolabe gravity well with depth-graded perspective sheet, AA spiral arms, and bracketed TRIG */
static void well_xy(int32_t sub, int32_t beat, uint32_t t, int32_t x, int32_t z, int32_t *sx, int32_t *sy)
{
    int32_t r2 = x * x + z * z, r = isqrt_s(r2), d = sub * (48 + beat) * 900 / (127 * (900 + r2));
    d += sn((uint32_t)r * 71582788u - t * 2u, 4) * sub * r / (127 * (r + 30));
    *sx = 120 + x * (300 + z) / 300;
    *sy = 88 + z * 2 / 3 + d;
}
static void stage_subfb(void)
{
    int32_t sub = cv_live.v[CP_SUB] ? cv_live.v[CP_SUB] + 4 : 0, fb = (int32_t)cv_live.v[CP_FEEDBACK] - 64;
    int32_t afb = fb < 0 ? -fb : fb, live = !cv_quiet(), osc1 = cv_live.v[CP_O1_WAVE] != CW_OFF;
    uint32_t t = fm1_ms * 858993u, i, pass;
    int32_t beat = live ? sn(t * 2u, 9) : sn(t, 4), a, b, k, x0 = 0, y0 = 0, x, y, cx, cy;
    int32_t arms = afb ? 2 + afb / 16 : 0, reach = 26 + afb * 62 / 64;
    uint16_t arm_hi = fb < 0 ? C_PLAT : C_GOLD;
    for (i = 0; i < 36; i++) {
        uint32_t h = hash32(i + 9);
        cv_blend((int32_t)(h % 240u), 20 + (int32_t)((h >> 8) % 22u), h >> 30 ? C_BRONZE : C_SAND, 10u);
    }
    for (pass = 0; pass < 2; pass++)
        for (a = pass ? -140 : -84; a <= (pass ? 140 : 120); a += pass ? 14 : 12)
            for (b = pass ? -84 : -140; b <= (pass ? 120 : 140); b += pass ? 6 : 7) {
                int32_t near = a * a + b * b < 45 * 45, z = pass ? b : a;
                well_xy(sub, beat, t, pass ? a : b, z, &x, &y);
                if (b > (pass ? -84 : -140)) {
                    uint32_t op = (uint32_t)clampi(z / 22 + (near ? 10 : 7), 3, 14);
                    cv_line_aa_a(x0, y0, x, y, near && osc1 ? C_GOLD : C_DIM, op);
                }
                x0 = x; y0 = y;
            }
    well_xy(sub, beat, t, 0, 0, &cx, &cy);
    cy -= 9;
    for (pass = 0; pass < 2; pass++) {
        for (k = 0; k < arms; k++)
            for (i = 0; i <= 72; i++) {
                int32_t r = 13 + (reach - 13) * (int32_t)i / 72, z;
                uint32_t twist = i * (32000000u + (uint32_t)afb * 400000u);
                uint32_t an = (uint32_t)k * (0xFFFFFFFFu / (uint32_t)arms) + (fb < 0 ? twist - t * 2u : t * 2u - twist);
                z = sn(an, r);
                well_xy(sub, beat, t, cs(an, r), z, &x, &y);
                y -= 5;
                if (i && (z >= 0) == (int32_t)pass) {
                    uint16_t c = live && (i + (t >> 25) + (uint32_t)k * 9u) % 24u < 6u ? C_GILT : mix565(C_BRONZE, arm_hi, 16u - 14u * i / 72u);
                    if (i < 40) cv_line_w(x0, y0, x, y, c);
                    else cv_line_aa(x0, y0, x, y, c);
                }
                x0 = x; y0 = y;
            }
        if (!pass) {
            for (i = 0; i < 24 && afb; i++) {
                uint32_t an = i * 178956970u;
                int32_t l = 14 + afb * 7 / 64 + (int32_t)(hash32(i + (live ? fm1_ms / 100u : 0u)) & 3u);
                cv_line_aa(cx + cs(an, 11), cy + sn(an, 11), cx + cs(an, l), cy + sn(an, l), arm_hi);
            }
            disc(cx, cy, 11, C_GILT, C_GOLD);
            cv_ring_aa(cx, cy, 11, C_GILT, 12u);
        }
    }
    {
        static const uint8_t H[10] = {0, 16, 12, 9, 8, 7, 7, 7, 7, 7};
        uint32_t trig = cv_live.v[CP_ENV_TRIG];
        cv_fade_rect(180, 23, 48, 28, 12u);
        g_brackets(180, 23, 48, 28);
        if (trig == CT_FILT) {
            for (i = 0; i < 20; i++) {
                x = 185 + 2 * (int32_t)i;
                y = 43 - (i < 10 ? H[i] / 2 : 3);
                if (i) cv_line_aa(x0, y0, x, y, C_BRONZE);
                x0 = x; y0 = y;
            }
        }
        for (i = 0; i < 20; i++) {
            x = 185 + 2 * (int32_t)i;
            y = 43 - (i < 10 ? H[i] : trig && i > 10 ? H[i - 10] : 7);
            if (i) cv_line_aa(x0, y0, x, y, live ? C_GILT : C_GOLD);
            x0 = x; y0 = y;
        }
        cv_rect(185, 46, 2, 3, C_SAND); cv_rect(205, 46, 2, 3, C_SAND);
    }
    if (!osc1) cv_text(12, 26, &FONT_XS, "SUB: OSC1 OFF", C_SAND);
    else if (sub && cv_ui_n) {
        char hz[16];
        uint32_t hz100 = (uint32_t)(((uint64_t)(cv.inc1 >> 1) * 4410000u + 0x80000000u) >> 32);
        put_hz(hz, hz100 + (hz100 >= 10000u ? 50u : hz100 >= 1000u ? 5u : 0u));
        cv_text(12, 26, &FONT_XS, hz, C_SAND);
    }
}

/* HARMONICS: slow scope — INPUT (platinum) vs OUTPUT (gold) with soft translucent delta shading */
static void stage_harm(void)
{
    const uint8_t *pv = cv_live.v;
    int32_t dr = pv[CP_DRIVE], g = 4096 + dr * dr * 15 * 4096 / 16129, x, prev_in = 0, prev_out = 0, sy = pv[CP_SYNC], ff = pv[CP_FFM];
    int32_t beta = cv.beta, tb = cv.tb, comp = cv.comp, ad = (int32_t)pv[CP_O2_FINE] - 64, M = 98;
    int32_t oct = (int32_t)(pv[CP_O2_FOOT] & 3u) - (int32_t)(pv[CP_O1_FOOT] & 3u);
    uint32_t run = fm1_ms * 1073742u, shake = fm1_ms * 7516192u;
    static uint32_t slip, last_ms;
    uint32_t dt = fm1_ms - last_ms;
    last_ms = fm1_ms;
    slip += (dt > 200u ? 50u : dt) * (uint32_t)(ad * 127 * 185);
    g_grid_h(G_X0, G_W, M);
    edit_label(44, 25, "INPUT", C_PLAT);
    edit_label(190, 25, "OUTPUT", C_GOLD);
    for (x = 0; x <= G_W; x++) {
        uint32_t ph1 = (uint32_t)x * 40518559u - run, ph2 = (oct >= 0 ? ph1 << oct : ph1 >> -oct) + (sy ? 0u : slip);
        int32_t sm = (sine(ph1) + sine(ph2)) / 2 * 47 / 100;
        int32_t u = (sm * (g >> 4)) >> 8;
        int32_t o = ((softclip(u + beta) - tb) * comp) >> 12;
        int32_t in = M - sm * 52 / 32768, out, col = G_X0 + x;
        if (ff) o += sine((uint32_t)x * 429496730u + shake) / 32 * ff / 127 * (o < 0 ? -o : o) / 12288;
        out = clampi(M - o * 52 / 32768, 40, 156);
        if (in != out) {
            int32_t y0 = in < out ? in : out, y1 = in < out ? out : in;
            for (int32_t yy = y0 + 1; yy < y1; yy++) cv_blend(col, yy, C_GOLD, 3u);
        }
        if (x) {
            cv_line_aa(col - 1, prev_in, col, in, C_PLAT);
            g_line(col - 1, prev_out, col, out, C_GOLD);
        }
        prev_in = in; prev_out = out;
    }
}
/* CHARACTER: four Astrolabe quadrants with engraved corner brackets, smooth AA curves, platinum 2nd channel */
static int32_t ftype_db(uint32_t t, int32_t d, int32_t pk)
{
    int32_t ad = d < 0 ? -d : d;
    if (t == CF_HP12) return (d < 0 ? 12 * d / 10 : 0) + pk * 100 / (100 + d * d);
    if (t == CF_BP12) return -12 * ad / 10 + pk * 100 / (100 + d * d);
    if (t == CF_NOTCH) return -(20 - pk / 2) * 80 / (80 + d * d);
    if (t == CF_DIODE) return (d > 0 ? -18 * d / 10 : 0) + (pk + 5) * 100 / (80 + d * d);
    return (d > 0 ? -(t == CF_LP12 ? 12 : 24) * d / 10 : 0) + pk * 100 / (100 + d * d);
}
static void stage_char(void)
{
    const uint8_t *pv = cv_live.v;
    uint32_t type = pv[CP_FTYPE] <= CF_DIODE ? pv[CP_FTYPE] : 0u, t = fm1_ms * 4294967u, i;
    int32_t pk = pv[CP_RESO] * 14 / 127, co = ((int32_t)pv[CP_CUTOFF] - 64) * 26 / 64;
    int32_t ad = (int32_t)pv[CP_O2_FINE] - 64, vint = pv[CP_VINTAGE];
    int32_t xq = pv[CP_XMOD] * pv[CP_XMOD] >> 7, x, y, px = 0, py = 0, k;
    char cents[12];
    put(put_i(cents, ad * 200 / 256), " CT");
    g_brackets(10, 24, 106, 64);
    g_brackets(124, 24, 106, 64);
    g_brackets(10, 94, 106, 64);
    g_brackets(124, 94, 106, 64);
    cv_text(15, 27, &FONT_XS, FTYPE_NAME[type], C_SAND);
    cv_text(129, 27, &FONT_XS, "X-MOD", C_SAND);
    cv_text(15, 97, &FONT_XS, "VINTAGE", C_SAND);
    cv_text(129, 97, &FONT_XS, cents, C_SAND);
    /* Q0: Filter response with smooth gradient fill */
    for (x = 18; x <= 108; x++) {
        int32_t d = x - 63 - co, db = ftype_db(type, d, pk);
        y = clampi(58 - db, 38, 80);
        cv_vfill(x, y + 1, 82, C_GOLD, 4u);
        if (x > 18) g_line(x - 1, py, x, y, C_GOLD);
        py = y;
    }
    /* Q1: X-MOD Lissajous */
    for (i = 0; i <= 180u; i++) {
        uint32_t ph = i * 23860929u;            /* 2^32 / 180 */
        uint32_t bend = (uint32_t)(sine(ph) * xq) * 662u;
        x = 177 + sine(ph + fm1_ms * 170900u) * 38 / 32767;
        y = 60 - sine(ph * 2u + bend) * 19 / 32767;
        if (i) cv_line_aa(px, py, x, y, C_GILT);
        px = x; py = y;
    }
    /* Q2: VINTAGE drift */
    g_grid_h(18, 90, 132);
    for (x = 0; x <= 90; x += 2) {
        uint32_t u = (uint32_t)x * 65000000u + t;
        int32_t drift = sine(u) * 3 / 5 + sine(u * 3u + 0x28000000u) * 2 / 5;
        y = 132 - vint * 18 * drift / (127 * 32767);
        if (x) g_line(18 + px, py, 18 + x, y, C_GOLD);
        px = x; py = y;
    }
    /* Q3: DETUNE dual waves (OSC1 gold, OSC2 platinum) */
    g_grid_h(132, 90, 132);
    for (k = ad != 0; k >= 0; k--) {
        for (x = 0; x <= 90; x += 2) {
            uint32_t u = (uint32_t)x * 47721859u - t;
            if (k) u += (uint32_t)(x * ad * 92000) + (fm1_ms * 67109u) * (uint32_t)ad;
            y = 132 - sine(u) * 18 / 32767;
            if (x) {
                if (k) cv_line_aa(132 + px, py, 132 + x, y, C_PLAT);
                else g_line(132 + px, py, 132 + x, y, C_GOLD);
            }
            px = x; py = y;
        }
    }
}

/* ---- the stage's top line (the strip's title line moved here, the author: the strip's 72 px are the knobs'): the
 * page's name in the middle, the MIDI source left, an external clock right; a message (say) stands for the name 1.5 s.
 * On HOME only the message, over the sound's name, and the SELECT moons below it, always */
static char msg[24];                            /* (main loop) a message at the top for 1.5 s, msg_t: since */
static uint32_t msg_t;
static uint8_t msg_revision;
static void say(const char *a, uint32_t i)      /* "SAVED 07 HeliOS" and so on, 1.5 s */
{
    char *p = put(msg, a);
    if (i < NPRE) { *p++ = ' '; put_pre(p, i); }
    msg_t = fm1_ms | 1u;
    msg_revision++;
#if defined(DINGHY_HOST) && !defined(DINGHY_WEB)
    printf("%6u ms  %s: preset %u cutoff %u glide2 %u\n", fm1_ms, msg, set.preset + 1u, cv_live.v[CP_CUTOFF], cv_live.v[CP_GLIDE2]);   /* (presets_check.py) */
#endif
}
static void top_diamond(int32_t cx, int32_t cy, uint16_t c)   /* tiny engraved 5x5 diamond */
{
    cv_pset(cx, cy - 2, c);
    cv_rect(cx - 1, cy - 1, 3, 1, c);
    cv_rect(cx - 2, cy, 5, 1, c);
    cv_rect(cx - 1, cy + 1, 3, 1, c);
    cv_pset(cx, cy + 2, c);
}
static void top_rule(void)                      /* Astrolabe hairline header rule with end-ticks */
{
    cv_rect(8, 17, 224, 1, C_DIM);
    cv_rect(8, 16, 1, 3, C_BRONZE);
    cv_rect(231, 16, 1, 3, C_BRONZE);
}
static void top_band(const char *t, uint16_t c)   /* the top line cleared, t in the middle */
{
    cv_rect(0, 0, 240, 18, C_GROUND);
    cv_text(120 - text_w(&FONT_M, t) / 2, 4, &FONT_M, t, c);
    top_rule();
}
static void top_line(uint32_t page)
{
    if (msg_t) { top_band(msg, C_GILT); return; }
    cv_rect(0, 0, 240, 18, C_GROUND);
    if (MODE_PAGE(page)) {                      /* the mode's pages as engraved diamonds after the name */
        uint32_t f = mode_first(page), n = mode_last(page) - f + 1u, i;
        int32_t w = text_w(&FONT_M, PAGE_NAME[page]), x = 120 - (w + 6 + 7 * (int32_t)n) / 2;
        cv_text(x, 4, &FONT_M, PAGE_NAME[page], C_GOLD);
        for (i = 0; i < n; i++)
            top_diamond(x + w + 8 + 7 * (int32_t)i, 8, f + i == page ? C_GILT : C_BRONZE);
    } else {
        cv_text(120 - text_w(&FONT_M, PAGE_NAME[page]) / 2, 4, &FONT_M, PAGE_NAME[page], C_GOLD);
    }
    if (midi_src) cv_text(8, 5, &FONT_XS, midi_src == 2u ? "TRS" : "USB", C_SAND);
    if (clk_ext()) cv_text(232 - text_w(&FONT_XS, "SYNC"), 5, &FONT_XS, "SYNC", C_SAND);
    top_rule();
}
static void moon_phase(int32_t cx, int32_t cy, uint32_t ph, uint32_t on)   /* crisp r=5 lunar phase */
{
    const int32_t r = 5;
    int32_t dy, k = cs(ph, 256);                /* (the terminator: 256 at new, -256 at full) */
    uint16_t lit = on ? C_GILT : gold_lut(6);
    disc(cx, cy, r, C_GROUND, C_GROUND);
    for (dy = -r + 1; dy <= r - 1; dy++) {
        int32_t w = (int32_t)(isqrt32((uint32_t)(r * r - dy * dy) << 8) >> 4), x0, x1;
        if (ph < 0x80000000u) { x0 = w * k / 256; x1 = w; }   /* waxing: lit on the right */
        else { x0 = -w; x1 = -w * k / 256; }    /* waning: on the left */
        if (x1 > x0) cv_rect(cx + x0, cy + dy, x1 - x0 + 1, 1, lit);
    }
    cv_ring_aa(cx, cy, r, on ? C_GILT : C_BRONZE, on ? 16u : 11u);
}
static void home_moons(void)                    /* HOME's quick panel as lunar phases over a soft darkened band */
{
    uint32_t i;
    cv_fade_rect(QR_X - 10, QR_Y - 7, QR_DX * ((int32_t)NQUICK - 1) + 21, 15, 11u);
    for (i = 0; i < NQUICK; i++) moon_phase(QR_X + QR_DX * (int32_t)i, QR_Y, 0x80000000u + i * (0xFFFFFFFFu / NQUICK), i == home_q);
}

/* ---- a horological knob and brass choice cells (Astrolabe style) */
#define KNOB_SWEEP 0xC0000000u                  /* 270 degrees, from 7:30 round to 4:30 */
static void knob_draw(int32_t cx, int32_t cy, int32_t r, uint32_t at, uint32_t top, uint32_t bip, uint32_t off)
{                                               /* horological bezel: 3 calibration ticks, smooth AA track arc,
                                                 * dark enamel dial with brass rim, uniform AA pointer & pivot */
    uint32_t tv = (top ? (KNOB_SWEEP / top) * (at < top ? at : top) : 0u), t0 = bip ? KNOB_SWEEP / 2u : 0u;
    uint32_t lo = tv < t0 ? tv : t0, hi = tv < t0 ? t0 : tv, ph;
    static const uint32_t TICKS[3] = {0xA0000000u, 0u, 0x60000000u};   /* 7:30, 12:00, 4:30 */
    uint32_t k;
    for (k = 0; k < 3u; k++) {
        uint32_t a = TICKS[k];
        cv_line_aa(cx + sn(a, r + 2), cy - cs(a, r + 2), cx + sn(a, r + 4), cy - cs(a, r + 4), off ? C_DIM : C_BRONZE);
    }
    cv_arc_aa(cx, cy, r, 0xA0000000u, KNOB_SWEEP, 48u, off ? gold_lut(2) : C_DIM, 1u, 16u);
    if (!off && hi > lo) {
        uint32_t segs = (hi - lo) / (KNOB_SWEEP / 48u) + 2u;
        cv_arc_aa(cx, cy, r, 0xA0000000u + lo, hi - lo, segs, C_GOLD, 1u, 16u);
    }
    disc(cx, cy, r - 4, RGB(28, 22, 14), C_GROUND);
    cv_ring_aa(cx, cy, r - 4, off ? C_DIM : C_BRONZE, 16u);
    ph = 0xA0000000u + tv;
    if (off) cv_line_aa(cx + sn(ph, 2), cy - cs(ph, 2), cx + sn(ph, r - 5), cy - cs(ph, r - 5), C_BRONZE);
    else cv_line_w(cx + sn(ph, 2), cy - cs(ph, 2), cx + sn(ph, r - 5), cy - cs(ph, r - 5), C_GILT);
    disc(cx, cy, 1, off ? C_DIM : C_BRONZE, off ? C_DIM : C_BRONZE);
}
static void cells_draw(int32_t x0, int32_t w, int32_t cy, int32_t h, uint32_t at, uint32_t n)   /* n brass plates */
{
    int32_t gap = n > 6u ? 2 : 3, cw = (w - gap * ((int32_t)n - 1)) / (int32_t)n, x, i, y = cy - h / 2;
    if (cw < 3) cw = 3;
    x = x0 + (w - (cw * (int32_t)n + gap * ((int32_t)n - 1))) / 2;
    for (i = 0; i < (int32_t)n; i++) {
        int32_t px = x + i * (cw + gap);
        if ((uint32_t)i == at) {
            cv_rect(px, y, cw, h, C_GOLD);
            cv_rect(px, y, cw, 2, C_GILT);
        } else {
            cv_rect(px, y, cw, h, C_PANEL);
            cv_rect(px, y, cw, 1, C_DIM);
            cv_rect(px, y + h - 1, cw, 1, C_DIM);
            cv_rect(px, y, 1, h, C_DIM);
            cv_rect(px + cw - 1, y, 1, h, C_DIM);
        }
    }
}

/* ---- the settings (GLO's GLOBAL, BACKLIGHT, OUTPUT, and SCALE GUIDE) in Astrolabe style */
#define SET_Y0 32                               /* the first row */
#define SET_ROW 36                              /* a row's height */
static void set_tab(int32_t x, int32_t w, const char *t, uint32_t on)
{
    if (on) {
        cv_rect(x, 4, w, 21, gold_lut(2));
        cv_rect(x, 4, w, 2, C_GOLD);
        cv_rect(x, 4, 1, 21, C_BRONZE);
        cv_rect(x + w - 1, 4, 1, 21, C_BRONZE);
    } else {
        cv_rect(x, 6, w, 1, C_DIM);
        cv_rect(x, 6, 1, 19, C_DIM);
        cv_rect(x + w - 1, 6, 1, 19, C_DIM);
    }
    cv_text(x + w / 2 - text_w(&FONT_XS, t) / 2, 11, &FONT_XS, t, on ? C_GILT : C_SAND);
}
static void set_tabs(const char *const *t, uint32_t n, uint32_t on)   /* n tabs side by side */
{
    int32_t w = n == 1u ? 148 : (224 - 4 * ((int32_t)n - 1)) / (int32_t)n, x = n == 1u ? 46 : 8;
    uint32_t i;
    cv_rect(8, 25, 224, 1, C_BRONZE);
    for (i = 0; i < n; i++, x += w + 4) set_tab(x, w, t[i], i == on);
}
/* GLO's tabs: GLOBAL, BACKLIGHT (the FM-1's), OUTPUT */
#if BOARD_SMK37
static const uint8_t GLO_TAB[] = {PG_GLO, PG_OUT};
#else
static const uint8_t GLO_TAB[] = {PG_GLO, PG_LIGHTS, PG_OUT};
#endif
#define NGLO_TAB (sizeof GLO_TAB)
static uint32_t glo_tab(uint32_t page)          /* the page's place in GLO_TAB (0: not there) */
{
    uint32_t i;
    for (i = 0; i < NGLO_TAB; i++) if (GLO_TAB[i] == page) return i;
    return 0;
}
static int32_t set_name(uint32_t k, const char *name, int32_t dy)   /* K n and the name; the row's top */
{
    char t[3] = {'K', (char)('1' + k), 0};
    int32_t y = SET_Y0 + (int32_t)k * SET_ROW;
    cv_text(10, y + dy + 1, &FONT_XS, t, C_BRONZE);
    cv_text(32, y + dy, &FONT_M, name, C_SAND);
    return y;
}
static void set_knob(uint32_t k, const char *name, uint32_t at, uint32_t top, const char *val)
{
    int32_t y = set_name(k, name, 12);
    knob_draw(144, y + 17, 12, at, top, 0u, 0u);
    cv_text(168, y + 12, &FONT_M, val, C_GILT);
}
static void set_two(uint32_t k, const char *name, const char *a, const char *b, uint32_t on_b)
{
    int32_t y = set_name(k, name, 12), i;
    for (i = 0; i < 2; i++) {
        const char *t = i ? b : a;
        uint32_t on = (uint32_t)i == on_b;
        int32_t x = 126 + i * 54;
        if (on) {
            cv_rect(x, y + 7, 50, 19, C_GOLD);
            cv_rect(x, y + 7, 50, 2, C_GILT);
        } else {
            cv_rect(x, y + 7, 50, 19, C_PANEL);
            cv_rect(x, y + 7, 50, 1, C_DIM); cv_rect(x, y + 25, 50, 1, C_DIM);
            cv_rect(x, y + 7, 1, 19, C_DIM); cv_rect(x + 49, y + 7, 1, 19, C_DIM);
        }
        cv_text(x + 25 - text_w(&FONT_XS, t) / 2, y + 13, &FONT_XS, t, on ? C_GROUND : C_SAND);
    }
}
static void set_cells(uint32_t k, const char *name, uint32_t at, uint32_t n, const char *val)
{
    int32_t y = set_name(k, name, 3);
    cv_text(230 - text_w(&FONT_M, val), y + 3, &FONT_M, val, C_GILT);
    cells_draw(32, 198, y + 24, 9, at, n);
}
static void settings_draw(uint32_t page, uint32_t cpu_show)
{
    static const char *const WHAT[4] = {"EVERY BUTTON AND KEY", "THE PAGE BUTTONS", "THE KEYS", "OCT AND THE LIVE ONES"};
    char s[32], *p;
    if (msg_t && page != PG_SCALE) cv_text(120 - text_w(&FONT_XS, msg) / 2, 224, &FONT_XS, msg, C_GILT);
    if (page == PG_SCALE) {                     /* the guide; an octave from C, the scale's keys gold (the root gilt) */
        static const uint8_t WHITE_PC[7] = {0, 2, 4, 5, 7, 9, 11}, BLACK_PC[5] = {1, 3, 6, 8, 10}, BLACK_AT[5] = {0, 1, 3, 4, 5};
        uint32_t i;
        set_tabs(&PAGE_NAME[PG_SCALE], 1u, 0u);
        set_two(0, "GUIDE", "OFF", "ON", set.scale != 0u);
        set_cells(1, "ROOT", set.root % 12u, 12u, ROOT_NAME[set.root % 12u]);
        set_cells(2, "MODE", set.mode % 11u, 11u, MODE_NAME[set.mode % 11u]);
        for (i = 0; i < 7u; i++) {
            uint32_t pc = WHITE_PC[i], on = in_scale(pc) && set.scale;
            uint16_t kc = on ? (pc == set.root ? C_GILT : C_GOLD) : gold_lut(3);
            cv_rect(36 + (int32_t)i * 24, 146, 22, 84, kc);
            if (on) cv_rect(36 + (int32_t)i * 24, 146, 22, 2, C_GILT);
        }
        for (i = 0; i < 5u; i++) {
            uint32_t pc = BLACK_PC[i], on = in_scale(pc) && set.scale;
            int32_t x = 36 + (int32_t)BLACK_AT[i] * 24 + 16;
            cv_rect(x - 1, 145, 16, 53, C_GROUND);
            cv_rect(x, 146, 14, 51, on ? (pc == set.root ? C_GILT : C_GOLD) : C_PANEL);
            if (!on) { cv_rect(x, 146, 14, 1, C_DIM); cv_rect(x, 196, 14, 1, C_DIM); cv_rect(x, 146, 1, 51, C_DIM); cv_rect(x + 13, 146, 1, 51, C_DIM); }
        }
        return;
    }
    {
        const char *t[NGLO_TAB];
        uint32_t i;
        for (i = 0; i < NGLO_TAB; i++) t[i] = PAGE_NAME[GLO_TAB[i]];
        set_tabs(t, NGLO_TAB, glo_tab(page));
    }
    if (page == PG_OUT) {                       /* MONO: one cable, from either side, carries it all */
        const char *t = set.out ? "BOTH SIDES PLAY THE SUM" : "LEFT AND RIGHT APART";
        set_two(0, "OUTPUT", "STEREO", "MONO", set.out != 0u);
        cv_text(120 - text_w(&FONT_XS, t) / 2, 122, &FONT_XS, t, C_GOLD);
        t = set.out ? "THE ROTARY ONE MIC, NO PANS" : "FOR ONE CABLE: MONO";
        cv_text(120 - text_w(&FONT_XS, t) / 2, 144, &FONT_XS, t, C_SAND);
        return;
    }
    if (page == PG_LIGHTS) {
        const char *t = set.bright ? WHAT[set.area & 3u] : "THE BACKLIGHT OFF";
        put(put_u(s, set.bright), "%");
        set_knob(0, "BRIGHT", set.bright, 100u, s);
        set_cells(1, "AREA", set.area & 3u, 4u, LIGHT_NAME[set.area & 3u]);
        cv_text(120 - text_w(&FONT_XS, t) / 2, 122, &FONT_XS, t, C_GOLD);
        t = "WHAT IS ON STAYS BRIGHT";
        cv_text(120 - text_w(&FONT_XS, t) / 2, 144, &FONT_XS, t, C_SAND);
        return;
    }
    if (set.ch) put_u(s, set.ch); else put(s, "OMNI");
    set_knob(0, "CHANNEL", set.ch, 16u, s);
    set_two(1, "SYNC", "AUTO", "INT", set.sync_int != 0u);
    put(put_u(s, set.tempo), " BPM");
    set_knob(2, "TEMPO", set.tempo - 40u, 200u, s);
    set_cells(3, "HOME", set.home, HOME_COUNT, HOME_NAME[set.home]);
    cv_rect(8, 182, 224, 1, C_DIM);
    cv_text(10, 192, &FONT_XS, "HELIOS v" APP_VER, C_SAND);
    p = put(s, "AUDIO ");
    p = put_u(p, cpu_show);
    put(p, " US");
    cv_text(230 - text_w(&FONT_XS, s), 192, &FONT_XS, s, cpu_show > 2900u ? RGB(255, 90, 60) : C_SAND);
    if (C1_OK()) put(put_u(put(s, "2ND CORE "), cv_c1_us), " US");   /* (the rotary and the hall's tank: c1_job) */
    else put(s, "ONE CORE");
    cv_text(230 - text_w(&FONT_XS, s), 206, &FONT_XS, s, C_BRONZE);
}

/* SEL held: the presets, the one PRESETS points at in the middle (gilt), the loaded one marked */
static uint32_t pick;                           /* (main loop) the preset SEL + PRESETS points at */
static void stage_presets(void)
{
    char s[20];
    int32_t k;
    cv_text(120 - text_w(&FONT_M, "PRESETS") / 2, 4, &FONT_M, "PRESETS", C_GOLD);
    top_rule();
    for (k = -3; k <= 3; k++) {                /* (seven rows: the strip below shows no knobs meanwhile) */
        int32_t i = (int32_t)pick + k, y = 90 + k * 19;
        if (i < 0 || i >= (int32_t)NPRE) continue;
        put_pre(s, (uint32_t)i);
        if (!k) {
            cv_rect(26, y - 4, 188, 17, gold_lut(2));
            cv_rect(26, y - 4, 188, 1, C_BRONZE);
            cv_rect(26, y + 12, 188, 1, C_BRONZE);
            top_diamond(32, y + 4, C_GILT);
            top_diamond(207, y + 4, C_GILT);
        }
        cv_text(120 - text_w(&FONT_M, s) / 2, y, &FONT_M, s, !k ? C_GILT : (uint32_t)i == set.preset ? C_GOLD : C_BRONZE);
        if ((uint32_t)i == set.preset && k) top_diamond(32, y + 4, C_GOLD);
    }
}

/* SAVE: the name large, the letter K1 points at underlined; where it goes */
static void stage_name(void)
{
    char s[NAME_LEN + 1u], t[24], *p;
    int32_t w, x0, x;
    uint32_t i;
    for (i = 0; i < NAME_LEN; i++) s[i] = cv_live.name[i] ? cv_live.name[i] : ' ';
    s[NAME_LEN] = 0;
    w = text_w(&FONT_S, s);
    x0 = 120 - w / 2;
    cv_rect(24, 46, 192, 36, C_PANEL);
    cv_rect(24, 46, 192, 1, C_DIM); cv_rect(24, 81, 192, 1, C_DIM);
    cv_rect(24, 46, 1, 36, C_DIM); cv_rect(215, 46, 1, 36, C_DIM);
    cv_text(x0, 54, &FONT_S, s, C_GILT);   /* (FONT_S keeps large mixed case) */
    s[name_pos] = 0;
    x = x0 + text_w(&FONT_S, s);
    s[0] = cv_live.name[name_pos] ? cv_live.name[name_pos] : ' ';
    s[1] = 0;
    cv_rect(x, 73, text_w(&FONT_S, s) > 4 ? text_w(&FONT_S, s) : 8, 2, C_GOLD);
    p = put(t, "INTO ");
    put_pre(p, name_to);
    cv_text(120 - text_w(&FONT_M, t) / 2, 106, &FONT_M, t, C_SAND);
    cv_text(120 - text_w(&FONT_XS, "HOLD SAVE TO STORE") / 2, 132, &FONT_XS, "HOLD SAVE TO STORE", C_BRONZE);
}

/* ARP: 16 steps on a beat-grouped Astrolabe grid with stems, gilt top-bevel active bar, and engraved reticle */
static void stage_arp(void)
{
    arp_t a;
    cn_stack_t h = cv_held;
    uint32_t i, vel, nt[16], lo = 127, hi = 0, cur = cv_arp.idx % 16u, live = h.n && cv_arp.on;
    int32_t dx = G_W / 16, w;
    char s[16];
    if (!h.n) { h.n = 3; h.note[0] = 60; h.note[1] = 64; h.note[2] = 67; h.vel[0] = h.vel[1] = h.vel[2] = 100; }
    memset(&a, 0, sizeof a);
    a.mode = set.arp_mode; a.oct = set.arp_oct; a.rnd = 1u;
    for (i = 0; i < 16u; i++) {
        a.idx = i;
        nt[i] = arp_pick(&a, &h, &vel);
        if (nt[i] < lo) lo = nt[i];
        if (nt[i] > hi) hi = nt[i];
    }
    for (i = 0; i < 16u; i += 4u)
        for (int32_t gy = 50; gy < G_B; gy += 4) cv_blend(G_X0 + (int32_t)i * dx, gy, C_DIM, 11u);
    g_axis(G_B);
    w = dx * (int32_t)set.arp_gate / 100;
    if (w < 3) w = 3;
    for (i = 0; i < 16u; i++) {
        int32_t x = G_X0 + (int32_t)i * dx;
        int32_t y = G_B - 10 - (hi > lo ? (int32_t)(nt[i] - lo) * 84 / (int32_t)(hi - lo) : 42);
        uint32_t on = live && i == cur;
        uint16_t c = !cv_arp.on ? C_DIM : !live ? gold_lut(7) : on ? C_GILT : C_GOLD;
        cv_rect(x + w / 2, y + 6, 1, G_B - (y + 6), on ? C_BRONZE : C_DIM);
        cv_rect(x + 1, y, w - 1, 6, c);
        if (on) { cv_rect(x + 1, y, w - 1, 2, C_GILT); g_bead(x + w / 2, y - 9); }
    }
    if (!cv_arp.on) {
        cv_text(120 - text_w(&FONT_XS, "OFF: PRESS ARP") / 2, 28, &FONT_XS, "OFF: PRESS ARP", C_SAND);
        return;
    }
    put(put(put_u(s, clock_bpm10() / 10u), " BPM  "), ARP_RATE_NAME[set.arp_rate % ARP_NRATE]);
    cv_text(120 - text_w(&FONT_XS, s) / 2, 28, &FONT_XS, s, C_SAND);
}

/* SEQ: 16 steps on a beat-grouped Astrolabe grid with stems, gilt cursor/reticle, and micro-font header */
static void stage_seq(void)
{
    uint32_t i, lo = 127, hi = 0, len = cv_seq.len, play = cv_seq.on, cur = play ? cv_seq.idx : seq_cur % SEQ_N;
    int32_t dx = G_W / (int32_t)SEQ_N, w, tr = play ? cv_seq.tr : 0;
    char s[40], *p;
    for (i = 0; i < SEQ_N; i++)
        if (cv_seq.lo[i] != SEQ_REST) {
            if (cv_seq.lo[i] < lo) lo = cv_seq.lo[i];
            if (cv_seq.hi[i] > hi) hi = cv_seq.hi[i];
        }
    for (i = 0; i < SEQ_N; i += 4u)
        for (int32_t gy = 52; gy < G_B; gy += 4) cv_blend(G_X0 + (int32_t)i * dx, gy, C_DIM, 11u);
    g_axis(G_B);
    w = dx * (int32_t)cv_seq.gate / 100;
    if (w < 3) w = 3;
    for (i = 0; i < SEQ_N; i++) {
        int32_t x = G_X0 + (int32_t)i * dx;
        uint32_t on = i == cur && (play ? cv_seq.running != 0u : 1u), k;
        uint16_t c = i >= len ? C_DIM : on ? C_GILT : C_GOLD;
        int32_t top = G_B - 10;
        for (k = 0; k < 2u && cv_seq.lo[i] != SEQ_REST; k++) {
            uint32_t nt = k ? cv_seq.hi[i] : cv_seq.lo[i];
            int32_t y = G_B - 10 - (hi > lo ? (int32_t)(nt - lo) * 82 / (int32_t)(hi - lo) : 41);
            if (k && nt == cv_seq.lo[i]) break;
            if (!k) cv_rect(x + w / 2, y + 6, 1, G_B - (y + 6), on ? C_BRONZE : C_DIM);
            cv_rect(x + 1, y, w - 1, 6, c);
            if (y < top) top = y;
        }
        if (on && play) g_bead(x + w / 2, top - 9);
        if (on && !play) {
            cv_rect(x + 1, G_B + 4, dx - 2, 2, C_GILT);
            top_diamond(x + dx / 2, G_B + 10, C_GILT);
        }
    }
    p = put(put(put_u(s, clock_bpm10() / 10u), " BPM  "), ARP_RATE_NAME[cv_seq.rate % ARP_NRATE]);
    if (tr) put_i(put(p, "  "), tr);
    if (!play) put(p, "  PLAY: START");
    cv_text(120 - text_w(&FONT_XS, s) / 2, 26, &FONT_XS, s, C_SAND);
    if (!play) cv_text(120 - text_w(&FONT_XS, "KEYS: STEP  REC: REST") / 2, 37, &FONT_XS, "KEYS: STEP  REC: REST", C_BRONZE);
}

static void draw_stage(uint32_t page, uint32_t foot_lit, uint32_t cpu_show, uint32_t browse)
{
    const uint8_t *pv = cv_live.v;
    ms_ana_on = page == PG_MAST && !browse;
    cv_begin(240, STAGE_H, C_GROUND);
    if (browse) {
        stage_presets();
        if (msg_t) top_band(msg, C_GILT);
        cv_blit_changed();
        return;
    }
    switch (page) {
    case PG_HOME: sun_frame(hold, set.home); stage_overlay(foot_lit); break;
    case PG_ECHO: stage_echo(); break;
    case PG_HALL: stage_hall(); break;
    case PG_MAST: stage_master(); break;
    case PG_FENV: case PG_DEPTH:
        stage_env(pv[CP_FA], pv[CP_FD], pv[CP_FS], pv[CP_AR], &cv.fe, (int32_t)pv[CP_FENV_AMT] - 64, 1u);
        if (page == PG_DEPTH) stage_depth();
        break;
    case PG_AENV: stage_env(pv[CP_AA], pv[CP_AD], pv[CP_AS], pv[CP_AR], &cv.ae, 0, 0u); break;
    case PG_CHAR: stage_char(); break;
    case PG_LFO: stage_lfo(); break;
    case PG_CHO: stage_cho(); break;
    case PG_PHS: stage_phs(); break;
    case PG_TREM: stage_trem(); break;
    case PG_ROT: stage_rot(); break;
    case PG_OSC: stage_osc(); break;
    case PG_GLIDE: stage_glide(); break;
    case PG_HARM: stage_harm(); break;
    case PG_SUBFB: stage_subfb(); break;
    case PG_NAME: stage_name(); break;
    case PG_ARP: stage_arp(); break;
    case PG_SEQ: stage_seq(); break;
    default: settings_draw(page, cpu_show);     /* (GLOBAL, BACKLIGHT, SCALE GUIDE) */
    }
    if (page == PG_HOME) {                      /* the moons always; a message over the sound's name */
        home_moons();
        if (home_q) {                           /* the quick panel's page, short, softly darkened over the moons */
            static const char *const QUICK_NAME[NQUICK] = {"", "AMP ENV", "FILTER ENV", "CHARACTER", "OSC", "ECHO", "HALL"};
            int32_t w = text_w(&FONT_XS, QUICK_NAME[home_q]);
            cv_fade_rect(118 - w / 2, MARK_Y + 6, w + 4, 11, 11u);
            cv_text(120 - w / 2, MARK_Y + 8, &FONT_XS, QUICK_NAME[home_q], C_GILT);
        }
        if (msg_t) top_band(msg, C_GILT);
    } else if (!GLO_PAGE(page)) top_line(page);
    cv_blit_changed();
}

/* the strip, 72 px: K1..K4, each its name, its knob (or its cells: a choice), its value */
static void draw_strip(uint32_t page, uint32_t browse, uint32_t cpu_show)
{
    static const char *const LAB[NPG][4] = {   /* (whole words, the author: a column is 58 px, 7 letters) */
        {"CUTOFF", "RESO", "ENV AMT", "PITCH"}, {"CHANNEL", "SYNC", "TEMPO", ""}, {"TIME", "REPEATS", "TONE", "MIX"},
        {"SIZE", "AIR", "", "MIX"}, {"FILTER", "DRIVE", "COMP", "MIX"}, {"ATK", "DEC", "SUS", "REL"}, {"ATK", "DEC", "SUS", "OSC2"},
        {"ENV AMT", "KEY TRK", BOARD_SMK37 ? "VEL CUT" : "", BOARD_SMK37 ? "VEL AMP" : ""},
        {"RATE", "SHAPE", "TARGET", "DEPTH"}, {"MODE 1", "MODE 2", "MODE 3", "MODE 4"},
        {"RATE", "TYPE", "SCRIPT", "AMOUNT"},
        {"RATE", "SHAPE", "HARMONIC", "DEPTH"}, {"SPEED", "BALANCE", "DRIVE", "AMOUNT"},
        {"WAVE 1", "WAVE 2", "WIDTH", "BLEND"}, {"FILTER", "X-MOD", "VINTAGE", "DETUNE"},
        {"GLIDE1", "GLIDE2", "COLOR", "NOISE"},
        {"DRIVE", "BIAS", "SYNC", "FILT FM"}, {"SUB", "FEEDBACK", "TRIG", ""}, {"BRIGHT", "AREA", "", ""}, {"GUIDE", "ROOT", "MODE", ""}, {"PLACE", "LETTER", "SLOT", ""},
        {"MODE", "RATE", "OCTAVES", "GATE"}, {"OUTPUT", "", "", ""}, {"TEMPO", "STEPS", "GATE", "RATE"}};
    char v[4][10];
    uint32_t at[4], top[4], k;
    cv_begin(240, 240 - STAGE_H, C_GROUND);
    if (browse) {                               /* SEL held: no knobs (room for presets), Astrolabe hint */
        cv_rect(8, 0, 224, 1, C_DIM);
        cv_text(120 - text_w(&FONT_XS, "HOME: CANCEL") / 2, 12, &FONT_XS, "HOME: CANCEL", C_SAND);
        cv_text(120 - text_w(&FONT_XS, "LET GO: LOAD") / 2, 31, &FONT_XS, "LET GO: LOAD", C_GILT);
        cv_text(120 - text_w(&FONT_XS, "SAVE: STORE HERE") / 2, 50, &FONT_XS, "SAVE: STORE HERE", C_SAND);
        cv_blit(0, STAGE_H);
        return;
    }
    if (GLO_PAGE(page)) {                       /* the settings' lower part (settings_draw: the whole screen) */
        cv_oy = -(int32_t)STAGE_H;
        settings_draw(page, cpu_show);
        cv_oy = 0;
        cv_blit(0, STAGE_H);
        return;
    }
    cv_rect(8, 0, 224, 1, C_DIM);               /* delicate horological strip rule + column hairlines */
    for (k = 1u; k < 4u; k++) cv_rect((int32_t)k * 60, 6, 1, 60, RGB(24, 18, 10));
    if (page == PG_NAME) {
        uint32_t c = name_ch(name_pos);
        put_u(v[0], name_pos + 1u); at[0] = name_pos; top[0] = NAME_LEN - 1u;
        v[1][0] = c ? NAME_CH[c] : '_'; v[1][1] = 0; at[1] = c; top[1] = sizeof NAME_CH - 2u;
        v[2][0] = (char)('0' + (name_to + 1u) / 10u); v[2][1] = (char)('0' + (name_to + 1u) % 10u); v[2][2] = 0;
        at[2] = name_to; top[2] = NPRE - 1u;
        v[3][0] = 0; at[3] = 0; top[3] = 127u;
    } else
        for (k = 0; k < 4u; k++) kval_text(v[k], page, k, &at[k], &top[k]);
    for (k = 0; k < 4u; k++) {
        int32_t x = 3 + (int32_t)k * 60, cx = x + 27;   /* 60 px columns */
        uint32_t thr = page == PG_HOME && k >= 2u && (cv_fx_throw || cv_trm_throw);   /* (REC held: its two, gilt) */
        uint32_t q = page == PG_NAME ? NCP : kparam(page, k);
        const char *lab = !thr ? LAB[kpage(page)][k] : cv_fx_throw ? (k == 2u ? "REPEATS" : "TIME") : (k == 2u ? "DEPTH" : "RATE");
        uint32_t off = page != PG_NAME && KP[kpage(page)][k] == KV_PW   /* (WIDTH/shape: dim only when both oscillators are off) */
                       && !cv_live.v[CP_O1_WAVE] && !cv_live.v[CP_O2_WAVE];
        if (!lab[0]) continue;                  /* (a knob with nothing on this page) */
        cv_text(cx - text_w(&FONT_XS, lab) / 2, 5, &FONT_XS, lab, thr ? C_GILT : off ? C_BRONZE : C_SAND);
        if (top[k] && top[k] <= 11u) cells_draw(x + 3, 48, 34, 10, at[k], top[k] + 1u);   /* (a choice: brass plates) */
        else knob_draw(cx, 34, 14, at[k], top[k], q == CP_O2_FINE || q == CP_FENV_AMT || q == KV_BEND || q == CP_ROT_BAL || q == CP_FEEDBACK || q == CP_FENV_O2, off);
        cv_text(cx - text_w(&FONT_M, v[k]) / 2, 56, &FONT_M, v[k], off ? C_BRONZE : C_GILT);
    }
    cv_blit(0, STAGE_H);
}

/* ---- the notes in, keys and MIDI: from the main loop, and from app_idle while the screen draws (idle_ok) */
static uint32_t idle_ok;

/* the panel's keys (the SMK-37's outer keys and pads too): from the main loop, and from app_idle while the screen's DMA
 * runs (a stage is ~54 ms of pixels at 12 MHz: a key read only between frames came that much late) */
static uint32_t prev;                           /* the keys as last read */
static uint8_t held[27];                        /* the note each key plays */
#if BOARD_SMK37
static const uint8_t WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};   /* white key -> key */
static uint8_t pad_note[16], ext_note[FM1_NKEY];
#endif
static void panel_notes(void)
{
    uint32_t k, keys = fm1_in.notes, down = keys & ~prev, up = prev & ~keys;   /* bit k: key k (0 = F3 .. 26 = G5) */
    uint32_t base = (uint32_t)((int32_t)KEY0 + 12 * (int8_t)set.oct);
#if BOARD_SMK37
    int32_t e;
#endif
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
#endif
}
static void app_idle(void)
{
    if (!idle_ok) return;
    panel_notes();
    midi_poll(1);
}

static void foot_step(uint32_t p, int32_t e)    /* a footage register up or down, 32' .. 4' */
{
    cv_live.v[p] = (uint8_t)clampi((int32_t)cv_live.v[p] + e, CFT_32, CFT_4);
}

/* the main loop's state between passes */
static uint32_t t_change, dirty, page, frame_t, full = 1, cpu_t, cpu_show, foot_t, oct_dn, oct_used;
static void set_dirty(void) { dirty = 1; t_change = fm1_ms; }
static uint32_t seq_clk, seq_rest_t, seq_back;  /* SEQ started our own transport; REC held on SEQ's page since; the
                                                 * page SEQ came from */
static void seq_go(void)                        /* the sequencer from step 1: our transport, or a master's */
{
    if (cv_arp.on) { cv_arp.on = 0; hold_assign(); }   /* (one voice: one of them plays it) */
    seq_rec = 0;                                /* (no entry while it plays) */
    seq_start(&cv_seq);
    if (!clk_ext()) { clock_start(); seq_clk = 1; }   /* (a master leads: its START runs it) */
}
static void seq_halt(void)
{
    cv_seq.on = 0;
    if (seq_clk) { clock_stop(); seq_clk = 0; }
}
static uint32_t sel_turned, sel_saved, sel_cancelled, save_t, save_again, browse, rec_set, fx_used;   /* SEL + PRESETS: turned, SAVE pressed; SAVE held
                                                 * since; pressed on its own page */
static uint8_t strip_drawn[22];                 /* what the strip shows now */
#if BOARD_SMK37
static smk_pw_t wheel;
#endif

static void pre_program(uint32_t n)
{
    if (pre_load(n)) return;                    /* (empty, or past the bank: nothing) */
    set.preset = (uint8_t)n;
    dirty = 1;
    t_change = fm1_ms;
    say("LOADED", n);
}

static void app_init(void)
{
#if BOARD_SMK37
    smk_pad_events = 1;                         /* the pads as events (smk_pad_take): they play here, lit while they sound */
#endif
    cv_init();
    set_load();
    bank_load();
    seq_load();
    if (pre_load(set.preset)) fac_patch(&cv_live, &FAC_INIT);   /* (empty: INIT, as when it was picked) */
#ifdef HELIOS_DRY
    cv_live.v[CP_DLY_MIX] = 0;                  /* (host tests: the voice without its echo and hall) */
    cv_live.v[CP_REV_MIX] = 0;
#endif
    midi_ch = set.ch;
    clk_tempo = set.tempo;
    clock_set_sync(set.sync_int);
    ms_filt = set.m_filt;
    ms_comp = set.m_comp;
    ms_drive = set.m_drive;
    ms_cmix = set.m_cmix;
}

#if defined(DINGHY_HOST) && !defined(DINGHY_WEB)
static void host_boot(void)                     /* the RAM's state gone, the flash's read again */
{
    kill();
    seq_halt(); seq_cur = 0;
    prev = 0; page = PG_HOME; dirty = 0; full = 1; browse = 0; msg_t = 0; save_t = 0; name_pos = 0;
    app_init();
    printf("%6u ms  boot: preset %u cutoff %u glide2 %u\n", fm1_ms, set.preset + 1u, cv_live.v[CP_CUTOFF], cv_live.v[CP_GLIDE2]);
}
#endif

/* one pass of the main loop (the browser's emulator calls it once a millisecond: web/emu/fm1_web.c) */
static void app_loop(void)
{
    uint32_t k;
    uint32_t rel, b, lit = 0, rec, selecting;
    int32_t oct = (int8_t)set.oct, e;
    uint32_t base;
    if (mirror_poll()) full = 1;            /* FM-1 Mirror opened (or rows were lost): everything drawn again */
    if (backup_poll()) { platform_poll(); full = 1; return; }   /* a restore from the backup page: nothing else */
    platform_poll();
    clock_poll();
    host_trace_osc();

    panel_notes();
#if BOARD_SMK37
    wheel_q12 = smk_pw_bend(&wheel, fm1_in.wheel[0], fm1_ms);   /* 1/4096 semitone */
#endif

    b = fm1_input_edges(&rel);              /* buttons pressed / let go since the last call (bit = button id) */

    /* OCT- / OCT+: a step on release; both together (either first, no octave step): on the FM-1 the SCALE guide's
     * page, as in Meldream (again: back HOME); on the SMK-37, which has no key lights, the octave back to 0 */
    oct_dn |= b & (1u << BTN_OCT_DOWN | 1u << BTN_OCT_UP);
    if ((oct_dn & (1u << BTN_OCT_DOWN | 1u << BTN_OCT_UP)) == (1u << BTN_OCT_DOWN | 1u << BTN_OCT_UP) && !oct_used) {
        oct_used = 1;
#if BOARD_SMK37
        set.oct = 0; dirty = 1; t_change = fm1_ms;
#else
        page = page == PG_SCALE ? PG_HOME : PG_SCALE;
#endif
    }
    if (rel & (1u << BTN_OCT_DOWN | 1u << BTN_OCT_UP) & oct_dn) {
        if (!oct_used) {
            int32_t o = oct + (rel >> BTN_OCT_UP & 1u ? 1 : -1);
            if (o >= -3 && o <= 3) { set.oct = (uint8_t)o; dirty = 1; t_change = fm1_ms; }
        }
        oct_dn &= ~rel;
        if (!oct_dn) oct_used = 0;
    }
    if ((e = fm1_enc_take(ENC_ALGORITHM)) != 0) { foot_step(CP_O2_FOOT, e); foot_t = fm1_ms | 1u; }
    /* SEL held: PRESETS picks a preset (the stage shows the bank), SAVE stores the sound there, letting go of SEL
     * loads it (unless SAVE stored). SAVE alone opens its page (the name, where to); held 0.8 s it stores the sound
     * there (at once: into its own preset) and goes back; pressed again on its page, back without storing */
    selecting = fm1_in.buttons >> BTN_SEL & 1u;
    if (b & (1u << BTN_SEL)) { sel_turned = sel_saved = sel_cancelled = 0; pick = set.preset; }
    if ((b & (1u << BTN_HOME)) && (selecting || browse)) {
        sel_cancelled = 1;
        b &= ~(1u << BTN_HOME);                /* close the browser and stay on the page underneath */
    }
    if ((e = fm1_enc_take(ENC_PRESETS)) != 0) {
        if (selecting) {
            if (!sel_cancelled) { pick = (uint32_t)clampi((int32_t)pick + e, 0, (int32_t)NPRE - 1); sel_turned = 1; }
        } else { foot_step(CP_O1_FOOT, e); foot_t = fm1_ms | 1u; }
    }
    if (b & (1u << BTN_SAVE)) {
        if (selecting) {
            if (!sel_cancelled) {
                if (pre_save(pick)) say("SAVE FAILED", NPRE);
                else { set.preset = (uint8_t)pick; dirty = 1; t_change = fm1_ms; say("SAVED", pick); }
                sel_saved = 1;
            }
        } else {                            /* SAVE's page (again there: back where it was, unless held) */
            save_again = page == PG_NAME;
            if (!save_again) { name_back = page; page = PG_NAME; name_to = set.preset; name_pos = 0; }
            save_t = fm1_ms | 1u;
        }
    }
    if (save_t && !(fm1_in.buttons >> BTN_SAVE & 1u)) { save_t = 0; if (save_again) page = name_back; }
    if (save_t && (int32_t)(fm1_ms - save_t) >= 800) {   /* held: the sound, its name, into name_to; back (signed:
                                                         * save_t is fm1_ms | 1, a ms ahead at most) */
        save_t = 0;
        if (pre_save(name_to)) say("SAVE FAILED", NPRE);
        else { set.preset = (uint8_t)name_to; dirty = 1; t_change = fm1_ms; say("SAVED", name_to); }
        page = name_back;
    }
    if (rel & (1u << BTN_SEL)) {
        if (sel_turned && !sel_saved && !sel_cancelled) {
            int empty = pre_load(pick);
            if (empty) fac_patch(&cv_live, &FAC_INIT);   /* (an empty preset: INIT, to make a sound there) */
            set.preset = (uint8_t)pick; dirty = 1; t_change = fm1_ms; say(empty ? "INIT" : "LOADED", pick);
        }
    }
    if ((selecting && !sel_cancelled) != browse) { browse ^= 1u; full = 1; }
    if (msg_t && (int32_t)(fm1_ms - msg_t) > 1500) { msg_t = 0; full = 1; }

    static uint32_t tap_ms, tap_pulse;
    uint32_t fx_down = (fm1_in.buttons >> BTN_FX) & 1u;
    if ((b & (1u << BTN_PLAY)) && fx_down) {
        fx_used = 1;
        if (clk_ext()) say("EXT CLOCK", NPRE);
        else {
            tap_ms = fm1_ms;
            tap_pulse = 0;
            if (clock_tap()) {
                char label[16];
                set.tempo = (uint8_t)clk_tempo;
                set_dirty();
                put(put_u(put(label, "TAP "), set.tempo), " BPM");
                say(label, NPRE);
            } else say("TAP ...", NPRE);
        }
    } else if (b & (1u << BTN_PLAY)) {      /* HOLD; on the sequencer's page, start / stop it (the author: it starts
                                             * only there) */
        if (page == PG_SEQ) {
            if (cv_seq.on) seq_halt(); else seq_go();
            say(cv_seq.on ? "SEQ PLAY" : "SEQ STOP", NPRE);
        } else hold_set(!hold);
    }
    if (b & (1u << BTN_ARP)) {              /* the arpeggiator's page; there (or off), ARP on / off (as Meldream's) */
        if (page == PG_ARP || !cv_arp.on) {
            if (!cv_arp.on && cv_seq.on) seq_halt();   /* (one voice: ARP on stops the sequencer) */
            cv_arp.on = !cv_arp.on;
            hold_assign();
            say(cv_arp.on ? "ARP ON" : "ARP OFF", NPRE);
        }
        page = PG_ARP;
    }
    if (b & (1u << BTN_SEQ)) {              /* the sequencer's page; there, back to the page before (the author) */
        if (page == PG_SEQ) page = seq_back;
        else { seq_back = page; page = PG_SEQ; }
    }
    if (b & (1u << BTN_REC) && page == PG_SEQ && !cv_seq.on && !(fm1_in.buttons >> BTN_FX & 1u)) {   /* step entry:
                                                 * REC a rest and on (no throw: rec_set until let go); held, all rests */
        cv_seq.lo[seq_cur % SEQ_N] = cv_seq.hi[seq_cur % SEQ_N] = SEQ_REST;
        seq_cur = (seq_cur + 1u) % cv_seq.len;
        seq_dirty = 1; t_change = fm1_ms;
        rec_set = 1; seq_rest_t = fm1_ms | 1u;
    }
    if (seq_rest_t && !(fm1_in.buttons >> BTN_REC & 1u)) seq_rest_t = 0;
    if (seq_rest_t && (int32_t)(fm1_ms - seq_rest_t) >= 1200) {   /* (held 1.2 s: the pattern cleared) */
        seq_rest_t = 0;
        memset(cv_seq.lo, SEQ_REST, SEQ_N); memset(cv_seq.hi, SEQ_REST, SEQ_N);
        seq_cur = 0; seq_dirty = 1; t_change = fm1_ms;
        say("SEQ CLEARED", NPRE);
    }
    if ((b & (1u << BTN_REC)) && fx_down) {   /* FX + REC selects the next gesture without firing it. */
        set.rec = !set.rec ? 1u : set.rec == 1u ? 3u : 0u; rec_set = 1; fx_used = 1; dirty = 1; t_change = fm1_ms;
        say(set.rec == 3u ? "REC  FREEZE" : set.rec ? "REC  TREMOLO" : "REC  ECHO THROW", NPRE);
    }
    if (!(fm1_in.buttons >> BTN_REC & 1u)) rec_set = 0;
    rec = (fm1_in.buttons >> BTN_REC & 1u) && !rec_set;
    cv_fx_throw = rec && !set.rec;
    cv_trm_throw = rec && set.rec == 1u;
    cv_freeze = rec && set.rec == 3u;
    cv_mono = set.out;
#if BOARD_SMK37
    if (b & (1u << BTN_GLO)) page = page == PG_GLO || page == PG_OUT ? PG_HOME : PG_GLO;
#else
    if (b & (1u << BTN_GLO))                /* GLOBAL, again LIGHTS, again OUTPUT, round (the scale guide: OCT- + OCT+
                                             * only, the author: no scales under GLO) */
        page = page == PG_GLO ? PG_LIGHTS : page == PG_LIGHTS ? PG_OUT : PG_GLO;
#endif
    if (rel & (1u << BTN_FX)) {             /* a mode: its first page, again the next (FX on release: FX + REC) */
        if (!fx_used) page = mode_press(page, PG_ECHO);
        fx_used = 0;
    }
    if (b & (1u << BTN_ENV)) page = mode_press(page, PG_AENV);
    if (b & (1u << BTN_LFO)) page = mode_press(page, PG_LFO);
    if (b & (1u << BTN_EDIT)) page = mode_press(page, PG_OSC);
    if (b & (1u << BTN_HOME)) {
        if (page == PG_HOME && !home_q) knob_bend = 64;
        home_q = 0;
        if (msg_t) { msg_t = 0; full = 1; }
        page = PG_HOME;
    }
    if ((e = fm1_enc_take(ENC_SELECT)) != 0) {   /* SELECT: within the mode; SEL held, the presets (as PRESETS: the
                                             * author browses with SELECT) */
        if (selecting) {
            if (!sel_cancelled) { pick = (uint32_t)clampi((int32_t)pick + e, 0, (int32_t)NPRE - 1); sel_turned = 1; }
        }
        else
        if (page == PG_GLO || page == PG_LIGHTS || page == PG_OUT)   /* (the tabs) */
            page = GLO_TAB[clampi((int32_t)glo_tab(page) + (e > 0 ? 1 : -1), 0, (int32_t)NGLO_TAB - 1)];
        else if (page == PG_SCALE) {}
        else if (page == PG_SEQ) {          /* the step entry's cursor, round */
            if (!cv_seq.on) seq_cur = (seq_cur + (e > 0 ? 1u : cv_seq.len - 1u)) % cv_seq.len;
        }
        else
        if (page == PG_HOME) {              /* the quick panel: the next or the previous page's knobs, round */
            home_q = (home_q + (e > 0 ? 1u : NQUICK - 1u)) % NQUICK;   /* (round: past the last, the first) */
            say(PAGE_NAME[QUICK[home_q]], NPRE);   /* (its name, 1.5 s, at the top in the middle; the moons stay) */
        } else
        if (MODE_PAGE(page)) page = e > 0 ? (page < mode_last(page) ? page + 1u : page) : (page > mode_first(page) ? page - 1u : page);
    }
    if (page == PG_NAME) {                  /* SAVE's page: the name, where to */
        if ((e = fm1_enc_take(ENC_KNOB1)) != 0) name_pos = (uint32_t)clampi((int32_t)name_pos + (e > 0 ? 1 : -1), 0, (int32_t)NAME_LEN - 1);
        if ((e = fm1_enc_take(ENC_KNOB2)) != 0)
            name_set(name_pos, (uint32_t)(((int32_t)name_ch(name_pos) + e) % (int32_t)(sizeof NAME_CH - 1u) + (int32_t)(sizeof NAME_CH - 1u)) % (sizeof NAME_CH - 1u));
        if ((e = fm1_enc_take(ENC_KNOB3)) != 0) name_to = (uint32_t)clampi((int32_t)name_to + e, 0, (int32_t)NPRE - 1);
        fm1_enc_take(ENC_KNOB4);
    } else if (page == PG_OUT) {            /* the output (a setting, kept in flash) */
        if ((e = fm1_enc_take(ENC_KNOB1)) != 0) { set.out = e > 0; dirty = 1; t_change = fm1_ms; }
        fm1_enc_take(ENC_KNOB2); fm1_enc_take(ENC_KNOB3); fm1_enc_take(ENC_KNOB4);
    } else if (page == PG_LIGHTS || page == PG_SCALE) {   /* the lights, the guide (settings, kept in flash) */
        int32_t c;
        uint32_t chg = 0;
        if ((e = fm1_enc_take(ENC_KNOB1)) != 0) {
            if (page == PG_LIGHTS) { c = (int32_t)set.bright + e; set.bright = (uint8_t)clampi(c, 0, 100); }
            else set.scale = e > 0;
            chg = 1;
        }
        if ((e = fm1_enc_take(ENC_KNOB2)) != 0) {
            if (page == PG_LIGHTS) set.area = (uint8_t)clampi((int32_t)set.area + (e > 0 ? 1 : -1), 0, 3);
            else set.root = (uint8_t)clampi((int32_t)set.root + (e > 0 ? 1 : -1), 0, 11);
            chg = 1;
        }
        if ((e = fm1_enc_take(ENC_KNOB3)) != 0 && page == PG_SCALE) {
            set.mode = (uint8_t)clampi((int32_t)set.mode + (e > 0 ? 1 : -1), 0, 10);
            chg = 1;
        }
        fm1_enc_take(ENC_KNOB4);           /* (nothing there) */
        if (chg) { dirty = 1; t_change = fm1_ms; }
    } else if (page == PG_ARP) {            /* the arpeggiator (settings, kept in flash) */
        uint32_t chg = 0;
        if ((e = fm1_enc_take(ENC_KNOB1)) != 0) { set.arp_mode = (uint8_t)clampi((int32_t)set.arp_mode + (e > 0 ? 1 : -1), 0, ARP_NMODE - 1); chg = 1; }
        if ((e = fm1_enc_take(ENC_KNOB2)) != 0) { set.arp_rate = (uint8_t)clampi((int32_t)set.arp_rate + (e > 0 ? 1 : -1), 0, ARP_NRATE - 1); chg = 1; }
        if ((e = fm1_enc_take(ENC_KNOB3)) != 0) { set.arp_oct = (uint8_t)clampi((int32_t)set.arp_oct + (e > 0 ? 1 : -1), 1, 4); chg = 1; }
        if ((e = fm1_enc_take(ENC_KNOB4)) != 0) { set.arp_gate = (uint8_t)clampi((int32_t)set.arp_gate + knob_accel(3, e), 1, 100); chg = 1; }
        if (chg) { dirty = 1; t_change = fm1_ms; }
    } else if (page == PG_SEQ) {            /* the sequencer (TEMPO a setting; STEPS, GATE, RATE its blob's) */
        if ((e = fm1_enc_take(ENC_KNOB1)) != 0) { set.tempo = (uint8_t)clampi((int32_t)set.tempo + knob_accel(0, e), 40, 240); clk_tempo = set.tempo; dirty = 1; t_change = fm1_ms; }
        if ((e = fm1_enc_take(ENC_KNOB2)) != 0) {
            cv_seq.len = (uint32_t)clampi((int32_t)cv_seq.len + (e > 0 ? 1 : -1), 1, SEQ_N);
            if (seq_cur >= cv_seq.len) seq_cur = cv_seq.len - 1u;
            seq_dirty = 1; t_change = fm1_ms;
        }
        if ((e = fm1_enc_take(ENC_KNOB3)) != 0) { cv_seq.gate = (uint32_t)clampi((int32_t)cv_seq.gate + knob_accel(2, e), 1, 100); seq_dirty = 1; t_change = fm1_ms; }
        if ((e = fm1_enc_take(ENC_KNOB4)) != 0) { cv_seq.rate = (uint32_t)clampi((int32_t)cv_seq.rate + (e > 0 ? 1 : -1), 0, ARP_NRATE - 1); seq_dirty = 1; t_change = fm1_ms; }
    } else if (page != PG_GLO) {            /* the sound's parameters (KP) */
        for (k = 0; k < 4u; k++)
            if ((e = fm1_enc_take(ENC_KNOB1 + k)) != 0) knob(page, k, knob_accel(k, e));
    } else {                                /* GLOBAL */
        int32_t c;
        uint32_t chg = 0;
        if ((e = fm1_enc_take(ENC_KNOB1)) != 0) { c = (int32_t)set.ch + e; set.ch = (uint8_t)clampi(c, 0, 16); chg = 1; }
        if ((e = fm1_enc_take(ENC_KNOB2)) != 0) { set.sync_int = e > 0; clock_set_sync(set.sync_int); chg = 1; }
        if ((e = fm1_enc_take(ENC_KNOB3)) != 0) { c = (int32_t)set.tempo + e; set.tempo = (uint8_t)clampi(c, 40, 240); clk_tempo = set.tempo; chg = 1; }
        if ((e = fm1_enc_take(ENC_KNOB4)) != 0) {
            c = clampi((int32_t)set.home + e, 0, HOME_COUNT - 1);
            if (c != set.home) { set.home = (uint8_t)c; chg = 1; }
        }
        if (chg) { dirty = 1; t_change = fm1_ms; }
    }
    midi_ch = set.ch;
    seq_rec = page == PG_SEQ && !cv_seq.on;     /* (step entry: the notes below, MIDI's too) */
    if (!seq_rec) seq_ent[0] = seq_ent[1] = seq_ent[2] = seq_ent[3] = 0;
    cv_arp.mode = set.arp_mode; cv_arp.rate = set.arp_rate; cv_arp.oct = set.arp_oct; cv_arp.gate = set.arp_gate;

    midi_poll(0);

    oct = (int8_t)set.oct;
    base = (uint32_t)((int32_t)KEY0 + 12 * oct);
    for (k = 0; k < 27u; k++)               /* what sounds, on the keys of this octave */
        if (base + k < 128u && note_on[(base + k) >> 5] >> ((base + k) & 31u) & 1u)
            lit |= 1u << k;
    if (cv_seq.on && cv_ui_n)               /* the sequencer's step sounding: its notes lit too, dark in its gap; a
                                             * note off the keybed on its key an octave or more in (27 keys: always one) */
        for (k = 0; k < 2u; k++) {
            uint32_t nt = cv_ui_note[k];
            while (nt < base) nt += 12u;
            while (nt >= base + 27u) nt -= 12u;
            lit |= 1u << (nt - base);
        }
    for (k = 0; k < 27u; k++)
        fm1_led_key(KEY_LED(k), lit >> k & 1u);
#if defined(DINGHY_HOST) && !defined(DINGHY_WEB)
    {                                       /* (tests/seq_check.py: the keys lit, on each change) */
        static uint32_t was_lit = ~0u;
        if (lit != was_lit) { was_lit = lit; printf("%6u ms  keys lit %#x\n", fm1_ms, lit); }
    }
#endif
    fm1_led_key(BTN_OCT_DOWN, oct < 0);
    fm1_led_key(BTN_OCT_UP, oct > 0);
    fm1_led_key(BTN_HOME, page == PG_HOME);
    fm1_led_key(BTN_GLO, GLO_PAGE(page));
    fm1_led_key(BTN_FX, MODE_PAGE(page) && mode_first(page) == PG_ECHO);
    fm1_led_key(BTN_ENV, MODE_PAGE(page) && mode_first(page) == PG_AENV);
    fm1_led_key(BTN_LFO, MODE_PAGE(page) && mode_first(page) == PG_LFO);
    fm1_led_key(BTN_EDIT, MODE_PAGE(page) && mode_first(page) == PG_OSC);
    fm1_led_key(BTN_SAVE, page == PG_NAME);
    if (fx_down && !clk_ext()) {
        uint32_t pulse = (fm1_ms - tap_ms) % (60000u / set.tempo) < 85u;
        if (pulse && !tap_pulse) sun.flare[0] = fm1_ms | 1u;
        tap_pulse = pulse;
        fm1_led_key(BTN_PLAY, pulse);
    } else fm1_led_key(BTN_PLAY, page == PG_SEQ ? cv_seq.on : hold);
    fm1_led_key(BTN_REC, rec);
    fm1_led_key(BTN_SEQ, cv_seq.on);
    fm1_led_key(BTN_ARP, cv_arp.on);
#if BOARD_SMK37
    for (k = 0; k < 16u; k++) {             /* a pad glows gold while its key sounds */
        uint32_t w = k < 8u ? k + 8u : k - 8u, on = lit >> WHITE[w] & 1u;
        padled_set(k, on ? 120 : 6, on ? 90 : 4, on ? 20 : 1);
    }
    padled_flush();                         /* (sends only what changed) */
#endif

    if (fm1_ms - cpu_t >= 2000u) { cpu_t = fm1_ms; cpu_show = cpu_pk; cpu_pk = 0; }   /* the worst of 2 s */
    {                                       /* the backlight: again when it or the octave change */
        static uint32_t lsig = ~0u;
        uint32_t sig = set.bright | (uint32_t)set.area << 8 | (uint32_t)set.scale << 10 | (uint32_t)set.root << 11 |
                       (uint32_t)set.mode << 15 | (uint32_t)set.oct << 19;
        if (sig != lsig) { lsig = sig; lights_apply(); }
    }
    idle_ok = 1;                            /* the drawing below may read MIDI meanwhile (LCD_IDLE) */
    if ((full || fm1_ms - frame_t >= 50u) && (full || browse || !GLO_PAGE(page))) {   /* the stage, 20 frames a second
                                             * (the settings stand still: below, when what they show changes) */
        frame_t = fm1_ms;
        if (full) cv_seen_ok = 0;           /* (everything drawn again: the stage sent whole) */
        if (foot_t && (int32_t)(fm1_ms - foot_t) > 1200) foot_t = 0;   /* a changed footage glows 1.2 s */
        draw_stage(page, foot_t != 0u, cpu_show, browse);
    }
    {
        uint8_t now[22] = {(uint8_t)page, 0, 0, 0, 0, (uint8_t)home_q, set.home, set.ch, set.tempo,
                           (uint8_t)(set.sync_int | clk_ext() << 2 | set.out << 3), (uint8_t)midi_src, (uint8_t)(1u + cv_live.v[CP_LFO_DEST]),
                           set.bright, set.area, set.scale, (uint8_t)(set.root | set.mode << 4), (uint8_t)((msg_t != 0u) | rec << 1),
                           (uint8_t)name_pos, (uint8_t)name_to, (uint8_t)name_ch(name_pos), (uint8_t)(page == PG_GLO ? cpu_show >> 3 : 0u),
                           GLO_PAGE(page) ? msg_revision : 0};
        for (k = 0; k < 4u; k++)                /* the values the K's show on this page */
            now[1u + k] = (uint8_t)kval(page, k);
        if (full || memcmp(now, strip_drawn, sizeof now)) {
            memcpy(strip_drawn, now, sizeof now);
            draw_strip(page, browse, cpu_show);
            if (GLO_PAGE(page) && !browse && !full) draw_stage(page, 0u, cpu_show, 0u);   /* (the settings' upper part) */
        }
    }
    full = 0;
    idle_ok = 0;

    if ((dirty || seq_dirty) && quiet() && !clk_run && fm1_ms - t_change > 2000u) {   /* 2 s after the change, silent
                                             * and stopped (an erase stalls the sound and the clock) */
        if (dirty) { set_check(); settings_save(&set, sizeof set); }
        if (seq_dirty) seq_store();
        dirty = seq_dirty = 0;
    }
}

static void app_main(void)
{
    app_init();
    for (;;) app_loop();
}
