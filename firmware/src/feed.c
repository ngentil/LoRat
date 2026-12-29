// SPDX-License-Identifier: AGPL-3.0-or-later
// See feed.h. The lanes decimate each capture unit (esp32-sdr-trx's dsp.c) to 250 kHz and put the samples here in order;
// core 0 hands them to the receiver in the time it has left before the radio needs it again.
#include "feed.h"
#include "capture.h"
#include "hw.h"
#include "platform.h"
#include "stream.h"

#define CYCLES_PER_PAIR 15u             // 240 MHz / 16 Msps
#define CYCLES_PER_RAW 960u             // 240 MHz / 250 kHz
#define STAGING (DSP_MAX_OUTPUTS)
#define STEP_RAW 128u                   // samples in a step: a little under a quarter pip, and four whole goes of the resampler
#define BITE 32u                        // and in a small one: the least the resampler works on
#define FIRST_COST 72000u               // cycles to allow for a step before one has been timed (300 us)
#define ROW_PAIRS 1600u                // core 1 starts a piece of adding up only with 100 us left: one takes about 20
#define SPARE_COST 2000u                // and always this much more
// Never allow more than this, or a single slow quarter would leave no gap long enough and the receiver would never run again.
// It must fit in the half bank capture.c offers while core 1's bank fills.
#define MOST_COST 110000u

dsp_config stream_cfg = {.r2 = 4, .format = 0, .shift = 1};   // 250 kHz, 16-bit I and Q. A bigger shift rounds off faint signals; 0 could clip loud ones. The chip's own version has it built in (sdr/dsp_fast.S): change both
volatile uint32_t stream_slips, stream_abort;
feed_t feed;
air_t *feed_air;
volatile uint32_t feed_want_stop;
static uint64_t run_base_raw; static int need_gap;
volatile uint32_t feed_mode;
void __attribute__((weak)) feed_check(void) {}
#define DRAM1 __attribute__((section(".dram1_bss"), aligned(16)))
static int16_t ring_[FEED_RING][2] DRAM1;
static int16_t staging[2][STAGING][2] DRAM1;

void stream_begin(void) {
  feed.head = feed.tail = 0; feed.commit_seq = 0;
  feed.lost_taken = feed.lost;       // the last run's drops: main.c adds all the time since as one gap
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
  // Full: drop the samples, and keep dropping until core 0 has emptied the ring and put the gap on its timeline (stream_poll)
  if (room < n || feed.lost != feed.lost_taken) feed.lost += n;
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

// Will the next n samples finish a pip's worth of sound for the receiver to work on? Counted as chain_samples (air.c) does it.
static inline __attribute__((always_inline)) int next_step(const chain_t *c, uint32_t n) {
  if ((uint32_t)c->have + ((uint32_t)c->nin + n) / 32 * 15 < 64) return STEP_LIGHT;
  if (c->rx.slow && c->rx.sub < 3) return STEP_LIGHT;
  return c->rx.reading ? STEP_READING : STEP_SPECTRUM;
}
static inline __attribute__((always_inline)) uint32_t step_time(int step) {
  uint32_t c = feed.allow[step] ? feed.allow[step] : FIRST_COST;
  return (c > MOST_COST ? MOST_COST : c) + SPARE_COST;
}
uint32_t feed_receiver_pct(void) {
  return feed.busy_samples0 ? (uint32_t)((uint64_t)feed.busy_cycles0 * 100 / ((uint64_t)feed.busy_samples0 * CYCLES_PER_RAW)) : 0;
}

static inline __attribute__((always_inline)) void learn(int step, uint32_t dt) {
  uint32_t allow = feed.allow[step]; allow -= allow / 64;      // the longest lately: one slow step is forgotten after a while
  feed.allow[step] = dt > allow ? dt : allow;
}
// Gives the receiver its next samples, if there's time. 0: there wasn't.
static int take_step(air_t *a, uint32_t avail, uint32_t left, uint32_t t0) {
  uint32_t n = STEP_RAW - (uint32_t)a->ch.nin, at = feed.tail & (FEED_RING - 1);   // so the resampler ends up with nothing left over
  if (n > avail) n = avail;
  if (at + n > FEED_RING) n = FEED_RING - at;
  // What fits: a whole step, or else a bite of 32 samples if it doesn't bring on the slow part. It leaves less to do next time.
  int step = next_step(&a->ch, n);
  if (left < step_time(step)) {
    if (n <= BITE || next_step(&a->ch, BITE) != STEP_LIGHT || left < step_time(STEP_LIGHT) / 2) { feed.skipped_polls++; return 0; }
    n = BITE; step = STEP_LIGHT;
  }
  int before = a->ch.rx.tick;
  air_samples(a, (const int16_t (*)[2])&ring_[at], (int)n);
  memory_barrier();
  feed.tail += n; feed.took += n;
  uint32_t dt = cpu_cycles() - t0;
  if (feed.busy_cycles0 > 1u << 31) { feed.busy_cycles0 /= 2; feed.busy_samples0 /= 2; }   // before they wrap, 18 s in
  feed.busy_cycles0 += dt; feed.busy_samples0 += n;
  if (n > STEP_RAW - 32 || step != STEP_LIGHT) learn(step, dt);    // a bite says nothing about a whole step
  if (a->ch.rx.tick != before) {
    if (feed.quarter_cycles_sum > 1u << 31) { feed.quarter_cycles_sum /= 2; feed.quarters /= 2; }
    feed.quarters++;
    feed.quarter_cycles_sum += dt;
    if (dt > feed.quarter_cycles_max) feed.quarter_cycles_max = dt;
  }
  return 1;
}

// Core 0, between its capture duties. Takes up to 128 samples at a time, and only when that fits. 0: there was nothing it could do.
int stream_poll(unsigned pairs_left) {
  uint32_t t0 = cpu_cycles();
  if (feed_mode >= FEED_NO_POLL) { if (hw_raw() - run_base_raw >= RUN_RAW) capture_stop_wanted = 1; return 0; }
  feed_check();
  if (feed_want_stop) capture_stop_wanted = 1;
  air_t *a = feed_air;
  if (a && need_gap) {   // the radio wasn't listening between the last run and this one
    need_gap = 0;
    if ((int64_t)(run_base_raw - a->ch.raw) > 0) chain_gap(&a->ch, run_base_raw - a->ch.raw);
  }
  // Read lost before head: once samples have been dropped the lanes leave head alone until lost_taken catches up
  uint32_t lost = feed.lost;
  memory_barrier();
  uint32_t avail = feed.head - feed.tail;
  if (!a) return 0;
  uint32_t left = pairs_left * CYCLES_PER_PAIR;
  if (avail) { if (take_step(a, avail, left, t0)) return 1; }
  else if (lost != feed.lost_taken && left >= FIRST_COST) {
    chain_gap(&a->ch, lost - feed.lost_taken);   // samples the ring dropped came next: a gap on the timeline
    memory_barrier();
    feed.lost_taken = lost;
    return 1;
  }
  // Up to date with the samples, or no time for the next ones: get on with what's being read
  if (a->ch.rx.reading) {
    if (left < step_time(STEP_WORK)) { feed.skipped_polls++; return 0; }
    if (!rx_work(&a->ch.rx)) return 0;
    learn(STEP_WORK, cpu_cycles() - t0);
    return 1;
  }
  // or with the patterns for the time slots ahead. Not if samples are waiting: those would only be put off again
  if (avail || feed_want_stop || left < step_time(STEP_SPARE) || !air_spare(a)) return 0;
  learn(STEP_SPARE, cpu_cycles() - t0);
  return 1;
}
void feed_drain(void) {
  air_t *a = feed_air;
  if (!a || need_gap) return;
  while (feed.head != feed.tail) take_step(a, feed.head - feed.tail, 0xFFFFFFFFu, cpu_cycles());
}
// Core 1's own code, in its own memory. The adding up only reads and writes, so it's safe beside the catching.
int CORE1_CODE feed_spare_core1(unsigned pairs_left) {
  air_t *a = feed_air;
  if (!a || pairs_left < ROW_PAIRS || a->ch.rx.job.want == a->ch.rx.job.done) return 0;
  rx_row_piece(&a->ch.rx.job);
  return 1;
}
