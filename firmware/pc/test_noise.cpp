// SPDX-License-Identifier: AGPL-3.0-or-later
// The noise record (noise.h) on the receiver's own numbers: does it read a louder background and bursts right, and not take a LoRat tone for one?
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
extern "C" {
#include "rx.h"
}
#include "../src/noise.h"
static int bad;
static void check(int ok, const char *what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }
static double gauss(void) { const double u = (rand() + 1.0) / (RAND_MAX + 2.0), v = rand() / (RAND_MAX + 1.0); return sqrt(-2 * log(u)) * cos(6.283185307 * v); }
static rx_t r; static Noise z; static uint32_t ms; static double ph; static uint32_t talk; static bool talking;
// secs of noise this loud, a burst 10 dB louder for this share of the quarter pips, and a tone this loud
static void run(double secs, double noise, double share, double tone) {
  for (int n = (int)(secs * 117187.5 / 64); n; n--) {
    const double a = noise * (rand() < share * RAND_MAX ? 3.16 : 1);
    int16_t x[64][2] __attribute__((aligned(16)));
    for (int i = 0; i < 64; i++) { ph += 6.283185307 * 20 / 256; x[i][0] = (int16_t)lrint(a * gauss() + tone * cos(ph)); x[i][1] = (int16_t)lrint(a * gauss() + tone * sin(ph)); }
    take(&r, x); spectrum(&r);
    static int k; if (!(++k & 15)) { ms = (uint32_t)(r.looked * 64 / 117.1875); noiseKeep(z, r, talk, talking, ms); }
  }
}
int main(void) {
  static rx_mem_t mem; static uint8_t key[32];
  static uint8_t room[1 << 22]; static uint16_t sum[65536];
  for (int t = 0; t < SLOTS; t++) mem.tab[t] = room;
  mem.next = mem.lost = mem.batch = room; mem.sum = mem.looks = sum;
  rx_init(&r, &mem, key, 32, "a>b", 1);
  char s[160];
  run(60, 30, 0, 0); const int quiet = z.floor, q = z.burst; snprintf(s, sizeof s, "quiet: background %.1f dB, bursts %d%% (under 2)", quiet / 2.0, q); check(quiet > 20 && quiet < 235 && q < 2, s);
  run(20, 30, 0, 600); snprintf(s, sizeof s, "with a tone 26 dB over the noise: background %.1f, bursts %d%%", z.floor / 2.0, z.burst); check(abs(z.floor - quiet) <= 2 && z.burst < 2, s);
  noiseBox(z); run(30, 30, .1, 0); const uint32_t b = noiseBox(z);
  snprintf(s, sizeof s, "bursts in one quarter pip of ten: %u%%, worst 5 s %u%% (7 to 13)", (unsigned)(b >> 16 & 255), (unsigned)(b >> 24)); check((b >> 16 & 255) >= 7 && (b >> 16 & 255) <= 13, s);
  run(60, 60, 0, 0); snprintf(s, sizeof s, "twice the noise: %+.1f dB (6)", (z.floor - quiet) / 2.0); check(abs(z.floor - quiet - 12) <= 2, s);
  const int was = z.floor; run(1, 60, 0, 0); talking = true; run(1, 600, 0, 0); talking = false; talk++; run(3.5, 600, 0, 0);
  snprintf(s, sizeof s, "20 dB louder while the boards talk: %+.1f dB (0)", (z.floor - was) / 2.0); check(abs(z.floor - was) <= 1, s);
  run(10, 60, 0, 0);
  uint8_t o[22] = {0}; noiseReport(z, o);
  snprintf(s, sizeof s, "report: now %d, lowest %d, highest %d, bursts %d%%, %d minutes, the newest %02x", o[0], o[1], o[2], o[3], o[4], o[5]); check(o[1] < o[2] && o[4] >= 2 && o[4] <= 17 && o[5] >> 4 >= 5, s);
  printf(bad ? "noise: failed\n" : "noise: all ok\n"); return bad != 0;
}
