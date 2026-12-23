// SPDX-License-Identifier: AGPL-3.0-or-later
// LoRat receiver, draft: listens for "listen up", then reads bytes. See docs/PROTOCOL.md. Not run on a real radio.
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
    if (have == 64) { sha_block(s->h, s->buf); have = 0; }
  }
}
static void sha_end(sha_t *s, uint8_t *out) {
  size_t have = s->len & 63;
  uint32_t bits = s->len * 8;
  s->buf[have++] = 0x80;
  if (have > 56) { memset(s->buf + have, 0, 64 - have); sha_block(s->h, s->buf); have = 0; }
  memset(s->buf + have, 0, 60 - have);
  for (int i = 0; i < 4; i++) s->buf[60 + i] = bits >> (24 - 8 * i);
  sha_block(s->h, s->buf);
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
static float TW[128][2], HALF[SAMP][2], TAPS[15][16];
static uint8_t REV[256];
static int ready;
static void setup(void) {
  const float pi = 3.14159265f;
  for (int i = 0; i < 128; i++) { TW[i][0] = cosf(2 * pi * i / 256); TW[i][1] = -sinf(2 * pi * i / 256); }
  for (int i = 0; i < SAMP; i++) { HALF[i][0] = cosf(pi * i / SAMP); HALF[i][1] = -sinf(pi * i / SAMP); }
  for (int i = 0; i < 256; i++) { int r = 0; for (int b = 0; b < 8; b++) r |= (i >> b & 1) << (7 - b); REV[i] = r; }
  // 250 kHz to 117.1875 kHz (32 in, 15 out): a windowed low-pass at 58 kHz, 16 taps
  for (int f = 0; f < 15; f++) {
    float sum = 0;
    for (int t = 0; t < 16; t++) {
      float x = t - 7.5f - (f * (32.f / 15) - (int)(f * 32 / 15)) + 0.5f, a = 2 * 0.232f * pi * x, w = 0.54f + 0.46f * cosf(2 * pi * x / 17);
      TAPS[f][t] = (fabsf(x) < 1e-4f ? 1 : sinf(a) / a) * w; sum += TAPS[f][t];
    }
    for (int t = 0; t < 16; t++) TAPS[f][t] /= sum;
  }
  ready = 1;
}
// 32 samples in, 15 out. hist holds the last 16.
int resample(const int16_t (*in)[2], int n, float (*out)[2], int *phase, float (*hist)[2]) {
  (void)phase;
  int made = 0;
  float x[48][2];
  for (; n >= 32; n -= 32, in += 32) {
    memcpy(x, hist, 16 * 8);
    for (int i = 0; i < 32; i++) { x[16 + i][0] = in[i][0]; x[16 + i][1] = in[i][1]; }
    for (int f = 0; f < 15; f++, made++) {
      const float *t = TAPS[f], *p = x[f * 32 / 15 + 1];
      float a = 0, b = 0;
      for (int i = 0; i < 16; i++, p += 2) { a += t[i] * p[0]; b += t[i] * p[1]; }
      out[made][0] = a; out[made][1] = b;
    }
    memcpy(hist, x + 32, 16 * 8);
  }
  return made;
}
void fft256(float (*x)[2]) {   // input already in bit-reversed order
  for (int n = 1; n < 256; n <<= 1) {
    int step = 128 / n;
    for (int j = 0; j < n; j++) {
      const float c = TW[j * step][0], s = TW[j * step][1];
      for (float (*a)[2] = x + j; a < x + 256; a += 2 * n) {
        float (*b)[2] = a + n;
        float r = b[0][0] * c - b[0][1] * s, i = b[0][0] * s + b[0][1] * c;
        b[0][0] = a[0][0] - r; b[0][1] = a[0][1] - i; a[0][0] += r; a[0][1] += i;
      }
    }
  }
}
// How loud every bin is over the last pip, against how loud it usually is. half: bins half way between the spots.
void spectrum(rx_t *r, int half) {
  static float x[256][2];
  float (*in)[2] = r->ring + r->at;
  if (half) for (int i = 0; i < SAMP; i++) {
    float *o = x[REV[i]]; const float a = in[i][0], b = in[i][1], c = HALF[i][0], s = HALF[i][1];
    o[0] = a * c - b * s; o[1] = a * s + b * c;
  } else for (int i = 0; i < SAMP; i++) { float *o = x[REV[i]]; o[0] = in[i][0]; o[1] = in[i][1]; }
  fft256(x);
  for (int i = 0; i < BINS; i++) {
    const float *o = x[(i - BINS / 2) & 255];
    union { float f; int32_t i; } u = {o[0] * o[0] + o[1] * o[1] + 1e-9f};
    int db = (u.i >> 19) - 1500;                     // a rough log2: 16 steps to a doubling. Only the order matters
    int16_t *m = &r->usual[half][i];
    if (r->tick < 8) *m = db << 4;
    int d = db - (*m >> 4);
    *m += d > 0 ? 1 : d < 0 ? -1 : 0;                // creeps towards the middle value
    r->loud[half][i] = d < -127 ? 1 : d > 127 ? 255 : d + 128;
  }
}
// Rank the 128 spots at this shift, and look up what each is worth. Ties count against.
void rank_spots(rx_t *r, int shift) {
  const uint8_t *l = r->loud[shift & 1] + 5 + (shift >> 1);
  static uint16_t many[256];                         // always left at zero
  int top = 0, low = 255;
  for (int i = 0; i < SPOTS; i++) { int v = l[i]; many[v]++; if (v > top) top = v; if (v < low) low = v; }
  const uint16_t *sc = SCORE;
  for (uint16_t *m = many + top, *e = many + low; m >= e; m--) { sc += *m; *m = *sc; }
  for (int i = 0; i < SPOTS; i += 4) {
    uint16_t *p = r->points + i;
    p[0] = many[l[i]]; p[1] = many[l[i + 1]]; p[2] = many[l[i + 2]]; p[3] = many[l[i + 3]];
  }
  for (int i = low; i <= top; i++) many[i] = 0;
}

// ---- listening ----------------------------------------------------------------------------------------------------
void add_listen(rx_t *r, int step, int pip) {
  for (int h = 0; h < SHIFTS; h++) {
    rank_spots(r, h - SHIFTS / 2);
    for (int s = 0; s < SLOTS; s++) {
      uint16_t *a = r->acc[step][s][h];
      const uint8_t *c = r->call[s];
      const uint16_t *pt = r->points;
      int from = pip & 63;                           // a listen-up that began j pips ago is at its j-th pip now
      uint16_t *k_ = a + from;
      for (int n = from + 1; n; n--) *k_-- += pt[*c++];
      k_ = a + 63;
      for (int n = 63 - from; n; n--) *k_-- += pt[*c++];
      int k = (from + 1) & 63, total = a[k];         // this one has had all 64
      a[k] = 0;
      if (total >= MARK_LISTEN && total > r->best) { r->best = total; r->bslot = s; r->bshift = h - SHIFTS / 2; r->btick = r->tick; if (!r->wait) r->wait = 4; }
    }
  }
}
// ---- bytes --------------------------------------------------------------------------------------------------------
void add_bytes(uint16_t *sum, const uint8_t *row, const uint16_t *points, int n) {
  for (int i = 0; i < n; i += 4) {
    sum[i] += points[row[i]]; sum[i + 1] += points[row[i + 1]]; sum[i + 2] += points[row[i + 2]]; sum[i + 3] += points[row[i + 3]];
  }
}
static char *upto(rx_t *r, char *p, int number, int attempt, int pos) {
  p = put(p, "v1/"); p = put(p, r->names); p = put(p, "/data/"); p = num(p, number); *p++ = '/'; p = num(p, attempt); *p++ = '/'; p = num(p, pos); *p++ = '/';
  for (int i = 0; i < pos; i++) p = hex(p, r->msg[i]);
  *p++ = '/';
  return p;
}
static void group(rx_t *r, uint32_t slot, int number, int attempt, int pos, int at, int from, int to) {
  char m[200], e[40];
  uint8_t s[PIPS];
  sha_t pre = r->key.in;
  sha_add(&pre, m, upto(r, m, number, attempt, pos) - m);
  for (int b = from; b < to; b++) {
    char *p = put(hex(e, b >> 1), b & 1 ? "/last|" : "/more|");
    p = num(p, slot); *p++ = '|';
    pattern(&r->key, &pre, e, p - e, s);
    for (int i = 0; i < PIPS; i++) r->pats[i * FIRST + at + b] = s[i];
  }
}
void rx_first(rx_t *r, uint32_t slot, int from, int to) {
  for (int g = from; g < to; g++) group(r, slot, g / 5, g % 5, 0, g * NEXT, 0, NEXT);
}
void rx_next(rx_t *r, uint32_t slot) { group(r, slot, r->number, r->attempt, r->pos, 0, 0, NEXT); }

static int pick(const uint16_t *s, int n) { int b = 0; for (int i = 1; i < n; i++) if (s[i] > s[b]) b = i; return b; }

void rx_init(rx_t *r, uint8_t *pats, const uint8_t *key, size_t n, const char *names, uint32_t slot) {
  if (!ready) setup();
  memset(r, 0, sizeof *r);
  r->pats = pats; r->slot = slot; strncpy(r->names, names, sizeof r->names - 1);
  hmac_key(&r->key, key, n);
  for (int s = 0; s < SLOTS; s++) {
    char m[60]; char *p = put(put(put(m, "v1/"), names), "/listen up|");
    p = num(p, slot + s - 1); *p++ = '|';
    pattern(&r->key, &r->key.in, m, p - m, r->call[s]);
  }
}

void rx_quarter(rx_t *r, const float (*x)[2]) {
  memcpy(r->ring + r->at, x, 64 * 8); memcpy(r->ring + r->at + SAMP, x, 64 * 8);
  r->at = (r->at + 64) & (SAMP - 1);
  r->tick++;
  if (!r->reading) {
    if (r->coarse && r->tick & 1) return;
    spectrum(r, 0); spectrum(r, 1);
    if (r->tick < 2000) return;                           // let "usual" settle after power-up
    add_listen(r, r->tick & 3, r->tick >> 2);
    if (r->wait && !--r->wait) {                          // looked a little further for a better fit
      r->heard_listen++; r->reading = 1; r->pos = r->pip = 0;
      memset(r->sum, 0, sizeof r->sum);
    }
    return;
  }
  if ((r->tick - r->btick) & 3) return;
  int half = r->bshift & 1;
  spectrum(r, half);
  rank_spots(r, r->bshift);
  int n = r->pos ? NEXT : FIRST;
  add_bytes(r->sum, r->pats + r->pip * FIRST, r->points, n);
  if (++r->pip < PIPS) return;
  int b = pick(r->sum, n);
  if (r->sum[b] < (r->pos ? MARK_NEXT : MARK_FIRST)) { r->weak++; r->reading = 0; }
  else {
    if (!r->pos) { r->number = b / (5 * NEXT); r->attempt = b / NEXT % 5; }
    r->msg[r->pos++] = (b & 511) >> 1;
    if (b & 1) { r->done = r->pos; r->reading = 0; }
    else if (r->pos == MAXLEN) r->reading = 0;
    else rx_next(r, r->slot + r->bslot - 1);
  }
  r->pip = 0; memset(r->sum, 0, sizeof r->sum);
  if (!r->reading) { r->best = r->wait = 0; memset(r->acc, 0, sizeof r->acc); }
}
