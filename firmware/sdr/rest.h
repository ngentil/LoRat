// SPDX-License-Identifier: AGPL-3.0-or-later
// LoRat: a core with nothing to do sleeps for a moment instead of going round in circles. Its clock stops, so it makes less heat, and
// it leaves the memory to the other core. The core's own timer wakes it (level 3, the one interrupt this firmware uses: vectors.S).
#pragma once
#include "platform.h"

extern volatile uint32_t rest_ok;       /* 0: never sleep. main.c sets it once a test sleep has worked */
extern uint32_t rest_cycles[2];         /* how long each core has slept, in sixteens of a cycle's count, for the stats */

/* Sleeps for about this many cycles. Always inline: each core runs it from its own memory. */
static inline __attribute__((always_inline)) void rest(unsigned core, uint32_t cycles)
{
    if (!rest_ok || cycles < 1200u)     /* 5 us: not worth it */
        return;
    uint32_t start = cpu_cycles(), at = start + cycles, tmp = 1u << 15;
    /* If the time has already gone by when the timer is set, it wouldn't go off until the count came round again, 18 seconds later: don't sleep */
    __asm__ volatile("wsr %0, ccompare1\n"
                     "wsr %1, intenable\n"
                     "rsync\n"
                     "rsr %1, ccount\n"
                     "sub %1, %1, %2\n"
                     "bgeu %1, %3, 1f\n"
                     "waiti 2\n"
                     "1: rsil %1, 15\n"
                     : "+a"(at), "+a"(tmp)
                     : "a"(start), "a"(cycles)
                     : "memory");
    rest_cycles[core] += (cpu_cycles() - start) >> 4;
}
