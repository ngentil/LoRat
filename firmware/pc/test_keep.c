// SPDX-License-Identifier: AGPL-3.0-or-later
// keep.h: the board's time stays right, whatever the chip's timer does. A made-up timer and cycle counter, no chip.
#include <stdio.h>
#include "keep.h"
static int fails;
static void check(int ok, const char *what) { printf("%s: %s\n", ok ? "pass" : "FAIL", what); fails += !ok; }
int main(void) {
  keep_t k = {0};
  uint64_t real = 0, before = 0, worst = 0, shift = 0, sized = 0;   // in ticks. shift: how far the timer is from the real time
  int back = 0, same = 1;
  for (int i = 0; i < 4000000; i++) {
    real += i % 1000 ? 1 + i * 7919ull % 5000 : 16000000;     // now and then a whole second goes by between readings
    if (i % 500000 == 499) real += 20 * 16000000ull;          // and sometimes 20 s, longer than the cycle counter takes to wrap
    if (i == 1000000) shift = 5 - real;                       // back to zero, twice, 0.16 s apart
    if (i == 1000900) shift = 0 - real;
    if (i == 2000000) shift += 2110 * 16000000ull;            // forwards 35 minutes
    if (i == 3000000) shift -= 823 * 16000000ull;             // back 14 minutes
    uint64_t t = keep_time(&k, real + shift, (uint32_t)(real * KEEP_CYCLES_PER_TICK));
    if (i < 1000000 && t != real) same = 0;
    if (i == 2000000) sized = k.jump_ticks;
    back += t < before; before = t;
    uint64_t off = t > real ? t - real : real - t;
    if (off > worst) worst = off;
  }
  check(same, "untouched while the timer behaves, with gaps of 20 s");
  check(!back, "never goes back");
  check(worst <= 4, "within 4 ticks (0.25 us) of the real time after four jumps");
  check(k.jumps == 4, "all four counted, and nothing else");
  check(sized / 16000000 == 2110 || sized / 16000000 == 2109, "the size of the jump forwards");
  check(k.jump_ticks / 16000000 == -823, "the size of the jump back");
  check(real > 1ull << 33, "past the timer's 32-bit rollover");
  return fails != 0;
}
