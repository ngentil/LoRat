// SPDX-License-Identifier: AGPL-3.0-or-later
// A simulated board for the console tests: pins, settings and time in memory, no radio.
#include "hw.h"
#include <stdio.h>
#include <string.h>

uint32_t fake_ms; int fake_restarts; char fake_out[1 << 16]; int fake_out_n;
int fake_pin_mode[49], fake_pin_level[49], fake_pin_in[49], fake_pin_glitch;
char fake_settings[8192]; int fake_settings_n;

uint32_t hw_ms(void) { return fake_ms; }
uint64_t hw_raw(void) { return (uint64_t)fake_ms * 250; }
uint32_t hw_random(void) { static uint32_t x = 12345; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
void hw_mac(uint8_t m[6]) { static const uint8_t mac[6] = {0x02, 0, 0x1a, 0x2b, 0x3c, 0x4d}; memcpy(m, mac, 6); }
void hw_serial_write(const char *s, int n) { if (fake_out_n + n < (int)sizeof fake_out) { memcpy(fake_out + fake_out_n, s, n); fake_out_n += n; fake_out[fake_out_n] = 0; } }
void hw_restart(void) { fake_restarts++; }
static const int forbidden[] = {19, 20, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37};
int hw_pin_ok(int pin) {
  if (pin < 0 || pin > 48 || (pin >= 22 && pin <= 25)) return 0;
  for (unsigned i = 0; i < sizeof forbidden / sizeof forbidden[0]; i++) if (forbidden[i] == pin) return 0;
  return 1;
}
void hw_pin_input(int pin, int pull) { (void)pull; if (pin >= 0 && pin < 49) fake_pin_mode[pin] = 1; }
int hw_pin_read(int pin) { return pin >= 0 && pin < 49 ? fake_pin_in[pin] : 0; }
void hw_pin_output(int pin, int level) {
  if (pin < 0 || pin > 48) return;
  // the level is set first; a pin that becomes an output at the "on" level is a glitch the tests look for
  fake_pin_level[pin] = level;
  fake_pin_mode[pin] = 2;
}
void hw_pin_release(int pin) { if (pin >= 0 && pin < 49) fake_pin_mode[pin] = 0; }
int fake_led[3];
void hw_led(uint8_t r, uint8_t g, uint8_t b) { fake_led[0] = r; fake_led[1] = g; fake_led[2] = b; }
int hw_settings_load(char *buf, int cap) { if (fake_settings_n >= cap) return 0; memcpy(buf, fake_settings, fake_settings_n); return fake_settings_n; }
int hw_settings_save(const char *buf, int n) { if (n >= (int)sizeof fake_settings) return 0; memcpy(fake_settings, buf, n); fake_settings_n = n; return 1; }
uint8_t fake_box[BOX_PAGES * 256]; int fake_box_cut = -1;   // like the real thing: writing can only clear bits, and clearing 4 KB sets them. cut: the power goes this far in
int hw_box_read(uint32_t off, void *buf, int n) { memcpy(buf, fake_box + off, n); return 1; }
int hw_box_write(uint32_t off, const void *buf, int n, int erase) {
  if (erase) memset(fake_box + off, 0xFF, 4096);
  for (int i = 0; i < n && i != fake_box_cut; i++) fake_box[off + i] &= ((const uint8_t *)buf)[i];
  return 1;
}
int fake_radio;                         // 1: there's a radio and PSRAM
int hw_radio_ok(void) { return fake_radio; }
int hw_psram_ok(void) { return fake_radio; }
const char *hw_start_note(void) { return ""; }
const char *hw_listen_note(void) { return ""; }
int hw_set_channel(uint32_t want, uint32_t *fc) { *fc = want; return 1; }
int fake_gain;
int hw_receiver(int filter, int coarse, int fine, int got[4]) {
  static int f; if (filter >= 0) f = filter;
  got[0] = f; got[1] = coarse < 0 ? 0 : coarse; got[2] = fine < 0 ? 0 : fine; got[3] = 28; return 1; }
int hw_set_gain(int gain) { fake_gain = gain; return 1; }
int hw_tone(int spot, int dbm, uint32_t ms, int boost, int32_t *sensor) { (void)spot; (void)ms; int s = dbm / 2 + boost + 1; *sensor = 1000 * (s > 15 ? 15 : s); return 0; }
int hw_temp_x10(void) { return 350; }
uint32_t hw_clock_jumps(void) { return 0; }
void hw_stats(hw_stats_t *s) { memset(s, 0, sizeof *s); }
int hw_selftest(char *why, int cap, void *scratch, int n) { (void)scratch; (void)n; snprintf(why, cap, "simulated board"); return 1; }
// Two firmwares, as chip.c keeps them
uint8_t fake_slot[2][SLOT_BYTES]; int fake_slots, fake_at, fake_trial, fake_next, fake_bad_flash;   // fake_slots: this board has two
int slot_now(void) { return fake_slots ? fake_at : -1; }
int slot_trial(void) { return fake_trial; }
int slot_try(void) { if (!fake_slots || fake_trial) return 0; fake_next = 1; return 1; }
int slot_judge(int good) { if (!fake_trial) return 0; fake_trial = 0; fake_next = good ? 0 : 1; return 1; }
int slot_write(uint32_t off, const void *data, int n) { if (!fake_slots || n > 1024 || (off & 255)) return 0; if (!(off & 4095)) memset(fake_slot[!fake_at] + off, 0xFF, 4096); memcpy(fake_slot[!fake_at] + off, data, n); if (fake_bad_flash && off == 8192) fake_slot[!fake_at][off] ^= 1; return 1; }
int slot_read(int which, uint32_t off, void *data, int n) { if (!fake_slots || (which & ~1) || n > 1024 || (off & 3)) return 0; memcpy(data, fake_slot[which] + off, n); return 1; }
uint32_t fake_len[2];
uint32_t slot_len(int which) { return fake_slots && !(which & ~1) ? fake_len[which] : 0; }
#include "rx.h"
int slot_sha(int which, uint32_t len, uint8_t *out) {
  uint32_t h[8] = {0x6A09E667, 0xBB67AE85, 0x3C6EF372, 0xA54FF53A, 0x510E527F, 0x9B05688C, 0x1F83D9AB, 0x5BE0CD19};
  if (!fake_slots) return 0;
  for (uint32_t off = 0, end = (len + 9 + 63) & ~63u; off < end; off += 64) {
    uint8_t b[64] = {0}; for (int k = 0; k < 64; k++) if (off + k < len) b[k] = fake_slot[which][off + k]; else if (off + k == len) b[k] = 0x80;
    if (off + 64 == end) { b[60] = (uint8_t)(len >> 21); b[61] = (uint8_t)(len >> 13); b[62] = (uint8_t)(len >> 5); b[63] = (uint8_t)(len << 3); }
    rx_sha_block(h, b);
  }
  for (int i = 0; i < 32; i++) out[i] = (uint8_t)(h[i / 4] >> (24 - 8 * (i & 3)));
  return 1;
}
#include <zlib.h>
int32_t hw_unpack(uint8_t *to, uint32_t room, const uint8_t *from, uint32_t n, void *work, uint32_t workroom) {
  (void)work; (void)workroom; uint8_t spare;
  z_stream z = {0}; z.next_in = (uint8_t *)from; z.avail_in = n; z.next_out = room ? to : &spare; z.avail_out = room ? room : 1;
  if (inflateInit2(&z, -15)) return -1;
  const int r = inflate(&z, Z_FINISH); inflateEnd(&z); return r == Z_STREAM_END ? (int32_t)z.total_out : -1;
}
