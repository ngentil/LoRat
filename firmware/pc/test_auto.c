// SPDX-License-Identifier: AGPL-3.0-or-later
// Automatic power and gain (src/auto.c) on a simulated link, for hours at a time. The link is a simple made-up model, not a measured radio: it
// shows whether the rules settle and stay safe, not what the right numbers are. Usage: test_auto [any argument: print every change]
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "auto.h"

static uint32_t rs;
static double uni(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs / 4294967296.; }
static double gauss(void) { double s = 0; for (int i = 0; i < 12; i++) s += uni(); return s - 6; }

typedef struct { const char *what; double loss, swing, minutes; int dbm, gain; double best; } link_t;
// Noise from the air, noise the receiver adds that more gain gets over, and a ceiling that a strong signal hits.
static double snr_at(double dbm, double loss, int gain) {
  const double in = dbm - loss, noise = 10 * log10(pow(10, -11.8) + pow(10, (-62. - gain) / 10));
  const double over = in + gain - 30;                        // past this the receiver squashes everything
  return in - noise - (over > 0 ? over * 4.5 : 0);
}
static int score(double snr) { double s = 3.2 * snr + 6 * gauss(); return s < 0 ? 0 : s > 128 ? 128 : (int)s; }
static int level(double dbm, double loss, int gain) { double l = dbm - loss + gain - 60; return l > -20 ? -20 : (int)l; }
typedef struct { double up, power; int changes, over, worst_hour; int dbm[2], gain[2]; } out_t;

static out_t run(const link_t *k, int mode, double hours, uint32_t seed, int slow, int show) {
  rs = seed * 2654435761u | 1;
  auto_t a[2]; memset(a, 0, sizeof a);
  for (int i = 0; i < 2; i++) { auto_defaults(&a[i].set, slow); auto_start(&a[i], mode, k->dbm, k->gain, 0); }
  out_t o; memset(&o, 0, sizeof o);
  const double need = slow ? 0 : 5;                          // dB, for a message to get through half the time
  int locked = 0, hour = 0; long up = 0, n = 0; double good = 0, next = 20;
  uint32_t shown[2] = {0, 0};
  for (uint32_t t = 0; t < hours * 3600; t++, n++) {
    if (t % 3600 == 0) hour = 0;
    const double loss = k->loss + (k->swing ? k->swing * sin(2 * M_PI * t / (k->minutes * 60)) : 0);
    int d[2], g[2];
    for (int i = 0; i < 2; i++) { d[i] = mode == AUTO_ON ? a[i].dbm : k->dbm; g[i] = mode == AUTO_ON ? a[i].gain : k->gain; o.over += d[i] > k->dbm; }
    const double there = snr_at(d[0], loss, g[1]), back = snr_at(d[1], loss, g[0]);      // 0 to 1, and 1 to 0
    const double both = 1 / (1 + exp(need - there)) / (1 + exp(need - back));
    if (!locked) {                                           // it takes a while of both hearing each other
      if (t % 10 == 0) good = uni() < both ? good + 1 : 0;
      if (good >= 4) { locked = 1; next = t + 20; good = 0; }
    } else if (t >= next) {                                  // a check-in, up to five tries
      int tries = 1; while (tries <= 5 && uni() > both) tries++;
      next = t + (slow ? 20 + 10 * uni() : 10 + 5 * uni());
      if (tries > 5) locked = 0;
      else {
        const int s1 = score(there), s0 = score(back);
        auto_reading(&a[0], t * 1000, s0, level(d[1], loss, g[0]), s1, tries);
        auto_reading(&a[1], t * 1000, s1, level(d[0], loss, g[1]), s0, tries);
      }
    }
    for (int i = 0; i < 2; i++) if (auto_poll(&a[i], t * 1000, locked) && mode == AUTO_ON) { o.changes++; if (++hour > o.worst_hour && t >= 3600) o.worst_hour = hour; }
    for (int i = 0; i < 2 && show; i++) for (; shown[i] < a[i].logged; shown[i]++) {
      const auto_log_t *l = &a[i].log[shown[i] % AUTO_LOG];
      printf("  %6u s board %d why %d: %d dBm gain %d (here %d, there %d)\n", t, i, l->why, l->dbm, l->gain, l->rx, l->tx);
    }
    up += locked; o.power += d[0] + d[1];
  }
  o.up = 100. * up / n; o.power /= 2. * n;
  for (int i = 0; i < 2; i++) { o.dbm[i] = a[i].dbm; o.gain[i] = a[i].gain; }
  return o;
}

int main(int argc, char **argv) {
  // loss in dB, how far it swings either way and over how many minutes, the user's power and gain, and the least time locked it has to manage
  static const link_t L[] = {
    {"same room, gain right", 50, 0, 0, 20, 40, 99},
    {"same room, gain far too high", 40, 0, 0, 20, 76, 95},
    {"next room", 85, 0, 0, 20, 60, 99},
    {"far, gain far too low", 121, 0, 0, 20, 35, 85},
    {"far", 119, 0, 0, 20, 60, 90},
    {"someone walking about", 100, 15, 7, 20, 60, 97},
    {"slow swing over the day", 95, 20, 240, 20, 60, 97},
    {"low power asked for", 80, 0, 0, 4, 60, 99},
  };
  int bad = 0;
  (void)argv;
  for (int slow = 0; slow < 2; slow++)
    for (unsigned i = 0; i < sizeof L / sizeof L[0]; i++) {
      double fixed = 0, up = 0, power = 0, low = 100; int busy = 0, over = 0; out_t o = {0};
      for (uint32_t seed = 1; seed <= 10; seed++) {
        fixed += run(&L[i], AUTO_OFF, 12, seed, slow, 0).up / 10;
        o = run(&L[i], AUTO_ON, 12, seed, slow, argc > 1 && seed == 1);
        up += o.up / 10; power += o.power / 10; low = o.up < low ? o.up : low; busy = o.worst_hour > busy ? o.worst_hour : busy; over += o.over;
      }
      const int ok = !over && busy <= 40 && low >= L[i].best;
      bad += !ok;
      printf("%s %s, %-30s locked %5.1f%% of the time with fixed settings, %5.1f%% automatic (worst run %.1f). Power %4.1f of %d dBm, ends at gain %d and %d, %d changes in its busiest hour\n",
             ok ? "ok  " : "FAIL", slow ? "slow  " : "normal", L[i].what, fixed, up, low, power, L[i].dbm, o.gain[0], o.gain[1], busy);
    }
  // watching changes nothing, and still says what it would do
  auto_t w; memset(&w, 0, sizeof w); auto_defaults(&w.set, 0); auto_start(&w, AUTO_WATCH, 20, 60, 0);
  for (uint32_t t = 0; t < 7200; t += 12) { auto_poll(&w, t * 1000, 1); auto_reading(&w, t * 1000, 100, -70, 100, 1); if (w.dbm != 20 || w.gain != 60) { bad++; break; } }
  if (w.logged < 3) bad++;
  printf("watching: %s\n", w.logged < 3 || w.dbm != 20 ? "FAIL" : "ok");
  auto_set_t s; auto_defaults(&s, 0); if (auto_check(&s)) bad++; s.high = s.low; if (!auto_check(&s)) bad++;
  printf(bad ? "automatic power and gain: FAILED\n" : "automatic power and gain: passed\n");
  return bad != 0;
}
