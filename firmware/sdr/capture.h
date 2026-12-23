/* Continuous two-core acquisition and link transmission. */
#pragma once

#include <stdint.h>

/*
 * Streams IQ over both link lanes until `seconds` have elapsed (0: until the
 * host sends a byte). Blocks on core 0 and returns 0 or an ESP_FAIL_* code.
 * The link outputs must already be enabled.
 */
unsigned capture_run(unsigned seconds);

/* LoRat: set to end the run at the next unit (cleared by capture_run). */
extern volatile uint32_t capture_stop_wanted;
/* LoRat: ROM_DATA_BYTES of memory to keep the ROM's own data in during a run (PSRAM). */
extern uint32_t *capture_rom_save;

/* Statistics of the last run, indexed by ESP_STAT_*. */
uint32_t capture_stat(unsigned index);
