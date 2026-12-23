// SPDX-License-Identifier: AGPL-3.0-or-later
// The board's own check: its patterns must match tests/protocol-vectors.json, as they do on the PC. Runs at power-up and on
// {"cmd":"selftest"}, with whichever SHA-256 the receiver is using (the chip's unit, or the plain C).
#include <string.h>
#include "json.h"
#include "proto.h"
#include "selftest.h"
#include "vectors_gen.h"

static int hexbytes(const char *s, uint8_t *out) {
  int n = (int)strlen(s) / 2;
  return unhex(s, out, n) ? n : -1;
}
typedef struct { uint8_t spots[PROTO_MAXSYM][PIPS]; proto_t a, b; } work_t;
int selftest_scratch(void) { return (int)sizeof(work_t); }

int selftest_vectors(char *why, int cap, void *scratch, int scratch_len) {
  if (scratch_len < (int)sizeof(work_t)) { strncpy(why, "no room to run the check", cap); return 0; }
  work_t *w = scratch;
  uint8_t (*spots)[PIPS] = w->spots;
  proto_t *pa = &w->a, *pb = &w->b;
  uint8_t group[32], rnd[4];
  unhex(VEC_GROUP, group, 32);
  unhex(VEC_RANDOM, rnd, 4);
  for (unsigned i = 0; i < sizeof VEC_CASES / sizeof VEC_CASES[0]; i++) {
    const vec_case_t *c = &VEC_CASES[i];
    proto_init(pa, c->tx, 1, 60, 0, 0); proto_add_peer(pa, c->rx, group);
    proto_init(pb, c->rx, 0, 60, 0, 0); proto_add_peer(pb, c->tx, group);
    if (c->session) {
      session_key(pa->peer[0].pair, rnd, pa->peer[0].sess); pa->peer[0].has_sess = 1;
      memcpy(pb->peer[0].sess, pa->peer[0].sess, 32); pb->peer[0].has_sess = 1;
    }
    uint8_t m[MAXLEN], an[MAXLEN];
    int ml = hexbytes(c->msg, m), al = hexbytes(c->ans, an);
    int n = proto_symbols(pa, 0, "message", c->slot, c->number, c->attempt, m, ml, 0, 0, 0, spots);
    if (n != c->nm || memcmp(spots, c->mspots, (size_t)n * PIPS)) { strncpy(why, "message patterns differ from the vectors", cap); return 0; }
    n = proto_symbols(pb, 0, "answer", c->slot, c->number, c->attempt, m, ml, an, al, 0, spots);
    if (n != c->na || memcmp(spots, c->aspots, (size_t)n * PIPS)) { strncpy(why, "answer patterns differ from the vectors", cap); return 0; }
  }
  proto_init(pa, VEC_LOST_CASE.tx, 0, 60, 0, 0); proto_add_peer(pa, VEC_LOST_CASE.rx, group);
  int n = proto_symbols(pa, 0, "message", 0, 0, VEC_LOST_CASE.attempt, rnd, 4, 0, 0, 1, spots);
  if (n != VEC_LOST_CASE.n || memcmp(spots, VEC_LOST_CASE.spots, (size_t)n * PIPS)) { strncpy(why, "\"lost\" patterns differ from the vectors", cap); return 0; }
  memset(w, 0, sizeof *w);   // keys
  strncpy(why, "patterns match the vectors", cap);
  return 1;
}
