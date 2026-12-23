// SPDX-License-Identifier: AGPL-3.0-or-later
// Between the protocol and the radio: one receiver fed with the radio's samples, the timing of messages and answers, and
// which pair the receiver listens with. No chip in it: the same file runs on a board and in the PC tests.
#pragma once
#include <stdint.h>
#include "proto.h"

#define RAW_HZ 250000u                 // the radio's sample rate after the chip's own decimation
#define QUARTER_RAW_NUM 2048u           // one quarter pip in raw samples: 65536 / 30 MHz / 4 x 250 kHz = 2048 / 15
#define QUARTER_RAW_DEN 15u
#define PIP_CYCLES 524288u              // one pip in CPU cycles at 240 MHz: exactly 65536 / 30 MHz
#define LISTEN_ROTATE_MS 4000u
#define HALF_SPOT_MHZ 228882                // half a spot, in thousandths of a hertz: the receiver's shift step          // a TX with several RXs listens to each in turn while it waits

// The receiver's sound path: the radio's mirrored samples, turned the right way, the DC spike moved out of the way,
// cut down to 117.1875 kHz, then to the receiver a quarter pip at a time.
typedef struct {
  rx_t rx;
  int16_t hist[2][32], got[64 + 15][2], in[32][2];
  int have, nin;
  uint32_t phase;                       // where the quarter-turn mixer is: (-j)^n
  uint64_t raw;                         // raw samples taken, on the board's timeline (gaps included)
  uint64_t tick_raw;                    // the raw sample where the receiver's last quarter ended...
  int tick_val;                         // ...and which quarter that was
  uint32_t quarter_frac;                // raw samples carried over a gap, in fifteenths
  uint64_t restart_at;                  // drop samples until this one, then start the quarters there (0 = no)
} chain_t;

void chain_samples(chain_t *c, const int16_t (*iq)[2], int n, void (*after)(void *ctx), void *ctx);
void chain_gap(chain_t *c, uint64_t raw);     // the radio was off (sending) for this many raw samples
uint64_t chain_time_of(const chain_t *c, int tick);   // raw sample at which a quarter ends
void chain_restart_at(chain_t *c, uint64_t raw);       // line the quarters up so that one starts at this raw sample
int chain_tick_at(const chain_t *c, uint64_t raw);    // the quarter that ends at or after a raw sample

typedef struct {
  proto_t *p;
  chain_t ch;
  int listen;                           // which peer the receiver is keyed to
  uint8_t keyed[32];                    // the key it's listening with
  int tables_next;                      // background work on the first-byte tables: next group to do, -1 when all done
  int table_t; uint32_t table_slot;
  uint32_t lost_todo;                   // the table for "lost" needs working out
  // sending
  int tx_due;                           // symbols waiting to go out at tx_at
  uint64_t tx_at;
  proto_air_t out;
  int expecting;                        // reading an answer
  uint32_t last_slot;
  uint32_t rotate_ms;
  // counts for the board's stats
  uint32_t heard_listen, heard_lost, weak, no_table, answers_read, answers_missed, sent_msgs, sent_answers;
  uint64_t last_end;                    // raw time the last thing we sent ended
  uint32_t guess;                       // answers from a board whose crystal isn't known yet: which shift to try next
  uint32_t miss_run;                    // answers missed in a row
  int loudest;                          // the loudest steady sound since the loudness test last asked
  uint32_t loud_quarters;               // and how long that was, in quarter pips
} air_t;

void air_init(air_t *a, proto_t *p, const rx_mem_t *mem);
void air_rekey(air_t *a, int peer);     // listen with this peer's key now
// The radio's samples. Call air_poll often too. Both return 1 when there's something to send now (air_take_tx).
void air_samples(air_t *a, const int16_t (*iq)[2], int n);
int air_poll(air_t *a, uint64_t now_raw, int budget);  // budget: how much background work there's time for (table groups)
// Something is due to go out at a->tx_at: the caller sends a->out.spots, then calls this with the raw time it ended.
void air_sent(air_t *a, uint64_t start_raw, uint64_t end_raw);
static inline uint32_t raw_ms(uint64_t raw) { return (uint32_t)(raw / (RAW_HZ / 1000)); }
