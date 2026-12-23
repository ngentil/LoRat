// SPDX-License-Identifier: AGPL-3.0-or-later
// See start.h. fatal_report runs from RAM: the flash or its cache may be what failed.
#include "start.h"

#include <string.h>

#include "board.h"
#include "chip.h"
#include "platform.h"
#include "esp_rom_sys.h"
#include "hal/cpu_utility_ll.h"
#include "soc/rtc_cntl_reg.h"

#define WDT_KEY 0x50D83AA1u
#define WDT_SECONDS 8u
#define RESET_POWER_ON 1
#define RESET_USB_UART 0x15      // the app's Restart button and the end of an install come in on these two
#define RESET_USB_JTAG 0x16
#define MAGIC 0x4C525354u        // "LRST"

typedef struct {
  uint32_t magic, stage, step, skip, late;
  uint32_t crashed, core, cause, pc, addr, from;
  uint32_t check;
} rec_t;
#define REC ((volatile rec_t *)0x50001000u)   // RTC slow memory: kept through every reset but a power cut
static char note[260];
static uint32_t skip;

static inline __attribute__((always_inline)) uint32_t sum(void) {
  const volatile uint32_t *p = (const volatile uint32_t *)REC;
  uint32_t s = 0x9E3779B9u;
  for (unsigned i = 0; i < sizeof(rec_t) / 4 - 1; i++) s = (s ^ p[i]) * 16777619u;
  return s;
}
static void wdt(int on) {
  REG(RTC_CNTL_WDTWPROTECT_REG) = WDT_KEY;
  REG(RTC_CNTL_WDTFEED_REG) = RTC_CNTL_WDT_FEED;
  if (on) {
    REG(RTC_CNTL_WDTCONFIG1_REG) = WDT_SECONDS * 136000u / 2u;    // the slow clock is about 136 kHz, and the count is doubled in hardware
    REG(RTC_CNTL_WDTCONFIG0_REG) = RTC_CNTL_WDT_EN | (3u << RTC_CNTL_WDT_STG0_S) | (1u << RTC_CNTL_WDT_CPU_RESET_LENGTH_S) |
                                   (7u << RTC_CNTL_WDT_SYS_RESET_LENGTH_S);   // 3: the whole chip but the RTC part
  } else REG(RTC_CNTL_WDTCONFIG0_REG) &= ~RTC_CNTL_WDT_EN;
  REG(RTC_CNTL_WDTWPROTECT_REG) = 0;
}

static const char *const NAMES[] = {"?", "first steps", "PSRAM", "radio", "settings", "first listening", "running"};
static char *put(char *o, const char *s) { while (*s && o < note + sizeof note - 12) *o++ = *s++; *o = 0; return o; }
static char *put_hex(char *o, uint32_t v) {
  char h[11] = "0x00000000";
  for (int i = 9; i > 1; i--, v >>= 4) h[i] = "0123456789abcdef"[v & 15];
  return put(o, h);
}
static char *put_num(char *o, uint32_t v) {
  char d[11]; int i = 10;
  d[10] = 0;
  do { d[--i] = (char)('0' + v % 10); v /= 10; } while (v);
  return put(o, d + i);
}

void start_begin(void) {
  uint32_t why = (uint32_t)esp_rom_get_reset_reason(0);
  int by_hand = why == RESET_POWER_ON || why == RESET_USB_UART || why == RESET_USB_JTAG;
  if (REC->magic == MAGIC && REC->check == sum() && REC->stage && REC->stage <= ST_RUNNING) {
    uint32_t st = REC->stage;
    if (!by_hand) {
      skip = REC->skip;
      if (st != ST_RUNNING) skip |= 1u << st;
      else if (REC->crashed && ++REC->late >= 3) skip |= 1u << ST_LISTEN;
    } else REC->late = 0;
    if (st != ST_RUNNING || REC->crashed) {
      char *o = put(note, "The last start stopped at: ");
      o = put(o, NAMES[st]);
      o = put(o, ", step "); o = put_num(o, REC->step);
      if (REC->crashed) {
        o = put(o, ". Crash "); o = put_num(o, REC->cause);
        o = put(o, " on core "); o = put_num(o, REC->core);
        o = put(o, ", at "); o = put_hex(o, REC->pc);
        o = put(o, ", address "); o = put_hex(o, REC->addr);
        o = put(o, ", from "); o = put_hex(o, REC->from);
      } else o = put(o, ", with no crash report");
      o = put(o, ". Restart cause "); o = put_num(o, why);
      if (skip) {
        o = put(o, ". Left out:");
        for (int i = ST_BOOT; i < ST_RUNNING; i++) if (skip & (1u << i)) { o = put(o, " "); o = put(o, NAMES[i]); }
      }
    }
  } else REC->late = 0;
  REC->magic = MAGIC;
  REC->skip = skip;
  REC->crashed = 0;
  start_stage(ST_BOOT);
}
void start_stage(int stage) {
  REC->stage = (uint32_t)stage;
  REC->step = 0;
  REC->check = sum();
  wdt(1);
#ifdef LORAT_CRASH_AT   // the emulator's tests
  if (stage == LORAT_CRASH_AT && !start_skipped(stage)) *(volatile uint32_t *)4 = 1;
#endif
}
void start_step(int step) { REC->step = (uint32_t)step; REC->check = sum(); }
int start_skipped(int stage) { return (skip >> stage) & 1; }
void start_done(void) {
  REC->stage = ST_RUNNING;
  REC->check = sum();
  wdt(0);
}
const char *start_note(void) { return note; }

// From fatal_error (startup.S), on whichever core failed, with its stack emptied. The report is kept for the next start, and sent now
// for anyone listening. The restart also stops the transmitter, whatever it was doing.
void CORE1_CODE __attribute__((noreturn)) fatal_report(uint32_t pc, uint32_t cause, uint32_t addr, uint32_t from, uint32_t core) {
  cpu_utility_ll_stall_cpu(core ? 0 : 1);
  REC->crashed = 1; REC->core = core; REC->cause = cause; REC->pc = pc; REC->addr = addr; REC->from = from;
  REC->check = sum();
  static char line[] = "\nLoRat crashed: cause 00000000 pc 00000000 address 00000000 from 00000000 core 00000000 stage 00000000\n";
  static const uint8_t at[] = {22, 34, 51, 65, 79, 94};
  uint32_t v[6] = {cause, pc, addr, from, core, REC->stage};
  for (int k = 0; k < 6; k++)
    for (int i = 7; i >= 0; i--, v[k] >>= 4) { uint32_t d = v[k] & 15; line[at[k] + i] = (char)(d < 10 ? '0' + d : 'a' + d - 10); }
  serial_write(line, sizeof line - 1);
  uart0_write(line, sizeof line - 1);
  delay_us(200000);
  REG(RTC_CNTL_OPTIONS0_REG) |= RTC_CNTL_SW_SYS_RST;
  for (;;) {}
}
