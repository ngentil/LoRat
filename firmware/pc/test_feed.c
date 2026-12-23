// SPDX-License-Identifier: AGPL-3.0-or-later
// The feed between the radio's capture and the receiver: does core 0 only start work it has time for, does it get going again
// after a slow quarter, and does the timeline stay right when samples are dropped? The clock and the receiver are pretend.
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
  seen += (uint32_t)n; calls++; a->ch.rx.tick++; fake_cycles += cost;
}
void chain_gap(chain_t *c, uint64_t raw) { (void)c; gaps += (uint32_t)raw; }

static int bad;
static void check(int ok, const char *what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) bad++; }
static uint32_t seq;
static void unit(void) { if (seq & 1) stream_unit_core1(seq, 0, 0, 0, 0, 0, 0); else stream_unit(seq, 0, 0, 0, 0, 0, 0); seq++; }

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
  if (bad) printf("%d failed\n", bad);
  return bad != 0;
}
