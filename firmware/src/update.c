// SPDX-License-Identifier: AGPL-3.0-or-later
#include "update.h"
#include <string.h>

// Times are compared this way round everywhere: one kept as "now | 1" can be a millisecond ahead
static int past(uint32_t now, uint32_t at) { return (int32_t)(now - at) >= 0; }
static void put24(uint8_t *b, uint32_t v) { b[0] = (uint8_t)(v >> 16); b[1] = (uint8_t)(v >> 8); b[2] = (uint8_t)v; }
static uint32_t get24(const uint8_t *b) { return (uint32_t)b[0] << 16 | (uint32_t)b[1] << 8 | b[2]; }

void up_init(up_t *u, int tx, const uint8_t run[4], uint8_t *buf, uint32_t room) {
  memset(u, 0, sizeof *u);
  u->tx = tx; u->buf = buf; u->room = buf ? room : 0;
  memcpy(u->run, run, 4);
}
int up_active(const up_t *u) { return u->state > UP_OFF && u->state < UP_DONE; }

// ---- the TX ---------------------------------------------------------------------------------------------------------
int up_begin(up_t *u, int peer, const uint8_t *file, uint32_t size, const uint8_t id[8], const uint8_t from[4], const uint8_t to[4], int min_clear, uint32_t now) {
  if (!u->tx) return UPW_NOT_RX;
  if (up_active(u)) return UPW_BUSY;
  if (!file || !size || size >= 1u << 23) return UPW_TOO_BIG;
  const int on_air = u->on_air;                           // an old one's last message may still be out
  uint8_t run[4]; memcpy(run, u->run, 4);
  up_init(u, 1, run, 0, 0);
  u->on_air = on_air;
  u->peer = peer; u->file = file; u->size = size; u->min_clear = min_clear;
  memcpy(u->id, id, 8); memcpy(u->from, from, 4); memcpy(u->to, to, 4);
  u->state = UP_ASK; u->weakest = 255; u->began_ms = u->moved_ms = u->since_ms = u->next_ms = now;
  return 0;
}
static void fail(up_t *u, int why) { u->state = UP_FAILED; u->why = why; u->fast = 0; }
void up_stop(up_t *u) { if (up_active(u) && u->state < UP_START) fail(u, UPW_STOPPED); }
static void go(up_t *u, int state, uint32_t now) { u->state = state; u->since_ms = now; u->next_ms = now; }
static void ask_again(up_t *u, uint32_t now, uint32_t wait) {       // from the signal test, in the board's own mode
  go(u, UP_ASK, now); u->next_ms = now + wait;
  u->fast = 0; u->asked = u->asks = 0; u->weakest = 255;
}

int up_next(up_t *u, const up_view_t *v, uint8_t *out) {
  const uint32_t now = v->now;
  if (!u->tx || !up_active(u) || u->on_air) return 0;
  if (u->state == UP_BACK ? past(now, u->since_ms + UP_BACK_MS) : past(now, u->moved_ms + UP_GIVE_UP_MS)) { fail(u, UPW_NO_ANSWER); return 0; }
  if (u->fast && u->state != UP_SETTLE && past(now, u->fast_ms + UP_ALONE_TX_MS)) {      // on our own in fast mode
    if (u->pieces < UP_TEST && ++u->rounds >= UP_ROUNDS) { fail(u, UPW_WEAK_FAST); return 0; }
    u->resumed++; ask_again(u, now, 0);
    return 0;
  }
  if (v->slow != (u->fast ? 0 : v->own_slow) || !v->locked || !past(now, u->next_ms)) return 0;
  out[0] = B_UPDATE;
  switch (u->state) {
  case UP_ASK: case UP_BACK:
    out[1] = UPO_ASK; put24(out + 2, u->size); memcpy(out + 5, u->id, 8); memcpy(out + 13, u->from, 4); memcpy(out + 17, u->to, 4);
    return 21;
  case UP_AGREE: out[1] = UPO_FAST; out[2] = u->id[0]; return 3;
  case UP_SETTLE: go(u, u->have < u->size ? UP_SEND : UP_FINISH, now); u->fast_ms = u->fast_from = now; u->bytes_sent = 0; u->pieces = u->tries = 0; return 0;
  case UP_SEND: {
    uint32_t n = u->size - u->have;
    if (n > (uint32_t)(v->maxlen - UP_HEAD)) n = (uint32_t)(v->maxlen - UP_HEAD);
    put24(out + 1, u->have); out[1] |= 128; out[4] = u->id[0];
    memcpy(out + UP_HEAD, u->file + u->have, n);
    return UP_HEAD + (int)n;
  }
  case UP_FINISH: out[1] = UPO_FINISH; out[2] = u->id[0]; return 3;
  case UP_START: out[1] = UPO_START; out[2] = u->id[0]; return 3;
  }
  return 0;
}
void up_sent(up_t *u) { u->on_air = 1; }

void up_done(up_t *u, const proto_done_t *d, const up_view_t *v) {
  if (d->msg[0] != B_UPDATE) return;
  const uint32_t now = v->now;
  u->on_air = 0;
  if (!up_active(u) || d->peer != u->peer) return;
  const int piece = d->msg[1] >> 7, op = d->msg[1], ok = d->result == R_ANSWERED;
  const uint8_t *a = d->ans; const int n = d->ans_len;
  if (ok) { u->fast_ms = now; if (n < 1 || a[0] == ANS_UNKNOWN) { fail(u, UPW_OLD_FIRMWARE); return; } }
  switch (u->state) {
  case UP_ASK:
    if (piece || op != UPO_ASK) return;                     // an old one
    u->asked++;
    if (ok && a[0] != ANS_DONE) { fail(u, n > 1 ? a[1] : UPW_BROKEN); if (u->why == UPW_HAS_IT) { u->state = UP_DONE; u->why = UPW_HAS_IT; } return; }
    if (ok && n >= 5) {
      u->asks++;
      const int c = a[4] < v->clear ? a[4] : v->clear;      // the worse of the two ways
      if (c < u->weakest) u->weakest = c;
      u->have = get24(a + 1) <= u->size ? get24(a + 1) : 0;
    }
    if (u->asked < UP_ASKS) return;
    if (u->asks < UP_ASKS || u->weakest < u->min_clear) {
      if (!u->times_fast) fail(u, UPW_WEAK); else ask_again(u, now, UP_AGAIN_MS);
      return;
    }
    if (v->own_slow) go(u, UP_AGREE, now); else { u->times_fast++; go(u, UP_SETTLE, now); }
    return;
  case UP_AGREE:
    if (piece || op != UPO_FAST) return;
    if (!ok) { ask_again(u, now, UP_ALONE_RX_MS); return; }        // the RX may have gone: it'll be back by then
    if (a[0] != ANS_DONE) { ask_again(u, now, 0); return; }
    u->fast = 1; u->times_fast++; go(u, UP_SETTLE, now); u->next_ms = now + UP_SWITCH_MS + 2000; u->fast_ms = u->next_ms;
    return;
  case UP_SEND:
    if (!piece) return;
    u->tries += d->tries;
    if (ok && a[0] == ANS_DONE && n >= 4) {
      const uint32_t h = get24(a + 1);
      if (h > u->have && h <= u->size) { u->bytes_sent += h - u->have; u->moved_ms = now; u->pieces++; }
      if (h <= u->size) u->have = h;
      if (u->pieces == UP_TEST && u->tries > UP_TEST_TRIES) {       // it works, but only just: hours of this is no use
        if (++u->rounds >= UP_ROUNDS) fail(u, UPW_WEAK_FAST); else { u->pieces = 0; ask_again(u, now, 0); u->next_ms = now + UP_ALONE_RX_MS; }
        return;
      }
      if (u->pieces >= UP_TEST) u->rounds = 0;
      if (u->have >= u->size) go(u, UP_FINISH, now);
    } else if (ok) { u->resumed++; ask_again(u, now, UP_ALONE_RX_MS); }  // it has restarted, and forgotten
    return;
  case UP_FINISH:
    if (piece || op != UPO_FINISH) return;
    if (ok && a[0] == ANS_DONE && n >= 3) {
      u->moved_ms = now;
      if (a[1] == UPB_READY) { go(u, UP_START, now); return; }
      if (a[1] == UPB_BAD) { fail(u, a[2]); return; }
      if (past(now, u->since_ms + UP_BUILD_MS)) { fail(u, UPW_BROKEN); return; }
      u->next_ms = now + 4000;
    } else if (ok) { u->resumed++; ask_again(u, now, UP_ALONE_RX_MS); }
    return;
  case UP_START:
    if (piece || op != UPO_START) return;
    if (ok && a[0] != ANS_DONE) { u->resumed++; ask_again(u, now, UP_ALONE_RX_MS); return; }
    u->fast = 0; go(u, UP_BACK, now); u->next_ms = now + 15000;    // no answer: it may have gone all the same, and asking shows which
    return;
  case UP_BACK:
    if (piece || op != UPO_ASK || !ok) return;
    if (a[0] == ANS_DONE) { fail(u, UPW_WENT_BACK); return; }       // it can still use these changes, so it's still on the old one
    u->why = n > 1 ? a[1] : UPW_BROKEN;
    u->state = u->why == UPW_HAS_IT ? UP_DONE : UP_FAILED;
    return;
  }
}

int32_t up_eta_s(const up_t *u, uint32_t now) {
  if (u->state == UP_FINISH || u->state == UP_START || u->state == UP_BACK) return 60;
  if (u->state != UP_SEND || u->pieces < UP_TEST || !u->bytes_sent) return -1;
  const uint32_t took = (now - u->fast_from) / 100 + 1;                              // tenths of a second
  return (int32_t)((uint64_t)(u->size - u->have) * took / u->bytes_sent / 10) + 60;    // a minute to put it together, restart and lock again
}

// ---- the RX ---------------------------------------------------------------------------------------------------------
static int no(uint8_t *ans, int why) { ans[0] = ANS_REFUSED; ans[1] = (uint8_t)why; return 2; }
int up_heard(up_t *u, int peer, const uint8_t *msg, int len, const up_view_t *v, uint8_t *ans) {
  if (u->tx) return no(ans, UPW_NOT_RX);                            // a TX is only updated by USB
  if (len < 3) return no(ans, UPW_BROKEN);
  ans[0] = ANS_DONE;
  if (msg[1] & 128) {                                                // a piece
    const uint32_t at = get24(msg + 1) & 0x7fffff, n = (uint32_t)len - UP_HEAD;
    if (len <= UP_HEAD || !u->size || peer != u->peer || msg[4] != u->id[0] || u->go_ms) return no(ans, UPW_BUSY);
    if (at == u->have && n <= u->size - at) {
      memcpy(u->buf + at, msg + UP_HEAD, n); u->have += n;
      if (u->have == u->size) u->build = UPB_WANTED;
    }
    put24(ans + 1, u->have);                                        // whatever came, this is what it has
    return 4;
  }
  if (msg[1] == UPO_ASK) {
    if (len != 21) return no(ans, UPW_BROKEN);
    const uint32_t size = get24(msg + 2);
    if (!u->room) return no(ans, UPW_NO_ROOM);
    if (!memcmp(msg + 17, u->run, 4)) return no(ans, UPW_HAS_IT);
    if (memcmp(msg + 13, u->run, 4)) return no(ans, UPW_OTHER_VERSION);
    if (!size || size > u->room) return no(ans, UPW_TOO_BIG);
    if (u->size != size || memcmp(u->id, msg + 5, 8) || u->build == UPB_BAD) {
      u->size = size; u->have = 0; u->build = u->build_why = 0; u->go_ms = 0;
      memcpy(u->id, msg + 5, 8); memcpy(u->from, msg + 13, 4); memcpy(u->to, msg + 17, 4);
    }
    u->peer = peer;
    put24(ans + 1, u->have); ans[4] = (uint8_t)(v->clear < 0 ? 0 : v->clear > 255 ? 255 : v->clear);
    return 5;
  }
  if (!u->size || peer != u->peer || msg[2] != u->id[0]) return no(ans, UPW_BUSY);
  switch (msg[1]) {
  case UPO_FAST: u->agreed_ms = v->now | 1; return 1;
  case UPO_FINISH:
    if (u->have != u->size) return no(ans, UPW_BUSY);
    ans[1] = (uint8_t)u->build; ans[2] = (uint8_t)u->build_why;
    return 3;
  case UPO_START:
    if (u->build != UPB_READY) return no(ans, UPW_BUSY);
    if (!u->go_ms) u->go_ms = (v->now + 4000) | 1;
    ans[1] = 4;
    return 2;
  case UPO_STOP: u->size = u->have = 0; u->agreed_ms = 0; u->build = 0; return 1;
  }
  return no(ans, UPW_BROKEN);
}

int up_slow(up_t *u, const up_view_t *v) {
  if (u->tx) return u->fast ? 0 : v->own_slow;
  if (!u->agreed_ms) return v->own_slow;
  const uint32_t from = (int32_t)(v->heard_ms - u->agreed_ms) > 0 ? v->heard_ms : u->agreed_ms;      // heard since it agreed, or not
  if (!u->fast) { if (past(v->now, from + UP_SWITCH_MS)) { u->fast = 1; u->fast_ms = v->now; } }
  else if (past(v->now, ((int32_t)(from - u->fast_ms) > 0 ? from : u->fast_ms) + UP_ALONE_RX_MS)) { u->fast = 0; u->agreed_ms = 0; }
  return u->fast ? 0 : v->own_slow;
}
