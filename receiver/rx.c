// SPDX-License-Identifier: AGPL-3.0-or-later
// LoRat receiver, draft: listens for "listen up" and "lost", reads bytes, and reads answers at a known time. See docs/PROTOCOL.md.
// Not run on a real radio.
#include "rx.h"
#include <math.h>
#include <string.h>
#include "tables.h"

enum { WORK_ADD, WORK_TABLE, WORK_PICK, WORK_CLEAR };       // what rx_work does next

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
static uint16_t AT[2][BINS];                         // where the FFT leaves each bin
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
    AT[h][i] = k;
  }
  // 250 kHz to 117.1875 kHz (32 in, 15 out): a windowed low-pass at 58 kHz, 16 taps
  for (int f = 0; f < 15; f++) {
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
static int16_t X[2][56] ALIGNED;
static void filter(int16_t (*out)[2], int16_t (*hist)[32]) {
  memcpy(X[0], hist[0], 32); memcpy(X[1], hist[1], 32);
  v_fir15((const int16_t (*)[56])X, (const int16_t (*)[16])TAPS, out);
  memcpy(hist[0], X[0] + 32, 32); memcpy(hist[1], X[1] + 32, 32);
}
int resample(const int16_t (*in)[2], int n, int16_t (*out)[2], int16_t (*hist)[32]) {
  int made = 0;
  for (; n >= 32; n -= 32, in += 32, made += 15) {
    for (int i = 0; i < 32; i++) { X[0][16 + i] = in[i][0]; X[1][16 + i] = in[i][1]; }
    filter(out + made, hist);
  }
  return made;
}
void resample_radio(const int16_t (*in)[2], int turn, int16_t (*out)[2], int16_t (*hist)[32]) {
  v_turn32(in, turn, X);
  filter(out, hist);
}
void take(rx_t *r, const int16_t (*x)[2]) {
  int16_t (*a)[2] = r->ring + r->at;
  r->peak[r->at >> 6] = v_take(a, a + SAMP, x);
  r->at = (r->at + 64) & (SAMP - 1);
  r->tick++;
}
static inline int log16(uint32_t v) { v |= 1; int z = __builtin_clz(v); return (31 - z) * 16 + (v << z >> 27 & 15); }   // rough log2: 16 steps to a doubling
static inline int log32(uint32_t v) { v |= 1; int z = __builtin_clz(v); return (31 - z) * 32 + (v << z >> 26 & 31); }   // and 32 steps
// How loud every bin is over the last pip, against how loud it usually is. One FFT, padded with zeros, gives the spots and the half ways.
static int16_t x[512][2] ALIGNED;
void spectrum(rx_t *r) {
  int top = 1, up = 0;
  for (int i = 0; i < 4; i++) if (r->peak[i] > top) top = r->peak[i];
  while (top << (up + 1) < 16384) up++;
  v_window(x, (const int16_t (*)[2])r->ring + r->at, 1 << up);
  v_fft512(x, (const int16_t (*)[2])TW);
  const int less = 32 * up - 1000;                   // a quieter sound was turned up first: take that back off
  for (int h = 0; h < 2; h++) {
    static int16_t db[BINS] ALIGNED;
    int16_t *d = db;
    for (const uint16_t *at = AT[h], *end = at + BINS; at < end; at++) {
      const int16_t *o = x[*at];
      int a = o[0], b = o[1];
      *d++ = log16(a * a + b * b) - less;
    }
    // Not by the tick: a board's clock has been going for a second by the time its radio starts, so its first tick isn't near 0
    if (r->spectra < 8) for (int i = 0; i < BINS; i++) r->usual[h][i] = db[i] * 16;
    v_levels(db, r->usual[h], r->loud[h]);
  }
  int all = 0;                                       // 16 places spread over the band. A tone is only ever in one of them
  for (int i = 4; i < BINS; i += BINS / 16) all += r->loud[0][i];
  r->looked++; r->bursts += all >= (BINS - 4 + BINS / 16 - 1) / (BINS / 16) * (128 + 16);
  if (r->spectra < 2000) r->spectra++;
}
// Tenths of a dB, within 0.03 dB. The board's build has no room for the library's log.
static int tenths_db(float v) {
  union { float f; uint32_t u; } a = {v};
  const int e = (int)(a.u >> 23 & 255) - 127;
  a.u = (a.u & 0x7FFFFF) | 0x3F800000;
  return (int)lrintf(30.103f * ((float)e + (-0.33582878f * a.f + 2.0f) * a.f - 1.65871022f));
}
// A tone shows as one spot that stays louder than the rest. Wi-Fi is much wider and comes in bursts, so it lifts them all together.
#ifdef __XTENSA__
__attribute__((section(".slow_code"), noinline))
#endif
void rx_tone(rx_t *r, tone_t *best, int skip) {
  enum { ALL = TONE_ALL, MID = 2 * TONE_SIDE + 1 };
  if (!r->mem.tone) return;
  float *sum = (float *)r->mem.tone;
  uint8_t *up_for = r->mem.tone + ALL * sizeof *sum;   // how many of the pips each place was louder than that pip's average in, up to 255
  const int pips = r->slow ? TONE_PIPS_SLOW : TONE_PIPS;
  int top = 1, up = 0;
  for (int i = 0; i < 4; i++) if (r->peak[i] > top) top = r->peak[i];
  while (top << (up + 1) < 16384) up++;
  v_window(x, (const int16_t (*)[2])r->ring + r->at, 1 << up);
  // The resampler rounds down, so its samples sit a little below zero. On a quiet radio that's a steady tone in the middle, with ripples
  // either side that look like a partner's. When looking for a partner, take the average off first, and both go. Not for the loudness
  // test: a real tone in the middle would go too.
  if (skip) {
    int mi = 0, mq = 0;
    for (int i = 0; i < 256; i++) { mi += x[i][0]; mq += x[i][1]; }
    mi = (mi + 128) >> 8; mq = (mq + 128) >> 8;
    for (int i = 0; i < 512; i++) { x[i][0] = (int16_t)(x[i][0] - mi); x[i][1] = (int16_t)(x[i][1] - mq); }
    // The radio's own DC sits 62.5 kHz below the middle, which at this sample rate folds round to 54.7 kHz above it: just past the top of the
    // search, and strong enough to leak in there and look like a tone. That's 7 turns in 15 samples, so work out how much of it there is, and
    // take it off too
    float turn[15][2] = {{1, 0}};                            // no table kept: a board has no memory to spare for one
    for (int k = 1; k < 15; k++) {
      turn[k][0] = turn[k - 1][0] * -0.9781476f - turn[k - 1][1] * 0.20791169f;
      turn[k][1] = turn[k - 1][0] * 0.20791169f + turn[k - 1][1] * -0.9781476f;
    }
    float di = 0, dq = 0;
    for (int i = 0, k = 0; i < 255; i++) { di += x[i][0] * turn[k][0] + x[i][1] * turn[k][1]; dq += x[i][1] * turn[k][0] - x[i][0] * turn[k][1]; if (++k == 15) k = 0; }
    di /= 255; dq /= 255;
    int16_t off[15][2];
    for (int k = 0; k < 15; k++) { off[k][0] = (int16_t)lrintf(di * turn[k][0] - dq * turn[k][1]); off[k][1] = (int16_t)lrintf(dq * turn[k][0] + di * turn[k][1]); }
    for (int i = 0, k = 0; i < 256; i++) {
      for (int c = 0; c < 2; c++) { const int v = x[i][c] - off[k][c]; x[i][c] = x[i + 256][c] = v > 32767 ? 32767 : v < -32768 ? -32768 : (int16_t)v; }
      if (++k == 15) k = 0;
    }
  }
  v_fft512(x, (const int16_t (*)[2])TW);
  // After a while away (sending, or tuned somewhere else) start again: what's left of an old tone would look like a new one
  if (r->tone_n >= pips || r->tick - r->tone_tick > TONE_GAP) r->tone_n = 0;
  r->tone_tick = r->tick;
  if (!r->tone_n) { memset(r->mem.tone, 0, TONESIZE); }
  const float back = 4.0f / (float)(1u << 2 * up) / (32768.0f * 32768.0f);      // to a share of full scale
  static const uint8_t R[8] = {0, 4, 2, 6, 1, 5, 3, 7};      // the FFT leaves its answers in bit-reversed order
#define WHERE(i) (R[((i) - MID) & 7] << 6 | R[((i) - MID) >> 3 & 7] << 3 | R[((i) - MID) >> 6 & 7])
  float all = 0;
  for (int i = 0; i < ALL; i++) {
    const float re = x[WHERE(i)][0], im = x[WHERE(i)][1];
    all += re * re + im * im;
  }
  all /= ALL;
  for (int i = 0; i < ALL; i++) {
    const float re = x[WHERE(i)][0], im = x[WHERE(i)][1], now = re * re + im * im;
    sum[i] += now * back;
    if (now > all && up_for[i] < 255) up_for[i]++;
  }
  if (++r->tone_n < pips) return;
  // Noise alone beats the average in 37 pips of 100. A steady tone does it in most of them, and one hop of a message in hardly any
  const int most = r->slow ? pips * 46 / 100 : pips * 60 / 100;
  int b = 0;
  float noise = 0;
  int m = 0;
  const int lo = skip ? MID - TONE_SKIP : ALL, hi = skip ? MID + TONE_SKIP : -1;     // left out: lo to hi
  const int no = skip && r->tone_not ? MID + r->tone_not : -TONE_SKIP - 1;             // and a tone that never stops
#define OUT_(i) (((i) >= lo && (i) <= hi) || ((i) >= no - TONE_SKIP && (i) <= no + TONE_SKIP))
  // Looking for a peer, each place is judged against its own neighbours: a real radio's noise isn't level, and rises towards the ends.
  // Which places win depends only on how loud they are, never on what's expected
  float best_by = 0, beside = 0;
  for (int i = 1; i < ALL - 1; i++) {
    if (OUT_(i) || up_for[i] < most || sum[i] < sum[i - 1] || sum[i] < sum[i + 1]) continue;
    if (!skip) { if (!b || sum[i] > sum[b]) b = i; continue; }
    float near = 0; int c = 0;
    // the 32 nearest that aren't part of the same tone
    for (int d = 7; d < ALL && c < 32; d++) {
      if (i - d >= 0 && !OUT_(i - d)) { near += sum[i - d]; c++; }
      if (i + d < ALL && !OUT_(i + d)) { near += sum[i + d]; c++; }
    }
    near = near / c + 1e-20f;
    if (!b || sum[i] / near > best_by) { b = i; best_by = sum[i] / near; beside = near; }
  }
  for (int i = 0; i < ALL; i++) if (!OUT_(i) && (!b || i < b - 6 || i > b + 6)) { noise += sum[i]; m++; }
  noise = noise / m + 1e-20f;             // the noise is one spot's worth
  if (skip && b) noise = beside;
  const int nd = tenths_db(noise / pips), db = b ? tenths_db(sum[b] / pips + 1e-20f) : nd;
  if (!best->noise10 || db - nd > best->db10 - best->noise10) { best->halves = b ? b - MID : 0; best->db10 = db; best->noise10 = nd; }
}
#define LOOK_LOUD 0x8000u
// Four looks at one bin, added up, against how loud it usually is
static __attribute__((noinline)) int four_looks(const uint16_t *k) {
  uint32_t all = 0;
  for (int t = 0; t < 4; t++, k += 2 * BINS) {
    unsigned l = *k & ~LOOK_LOUD;
    if (*k & LOOK_LOUD) { l = LOUD_KNEE + (l - LOUD_KNEE) * 4; l = (16u + (l & 15)) << (l >> 4) >> 4; }
    all += l;
  }
  int d = log32(all) - 32 * 10 + 128;                                   // 1024 is as loud as usual
  if (d > LOUD_KNEE) d = LOUD_KNEE + ((d - LOUD_KNEE) >> 3);            // coarser when loud, as in v_levels: 4 steps to a doubling
  return d < 1 ? 1 : d > 255 ? 255 : d;
}
// Slow mode: a tick is one normal pip, and the slow pip that just ended is the last four of them. Add up how much energy each bin had
// in the four, each against how loud that bin usually is. Steady tones add up; noise averages out.
static void slow_spectrum(rx_t *r) {
  spectrum(r);
  const uint16_t (*k)[2][BINS] = (const uint16_t (*)[2][BINS])r->mem.looks;
  for (int h = 0; h < 2; h++) {
    uint8_t *l = r->loud[h];
    uint16_t *now = r->mem.looks + ((r->tick & 3) * 2 + h) * BINS;
    for (int i = 0; i < BINS; i++) {
      // log16 undone: 256 is as loud as usual. Too loud for that to fit: the level itself, marked
      now[i] = l[i] <= LOUD_KNEE ? (uint16_t)((16 + (l[i] & 15)) << (l[i] >> 4) >> 4) : LOOK_LOUD | l[i];
      l[i] = four_looks(&k[0][h][i]);
    }
  }
}
// Rank n bins, and look up what each place is worth. Ties count against.
static void rank_(const uint8_t *l, int n, uint16_t *out) {
  static uint16_t many[256];                         // always left at zero
  int top = 0, low = 255;
  for (int i = 0; i < n; i++) { int v = l[i]; many[v]++; if (v > top) top = v; if (v < low) low = v; }
  const uint16_t *sc = SCORE;
  for (uint16_t *m = many + top, *e = many + low; m >= e; m--) { sc += *m; *m = *sc; }
  for (int i = 0; i < n; i += 4) { out[0] = many[l[i]]; out[1] = many[l[i + 1]]; out[2] = many[l[i + 2]]; out[3] = many[l[i + 3]]; out += 4; }
  for (int i = low; i <= top; i++) many[i] = 0;
}
// For reading: the exact 128 spots at one shift.
void rank_spots(rx_t *r, int shift) { rank_(r->loud[shift & 1] + LANES / 2 + (shift >> 1), SPOTS, r->points); }
// For listening: all the bins at once, for every shift. The spot is one of 128, but it's ranked against 144. That can only make its place
// worse, never better, so luck is no likelier to pass the mark than with the exact ranking. It costs a little sensitivity.
void rank_all(rx_t *r, int half) { rank_(r->loud[half], BINS, r->worth[half]); }

static void stop_reading(rx_t *r);
static void clear_now(rx_t *r);
static void missed(rx_t *r, int to);
// A listen-up that began 64 pips ago has had them all: does it pass?
static void finish_listen(rx_t *r, int step, int s, int k) {
  uint16_t *a = r->acc[step][s][k][0];
  for (int i = 0; i < SHIFTS; i++) {
    int total = a[i];
    a[i] = 0;
    if (total >= MARK_LISTEN && total > r->best) {
      r->best = total; r->bslot = s; r->bshift = 2 * ((i & (LANES - 1)) - LANES / 2) + i / LANES; r->btick = r->tick;
      if (!r->wait) r->wait = 4;
    }
  }
}
// ---- listening ----------------------------------------------------------------------------------------------------
void add_listen(rx_t *r, int step, int pip) {
  int from = pip & 63, k = (from + 1) & 63;
  for (int s = 0; s < CALLS; s++) {                  // a listen-up that began j pips ago is at its j-th pip now
    v_add_rows(r->acc[step][s][from][0], r->call[s], r->worth[0], from + 1);
    if (from < 63) v_add_rows(r->acc[step][s][63][0], r->call[s] + from + 1, r->worth[0], 63 - from);
    finish_listen(r, step, s, k);
  }
}
// Ticks that weren't heard (the radio was busy). A listen-up that's part way through keeps the pips it has: the missing ones score
// nothing, so it only gets harder to pass the mark. Before this it was thrown away, and a board that takes breaks never heard one.
void rx_skip(rx_t *r, int n) {
  if (n <= 0) return;
  if (r->slow)                                            // those pips add nothing
    for (int i = 1; i <= n && i <= 4; i++) memset(r->mem.looks + ((r->tick + i) & 3) * 2 * BINS, 0, 2 * BINS * sizeof *r->mem.looks);
  if (r->reading) {
    r->tick += n;
    if (r->phase != WORK_CLEAR && r->tick > r->btick) missed(r, (r->tick - r->btick) >> 2);
    return;
  }
  if (n >= 4 * PIPS) { memset(r->acc, 0, sizeof r->acc); r->best = r->wait = 0; r->tick += n; return; }
  for (int i = 0; i < n; i++) {
    r->tick++;
    int k = ((r->tick >> 2 & 63) + 1) & 63;
    for (int s = 0; s < CALLS; s++) finish_listen(r, r->tick & 3, s, k);
  }
  if (r->wait) r->wait = r->wait > n ? r->wait - n : 1;
}
void rx_set_slow(rx_t *r, int slow) {
  r->slow = slow && r->mem.looks; r->sub = 0;
  if (r->mem.looks) memset(r->mem.looks, 0, LOOKSIZE * sizeof *r->mem.looks);
  clear_now(r);
}
// ---- bytes --------------------------------------------------------------------------------------------------------
void add_bytes(uint16_t *sum, const uint8_t *row, const uint16_t *points, int n) {
  for (int i = 0; i < n; i += 4) {
    sum[i] += points[row[i]]; sum[i + 1] += points[row[i + 1]]; sum[i + 2] += points[row[i + 2]]; sum[i + 3] += points[row[i + 3]];
  }
}
static char *upto(rx_t *r, char *p, int number, int attempt, int pos) {
  p = put(p, "v1/"); p = put(p, r->names); *p++ = '/'; p = put(p, r->kind); *p++ = '/';
  p = num(p, number); *p++ = '/'; p = num(p, attempt); *p++ = '/'; p = num(p, pos); *p++ = '/';
  p = put(p, r->ctx);
  for (int i = 0; i < pos; i++) p = hex(p, r->msg[i]);
  *p++ = '/';
  return p;
}
// Patterns for bytes from..to (each byte twice: more, last) into a table: row p, column at + b, rows `stride` apart.
static void prefix(rx_t *r, uint32_t slot, int number, int attempt, int pos, sha_t *pre) {
  char m[340];
  *pre = (slot ? &r->key : &r->lkey)->in;                   // slot 0 is "lost": the pair's own key
  sha_add(pre, m, upto(r, m, number, attempt, pos) - m);
}
static void one_pattern(rx_t *r, const sha_t *pre, uint32_t slot, int b, uint8_t *spots) {
  char e[40], *p = put(hex(e, b >> 1), b & 1 ? "/last|" : "/more|");
  p = num(p, slot); *p++ = '|';
  pattern(slot ? &r->key : &r->lkey, pre, e, p - e, spots);
}
static void columns(rx_t *r, const sha_t *pre, uint32_t slot, uint8_t *table, int stride, int at, int from, int to) {
  uint8_t s[PIPS];
  for (int b = from; b < to; b++) {
    one_pattern(r, pre, slot, b, s);
    for (int i = 0; i < PIPS; i++) table[i * stride + at + b] = s[i];
  }
}
static void group(rx_t *r, uint32_t slot, int number, int attempt, int pos, uint8_t *table, int stride, int at, int from, int to) {
  sha_t pre;
  prefix(r, slot, number, attempt, pos, &pre);
  columns(r, &pre, slot, table, stride, at, from, to);
}
void rx_first(rx_t *r, int t, uint32_t slot, int from, int to) {
  if (from == 0) { r->tabslot[t] = slot; r->tabcols[t] = 0; }   // not ready until the last group is in
  for (int g = from; g < to; g++) group(r, slot, g / 5, g % 5, 0, r->mem.tab[t], FIRST, g * NEXT, 0, NEXT);
  if (to >= 20) r->tabcols[t] = FIRST;
}
// A table has 64 rows, and a pattern puts one byte in each. The rows are 10,240 bytes apart, which is only two places in the S3's data cache,
// so writing a pattern straight in went out to PSRAM for every byte. Here 32 patterns are worked out side by side first. Then each row gets
// its 32 bytes at once: one trip a row, not 32.
int rx_table_go(rx_t *r, int t, uint32_t slot, int *next) {
  const int lost = t == LOST, all = lost ? LOSTN : FIRST;
  uint8_t *batch = r->mem.batch;
  if (!*next) { r->held = 0; if (lost) r->lost_ready = 0; else { r->tabslot[t] = slot; r->tabcols[t] = 0; } }   // not ready until the last batch is in
  if (r->held) {
    uint8_t *row = (lost ? r->mem.lost : r->mem.tab[t]) + *next - BATCH;
    for (int p = 0; p < PIPS; p++, row += all) for (int b = 0; b < BATCH; b++) row[b] = batch[b * PIPS + p];
    r->held = 0;
    if (!lost && *next % NEXT == 0) r->tabcols[t] = *next;
    if (*next < all) return 0;
    if (lost) r->lost_ready = 1;
    return 1;
  }
  const int g = *next / NEXT, from = *next % NEXT;           // "lost" is always message 0
  sha_t pre;
  prefix(r, lost ? 0 : slot, lost ? 0 : g / 5, g % 5, 0, &pre);
  for (int b = 0; b < GO_PATTERNS; b++) one_pattern(r, &pre, lost ? 0 : slot, from + b, batch + (*next % BATCH + b) * PIPS);
  *next += GO_PATTERNS;
  r->held = *next % BATCH == 0;
  return 0;
}
void rx_lost(rx_t *r) {
  for (int g = 0; g < LOSTN / NEXT; g++) group(r, 0, 0, g, 0, r->mem.lost, LOSTN, g * NEXT, 0, NEXT);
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
  for (int t = 0; t < SLOTS; t++) { r->tabslot[t] = 0; r->tabcols[t] = 0; }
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
// ---- reading ------------------------------------------------------------------------------------------------------
// While reading, nothing listens, so acc holds how loud every bin was in the last 64 pips: the adding up may fall behind the sound and catch
// up, and can look at any shift.
static uint8_t *history(rx_t *r, int pip) { return (uint8_t *)r->acc + (pip & (PIPS - 1)) * 2 * BINS; }
_Static_assert(sizeof ((rx_t *)0)->acc >= PIPS * 2 * BINS, "64 pips of bins fit in acc");
static int sides(const rx_t *r) { return r->pos ? SIDES : r->known ? SIDES_ANSWER : 1; }
static int side_shift(const rx_t *r, int side) {           // the shift so far first, then either side of it, further and further out
  static const int8_t NEAR[SIDES] = {0, 1, -1}, FAR[SIDES_ANSWER] = {0, 2, -2, 4, -4, 6, -6};
  const int s = r->bshift + (r->pos ? NEAR[side] : r->known ? FAR[side] : 0);
  return s < -LANES ? -LANES : s > LANES - 1 ? LANES - 1 : s;
}
// How much of table t can be used for this slot
static int cols(const rx_t *r, int t, uint32_t slot) { return slot && r->tabslot[t] == slot ? r->tabcols[t] : 0; }
static const uint8_t *table_for(const rx_t *r) {
  if (r->pos || r->known) return r->mem.next;
  if (r->bslot == LOST) return r->mem.lost;
  for (int i = 0; i < SLOTS; i++) if (cols(r, i, r->rslot) >= r->first_n) return r->mem.tab[i];
  return 0;
}
static void row_cancel(rx_t *r) {
  r->job.want = r->job.done; RX_BARRIER();
  while (r->job.busy) {}                                   // a piece takes the other core some microseconds
}
static void finished(rx_t *r) {
  r->reading = r->known = 0; r->best = r->wait = 0; r->pip = 0;
  strcpy(r->kind, "data"); r->ctx[0] = 0;
  r->done = r->finish; r->finish = 0;
}
static void clear_now(rx_t *r) {
  row_cancel(r);
  memset(r->acc, 0, sizeof r->acc);
  finished(r);
}
static void stop_reading(rx_t *r) {
  if (!r->defer) { clear_now(r); return; }
  row_cancel(r);
  r->reading = 1; r->phase = WORK_CLEAR; r->work_i = 0;    // rx_work clears it a piece at a time
}
static void start_reading(rx_t *r, int phase) {
  row_cancel(r);
  r->pos = r->npip = r->row = r->base = r->pip = r->work_i = r->finish = r->side = 0; r->fresh = 1;
  r->phase = phase; r->reading = 1;
}
// Pips that weren't heard, up to this one: they add nothing, so the byte is only harder to read.
static void missed(rx_t *r, int to) {
  if (to - r->row > PIPS) { r->weak++; stop_reading(r); return; }   // a whole byte or more has gone, or the adding up is too far behind
  while (r->npip < to) r->got[r->npip++ & (PIPS - 1)] = 0;
  r->pip = r->npip & (PIPS - 1);
}
static void byte_read(rx_t *r) {
  const int lost = r->bslot == LOST, later = r->pos || r->known, side = later ? r->best_b / NEXT : 0, b = r->best_b - side * NEXT;
  r->last_score = r->mem.sum[r->best_b];
  if (r->fresh || r->last_score - (side ? MARK_FIRST - MARK_NEXT : 0) < (later ? MARK_NEXT : MARK_FIRST)) { r->weak++; stop_reading(r); return; }
  if (later) r->bshift = side_shift(r, side);
  if (!later) {
    if (lost) { r->number = 0; r->attempt = b / NEXT; }
    else { r->number = b / (5 * NEXT); r->attempt = b / NEXT % 5; }
  }
  r->msg[r->pos++] = (b & 511) >> 1;
  if (b & 1) { r->finish = r->pos; r->answer = r->known; stop_reading(r); }
  else if (r->pos == MAXLEN) stop_reading(r);
  else { r->base += PIPS; r->fresh = 1; r->phase = WORK_TABLE; r->work_i = 0; }
}
int rx_work(rx_t *r) {
  if (!r->reading) return 0;
  const int lost = r->bslot == LOST, later = r->pos || r->known;
  const int n = later ? NEXT : lost ? LOSTN : r->first_n, stride = later ? NEXT : lost ? LOSTN : FIRST;
  if (r->phase == WORK_CLEAR) {
    const int part = sizeof r->acc / 16;
    memset((uint8_t *)r->acc + r->work_i * part, 0, part);
    if (++r->work_i == 16) finished(r);
    return 1;
  }
  if (r->phase == WORK_TABLE) {                            // the next byte's patterns, two at a time
    if (!r->work_i) prefix(r, r->rslot, r->number, r->attempt, r->pos, &r->pre);
    columns(r, &r->pre, r->rslot, r->mem.next, NEXT, 0, r->work_i, r->work_i + 2);
    if ((r->work_i += 2) == NEXT) r->phase = WORK_ADD;
    return 1;
  }
  if (r->phase == WORK_PICK) {
    const uint16_t *s = r->mem.sum;
    // The shift so far passes at the usual mark. The others are more chances for luck, so they have to pass the first byte's, which allows
    // for 20 times as many patterns: all six together add less than a third to the odds of a wrong byte.
    int b = r->best_b, i = r->work_i, e = i + 512;
    const int less = i && later ? MARK_FIRST - MARK_NEXT : 0;
    int best = s[b] - (later && b >= NEXT ? less : 0);
    for (; i < e; i++) if (s[i] - less > best) { b = i; best = s[i] - less; }
    r->best_b = b; r->work_i = i;
    if (i == n * sides(r)) byte_read(r);
    return 1;
  }
  if (r->job.want != r->job.done) return 0;                // the last row is still being added up
  while (r->row < r->base + PIPS && r->row < r->npip && !r->got[r->row & (PIPS - 1)]) r->row++;
  if (r->row == r->base + PIPS) { r->phase = WORK_PICK; r->work_i = r->best_b = 0; return 1; }
  if (r->row >= r->npip) return 0;                         // caught up with the sound
  const uint8_t *table = table_for(r);
  if (!table) { r->notable++; stop_reading(r); return 1; } // the table was replaced while reading
  const int shift = side_shift(r, r->side);
  rank_(history(r, r->row) + (shift & 1) * BINS + LANES / 2 + (shift >> 1), SPOTS, r->points);
  r->job.sum = r->mem.sum + r->side * n; r->job.spots = table + (r->row - r->base) * stride; r->job.points = r->points;
  r->job.at = 0; r->job.n = n; r->job.fresh = r->fresh;
  RX_BARRIER();
  r->job.want++;
  if (++r->side == sides(r)) { r->side = 0; r->row++; r->fresh = 0; }
  if (!r->defer) while (r->job.want != r->job.done) rx_row_piece(&r->job);
  return 1;
}
void rx_expect(rx_t *r, int tick, int shift, uint32_t slot, int number, int attempt, const uint8_t *msg, int len) {
  char *p = r->ctx;
  for (int i = 0; i < len; i++) p = hex(p, msg[i]);
  *p++ = '.'; *p = 0;
  strcpy(r->kind, "answer");
  r->known = 1; r->number = number; r->attempt = attempt; r->rslot = slot; r->bslot = 1;
  r->done = 0; r->btick = tick; r->bshift = shift;
  start_reading(r, WORK_TABLE);
  while (r->phase == WORK_TABLE) rx_work(r);               // now, before the answer starts
}

void rx_quarter(rx_t *r, const int16_t (*x)[2]) {
  take(r, x);
  if (r->slow) {
    if (++r->sub < 4) { r->tick--; return; }              // a tick is a whole normal pip
    r->sub = 0;
    slow_spectrum(r);
  }
  if (!r->reading) {
    if (!r->slow) spectrum(r);
    if (r->spectra < (r->slow ? 500 : 2000)) return;                         // let "usual" settle after power-up
    rank_all(r, 0); rank_all(r, 1);
    add_listen(r, r->tick & 3, r->tick >> 2);
    if (r->wait && !--r->wait) {                          // looked a little further for a better fit
      int t = -1;
      if (r->bslot == LOST) { if (r->lost_ready) t = LOST; }
      else for (int i = 0; i < SLOTS; i++) { const int c = cols(r, i, r->slot + r->bslot - 1); if (c) { t = i; r->first_n = c; } }
      if (t < 0) { r->notable++; stop_reading(r); return; }
      if (t == LOST) r->heard_lost++; else r->heard_listen++;
      r->rslot = t == LOST ? 0 : r->slot + r->bslot - 1;
      start_reading(r, WORK_ADD);
      missed(r, (r->tick - r->btick) >> 2);               // none, unless the radio was on a break
    }
    return;
  }
  if (r->tick <= r->btick) { if (!r->slow) spectrum(r); return; }       // an answer not due yet: keep "usual" up to date
  if ((r->tick - r->btick) & 3) return;
  if (!r->slow) spectrum(r);
  if (r->phase == WORK_CLEAR) return;
  const int pip = ((r->tick - r->btick) >> 2) - 1;         // the pip that just ended
  missed(r, pip);
  if (r->phase == WORK_CLEAR || !r->reading) return;
  if (pip - r->row >= PIPS) { r->weak++; stop_reading(r); return; }
  memcpy(history(r, pip), r->loud, 2 * BINS);
  r->got[pip & (PIPS - 1)] = 1; r->npip = pip + 1; r->pip = r->npip & (PIPS - 1);
  if (!r->defer) while (rx_work(r)) {}
}
