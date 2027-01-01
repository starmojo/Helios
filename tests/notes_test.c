/* SPDX-License-Identifier: GPL-3.0-only */
/* Helios: the held notes and the paraphonic assignment (helios_notes.h), and how the voice takes them
 * (helios_voice.h): legato envelopes, the shared release, each oscillator's glide with the offsets after it; the
 * arpeggiator (helios_arp.h): its modes and octaves, its steps and gate, the voice playing them; the sequencer
 * (helios_seq.h): its grid, gate, rests, two-note steps and transposition.
 *   cc -O1 -Wall -Ifirmware/src -Ifirmware/gen -o build/host/notes_test tests/notes_test.c && build/host/notes_test */
#include <stdio.h>
#include <string.h>
#include "helios_voice.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void expect(const cn_stack_t *s, uint32_t n, uint32_t lo, uint32_t hi, const char *what)
{
    uint32_t l = 999, h = 999, got = cn_assign(s, &l, &h);
    CHECK(got == n && (!n || (l == lo && h == hi)), "%s: held %u OSC1 %u OSC2 %u, want %u %u %u", what, got, l, h, n, lo, hi);
}

static void test_stack(void)
{
    cn_stack_t s;
    uint32_t i, l = 7, h = 9;

    memset(&s, 0, sizeof s);
    CHECK(cn_assign(&s, &l, &h) == 0 && l == 7 && h == 9, "nothing held: the pitches untouched");
    cn_on(&s, 60, 100);
    expect(&s, 1, 60, 60, "one key: both oscillators");
    cn_on(&s, 67, 100);
    expect(&s, 2, 60, 67, "two keys: lowest OSC1, highest OSC2");
    cn_off(&s, 60);
    expect(&s, 1, 67, 67, "let go of the lower: both on the one left");

    memset(&s, 0, sizeof s);                    /* the order struck does not matter */
    cn_on(&s, 67, 100); cn_on(&s, 60, 100);
    expect(&s, 2, 60, 67, "struck high then low");
    cn_off(&s, 67);
    expect(&s, 1, 60, 60, "let go of the upper");

    memset(&s, 0, sizeof s);                    /* three keys: Erebus rule (OSC1 lowest, OSC2 latest above OSC1) */
    cn_on(&s, 60, 100); cn_on(&s, 64, 100); cn_on(&s, 67, 100);
    expect(&s, 3, 60, 67, "three keys ascending: OSC1 lowest, OSC2 latest above");
    cn_off(&s, 64);
    expect(&s, 2, 60, 67, "let go of the middle: nothing moves");
    cn_on(&s, 64, 100);                         /* 64 struck after 67 while 60+67 held -> OSC2 moves to 64 */
    expect(&s, 3, 60, 64, "three keys descending melody: OSC2 takes latest above OSC1");
    cn_off(&s, 60);
    expect(&s, 2, 64, 67, "let go of the lowest: OSC1 to the next lowest");
    cn_on(&s, 60, 100);
    cn_off(&s, 67);
    expect(&s, 2, 60, 64, "let go of the highest: OSC2 to the remaining note above OSC1");
    cn_off(&s, 64); cn_off(&s, 60);
    expect(&s, 0, 0, 0, "all let go");
    cn_off(&s, 60);
    expect(&s, 0, 0, 0, "a note-off for nothing held");

    memset(&s, 0, sizeof s);                    /* struck again: once in the stack */
    cn_on(&s, 60, 100); cn_on(&s, 60, 90);
    CHECK(s.n == 1 && s.vel[0] == 90, "struck again: one entry, the new velocity (n %u)", s.n);

    memset(&s, 0, sizeof s);                    /* a 17th key pushes out the oldest */
    for (i = 0; i < CN_MAX + 1u; i++) cn_on(&s, 40 + i, 100);
    CHECK(s.n == CN_MAX && s.note[0] == 41, "17 keys: %u held, the oldest %u", s.n, s.note[0]);
    expect(&s, CN_MAX, 41, 40 + CN_MAX, "17 keys: the outer ones");
}

static void test_ring(void)
{
    cn_stack_t s;
    uint32_t i, kill = 0, ons;
    memset(&s, 0, sizeof s);
    cn_post(1, 60, 100); cn_post(1, 67, 100); cn_post(0, 60, 0);
    ons = cn_drain(&s, &kill);
    CHECK(ons == 2 && !kill, "ring: two notes struck (%u), no kill", ons);
    expect(&s, 1, 67, 67, "ring: on on off, in order");
    cn_post(1, 72, 100);
    cn_post_panic();                            /* all notes off, then a new key before the ISR drains */
    cn_post(1, 48, 100);
    cn_drain(&s, &kill);
    expect(&s, 1, 48, 48, "panic: the stack emptied first, the key after it kept");
    CHECK(!kill, "panic is not a kill");
    cn_post_kill();
    cn_drain(&s, &kill);
    expect(&s, 0, 0, 0, "KILL: the stack empty");
    CHECK(kill, "KILL reported");

    cn_post(CN_BASS_ON, 0, 100);
    for (i = 1; i <= CN_MAX; i++) cn_post(CN_MELODY_ON, i, 100);
    cn_drain(&s, &kill);
    expect(&s, CN_MAX, 0, CN_MAX, "HOLD: the pinned bass survives a full stack");
    CHECK(s.note[0] == 0 && s.note[1] == 2, "HOLD: the oldest melody was evicted");
    cn_post(CN_HOLD, CN_NO_NOTE, CN_NO_NOTE);
    cn_post(0, 0, 0);
    cn_drain(&s, &kill);
    expect(&s, CN_MAX - 1u, 2, CN_MAX, "HOLD off: the ordinary outer-note rule applies");

    cn_post_panic();                            /* HOLD: the bass let go, the melody latched, then a new bass */
    cn_post(CN_BASS_ON, 48, 100);
    cn_post(CN_MELODY_ON, 67, 100);
    cn_post(0, 48, 0);
    cn_post(CN_HOLD, CN_NO_NOTE, 67);
    cn_drain(&s, &kill);
    expect(&s, 1, 67, 67, "HOLD: the bass freed, both oscillators on the melody");
    cn_post(CN_BASS_ON, 43, 100);
    cn_drain(&s, &kill);
    expect(&s, 2, 43, 67, "HOLD: a new bass keeps the latched melody on OSC2");
}

/* ---- the voice */
static void blocks(uint32_t n) { while (n--) cv_block(); }
static void post_drain(uint32_t on, uint32_t note) { cn_post(on, note, 100); cv_block(); }

static void test_voice(void)
{
    static cv_patch_t p;
    uint32_t i, inc0, prev, dips = 0;
    p = CV_HELIOS;
    p.v[CP_VINTAGE] = 0;                        /* no drift: exact pitches */
    cv_p = &p;
    memset(&cv, 0, sizeof cv);
    memset(&cv_held, 0, sizeof cv_held);
    cv_init();

    post_drain(1, 60);
    CHECK(cv.gate && cv.ae.stage == E_ATT, "first key: the envelopes start (stage %u)", cv.ae.stage);
    blocks(400);                                /* ~145 ms: past the attack and the decay */
    CHECK(cv.ae.stage == E_SUS, "held: sustain (stage %u)", cv.ae.stage);
    CHECK(cv.inc1 == pitch_inc(60 * 256), "one key: OSC1 at C4, 8'");
    CHECK(cv.inc2 == pitch_inc(48 * 256 + 20), "one key: OSC2 at C3 (16'), +8 cents (fine 74)");
    post_drain(1, 67);
    CHECK(cv.ae.stage == E_SUS && cv.fe.stage == E_SUS, "second key: legato, no retrigger (amp %u filter %u)",
          cv.ae.stage, cv.fe.stage);
    CHECK(cv.inc1 == pitch_inc(60 * 256) && cv.inc2 == pitch_inc(55 * 256 + 20), "C4 + G4: OSC1 C4, OSC2 G3 (16')");
    post_drain(0, 60);
    CHECK(cv.ae.stage == E_SUS, "let go of one of two: still legato");
    CHECK(cv.inc1 == pitch_inc(67 * 256) && cv.inc2 == pitch_inc(55 * 256 + 20), "G4 left: OSC1 G4, OSC2 G3");
    post_drain(0, 67);
    CHECK(!cv.gate && cv.ae.stage == E_REL, "last key let go: the shared release (stage %u)", cv.ae.stage);
    CHECK(cv.inc1 == pitch_inc(67 * 256) && cv.inc2 == pitch_inc(55 * 256 + 20), "release: the pitches stay");
    blocks(3000);
    CHECK(cv.ae.stage == E_IDLE && cv_quiet(), "the release ends");

    /* KILL: silent within one control block, the next key plays again */
    post_drain(1, 60);
    blocks(400);
    CHECK(cv.amp1 > 0, "a key sounds");
    cn_post_kill();
    cv_block();
    CHECK(cv.amp1 == 0 && !cv.gate && cv.ae.stage == E_IDLE, "KILL: amp %d at the end of its block", cv.amp1);
    cv_block();
    CHECK(cv_quiet(), "KILL: quiet a block later");
    post_drain(1, 62);
    CHECK(cv.gate && cv.ae.stage == E_ATT, "after KILL a new key starts the envelopes");
    post_drain(0, 62);
    blocks(3000);

    /* GLIDE (both oscillators): OSC2 with its footage, from where it is, upwards only, no dip at the start (the offsets after it) */
    p.v[CP_GLIDE] = 70;
    post_drain(1, 60);
    blocks(3000);                               /* (it glides down from G3 first: a glide starts where it was) */
    inc0 = prev = cv.inc2;
    CHECK(inc0 == pitch_inc(48 * 256 + 20), "glide: OSC2 settled on C3");
    cn_post(1, 67, 100);
    for (i = 0; i < 4000u; i++) {               /* (1.45 s: the glide is exponential, it lands within 1/1000 semitone) */
        cv_block();
        if (cv.inc2 < prev) dips++;
        prev = cv.inc2;
    }
    CHECK(!dips, "glide C3 -> G3: %u blocks went down", dips);
    CHECK(cv.inc2 == pitch_inc(55 * 256 + 20), "glide: OSC2 arrives on G3");
    CHECK(cv.inc1 == pitch_inc(60 * 256), "glide: OSC1 (its note, the lower, unchanged) stayed on C4");
    cn_post(0, 60, 0); cn_post(0, 67, 0);
    blocks(3000);
}

/* TRIG: MULTI starts the envelopes again at each key struck, from where they are; LEGATO only at the first */
static void test_trigger(void)
{
    static cv_patch_t p;
    int32_t was;
    p = CV_HELIOS;
    p.v[CP_VINTAGE] = 0;
    p.v[CP_ENV_TRIG] = 1;
    cv_p = &p;
    memset(&cv, 0, sizeof cv);
    memset(&cv_held, 0, sizeof cv_held);
    cv_init();
    cn_post(CN_BASS_ON, 48, 100); cv_block();   /* HOLD's bass, then a melody over it */
    blocks(2000);
    was = cv.ae.level;
    CHECK(cv.ae.stage == E_SUS && cv.fe.stage == E_SUS, "MULTI: the bass settles");
    cn_post(CN_MELODY_ON, 60, 50); cv_block();
    CHECK(cv.ae.stage != E_SUS && cv.fe.stage != E_SUS, "MULTI: a melody note attacks over the bass (amp %u filter %u)", cv.ae.stage, cv.fe.stage);
    CHECK(cv.ae.level > was && cv.vel == 50, "MULTI: from where the level is, with its own velocity");
    CHECK(cv.inc1 == pitch_inc(48 * 256), "MULTI: the bass stays on OSC1");
    blocks(2000);
    CHECK(cv.ae.stage == E_SUS, "MULTI: once a key, then sustain");
    post_drain(0, 60);
    CHECK(cv.gate && cv.ae.stage == E_SUS && cv.fe.stage == E_SUS, "MULTI: letting go of one key does not attack");
    p.v[CP_ENV_TRIG] = CT_LEGATO;
    cn_post(CN_MELODY_ON, 62, 100); cv_block();
    CHECK(cv.ae.stage == E_SUS && cv.fe.stage == E_SUS, "LEGATO: no attack over a held key");
    p.v[CP_ENV_TRIG] = CT_FILT;                 /* FILT: filter envelope retriggers, amp holds steady */
    was = cv.ae.level;
    cn_post(CN_MELODY_ON, 64, 80); cv_block();
    CHECK(cv.fe.stage != E_SUS && cv.ae.stage == E_SUS && cv.ae.level == was && cv.vel == 80,
          "FILT: filter attacks while amp stays steady (amp %u filter %u)", cv.ae.stage, cv.fe.stage);
    blocks(2000);
    p.v[CP_ENV_TRIG] = CT_MULTI;                /* ARP: its steps and GATE strike, not the keys */
    memset(&cv_arp, 0, sizeof cv_arp);
    cv_arp.oct = 1; cv_arp.gate = 100; cv_arp.step_len = 44100u * 10u; cv_arp.on = 1;   /* (one long step) */
    blocks(2000);
    CHECK(cv.ae.stage == E_SUS, "ARP: the step holds (stage %u)", cv.ae.stage);
    cn_post(1, 67, 100); cv_block();
    CHECK(cv.ae.stage == E_SUS && cv.fe.stage == E_SUS, "ARP: a key added does not attack by itself");
    cv_arp.on = 0;
    cn_post_panic(); blocks(3000);
}

/* ---- the arpeggiator */
static void arp_walk(uint32_t mode, uint32_t oct, const uint8_t *want, uint32_t n, const char *what)
{
    static arp_t a;
    cn_stack_t h;
    uint32_t i, v, got;
    memset(&a, 0, sizeof a);
    memset(&h, 0, sizeof h);
    cn_on(&h, 64, 100); cn_on(&h, 60, 90); cn_on(&h, 67, 80);   /* struck E, C, G */
    a.mode = mode; a.oct = oct;
    for (i = 0; i < n; i++) {
        a.idx = i;
        got = arp_pick(&a, &h, &v);
        CHECK(got == want[i], "%s: step %u plays %u, want %u", what, i, got, want[i]);
    }
}

static void test_arp(void)
{
    static const uint8_t UP[] = {60, 64, 67, 60, 64}, DOWN[] = {67, 64, 60, 67}, UPDN[] = {60, 64, 67, 64, 60, 64, 67},
                         PLAYED[] = {64, 60, 67, 64}, UP2[] = {60, 64, 67, 72, 76, 79, 60};
    static cv_patch_t p;
    static arp_t a;
    cn_stack_t h;
    const cn_stack_t *o;
    uint32_t i, steps = 0, gaps = 0, was = 1, notes[8] = {0};
    arp_walk(ARP_UP, 1, UP, 5, "UP");
    arp_walk(ARP_DOWN, 1, DOWN, 4, "DOWN");
    arp_walk(ARP_UPDN, 1, UPDN, 7, "UP+DN (the ends once)");
    arp_walk(ARP_PLAYED, 1, PLAYED, 4, "PLAYED (as struck)");
    arp_walk(ARP_UP, 2, UP2, 7, "UP over two octaves");

    /* its steps: at once on the first key, then every step_len frames, a gap of (100 - GATE) % before each */
    memset(&a, 0, sizeof a);
    memset(&h, 0, sizeof h);
    a.on = 1; a.mode = ARP_UP; a.oct = 1; a.gate = 50; a.step_len = 1600;   /* (100 control blocks a step) */
    o = arp_block(&a, &h, CTL, 0);
    CHECK(!o->n, "nothing held: nothing plays");
    cn_on(&h, 60, 100); cn_on(&h, 67, 100);
    for (i = 0; i < 400u; i++) {
        o = arp_block(&a, &h, CTL, 0);
        if (!i) CHECK(o->n == 1 && o->note[0] == 60, "the first key: its step at once (%u)", o->note[0]);
        if (o->n && (!was || !i)) { if (steps < 8u) notes[steps] = o->note[0]; steps++; }
        if (!o->n && was) gaps++;
        was = o->n;
    }
    CHECK(steps == 4 && gaps == 4, "400 blocks at 100 a step: %u steps, %u gaps (want 4, 4)", steps, gaps);
    CHECK(notes[1] == 67 && notes[2] == 60 && notes[3] == 67, "C G C G: %u %u %u %u", notes[0], notes[1], notes[2], notes[3]);
    a.gate = 100;
    for (i = gaps = 0; i < 400u; i++) if (!arp_block(&a, &h, CTL, 0)->n) gaps++;
    CHECK(!gaps, "GATE 100: the steps tie (%u gaps)", gaps);
    memset(&h, 0, sizeof h);
    CHECK(!arp_block(&a, &h, CTL, 0)->n, "all let go: silent at once");

    /* synced: the master's grid steps; one less than half a step after the start is skipped (no flam) */
    a.synced = 1; a.gate = 50;
    cn_on(&h, 60, 100); cn_on(&h, 64, 100);
    arp_block(&a, &h, CTL, 0);                  /* (the first key: C at once) */
    for (i = 0; i < 10u; i++) arp_block(&a, &h, CTL, 0);
    o = arp_block(&a, &h, CTL, 1);
    CHECK(a.idx == 0, "a grid step 11 blocks after the start: skipped (idx %u)", a.idx);
    for (i = 0; i < 300u; i++) arp_block(&a, &h, CTL, 0);
    CHECK(a.idx == 0, "synced: no step without the grid (idx %u)", a.idx);
    o = arp_block(&a, &h, CTL, 1);
    CHECK(o->n && o->note[0] == 64, "synced: the grid's step plays E (%u)", o->note[0]);

    /* the voice: ARP on, each step strikes the envelopes again, the oscillators on the step's note */
    p = CV_HELIOS;
    p.v[CP_VINTAGE] = 0;
    cv_p = &p;
    memset(&cv, 0, sizeof cv);
    memset(&cv_held, 0, sizeof cv_held);
    cv_init();
    memset(&cv_arp, 0, sizeof cv_arp);
    cv_arp.on = 1; cv_arp.mode = ARP_UP; cv_arp.oct = 1; cv_arp.gate = 50; cv_arp.step_len = 1600;
    cn_post(1, 60, 100); cn_post(1, 67, 100);
    cv_block();
    CHECK(cv.gate && cv.inc1 == pitch_inc(60 * 256) && cv_ui_n == 2, "ARP: C4 first, both keys held (%u)", cv_ui_n);
    blocks(60);
    CHECK(!cv.gate && cv.ae.stage == E_REL, "ARP: the gap lets the envelope go (stage %u)", cv.ae.stage);
    blocks(40);
    CHECK(cv.gate && cv.ae.stage == E_ATT && cv.inc1 == pitch_inc(67 * 256), "ARP: G4 next, struck again (stage %u)", cv.ae.stage);
    cv_arp.on = 0;
    blocks(2);
    CHECK(cv.gate && cv.inc1 == pitch_inc(60 * 256) && cv.inc2 == pitch_inc(55 * 256 + 20), "ARP off: both keys as ever");
    cn_post(0, 60, 0); cn_post(0, 67, 0);
    blocks(3000);
}

static void test_xmod(void)                     /* the step's limit, even both ways: OSC1's pitch kept (tests/voice_test.c) */
{
    static cv_patch_t p;
    int32_t out[2u * CTL] = {0};
    uint32_t k, h, lim;                         /* (h: the note's step) */
    static const int32_t NOTE8[2] = {60 * 256, 131 * 256 + 255};   /* (a middle note, the top) */
    p = CV_HELIOS;
    p.v[CP_XMOD] = 127;
    p.v[CP_O2_WAVE] = CW_BOTH;
    cv_p = &p;
    for (k = 0; k < 2u; k++) {
        memset(&cv, 0, sizeof cv);
        cv.inc1 = pitch_inc(NOTE8[k]);
        h = cv.inc1;
        lim = h - (h >> 4);
        cv.pw2 = 1u << 26;
        cv.o2.ph = UINT32_MAX;                  /* (OSC2 still at BOTH's positive peak) */
        cv.o2_out = osc_naive(cv.o2.ph, cv.pw2, CW_BOTH);
        cv.o2.r[4] = cv.o2.r[5] = cv.o2.r[6] = cv.o2.r[7] = cv.o2_out;   /* (on its way out: OSC_LATE) */
        cv_render_block(out);
        CHECK(cv.o1.ph == (h + lim) * CTL, "X-MOD: a high positive peak stops at the step's limit (%u)", k);
        memset(&cv, 0, sizeof cv);
        cv.inc1 = pitch_inc(NOTE8[k]);
        cv.pw2 = 0xF0000000u;                   /* (and at its negative one: the saw at its bottom, a wide pulse low) */
        cv.o2.ph = 0;
        cv.o2_out = osc_naive(cv.o2.ph, cv.pw2, CW_BOTH);
        cv.o2.r[4] = cv.o2.r[5] = cv.o2.r[6] = cv.o2.r[7] = cv.o2_out;   /* (on its way out: OSC_LATE) */
        cv_render_block(out);
        CHECK(cv.o1.ph == (h - lim) * CTL, "X-MOD: a low negative peak stops at the step's limit (%u)", k);
    }
}

/* ---- the sequencer (helios_seq.h): steps on the grid only, the gate's gap, a tie at 100 %, a two-note step, a rest,
 * the length's wrap, the transposition, stopped silent */
static void test_seq(void)
{
    static seq_t q;
    static cn_stack_t h;
    const cn_stack_t *o;
    memset(&q, 0, sizeof q);
    memset(&h, 0, sizeof h);
    q.len = 3; q.gate = 50; q.step_len = 100; q.running = 1;
    memset(q.lo, SEQ_REST, SEQ_N); memset(q.hi, SEQ_REST, SEQ_N);
    q.lo[0] = q.hi[0] = 48; q.lo[1] = 60; q.hi[1] = 67;   /* (step 2 a rest) */
    seq_start(&q);
    o = seq_block(&q, &h, 16, 0, 0);
    CHECK(o->n == 0, "no grid step yet: silent (%u)", o->n);
    o = seq_block(&q, &h, 16, 1, 0);
    CHECK(o->n == 1 && o->note[0] == 48 && q.idx == 0, "the first grid step: step 1, C3 (n %u note %u)", o->n, o->note[0]);
    o = seq_block(&q, &h, 16, 0, 0); o = seq_block(&q, &h, 16, 0, 0);
    CHECK(o->n == 1, "under half a step: it sounds");
    o = seq_block(&q, &h, 16, 0, 0); o = seq_block(&q, &h, 16, 0, 0);
    CHECK(o->n == 0, "past GATE 50 %%: let go");
    o = seq_block(&q, &h, 16, 1, 0);
    CHECK(o->n == 2 && o->note[0] == 60 && o->note[1] == 67, "step 2: C4 + G4 (n %u)", o->n);
    o = seq_block(&q, &h, 16, 1, 0);
    CHECK(o->n == 0 && q.idx == 2, "step 3: a rest");
    o = seq_block(&q, &h, 16, 1, 0);
    CHECK(o->n == 1 && q.idx == 0, "STEPS 3: round to step 1 (idx %u)", q.idx);
    q.gate = 100;
    o = seq_block(&q, &h, 16, 0, 0); o = seq_block(&q, &h, 16, 0, 0); o = seq_block(&q, &h, 16, 0, 0);
    o = seq_block(&q, &h, 16, 0, 0); o = seq_block(&q, &h, 16, 0, 0); o = seq_block(&q, &h, 16, 0, 0);
    CHECK(o->n == 1, "GATE 100 %%: tied, never let go");
    cn_on(&h, 50, 100);                         /* D3 struck: the first step's C3 to D3 */
    o = seq_block(&q, &h, 16, 1, 1);
    CHECK(q.tr == 2 && o->note[0] == 62 && o->note[1] == 69, "D3 struck: up a whole tone (tr %d, %u %u)", q.tr, o->note[0], o->note[1]);
    q.running = 0;
    o = seq_block(&q, &h, 16, 0, 0);
    CHECK(o->n == 0 && q.idx == SEQ_N, "the transport stopped: silent, from the top again");
}

int main(void)
{
    test_stack();
    test_ring();
    test_voice();
    test_trigger();
    test_arp();
    test_seq();
    test_xmod();
    printf("notes: %s\n", fails ? "FAIL" : "ok (one, two, three keys; any let go; ring, panic; legato, release, glide; the arpeggiator; the sequencer)");
    return fails != 0;
}
