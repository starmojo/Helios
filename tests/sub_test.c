/* SPDX-License-Identifier: GPL-3.0-only */
#define DINGHY_HOST 1
#define main host_main
#include "../firmware/src/helios.c"
#undef main
#include <assert.h>

int main(void)
{
    cv_patch_t patch = CV_HELIOS;
    pre_t record = {0};
    uint32_t i, wave;
    int32_t buf[2 * CTL] = {0};

    for (i = 0; i < 128; i++) {
        record.v[CP_SUB] = i;
        assert(pre_val(&record, CP_SUB) == 0);
        patch.v[CP_SUB] = i;
        patch.v[CP_O1_WAVE] = CW_SINE;
        patch.v[CP_O2_WAVE] = CW_TRI;
        pre_store(&record, &patch);
        assert(pre_val(&record, CP_SUB) == i);
        assert(pre_val(&record, CP_O1_WAVE) == CW_SINE);
        assert(pre_val(&record, CP_O2_WAVE) == CW_TRI);
    }
    record.v[CP_SUB] = 255;
    assert(pre_val(&record, CP_SUB) == 0);
    assert(mode_press(PG_HARM, PG_OSC) == PG_SUBFB);
    assert(mode_press(PG_SUBFB, PG_OSC) == PG_OSC);
    assert(kparam(PG_SUBFB, 0) == CP_SUB && kparam(PG_SUBFB, 1) == CP_FEEDBACK && kparam(PG_SUBFB, 2) == CP_ENV_TRIG);

    for (wave = CW_SINE; wave <= CW_TRI; wave++) {
        osc_t o = {0};
        uint32_t inc = 1u << 24;
        int32_t total = 0;
        for (i = 0; i < 256 + OSC_LATE - 1u; i++) {   /* (one whole cycle out) */
            int32_t y = osc_step(&o, inc, inc >> 15, 0, wave, 0, -1);
            if (i == 64 + OSC_LATE - 1u) assert(y > 32000);   /* (the output OSC_LATE samples after the phase) */
            if (i == 192 + OSC_LATE - 1u) assert(y < -32000);
            if (i == 32 + OSC_LATE - 1u) assert(wave == CW_SINE ? y > 23000 : y == 16384);
            if (i >= OSC_LATE - 1u) total += y;
        }
        assert(total > -512 && total < 512);
        for (i = 0; i < 512; i++) {
            int32_t y = osc_step(&o, 0x61345678u, 0x61345678u >> 15, 0, wave, 0,
                                 i % 3 ? -1 : (int32_t)(i * 61));
            assert(y > -65536 && y < 65536);
        }
    }

    cv_p = &patch;
    cv.inc1 = pitch_inc(57 * 256);
    cv.inc2 = pitch_inc(64 * 256);
    patch.v[CP_XMOD] = 127;
    for (i = 0; i < 100; i++) cv_render_block(buf);
    assert(cv.sub_ph == (cv.inc1 >> 1) * (100u * CTL));
    assert(cv.sub_gain == CV_LVL * 256);
    patch.v[CP_O1_WAVE] = CW_OFF;
    for (i = 0; i < 100; i++) cv_render_block(buf);
    assert(!cv.sub_gain);
    puts("SUB OSC, SINE, TRI and preset encoding ok");
    return 0;
}
