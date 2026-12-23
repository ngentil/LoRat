// SPDX-License-Identifier: AGPL-3.0-or-later
// Counts the instructions each part of the receiver takes on an ESP32-S3, in Espressif's emulator. See run.sh.
#include "../rx.h"
#include <string.h>
static void out(char c) { *(volatile uint32_t *)0x60000000 = c; }
static void say(const char *s) { while (*s) out(*s++); }
static void dec(uint32_t v) { char b[11]; int i = 10; b[10] = 0; do b[--i] = '0' + v % 10; while (v /= 10); say(b + i); }
static inline uint32_t clock_(void) { uint32_t v; __asm__ volatile("rsr %0, ccount" : "=a"(v)); return v; }
static rx_t rx;
static uint8_t pats[PIPS];            // not the full table: too big for this memory. The rows below stand in for it
static uint8_t row[FIRST];
static float hist[16][2], got[32][2];
static int16_t in[32][2];
static uint32_t check;
static void spin(uint32_t n) { __asm__ volatile("1: addi %0, %0, -1\n nop\n nop\n bnez %0, 1b" : "+a"(n)); }
static void show(const char *name, uint32_t t, uint32_t times) {
  uint64_t n = (uint64_t)t * 25;        // the emulated clock ticks once for every 25 instructions
  say(name); say(" "); dec(n / times); say("\n");
}
#define TIME(name, times, code) do { uint32_t t0 = clock_(); for (int q = 0; q < (times); q++) { code; } show(name, clock_() - t0, times); } while (0)
int main(void) {
  TIME("million", 1, spin(250000));      // checks that: should say about 1000000
  uint32_t seed = 1;
  for (int i = 0; i < FIRST; i++) { seed = seed * 1664525 + 1013904223; row[i] = seed >> 25; }
  for (int i = 0; i < 32; i++) { in[i][0] = i * 37 % 200 - 100; in[i][1] = i * 53 % 200 - 100; }
  rx_init(&rx, pats, (const uint8_t *)"example-key-not-a-real-one", 26, "tx>rx", 1000);
  for (int i = 0; i < SAMP * 2; i++) { seed = seed * 1664525 + 1013904223; rx.ring[i][0] = (int)(seed >> 20) - 2048; rx.ring[i][1] = (int)(seed << 12 >> 20) - 2048; }
  rx.tick = 3000;
  TIME("resample_15", 200, check += resample(in, 32, got, 0, hist));
  TIME("spectrum", 50, spectrum(&rx, 0));
  TIME("spectrum_half", 50, spectrum(&rx, 1));
  static float f[256][2];
  TIME("fft256", 50, fft256(f));
  TIME("rank", 200, rank_spots(&rx, q % 19 - 9));
  TIME("listen_quarter", 20, add_listen(&rx, q & 3, q >> 2));
  TIME("add_first", 20, add_bytes(rx.sum, row, rx.points, FIRST));
  TIME("add_next", 200, add_bytes(rx.sum, row, rx.points, NEXT));
  uint8_t s[64];
  sha_t pre = rx.key.in;
  TIME("pattern", 50, pattern(&rx.key, &pre, "v1/tx>rx/data/0/0/0//00/last|1000|", 34, s); check += s[q]);
  for (int i = 0; i < SPOTS; i++) check += rx.points[i];
  for (int i = 0; i < FIRST; i += 97) check += rx.sum[i];
  say("check "); dec(check); say("\n");
  say("END\n");
  for (;;) ;
}
