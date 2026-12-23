// SPDX-License-Identifier: AGPL-3.0-or-later
// The samples between the capture lanes and the receiver, and the clock that ties them to the board's timeline.
#pragma once
#include <stdint.h>
#include "air.h"

#define FEED_RING 1024                  // 4 ms of samples at 250 kHz

typedef struct {
  // filled by the lanes, emptied by core 0
  volatile uint32_t head, tail;         // samples written, samples read (they only grow)
  volatile uint32_t lost;               // samples dropped because the ring was full
  volatile uint32_t commit_seq;
  // timing, in CPU cycles, for the board's own stats
  uint32_t quarter_cycles_max, quarter_cycles_sum, quarters, skipped_polls;
  uint32_t busy_cycles0, wait_cycles0;  // core 0: working on the receiver, and idle waiting
  uint64_t run_base_raw;                // the board's raw timeline at the first sample of this run
} feed_t;
extern feed_t feed;
extern air_t *feed_air;                 // the receiver the samples go to (0: none, samples dropped)
extern volatile uint32_t feed_want_stop;   // core 0 asks the capture to stop at the next unit

// The listening test (main.c) leaves parts out, to see which one stops the radio's run.
enum { FEED_ALL, FEED_NO_RECEIVER, FEED_NO_POLL, FEED_NO_FILTER };
extern volatile uint32_t feed_mode;
void feed_begin(uint64_t ticks);        // the 16 MHz timer tick of the run's first sample
void feed_check(void);                  // main.c: decides when core 0 needs the radio's run to stop
uint32_t feed_quarter_cost(void);       // what one quarter has cost at most so far, in cycles
