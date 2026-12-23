// SPDX-License-Identifier: AGPL-3.0-or-later
// On an emulated ESP32-S3: makes LoRat's patterns with the chip's SHA-256 unit, checks them against plain C, and counts the
// instructions the main processor still has to run. See sha.sh and docs/SHA-SPEED.md.
#include "../rx.h"
#include <string.h>
static void out(char c) { *(volatile uint32_t *)0x60000000 = c; }
static void say(const char *s) { while (*s) out(*s++); }
static void dec(uint32_t v) { char b[11]; int i = 10; b[10] = 0; do b[--i] = '0' + v % 10; while (v /= 10); say(b + i); }
static inline uint32_t clock_(void) { uint32_t v; __asm__ volatile("rsr %0, ccount" : "=a"(v)); return v; }
#define REG(a) (*(volatile uint32_t *)(a))
#define SHA 0x6003B000
#define MODE REG(SHA)
#define CONTINUE REG(SHA + 0x14)
#define BUSY REG(SHA + 0x18)
#define H ((volatile uint32_t *)(SHA + 0x40))
#define M ((volatile uint32_t *)(SHA + 0x80))
static uint32_t waits;
static void unit_on(void) { REG(0x600C001C) |= 1 << 2; REG(0x600C0024) &= ~(1 << 2); MODE = 2; }

// 1. A drop-in for sha_block: the rest of the code stays as it is.
static void unit_block(uint32_t *h, const uint8_t *p) {
  const uint32_t *w = (const uint32_t *)p;
  for (int i = 0; i < 8; i++) H[i] = __builtin_bswap32(h[i]);
  for (int i = 0; i < 16; i++) M[i] = w[i];
  CONTINUE = 1;
  while (BUSY) waits++;
  for (int i = 0; i < 8; i++) h[i] = __builtin_bswap32(H[i]);
}
static void block(uint32_t *h, const uint8_t *p, int unit) { if (unit) unit_block(h, p); else sha_block(h, p); }
static void one(const hmac_t *k, const char *m, size_t n, uint8_t *spots, int unit) {      // like pattern() in rx.c
  for (char c = '0'; c < '2'; c++, spots += 32) {
    uint32_t h[8], b[16];
    uint8_t *q = (uint8_t *)b;
    memset(b, 0, 64); memcpy(q, m, n); q[n] = c; q[n + 1] = 0x80; b[15] = __builtin_bswap32((64 + n + 1) * 8);
    memcpy(h, k->in.h, 32); block(h, q, unit);
    memset(b, 0, 64); for (int i = 0; i < 8; i++) b[i] = __builtin_bswap32(h[i]);
    q[32] = 0x80; b[15] = __builtin_bswap32(96 * 8);
    memcpy(h, k->out.h, 32); block(h, q, unit);
    for (int i = 0; i < 8; i++) ((uint32_t *)spots)[i] = __builtin_bswap32(h[i]) & 0x7f7f7f7f;
  }
}
// 2. Made for the unit: everything stays in its byte order, and nothing is copied twice. in, out: the key's halves, already swapped.
static void tight(const uint32_t *in, const uint32_t *outk, uint32_t *b, uint8_t *last, uint32_t *spots) {
  for (int c = 0; c < 2; c++, spots += 8) {
    *last = '0' + c;
    for (int i = 0; i < 8; i++) H[i] = in[i];
    for (int i = 0; i < 16; i++) M[i] = b[i];
    CONTINUE = 1;
    while (BUSY) waits++;
    for (int i = 0; i < 8; i++) M[i] = H[i];
    M[8] = 0x80; for (int i = 9; i < 15; i++) M[i] = 0;
    M[15] = 0x00030000;                                  // 768 bits, in the unit's byte order
    for (int i = 0; i < 8; i++) H[i] = outk[i];
    CONTINUE = 1;
    while (BUSY) waits++;
    for (int i = 0; i < 8; i++) spots[i] = H[i] & 0x7f7f7f7f;
  }
}
#define TIME(name, times, code) do { uint32_t t0 = clock_(); for (int q = 0; q < (times); q++) { code; } uint32_t t = clock_() - t0; \
  say(name); say(" "); dec((uint64_t)t * 25 / (times)); say("\n"); } while (0)
int main(void) {
  static hmac_t k;
  static uint32_t a[16], b[16], in[8], outk[8], text[16];
  hmac_key(&k, (const uint8_t *)"example-key-not-a-real-one", 26);
  for (int i = 0; i < 8; i++) { in[i] = __builtin_bswap32(k.in.h[i]); outk[i] = __builtin_bswap32(k.out.h[i]); }
  unit_on();
  char m[] = "v1/tx>rx/data/0/0/0//00/last|1000|";
  size_t n = sizeof m - 1;
  int bad1 = 0, bad2 = 0;
  uint8_t c[64];
  for (int i = 0; i < 500; i++) {
    m[21] = "0123456789abcdef"[i >> 4 & 15]; m[22] = "0123456789abcdef"[i & 15]; m[14] = '0' + i % 4; m[16] = '0' + i % 5;
    pattern(&k, &k.in, m, n, c);
    one(&k, m, n, (uint8_t *)a, 1); bad1 += memcmp(a, c, 64) != 0;
    memset(text, 0, 64); memcpy(text, m, n); ((uint8_t *)text)[n + 1] = 0x80; text[15] = __builtin_bswap32((64 + n + 1) * 8);
    tight(in, outk, text, (uint8_t *)text + n, b); bad2 += memcmp(b, c, 64) != 0;
  }
  say("differences_dropin "); dec(bad1); say("\ndifferences_tight "); dec(bad2); say("\n");
  TIME("pattern_as_now", 100, pattern(&k, &k.in, m, n, c));
  TIME("pattern_plain_c_trimmed", 100, one(&k, m, n, (uint8_t *)a, 0));
  TIME("pattern_dropin", 500, one(&k, m, n, (uint8_t *)a, 1));
  waits = 0;
  TIME("pattern_tight", 500, tight(in, outk, text, (uint8_t *)text + n, b));
  say("waits "); dec(waits); say("\nEND\n");
  for (;;) ;
}
