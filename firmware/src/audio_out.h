/* SPDX-License-Identifier: GPL-3.0-only */
/* The last step to the codec and to USB audio (platform.c's audio ISR), pure arithmetic so the host tests it
 * (tests/audio_out_test.c).
 *
 *   audio_word   the app's Q15 sample x the MASTER knob (Q12, 0 .. 4096) into the codec's 24-bit word, full scale
 *                32767 << 7 as before. The volume is applied at full precision and rounded: turning MASTER down no
 *                longer cuts the sound to fewer bits (a 16-bit cut after the volume left -20 dB with 13 bits, the
 *                hall's and the releases' tails grained).
 *   audio_s16    the codec's word into USB audio's 16 bits with TPDF dither (two uniform draws, +-1 LSB): the
 *                rounding error becomes a steady hiss at about -96 dBFS instead of a distortion that follows the
 *                music. (The ISR leaves a run of exact silence silent: the tails end in silence, specs/voice.md.) */
#pragma once
#include <stdint.h>

#define AUDIO_WORD_FS (32767 << 7)             /* the codec's full scale, as Q15 << 7 had it */

static inline int32_t audio_word(int32_t q15, int32_t m12)   /* m12 0 .. 4096 */
{
    q15 = q15 > 32767 ? 32767 : q15 < -32767 ? -32767 : q15;   /* (the clip before the volume, not after: -32767 << 7
                                                 * as a constant is a chip ROM address to tools/build.py, docs/RULES.md) */
    return (q15 * m12 + 16) >> 5;               /* (within 32767 << 7) */
}

static inline int32_t audio_s16(int32_t w, uint32_t *seed)
{
    uint32_t r;
    int32_t d;
    r = *seed = *seed * 1664525u + 1013904223u; /* (an LCG: its upper bits are good enough for dither) */
    d = (int32_t)((r >> 25) & 127u) + (int32_t)((r >> 18) & 127u) - 127;   /* (triangular, +-127 / 128 of an LSB) */
    w = (w + d + 64) >> 7;
    return w > 32767 ? 32767 : w < -32768 ? -32768 : w;
}
