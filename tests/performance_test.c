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
    for (unsigned i = 1; i <= 3; i++) {
        buttons(fx | rec);
        assert(set.rec == i && !cv_freeze);
        buttons(0);
    }
    cv_live.v[CP_REV_MIX] = 127;
    cv_live.v[CP_REV_SIZE] = 0;
    hall_energy(120, 1);
    buttons(rec);
    assert(cv_freeze && !cv_fx_throw && !cv_trm_throw && !cv_rot_throw);
    hall_energy(50, 0);
    uint64_t early = hall_energy(120, 0);
    hall_energy(4500, 1);
    for (unsigned i = 0; i < hl_sn; i++) assert(!hl_send[i]);
    uint64_t late = hall_energy(120, 0);
    printf("Freeze energy after 26 s: %llu -> %llu\n", (unsigned long long)early, (unsigned long long)late);
    assert(early && late > early / 2 && late < early * 2);
    buttons(0);
    assert(!cv_freeze);
    hall_energy(400, 0);
    assert(hall_energy(120, 0) < early / 1000);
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
