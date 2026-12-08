/* SPDX-License-Identifier: GPL-3.0-only */
/* Chronos: the held notes and the paraphonic assignment (chronos_notes.h), and how the voice takes them
 * (chronos_voice.h): legato envelopes, the shared release, each oscillator's glide with the offsets after it.
 *   cc -O1 -Wall -Ifirmware/src -Ifirmware/gen -o build/host/notes_test tests/notes_test.c && build/host/notes_test */
#include <stdio.h>
#include <string.h>
#include "chronos_voice.h"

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

    memset(&s, 0, sizeof s);                    /* three keys */
    cn_on(&s, 60, 100); cn_on(&s, 64, 100); cn_on(&s, 67, 100);
    expect(&s, 3, 60, 67, "three keys: the middle one sounds on neither");
    cn_off(&s, 64);
    expect(&s, 2, 60, 67, "let go of the middle: nothing moves");
    cn_on(&s, 64, 100);
    cn_off(&s, 60);
    expect(&s, 2, 64, 67, "let go of the lowest: OSC1 to the next lowest");
    cn_on(&s, 60, 100);
    cn_off(&s, 67);
    expect(&s, 2, 60, 64, "let go of the highest: OSC2 to the next highest");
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
    uint32_t kill = 0, ons;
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
}

/* ---- the voice */
static void blocks(uint32_t n) { while (n--) cv_block(); }
static void post_drain(uint32_t on, uint32_t note) { cn_post(on, note, 100); cv_block(); }

static void test_voice(void)
{
    static cv_patch_t p;
    uint32_t i, inc0, prev, dips = 0;
    p = CV_CHRONOS;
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

    /* glide on OSC2 with its footage: from where it is, upwards only, no dip at the start (the offsets after it) */
    p.v[CP_GLIDE2] = 70;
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
    CHECK(cv.inc1 == pitch_inc(60 * 256), "glide: OSC1 (no glide) stayed on C4");
    cn_post(0, 60, 0); cn_post(0, 67, 0);
    blocks(3000);
}

int main(void)
{
    test_stack();
    test_ring();
    test_voice();
    printf("notes: %s\n", fails ? "FAIL" : "ok (one, two, three keys; any let go; ring, panic; legato, release, glide)");
    return fails != 0;
}
