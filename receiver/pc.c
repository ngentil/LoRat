// SPDX-License-Identifier: AGPL-3.0-or-later
// Lets sim/receiver.py run the receiver on a PC.
#include "rx.h"
#include <stdlib.h>
#include <string.h>
typedef struct { rx_t rx; float hist[16][2], got[64 + 15][2]; int have; } pc_t;
void *pc_new(const uint8_t *key, int n, const char *names, uint32_t slot) {
  static uint8_t *pats;                  // the same key and slot every time, so work them out once
  static uint8_t *fresh;
  pc_t *p = calloc(1, sizeof *p);
  if (!pats) {
    pats = malloc(PIPS * FIRST); fresh = malloc(PIPS * FIRST);
    rx_init(&p->rx, fresh, key, n, names, slot); rx_first(&p->rx, slot, 0, 20);
  }
  memcpy(pats, fresh, PIPS * FIRST);     // later bytes write over the start of it
  rx_init(&p->rx, pats, key, n, names, slot);
  return p;
}
void pc_coarse(pc_t *p) { p->rx.coarse = 1; }
void pc_feed(pc_t *p, const int16_t (*in)[2], int n) {
  for (; n >= 32 && !p->rx.done; n -= 32, in += 32) {
    p->have += resample(in, 32, p->got + p->have, 0, p->hist);
    if (p->have >= 64) { rx_quarter(&p->rx, p->got); p->have -= 64; memmove(p->got, p->got + 64, p->have * 8); }
  }
}
int pc_result(pc_t *p, uint8_t *msg, int *info) {
  memcpy(msg, p->rx.msg, p->rx.done);
  info[0] = p->rx.number; info[1] = p->rx.attempt; info[2] = p->rx.heard_listen; info[3] = p->rx.weak; info[4] = p->rx.bshift;
  return p->rx.done;
}
void pc_free(pc_t *p) { free(p); }
void pc_pattern(const uint8_t *key, int n, const char *message, uint8_t *spots) {   // message ends in "|slot|"
  hmac_t k; hmac_key(&k, key, n); pattern(&k, &k.in, message, strlen(message), spots);
}
