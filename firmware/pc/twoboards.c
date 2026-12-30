// SPDX-License-Identifier: AGPL-3.0-or-later
// Two simulated boards talking LoRat through simulated noise, on a PC. Each runs the firmware's own protocol (src/proto.c),
// air layer (src/air.c) and receiver (receiver/rx.c), fed with the radio's own kind of samples: mirrored, 250 kHz, with a DC
// spike and a crystal error. Only the radio itself is simulated: no walls, echoes or real crystals.
//
//   twoboards messages <n> <dB>     n of every kind, at that signal strength: none may be read wrong or acted on twice
//   twoboards attacks               recordings played back, a played-back "lost", the wrong key, every spot blasted
//   twoboards find <Hz> <dB> <seed> two boards that have never met, with crystals this far apart. How long until they're in touch?
//   twoboards pilot <Hz> <dB> <seed> [fake]   the same with the pilot carrier on both, and with someone else sending tones too
//   twoboards handover <Hz> <dB> <seed>   the app's link test: the second board's pilot carrier is started a while after the first's
//   twoboards again <n> <dB>        n times over: with TB_WHAT 0 the TX restarts, 1 the RX does, 2 both hear nothing for a while. How long until they're back?
//   twoboards firsts <n> <dB>       n first locks from nothing, on boards started up to TB_APART ms apart. TB_MAX: the longest one allowed
//   twoboards alone                 nobody sends: does either board follow a tone of its own making? Set TB_LSB to 1 or 2, and TB_DC to 14 for
//                                  a radio with a steady offset, as a real one has
//   twoboards tone                  the loudness test finds a steady tone, and how far off it is
//   twoboards clockjump [nofix]     the chip's timer jumps back, then forwards, on each board in turn, as a real RX's did
//   twoboards cooling <Hz> <dB> <seed>   the RX is carried out into the cold. Does the lock hold?
//   twoboards heldback <seed> <how many>   real messages jammed, then played back on another frequency
//   twoboards drift <Hz> <dB> <seed>   the RX's crystal moves this far while they're locked and quiet. Are pings still answered?
//   twoboards relock <Hz> <dB> <seed>  check-ins on: it moves too far for that. How soon is the lost lock noticed, and how soon is it back?
//   twoboards checkins              15 minutes of check-ins (5 at normal speed): the lock holds, and pings sent into them get through
//   twoboards chat <n> <dB>         n long messages each way, both at once: how long do they take, and does every one arrive once?
//   twoboards restarts [1]          each board restarts, then starts from scratch (1: it says so first). TB_GAP=<Hz> sets how far apart they are
//   twoboards update <bytes> <dB> <seed> <what>   a firmware update, TX to RX, with something going wrong (see update)
//   TB_NOSEEK=1: without the pilot carrier starting by itself
//   twoboards powercut              each board loses power in turn; they must find each other again
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "air.h"
#include "auto.h"
#include "chat.h"
#include "keep.h"
#include "update.h"

#define FS 250000.0
#define PIP_S (65536.0 / 30e6)
#define SPOT_HZ (1.0 / PIP_S)
#define CHUNK 32
#define MAXTX 64
// How a real board listens (src/main.c): in runs, with breaks for everything else. Times in raw samples (4 us).
#define BREAK_RAW 500                   // a break for the console, the inputs and the outputs: 2 ms
#define PATTERN_RAW 18                  // working out one first-byte pattern with the SHA unit: 0.07 ms
#define PREP_RAW 9000                   // getting the transmitter ready: two PLL scans, 36 ms
#define RESTORE_RAW 6500                // and back to listening: 26 ms

static const uint8_t GROUP[32] = "example-group-key-not-a-real-1!";   // made up: never a real key
static uint64_t now;                                                   // raw samples since the start

// ---- the simulated radio ---------------------------------------------------------------------------------------------
typedef struct { int from; uint64_t start; int n, hold; uint8_t spots[PROTO_MAXSYM][PIPS]; double amp; int blast, at; } tx_t;
static tx_t txs[MAXTX];
static int ntx;
static double db_now = 8, noise_on = 1;
// Automatic power and gain (twoboards auto): db_now is then what 20 dBm gives. Off, both boards are as they always were.
static auto_t AU[2]; static int auto_on;
#define RX_NOISE 1.5                   // what the receiver adds after its gain, against the air's noise at gain 60
// The gains' noise is matched to a real board's: a tone stood 22, 31, 39 and 40 dB over it at gain 40, 50, 60 and 70 (docs/CHALLENGES.md, 43)
static double gain_of(int who) { return auto_on ? pow(10, (AU[who].gain - 60) / 20.) : 1; }
static uint64_t rng = 88172645463325252ull;
static double uni(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return (rng >> 11) * (1.0 / 9007199254740992.0); }
#ifdef TB_QUICK                         // both halves of each pair of random numbers, for long runs: the same noise, but other numbers than without it
static double gauss(void) { static double kept; static int have; if (have) { have = 0; return kept; } double u, v, q; do { u = 2 * uni() - 1; v = 2 * uni() - 1; q = u * u + v * v; } while (q >= 1 || q == 0); q = sqrt(-2 * log(q) / q); kept = v * q; have = 1; return u * q; }
#else
static double gauss(void) { double u = uni() + 1e-12, v = uni(); return sqrt(-2 * log(u)) * cos(2 * M_PI * v); }
#endif
static uint32_t rand32(void) { return (uint32_t)(uni() * 4294967296.0); }

typedef struct board {
  const char *name;
  proto_t p; air_t a; rx_mem_t mem;
  double xtal;                          // its crystal against the other board's, in Hz at the radio
  uint64_t deaf_until, deaf_from;       // sending
  int deaf;
  uint64_t idle_until, run_from;        // on a break; when this run started
  int idle;
  int acted[65536];                     // how many times each message number was acted on
  int wrong;
  int alive;
  uint64_t timer_shift; keep_t keep;    // how far its timer has jumped, and what the firmware makes of it (keep.h)
  double spare;                         // raw samples' worth of time core 0 has for first-byte patterns
  double spare0, spare1;                // microseconds each core has for the work of reading
} board_t;
static board_t B[2];
static int slow_mode;                   // every pip four times as long
static int quiet[2];                    // debugging: this board never sends
static int mute;                        // both quiet, and they carry on as if what they sent had gone
static int over;                        // times a board began a "lost" while waiting for the one behind a tone it had heard

static int keep_off;                    // clockjump nofix: the firmware as it was, taking the timer at its word
// This board's time, in raw samples: the simulated timer, through the firmware's own keep.h
static uint64_t board_time(board_t *b) {
  uint64_t timer = (now + b->timer_shift) * 64;
  return (keep_off ? timer : keep_time(&b->keep, timer, (uint32_t)(now * 960))) / 64;
}

static double amp_for(double db) { return sqrt(pow(10, db / 10) / (FS * PIP_S)); }

static int held;                         // the TX's messages don't arrive: an attacker has them
static tx_t last_lost[2], last_msg[2];   // what an eavesdropper would have: the last "lost" and the last message from each board
static void transmit(board_t *b, int who) {
  b->a.tuned = air_tune(&b->a);          // the receiver comes back on tuned for the answer
  tx_t *t = &txs[ntx++ % MAXTX];
  uint64_t t_now = board_time(b);
  t->from = who; t->start = now + (b->a.tx_at > t_now + PREP_RAW ? b->a.tx_at - t_now : PREP_RAW); t->n = b->a.out.nsym; t->amp = amp_for(db_now + (auto_on ? AU[who].dbm - 20 : 0)); t->blast = 0; t->at = 0; t->hold = b->a.slow ? SLOW : 1;
  t->at = b->a.out.at;
  memcpy(t->spots, b->a.out.spots, sizeof t->spots[0] * t->n);
  if (held && !who && b->a.out.slot && b->a.out.expect) t->amp = 0;   // jammed, but recorded
  if (b->a.out.expect) *(b->a.out.slot ? &last_msg[who] : &last_lost[who]) = *t;
  b->deaf = 1; b->deaf_from = t->start;
  b->deaf_until = t->start + (uint64_t)ceil(t->n * PIPS * PIP_S * t->hold * FS);
}

// The samples a board's radio gives for one chunk: noise, its DC spike, and anything the other board is sending.
static void radio(int who, int16_t (*iq)[2]) {
  double re[CHUNK], im[CHUNK];
  for (int i = 0; i < CHUNK; i++) { re[i] = noise_on * gauss() * sqrt(.5) + 3.0; im[i] = noise_on * gauss() * sqrt(.5) + 1.0; }
  for (int k = 0; k < MAXTX && k < ntx; k++) {
    tx_t *t = &txs[k];
    if (t->from == who && !t->blast) continue;
    const double pip_s = PIP_S * (t->hold ? t->hold : 1);
    double len = t->n * PIPS * pip_s * FS;
    if (now + CHUNK <= t->start || now >= t->start + len) continue;
    for (int i = 0; i < CHUNK; i++) {
      double s = (double)(now + i - t->start);
      if (s < 0 || s >= len) continue;
      int pip = (int)(s / (pip_s * FS)), sym = pip / PIPS;
      double ts = s / FS;
      if (t->blast) {                   // every spot at once, loud
        for (int sp = 0; sp < SPOTS; sp += 1) {
          double f = 62500 + (sp - 64 - B[who].a.tuned) * SPOT_HZ, ph = 2 * M_PI * f * ts + sp * 1.7;
          re[i] += t->amp * cos(ph); im[i] -= t->amp * sin(ph);
        }
        continue;
      }
      // the tone, as the other radio hears it: 62.5 kHz above its LO plus the spot, moved by the two crystals, then mirrored
      double f = 62500 + (t->spots[sym][pip % PIPS] - 64 + t->at) * SPOT_HZ + (t->from < 2 ? B[t->from].xtal : 0) - B[who].xtal - B[who].a.tuned * SPOT_HZ, ph = 2 * M_PI * f * ts + pip * 2.1;
      re[i] += t->amp * cos(ph); im[i] -= t->amp * sin(ph);
    }
  }
  // TB_STEADY=<Hz>: a steady tone near the TX, that far off its channel, as a clock in something nearby makes. A real TX had one at -19.7 kHz
  static const char *steady; static int asked; if (!asked) { steady = getenv("TB_STEADY"); asked = 1; }
  if (steady && !who) for (int i = 0; i < CHUNK; i++) {
    const double ph = 2 * M_PI * fmod((62500 + atof(steady) - B[0].a.tuned * SPOT_HZ) * ((now + i) / FS), 1);
    re[i] += amp_for(8.5) * cos(ph); im[i] -= amp_for(8.5) * sin(ph);
  }
  // how high the noise comes out in the radio's own numbers. A real board's is only a few steps, so TB_LSB=4 shows what rounding does
  static double lsb; if (!lsb) lsb = getenv("TB_LSB") ? atof(getenv("TB_LSB")) * 8 : 300;   // x8: the feed keeps three bits below the radio's step
  // and the radio's own steady offset, in the same numbers. A real board's was 2 to 15, and changed at each restart
  static double dc = -1; if (dc < 0) dc = getenv("TB_DC") ? atof(getenv("TB_DC")) * 8 : 0;
  const double g = gain_of(who);
  for (int i = 0; i < CHUNK; i++) {
    if (auto_on) { re[i] = re[i] * g + gauss() * RX_NOISE * .3; im[i] = im[i] * g + gauss() * RX_NOISE * .3; }
    double x = re[i] * lsb + dc, y = im[i] * lsb + dc * .3;
    if (auto_on) {                       // a real board's numbers: noise a couple of steps high, and the converter full at 1024, all x8
      x = re[i] * 16 + dc; y = im[i] * 16 + dc * .3;
      x = x > 8192 ? 8192 : x < -8192 ? -8192 : x; y = y > 8192 ? 8192 : y < -8192 ? -8192 : y;
    }
    iq[i][0] = x > 32767 ? 32767 : x < -32768 ? -32768 : (int16_t)lrint(x);
    iq[i][1] = y > 32767 ? 32767 : y < -32768 ? -32768 : (int16_t)lrint(y);
  }
}

// ---- the boards -----------------------------------------------------------------------------------------------------
static chat_t CH[2];
static up_t UP[2]; static int updating;
static up_view_t up_view(int w) {
  const peer_t *q = &B[w].p.peer[0];
  return (up_view_t){raw_ms(now), q->has_sess && q->reached, B[w].a.slow, slow_mode, B[w].p.maxlen, q->heard_ms, q->snr2_rx};
}
static int act(proto_t *p, int peer, const uint8_t *msg, int len, uint8_t *ans) {
  board_t *b = p->board;
  if (msg[0] == B_CHAT) { ans[0] = (uint8_t)chat_heard(&CH[b - B], peer, msg, len, raw_ms(now)); return 1; }
  if (msg[0] == B_UPDATE && updating) { const up_view_t v = up_view((int)(b - B)); return up_heard(&UP[b - B], peer, msg, len, &v, ans); }
  (void)peer;
  if (msg[0] >= B_YOURS && msg[0] <= B_YOURS_END && len == 3) {
    int id = msg[1] << 8 | msg[2];
    b->acted[id]++;
    ans[0] = ANS_DONE; return 1;
  }
  if (msg[0] == B_REPORT) { ans[0] = ANS_DONE; ans[1] = msg[1]; for (int i = 2; i < 24; i++) ans[i] = (uint8_t)(i * 11); return 24; }   // as long as slow mode's get
  if (msg[0] == B_INPUT || (msg[0] >= B_OPEN && msg[0] <= B_OFF)) { ans[0] = ANS_REFUSED; return 1; }   // outputs not allowed yet
  if (msg[0] == B_TEXT || msg[0] == B_RAW || msg[0] == B_TEMP || msg[0] == B_HUMID || msg[0] == B_VIB) { ans[0] = ANS_DONE; return 1; }
  b->wrong += msg[0] >= B_YOURS && msg[0] <= B_YOURS_END;   // one of ours, but not the shape we sent
  return 0;
}
static void boot(int who, const char *name, const char *other, int tx) {
  board_t *b = &B[who];
  b->name = name;
  if (!b->mem.next) {
    for (int t = 0; t < SLOTS; t++) b->mem.tab[t] = malloc(PIPS * FIRST);
    b->mem.next = malloc(PIPS * NEXT); b->mem.lost = malloc(PIPS * LOSTN); b->mem.sum = malloc(FIRST * 2); b->mem.looks = malloc(LOOKSIZE * 2); b->mem.tone = malloc(TONESIZE); b->mem.batch = malloc(BATCHSIZE);
  }
  int32_t xtal = b->p.peer[0].xtal_hz; int has = b->p.peer[0].has_xtal;   // kept in the board's settings
  proto_init(&b->p, name, tx, 60, act, rand32);
  b->p.board = b;
  proto_add_peer(&b->p, other, GROUP);
  b->p.peer[0].xtal_hz = xtal; b->p.peer[0].has_xtal = has;
  air_init(&b->a, &b->p, &b->mem);
  if (getenv("TB_DEAF") && who) b->a.ch.rx.mem.tone = 0;       // an RX that can't find tones, so the TX has to do the finding
  air_set_slow(&b->a, slow_mode);
  b->a.seek = getenv("TB_NOSEEK") == NULL;
  b->timer_shift = 0; memset(&b->keep, 0, sizeof b->keep);
  b->a.ch.raw = b->a.ch.tick_raw = b->a.ch.phase = now;   // the board's timeline is the same clock as everyone's
  b->alive = 1; b->deaf = b->idle = 0; b->run_from = now;
  // TB_LATE: the radio starts this many ms after the board's clock does, as on a real board
  if (getenv("TB_LATE")) { b->idle = 1; b->idle_until = now + (uint64_t)atoi(getenv("TB_LATE")) * (RAW_HZ / 1000); }
}
// The work of reading, in the time a real board has left in slow mode: about a tenth of core 0 and four tenths of core 1, by the load
// it measured. At normal speed a real board can't keep up yet, so there it's done at once and only the protocol is tested.
static double core0_part = .10, core1_part = .40;
static void work(board_t *b) {
  rx_t *r = &b->a.ch.rx;
  if (!b->a.slow) { while (rx_work(r) || r->job.want != r->job.done) rx_row_piece(&r->job); return; }
  if (!r->reading) { b->spare0 = b->spare1 = 0; return; }
  b->spare0 += CHUNK * 4 * core0_part; b->spare1 += CHUNK * 4 * core1_part;
  while (b->spare1 > 0 && r->job.want != r->job.done) { rx_row_piece(&r->job); b->spare1 -= 25; }
  while (b->spare0 > 0 && rx_work(r)) {
    b->spare0 -= 50;
    while (b->spare1 > 0 && r->job.want != r->job.done) { rx_row_piece(&r->job); b->spare1 -= 25; }
  }
  if (b->spare0 > 100) b->spare0 = 100;                    // time that isn't used is gone
  if (b->spare1 > 100) b->spare1 = 100;
}
// The board's main loop, in the same order as src/main.c. What the radio does during a break or a send isn't heard, and the
// receiver only finds out when the next run starts.
static void step(int who) {
  board_t *b = &B[who];
  if (!b->alive) return;
  int16_t iq[CHUNK][2];
  radio(who, iq);
  uint64_t t_now = board_time(b);
  if (b->deaf) {
    if (now < b->deaf_until) return;
    b->deaf = 0;
    air_sent(&b->a, t_now - (now - b->deaf_from), t_now - (now - b->deaf_until));
    b->idle = 1; b->idle_until = now + RESTORE_RAW;
    return;
  }
  if (b->idle) {
    if (now < b->idle_until) return;
    if (air_tune(&b->a) != b->a.tuned) { b->a.tuned = air_tune(&b->a); b->idle_until = now + RESTORE_RAW; return; }   // tuning
    b->idle = 0; b->run_from = now;
    if (t_now > b->a.ch.raw) chain_gap(&b->a.ch, t_now - b->a.ch.raw);
  }
  air_t *a = &b->a;
  air_samples(a, (const int16_t (*)[2])iq, CHUNK);
  work(b);
  // core 0's spare time while it only listens, taken as an eighth of the core, goes to the patterns
  for (b->spare += CHUNK / 8.0; b->spare >= GO_PATTERNS * PATTERN_RAW; b->spare -= GO_PATTERNS * PATTERN_RAW) if (!air_spare(a)) { b->spare = 0; break; }
  int busy = a->ch.rx.reading || a->expecting || air_news(a);
  if (!air_news(a) && !air_break_ok(a, now - b->run_from) && !(a->tx_due && t_now + PREP_RAW + 1250 >= a->tx_at)) return;
  // a break
  int budget = 0;
  if (!busy && !a->tx_due) budget = air_no_table(a) ? FIRST_GOES : BREAK_GOES;
  int before = a->tables_next;
  int due = air_poll(a, t_now, budget);
  over += due && a->out.expect && a->hint_until;
  if ((due || a->tx_due) && a->tx_at <= t_now + PREP_RAW + 2500 && !quiet[who]) { transmit(b, who); return; }
  if (mute && a->tx_due && a->tx_at <= t_now) air_sent(a, t_now, t_now + 1);      // as if it had gone, or the board would wait for ever and stop looking
  b->idle = 1; b->idle_until = now + BREAK_RAW + (budget && a->tables_next != before ? budget * GO_PATTERNS * PATTERN_RAW : 0);
}
// warm: a board's crystal slides towards this many Hz off while it sends, and back again while it listens. The other board hears a message
// slide as it goes. Only the size and the rough speed are guessed from a real board's log; it's not a model of the chip.
static double warm, warmth[2];
static void warming(void) {
  for (int i = 0; i < 2 && warm; i++) {
    const int on = B[i].deaf && now >= B[i].deaf_from;
    const double was = warmth[i];
    warmth[i] += ((on ? warm : 0) - was) * CHUNK / FS / (on ? 3 : 15);
    B[i].xtal += warmth[i] - was;
  }
}
static void run_for(double seconds) {
  uint64_t end = now + (uint64_t)(seconds * FS);
  for (; now < end; now += CHUNK) { step(0); step(1); warming(); }
}
static int wait_done(int who, double limit) {
  uint64_t end = now + (uint64_t)(limit * FS);
  B[who].p.have_done = 0;
  for (; now < end; now += CHUNK) {
    step(0); step(1); warming();
    if (B[who].p.have_done) return B[who].p.done.result;
  }
  return -1;
}
static void start(double xtal) {
  boot(0, "1a2b3c4d", "5e6f7081", 1);
  boot(1, "5e6f7081", "1a2b3c4d", 0);
  B[0].xtal = 0; B[1].xtal = xtal;
  // the phone set the TX's clock; the RX gets the time from the TX after "lost"
  proto_set_time(&B[0].p, raw_ms(now), 1767225600000ull);
  run_for(12);                           // the receivers settle, then "lost" and the time check go through
  // Two boards that have never met look through 17 slices for each other: up to a few minutes
  // ...and stays up for 10 seconds, so the "lost" tries still in flight have died down
  for (int i = 0, up = 0; i < (slow_mode ? 1800 : 600) && up < 10; i++) {
    run_for(1);
    up = B[0].p.peer[0].has_sess && B[1].p.peer[0].has_sess && B[1].p.has_clock ? up + 1 : 0;
  }
}

// ---- tests ----------------------------------------------------------------------------------------------------------
// Do the two boards agree what time it is, once they've found each other?
static int clocks(void) {
  start(-1700);
  if (!(B[0].p.peer[0].has_sess && B[1].p.has_clock)) { printf("sessions never started\n"); return 1; }
  run_for(30);
  // Until its time check gets through, the RX only has the time to within half a slot. That can take a few tries, and a new session
  int more = 0;
  for (; B[1].p.clock_rough && more < 120; more += 5) run_for(5);
  if (B[1].p.clock_rough) { printf("the time check never got through\n"); return 1; }
  int32_t d = (int32_t)(B[0].p.clock_at - B[1].p.clock_at) % (int32_t)(PROTO_SLOT_MS * 100000u);
  printf("clocks %d ms apart\n", d);
  return d > 1000 || d < -1000;
}
static int sessions_up(void) { return B[0].p.peer[0].has_sess && B[1].p.peer[0].has_sess && B[1].p.has_clock; }

static int messages(int n, double db) {
  static const char *kinds[] = {"command", "input", "temperature", "text", "raw 16", "yours", "ping", "signal", "status", "time", "dummy", "health", "report"};
  int bad = 0;
  db_now = 10;
  start(getenv("TB_XTAL") ? atof(getenv("TB_XTAL")) : -1700);
  if (!sessions_up()) {
    for (int w = 0; w < 2; w++) {
      air_t *a = &B[w].a; rx_t *r = &a->ch.rx;
      printf("board %d: clock %d sess %d sent %u answers %u heard_listen %d lost %d weak %d notable %d read %u missed %u tick %d tabs %u %u %u lost_ready %d busy %d lost_msg %d\n", w,
             B[w].p.has_clock, B[w].p.peer[0].has_sess, a->sent_msgs, a->sent_answers, r->heard_listen, r->heard_lost, r->weak, r->notable,
             a->answers_read, a->answers_missed, r->tick, r->tabslot[0], r->tabslot[1], r->tabslot[2], r->lost_ready, B[w].p.busy, B[w].p.lost_msg);
    }
    for (int w = 0; w < 2; w++) { air_t *a = &B[w].a; rx_t *r = &a->ch.rx; printf("board %d: expecting %d reading %d known %d btick %d tick %d tx_due %d waiting %d due_ms %u now_ms %u attempt %d restart_at %llu raw %llu\n", w, a->expecting, r->reading, r->known, r->btick, r->tick, a->tx_due, B[w].p.waiting, B[w].p.due_ms, raw_ms(now), B[w].p.attempt, (unsigned long long)a->ch.restart_at, (unsigned long long)a->ch.raw); }
    printf("sessions never started\n"); return 1;
  }
  db_now = db;
  if (getenv("TB_DEBUG")) for (int w = 0; w < 2; w++) fprintf(stderr, "board %d xtal %d has %d bshift %d tuned %d\n", w, B[w].p.peer[0].xtal_hz, B[w].p.peer[0].has_xtal, B[w].a.ch.rx.bshift, B[w].a.tuned);
  int id = 0;
  printf("{\"db\": %.1f, \"per_kind\": %d, \"kinds\": {", db, n);
  for (int k = 0; k < 13; k++) {
    int answered = 0, first = 0, none = 0, wrongans = 0;
    for (int i = 0; i < n; i++) {
      uint8_t m[20]; int len = 1;
      switch (k) {
      case 0: m[0] = B_OPEN; break;
      case 1: m[0] = B_INPUT; m[1] = 2 * (i % 16) + (i & 1); len = 2; break;
      case 2: m[0] = B_TEMP; m[1] = 0; m[2] = 215; len = 3; break;
      case 3: m[0] = B_TEXT; memcpy(m + 1, "hello", 5); len = 6; break;
      case 4: m[0] = B_RAW; for (int j = 1; j <= 16; j++) m[j] = (uint8_t)(i * 7 + j); len = 17; break;
      case 5: m[0] = B_YOURS + (i % 112); m[1] = (uint8_t)(id >> 8); m[2] = (uint8_t)id; len = 3; id++; break;
      case 6: m[0] = B_PING; break;
      case 12: m[0] = B_REPORT; m[1] = (uint8_t)(i & 1); m[2] = 60; m[3] = 90; len = 4; break;
      case 7: m[0] = B_SIGNAL; break;
      case 8: m[0] = B_STATUS; break;
      case 9: m[0] = B_TIME; break;
      case 11: m[0] = B_HEALTH; B[1].p.health[0] = 96; B[1].p.health[4] = (uint8_t)(3 + i); break;
      default: m[0] = B_DUMMY; break;
      }
      while (B[0].p.busy) run_for(0.05);
      proto_send(&B[0].p, 0, m, len, raw_ms(now));
      int r = wait_done(0, slow_mode ? 100 : 20);
      if (r == R_ANSWERED) {
        answered++; first += B[0].p.done.tries == 1;
        int a0 = B[0].p.done.ans[0];
        int want = (k == 0 || k == 1) ? ANS_REFUSED : ANS_DONE;
        if (a0 != want) wrongans++;
      } else {
        none++;
        if (getenv("TB_DEBUG")) for (int w = 0; w < 2; w++) { air_t *a = &B[w].a; fprintf(stderr, "  miss k%d i%d board %d heard %d weak %d read %u missed %u acted %u sess %d xtal %d\n", k, i, w, a->ch.rx.heard_listen, a->ch.rx.weak, a->answers_read, a->answers_missed, B[w].p.acted, B[w].p.peer[0].has_sess, B[w].p.peer[0].xtal_hz); }
      }
      run_for((0.1 + uni() * 0.4) * (slow_mode ? SLOW : 1));
    }
    printf("%s\"%s\": {\"answered\": %d, \"first_try\": %d, \"no_answer\": %d, \"wrong_answer\": %d}", k ? ", " : "", kinds[k], answered, first, none, wrongans);
    bad += wrongans;
    fflush(stdout);
  }
  if (getenv("TB_DEBUG")) for (int w = 0; w < 2; w++) {
    air_t *a = &B[w].a; rx_t *q = &a->ch.rx;
    fprintf(stderr, "board %d: sent %u answers sent %u, heard %d lost %d, no table %d, weak %d, answers read %u missed %u\n", w, a->sent_msgs, a->sent_answers, q->heard_listen, q->heard_lost, q->notable, q->weak, a->answers_read, a->answers_missed);
  }
  int twice = 0, missing = 0;
  for (int i = 0; i < id; i++) { twice += B[1].acted[i] > 1; missing += B[1].acted[i] == 0; }
  printf("}, \"acted_twice\": %d, \"never_acted\": %d, \"read_wrong\": %d, \"ignored_old\": %u, \"repeats\": %u}\n", twice, missing, B[1].wrong,
         B[1].p.ignored_old, B[1].p.repeats);
  return bad || twice || B[1].wrong;
}

static void replay(const tx_t *t, uint64_t at) {
  tx_t *c = &txs[ntx++ % MAXTX];
  *c = *t; c->start = at; c->from = 2;  // from nobody: both boards hear it
}
// The "lost" that started this session is played back, then a command that has been acted on already. The board that answered that "lost" must not
// act on it again, and the pair must carry on. caller: which board starts the session, so the other one is attacked
static int ping_from(int who);
// The slot count starts again when the board's 32-bit time runs out, or when a phone sets the time after 46 days (phone). Messages recorded near the start would fit again, so the session must end, and a new one start
static int wrap(int phone) {
  boot(0, "1a2b3c4d", "5e6f7081", 1); boot(1, "5e6f7081", "1a2b3c4d", 0); B[1].xtal = 800;
  proto_set_time(&B[0].p, raw_ms(board_time(&B[0])), 4000000000ull * 442 - 60000);
  if (!phone) B[0].p.clock_at = raw_ms(board_time(&B[0])) + 60000;      // 60 s until it runs out
  for (int i = 0; i < 500 && !(sessions_up() && B[0].p.peer[0].reached && B[1].p.peer[0].reached); i++) run_for(.1);
  uint8_t was[2][32]; for (int w = 0; w < 2; w++) memcpy(was[w], B[w].p.peer[0].sess, 32);
  const uint32_t top = proto_slot(&B[0].p, raw_ms(board_time(&B[0])));
  if (phone) { run_for(1); proto_set_time(&B[0].p, raw_ms(board_time(&B[0])), 4000000000ull * 442 + 20000); }
  int t = 0; for (; t < 200 && proto_slot(&B[0].p, raw_ms(board_time(&B[0]))) >= top; t++) run_for(.5);
  const double at = now / FS; int in_old = 0;
  for (t = 0; t < 400; t++) {
    run_for(.25);
    for (int w = 0; w < 2; w++) if (proto_slot(&B[w].p, raw_ms(board_time(&B[w]))) < 100 && B[w].p.peer[0].has_sess && !memcmp(was[w], B[w].p.peer[0].sess, 32)) in_old++;
    if (sessions_up() && B[0].p.peer[0].reached && B[1].p.peer[0].reached && !memcmp(B[0].p.peer[0].sess, B[1].p.peer[0].sess, 32) && memcmp(was[0], B[0].p.peer[0].sess, 32)) break;
  }
  const double took = now / FS - at; const int ok = t < 400 && (ping_from(0) || ping_from(0));
  printf("%s, the slots start again from %u: %s after %.1f s, old session used in the new count %d times, then a ping was %s\n", phone ? "a phone sets the time" : "the time runs out", top, t < 400 ? "a new session" : "NO new session", took, in_old, ok ? "answered" : "NOT answered");
  return !ok || in_old;
}
static int replay_lost(int caller, int cut) {
  const int them = !caller, id = 700 + caller + 2 * cut; int bad = 0;
  for (int go = 0; go < 6; go++) {      // it's by chance who calls first, so restart one until it's the right one
    boot(caller, caller ? "5e6f7081" : "1a2b3c4d", caller ? "1a2b3c4d" : "5e6f7081", !caller); B[caller].xtal = caller ? 800 : 0; if (!caller) proto_set_time(&B[0].p, raw_ms(board_time(&B[0])), 1767225600000ull + now / 250);
    for (int i = 0; i < 1200 && !(B[0].p.peer[0].reached && B[1].p.peer[0].reached && sessions_up()); i++) run_for(.1);
    if (B[caller].p.peer[0].lost_answered && !B[them].p.peer[0].lost_answered) break;
    B[them].p.peer[0].lost_answered = 0;
  }
  while (B[0].p.busy || B[1].p.busy) run_for(.05);
  const tx_t lost = last_lost[caller]; const uint32_t drops = B[them].p.peer[0].drops;
  uint8_t m[3] = {B_YOURS, (uint8_t)(id >> 8), (uint8_t)id}, sess[32]; memcpy(sess, B[them].p.peer[0].sess, 32);
  B[them].acted[id] = 0;
  proto_send(&B[caller].p, 0, m, 3, raw_ms(board_time(&B[caller])));
  if (wait_done(caller, slow_mode ? 60 : 20) != R_ANSWERED) { printf("the real message didn't get through\n"); return 1; }
  const tx_t msg = last_msg[caller]; const uint64_t sent = now;
  if (cut) {                            // it loses power, and starts a new session of its own
    boot(them, them ? "5e6f7081" : "1a2b3c4d", them ? "1a2b3c4d" : "5e6f7081", !them); B[them].xtal = them ? 800 : 0; if (!them) proto_set_time(&B[0].p, raw_ms(board_time(&B[0])), 1767225600000ull + now / 250);
    for (int i = 0; i < 300 && !(B[them].p.peer[0].has_sess && B[them].p.has_clock); i++) run_for(.05);
  }
  quiet[caller] = 1;                    // the worst case: the real one has nothing to say
  uint8_t in[32]; memcpy(in, B[them].p.peer[0].sess, 32);
  int plays = 0;
  for (; plays < 6; ) {
    const uint32_t before = B[them].a.ch.rx.heard_lost; plays++;
    replay(&lost, now + FS / 20); run_for(slow_mode ? 3.4 : 1);
    if ((uint32_t)B[them].a.ch.rx.heard_lost != before) break;
  }
  run_for(slow_mode ? 6 : 2.5);
  const int moved = memcmp(in, B[them].p.peer[0].sess, 32) != 0, back = !memcmp(sess, B[them].p.peer[0].sess, 32);
  replay(&msg, now); const double age = (now - sent) / FS; run_for(slow_mode ? 4 : 2);
  quiet[caller] = 0;
  const int acts = B[them].acted[id];
  bad += acts != 1;
  run_for(slow_mode ? 16 : 8);
  const int same = !memcmp(in, B[them].p.peer[0].sess, 32), ok = ping_from(caller) || (run_for(20), ping_from(caller));
  if (!cut) bad += !same || B[them].p.peer[0].drops != drops;
  bad += !ok;
  printf("%s attacked%s: its \"lost\" played back %d time(s) %s, then a message %.0f s old: acted on %d time(s) in all%s. Then a ping was %s\n", them ? "RX" : "TX", cut ? " after a power cut" : "", plays,
         back && moved ? "brought the old session back" : moved ? "started a trial" : "did nothing", age, acts, cut ? "" : same ? ", back in its own session, no drop" : ", NOT back in its own session", ok ? "answered" : "NOT answered");
  return bad;
}
// A stranger with no key plays things back to break the lock, not to be obeyed. The lock has to survive, or come back soon.
static double locked_after(double limit, const tx_t *lost, int spots) {      // both from power-up, with this "lost" played every 2.5 s (0: none)
  boot(0, "1a2b3c4d", "5e6f7081", 1); boot(1, "5e6f7081", "1a2b3c4d", 0); B[1].xtal = 800;
  proto_set_time(&B[0].p, raw_ms(board_time(&B[0])), 1767225600000ull + now / 250);
  for (int w = 0; w < 2; w++) B[w].p.check_on = 1;
  const uint64_t from = now; int up = 0;
  for (int i = 0; i < (int)(limit * 10); i++) {
    if (lost && i % 25 == 0) { tx_t t = *lost; t.at += spots; replay(&t, now); }
    run_for(.1);
    up = sessions_up() && B[0].p.peer[0].reached && B[1].p.peer[0].reached && !B[0].p.peer[0].trial_ms && !B[1].p.peer[0].trial_ms ? up + 1 : 0;
    if (up == 20) return (now - from) / FS - 2;
  }
  return -1;
}
// Someone who can jam a message and play it on another frequency while it's still new: the RX has never had it, so it obeys it. That can't be told from
// a crystal that moved, so what counts is that one can't take the RX out of its TX's reach, and how soon it's back after several in a row.
static int heldback(int seed, int only) {
  int bad = 0; const double k = slow_mode ? SLOW : 1;
  for (int many = only ? only : 1; many <= (only ? only : 4); many++) for (int i = 0; i < 3; i++) {
    for (int j = seed * 7 + i; j; j--) uni();
    db_now = 15;
    if (locked_after(300 * k, 0, 0) < 0) { printf("never locked\n"); return 1; }
    run_for(5 * k); while (B[0].p.busy || B[1].p.busy) run_for(.05);
    const int32_t was = B[1].p.peer[0].xtal_hz; int took = 0; const int home = B[1].a.home[0];
    for (int m = 0; m < many; m++) {
      const uint8_t b[1] = {B_PING}; const unsigned acted = B[1].p.acted;
      held = 1; proto_send(&B[0].p, 0, b, 1, raw_ms(now)); last_msg[0].n = 0;
      for (int j = 0; j < 100 && !last_msg[0].n; j++) run_for(.05);
      // as far off as it can be heard, from wherever it's listening now
      run_for(slow_mode ? 3 : 1); tx_t t = last_msg[0]; t.amp = amp_for(15); t.at += 7 + B[1].a.home[0] - home; quiet[0] = 1; replay(&t, now); run_for(slow_mode ? 4 : 1.5); quiet[0] = 0;
      took += B[1].p.acted != acted;
      while (B[0].p.busy && B[0].p.waiting) run_for(.05);
      B[0].p.busy = 0;
    }
    held = 0;
    const int32_t led = B[1].p.peer[0].xtal_hz - was; const uint64_t from = now; int ok = 0;
    while (!ok && (now - from) / FS < 200 * k) { ok = ping_from(0); if (!ok) run_for(1); }
    printf("%d held back, %d obeyed, RX led %+d Hz, a real ping answered %s%.0f s later\n", many, took, led, ok ? "" : "NOT in ", (now - from) / FS);
    bad += !ok || (many == 1 && (now - from) / FS > 12 * k); fflush(stdout);
  }
  printf("%s\n", bad ? "FAILED" : "passed");
  return bad;
}
static int breaking(int seed) {
  int bad = 0; const double k = slow_mode ? SLOW : 1;
  for (int i = seed * 7; i; i--) uni();
  db_now = 10;
  if (locked_after(300 * k, 0, 0) < 0) { printf("never locked\n"); return 1; }
  run_for(5 * k);
  if (!ping_from(0)) { printf("the real ping wasn't answered\n"); return 1; }
  // 1. a message it has already had, further and further off: it mustn't lead the RX away
  const tx_t msg = last_msg[0]; const int32_t was = B[1].p.peer[0].xtal_hz;
  quiet[0] = 1;
  for (int i = 1; i <= 4; i++) { tx_t t = msg; t.at += 6 * i; replay(&t, now); run_for((slow_mode ? 4 : 1.5)); }
  quiet[0] = 0;
  const int led = abs(B[1].p.peer[0].xtal_hz - was) > 1000, ok1 = ping_from(0) || ping_from(0);
  printf("a repeat played back 3 to 11 kHz off %s, and then a ping was %s\n", led ? "LED THE RX AWAY" : "moved nothing", ok1 ? "answered" : "NOT answered");
  bad += led || !ok1;
  // 2. an old "lost", four times in a row: the pair must stay in its session
  while (B[0].p.busy || B[1].p.busy) run_for(.05);
  uint8_t sess[32]; memcpy(sess, B[0].p.peer[0].sess, 32);
  const tx_t lost = last_lost[0].n ? last_lost[0] : last_lost[1]; const int who = last_lost[0].n ? 1 : 0;
  for (int i = 0; i < 4; i++) { replay(&lost, now); run_for(3 * k); }
  run_for(8 * k);
  const int same = !memcmp(sess, B[who].p.peer[0].sess, 32);
  printf("four old \"lost\"s in a row: %s\n", same ? "still in its session" : "KNOCKED OUT of its session");
  bad += !same;
  // 3. first locks with an old "lost" played every 2.5 s, 3.7 kHz off
  for (int i = 0; i < 4; i++) {
    const double t = locked_after(200 * k, &lost, 8);
    printf("a first lock with an old \"lost\" every 2.5 s, off to one side: %.0f s\n", t);
    bad += t < 0;
  }
  printf("%s\n", bad ? "FAILED" : "passed");
  return bad;
}
static int attacks(void) {
  int fails = 0;
  db_now = 10;
  start(800);
  if (!sessions_up()) { printf("sessions never started\n"); return 1; }
  // a real message, recorded
  uint8_t m[3] = {B_YOURS, 0, 1};
  while (B[0].p.busy || B[1].p.busy) run_for(0.05);
  proto_send(&B[0].p, 0, m, 3, raw_ms(now));
  if (wait_done(0, 20) != R_ANSWERED || B[1].acted[1] != 1) { printf("the real message didn't get through\n"); return 1; }
  int k0 = ntx - 1;
  while (txs[k0 % MAXTX].from != 0) k0--;                  // the try that was answered
  tx_t rec = txs[k0 % MAXTX];
  int n = B[1].acted[1];
  // 1. played back straight away  2. a slot later  3. after a power cut on the RX  4. after a power cut on the TX
  replay(&rec, now + FS / 2); run_for(3);
  fails += B[1].acted[1] != n; printf("replayed at once: acted %d time(s) in all\n", B[1].acted[1]);
  run_for(10.5); replay(&rec, now); run_for(3);
  fails += B[1].acted[1] != n; printf("replayed a slot later: acted %d time(s)\n", B[1].acted[1]);
  boot(1, "5e6f7081", "1a2b3c4d", 0); B[1].xtal = 800; B[1].acted[1] = 0; run_for(1.0); replay(&rec, now); run_for(3);
  fails += B[1].acted[1] != 0; printf("replayed after the RX lost power: acted %d time(s)\n", B[1].acted[1]);
  run_for(15);
  boot(0, "1a2b3c4d", "5e6f7081", 1); run_for(1.0); replay(&rec, now); run_for(3);
  fails += B[1].acted[1] != 0; printf("replayed after the TX lost power: acted %d time(s)\n", B[1].acted[1]);
  // 5. a played-back "lost": the RX answers it and moves to a session nobody else has; the real TX must win it back
  run_for(20);
  int k1 = -1;
  for (int k = 0; k < ntx && k < MAXTX; k++) if (txs[k].from == 0 && txs[k].n == 5) k1 = k;   // a "lost" from the TX
  if (k1 >= 0) {
    replay(&txs[k1], now); run_for(25);
    uint8_t m2[3] = {B_YOURS, 0, 2};
    while (B[0].p.busy) run_for(0.05);
    proto_send(&B[0].p, 0, m2, 3, raw_ms(now));
    int r = wait_done(0, 60);
    if (r != R_ANSWERED) { r = (proto_send(&B[0].p, 0, m2, 3, raw_ms(now)), wait_done(0, 60)); }
    printf("after a played-back lost the pair %s\n", r == R_ANSWERED ? "found each other again" : "did NOT recover");
    fails += r != R_ANSWERED;
  }
  for (int k = 0; k < 4; k++) fails += replay_lost(k & 1, k >> 1);
  // 6. the wrong key: a third board with another group's key tries to switch something
  {
    proto_t evil; uint8_t other[32]; memcpy(other, GROUP, 32); other[0] ^= 1;
    proto_init(&evil, "1a2b3c4d", 1, 60, 0, rand32);
    proto_add_peer(&evil, "5e6f7081", other);
    evil.has_clock = 1; evil.clock_at = B[0].p.clock_at; evil.peer[0].has_sess = 0;
    uint8_t m3[3] = {B_YOURS, 0, 3}, sp[PROTO_MAXSYM][PIPS];
    tx_t *t = &txs[ntx++ % MAXTX];
    t->n = proto_symbols(&evil, 0, "message", proto_slot(&evil, raw_ms(now)), 0, 0, m3, 3, 0, 0, 0, sp);
    memcpy(t->spots, sp, sizeof sp[0] * t->n); t->from = 2; t->start = now; t->amp = amp_for(12); t->blast = 0; t->at = 0;
    run_for(3);
    fails += B[1].acted[3] != 0; printf("the wrong key: acted %d time(s)\n", B[1].acted[3]);
  }
  // 7. every spot blasted for 5 seconds
  {
    tx_t *t = &txs[ntx++ % MAXTX];
    t->n = 36; t->from = 2; t->start = now; t->amp = amp_for(15); t->blast = 1; t->at = 0;
    unsigned before = B[1].p.acted;
    run_for(6);
    fails += B[1].p.acted != before; printf("every spot blasted: %u message(s) acted on\n", B[1].p.acted - before);
  }
  printf("attacks %s\n", fails ? "FAILED" : "passed");
  return fails;
}

// How long do two boards that have never met take to find each other, with their crystals this far apart (Hz)?
static int find(double hz, double db) {
  db_now = db;
  boot(0, "1a2b3c4d", "5e6f7081", 1); boot(1, "5e6f7081", "1a2b3c4d", 0);
  B[0].xtal = hz / 2; B[1].xtal = -hz / 2;
  proto_set_time(&B[0].p, raw_ms(now), 1767225600000ull);
  double t = 0, limit = slow_mode ? 3600 : 900;
  while (t < limit && !(sessions_up() && B[0].p.peer[0].reached && B[1].p.peer[0].reached)) { run_for(.5); t += .5; }
  printf("%.0f Hz apart: %s after %.0f s, they make it %d and %d Hz\n", hz, t < limit ? "found" : "NOT found", t, B[0].p.peer[0].xtal_hz, B[1].p.peer[0].xtal_hz);
  int fails = t >= limit || fabs(B[1].p.peer[0].xtal_hz - hz) > 700 || fabs(B[0].p.peer[0].xtal_hz + hz) > 700;
  if (fails) return 1;
  run_for(slow_mode ? 40 : 10);
  uint8_t m[1] = {B_PING};
  while (B[0].p.busy) run_for(0.05);
  proto_send(&B[0].p, 0, m, 1, raw_ms(now));
  int r = wait_done(0, slow_mode ? 160 : 40);
  if (r != R_ANSWERED) printf("  and then a ping wasn't answered\n");
  if (getenv("TB_MAX") && t > atof(getenv("TB_MAX"))) { printf("  too slow: it has to be under %s s\n", getenv("TB_MAX")); return 1; }
  if (over) printf("  a board sent over the message it was waiting for, %d time(s)\n", over);
  return r != R_ANSWERED || over;
}
// First locks from nothing, over and over: both boards forget each other and the time, and start up to TB_APART ms apart. Which starts first takes turns.
static int firsts(int n, double hz, double db) {
  const double apart = getenv("TB_APART") ? atof(getenv("TB_APART")) : 700, limit = slow_mode ? 600 : 200;
  double all = 0, worst = 0; int bad = 0;
  db_now = db;
  for (int k = 0; k < n; k++) {
    const int late = k & 1;
    const uint64_t from = now, other = now + (uint64_t)(apart / 1000 * FS * (rand32() % 1000) / 1000);
    int up = 0;
    for (int w = 0; w < 2; w++) { memset(&B[w].p.peer[0], 0, sizeof B[w].p.peer[0]); B[w].alive = 0; }
    boot(late ^ 1, late ? "1a2b3c4d" : "5e6f7081", late ? "5e6f7081" : "1a2b3c4d", late);
    double t = 0;
    B[0].xtal = hz / 2; B[1].xtal = -hz / 2;
    for (; t < limit; now += CHUNK) {
      if (!up && now >= other) { up = 1; boot(late, late ? "5e6f7081" : "1a2b3c4d", late ? "1a2b3c4d" : "5e6f7081", !late); B[late].xtal = late ? -hz / 2 : hz / 2; }
      step(0); step(1); warming();
      t = (double)(now - from) / FS;
      if (up && sessions_up() && B[0].p.peer[0].reached && B[1].p.peer[0].reached) break;
    }
    printf("%.1f ", t); fflush(stdout);
    all += t; if (t > worst) worst = t;
    bad += t >= limit;
    run_for(.3 + rand32() % 1000 / 1000.);
  }
  printf("| average %.1f s, slowest %.1f s\n", all / n, worst);
  if (getenv("TB_MAX") && worst > atof(getenv("TB_MAX"))) { printf("  too slow: it has to be under %s s\n", getenv("TB_MAX")); return 1; }
  return bad != 0;
}
// One board of a locked pair restarts, over and over, or (what 2) both hear nothing for a while. How long until they're in touch again? They know each other's frequency.
static int again(int n, int what, double db) {
  const double hz = getenv("TB_XTAL") ? atof(getenv("TB_XTAL")) : 18500, limit = 600;
  double all = 0, worst = 0;
  db_now = db;
  for (int w = 0; w < 2; w++) { boot(w, w ? "5e6f7081" : "1a2b3c4d", w ? "1a2b3c4d" : "5e6f7081", !w); B[w].p.check_on = 1; B[w].xtal = w ? -hz / 2 : hz / 2; }
  for (int i = 0; i < 600 && !(sessions_up() && B[0].p.peer[0].reached && B[1].p.peer[0].reached); i++) run_for(.5);
  for (int k = 0; k < n; k++) {
    run_for(20 + rand32() % 20000 / 1000.);
    for (int i = 0; i < 600 && !(sessions_up() && B[0].p.peer[0].reached && B[1].p.peer[0].reached); i++) run_for(.5);
    if (what < 2) { const double x = B[what].xtal + (k & 1 ? -1 : 1) * (getenv("TB_JUMP") ? atof(getenv("TB_JUMP")) : 0); boot(what, what ? "5e6f7081" : "1a2b3c4d", what ? "1a2b3c4d" : "5e6f7081", !what); B[what].p.check_on = 1; B[what].xtal = x; }
    else { db_now = -60; for (int i = 0; i < 400 && (B[0].p.peer[0].reached || B[1].p.peer[0].reached); i++) run_for(.5); run_for(rand32() % 20000 / 1000.); db_now = db;
      // TB_THINK: meanwhile the RX has come to believe they're this far apart. On the walk of 29 December the gap had been past 29.3 kHz and come back
      if (getenv("TB_THINK")) { const double z = atof(getenv("TB_THINK")); peer_t *q = &B[1].p.peer[0]; q->xtal_hz = (int32_t)z; q->sure = (int16_t)(z / 228.882 + .5); B[1].a.home[0] = (int)(z / SPOT_HZ + .5); } }
    const uint64_t from = now; double t = 0;
    for (; t < limit; now += CHUNK) {
      step(0); step(1); warming();
      t = (double)(now - from) / FS;
      if (sessions_up() && B[0].p.peer[0].reached && B[1].p.peer[0].reached && (what == 2 || B[what].p.peer[0].has_sess)) break;
    }
    printf("%.1f ", t); fflush(stdout);
    all += t; if (t > worst) worst = t;
  }
  printf("| average %.1f s, slowest %.1f s\n", all / n, worst);
  if (getenv("TB_MAX") && worst > atof(getenv("TB_MAX"))) { printf("  too slow: it has to be under %s s\n", getenv("TB_MAX")); return 1; }
  return worst >= limit;
}
// Two boards looking for each other and hearing nothing, on radios as quiet as TB_LSB says: any tone they follow is one they made themselves.
static int alone(void) {
  quiet[0] = quiet[1] = mute = 1;
  boot(0, "1a2b3c4d", "5e6f7081", 1); boot(1, "5e6f7081", "1a2b3c4d", 0);
  if (getenv("TB_SEED")) for (int i = atoi(getenv("TB_SEED")) * 1003; i > 0; i--) (void)uni();
  run_for(getenv("TB_FOR") ? atof(getenv("TB_FOR")) : slow_mode ? 90 : 45);
  const int n = B[0].a.hints + B[1].a.hints;
  printf("nobody sending: %d false tone(s) followed\n", n);
  return n > 1;      // noise alone makes about one in ten minutes in slow mode, so none in 90 s is mostly luck. Two would be a fault
}
// The loudness test: board 0 sends a steady tone. Does board 1 find it, and get its frequency and strength right? Nothing when it's off.
static int tone(void) {
  int fails = 0;
  boot(0, "1a2b3c4d", "5e6f7081", 1); boot(1, "5e6f7081", "1a2b3c4d", 0);
  quiet[0] = 1;
  static const double off[] = {0, 3000, -20000, 48000, -48000}, dbs[] = {20, 6, 3, 10, 10};
  for (int i = -1; i < 5; i++) {
    air_meter(&B[1].a, raw_ms(now)); run_for(.2);
    memset(&B[1].a.tone, 0, sizeof B[1].a.tone);
    if (i >= 0) {
      B[0].xtal = off[i]; B[1].xtal = 0;
      tx_t *t = &txs[ntx++ % MAXTX];
      t->from = 0; t->start = now; t->n = 14; t->amp = amp_for(dbs[i]); t->blast = 0; t->at = 0; t->hold = 1;
      memset(t->spots, 64, sizeof t->spots);
    }
    run_for(2.2);
    tone_t *q = &B[1].a.tone;
    double snr = (q->db10 - q->noise10) / 10., hz = q->halves * SPOT_HZ / 2;
    if (i < 0) printf("nothing sending: clearest %.1f dB above the noise\n", snr);
    else printf("a tone %.0f dB above the noise, %.0f Hz off: found %.1f dB, %.0f Hz\n", dbs[i], off[i], snr, hz);
    if (i < 0) fails += snr > 5; else fails += fabs(hz - off[i]) > SPOT_HZ ||      // in noise it can pick the spot next door
                                     snr < dbs[i] - 5 || snr > dbs[i] + 3;
  }
  // a loud message, hopping about: not a tone
  memset(&B[1].a.tone, 0, sizeof B[1].a.tone);
  tx_t *t = &txs[ntx++ % MAXTX];
  t->from = 0; t->start = now; t->n = 14; t->amp = amp_for(30); t->blast = 0; t->at = 0; t->hold = 1;
  for (int i = 0; i < 14 * PIPS; i++) t->spots[i / PIPS][i % PIPS] = (uint8_t)(uni() * SPOTS);
  run_for(2.2);
  const int up = B[1].a.tone.db10 - B[1].a.tone.noise10;
  printf("a loud message: clearest %.1f dB above the noise\n", up / 10.);
  return fails + (up > 40);
}
// The pilot carrier on both boards, the second started a few seconds after the first. fake: someone else sends steady tones as well.
static int pilot(double hz, double db, int fake) {
  db_now = db;
  boot(0, "1a2b3c4d", "5e6f7081", 1); boot(1, "5e6f7081", "1a2b3c4d", 0);
  B[0].xtal = 0; B[1].xtal = hz;
  proto_set_time(&B[0].p, raw_ms(now), 1767225600000ull);
  run_for(2 + uni() * 3);
  air_pilot(&B[0].a, raw_ms(now), 1);
  run_for(uni() * 5);
  air_pilot(&B[1].a, raw_ms(now), 1);
  const uint64_t t0 = now;
  double met = 0;
  uint64_t next = 0;
  while (now - t0 < 600 * (uint64_t)FS) {
    if (fake && now >= next) {
      tx_t *t = &txs[ntx++ % MAXTX];
      t->from = 2; t->start = now; t->n = 2; t->amp = amp_for(db); t->blast = 0; t->at = 0; t->hold = slow_mode ? SLOW : 1;
      memset(t->spots, (int)(uni() * 128), sizeof t->spots);
      next = now + (uint64_t)((1 + uni()) * (slow_mode ? SLOW : 1) * FS);
    }
    run_for(.1);
    if (B[0].p.peer[0].has_xtal && B[1].p.peer[0].has_xtal && !met) met = (now - t0) / FS;
    if (B[0].a.pilot_took && B[1].a.pilot_took) break;
  }
  const int ok = B[0].a.pilot_took && B[1].a.pilot_took;
  printf("%.0f Hz apart, pilot carrier on%s: %s after %.0f s (offsets known at %.0f s), %u and %u tones followed, they make it %d and %d Hz\n", hz, fake ? " with fake tones about" : "", ok ? "found" : "NOT found",
         (now - t0) / FS, met, B[0].a.hints, B[1].a.hints, B[0].p.peer[0].xtal_hz, B[1].p.peer[0].xtal_hz);
  if (!ok) return 1;
  const uint8_t m[1] = {B_PING};
  while (B[0].p.busy) run_for(.05);
  proto_send(&B[0].p, 0, m, 1, raw_ms(now));
  const int r = wait_done(0, slow_mode ? 160 : 40);
  if (r != R_ANSWERED) printf("but a ping wasn't answered\n");
  return r != R_ANSWERED;
}
// The app's link test: they lock by scan, the first board is left with its pilot carrier on, and the second one's is started a while later,
// when the phone has been swapped over. Then the second one pings.
static int handover(double hz, double db) {
  db_now = db;
  start(hz);
  if (!sessions_up()) { printf("never locked by scan\n"); return 1; }
  const double gap = 20 + uni() * 160;
  air_pilot(&B[0].a, raw_ms(now), 1);
  run_for(gap);
  air_pilot(&B[1].a, raw_ms(now), 1);
  const uint64_t t0 = now, most = (uint64_t)(slow_mode ? 300 : 180) * (uint64_t)FS;
  while (now - t0 < most && !(B[1].p.peer[0].has_sess && B[1].p.peer[0].reached)) run_for(.2);
  const int ok = B[1].p.peer[0].has_sess && B[1].p.peer[0].reached;
  const double took = (now - t0) / FS;
  int answered = 0;
  if (ok) for (int i = 0; i < 10; i++) {
    const uint8_t m[1] = {B_PING};
    for (int k = 0; k < 400 && B[1].p.busy; k++) run_for(.05);
    proto_send(&B[1].p, 0, m, 1, raw_ms(now));
    answered += wait_done(1, slow_mode ? 160 : 40) == R_ANSWERED;
  }
  printf("%.0f Hz apart, swapped over after %.0f s: %s after %.0f s, %d of 10 pings answered\n", hz, gap, ok ? "locked" : "NOT locked", took, answered);
  return !ok || answered < 8;
}
// Both people write at once. chatPoll (lorat.cpp) does the same on a board.
static int chatting(int n, double db) {
  db_now = 10;
  start(-1700);
  if (!sessions_up()) { printf("sessions never started\n"); return 1; }
  db_now = db;
  char text[CHAT_BYTES + 1];
  uint32_t at[2] = {0, 0}, began = raw_ms(now), worst = 0, total = 0;
  int bad = 0;
  for (int w = 0; w < 2; w++) { chat_init(&CH[w], 77 + 1000 * w); B[w].p.check_on = 1; }   // check-ins, as on a board: they show each can hear the other
  for (int way = 0; way < 3; way++) {                    // one way, the other way, then both at once
    for (int k = 0; k < n; k++) {
      uint32_t from = raw_ms(now); int want[2] = {way != 1, way != 0}, got[2] = {0, 0}, left = 0; uint32_t sq[2] = {0, 0};
      for (int w = 0; w < 2; w++) if (want[w]) {
        for (int i = 0; i < 140; i++) text[i] = (char)('a' + (i * 7 + k + w + way) % 26);
        sq[w] = chat_write(&CH[w], 0, text, 140, raw_ms(now)); left++;
      }
      while (left && raw_ms(now) - from < 900000) {
        run_for(0.05);
        for (int w = 0; w < 2; w++) {
          proto_t *p = &B[w].p; const uint32_t ms = raw_ms(now);
          if (getenv("TB_DEBUG") && p->have_done) fprintf(stderr, "%u way %d board %d: %02x part %02x result %d tries %d ans %d\n", ms, way, w, p->done.msg[0], p->done.msg[3], p->done.result, p->done.tries, p->done.ans[0]);
          if (p->have_done) { p->have_done = 0; chat_done(&CH[w], &p->done, ms); }
          if (proto_free(p)) {
            if (CH[w].on_air) { CH[w].on_air = 0; at[w] = ms + CHAT_PAUSE_MS(slow_mode) + rand32() % 300; }
            uint8_t m[MAXLEN]; int peer = 0, len = 0;
            if ((int32_t)(ms - at[w]) >= 0) len = chat_next(&CH[w], p->peer[0].has_sess && p->peer[0].reached, p->maxlen, ms, &peer, m);
            if (len && proto_send(p, peer, m, len, ms)) chat_sent(&CH[w]);
          }
          if (want[w] && !got[w]) {
            const chat_msg_t *s = chat_after(&CH[w], sq[w] - 1);
            if (s->state == CHAT_DELIVERED) { got[w] = 1; left--; uint32_t t = ms - from; total += t; if (t > worst) worst = t; }
            if (s->state == CHAT_FAILED) { got[w] = 1; left--; bad++; }
          }
        }
      }
      bad += left;
    }
  }
  int came = 0;                                          // everything written on one board is on the other, once, in order, word for word
  for (int w = 0; w < 2; w++) {
    const chat_msg_t *s = 0, *r = 0;
    for (;;) {
      do s = chat_after(&CH[w], s ? s->seq : 0); while (s && s->state == CHAT_GOT);
      do r = chat_after(&CH[!w], r ? r->seq : 0); while (r && r->state != CHAT_GOT);
      if (!s && !r) break;
      if (!s || !r || s->len != r->len || memcmp(s->text, r->text, s->len)) { bad++; break; }
      came++;
    }
  }
  printf("{\"slow\": %d, \"db\": %.1f, \"written\": %d, \"arrived\": %d, \"average_s\": %.1f, \"worst_s\": %.1f, \"wrong\": %d, \"took_s\": %.0f}\n", slow_mode, db, 4 * n, came,
         total / 1000. / (4 * n), worst / 1000., bad, (raw_ms(now) - began) / 1000.);
  return bad || came != 4 * n;
}

static int powercut(void) {
  int fails = 0;
  db_now = 10;
  start(-2500);
  for (int who = 1; who >= 0; who--) {
    if (who) boot(1, "5e6f7081", "1a2b3c4d", 0); else boot(0, "1a2b3c4d", "5e6f7081", 1);
    if (who) B[1].xtal = -2500;
    run_for(slow_mode ? 80 : 20);
    uint8_t m[1] = {B_PING};
    while (B[0].p.busy) run_for(0.05);
    proto_send(&B[0].p, 0, m, 1, raw_ms(now));
    int r = wait_done(0, slow_mode ? 160 : 40);
    printf("after the %s lost power: %s\n", who ? "RX" : "TX", r == R_ANSWERED ? "found each other" : "NOT found");
    if (r != R_ANSWERED) for (int w = 0; w < 2; w++) {
      air_t *a = &B[w].a; rx_t *rr = &a->ch.rx;
      printf("  board %d: clock %d sess %d sent %u answers %u heard_listen %d lost %d weak %d notable %d read %u missed %u lostsent %u lostans %u busy %d lostmsg %d listen %d\n", w,
             B[w].p.has_clock, B[w].p.peer[0].has_sess, a->sent_msgs, a->sent_answers, rr->heard_listen, rr->heard_lost, rr->weak, rr->notable,
             a->answers_read, a->answers_missed, B[w].p.peer[0].lost_sent, B[w].p.peer[0].lost_answered, B[w].p.busy, B[w].p.lost_msg, a->listen);
    }
    fails += r != R_ANSWERED;
  }
  return fails;
}

// A restart the other board was told about (proto_away): each in turn, first knowing the frequency, then from scratch. It has to come
// back by itself, and not count as a dropped lock. told = 0 leaves the warning out, to see what it's worth.
static int restarts(int told) {
  int fails = 0;
  db_now = 10;
  const double gap = getenv("TB_GAP") ? atof(getenv("TB_GAP")) : -2500;
  start(gap);
  for (int i = 0; i < 400 && !sessions_up(); i++) run_for(1);
  if (!sessions_up()) { printf("sessions never started\n"); return 1; }
  for (int turn = 0; turn < 4; turn++) {
    const int who = !(turn & 1), scratch = turn >> 1, other = !who;
    run_for(slow_mode ? 40 : 15);
    while (B[other].p.busy) run_for(0.05);
    const uint32_t drops = B[other].p.peer[0].drops;
    if (told) proto_away(&B[other].p, 0, raw_ms(now) + 1000);
    run_for(1);
    const int32_t x = B[who].p.peer[0].xtal_hz;
    if (who) boot(1, "5e6f7081", "1a2b3c4d", 0); else boot(0, "1a2b3c4d", "5e6f7081", 1);
    if (who) B[1].xtal = gap;
    if (!scratch) { B[who].p.peer[0].xtal_hz = x; B[who].p.peer[0].has_xtal = 1; B[who].a.home[0] = (int)(x / 457.76 + (x < 0 ? -0.5 : 0.5)); }
    const double from = now / FS;
    double took = -1;
    while (now / FS - from < 900) {
      run_for(0.5);
      const peer_t *a = &B[0].p.peer[0], *b = &B[1].p.peer[0];
      if (a->has_sess && a->reached && b->has_sess && b->reached && !memcmp(a->sess, b->sess, 32)) { took = now / FS - from; break; }
    }
    const uint32_t more = B[other].p.peer[0].drops - drops;
    printf("the %s restarted%s%s: locked again after %.0f s, %u drop(s) counted\n", who ? "RX" : "TX", scratch ? " from scratch" : "", told ? "" : ", untold", took, more);
    fails += took < 0 || (told && more);
  }
  return fails;
}

// The chip's timer jumps while everything else carries on, as a real RX's log showed on 26 December 2026: first back to zero, twice in
// a row, then forwards 35 minutes. On each board in turn.
static int clockjump(void) {
  int fails = 0;
  db_now = 10;
  start(-1700);
  if (!sessions_up()) { printf("sessions never started\n"); return 1; }
  run_for(200);                          // so there's something to lose
  for (int i = 0; i < 2; i++) {          // the lock time the app shows: from power-up, so never more than the time so far
    const peer_t *q = &B[i].p.peer[0];
    printf("%s locked after %.1f s\n", i ? "RX" : "TX", q->lock_took_ms / 1000.0);
    fails += q->lock_state != 2 || q->lock_took_ms < 1000 || q->lock_took_ms > raw_ms(now);
  }
  for (int turn = 0; turn < 4; turn++) {
    int who = !(turn & 1), ahead = turn >> 1;
    uint32_t jumps0 = B[who].keep.jumps;
    if (ahead) B[who].timer_shift += (uint64_t)(2109.7 * FS);
    else { B[who].timer_shift = 0 - now; run_for(0.16); B[who].timer_shift = 0 - now; }
    int answered = 0, tries = 0;
    for (int i = 0; i < 4; i++) {
      uint8_t m[1] = {B_PING};
      for (int k = 0; B[0].p.busy && k < 2000; k++) run_for(0.05);
      proto_send(&B[0].p, 0, m, 1, raw_ms(board_time(&B[0])));
      if (wait_done(0, slow_mode ? 100 : 20) == R_ANSWERED) { answered++; tries += B[0].p.done.tries; }
      run_for(slow_mode ? 2 : .5);
    }
    printf("%s's timer jumped %s: %d of 4 pings answered, in %d tries, %u jumps noticed\n", who ? "RX" : "TX", ahead ? "forwards" : "back", answered, tries,
           B[who].keep.jumps - jumps0);
    fflush(stdout);
    fails += answered != 4 || (!keep_off && B[who].keep.jumps - jumps0 != (ahead ? 1u : 2u)) || !sessions_up();
    if (keep_off) { start(-1700); run_for(200); }   // each jump from a fresh start, or the first would hide the rest
  }
  return fails != 0;
}

static int locked(int i) { return B[i].p.peer[0].has_sess && B[i].p.peer[0].reached; }
static int ping_from(int who) {
  const uint8_t m[1] = {B_PING};
  for (int k = 0; B[who].p.busy && k < 2000; k++) run_for(.05);
  proto_send(&B[who].p, 0, m, 1, raw_ms(now));
  return wait_done(who, slow_mode ? 100 : 20) == R_ANSWERED;
}
// One board is carried out into the cold. In the walk test of 29 December its frequency moved about 9 kHz, most of it in two or three minutes. Nothing
// but check-ins to follow it by.
static int cooling(double hz, double db, int seed) {
  for (int i = seed * 7; i; i--) uni();
  const double g = 20000; db_now = db;
  boot(0, "1a2b3c4d", "5e6f7081", 1); boot(1, "5e6f7081", "1a2b3c4d", 0); B[1].xtal = g;
  proto_set_time(&B[0].p, raw_ms(board_time(&B[0])), 1767225600000ull + now / 250);
  for (int w = 0; w < 2; w++) { const double at = w ? -g : g; B[w].p.check_on = 1; B[w].p.peer[0].has_xtal = 1; B[w].p.peer[0].xtal_hz = (int32_t)at; B[w].a.home[0] = (int)(at / SPOT_HZ + (w ? -.5 : .5)); }
  int t = 0; for (; t < 3000 && !(sessions_up() && B[0].p.peer[0].reached && B[1].p.peer[0].reached); t++) run_for(.1);
  if (t == 3000) { printf("never locked\n"); return 1; }
  run_for(20 + 20 * uni());
  const uint32_t drops = B[0].p.peer[0].drops + B[1].p.peer[0].drops; const uint64_t from = now; int down = 0;
  while ((now - from) / FS < 300) { const double e = (now - from) / FS; B[1].xtal = g + hz * (1 - exp(-e / 65)); run_for(.25); down += !(B[0].p.peer[0].reached && B[1].p.peer[0].reached); }
  const uint32_t n = B[0].p.peer[0].drops + B[1].p.peer[0].drops - drops;
  printf("moved %.0f Hz as it cooled: %u drop(s), %.0f of 300 s without a lock\n", hz, n, down * .25);
  return n || down;
}
static int drift(double hz, double db) {
  db_now = 10; start(-1700); run_for(slow_mode ? 100 : 30);
  if (!locked(0) || !locked(1)) { printf("never locked\n"); return 1; }
  db_now = db; B[1].xtal += hz; warm = getenv("TB_WARM") ? atof(getenv("TB_WARM")) : 0;
  int ok = 0, tries = 0;
  for (int i = 0; i < 6; i++) if (ping_from(1)) { ok++; tries += B[1].p.done.tries; }   // as in the app's link test: the RX pings
  printf("moved %.0f Hz: %d of 6 pings answered, in %d tries, %s\n", hz, ok, tries, locked(0) && locked(1) ? "still locked" : "lock lost");
  return ok != 6;
}
#ifndef NO_CHECKINS
static int relock(double hz, double db) {
  db_now = 10; start(-1700); run_for(slow_mode ? 100 : 30);
  if (!locked(0) || !locked(1)) { printf("never locked\n"); return 1; }
  B[0].p.check_on = B[1].p.check_on = 1;
  run_for(uni() * 30);
  const uint32_t drops = B[0].p.peer[0].drops + B[1].p.peer[0].drops;
  db_now = db; B[1].xtal += hz;
  const uint64_t t0 = now; double seen = 0, back = 0;
  while ((now - t0) / FS < 600 && !back) {
    run_for(.1);
    if (!seen && !(locked(0) && locked(1))) seen = (now - t0) / FS;
    if (seen && locked(0) && locked(1)) back = (now - t0) / FS;
    if (!seen && (now - t0) / FS > 200) break;
  }
  if (!seen) { printf("moved %.0f Hz: the lock held\n", hz); return !ping_from(1); }
  printf("moved %.0f Hz: noticed after %.0f s, locked again %.0f s later, ", hz, seen, back - seen);
  const int ok = back && ping_from(1);
  printf("%u drop(s) counted, then a ping was %s\n", B[0].p.peer[0].drops + B[1].p.peer[0].drops - drops, ok ? "answered" : "NOT answered");
  return !ok;
}
// The whole of it, over the air: check-ins that measure both ways, and each board setting its own power and gain. Quicker numbers than
// the real ones, so it fits in minutes.
static int automatic(double db, int gain) {
  db_now = db; start(-1700); run_for(slow_mode ? 100 : 30);
  if (!locked(0) || !locked(1)) { printf("never locked\n"); return 1; }
  uint32_t seen[2];
  for (int i = 0; i < 2; i++) {
    auto_defaults(&AU[i].set, slow_mode); AU[i].set.readings = 2; AU[i].set.calm = 1; AU[i].set.rest_s = 60;
    auto_start(&AU[i], AUTO_ON, 20, gain, raw_ms(now)); seen[i] = B[i].p.peer[0].readings;
    B[i].p.check_on = B[i].p.measure = 1;
  }
  auto_on = 1;
  const uint32_t d0 = B[0].p.peer[0].drops + B[1].p.peer[0].drops;
  for (uint64_t end = now + (uint64_t)((slow_mode ? 900 : 600) * FS); now < end;) {
    run_for(.1);
    for (int i = 0; i < 2; i++) {
      peer_t *q = &B[i].p.peer[0];
      if (q->readings != seen[i]) { seen[i] = q->readings; auto_reading(&AU[i], raw_ms(now), q->snr2_rx, q->dbm_rx, q->snr2_tx, q->read_tries); }
      auto_poll(&AU[i], raw_ms(now), locked(i));
    }
  }
  const uint32_t d = B[0].p.peer[0].drops + B[1].p.peer[0].drops - d0;
  const int ok = locked(0) && locked(1) && ping_from(1) && seen[0] > 5 && seen[1] > 5;
  for (int i = 0; i < 2; i++) for (uint32_t k = AU[i].logged > AUTO_LOG ? AU[i].logged - AUTO_LOG : 0; k < AU[i].logged && getenv("TB_DEBUG"); k++) {
    const auto_log_t *l = &AU[i].log[k % AUTO_LOG]; printf("  %.0f s board %d why %d: %d dBm gain %d (here %d, there %d)\n", l->ms / 1000., i, l->why, l->dbm, l->gain, l->rx, l->tx); }
  printf("automatic, %.0f dB at full power, from gain %d: %u and %u readings, ends at %d and %d dBm, gain %d and %d, %u drop(s), then a ping was %s\n", db, gain,
         seen[0], seen[1], AU[0].dbm, AU[1].dbm, AU[0].gain, AU[1].gain, d, ok ? "answered" : "NOT answered");
  return !ok;
}
// Walking about, over the air. what: 0 out of range and back, 1 fading up and down, 2 side by side and then away, 3 a steady weak signal,
// 4 gone and back at once.
// how: 0 the user's own settings, 1 automatic
static int walk(int what, int how, int seed) {
  for (int i = 0; i < seed * 7; i++) uni();
  static const double LONG[] = {480, 600, 600, 600, 480};
  for (int i = 0; i < 2; i++) { AU[i].gain = 60; AU[i].dbm = 20; }
  auto_on = 1; db_now = 15; start(-1700); run_for(slow_mode ? 60 : 30);
  if (!locked(0) || !locked(1)) { printf("never locked\n"); return 1; }
  uint32_t seen[2]; uint32_t d0 = B[0].p.peer[0].drops + B[1].p.peer[0].drops, a0 = B[0].a.answers_read, m0 = B[0].a.answers_missed;
  for (int i = 0; i < 2; i++) {
    auto_defaults(&AU[i].set, slow_mode); auto_start(&AU[i], AUTO_ON, 20, 60, raw_ms(now)); seen[i] = B[i].p.peer[0].readings;
    B[i].p.check_on = B[i].p.measure = 1;
  }
  double fade = 0, up = 0, n = 0, back = -1, stale = 0; int least = 60, top[2] = {-999, -999};
  const uint64_t t0 = now;
  for (double t = 0; t < LONG[what]; t = (now - t0) / FS) {
    fade += -fade * .01 + gauss() * 7 * sqrt(.02);           // 7 dB either way, over about 10 s
    if (what == 0) db_now = t < 120 ? 30 - t * .3 : t < 180 ? -6 : t < 300 ? -6 + (t - 180) * .3 : 30;
    if (what == 1) db_now = 10 + fade;
    if (what == 2) db_now = t < 300 ? 100 : t < 330 ? 100 - (t - 300) * 3 : 10;
    if (what == 3) db_now = 1;
    if (what == 4) db_now = t < 90 || (t > 115 && t < 240) || t > 300 ? 25 : -30;      // gone at once, as it was in a car: 25 s, then 60 s
    run_for(.1);
    for (int i = 0; i < 2 && how; i++) {
      peer_t *q = &B[i].p.peer[0];
      if (q->readings != seen[i]) { seen[i] = q->readings; auto_reading(&AU[i], raw_ms(now), q->snr2_rx, q->dbm_rx, q->snr2_tx, q->read_tries); }
      auto_poll(&AU[i], raw_ms(now), locked(i));
#ifndef OLD_AUTO
#endif
      if (AU[i].gain < least) least = AU[i].gain;
    }
    for (int i = 0; i < 2; i++) if (B[i].p.peer[0].dbm_rx > top[i] && B[i].p.peer[0].dbm_rx) top[i] = B[i].p.peer[0].dbm_rx;
    const int both = locked(0) && locked(1); up += both; n++;
    const double age = (raw_ms(now) - B[0].p.peer[0].heard_ms) / 1000.; if (both && age > stale) stale = age;
    if (what == 0 && t > 210 && both && back < 0) back = t - 210;      // 3 dB again at 210 s
  }
  printf("walk %d how %d seed %d: locked %.1f%%, %u drops, read %u missed %u, back after %.0f s, longest unheard while locked %.0f s, least gain %d (strongest level %d and %d), sent %u\n", what, how, seed, 100 * up / n,
         B[0].p.peer[0].drops + B[1].p.peer[0].drops - d0, B[0].a.answers_read - a0, B[0].a.answers_missed - m0, back, stale, least, top[0], top[1], B[0].a.sent_msgs + B[1].a.sent_msgs);
  if (getenv("TB_DEBUG")) for (int i = 0; i < 2; i++) for (uint32_t k = AU[i].logged > AUTO_LOG ? AU[i].logged - AUTO_LOG : 0; k < AU[i].logged; k++) {
    const auto_log_t *l = &AU[i].log[k % AUTO_LOG]; printf("  %.0f s board %d why %d: gain %d (here %d, there %d)\n", l->ms / 1000. - t0 / FS, i, l->why, l->gain, l->rx, l->tx); }
  return 0;
}
// Both boards have something to say at the same moment, again and again. As a check-in is due on both, or two people press at once
static int clash(int n, double db) {
  if (getenv("TB_SEED")) for (int i = atoi(getenv("TB_SEED")) * 7; i; i--) uni();
  db_now = db; start(-1700); run_for(slow_mode ? 60 : 30);
  if (!locked(0) || !locked(1)) { printf("never locked\n"); return 1; }
  const int off = getenv("TB_NOTURNS") != 0; B[0].p.no_turns = B[1].p.no_turns = off;
  int ok[2] = {0, 0}, tries = 0; double took = 0, worst = 0; const uint32_t d0 = B[0].p.peer[0].drops + B[1].p.peer[0].drops;
  for (int k = 0; k < n; k++) {
    for (int i = 0; i < 600 && (B[0].p.busy || B[1].p.busy || !locked(0) || !locked(1)); i++) run_for(.1);
    run_for(slow_mode ? 4 : 1);
    const uint8_t m[3] = {B_SIGNAL, 60, 60}; const uint64_t t0 = now; int got[2] = {0, 0};
    for (int i = 0; i < 2; i++) { B[i].p.have_done = 0; if (i) run_for(uni() * (slow_mode ? 1 : .25)); proto_send(&B[i].p, 0, m, 3, raw_ms(now)); }
    while ((!got[0] || !got[1]) && (now - t0) / FS < 100) {
      run_for(.05);
      for (int i = 0; i < 2; i++) if (!got[i] && B[i].p.have_done) { got[i] = 1; ok[i] += B[i].p.done.result == R_ANSWERED; tries += B[i].p.done.tries; }
    }
    const double s = (now - t0) / FS; took += s; if (s > worst) worst = s;
  }
  const uint32_t d = B[0].p.peer[0].drops + B[1].p.peer[0].drops - d0;
  printf("both at once, %d times: %d and %d answered, %.1f tries each, both done in %.0f s, %.0f at worst, %u drop(s)%s\n", n, ok[0], ok[1], tries / 2. / n, took / n, worst, d, off ? ", without turns" : "");
  return !off && (ok[0] != n || ok[1] != n || d);
}
static int checkins(void) {
  db_now = 6; start(-1700); run_for(slow_mode ? 100 : 30);
  if (!locked(0) || !locked(1)) { printf("never locked\n"); return 1; }
  B[0].p.check_on = B[1].p.check_on = 1;
  const uint32_t d0 = B[0].p.peer[0].drops + B[1].p.peer[0].drops, s0 = B[0].a.sent_msgs + B[1].a.sent_msgs;
  int sent = 0, ok = 0, inside = 0, queued = 0;
  const uint64_t end = now + (uint64_t)((slow_mode ? 900 : 300) * FS);
  while (now < end) {
    // as soon as a check-in starts, so the ping lands on top of it
    const int who = sent & 1;
    for (int k = 0; !B[who].p.checking && k < 1200; k++) run_for(.05);
    if (B[who].p.checking) { inside++; run_for(uni() * (slow_mode ? 2 : .5)); }
    const uint8_t m[1] = {B_SIGNAL};
    sent++; queued += proto_send(&B[who].p, 0, m, 1, raw_ms(now));
    ok += wait_done(who, slow_mode ? 100 : 20) == R_ANSWERED && B[who].p.done.msg[0] == B_SIGNAL;
  }
  const uint32_t d1 = B[0].p.peer[0].drops + B[1].p.peer[0].drops - d0;
  printf("%d messages, %d of them during a check-in: %d taken, %d answered, %u sent in all, %u drop(s)\n", sent, inside, queued, ok, B[0].a.sent_msgs + B[1].a.sent_msgs - s0, d1);
  return ok != sent || queued != sent || !inside || d1;
}
#endif

// The radio starts 1.2 s after the board's clock, as on a real board. 3 s later, does the receiver know how loud the noise usually is? If not,
// everything looks as loud as can be, nothing stands out, and it's deaf to every message until it has crept there.
static int settles(void) {
  setenv("TB_LATE", "1200", 1);
  quiet[0] = quiet[1] = 1;
  boot(0, "1a2b3c4d", "5e6f7081", 1);
  boot(1, "5e6f7081", "1a2b3c4d", 0);
  run_for(4.2);
  int full = 0;
  for (int i = 0; i < BINS; i++) full += B[0].a.ch.rx.loud[0][i] >= 208;
  double t = 4.2;
  for (; full > BINS / 2 && t < 120; t += 1) { run_for(1); full = 0; for (int i = 0; i < BINS; i++) full += B[0].a.ch.rx.loud[0][i] >= 208; }
  printf("late start: knows the usual noise %.1f s after the clock started\n", t);
  return t > 5;
}

// A firmware update from the TX to the RX, over the air. updatePoll (lorat.cpp) does the same on a board. what: 0 nothing goes wrong, 1 three
// minutes of silence part way, 2 the RX's answer to "go fast" is never heard, 3 fast mode never works, 4 the RX loses power part way, 5 the changes arrive
// for another version, 6 the new firmware is no good and the RX goes back. bytes: how long the changes are
static int up_check(const char *what, int ok) { if (!ok) printf("  FAILED: %s\n", what); return !ok; }
static int update(int bytes, double db, int what) {
  static uint8_t file[1 << 18], got[1 << 18];
  static const char *const NAMES[] = {"off", "ask", "agree", "settle", "send", "finish", "start", "back", "done", "failed"};
  const uint8_t old_fw[4] = {1, 2, 3, 4}, new_fw[4] = {5, 6, 7, 8}, other[4] = {9, 9, 9, 9};
  if (bytes < 1 || bytes > (int)sizeof file) return 2;
  db_now = 10; start(-1700);
  if (!sessions_up()) { printf("sessions never started\n"); return 1; }
  run_for(60); db_now = db; run_for(60);
  updating = 1;
  for (int i = 0; i < bytes; i++) file[i] = (uint8_t)rand32();
  up_init(&UP[0], 1, old_fw, 0, 0); up_init(&UP[1], 0, what == 5 ? other : old_fw, got, sizeof got);
  for (int w = 0; w < 2; w++) { B[w].p.check_on = 1; B[w].p.have_done = 0; }
  int bad = up_check("an RX mustn't be able to start one", up_begin(&UP[1], 0, file, (uint32_t)bytes, file, old_fw, new_fw, 0, raw_ms(now)) == UPW_NOT_RX);
  const char *limit = getenv("TB_CLEAR");
  bad += up_check("it didn't start", up_begin(&UP[0], 0, file, (uint32_t)bytes, file, old_fw, new_fw, limit ? atoi(limit) : 0, raw_ms(now)) == 0);
  const uint32_t from = raw_ms(now);
  int eta = -1, was = -1, hit = 0, went_fast = 0; uint32_t eta_at = 0, sent = 0, built = 0, quiet_to = 0, sending_ms = 0; double keep_db = db;
  while (up_active(&UP[0]) && raw_ms(now) - from < 6 * 3600000u) {
    run_for(0.02);
    const uint32_t ms = raw_ms(now);
    for (int w = 0; w < 2; w++) {
      up_view_t v = up_view(w); proto_t *p = &B[w].p; air_t *a = &B[w].a; up_t *u = &UP[w];
      if (p->have_done) {
        p->have_done = 0;
        if (getenv("TB_DEBUG")) fprintf(stderr, "%7.1f board %d %02x %02x result %d tries %d ans %d %d clear %d\n", (ms - from) / 1000., w, p->done.msg[0], p->done.msg[1], p->done.result, p->done.tries, p->done.ans[0], p->done.ans[1], v.clear);
        up_done(u, &p->done, &v);
      }
      const int slow = up_slow(u, &v);
      if (slow != a->slow && !a->tx_due && !a->expecting && !a->ch.rx.reading && !B[w].deaf && !air_news(a) && !(w == 0 && u->on_air)) {
        if (getenv("TB_DEBUG")) fprintf(stderr, "%7.1f board %d goes %s\n", (ms - from) / 1000., w, slow ? "slow" : "fast");
        air_set_slow(a, slow); went_fast |= !slow << w; v = up_view(w);
      }
      if (!w && proto_free(p)) {
        uint8_t m[MAXLEN]; const int len = up_next(u, &v, m);
        if (len && proto_send(p, u->peer, m, len, ms)) { up_sent(u); if (m[1] & 128) sent += (uint32_t)len - UP_HEAD; }
      }
    }
    if (UP[0].state != was) { was = UP[0].state; if (getenv("TB_DEBUG")) fprintf(stderr, "%7.1f %s, %u of %d, clear %d\n", (ms - from) / 1000., NAMES[was], UP[0].have, bytes, UP[0].weakest); }
    if (UP[0].state == UP_SEND && !sending_ms) sending_ms = ms;
    if (eta < 0 && UP[0].state == UP_SEND && UP[0].pieces >= UP_TEST) { eta = up_eta_s(&UP[0], ms); eta_at = ms; }
    // what goes wrong
    if (what == 1 && !hit && UP[0].have > (uint32_t)bytes / 2) { hit = 1; quiet_to = ms + 180000; db_now = -60; }
    if (what == 1 && hit == 1 && (int32_t)(ms - quiet_to) >= 0) { hit = 2; db_now = keep_db; }
    if (what == 2 && UP[0].state == UP_AGREE && hit < 1) { quiet[1] = 1; hit = 1; }       // its answers don't go out
    if (what == 2 && hit == 1 && UP[0].state != UP_AGREE) { quiet[1] = 0; hit = 2; }
    if (what == 3) db_now = B[0].a.slow && B[1].a.slow ? keep_db : -60;
    if (what == 4 && !hit && UP[0].have > (uint32_t)bytes / 2) {                          // and forgets what it had
      hit = 1; boot(1, "5e6f7081", "1a2b3c4d", 0); B[1].p.check_on = 1; up_init(&UP[1], 0, old_fw, got, sizeof got);
    }
    if (UP[1].build == UPB_WANTED) { if (!built) built = ms; if (ms - built > 6000) { UP[1].build = memcmp(got, file, (size_t)bytes) ? UPB_BAD : UPB_READY; UP[1].build_why = UPW_BROKEN; } }
    if (UP[1].go_ms && (int32_t)(ms - UP[1].go_ms) >= 0) {                                 // the RX restarts on the new one, in its own mode
      boot(1, "5e6f7081", "1a2b3c4d", 0); B[1].p.check_on = 1; up_init(&UP[1], 0, what == 6 ? old_fw : new_fw, got, sizeof got);
    }
  }
  const uint32_t end = raw_ms(now); const int state = UP[0].state, why = UP[0].why;
  db_now = keep_db; quiet[1] = 0;
  int back = -1;                         // both in their own mode, and a ping answered
  for (uint32_t t = raw_ms(now); raw_ms(now) - t < 300000 && back < 0;) {
    run_for(0.05);
    for (int w = 0; w < 2; w++) { const up_view_t v = up_view(w); const int s = up_slow(&UP[w], &v); air_t *a = &B[w].a;
      if (s != a->slow && !a->tx_due && !a->expecting && !a->ch.rx.reading && !B[w].deaf && !air_news(a)) air_set_slow(a, s); }
    if (B[0].a.slow == slow_mode && B[1].a.slow == slow_mode && B[0].p.peer[0].reached && B[1].p.peer[0].reached && proto_free(&B[0].p)) {
      const uint8_t b = B_PING; proto_send(&B[0].p, 0, &b, 1, raw_ms(now));
      if (wait_done(0, 100) == R_ANSWERED) back = (int)((raw_ms(now) - t) / 1000);
    }
  }
  bad += up_check("the two boards aren't back together", back >= 0);
  if (state == UP_DONE) bad += up_check("what arrived isn't what was sent", !memcmp(got, file, (size_t)bytes));
  const int took = (int)((end - from) / 1000), real = eta >= 0 ? (int)((end - eta_at) / 1000) : -1;
  printf("{\"what\": %d, \"db\": %.1f, \"bytes\": %d, \"state\": \"%s\", \"why\": %d, \"took_s\": %d, \"eta_s\": %d, \"was_s\": %d, \"resumed\": %d, \"sent\": %u, \"weakest\": %d, \"fast\": %d, \"back_s\": %d, \"bad\": %d}\n",
         what, db, bytes, NAMES[state], why, took, eta, real, UP[0].resumed, sent, UP[0].weakest, went_fast, back, bad);
  const int want = what == 3 || what == 5 || what == 6 ? UP_FAILED : UP_DONE;
  return bad || (getenv("TB_ANY") ? 0 : state != want);
}

int main(int argc, char **argv) {
  if (argc < 2) { fprintf(stderr, "usage: twoboards messages <n> <dB> | attacks | powercut\n"); return 2; }
  slow_mode = getenv("TB_SLOW") != 0;
  if (argc > 4) rng ^= strtoull(argv[4], 0, 10) * 0x9E3779B97F4A7C15ull;
  if (!strcmp(argv[1], "messages")) return messages(argc > 2 ? atoi(argv[2]) : 20, argc > 3 ? atof(argv[3]) : 5);
  if (!strcmp(argv[1], "chat")) return chatting(argc > 2 ? atoi(argv[2]) : 2, argc > 3 ? atof(argv[3]) : 8);   // up to 4: a board remembers 16
  if (!strcmp(argv[1], "update")) return update(argc > 2 ? atoi(argv[2]) : 2665, argc > 3 ? atof(argv[3]) : 12, argc > 5 ? atoi(argv[5]) : 0);
  if (!strcmp(argv[1], "clocks")) return clocks();
  if (!strcmp(argv[1], "attacks")) return attacks();
  if (!strcmp(argv[1], "heldback")) return heldback(argc > 2 ? atoi(argv[2]) : 0, argc > 3 ? atoi(argv[3]) : 0) != 0;
  if (!strcmp(argv[1], "breaking")) return breaking(argc > 2 ? atoi(argv[2]) : 0) != 0;
  if (!strcmp(argv[1], "wrap")) { db_now = 10; start(800); return wrap(0) + wrap(1); }
  if (!strcmp(argv[1], "replays")) { if (argc > 2) for (int i = atoi(argv[2]) * 7; i; i--) uni(); db_now = 10; start(800); int f = 0; for (int k = 0; k < 4; k++) if (argc < 4 || k == atoi(argv[3])) f += replay_lost(k & 1, k >> 1); return f != 0; }
  if (!strcmp(argv[1], "powercut")) return powercut();
  if (!strcmp(argv[1], "restarts")) return restarts(argc > 2 ? atoi(argv[2]) : 1);
  if (!strcmp(argv[1], "cooling")) return cooling(argc > 2 ? atof(argv[2]) : 9200, argc > 3 ? atof(argv[3]) : 15, argc > 4 ? atoi(argv[4]) : 1);
  if (!strcmp(argv[1], "drift")) return drift(argc > 2 ? atof(argv[2]) : 1400, argc > 3 ? atof(argv[3]) : 10);
#ifndef NO_CHECKINS
  if (!strcmp(argv[1], "relock")) return relock(argc > 2 ? atof(argv[2]) : 2500, argc > 3 ? atof(argv[3]) : 10);
  if (!strcmp(argv[1], "checkins")) return checkins();
  if (!strcmp(argv[1], "clash")) return clash(argc > 2 ? atoi(argv[2]) : 6, argc > 3 ? atof(argv[3]) : 10);
  if (!strcmp(argv[1], "walk")) return walk(argc > 2 ? atoi(argv[2]) : 0, argc > 3 ? atoi(argv[3]) : 2, argc > 4 ? atoi(argv[4]) : 1);
  if (!strcmp(argv[1], "auto")) return automatic(argc > 2 ? atof(argv[2]) : 25, argc > 3 ? atoi(argv[3]) : 60);
#endif
  if (!strcmp(argv[1], "clockjump")) { keep_off = argc > 2 && !strcmp(argv[2], "nofix"); return clockjump(); }
  if (!strcmp(argv[1], "find")) return find(argc > 2 ? atof(argv[2]) : 30000, argc > 3 ? atof(argv[3]) : 10);
  if (!strcmp(argv[1], "tone")) return tone();
  if (!strcmp(argv[1], "settles")) return settles();
  if (!strcmp(argv[1], "alone")) return alone();
  if (!strcmp(argv[1], "again")) return again(argc > 2 ? atoi(argv[2]) : 5, getenv("TB_WHAT") ? atoi(getenv("TB_WHAT")) : 0, argc > 3 ? atof(argv[3]) : 12);
  if (!strcmp(argv[1], "firsts")) return firsts(argc > 2 ? atoi(argv[2]) : 5, getenv("TB_XTAL") ? atof(getenv("TB_XTAL")) : 18500, argc > 3 ? atof(argv[3]) : 12);
  if (!strcmp(argv[1], "handover")) return handover(argc > 2 ? atof(argv[2]) : 30000, argc > 3 ? atof(argv[3]) : 10);
  if (!strcmp(argv[1], "pilot")) return pilot(argc > 2 ? atof(argv[2]) : 30000, argc > 3 ? atof(argv[3]) : 10, argc > 5);
  if (!strcmp(argv[1], "one")) {         // debugging: only the RX sends ("lost"); does the TX hear it?
    quiet[0] = 1; db_now = 10; start(0);
    rx_t *r = &B[0].a.ch.rx;
    printf("TX heard lost %d listen %d weak %d notable %d; RX sent %u\n", r->heard_lost, r->heard_listen, r->weak, r->notable, B[1].a.sent_msgs);
    return 0;
  }
  return 2;
}
