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

int main(void)
{
    const uint32_t fx = 1u << BTN_FX, play = 1u << BTN_PLAY, rec = 1u << BTN_REC;
    setvbuf(stdout, NULL, _IONBF, 0);          /* (the lines before a failed assert) */
    script_n = 0;
    app_init();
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

    page = PG_FEEDBACK;
    uint8_t xmod = cv_live.v[CP_XMOD];
    host_enc[ENC_KNOB1] = 5;
    buttons(0);
    assert(page == PG_FEEDBACK && cv_live.v[CP_FEEDBACK] && cv_live.v[CP_XMOD] == xmod);
    pre_t record = {0};
    for (unsigned i = 0; i <= 127; i++) {
        record.v[CP_FEEDBACK] = i;
        assert(!pre_val(&record, CP_FEEDBACK));
        cv_live.v[CP_FEEDBACK] = i;
        pre_store(&record, &cv_live);
        assert(pre_val(&record, CP_FEEDBACK) == i);
    }
    record.v[CP_FEEDBACK] = 255;
    assert(!pre_val(&record, CP_FEEDBACK));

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
    for (unsigned j = 0; j < 20; j++) { fm1_ms += 50; draw_stage(PG_HOME, 0, 0, 0); }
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
    buttons(rec);
    draw_stage(PG_HOME, 0, 0, 0);
    unsigned red = 0;
    for (unsigned i = 0; i < STAGE_H * 240; i++) red += fb[i] == C_THROW;
    assert(red > 200);
    draw_strip(PG_HOME, 0, 0);
    write_ppm_as("build/host/throw.ppm");
    buttons(0);
    draw_stage(PG_HOME, 0, 0, 0);
    assert(!sun.red);

    /* Compare the same two-note attack with and without the return path. */
    cv_live.v[CP_DRIVE] = cv_live.v[CP_SUB] = 127;
    cn_post(1, 48, 100);
    cn_post(1, 55, 100);
    int32_t dry[2 * HALF_FRAMES] = {0}, wet[2 * HALF_FRAMES] = {0};
    cv_live.v[CP_FEEDBACK] = 0;
    cv_render(dry, HALF_FRAMES);
    memset(dry, 0, sizeof dry);
    __typeof__(cv) start = cv;
    cv_render(dry, HALF_FRAMES);
    cv = start;
    cv_live.v[CP_FEEDBACK] = 127;
    cv_render(wet, HALF_FRAMES);
    assert(memcmp(dry, wet, sizeof dry));
    assert(cv_return_pos);
    for (unsigned j = 0; j < 20; j++) {
        memset(wet, 0, sizeof wet);
        cv_render(wet, HALF_FRAMES);
    }
    msg_t = 0;
    draw_stage(PG_FEEDBACK, 0, 0, 0);
    draw_strip(PG_FEEDBACK, 0, 0);
    write_ppm_as("build/host/feedback.ppm");
    for (unsigned type = CF_LP24; type <= CF_HP12; type++) {
        cv_live.v[CP_FTYPE] = type;
        for (unsigned j = 0; j < 200; j++) {
            memset(wet, 0, sizeof wet);
            cv_render(wet, HALF_FRAMES);
            for (unsigned i = 0; i < 2 * HALF_FRAMES; i++) assert(abs(wet[i]) < 131072);
        }
    }
    return 0;
}
