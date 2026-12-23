/* LoRat: replaces esp32-sdr-trx's USB stream. The decimated samples go into a ring for the receiver (src/feed.c).
 * The names stay the same so capture.c needs few changes. */
#pragma once

#include <stdint.h>

#include "dsp.h"

extern volatile uint32_t stream_abort; /* set when a run has failed: lanes stop waiting */
extern volatile uint32_t stream_slips; /* unit joins that were a few pairs off and were accepted */

void stream_begin(void);
void stream_unit(uint32_t sequence, const uint32_t *cur, const uint32_t *prev, unsigned first, unsigned count,
                 uint32_t start, uint32_t out_start);
void stream_unit_core1(uint32_t sequence, const uint32_t *cur, const uint32_t *prev, unsigned first,
                       unsigned count, uint32_t start, uint32_t out_start);
/* Core 0, while it waits: pairs_left is how many samples the radio will write before core 0 must act again
 * (16 per microsecond), so the receiver only starts a piece of work it can finish in time. 0 if there was nothing to do. */
int stream_poll(unsigned pairs_left);
/* A bank is only noticed to be full once it's a little past the mark, so this must never go below zero and wrap. */
static inline __attribute__((always_inline)) unsigned stream_pairs_left(unsigned filled, unsigned mark)
{
    return filled < mark ? mark - filled : 0;
}
static inline void stream_finish(void) {}
extern dsp_config stream_cfg;
static inline const dsp_config *stream_config(void) { return &stream_cfg; }
