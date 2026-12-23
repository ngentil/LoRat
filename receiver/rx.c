// SPDX-License-Identifier: AGPL-3.0-or-later
// LoRat receiver, draft: listens for "listen up" and "lost", reads bytes, and reads answers at a known time. See docs/PROTOCOL.md.
// Not run on a real radio.
#include "rx.h"
#include <math.h>
#include <string.h>
#include "tables.h"

// ---- HMAC-SHA256 -------------------------------------------------------------------------------------------------
static const uint32_t K[64] = {
  0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
  0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
  0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
  0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
#define ROR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

void sha_block(uint32_t *h, const uint8_t *p) {
  uint32_t w[64], a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], i = h[7];
  for (int t = 0; t < 16; t++, p += 4) w[t] = (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
  for (int t = 16; t < 64; t++) {
    uint32_t x = w[t - 15], y = w[t - 2];
    w[t] = w[t - 16] + w[t - 7] + (ROR(x, 7) ^ ROR(x, 18) ^ x >> 3) + (ROR(y, 17) ^ ROR(y, 19) ^ y >> 10);
  }
  for (int t = 0; t < 64; t++) {
    uint32_t x = i + (ROR(e, 6) ^ ROR(e, 11) ^ ROR(e, 25)) + (g ^ (e & (f ^ g))) + K[t] + w[t];
    uint32_t y = (ROR(a, 2) ^ ROR(a, 13) ^ ROR(a, 22)) + ((a & b) | (c & (a | b)));
    i = g; g = f; f = e; e = d + x; d = c; c = b; b = a; a = x + y;
  }
  h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += i;
}
void (*rx_sha_block)(uint32_t *h, const uint8_t *p) = sha_block;
static void sha_start(sha_t *s) {
  static const uint32_t H[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
  memcpy(s->h, H, 32); s->len = 0;
}
static void sha_add(sha_t *s, const void *d, size_t n) {
  const uint8_t *p = d;
  size_t have = s->len & 63;
  s->len += n;
  while (n) {
    size_t k = 64 - have < n ? 64 - have : n;
    memcpy(s->buf + have, p, k); p += k; n -= k; have += k;
    if (have == 64) { rx_sha_block(s->h, s->buf); have = 0; }
  }
}
static void sha_end(sha_t *s, uint8_t *out) {
  size_t have = s->len & 63;
  uint32_t bits = s->len * 8;
  s->buf[have++] = 0x80;
  if (have > 56) { memset(s->buf + have, 0, 64 - have); rx_sha_block(s->h, s->buf); have = 0; }
  memset(s->buf + have, 0, 60 - have);
  for (int i = 0; i < 4; i++) s->buf[60 + i] = bits >> (24 - 8 * i);
  rx_sha_block(s->h, s->buf);
  for (int i = 0; i < 8; i++) { uint32_t v = s->h[i]; out[0] = v >> 24; out[1] = v >> 16; out[2] = v >> 8; out[3] = v; out += 4; }
}
void hmac_key(hmac_t *k, const uint8_t *key, size_t n) {
  uint8_t b[64] = {0}, pad[64];
  if (n > 64) { sha_t s; sha_start(&s); sha_add(&s, key, n); sha_end(&s, b); } else memcpy(b, key, n);
  for (int i = 0; i < 64; i++) pad[i] = b[i] ^ 0x36;
  sha_start(&k->in); sha_add(&k->in, pad, 64);
  for (int i = 0; i < 64; i++) pad[i] = b[i] ^ 0x5c;
  sha_start(&k->out); sha_add(&k->out, pad, 64);
}
// prefix: the key and the start of the message, already mixed in. rest: the end of it, up to the last |.
void pattern(const hmac_t *k, const sha_t *prefix, const char *rest, size_t n, uint8_t *spots) {
  for (char c = '0'; c < '2'; c++) {
    uint8_t d[32];
    sha_t s = *prefix; sha_add(&s, rest, n); sha_add(&s, &c, 1); sha_end(&s, d);
    s = k->out; sha_add(&s, d, 32); sha_end(&s, spots);
    for (int i = 0; i < 32; i++) spots[i] &= 127;
    spots += 32;
  }
}

// ---- text helpers (no printf, so it's quick) ----------------------------------------------------------------------
static char *put(char *p, const char *s) { while (*s) *p++ = *s++; return p; }
static char *num(char *p, uint32_t v) { char b[10]; int n = 0; do b[n++] = '0' + v % 10; while (v /= 10); while (n) *p++ = b[--n]; return p; }
static char *hex(char *p, uint8_t v) { static const char H[] = "0123456789abcdef"; *p++ = H[v >> 4]; *p++ = H[v & 15]; return p; }

// ---- sound --------------------------------------------------------------------------------------------------------
static int16_t TW[256][2] ALIGNED, TAPS[15][16] ALIGNED;
static uint16_t AT[2][BINS];                         // where the FFT leaves each bin, in bytes
static uint8_t AT15[15];                             // where each output's 16 inputs start, in bytes
static int ready;
static void setup(void) {
  const float pi = 3.14159265f;
  for (int i = 0; i < 256; i++) {
    int k = 0;
    for (int b = 0; b < 8; b++) k |= (i >> b & 1) << (7 - b);
    TW[k][0] = 32767 * cosf(2 * pi * i / 512); TW[k][1] = 32767 * sinf(2 * pi * i / 512);
  }
  for (int h = 0; h < 2; h++) for (int i = 0; i < BINS; i++) {
    int f = (2 * (i - BINS / 2) + h) & 511, k = 0;
    for (int b = 0; b < 9; b++) k |= (f >> b & 1) << (8 - b);
    AT[h][i] = k * 4;
  }
  // 250 kHz to 117.1875 kHz (32 in, 15 out): a windowed low-pass at 58 kHz, 16 taps
  for (int f = 0; f < 15; f++) {
    AT15[f] = (f * 32 / 15 + 1) * 2;
    float t_[16], sum = 0;
    for (int t = 0; t < 16; t++) {
      float x = t - 7.f - (f * (32.f / 15) - (int)(f * 32 / 15)), a = 2 * 0.232f * pi * x, w = 0.54f + 0.46f * cosf(2 * pi * x / 17);
      t_[t] = (fabsf(x) < 1e-4f ? 1 : sinf(a) / a) * w; sum += t_[t];
    }
    for (int t = 0; t < 16; t++) TAPS[f][t] = lrintf(32767 * t_[t] / sum);
  }
  ready = 1;
}
// 32 samples in, 15 out. hist: I and Q apart, 16 old samples each, and room to work.
int resample(const int16_t (*in)[2], int n, int16_t (*out)[2], int16_t (*hist)[32]) {
  static int16_t x[2][56] ALIGNED;
  int made = 0;
  for (; n >= 32; n -= 32, in += 32, made += 15) {
    memcpy(x[0], hist[0], 32); memcpy(x[1], hist[1], 32);
    v_resample(out + made, x[0], in, TAPS[0], AT15);
    memcpy(hist[0], x[0] + 32, 32); memcpy(hist[1], x[1] + 32, 32);
  }
  return made;
}
void take(rx_t *r, const int16_t (*x)[2]) {
  r->peak[r->at >> 6] = v_take(r->ring + r->at, x);
  r->at = (r->at + 64) & (SAMP - 1);
  r->tick++;
}
static int16_t X[512][2] ALIGNED;
static int less;
// How strong every bin is over the last pip. One FFT, padded with zeros, gives the spots and the half ways.
void spectrum(rx_t *r) {
  int top = 1, up = 0;
  for (int i = 0; i < 4; i++) if (r->peak[i] > top) top = r->peak[i];
  while (top << (up + 1) < 16384) up++;
  v_window(X, (const int16_t (*)[2])r->ring + r->at, 1 << up);
  v_fft512(X, (const int16_t (*)[2])TW);
  less = 32 * up + 1000;                             // a quieter sound was turned up first: take that back off
}
static inline int at_least(int a, int b) { return a > b ? a : b; }
static inline int at_most(int a, int b) { return a < b ? a : b; }
// How loud each bin is against how loud it usually is, ranked, and what each place is worth. Ties count against.
void loud(rx_t *r, int half, int from, int n, const uint8_t *score, uint8_t *worth) {
  static int16_t db[BINS] ALIGNED;
  static uint8_t l[BINS] ALIGNED;
  v_levels(db, AT[half], (const int16_t (*)[2])X, BINS);
  if (r->tick < 8) for (int i = 0; i < BINS; i++) r->usual[half][i] = (db[i] - less) * 16;
  v_against(l, r->usual[half], db, BINS, less);
  v_rank(worth, l + from, n, score);
}

// ---- listening ----------------------------------------------------------------------------------------------------
// The spot is one of 128, but it's ranked against 144. That can only make its place worse, never better, so luck is no
// likelier to pass the mark than with the exact ranking. It costs a little sensitivity.
// The last 40 pips are added up first. Only if they look like a listen-up are the 24 before them fetched from the big memory.
void hear_quarter(rx_t *r) {
  int step = r->tick & 3, pip = r->tick >> 2, near = pip % RECENT, far = pip & (PIPS - 1);
  uint8_t *row = r->worth[step][near][0], *old = r->mem.old + step * PIPS * 2 * BINS;
  loud(r, 0, 0, BINS, SCORE16, row); loud(r, 1, 0, BINS, SCORE16, row + BINS);
  memcpy(old + far * 2 * BINS, row, 2 * BINS);
  if (++r->since < 4 * PIPS) return;
  const uint8_t *base = r->worth[step][0][0], *first = base + (near + 1) % RECENT * 2 * BINS;
  const uint8_t *ofirst = old + ((far + 1) & (PIPS - 1)) * 2 * BINS;
  for (int s = 0; s < CALLS; s++) {
    static int16_t total[SHIFTS] ALIGNED;
    memset(total, 0, sizeof total);
    if (!v_sum_rows(total, first, r->call[s] + PIPS - RECENT, RECENT, base, base + RECENT * 2 * BINS, MARK_RECENT)) continue;
    if (!v_sum_rows(total, ofirst, r->call[s], PIPS - RECENT, old, old + PIPS * 2 * BINS, at_least(r->best, MARK_LISTEN16 - 1))) continue;
    for (int i = 0; i < SHIFTS; i++) if (total[i] >= MARK_LISTEN16 && total[i] > r->best) {
      r->best = total[i]; r->bslot = s; r->bshift = 2 * ((i & (LANES - 1)) - LANES / 2) + i / LANES; r->btick = r->tick;
      if (!r->wait) r->wait = 4;
    }
  }
}
void rx_deaf(rx_t *r) { if (!r->reading) r->since = r->best = r->wait = 0; }
// ---- bytes --------------------------------------------------------------------------------------------------------
static char *upto(rx_t *r, char *p, int number, int attempt, int pos) {
  p = put(p, "v1/"); p = put(p, r->names); *p++ = '/'; p = put(p, r->kind); *p++ = '/';
  p = num(p, number); *p++ = '/'; p = num(p, attempt); *p++ = '/'; p = num(p, pos); *p++ = '/';
  p = put(p, r->ctx);
  for (int i = 0; i < pos; i++) p = hex(p, r->msg[i]);
  *p++ = '/';
  return p;
}
// Patterns for bytes from..to (each byte twice: more, last) into a table.
static void group(rx_t *r, uint32_t slot, int number, int attempt, int pos, uint8_t *table, int from, int to) {
  char m[340], e[40];
  const hmac_t *k = slot ? &r->key : &r->lkey;              // slot 0 is "lost": the pair's own key
  sha_t pre = k->in;
  sha_add(&pre, m, upto(r, m, number, attempt, pos) - m);
  for (int b = from; b < to; b++) {
    uint8_t s[PIPS] ALIGNED;
    char *p = put(hex(e, b >> 1), b & 1 ? "/last|" : "/more|");
    p = num(p, slot); *p++ = '|';
    pattern(k, &pre, e, p - e, s);
    memcpy(table + b * PIPS, s, PIPS);
  }
}
void rx_first(rx_t *r, int t, uint32_t slot, int from, int to) {
  if (from == 0) r->tabslot[t] = 0;                        // not ready until the last one is in
  for (int g = from / NEXT; g * NEXT < to; g++)
    group(r, slot, g / 5, g % 5, 0, r->mem.tab[t] + g * NEXT * PIPS, at_least(from - g * NEXT, 0), at_most(to - g * NEXT, NEXT));
  if (to >= FIRST) r->tabslot[t] = slot;
}
void rx_lost(rx_t *r) {
  for (int a = 0; a < 5; a++) group(r, 0, 0, a, 0, r->mem.lost + a * NEXT * PIPS, 0, NEXT);
  r->lost_ready = 1;
}

static void calls(rx_t *r) {
  char m[60];
  for (int s = 0; s < SLOTS; s++) {
    char *p = put(put(put(m, "v1/"), r->names), "/listen up|");
    p = num(p, r->slot + s - 1); *p++ = '|';
    pattern(&r->key, &r->key.in, m, p - m, r->call[s]);
  }
  char *p = put(put(put(m, "v1/"), r->names), "/lost|0|");
  pattern(&r->lkey, &r->lkey.in, m, p - m, r->call[LOST]);
}
void rx_set_slot(rx_t *r, uint32_t slot) { r->slot = slot; calls(r); }
void rx_rekey(rx_t *r, const uint8_t *key, size_t n) {
  hmac_key(&r->key, key, n);
  for (int t = 0; t < SLOTS; t++) r->tabslot[t] = 0;
  r->lost_ready = 0;
  calls(r);
}
void rx_lost_key(rx_t *r, const uint8_t *key, size_t n) {
  hmac_key(&r->lkey, key, n);
  r->lost_ready = 0;
  calls(r);
}
void rx_init(rx_t *r, const rx_mem_t *mem, const uint8_t *key, size_t n, const char *names, uint32_t slot) {
  if (!ready) setup();
  memset(r, 0, sizeof *r);
  r->mem = *mem; r->slot = slot; strncpy(r->names, names, sizeof r->names - 1);
  strcpy(r->kind, "data");
  hmac_key(&r->lkey, key, n);
  rx_rekey(r, key, n);
}
static void stop_reading(rx_t *r) {
  r->reading = r->known = 0;
  rx_deaf(r);
  strcpy(r->kind, "data"); r->ctx[0] = 0;
}
static void next_symbol(rx_t *r) { r->made = r->tried = r->kept = r->checked = r->sure = r->top = 0; }
void rx_expect(rx_t *r, int tick, int shift, uint32_t slot, int number, int attempt, const uint8_t *msg, int len) {
  char *p = r->ctx;
  for (int i = 0; i < len; i++) p = hex(p, msg[i]);
  *p++ = '.'; *p = 0;
  strcpy(r->kind, "answer");
  r->known = 1; r->number = number; r->attempt = attempt; r->rslot = slot; r->bslot = 1;
  r->pos = r->got = r->base = r->done = 0; r->btick = tick; r->bshift = shift;
  next_symbol(r);
  r->reading = 1;
}

// Reading a symbol, a little at a time, so the radio never waits long for this core. In order:
//  1. Later bytes only: work out their 512 patterns while the symbol comes in.
//  2. Check every pattern on its first 20 pips and keep the ones that do well, likeliest message number first. A pattern that
//     can't be luck stops the search.
//  3. When all 64 pips are in, finish the ones kept. The best must pass the mark. If a stopped search fails, it carries on.
// Every pattern has the same chance of being kept, right or wrong, so luck is no likelier to pass than with all of them checked in full.
#define MAKE 3                        // patterns made in one go
#define TRY 48                        // patterns checked in one go
int rx_work(rx_t *r) {
  if (!r->reading) return 0;
  const int later = r->pos || r->known, lost = r->bslot == LOST;
  const int n = later ? NEXT : lost ? LOSTN : FIRST, in = r->got - r->base;
  if (later && r->made < NEXT) {
    int to = at_most(r->made + MAKE, NEXT);
    group(r, r->rslot, r->number, r->attempt, r->pos, r->mem.next, r->made, to);
    r->made = to;
    return 1;
  }
  if (in < EARLY) return 0;
  const uint8_t *table = later ? r->mem.next : lost ? r->mem.lost : 0;
  if (!table) for (int i = 0; i < SLOTS; i++) if (r->tabslot[i] == r->rslot) table = r->mem.tab[i];
  if (!table) { r->notable++; stop_reading(r); return 0; }  // the table was replaced while reading
  const uint8_t (*points)[SPOTS] = (const uint8_t (*)[SPOTS])r->points + (r->base & PIPS);
  if (r->tried < n && r->sure < 1) {
    const int turn = later || lost ? 0 : r->hint * 5 * NEXT;
    int c = r->tried + turn, m;
    uint16_t scores[TRY];
    if (c >= n) c -= n;
    m = at_most(TRY, at_most(n - r->tried, n - c));
    v_early(scores, table + c * PIPS, points, m);
    for (int i = 0; i < m; i++, c++, r->tried++) {
      int v = scores[i];
      if (v < MARK_EARLY || r->kept >= KEEPERS) continue;
      r->keep[r->kept] = c; r->early[r->kept++] = v;
      if (v >= MARK_SURE && !r->sure) r->sure = 1;
    }
    return 1;
  }
  if (in < PIPS) return 0;
  if (r->checked < r->kept) {
    for (int i = 0; i < TRY && r->checked < r->kept; i++, r->checked++) {
      int c = r->keep[r->checked], v = r->early[r->checked] + v_late(table + c * PIPS, points);
      if (v > r->top) { r->top = v; r->topat = c; }
    }
    return 1;
  }
  const int b = r->topat, pass = r->top >= (later ? MARK_NEXT2 : MARK_FIRST2);
  if (!pass && r->sure == 1 && r->tried < n) { r->sure = -1; return 1; }   // that wasn't it: look at the rest
  r->last_score = r->top * 2;
  if (!pass) { r->weak++; stop_reading(r); return 0; }
  if (!later) {
    if (lost) { r->number = 0; r->attempt = b / NEXT; }
    else { r->number = b / (5 * NEXT); r->attempt = b / NEXT % 5; r->hint = r->number; }
  }
  r->msg[r->pos++] = (b & 511) >> 1;
  r->base += PIPS;
  next_symbol(r);
  if (b & 1) { r->done = r->pos; r->answer = r->known; stop_reading(r); return 0; }
  if (r->pos == MAXLEN) { stop_reading(r); return 0; }
  return 1;
}

void rx_quarter(rx_t *r, const int16_t (*x)[2]) {
  take(r, x);
  if (!r->reading) {
    spectrum(r);
    if (r->tick < 2000) {                                 // let "usual" settle after power-up
      loud(r, 0, 0, BINS, SCORE16, r->worth[0][0][0]); loud(r, 1, 0, BINS, SCORE16, r->worth[0][0][1]);
      return;
    }
    hear_quarter(r);
    if (r->wait && !--r->wait) {                          // looked a little further for a better fit
      int t = -1;
      if (r->bslot == LOST) { if (r->lost_ready) t = LOST; }
      else for (int i = 0; i < SLOTS; i++) if (r->tabslot[i] && r->tabslot[i] == r->slot + r->bslot - 1) t = i;
      if (t < 0) { r->notable++; stop_reading(r); return; }
      if (t == LOST) r->heard_lost++; else r->heard_listen++;
      uint32_t slot = t == LOST ? 0 : r->slot + r->bslot - 1;
      if (slot != r->rslot) r->hint = 0;                  // numbers start again in each slot
      r->rslot = slot;
      r->reading = 1; r->pos = r->got = r->base = 0;
      next_symbol(r);
    }
    return;
  }
  if (r->tick <= r->btick) {                              // an answer not due yet: keep "usual" up to date
    spectrum(r);
    loud(r, r->bshift & 1, LANES / 2 + (r->bshift >> 1), SPOTS, SCORE2, r->points[0]);
  } else if (!((r->tick - r->btick) & 3)) {
    int pip = (r->tick - r->btick) / 4 - 1;
    while (r->got - r->base >= 2 * PIPS && rx_work(r)) {}  // never needed if there's time for one piece each quarter
    if (!r->reading) return;
    for (; r->got < pip; r->got++) memset(r->points[r->got & (2 * PIPS - 1)], 48, SPOTS);   // samples were missed: call it average
    spectrum(r);
    loud(r, r->bshift & 1, LANES / 2 + (r->bshift >> 1), SPOTS, SCORE2, r->points[r->got & (2 * PIPS - 1)]);
    r->got++;
  }
  rx_work(r);
}
