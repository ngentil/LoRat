// How noisy it is around this board, for finding out why messages go missing. Part of lorat.cpp. It only counts what the receiver has worked
// out anyway, and nothing here changes what it hears. Kept in PSRAM, in the reports.
// Background: how loud the spots usually are, on average, in half dB on a scale of its own. Turning up the gain moves it too, so compare a board only
// with itself. Bursts: the share of quarter pips where the whole band was 3 dB or more over that, as Wi-Fi or a microwave oven does.
#pragma once
#include <stdint.h>
#include <string.h>
#include "rx.h"

#define NOISE_MS 5000u
#define NOISE_MINS 18
struct Noise {
  uint32_t next, looks, bursts, talk; bool talking;
  uint8_t floor, burst;                 // the last 5 s: half dB, and percent
  uint32_t box_n, box_floor, box_burst; uint8_t box_top, box_worst;                  // since the last page of the black box
  uint32_t rep_n, rep_burst; uint8_t low, high, worst;                               // since the last report
  uint8_t min_n, min_floor, min_burst, mins; uint8_t mfloor[NOISE_MINS], mburst[NOISE_MINS];   // each minute's worst, the newest first
};
static inline uint8_t noise8(long v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }
// talk: a count that moves with every message sent, read or missed. talking: one is out, awaited or being read. A peer close by lifts the whole band
// while it sends, so 5 s with any of that in them aren't counted
static void noiseKeep(Noise &z, const rx_t &r, uint32_t talk, bool talking, uint32_t now) {
  z.talking |= talking;
  if (z.next && (int32_t)(now - z.next) < 0) return;
  const uint32_t looks = r.looked - z.looks, bursts = r.bursts - z.bursts;
  const bool skip = !z.next || z.talking || talk != z.talk;
  z.talk = talk; z.talking = talking;
  z.next = (now + NOISE_MS) | 1; z.looks = r.looked; z.bursts = r.bursts;
  if (skip || r.spectra < 2000 || looks < 200) return;                              // not settled, or hardly listening
  long sum = 0; for (int i = 0; i < BINS; i++) sum += r.usual[0][i];
  z.floor = noise8(168 + (sum / BINS - 16000) * 6 / 256);                            // 16 x 16 steps to 3 dB
  z.burst = (uint8_t)(100 * bursts / looks);
  z.box_n++; z.box_floor += z.floor; z.box_burst += z.burst;
  if (z.floor > z.box_top) z.box_top = z.floor;
  if (z.burst > z.box_worst) z.box_worst = z.burst;
  if (!z.rep_n || z.floor < z.low) z.low = z.floor;
  if (!z.rep_n || z.floor > z.high) z.high = z.floor;
  if (!z.rep_n || z.burst > z.worst) z.worst = z.burst;
  z.rep_n++; z.rep_burst += z.burst;
  if (z.floor > z.min_floor) z.min_floor = z.floor;
  if (z.burst > z.min_burst) z.min_burst = z.burst;
  if (++z.min_n < 60000 / NOISE_MS) return;
  memmove(z.mfloor + 1, z.mfloor, NOISE_MINS - 1); memmove(z.mburst + 1, z.mburst, NOISE_MINS - 1);
  z.mfloor[0] = z.min_floor; z.mburst[0] = z.min_burst;
  if (z.mins < NOISE_MINS) z.mins++;
  z.min_n = z.min_floor = z.min_burst = 0;
}
// 4 bytes for a page of the black box: background on average and at its highest, bursts on average and at their worst. 0: not known
static uint32_t noiseBox(Noise &z) {
  const uint32_t v = z.box_n ? z.box_floor / z.box_n | (uint32_t)z.box_top << 8 | (z.box_burst / z.box_n) << 16 | (uint32_t)z.box_worst << 24 : 0;
  z.box_n = z.box_floor = z.box_burst = 0; z.box_top = z.box_worst = 0;
  return v;
}
// 22 bytes for a report: background now, lowest and highest, bursts on average, how many minutes follow, then a byte for each, the newest first:
// how far the background was above its lowest, in dB up to 15 (top half), and the worst 5 s of bursts, in 4% steps up to 60 (bottom half)
static void noiseReport(Noise &z, uint8_t *o) {
  o[0] = z.floor; o[1] = z.low; o[2] = z.high; o[3] = noise8(z.rep_n ? (long)(z.rep_burst / z.rep_n) : 0);
  const int n = z.mins > 17 ? 17 : z.mins;
  o[4] = (uint8_t)n;
  for (int i = 0; i < n; i++) {
    const int up = z.mfloor[i] > z.low ? (z.mfloor[i] - z.low) / 2 : 0, b = z.mburst[i] / 4;
    o[5 + i] = (uint8_t)((up > 15 ? 15 : up) << 4 | (b > 15 ? 15 : b));
  }
  z.rep_n = z.rep_burst = 0;
}
