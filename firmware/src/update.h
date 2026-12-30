// SPDX-License-Identifier: AGPL-3.0-or-later
// A firmware update sent over LoRat (docs/PROTOCOL.md). Only a TX sends one, and only an RX takes one. The TX tests the link, both boards agree
// to use normal mode for it, the first pieces show whether that works, and then the rest goes, one piece at a time. If they lose each
// other, each goes back to slow mode by itself, and it carries on from where it was. No radio, no chip and no flash in here.
#pragma once
#include <stdint.h>
#include "proto.h"

#define UP_HEAD 5                      // in front of each piece: the first byte, where it goes (3 bytes, top bit set), and which update
#define UP_CLEAR 80                    // the least clarity it's started at, in half dB, in the worse direction
#define UP_ASKS 4                      // questions in the signal test
#define UP_TEST 5                      // pieces in the test of fast mode...
#define UP_TEST_TRIES 10               // ...and the most tries they may take between them
#define UP_ROUNDS 3                    // times it may go fast and get nothing through before it gives up
#define UP_SWITCH_MS 8000u             // an RX that has agreed waits for this much quiet: its answer may be lost, and asked for again
#define UP_ALONE_TX_MS 75000u          // nothing from the other board for this long in fast mode: back to slow
#define UP_ALONE_RX_MS 90000u
#define UP_AGAIN_MS 60000u             // too weak just now, and it has started already: look again after this
#define UP_GIVE_UP_MS 1800000u         // half an hour with nothing through
#define UP_BUILD_MS 120000u            // the RX has this long to put it together and write it
#define UP_BACK_MS 900000u             // and the pair has this long to find each other again after the restart

enum { UP_OFF = 0, UP_ASK, UP_AGREE, UP_SETTLE, UP_SEND, UP_FINISH, UP_START, UP_BACK, UP_DONE, UP_FAILED };
enum { UPW_NONE = 0, UPW_WEAK, UPW_WEAK_FAST, UPW_NOT_RX, UPW_OTHER_VERSION, UPW_HAS_IT, UPW_TOO_BIG, UPW_NO_ROOM, UPW_BROKEN, UPW_NO_ANSWER,
       UPW_OLD_FIRMWARE, UPW_WENT_BACK, UPW_STOPPED, UPW_BUSY };
enum { UPO_ASK = 0, UPO_FAST = 1, UPO_FINISH = 2, UPO_START = 3, UPO_STOP = 4 };   // the second byte. Top bit set: a piece
enum { UPB_NONE = 0, UPB_WANTED = 1, UPB_READY = 2, UPB_BAD = 3 };                  // the RX's half: put it together

typedef struct {                       // what the board knows, given with each call
  uint32_t now;
  int locked;                          // the peer can hear us, and we it
  int slow;                            // the mode the radio is in now
  int own_slow;                        // and the one in the board's settings
  int maxlen;
  uint32_t heard_ms;                   // when the peer was last heard
  int clear;                           // how clearly it was, in half dB
} up_view_t;

typedef struct {
  int tx;                              // this board is a TX
  uint8_t run[4];                      // the firmware that's running: the first 4 bytes of its SHA-256
  uint8_t *buf; uint32_t room;         // the RX's: where the changes are kept (room 0: it can't take one)
  uint32_t size, have;
  uint8_t id[8], from[4], to[4];       // the changes' SHA-256, the old firmware's and the new one's: the first bytes of each
  int fast, peer;                      // both agreed to use normal mode
  // the TX's half
  const uint8_t *file;
  int state, why, on_air, asked, asks, tries, pieces, rounds, resumed, min_clear, weakest;
  uint32_t next_ms, moved_ms, since_ms, fast_ms, fast_from, began_ms, bytes_sent, times_fast;
  // the RX's half
  uint32_t agreed_ms;                  // it said yes to fast mode (0 = no)
  int build, build_why;                // UPB_: the board does it
  uint32_t go_ms;                      // start the new one then (0 = no)
} up_t;

void up_init(up_t *u, int tx, const uint8_t run[4], uint8_t *buf, uint32_t room);
// The TX: start one. min_clear: the least clarity it's worth trying at. Returns 0, or why not
int up_begin(up_t *u, int peer, const uint8_t *file, uint32_t size, const uint8_t id[8], const uint8_t from[4], const uint8_t to[4], int min_clear, uint32_t now);
void up_stop(up_t *u);
int up_next(up_t *u, const up_view_t *v, uint8_t *out);          // the next message, or 0. Call up_sent if it went
void up_sent(up_t *u);
void up_done(up_t *u, const proto_done_t *d, const up_view_t *v);
int up_heard(up_t *u, int peer, const uint8_t *msg, int len, const up_view_t *v, uint8_t *ans);   // the RX: returns the answer's length
int up_slow(up_t *u, const up_view_t *v);                         // the mode the radio should be in now: change it when it's idle
int32_t up_eta_s(const up_t *u, uint32_t now);                    // seconds left, or -1 while it isn't known
int up_active(const up_t *u);
