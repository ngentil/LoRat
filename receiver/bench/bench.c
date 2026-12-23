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
void p_resample(int16_t (*)[2], int16_t *, const int16_t (*)[2], const int16_t *, const uint8_t *);
int p_take(int16_t (*)[2], const int16_t (*)[2]);
int p_sum_rows(int16_t *, const uint8_t *, const uint8_t *, int, const uint8_t *, const uint8_t *, int);
void p_levels(int16_t *, const uint16_t *, const int16_t (*)[2], int);
void p_against(uint8_t *, int16_t *, const int16_t *, int, int);
void p_rank(uint8_t *, const uint8_t *, int, const uint8_t *);
void p_early(uint16_t *, const uint8_t *, const uint8_t (*)[SPOTS], int);
int p_late(const uint8_t *, const uint8_t (*)[SPOTS]);
static rx_t rx ALIGNED;
static uint8_t some[NEXT * PIPS], old[OLDSIZE] ALIGNED;   // a piece of the first-byte table: the whole one is too big for this memory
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
  for (int t = 0; t < 100; t++) {
    static int16_t x1[112] ALIGNED, x2[112] ALIGNED, taps[15][16] ALIGNED, o1[15][2], o2[15][2];
    static uint8_t at[15];
    const int16_t (*from)[2] = (const int16_t (*)[2])rx.ring + dice() % 5;        // any start a sample can have
    for (int i = 0; i < SAMP; i++) { rx.ring[i][0] = (int16_t)dice() >> t % 9; rx.ring[i][1] = (int16_t)dice() >> t % 9; }
    for (int i = 0; i < 112; i++) x1[i] = x2[i] = (int16_t)dice() >> 2;
    for (int f = 0; f < 15; f++) { at[f] = (f * 32 / 15 + 1) * 2; for (int i = 0; i < 16; i++) taps[f][i] = (int16_t)dice() >> 3; }
    v_resample(o1, x1, from, taps[0], at); p_resample(o2, x2, from, taps[0], at);
    bad += memcmp(o1, o2, sizeof o1) != 0 || memcmp(x1 + 16, x2 + 16, 64) != 0 || memcmp(x1 + 72, x2 + 72, 64) != 0;
  }
  same("resample", bad); bad = 0;
  for (int t = 0; t < 60; t++) {
    const int16_t (*from)[2] = (const int16_t (*)[2])rx.ring + dice() % 5;
    for (int i = 0; i < 80; i++) { rx.ring[i][0] = (int16_t)dice() >> t % 16; rx.ring[i][1] = (int16_t)dice() >> t % 16; }
    memset(a, 1, sizeof a); memset(b, 1, sizeof b);
    bad += v_take(a, from) != p_take(b, from) || memcmp(a, b, sizeof a) != 0;
  }
  same("take", bad); bad = 0;
  for (int t = 0; t < 200; t++) {
    static int16_t p[SHIFTS] ALIGNED, q[SHIFTS] ALIGNED;
    uint8_t s[PIPS], *base = rx.worth[t & 3][0][0];
    int n = 1 + dice() % RECENT, at = dice() % RECENT, mark = dice() % 700;
    for (int i = 0; i < PIPS; i++) s[i] = dice() & 127;
    for (int i = 0; i < RECENT * 2 * BINS; i++) base[i] = dice() % 31;
    for (int i = 0; i < SHIFTS; i++) p[i] = q[i] = dice() % 1000;
    int x = v_sum_rows(p, base + at * 2 * BINS, s, n, base, base + RECENT * 2 * BINS, mark);
    int y = p_sum_rows(q, base + at * 2 * BINS, s, n, base, base + RECENT * 2 * BINS, mark);
    bad += memcmp(p, q, sizeof p) != 0 || !x != !y;
  }
  same("sum_rows", bad); bad = 0;
  for (int t = 0; t < 60; t++) {
    static int16_t d1[BINS] ALIGNED, d2[BINS] ALIGNED, u1[BINS] ALIGNED, u2[BINS] ALIGNED;
    static uint8_t l1[BINS] ALIGNED, l2[BINS] ALIGNED, w1[BINS], w2[BINS], sc[BINS + 1];
    static uint16_t at[BINS];
    for (int i = 0; i < 512; i++) { a[i][0] = (int16_t)dice() >> dice() % 15; a[i][1] = (int16_t)dice() >> dice() % 15; }
    a[t][0] = a[t][1] = 0; a[t + 1][0] = a[t + 1][1] = -32767;
    for (int i = 0; i < BINS; i++) { at[i] = dice() % 512 * 4; u1[i] = u2[i] = (dice() % 1600 + 200) * 16 + dice() % 16; }
    for (int i = 0; i <= BINS; i++) sc[i] = dice() % 243;
    int less = 1000 + 32 * (t % 15), n = t & 1 ? BINS : SPOTS;
    v_levels(d1, at, (const int16_t (*)[2])a, BINS); p_levels(d2, at, (const int16_t (*)[2])a, BINS);
    v_against(l1, u1, d1, BINS, less); p_against(l2, u2, d2, BINS, less);
    for (int k = 0; k < 2; k++) { v_rank(w1, l1 + 3 * !(t & 1), n, sc); p_rank(w2, l2 + 3 * !(t & 1), n, sc); }   // twice: it must leave its counts at zero
    bad += memcmp(d1, d2, sizeof d1) != 0 || memcmp(l1, l2, sizeof l1) != 0 || memcmp(u1, u2, sizeof u1) != 0 || memcmp(w1, w2, n) != 0;
  }
  same("loudness", bad); bad = 0;
  for (unsigned i = 0; i < sizeof some; i++) some[i] = dice() & 127;
  for (int i = 0; i < 2 * PIPS; i++) for (int k = 0; k < SPOTS; k++) rx.points[i][k] = dice() % 243;
  for (int t = 0; t < 8; t++) {
    static uint16_t e1[64], e2[64];
    const uint8_t (*pt)[SPOTS] = (const uint8_t (*)[SPOTS])rx.points + (t & 1) * PIPS;
    v_early(e1, some + t * 64 * PIPS, pt, 64); p_early(e2, some + t * 64 * PIPS, pt, 64);
    bad += memcmp(e1, e2, sizeof e1) != 0;
    for (int i = 0; i < 64; i++) bad += v_late(some + i * PIPS, pt) != p_late(some + i * PIPS, pt);
  }
  same("patterns", bad);

  TIME("million", 1, spin(250000));      // checks the clock: should say about 1000000
  for (unsigned i = 0; i < sizeof some; i++) some[i] = dice() & 127;
  rx_mem_t mem = {{some, some, some}, some, some, old};
  rx_init(&rx, &mem, (const uint8_t *)"example-key-not-a-real-one", 26, "tx>rx", 1000);
  for (int i = 0; i < 64; i++) { in[i][0] = (int)(dice() & 1023) - 512; in[i][1] = (int)(dice() & 1023) - 512; }
  for (int q = 0; q < 8; q++) take(&rx, (const int16_t (*)[2])in);
  TIME("resample_15", 200, check += resample((const int16_t (*)[2])in, 32, got, hist));
  TIME("take_64", 100, take(&rx, (const int16_t (*)[2])in));
  for (int i = 0; i < SAMP * 2; i++) { rx.ring[i][0] = (int)(dice() & 1023) - 512; rx.ring[i][1] = (int)(dice() & 1023) - 512; }
  TIME("fft512", 50, v_fft512(a, (const int16_t (*)[2])w));
  TIME("spectrum", 200, spectrum(&rx));
  // a different sound each time, so the levels and places are spread out as real noise is
  // the emulator's clock sometimes skips a million ticks in one go. No piece here can take that long, so such a reading is left out and counted
  uint32_t t_loud = 0, t_read = 0, t_hear = 0, skips = 0, heard = 0;
  static uint8_t worth[BINS];
  for (int q = 0; q < 300; q++) {
    for (int i = 0; i < 64; i++) { in[i][0] = (int)(dice() & 1023) + (int)(dice() & 1023) - 1024; in[i][1] = (int)(dice() & 1023) + (int)(dice() & 1023) - 1024; }
    take(&rx, (const int16_t (*)[2])in);
    spectrum(&rx);
    uint32_t t0 = clock_(); loud(&rx, q & 1, 0, BINS, some, worth); t_loud += clock_() - t0;
    t0 = clock_(); loud(&rx, q & 1, 5, SPOTS, some, worth); t_read += clock_() - t0;
    if (q >= 40) { rx.tick += 2000; hear_quarter(&rx); rx.tick -= 2000; }
  }
  show("loud_144", t_loud, 300); show("loud_128", t_read, 300);
  rx.since = 1000;
  for (int q = 0; q < 200; q++) {
    for (int i = 0; i < 64; i++) { in[i][0] = (int)(dice() & 1023) + (int)(dice() & 1023) - 1024; in[i][1] = (int)(dice() & 1023) + (int)(dice() & 1023) - 1024; }
    take(&rx, (const int16_t (*)[2])in);
    spectrum(&rx);
    uint32_t t0 = clock_(); hear_quarter(&rx); t0 = clock_() - t0;
    if (t0 > 100000) skips++; else { t_hear += t0; heard++; }
  }
  show("hear_quarter", t_hear, heard); say("clock_skips "); dec(skips); say("\n");
  { static int16_t tt[SHIFTS] ALIGNED; TIME("sum_40_rows", 200, check += v_sum_rows(tt, rx.worth[0][0][0], rx.call[0], RECENT, rx.worth[0][0][0], rx.worth[1][0][0], 30000)); }
  { static int16_t tt[SHIFTS] ALIGNED; TIME("memset64", 200, memset(tt, q, 64)); TIME("memcpy288", 200, memcpy(old + q % 8 * 288, rx.worth[0][0][0], 288)); }
  for (int i = 0; i < 2 * PIPS; i++) for (int k = 0; k < SPOTS; k++) rx.points[i][k] = dice() % 243;
  { static uint16_t e[64]; TIME("early_64", 100, v_early(e, some, (const uint8_t (*)[SPOTS])rx.points, 64); check += e[q % 64]); }
  TIME("late_64", 100, for (int c = 0; c < 64; c++) check += v_late(some + c * PIPS, (const uint8_t (*)[SPOTS])rx.points));
  uint8_t s[64];
  sha_t pre = rx.key.in;
  TIME("pattern", 50, pattern(&rx.key, &pre, "v1/tx>rx/data/0/0/0//00/last|1000|", 34, s); check += s[q]);
  for (int i = 0; i < SPOTS; i++) check += worth[i];
  say("check "); dec(check); say("\n");
  say("END\n");
  for (;;) ;
}
