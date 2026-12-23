// SPDX-License-Identifier: AGPL-3.0-or-later
// Before anything runs from flash. This file runs from RAM: startup.S calls it first.
//
// ESP-IDF's own start-up sets the size of both caches and empties them, from RAM, before it runs any code from flash
// (cache_init() in cpu_start.c). esp32-sdr-trx had no need to, since it runs from RAM only. LoRat keeps code in flash, so it does the
// same. Then it reads some of that code the way the CPU will, and compares it with what the flash chip holds.
#include "board.h"
#include "chip.h"
#include "platform.h"
#include "esp32s3/rom/cache.h"
#include "esp32s3/rom/spi_flash.h"
#include "soc/extmem_reg.h"
#include "soc/rtc_cntl_reg.h"
#include "soc/sensitive_reg.h"

#define EARLY __attribute__((section(".early_text"), noinline))
#define MMU_ENTRY(n) REG(0x600C5000u + 4u * (n))
#define CODE 0x42000020u      // where lorat.ld puts code in flash
#define WORDS 16u

extern void rom_config_instruction_cache_mode(uint32_t size, uint8_t ways, uint8_t line);
extern void rom_config_data_cache_mode(uint32_t size, uint8_t ways, uint8_t line);

static char line[] = "\nLoRat flash check: differ 00000000 cache 00000000 00000000 00000000 sram 00000000 map 00000000 00000000 read 00000000 holds 00000000\n";

static void EARLY put(unsigned nth, uint32_t v) {
  char *p = line;
  for (;; p++) {   // the nth run of eight digits
    if (*p != '0' && !(*p >= '1' && *p <= '9') && !(*p >= 'a' && *p <= 'f')) continue;
    unsigned n = 0;
    while ((p[n] >= '0' && p[n] <= '9') || (p[n] >= 'a' && p[n] <= 'f')) n++;
    if (n == 8 && nth-- == 0) break;
    p += n - 1;
  }
  for (int i = 7; i >= 0; i--, v >>= 4) p[i] = (char)((v & 15) < 10 ? '0' + (v & 15) : 'a' + (v & 15) - 10);
}

void EARLY flash_code_ready(void) {
  // the same calls in the same order as ESP-IDF, with its default sizes: 16 KB for code, 32 KB for data
  rom_config_instruction_cache_mode(0x4000, 8, 32);
  Cache_Suspend_DCache();
  rom_config_data_cache_mode(0x8000, 8, 32);
  Cache_Resume_DCache(0);

  static uint32_t held[WORDS];
  uint32_t differ = 0;
  uint32_t at = ((MMU_ENTRY(0) & 0x3FFFu) << 16) + (CODE & 0xFFFFu);
  if (esp_rom_spiflash_read(at, held, sizeof held) != ESP_ROM_SPIFLASH_RESULT_OK) differ = 0xFFFF;   // couldn't ask: carry on
  else for (unsigned i = 0; i < WORDS; i++) if (((volatile uint32_t *)CODE)[i] != held[i]) differ++;
  uint32_t v[] = {differ, REG(EXTMEM_ICACHE_CTRL_REG), REG(EXTMEM_ICACHE_CTRL1_REG), REG(EXTMEM_DCACHE_CTRL_REG),
                  REG(SENSITIVE_INTERNAL_SRAM_USAGE_1_REG), MMU_ENTRY(0), MMU_ENTRY(1), *(volatile uint32_t *)CODE, held[0]};
  for (unsigned i = 0; i < sizeof v / sizeof v[0]; i++) put(i, v[i]);
  serial_write(line, sizeof line - 1);
  uart0_write(line, sizeof line - 1);
  if (!differ || differ == 0xFFFF) return;
  // The code in flash can't be read properly, so running it would only crash. Stay here and keep saying so.
  REG(RTC_CNTL_WDTWPROTECT_REG) = 0x50D83AA1u;
  REG(RTC_CNTL_WDTCONFIG0_REG) = 0;
  REG(RTC_CNTL_WDTWPROTECT_REG) = 0;
  for (;;) { delay_us(1000000); serial_write(line, sizeof line - 1); }
}
