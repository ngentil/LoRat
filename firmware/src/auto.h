// SPDX-License-Identifier: AGPL-3.0-or-later
// Automatic power and gain: each board looks after its own, from how clearly the two hear each other. Plain C, no radio in it, so a PC
// can test it. The rules are in docs/PROTOCOL.md, and the numbers they use are all in auto_set_t, to be tuned from real logs.
#ifndef LORAT_AUTO_H
#define LORAT_AUTO_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

enum { AUTO_OFF = 0, AUTO_WATCH = 1, AUTO_ON = 2 };           // watch: work it all out and log it, but change nothing
enum { AU_START = 0, AU_SWAMPED = 1, AU_GAIN_TRY = 2, AU_GAIN_BACK = 3, AU_GAIN_KEPT = 4, AU_POWER_UP = 5, AU_POWER_DOWN = 6, AU_LOST = 7,
       AU_SEARCH = 8, AU_FOUND = 9 };

// Clarity is the firmware's snr_x2: a score from how the tones stood out, not a measured SNR.
#define AUTO_NUMBERS 10
typedef struct {
  int16_t low;                        // clarity under this is too weak
  int16_t high;                       // over this there's plenty to spare
  int16_t better;                     // a new gain has to be this much clearer to be kept
  int16_t full;                       // a message this strong (the uncalibrated dBm) means the receiver is nearly swamped
  int16_t readings;                   // how many readings make one decision
  int16_t calm;                       // this many decisions in a row with plenty to spare before the power comes down a step
  int16_t gain_step;                  // for each try, and when swamped
  int16_t rest_s;                     // after a gain that was no better, leave the gain alone this long. And after a power up, no power down
  int16_t silent_s;                   // nothing answered for this long counts as lost
  int16_t search_s;                   // how long each gain gets while looking for the other board
} auto_set_t;

typedef struct { uint32_t ms; uint8_t why, dbm, gain, rx, tx; } auto_log_t;     // rx, tx: clarity here and there, when it was decided
#define AUTO_LOG 24
typedef struct {
  auto_set_t set;
  int mode, max_dbm, user_gain;       // the user's own settings: power never goes above max_dbm
  int told_dbm, told_gain;            // what auto_poll last reported
  int dbm, gain;                      // in use (or what would be, when watching)
  int good_dbm, good_gain;            // the last ones that got messages through both ways
  int32_t rx, tx, tries; int n;       // adding up
  int trying, dir, before, old_gain;  // a gain on trial
  int calm, locked, search;
  uint32_t down_after;                // it had to turn the power up lately: not down again before this, or it'd chase every fade
  uint32_t rest_until, heard_ms, search_ms;
  auto_log_t log[AUTO_LOG]; uint32_t logged;
} auto_t;

extern auto_t auto_board;              // the board's own. It lives in auto.c, as lorat.cpp's memory is full (see lorat.ld)
void auto_defaults(auto_set_t *s, int slow);
const char *auto_check(const auto_set_t *s);                   // 0 if every number makes sense
void auto_start(auto_t *a, int mode, int max_dbm, int user_gain, uint32_t now_ms);
// A message got through, and both ways are known: rx and rx_dbm are how this board hears the other, tx is how it's heard.
void auto_reading(auto_t *a, uint32_t now_ms, int rx, int rx_dbm, int tx, int tries);
// Call often. Returns 1 if dbm or gain has changed since the last call.
int auto_poll(auto_t *a, uint32_t now_ms, int locked);
#ifdef __cplusplus
}
#endif
#endif
