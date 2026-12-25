// SPDX-License-Identifier: AGPL-3.0-or-later
// LoRat: keeps the board's time right if the chip's system timer jumps. On 26 December 2026 a real RX's timer jumped back by about
// 14 minutes, and later forwards by 35, while the rest of the board carried on. After the first its radio timeline was minutes ahead of
// its clock, so it held every answer back and went silent.
// The CPU's cycle counter runs from the same crystal, so the two should always agree. When they don't, the cycle counter is believed.
// Kept apart from the chip, so a PC can test it.
#pragma once
#include <stdint.h>

#define KEEP_CYCLES_PER_TICK 15         // 240 MHz / 16 MHz
#ifndef KEEP_SLACK_TICKS
#define KEEP_SLACK_TICKS 16000          // 1 ms: further apart than this is a jump
#endif

typedef struct {
  uint64_t last, add;                   // the timer at the last reading, and what's added to it (it can wrap, which is a minus)
  uint32_t last_cycles, jumps;          // the cycle counter then; how many times the timer has jumped
  int started;
  uint64_t jump_at;                     // the board's time at the last jump
  int64_t jump_ticks;                   // and how far it went: below 0 is back
} keep_t;

// Has the timer moved as far as the cycle counter since the last reading? The cycle counter wraps every 17.9 s, so they're compared
// without the part that wraps: a longer gap between readings isn't a jump.
static inline __attribute__((always_inline)) int keep_agrees(const keep_t *k, uint64_t timer, uint32_t cycles) {
  int32_t apart = (int32_t)((uint32_t)(timer - k->last) * KEEP_CYCLES_PER_TICK - (cycles - k->last_cycles));
  return !k->started || (timer >= k->last && apart <= KEEP_SLACK_TICKS * KEEP_CYCLES_PER_TICK && apart >= -KEEP_SLACK_TICKS * KEEP_CYCLES_PER_TICK);
}

// The board's time, from a reading of the timer and one of the cycle counter.
static inline __attribute__((always_inline)) uint64_t keep_time(keep_t *k, uint64_t timer, uint32_t cycles) {
  if (!keep_agrees(k, timer, cycles)) {
    uint64_t now = k->last + k->add + (cycles - k->last_cycles) / KEEP_CYCLES_PER_TICK;
    k->jump_ticks = (int64_t)(timer + k->add - now);
    k->add = now - timer; k->jump_at = now; k->jumps++;
  }
  k->started = 1; k->last = timer; k->last_cycles = cycles;
  return timer + k->add;
}
