// SPDX-License-Identifier: AGPL-3.0-or-later
// On an emulated ESP32-S3: checks the vector versions against plain C, then counts the instructions each part takes. See run.sh.
#include "../rx.h"
#include <string.h>
static void out(char c) { *(volatile uint32_t *)0x60000000 = c; }
static void say(const char *s) { while (*s) out(*s++); }
static void dec(uint32_t v) { char b[11]; int i = 10; b[10] = 0; do b[--i] = '0' + v % 10; while (v /= 10); say(b + i); }
static inline uint32_t clock_(void) { uint32_t v; __asm__ volatile("rsr %0, ccount" : "=a"(v)); return v; }
void p_fft512(int16_t (*)[2], const int16_t (*)[2]);
void p_window(int16_t (*)[2], const int16_t (*)[2], int);
void p_fir15(const int16_t (*)[56], const int16_t (*)[16], int16_t (*)[2]);
void p_turn32(const int16_t (*)[2], int, int16_t (*)[56]);
int p_take(int16_t (*)[2], int16_t (*)[2], const int16_t (*)[2]);
void p_levels(const int16_t *, int16_t *, uint8_t *);
void p_add_rows(uint16_t *, const uint8_t *, const uint16_t *, int);
static rx_t rx ALIGNED;
static uint8_t pats[PIPS];            // not the full table: too big for this memory. The row below stands in for it
static uint8_t row[FIRST];
static uint16_t sums[FIRST];         // the first-byte scores (in PSRAM on the board)
static int16_t hist[2][32], got[32][2], in[64][2];
static int16_t a[512][2] ALIGNED, b[512][2] ALIGNED, w[256][2] ALIGNED;
static uint32_t check, seed = 1;
static uint32_t dice(void) { seed = seed * 1664525 + 1013904223; return seed >> 12; }
static void spin(uint32_t n) { __asm__ volatile("1: addi %0, %0, -1\n nop\n nop\n bnez %0, 1b" : "+a"(n)); }
static void show(const char *name, uint32_t t, uint32_t times) {
  uint64_t n = (uint64_t)t * 25;        // the emulated clock ticks once for every 25 instructions
  say(name); say(" "); dec(n / times); say("\n");
}
#define TIME(name, times, code) do { uint32_t t0 = clock_(); for (int q = 0; q < (times); q++) { code; } show(name, clock_() - t0, times); } while (0)
static void same(const char *name, int bad) { say("differences_in_"); say(name); say(" "); dec(bad); say("\n"); }
int main(void) {
  int bad;
  for (int i = 0; i < 256; i++) { w[i][0] = dice(); w[i][1] = dice(); if (w[i][0] == -32768) w[i][0]++; if (w[i][1] == -32768) w[i][1]++; }
  bad = 0;
  for (int t = 0; t < 20; t++) {
    for (int i = 0; i < 512; i++) { a[i][0] = b[i][0] = (int16_t)dice() >> (t % 4); a[i][1] = b[i][1] = (int16_t)dice() >> (t % 4); }
    v_fft512(a, (const int16_t (*)[2])w); p_fft512(b, (const int16_t (*)[2])w);
    for (int i = 0; i < 512; i++) bad += a[i][0] != b[i][0] || a[i][1] != b[i][1];
  }
  same("fft", bad); bad = 0;
  for (int t = 0; t < 14; t++) {
    for (int i = 0; i < 256; i++) { rx.ring[i][0] = (int16_t)dice() >> t; rx.ring[i][1] = (int16_t)dice() >> t; }
    v_window(a, (const int16_t (*)[2])rx.ring, 1 << t); p_window(b, (const int16_t (*)[2])rx.ring, 1 << t);
    bad += memcmp(a, b, sizeof a) != 0;
  }
  same("window", bad); bad = 0;
  static int16_t x1[2][56] ALIGNED, x2[2][56] ALIGNED, taps[15][16] ALIGNED, o1[15][2], o2[15][2];
  for (int t = 0; t < 100; t++) {
    for (int c = 0; c < 2; c++) for (int i = 0; i < 56; i++) x1[c][i] = (int16_t)dice() >> 2;
    for (int f = 0; f < 15; f++) for (int i = 0; i < 16; i++) taps[f][i] = (int16_t)dice() >> 2;
    v_fir15((const int16_t (*)[56])x1, (const int16_t (*)[16])taps, o1); p_fir15((const int16_t (*)[56])x1, (const int16_t (*)[16])taps, o2);
    bad += memcmp(o1, o2, sizeof o1) != 0;
  }
  same("fir15", bad); bad = 0;
  for (int t = 0; t < 64; t++) {
    int16_t (*x)[2] = a + dice() % 4;
    for (int i = 0; i < 40; i++) { x[i][0] = (int16_t)dice() >> 1; x[i][1] = (int16_t)dice() >> 1; }   // the vector unit never gives -32768, and the filter never gets near it
    v_turn32((const int16_t (*)[2])x, t & 3, x1); p_turn32((const int16_t (*)[2])x, t & 3, x2);
    for (int c = 0; c < 2; c++) bad += memcmp(x1[c] + 16, x2[c] + 16, 64) != 0;
  }
  same("turn32", bad); bad = 0;
  for (int t = 0; t < 64; t++) {
    static int16_t r1[2][64][2] ALIGNED, r2[2][64][2] ALIGNED;
    int16_t (*x)[2] = a + dice() % 8;
    for (int i = 0; i < 64; i++) { x[i][0] = (int16_t)dice() >> t % 17; x[i][1] = (int16_t)dice() >> t % 17; }
    if (t == 5) x[63][1] = -32767;
    bad += v_take(r1[0], r1[1], (const int16_t (*)[2])x) != p_take(r2[0], r2[1], (const int16_t (*)[2])x);
    bad += memcmp(r1, r2, sizeof r1) != 0;
  }
  same("take", bad); bad = 0;
  for (int t = 0; t < 50; t++) {
    static int16_t d[BINS] ALIGNED, u1[BINS] ALIGNED, u2[BINS] ALIGNED;
    static uint8_t l1[BINS] ALIGNED, l2[BINS] ALIGNED;
    for (int i = 0; i < BINS; i++) { d[i] = (int)(dice() % 1500) - 1000; u1[i] = u2[i] = d[i] * 16 + (int)(dice() % 8000 >> t % 13) - (i % 3 ? 2000 >> t % 13 : 0); }
    v_levels(d, u1, l1); p_levels(d, u2, l2);
    bad += (memcmp(u1, u2, sizeof u1) != 0) + (memcmp(l1, l2, sizeof l1) != 0);
  }
  same("levels", bad); bad = 0;
  for (int t = 0; t < 50; t++) {
    static uint16_t p[PIPS][2][LANES] ALIGNED;
    uint8_t s[PIPS];
    int n = 1 + dice() % 64;
    for (int i = 0; i < PIPS; i++) s[i] = dice() & 127;
    for (int h = 0; h < 2; h++) for (int i = 0; i < BINS + 16; i++) rx.worth[h][i] = dice() % 486;
    for (int i = 0; i < PIPS; i++) for (int h = 0; h < 2; h++) for (int l = 0; l < LANES; l++) p[i][h][l] = rx.acc[0][0][i][h][l] = dice() % 30000;
    v_add_rows(rx.acc[0][0][n - 1][0], s, rx.worth[0], n); p_add_rows(p[n - 1][0], s, rx.worth[0], n);
    bad += memcmp(p, rx.acc[0][0], sizeof p) != 0;
  }
  same("add_rows", bad);

  TIME("million", 1, spin(250000));      // checks the clock: should say about 1000000
  for (int i = 0; i < FIRST; i++) row[i] = dice() & 127;
  rx_mem_t mem = {{pats, pats, pats}, pats, pats, sums, 0, 0, 0};   // every table points at the one row: only the timing matters here
  rx_init(&rx, &mem, (const uint8_t *)"example-key-not-a-real-one", 26, "tx>rx", 1000);
  for (int i = 0; i < 64; i++) { in[i][0] = (int)(dice() & 1023) - 512; in[i][1] = (int)(dice() & 1023) - 512; }
  for (int q = 0; q < 8; q++) take(&rx, (const int16_t (*)[2])in);
  TIME("resample_15", 200, check += resample((const int16_t (*)[2])in, 32, got, hist));
  TIME("resample_radio_15", 200, resample_radio((const int16_t (*)[2])in, q & 3, got, hist));
  TIME("take_64", 100, take(&rx, (const int16_t (*)[2])in));
  for (int i = 0; i < SAMP * 2; i++) { rx.ring[i][0] = (int)(dice() & 1023) - 512; rx.ring[i][1] = (int)(dice() & 1023) - 512; }
  TIME("fft512", 50, v_fft512(a, (const int16_t (*)[2])w));
  TIME("spectrum", 200, spectrum(&rx));
  // noise spreads over about 100 levels. The same sound over and over, as above, would make every bin equal and the ranking too easy
  for (int h = 0; h < 2; h++) for (int i = 0; i < BINS; i++) rx.loud[h][i] = 40 + dice() % 60 + dice() % 60;
  TIME("rank_all", 200, rank_all(&rx, q & 1));
  TIME("rank_spots", 200, rank_spots(&rx, q % 32 - 16));
  TIME("add_listen", 64, add_listen(&rx, q & 3, q >> 2));
  TIME("add_first_quarter", 20, add_bytes(sums, row, rx.points, FIRST / 4));
  TIME("add_first", 20, add_bytes(sums, row, rx.points, FIRST));
  TIME("add_next", 200, add_bytes(sums, row, rx.points, NEXT));
  uint8_t s[64];
  sha_t pre = rx.key.in;
  TIME("pattern", 50, pattern(&rx.key, &pre, "v1/tx>rx/data/0/0/0//00/last|1000|", 34, s); check += s[q]);
  for (int i = 0; i < SPOTS; i++) check += rx.points[i];
  say("check "); dec(check); say("\n");
  say("END\n");
  for (;;) ;
}
