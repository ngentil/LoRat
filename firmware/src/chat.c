// SPDX-License-Identifier: AGPL-3.0-or-later
#include "chat.h"
#include <string.h>

void chat_init(chat_t *c, uint32_t random) {
  memset(c, 0, sizeof *c);
  c->boot = random | 1;
  c->id = (uint16_t)(random >> 8);     // so the first message after a restart isn't taken for the last one before it
}

static int waiting(const chat_msg_t *m) { return m->seq && (m->state == CHAT_WAIT || m->state == CHAT_SENDING); }

// Room for one more: an empty place, or the oldest that isn't still waiting to go. There's always one, as only 4 can wait.
static chat_msg_t *room(chat_t *c) {
  chat_msg_t *best = 0;
  for (int i = 0; i < CHAT_KEEP; i++) {
    if (waiting(&c->m[i])) continue;
    if (!best || c->m[i].seq < best->seq) best = &c->m[i];
  }
  memset(best, 0, sizeof *best);
  best->seq = ++c->seq;
  return best;
}

uint32_t chat_write(chat_t *c, int peer, const char *text, int len, uint32_t now) {
  int n = 0;
  for (int i = 0; i < CHAT_KEEP; i++) n += waiting(&c->m[i]);
  if (n >= CHAT_WAITING || len < 1 || len > CHAT_BYTES || peer < 0 || peer >= PROTO_PEERS) return 0;
  chat_msg_t *m = room(c);
  m->ms = m->moved_ms = now;
  m->state = CHAT_WAIT; m->peer = (uint8_t)peer; m->id = c->id++;
  m->len = (uint16_t)len;
  memcpy(m->text, text, (size_t)len);
  return m->seq;
}

const chat_msg_t *chat_after(const chat_t *c, uint32_t seq) {
  const chat_msg_t *best = 0;
  for (int i = 0; i < CHAT_KEEP; i++)
    if (c->m[i].seq > seq && (!best || c->m[i].seq < best->seq)) best = &c->m[i];
  return best;
}

// The oldest waiting message for each peer goes first, whole, before that peer's next one.
static chat_msg_t *going(chat_t *c, unsigned up) {
  chat_msg_t *best = 0;
  for (int i = 0; i < CHAT_KEEP; i++)
    if (waiting(&c->m[i]) && (up >> c->m[i].peer & 1) && (!best || c->m[i].seq < best->seq)) best = &c->m[i];
  return best;
}

int chat_next(chat_t *c, unsigned up, int maxlen, uint32_t now, int *peer, uint8_t *out) {
  if (c->on_air) return 0;
  for (int i = 0; i < CHAT_KEEP; i++)
    if (waiting(&c->m[i]) && now - c->m[i].moved_ms > CHAT_GIVE_UP_MS) c->m[i].state = CHAT_FAILED;
  chat_msg_t *m = going(c, up);
  const int fit = maxlen - CHAT_HEAD;
  if (!m || fit < CHAT_BYTES / 15) return 0;
  const int parts = (m->len + fit - 1) / fit;
  if (parts != m->parts) { m->parts = (uint8_t)parts; m->part = 0; }   // the mode has changed since it was started
  const int at = m->part * fit, n = m->len - at < fit ? m->len - at : fit;
  out[0] = B_CHAT; out[1] = (uint8_t)(m->id >> 8); out[2] = (uint8_t)m->id; out[3] = (uint8_t)(m->part << 4 | (parts - 1));
  memcpy(out + CHAT_HEAD, m->text + at, (size_t)n);
  *peer = m->peer;
  return CHAT_HEAD + n;
}

void chat_sent(chat_t *c) { c->on_air = 1; }

void chat_done(chat_t *c, const proto_done_t *d, uint32_t now) {
  if (d->msg[0] != B_CHAT || d->len <= CHAT_HEAD) return;     // on_air stays until the board has taken its break
  for (int i = 0; i < CHAT_KEEP; i++) {
    chat_msg_t *m = &c->m[i];
    if (!waiting(m) || m->peer != d->peer || m->id != (d->msg[1] << 8 | d->msg[2]) || m->part != d->msg[3] >> 4) continue;
    if (d->result != R_ANSWERED) return;                         // the same part goes again: the other board drops it if it had it
    if (d->ans[0] == ANS_DONE) {
      m->moved_ms = now; m->state = CHAT_SENDING;
      if (++m->part >= m->parts) m->state = CHAT_DELIVERED;
    } else if (d->ans[0] == ANS_UNKNOWN) m->state = CHAT_OLD_FIRMWARE;
    else if (m->part) m->part = 0;                               // it restarted part way: from the top
    else m->state = CHAT_FAILED;
    return;
  }
}

int chat_heard(chat_t *c, int peer, const uint8_t *msg, int len, uint32_t now) {
  if (len <= CHAT_HEAD || peer < 0 || peer >= PROTO_PEERS) return ANS_REFUSED;
  chat_in_t *q = &c->in[peer];
  const int part = msg[3] >> 4, parts = (msg[3] & 15) + 1, n = len - CHAT_HEAD, id = msg[1] << 8 | msg[2];
  if (part >= parts) return ANS_REFUSED;
  const int same = q->parts == parts && q->id == id;
  if (same && part < q->next) return ANS_DONE;                   // we have this one: only our answer was lost
  if (part == 0) { memset(q, 0, sizeof *q); q->id = (uint16_t)id; q->parts = (uint8_t)parts; }
  else if (!same || part != q->next) return ANS_REFUSED;
  if (q->len + n > CHAT_BYTES) { memset(q, 0, sizeof *q); return ANS_REFUSED; }
  memcpy(q->text + q->len, msg + CHAT_HEAD, (size_t)n);
  q->len = (uint16_t)(q->len + n);
  if (++q->next < parts) return ANS_DONE;
  chat_msg_t *m = room(c);
  m->ms = m->moved_ms = now;
  m->state = CHAT_GOT; m->peer = (uint8_t)peer; m->id = q->id;
  m->len = q->len;
  for (int i = 0; i < q->len; i++) m->text[i] = q->text[i] ? q->text[i] : ' ';
  return ANS_DONE;
}

void chat_clear(chat_t *c) {
  memset(c->m, 0, sizeof c->m);
  for (int i = 0; i < PROTO_PEERS; i++) { memset(c->in[i].text, 0, sizeof c->in[i].text); if (c->in[i].next < c->in[i].parts) c->in[i].parts = 0; }
  // on_air stays: a part that has gone out still gets its answer, or misses it
}
