// SPDX-License-Identifier: AGPL-3.0-or-later
// LoRat receiver, draft. Plain C, no chip-specific code, so the same file runs on a PC and on an ESP32-S3.
#pragma once
#include <stdint.h>
#include <stddef.h>

#define PIPS 64
#define SPOTS 128
#define SAMP 256                      // samples in a pip after resampling: 117.1875 kHz, so FFT bins sit exactly on the spots
#define STEPS 4                       // start times tried in each pip
#define SHIFTS 19                     // half-spot shifts tried: 9 either side, about +-2 kHz
#define SLOTS 3
#define FIRST (4 * 5 * 512)           // 4 message numbers x 5 tries x 256 bytes x more or last
#define NEXT 512
#define MAXLEN 64
#define BINS (SPOTS + 2 * 5)          // spots, and room to shift

typedef struct { uint32_t h[8]; uint8_t buf[64]; uint32_t len; } sha_t;
typedef struct { sha_t in, out; } hmac_t;   // the key, already mixed in

void sha_block(uint32_t *h, const uint8_t *p);
void hmac_key(hmac_t *k, const uint8_t *key, size_t n);
void pattern(const hmac_t *k, const sha_t *prefix, const char *rest, size_t n, uint8_t *spots);

typedef struct {
  hmac_t key;
  char names[24];                     // "tx>rx"
  uint32_t slot;                      // this board's time slot
  // sound
  float ring[SAMP * 2][2];            // the last pip, kept twice so it can be read in one go
  int at;                             // where the next sample goes
  int tick;                           // quarter pips since the start
  int16_t usual[2][BINS];             // how loud each bin usually is, x16
  uint8_t loud[2][BINS];              // how loud it is now, against that
  uint16_t points[SPOTS];             // score for each spot this pip
  // listening
  uint8_t call[SLOTS][PIPS];
  uint16_t acc[STEPS][SLOTS][SHIFTS][PIPS];
  int best, bslot, bshift, btick, wait;
  // reading bytes
  int reading, pip, pos, number, attempt, done;
  uint8_t msg[MAXLEN];
  uint16_t sum[FIRST];
  uint8_t *pats;                      // PIPS rows of FIRST spots: 640 KB, in the extra memory
  int coarse;                         // listen at every other start time only: half the work
  int heard_listen, weak;             // for tests: listen-ups heard, bytes not clear enough
} rx_t;

void fft256(float (*x)[2]);
void rx_init(rx_t *r, uint8_t *pats, const uint8_t *key, size_t n, const char *names, uint32_t slot);
void rx_first(rx_t *r, uint32_t slot, int from, int to);        // work out the first-byte patterns, a few at a time
void rx_next(rx_t *r, uint32_t slot);
void rx_quarter(rx_t *r, const float (*x)[2]);                  // 64 new samples
void spectrum(rx_t *r, int half);
void rank_spots(rx_t *r, int shift);
void add_listen(rx_t *r, int step, int pip);
void add_bytes(uint16_t *sum, const uint8_t *row, const uint16_t *points, int n);
int resample(const int16_t (*in)[2], int n, float (*out)[2], int *phase, float (*hist)[2]);
