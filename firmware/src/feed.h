// SPDX-License-Identifier: AGPL-3.0-or-later
// The samples between the capture lanes and the receiver, and the clock that ties them to the board's timeline.
#pragma once
#include <stdint.h>
#include "air.h"

#define FEED_RING 1024                  // 4 ms of samples at 250 kHz

// What the receiver's next step will do, which decides how long it takes. In slow mode three quarters in four are light.
enum { STEP_LIGHT, STEP_SPECTRUM, STEP_READING, STEP_WORK, STEP_SPARE, FEED_STEPS };   // no samples in the last two: a piece of rx_work, and some first-byte patterns

typedef struct {
  // filled by the lanes, emptied by core 0
  volatile uint32_t head, tail;         // samples written, samples read (they only grow)
  volatile uint32_t lost;               // samples dropped because the ring was full (only the lanes write it)
  volatile uint32_t lost_taken;         // how many of those the receiver has been told about (only core 0 writes it)
  volatile uint32_t commit_seq;
  // timing, in CPU cycles, for the board's own stats
  uint32_t quarter_cycles_max, quarter_cycles_sum, quarters, skipped_polls;
  uint32_t allow[FEED_STEPS];           // the time to allow for each kind of step, in cycles (0: none timed yet)
  uint32_t busy_cycles0, busy_samples0; // core 0: cycles spent on the receiver, and the samples it got through in them
  uint64_t took;                        // samples the receiver has had since the start
  uint64_t run_base_raw;                // the board's raw timeline at the first sample of this run
} feed_t;
extern feed_t feed;
extern air_t *feed_air;                 // the receiver the samples go to (0: none, samples dropped)
extern volatile uint32_t feed_want_stop;   // core 0 asks the capture to stop at the next unit

// The listening test (main.c) leaves parts out, to see which one stops the radio's run.
enum { FEED_ALL, FEED_NO_RECEIVER, FEED_NO_POLL, FEED_NO_FILTER };
extern volatile uint32_t feed_mode;
void feed_begin(uint64_t ticks);        // the 16 MHz timer tick of the run's first sample
void feed_drain(void);                  // after a run: the samples it left in the ring, which used to be thrown away
int feed_spare_core1(unsigned pairs_left);    // core 1, while it waits: a piece of the reading. 0: there was none, or no time
void feed_check(void);                  // main.c: decides when core 0 needs the radio's run to stop
uint32_t feed_receiver_pct(void);       // the receiver's share of core 0, from the cycles each sample has cost
