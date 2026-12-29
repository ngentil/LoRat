// SPDX-License-Identifier: AGPL-3.0-or-later
// Between the protocol and the radio: one receiver fed with the radio's samples, the timing of messages and answers, and
// which pair the receiver listens with. No chip in it: the same file runs on a board and in the PC tests.
#pragma once
#include <stdint.h>
#include "proto.h"

#define RAW_HZ 250000u                 // the radio's sample rate after the chip's own decimation
#define QUARTER_RAW_NUM 2048u           // one quarter pip in raw samples: 65536 / 30 MHz / 4 x 250 kHz = 2048 / 15
#define QUARTER_RAW_DEN 15u
#define SLOW 4u                         // slow mode: every pip is held this many times as long
#define SLOW_MAXLEN 24                  // and messages are at most this long, so one is never on air for more than 14 seconds
#define PIP_CYCLES 524288u              // one pip in CPU cycles at 240 MHz: exactly 65536 / 30 MHz
#define LISTEN_ROTATE_MS 4000u
#define HALF_SPOT_MHZ 228882                // half a spot, in thousandths of a hertz: the receiver's shift step
// Finding a partner. Two crystals can be 10 parts in a million off each, opposite ways: 48.5 kHz apart at 2.4 GHz. The receiver covers
// about 3.4 kHz either side of where it's tuned. So until a pair has met, the board tunes its receiver to one slice after another, and
// listens to each for long enough to catch one of the partner's "lost" messages. What it hears says how far off the partner is, and
// from then on it tunes there for that partner. Only listening moves: a board always sends on the channel's own frequency.
#define SLICE 14                        // spots (457.8 Hz) from one slice to the next: 6.4 kHz
#define SLICES 8                        // slices each side of the channel, so 17 in all: 54 kHz each way
#define DWELL_MS 2500u                  // listening time for each, not counting what was spent sending. Four times as long in slow mode
#define METER_MS 60000u                 // the loudness test: listen on the channel's own frequency, and send nothing, for this long

// The pilot carrier, only when it's asked for. Both boards put a plain steady tone in front of every "lost", which shows up anywhere in 48 kHz at
// one listen. The board that hears it tunes there at once and is in time for the "lost" itself. The tone has no key, so it's only a hint:
// a fake one costs a second or so. Nothing is believed until a "lost" made with the pair's key is read, as always.
#define PILOT_SYMS 2                        // the tone's length in symbols of 0.14 s...
#define PILOT_SYMS_SLOW 3                   // ...or 0.56 s in slow mode
#define HINT_DB10 40                    // how far above the noise it must be, in tenths of a dB
#define HINT_DB10_SLOW 13               // (slow mode adds up eight times as many pips, so less is enough)
#define HINT_TRIES 4                    // after this many tones with no "lost" behind them, one turn of the ordinary search
#define STEADY_MS 950u                  // a tone in the same place again this soon after the last one was followed is steady: a clock nearby, not
#define STEADY_MS_SLOW 3700u            // a peer, whose tone stops for its "lost"
#define STEADY_REST_MS 30000u           // it's left out for this long, then looked at again
#define SEEK_REST_MS 300000u            // started by itself, and nobody found: this long on the ordinary search before the next go
#define PILOT_MS 600000u                // it stops by itself after 10 minutes

// The receiver's sound path: the radio's mirrored samples, turned the right way, the DC spike moved out of the way,
// cut down to 117.1875 kHz, then to the receiver a quarter pip at a time.
typedef struct {
  rx_t rx;
  int16_t hist[2][32], got[64 + 15][2], in[32][2];
  int have, nin, turn;                  // turn: the mixer's quarter turn at in[0]
  uint32_t phase;                       // where the quarter-turn mixer is: (-j)^n
  uint64_t raw;                         // raw samples taken, on the board's timeline (gaps included)
  uint64_t tick_raw;                    // the raw sample where the receiver's last quarter ended...
  int tick_val;                         // ...and which quarter that was
  uint32_t quarter_frac;                // raw samples carried over a gap, in fifteenths
  uint64_t restart_at;                  // drop samples until this one, then start the quarters there (0 = no)
  int late;                             // and this many of them have gone by before the radio was back
  uint32_t skip;                        // drop this many samples first: up to the next line of the grid, after a break
  int lead;                             // an answer is due this many ticks after restart_at (0 = not waiting for one)
} chain_t;

void chain_samples(chain_t *c, const int16_t (*iq)[2], int n, void (*after)(void *ctx), void *ctx);
void chain_gap(chain_t *c, uint64_t raw);     // the radio was off (sending) for this many raw samples
uint64_t chain_time_of(const chain_t *c, int tick);   // raw sample at which a quarter ends
void chain_restart_at(chain_t *c, uint64_t raw, int lead);   // line the quarters up so that one starts at this raw sample

typedef struct {
  proto_t *p;
  chain_t ch;
  int slow;                             // slow mode: both boards of a pair must agree
  int listen;                           // which peer the receiver is keyed to
  uint8_t keyed[32];                    // the key it's listening with
  int tables_next;                      // background work on the first-byte tables: goes done so far
  int16_t table_t, table_next[SLOTS];   // the table with a batch part done (-1: none), and how far each has got
  int16_t lost_todo;                    // the table for "lost" needs working out
  int lost_next;                        // and this is its next pattern to do
  int16_t fresh;                         // a new key: work out all its slots' patterns at the quick pace
  // sending
  int tx_due;                           // symbols waiting to go out at tx_at
  uint64_t tx_at;
  proto_air_t out;
  int expecting;                        // reading an answer
  uint32_t last_slot;
  uint32_t rotate_ms;
  // counts for the board's stats
  uint32_t answers_read, answers_missed, sent_msgs, sent_answers;
  uint64_t last_end;                    // raw time the last thing we sent ended
  // finding partners
  int tuned;                            // where the receiver is tuned, in spots above the channel: set by the board
  int home[PROTO_PEERS];                // where to listen for each partner, once it's been heard
  uint32_t slice[PROTO_PEERS];          // how many slices have been tried since it was last heard
  uint8_t aim;                          // which place the answer to the next "lost" is listened for in (see aimed)
  uint32_t found_ms[PROTO_PEERS];       // when each partner was last heard, so where it is now
  // A "lost" from somewhere new, while we aren't locked: it may be an old one played back. A board that has
  // restarted can be a few kHz off, though, so it's only taken as false if the real one is still heard where it was
  uint32_t stray_ms[PROTO_PEERS];       // since when (0 = we aren't)
  uint8_t both[PROTO_PEERS];            // and meanwhile it was heard where it used to be too, so one of them isn't real
  uint32_t stay_until[PROTO_PEERS];     // it came to nothing: don't be led away again before this (0 = we may be)
  uint32_t dwell;                       // raw samples heard from this slice so far
  // the pilot carrier
  uint32_t pilot_from, pilot_end;       // when it was started, and when it stops (0 = off)
  int seek;                             // start it without being asked, while no partner has ever been heard (see air_seek)
  uint32_t seek_at;                     // and not again before this
  uint32_t pilot_took;                  // how long it took until every partner was in touch, in ms (0 = not yet)
  uint64_t hint_until;                  // tuned to a tone until this raw sample (0 = no)
  int hint_spot, hint_misses;
  uint32_t steady_until;                // a steady tone is being left out until then
  uint32_t hints;                       // tones followed, for the stats
  int hint_db10; uint32_t hint_ms;      // the last one: how far above the noise, and when
  uint32_t pilots_sent, pilot_ms;       // our own: how many, and when the last one ended
  // The app is talking: nothing new goes out until then, in ms (0 = go ahead). Sending keeps core 0 busy, so a line from the app would wait
  uint32_t settle_until;                // it has just changed the settings, and has more to ask
  uint32_t line_until;                  // it's part way through a line
  // the loudness test
  uint32_t meter_end;                   // when it stops listening for a tone (0 = it isn't)
  tone_t tone;                          // the clearest tone since it was last asked
  int read_top;                         // the same, in the message being read, for its RSSI
  int loudest;                          // the loudest steady sound since the loudness test last asked
  uint32_t loud_quarters;               // and how long that was, in quarter pips
} air_t;

void air_init(air_t *a, proto_t *p, const rx_mem_t *mem);
void air_set_slow(air_t *a, int slow);  // slow mode: four times the energy in every pip, and four times as long to send
void air_rekey(air_t *a, int peer);     // listen with this peer's key now
int air_tune(const air_t *a);           // where the receiver should be tuned now. The board tunes it there between runs, then sets a->tuned
int air_searching(const air_t *a, int peer, int *at, int *of);   // 1 while it's looking for this partner: on slice at, of so many
void air_meter(air_t *a, uint32_t now_ms);   // start listening for a tone, or carry on for another METER_MS
void air_pilot(air_t *a, uint32_t now_ms, int on);   // the pilot carrier: forget the partners' crystals and look again, with tones
// The radio's samples. Call air_poll often too. Both return 1 when there's something to send now (air_take_tx).
void air_samples(air_t *a, const int16_t (*iq)[2], int n);
int air_poll(air_t *a, uint64_t now_raw, int budget);  // budget: how many goes at the first-byte patterns there's time for
// How long the radio may listen without a break, in raw samples, and whether now is a good time for one: not close to the end of a
// byte, because the next byte's patterns depend on it.
#define RUN_RAW (RAW_HZ / 20)
#define READ_RUN_RAW (RAW_HZ / 4)
int air_break_ok(const air_t *a, uint64_t ran_raw);
int air_news(const air_t *a);           // something has been read, or an answer didn't come: end the run, so air_poll can deal with it
// First-byte patterns are worked out in core 0's spare time, one go at a time: 8 patterns, or a batch of 32 copied into its table
// (rx_table_go). Two are done in each break as well, so they still get done on a board with no time to spare, and more of them while
// there's no table at all: 80 goes are 512 patterns and their copies.
int air_spare(air_t *a);
#define BREAK_GOES 2
#define FIRST_GOES 80
// 1: patterns are needed soon for this time slot, so nothing can be read: worth a longer break to make it.
int air_no_table(const air_t *a);
// Something is due to go out at a->tx_at: the caller sends a->out.spots, then calls this with the raw time it ended.
void air_sent(air_t *a, uint64_t start_raw, uint64_t end_raw);
static inline uint32_t raw_ms(uint64_t raw) { return (uint32_t)(raw / (RAW_HZ / 1000)); }
