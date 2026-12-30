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

#define STOPS 6
typedef struct {
  uint32_t magic, stage, step, skip, late, setup, stops;
  uint32_t stop[STOPS][3];   // every stop since the power came on or Restart: stage, step, set-up and cause, then where
  uint32_t crashed, core, cause, pc, addr, from;
  uint32_t home;             // where in flash the firmware that wrote this is: there can be two
  uint32_t check;
} rec_t;
#define REC ((volatile rec_t *)0x50001000u)   // RTC slow memory: kept through every reset but a power cut
static char note[640] __attribute__((section(".bss2")));
static uint32_t skip;
#define MMU_ENTRY0 (*(volatile uint32_t *)0x600C5000u)
static uint32_t home(void) { return MMU_ENTRY0 & 0x3FFFu; }

static inline __attribute__((always_inline)) uint32_t sum(void) {
  const volatile uint32_t *p = (const volatile uint32_t *)REC;
  uint32_t s = 0x9E3779B9u;
  for (unsigned i = 0; i < sizeof(rec_t) / 4 - 1; i++) s = (s ^ p[i]) * 16777619u;
  return s;
}
static void wdt(uint32_t seconds) {
  REG(RTC_CNTL_WDTWPROTECT_REG) = WDT_KEY;
  REG(RTC_CNTL_WDTFEED_REG) = RTC_CNTL_WDT_FEED;
  if (seconds) {
    REG(RTC_CNTL_WDTCONFIG1_REG) = seconds * 136000u / 2u;    // the slow clock is about 136 kHz, and the count is doubled in hardware
    REG(RTC_CNTL_WDTCONFIG0_REG) = RTC_CNTL_WDT_EN | (3u << RTC_CNTL_WDT_STG0_S) | (1u << RTC_CNTL_WDT_CPU_RESET_LENGTH_S) |
                                   (7u << RTC_CNTL_WDT_SYS_RESET_LENGTH_S);   // 3: the whole chip but the RTC part
  } else REG(RTC_CNTL_WDTCONFIG0_REG) &= ~RTC_CNTL_WDT_EN;
  REG(RTC_CNTL_WDTWPROTECT_REG) = 0;
}

static const char *const NAMES[] = {"?", "first steps", "PSRAM", "radio", "settings", "first listening", "resting", "running"};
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
  const int kept = REC->magic == MAGIC && REC->check == sum() && REC->stage && REC->stage <= ST_RUNNING;
  if (kept && REC->home != home()) {
    // The other firmware wrote this, and the board has gone back from it. What it couldn't start says nothing about this one: leaving out the
    // radio because of it would leave a board nobody can reach
    char *o = put(note, "The other firmware stopped at: ");
    o = put(o, NAMES[REC->stage]); o = put(o, " step "); o = put_num(o, REC->step & 0xFF);
    if (REC->crashed) { o = put(o, " crash "); o = put_num(o, REC->cause & 0xFF); o = put(o, " at "); put_hex(o, REC->pc); }
    REC->late = 0; REC->setup = 0; REC->stops = 0;
  } else if (kept) {
    uint32_t st = REC->stage;
    if (by_hand) { REC->late = 0; REC->setup = 0; REC->stops = 0; }   // a clean start: everything gets another go
    else {
      skip = REC->skip;
      if (st == ST_PSRAM && REC->setup + 1 < PSRAM_SETUPS) REC->setup++;     // the next set-up
      else if (st != ST_RUNNING) skip |= 1u << st;
      else if (REC->crashed && ++REC->late >= 3) skip |= 1u << ST_LISTEN;
      if ((st != ST_RUNNING || REC->crashed) && REC->stops < STOPS) {
        volatile uint32_t *s = REC->stop[REC->stops++];
        s[0] = st << 24 | (REC->step & 0xFF) << 16 | (REC->crashed ? 0x100u | (REC->cause & 0xFF) : 0) | (REC->core & 1) << 9 | (why & 0x3F) << 10;
        s[1] = REC->crashed ? REC->pc : 0;
        s[2] = REC->crashed ? REC->addr : 0;
      }
    }
    if (REC->stops && REC->stops <= STOPS) {
      char *o = put(note, "The last start stopped at: ");
      for (uint32_t i = 0; i < REC->stops; i++) {
        uint32_t s = REC->stop[i][0];
        if (i) o = put(o, "; then ");
        o = put(o, NAMES[(s >> 24) % 8]);
        o = put(o, " step "); o = put_num(o, (s >> 16) & 0xFF);
        if (s & 0x100) {
          o = put(o, " crash "); o = put_num(o, s & 0xFF);
          o = put(o, " core "); o = put_num(o, (s >> 9) & 1);
          o = put(o, " at "); o = put_hex(o, REC->stop[i][1]);
          o = put(o, " address "); o = put_hex(o, REC->stop[i][2]);
        } else { o = put(o, " froze, reset "); o = put_num(o, (s >> 10) & 0x3F); }
      }
      if (skip) {
        o = put(o, ". Left out:");
        for (int i = ST_BOOT; i < ST_RUNNING; i++) if (skip & (1u << i)) { o = put(o, " "); o = put(o, NAMES[i]); }
      }
      if (REC->setup) { o = put(o, ". PSRAM set-up "); o = put_num(o, REC->setup + 1); }
    }
  } else { REC->late = 0; REC->setup = 0; REC->stops = 0; }
  REC->magic = MAGIC;
  REC->home = home();
  REC->skip = skip;
  REC->crashed = 0;
  start_stage(ST_BOOT);
}
void start_stage(int stage) {
  REC->stage = (uint32_t)stage;
  REC->step = 0;
  REC->check = sum();
  wdt(stage == ST_PSRAM ? 2 : WDT_SECONDS);   // the PSRAM takes a few milliseconds, or for ever
#ifdef LORAT_CRASH_AT   // the emulator's tests
  if (stage == LORAT_CRASH_AT && !start_skipped(stage)) *(volatile uint32_t *)4 = 1;
#endif
}
void start_step(int step) { REC->step = (uint32_t)step; REC->check = sum(); }
void start_alive(void) { if (REC->stage != ST_RUNNING) wdt(WDT_SECONDS); }
int start_skipped(int stage) { return (skip >> stage) & 1; }
void start_done(void) {
  REC->stage = ST_RUNNING;
  REC->check = sum();
  wdt(0);
}
int start_setup(void) { return (int)REC->setup; }
void start_setup_is(int setup) { REC->setup = (uint32_t)setup; REC->check = sum(); }
void start_remark(const char *what) {
  char *o = note;
  while (*o) o++;
  if (o != note) o = put(o, ". ");
  put(o, what);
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
