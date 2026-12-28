// SPDX-License-Identifier: AGPL-3.0-or-later
// Lets sim/receiver.py run the receiver on a PC.
#include "rx.h"
#include <stdlib.h>
#include <string.h>
typedef struct { rx_t rx; rx_mem_t mem; int16_t hist[2][32], got[64 + 15][2]; int have; } pc_t;
static rx_mem_t fresh;                   // the same key and slot every time, so work the tables out once
static uint8_t fkey[64]; static int fn = -1; static char fnames[24]; static uint32_t fslot;
void *pc_new(const uint8_t *key, int n, const char *names, uint32_t slot) {
  pc_t *p = calloc(1, sizeof *p);
  if (!fresh.next) {
    for (int t = 0; t < SLOTS; t++) fresh.tab[t] = malloc(PIPS * FIRST);
    fresh.next = malloc(PIPS * NEXT); fresh.lost = malloc(PIPS * LOSTN); fresh.sum = malloc(FIRST * sizeof *fresh.sum);
  }
  if (fn != n || memcmp(fkey, key, n) || strcmp(fnames, names) || fslot != slot) {
    rx_init(&p->rx, &fresh, key, n, names, slot);
    for (int t = 0; t < SLOTS; t++) rx_first(&p->rx, t, slot + t - 1, 0, 20);
    rx_lost(&p->rx);
    memcpy(fkey, key, n); fn = n; strncpy(fnames, names, 23); fslot = slot;
  }
  p->mem.next = malloc(PIPS * NEXT);     // the only table a read writes to
  p->mem.sum = malloc(FIRST * sizeof *p->mem.sum);
  for (int t = 0; t < SLOTS; t++) p->mem.tab[t] = fresh.tab[t];
  p->mem.lost = fresh.lost;
  rx_init(&p->rx, &p->mem, key, n, names, slot);
  for (int t = 0; t < SLOTS; t++) { p->rx.tabslot[t] = slot + t - 1; p->rx.tabcols[t] = FIRST; }
  p->rx.lost_ready = 1;
  return p;
}
void pc_expect(pc_t *p, int tick, int shift, uint32_t slot, int number, int attempt, const uint8_t *msg, int len) {
  rx_expect(&p->rx, tick, shift, slot, number, attempt, msg, len);
}
int pc_tick(pc_t *p) { return p->rx.tick; }
void pc_feed(pc_t *p, const int16_t (*in)[2], int n) {
  for (; n >= 32 && !p->rx.done; n -= 32, in += 32) {
    p->have += resample(in, 32, p->got + p->have, p->hist);
    if (p->have >= 64) { rx_quarter(&p->rx, p->got); p->have -= 64; memmove(p->got, p->got + 64, p->have * 4); }
  }
}
int pc_result(pc_t *p, uint8_t *msg, int *info) {
  memcpy(msg, p->rx.msg, p->rx.done);
  info[0] = p->rx.number; info[1] = p->rx.attempt; info[2] = p->rx.heard_listen; info[3] = p->rx.weak; info[4] = p->rx.bshift;
  info[5] = p->rx.heard_lost; info[6] = p->rx.answer; info[7] = p->rx.rslot; info[8] = p->rx.notable; info[9] = p->rx.btick;
  return p->rx.done;
}
void pc_free(pc_t *p) { free(p->mem.next); free(p->mem.sum); free(p); }
void pc_pattern(const uint8_t *key, int n, const char *message, uint8_t *spots) {   // message ends in "|slot|"
  hmac_t k; hmac_key(&k, key, n); pattern(&k, &k.in, message, strlen(message), spots);
}
