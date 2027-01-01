/* SPDX-License-Identifier: GPL-3.0-only
 * The voice's arithmetic is OberVave's (Copyright (C) 2026 zvenson, firmware/src/obv_engine.h v3.8: voice_block,
 * voice_render, env_tick, lfo_shape, block_globals), reduced to one paraphonic voice for Helios. */
/* Helios: one voice, two oscillators, one filter and amplifier (specs/voice.md).
 *
 *   OSC1 + OSC2 (+ sub, noise) -> mix -> drive (tanh, BIAS) -> filter (LP24 ladder / LP12 or HP12 SVF) -> soft knee -> amp
 *
 * The drive stage is where the two oscillators meet (docs/research/nonlinear-interaction.md): a curve on their sum
 * makes difference and sum tones that neither has (f(a + b) != f(a) + f(b)); BIAS tilts the curve, so the even orders
 * come in and with them f2 - f1, the interval's root below the chord. The curve is a tanh with ADAA (helios_dsp.h), then a DC blocker (~14 Hz) for what
 * the bias leaves; a second one after the knee takes what the tilted wave leaves there. (No per-oscillator curves: the
 * filter's tanh and the knee after it are curves on the sum too, so a "clean" end measured no cleaner and louder.)
 *
 * Each oscillator has its own note (helios_notes.h), its own glide (one GLIDE time for both)
 * and its own slow drift,
 * so a paraphonic interval glides as two lines and the two oscillators beat against each other as two analog ones
 * would. Footage, OSC2's fine detune, bend and the LFO are added AFTER the glide: a new note glides from
 * where the oscillator is, with no dip (Terracotta added them before and dipped).
 *
 * Runs in the audio ISR: cv_render(out, n) adds the voice, mono in both channels, Q15-ish (the app's output stage
 * soft-clips it). Integers only, no 64-bit division. Parameters are bytes 0..127 on OberVave's scales, so its tables
 * (firmware/gen/helios_tables.h) carry over unchanged. */
#pragma once
#include "helios_dsp.h"
#include "helios_notes.h"
#include "helios_arp.h"
#include "helios_seq.h"

/* ---- the sound's parameters, one byte each. Every knob moves the sound over its whole turn (specs/voice.md#knobs,
 * tests/knob_check.py). A retired parameter (CP_OLD_*) keeps its byte, so a stored preset keeps its places; nothing
 * reads it, until a new parameter takes it over (the rotary's cabinet: CP_ROT_* below, the 64 bytes being full; an older
 * preset's value there loads as it is) */
enum {
    CP_O1_WAVE, CP_O1_FOOT, CP_O1_PW,
    CP_O2_WAVE, CP_O2_FOOT, CP_O2_PW, CP_O2_FINE, CP_SYNC, CP_XMOD,
    CP_MIX, CP_NOISE, CP_DRIVE,                 /* MIX: 0 OSC1 alone, 64 both at full level, 127 OSC2 alone */
    CP_FTYPE, CP_CUTOFF, CP_RESO, CP_FENV_AMT, CP_KEYTRK,
    CP_FA, CP_FD, CP_FS, CP_FFM,                /* (the filter's release was here: it is the amp's, CP_AR); FILTER FM:
                                                 * OSC2 moving the cutoff at audio rate, in the rotary's DOPPLER's
                                                 * byte (retired before 0.1: 0, off) */
    CP_AA, CP_AD, CP_AS, CP_AR,
    CP_GLIDE, CP_CHO_1,                         /* (the chorus's buttons in old bytes: an old preset's value
                                                 * there is not 1, so off) */
    CP_LFO_SHAPE, CP_LFO_RATE, CP_LFO_DEPTH, CP_GLIDE2, CP_LFO_DEST, CP_ROT_BAL, CP_CHO_4,   /* the LFO (its PWM and AMP depths' bytes the rotary's):
                                                 * one DEPTH to one DEST (four depths, one shown at a time, confused:
                                                 * the author heard a depth set on another target); GLIDE2: OSC2's
                                                 * own glide, in the LFO's delay's old byte (stored + 1, so an older
                                                 * preset's 0 glides OSC2 as OSC1: pre_val) */
    CP_VEL_AMP, CP_VEL_FLT, CP_VINTAGE, CP_VOLUME,
    CP_DLY_TIME, CP_DLY_FB, CP_DLY_TONE, CP_DLY_MIX,   /* the echo (helios_fx.h) */
    CP_REV_SIZE, CP_REV_CHAR, CP_REV_MIX,       /* the hall (helios_hall.h); CHAR: its damping and its sway together */
    CP_SUB, CP_FEEDBACK, CP_PHS_RATE, CP_PHS_AMT,   /* SUB uses PULL's old byte, stored above 127.
                                                 * The chorus's AMOUNT was here: its four buttons,
                                                 * CP_CHO_1..4); the phaser (helios_mod.h) */
    CP_CHO_3,
    CP_TRM_RATE, CP_TRM_DEPTH, CP_TRM_SHAPE, CP_TRM_HARM,   /* the tremolo (helios_mod.h); HARM: SPREAD's byte, 1 on */
    CP_FENV_O2, CP_PHS_SCRIPT, CP_ENV_TRIG,     /* (the rotary's SPREAD byte -> FENV -> OSC2 pitch, stored bipolar
                                                 * above 127; PHS_AMT: AMOUNT, the wet and the sweep together; SCRIPT:
                                                 * COLOR's byte, no feedback when on; ENV_TRIG: LEGATO 0, MULTI 1,
                                                 * FILT 2) */
    CP_BIAS, CP_CHO_2,                          /* the drive stage's asymmetry */
    CP_PHS_TYPE,                                /* the phaser's stages: 45 (two) or 90 (four) */
    CP_ROT_SPEED, CP_ROT_AMT,                   /* the rotary (helios_mod.h): its speed (0.5 .. 8 Hz), AMOUNT; */
    CP_NOISE_TYPE, CP_ROT_DRIVE,                /* the noise's colour (WHITE 0, so an older preset's 0 is
                                                 * the white it had; the rotary's old rate byte); its amp's overdrive
                                                 * (the 64 bytes of a preset are full now: the next parameter takes a
                                                 * CP_OLD_* byte (one is free) or a new bank format) */
    NCP
};
enum { CW_OFF, CW_SAW, CW_PLS, CW_BOTH, CW_SINE = OSC_SINE, CW_TRI = OSC_TRI };      /* waves: the bits are OSC_SAW / OSC_PLS (helios_dsp.h) */
enum { CF_LP24, CF_LP12, CF_HP12, CF_BP12, CF_NOTCH, CF_DIODE };   /* the filter: 24 dB ladder, 12 dB SVF LP/HP/BP/Notch, 18 dB diode ladder */
enum { CT_LEGATO, CT_MULTI, CT_FILT };          /* envelope trigger on joining keys: none, both, filter only */
enum { CFT_32, CFT_16, CFT_8, CFT_4 };          /* footage: 32' 16' 8' 4' = -24 -12 0 +12 semitones */
enum { CL_TRI, CL_SAW, CL_RAMP, CL_SQR, CL_SH, CL_RND };
enum { CD_PITCH, CD_CUT, CD_PWM };             /* the LFO's destinations: both pitches, the cutoff, the pulse width
                                                 * (AMP was the tremolo's job, PITCH 2 OSC2 alone: out, the author) */
enum { CM_SINE, CM_CHOP, CM_SAW };              /* the tremolo's shapes: smooth, a hard square, a ramp (the level falls
                                                 * through the cycle and jumps back up: a pulse of attacks) */
enum { CPT_45, CPT_90 };                        /* the phaser's types */
enum { CNZ_WHITE, CNZ_PINK };                   /* the noise's colours: flat, or -3 dB an octave */

typedef struct { uint8_t v[NCP]; char name[11]; } cv_patch_t;

/* HeliOS, the factory sound (specs/voice.md#factory-sound; Terracotta's TERRACOTTA, renamed): saw at 8', square at
 * 16', OSC2 8 cents up and a little louder, light drive, the cutoff about two thirds open with a moderate resonance, a
 * short filter envelope, a quarter of echo at ~375 ms, and a little of a ~2.8 s hall behind it. */
static const cv_patch_t CV_HELIOS = {{
    [CP_O1_WAVE] = CW_SAW, [CP_O1_FOOT] = CFT_8, [CP_O1_PW] = 64,
    [CP_O2_WAVE] = CW_PLS, [CP_O2_FOOT] = CFT_16, [CP_O2_PW] = 64, [CP_O2_FINE] = 74,
    [CP_SYNC] = 0, [CP_XMOD] = 0, [CP_MIX] = 72, [CP_NOISE] = 0, [CP_DRIVE] = 28,
    [CP_FTYPE] = CF_LP24, [CP_CUTOFF] = 80, [CP_RESO] = 30, [CP_FENV_AMT] = 86, [CP_KEYTRK] = 64,
    [CP_FA] = 0, [CP_FD] = 56, [CP_FS] = 36,
    [CP_AA] = 2, [CP_AD] = 58, [CP_AS] = 110, [CP_AR] = 56,
    [CP_GLIDE] = 0, [CP_GLIDE2] = 0, [CP_NOISE_TYPE] = CNZ_WHITE,
    [CP_LFO_SHAPE] = CL_TRI, [CP_LFO_RATE] = 70, [CP_LFO_DEPTH] = 0, [CP_LFO_DEST] = CD_PITCH,
    [CP_VEL_AMP] = 40, [CP_VEL_FLT] = 20, [CP_VINTAGE] = 30, [CP_VOLUME] = 112,
    [CP_DLY_TIME] = 63, [CP_DLY_FB] = 50, [CP_DLY_TONE] = 91, [CP_DLY_MIX] = 32,
    [CP_REV_SIZE] = 62, [CP_REV_CHAR] = 64, [CP_REV_MIX] = 36,
    [CP_PHS_RATE] = 30, [CP_PHS_AMT] = 0,
    [CP_TRM_RATE] = 67, [CP_TRM_DEPTH] = 0, [CP_TRM_SHAPE] = 0, [CP_TRM_HARM] = 0,
    [CP_PHS_SCRIPT] = 1, [CP_PHS_TYPE] = CPT_90, [CP_ROT_SPEED] = 13, [CP_ROT_AMT] = 0,   /* (13: 0.67 Hz, setBfree's slow) */
    [CP_ROT_DRIVE] = 0, [CP_ROT_BAL] = 64,
    [CP_BIAS] = 0,                              /* (the drive stage as it was: symmetric) */
    [CP_FFM] = 0,                               /* (the cutoff still) */
    [CP_FEEDBACK] = 64,                         /* (bipolar: 64 = OFF) */
    [CP_FENV_O2] = 64,                          /* (bipolar: 64 = OFF) */
}, "HeliOS"};

/* the oscillators' levels from MIX (OberVave's LEVEL 108 each at the centre: two saws peak just under the input
 * stage's knee); a level is applied as l * sample >> 7 */
#define CV_LVL 91

static inline int32_t cv_lvl1(uint32_t mix) { return CV_LVL * (int32_t)(mix > 63u ? 127u - mix : 64u) >> 6; }
static inline int32_t cv_lvl2(uint32_t mix) { return CV_LVL * (int32_t)(mix < 64u ? mix : 64u) >> 6; }

/* ---- envelopes: analog RC curves per control block (CTL frames), level Q24 (OberVave's env_tick) */
#define ENV_ONE (1 << 24)
#define LEVEL_FLOOR 2048                        /* -78 dB: a release below this is over */
enum { E_IDLE, E_ATT, E_DEC, E_SUS, E_REL };
typedef struct { uint32_t stage; int32_t level; } env_t;

/* vt: this note's offset on the rates, /128 (VINTAGE's per note, OberVave's voice cards'): + quicker, - slower */
static inline int32_t env_k(uint32_t k, int32_t vt) { return (int32_t)k + (int32_t)(((int64_t)k * vt) >> 7); }
static inline void env_tick(env_t *e, uint32_t a, uint32_t d, int32_t sus, uint32_t r, int32_t gate, int32_t vt)
{
    if (gate && (e->stage == E_IDLE || e->stage >= E_REL)) e->stage = E_ATT;   /* (a key held through: cv_block) */
    if (!gate && e->stage && e->stage < E_REL) e->stage = E_REL;
    switch (e->stage) {
    case E_ATT:
        e->level += (int32_t)(((int64_t)(ENV_ONE + (ENV_ONE * 3 >> 3) - e->level) * env_k(ENV_K_ATT[a], vt)) >> 24);
        if (e->level >= ENV_ONE) { e->level = ENV_ONE; e->stage = E_DEC; }   /* (aims at 1.3, stops at 1.0) */
        break;
    case E_DEC:
        e->level += (int32_t)(((int64_t)(sus - e->level) * env_k(ENV_K_DEC[d], vt)) >> 24) - 16;
        if (e->level <= sus + 64) { e->level = sus; e->stage = E_SUS; }
        break;
    case E_SUS:
        e->level = sus;                         /* the knob moves it */
        break;
    case E_REL:
        e->level += (int32_t)(((int64_t)(0 - e->level) * env_k(ENV_K_DEC[r], vt)) >> 24) - 32;
        if (e->level < LEVEL_FLOOR) { e->level = 0; e->stage = E_IDLE; }
        break;
    default:
        e->level = 0;
    }
}

/* ---- the voice */
static const int16_t CV_VINT_TUNE8[2] = {-20, 12};   /* OberVave's first two voice cards: each oscillator a little off */
static const int16_t CV_VINT_CUT8 = -300;
/* VINTAGE on each note (OberVave's eight voice cards each a little off; Helios has one voice, so each note draws its own,
 * the author: every note a little different): at VINTAGE 127 up to +-4 cents an oscillator, +-1 semitone of cutoff,
 * +-10 % on the envelopes' rates; scaled by VINTAGE where they are used, so the knob moves them at once */
#define NV_TUNE8 10                             /* +-4 cents, Q8 semitones */
#define NV_CUT8 256                             /* +-1 semitone */
#define NV_ENV 13                               /* +-10 %, /128 */
static inline int32_t nv_draw(uint32_t *st, int32_t span) { return (int32_t)(xorshift(st) % (uint32_t)(2 * span + 1)) - span; }
static const int8_t CV_FOOT_SEMI[4] = {-24, -12, 0, 12};

static struct {
    osc_t o1, o2;
    int32_t o2_out, xm_dc;                      /* OSC2's last finished sample: X-MOD's source; its DC (Q8) */
    uint32_t sub_ph;
    int32_t sub_gain;  /* Q8 mixer gain */
    uint32_t rnd1, rnd2;                        /* the noise and each oscillator's drift */
    env_t fe, ae;
    svf_state_t f;
    svf_coef_t c;
    lad_state_t lad;
    lad_coef_t lc;
    svf_coef_t c2;                              /* FILTER FM: the coefficients at the low and the high */
    lad_coef_t lc2;                             /* end of OSC2's swing (c, lc the high end), mixed per sample */
    lad_coef_t lr, lr2;                         /* the coefficients the last block ended on (c, lc ... this block's */
    svf_coef_t cr, cr2;                         /* targets): each block draws them across from these */
    uint32_t drawn, ffm_was;                    /* the last block rendered: 0 none (silence), 1 the SVF, 2 the ladder;
                                                 * it had FILTER FM */
    int32_t ffm;                                /* FILTER FM on this block */
    uint32_t inc1, inc2, pw1, pw2;              /* this block's oscillator settings */
    int32_t amp0, amp1;                         /* Q15 at the block's start and end */
    int32_t pitch16[2], target16[2];            /* Q16 semitones: each oscillator's glide */
    int32_t drift[2];                           /* the vintage random walk, one per oscillator */
    int32_t cut_sm, reso_sm, drv_sm;            /* CUTOFF, RESO and DRIVE slewed (Q8), ~23 ms (DRIVE turned at once
                                                 * stepped the curve's gain a block at a time: a zipper ~10 dB over
                                                 * the drive's own aliasing, docs/research/hifi-voice.md 2.4) */
    int32_t drv;                                /* DRIVE's gain into the curve now, Q12 (x1 .. x16) */
    adaa_t sh;                                  /* the drive stage's curve */
    int32_t beta, tb, comp;                     /* this block's bias (Q15), tanh of it, 1 / tanh'(bias) (Q12) */
    int32_t pk, env_f;                          /* the stage's input peak this block; a follower of it (Q15) */
    int32_t dc_x, dc_y, dk_x, dk_y;             /* the DC blockers after it and after the knee */
    uint32_t lfo_ph, lfo_a, lfo_b;
    uint32_t gate, vel, played;
    uint32_t rnd3;                              /* the notes' VINTAGE draws (their own, so the drifts and S+H keep theirs) */
    int32_t nv_tune[2], nv_cut, nv_env;         /* this note's VINTAGE draws, at VINTAGE 127 */
    int32_t feedback;                           /* Q8 smoothed return level */
    int32_t pink[3];                            /* the pink noise's three filters (Paul Kellet's economy one) */
} cv;

static cv_patch_t cv_live;                      /* the sound playing: the main loop edits it (a byte at a time) */
static const cv_patch_t *cv_p = &cv_live;       /* (tests point it at their own) */
static cn_stack_t cv_held;                      /* (ISR) the held notes */
static arp_t cv_arp;                            /* the arpeggiator: while on, it plays the held notes one at a time */
static volatile int32_t cv_arp_at = -1;         /* (ISR) a master's grid step in this audio block: its frame, -1 none */
static seq_t cv_seq;                            /* the sequencer: while on, it plays its pattern instead of the keys */
static volatile int32_t cv_seq_at = -1;         /* (ISR) the sequencer's grid step in this audio block: its frame, -1 none */
static uint32_t cv_blk;                         /* (ISR) the control block's first frame in the audio block */

/* the controllers, written by the app (main loop or the ISR before cv_render) */
static int32_t cv_bend8;                        /* bend, Q8 semitones */
static uint32_t cv_mod;                         /* the mod wheel 0..127: vibrato from the LFO */
static volatile uint32_t cv_mono;               /* (main loop) GLOBAL's OUTPUT is MONO: rotary and echo collapse cleanly */

/* ISR -> main loop (the screen) */
static volatile uint32_t cv_ui_note[2], cv_ui_n;   /* the oscillators' notes as last assigned, how many keys are held */
static volatile int32_t cv_ui_pitch8;           /* the oscillators' mean pitch, Q8 semitones, glide and footage in,
                                                 * weighted by their levels */
static volatile int32_t cv_ui_level;            /* the amp, Q15 (envelope x velocity x volume) */
static volatile uint32_t cv_ui_attacks;         /* counts the notes struck (each sends a flare from the sun) */
static volatile uint32_t cv_ui_kills;           /* counts KILLs */

static void cv_init(void)
{
    cv_live = CV_HELIOS;
    cv.rnd1 = 0x12345678u + 0x9E3779B9u;
    cv.rnd2 = 0x2468ACF0u + 0x9E3779B9u;
    cv.rnd3 = 0x13579BDFu + 0x9E3779B9u;
    cv.o1.ph = xorshift(&cv.rnd1);              /* free-running oscillators start anywhere */
    cv.o2.ph = xorshift(&cv.rnd2);
    cv.lfo_a = xorshift(&cv.rnd1);
    cv.lfo_b = xorshift(&cv.rnd2);
    cv.pitch16[0] = cv.pitch16[1] = cv.target16[0] = cv.target16[1] = 60 << 16;
    cv.comp = 4096;
    cv.drv = 4096;
}

static int32_t cv_lfo_shape(uint32_t ph, uint32_t shape)
{
    int32_t p, a, b;
    switch (shape) {
    case CL_TRI:
        p = (int32_t)((ph + 0x40000000u) >> 15);
        return p < 65536 ? p - 32768 : 98303 - p;
    case CL_SAW: return 32767 - (int32_t)(ph >> 16);
    case CL_RAMP: return (int32_t)(ph >> 16) - 32768;
    case CL_SQR: return ph < 0x80000000u ? 32767 : -32767;
    case CL_SH: return (int32_t)(cv.lfo_b >> 16) - 32768;
    default:                                    /* smooth random: a line from one random value to the next */
        a = (int32_t)(cv.lfo_a >> 16) - 32768; b = (int32_t)(cv.lfo_b >> 16) - 32768;
        return a + (int32_t)(((int64_t)(b - a) * (ph >> 8)) >> 24);
    }
}

static inline uint32_t cv_pw_mod(uint32_t base, int32_t mod)
{
    int64_t p = (int64_t)base + (int64_t)mod * 256;
    if (p < (1 << 26)) p = 1 << 26;
    if (p > (int64_t)0xFFFFFFFFu - (1 << 26)) p = (int64_t)0xFFFFFFFFu - (1 << 26);
    return (uint32_t)p;
}

static inline void cv_glide(uint32_t o, uint32_t k)
{
    int32_t diff = cv.target16[o] - cv.pitch16[o], step;
    if (!diff) return;
    if (!k || (diff > -64 && diff < 64)) { cv.pitch16[o] = cv.target16[o]; return; }
    step = (int32_t)(((int64_t)diff * (int32_t)k) >> 16);
    if (!step) step = diff > 0 ? 1 : -1;        /* (a slow glide's last fraction of a cent: it lands, never stalls) */
    cv.pitch16[o] += step;
}

/* a knob's byte slewed, Q8: tau = 64 blocks = 23 ms, and it lands (a shift alone stalled up to 63 short rising: the
 * cutoff up to 25 cents low) */
static inline void cv_slew(int32_t *x, uint32_t v)
{
    int32_t d = (int32_t)(v << 8) - *x;
    *x += d > -64 && d < 64 ? d : d >> 6;
}

/* one control block: the notes, the glides, the envelopes, the LFO, pitch, cutoff, amp */
static void cv_block(void)
{
    const uint8_t *pv = cv_p->v;
    uint32_t n, lo = 0, hi = 0, old, dest;
    int32_t d, fenv, lfo, lfo_to, ld, p1, p2, kp, cut, vint = pv[CP_VINTAGE], a, velg, sus_f, sus_a, reso_k, vt;

    /* the notes: the first key starts the envelopes; more keys only move the oscillators (TRIG LEGATO) or start
     * the envelopes again from where they are, so without a click (MULTI: played keys, not ARP or SEQ). KILL: silent
     * within this control block (the amp ramps to 0 over its 16 frames). ARP on: the voice plays its step instead;
     * SEQ on: the pattern's step, the keys only transposing it */
    const cn_stack_t *src = &cv_held;
    uint32_t ons;
    {
        uint32_t kill = 0;
        ons = cn_drain(&cv_held, &kill);
        if (ons && !cv_arp.on && !cv_seq.on) cv_ui_attacks += ons;
        if (kill) {
            cv.ae.stage = cv.fe.stage = E_IDLE;
            cv.ae.level = cv.fe.level = 0;
            cv.gate = 0;
            cv_ui_kills++;
        }
    }
    if (cv_seq.on) {
        uint32_t f = cv_seq.fired, due = cv_seq_at >= 0 && (uint32_t)cv_seq_at < cv_blk + CTL;
        if (due) cv_seq_at = -1;
        src = seq_block(&cv_seq, &cv_held, CTL, due, ons);
        if (cv_seq.fired != f) cv_ui_attacks++;  /* (each step a flare from the sun) */
    } else if (cv_arp.on) {
        uint32_t f = cv_arp.fired, due = cv_arp_at >= 0 && (uint32_t)cv_arp_at < cv_blk + CTL;
        if (due) cv_arp_at = -1;
        src = arp_block(&cv_arp, &cv_held, CTL, due);
        if (cv_arp.fired != f) cv_ui_attacks++;  /* (each step a flare from the sun) */
    } else cv_arp.was_n = 0;                    /* (on again: it starts from the top) */
    n = cn_assign(src, &lo, &hi);
    if (n) {
        cv.target16[0] = (int32_t)lo << 16;
        cv.target16[1] = (int32_t)hi << 16;
        if (!cv.gate) {
            cv.vel = src->vel[src->n - 1u];
            if (!cv.played || !pv[CP_GLIDE]) cv.pitch16[0] = cv.target16[0];   /* (a glide starts where it was) */
            if (!cv.played || !pv[CP_GLIDE2]) cv.pitch16[1] = cv.target16[1];
            cv.played = 1;
            cv.nv_tune[0] = nv_draw(&cv.rnd3, NV_TUNE8);   /* a note from silence: its own VINTAGE */
            cv.nv_tune[1] = nv_draw(&cv.rnd3, NV_TUNE8);
            cv.nv_cut = nv_draw(&cv.rnd3, NV_CUT8);
            cv.nv_env = nv_draw(&cv.rnd3, NV_ENV);
        } else if (ons && pv[CP_ENV_TRIG] && !cv_arp.on && !cv_seq.on) {
            cv.vel = src->vel[src->n - 1u];
            cv.fe.stage = E_ATT;
            if (pv[CP_ENV_TRIG] == CT_MULTI) cv.ae.stage = E_ATT;
        }
        cv_ui_note[0] = lo; cv_ui_note[1] = hi;
    }
    cv.gate = n != 0;
    cv_ui_n = cv_arp.on ? cv_held.n : n;
    cv_glide(0, pv[CP_GLIDE] ? GLIDE_K[pv[CP_GLIDE]] : 0u);
    cv_glide(1, pv[CP_GLIDE2] ? GLIDE_K[pv[CP_GLIDE2]] : 0u);

    sus_f = pv[CP_FS] * (ENV_ONE / 127);
    sus_a = pv[CP_AS] * (ENV_ONE / 127);
    vt = (cv.nv_env * vint) >> 7;
    env_tick(&cv.fe, pv[CP_FA], pv[CP_FD], sus_f, pv[CP_AR], (int32_t)cv.gate, vt);   /* (its release the amp's: a
                                                 * filter's own release was masked by the amp's, 0.3 dB) */
    env_tick(&cv.ae, pv[CP_AA], pv[CP_AD], sus_a, pv[CP_AR], (int32_t)cv.gate, vt);
    fenv = cv.fe.level >> 9;                    /* Q15 */

    old = cv.lfo_ph;                            /* the LFO, free running */
    cv.lfo_ph += LFO_INC[pv[CP_LFO_RATE] & 127u];
    if (cv.lfo_ph < old) { cv.lfo_a = cv.lfo_b; cv.lfo_b = xorshift(&cv.rnd1); }
    lfo = cv_lfo_shape(cv.lfo_ph, pv[CP_LFO_SHAPE]);

    /* vintage: a slow random walk on each oscillator's pitch */
    cv.drift[0] += (int32_t)(xorshift(&cv.rnd1) & 31u) - 16;
    cv.drift[0] -= cv.drift[0] >> 11;
    cv.drift[1] += (int32_t)(xorshift(&cv.rnd2) & 31u) - 16;
    cv.drift[1] -= cv.drift[1] >> 11;

    /* pitch, Q8 semitones: the gliding base, then the offsets */
    d = cv_bend8 + ((lfo * (int32_t)cv_mod * 4) >> 15);   /* the mod wheel's vibrato */
    ld = (int32_t)pv[CP_LFO_DEPTH] * (int32_t)pv[CP_LFO_DEPTH] >> 7;   /* the depth, squared (fine where it is little) */
    dest = pv[CP_LFO_DEST];
    lfo_to = dest == CD_PITCH ? (lfo * ld * 24) >> 15 : 0;
    p1 = (cv.pitch16[0] >> 8) + d + CV_FOOT_SEMI[pv[CP_O1_FOOT] & 3u] * 256
       + ((CV_VINT_TUNE8[0] * vint) >> 7) + ((cv.drift[0] * vint) >> 10) + ((cv.nv_tune[0] * vint) >> 7)
       + lfo_to;
    p2 = (cv.pitch16[1] >> 8) + d + CV_FOOT_SEMI[pv[CP_O2_FOOT] & 3u] * 256 + ((int32_t)pv[CP_O2_FINE] - 64) * 2
       + ((fenv * ((int32_t)pv[CP_FENV_O2] - 64) * 96) >> 15)
       + ((CV_VINT_TUNE8[1] * vint) >> 7) + ((cv.drift[1] * vint) >> 10) + ((cv.nv_tune[1] * vint) >> 7)
       + lfo_to;
    cv.inc1 = pitch_inc(p1);
    cv.inc2 = pitch_inc(p2);
    {                                           /* (the screen's travel) */
        int32_t w1 = pv[CP_O1_WAVE] ? cv_lvl1(pv[CP_MIX]) : 0, w2 = pv[CP_O2_WAVE] ? cv_lvl2(pv[CP_MIX]) : 0;
        cv_ui_pitch8 = w1 + w2 ? (p1 * w1 + p2 * w2) / (w1 + w2) : (p1 + p2) >> 1;
    }
    d = dest == CD_PWM ? lfo * ld : 0;
    cv.pw1 = cv_pw_mod(((uint32_t)pv[CP_O1_PW] << 25) + (1u << 24), d);
    cv.pw2 = cv_pw_mod(((uint32_t)pv[CP_O2_PW] << 25) + (1u << 24), d);

    /* cutoff, Q8 semitones. Key tracking follows the middle of the two oscillators' (gliding) pitches. */
    cv_slew(&cv.cut_sm, pv[CP_CUTOFF]);
    cv_slew(&cv.reso_sm, pv[CP_RESO]);
    kp = ((cv.pitch16[0] + cv.pitch16[1]) >> 9) - 60 * 256;
    cut = cv.cut_sm + 8 * 256 + ((fenv * ((int32_t)pv[CP_FENV_AMT] - 64) * 390) >> 15)
        + ((kp * pv[CP_KEYTRK] * 2) >> 8) + (((int32_t)cv.vel - 64) * pv[CP_VEL_FLT] >> 1)
        + (dest == CD_CUT ? (lfo * ld * 97) >> 15 : 0)
        + ((CV_VINT_CUT8 * vint) >> 7) + ((cv.drift[0] * vint) >> 7) + ((cv.nv_cut * vint) >> 7);
    {   /* RESO's turn bent up, r + 0.41 r (1 - r) (Q12): the peak grows from the middle (straight, half the change came
         * past 99); the ladder's k 0..4.45, so it sings from ~90 % (k ~4.17, as heard on the FM-1) and the top is a
         * tone, not a scream (k 4.8 shrieked past 92 %, the author) */
        int32_t r = cv.reso_sm * 4096 / (127 * 256), rs = r + ((r * (4096 - r)) >> 12) * 41 / 100;
        reso_k = 8192 - rs * 8400 / 4096;
        /* FILTER FM: OSC2 moves the cutoff at audio rate between two coefficient sets, mixed per sample by OSC2's
         * level (the coefficient, not the note: g's swing is linear, as an analog filter's FM input before its
         * exponential converter is not, and cheap). Down by D (0..48 semitones, the knob squared), up by
         * 12 log2(2 - 2^(-D/12)) (~ 12 D / (D + 8.5), within a semitone), so the mean of g stays where the cutoff
         * is: the knob adds grit, not brightness */
        int32_t d8 = ((int32_t)pv[CP_FFM] * (int32_t)pv[CP_FFM] * 195) >> 8, up8 = 3072 * d8 / (d8 + 2176);
        cv.ffm = d8 > 0;
        if (pv[CP_FTYPE] == CF_LP24 || pv[CP_FTYPE] == CF_DIODE) {
            int32_t k10 = rs * 4557 / 4096;
            if (pv[CP_FTYPE] == CF_DIODE) k10 = clampi(k10 + 900, 0, 4557);   /* pre-fed diode bite, exact zero-delay k */
            lad_coef(&cv.lc, cut + up8, k10);
            if (cv.ffm) lad_coef(&cv.lc2, cut - d8, k10);
        } else {
            svf_coef(&cv.c, cut + up8, reso_k);
            if (cv.ffm) svf_coef(&cv.c2, cut - d8, reso_k);
        }
    }

    /* amp */
    velg = 32767 - ((((127 - (int32_t)cv.vel) * (int32_t)pv[CP_VEL_AMP]) >> 7) * 258);
    cv.amp0 = cv.amp1;
    a = (int32_t)((int64_t)(cv.ae.level >> 9) * velg >> 15);
    cv.amp1 = (a * ((pv[CP_VOLUME] * pv[CP_VOLUME]) >> 2)) >> 12;
    cv_ui_level = cv.amp1;

    /* the drive stage's slow part: the last block's input peak into a follower (~1.5 ms up, ~95 ms down: the screen's
     * point), the bias slewed (~1.5 ms) so a turn does not click; tanh(bias) and 1 / tanh'(bias) keep the curve
     * through 0 at a slope of 1 */
    {
        int32_t pk = cv.pk, d2, g, b;
        cv_slew(&cv.drv_sm, pv[CP_DRIVE]);
        d2 = (cv.drv_sm * cv.drv_sm) >> 8;      /* (DRIVE squared, Q8: at rest the same gain as from the byte) */
        g = 4096 + d2 * 240 / 16129;            /* 1 .. 16 into the drive stage */
        cv.drv = g;
        cv.pk = 0;
        cv.env_f += (pk - cv.env_f) >> (pk > cv.env_f ? 2 : 8);
        b = (127 * 129 >> 4) * (g >> 4) >> 4;   /* BIAS's top: 0.5 x DRIVE's gain (the tilt before the gain, so it
                                                 * bites at any drive), 1 at most, and BIAS the whole turn up to it
                                                 * (it stopped at 1: past ~53 at DRIVE 64 the knob did nothing) */
        b = (b < 32768 ? b : 32768) * (int32_t)pv[CP_BIAS] / 127;
        cv.beta += (b - cv.beta) >> 2;
        cv.tb = softclip(cv.beta);
        cv.comp = (int32_t)((4096u << 15) / (uint32_t)(32768 - ((cv.tb * cv.tb) >> 15) * 4096 / g));   /* (the slope
                                                 * made up in full at x1, less as the drive squares the wave off) */
    }
}

static int cv_quiet(void) { return cv.ae.stage == E_IDLE && !cv.gate && !cv.amp0 && !cv.amp1; }

/* the filters' coefficients drawn across a control block: *now from the last block's (from), *d the step a sample
 * (CTL = 16 steps: to, but for the last bits, which the block's end sets) */
static inline void lad_draw(lad_coef_t *now, lad_coef_t *d, const lad_coef_t *from, const lad_coef_t *to)
{
    *now = *to;
    now->G = from->G; now->G2 = from->G2; now->G3 = from->G3; now->G4 = from->G4; now->inv = from->inv;
    d->G = (to->G - from->G) >> 4; d->G2 = (to->G2 - from->G2) >> 4; d->G3 = (to->G3 - from->G3) >> 4;
    d->G4 = (to->G4 - from->G4) >> 4; d->inv = (to->inv - from->inv) >> 4;
}
static inline void svf_draw(svf_coef_t *now, svf_coef_t *d, const svf_coef_t *from, const svf_coef_t *to)
{
    *now = *to;
    now->a1 = from->a1; now->a2 = from->a2; now->a3 = from->a3;
    d->a1 = (to->a1 - from->a1) >> 4; d->a2 = (to->a2 - from->a2) >> 4; d->a3 = (to->a3 - from->a3) >> 4;
}
static inline int32_t cv_mixc(int32_t lo, int32_t hi, int32_t u)   /* FILTER FM: lo .. hi by u (0..32767) */
{
    return lo + (int32_t)(((int64_t)(hi - lo) * u) >> 15);
}

/* the samples of one control block into out (stereo frames, mono in both) */
static void cv_render_block(int32_t *out)
{
    const uint8_t *pv = cv_p->v;
    uint32_t i, inc1 = cv.inc1, inc2 = cv.inc2, pw1 = cv.pw1, pw2 = cv.pw2, d1 = inc1 >> 15, d2 = inc2 >> 15;
    uint32_t w1 = pv[CP_O1_WAVE], w2 = pv[CP_O2_WAVE], sy = pv[CP_SYNC], ft = pv[CP_FTYPE];
    uint32_t is_lad = ft == CF_LP24 || ft == CF_DIODE, is_diode = ft == CF_DIODE;
    uint32_t xq = (uint32_t)((pv[CP_XMOD] * pv[CP_XMOD]) >> 7);
    int32_t ffm = cv.ffm, amp0 = cv.amp0, da = cv.amp1 - cv.amp0, o2n = cv.o2_out;
    int32_t l1 = cv_lvl1(pv[CP_MIX]), l2 = cv_lvl2(pv[CP_MIX]);
    int32_t ln = (pv[CP_NOISE] * pv[CP_NOISE]) >> 7, pink = pv[CP_NOISE_TYPE] == CNZ_PINK;
    int32_t drv = cv.drv;                       /* 1 .. 16 into the drive stage (cv_block) */
    int32_t beta = cv.beta, tb = cv.tb, comp = cv.comp, pk = cv.pk;
    int32_t sub_target = w1 ? (int32_t)pv[CP_SUB] * CV_LVL * 256 / 127 : 0;
    int32_t hw1 = (w1 & OSC_SAW ? -65536 : 0) + (w1 & OSC_PLS ? -65536 : 0);
    int32_t hw2 = (w2 & OSC_SAW ? -65536 : 0) + (w2 & OSC_PLS ? -65536 : 0);
    int64_t lim = (int64_t)inc1 - (inc1 >> 4);  /* X-MOD's limit, even both ways: the step never below inc/16 */
    lad_coef_t lh = {0}, ll = {0}, dh = {0}, dl = {0};   /* the ladder's coefficients now (high, low: FILTER FM) and their steps */
    svf_coef_t sh = {0}, sl = {0}, ds = {0}, dsl = {0};   /* the SVF's (all set: the compiler cannot see which runs) */
    if (cv.drawn != is_lad + 1u) {              /* (from silence, or the other filter: from the targets) */
        cv.lr = cv.lc; cv.lr2 = cv.lc2; cv.cr = cv.c; cv.cr2 = cv.c2;
    }
    if (is_lad) {                               /* (FILTER FM just on: its low set from its target) */
        lad_draw(&lh, &dh, &cv.lr, &cv.lc);
        if (ffm) lad_draw(&ll, &dl, cv.ffm_was ? &cv.lr2 : &cv.lc2, &cv.lc2);
    } else {
        svf_draw(&sh, &ds, &cv.cr, &cv.c);
        if (ffm) svf_draw(&sl, &dsl, cv.ffm_was ? &cv.cr2 : &cv.c2, &cv.c2);
    }
    cv.ffm_was = (uint32_t)ffm;
    for (i = 0; i < CTL; i++) {
        int32_t s1, s2, mix, lp, bp, hp, y, rt = -1;
        uint32_t ie = inc1;
        if (xq) {                               /* OSC2 -> OSC1 linear FM. OSC1 keeps its pitch (the mean of the term
                                                 * 0: tests/voice_test.c, within 0.5 cent): the source is OSC2's
                                                 * finished sample (its BLEP whole: the open one carries part of a
                                                 * correction, always one way, and pulled OSC1 up to +33 cents at C7),
                                                 * its DC out as an analog FM input's coupling takes it (~0.9 Hz: a
                                                 * pulse's width off the middle pulled ~-13 cents), the term rounded
                                                 * (floored twice: ~-3 cents) and limited evenly both ways (one-sided,
                                                 * the limit pulled up to +0.7 cent at XMOD 127) */
            int32_t x;
            int64_t m;
            cv.xm_dc += ((o2n << 8) - cv.xm_dc + (1 << 12)) >> 13;   /* (rounded: floored, it settled low, and that
                                                 * pulled OSC1 up to +0.6 cent) */
            x = o2n - ((cv.xm_dc + 128) >> 8);
            m = ((int64_t)inc1 * (x * (int32_t)xq) + (1 << 21)) >> 22;   /* (limited before it narrows: BOTH's
                                                 * peak at the top note is past 2^31) */
            if (m > lim) m = lim;
            if (m < -lim) m = -lim;
            ie = (uint32_t)((int64_t)inc1 + m);
            d1 = ie >> 15;
        }
        s1 = osc_step(&cv.o1, ie, d1, pw1, w1, hw1, -1);
        if (sy && cv.o1.ph < ie && d1)          /* hard sync: OSC1's wrap resets OSC2 */
            rt = (int32_t)(cv.o1.ph / d1);
        s2 = osc_step(&cv.o2, inc2, d2, pw2, w2, hw2, rt);
        o2n = s2;
        {                                       /* the drive stage: DRIVE's gain, the curve(s), never a hard clip */
            int32_t m1 = s1 * l1, m2 = s2 * l2, u, a, yd;
            if (sub_target || cv.sub_gain) {   /* the sub's level glides (~3 ms); it follows OSC1's pitch before
                                                 * cross modulation, even with BLEND fully right (its own phase: no
                                                 * BLEP, no delay to match) */
                int32_t diff = sub_target - cv.sub_gain;
                cv.sub_gain += (diff > -128 && diff < 128) ? diff : diff >> 7;
                m1 += (sine(cv.sub_ph) * cv.sub_gain) >> 8;
            }
            cv.sub_ph += inc1 >> 1;
            if (ln) {                           /* (the noise on OSC2's side) */
                int32_t w = (int32_t)(xorshift(&cv.rnd1) >> 16) - 32768;
                if (pink) {                     /* Kellet's economy pink (three one-poles, Q15), x 11/32: as loud as
                                                 * the white (RMS, host-measured 2.97 x before) */
                    int32_t *b = cv.pink;
                    b[0] += ((w * 3246) >> 15) - ((b[0] * 77) >> 15);
                    b[1] += ((w * 9716) >> 15) - ((b[1] * 1212) >> 15);
                    b[2] += ((w * 34494) >> 15) - ((b[2] * 14090) >> 15);
                    w = ((b[0] + b[1] + b[2] + ((w * 6056) >> 15)) * 11) >> 5;
                }
                m2 += w * ln;
            }
            /* Return the previous filtered sample after DC rejection. Bipolar around 64: positive fattens and boosts
             * sub, negative sharpens and brightens. Limit the return to one oscillator's peak for headroom. */
            if (pv[CP_FEEDBACK] != 64u || cv.feedback) {
                int32_t target = ((int32_t)pv[CP_FEEDBACK] - 64) * 512;
                int32_t diff = target - cv.feedback;
                cv.feedback += (diff > -128 && diff < 128) ? diff : diff >> 7;
                m1 += ((clampi(cv.dk_y, -32767, 32767) * (cv.feedback >> 1)) >> 14) * CV_LVL;
            }
            u = (((((m1 + m2) >> 10) * drv) >> 9) * 85) >> 8;   /* Q15 of the curve: 1.0 = 98304 at the mixer x the gain */
            a = u < 0 ? -u : u;
            if (a > pk) pk = a;
            yd = ((tanh_adaa(&cv.sh, u + beta) - tb) * comp) >> 12;
            yd *= 3;                            /* (the curve's full scale: 98301, as the filter expects) */
            cv.dc_y += yd - cv.dc_x - ((cv.dc_y + 256) >> 9);   /* the DC blocker, ~14 Hz (rounded: floored, it left
                                                 * +256, twice over with the knee's) */
            cv.dc_x = yd;
            mix = cv.dc_y;
        }
        if (is_lad) {                           /* the coefficients a step on (drawn across the block from the last
                                                 * block's: a sweep at full RESO stepped them 2756 times a second,
                                                 * spurs at -68 dBc, -83 drawn: docs/research/hifi-voice.md 2.4) */
            lh.G += dh.G; lh.G2 += dh.G2; lh.G3 += dh.G3; lh.G4 += dh.G4; lh.inv += dh.inv;
            if (ffm) {                          /* FILTER FM: this sample's, from the low set (OSC2 at its bottom) to
                                                 * the high one (at its top) */
                int32_t u = (clampi(s2, -32768, 32767) + 32768) >> 1;   /* (0..32767) */
                lad_coef_t c = lh;
                ll.G += dl.G; ll.G2 += dl.G2; ll.G3 += dl.G3; ll.G4 += dl.G4; ll.inv += dl.inv;
                c.G = cv_mixc(ll.G, lh.G, u);
                c.G2 = cv_mixc(ll.G2, lh.G2, u);
                c.G3 = cv_mixc(ll.G3, lh.G3, u);
                c.G4 = cv_mixc(ll.G4, lh.G4, u);
                c.inv = cv_mixc(ll.inv, lh.inv, u);
                y = is_diode ? lad_diode_step(&c, &cv.lad, mix) : lad_step(&c, &cv.lad, mix);
            } else y = is_diode ? lad_diode_step(&lh, &cv.lad, mix) : lad_step(&lh, &cv.lad, mix);
        } else {
            sh.a1 += ds.a1; sh.a2 += ds.a2; sh.a3 += ds.a3;
            if (ffm) {
                int32_t u = (clampi(s2, -32768, 32767) + 32768) >> 1;
                svf_coef_t c = sh;
                sl.a1 += dsl.a1; sl.a2 += dsl.a2; sl.a3 += dsl.a3;
                c.a1 = cv_mixc(sl.a1, sh.a1, u);
                c.a2 = cv_mixc(sl.a2, sh.a2, u);
                c.a3 = cv_mixc(sl.a3, sh.a3, u);
                svf_step(&c, &cv.f, mix, &lp, &bp, &hp);
            } else svf_step(&sh, &cv.f, mix, &lp, &bp, &hp);
            y = ft == CF_HP12 ? hp : ft == CF_BP12 ? bp + (bp >> 1) : ft == CF_NOTCH ? lp + hp : lp;
        }
        y = sat_knee(y);
        cv.dk_y += y - cv.dk_x - ((cv.dk_y + 256) >> 9);   /* (the knee bends a tilted wave unevenly: DC again) */
        cv.dk_x = y;
        y = cv.dk_y;
        y = (y * (amp0 + ((da * (int32_t)i) >> 4))) >> 15;
        out[2u * i] += y;
        out[2u * i + 1u] += y;
    }
    cv.pk = pk;
    cv.o2_out = o2n;
    cv.lr = cv.lc; cv.lr2 = cv.lc2;             /* (the block's end: the targets, exactly) */
    cv.cr = cv.c; cv.cr2 = cv.c2;
    cv.drawn = is_lad + 1u;
}

/* n frames (a multiple of CTL) of the voice, added into out */
static void cv_render(int32_t *out, uint32_t n)
{
    uint32_t b;
    for (b = 0; b < n; b += CTL) {
        cv_blk = b;
        cv_block();
        if (cv_quiet()) { cv.amp0 = cv.amp1 = 0; cv.drawn = 0; continue; }   /* silent: the oscillators rest */
        cv_render_block(out + 2u * b);
    }
}
