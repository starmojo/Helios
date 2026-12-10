/* SPDX-License-Identifier: GPL-3.0-only */
/* Helios: the arpeggiator (specs/voice.md#arpeggiator). It sits between the held notes (helios_notes.h: the keys,
 * MIDI, the pedal, HOLD) and the voice: while it is on, the voice plays one note of the arpeggio at a time, and the
 * held notes only make the arpeggio. The modes, the rates and the page follow Meldream's ARP (the author's), so the
 * two play alike.
 *
 *   MODE      UP, DOWN, UP+DN (the ends once), RANDOM, PLAYED (the order the keys were struck)
 *   RATE      1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32 of the tempo (GLOBAL's, or a MIDI clock's)
 *   OCTAVES   1..4: the notes, then the same an octave up, and so on
 *   GATE      1..100 % of a step; under 100 each step strikes the envelopes again, 100 ties the steps (legato)
 *
 * The first key starts the arpeggio at once, from its first note. Then it steps on its own every step_len frames;
 * while a master's transport runs (synced), on the master's ticks instead (arp_block's step), so it stays on the
 * DAW's grid. A grid step less than half a step after the last one is skipped: a key struck just before the beat
 * does not flam. Runs in the audio ISR once a control block; pure C (tests/notes_test.c runs it on the host). */
#pragma once
#include <stdint.h>
#include "helios_notes.h"

enum { ARP_UP, ARP_DOWN, ARP_UPDN, ARP_RANDOM, ARP_PLAYED, ARP_NMODE };
#define ARP_NRATE 6u
static const uint8_t ARP_TICKS[ARP_NRATE] = {24, 12, 8, 6, 4, 3};   /* a step in 24ths of a quarter (kit_clock.h's
                                                 * ticks): 1/4 1/8 1/8T 1/16 1/16T 1/32 */

typedef struct {
    /* the app writes (the main loop, or the ISR before cv_render) */
    volatile uint32_t on, mode, rate, oct, gate;   /* oct 1..4; gate 1..100 % */
    volatile uint32_t step_len;                 /* frames a step */
    volatile uint32_t synced;                   /* 1: the steps come from arp_block's step (a master's ticks) */
    /* its own */
    uint32_t pos, idx, was_n, rnd, fired;       /* fired: counts the steps (the screen) */
    cn_stack_t out;                             /* what the voice plays: the step's note, or nothing in the gap */
} arp_t;

/* the arpeggio's k-th note (0 .. n x OCT - 1) as MODE walks it */
static uint32_t arp_pick(arp_t *a, const cn_stack_t *h, uint32_t *vel)
{
    uint8_t nt[CN_MAX], vl[CN_MAX];
    uint32_t n = h->n, oct = a->oct < 1u ? 1u : a->oct > 4u ? 4u : a->oct, len = n * oct, i, j, k, p, note;
    for (i = 0; i < n; i++) {                   /* by pitch (insertion: 16 notes at most); PLAYED as struck */
        uint8_t x = h->note[i], v = h->vel[i];
        for (j = i; j && a->mode != ARP_PLAYED && nt[j - 1u] > x; j--) { nt[j] = nt[j - 1u]; vl[j] = vl[j - 1u]; }
        nt[j] = x; vl[j] = v;
    }
    switch (a->mode) {
    case ARP_DOWN: k = len - 1u - a->idx % len; break;
    case ARP_UPDN:
        p = len > 1u ? 2u * len - 2u : 1u;
        k = a->idx % p;
        if (k >= len) k = p - k;
        break;
    case ARP_RANDOM:
        a->rnd = a->rnd * 1664525u + 1013904223u;
        k = (a->rnd >> 16) % len;
        break;
    default: k = a->idx % len;                  /* UP, PLAYED */
    }
    note = nt[k % n] + 12u * (k / n);
    while (note > 127u) note -= 12u;
    *vel = vl[k % n];
    return note;
}

/* one control block of `frames`; step: a master's grid step falls in it (synced only). Returns what the voice plays */
static const cn_stack_t *arp_block(arp_t *a, const cn_stack_t *h, uint32_t frames, uint32_t step)
{
    uint32_t fire = 0, len = a->step_len ? a->step_len : 1u, vel, note;
    if (!h->n) { a->was_n = 0; a->out.n = 0; return &a->out; }
    if (!a->was_n) { fire = 1; a->idx = 0; a->pos = 0; }   /* the first key: at once, from the top */
    else {
        a->pos += frames;
        if (a->synced) { if (step && a->pos >= len / 2u) { fire = 1; a->idx++; a->pos = 0; } }
        else if (a->pos >= len) { fire = 1; a->idx++; a->pos = a->pos - len < len ? a->pos - len : 0u; }
    }
    a->was_n = h->n;
    if (fire) {
        note = arp_pick(a, h, &vel);
        a->out.note[0] = (uint8_t)note;
        a->out.vel[0] = (uint8_t)vel;
        a->out.n = 1;
        a->fired++;
    } else if (a->gate < 100u && a->pos >= len * a->gate / 100u) a->out.n = 0;   /* the gap: the envelopes let go */
    return &a->out;
}
