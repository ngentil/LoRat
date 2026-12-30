// SPDX-License-Identifier: AGPL-3.0-or-later
// The board logic (lorat.cpp), as main.c and the PC tests call it.
#pragma once
#include "air.h"

#define LORAT_WORK 49152                // bytes, lined up to 4: for reading JSON, then the chat, then the reports
#define LORAT_OTA 2375680                // and after that, for updates over LoRat (ota.h)
void lorat_init(const rx_mem_t *mem, void *work);   // work: LORAT_WORK + LORAT_OTA bytes in PSRAM, or 0 without any.   // mem: the first-byte tables in PSRAM (0 if there's none)
void lorat_loop(void);                  // between the radio's runs
void lorat_serial_byte(int c);          // a byte from the app
int lorat_line_waiting(void);
air_t *lorat_air(void);                 // 0 while the radio can't be used
int lorat_tx_dbm(void);
int lorat_tx_boost(void);         // steps past the maker's setting for its tone, 0 unless turned on
