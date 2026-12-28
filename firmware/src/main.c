// SPDX-License-Identifier: AGPL-3.0-or-later
// LoRat firmware: the S3 catches samples on both cores (esp32-sdr-trx's capture, sdr/), the receiver runs on them as they
// come (feed.c), and in between core 0 does everything else: the console, inputs and outputs, the protocol and sending.
// No RTOS, no heap, and no interrupts but the timer that wakes a resting core (sdr/rest.h).
#include <string.h>

#include "board.h"
#include "capture.h"
#include "chip.h"
#include "control.h"
#include "feed.h"
#include "hw.h"
#include "lorat_board.h"
#include "lorat_radio.h"
#include "platform.h"
#include "radio.h"
#include "rest.h"
#include "selftest.h"
#include "start.h"
#include "stream.h"
#include "esp_rom_sys.h"
#include "hal/cpu_utility_ll.h"

// Called while the radio is being caught: from fast memory, so nothing waits for the flash.
#define RAM __attribute__((section(".fast_code"), noinline))
#define CYCLES_PER_RAW 960u                  // 240 MHz / 250 kHz
#define SERIAL_RAW (RAW_HZ / 100)           // the app's bytes wait this long, so a line of them doesn't mean a break for each

static bool radio_ok, psram_ok, sha_hw;
static uint32_t run_fails, runs, late_sends;
volatile uint32_t rest_ok;
uint32_t rest_cycles[2];
static uint32_t fail_by[HW_FAILS];           // failed runs by reason (ESP_FAIL_*)
static struct { uint32_t why, lane, detail, units; } last_fail;
static uint64_t run_started_raw, took_since;

// ---- hw.h -------------------------------------------------------------------------------------------------------------
uint32_t hw_ms(void) { return (uint32_t)(timer_ticks() / 16000u); }
RAM uint64_t hw_raw(void) { return timer_ticks() / 64u; }
uint32_t hw_random(void) { return REG(0x6003507Cu); }   // RNG_DATA_REG: random while the radio is on
void hw_mac(uint8_t mac[6]) { read_mac(mac); }
static int from_uart0;    // the command being answered came in on UART0, not USB
void hw_serial_write(const char *s, int n) { if (from_uart0) uart0_write(s, n); else serial_write(s, (size_t)n); }
void hw_restart(void) {
  start_done();                  // asked for: not a start that failed
  delay_us(100000);              // the answer gets out first
  cpu_utility_ll_stall_cpu(1);   // as ESP-IDF's restart does: core 1 stopped first
  esp_rom_software_reset_system();
  for (;;) {}
}
int hw_radio_ok(void) { return radio_ok; }
int hw_psram_ok(void) { return psram_ok; }
const char *hw_start_note(void) { return start_note(); }
int hw_set_channel(uint32_t want_hz, uint32_t *fc_hz) {
  if (!lorat_plan(want_hz, fc_hz)) return 0;
  uint32_t eff;
  return radio_set(ESP_SET_LO, lorat_rx_lo(), &eff) == CTL_OK;
}
int hw_set_gain(int gain) {
  uint32_t eff;
  return radio_set(ESP_SET_GAIN, (uint32_t)gain, &eff) == CTL_OK;
}
int hw_receiver(int filter, int coarse, int fine, int got[4]) {
  uint32_t eff; int ok = 1;
  if (filter >= 0) ok = radio_set(ESP_SET_FILTER, (uint32_t)(filter | filter << 8), &eff) == CTL_OK;
  // esp32-sdr-trx calls these BB and RF. By the library's own table it's the "BB" one that moves in big steps
  if (ok && coarse != -2) ok = radio_set(ESP_SET_BB_GAIN, coarse < 0 ? ESP_AUTO : (uint32_t)coarse, &eff) == CTL_OK;
  if (ok && fine != -2) ok = radio_set(ESP_SET_RF_GAIN, fine < 0 ? ESP_AUTO : (uint32_t)fine, &eff) == CTL_OK;
  got[0] = (int)(radio_stat(ESP_STAT_FILTER) & 63); got[1] = (int)radio_stat(ESP_STAT_BB_GAIN); got[2] = (int)radio_stat(ESP_STAT_RF_GAIN);
  got[3] = lorat_filter_code();
  return ok;
}
int hw_tone(int spot, int dbm, uint32_t ms, int boost, int32_t *sensor) { return lorat_tone(spot, dbm, ms, boost, sensor); }
uint32_t hw_clock_jumps(void) { uint64_t at; int64_t far; return timer_jumps(&at, &far); }
int hw_temp_x10(void) { return lorat_temp_x10(); }
// How much of each core's stack has never been used: it's filled with a mark at the start, and this counts what's left of it
extern uint32_t _stack0_start, _stack1_start, core0_stack_top, core1_stack_top;
#define STACK_MARK 0x5AC35AC3u
static void mark_stack(uint32_t *from, uint32_t *to) { while (from < to) *from++ = STACK_MARK; }
static uint32_t stack_left(const uint32_t *p, const uint32_t *top) { const uint32_t *q = p; while (q < top && *q == STACK_MARK) q++; return (uint32_t)(q - p) * 4; }
void hw_stats(hw_stats_t *s) {
  memset(s, 0, sizeof *s);
  // Core 0 catches samples and runs the receiver. Over 100 means it can't keep up, and samples are being lost
  s->core0_busy_pct = capture_stat(ESP_STAT_SERVICE_MAX0) / 4608u + feed_receiver_pct();
  static uint32_t asked_ms;
  uint32_t now = hw_ms(), ms = now - asked_ms;                 // rest_cycles would wrap after 4 minutes
  if (asked_ms && ms && ms < 200000) {
    s->core0_rest_pct = (uint32_t)((uint64_t)rest_cycles[0] * 1600 / (ms * 240000ull));
    s->core1_rest_pct = (uint32_t)((uint64_t)rest_cycles[1] * 1600 / (ms * 240000ull));
  }
  asked_ms = now; rest_cycles[0] = rest_cycles[1] = 0;
  s->quarter_us_max = feed.quarter_cycles_max / 240;
  s->quarter_us_avg = feed.quarters ? feed.quarter_cycles_sum / feed.quarters / 240 : 0;
  s->lost_samples = feed.lost;
  uint64_t since = hw_raw() - took_since;
  s->heard_pct = since ? (uint32_t)(feed.took * 100 / since) : 0;   // the rest: breaks, sending, and samples lost
  s->slips = stream_slips;
  s->runs = runs; s->run_fails = run_fails;
  s->stack0_left = stack_left(&_stack0_start, &core0_stack_top); s->stack1_left = stack_left(&_stack1_start, &core1_stack_top);
  lorat_turnround(&s->prep_us, &s->restore_us, &s->prep_max_us, &s->restore_max_us);
  s->late_sends = late_sends; s->sha_hw = sha_hw; s->psram_kb = psram_bytes / 1024;
  s->core1_busy_pct = capture_stat(ESP_STAT_SERVICE_MAX1) / 4608u;   // its longest unit in the last run, of the 460,800 cycles it has
  uint64_t at; int64_t far;
  s->clock_jumps = timer_jumps(&at, &far); s->clock_jump_s = (uint32_t)(at / 16000000u); s->clock_jump_ms = (int32_t)(far / 16000);
  memcpy(s->fail_by, fail_by, sizeof s->fail_by);
  s->fail_lane = last_fail.lane; s->fail_detail = last_fail.detail; s->fail_units = last_fail.units;
}
int hw_selftest(char *why, int cap, void *scratch, int scratch_len) {
  if (!selftest_vectors(why, cap, scratch, scratch_len)) return 0;
  if (!psram_ok) { strncpy(why, "patterns match the vectors, but there's no PSRAM", cap); return 0; }
  if (!radio_ok) { strncpy(why, "patterns match the vectors, but the radio didn't start", cap); return 0; }
  strncpy(why, sha_hw ? "patterns match the vectors (SHA unit)" : "patterns match the vectors (plain C: the SHA unit didn't match)", cap);
  return 1;
}

// ---- the main loop --------------------------------------------------------------------------------------------------
static uint64_t run_started_raw;
static uint32_t prep_guess_raw = RAW_HZ / 25;    // until it's measured: 40 ms to get the transmitter ready (a real board takes 36 to 37)

// Core 0, inside the radio's run (stream_poll): when to stop it for the rest of the board.
RAM void feed_check(void) {
  air_t *a = feed_air;
  uint64_t now = hw_raw();
  uint64_t ran = now - run_started_raw;
  int busy = a && (a->ch.rx.reading || a->expecting);
  if (!busy && ran >= SERIAL_RAW && (serial_rx_pending() || (REG(0x6000001Cu) & 0x3FF))) feed_want_stop = 1;   // from the app, on USB or UART0
  if (a && air_news(a)) feed_want_stop = 1;             // a message has been read: it's dealt with between runs
  if (a ? air_break_ok(a, ran) : ran >= RUN_RAW) feed_want_stop = 1;
  if (a && a->tx_due && (int64_t)(now + prep_guess_raw + RAW_HZ / 200 - a->tx_at) >= 0) feed_want_stop = 1;
}

static void send_due(air_t *a) {
  uint64_t now = hw_raw();
  if ((int64_t)(a->tx_at - now) > (int64_t)(prep_guess_raw + RAW_HZ / 100)) return;   // not yet: listen meanwhile
  start_alive();                                      // an answer takes 3.4 s in slow mode, and can be due before the board has finished starting
  uint32_t c_now = cpu_cycles();
  uint64_t start_raw = (int64_t)(a->tx_at - now) > 0 ? a->tx_at : now + prep_guess_raw;
  uint32_t start_cycle = c_now + (uint32_t)(start_raw - now) * CYCLES_PER_RAW;
  uint32_t end_cycle = 0;
  // the radio comes back from sending tuned to where the answer will be
  int tune = air_tune(a), was = a->tuned;
  if (tune != was && lorat_rx_move(tune, 0)) a->tuned = tune;
  lorat_tx_shift(a->out.at);                 // an answer goes where the caller is listening
  int r = lorat_send((const uint8_t (*)[64])a->out.spots, a->out.nsym, lorat_tx_dbm(), lorat_tx_boost(), a->slow ? SLOW : 1, start_cycle, &end_cycle);
  lorat_tx_shift(0);
  if (r == 1) late_sends++;
  if (r == -1 && a->tuned != was) lorat_rx_move(a->tuned, 1);      // it didn't send, so it didn't tune either
  uint32_t prep_us, back_us, prep_max, back_max;
  lorat_turnround(&prep_us, &back_us, &prep_max, &back_max);
  prep_guess_raw = (prep_max + 3000) / 4;     // the slowest it has been, and 3 ms more, in raw samples
  uint64_t end_raw = r >= 0 ? now + (uint64_t)(end_cycle - c_now) / CYCLES_PER_RAW : hw_raw();
  air_sent(a, start_raw, end_raw);   // deaf while sending and turning round: the gap is added when listening starts again
}

// One run of the radio, and a note of why it stopped if it failed.
static unsigned listen_run(void) {
  unsigned why = capture_run(0);
  if (!why && feed_air && !feed_air->tx_due) feed_drain();
  if (why) {
    fail_by[why < HW_FAILS ? why : 0]++;
    last_fail.why = why; last_fail.lane = capture_stat(ESP_STAT_FAIL_LANE); last_fail.detail = capture_stat(ESP_STAT_DETAIL);
    last_fail.units = capture_stat(ESP_STAT_UNITS0) + capture_stat(ESP_STAT_UNITS1);
  }
  return why;
}
#ifdef LORAT_NO_RADIO
#define REST_TEST_MAX 20000                  // the emulator's timer is only good to a few milliseconds
#else
#define REST_TEST_MAX 200
#endif
// How long does a rest of 100 us really take, in microseconds?
static uint32_t rest_time(void) {
  rest_ok = 1;
  uint64_t t = timer_ticks();
  rest(0, 24000);
  t = timer_ticks() - t;
  rest_ok = 0;
  return (uint32_t)(t / 16);
}
// Listening tried four ways at start-up, 8 runs of up to 50 ms each. From the least to the most: catching the samples only, then with
// the filter, then with the main loop's checks, then all of it with the receiver. The first one that fails says where to look.
// Then all of it again with the cores resting while they wait (rest.h). If that's any worse, they don't rest.
static char listen_note[600] __attribute__((section(".bss2")));
static char *say(char *o, const char *s) { while (*s && o < listen_note + sizeof listen_note - 1) *o++ = *s++; *o = 0; return o; }
static char *say_n(char *o, uint32_t v) {
  char d[11]; int i = 10; d[10] = 0;
  do { d[--i] = (char)('0' + v % 10); v /= 10; } while (v);
  return say(o, d + i);
}
const char *hw_listen_note(void) { return listen_note; }
#ifndef LORAT_NO_RADIO
static unsigned listen_test(air_t *a, int first, int last) {
  static const uint8_t modes[5] = {FEED_NO_FILTER, FEED_NO_POLL, FEED_NO_RECEIVER, FEED_ALL, FEED_ALL};
  static const char *const names[5] = {"catch", "filter", "checks", "all", "resting"};
  char *o = listen_note + strlen(listen_note);
  unsigned good = 0;
  for (int m = first; m <= last; m++) {
    good = 0;
    uint32_t units = 0, busy0 = 0, busy1 = 0;
    last_fail.why = 0;
    feed.lost = 0;                           // the parts without a receiver drop everything: not the board's fault
    for (int k = 0; k < 8; k++) {
      feed_mode = modes[m];
      feed_air = modes[m] == FEED_ALL ? a : 0;
      feed_want_stop = 0;
      run_started_raw = hw_raw();
      if (feed_air && run_started_raw > a->ch.raw) chain_gap(&a->ch, run_started_raw - a->ch.raw);
      if (listen_run() == 0) good++;
      units += capture_stat(ESP_STAT_UNITS0) + capture_stat(ESP_STAT_UNITS1);
      uint32_t s0 = capture_stat(ESP_STAT_SERVICE_MAX0), s1 = capture_stat(ESP_STAT_SERVICE_MAX1);
      if (s0 > busy0) busy0 = s0;
      if (s1 > busy1) busy1 = s1;
    }
    if (m) o = say(o, "; ");
    o = say(o, names[m]); o = say(o, " "); o = say_n(o, good); o = say(o, "/8, "); o = say_n(o, units); o = say(o, " units, busy ");
    o = say_n(o, busy0 / 240); o = say(o, " "); o = say_n(o, busy1 / 240); o = say(o, " us");
    if (modes[m] == FEED_ALL) { o = say(o, ", lost "); o = say_n(o, feed.lost); o = say(o, ", receiver "); o = say_n(o, feed_receiver_pct()); o = say(o, "%"); }
    if (last_fail.why) {
      o = say(o, ", stop "); o = say_n(o, last_fail.why); o = say(o, " lane "); o = say_n(o, last_fail.lane);
      o = say(o, " after "); o = say_n(o, last_fail.units); o = say(o, " at "); o = say_n(o, last_fail.detail & 0xFFFF);
      o = say(o, " "); o = say_n(o, last_fail.detail >> 16);
    }
  }
  feed_mode = FEED_ALL; feed_air = 0;
  memset(fail_by, 0, sizeof fail_by);        // the stats count real listening only
  return good;
}
#endif
extern uint32_t _bss2_start, _bss2_end;
extern void (*__init_array_start[])(void), (*__init_array_end[])(void);
void app_main(void) {
  mark_stack(&_stack0_start, (uint32_t *)__builtin_frame_address(0) - 64);     // well below what's in use now
  mark_stack(&_stack1_start, &core1_stack_top);                                // core 1 hasn't started
  for (uint32_t *p = &_bss2_start; p < &_bss2_end; p++) *p = 0;
  for (void (**f)(void) = __init_array_start; f < __init_array_end; f++) (*f)();   // C++ objects (Ratcomms' router)
  start_begin();       // before anything that could fail
  if (start_skipped(ST_BOOT)) {
    // Even the first steps failed last time: touch nothing more, and say so once a second until it's unplugged or restarted.
    start_done();
    for (;;) {
      serial_write("\n", 1); serial_write(start_note(), strlen(start_note())); serial_write("\n", 1);
      esp_rom_printf("%s\n", start_note());
      delay_us(1000000);
    }
  }
  platform_init();
  start_stage(ST_BOOT);   // platform_init turned the watchdog off
  start_step(1);
  hw_led(0, 0, 0);
  esp_rom_printf("LoRat %s starting\n", LORAT_VERSION);
  if (*start_note()) esp_rom_printf("%s\n", start_note());
#ifndef LORAT_CRASH_AT   // the emulator doesn't reset core 1 on a restart, so its crash tests leave it out
  start_core1();
#endif
  start_stage(ST_PSRAM);
#ifdef LORAT_NO_RADIO
  uint8_t *ps = 0;   // the emulator's build: QEMU has no octal PSRAM either
#else
  uint8_t *ps = 0;
  for (int k = start_setup(); k < PSRAM_SETUPS && !ps && !start_skipped(ST_PSRAM); k++) { start_setup_is(k); ps = psram_start(k); }
#endif
  esp_rom_printf("psram %d\n", ps != 0);
  psram_ok = ps != 0;
  sha_hw = sha_unit_start();
  esp_rom_printf("sha unit %d\n", sha_hw);
  // Before the radio starts, as it writes over the capture banks
  static char why[96];
  int vec = selftest_vectors(why, sizeof why, (void *)CAPTURE_BANK_BASE, 0x10000);
  start_stage(ST_RADIO);
#ifdef LORAT_NO_RADIO
  radio_ok = 0;   // the emulator's build: QEMU has no radio
#else
  radio_ok = !start_skipped(ST_RADIO) && !start_skipped(ST_LISTEN) && radio_init() == ESP_RADIO_OK;
#endif
  uint32_t eff;
  if (radio_ok) radio_ok = radio_set(ESP_SET_RATE, ESP_RATE_16M, &eff) == CTL_OK && radio_set(ESP_SET_WIDTH, 20, &eff) == CTL_OK;
  start_stage(ST_SETTINGS);
  rx_mem_t mem = {{0}, 0, 0, 0, 0, 0, 0};
  void *json = (void *)CAPTURE_BANK_BASE;         // the console's working space. With no PSRAM the radio never starts, so bank 0 is free
  if (psram_ok) {
    // PSRAM: three first-byte tables, the next-byte and "lost" tables, the scores, and the ROM's data during a run
    for (int t = 0; t < SLOTS; t++) mem.tab[t] = ps + (uint32_t)t * PIPS * FIRST;
    mem.next = ps + SLOTS * PIPS * FIRST;
    mem.lost = mem.next + PIPS * NEXT;
    mem.sum = (uint16_t *)(mem.lost + PIPS * LOSTN);
    static uint16_t looks[LOOKSIZE];                // slow mode's last four spectra: small, and read all the time, so not in PSRAM
    mem.looks = looks;
    capture_rom_save = (uint32_t *)(mem.sum + FIRST);
    mem.tone = (uint8_t *)capture_rom_save + 0x4000;
    mem.batch = mem.tone + 0x1000;                  // a batch of patterns on its way to a table: side by side, so the cache holds it
    json = mem.batch + BATCHSIZE;
  }
  // a line on the chip's first serial port, for the bench (the app talks over USB)
  esp_rom_printf("LoRat %s: psram %d, sha unit %d, radio %d, vectors %s\n", LORAT_VERSION, psram_ok, sha_hw, radio_ok, vec ? "pass" : why);
  lorat_init(psram_ok ? &mem : 0, json);
  start_stage(ST_LISTEN);
#ifndef LORAT_NO_RADIO
  unsigned good = 0;
  if (lorat_air() && radio_ok) { start_step(1); good = listen_test(lorat_air(), 0, 3); start_step(2); }
#endif
  // If a core never wakes, the watchdog restarts the board and this part is left out
  if (!start_skipped(ST_REST)) {
    start_stage(ST_REST);
    uint32_t us = rest_time();
    rest_ok = us >= 90 && us <= REST_TEST_MAX;
    esp_rom_printf("rest of 100 us took %u: %s\n", (unsigned)us, rest_ok ? "resting" : "not resting");
#ifndef LORAT_NO_RADIO
    start_step(1);
    if (rest_ok && lorat_air() && radio_ok && listen_test(lorat_air(), 4, 4) < good) rest_ok = 0;
    start_step(2);
#endif
  }
#ifndef LORAT_NO_RADIO
  esp_rom_printf("listening: %s\n", listen_note);
#endif
  uint32_t listening_since = hw_ms();
  feed.took = 0; took_since = hw_raw();
  bool started = false;
  for (;;) {
    if (!started && hw_ms() - listening_since > 5000) { started = true; start_done(); }
    air_t *a = lorat_air();
    // the radio's run: samples go to the receiver until something else needs core 0
    if (a && radio_ok) {
      a->tuned = lorat_rx_spots();                // a new channel or a new group starts from the middle
      int tune = air_tune(a);                     // looking for a partner, or listening to another one
      if (tune != a->tuned && lorat_rx_move(tune, 1)) { a->tuned = tune; }
      feed_air = a;
      feed_want_stop = 0;
      run_started_raw = hw_raw();
      runs++;
      uint64_t now = hw_raw();                    // the time since the last run is caught up on first: it can take a while
      if (now > a->ch.raw) chain_gap(&a->ch, now - a->ch.raw);
      if (listen_run() != 0) run_fails++;
      feed_air = 0;
    } else rest(0, 12000);
    // the console
    int c;
    while ((c = serial_read()) >= 0) { from_uart0 = 0; lorat_serial_byte(c); }
    while ((c = uart0_read()) >= 0) { from_uart0 = 1; lorat_serial_byte(c); }
    // the board, then the protocol and the radio
    lorat_loop();
    a = lorat_air();
    if (!a) continue;
    uint64_t now = hw_raw();
    int budget = 0;
    if (!a->ch.rx.reading && !a->expecting && !a->tx_due && !air_news(a)) budget = air_no_table(a) ? FIRST_GOES : BREAK_GOES;
    if (air_poll(a, now, budget) || a->tx_due) send_due(a);
    // the time the radio wasn't listening is added at the start of the next run (feed_begin)
  }
}
