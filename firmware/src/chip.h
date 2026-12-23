// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <stdint.h>
#define PSRAM_BASE 0x3C800000u
int sha_unit_start(void);         // 1 if the SHA unit gives the same answers as the plain C (then the receiver uses it)
extern uint32_t sha_unit_blocks;
uint8_t *psram_start(int setup);       // the 8 MB of PSRAM, mapped, or 0
extern uint32_t psram_bytes;
int uart0_read(void);
void uart0_write(const char *s, int n);
