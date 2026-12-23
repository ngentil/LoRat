// SPDX-License-Identifier: AGPL-3.0-or-later
// The feed between the radio's capture and the receiver: does core 0 only start work it has time for, does it get going again
// after a slow quarter, and does the timeline stay right when samples are dropped? The clock and the receiver are simulated.
#include <stdio.h>
#include <string.h>
#include "capture.h"
#include "feed.h"
#include "hw.h"
#include "platform.h"
#include "stream.h"

#define MARK 15360u
uint32_t fake_cycles;
volatile uint32_t capture_stop_wanted;
static uint32_t cost = 65000, pushed, seen, gaps, calls, wrong, unit_n = 240, pushed_ok;
static air_t air;
static int model;                // the receiver's steps cost light and heavy, not `cost`
static uint32_t light, heavy, jitter;          // cycles for 128 samples, and for ones that finish a pip's worth
static uint32_t spare_cost = 170 * 240, spares, spare_on;    // some first-byte patterns
int air_spare(air_t *a) { (void)a; if (!spare_on) return 0; spares++; fake_cycles += spare_cost; return 1; }
uint64_t hw_raw(void) { return fake_cycles / 960u; }
unsigned dsp_unit(const dsp_config *c, const uint32_t *cur, const uint32_t *prev, unsigned first, unsigned count, uint32_t start, int hist,
                  uint8_t *out, void (*p)(void)) {
  (void)c; (void)cur; (void)prev; (void)first; (void)count; (void)start; (void)hist; (void)p;
  int16_t (*o)[2] = (int16_t (*)[2])(void *)out;
  for (unsigned i = 0; i < unit_n; i++) { o[i][0] = (int16_t)(pushed + i); o[i][1] = 0; }   // each sample carries its place on the timeline
  pushed += unit_n;
  return unit_n;
}
unsigned dsp_unit_core1(const dsp_config *c, const uint32_t *cur, const uint32_t *prev, unsigned first, unsigned count, uint32_t start,
                        int hist, uint8_t *out, void (*p)(void)) { return dsp_unit(c, cur, prev, first, count, start, hist, out, p); }
void air_samples(air_t *a, const int16_t (*iq)[2], int n) {
  for (int i = 0; i < n; i++) if (iq[i][0] != (int16_t)(seen + gaps + (uint32_t)i)) wrong++;
  seen += (uint32_t)n; calls++;
  if (!model) { a->ch.rx.tick++; fake_cycles += cost * (uint32_t)n / 128; return; }
  chain_t *c = &a->ch;             // counts samples as chain_samples does: a quarter pip is 64 of 15 made from every 32
  uint32_t c0 = light * (uint32_t)n / 128;       // mixing and resampling: by the sample
  for (int i = 0; i < n; i++) {
    if (++c->nin < 32) continue;
    c->nin = 0; c->have += 15;
    if (c->have < 64) continue;
    c->have -= 64;
    if (c->rx.slow && ++c->rx.sub < 4) continue;
    c->rx.sub = 0; c->rx.tick++;
    c0 += heavy - light + (jitter = (jitter * 5 + 7) % 26) * 240;       // up to 25 us more
  }
  fake_cycles += c0;
}
static uint32_t pieces, piece_cost = 50 * 240;
int rx_work(rx_t *r) { (void)r; pieces++; fake_cycles += piece_cost; return 1; }      // there's always more to do
void chain_gap(chain_t *c, uint64_t raw) { (void)c; gaps += (uint32_t)raw; }

static int bad;
static void check(int ok, const char *what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) bad++; }
static uint32_t seq;
static void unit(void) { if (seq & 1) stream_unit_core1(seq, 0, 0, 0, 0, 0, 0); else stream_unit(seq, 0, 0, 0, 0, 0, 0); seq++; }

// Core 0's time: every two banks (1,920 us) it's busy catching for a while, then has what's left before its bank is full. Gives the share of samples lost, in thousandths, and counts the times it switched too late.
static int too_late;
static uint32_t catching, run_cycles = 26;              // us of catching, and pairs of banks in a run (50 ms)
static int reading;
static uint32_t schedule(int slow, int cycles) {
  memset(&air, 0, sizeof air); air.ch.rx.reading = reading; pieces = 0; memset(&feed, 0, sizeof feed);
  air.ch.raw = 1u << 30; air.ch.rx.slow = slow;
  model = 1; pushed = seen = gaps = seq = 0; too_late = 0;
  stream_begin(); feed_begin(0);
  uint32_t t = fake_cycles;
  for (int i = 0; i < cycles; i++, t += 1920 * 240) {
    if (i && i % (int)run_cycles == 0) {                       // a new run: what's in the ring is dropped, with the break
      feed_drain();
      gaps += feed.lost - feed.lost_taken;
      stream_begin(); seq = 0; feed_begin(0);
    }
    unit();                                                    // the other core's
    unit();                                                    // and its own, by the end of its catching
    if ((int32_t)(fake_cycles - (t + catching * 240)) < 0) fake_cycles = t + catching * 240;
    uint32_t full = t + 1920 * 240;
    while ((int32_t)(full - fake_cycles) > 0) { stream_poll((full - fake_cycles) / 15); fake_cycles += 240; }
    if (fake_cycles - full > 512 * 15) too_late++;             // capture.c's margin
  }
  model = 0;
  return (uint32_t)((uint64_t)feed.lost * 1000 / pushed);
}

int main(void) {
  // the bug the first board found: a bank noticed 20 samples past the mark gave "4 billion samples left"
  check(stream_pairs_left(MARK - 100, MARK) == 100 && stream_pairs_left(MARK, MARK) == 0 && stream_pairs_left(MARK + 20, MARK) == 0,
        "no time left once a bank is full");
  feed_air = &air;
  stream_begin(); feed_begin(0);
  air.ch.raw = 1u << 30;       // no gap at the start
  unit();
  stream_poll(0); stream_poll(100);
  check(calls == 0, "no work started without the time for it");
  stream_poll(MARK / 2);
  check(calls == 1, "work started when there's time");

  // whenever a poll starts work of a known cost, it ends before the bank is full
  int late = 0;
  for (unsigned left = 0; left <= MARK; left += 16) {
    if (feed.head == feed.tail) unit();
    uint32_t t = fake_cycles;
    stream_poll(left);
    if (fake_cycles - t > left * 15u) late++;
  }
  check(!late, "work always ends before the bank is full");

  cost = 1200000; unit(); stream_poll(MARK); cost = 65000;      // 5 ms
  uint32_t was = calls;
  unit(); stream_poll(MARK / 2);
  check(calls == was + 1, "still runs after one very slow quarter");

  // far too many samples, taken too slowly
  while (feed.head != feed.tail) stream_poll(MARK);
  for (int i = 0; i < 4000; i++) { unit(); stream_poll(MARK); if (i % 3 == 0) stream_poll(MARK); }
  for (int i = 0; i < 40; i++) stream_poll(MARK);
  pushed_ok = seen + gaps;
  check(feed.lost > 0, "samples were dropped");
  check(!wrong, "every sample read was the right one, at the right place");
  check(pushed_ok == pushed && gaps == feed.lost, "what was read and what was dropped add up to the time that passed");

  for (int i = 0; i < 100000; i++) { unit(); stream_poll(MARK); stream_poll(MARK); }   // well past where 32 bits of cycles wrap
  check(feed_receiver_pct() >= 45 && feed_receiver_pct() <= 60, "the load is right after a long time");
  printf("receiver load %u%%\n", feed_receiver_pct());
  stream_begin(); feed_begin(0); seq = 0; unit(); unit(); stream_poll(0); feed_drain();
  check(feed.head == feed.tail && feed.head == 2 * unit_n, "what's left in the ring after a run is heard too");

  // What the first board measured (24 December 2026), before the filter and the receiver were made lighter: 1,328 us of catching, 66 us
  // for a light step and 281 for a heavy one, of 137 samples.
  catching = 1328; light = 62 * 240; heavy = 277 * 240; spare_on = 1;
  uint32_t l = schedule(1, 20000);
  printf("slow mode at the first board's times, 38 seconds: %u.%u%% of samples lost, %d switches too late, %u spare goes\n", l / 10, l % 10, too_late, spares);
  check(l == 0 && !too_late, "slow mode keeps up at the times a board measured");
  l = schedule(0, 20000);
  printf("normal speed at the first board's times: %u.%u%% lost\n", l / 10, l % 10);
  check(!too_late, "and normal speed never switches late");
  // What it should be now: those times, scaled by how many instructions each part takes now (docs/S3-SPEED.md). Not measured.
  for (reading = 0; reading < 2; reading++) for (int slow = 0; slow < 2; slow++) {
    catching = 700; light = 22 * 240; heavy = 200 * 240; spares = 0;
    l = schedule(slow, 20000);
    printf("%s speed at the times expected now, %s: %u.%u%% lost, %d too late, %u spare goes, %u us in every 1,920 for the work of reading\n",
           slow ? "slow" : "normal", reading ? "reading" : "listening", l / 10, l % 10, too_late, spares, pieces * 50 / 20000);
    check(l == 0 && !too_late, slow ? "slow mode keeps up" : "normal speed keeps up");
    if (reading) check(pieces * 50 / 20000 > 60, "and there's time for the work of reading");
  }
  reading = 0;
  // How much slower could it be than that, and still keep up at normal speed?
  int pct = 100;
  for (; pct < 200; pct += 5) {
    catching = 700 * (uint32_t)pct / 100; light = 22 * 240 * (uint32_t)pct / 100; heavy = 200 * 240 * (uint32_t)pct / 100; spare_cost = 170 * 240 * (uint32_t)pct / 100;
    if (schedule(0, 4000) || too_late) break;
  }
  printf("normal speed keeps up until everything is %d%% slower than expected\n", pct - 105);
  check(pct > 115, "with some room to spare");
  if (bad) printf("%d failed\n", bad);
  return bad != 0;
}
