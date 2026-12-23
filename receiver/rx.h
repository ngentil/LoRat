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
#define SLOTS 3                       // this time slot and one either side
#define LOST SLOTS                    // the listen row for "lost", which has no time slot (slot 0)
#define CALLS (SLOTS + 1)             // listen-ups listened for: three slots and "lost"
#define FIRST (4 * 5 * 512)           // 4 message numbers x 5 tries x 256 bytes x more or last
#define NEXT 512
#define LOSTN (5 * 512)               // the first byte after "lost": message 0, any of 5 tries
#define MAXLEN 64
#define BINS (SPOTS + LANES)          // spots, and room to shift
#define RECENT 40                     // pips of listening kept in fast memory. The rest is only read when these look like a listen-up
#define EARLY 20                      // pips a pattern is checked on first. Only the ones that do well are checked on all 64
#define KEEPERS 1024                  // room for those. About 1 in 25 get through, so 400 of 10,240
#define ALIGNED __attribute__((aligned(16)))

typedef struct { uint32_t h[8]; uint8_t buf[64]; uint32_t len; } sha_t;
typedef struct { sha_t in, out; } hmac_t;   // the key, already mixed in

void sha_block(uint32_t *h, const uint8_t *p);
extern void (*rx_sha_block)(uint32_t *h, const uint8_t *p);   // sha_block, or a chip's SHA unit that gives the same answers
void hmac_key(hmac_t *k, const uint8_t *key, size_t n);
void pattern(const hmac_t *k, const sha_t *prefix, const char *rest, size_t n, uint8_t *spots);

// The tables live in the extra memory on a board. tab: SLOTS of FIRST patterns (640 KB each). next: NEXT patterns (32 KB).
// lost: LOSTN patterns (160 KB). A pattern's 64 spots sit together, so checking one is one or two short reads.
// old: OLDSIZE bytes, the last 64 pips of listening.
#define OLDSIZE (STEPS * PIPS * 2 * BINS)
typedef struct { uint8_t *tab[SLOTS], *next, *lost, *old; } rx_mem_t;

typedef struct {
  hmac_t key;                         // the key messages, answers and listen-ups are made with now (a session key, often)
  hmac_t lkey;                        // the pair's own key: "lost", the bytes after it, and their answers (slot 0)
  char names[24];                     // "tx>rx": who sends the messages this receiver hears
  uint32_t slot;                      // this board's time slot
  // sound
  int16_t ring[SAMP * 2][2] ALIGNED;  // the last pip, kept twice so it can be read in one go
  int peak[4];                        // the biggest sample in each quarter of it
  int at;                             // where the next sample goes
  int tick;                           // quarter pips since the start
  int16_t usual[2][BINS] ALIGNED;     // how loud each bin usually is, x16. [0]: on the spots, [1]: half way between
  uint8_t loud[2][BINS];              // how loud it is now, against that
  // listening
  uint8_t call[CALLS][PIPS];
  int since;                          // quarter pips listened to without a break
  union {                             // it listens or it reads, never both
    uint8_t worth[STEPS][RECENT][2][BINS] ALIGNED;   // listening: what every bin was worth, for the last pips (scores / 16)
    uint8_t points[2 * PIPS][SPOTS];  // reading: what every spot is worth, this symbol and the next (scores / 2)
  };
  int best, bslot, bshift, btick, wait;
  // reading bytes
  int reading, got, base, pos, number, attempt, done, known;
  int answer;                         // what was read (done bytes in msg) was an answer, not a message
  int made, tried, kept, checked, sure, top, topat;   // how far the work on this symbol has got (rx_work)
  uint16_t keep[KEEPERS], early[KEEPERS];             // patterns that did well early, and their scores then
  int hint;                           // the message number most likely to come next
  uint32_t rslot;                     // the time slot of what's being read (0 after "lost")
  char kind[8];                       // "data", or "answer" while reading an answer
  char ctx[2 * MAXLEN + 2];           // answers only: the message they answer, in hex, then "."
  uint8_t msg[MAXLEN];
  rx_mem_t mem;
  uint32_t tabslot[SLOTS];            // which slot each first-byte table holds; 0 = none yet
  int lost_ready;                     // the table for "lost" has been worked out for this key
  int heard_listen, heard_lost, weak, notable;   // listen-ups and "lost" heard, bytes not clear enough, first bytes with no table
  int last_score;                     // the score of the last byte read, for signal reports
} rx_t;

void rx_init(rx_t *r, const rx_mem_t *mem, const uint8_t *key, size_t n, const char *names, uint32_t slot);
void rx_rekey(rx_t *r, const uint8_t *key, size_t n);           // a new key: listen-ups again, first-byte tables marked empty
void rx_lost_key(rx_t *r, const uint8_t *key, size_t n);        // the pair's key, for "lost" (rx_init sets both to the same)
void rx_set_slot(rx_t *r, uint32_t slot);                       // the clock moved on: listen-ups for the new slots
void rx_first(rx_t *r, int t, uint32_t slot, int from, int to); // work out table t for this slot, patterns from..to of FIRST
void rx_lost(rx_t *r);                                          // the table for the first byte after "lost", once a key
// Read an answer at a known time: tick is where its first symbol starts, in quarter pips, and shift is the shift found when
// the message came in. msg is the message it answers. The answer's patterns are worked out a few at a time as it comes in.
void rx_expect(rx_t *r, int tick, int shift, uint32_t slot, int number, int attempt, const uint8_t *msg, int len);
void rx_quarter(rx_t *r, const int16_t (*x)[2]);                // 64 new samples
void rx_deaf(rx_t *r);                                          // samples were missed: a listen-up half heard is no use now
// Parts of rx_quarter, here so the bench can time them
void take(rx_t *r, const int16_t (*x)[2]);
void spectrum(rx_t *r);
void loud(rx_t *r, int half, int from, int n, const uint8_t *score, uint8_t *worth);   // bins from..from+n
void hear_quarter(rx_t *r);
int rx_work(rx_t *r);                                           // the next small piece of reading. 0: nothing to do yet
int resample(const int16_t (*in)[2], int n, int16_t (*out)[2], int16_t (*hist)[32]);

// Parts with a version for the S3's vector unit (s3.S) and one in plain C (plain.c). They must give the same answers.
void v_fft512(int16_t (*x)[2], const int16_t (*w)[2]);          // stages 2 to 9, whole numbers, halved at each one. Out of order
void v_window(int16_t (*to)[2], const int16_t (*from)[2], int times);   // 256 samples x times / 2, twice: what stage 1 makes of 256 samples and 256 zeros
// Splits 32 new samples into I (x + 16) and Q (x + 72), then 15 outputs of 16 multiply-adds each, >> 15. at: where each one starts, in bytes
void v_resample(int16_t (*out)[2], int16_t *x, const int16_t (*in)[2], const int16_t *taps, const uint8_t *at);
int v_take(int16_t (*to)[2], const int16_t (*from)[2]);         // copies 64 samples to to, and to + 256. The biggest number in them, 1 or more
// Adds up n rows for all 32 shifts, wrapping from end to base. 1 if any total is over the mark.
int v_sum_rows(int16_t *total, const uint8_t *row, const uint8_t *spots, int n, const uint8_t *base, const uint8_t *end, int mark);
void v_levels(int16_t *db, const uint16_t *at, const int16_t (*x)[2], int n);     // rough log2 of each bin's power: 16 steps to a doubling
void v_against(uint8_t *l, int16_t *usual, const int16_t *db, int n, int less);  // how loud against usual, 128 = the same. n: a multiple of 16
void v_rank(uint8_t *worth, const uint8_t *l, int n, const uint8_t *score);      // ranks n levels (a multiple of 4), and what each place is worth
void v_early(uint16_t *score, const uint8_t *spots, const uint8_t (*points)[SPOTS], int n);   // n patterns over their first EARLY pips
int v_late(const uint8_t *spots, const uint8_t (*points)[SPOTS]);                // one pattern over the rest
