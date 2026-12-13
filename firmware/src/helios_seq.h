/* SPDX-License-Identifier: GPL-3.0-only */
/* Helios: the step sequencer (specs/voice.md#sequencer). One pattern of up to 16 steps; a step is a note, two notes
 * (OSC1 the lower, OSC2 the higher, as the paraphony plays two keys) or a rest. While it plays, the voice plays its
 * steps instead of the held notes, and a note struck moves the whole pattern: its first note goes to the note struck
 * (the transposition stays until the next note or a new start).
 *
 *   STEPS     1..16: the pattern's length
 *   GATE      1..100 % of a step; under 100 each step strikes the envelopes again, 100 ties the steps (legato)
 *   RATE      1/4 .. 1/32 of the tempo (ARP's list and ticks, helios_arp.h)
 *
 * It steps only on the transport's grid (kit_clock.h): our own tempo when SEQ started it, or a MIDI master's. With
 * the transport stopped it is silent and starts again from step 1. Runs in the audio ISR once a control block; pure C
 * (tests/notes_test.c runs it on the host). The main loop writes the pattern only while it is stopped. */
#pragma once
#include <stdint.h>
#include "helios_notes.h"

#define SEQ_N 16u                               /* steps at most */
#define SEQ_REST 0xFFu                          /* a step with no note */

typedef struct {
    /* the app writes (the main loop, or the ISR before cv_render) */
    volatile uint32_t on, len, gate, rate;      /* len 1..SEQ_N; gate 1..100 %; rate an index into ARP_TICKS */
    volatile uint32_t step_len;                 /* frames a step (the gap's place) */
    volatile uint32_t running;                  /* the transport runs: steps come */
    uint8_t lo[SEQ_N], hi[SEQ_N];               /* the pattern: lo SEQ_REST is a rest; hi == lo is one note */
    /* its own */
    uint32_t idx, pos, fired;                   /* the step sounding (SEQ_N: none yet), frames since it, steps fired */
    int32_t tr;                                 /* the transposition, semitones */
    cn_stack_t out;                             /* what the voice plays: the step's notes, or nothing */
} seq_t;

/* the main loop, while it is off: from the top, no transposition; then on */
static void seq_start(seq_t *s)
{
    s->idx = SEQ_N;
    s->pos = 0;
    s->tr = 0;
    s->out.n = 0;
    s->out.bass = s->out.melody = 0;
    s->on = 1;
}

static uint32_t seq_root(const seq_t *s)        /* the note the transposition counts from: the first step's, or 60 */
{
    uint32_t i, n = s->len < 1u ? 1u : s->len > SEQ_N ? SEQ_N : s->len;
    for (i = 0; i < n; i++)
        if (s->lo[i] != SEQ_REST) return s->lo[i];
    return 60u;
}

static uint32_t seq_note(int32_t n)             /* in range, an octave at a time */
{
    while (n > 127) n -= 12;
    while (n < 0) n += 12;
    return (uint32_t)n;
}

/* one control block of `frames`; step: a grid step falls in it; ons: notes struck in it, the latest on top of h.
 * Returns what the voice plays */
static const cn_stack_t *seq_block(seq_t *s, const cn_stack_t *h, uint32_t frames, uint32_t step, uint32_t ons)
{
    uint32_t len = s->len < 1u ? 1u : s->len > SEQ_N ? SEQ_N : s->len, sl = s->step_len ? s->step_len : 1u, i;
    if (ons && h->n) s->tr = (int32_t)h->note[h->n - 1u] - (int32_t)seq_root(s);
    if (!s->running) { s->idx = SEQ_N; s->pos = 0; s->out.n = 0; return &s->out; }   /* (stopped: from the top) */
    s->pos += frames;
    if (step) {
        s->idx = s->idx >= SEQ_N ? 0u : (s->idx + 1u) % len;
        s->pos = 0;
        i = s->idx;
        if (s->lo[i] == SEQ_REST) s->out.n = 0;
        else {
            s->out.note[0] = (uint8_t)seq_note((int32_t)s->lo[i] + s->tr);
            s->out.note[1] = (uint8_t)seq_note((int32_t)(s->hi[i] == SEQ_REST ? s->lo[i] : s->hi[i]) + s->tr);
            s->out.vel[0] = s->out.vel[1] = 100;
            s->out.n = s->out.note[1] != s->out.note[0] ? 2u : 1u;
            s->fired++;
        }
    } else if (s->gate < 100u && s->pos >= sl * s->gate / 100u) s->out.n = 0;   /* the gap: the envelopes let go */
    return &s->out;
}
