// SPDX-License-Identifier: AGPL-3.0-or-later
// See feed.h. The lanes decimate each capture unit (esp32-sdr-trx's dsp.c) to 250 kHz and put the samples here in order;
// core 0 hands them to the receiver in the time it has left before the radio needs it again.
#include "feed.h"
#include "capture.h"
#include "hw.h"
#include "platform.h"
#include "stream.h"

#define CYCLES_PER_PAIR 15u             // 240 MHz / 16 Msps
#define STAGING (DSP_MAX_OUTPUTS)

dsp_config stream_cfg = {.r2 = 4, .format = 0, .shift = 4};   // 250 kHz, 16-bit I and Q
volatile uint32_t stream_slips, stream_abort;
feed_t feed;
air_t *feed_air;
volatile uint32_t feed_want_stop;
volatile uint32_t dsp_scalar_only;   // 0: the decimator uses the vector unit (esp32-sdr-trx's check lives in its stream.c)
static uint64_t run_base_raw; static int need_gap;
volatile uint32_t feed_mode;
void __attribute__((weak)) feed_check(void) {}
#define DRAM1 __attribute__((section(".dram1_bss"), aligned(16)))
static int16_t ring_[FEED_RING][2] DRAM1;
static int16_t staging[2][STAGING][2] DRAM1;

void stream_begin(void) {
  feed.head = feed.tail = 0; feed.commit_seq = 0;
  stream_abort = 0; stream_slips = 0;
  memory_barrier();
}
// capture_run calls this the moment the radio starts writing: the first sample of the run is at this tick.
void feed_begin(uint64_t ticks) { run_base_raw = ticks / 64u; feed.run_base_raw = run_base_raw; need_gap = 1; }

static inline __attribute__((always_inline)) void unit_body(const unsigned core1, uint32_t sequence, const uint32_t *cur,
                                                            const uint32_t *prev, unsigned first, unsigned count, uint32_t start) {
  int16_t (*buf)[2] = staging[core1];
  if (feed_mode == FEED_NO_FILTER) return;      // the test: only the catching of samples, nothing done with them
  unsigned n = (core1 ? dsp_unit_core1 : dsp_unit)(&stream_cfg, cur, prev, first, count, start, sequence != 0, (uint8_t *)buf, 0);
  while (feed.commit_seq != sequence && !stream_abort) {}   // samples go in in order
  if (stream_abort) return;
  uint32_t h = feed.head, room = FEED_RING - (h - feed.tail);
  if (room < n) { feed.lost += n; h += n; feed.head = h; }  // full: keep the timeline, drop the samples (counted)
  else {
    for (unsigned i = 0; i < n; i++) { ring_[(h + i) & (FEED_RING - 1)][0] = buf[i][0]; ring_[(h + i) & (FEED_RING - 1)][1] = buf[i][1]; }
    memory_barrier();
    feed.head = h + n;
  }
  memory_barrier();
  feed.commit_seq = sequence + 1;
}
void stream_unit(uint32_t sequence, const uint32_t *cur, const uint32_t *prev, unsigned first, unsigned count, uint32_t start,
                 uint32_t out_start) {
  (void)out_start;
  unit_body(0, sequence, cur, prev, first, count, start);
}
void CORE1_CODE stream_unit_core1(uint32_t sequence, const uint32_t *cur, const uint32_t *prev, unsigned first, unsigned count,
                                  uint32_t start, uint32_t out_start) {
  (void)out_start;
  unit_body(1, sequence, cur, prev, first, count, start);
}

uint32_t feed_quarter_cost(void) { return feed.quarter_cycles_max ? feed.quarter_cycles_max : 60000; }

// Core 0, between its capture duties. Takes up to one quarter pip (137 samples) at a time, and only when that fits.
void stream_poll(unsigned pairs_left) {
  uint32_t t0 = cpu_cycles();
  if (feed_mode >= FEED_NO_POLL) { if (hw_raw() - run_base_raw >= RUN_RAW) capture_stop_wanted = 1; return; }
  feed_check();
  if (feed_want_stop) capture_stop_wanted = 1;
  air_t *a = feed_air;
  if (a && need_gap) {   // the radio wasn't listening between the last run and this one
    need_gap = 0;
    if ((int64_t)(run_base_raw - a->ch.raw) > 0) chain_gap(&a->ch, run_base_raw - a->ch.raw);
  }
  uint32_t avail = feed.head - feed.tail;
  if (!a || !avail) { feed.wait_cycles0 += 40; return; }
  if (pairs_left * CYCLES_PER_PAIR < feed_quarter_cost() + 2000) { feed.skipped_polls++; return; }
  // Samples the ring dropped are a gap on the timeline: the receiver hears silence there.
  uint32_t n = avail > 137 ? 137 : avail, at = feed.tail & (FEED_RING - 1);
  if (at + n > FEED_RING) n = FEED_RING - at;
  int before = a->ch.rx.tick;
  air_samples(a, (const int16_t (*)[2])&ring_[at], (int)n);
  memory_barrier();
  feed.tail += n;
  uint32_t dt = cpu_cycles() - t0;
  feed.busy_cycles0 += dt;
  if (a->ch.rx.tick != before) {
    feed.quarters++;
    feed.quarter_cycles_sum += dt;
    if (dt > feed.quarter_cycles_max) feed.quarter_cycles_max = dt;
  }
}
