/* SPDX-License-Identifier: GPL-3.0-only */
/* Helios: the held notes and the paraphonic assignment (specs/voice.md#note-assignment).
 *
 * One stack for every source: the panel's keys and MIDI (USB, TRS) arrive through kit_midi.h, which has already
 * applied the sustain pedal, so a note in the stack is one that should sound. The main loop posts note events into a
 * ring (cn_post, cn_post_panic); the audio ISR drains it into the stack (cn_drain) and reads the assignment (cn_assign) once per
 * control block. The ISR owns the stack: the main loop never touches it, so nothing needs a lock.
 *
 *   one key held        both oscillators play it (each at its own footage and detune, helios_voice.h)
 *   two or more         OSC1 the lowest, OSC2 the latest key struck above OSC1 (Erebus rule), or the pinned bass and
 *                       latest melody under HOLD
 *   nothing held        the pitches stay where they were: the shared release keeps sounding them
 *
 * The behaviour and its edge cases follow Terracotta's terra_notes (firmware/src/eng_analog.c). Pure C, no platform:
 * tests/notes_test.c runs it on the host. */
#pragma once
#include <stdint.h>

#ifndef RING_PUBLISH                            /* (one core: the ISR runs whole between two main-loop instructions) */
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
#endif

#define CN_MAX 16u                              /* a 17th pushes out the oldest note except the pinned bass */
#define CN_NO_NOTE 128u

typedef struct {
    uint8_t note[CN_MAX], vel[CN_MAX];          /* in the order they were struck */
    uint8_t bass, melody;                      /* HOLD assignments, MIDI note + 1; zero when unset */
    uint32_t n;
} cn_stack_t;

static void cn_off(cn_stack_t *s, uint32_t note)
{
    uint32_t i, j;
    for (i = j = 0; i < s->n; i++)
        if (s->note[i] != note) { s->note[j] = s->note[i]; s->vel[j] = s->vel[i]; j++; }
    s->n = j;
}

static void cn_on(cn_stack_t *s, uint32_t note, uint32_t vel)
{
    uint32_t i;
    cn_off(s, note);                            /* (struck again: it moves to the top, never twice in the stack) */
    if (s->n == CN_MAX) {
        i = s->bass == s->note[0] + 1u ? 2u : 1u;
        for (; i < CN_MAX; i++) { s->note[i - 1u] = s->note[i]; s->vel[i - 1u] = s->vel[i]; }
        s->n--;
    }
    s->note[s->n] = (uint8_t)note;
    s->vel[s->n] = (uint8_t)vel;
    s->n++;
}

/* the oscillators' notes: returns how many are held; *lo = OSC1's, *hi = OSC2's (untouched when nothing is held) */
static uint32_t cn_assign(const cn_stack_t *s, uint32_t *lo, uint32_t *hi)
{
    uint32_t i, l, h;
    if (!s->n) return 0;
    if (s->bass) {
        *lo = s->bass - 1u;
        *hi = s->melody ? s->melody - 1u : *lo;
        return s->n;
    }
    l = s->note[0];
    for (i = 1; i < s->n; i++)
        if (s->note[i] < l) l = s->note[i];
    h = l;
    for (i = s->n; i-- > 0; )                   /* Erebus 3rd-key rule: latest held note above the bass */
        if (s->note[i] > l) { h = s->note[i]; break; }
    *lo = l;
    *hi = h;
    return s->n;
}

/* ---- main loop -> ISR */
typedef struct { uint8_t on, note, vel, pad; } cn_ev_t;
#define CN_Q 64u
#define CN_PANIC 2u
#define CN_KILL 3u
#define CN_HOLD 4u
#define CN_BASS_ON 5u
#define CN_MELODY_ON 6u
static cn_ev_t cn_q[CN_Q];
static volatile uint32_t cn_qw, cn_qr;

static void cn_post(uint32_t on, uint32_t note, uint32_t vel)   /* (main loop) */
{
    if (cn_qw - cn_qr >= CN_Q) return;          /* a flood: dropped (the ISR drains the ring every block) */
    cn_q[cn_qw % CN_Q].on = (uint8_t)on;
    cn_q[cn_qw % CN_Q].note = (uint8_t)(on == CN_HOLD ? note : note & 127u);
    cn_q[cn_qw % CN_Q].vel = (uint8_t)vel;
    RING_PUBLISH();
    cn_qw++;
}

/* all notes off, in its place among the events: what came before it is gone, what comes after it plays */
static void cn_post_panic(void) { cn_post(CN_PANIC, 0, 0); }
/* KILL: all off as above, and the voice silenced at once (helios_voice.h) */
static void cn_post_kill(void) { cn_post(CN_KILL, 0, 0); }

/* (ISR) the ring into the stack; returns the notes struck, *kill set if a KILL came */
static uint32_t cn_drain(cn_stack_t *s, uint32_t *kill)
{
    uint32_t ons = 0;
    while (cn_qr != cn_qw) {
        cn_ev_t e = cn_q[cn_qr % CN_Q];
        RING_PUBLISH();
        cn_qr++;
        if (e.on == CN_PANIC || e.on == CN_KILL) { s->n = s->bass = s->melody = 0; if (e.on == CN_KILL) *kill = 1; }
        else if (e.on == CN_HOLD) {
            s->bass = e.note < CN_NO_NOTE ? e.note + 1u : 0;
            s->melody = e.vel < CN_NO_NOTE ? e.vel + 1u : 0;
        }
        else if (e.on) {
            cn_on(s, e.note, e.vel);
            if (e.on == CN_BASS_ON) s->bass = e.note + 1u;   /* (a melody already latched keeps OSC2) */
            if (e.on == CN_MELODY_ON) s->melody = e.note + 1u;
            ons++;
        }
        else cn_off(s, e.note);
    }
    return ons;
}
