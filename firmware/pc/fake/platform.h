// SPDX-License-Identifier: AGPL-3.0-or-later
// For test_feed.c: the parts of sdr/platform.h that feed.c uses, with a clock the test moves.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define CORE1_CODE __attribute__((noinline))
extern uint32_t fake_cycles;
static inline void memory_barrier(void) { __asm__ volatile("" ::: "memory"); }
static inline uint32_t cpu_cycles(void) { return fake_cycles; }
