// SPDX-License-Identifier: AGPL-3.0-or-later
// The first-byte tables, worked out a small go at a time as a board does it (rx_table_go): are they the same as the ones worked out in
// one piece, and is every go small enough for core 0? A real board spent 1.16 ms on one go at a time slot's table. It has 1.02.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "air.h"

// The S3's data cache as LoRat has it: 32 KB, 8 ways, lines of 32 bytes. The one used longest ago goes first.
#define WAYS 8
#define LINE 32
#define SETS (32768 / WAYS / LINE)
static long tags[SETS][WAYS], misses;
static void touch(long at) {
  long line = at / LINE, *s = tags[line % SETS];
  int w = 0;
  while (w < WAYS - 1 && s[w] != line + 1) w++;
  if (s[w] != line + 1) misses++;
  for (; w; w--) s[w] = s[w - 1];
  s[0] = line + 1;
}
static int bad;
static void check(int ok, const char *what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) bad++; }
static int act(proto_t *p, int peer, const uint8_t *m, int n, uint8_t *ans) { (void)p; (void)peer; (void)m; (void)n; ans[0] = ANS_DONE; return 1; }
static uint32_t rand32(void) { return 4; }

int main(void) {
  static proto_t p; static air_t a; static rx_t whole;
  static const uint8_t KEY[32] = "a test key, for no real board..";
  const long room = (long)SLOTS * PIPS * FIRST + PIPS * NEXT + PIPS * LOSTN + BATCHSIZE;
  uint8_t *ps = aligned_alloc(64, room), *was = malloc(room), *other = malloc(PIPS * FIRST);
  rx_mem_t mem = {{0}, 0, 0, 0, 0, 0, 0};
  for (int t = 0; t < SLOTS; t++) mem.tab[t] = ps + (long)t * PIPS * FIRST;
  mem.next = ps + (long)SLOTS * PIPS * FIRST; mem.lost = mem.next + PIPS * NEXT; mem.batch = mem.lost + PIPS * LOSTN;
  static uint16_t sum[FIRST], looks[LOOKSIZE];
  mem.sum = sum; mem.looks = looks;
  memset(ps, 0xFF, room);                  // no pattern has a spot over 127, so every write shows
  proto_init(&p, "1a2b3c4d", 1, 60, act, rand32);
  proto_add_peer(&p, "5e6f7081", KEY);
  air_init(&a, &p, &mem);

  // Every go, with no time slot and then with one: what it wrote, and what that would have cost the cache
  long goes = 0, most = 0, direct = 0;
  int early = 0;
  for (int part = 0; part < 2; part++) {
    a.last_slot = part ? 100 : 0;
    if (part) a.ch.rx.slot = 100;
    for (;;) {
      memcpy(was, ps, room);
      if (!air_spare(&a)) break;
      goes++;
      misses = 0;
      for (long i = 0; i < room; i++) if (ps[i] != was[i]) touch(i);
      if (misses > most) most = misses;
      if (!part && a.ch.rx.lost_ready != !a.lost_todo) early++;
    }
    if (!part) check(a.ch.rx.lost_ready && !a.lost_todo, "the table for \"lost\" gets finished with no clock");
  }
  // the old way, for comparison: 8 patterns straight into a time slot's table
  memset(tags, 0, sizeof tags); misses = 0;
  for (int n = 0; n < 10; n++) for (int b = 0; b < 8; b++) for (int r = 0; r < PIPS; r++) touch((long)r * FIRST + n * 8 + b);
  direct = misses / 10;
  printf("%ld goes, %ld cache lines fetched in the worst one. Straight into the table: %ld\n", goes, most, direct);
  check(direct >= 500, "the cache model shows why a board was slow");
  check(most <= 2 * PIPS, "no go fetches more than two lines a row");
  check(goes == (LOSTN + 3 * FIRST) / GO_PATTERNS + (LOSTN + 3 * FIRST) / BATCH, "nothing is worked out twice");
  check(!early, "a table isn't used before it's finished");

  // the same tables, in one piece
  rx_mem_t m2 = mem;
  for (int t = 0; t < SLOTS; t++) m2.tab[t] = other;
  m2.lost = other; m2.batch = 0;
  char names[24] = "5e6f7081>1a2b3c4d";
  rx_init(&whole, &m2, p.peer[0].pair, 32, names, 100);
  rx_lost(&whole);
  check(!memcmp(other, mem.lost, PIPS * LOSTN), "\"lost\": the same as in one piece");
  int same = 0, seen = 0;
  for (int t = 0; t < SLOTS; t++) {
    uint32_t s = a.ch.rx.tabslot[t];
    if (s < 99 || s > 101) continue;
    seen |= 1 << (s - 99);
    rx_first(&whole, 0, s, 0, 20);
    same += !memcmp(other, mem.tab[t], PIPS * FIRST);
  }
  check(same == 3 && seen == 7, "all three time slots: the same as in one piece");

  // a new key part way through a batch, and with a full one waiting
  for (int k = 1; k <= 5; k++) {
    air_rekey(&a, 0);
    a.last_slot = 100;
    for (int i = 0; i < 400 + k; i++) air_spare(&a);        // well into the first slot's table
    air_rekey(&a, 0);
    while (air_spare(&a)) {}
    rx_lost(&whole);
    if (memcmp(other, mem.lost, PIPS * LOSTN)) same = -1;
    for (int t = 0; t < SLOTS; t++) { rx_first(&whole, 0, a.ch.rx.tabslot[t], 0, 20); if (memcmp(other, mem.tab[t], PIPS * FIRST)) same = -1; }
  }
  check(same == 3, "a new key part way through starts clean");
  return bad ? 1 : 0;
}
