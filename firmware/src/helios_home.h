/* SPDX-License-Identifier: GPL-3.0-only */
/* Alternate HOME pictures. helios_sun.h advances the animation once per frame,
 * including the orbits, eclipse, modulation and REC colour. */
#pragma once

enum { HOME_ORIGINAL, HOME_HORIZON, HOME_EVENT, HOME_WAVES, HOME_COUNT };
static const char *const HOME_NAME[HOME_COUNT] = {"ORIGINAL", "HORIZON", "EVENT HORIZON", "TWO WAVES"};

static void home_planet(uint32_t o, int32_t x, int32_t y, int32_t level)
{
    const uint8_t *pv = cv_live.v;
    uint32_t wave = pv[o ? CP_O2_WAVE : CP_O1_WAVE];
    int32_t mix = o ? cv_lvl2(pv[CP_MIX]) : cv_lvl1(pv[CP_MIX]);
    int32_t width = clampi(pv[o ? CP_O2_PW : CP_O1_PW] + sun.m_pw, 0, 127);
    if (wave) planet(x, y, wave, (uint32_t)width, 2u + (uint32_t)(mix * (level > 300 ? 14 : 7) / CV_LVL));
}

/* The back ridge catches the sun. The nearer two cover its lower edge. */
static void home_lake(uint16_t gold, uint16_t hi, int32_t g)
{
    const int32_t water = 94;
    const uint16_t dim = mix565(C_GROUND, C_BRONZE, 7u);
    int32_t k, x, j;
    for (k = 0; k < 3; k++) {
        int32_t prev = water;
        uint16_t fill = k == 2 ? C_GROUND : mix565(C_GROUND, C_BRONZE, 8u - 4u * k);
        uint16_t edge = k == 0 ? gold : k == 1 ? C_BRONZE : dim;
        for (x = 0; x < 240; x++) {
            uint32_t ph = x * 43750000u + k * 1367130551u;
            int32_t dist = x < SUN_X ? SUN_X - x : x - SUN_X;
            int32_t peak = 27 + sn(ph, 11) + cs(ph * 2u, 6) + sn(ph * 5u, 3) + (int32_t)(hash32(x) & 3u);
            int32_t height = dist * peak / SUN_X - k * 8;
            int32_t y = height > 0 ? water - height : water;
            if (height > 0) {
                cv_rect(x, y, 1, height, fill);
                if (!(x & 3)) cv_rect(x, y, 1, height < 4 ? height : 4, edge);
            }
            if (x) cv_line(x - 1, prev, x, y, edge);
            prev = y;
        }
    }
    cv_rect(0, water, 240, STAGE_H - water, C_GROUND);
    cv_rect(8, water, 224, 1, C_BRONZE);
    for (j = 1; j <= 24; j++) {
        int32_t y = water + j * 2;
        uint32_t ph = sun.turn * 6u + j * 1860000000u;
        for (k = 0; k < 6; k++) {
            uint32_t h = hash32(j * 10u + k);
            cv_rect(9 + (int32_t)(h % 208u) + sn(ph + h, 3), y, 2 + (h >> 16 & 7u), 1, dim);
        }
        for (k = 0; k < 3; k++) {
            uint32_t h = hash32(j * 3u + k);
            int32_t w = 1 + (int32_t)(h & 15u) * (24 - j) / 24;
            int32_t dx = sn(ph + h, 4 + g / 64) + cs(h, 21 - j / 2);
            int32_t light = (26 - j) * (sun.moon >> 8) / 116;
            cv_rect(127 + dx - w, y, 2 * w + 1, 1, mix565(C_GROUND, k ? gold : hi, clampi(light, 1, 16)));
        }
    }
}

/* Draw a short, scrolling scope per oscillator. One shared time scale gives
 * three cycles at 8' and half as many at 16'. PWM comes from the voice. */
static void home_scope(uint32_t o, int32_t g, uint16_t gold)
{
    const uint8_t *pv = cv_live.v;
    const int32_t mid = 82, x0 = o ? 177 : 7;
    uint32_t wave = pv[o ? CP_O2_WAVE : CP_O1_WAVE], foot = pv[o ? CP_O2_FOOT : CP_O1_FOOT];
    uint32_t step = 57521883u << (foot & 3u);   /* 0.75 cycles / 56 px at 32' */
    uint32_t width = o ? cv.pw2 : cv.pw1;
    int32_t gain = o ? cv_lvl2(pv[CP_MIX]) : cv_lvl1(pv[CP_MIX]);
    int32_t amp = (6 + g * 17 / 256) * gain / CV_LVL;
    int32_t div = wave == CW_SAW || wave >= CW_SINE ? 32768 : wave == CW_PLS ? 65536 : 98304;
    int32_t k, x, prev = mid;
    if (!wave || !gain) { cv_rect(x0, mid, 57, 1, C_BRONZE); return; }
    home_planet(o, x0 + 28, 51, g * 96);
    for (k = 0; k < 2; k++) {
        for (x = 0; x <= 56; x++) {
            uint32_t ph = sun.orbit[o] + x * step + (k ? 0u : 0x20000000u);
            int32_t y = mid - osc_naive(ph, width, wave) * (k ? amp : amp * 2 / 3) / div;
            if (x) cv_line(x0 + x - 1, prev, x0 + x, y, k ? (o ? C_SAND : gold) : C_BRONZE);
            prev = y;
        }
    }
    for (x = 0; x <= 56; x += 4) {
        int32_t h = 1 + amp * (16 + sn(sun.orbit[o] + x * 56000000u, 12)) / 54;
        cv_rect(x0 + x, 119 - h, 1, h, C_BRONZE);
    }
}

/* EVENT HORIZON. The back of the disc bends over the shadow and returns
 * underneath. A shallow, slowly varying shear tilts the entire picture. */
static void home_event(int32_t cy, int32_t g, int32_t level, uint16_t gold, uint16_t hi)
{
    int32_t r = 30 + g * 5 / 256, tilt = 17 + sn(sun.turn, 14);
    int32_t width = 8 + cv_live.v[CP_RESO] / 12 + sun.halo_n;
    int32_t light = 6 + (sun.moon >> 8) / 12 + (sun.halo >> 10);
    int32_t i, x, j;
    uint16_t palette[17];
    for (i = 0; i <= 16; i++)
        palette[i] = mix565(C_GROUND, i < 12 ? gold : hi, clampi(i * light / 13, 0, 16));
    for (j = width; j >= 0; j--) {
        int32_t radius = r + 3 + j, h = radius, tail = 0, decay = 600 / radius;
        for (x = 0; x <= 110; x++) {
            int32_t z, side;
            if (x * 4 <= radius * 3) {
                while (h * h + x * x > radius * radius) h--;
                z = h;
                tail = h << 8;
            } else {
                tail -= (tail * decay) >> 8;
                z = (tail + 128) >> 8;
            }
            for (side = -1; side <= 1; side += 2) {
                int32_t dx = side * x, y = cy - dx * tilt / 256;
                int32_t l = (width - j) * (12 + sn(sun.turn * 5u + dx * 72700000u + j * 1740000000u, 4)) / width;
                if (x > 70) l = l * (110 - x) / 40;
                cv_pset(SUN_X + dx, y - z, palette[l]);
                cv_pset(SUN_X + dx, y + z * 4 / 5, palette[l * 2 / 3]);
            }
        }
    }
    disc(SUN_X, cy, r, C_GROUND, C_GROUND);
    ellipse(SUN_X, cy, r, r, gold, 0, 0);
    ellipse(SUN_X, cy, r - 3, r - 3, C_BRONZE, 0, 0);
    for (x = -114; x <= 114; x++) {
        int32_t arc = 128 - x * x / 102;
        int32_t depth = 1 + (11 + g / 48) * arc / 128;
        int32_t top = cy - x * tilt / 256 + arc / 20;
        for (j = 0; j < depth; j++) {
            int32_t streak = 14 + sn(x * 65200000u + j * 1870000000u - sun.turn * 7u, 4);
            int32_t l = (depth - j) * streak * arc * (240 - x) / (depth * 128 * 240);
            cv_pset(SUN_X + x, top + j, palette[clampi(l, 0, 16)]);
        }
    }
    for (i = 0; i < 2; i++) {
        int32_t dx = cs(sun.orbit[i], 92), dy = sn(sun.orbit[i], 14);
        if (dy >= 0 || dx < -r - 5 || dx > r + 5)
            home_planet(i, SUN_X + dx, cy + dy - dx * tilt / 256, level);
    }
}

static void home_picture(uint32_t home, uint32_t hold, int32_t g, int32_t level, int32_t cy)
{
    uint32_t red = sun.red >> 8, i;
    uint16_t gold = mix565(hold ? C_GILT : C_GOLD, C_FURY, red);
    uint16_t hi = mix565(C_GILT, C_EMBER, red);
    uint16_t dim = cv_fx_throw ? RGB(160, 0, 0) : C_BRONZE;
    if (cv_fx_throw) gold = hi = C_THROW;
    int32_t lake = home == HOME_HORIZON;
    int32_t r = lake ? 30 + g / 64 : 18 + g * 3 / 256;
    if (home == HOME_EVENT) { home_event(cy, g, level, gold, hi); return; }
    for (i = 0; i < 64; i++) {
        uint32_t ph = lake ? i * 33554432u : sun.turn + i * 67108864u;
        int32_t len = 4 + cv_live.v[CP_RESO] / 12 + sn(sun.turn + i * 258000000u, 3);
        int32_t start = lake ? r + 5 : r + 3;
        if (lake) len += (int32_t)(hash32(i) % 12u);
        cv_line(SUN_X + cs(ph, start), cy - sn(ph, start),
                SUN_X + cs(ph, start + len), cy - sn(ph, start + len), i % 4 ? dim : gold);
    }
    if (lake) {
        for (i = 0; i < 3; i++)
            ellipse(SUN_X, cy, r + 5 + i * 4, r + 5 + i * 4, dim, 1, 0);
        sun_disc(SUN_X, cy, r, hold, red, 0);
        home_lake(gold, hi, g);
        for (i = 0; i < 2; i++)
            home_planet(i, (i ? 187 : 53) + cs(sun.orbit[i], 10), 42 + sn(sun.orbit[i], 8), level);
    } else {
        ellipse(SUN_X, cy, 43, 43, dim, 0, 0);
        for (i = 0; i < 64; i++) {
            uint32_t ph = i * 67108864u;
            cv_line(SUN_X + cs(ph, 39), cy + sn(ph, 39), SUN_X + cs(ph, 42), cy + sn(ph, 42), i % 4 ? dim : gold);
        }
        sun_disc(SUN_X, cy, r, hold, red, 1);
        for (i = 0; i < 2; i++) home_scope(i, g, gold);
        star(SUN_X, cy - 51, 4, sun.turn, hi);
        star(SUN_X, cy + 51, 4, sun.turn, hi);
    }
}
