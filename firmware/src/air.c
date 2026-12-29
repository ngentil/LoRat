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
  const int same = peer == a->listen && !a->lost_todo;        // a new session with the same peer: "lost" is made with the pair's own key, which hasn't changed
  a->listen = peer;
  names(a, peer);
  static const uint8_t none[32];
  int ok = peer >= 0 && peer < a->p->npeer;
  const uint8_t *k = ok ? proto_key(a->p, peer) : none;
  memcpy(a->keyed, k, 32);
  rx_rekey(&a->ch.rx, k, 32);
  a->table_t = -1; a->ch.rx.held = 0;
  a->fresh = 1;
  if (same) return;
  rx_lost_key(&a->ch.rx, ok ? a->p->peer[peer].pair : none, 32);
  a->lost_todo = 1; a->lost_next = 0;
}
// ---- finding a partner ------------------------------------------------------------------------------------------------
static int half_spots(const peer_t *q) { return (int)((q->xtal_hz * 1000LL + (q->xtal_hz < 0 ? -HALF_SPOT_MHZ : HALF_SPOT_MHZ) / 2) / HALF_SPOT_MHZ); }
static int looking(const air_t *a, int k) { const peer_t *q = &a->p->peer[k]; return !(q->has_sess && q->reached); }
#define EDGE (SLICE * SLICES)
// The n-th place to look: the channel itself, then one slice up, one down, two up... For a partner that's been heard before it goes back
// to where that was every other time, in case it was only switched off.
static int place(const air_t *a, int k) {
  uint32_t n = a->slice[k];
  if (a->p->peer[k].has_xtal && a->p->peer[k].drop_ms && (int32_t)(raw_ms(a->ch.raw) - a->p->peer[k].drop_ms) < (int32_t)PROTO_RELOCK_MS && n > 3) n = n % 4;
  int from = 0;
  if (a->p->peer[k].has_xtal) {
    from = a->home[k];
    if (!(n & 1)) return from;
    n = n / 2 + 1;
  }
  n %= 2 * SLICES + 1;
  int at = from + (int)((n + 1) / 2) * (n & 1 ? SLICE : -SLICE);
  return at > EDGE ? at - (2 * SLICES + 1) * SLICE : at < -EDGE ? at + (2 * SLICES + 1) * SLICE : at;
}
// Where to listen for the answer to a "lost". It's where the partner was last heard, every other time. The rest take turns at AIM and twice
// AIM either side: an answer's first byte is read up to 1.4 kHz off, so together they cover 7 kHz each way with no gaps. Without this, a
// board that has been found by its partner can't hear it answer until its own scan comes round to the right place.
#define AIM 6
static int aimed(const air_t *a, int k) {
  static const int8_t OUT[5] = {0, AIM, -AIM, 2 * AIM, -2 * AIM};
  // heard in the last minute, and since the lock was lost: it's there, so don't look anywhere else
  const uint32_t f = a->found_ms[k];
  if (!looking(a, k) || (f && (int32_t)(raw_ms(a->ch.raw) - f) < 60000 && (int32_t)(f - a->p->peer[k].drop_ms) > 0)) return a->home[k];
  return a->home[k] + OUT[a->aim % 5];
}
// Messages that were held up and played back somewhere else can lead a board away from its peer, a few of them out of its reach. So it has a second
// idea of where the peer is, that's slower to move. If they differ and the peer goes quiet, it listens at each in turn.
static int apart(const air_t *a, int k) { const int d = a->p->peer[k].sure - 2 * a->home[k]; return d > 6 || d < -6; }
static int steady(const air_t *a, int k) {
  const uint32_t now = raw_ms(a->ch.raw), s = a->slow ? 2 : 1;
  if (!apart(a, k) || (int32_t)(now - a->p->peer[k].heard_ms) < (int32_t)(PROTO_CHECK_MS * 3 / 4 * s) || (now / (a->slow ? 10000 : 3000)) & 1) return a->home[k];
  return a->p->peer[k].sure / 2;
}
// The same for a try of a locked pair's message. A message is heard up to 3.5 kHz off, but its answer only 1.4, so a peer that has drifted since
// it was last heard would answer every try and never be read. Two of the tries look either side, the way it last moved first. With a weak
// signal a miss is more likely to be just that, and one heard a moment ago can't have gone far, so then they all stay, unless it has been moving.
#define MOVING_MS 120000u
#define CLEAR_SNR2 64
static int tried(const air_t *a, int k, int attempt) {
  const peer_t *q = &a->p->peer[k];
  if (attempt == 4 && apart(a, k)) return q->sure / 2;
  if (attempt != 2 && attempt != 3) return a->home[k];
  if (!PROTO_MOVED(q, raw_ms(a->ch.raw), MOVING_MS) &&
      (q->snr2_rx < CLEAR_SNR2 || (int32_t)(raw_ms(a->ch.raw) - q->heard_ms) < (int32_t)PROTO_CHECK_MS * (a->slow ? 2 : 1))) return a->home[k];
  return a->home[k] + ((attempt == 2) == !q->down ? AIM : -AIM);
}
// An answer that's moved to us lands on our own channel, unless its sender is further off than an answer can be moved: then it falls short by the
// rest. Before this it wasn't moved at all past the limit, and two boards whose figures were either side of it could never meet.
// Near the limit our own figure may be a little out, so every other call also looks a bit further on (NEAR_LIMIT, in spots).
#define NEAR_LIMIT 8
static int short_by(const air_t *a, int k) {
  const peer_t *q = &a->p->peer[k];
  if (!q->has_xtal) return 0;
  const int s = half_spots(q) / 2, far = s < 0 ? -s : s, over = far > PROTO_AIM_MOST ? far - PROTO_AIM_MOST : 0;
  const int at = over + (far > PROTO_AIM_MOST - NEAR_LIMIT && (a->aim & 1) ? 5 : 0);
  return s < 0 ? -at : at;
}
int air_tune(const air_t *a) {
  if (a->ch.rx.reading || a->expecting) return a->tuned;
  if (a->tx_due && a->out.expect && a->out.centre) return short_by(a, a->out.peer);   // the answer to this one comes to us
  if (a->tx_due) return a->out.expect && a->p->peer[a->out.peer].has_xtal ? a->out.slot ? tried(a, a->out.peer, a->out.attempt) : aimed(a, a->out.peer) : a->tuned;   // ready for its answer
  if (a->meter_end || a->listen < 0) return 0;
  // a TX that's in touch with some of its RXs doesn't go looking all over for one that has gone quiet: it'd miss the others
  if (a->pilot_end && looking(a, a->listen)) {
    if (a->hint_until) return a->hint_spot;
    if (a->p->peer[a->listen].has_xtal && !(a->slice[a->listen] & 1)) return a->home[a->listen];
    if (a->hint_misses < HINT_TRIES) return 0;                    // where a tone shows, however far off it is
  }
  if (looking(a, a->listen)) {
    int others = 0;
    for (int i = 0; i < a->p->npeer; i++) others += i != a->listen && !looking(a, i);
    if (!others || !a->p->peer[a->listen].has_xtal) return place(a, a->listen);
    return a->home[a->listen];
  }
  return steady(a, a->listen);
}
int air_searching(const air_t *a, int k, int *at, int *of) {
  if (k < 0 || k >= a->p->npeer || !looking(a, k)) return 0;
  *of = 2 * SLICES + 1; *at = (int)(a->slice[k] / (a->p->peer[k].has_xtal ? 2 : 1)) % *of + 1;
  return 1;
}
#define RELOCK_STAY_MS 10000u           // the first stay where it was, after a lock is lost. Not counting time spent sending
static uint32_t dwell_raw(const air_t *a) {
  const int k = a->listen;
  // where it was last heard gets three times as long to start with: that's where it nearly always still is
  // and one whose lock has only just been lost hasn't gone anywhere: stay with it
  const peer_t *q = &a->p->peer[k];
  if (q->has_xtal && q->drop_ms && (int32_t)(raw_ms(a->ch.raw) - q->drop_ms) < (int32_t)PROTO_RELOCK_MS && !a->slice[k]) return RELOCK_STAY_MS * (RAW_HZ / 1000);
  return DWELL_MS * (RAW_HZ / 1000) * (a->slow ? SLOW : 1) * (q->has_xtal && !a->slice[k] ? 3 : 1);
}
// Something came from this partner while the receiver was tuned to a->tuned, and it was this many half spots off that.
// While they're locked it only moves a little at a time, as crystals do.
// `most`: how far a message can move a locked board, in half spots: a little, and more the longer it is since the last one, up to 1.8 kHz. The fastest a
// board has been seen to drift is about 180 Hz a second. It can't be all the way: someone could hold a message up and play it back somewhere else.
#define MOST_MOVE 8
static int most_move(uint32_t since_ms) { const uint32_t m = 2 + since_ms / 2000; return m > MOST_MOVE ? MOST_MOVE : (int)m; }
#define STRAY_MS(p) (PROTO_READY_MS + PROTO_FIRST_MS * (p)->stretch)     // as long as a trial: see proto.c
static void found(air_t *a, int k, int shift, int locked, int most) {
  peer_t *q = &a->p->peer[k];
  const int first = !q->has_xtal, was = half_spots(q);
  int h = 2 * a->tuned + shift;
  if (locked && !first) {
    if (h - was >= 3 || h - was <= -3) { q->down = h < was; q->moved = (uint16_t)(raw_ms(a->ch.raw) >> 10); q->moved += !q->moved; }
    h = h > was + most ? was + most : h < was - most ? was - most : h;
  }
  q->xtal_hz = (int32_t)((int64_t)h * HALF_SPOT_MHZ / 1000); q->has_xtal = 1;
  if (!locked || first || most > MOST_MOVE) q->sure = (int16_t)h;
  else q->sure += h > q->sure + 2 ? 2 : h < q->sure - 2 ? -2 : h - q->sure;
  int off = h - 2 * a->home[k];
  if (first || off > 6 || off < -6) a->home[k] = h >= 0 ? (h + 1) / 2 : -((1 - h) / 2);
  a->slice[k] = 0; a->dwell = 0; a->hint_until = 0; a->hint_misses = 0;
  a->found_ms[k] = raw_ms(a->ch.raw) | 1;
  // it's still where it was, so the "lost" from somewhere else wasn't real: go on taking no notice of them
  if (locked && a->stay_until[k]) a->stay_until[k] = (a->found_ms[k] + 3 * STRAY_MS(a->p)) | 1;
}
void air_pilot(air_t *a, uint32_t now_ms, int on) {
  a->hint_until = 0; a->hint_misses = 0; a->meter_end = 0;
  a->p->hurry = on;
  a->seek_at = now_ms + PILOT_MS + SEEK_REST_MS;
  if (!on) { a->pilot_end = 0; return; }
  proto_forget(a->p, now_ms);
  a->tx_due = 0; a->dwell = 0; a->pilot_took = 0; a->hints = 0; a->pilots_sent = 0;
  for (int i = 0; i < PROTO_PEERS; i++) { a->home[i] = 0; a->slice[i] = 0; }
  a->pilot_from = now_ms; a->pilot_end = (now_ms + PILOT_MS) | 1;
}
void air_meter(air_t *a, uint32_t now_ms) { a->meter_end = (now_ms + METER_MS) | 1; }

void air_init(air_t *a, proto_t *p, const rx_mem_t *mem) {
  memset(a, 0, sizeof *a);
  a->p = p;
  rx_init(&a->ch.rx, mem, (const uint8_t *)"0123456789abcdef0123456789abcdef", 32, "none>none", 1);
  a->ch.rx.defer = 1;                    // whoever feeds the samples calls rx_work when there's time
  for (int i = 0; i < p->npeer; i++) if (p->peer[i].has_xtal) { p->peer[i].sure = (int16_t)half_spots(&p->peer[i]); a->home[i] = p->peer[i].sure / 2; }
  a->lost_todo = 1;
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
// uses now. One small go at a time (rx_table_go). 0: they're all there.
static int table_go(air_t *a, uint32_t slot) {
  rx_t *r = &a->ch.rx;
  if (a->listen < 0) return 0;
  if (a->lost_todo) {                                             // "lost" is made with the pair's own key: needs no clock
    a->tables_next++;
    if (rx_table_go(r, LOST, 0, &a->lost_next)) a->lost_todo = 0;
    return 1;
  }
  if (!slot) return 0;
  int t = a->table_t;
  if (t < 0) {
    // In the order they'll be needed: this slot, the next, the last. First the part a new session starts with (message 0, its first two tries),
    // for all three, as the two boards may not agree which slot it is yet. Then the rest.
    static const int order[3] = {0, 1, -1};
    for (int stage = 0; stage < 2 && t < 0; stage++) for (int k = 0; k < 3 && t < 0; k++) {
      const uint32_t want = slot + order[k];
      if (!want) continue;
      int at = -1, free_t = -1;
      for (int i = 0; i < SLOTS; i++) {
        const uint32_t s = r->tabslot[i];
        if (s == want) at = i;
        else if (free_t < 0 && (!s || s + 1 < slot || s > slot + 1)) free_t = i;   // empty, or a slot that's no longer heard
      }
      if (at < 0) { if (free_t < 0) continue; at = free_t; r->tabslot[at] = want; r->tabcols[at] = a->table_next[at] = 0; }
      if (a->table_next[at] < (stage ? FIRST : 2 * NEXT)) t = at;
    }
    if (t < 0) { a->fresh = 0; return 0; }   // they're all there
  }
  a->tables_next++;
  int next = a->table_next[t];
  const int whole = rx_table_go(r, t, r->tabslot[t], &next);
  a->table_next[t] = (int16_t)next;
  a->table_t = whole || (!r->held && a->table_next[t] % BATCH == 0) ? -1 : t;     // all the tables share one batch, so finish it before changing
  return 1;
}
static void table_work(air_t *a, uint32_t slot, int goes) { while (goes-- > 0 && table_go(a, slot)) {} }
// The board has nothing to do until more samples come: get on with the patterns. 1 if there were any to do. Not while a message is
// being read, as its patterns are in use.
int air_spare(air_t *a) {
  if (a->tx_due || a->ch.rx.reading || air_news(a)) return 0;
  return table_go(a, a->last_slot);
}
int air_break_ok(const air_t *a, uint64_t ran_raw) {
  const rx_t *r = &a->ch.rx;
  if (a->hint_until && a->tuned != a->hint_spot && !r->reading) return 1;      // one was heard: go there now
  if (!r->reading) return !a->expecting && ran_raw >= RUN_RAW;
  return ran_raw >= READ_RUN_RAW * (a->slow ? SLOW : 1) && r->tick > r->btick && r->pip >= 4 && r->pip < 48;
}
int air_no_table(const air_t *a) {
  const rx_t *r = &a->ch.rx;
  if (a->listen < 0) return 0;
  if (a->lost_todo) return 1;
  if (!a->last_slot) return 0;
  if (a->fresh) return 1;
  for (int t = 0; t < SLOTS; t++) if (r->tabslot[t] == a->last_slot && r->tabcols[t] == FIRST) return 0;
  return 1;
}

// ---- what the receiver read -----------------------------------------------------------------------------------------
static int snr2_of(const rx_t *r) {
  // A rough estimate from the winning score, not a measurement: noise alone scores about 100 a pip, a clear tone 485.
  int per = r->last_score / PIPS - 100;
  return per < 0 ? 0 : per / 3 > 255 ? 255 : per / 3;
}
static int dbm_of(air_t *a) {            // the loudest while it was being read. By now it has ended, and there's only noise to measure
  const int top = a->read_top;
  a->read_top = 0;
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
  level = (level + 4) >> 3;              // the feed keeps three bits more than the level's scale was made for
  if (level > a->loudest) a->loudest = level;
  if (!r->reading) { if (!r->done) a->read_top = 0; } else if (level > a->read_top) a->read_top = level;
  a->loud_quarters++;
  a->dwell += 137;
  if (a->meter_end && !a->tuned && !r->reading && !(a->loud_quarters & 3)) rx_tone(r, &a->tone, 0);
  if (a->pilot_end && !a->meter_end && !a->hint_until && !a->tuned && !r->reading && !a->expecting && !(a->loud_quarters & 3) && a->listen >= 0 && looking(a, a->listen)) {
    tone_t t = {0};
    const uint32_t ms = raw_ms(a->ch.raw);
    if (r->tone_not && (int32_t)(ms - a->steady_until) >= 0) r->tone_not = 0;
    rx_tone(r, &t, 1);
    if (t.noise10 && t.db10 - t.noise10 >= (a->slow ? HINT_DB10_SLOW : HINT_DB10)) {
      const int was = a->hint_spot, spot = t.halves >= 0 ? (t.halves + 1) / 2 : -((1 - t.halves) / 2);
      if (a->hints && spot - was <= 2 && was - spot <= 2 && ms - a->hint_ms < (a->slow ? STEADY_MS_SLOW : STEADY_MS)) {
        r->tone_not = (int16_t)(2 * spot); a->steady_until = ms + STEADY_REST_MS;      // still there: not a peer. Look at the others
        return;
      }
      a->hint_spot = spot;
      // long enough for the rest of the tone and the "lost" listen-up behind it
      a->hint_until = a->ch.raw + (uint64_t)(((a->slow ? PILOT_SYMS_SLOW : PILOT_SYMS) + 1) * 140 * (a->slow ? SLOW : 1) + 200) * (RAW_HZ / 1000);
      a->hints++; a->hint_db10 = t.db10 - t.noise10; a->hint_ms = raw_ms(a->ch.raw);
    }
  }
}
// A message or an answer has been read, or an answer didn't come. Dealing with it (keys, the reply's patterns, the outputs) takes
// longer than the radio can wait, so the board ends the radio's run first (main.c), and air_poll does it.
int air_news(const air_t *a) { return a->ch.rx.done || (a->expecting && !a->ch.rx.reading); }
__attribute__((noinline)) static void heard(air_t *a) {      // lorat.ld puts it in flash by name, so it has to stay a function of its own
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
      // The crystals drift: keep up with the answers too. One that was moved to us says how far, so that comes off again
      const int moved = a->out.centre ? n == 9 || n == 2 ? (int8_t)r->msg[n - 1] : 127 : 0;
      if (a->listen >= 0 && moved != 127) found(a, a->listen, r->bshift - 2 * moved, !looking(a, a->listen), 4 * LANES);
      proto_heard(a->p, a->listen, r->msg, n, r->number, r->attempt, r->rslot, 1, raw_ms(now), raw_ms(now), snr2_of(r), dbm_of(a), &a->out);
      return;
    }
    // An answer waiting to go is in a->out, and there's no room on the stack for another (4 KB). Its sender tries again
    if (a->listen < 0 || a->tx_due) return;
    // made with a key we've since moved on from
    if (r->rslot && memcmp(a->keyed, proto_key(a->p, a->listen), 32)) return;
    peer_t *q = &a->p->peer[a->listen];
    if (!q->trial_ms && !a->stray_ms[a->listen]) { q->was_xtal = q->xtal_hz; q->was_has = q->has_xtal; }      // a "lost" played back can come from anywhere: see proto.c
    if (!r->rslot && proto_deaf_to_lost(a->p, a->listen, raw_ms(now))) return;
    // How far off its crystal is. The board saves it, so it needn't look again after a power cut. A "lost" has to say where it is first, as the
    // answer is aimed there. Anything else has to be new: a repeat could be an old one, played back somewhere else to lead us away.
    const int locked = !looking(a, a->listen) && !q->trial_ms, k = a->listen;
    const uint32_t acted = a->p->acted, since = raw_ms(now) - q->heard_ms;
    if (!r->rslot && q->has_xtal && !a->pilot_end) {
      const int off = 2 * a->tuned + r->bshift - 2 * a->home[k];
      if (off > 6 || off < -6) {
        if (a->stay_until[k]) return;   // even an answer would end a session that's just been started
        if (looking(a, k) && !a->stray_ms[k]) { a->stray_ms[k] = raw_ms(now) | 1; a->both[k] = 0; }
      }
      if (a->stray_ms[k]) {
        const int back = 2 * a->tuned + r->bshift - (int)((q->was_xtal * 1000LL + (q->was_xtal < 0 ? -HALF_SPOT_MHZ : HALF_SPOT_MHZ) / 2) / HALF_SPOT_MHZ);
        if (back <= 6 && back >= -6) a->both[k] = 1;
      }
    }
    if (!r->rslot) found(a, k, r->bshift, 0, 0);
    uint64_t heard = chain_time_of(&a->ch, r->btick - 4 * PIPS);   // when the listen-up started
    proto_heard(a->p, a->listen, r->msg, n, r->number, r->attempt, r->rslot, 0, raw_ms(now), raw_ms(heard), snr2_of(r), dbm_of(a), &a->out);
    if (r->rslot && a->p->acted != acted) found(a, k, r->bshift, locked, locked && apart(a, k) && a->tuned == q->sure / 2 ? 4 * LANES : most_move(since));    // back where it was: that's no move
    if (a->out.send) {
      // The answer starts gap_ms after the message ended, by the message's own timing: its listen-up ended at btick, then
      // n bytes of 64 pips each.
      uint64_t end = chain_time_of(&a->ch, r->btick) + (uint64_t)n * PIPS * 4 * tick_num(&a->ch) / QUARTER_RAW_DEN;
      a->tx_due = 1; a->tx_at = end + (uint64_t)a->p->gap_ms * (RAW_HZ / 1000);
      if (a->tx_at < now) a->tx_at = now;
    }
    return;
  }
  if (a->expecting && !r->reading) {       // the answer wasn't clear enough, or didn't come
    a->expecting = 0;
    a->answers_missed++;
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
  table_work(a, slot, budget);
  if (a->tx_due) return (int64_t)(now_raw - a->tx_at) >= 0;
  if (a->expecting || a->ch.rx.reading) return 0;
  if (a->meter_end) {                      // the loudness test: nothing goes out, as the board can't listen while it sends
    if ((int32_t)(now - a->meter_end) < 0) return 0;
    a->meter_end = 0; a->dwell = 0;
  }
  if (a->pilot_end) {
    if (a->hint_until && now_raw >= a->hint_until) { a->hint_until = 0; a->hint_misses++; a->dwell = 0; }
    int all = 1;
    for (int i = 0; i < p->npeer; i++) all &= !looking(a, i);
    if (all && !a->pilot_took) a->pilot_took = (now - a->pilot_from) | 1;
    if ((int32_t)(now - a->pilot_end) >= 0 || (a->seek && a->pilot_took)) air_pilot(a, now, 0);
  }
  // Nobody has ever been heard: the tones find them much sooner than the search does
  else if (a->seek && p->npeer && (!a->seek_at || (int32_t)(now - a->seek_at) >= 0)) {
    int any = 0;
    for (int i = 0; i < p->npeer; i++) any |= p->peer[i].has_xtal;
    if (!any) air_pilot(a, now, 1);
  }
  // Enough of this slice? A TX with several RXs listens to each in turn while it waits.
  int look = a->listen >= 0 && looking(a, a->listen);
  if (!look) a->dwell = 0;                 // so a lock that's lost starts its search from the beginning
  if (look && a->dwell >= dwell_raw(a)) { a->slice[a->listen]++; a->dwell = 0; a->rotate_ms = now; if (a->hint_misses >= HINT_TRIES) a->hint_misses = 0; look = 0; }
  if (p->npeer > 1 && !p->busy && !look && (int32_t)(now - a->rotate_ms) >= 0) {
    a->rotate_ms = now + LISTEN_ROTATE_MS * (a->slow ? SLOW : 1);
    air_rekey(a, (a->listen + 1) % p->npeer);
    a->dwell = 0;
  }
  // A tone was heard, and the "lost" behind it is on its way: don't send over the top of it
  if (a->hint_until) return 0;
  if (a->settle_until) { if ((int32_t)(now - a->settle_until) < 0) return 0; a->settle_until = 0; }
  if (a->line_until) { if ((int32_t)(now - a->line_until) < 0) return 0; a->line_until = 0; }
  proto_poll(p, now, &a->out);
  for (int i = 0; i < p->npeer; i++) {
    peer_t *q = &p->peer[i];
    if (a->stay_until[i] && (int32_t)(now - a->stay_until[i]) >= 0) a->stay_until[i] = 0;
    if (!looking(a, i)) a->stray_ms[i] = 0;                          // it was really there
    else if (a->stray_ms[i] && (int32_t)(now - a->stray_ms[i]) > (int32_t)STRAY_MS(p)) {
      a->stray_ms[i] = 0;
      q->xtal_hz = q->was_xtal; q->went_back = 1; a->dwell = 0;
      if (a->both[i]) a->stay_until[i] = (now + 3 * STRAY_MS(p)) | 1;      // or it may really have moved: then the next one leads us there again
    }
    if (!q->went_back) continue;
    q->went_back = 0;
    const int h = half_spots(q);
    a->home[i] = h >= 0 ? (h + 1) / 2 : -((1 - h) / 2);
    q->sure = (int16_t)h;
  }
  if (!a->out.send) return 0;
  if (a->pilot_end && !a->out.slot) {       // a "lost": the tone goes in front, on the channel's own spot
    const int n = a->slow ? PILOT_SYMS_SLOW : PILOT_SYMS;
    memmove(a->out.spots[n], a->out.spots[0], (size_t)a->out.nsym * PIPS);
    memset(a->out.spots[0], 64, (size_t)n * PIPS);
    a->out.nsym += n;
  }
  if (a->out.peer != a->listen) air_rekey(a, a->out.peer);   // its answer comes with that pair's key
  if (!a->out.slot) a->aim = (a->aim + (a->out.attempt ? 1 : 2)) % 5;   // one further on for each new call, so a place isn't always on the same try
  a->tx_due = 1; a->tx_at = now_raw;
  return 1;
}

void air_sent(air_t *a, uint64_t start_raw, uint64_t end_raw) {
  (void)start_raw;
  a->tx_due = 0;
  a->last_end = end_raw;
  if (a->pilot_end && a->out.expect && !a->out.slot) { a->pilots_sent++; a->pilot_ms = raw_ms(end_raw); }
  if (!a->out.expect) { a->sent_answers++; return; }
  a->sent_msgs++;
  peer_t *q = &a->p->peer[a->out.peer];
  // An answer has no listen-up to find it by, so it can only be read once we know how far off the partner's crystal is. Until then
  // don't try: go on listening for a message of its own.
  int shift = a->out.centre ? 2 * (short_by(a, a->out.peer) - a->tuned) : half_spots(q) - 2 * a->tuned;
  if (q->has_xtal && !a->out.slot && !a->out.centre) shift += 2 * (aimed(a, a->out.peer) - a->home[a->out.peer]);   // the answer is looked for there, not where it was
  if (q->has_xtal && a->out.slot) shift += 2 * (tried(a, a->out.peer, a->out.attempt) - a->home[a->out.peer]);
  if ((!q->has_xtal && !a->out.centre) || shift < -LANES || shift > LANES - 1) { proto_no_answer(a->p, raw_ms(end_raw)); return; }
  // The answer starts gap_ms after our last pip. Start the receiver's quarters a few before it, so one lands exactly on it, and
  // read it there, at the shift the pair was last heard at.
  const int lead = a->slow ? 4 : 8;
  uint64_t at = end_raw + (uint64_t)a->p->gap_ms * (RAW_HZ / 1000);
  chain_restart_at(&a->ch, at - ((uint64_t)lead * tick_num(&a->ch) + QUARTER_RAW_DEN / 2) / QUARTER_RAW_DEN, lead);
  rx_expect(&a->ch.rx, a->ch.rx.tick + lead, shift, a->out.slot, a->out.number, a->out.attempt, a->out.msg, a->out.len);
  a->expecting = 1;
}
