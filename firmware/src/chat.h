// SPDX-License-Identifier: AGPL-3.0-or-later
// Chat: short messages between the people at each end (docs/PROTOCOL.md). A long one is split into parts that fit, sent one after
// another, and joined up again at the other end. Kept in memory only: a restart forgets them. No radio and no chip in here.
#pragma once
#include <stdint.h>
#include "proto.h"

#define CHAT_BYTES 280                 // 140 letters, or fewer if they're emoji: the app counts both
#define CHAT_KEEP 16                   // how many messages a board remembers, sent and received
#define CHAT_WAITING 4                 // how many can be waiting to go
#define CHAT_HEAD 4                    // the first byte, the message's number (2 bytes), then which part it is and how many there are
#define CHAT_PAUSE_MS(slow) (CHAT_QUIET(slow) + CHAT_TURN(slow))   // between parts, and up to 300 ms more: see proto.h
#define CHAT_GIVE_UP_MS 600000u        // no part has got through for 10 minutes

enum { CHAT_GOT = 0, CHAT_WAIT = 1, CHAT_SENDING = 2, CHAT_DELIVERED = 3, CHAT_FAILED = 4, CHAT_OLD_FIRMWARE = 5 };

typedef struct {
  uint32_t seq;                        // counts up from 1 since power-up, 0 = empty
  uint32_t ms, moved_ms;               // when it was written or arrived, and when a part last got through
  uint8_t state, peer, part, parts;
  uint16_t id, len;
  char text[CHAT_BYTES + 1];
} chat_msg_t;

typedef struct {
  uint8_t parts, next;                 // the message coming in, or the last one that did: how many parts, and the next one due. parts 0 = none
  uint16_t id, len;
  char text[CHAT_BYTES + 1];
} chat_in_t;

typedef struct {
  chat_msg_t m[CHAT_KEEP];
  chat_in_t in[PROTO_PEERS];
  uint32_t seq, boot;                  // boot: a new number each power-up, so the app can tell the counts have started again
  uint16_t id;
  uint8_t on_air;                      // a part has gone out and its answer hasn't come
} chat_t;

void chat_init(chat_t *c, uint32_t random);
// Queues a message. Returns its seq, or 0 if CHAT_WAITING are waiting already, or it's empty or too long.
uint32_t chat_write(chat_t *c, int peer, const char *text, int len, uint32_t now);
// Fills in the next part to send to a peer that can hear us (up: a bit for each). Returns its length, or 0. Call chat_sent if it went.
int chat_next(chat_t *c, unsigned up, int maxlen, uint32_t now, int *peer, uint8_t *out);
void chat_sent(chat_t *c);
void chat_done(chat_t *c, const proto_done_t *d, uint32_t now);
// A part came in. Returns the answer: ANS_DONE, or ANS_REFUSED if it doesn't follow on from what we have.
int chat_heard(chat_t *c, int peer, const uint8_t *msg, int len, uint32_t now);
// The first message after this seq, or 0.
const chat_msg_t *chat_after(const chat_t *c, uint32_t seq);
void chat_clear(chat_t *c);            // forgets every message, sent or not
