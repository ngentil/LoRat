// SPDX-License-Identifier: AGPL-3.0-or-later
// LoRat: the radio's 16 Msps down to 250 kHz, the only setting LoRat uses. The same answers as esp32-sdr-trx's dsp.c, bit for bit
// (tools/dsp_check.c checks it in the emulator), for about half the work. dsp.c explains the filters.
//
// Built twice, so each core runs its own copy from its own memory: DSP_FUNC and DSP_NAME name them, DSP_ATTR says where they go.
#include "dsp.h"
#ifndef DSP_FUNC
#define DSP_FUNC dsp_unit
#define DSP_NAME(x) x
#define DSP_ATTR
#endif
#define RING_MASK (DSP_RING_PAIRS - 1u)
#define HIST 128
#define TAPS 73
#define BEFORE (TAPS - 1 + 3)           // blocks to go back before the first output: the filter's, and the CIC's three

void DSP_NAME(fast_cic)(const uint32_t *p, int blocks, int16_t *hi, int16_t *hq, const int16_t *consts, int32_t *state);
void DSP_NAME(fast_fir)(const int16_t *i, const int16_t *q, const int16_t *taps, int16_t (*out)[2]);

#define X8(v) v, v, v, v, v, v, v, v
#define NEWEST 816, 680, 560, 455, 364, 286, 220, 165, 120, 84, 56, 35, 20, 10, 4, 1
#define ALIGNED __attribute__((aligned(16)))
// What fast_cic needs, in the order it reads it: the mask for Q, the scale for I, then dsp_cic_taps a quarter at a time, newest
// first, and the first quarter again for Q.
static const int16_t CIC[12 * 8] ALIGNED = {
    X8(-64), X8(64), NEWEST,
    2720, 2736, 2720, 2675, 2604, 2510, 2396, 2265, 2120, 1964, 1800, 1631, 1460, 1290, 1124, 965,
    560, 680, 816, 965, 1124, 1290, 1460, 1631, 1800, 1964, 2120, 2265, 2396, 2510, 2604, 2675,
    0, 0, 0, 1, 4, 10, 20, 35, 56, 84, 120, 165, 220, 286, 364, 455,
    NEWEST};
// dsp_taps_r2_4, moved along by 3 and by 7: an output always follows a whole four blocks, so its window starts in one of two places.
#define FIR 5, 10, 12, 5, -12, -31, -39, -21, 22, 70, 89, 53, -35, -133, -175, -112, 50, 232, 316, 214, -64, -383, -542, -388, \
    72, 625, 933, 716, -60, -1080, -1767, -1528, -62, 2435, 5270, 7509, 8359, 7509, 5270, 2435, -62, -1528, -1767, -1080, -60, \
    716, 933, 625, 72, -388, -542, -383, -64, 214, 316, 232, 50, -112, -175, -133, -35, 53, 89, 70, 22, -21, -39, -31, -12, 5, \
    12, 10, 5
static const int16_t FIR3[80] ALIGNED = {0, 0, 0, FIR}, FIR7[80] ALIGNED = {0, 0, 0, 0, 0, 0, 0, FIR};

unsigned DSP_ATTR DSP_FUNC(const dsp_config *cfg, const uint32_t *cur, const uint32_t *prev, unsigned first, unsigned count,
                           uint32_t start, int have_prev, uint8_t *out, void (*idle)(void))
{
    (void)idle;
    static int16_t hi[2 * HIST] ALIGNED, hq[2 * HIST] ALIGNED;
    const dsp_geometry g = dsp_geom(start, count, 4);
    const unsigned outputs = dsp_outputs(cfg, start, count);
    int16_t (*o)[2] = (int16_t (*)[2])(void *)out;
    const int off0 = g.d - (int)(DSP_R1 - 1u);
    int32_t state[6] = {0, 0, 0, 0, 0, 0};
    int rel = (int)g.skip - BEFORE, pos = 0;
    if (!have_prev) { /* silence before the run began */
        for (int n = 0; n < 2 * HIST; n++)
            hi[n] = hq[n] = 0;
        pos = -rel;
        rel = 0;
    }
    int lead = BEFORE + 1 - pos;        /* blocks until the first output */
    for (unsigned k = 0; k < outputs; k++, lead = 4) {
        while (lead) {
            const int at0 = off0 + rel * (int)DSP_R1;
            /* mostly: the next four blocks, all in this bank */
            if (at0 >= 0 && ((first + (unsigned)at0) & RING_MASK) <= DSP_RING_PAIRS - 4 * DSP_R1 && lead == 4 && pos <= HIST - 4) {
                DSP_NAME(fast_cic)(cur + ((first + (unsigned)at0) & RING_MASK), 4, hi + pos, hq + pos, CIC, state);
                pos = (pos + 4) & (HIST - 1);
                rel += 4;
                break;
            }
            /* a run of blocks that follow each other in one bank, up to the end of the history */
            const int off = at0;
            const unsigned idx = (first + (unsigned)off) & RING_MASK;
            const uint32_t *p = (off < 0 ? prev : cur) + idx;
            int n = lead < HIST - pos ? lead : HIST - pos;
            unsigned pairs = DSP_RING_PAIRS - idx;
            if (off < 0 && (unsigned)-off < pairs)
                pairs = (unsigned)-off;
            uint32_t tmp[DSP_R1 + 4];
            if (pairs < DSP_R1) { /* across the end of the bank, or from one bank to the other */
                for (unsigned i = 0; i < DSP_R1; i++) {
                    const int at = off + (int)i;
                    tmp[i] = (at < 0 ? prev : cur)[(first + (unsigned)at) & RING_MASK];
                }
                p = tmp;
                n = 1;
            } else if ((unsigned)n > pairs / DSP_R1)
                n = (int)(pairs / DSP_R1);
            DSP_NAME(fast_cic)(p, n, hi + pos, hq + pos, CIC, state);
            pos = (pos + n) & (HIST - 1);
            rel += n;
            lead -= n;
        }
        const int s = (pos - TAPS) & (HIST - 1), a = s & 7;
        DSP_NAME(fast_fir)(hi + s - a, hq + s - a, a == 3 ? FIR3 : FIR7, o + k);
    }
    return outputs;
}
