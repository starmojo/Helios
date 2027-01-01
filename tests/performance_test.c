/* SPDX-License-Identifier: GPL-3.0-only */
#define DINGHY_HOST 1
#define main host_main
#include "../firmware/src/helios.c"
#undef main
#include <assert.h>

static void buttons(uint32_t mask)
{
    host_edges = mask & ~fm1_in.buttons;
    host_rel = fm1_in.buttons & ~mask;
    fm1_in.buttons = mask;
    app_loop();
}

static void frames(unsigned n)                  /* HOME drawn n times, 50 ms apart */
{
    while (n--) { fm1_ms += 50; draw_stage(PG_HOME, 0, 0, 0); }
}
/* the lit pixels inside the full eclipse's moon, clear of its rim, the comets' orbits in front and the dust */
static unsigned moon_lit(void)
{
    unsigned lit = 0;
    for (int y = -20; y <= 8; y++)
        for (int x = -16; x <= 16; x++) lit += lum565(fb[(SUN_Y + y) * 240 + SUN_X + x]) > 20u;
    return lit;
}
/* the comets' pixels as red (red well over green and blue) or as icy (blue at least as bright as red), drawn alone */
static unsigned comets_as(int icy)
{
    unsigned n = 0;
    cv_begin(240, STAGE_H, C_GROUND);
    for (uint32_t o = 0; o < 2; o++) { comet_tail(o, 0, 9000); comet_tail(o, 1, 9000); }
    comets(0, 9000);
    comets(1, 9000);
    for (unsigned i = 0; i < STAGE_H * 240; i++) {
        uint32_t c = swap16(cv_px[i]), r = c >> 11, g = c >> 6 & 31u, b = c & 31u;
        if (r + g + b > 24u) n += icy ? b >= r : r > g + 6u && r > b + 8u;
    }
    return n;
}

static uint64_t hall_energy(unsigned blocks, int play)
{
    int32_t buf[2 * HALF_FRAMES];
    uint64_t energy = 0;
    for (unsigned j = 0; j < blocks; j++) {
        for (unsigned i = 0; i < HALF_FRAMES; i++)
            buf[2*i] = buf[2*i+1] = play ? sine(i << 25) / 2 : 0;
        c1_start();
        fx_hall(buf, HALF_FRAMES);
        for (unsigned i = 0; i < 2 * HALF_FRAMES; i++)
            energy += (int64_t)buf[i] * buf[i];
    }
    return energy;
}

/* A key pressed or let go while the screen's DMA runs (app_idle) sounds then, once, not after the frame. */
static void keys_while_drawing(void)
{
    uint32_t w = cn_qw;
    fm1_in.notes = 1u << 7;
    app_idle();
    assert(cn_qw == w);                         /* (outside the drawing the main loop reads them) */
    idle_ok = 1;
    app_idle();
    assert(cn_qw == w + 1 && cn_q[w % CN_Q].on == 1 && cn_q[w % CN_Q].note == 60);
    app_idle();
    idle_ok = 0;
    app_loop();
    assert(cn_qw == w + 1);
    set.oct = 1;                                /* (the octave moved under a held key: its own note ends) */
    fm1_in.notes = 0;
    idle_ok = 1;
    app_idle();
    idle_ok = 0;
    app_loop();
    assert(cn_qw == w + 2 && !cn_q[(w + 1) % CN_Q].on && cn_q[(w + 1) % CN_Q].note == 60);
    assert(!(note_on[0] | note_on[1] | note_on[2] | note_on[3]));
    set.oct = 0;
}

/* Only the rows that changed go to the panel, and the panel always shows the canvas. */
static void check_screen(uint32_t sent)
{
    uint64_t px = host_lcd_px;
    cv_blit_changed();
    assert(host_lcd_px - px == sent);
    for (unsigned i = 0; i < STAGE_H * 240; i++) assert(swap16(fb[i]) == cv_px[i]);
}
static void changed_rows(void)
{
    cv_begin(240, STAGE_H, C_GROUND);
    cv_seen_ok = 0;
    check_screen(240 * STAGE_H);
    check_screen(0);
    cv_pset(120, 17, C_GOLD);
    check_screen(240 * 8);
    cv_pset(0, 0, C_GOLD);
    cv_pset(239, STAGE_H - 1, C_GOLD);
    check_screen(240 * STAGE_H);
    draw_text_box(0, 92, 240, &FONT_S, "UPDATE", C_WHITE, 1);   /* (over the stage: all of it again) */
    cv_begin(240, STAGE_H, C_GROUND);
    check_screen(240 * STAGE_H);
    /* what each page sends with a note held, a frame each 50 ms */
    fm1_in.notes = 1u << 7;
    cv_live.v[CP_CHO_1] = 1;
    cv_live.v[CP_PHS_AMT] = cv_live.v[CP_TRM_DEPTH] = cv_live.v[CP_ROT_AMT] = cv_live.v[CP_SUB] = cv_live.v[CP_FEEDBACK] = cv_live.v[CP_NOISE] = 90;
    app_loop();
    for (unsigned p = 0; p < NPG; p++) {
        int32_t out[2 * HALF_FRAMES];
        uint64_t px = 0;
        if (GLO_PAGE(p)) continue;
        for (unsigned j = 0; j < 24; j++) {
            for (unsigned b = 0; b < 9; b++) { memset(out, 0, sizeof out); app_audio(out, HALF_FRAMES); }
            fm1_ms += 50;
            if (j == 4) px = host_lcd_px;       /* (the page has settled) */
            draw_stage(p, 0, 0, 0);
        }
        printf("%-16s %3u %% of the stage sent a frame\n", PAGE_NAME[p],
               (unsigned)((host_lcd_px - px) * 100 / (20u * 240u * STAGE_H)));
    }
    fm1_in.notes = 0;
    app_loop();
}

/* SUB FEEDBACK: each knob changes the picture at every step, sounding and silent, with OSC1 off too */
static uint32_t subfb_hash(uint32_t p, uint32_t v)
{
    uint32_t h = 2166136261u;
    cv_live.v[CP_SUB] = 40;
    cv_live.v[CP_FEEDBACK] = 104;
    cv_live.v[p] = (uint8_t)v;
    draw_stage(PG_SUBFB, 0, 0, 0);
    for (uint32_t i = 0; i < STAGE_H * 240; i++) h = (h ^ fb[i]) * 16777619u;
    return h;
}
static void check_subfb(void)
{
    static const uint8_t P[2] = {CP_SUB, CP_FEEDBACK};
    cv_patch_t keep = cv_live;
    __typeof__(cv) voice = cv;
    for (uint32_t c = 0; c < 4; c++) {
        cv_live.v[CP_O1_WAVE] = c & 1u ? CW_OFF : CW_SAW;
        if (c & 2u) memset(&cv, 0, sizeof cv);  /* (silent) */
        assert(!!(c & 2u) == !!cv_quiet());
        for (uint32_t k = 0; k < 2; k++)
            for (uint32_t v = 0; v < 127; v++) assert(subfb_hash(P[k], v) != subfb_hash(P[k], v + 1u));
        {
            uint32_t h0 = subfb_hash(CP_ENV_TRIG, CT_LEGATO), h1 = subfb_hash(CP_ENV_TRIG, CT_MULTI), h2 = subfb_hash(CP_ENV_TRIG, CT_FILT);
            assert(h0 != h1 && h1 != h2 && h0 != h2);
        }
    }
    cv = voice;
    cv_live = keep;
}
int main(void)
{
    const uint32_t fx = 1u << BTN_FX, play = 1u << BTN_PLAY, rec = 1u << BTN_REC;
    setvbuf(stdout, NULL, _IONBF, 0);          /* (the lines before a failed assert) */
    script_n = 0;
    end_ms = ~0u;                               /* (the fake platform exits at the script's end) */
    app_init();
    keys_while_drawing();
    changed_rows();
    kill();
    cv_init();
    fm1_ms = 300;
    buttons(fx | play);
    assert(!hold && set.tempo == 120);
    buttons(fx);
    fm1_ms = 900;
    page = PG_SEQ;
    buttons(fx | play);
    buttons(0);
    assert(page == PG_SEQ && !cv_seq.on && !hold && set.tempo == 100);
    clk_ext_quarter = FS / 2;
    clk_last = fm1_ms;
    buttons(fx | play);
    assert(!strcmp(msg, "EXT CLOCK") && set.tempo == 100);
    buttons(0);
    clk_ext_quarter = 0;

    page = PG_SUBFB;
    uint8_t xmod = cv_live.v[CP_XMOD];
    host_enc[ENC_KNOB2] = 5;
    buttons(0);
    assert(page == PG_SUBFB && !cv_live.v[CP_SUB] && cv_live.v[CP_FEEDBACK] == 69 && cv_live.v[CP_XMOD] == xmod);
    pre_t record = {0};
    for (unsigned i = 0; i <= 127; i++) {
        record.v[CP_FEEDBACK] = i;
        record.v[CP_FENV_O2] = i;
        assert(pre_val(&record, CP_FEEDBACK) == 64 && pre_val(&record, CP_FENV_O2) == 64);
        cv_live.v[CP_FEEDBACK] = i;
        cv_live.v[CP_FENV_O2] = i;
        pre_store(&record, &cv_live);
        assert(pre_val(&record, CP_FEEDBACK) == i && pre_val(&record, CP_FENV_O2) == i);
    }
    record.v[CP_FEEDBACK] = record.v[CP_FENV_O2] = 255;
    assert(pre_val(&record, CP_FEEDBACK) == 64 && pre_val(&record, CP_FENV_O2) == 64);
    cv_live.v[CP_FEEDBACK] = cv_live.v[CP_FENV_O2] = 64;
    host_enc[ENC_KNOB3] = 5;                    /* TRIG: LEGATO -> MULTI -> FILT, stored; older bytes -> LEGATO */
    buttons(0);
    assert(cv_live.v[CP_ENV_TRIG] == CT_MULTI);
    pre_store(&record, &cv_live);
    assert(pre_val(&record, CP_ENV_TRIG) == CT_MULTI);
    host_enc[ENC_KNOB3] = 1;
    buttons(0);
    assert(cv_live.v[CP_ENV_TRIG] == CT_FILT);
    pre_store(&record, &cv_live);
    assert(pre_val(&record, CP_ENV_TRIG) == CT_FILT);
    cv_live.v[CP_ENV_TRIG] = CT_LEGATO;
    pre_store(&record, &cv_live);
    assert(!pre_val(&record, CP_ENV_TRIG));
    for (unsigned i = 3; i <= 255; i++) { record.v[CP_ENV_TRIG] = i; assert(!pre_val(&record, CP_ENV_TRIG)); }

    page = PG_HOME;
    static const uint32_t order[] = {1, 3, 0};   /* THROW -> TREMOLO -> FREEZE -> THROW: the rotary is not on REC */
    for (unsigned i = 0; i < 3; i++) {
        buttons(fx | rec);
        assert(set.rec == order[i] && !cv_freeze);
        buttons(0);
    }
    set.rec = 2;                                /* (a stored ROTARY comes back as THROW) */
    set_check();
    assert(!set.rec);
    buttons(fx | rec); buttons(0);
    buttons(fx | rec); buttons(0);
    assert(set.rec == 3);
    cv_live.v[CP_REV_SIZE] = 0;
    static const uint8_t mixes[] = {0, 36, 127};
    for (unsigned m = 0; m < 3; m++) {
        /* REC first, the note just after it, the key let go: the pad stays, at any MIX */
        cv_live.v[CP_REV_MIX] = mixes[m];
        hall_energy(800, 0);
        buttons(rec);
        assert(cv_freeze && !cv_fx_throw && !cv_trm_throw);
        hall_energy(20, 1);                     /* (116 ms in) */
        hall_energy(60, 0);                     /* (the capture over) */
        for (unsigned i = 0; i < hl_sn; i++) assert(!hl_send[i]);
        uint64_t early = hall_energy(120, 0);
        hall_energy(4500, 1);                   /* (26 s; new notes stay out of the pad) */
        for (unsigned i = 0; i < hl_sn; i++) assert(!hl_send[i]);
        uint64_t late = hall_energy(120, 0);
        printf("Freeze at MIX %u: energy after 26 s: %llu -> %llu\n", mixes[m], (unsigned long long)early,
               (unsigned long long)late);
        assert(early && late > early / 2 && late < early * 2);
        buttons(0);
        assert(!cv_freeze);
        hall_energy(800, 0);
        assert(hall_energy(120, 0) < early / 1000 && !hl_fz);
    }
    /* REC with nothing sounding and no note in the window: nothing caught */
    cv_live.v[CP_REV_MIX] = 0;
    hall_energy(800, 0);
    buttons(rec);
    hall_energy(80, 0);
    hall_energy(40, 1);
    hall_energy(5, 0);
    assert(!hall_energy(120, 0));
    buttons(0);
    hall_energy(800, 0);
    cv_live.v[CP_REV_MIX] = 36;

    /* each REC gesture its own look: FREEZE white and starry, TREMOLO pulsing, neither red */
    set.home = HOME_ORIGINAL;
    buttons(rec);
    for (unsigned j = 0; j < 30; j++) { fm1_ms += 50; draw_stage(PG_HOME, 0, 0, 0); }
    unsigned ice = 0, stars = 0;
    for (unsigned i = 0; i < STAGE_H * 240; i++) {
        uint32_t c = fb[i], x = i % 240, y = i / 240;
        int dx = (int)x - SUN_X, dy = (int)y - SUN_Y;
        if (c == C_THROW) assert(0);
        if ((c & 31u) < 8u || (c & 31u) < (c >> 11)) continue;   /* (white or ice: blue as bright as red; gold has
                                                 * little blue) */
        ice++;
        if (dx * dx + dy * dy > 72 * 72) stars++;
    }
    printf("Freeze look: %u white pixels, %u of them stars\n", ice, stars);
    write_ppm_as("build/host/freeze.ppm");
    assert(ice > 400 && stars >= 20 && sun.frost == 16 << 8 && !sun.red);
    buttons(0);
    frames(25);                                 /* (gone in 1.2 s) */
    assert(!sun.frost);
    set.rec = 1;
    cv_live.v[CP_TRM_RATE] = 30;                /* (1.6 Hz: the look follows the tremolo's own phase) */
    buttons(rec);
    static uint16_t peak[STAGE_H * 240];
    trm_ph = 0x40000000u;
    for (unsigned j = 0; j < 20; j++) { fm1_ms += 50; draw_stage(PG_HOME, 0, 0, 0); }
    memcpy(peak, fb, sizeof peak);
    write_ppm_as("build/host/trem.ppm");
    trm_ph = 0xC0000000u;
    fm1_ms += 50;
    draw_stage(PG_HOME, 0, 0, 0);
    unsigned moved = 0;
    for (unsigned i = 0; i < STAGE_H * 240; i++) {
        moved += fb[i] != peak[i];
        assert(fb[i] != C_THROW);
    }
    printf("Tremolo look: %u pixels change over half a cycle\n", moved);
    assert(sun.pulse >> 8 && !sun.red && !sun.frost && moved > 300 && sun.breath == trm_ph);
    cv_live.v[CP_TRM_RATE] = 127;               /* (20 Hz: the look stays at a calm 2 Hz of its own) */
    uint32_t b0 = sun.breath;
    fm1_ms += 50;
    draw_stage(PG_HOME, 0, 0, 0);
    assert(sun.breath - b0 == 200u * 42950u * 50u);
    buttons(0);
    set.rec = 3;
    buttons(fx | rec);
    buttons(0);
    assert(!set.rec && page == PG_HOME);
    cv_live.v[CP_RESO] = cv_live.v[CP_CUTOFF] = cv_live.v[CP_ROT_AMT] = 127;
    frames(25);
    buttons(rec);
    int32_t last = sun.red;
    assert(!last);
    for (unsigned j = 0; j < 8; j++) {          /* DELAY THROW comes in over 0.4 s, no step over a third of it */
        frames(1);
        assert(sun.red > last && sun.red - last < 4096 / 3);
        last = sun.red;
    }
    assert(sun.red == 4096);
    unsigned red = 0;
    for (unsigned i = 0; i < STAGE_H * 240; i++) red += fb[i] == C_THROW;
    assert(red > 200);
    draw_strip(PG_HOME, 0, 0);
    write_ppm_as("build/host/throw.ppm");
    buttons(0);
    for (unsigned j = 0; j < 24; j++) {         /* and goes over 1.2 s */
        frames(1);
        assert(sun.red < last && last - sun.red < 4096 / 10);
        last = sun.red;
    }
    assert(!sun.red);
    buttons(rec);                               /* let go half way in: back from there, no jump */
    frames(4);
    last = sun.red;
    assert(last > 1000 && last < 3000);
    buttons(0);
    frames(1);
    assert(sun.red < last && last - sun.red < 4096 / 10);
    fm1_ms += 5000;                             /* away on another page: over when HOME comes back */
    draw_stage(PG_HOME, 0, 0, 0);
    assert(!sun.red);

    /* the comets burn and freeze with the sun; the moon shows its face with each gesture and is dark without */
    static const uint32_t modes[] = {0, 1, 3};
    cv_live.v[CP_CUTOFF] = 0;
    sun.moon = 0;
    frames(40);                                 /* (the dust gone) */
    assert(!moon_lit() && !comets_as(0) && !comets_as(1));
    for (unsigned m = 0; m < 3; m++) {
        set.rec = modes[m];
        buttons(rec);
        frames(40);
        unsigned face = moon_lit(), fire = comets_as(0), icy = comets_as(1);
        printf("REC %u: moon %u px lit, comets %u px red, %u icy\n", (unsigned)modes[m], face, fire, icy);
        assert(face > 300 && (fire > 30) == (modes[m] == 0) && (icy > 30) == (modes[m] == 3));
        buttons(0);
        frames(40);
        assert(!moon_lit());
    }
    set.rec = 0;

    /* Compare the same two-note attack with OFF (64), positive (127) and negative (0) feedback. */
    cv_live.v[CP_DRIVE] = cv_live.v[CP_SUB] = 127;
    cn_post(1, 48, 100);
    cn_post(1, 55, 100);
    int32_t dry[2 * HALF_FRAMES] = {0}, wet[2 * HALF_FRAMES] = {0}, neg[2 * HALF_FRAMES] = {0};
    cv_live.v[CP_FEEDBACK] = 64;
    cv_render(dry, HALF_FRAMES);
    memset(dry, 0, sizeof dry);
    __typeof__(cv) start = cv;
    cv_render(dry, HALF_FRAMES);
    cv = start;
    cv_live.v[CP_FEEDBACK] = 127;
    cv_render(wet, HALF_FRAMES);
    cv = start;
    cv_live.v[CP_FEEDBACK] = 0;
    cv_render(neg, HALF_FRAMES);
    assert(memcmp(dry, wet, sizeof dry) && memcmp(dry, neg, sizeof dry) && memcmp(wet, neg, sizeof dry));
    cv_live.v[CP_FEEDBACK] = 127;
    for (unsigned j = 0; j < 20; j++) {
        memset(wet, 0, sizeof wet);
        cv_render(wet, HALF_FRAMES);
    }
    msg_t = 0;
    draw_stage(PG_SUBFB, 0, 0, 0);
    draw_strip(PG_SUBFB, 0, 0);
    write_ppm_as("build/host/subfb.ppm");
    check_subfb();
    for (unsigned type = CF_LP24; type <= CF_DIODE; type++) {
        cv_live.v[CP_FTYPE] = type;
        for (unsigned fbv = 0; fbv <= 127; fbv += 127) {
            cv_live.v[CP_FEEDBACK] = fbv;
            for (unsigned j = 0; j < 100; j++) {
                memset(wet, 0, sizeof wet);
                cv_render(wet, HALF_FRAMES);
                for (unsigned i = 0; i < 2 * HALF_FRAMES; i++) assert(abs(wet[i]) < 131072);
            }
        }
    }
    /* ECHO REPEATS past ~80 % self-oscillates on its own (without DELAY THROW) and stays bounded */
    {
        int32_t eb[2 * HALF_FRAMES];
        uint64_t e1 = 0, e2 = 0;
        cv_live = CV_HELIOS;
        cv_live.v[CP_DLY_MIX] = 64;
        cv_live.v[CP_DLY_FB] = 110;             /* ~87 %, past the ~80 % self-oscillation threshold */
        cv_fx_throw = 0;
        for (unsigned b = 0; b < 600; b++) {    /* ~3.5 s: builds up from tape hiss alone */
            memset(eb, 0, sizeof eb);
            fx_echo(eb, HALF_FRAMES);
            for (unsigned i = 0; i < 2 * HALF_FRAMES; i++) {
                assert(abs(eb[i]) < 32768);
                if (b >= 300 && b < 450) e1 += (uint64_t)((int64_t)eb[i] * eb[i]);
                if (b >= 450) e2 += (uint64_t)((int64_t)eb[i] * eb[i]);
            }
        }
        assert(e2 > e1 && e2 > 100000000ULL);
        cv_live.v[CP_DLY_FB] = 50;
    }
    puts("performance ok");
    return 0;
}
