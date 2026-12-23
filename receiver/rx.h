// SPDX-License-Identifier: AGPL-3.0-or-later
// LoRat receiver, draft. Plain C, no chip-specific code, so the same file runs on a PC and on an ESP32-S3.
#pragma once
#include <stdint.h>
#include <stddef.h>

#define PIPS 64
#define SPOTS 128
#define SAMP 256                      // samples in a pip after resampling: 117.1875 kHz, so FFT bins sit exactly on the spots
#define STEPS 4                       // start times tried in each pip
#define LANES 16                      // shifts tried at once by the chip's vector unit
#define SHIFTS (2 * LANES)            // half-spot shifts tried: -16 to 15, about +-3.5 kHz
#define SLOTS 3
#define FIRST (4 * 5 * 512)           // 4 message numbers x 5 tries x 256 bytes x more or last
#define NEXT 512
#define MAXLEN 64
#define BINS (SPOTS + LANES)          // spots, and room to shift
#define ALIGNED __attribute__((aligned(16)))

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
  int16_t ring[SAMP * 2][2] ALIGNED;  // the last pip, kept twice so it can be read in one go
  int peak[4];                        // the biggest sample in each quarter of it
  int at;                             // where the next sample goes
  int tick;                           // quarter pips since the start
  int16_t usual[2][BINS];             // how loud each bin usually is, x16. [0]: on the spots, [1]: half way between
  uint8_t loud[2][BINS];              // how loud it is now, against that
  uint16_t points[SPOTS];             // score for each spot this pip
  // listening
  uint8_t call[SLOTS][PIPS];
  uint16_t worth[2][BINS + 16] ALIGNED;   // score for every bin
  uint16_t acc[STEPS][SLOTS][PIPS][2][LANES] ALIGNED;
  int best, bslot, bshift, btick, wait;
  // reading bytes
  int reading, pip, pos, number, attempt, done;
  uint8_t msg[MAXLEN];
  uint16_t sum[FIRST];
  uint8_t *pats;                      // PIPS rows of FIRST spots: 640 KB, in the extra memory
  int heard_listen, weak;             // for tests: listen-ups heard, bytes not clear enough
} rx_t;

void rx_init(rx_t *r, uint8_t *pats, const uint8_t *key, size_t n, const char *names, uint32_t slot);
void rx_first(rx_t *r, uint32_t slot, int from, int to);        // work out the first-byte patterns, a few at a time
void rx_next(rx_t *r, uint32_t slot);
void rx_quarter(rx_t *r, const int16_t (*x)[2]);                // 64 new samples
void take(rx_t *r, const int16_t (*x)[2]);
void spectrum(rx_t *r);
void rank_all(rx_t *r, int half);
void rank_spots(rx_t *r, int shift);
void add_listen(rx_t *r, int step, int pip);
void add_bytes(uint16_t *sum, const uint8_t *row, const uint16_t *points, int n);
int resample(const int16_t (*in)[2], int n, int16_t (*out)[2], int16_t (*hist)[32]);

// Parts with a version for the S3's vector unit (s3.S) and one in plain C (plain.c). They must give the same answers.
void v_fft512(int16_t (*x)[2], const int16_t (*w)[2]);          // whole numbers, halved at every stage. Out of order
void v_window(int16_t (*to)[2], const int16_t (*from)[2], int times);   // 256 samples x times, then 256 zeros
int v_dot16(const int16_t *x, const int16_t *taps);             // 16 multiply-adds, >> 15
void v_add_rows(uint16_t *acc, const uint8_t *spots, const uint16_t *worth, int n);   // n pips, going back a row each time
