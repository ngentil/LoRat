// SPDX-License-Identifier: AGPL-3.0-or-later
// The LoRat protocol. See proto.h and docs/PROTOCOL.md; the exact text of every pattern is in lorat/protocol.py.
#include "proto.h"
#include <string.h>

// ---- SHA-256 and HMAC, with the receiver's block function (the chip's SHA unit on a board) ----------------------
typedef struct { uint32_t h[8]; uint8_t buf[64]; uint32_t len; } sha256_t;
static void s_start(sha256_t *s) {
  static const uint32_t H[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
  memcpy(s->h, H, 32); s->len = 0;
}
static void s_add(sha256_t *s, const void *d, size_t n) {
  const uint8_t *p = d;
  size_t have = s->len & 63;
  s->len += n;
  while (n) {
    size_t k = 64 - have < n ? 64 - have : n;
    memcpy(s->buf + have, p, k); p += k; n -= k; have += k;
    if (have == 64) { rx_sha_block(s->h, s->buf); have = 0; }
  }
}
static void s_end(sha256_t *s, uint8_t *out) {
  size_t have = s->len & 63;
  uint32_t bits = s->len * 8;
  s->buf[have++] = 0x80;
  if (have > 56) { memset(s->buf + have, 0, 64 - have); rx_sha_block(s->h, s->buf); have = 0; }
  memset(s->buf + have, 0, 60 - have);
  for (int i = 0; i < 4; i++) s->buf[60 + i] = bits >> (24 - 8 * i);
  rx_sha_block(s->h, s->buf);
  for (int i = 0; i < 8; i++) { uint32_t v = s->h[i]; out[0] = v >> 24; out[1] = v >> 16; out[2] = v >> 8; out[3] = v; out += 4; }
}
void hmac_sha256(const uint8_t *key, size_t kn, const void *msg, size_t n, uint8_t out[32]) {
  uint8_t k[64] = {0}, pad[64], inner[32];
  sha256_t s;
  if (kn > 64) { s_start(&s); s_add(&s, key, kn); s_end(&s, k); } else memcpy(k, key, kn);
  for (int i = 0; i < 64; i++) pad[i] = k[i] ^ 0x36;
  s_start(&s); s_add(&s, pad, 64); s_add(&s, msg, n); s_end(&s, inner);
  for (int i = 0; i < 64; i++) pad[i] = k[i] ^ 0x5c;
  s_start(&s); s_add(&s, pad, 64); s_add(&s, inner, 32); s_end(&s, out);
}

// ---- text ---------------------------------------------------------------------------------------------------------
static char *put(char *p, const char *s) { while (*s) *p++ = *s++; return p; }
static char *num(char *p, uint32_t v) { char b[10]; int n = 0; do b[n++] = '0' + v % 10; while (v /= 10); while (n) *p++ = b[--n]; return p; }
static char *hex(char *p, const uint8_t *d, int n) {
  static const char H[] = "0123456789abcdef";
  for (int i = 0; i < n; i++) { *p++ = H[d[i] >> 4]; *p++ = H[d[i] & 15]; }
  return p;
}

void pair_key(const uint8_t group_key[32], const char *a, const char *b, uint8_t out[32]) {
  char m[40], *p = put(m, "lorat-v1/");
  const char *lo = strcmp(a, b) < 0 ? a : b, *hi = lo == a ? b : a;
  p = put(p, lo); *p++ = '/'; p = put(p, hi);
  hmac_sha256(group_key, 32, m, p - m, out);
}
void session_key(const uint8_t pair[32], const uint8_t caller[4], const uint8_t answerer[4], uint8_t out[32]) {
  char m[32], *p = put(m, "v2/session/");
  p = hex(p, caller, 4); *p++ = '/'; p = hex(p, answerer, 4);
  hmac_sha256(pair, 32, m, p - m, out);
}

// ---- patterns -----------------------------------------------------------------------------------------------------
static void one(const hmac_t *k, const char *text, char *end, uint32_t slot, uint8_t *spots) {
  char *p = end;
  *p++ = '|'; p = num(p, slot); *p++ = '|';
  pattern(k, &k->in, text, p - text, spots);
}
const uint8_t *proto_key(const proto_t *p, int peer) { return p->peer[peer].has_sess ? p->peer[peer].sess : p->peer[peer].pair; }

// kind "message": a listen-up (or "lost") and the bytes, sent by us. kind "answer": our answer to the peer's message.
int proto_symbols(const proto_t *p, int peer, const char *kind, uint32_t slot, int number, int attempt, const uint8_t *msg,
                  int len, const uint8_t *ans, int ans_len, int lost, uint8_t (*spots)[PIPS]) {
  hmac_t k;
  hmac_key(&k, lost ? p->peer[peer].pair : proto_key(p, peer), 32);
  if (lost) slot = 0;
  char t[340], *base = put(put(put(put(t, "v1/"), p->me), ">"), p->peer[peer].name);
  int n = 0;
  if (!strcmp(kind, "message")) {
    one(&k, t, put(base, lost ? "/lost" : "/listen up"), slot, spots[n++]);
    for (int i = 0; i < len; i++) {
      char *q = put(base, "/data/");
      q = num(q, number); *q++ = '/'; q = num(q, attempt); *q++ = '/'; q = num(q, i); *q++ = '/';
      q = hex(q, msg, i); *q++ = '/'; q = hex(q, msg + i, 1); q = put(q, i == len - 1 ? "/last" : "/more");
      one(&k, t, q, slot, spots[n++]);
    }
  } else {
    for (int i = 0; i < ans_len; i++) {
      char *q = put(base, "/answer/");
      q = num(q, number); *q++ = '/'; q = num(q, attempt); *q++ = '/'; q = num(q, i); *q++ = '/';
      q = hex(q, msg, len); *q++ = '.'; q = hex(q, ans, i); *q++ = '/'; q = hex(q, ans + i, 1); q = put(q, i == ans_len - 1 ? "/last" : "/more");
      one(&k, t, q, slot, spots[n++]);
    }
  }
  return n;
}

// ---- the clock ----------------------------------------------------------------------------------------------------
uint32_t proto_slot(const proto_t *p, uint32_t now_ms) { return p->has_clock ? (now_ms - p->clock_at) / PROTO_SLOT_MS + 1 : 0; }
#define LOST_BYTE_MS 140u             // a byte on the air: 64 pips of 2.1845 ms
#define SLOT_EDGE_MS 1500u            // this near the end of a slot, two boards may honestly disagree which one it is
static uint32_t into_slot(const proto_t *p, uint32_t now_ms) { return (now_ms - p->clock_at) % PROTO_SLOT_MS; }
static void slots_back(proto_t *p, uint32_t s, const peer_t *but);
void proto_set_time(proto_t *p, uint32_t now_ms, uint64_t epoch_ms) {
  // Slots count from the start of the epoch, so every board set by a phone agrees. Kept to 32 bits of ms: wraps after 49 days,
  // well beyond the daily time check the protocol asks for.
  p->clock_at = now_ms - (uint32_t)(epoch_ms % (PROTO_SLOT_MS * 400000ull));
  p->has_clock = 1; p->clock_rough = 0;
  slots_back(p, proto_slot(p, now_ms), 0);
}

// ---- setting up -----------------------------------------------------------------------------------------------------
void proto_init(proto_t *p, const char *me, int tx, uint32_t gap_ms, proto_act_fn act, uint32_t (*random32)(void)) {
  memset(p, 0, sizeof *p);
  strncpy(p->me, me, 8);
  p->tx = tx; p->maxlen = MAXLEN; p->stretch = 1; p->gap_ms = gap_ms; p->act = act; p->random32 = random32;
  p->restarted = 1;
  p->dummy_avg_ms = 300000;
}
int proto_add_peer(proto_t *p, const char *name, const uint8_t group_key[32]) {
  if (p->npeer >= PROTO_PEERS || strlen(name) != 8 || !strcmp(name, p->me)) return -1;
  peer_t *q = &p->peer[p->npeer];
  memset(q, 0, sizeof *q);
  strncpy(q->name, name, 8);
  pair_key(group_key, p->me, name, q->pair);
  q->got_num = -1;
  return p->npeer++;
}

// ---- sending --------------------------------------------------------------------------------------------------------
int proto_free(const proto_t *p) { return !p->busy || (p->checking && !p->pend_len); }
int proto_send(proto_t *p, int peer, const uint8_t *msg, int len, uint32_t now_ms) {
  if (!proto_free(p) || peer < 0 || peer >= p->npeer || len < 1 || len > p->maxlen) return 0;
  if (p->busy && p->waiting) {                          // a check-in is on air: this goes as soon as that's answered, or missed once
    memcpy(p->pend, msg, len); p->pend_len = len; p->pend_peer = peer;
    return 1;
  }
  p->checking = 0;
  memcpy(p->msg, msg, len); p->len = len; p->cur = peer;
  p->busy = 1; p->attempt = 0; p->lost_msg = 0; p->waiting = 0; p->number = -1;
  p->due_ms = now_ms; p->started_ms = now_ms;
  return 1;
}
static void finish(proto_t *p, int result, const uint8_t *ans, int ans_len, uint32_t now_ms) {
  if (p->checking) {                                    // nobody asked for it: not a result, and not in the counts
    p->checking = p->busy = p->waiting = 0;
    if (result == R_ANSWERED) p->check_ok = p->cur + 1;
    return;
  }
  proto_done_t *d = &p->done;
  d->result = result; d->peer = p->cur; d->tries = p->attempt + 1;
  memcpy(d->msg, p->msg, p->len); d->len = p->len;
  if (ans_len > 0) memcpy(d->ans, ans, ans_len);
  d->ans_len = ans_len > 0 ? ans_len : 0;
  d->rtt_ms = now_ms - p->started_ms;
  p->have_done = 1;
  p->busy = p->waiting = 0;
  peer_t *q = &p->peer[p->cur];
  if (result == R_ANSWERED) { if (p->attempt == 0) q->first_try++; else q->after5++; }
  else if (result == R_NO_ANSWER) q->no_answer++;
}
// The wait between "lost" tries just after a lock is dropped
#define QUICK_MS 200
#define QUICK_MORE_MS 1300
static uint32_t rnd32(proto_t *p) { return p->random32 ? p->random32() : 4; }
// Two boards that start together used to make their first call together too, and neither can hear while it sends. So they have roles: the RX calls at
// once and keeps calling, and the TX listens for longer than a call takes before it makes one of its own.
// Five tries with no answer is a lost lock, but both boards still have the time and the session, so for a while they ping with those: a ping is far
// shorter than starting again. One of them may have restarted, so every KEPT_LOST-th try is a "lost". The RX asks more often than the TX.
#define KEPT_LOST 5
#define KEPT(q) ((q)->kept && (q)->has_sess && !(q)->reached && !(q)->trial_ms)
static uint32_t kept_gap(proto_t *p) { return p->stretch * (p->tx ? 1500 + rnd32(p) % 1500 : 100 + rnd32(p) % 400); }
static uint32_t quick_call(proto_t *p);
static uint32_t first_call(proto_t *p) {
  if (!p->tx) return p->stretch * (rnd32(p) % 50);
  // One that has met its RX: most likely only this board restarted, and the RX is waiting to be asked. Long enough to hear whether the RX is calling.
  for (int i = 0; i < p->npeer; i++) if (p->peer[i].has_xtal) return p->stretch * (350 + rnd32(p) % 100);
  return p->stretch * (1500 + rnd32(p) % 1000);
}
static uint32_t next_call(proto_t *p) { return p->stretch * (p->tx ? 1200 + rnd32(p) % 1800 : 100 + rnd32(p) % 500); }
// Just after a drop: the RX calls as usual, and the TX leaves it room.
static uint32_t quick_call(proto_t *p) { return p->tx ? p->stretch * (1200 + rnd32(p) % 1800) : next_call(p); }

// How far to move an answer to this peer, in whole spots: as far off as it is, or as far as the radio can. 127: not known
static int spots_off(const peer_t *q) {
  if (!q->has_xtal) return 127;
  const int s = (int)((q->xtal_hz * 1000LL + (q->xtal_hz < 0 ? -SPOT_MHZ : SPOT_MHZ) / 2) / SPOT_MHZ);
  return s > PROTO_AIM_MOST ? PROTO_AIM_MOST : s < -PROTO_AIM_MOST ? -PROTO_AIM_MOST : s;
}

// We've answered its "lost", and it has had time to use the answer, but it hasn't.
#define UNPROVEN(p, q, now) (((p)->hurry && (q)->call_back) || (!(q)->reached && (q)->unreached_ms && (int32_t)((now) - (q)->unreached_ms) > (int32_t)(PROTO_READY_MS + PROTO_PROOF_MS * (p)->stretch)))

// A new session on trial, and how long it has for its first message
// After one that came to nothing we only listen, as a board that has restarted may still be calling, and it can't be heard while we send. A new
// message in the old session shows that "lost" wasn't real, so more of them are ignored for a while: each one makes us deaf to the real board for
// the length of a trial. After two in a row we ask, with a ping. With no answer it probably did restart, so the next "lost" is taken for good.
#define DOUBT_TRIES 2
#define PROVEN_MS(p) (30000u * ((p)->stretch > 1 ? 2 : 1))
#define TRIAL_MS(p) (PROTO_READY_MS + PROTO_FIRST_MS * (p)->stretch)
static void settled(peer_t *q) { q->trial_ms = 0; q->doubt = 0; q->proven_ms = 0; memset(q->old_sess, 0, sizeof q->old_sess); }
// Slots never go back while a session lasts, or messages recorded in it would fit again: when the count starts again (every 46 days), or the
// clock is set back, the sessions end. but: this one has only just started
static void slots_back(proto_t *p, uint32_t s, const peer_t *but) {
  if (s && s + 1 < p->slot_was)
    for (int i = 0; i < p->npeer; i++) if (&p->peer[i] != but) { peer_t *q = &p->peer[i]; q->has_sess = q->reached = q->kept = 0; q->unreached_ms = 0; settled(q); }
  if (s) p->slot_was = s;
}
// Something new has come in the session: if there was a doubt about it, there isn't now
static void proven(peer_t *q, uint32_t now_ms) { if (q->doubt) { q->doubt = 0; q->proven_ms = now_ms | 1; } }
int proto_deaf_to_lost(const proto_t *p, int peer, uint32_t now_ms) {
  const peer_t *q = &p->peer[peer];
  if (q->trial_ms) return (int32_t)(now_ms - q->trial_from) > (int32_t)(2 * TRIAL_MS(p));     // each one answered gets its full time, but they don't go on for ever
  if (!q->has_sess || !q->reached) return 0;
  return q->doubt == 1 || (q->proven_ms && (int32_t)(now_ms - q->proven_ms) < (int32_t)PROVEN_MS(p));
}
void proto_forget(proto_t *p, uint32_t now_ms) {
  for (int i = 0; i < p->npeer; i++) {
    peer_t *q = &p->peer[i];
    q->has_sess = q->reached = q->has_xtal = q->asks = q->call_back = 0; q->unreached_ms = 0; q->xtal_hz = 0; settled(q);
  }
  p->busy = p->waiting = p->pend_len = p->checking = 0;
  p->lost_wait_set = 1; p->due_ms = now_ms + first_call(p);
}

void proto_away(proto_t *p, int peer, uint32_t at_ms) {
  if (peer >= 0 && peer < p->npeer) p->peer[peer].away_ms = at_ms | 1;
}

// What to send now, if anything.
void proto_poll(proto_t *p, uint32_t now_ms, proto_air_t *air) {
  air->send = air->expect = air->centre = 0; air->at = 0;
  slots_back(p, proto_slot(p, now_ms), 0);
  for (int i = 0; i < p->npeer; i++) {                    // how long each lock takes, for the app
    peer_t *q = &p->peer[i];
    if (q->trial_ms && (int32_t)(now_ms - q->trial_ms) > (int32_t)TRIAL_MS(p)) {     // nothing came: carry on with the old session
      memcpy(q->sess, q->old_sess, 32); q->trial_ms = 0; q->went_back = 1; q->doubt = q->doubt == 3 ? 1 : 3; q->xtal_hz = q->was_xtal; q->has_xtal = q->was_has;
    }
    // It has gone to restart: its session went with it. Any message still going out to it would only be missed
    if (q->away_ms && q->lock_state == 2 && (int32_t)(now_ms - q->away_ms) >= 0 && !(p->busy && p->cur == i)) q->has_sess = q->reached = 0;
    int st = q->has_sess && q->reached ? 2 : 1;
    if (st == q->lock_state) continue;
    if (st == 2) { q->lock_took_ms = q->lock_state ? now_ms - q->lock_from_ms : 0; q->drop_ms = 0; q->away_ms = 0; }
    // The other board's own "lost" can undo a lock that's only just been made. That's still the same lock being made, so it counts on
    else {
      const uint32_t held = now_ms - q->lock_from_ms - q->lock_took_ms;
      if (q->lock_state && held > 5000 * p->stretch && !q->away_ms) q->drops++;
      if (!q->lock_state || held > 5000 * p->stretch) q->lock_from_ms = now_ms;
    }
    if (st == 1 && q->lock_state) { q->drop_ms = now_ms | 1; if (!p->busy) p->due_ms = now_ms + rnd32(p) % 300; }   // call at once
    q->lock_state = st;
  }
  if (p->busy && !p->waiting && !p->lost_msg && (!p->has_clock || !p->peer[p->cur].has_sess || (KEPT(&p->peer[p->cur]) && !p->checking))) {
    // A message for a pair with no session yet: put it aside, sort out "lost" first, then send it.
    if (!p->checking) { memcpy(p->pend, p->msg, p->len); p->pend_len = p->len; p->pend_peer = p->cur; }
    p->busy = p->checking = 0;
  }
  // In touch since this "lost" was first sent, because the other board's own got through first: another would only start one more session
  if (p->busy && p->lost_msg && !p->waiting && p->peer[p->cur].has_sess && p->peer[p->cur].reached) p->busy = 0;
  if (!p->busy && p->npeer) {
    // After a power-up every pair needs a new session before anything else goes out ("lost", step 1).
    if (!p->lost_wait_set) {
      p->lost_wait_set = 1;
      p->due_ms = now_ms + first_call(p);
    }
    for (int i = 0; i < p->npeer && !p->busy; i++) {
      peer_t *q = &p->peer[i];
      if (!KEPT(q)) continue;
      if ((int32_t)(now_ms - q->kept_ms) > (int32_t)PROTO_KEEP_MS) { q->kept = 0; q->has_sess = 0; continue; }   // too long: start again as before
      if ((int32_t)(now_ms - p->due_ms) < 0) continue;
      if (++q->kept_turn % KEPT_LOST == 0) {
        p->cur = i; p->busy = 1; p->lost_msg = 1; p->attempt = PROTO_TRIES - 1; p->waiting = 0; p->started_ms = now_ms;
        uint32_t r = rnd32(p); memcpy(p->rnd, &r, 4); memcpy(p->msg, p->rnd, 4); p->len = 4; q->lost_sent++; q->call_back = 0;
      } else { const uint8_t b = B_PING; proto_send(p, i, &b, 1, now_ms); p->checking = 1; }
    }
    // Also for a pair where we answered its "lost" but nothing shows that it heard the answer. An answer can only be read by a board
    // that knows how far off our crystal is, and it learns that from a message of ours that it wasn't expecting.
    for (int k = 1; k <= p->npeer; k++) {
      const int i = (p->cur + k) % p->npeer;               // in turn, so one that's switched off doesn't hold up the others
      const peer_t *q = &p->peer[i];
      if ((!q->has_sess || UNPROVEN(p, q, now_ms)) && (int32_t)(now_ms - p->due_ms) >= 0) {
        p->cur = i; p->busy = 1; p->lost_msg = 1; p->attempt = 0; p->waiting = 0; p->started_ms = now_ms;
        uint32_t r = rnd32(p);
        memcpy(p->rnd, &r, 4); memcpy(p->msg, p->rnd, 4); p->len = 4;
        p->peer[i].lost_sent++;
        p->peer[i].call_back = 0;
        break;
      }
    }
    if (!p->busy && p->pend_len && p->has_clock && p->peer[p->pend_peer].has_sess && !KEPT(&p->peer[p->pend_peer])) {
      int n = p->pend_len; p->pend_len = 0;
      proto_send(p, p->pend_peer, p->pend, n, now_ms);
    }
    if (!p->busy && p->dummy_on && p->has_clock && (int32_t)(now_ms - p->dummy_next_ms) >= 0) {
      uint8_t b = B_DUMMY;
      proto_send(p, (int)(rnd32(p) % p->npeer), &b, 1, now_ms);
      uint32_t avg = p->dummy_avg_ms < 5000 ? 5000 : p->dummy_avg_ms;
      // a random gap around the average: anything from a tenth of it to nearly twice it, so there's no steady beat
      p->dummy_next_ms = now_ms + avg / 10 + rnd32(p) % (avg * 19 / 10);
    }
  }
  // Two trials in a row have come to nothing: is the old session still good?
  for (int i = 0; i < p->npeer && !p->busy && !p->pend_len; i++) {
    const peer_t *q = &p->peer[i];
    if (q->doubt != 1 || !q->has_sess || !q->reached || q->trial_ms) continue;
    const uint8_t b = B_PING;
    proto_send(p, i, &b, 1, now_ms); p->checking = 1;
  }
  // Nothing heard from a locked partner for a while: is it still there? A TX asks first. An RX waits twice as long, so it only asks if
  // its TX has gone quiet. The gap is random, so there's no steady beat.
  for (int i = 0; i < p->npeer && p->check_on && !p->hurry && !p->busy && !p->pend_len; i++) {
    peer_t *q = &p->peer[i];
    if (!q->has_sess || !q->reached) continue;
    const uint32_t base = PROTO_CHECK_MS * (p->stretch > 1 ? 2 : 1) * (uint32_t)p->npeer * (p->tx ? 1 : 2)
      / (PROTO_MOVED(q, now_ms, 60000) ? 3 : 1);     // its frequency is on the move: keep up with it
    if (!q->check_ms || q->check_ms > base * 3 / 2) q->check_ms = base + rnd32(p) % (base / 2);
    if ((int32_t)(now_ms - q->heard_ms) < (int32_t)q->check_ms) continue;
    q->check_ms = 0;
    // Measuring: it asks how we're heard, and says how we heard them. Older firmware answers this too, and takes no notice of the rest.
    const uint8_t m[3] = {p->measure ? B_SIGNAL : B_PING, (uint8_t)(q->dbm_rx < -150 ? 0 : q->dbm_rx > 105 ? 255 : q->dbm_rx + 150),
                          (uint8_t)(q->snr2_rx < 0 ? 0 : q->snr2_rx > 255 ? 255 : q->snr2_rx)};
    proto_send(p, i, m, p->measure && q->dbm_rx ? 3 : 1, now_ms);
    p->checking = 1;
  }
  if (!p->busy || p->waiting || (int32_t)(now_ms - p->due_ms) < 0) return;
  peer_t *q = &p->peer[p->cur];
  // A new session means new patterns on both boards. Give the other one a moment to change over to them.
  if (!p->lost_msg && q->sess_ms) {
    if ((int32_t)(now_ms - q->sess_ms) < PROTO_START_MS(p->stretch)) { p->due_ms = q->sess_ms + PROTO_START_MS(p->stretch); return; }
    q->sess_ms = 0;
  }
  if (!p->lost_msg && q->trial_ms) { p->due_ms = now_ms + 100; return; }    // which session? It'll be clear soon
  // We answered its "lost", so its first message is on the way, to set its clock. With one of our own sent now as well, two boards with the same
  // waits between tries can talk over each other until both give up. It goes first; if nothing comes, ours goes anyway.
  if (!p->lost_msg && !p->attempt && !q->reached && q->unreached_ms && (int32_t)(now_ms - q->unreached_ms) < (int32_t)(PROTO_READY_MS + PROTO_FIRST_MS * p->stretch)) { p->due_ms = now_ms + 100; return; }
  if (!p->lost_msg && PROTO_LONG(p->msg[0]) && (int32_t)(now_ms - q->heard_ms) < (int32_t)CHAT_QUIET(p->stretch > 1)) { p->due_ms = q->heard_ms + CHAT_QUIET(p->stretch > 1); return; }
  if (!p->lost_msg) {
    if (p->number < 0) {                                // a number in this slot, kept for every try
      uint32_t s = proto_slot(p, now_ms);
      if (q->sent_slot == s + 1) s++;                   // the clock has just been put back over the edge of a slot: with an earlier slot than last time, it'd be ignored as old
      if (q->sent_slot != s) { q->sent_slot = s; q->sent_num = 0; }
      if (q->sent_num >= PROTO_NUMBERS) { p->due_ms = now_ms + PROTO_SLOT_MS - into_slot(p, now_ms); return; }
      p->slot = s; p->number = q->sent_num++;
    }
  } else { p->slot = 0; p->number = 0; }
  air->send = 1; air->expect = 1; air->peer = p->cur;
  air->centre = p->lost_msg && !(p->attempt & 1);
  air->nsym = proto_symbols(p, p->cur, "message", p->slot, p->number, p->attempt, p->msg, p->len, 0, 0, p->lost_msg, air->spots);
  air->slot = p->slot; air->number = p->number; air->attempt = p->attempt;
  memcpy(air->msg, p->msg, p->len); air->len = p->len;
  p->waiting = 1;
  p->ms_into_slot_sent = p->has_clock ? into_slot(p, now_ms) : 0;
}
// The radio says the message has gone: now the answer is expected.
void proto_no_answer(proto_t *p, uint32_t now_ms) {
  if (!p->busy || !p->waiting) return;
  p->waiting = 0;
  if (p->checking && p->pend_len) { p->busy = p->checking = 0; return; }   // a real message is waiting: it has five tries of its own
  if (p->checking && KEPT(&p->peer[p->cur])) { p->busy = p->checking = 0; p->due_ms = now_ms + kept_gap(p); return; }
  const int quick = p->peer[p->cur].drop_ms && (int32_t)(now_ms - p->peer[p->cur].drop_ms) < (int32_t)PROTO_RELOCK_MS;   // it was here a moment ago
  // An odd try of "lost" asks for its answer the way firmware before 0.1.44 gives it, which a board can't read until it has heard its peer. That
  // cost a whole extra round, so those tries are left out. They're still answered (proto_heard).
  if (p->lost_msg) p->attempt++;
  if (++p->attempt >= DOUBT_TRIES && !p->lost_msg && p->peer[p->cur].doubt == 1) {
    p->peer[p->cur].doubt = 2;
    if (p->checking) { p->busy = p->checking = 0; return; }        // quiet now: it can't be heard calling while we send
  }
  if (p->attempt >= PROTO_TRIES) {
    if (p->lost_msg && quick) { p->busy = 0; p->due_ms = now_ms + quick_call(p); return; }
    if (p->lost_msg) {                                  // a TX that was asleep misses "lost": it sends one of its own later
      p->busy = 0; p->due_ms = now_ms + p->stretch * (1200 + rnd32(p) % 1500);       // longer than the rest, so an RX hears its TX's calls too
      return;
    }
    p->attempt = PROTO_TRIES - 1;
    finish(p, R_NO_ANSWER, 0, 0, now_ms);
    if (p->peer[p->cur].reached && !p->peer[p->cur].unreached_ms) { p->peer[p->cur].reached = 0; p->peer[p->cur].kept = 1; p->peer[p->cur].kept_turn = 0; p->peer[p->cur].kept_ms = now_ms; return; }
    p->peer[p->cur].reached = 0; p->peer[p->cur].unreached_ms = 0;
    p->peer[p->cur].has_sess = 0;                       // five tries and nothing: start a new session before the next one
    return;
  }
  // A part of a chat message can take longer than a slot to send, and a board only listens for this slot and the ones either side. So each try
  // is a new message in the slot it's sent in. Chat knows its own parts, so none is taken twice (chat.c). Nothing else may do this.
  if (!p->lost_msg && PROTO_LONG(p->msg[0])) {
    p->number = -1;
    p->due_ms = now_ms + CHAT_QUIET(p->stretch > 1) + (p->tx ? 0 : CHAT_TURN(p->stretch > 1)) + rnd32(p) % 300;
    return;
  }
  // 50 to 300 ms, picked at random, and up to 250 ms more for each try after that, so two boards that both have something to
  // say stop talking over each other. Slow mode's messages are four times as long, so the waits are too. "lost" waits longer: both
  // boards often send it at once after a power cut, and it's five symbols long, so short waits would keep them talking over each other.
  // Those waits are shorter than a message, so two boards that start together would clash on every try. The RX also leaves its TX a turn, long
  // enough to hear that it has started. PROTO_TURNS=0 in the PC tests is without it.
  p->due_ms = now_ms + (p->lost_msg ? (quick ? quick_call(p) : next_call(p)) : p->stretch * (50 + rnd32(p) % (250u * p->attempt + 1)) + (p->tx || p->no_turns ? 0 : CHAT_TURN(p->stretch > 1)));
}

static void answered(proto_t *p, const uint8_t *ans, int len, uint32_t now_ms) {
  peer_t *q = &p->peer[p->cur];
  if (p->lost_msg) {
    p->busy = p->waiting = 0;
    q->old_firmware = (len == 5 || len == 6) && ans[0] == ANS_DONE;
    if ((len == 8 || len == 9) && ans[0] == ANS_DONE) {   // 9: with how far the answer was moved (air.c)
      uint32_t s = (uint32_t)ans[1] << 16 | ans[2] << 8 | ans[3];
      if (s) {
        // Their slot, from when they answered: we take the middle of it. The time tool sorts out the rest, but only up to half a
        // slot, so the time the answer took to arrive has to be counted. In slow mode it's 3 seconds: without it, one pairing in
        // three ended up a whole slot behind.
        uint32_t took = p->gap_ms + (uint32_t)len * LOST_BYTE_MS * p->stretch;
        if (!p->has_clock || proto_slot(p, now_ms - took) != s) {
          p->clock_at = now_ms - took - (s - 1) * PROTO_SLOT_MS - PROTO_SLOT_MS / 2;
          p->has_clock = p->clock_rough = 1;
        }
        slots_back(p, proto_slot(p, now_ms), q);
        settled(q);
        session_key(q->pair, p->rnd, ans + 4, q->sess);
        q->kept = 0; q->has_sess = 1; q->sess_ms = now_ms | 1; q->got_num = -1; q->got_slot = 0; q->sent_slot = 0;
        q->lost_answered++;
        q->reached = 1; q->unreached_ms = 0;
        if (!p->pend_len) { uint8_t b = B_TIME; proto_send(p, p->cur, &b, 1, now_ms); }   // then tighten the clock
        return;
      }
    }
    if (len >= 1 && ans[0] == ANS_BUSY && p->tx && !p->has_clock) {
      // Both have lost the time: the TX's wins, counting from now.
      p->clock_at = now_ms; p->has_clock = 1;
    }
    p->due_ms = now_ms + p->stretch * (500 + rnd32(p) % 1000);
    return;
  }
  if (len >= 3 && p->msg[0] == B_TIME && ans[0] == ANS_DONE) {
    int32_t theirs = ans[1] << 8 | ans[2], d = theirs - (int32_t)p->ms_into_slot_sent;
    if (d > (int32_t)PROTO_SLOT_MS / 2) d -= PROTO_SLOT_MS;
    if (d < -(int32_t)PROTO_SLOT_MS / 2) d += PROTO_SLOT_MS;
    // The board that asks gets corrected. A TX keeps the group's time, unless it has just had to ask for it
    if (!p->tx || p->clock_rough) p->clock_at -= d;
    p->clock_rough = 0;
  }
  if (len >= 3 && p->msg[0] == B_SIGNAL && ans[0] == ANS_DONE) { q->dbm_tx = (int16_t)ans[1] - 150; q->snr2_tx = ans[2]; q->readings++; q->read_tries = p->attempt + 1; }
  q->reached = q->has_sess; q->unreached_ms = 0; proven(q, now_ms);      // it may have ended while the answer was on its way
  finish(p, R_ANSWERED, ans, len, now_ms);
}

// ---- receiving ------------------------------------------------------------------------------------------------------
static int builtin(proto_t *p, int peer, const uint8_t *msg, int len, uint32_t heard_ms, int snr2, int dbm, uint8_t *ans) {
  switch (msg[0]) {
  case B_PING: case B_DUMMY: ans[0] = ANS_DONE; return 1;
  case B_SIGNAL:
    if (len >= 3) { peer_t *q = &p->peer[peer]; q->dbm_tx = (int16_t)msg[1] - 150; q->snr2_tx = msg[2]; q->readings++; }   // and how it heard us
    ans[0] = ANS_DONE; ans[1] = dbm < -150 ? 0 : dbm > 105 ? 255 : dbm + 150; ans[2] = snr2 < 0 ? 0 : snr2 > 255 ? 255 : snr2;
    return 3;
  case B_STATUS: ans[0] = ANS_DONE; ans[1] = (p->status_byte & 31) | (p->restarted ? 32 : 0); p->restarted = 0; return 2;
  case B_HEALTH: ans[0] = ANS_DONE; memcpy(ans + 1, p->health, sizeof p->health); return 1 + sizeof p->health;
  case B_TIME: { uint32_t t = into_slot(p, heard_ms); ans[0] = ANS_DONE; ans[1] = t >> 8; ans[2] = t; return 3; }
  default: return 0;
  }
}
void proto_heard(proto_t *p, int peer, const uint8_t *msg, int len, int number, int attempt, uint32_t slot, int answer,
                 uint32_t now_ms, uint32_t heard_ms, int snr2, int dbm, proto_air_t *air) {
  air->send = air->expect = air->centre = 0; air->at = 0;
  if (peer < 0 || peer >= p->npeer || len < 1) return;
  peer_t *q = &p->peer[peer];
  slots_back(p, proto_slot(p, now_ms), 0);
  // a "lost" from a board we're locked to: only on trial. Once the lock has dropped there's nothing to protect, and going back would leave the two
  // boards in different sessions
  const int trial = !answer && slot == 0 && q->has_sess && (q->reached || q->trial_ms) && q->doubt != 2;
  if (!answer && slot == 0 && proto_deaf_to_lost(p, peer, now_ms)) return;
  if (!trial) q->heard_ms = now_ms | 1;
  q->snr2_rx = snr2; q->dbm_rx = dbm;
  p->heard++;
  if (answer) {
    if (p->busy && p->waiting && peer == p->cur) answered(p, msg, len, now_ms);
    return;
  }
  uint8_t ans[MAXLEN];
  int n;
  if (slot == 0) {                                      // "lost": 4 random bytes as message 0
    if (len != 4 || number != 0) return;
    if (!trial) { q->reached = 0; if (!q->unreached_ms) q->unreached_ms = now_ms | 1; }
    const int off = spots_off(q), aim = !(attempt & 1) && off != 127;   // it's listening on its own frequency, and we can answer there
    // With the pilot carrier on: call straight back, while it's listening. It can't read an answer until it has found us, but it can find a "lost". The
    // next one gets an answer, so two boards doing this don't call each other back for ever.
    // The same goes for one so far off that an answer can't be moved all the way: if it doesn't know how far, it can't tell where the answer falls.
    const int sure = aim && off < PROTO_AIM_MOST && off > -PROTO_AIM_MOST;
    if (!sure && p->hurry && !(q->asks++ & 1) && (!p->busy || (p->lost_msg && !p->waiting))) {
      q->call_back = 1; p->busy = 0; p->due_ms = now_ms; p->cur = (peer + p->npeer - 1) % p->npeer;
      return;
    }
    // It keeps asking, so it can't read our answers: it may not have found us yet. It listens as soon as it has asked, so that's the best
    // time for a "lost" of our own. Only every other time, on average: two boards both doing this must still answer each other.
    if (!sure && UNPROVEN(p, q, now_ms) && (rnd32(p) & 1) && (!p->busy || (p->lost_msg && !p->waiting))) {
      p->busy = 0; p->due_ms = now_ms; p->cur = (peer + p->npeer - 1) % p->npeer;      // proto_poll starts with the one after cur
      return;
    }
    if (!p->has_clock && p->tx) { p->clock_at = now_ms; p->has_clock = 1; }   // both lost: the TX's time wins
    if (!p->has_clock) { ans[0] = ANS_BUSY; n = 1; }
    else {
      uint32_t s = proto_slot(p, now_ms);
      const uint32_t mine = rnd32(p);                   // our half of the new session: without it, an old "lost" played back would bring an old session back
      ans[0] = ANS_DONE; ans[1] = s >> 16; ans[2] = s >> 8; ans[3] = s; memcpy(ans + 4, &mine, 4); n = 8;
    }
    const int done = ans[0] == ANS_DONE;
    if (aim) { ans[n++] = (uint8_t)(int8_t)off; air->at = (int8_t)off; }
    // We've lost the time too, so it's our own "lost" that gets the session going. It has just learnt where we are: call it straight after this
    if (!done && aim && (!p->busy || (p->lost_msg && !p->waiting))) { p->busy = 0; p->due_ms = now_ms + 300 * p->stretch; p->cur = (peer + p->npeer - 1) % p->npeer; }
    // A message of ours that was part way through its tries belongs to the old session. The peer's first message is on its way, so one more try would
    // only talk over it. A check-in isn't needed any more, and anything else starts again after that (proto_poll).
    if (done && p->busy && !p->lost_msg && p->cur == peer) {
      p->waiting = 0;
      if (p->checking) p->busy = p->checking = 0;
      else if (!trial) { p->attempt = 0; p->number = -1; }    // on trial it keeps its number: it may have been acted on already
    }
    // Answered with the pair's key, then the new session starts. This firmware listens with one key at a time, so it listens in the new one for a
    // while, and goes back to the old one if nothing comes (proto_poll).
    air->send = 1; air->peer = peer;
    air->nsym = proto_symbols(p, peer, "answer", 0, 0, attempt, msg, 4, ans, n, 1, air->spots);
    // With the pilot carrier on: that was probably heard, as it follows a "lost" of ours. Wait for its first message, and don't start another session
    // over the top of this one. If it wasn't heard, it asks again.
    if (done && p->hurry) { q->call_back = 0; q->unreached_ms = now_ms | 1; if (p->busy && p->lost_msg && p->cur == peer && !p->waiting) p->busy = 0; }
    // Otherwise a "lost" of our own that's still to go waits for it to use this answer: sent at once, it'd only start another session
    // over the top of this one. If nothing comes, it goes.
    else if (done && p->busy && p->lost_msg && p->cur == peer && !p->waiting) p->due_ms = now_ms + PROTO_READY_MS + 2000 * p->stretch;
    if (done && trial) {
      if (!q->trial_ms) { memcpy(q->old_sess, q->sess, 32); q->trial_from = now_ms; }
      q->trial_ms = now_ms | 1;
      session_key(q->pair, msg, ans + 4, q->sess);
    } else if (done) {
      settled(q); session_key(q->pair, msg, ans + 4, q->sess);
      q->kept = 0; q->has_sess = 1; q->sess_ms = now_ms | 1; q->got_num = -1; q->got_slot = 0; q->sent_slot = 0;
    }
    return;
  }
  if (!p->has_clock || !q->has_sess) return;            // no clock or no session yet: act on nothing
  if (q->trial_ms) {                                    // a message in the new session: it's real, and the old one is over
    q->got_num = -1; q->got_slot = 0; q->sent_slot = 0; q->sess_ms = 0; q->kept = 0;
    if (p->busy && !p->lost_msg && p->cur == peer) { p->attempt = 0; p->number = -1; }
  }
  if (q->trial_ms) settled(q);
  else if (slot > q->got_slot || (slot == q->got_slot && number > q->got_num)) proven(q, now_ms);
  q->reached = 1; q->unreached_ms = 0;                  // it's using the session, so it read our answer
  if (slot == q->got_slot && number == q->got_num) {    // the same message again: the same answer, not acted on twice
    p->repeats++;
    if (msg[0] == B_TIME) n = builtin(p, peer, msg, len, heard_ms, snr2, dbm, ans);   // the time it was heard this time: it does nothing, so doing it twice is fine
    else { memcpy(ans, q->got_ans, q->got_ans_len); n = q->got_ans_len; }
  } else if (slot > q->got_slot || (slot == q->got_slot && number > q->got_num)) {
    // An RX that's a slot behind its TX: a first try is sent in the slot it says, so our clock is wrong. It only ever goes forwards:
    // someone playing messages back late must not be able to hold it back.
    uint32_t mine = proto_slot(p, heard_ms), in = into_slot(p, heard_ms);
    if (!p->tx && attempt == 0 && slot == mine + 1 && in > SLOT_EDGE_MS && in < PROTO_SLOT_MS - SLOT_EDGE_MS) p->clock_at -= PROTO_SLOT_MS;
    q->read_tries = attempt + 1;
    n = builtin(p, peer, msg, len, heard_ms, snr2, dbm, ans);
    if (!n) n = p->act ? p->act(p, peer, msg, len, ans) : 0;
    if (n <= 0) { ans[0] = ANS_UNKNOWN; n = 1; p->unknown_bytes++; }
    if (ans[0] == ANS_REFUSED) p->refused++;
    p->acted++;
    q->got_slot = slot; q->got_num = number; memcpy(q->got_ans, ans, n); q->got_ans_len = n;
  } else { p->ignored_old++; return; }                  // older than the last one: played back, or very late
  air->send = 1; air->peer = peer;
  air->nsym = proto_symbols(p, peer, "answer", slot, number, attempt, msg, len, ans, n, 0, air->spots);
}
