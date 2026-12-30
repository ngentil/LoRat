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
// Crystals drift, by hundreds of Hz as a board warms up from sending. So bytes after the first are read at the shift so far and half a spot
// either side, and an answer's first byte, which has no listen-up in front of it, at up to 6 half spots either way (1.4 kHz).
#define SIDES 3
#define SIDES_ANSWER 7
#define LOSTN (5 * 512)               // the first byte after "lost": message 0, any of 5 tries
#define MAXLEN 64
#define BINS (SPOTS + LANES)          // spots, and room to shift
#define LOUD_KNEE 192                 // loudness in 8 bits: 128 is as loud as usual, 16 steps to a doubling up to here, and 4 above
#define ALIGNED __attribute__((aligned(16)))

typedef struct { uint32_t h[8]; uint8_t buf[64]; uint32_t len; } sha_t;
typedef struct { sha_t in, out; } hmac_t;   // the key, already mixed in

void sha_block(uint32_t *h, const uint8_t *p);
extern void (*rx_sha_block)(uint32_t *h, const uint8_t *p);   // sha_block, or a chip's SHA unit that gives the same answers
void hmac_key(hmac_t *k, const uint8_t *key, size_t n);
void pattern(const hmac_t *k, const sha_t *prefix, const char *rest, size_t n, uint8_t *spots);

// The tables live in the extra memory on a board. tab: SLOTS of PIPS x FIRST (640 KB each). next: PIPS x NEXT (32 KB).
// lost: PIPS x LOSTN (160 KB). Row p of a table holds every pattern's p-th spot.
// Big memory the receiver is given: PSRAM on a board. sum: one score per first-byte pattern while a message is read.
// looks: the last four pips' spectra, for slow mode (LOOKSIZE values; 0 if it's never used).
// tone: rx_tone's working space (TONESIZE bytes, lined up to 4; 0 if it's never used).
#define TONE_SIDE 106                   // spots looked at each side of the middle: +-48.5 kHz
#define TONE_ALL (4 * TONE_SIDE + 3)    // half spots, and one more at each end
#define TONESIZE (TONE_ALL * 5)
#define LOOKSIZE (4 * 2 * BINS)
// batch: patterns on their way to a table (BATCHSIZE bytes, lined up to 64; 0 if rx_table_go is never used).
#define BATCH 32                        // patterns in a batch: one line of the S3's data cache in each row of a table
#define BATCHSIZE (BATCH * PIPS)
#define GO_PATTERNS 8                   // patterns worked out in one go
typedef struct { uint8_t *tab[SLOTS], *next, *lost; uint16_t *sum, *looks; uint8_t *tone, *batch; } rx_mem_t;

// One pip's points to add to every pattern's score: up to 10,240 of them. With defer set, the board's other core does it a piece at a time.
typedef struct {
  volatile uint32_t want, done, busy; // rows asked for, rows finished, and a piece is being worked on this moment
  uint32_t at, n, fresh;              // fresh: the scores start from nothing
  uint16_t *sum; const uint8_t *spots; const uint16_t *points;
} rx_row_t;

typedef struct {
  uint16_t acc[STEPS][CALLS][PIPS][2][LANES] ALIGNED;   // listening: the scores so far. First, so that a board can place it (lorat.ld)
  hmac_t key;                         // the key messages, answers and listen-ups are made with now (a session key, often)
  hmac_t lkey;                        // the pair's own key: "lost", the bytes after it, and their answers (slot 0)
  char names[24];                     // "tx>rx": who sends the messages this receiver hears
  uint32_t slot;                      // this board's time slot
  // sound
  int16_t ring[SAMP * 2][2] ALIGNED;  // the last pip, kept twice so it can be read in one go
  int peak[4];                        // the biggest sample in each quarter of it
  int at;                             // where the next sample goes
  int tick;                           // quarter pips since the start
  int slow;                           // slow mode: every pip is held four times as long, and so is everything counted in ticks
  int16_t tone_n, tone_not;           // rx_tone: how many pips are added up, and with skip, a place to leave out too, in half spots (0: none)
  int tone_tick;                      // when the last pip was added
  int sub;                            // slow mode: quarters of a normal pip taken towards the next tick
  int spectra;                        // worked out since the start, up to 2000: is "usual" settled?
  int16_t usual[2][BINS] ALIGNED;             // how loud each bin usually is, x16. [0]: on the spots, [1]: half way between
  uint8_t loud[2][BINS] ALIGNED;              // how loud it is now, against that
  uint16_t points[SPOTS];             // score for each spot, for the row being added up
  // listening
  uint8_t call[CALLS][PIPS];
  uint16_t worth[2][BINS + 16] ALIGNED;   // score for every bin
  int best, bslot, bshift, btick, wait;
  // reading bytes
  int reading, pip, pos, number, attempt, done, known;
  // The work of reading, in small pieces (rx_work). With defer set the caller does them when it has time: a radio can't wait 10 ms
  int defer, phase, work_i, best_b, finish;
  int npip, row, base, fresh;         // pips heard since btick, the next one to add up, the first of this byte, none added yet
  int side;                           // the row is added up at several shifts, one after the other: which is next (see SIDES)
  uint8_t got[PIPS];                  // which of the last 64 pips were heard
  rx_row_t job;
  sha_t pre;                          // the start of the next byte's patterns, already mixed in
  int answer;                         // what was read (done bytes in msg) was an answer, not a message
  uint32_t rslot;                     // the time slot of what's being read (0 after "lost")
  char kind[8];                       // "data", or "answer" while reading an answer
  char ctx[2 * MAXLEN + 2];           // answers only: the message they answer, in hex, then "."
  uint8_t msg[MAXLEN];
  rx_mem_t mem;
  uint32_t tabslot[SLOTS];            // which slot each first-byte table is for; 0 = none yet
  int16_t tabcols[SLOTS];             // how many of its columns can be used so far (FIRST: it's finished). They're in the order they're
                                      // needed: the first message of a slot, in each of its tries, then the second message
  int16_t first_n;                    // the columns in use for the first byte being read
  int8_t held;                        // mem.batch is full, and goes into its table next (rx_table_go)
  int8_t lost_ready;                  // the table for "lost" has been worked out for this key
  int heard_listen, heard_lost, weak, notable;   // listen-ups and "lost" heard, bytes not clear enough, first bytes with no table
  int last_score;                     // the score of the last byte read, for signal reports
  uint32_t looked, bursts;            // looks at the band, and those where all of it was 3 dB or more louder than usual. Counted, never used here
} rx_t;

#ifdef __XTENSA__
#define RX_BARRIER() __asm__ volatile("memw" ::: "memory")
#else
#define RX_BARRIER() __asm__ volatile("" ::: "memory")
#endif
#define ROW_PIECE 128
static inline __attribute__((always_inline)) void rx_row_piece(rx_row_t *w) {
  if (w->want == w->done) return;
  w->busy = 1; RX_BARRIER();
  if (w->want != w->done) {           // still wanted (row_cancel)
    uint32_t i = w->at, e = i + ROW_PIECE, fresh = w->fresh;
    uint16_t *sum = w->sum; const uint8_t *spots = w->spots; const uint16_t *points = w->points;
    if (e > w->n) e = w->n;
    if (fresh) for (; i < e; i++) sum[i] = points[spots[i]];
    else for (; i < e; i++) sum[i] += points[spots[i]];
    w->at = e;
    RX_BARRIER();
    if (e == w->n) w->done = w->want;
  }
  RX_BARRIER(); w->busy = 0;
}

void rx_init(rx_t *r, const rx_mem_t *mem, const uint8_t *key, size_t n, const char *names, uint32_t slot);
void rx_rekey(rx_t *r, const uint8_t *key, size_t n);           // a new key: listen-ups again, first-byte tables marked empty
void rx_lost_key(rx_t *r, const uint8_t *key, size_t n);        // the pair's key, for "lost" (rx_init sets both to the same)
void rx_set_slot(rx_t *r, uint32_t slot);                       // the clock moved on: listen-ups for the new slots
void rx_first(rx_t *r, int t, uint32_t slot, int from, int to); // work out table t for this slot, groups from..to of 20
// One small piece of table t (LOST: the one for "lost"), for a board that has little time at once. next: patterns worked out so far, 0 to
// start. It either works out GO_PATTERNS more, or copies a full batch into the table. 1: the table is finished.
int rx_table_go(rx_t *r, int t, uint32_t slot, int *next);
void rx_set_slow(rx_t *r, int slow);                            // slow mode on or off: needs mem.looks. Starts listening again
void rx_skip(rx_t *r, int n);                                   // n ticks weren't heard: keep the count, and what's been heard so far
void rx_lost(rx_t *r);                                          // the table for the first byte after "lost", once a key
int rx_work(rx_t *r);                                           // one small piece of the work of reading. 0: nothing to do now
// Read an answer at a known time: tick is where its first symbol starts, in quarter pips, and shift is the shift found when
// the message came in. msg is the message it answers. The answer's patterns are worked out here, so call it a little early.
void rx_expect(rx_t *r, int tick, int shift, uint32_t slot, int number, int attempt, const uint8_t *msg, int len);
void rx_quarter(rx_t *r, const int16_t (*x)[2]);                // 64 new samples
void take(rx_t *r, const int16_t (*x)[2]);
void spectrum(rx_t *r);
void rank_all(rx_t *r, int half);
// The loudness test: is there one steady tone, whatever its frequency? Call it once a pip. It adds up TONE_PIPS pips (more in slow mode), then keeps
// the clearest so far in best. A message's hopping tones don't count, however loud: the tone has to stay put.
#define TONE_PIPS 32
#define TONE_PIPS_SLOW 256
typedef struct { int halves, db10, noise10; } tone_t;    // half spots from the middle; tone and noise in tenths of a dB below full scale. noise10 0: nothing yet
// The resampler rounds down, which on a quiet radio, a few steps high, shows as a steady tone right in the middle. With skip set, anything within
// TONE_SKIP half spots (1.4 kHz) of the middle is left out. A partner that close is heard without looking for its tone.
#define TONE_SKIP 6
#define TONE_GAP 64                     // ticks: longer than a break or a change of frequency, shorter than sending anything
void rx_tone(rx_t *r, tone_t *best, int skip);
void rank_spots(rx_t *r, int shift);
void add_listen(rx_t *r, int step, int pip);
void add_bytes(uint16_t *sum, const uint8_t *row, const uint16_t *points, int n);
int resample(const int16_t (*in)[2], int n, int16_t (*out)[2], int16_t (*hist)[32]);
// 32 samples straight from the radio, whose spectrum is mirrored: turned round, moved down by a quarter of the sample rate, and
// resampled to 15. turn: where the quarter turns have got to at the first sample (0 to 3).
void resample_radio(const int16_t (*in)[2], int turn, int16_t (*out)[2], int16_t (*hist)[32]);

// Parts with a version for the S3's vector unit (s3.S) and one in plain C (plain.c). They must give the same answers.
void v_fft512(int16_t (*x)[2], const int16_t (*w)[2]);          // all but the first stage. Whole numbers, halved at every stage. Out of order
void v_window(int16_t (*to)[2], const int16_t (*from)[2], int times);   // 256 samples x times and 256 zeros, put through the FFT's first stage
void v_fir15(const int16_t (*x)[56], const int16_t (*taps)[16], int16_t (*out)[2]);   // 15 outputs of 16 multiply-adds, >> 15
void v_turn32(const int16_t (*in)[2], int turn, int16_t (*x)[56]);   // see resample_radio. To x[0] + 16 and x[1] + 16
int v_take(int16_t (*a)[2], int16_t (*b)[2], const int16_t (*x)[2]);   // 64 samples to both places. Gives the biggest, or 1
void v_levels(const int16_t *db, int16_t *usual, uint8_t *loud);   // BINS bins: how loud against usual, and move usual along
void v_add_rows(uint16_t *acc, const uint8_t *spots, const uint16_t *worth, int n);   // n pips, going back a row each time
