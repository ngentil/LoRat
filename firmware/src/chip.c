// SPDX-License-Identifier: AGPL-3.0-or-later
// The ESP32-S3's own parts for the board logic: pins, the light, settings in flash, the SHA unit and PSRAM.
// Runs with no RTOS, from RAM and flash, as esp32-sdr-trx does (sdr/).
#include <stdbool.h>
#include <string.h>

#include "board.h"
#include "chip.h"
#include "hw.h"
#include "platform.h"
#include "rx.h"
#include "start.h"

#include "esp32s3/rom/cache.h"
#include "esp32s3/rom/spi_flash.h"
#include "esp32s3/rom/opi_flash.h"
#include "hal/mspi_ll.h"
#include "soc/extmem_reg.h"
#include "soc/gpio_reg.h"
#include "soc/gpio_sig_map.h"
#include "soc/io_mux_reg.h"
#include "soc/system_reg.h"

#define SLOW __attribute__((section(".slow_code"), noinline))    // runs from flash: never needed while the radio is being caught

// ---- pins -------------------------------------------------------------------------------------------------------------
// An N16R8 can't use 19 and 20 (USB) or 26 to 37 (flash and PSRAM). 22 to 25 don't exist on the S3. Same list as Ratcomms'
// RC_FORBIDDEN_PINS for this board.
static const uint8_t FORBIDDEN[] = {19, 20, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37};
SLOW int hw_pin_ok(int pin) {
  if (pin < 0 || pin > 48 || (pin >= 22 && pin <= 25)) return 0;
  for (unsigned i = 0; i < sizeof FORBIDDEN; i++) if (FORBIDDEN[i] == pin) return 0;
  return 1;
}
static volatile uint32_t *iomux(int pin) { return (volatile uint32_t *)(DR_REG_IO_MUX_BASE + 4 + 4 * pin); }
SLOW static void set_level(int pin, int level) {
  if (pin < 32) REG(level ? GPIO_OUT_W1TS_REG : GPIO_OUT_W1TC_REG) = 1u << pin;
  else REG(level ? GPIO_OUT1_W1TS_REG : GPIO_OUT1_W1TC_REG) = 1u << (pin - 32);
}
SLOW static void drive(int pin, int on) {
  if (pin < 32) REG(on ? GPIO_ENABLE_W1TS_REG : GPIO_ENABLE_W1TC_REG) = 1u << pin;
  else REG(on ? GPIO_ENABLE1_W1TS_REG : GPIO_ENABLE1_W1TC_REG) = 1u << (pin - 32);
}
SLOW void hw_pin_input(int pin, int pull) {
  if (!hw_pin_ok(pin)) return;
  drive(pin, 0);
  *iomux(pin) = (PIN_FUNC_GPIO << MCU_SEL_S) | FUN_IE | (2u << FUN_DRV_S) | (pull == 1 ? FUN_PU : 0) | (pull == 2 ? FUN_PD : 0);
  REG(GPIO_FUNC0_OUT_SEL_CFG_REG + 4 * pin) = SIG_GPIO_OUT_IDX;
}
SLOW int hw_pin_read(int pin) {
  if (!hw_pin_ok(pin)) return 0;
  return pin < 32 ? (REG(GPIO_IN_REG) >> pin) & 1 : (REG(GPIO_IN1_REG) >> (pin - 32)) & 1;
}
SLOW void hw_pin_output(int pin, int level) {
  if (!hw_pin_ok(pin)) return;
  set_level(pin, level);           // the level first, then the driver: it never starts in the wrong state
  *iomux(pin) = (PIN_FUNC_GPIO << MCU_SEL_S) | FUN_IE | (2u << FUN_DRV_S);
  REG(GPIO_FUNC0_OUT_SEL_CFG_REG + 4 * pin) = SIG_GPIO_OUT_IDX;
  drive(pin, 1);
}
SLOW void hw_pin_release(int pin) { hw_pin_input(pin, 0); }

// ---- the light: a WS2812 on GPIO48 ----------------------------------------------------------------------------------------
static uint32_t led_now = 0xFFFFFFFFu;
void hw_led(uint8_t r, uint8_t g, uint8_t b) {
  uint32_t grb = (uint32_t)g << 16 | (uint32_t)r << 8 | b;
  if (grb == led_now) return;
  led_now = grb;
  REG(IO_MUX_GPIO48_REG) = (PIN_FUNC_GPIO << MCU_SEL_S) | (1u << FUN_DRV_S);
  REG(GPIO_FUNC0_OUT_SEL_CFG_REG + 4 * 48) = SIG_GPIO_OUT_IDX | GPIO_FUNC0_OEN_SEL;
  REG(GPIO_ENABLE1_W1TS_REG) = 1u << 16;
  for (int bit = 23; bit >= 0; bit--) {
    uint32_t hi = (grb >> bit) & 1 ? 192 : 84, start = cpu_cycles();   // 0.8 / 0.35 us high, 1.25 us bit
    REG(GPIO_OUT1_W1TS_REG) = 1u << 16;
    while (cpu_cycles() - start < hi) {}
    REG(GPIO_OUT1_W1TC_REG) = 1u << 16;
    while (cpu_cycles() - start < 300) {}
  }
}

// ---- settings: two 4 KB copies at the start of the "settings" partition -------------------------------------------------
#define SET_A 0x9000u
#define SET_B 0xA000u
#define SET_MAGIC 0x4C525431u    // "LRT1"
typedef struct { uint32_t magic, seq, len, crc; } set_head_t;
static uint32_t set_seq;
SLOW static uint32_t crc32(const uint8_t *p, int n) {
  uint32_t c = 0xFFFFFFFFu;
  while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = c & 1 ? (c >> 1) ^ 0xEDB88320u : c >> 1; }
  return ~c;
}
static uint32_t set_buf[1024] __attribute__((section(".bss2")));   // SRAM2: on the chip, so it can be read while the flash can't. The key passes through it
// Flash can't be read through the cache while it's being written: both caches are suspended around the ROM calls, and
// this runs from RAM. Core 1 is waiting in its own RAM loop.
static int __attribute__((noinline)) flash_write_sector(uint32_t addr, const uint32_t *data, int len, int erase) {
  uint32_t ic = Cache_Suspend_ICache(), dc = Cache_Suspend_DCache();
  esp_rom_spiflash_unlock();
  int ok = (!erase || esp_rom_spiflash_erase_sector(addr / 4096) == ESP_ROM_SPIFLASH_RESULT_OK) &&
           esp_rom_spiflash_write(addr, data, (len + 3) & ~3) == ESP_ROM_SPIFLASH_RESULT_OK;
  // The data cache is not emptied: it holds the PSRAM's newest words, and nothing in it comes from the settings.
  Cache_Resume_DCache(dc);
  Cache_Resume_ICache(ic);
  return ok;
}
static int __attribute__((noinline)) flash_read(uint32_t addr, uint32_t *data, int len) {
  uint32_t ic = Cache_Suspend_ICache(), dc = Cache_Suspend_DCache();
  int ok = esp_rom_spiflash_read(addr, data, (len + 3) & ~3) == ESP_ROM_SPIFLASH_RESULT_OK;
  Cache_Resume_DCache(dc);
  Cache_Resume_ICache(ic);
  return ok;
}
SLOW static int read_copy(uint32_t addr, set_head_t *h) {
  if (!flash_read(addr, set_buf, sizeof set_buf)) return 0;
  memcpy(h, set_buf, sizeof *h);
  if (h->magic != SET_MAGIC || h->len > sizeof set_buf - sizeof *h) return 0;
  return crc32((const uint8_t *)set_buf + sizeof *h, (int)h->len) == h->crc;
}
SLOW int hw_settings_load(char *buf, int cap) {
  set_head_t a, b;
  int okA = read_copy(SET_A, &a), okB = read_copy(SET_B, &b);
  if (!okA && !okB) return 0;
  uint32_t addr = okA && (!okB || (int32_t)(a.seq - b.seq) > 0) ? SET_A : SET_B;
  set_head_t h;
  read_copy(addr, &h);
  set_seq = h.seq;
  if ((int)h.len >= cap) return 0;
  memcpy(buf, (const uint8_t *)set_buf + sizeof h, h.len);
  memset(set_buf, 0, sizeof set_buf);
  return (int)h.len;
}
SLOW int hw_settings_save(const char *buf, int n) {
  if (n > (int)(sizeof set_buf - sizeof(set_head_t))) return 0;
  set_head_t h = {SET_MAGIC, set_seq + 1, (uint32_t)n, crc32((const uint8_t *)buf, n)};
  memset(set_buf, 0xFF, sizeof set_buf);
  memcpy(set_buf, &h, sizeof h);
  memcpy((uint8_t *)set_buf + sizeof h, buf, n);
  // the older copy is written: a power cut while writing leaves the newer one
  uint32_t addr = (set_seq & 1) ? SET_A : SET_B;
  int ok = flash_write_sector(addr, set_buf, (int)sizeof h + n, 1);
  memset(set_buf, 0, sizeof set_buf);
  if (ok) set_seq++;
  return ok;
}
#define BOX_AT 0x210000u         // just past the app's partition (partitions.csv)
SLOW static int box_ok(uint32_t off, int n) { return n > 0 && n <= 256 && !(off & 255) && off < BOX_PAGES * 256u; }
SLOW int hw_box_read(uint32_t off, void *buf, int n) {
  if (!box_ok(off, n)) return 0;
  const int ok = flash_read(BOX_AT + off, set_buf, n);
  memcpy(buf, set_buf, n);
  return ok;
}
SLOW int hw_box_write(uint32_t off, const void *buf, int n, int erase) {
  if (!box_ok(off, n) || (erase && (off & 4095))) return 0;
  memcpy(set_buf, buf, n);
  return flash_write_sector(BOX_AT + off, set_buf, n, erase);
}

// ---- two firmwares ---------------------------------------------------------------------------------------------------
// The one that's running, and room for another beside it (partitions.csv). A new one is written to the other slot and checked, then started
// on trial: the bootloader goes back by itself after any restart, unless slot_keep was called first. The slot choice is ESP-IDF's: two
// sectors, each with a number that only goes up. The highest good one wins, and says which slot by odd or even.
#define TABLE_AT 0x8000u
#define CHOICE_AT 0xE000u
static const uint32_t SLOT_AT[2] = {0x10000u, 0x310000u};
typedef struct { uint32_t seq; uint8_t label[20]; uint32_t state, crc; } choice_t;
SLOW static uint32_t seq_crc(uint32_t seq) { uint32_t c = 0; for (int b = 0; b < 4; b++) { c ^= seq >> 8 * b & 255; for (int k = 0; k < 8; k++) c = c & 1 ? (c >> 1) ^ 0xEDB88320u : c >> 1; } return ~c; }
SLOW static int choice_read(int i, choice_t *c) {
  if (!flash_read(CHOICE_AT + 4096u * i, set_buf, sizeof *c)) return 0;
  memcpy(c, set_buf, sizeof *c);
  return c->seq && c->seq != 0xFFFFFFFFu && c->crc == seq_crc(c->seq) && c->state != 3 && c->state != 4;     // 3 bad, 4 given up on
}
SLOW static int choice_write(int i, uint32_t seq, uint32_t state) {
  choice_t c; memset(&c, 0xFF, sizeof c); c.seq = seq; c.state = state; c.crc = seq_crc(seq);
  memcpy(set_buf, &c, sizeof c);
  return flash_write_sector(CHOICE_AT + 4096u * i, set_buf, sizeof c, 1);
}
SLOW int slot_now(void) {        // 0 or 1. -1: this board was set up with room for only one
  static int8_t has;
  if (!has) {
    has = -1;
    if (flash_read(TABLE_AT, set_buf, 512)) for (int e = 0; e < 16; e++) {
      const uint32_t *p = set_buf + 8 * e;
      if (p[0] == 0x110050AAu && p[1] == SLOT_AT[1] && p[2] == SLOT_BYTES) has = 1;         // an app, slot 1, where we expect it
    }
  }
  if (has < 0) return -1;
  return (*(volatile uint32_t *)0x600C5000u & 0x3FFFu) >= SLOT_AT[1] >> 16;
}
SLOW int slot_trial(void) {      // 1: this one is on trial
  const int me = slot_now(); choice_t c;
  if (me < 0) return 0;
  for (int i = 0; i < 2; i++) if (choice_read(i, &c) && (int)((c.seq - 1) & 1) == me && c.state == 1) return 1;
  return 0;
}
SLOW int slot_write(uint32_t off, const void *data, int n) {      // into the other slot, 1 KB at most, in order: each 4 KB is cleared as it's reached
  const int me = slot_now();
  if (me < 0 || n <= 0 || n > 1024 || (off & 255) || off + (uint32_t)n > SLOT_BYTES) return 0;
  memset(set_buf, 0xFF, (size_t)(n + 3) & ~(size_t)3); memcpy(set_buf, data, (size_t)n);
  return flash_write_sector(SLOT_AT[!me] + off, set_buf, n, !(off & 4095));
}
SLOW int slot_read(int which, uint32_t off, void *data, int n) {
  if (slot_now() < 0 || (which & ~1) || n <= 0 || n > 1024 || (off & 3) || off + (uint32_t)n > SLOT_BYTES || !flash_read(SLOT_AT[which] + off, set_buf, n)) return 0;
  memcpy(data, set_buf, (size_t)n); return 1;
}
SLOW int slot_sha(int which, uint32_t len, uint8_t *out) {       // of what's really in the flash
  uint32_t h[8] = {0x6A09E667, 0xBB67AE85, 0x3C6EF372, 0xA54FF53A, 0x510E527F, 0x9B05688C, 0x1F83D9AB, 0x5BE0CD19};
  if (!len || len > SLOT_BYTES) return 0;
  for (uint32_t off = 0, end = (len + 9 + 63) & ~63u; off < end; off += 64) {
    uint32_t w[16] = {0}; uint8_t *b = (uint8_t *)w;
    if (off < len && !slot_read(which, off, w, 64)) return 0;
    for (int k = 0; k < 64; k++) if (off + (uint32_t)k >= len) b[k] = off + (uint32_t)k == len ? 0x80 : 0;
    if (off + 64 == end) { b[59] = (uint8_t)(len >> 29); b[60] = (uint8_t)(len >> 21); b[61] = (uint8_t)(len >> 13); b[62] = (uint8_t)(len >> 5); b[63] = (uint8_t)(len << 3); }
    rx_sha_block(h, b);
  }
  for (int i = 0; i < 32; i++) out[i] = (uint8_t)(h[i / 4] >> (24 - 8 * (i & 3)));
  return 1;
}
SLOW uint32_t slot_len(int which) {       // by the parts it says it has: ESP-IDF's image format
  uint32_t h[6];
  if ((which & ~1) || !slot_read(which, 0, h, 24) || (h[0] & 255) != 0xE9) return 0;
  const int parts = h[0] >> 8 & 255, hashed = h[5] >> 24;
  uint32_t at = 24;
  for (int i = 0; i < parts; i++) { uint32_t p[2]; if (parts > 16 || !slot_read(which, at, p, 8) || p[1] > SLOT_BYTES) return 0; at += 8 + p[1]; if (at > SLOT_BYTES - 64) return 0; }
  return (at + 16) / 16 * 16 + (hashed ? 32 : 0);                 // a check byte ends the last 16, then its SHA-256
}
// The chip's own unpacker. Its one-call version keeps 11 KB on the stack, and there are only 6, so it's given memory of its own here.
extern int tinfl_decompress(void *state, const uint8_t *in, size_t *inn, uint8_t *start, uint8_t *next, size_t *room, uint32_t flags);
SLOW int32_t hw_unpack(uint8_t *to, uint32_t room, const uint8_t *from, uint32_t n, void *work, uint32_t workroom) {
  if (workroom < 11264) return -1;
  size_t in = n, out = room;
  *(uint32_t *)work = 0;
  const int r = tinfl_decompress(work, from, &in, to, to, &out, 4);        // 4: the whole output is here, not a window on it
  return r == 0 && in <= n && out <= room ? (int32_t)out : -1;
}
SLOW int slot_try(void) {        // the other one next, once. Restart after this
  const int me = slot_now(); choice_t c[2];
  if (me < 0 || slot_trial()) return 0;                          // one that's on trial itself can't start another
  int ok[2]; for (int i = 0; i < 2; i++) ok[i] = choice_read(i, &c[i]);
  int mine = -1; for (int i = 0; i < 2; i++) if (ok[i] && (int)((c[i].seq - 1) & 1) == me && (mine < 0 || c[i].seq > c[mine].seq)) mine = i;
  // This one has to be in the list too, marked good, or there'd be nothing to go back to
  if (mine < 0 || c[mine].state != 2) {
    uint32_t top = 0; for (int i = 0; i < 2; i++) if (ok[i] && c[i].seq > top) top = c[i].seq;
    if (mine < 0) mine = ok[0] && !ok[1] ? 1 : 0;
    c[mine].seq = top + 1 + (((top & 1) != (uint32_t)me));
    if (!choice_write(mine, c[mine].seq, 2)) return 0;
  }
  return choice_write(!mine, c[mine].seq + 1, 0);
}
SLOW int slot_judge(int good) {  // the trial's over. Not good: restart after this, and the other one starts
  const int me = slot_now(); choice_t c;
  if (me < 0) return 0;
  for (int i = 0; i < 2; i++) if (choice_read(i, &c) && (int)((c.seq - 1) & 1) == me && c.state == 1) return choice_write(i, c.seq, good ? 2 : 3);
  return 0;
}

// ---- the SHA unit -----------------------------------------------------------------------------------------------------
#define SHA_BASE 0x6003B000u
#define SHA_MODE (SHA_BASE + 0x00)
#define SHA_CONTINUE (SHA_BASE + 0x14)
#define SHA_BUSY (SHA_BASE + 0x18)
#define SHA_H (SHA_BASE + 0x40)
#define SHA_M (SHA_BASE + 0x80)
static inline uint32_t bswap(uint32_t x) { return __builtin_bswap32(x); }
uint32_t sha_unit_blocks;
// One SHA-256 block from any state: the state goes in (the unit keeps its words byte-swapped), CONTINUE, and back out.
static void sha_unit_block(uint32_t *h, const uint8_t *p) {
  REG(SHA_MODE) = 2;   // SHA-256
  for (int i = 0; i < 8; i++) REG(SHA_H + 4 * i) = bswap(h[i]);
  for (int i = 0; i < 16; i++) {
    uint32_t w;
    memcpy(&w, p + 4 * i, 4);
    REG(SHA_M + 4 * i) = w;
  }
  REG(SHA_CONTINUE) = 1;
  while (REG(SHA_BUSY)) {}
  for (int i = 0; i < 8; i++) h[i] = bswap(REG(SHA_H + 4 * i));
  sha_unit_blocks++;
}
SLOW int sha_unit_start(void) {
  REG(SYSTEM_PERIP_CLK_EN1_REG) |= SYSTEM_CRYPTO_SHA_CLK_EN;
  REG(SYSTEM_PERIP_RST_EN1_REG) &= ~(SYSTEM_CRYPTO_SHA_RST | SYSTEM_CRYPTO_DS_RST | SYSTEM_CRYPTO_HMAC_RST);
  // Both must give the same answers for random states and blocks, or the plain C stays in use.
  uint32_t x = 0x12345678u;
  for (int t = 0; t < 64; t++) {
    uint32_t a[8], b[8];
    uint8_t blk[64];
    for (int i = 0; i < 8; i++) { x = x * 1664525u + 1013904223u; a[i] = b[i] = x; }
    for (int i = 0; i < 64; i++) { x = x * 1664525u + 1013904223u; blk[i] = (uint8_t)(x >> 24); }
    sha_block(a, blk);
    sha_unit_block(b, blk);
    if (memcmp(a, b, sizeof a)) return 0;
  }
  rx_sha_block = sha_unit_block;
  return 1;
}

// ---- PSRAM ------------------------------------------------------------------------------------------------------------
// The octal PSRAM is started with ESP-IDF's own driver (esp_psram_impl_octal.c, built as the bootloader builds it), at
// 40 MHz so no timing tuning is needed, then mapped into the data bus at PSRAM_BASE through the data cache.
#include "esp_private/esp_psram_impl.h"
#include "soc/ext_mem_defs.h"
uint32_t psram_bytes;
static uint32_t psram_div = 2;    // of 80 MHz
// setup: 0 is 40 MHz, 1 is 20 MHz, 2 is 20 MHz with the pins driven gently. The board goes to the next one if one fails or hangs
// (start.h). Steps, for the report: 1 pins, 2 the chip itself, 3 its size, 4 mapping, 5 writing, 6 reading back.
uint8_t *psram_start(int setup) {
  psram_div = setup ? 4 : 2;
  start_step(1);
  // The octal PSRAM's own data pins (33 to 36) and its strobe (37). ESP-IDF does this first, in esp_mspi_pin_init(). The bootloader
  // doesn't, as this board's flash is quad. Without the strobe the bus can wait for ever.
  esp_rom_opiflash_pin_config();
  mspi_timing_ll_set_all_pin_drive(0, setup == 2 ? 1 : 3);
  start_step(2);
  if (esp_psram_impl_enable() != 0) { start_remark("The PSRAM didn't answer"); return 0; }
  start_step(3);
  uint32_t size = 0;
  if (esp_psram_impl_get_available_size(&size) != 0 || size < 8u * 1024 * 1024) { start_remark("The PSRAM isn't 8 MB"); return 0; }
  start_step(4);
  // 64 KB pages, from MMU entry 128 (0x3C800000) up, clear of the image's own flash pages
  Cache_Suspend_DCache();
  int bad = Cache_Dbus_MMU_Set(SOC_MMU_ACCESS_SPIRAM, PSRAM_BASE, 0, 64, size / 65536, 0);
  REG(EXTMEM_DCACHE_CTRL1_REG) &= ~(EXTMEM_DCACHE_SHUT_CORE0_BUS | EXTMEM_DCACHE_SHUT_CORE1_BUS);
  Cache_Invalidate_DCache_All();      // nothing in it but constants from flash
  Cache_Resume_DCache(0);
  if (bad) { start_remark("The PSRAM couldn't be mapped"); return 0; }
  // check it holds what's written: 128 KB at both ends, so the 32 KB cache can't be what answers
  volatile uint32_t *p = (volatile uint32_t *)PSRAM_BASE;
  uint32_t n = size / 4, wrong = 0;
  start_step(5);
  for (uint32_t i = 0; i < 32768; i++) { p[i] = i * 2654435761u; p[n - 1 - i] = ~(i * 2654435761u); }
  start_step(6);
  for (uint32_t i = 0; i < 32768; i++) wrong += (p[i] != i * 2654435761u) + (p[n - 1 - i] != ~(i * 2654435761u));
  if (wrong) { start_remark("The PSRAM doesn't hold what's written to it"); return 0; }
  start_step(7);
  psram_bytes = size;
  return (uint8_t *)PSRAM_BASE;
}
// What esp_psram_impl_octal.c asks of the rest of ESP-IDF, here with no RTOS.
// Its commands go out on SPI1, which the bootloader leaves at 80 MHz: too fast before any tuning, so 20 MHz while it starts, as ESP-IDF
// does. Then the PSRAM at 40 MHz. The flash's own clock (SPI0) isn't touched, so code can go on running from it.
static uint32_t spi1_clock;
void mspi_timing_enter_low_speed_early(void) {
  spi1_clock = REG(SPI_MEM_CLOCK_REG(1));
  mspi_timing_ll_set_flash_clock(1, 4);
  mspi_timing_ll_set_psram_clock(0, 4);
}
void mspi_timing_enter_high_speed_early(void) {
  REG(SPI_MEM_CLOCK_REG(1)) = spi1_clock;
  mspi_timing_ll_set_psram_clock(0, psram_div);
}
void mspi_timing_psram_tuning(void) {}           // not needed at 40 MHz
uint64_t esp_gpio_reserve(uint64_t mask) { (void)mask; return 0; }
// The N16R8's flash is quad, not octal: nothing for these to do but put back what the PSRAM start-up changed.
#include "soc/spi_mem_reg.h"
void spi_flash_set_rom_required_regs(void) {}
void spi_flash_set_vendor_required_regs(void) {
  REG(SPI_MEM_CACHE_FCTRL_REG(1)) &= ~(SPI_MEM_CACHE_USR_CMD_4BYTE_V << SPI_MEM_CACHE_USR_CMD_4BYTE_S);
}
// ESP-IDF's patched cache calls (esp_rom_cache_esp32s2_esp32s3.c): the ROM's, then wait for the cache to go idle.
extern uint32_t rom_Cache_Suspend_ICache(void);
extern uint32_t rom_Cache_Suspend_DCache(void);
uint32_t Cache_Suspend_ICache(void) {
  uint32_t r = rom_Cache_Suspend_ICache();
  while (((REG(EXTMEM_CACHE_STATE_REG) >> EXTMEM_ICACHE_STATE_S) & EXTMEM_ICACHE_STATE_V) != 1) {}
  return r;
}
uint32_t Cache_Suspend_DCache(void) {
  uint32_t r = rom_Cache_Suspend_DCache();
  while (((REG(EXTMEM_CACHE_STATE_REG) >> EXTMEM_DCACHE_STATE_S) & EXTMEM_DCACHE_STATE_V) != 1) {}
  return r;
}

// ---- UART0: the same console on the chip's first serial port (the bench, and the emulator's tests) ----------------------
#define UART0_FIFO 0x60000000u
#define UART0_STATUS 0x6000001Cu    // bits 0..9 bytes waiting, 16..25 bytes in the transmit FIFO
int uart0_read(void) { return (REG(UART0_STATUS) & 0x3FF) ? (int)(REG(UART0_FIFO) & 0xFF) : -1; }
void uart0_write(const char *s, int n) {
  for (int i = 0; i < n; i++) {
    while (((REG(UART0_STATUS) >> 16) & 0x3FF) >= 120) {}
    REG(UART0_FIFO) = (uint8_t)s[i];
  }
}
