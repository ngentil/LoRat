// SPDX-License-Identifier: AGPL-3.0-or-later
// The LoRat protocol (docs/PROTOCOL.md), with no radio and no chip in it: the same file runs on a board and on a PC.
// The radio part (air.c on a board, pc/air.c on a PC) sends the symbols this asks for and tells it what the receiver read.
#pragma once
#include <stdint.h>
#include "rx.h"

#define PROTO_PEERS 4                 // one TX can have up to 4 RXs; an RX has one TX
#define PROTO_TRIES 5
#define PROTO_FIRST_MS 2500u            // ...and how much longer the other board's first message may take, four times as long in slow mode
#define PROTO_START_MS(stretch) ((stretch) > 1 ? 1000 : 2000)   // from a new session to its first message, while the other board works out the patterns
                                      // that needs. A slow message leaves it more time to finish while it arrives
#define PROTO_READY_MS 4000           // how long the other board's first message may take to start: 4 s in firmware before 0.1.52
#define PROTO_PROOF_MS 3500           // and this long after that (four times as long in slow mode) for proof that our answer was heard
#define PROTO_NUMBERS 4               // messages a pair can start in one time slot (the RX's first-byte tables cover 4)
#define PROTO_SLOT_MS 10000u
#define PROTO_RELOCK_MS 120000u       // after a lock is lost: call quickly, and stay where the other board was, for this long
#define PROTO_KEEP_MS 600000u         // how long a session is kept with no answer
#define PROTO_MOVED(q, now, ms) ((q)->moved && (uint16_t)(((now) >> 10) - (q)->moved) < (ms) / 1024)
#define PROTO_CHECK_MS 10000u         // check-ins: a locked pair that's been quiet for 10 to 15 s (twice that in slow mode) gets a ping
// Chat takes turns, because its parts are long: two boards sending at once would keep talking over each other. A board needs CHAT_QUIET after a
// long message to make its next patterns, then CHAT_TURN is long enough to hear that the other one has started. After a part, whoever heard it
// goes first. After a clash, the TX does.
#define CHAT_QUIET(slow) ((slow) ? 4000u : 2200u)
#define CHAT_TURN(slow) ((slow) ? 2500u : 900u)
#define PROTO_LONG(b) ((b) == B_CHAT || (b) == B_UPDATE)   // parts that can outlast a slot, and know their own order
#define PROTO_MAXSYM (1 + MAXLEN)     // a listen-up and 64 bytes

enum { ANS_DONE = 0, ANS_REFUSED = 1, ANS_BUSY = 2, ANS_UNKNOWN = 3 };
enum { B_RAW = 0, B_OPEN = 1, B_CLOSE = 2, B_STOP = 3, B_ON = 4, B_OFF = 5, B_INPUT = 16, B_TEMP = 32, B_HUMID = 33, B_VIB = 34,
       B_TEXT = 64, B_YOURS = 128, B_YOURS_END = 239, B_PING = 240, B_SIGNAL = 241, B_STATUS = 242, B_TIME = 243, B_DUMMY = 244, B_HEALTH = 245,
       B_LEVELS = 246,                // TX power and RX gain: alone it asks, with 2 bytes more it sets them, with 3 automatic (lorat.cpp)
       B_RESTART = 247,               // with 1 byte more: 0 restart, 1 start from scratch, 2 "I'm about to restart" (lorat.cpp)
       B_CHAT = 248,                  // part of a chat message (chat.c)
       B_REPORT = 249,                // everything a board can say about itself, a page at a time (lorat.cpp)
       B_UPDATE = 251,                // a firmware update, from a TX to an RX (update.c)
       B_CLOCK = 250 };               // the time of day, from a board that was given it: 4 bytes, seconds since 1 Jan 2020, local time (lorat.cpp)

// How a message ended, for the board's log and the app.
enum { R_NONE = 0, R_ANSWERED = 1, R_NO_ANSWER = 2, R_NOT_SENT = 3 };

typedef struct {
  char name[9];                       // the other board's id: 8 hex digits
  uint8_t pair[32];                   // the pair's key, made from the group key
  uint8_t sess[32];                   // the session key, after a lost clock
  // A "lost" from a board we're locked to may be an old one played back. So its new session is only on trial until a message arrives in it, and
  // if none does, the old one goes on as if nothing had happened.
  uint8_t old_sess[32];
  uint32_t trial_ms;                  // when that started (0 = not on trial)
  uint32_t trial_from;                // and when the first of these started: after a while no more of them are taken, or they could keep a trial going for ever
  uint8_t down;                       // see moved
  uint8_t doubt;                      // trials came to nothing: 3 one did, 1 two did, so we're asking in the old session, 2 no answer there either
  int16_t sure;                       // where it is, in half spots, but slower to believe a change than xtal_hz (air.c)
  uint32_t proven_ms;                 // it did, at this time (0 = no), so that "lost" wasn't real: take no more for a while
  int32_t was_xtal; uint8_t was_has;  // where it was before that "lost" (air.c)
  uint8_t went_back;                      // the trial is over, for air.c: listen where it was
  // moved: when its frequency last moved by much while locked, in 1.024 s (0 = it hasn't). It wraps after 18 hours: at worst two minutes of
  // looking for a drift that isn't there. down: which way. Both sit in gaps, as the chip has no room to spare for more
  uint16_t moved;
  int old_firmware;                   // it answers "lost" the way older firmware does, so there can't be a session until it's updated
  uint32_t kept_ms;                   // when the lock was lost with the session kept, for PROTO_KEEP_MS
  int has_sess;
  uint8_t kept, kept_turn;            // the lock was lost, but the time and the session are still good: ping with them
  uint32_t sess_ms;                     // when that session started, until its first message may go
  int reached;                        // we've had something that proves it can hear us, and we it: an answer, or a message in the session
  uint32_t unreached_ms;              // when we first heard "lost" from it with no such proof since (0 = no)
  int asks;                           // pilot carrier: how many of its "lost"s we've heard
  int call_back;                      // and the next thing to send it is a "lost" of our own
  // receiving from this peer
  uint32_t got_slot; int got_num;     // the last message accepted: never acted on twice
  uint8_t got_ans[MAXLEN]; int got_ans_len;
  // sending to this peer
  uint32_t sent_slot; int sent_num;   // the next number to use in sent_slot
  // what's known about the link
  int32_t xtal_hz;                    // the other board's crystal against ours, found when pairing
  int has_xtal;
  int16_t snr2_rx, snr2_tx;           // last dB above noise x2: how we heard them, how they heard us
  int16_t dbm_rx, dbm_tx;             // uncalibrated strength in dBm
  uint32_t readings; int read_tries;  // how many times both ways have been measured, and how many tries the last one took
  uint32_t heard_ms;                  // when we last heard anything from it (0 = never)
  uint32_t first_try, after5, no_answer;   // counts for the tools
  uint32_t lost_sent, lost_answered;
  int lock_state;                     // 0 not looked yet, 1 looking for it, 2 locked both ways
  uint32_t lock_from_ms, lock_took_ms;   // when we started looking (or lost the lock), and how long the last lock took
  uint32_t drops, drop_ms;            // locks lost since power-up, and when the last one was, until it's locked again (0 = it is)
  uint32_t check_ms;                  // how long this pair may be quiet before the next check-in
  uint32_t away_ms;                   // it said it's restarting: when it goes, until it's locked again (0 = it isn't)
} peer_t;

// What the radio should do next.
typedef struct {
  int send;                           // 1: send these symbols now
  int nsym;
  uint8_t spots[PROTO_MAXSYM][PIPS];
  int expect;                         // 1: then read an answer, gap_ms after the last symbol ends
  int peer;                           // which peer this is for
  uint32_t slot; int number, attempt; // for rx_expect
  uint8_t msg[MAXLEN]; int len;       // the message an expected answer answers
  // Answering a "lost" on the caller's own frequency. A board that has just heard one knows how far off the caller is, but the caller may
  // not know where we are, and it can't read an answer that isn't where it's listening. So on even tries it listens on its own frequency,
  // and the answer comes there, with one byte more: how far it was moved, so the caller knows where to find us from then on. Odd tries go
  // the way older firmware does it.
  int8_t at;                           // send this many spots off our own frequency
  uint8_t centre;                      // the answer to this "lost" is listened for on our own frequency
} proto_air_t;
#define PROTO_AIM_MOST 64              // the furthest an answer can be moved, in spots of 457.8 Hz: 29.3 kHz (the radio's one-byte step)
#define SPOT_MHZ 457764                // a spot, in thousandths of a hertz

// A finished message, for the board and the app.
typedef struct {
  int result, peer, tries;
  uint8_t msg[MAXLEN]; int len;
  uint8_t ans[MAXLEN]; int ans_len;
  uint32_t rtt_ms;
} proto_done_t;

struct proto;
// The board's part: what to do with a message that came in. Fill ans (first byte DONE, REFUSED, BUSY or UNKNOWN) and return
// its length. act = 0 for a repeat of the last message: answer the same, do nothing.
typedef int (*proto_act_fn)(struct proto *p, int peer, const uint8_t *msg, int len, uint8_t *ans);

typedef struct proto {
  char me[9];
  int tx;                             // this board is a TX (its clock wins when both have lost theirs)
  peer_t peer[PROTO_PEERS];
  int npeer;
  // the clock
  int has_clock;
  int clock_rough;                    // it came from a "lost" answer: right to within half a slot, until the time check
  uint32_t clock_at;                  // local ms at which our idea of time was zero
  // the message going out
  int busy, cur, attempt, lost_msg, lost_wait_set;
  uint8_t msg[MAXLEN]; int len;
  uint32_t slot; int number;
  uint32_t due_ms, started_ms, sent_end_ms;
  int waiting;                        // sent, now waiting for the answer
  uint8_t rnd[4];                     // our random bytes while sending "lost"
  uint32_t ms_into_slot_sent;         // for the time tool
  uint8_t pend[MAXLEN]; int pend_len, pend_peer;   // a message waiting while "lost" sorts out the clock first
  // the answer going out
  proto_done_t done;                  // last finished message
  int have_done;
  uint32_t stretch;                   // slow mode: the random waits are this many times as long, like everything else
  int maxlen;                         // the longest message, in bytes (shorter in slow mode)
  int hurry;                          // the pilot carrier is on (air.c)
  uint32_t gap_ms;                    // from the end of a message to the start of its answer
  // dummy messages
  uint32_t dummy_avg_ms, dummy_next_ms;
  int dummy_on;
  // check-ins: how a lost lock is noticed when there's nothing else to say, and how the pair keeps up with its crystals
  int check_on, checking;             // checking: the message going out is one of these
  int measure;                        // check-ins measure the signal both ways, for the automatic power and gain
  int no_turns;                       // a PC test: retries as they were, with no turns
  int check_ok;                       // the peer that has just answered one, plus 1, for the board (which clears it)
  // things the board fills in for answers
  int status_byte;                    // battery | health << 2 | output << 4 (restarted is added here)
  int restarted;
  uint8_t health[5];                  // chip temperature + 40 C, minutes since power-up (2 bytes), locks lost, clock jumps
  proto_act_fn act;
  uint32_t (*random32)(void);
  void *board;
  uint32_t slot_was;                  // the last slot seen: slots only go forwards in a session
  // counts
  uint32_t heard, acted, repeats, ignored_old, refused, unknown_bytes;
} proto_t;

void proto_init(proto_t *p, const char *me, int tx, uint32_t gap_ms, proto_act_fn act, uint32_t (*random32)(void));
// A peer, with its pair key made from the group key. Returns its index, or -1.
int proto_add_peer(proto_t *p, const char *name, const uint8_t group_key[32]);
void pair_key(const uint8_t group_key[32], const char *a, const char *b, uint8_t out[32]);
void session_key(const uint8_t pair[32], const uint8_t caller[4], const uint8_t answerer[4], uint8_t out[32]);   // the caller's random bytes, then the answerer's
void hmac_sha256(const uint8_t *key, size_t kn, const void *msg, size_t n, uint8_t out[32]);

// Forget the partners' crystals and sessions, as if they'd never met, and start asking for them now.
void proto_forget(proto_t *p, uint32_t now_ms);
uint32_t proto_slot(const proto_t *p, uint32_t now_ms);          // 0 while there's no clock
void proto_set_time(proto_t *p, uint32_t now_ms, uint64_t epoch_ms);   // from the phone, or the other board
const uint8_t *proto_key(const proto_t *p, int peer);            // the key its patterns are made with now

// Start a message to a peer: 1 to 64 bytes. Returns 0 if one is already going out. A check-in doesn't count: the message goes next.
int proto_free(const proto_t *p);
int proto_send(proto_t *p, int peer, const uint8_t *msg, int len, uint32_t now_ms);
// A peer has said it's restarting, and goes at at_ms. That isn't a dropped lock: it isn't counted, and it's called as soon as it's gone.
void proto_away(proto_t *p, int peer, uint32_t at_ms);
// Call often. Says when to send something (a message, a try again, "lost", a dummy).
void proto_poll(proto_t *p, uint32_t now_ms, proto_air_t *air);
// The radio read something from a peer. answer: it was the answer the last proto_air_t asked for. heard_ms: when its
// listen-up came in. Fills air with an answer to send, if one is due.
int proto_deaf_to_lost(const proto_t *p, int peer, uint32_t now_ms);   // it's in touch, so a "lost" from it now is an old one played back
void proto_heard(proto_t *p, int peer, const uint8_t *msg, int len, int number, int attempt, uint32_t slot, int answer,
                 uint32_t now_ms, uint32_t heard_ms, int snr2, int dbm, proto_air_t *air);
// The expected answer didn't come.
void proto_no_answer(proto_t *p, uint32_t now_ms);
// The symbols of a message or an answer, as spots, with the right key.
int proto_symbols(const proto_t *p, int peer, const char *kind, uint32_t slot, int number, int attempt, const uint8_t *msg,
                  int len, const uint8_t *ans, int ans_len, int lost, uint8_t (*spots)[PIPS]);
