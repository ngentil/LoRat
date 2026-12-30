// SPDX-License-Identifier: AGPL-3.0-or-later
// What the board logic (lorat.cpp) needs from the chip. main.c gives it on the S3; pc/ gives a simulated board.
#pragma once
#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

uint32_t hw_ms(void);
uint64_t hw_raw(void);                        // the radio's timeline: 250 kHz samples since power-up
uint32_t hw_random(void);                     // the chip's random number generator
void hw_mac(uint8_t mac[6]);
void hw_serial_write(const char *s, int n);   // to the app, over USB
void hw_restart(void);
// pins: an output's level is set before its driver is turned on, so it never glitches on
int hw_pin_ok(int pin);                       // exists on this chip, and isn't one of the N16R8's forbidden pins
void hw_pin_input(int pin, int pull);         // pull: 0 none, 1 up, 2 down
int hw_pin_read(int pin);
void hw_pin_output(int pin, int level);
void hw_pin_release(int pin);                 // back to an input with no pull
void hw_led(uint8_t r, uint8_t g, uint8_t b); // the board's own light (GPIO48 on an N16R8 dev board)
// settings: one block, kept through a power cut (two copies)
int hw_settings_load(char *buf, int cap);     // length, or 0 if there are none
int hw_settings_save(const char *buf, int n); // 1 when saved
// the black box (box.h): 1 MB of flash past the app. off and n in bytes, 256 at a time
#define BOX_PAGES 4096
int hw_box_read(uint32_t off, void *buf, int n);
// Two firmwares (chip.c): the one running, and the other slot
#define SLOT_BYTES 0x200000u
int slot_now(void); int slot_trial(void); int slot_try(void); int slot_judge(int good);
int slot_write(uint32_t off, const void *data, int n); int slot_read(int which, uint32_t off, void *data, int n);
int slot_sha(int which, uint32_t len, uint8_t *out);
uint32_t slot_len(int which);                  // how long the firmware in it is, 0 if there isn't one
int32_t hw_unpack(uint8_t *to, uint32_t room, const uint8_t *from, uint32_t n, void *work, uint32_t workroom);   // raw deflate: what came out, or below 0
int hw_box_write(uint32_t off, const void *buf, int n, int erase);   // erase: clear the 4 KB that starts here first
// the radio
int hw_radio_ok(void);
int hw_psram_ok(void);
#define HW_FAILS 10
const char *hw_listen_note(void);             // the listening test at start-up. "" if there wasn't one
const char *hw_start_note(void);              // where the last start stopped, if it did (start.h). "" if it didn't
int hw_set_channel(uint32_t want_hz, uint32_t *fc_hz);   // 1 if it's allowed and set
int hw_set_gain(int gain);             // how hard the radio listens: a table index, about 1 dB a step from 35 to 76
// For tests: the receive filter's code (0 widest, 60 narrowest) and the two gain stages, -1 to leave one to the gain table, -2 for no change. Not saved.
// got: the filter's code, the coarse stage, the fine stage, and the library's own filter code for a 20 MHz channel
int hw_receiver(int filter, int coarse, int fine, int got[4]);
int hw_tone(int spot, int dbm, uint32_t ms, int boost, int32_t *sensor);
int hw_temp_x10(void);
// numbers the board keeps about itself, for the app's stats page
typedef struct {
  uint32_t core0_busy_pct, core1_busy_pct, quarter_us_max, quarter_us_avg, lost_samples, heard_pct, slips, runs, run_fails;
  uint32_t core0_rest_pct, core1_rest_pct;      // how much of the time each core has slept since the last time this was asked
  uint32_t prep_us, restore_us, prep_max_us, restore_max_us, late_sends, sha_hw, psram_kb;
  uint32_t stack0_left, stack1_left;            // bytes of each core's stack that have never been used
  uint32_t clock_jumps, clock_jump_s;           // times the chip's timer has jumped, and how long the board had been up at the last one
  int32_t clock_jump_ms;                        // how far the last one went: below 0 is back
  uint32_t fail_by[10], fail_lane, fail_detail, fail_units;   // why the radio's runs failed (ESP_FAIL_*, control.h), and the last one
} hw_stats_t;
void hw_stats(hw_stats_t *s);
uint32_t hw_clock_jumps(void);
int hw_selftest(char *why, int cap, void *scratch, int scratch_len);   // 1 if the board's own checks pass

#ifdef __cplusplus
}
#endif
