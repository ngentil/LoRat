// SPDX-License-Identifier: AGPL-3.0-or-later
// See air.h. The receiver (receiver/rx.c) is used as it is; this only feeds it and keeps time.
#include "air.h"
#ifdef AIR_DEBUG
#include <stdio.h>
#endif
#include <string.h>

// ---- the sound path -------------------------------------------------------------------------------------------------
// 32 raw samples make 15 for the receiver, and 64 of those are a quarter pip.
static void chain_32(chain_t *c, const int16_t (*iq)[2], int turn, void (*after)(void *ctx), void *ctx) {
  // The radio gives LO minus RF, so its spectrum is mirrored: resample_radio turns it round, then moves it down by a quarter of the
  // sample rate, 62.5 kHz, which puts the spots in the middle and the radio's DC spike out at -62.5 kHz, where the receiver doesn't look.
  resample_radio(iq, turn, c->got + c->have, c->hist);
  c->have += 15;
  if (c->have < 64) return;
  rx_quarter(&c->rx, (const int16_t (*)[2])c->got);
  c->have -= 64;
  memmove(c->got, c->got + 64, c->have * sizeof c->got[0]);
  if (!c->rx.sub) {                      // where that tick really ended: what's left over came after it
    uint64_t end = c->raw * QUARTER_RAW_DEN - (uint64_t)c->have * 32;
    c->tick_raw = end / QUARTER_RAW_DEN; c->quarter_frac = end % QUARTER_RAW_DEN; c->tick_val = c->rx.tick;
  }
  if (after) after(ctx);
}
void chain_samples(chain_t *c, const int16_t (*iq)[2], int n, void (*after)(void *ctx), void *ctx) {
  for (int i = 0; i < n;) {
    // samples to drop: up to the next line of the grid after a break, or up to where an answer's quarters start
    uint64_t drop = c->skip ? c->skip : c->restart_at > c->raw ? c->restart_at - c->raw : 0;
    if (drop) {
      if (drop > (uint64_t)(n - i)) drop = n - i;
      if (c->skip) c->skip -= (uint32_t)drop;
      c->raw += drop; c->phase += (uint32_t)drop; i += (int)drop;
      continue;
    }
    if (c->restart_at) {
      c->restart_at = 0; c->nin = c->have = 0;
      memset(c->hist, 0, sizeof c->hist);
      c->tick_raw = c->raw; c->tick_val = c->rx.tick;
      c->rx.sub = 0;
      c->quarter_frac = 0;
      if (c->lead) {                       // the answer's ticks count from here, however long the radio was busy before it
        c->rx.btick = c->rx.tick + c->lead - c->late; c->lead = 0;
      }
    }
    if (!c->nin) c->turn = c->phase & 3;
    int k = 32 - c->nin < n - i ? 32 - c->nin : n - i;
    const int16_t (*from)[2] = iq + i;
    c->raw += k; c->phase += k; i += k;
    if (k < 32) {                          // not a whole 32 here: put them together first
      memcpy(c->in[c->nin], from, k * sizeof c->in[0]);
      if ((c->nin += k) < 32) continue;
      c->nin = 0;
      from = (const int16_t (*)[2])c->in;
    }
    chain_32(c, from, c->turn, after, ctx);
  }
}
// One tick of the receiver, in fifteenths of a raw sample.
static uint32_t tick_num(const chain_t *c) { return QUARTER_RAW_NUM * (c->rx.slow ? SLOW : 1); }
// The radio wasn't listening for this many raw samples. The quarters keep to the grid they were on, so what's been heard of a
// listen-up still lines up with the rest of it: the samples up to the next line of the grid are dropped too.
void chain_gap(chain_t *c, uint64_t raw) {
  c->raw += raw;
  // samples taken since the last whole tick were part of the tick that's now lost
  uint32_t num = tick_num(c);
  uint64_t since = (c->raw - c->tick_raw) * QUARTER_RAW_DEN - c->quarter_frac;
  uint32_t n = (uint32_t)(since / num), rem = (uint32_t)(since % num);
  c->nin = c->have = 0; c->rx.sub = 0;
  memset(c->hist, 0, sizeof c->hist);
  c->phase = (uint32_t)c->raw;            // the mixer keeps to the raw timeline
  if (c->restart_at) {                    // an answer is due: the quarters start again there anyway
    rx_skip(&c->rx, 0);
    c->rx.tick += (int)n;
    c->tick_val = c->rx.tick; c->tick_raw = c->raw; c->quarter_frac = 0;
    if (c->restart_at <= c->raw) {        // it has started already: come in on its next quarter, that many ticks late
      uint64_t by = (c->raw + 1 - c->restart_at) * QUARTER_RAW_DEN;
      c->late = (int)((by + num - 1) / num);
      c->restart_at += ((uint64_t)c->late * num + QUARTER_RAW_DEN - 1) / QUARTER_RAW_DEN;
    }
    return;
  }
  uint32_t drop = rem ? (num - rem + QUARTER_RAW_DEN - 1) / QUARTER_RAW_DEN : 0;
  if (rem) n++;
  rx_skip(&c->rx, (int)n);
  c->skip = drop;
  uint64_t line = c->raw * QUARTER_RAW_DEN + (rem ? num - rem : 0);
  c->tick_val = c->rx.tick; c->tick_raw = line / QUARTER_RAW_DEN; c->quarter_frac = line % QUARTER_RAW_DEN;
}
void chain_restart_at(chain_t *c, uint64_t raw, int lead) { c->restart_at = raw > c->raw ? raw : c->raw + 1; c->lead = lead; c->late = 0; }
uint64_t chain_time_of(const chain_t *c, int tick) {
  int64_t d = (int64_t)(tick - c->tick_val) * tick_num(c) / QUARTER_RAW_DEN;
  return (uint64_t)((int64_t)c->tick_raw + d);
}

// ---- keys and tables ------------------------------------------------------------------------------------------------
static void names(air_t *a, int peer) {
  char *n = a->ch.rx.names;
  memset(n, 0, sizeof a->ch.rx.names);
  if (peer < 0 || peer >= a->p->npeer) { strcpy(n, "none>none"); return; }
  memcpy(n, a->p->peer[peer].name, 8); n[8] = '>'; memcpy(n + 9, a->p->me, 8);
}
void air_rekey(air_t *a, int peer) {
  a->listen = peer;
  names(a, peer);
  static const uint8_t none[32];
  int ok = peer >= 0 && peer < a->p->npeer;
  const uint8_t *k = ok ? proto_key(a->p, peer) : none;
  memcpy(a->keyed, k, 32);
  rx_rekey(&a->ch.rx, k, 32);
  rx_lost_key(&a->ch.rx, ok ? a->p->peer[peer].pair : none, 32);
  a->tables_next = -1; a->table_t = 0; a->table_slot = 0;
  a->lost_todo = a->fresh = 1; a->lost_next = 0;
}
void air_init(air_t *a, proto_t *p, const rx_mem_t *mem) {
  memset(a, 0, sizeof *a);
  a->p = p;
  rx_init(&a->ch.rx, mem, (const uint8_t *)"0123456789abcdef0123456789abcdef", 32, "none>none", 1);
  a->ch.rx.defer = 1;                    // whoever feeds the samples calls rx_work when there's time
  air_rekey(a, p->npeer ? 0 : -1);
}
void air_set_slow(air_t *a, int slow) {
  rx_set_slow(&a->ch.rx, slow);
  a->slow = a->ch.rx.slow;
  a->p->stretch = a->slow ? SLOW : 1;
  a->p->maxlen = a->slow ? SLOW_MAXLEN : MAXLEN;
  a->p->gap_ms = a->slow ? 90 : 60;       // the first slow quarters are longer, and mustn't start before the radio is back
}
// The pair's lost table uses the pair key, which only changes with a new pairing; the slot tables use whatever key the pair
// uses now. n patterns at a time.
static int table_work(air_t *a, uint32_t slot, int n) {
  rx_t *r = &a->ch.rx;
  if (a->listen < 0) return 0;
  if (a->lost_todo) {                                             // "lost" is made with the pair's own key: needs no clock
    int to = a->lost_next + n > LOSTN ? LOSTN : a->lost_next + n;
    rx_lost_some(r, a->lost_next, to);
    a->lost_next = to;
    if (to >= LOSTN) a->lost_todo = 0;
    return 1;
  }
  if (!slot) return 0;
  if (a->tables_next < 0 || a->tables_next >= FIRST) {
    // which slot is missing, in the order it'll be needed: this one, the next, the last
    static const int order[3] = {0, 1, -1};
    for (int k = 0; k < 3; k++) {
      uint32_t want = slot + order[k];
      if (!want) continue;
      int have = 0, free_t = -1;
      for (int t = 0; t < SLOTS; t++) if (r->tabslot[t] == want) have = 1;
      if (have) continue;
      for (int t = 0; t < SLOTS && free_t < 0; t++) {
        uint32_t s = r->tabslot[t];
        if (!s || s + 1 < slot || s > slot + 1) free_t = t;    // empty, or a slot that's no longer heard
      }
      if (free_t < 0) return 0;
      a->table_t = free_t; a->table_slot = want; a->tables_next = 0;
      break;
    }
    if (a->tables_next < 0 || a->tables_next >= FIRST) { a->fresh = 0; return 0; }   // they're all there
  }
  int to = a->tables_next + n > FIRST ? FIRST : a->tables_next + n;
  rx_some(r, a->table_t, a->table_slot, a->tables_next, to);
  a->tables_next = to >= FIRST ? -1 : to;
  return 1;
}
// The board has nothing to do until more samples come: get on with the patterns. 1 if there were any to do. Not while a message is
// being read, as its patterns are in use.
int air_spare(air_t *a) {
  if (a->tx_due || a->ch.rx.reading || air_news(a)) return 0;
  return table_work(a, a->last_slot, SPARE_PATTERNS);
}
int air_break_ok(const air_t *a, uint64_t ran_raw) {
  const rx_t *r = &a->ch.rx;
  if (!r->reading) return !a->expecting && ran_raw >= RUN_RAW;
  return ran_raw >= READ_RUN_RAW * (a->slow ? SLOW : 1) && r->tick > r->btick && r->pip >= 4 && r->pip < 48;
}
int air_no_table(const air_t *a) {
  const rx_t *r = &a->ch.rx;
  if (a->listen < 0) return 0;
  if (a->lost_todo) return 1;
  if (!a->last_slot) return 0;
  if (a->fresh) return 1;
  for (int t = 0; t < SLOTS; t++) if (r->tabslot[t] == a->last_slot) return 0;
  return 1;
}

// ---- what the receiver read -----------------------------------------------------------------------------------------
static int snr2_of(const rx_t *r) {
  // A rough estimate from the winning score, not a measurement: noise alone scores about 100 a pip, a clear tone 485.
  int per = r->last_score / PIPS - 100;
  return per < 0 ? 0 : per / 3 > 255 ? 255 : per / 3;
}
static int dbm_of(const rx_t *r) {
  int top = 1;
  for (int i = 0; i < 4; i++) if (r->peak[i] > top) top = r->peak[i];
  int l = 0;
  while ((1 << (l + 1)) <= top) l++;
  return -110 + 6 * l;                   // uncalibrated: 6 dB a doubling of the raw sample size
}
static void quarter(void *ctx) {
  air_t *a = ctx;
  rx_t *r = &a->ch.rx;
  // The loudness test: the loudest sound that lasted a whole pip since it was last read. A click fills one quarter, not four
  int level = r->peak[0];
  for (int i = 1; i < 4; i++) if (r->peak[i] < level) level = r->peak[i];
  if (level > a->loudest) a->loudest = level;
  a->loud_quarters++;
}
// A message or an answer has been read, or an answer didn't come. Dealing with it (keys, the reply's patterns, the outputs) takes
// longer than the radio can wait, so the board ends the radio's run first (main.c), and air_poll does it.
int air_news(const air_t *a) { return a->ch.rx.done || (a->expecting && !a->ch.rx.reading); }
static void heard(air_t *a) {
  rx_t *r = &a->ch.rx;
  if (r->done) {
    int n = r->done;
    r->done = 0;
#ifdef AIR_DEBUG
    fprintf(stderr, "%s done n %d answer %d bshift %d bslot %u rslot %u num %d try %d\n", a->p->me, n, r->answer, r->bshift, r->bslot, r->rslot, r->number, r->attempt);
#endif
    uint64_t now = a->ch.raw;
    if (r->answer) {
      a->expecting = 0;
      a->answers_read++;
      peer_t *q = &a->p->peer[a->out.peer];
      if (!q->has_xtal) { q->xtal_hz = r->bshift * HALF_SPOT_MHZ / 1000; q->has_xtal = 1; a->guess = 0; }   // the shift that worked
      a->miss_run = 0;
      proto_heard(a->p, a->listen, r->msg, n, r->number, r->attempt, r->rslot, 1, raw_ms(now), raw_ms(now), snr2_of(r), dbm_of(r), &a->out);
      return;
    }
    if (a->listen < 0) return;
    // How far off its crystal is, kept (and saved by the board) so answers can be read at the right shift after a power cut
    peer_t *q = &a->p->peer[a->listen];
    q->xtal_hz = r->bshift * HALF_SPOT_MHZ / 1000; q->has_xtal = 1;
    uint64_t heard = chain_time_of(&a->ch, r->btick - 4 * PIPS);   // when the listen-up started
    proto_air_t reply;
    proto_heard(a->p, a->listen, r->msg, n, r->number, r->attempt, r->rslot, 0, raw_ms(now), raw_ms(heard), snr2_of(r), dbm_of(r), &reply);
    if (reply.send && !a->tx_due) {
      // The answer starts gap_ms after the message ended, by the message's own timing: its listen-up ended at btick, then
      // n bytes of 64 pips each.
      a->out = reply; a->out.expect = 0;
      uint64_t end = chain_time_of(&a->ch, r->btick) + (uint64_t)n * PIPS * 4 * tick_num(&a->ch) / QUARTER_RAW_DEN;
      a->tx_due = 1; a->tx_at = end + (uint64_t)a->p->gap_ms * (RAW_HZ / 1000);
      if (a->tx_at < now) a->tx_at = now;
    }
    return;
  }
  if (a->expecting && !r->reading) {       // the answer wasn't clear enough, or didn't come
    a->expecting = 0;
    a->answers_missed++;
    // Five in a row: the crystal may have drifted, so start looking round the last shift that worked (above)
    peer_t *q = &a->p->peer[a->out.peer];
    if (++a->miss_run >= PROTO_TRIES && q->has_xtal) { q->has_xtal = 0; a->guess = 1; }
    proto_no_answer(a->p, raw_ms(a->ch.raw));
  }
}
void air_samples(air_t *a, const int16_t (*iq)[2], int n) { chain_samples(&a->ch, iq, n, quarter, a); }

int air_poll(air_t *a, uint64_t now_raw, int budget) {
  if (air_news(a)) heard(a);
  proto_t *p = a->p;
  uint32_t now = raw_ms(now_raw), slot = proto_slot(p, now);
  if (slot && slot != a->last_slot) { a->last_slot = slot; rx_set_slot(&a->ch.rx, slot); }
  if (!a->ch.rx.reading && !a->expecting && !a->tx_due && a->listen >= 0 && memcmp(a->keyed, proto_key(p, a->listen), 32))
    air_rekey(a, a->listen);                                    // a new session: listen with its key
  if (budget > 0) table_work(a, slot, budget);
  if (a->tx_due) return (int64_t)(now_raw - a->tx_at) >= 0;
  if (a->expecting || a->ch.rx.reading) return 0;
  // A TX with several RXs listens to each in turn, the ones still without a session first.
  if (p->tx && p->npeer > 1 && !p->busy && (int32_t)(now - a->rotate_ms) >= 0) {
    a->rotate_ms = now + LISTEN_ROTATE_MS * (a->slow ? SLOW : 1);
    int next = -1;
    for (int i = 1; i <= p->npeer && next < 0; i++) { int k = (a->listen + i) % p->npeer; if (!p->peer[k].has_sess) next = k; }
    if (next < 0) next = (a->listen + 1) % p->npeer;
    if (next != a->listen) air_rekey(a, next);
  }
  proto_poll(p, now, &a->out);
  if (!a->out.send) return 0;
  if (a->out.peer != a->listen) air_rekey(a, a->out.peer);   // its answer comes with that pair's key
  a->tx_due = 1; a->tx_at = now_raw;
  return 1;
}

void air_sent(air_t *a, uint64_t start_raw, uint64_t end_raw) {
  (void)start_raw;
  a->tx_due = 0;
  a->last_end = end_raw;
  if (!a->out.expect) { a->sent_answers++; return; }
  a->sent_msgs++;
  // The answer starts gap_ms after our last pip. Start the receiver's quarters a few before it, so one lands exactly on it, and
  // read it there, at the shift the pair was last heard at.
  const int lead = a->slow ? 4 : 8;
  uint64_t at = end_raw + (uint64_t)a->p->gap_ms * (RAW_HZ / 1000);
  chain_restart_at(&a->ch, at - ((uint64_t)lead * tick_num(&a->ch) + QUARTER_RAW_DEN / 2) / QUARTER_RAW_DEN, lead);
  peer_t *q = &a->p->peer[a->out.peer];
  int known = (int)((q->xtal_hz * 1000 + (q->xtal_hz < 0 ? -HALF_SPOT_MHZ : HALF_SPOT_MHZ) / 2) / HALF_SPOT_MHZ);
  int shift = known;
  if (!q->has_xtal) {
    // Its crystal isn't known yet, or answers stopped coming at the shift that used to work (an answer has no listen-up to
    // find it by). Each try reads the answer one shift further out from the last known one: +0, +1, -1, +2, -2 ...
    uint32_t g = a->guess++ % 32;
    shift = known + (int)((g + 1) / 2) * (g & 1 ? 1 : -1);
    while (shift > LANES - 1) shift -= 2 * LANES;
    while (shift < -LANES) shift += 2 * LANES;
  }
  if (shift < -LANES) shift = -LANES;
  if (shift > LANES - 1) shift = LANES - 1;
#ifdef AIR_DEBUG
  fprintf(stderr, "%s expects answer at shift %d (has_xtal %d xtal %d guess %u miss_run %u)\n", a->p->me, shift, q->has_xtal, q->xtal_hz, a->guess, a->miss_run);
#endif
  rx_expect(&a->ch.rx, a->ch.rx.tick + lead, shift, a->out.slot, a->out.number, a->out.attempt, a->out.msg, a->out.len);
  a->expecting = 1;
}
