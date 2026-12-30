// SPDX-License-Identifier: AGPL-3.0-or-later
// The board itself: settings, inputs, outputs, Ratcomms' rules and the JSON console, over the LoRat link.
// No chip in it (that's hw.h), so the same file runs on a board and in the PC tests.
//
// The console keeps the shape of Ratcomms' (one JSON object a line, {"ok":true,...} or {"ok":false,"error":"..."}),
// so the app's screens keep working. A Ratcomms command that can't work over LoRat answers with a plain reason.
#include <string.h>

extern "C" {
#include "air.h"
#include "auto.h"
#include "box.h"
#include "chat.h"
#include "hw.h"
#include "json.h"
#include "proto.h"
#include "lorat_board.h"
}
#include "router.h"
#include "timekeep.h"
#include "missing.h"

using namespace ratcomms;

#ifndef LORAT_VERSION
#define LORAT_VERSION "0.1.0-dev"
#endif
#define FW_VERSION LORAT_VERSION
#define MAX_IN 16
#define MAX_OUT 16
#define DEBOUNCE_MS 30
#define HOT_X10 750              // stop sending above 75 C
#define TEST_RUN_MS (10u * 60u * 1000u)

// Real boards two rooms apart: 35 and 40 worked, and 50 lost the link on either board (docs/CHALLENGES.md)
#define GAIN_USUAL 60
#define GAIN_LOW 20
struct InCfg { uint8_t ch; int8_t pin; bool low; uint8_t pull; uint16_t deb; char name[24]; };
struct OutCfg { uint8_t ch; int8_t pin; bool low; bool failSecure, relayNc; char name[24]; };
struct Cfg {
  char name[32], role[8], job[16];
  bool hasGroup;
  uint8_t group[4], key[32];
  InCfg in[MAX_IN]; int nIn;
  OutCfg out[MAX_OUT]; int nOut;
  MapEntry map[Router::MAX_MAPS]; int nMap;
  int ledPin; bool ledLow;
  int nightFrom, nightTo;        // the light is dim between these, in minutes since midnight. The same: never
  // LoRat
  char peers[PROTO_PEERS][9]; int nPeers;
  uint32_t khz;                  // spot 64, asked for (the radio picks the nearest that fits)
  int dbm;                       // by the maker's scale
  int boost;                     // steps past the maker's setting for its tone (0 to 10), for messages too
  bool slow;                     // slow mode: every pip four times as long, for range. Both boards must agree
  int autoMode; bool hasAutoSet; int16_t autoSet[AUTO_NUMBERS];   // automatic power and gain, and its numbers (auto.h)
  int gain;                      // how hard the radio listens, GAIN_LOW to 76. 0 = GAIN_USUAL
  bool sw;                       // Let LoRat switch outputs
  uint32_t dummyS;               // dummy messages: average gap in seconds, 0 = off
  int reportMin;                 // ask every peer for a full report this often, in minutes. 0 = off
  int missingMin;
  int32_t xtal[PROTO_PEERS]; bool hasXtal[PROTO_PEERS];   // each partner's crystal, found when pairing
};

// Where the big ones live: see lorat.ld. SRAM2 holds the settings and the console's scratch; the receiver has the rest.
#define IN_SRAM2 __attribute__((section(".bss2")))
static Cfg cfg IN_SRAM2;
static char scratch[7296] IN_SRAM2;
static jtok_t *toks;                       // the console's and the settings' JSON: where each part is, never what it says. In PSRAM
//                                            // scratch: settings as text, coming in or going out, and the self test's working space
static proto_t P;
static air_t A;
static rx_mem_t MEM;
static Router router IN_SRAM2;
static TimeKeep timeKeep;
static MissingWatch missingWatch;
static uint32_t nodeId;
static char me[9];
static bool radioUp, linkUp;
static uint32_t fcHz;

// inputs and outputs
static bool inState[MAX_IN], inRaw[MAX_IN];
static uint32_t inChanged[MAX_IN];
static bool outOn[MAX_OUT];       // what the router wants
static bool outDriven[MAX_OUT];   // what the pin is doing (only when switching is allowed)
static uint32_t wouldCount;       // things it would have switched while it's not allowed to
static uint16_t evSeq;
// inputs waiting to go out (one message at a time)
static uint8_t inQ[32][2]; static int inQn;
// tools
struct Tool { const char *what; int peer; uint32_t asked, startedMs; bool waiting; proto_done_t got; bool have; };
static Tool tool;
static chat_t *chat;                       // in PSRAM, after the JSON (0 without PSRAM)
struct RunStat { bool on; int peer; uint32_t every, until, nextAt, sent, first, after5, none, rttSum; int lastSnr; };
static RunStat range, lt;
static uint32_t lastTempCheck; static int lastTemp = -1000; static bool tooHot;
static uint32_t lightQuietUntil, blinkUntil;
static char lineOut[3584] __attribute__((section(".dram1_bss")));

static_assert(sizeof(auto_set_t) == AUTO_NUMBERS * sizeof(int16_t), "the numbers, in order");
static auto_t &AU = auto_board;
static bool autoGain;              // the gain has changed, and waits for a gap
int lorat_tx_dbm(void) { return AU.mode == AUTO_ON ? AU.dbm : cfg.dbm; }
static int gainNow() { return AU.mode == AUTO_ON ? AU.gain : cfg.gain ? cfg.gain : GAIN_USUAL; }
int lorat_tx_boost(void) { return AU.mode == AUTO_ON && AU.dbm < cfg.dbm ? 0 : cfg.boost; }
static int triedDbm, triedBoost;  // the strongest settings tried since power-up: these can be picked in one go
air_t *lorat_air(void) { return radioUp ? &A : nullptr; }

// ---- replies --------------------------------------------------------------------------------------------------------
static void send(jw_t *w) {
  if (w->err) {
    static const char e[] = "{\"ok\":false,\"error\":\"answer too long\"}\n";
    hw_serial_write(e, sizeof e - 1);
    return;
  }
  hw_serial_write(w->b, w->n);
  hw_serial_write("\n", 1);
}
static void replyError(const char *why) {
  jw_t w; jw_init(&w, lineOut, sizeof lineOut);
  jw_obj(&w); jw_bool(&w, "ok", 0); jw_str(&w, "error", why); jw_end_obj(&w);
  send(&w);
}
static void replyOk(void) {
  jw_t w; jw_init(&w, lineOut, sizeof lineOut);
  jw_obj(&w); jw_bool(&w, "ok", 1); jw_end_obj(&w);
  send(&w);
}
static void startOk(jw_t *w) { jw_init(w, lineOut, sizeof lineOut); jw_obj(w); jw_bool(w, "ok", 1); }
static void idHex(uint32_t id, char *out) { uint8_t b[4] = {(uint8_t)(id >> 24), (uint8_t)(id >> 16), (uint8_t)(id >> 8), (uint8_t)id}; hex_of(b, 4, out); }
static uint32_t idOf(const char *s) { uint8_t b[4]; return unhex(s, b, 4) ? (uint32_t)b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3] : 0; }

// ---- settings: the config JSON, as Ratcomms has it, plus "lorat" --------------------------------------------------------
static const char *MODES[] = {"follow", "pulse", "toggle", "flash", "brake", "level", "delay_off", "flash_hold"};
static const char *GESTURES[] = {"", "short", "long", "multi"};

static bool pinFree(const Cfg &c, int pin, int skipIn, int skipOut) {
  for (int i = 0; i < c.nIn; i++) if (i != skipIn && c.in[i].pin == pin) return false;
  for (int i = 0; i < c.nOut; i++) if (i != skipOut && c.out[i].pin == pin) return false;
  return true;
}

// Reads a config object into c (which starts as the current one). Returns 0 or a reason.
static const char *configFrom(const jdoc_t *d, int o, Cfg &c, bool wipeLists) {
  if (o < 0 || d->t[o].type != J_OBJ) return "config must be an object";
  int t;
  if ((t = json_get(d, o, "name")) >= 0) json_str(d, t, c.name, sizeof c.name);
  if ((t = json_get(d, o, "role")) >= 0) json_str(d, t, c.role, sizeof c.role);
  if ((t = json_get(d, o, "job")) >= 0) json_str(d, t, c.job, sizeof c.job);
  if ((t = json_get(d, o, "group")) >= 0) {
    if (!json_hex(d, t, c.group, 4)) return "group must be 8 hex characters";
    c.hasGroup = true;
  }
  if ((t = json_get(d, o, "key")) >= 0 && !json_hex(d, t, c.key, 32)) return "key must be 64 hex characters";
  int keys = json_get(d, o, "keys");
  if (keys >= 0 && (t = json_get(d, keys, "master")) >= 0 && d->t[t].type == J_STR && !json_hex(d, t, c.key, 32))
    return "keys.master must be 64 hex characters";
  if ((t = json_get(d, o, "led")) >= 0) {
    c.ledPin = (int)json_int(d, json_get(d, t, "pin"), c.ledPin);
    c.ledLow = json_bool(d, json_get(d, t, "active_low"), c.ledLow);
    c.nightFrom = (int)json_int(d, json_get(d, t, "night_from"), c.nightFrom);
    c.nightTo = (int)json_int(d, json_get(d, t, "night_to"), c.nightTo);
    if (c.nightFrom < 0 || c.nightFrom > 1439 || c.nightTo < 0 || c.nightTo > 1439) return "night_from and night_to are minutes since midnight, 0 to 1439";
  }
  if (json_get(d, o, "wired") >= 0 || (json_get(d, o, "link") >= 0 && !json_eq(d, json_get(d, o, "link"), "lorat") && !json_eq(d, json_get(d, o, "link"), "espnow")))
    return "LoRat is this board's only link: no cable link, LoRa or Bluetooth";
  if ((t = json_get(d, o, "inputs")) >= 0 || wipeLists) {
    c.nIn = 0;
    for (int i = 0; t >= 0 && i < d->t[t].size; i++) {
      if (c.nIn >= MAX_IN) return "at most 16 inputs";
      int e = json_at(d, t, i);
      InCfg &x = c.in[c.nIn];
      memset(&x, 0, sizeof x);
      x.ch = (uint8_t)json_int(d, json_get(d, e, "ch"), 0);
      x.pin = (int8_t)json_int(d, json_get(d, e, "pin"), -1);
      x.low = json_bool(d, json_get(d, e, "active_low"), 0);
      int pu = json_get(d, e, "pull");
      x.pull = json_eq(d, pu, "\"up\"") || json_eq(d, pu, "up") ? 1 : json_eq(d, pu, "down") ? 2 : 0;
      x.deb = (uint16_t)json_int(d, json_get(d, e, "deb"), DEBOUNCE_MS);
      json_str(d, json_get(d, e, "name"), x.name, sizeof x.name);
      if (x.ch < 1 || x.ch > 16) return "input channels are 1 to 16";
      if (!hw_pin_ok(x.pin)) return "an input uses a pin this board can't use (GPIO 19, 20 and 26 to 37 are taken on an N16R8)";
      if (json_bool(d, json_get(d, e, "fast"), 0)) return "LoRat is too slow for hold-to-run inputs";
      c.nIn++;
    }
  }
  if ((t = json_get(d, o, "outputs")) >= 0 || wipeLists) {
    c.nOut = 0;
    for (int i = 0; t >= 0 && i < d->t[t].size; i++) {
      if (c.nOut >= MAX_OUT) return "at most 16 outputs";
      int e = json_at(d, t, i);
      OutCfg &x = c.out[c.nOut];
      memset(&x, 0, sizeof x);
      x.ch = (uint8_t)json_int(d, json_get(d, e, "ch"), 0);
      x.pin = (int8_t)json_int(d, json_get(d, e, "pin"), -1);
      x.low = json_bool(d, json_get(d, e, "active_low"), 0);
      x.failSecure = json_eq(d, json_get(d, e, "fail"), "secure");
      x.relayNc = json_eq(d, json_get(d, e, "relay"), "nc");
      json_str(d, json_get(d, e, "name"), x.name, sizeof x.name);
      if (x.ch < 1 || x.ch > 16) return "output channels are 1 to 16";
      if (!hw_pin_ok(x.pin)) return "an output uses a pin this board can't use (GPIO 19, 20 and 26 to 37 are taken on an N16R8)";
      if (json_get(d, e, "run") >= 0 || json_get(d, e, "crank_ms") >= 0) return "LoRat isn't for vehicles: no starters";
      c.nOut++;
    }
  }
  for (int i = 0; i < c.nIn; i++)
    if (!pinFree(c, c.in[i].pin, i, -1)) return "two terminals use the same pin";
  for (int i = 0; i < c.nOut; i++)
    if (!pinFree(c, c.out[i].pin, -1, i)) return "two terminals use the same pin";
  if ((t = json_get(d, o, "map")) >= 0) {
    c.nMap = 0;
    for (int i = 0; i < d->t[t].size; i++) {
      if (c.nMap >= Router::MAX_MAPS) return "at most 40 rules";
      int e = json_at(d, t, i);
      MapEntry &m = c.map[c.nMap];
      m = MapEntry();
      char s[16] = "";
      json_str(d, json_get(d, e, "src"), s, sizeof s);
      m.src = idOf(s);
      m.in = (uint8_t)json_int(d, json_get(d, e, "in"), 0);
      m.out = (uint8_t)json_int(d, json_get(d, e, "out"), 0);
      char md[16] = "follow";
      json_str(d, json_get(d, e, "mode"), md, sizeof md);
      int mode = -1;
      for (int k = 0; k < 8; k++) if (!strcmp(md, MODES[k])) mode = k;
      if (mode < 0) return "unknown rule mode";
      m.mode = (MapMode)mode;
      m.ms = (uint32_t)json_int(d, json_get(d, e, "ms"), 0);
      m.invert = json_bool(d, json_get(d, e, "invert"), 0);
      char g[12] = "";
      json_str(d, json_get(d, e, "gesture"), g, sizeof g);
      for (int k = 1; k < 4; k++) if (!strcmp(g, GESTURES[k])) m.gesture = (uint8_t)k;
      m.presses = (uint8_t)json_int(d, json_get(d, e, "presses"), 2);
      m.cancelMs = (uint32_t)json_int(d, json_get(d, e, "cancel_ms"), 0);
      m.count = (uint8_t)json_int(d, json_get(d, e, "count"), 0);
      m.other = (uint8_t)json_int(d, json_get(d, e, "other"), 0);
      m.offMs = (uint32_t)json_int(d, json_get(d, e, "off_ms"), 0);
      m.forMs = (uint32_t)json_int(d, json_get(d, e, "for_ms"), 0);
      m.fromMin = (int16_t)json_int(d, json_get(d, e, "from"), -1);
      m.toMin = (int16_t)json_int(d, json_get(d, e, "to"), -1);
      int rq = json_get(d, e, "req");
      for (int k = 0; rq >= 0 && k < d->t[rq].size && k < MapEntry::MAX_REQ; k++) {
        int r = json_at(d, rq, k);
        Cond &cd = m.req[k];
        char rs[16] = "";
        json_str(d, json_get(d, r, "src"), rs, sizeof rs);
        cd.src = idOf(rs);
        cd.in = (uint8_t)json_int(d, json_get(d, r, "in"), 0);
        cd.out = (uint8_t)json_int(d, json_get(d, r, "out"), 0);
        cd.want = json_bool(d, json_get(d, r, "want"), 1);
        cd.any = json_bool(d, json_get(d, r, "any"), 0);
      }
      if (json_bool(d, json_get(d, e, "armed"), 0)) return "LoRat doesn't do alarms yet";
      if (m.in < 1 || m.in > 16 || m.out < 1 || m.out > 16) return "rules use inputs 1 to 16 and outputs 1 to 16";
      c.nMap++;
    }
  }
  int lo = json_get(d, o, "lorat");
  if (lo >= 0) {
    if ((t = json_get(d, lo, "peers")) >= 0) {
      // A peer that was there before keeps its crystal: it's the same board, so there's no need to scan for it all over again
      char was[PROTO_PEERS][9]; int32_t wasX[PROTO_PEERS]; int nWas = 0;
      for (int i = 0; i < c.nPeers; i++) if (c.hasXtal[i]) { memcpy(was[nWas], c.peers[i], 9); wasX[nWas++] = c.xtal[i]; }
      c.nPeers = 0;
      for (int i = 0; i < d->t[t].size; i++) {
        if (c.nPeers >= PROTO_PEERS) return "a TX can have up to 4 RXs, and an RX listens to one TX";
        char s[16] = "";
        json_str(d, json_at(d, t, i), s, sizeof s);
        if (!idOf(s)) return "peers must be 8 hex characters";
        memcpy(c.peers[c.nPeers], s, 9);
        c.hasXtal[c.nPeers] = false; c.xtal[c.nPeers] = 0;
        for (int k = 0; k < nWas; k++) if (!memcmp(was[k], s, 8)) { c.xtal[c.nPeers] = wasX[k]; c.hasXtal[c.nPeers] = true; }
        c.nPeers++;
      }
    }
    if ((t = json_get(d, lo, "khz")) >= 0) c.khz = (uint32_t)json_int(d, t, 0);
    if ((t = json_get(d, lo, "switch")) >= 0) c.sw = json_bool(d, t, 0);
    if ((t = json_get(d, lo, "dummy_s")) >= 0) c.dummyS = (uint32_t)json_int(d, t, 0);
    if ((t = json_get(d, lo, "report_min")) >= 0) c.reportMin = (int)json_int(d, t, 0);
    if ((t = json_get(d, lo, "dbm")) >= 0) c.dbm = (int)json_int(d, t, 0);
    if ((t = json_get(d, lo, "boost")) >= 0) c.boost = (int)json_int(d, t, 0);
    if ((t = json_get(d, lo, "slow")) >= 0) c.slow = json_bool(d, t, 0);
    if ((t = json_get(d, lo, "gain")) >= 0) c.gain = (int)json_int(d, t, 0);
    if ((t = json_get(d, lo, "auto")) >= 0) c.autoMode = (int)json_int(d, t, 0);
    if ((t = json_get(d, lo, "auto_set")) >= 0) {        // the numbers, in the order they have in auto.h. An empty list: back to the usual ones
      const int n = d->t[t].type == J_ARR ? d->t[t].size : -1;
      if (n != 0 && n != AUTO_NUMBERS) return "auto_set is a list of 10 numbers, or an empty one";
      c.hasAutoSet = n != 0;
      for (int i = 0; i < n; i++) {
        const long v = json_int(d, json_at(d, t, i), -30000);
        c.autoSet[i] = (int16_t)(v < -30000 ? -30000 : v > 30000 ? 30000 : v);
      }
    }
    if ((t = json_get(d, lo, "xtal")) >= 0)   // kept by the board itself
      for (int i = 0; i < d->t[t].size && i < PROTO_PEERS; i++) {
        int e = json_at(d, t, i);
        if (d->t[e].type == J_PRIM && !json_eq(d, e, "null")) {
          c.xtal[i] = (int32_t)json_int(d, e, 0);
          c.hasXtal[i] = c.xtal[i] > -60000 && c.xtal[i] < 60000;
        }
      }
  }
  if ((t = json_get(d, o, "missing_min")) >= 0) c.missingMin = (int)json_int(d, t, -1);
  bool isTx = !strcmp(c.role, "TX");
  if (!isTx && c.nPeers > 1) return "an RX listens to one TX";
  if (c.khz && (c.khz < 2402000 || c.khz > 2449000 || (c.khz > 2439000 && c.khz < 2441000)))
    return "LoRat stays inside 2402 to 2449 MHz, and 1 MHz away from 2440 MHz";
  if (c.dbm < 0 || c.dbm > 20) return "power is 0 to 20 dBm by the maker's scale";
  if (c.boost < 0 || c.boost > 14) return "boost is 0 to 14";
  if (c.gain && (c.gain < GAIN_LOW || c.gain > 76)) return "RX gain is 20 to 76";
  if (c.reportMin && (c.reportMin < 5 || c.reportMin > 1440)) return "report_min is 0 for off, or 5 to 1440 minutes";
  if (c.autoMode < AUTO_OFF || c.autoMode > AUTO_ON) return "auto is 0 off, 1 watch or 2 on";
  if (c.autoMode && c.nPeers > 1) return "Automatic power and gain only works with one peer so far";
  if (c.hasAutoSet) { const char *e = auto_check((const auto_set_t *)c.autoSet); if (e) return e; }
  if (c.dummyS && (c.dummyS < 5 || c.dummyS > 86400)) return "dummy messages: every 5 seconds to every 24 hours";
  return nullptr;
}

static void configTo(jw_t *w, const Cfg &c, bool withKey) {
  char h[9];
  jw_str(w, "name", c.name);
  if (c.role[0]) jw_str(w, "role", c.role);
  if (c.job[0]) jw_str(w, "job", c.job);
  if (c.hasGroup) {
    jw_hex(w, "group", c.group, 4);
    if (withKey) jw_hex(w, "key", c.key, 32);
  }
  jw_key_obj(w, "led"); jw_int(w, "pin", c.ledPin); jw_bool(w, "active_low", c.ledLow); jw_int(w, "night_from", c.nightFrom); jw_int(w, "night_to", c.nightTo); jw_end_obj(w);
  jw_str(w, "link", "lorat");
  jw_arr(w, "inputs");
  for (int i = 0; i < c.nIn; i++) {
    const InCfg &x = c.in[i];
    jw_obj(w); jw_int(w, "ch", x.ch); jw_int(w, "pin", x.pin); jw_bool(w, "active_low", x.low);
    jw_str(w, "pull", x.pull == 1 ? "up" : x.pull == 2 ? "down" : "none"); jw_str(w, "name", x.name);
    if (x.deb != DEBOUNCE_MS) jw_int(w, "deb", x.deb);
    jw_end_obj(w);
  }
  jw_end_arr(w);
  jw_arr(w, "outputs");
  for (int i = 0; i < c.nOut; i++) {
    const OutCfg &x = c.out[i];
    jw_obj(w); jw_int(w, "ch", x.ch); jw_int(w, "pin", x.pin); jw_bool(w, "active_low", x.low); jw_str(w, "name", x.name);
    if (x.failSecure) jw_str(w, "fail", "secure");
    if (x.relayNc) jw_str(w, "relay", "nc");
    jw_end_obj(w);
  }
  jw_end_arr(w);
  jw_arr(w, "map");
  for (int i = 0; i < c.nMap; i++) {
    const MapEntry &m = c.map[i];
    jw_obj(w);
    idHex(m.src, h); jw_str(w, "src", h);
    jw_int(w, "in", m.in); jw_int(w, "out", m.out); jw_str(w, "mode", MODES[m.mode]); jw_uint(w, "ms", m.ms); jw_bool(w, "invert", m.invert);
    if (m.gesture) { jw_str(w, "gesture", GESTURES[m.gesture]); if (m.gesture == GEST_MULTI) jw_int(w, "presses", m.presses); }
    if (m.cancelMs) jw_uint(w, "cancel_ms", m.cancelMs);
    if (m.count) jw_int(w, "count", m.count);
    if (m.other) jw_int(w, "other", m.other);
    if (m.offMs) jw_uint(w, "off_ms", m.offMs);
    if (m.forMs) jw_uint(w, "for_ms", m.forMs);
    if (m.timed()) { jw_int(w, "from", m.fromMin); jw_int(w, "to", m.toMin); }
    bool any = false;
    for (const Cond &cd : m.req) any = any || cd.used();
    if (any) {
      jw_arr(w, "req");
      for (const Cond &cd : m.req) {
        if (!cd.used()) continue;
        jw_obj(w);
        if (cd.out) jw_int(w, "out", cd.out);
        else { idHex(cd.src, h); jw_str(w, "src", h); jw_int(w, "in", cd.in); }
        jw_bool(w, "want", cd.want);
        if (cd.any) jw_bool(w, "any", 1);
        jw_end_obj(w);
      }
      jw_end_arr(w);
    }
    jw_end_obj(w);
  }
  jw_end_arr(w);
  if (c.missingMin >= 0) jw_int(w, "missing_min", c.missingMin);
  jw_key_obj(w, "lorat");
  jw_arr(w, "peers");
  for (int i = 0; i < c.nPeers; i++) jw_str(w, 0, c.peers[i]);
  jw_end_arr(w);
  if (c.khz) jw_uint(w, "khz", c.khz);
  jw_int(w, "dbm", c.dbm);
  if (c.boost) jw_int(w, "boost", c.boost);
  if (c.gain) jw_int(w, "gain", c.gain);
  if (c.slow) jw_bool(w, "slow", 1);
  if (c.autoMode) jw_int(w, "auto", c.autoMode);
  if (c.hasAutoSet) { jw_arr(w, "auto_set"); for (int i = 0; i < AUTO_NUMBERS; i++) jw_int(w, 0, c.autoSet[i]); jw_end_arr(w); }
  jw_bool(w, "switch", c.sw);
  jw_uint(w, "dummy_s", c.dummyS);
  if (c.reportMin) jw_int(w, "report_min", c.reportMin);
  if (withKey) {
    jw_arr(w, "xtal");
    for (int i = 0; i < c.nPeers; i++) { if (c.hasXtal[i]) jw_int(w, 0, c.xtal[i]); else jw_raw(w, 0, "null", 4); }
    jw_end_arr(w);
  }
  jw_end_obj(w);
}

// ---- TX power and RX gain, set by a peer over LoRat ----
// A bad setting could cut the link with nobody near the board. So a new one is on trial: this board pings the peer that set it, and an answer
// shows that both directions still work. No answer in TRIAL_MS, and the old setting comes back. It's only saved once it's proven, so a
// restart brings the old one back too.
#define TRIAL_MS 300000u
#define TRIAL_PING_MS 10000u
enum { LV_KEPT = 0, LV_TRIAL = 1, LV_WENT_BACK = 2, LV_AUTO = 3 };
static struct { int on;                    // 0 no, 1 waiting until the answer has gone, 2 on trial
  int peer, dbm, gain, oldDbm, oldBoost, oldGain, autoTo, oldAuto, state; bool pinged; uint32_t at, pingAt; } trial;
static void levelsBack() {
  if (trial.on == 2) {
    cfg.dbm = trial.oldDbm; cfg.boost = trial.oldBoost; cfg.gain = trial.oldGain; cfg.autoMode = trial.oldAuto;
    if (radioUp) hw_set_gain(cfg.gain ? cfg.gain : GAIN_USUAL);
  }
  if (trial.on) trial.state = LV_WENT_BACK;
  trial.on = 0;
}
static int levelsAnswer(int first, uint8_t *ans) {
  if (AU.mode == AUTO_ON && !trial.on) {
    ans[0] = (uint8_t)first; ans[1] = (uint8_t)lorat_tx_dbm(); ans[2] = (uint8_t)lorat_tx_boost(); ans[3] = (uint8_t)AU.gain; ans[4] = LV_AUTO;
    return 5;
  }
  const bool next = trial.on == 1;
  ans[0] = (uint8_t)first; ans[1] = (uint8_t)(next ? trial.dbm : cfg.dbm); ans[2] = (uint8_t)(next && trial.dbm != cfg.dbm ? 0 : cfg.boost);
  ans[3] = (uint8_t)(next ? trial.gain : cfg.gain ? cfg.gain : GAIN_USUAL); ans[4] = (uint8_t)(trial.on ? LV_TRIAL : trial.state);
  return 5;
}
// From a peer: nothing changes yet, as the answer has to go out first.
static int levelsAct(int peer, const uint8_t *msg, int len, uint8_t *ans) {
  if (len == 1) return levelsAnswer(ANS_DONE, ans);
  if (len == 4) {                                    // automatic off, watch or on, as 1 to 3. The user's own power and gain are what goes on trial
    if (msg[1] != 255 || msg[2] || msg[3] < 1 || msg[3] > 3 || (msg[3] > 1 && cfg.nPeers != 1)) return levelsAnswer(ANS_REFUSED, ans);
    if (trial.on) return levelsAnswer(ANS_BUSY, ans);
    if (msg[3] - 1 == cfg.autoMode) return levelsAnswer(ANS_DONE, ans);
    trial.on = 1; trial.peer = peer; trial.dbm = cfg.dbm; trial.gain = cfg.gain ? cfg.gain : GAIN_USUAL; trial.autoTo = msg[3] - 1; trial.pinged = false;
    trial.at = hw_ms() + (cfg.slow ? 8000 : 2000);
    return levelsAnswer(ANS_DONE, ans);
  }
  if (len != 3 || AU.mode == AUTO_ON) return levelsAnswer(ANS_REFUSED, ans);   // it sets its own when it's automatic
  if (trial.on) return levelsAnswer(ANS_BUSY, ans);
  const int was = cfg.gain ? cfg.gain : GAIN_USUAL, dbm = msg[1] == 255 ? cfg.dbm : msg[1], gain = msg[2] ? msg[2] : was;
  if (dbm > 20 || gain < GAIN_LOW || gain > 76 || (dbm > cfg.dbm + 2 && dbm > triedDbm)) return levelsAnswer(ANS_REFUSED, ans);   // up one step at a time here too
  if (dbm == cfg.dbm && gain == was) { trial.state = LV_KEPT; return levelsAnswer(ANS_DONE, ans); }
  trial.on = 1; trial.peer = peer; trial.dbm = dbm; trial.gain = gain; trial.autoTo = cfg.autoMode; trial.pinged = false;
  trial.at = hw_ms() + (cfg.slow ? 8000 : 2000);
  return levelsAnswer(ANS_DONE, ans);
}

static bool saveConfig();
static void allOutputsOff();
// Restarting, asked for by the app or a peer. Both count down first, so neither takes it for a dropped lock.
#define BYE_S (cfg.slow ? 8u : 4u)         // from the message to the restart: the answer takes most of it in slow mode
#define BYE_UP_MS 60000u                   // a peer can't restart a board that has only just started: no loops
enum { BYE_RESTART = 0, BYE_SCRATCH = 1, BYE_TELL = 2 };
static struct { int on;                    // 0 no, 1 the peer is being told, 2 counting down
  int kind; bool both; uint32_t at; } bye;
static void boxKeep();                 // the black box's last rows, before a restart that's asked for
static void byeGo(int kind, uint32_t now) { bye.on = 2; bye.kind = kind; bye.at = now + BYE_S * 1000; }
static int byeAct(int peer, const uint8_t *msg, int len, uint32_t now, uint8_t *ans) {
  ans[1] = (uint8_t)BYE_S;
  ans[0] = ANS_REFUSED;
  if (len != 2 || msg[1] > BYE_TELL) return 1;
  if (msg[1] == BYE_TELL) { proto_away(&P, peer, now + BYE_S * 1000); ans[0] = ANS_DONE; return 2; }
  for (int i = 0; i < cfg.nOut; i++) if (cfg.sw && outDriven[i]) return 1;      // not while it's holding something on
  if (now < BYE_UP_MS) return 1;
  if (bye.on != 2) byeGo(msg[1], now);
  ans[0] = ANS_DONE; return 2;
}
static void byePoll(uint32_t now) {
  if (bye.on != 2 || (int32_t)(now - bye.at) < 0) return;
  bye.on = 0;
  if (bye.kind == BYE_SCRATCH) {           // as a new board: it doesn't know where its peers' frequencies are. Key, peers and power stay
    for (int i = 0; i < PROTO_PEERS; i++) { cfg.hasXtal[i] = false; cfg.xtal[i] = 0; }
    trial.on = 0; cfg.gain = 0;
    saveConfig();
  }
  allOutputsOff();
  boxKeep();
  hw_restart();
}

static bool saveConfig() {
  // one on trial isn't saved
  const int dbm = cfg.dbm, boost = cfg.boost, gain = cfg.gain, autoMode = cfg.autoMode;
  if (trial.on == 2) { cfg.dbm = trial.oldDbm; cfg.boost = trial.oldBoost; cfg.gain = trial.oldGain; cfg.autoMode = trial.oldAuto; }
  jw_t w; jw_init(&w, scratch, sizeof scratch);
  jw_obj(&w); configTo(&w, cfg, true); jw_end_obj(&w);
  cfg.dbm = dbm; cfg.boost = boost; cfg.gain = gain; cfg.autoMode = autoMode;
  bool ok = !w.err && hw_settings_save(scratch, w.n);
  memset(scratch, 0, sizeof scratch);   // it had the key in it
  return ok;
}

static void blankCfg(Cfg &c) {
  memset((void *)&c, 0, sizeof c);         // no temporary copy: the stack is small
  for (int i = 0; i < Router::MAX_MAPS; i++) c.map[i] = MapEntry();
  c.ledPin = 48; c.nightFrom = 20 * 60; c.nightTo = 7 * 60; c.missingMin = -1;
}

// The settings as saved. There's no second copy in memory to try changes on: a change that's refused puts these back.
static void blankCfg(Cfg &c);
static void loadSaved() {
  blankCfg(cfg);
  int n = hw_settings_load(scratch, sizeof scratch - 1);
  if (n > 2) {
    jdoc_t d;
    if (json_parse(&d, scratch, n, toks, 300) > 0 && configFrom(&d, 0, cfg, true)) blankCfg(cfg);
  }
  memset(scratch, 0, sizeof scratch);
}

// ---- applying the settings --------------------------------------------------------------------------------------------
static void allOutputsOff() {
  for (int i = 0; i < cfg.nOut; i++) { hw_pin_output(cfg.out[i].pin, cfg.out[i].low ? 1 : 0); outDriven[i] = false; }
}
static int act(proto_t *p, int peer, const uint8_t *msg, int len, uint8_t *ans);
static void peekStop();
static uint32_t rnd32(void) { return hw_random(); }

static void applyConfig() {
  // pins: everything off and released, then the new ones
  peekStop();
  for (int i = 0; i < MAX_IN; i++) inState[i] = inRaw[i] = false;
  for (int i = 0; i < cfg.nIn; i++) hw_pin_input(cfg.in[i].pin, cfg.in[i].pull);
  allOutputsOff();
  router.configure(cfg.map, cfg.nMap, 15000);
  for (int i = 0; i < cfg.nOut; i++) { OutOpt o; o.failOn = cfg.out[i].relayNc && !cfg.out[i].failSecure; router.setOut(cfg.out[i].ch, o); }
  // the link
  bool isTx = !strcmp(cfg.role, "TX");
  proto_init(&P, me, isTx, 60, act, rnd32);
  P.board = nullptr;
  P.restarted = 1;
  for (int i = 0; i < cfg.nPeers; i++) {
    int k = proto_add_peer(&P, cfg.peers[i], cfg.key);
    if (k >= 0 && cfg.hasXtal[i]) { P.peer[k].xtal_hz = cfg.xtal[i]; P.peer[k].has_xtal = 1; }
  }
  P.dummy_on = cfg.dummyS > 0;
  P.dummy_avg_ms = cfg.dummyS * 1000;
  P.dummy_next_ms = hw_ms() + 300000;      // 5 minutes when first switched on
  linkUp = cfg.hasGroup && cfg.nPeers > 0;
  if (hw_psram_ok() && MEM.next) {
    air_init(&A, &P, &MEM);
    air_set_slow(&A, cfg.slow);
    A.seek = 1;                             // a pair that has never met uses the pilot carrier, without being asked
    radioUp = hw_radio_ok() != 0;
  } else radioUp = false;
  uint32_t want = cfg.khz ? cfg.khz * 1000u : 2425000000u;
  if (radioUp && !hw_set_channel(want, &fcHz)) radioUp = false;
  if (radioUp && !hw_set_gain(gainNow())) radioUp = false;
  if (timeKeep.known()) proto_set_time(&P, hw_ms(), ((uint64_t)timeKeep.local(hw_ms()) + 1577836800ull) * 1000ull);
  uint32_t nodes[PROTO_PEERS];
  for (int i = 0; i < cfg.nPeers; i++) nodes[i] = idOf(cfg.peers[i]);
  missingWatch.configure((cfg.missingMin < 0 ? 15 : cfg.missingMin) * 60000u, nodes, cfg.missingMin == 0 ? 0 : cfg.nPeers, hw_ms());
}

// New settings from the app start the search for the peer, and that sends at once: five symbols, 2.8 s in slow mode, with core 0 busy all
// the while. The app has more to ask first (keys, self test, info), so the radio only listens until the app has been quiet for a moment.
#define SETTLE_MS 2000u
#define SETTLE_MOST_MS 15000u           // but never longer than this
#define LINE_MS 250u                    // a line that stops half way holds nothing up for longer than this
static uint32_t settleFrom;
static void settle() { settleFrom = hw_ms(); A.settle_until = (settleFrom + SETTLE_MS) | 1; }

// ---- what comes in over the air ------------------------------------------------------------------------------------
static int peerOfNode(uint32_t id) { for (int i = 0; i < P.npeer; i++) if (idOf(P.peer[i].name) == id) return i; return -1; }

static int reportAct(int peer, const uint8_t *msg, int len, uint32_t now, uint8_t *ans);
static int otaAct(int peer, const uint8_t *msg, int len, uint32_t now, uint8_t *ans);
static int act(proto_t *p, int peer, const uint8_t *msg, int len, uint8_t *ans) {
  (void)p;
  uint32_t now = hw_ms();
  uint32_t src = idOf(P.peer[peer].name);
  missingWatch.heard(src, now);
  switch (msg[0]) {
  case B_INPUT: {
    if (len != 2) return 0;
    int num = msg[1] >> 1, on = msg[1] & 1;
    if (num >= 16) return 0;
    uint16_t mask = 0;
    router.inputs(src, mask);
    mask = on ? (uint16_t)(mask | 1u << num) : (uint16_t)(mask & ~(1u << num));
    router.onEvent(src, ++evSeq, (uint8_t)(num + 1), on, mask, now);
    if (!cfg.sw) { wouldCount++; ans[0] = ANS_REFUSED; return 1; }   // it works it out, and shows it, but switches nothing
    ans[0] = ANS_DONE; return 1;
  }
  case B_OPEN: case B_CLOSE: case B_STOP: case B_ON: case B_OFF:
    ans[0] = ANS_REFUSED; return 1;                                 // only inputs and rules switch outputs on a LoRat board
  case B_TEXT: case B_RAW: case B_TEMP: case B_HUMID: case B_VIB:
    ans[0] = ANS_DONE; return 1;                                    // shown on the board's log for the app
  case B_CHAT: ans[0] = chat ? (uint8_t)chat_heard(chat, peer, msg, len, hw_ms()) : (uint8_t)ANS_REFUSED; return 1;
  case B_LEVELS: return levelsAct(peer, msg, len, ans);
  case B_RESTART: return byeAct(peer, msg, len, now, ans);
  case B_REPORT: return reportAct(peer, msg, len, now, ans);
  case B_UPDATE: return otaAct(peer, msg, len, now, ans);
  case B_CLOCK: {                                                   // a time this board's own phone or PC gave it isn't moved by a peer
    if (len != 5) return 0;
    const uint32_t local = (uint32_t)msg[1] << 24 | (uint32_t)msg[2] << 16 | (uint32_t)msg[3] << 8 | msg[4];
    if (local < 100000000u) { ans[0] = ANS_REFUSED; return 1; }
    timeKeep.offer(local, now);
    ans[0] = ANS_DONE; return 1;
  }
  default:
    return 0;                                                       // unknown: "unknown", and nothing is done
  }
}

// ---- full reports ---------------------------------------------------------------------------------------------------
// A board asks each of its peers for everything it can say, every so often, and keeps the last day of answers. Slow mode takes 24 bytes at
// most, so it's two pages. The question carries how well the asker hears the peer, like a signal message. docs/PROTOCOL.md has the bytes.
#include "noise.h"
#define REPORT_PAGES 3
#define REPORT_BYTES 24
#define REPORT_KEEP 96                  // a day, at one every 15 minutes
struct ReportRow { uint32_t ms; uint8_t got, snr, dbm, page[REPORT_PAGES][REPORT_BYTES]; };   // got: a bit for each page. snr, dbm: how we heard it
struct Reports {
  ReportRow row[PROTO_PEERS][REPORT_KEEP]; int n[PROTO_PEERS], at[PROTO_PEERS];   // at: the newest
  uint32_t asked[PROTO_PEERS], answered[PROTO_PEERS];                             // pages
  bool old[PROTO_PEERS];                // its firmware doesn't know the question
  char forNode[PROTO_PEERS][9];         // whose rows they are
  uint8_t low[PROTO_PEERS], high[PROTO_PEERS]; uint32_t seen[PROTO_PEERS];        // the worst and best we've heard each peer since it last asked
  int hot, cold;                        // chip temperature since power-up, x10
  hw_stats_t hw;                        // kept ready: an answer has to go out quickly
  bool on; int peer, page; uint32_t next;
  Noise noise;
};
static Reports *reports;                // in PSRAM, after the chat (0 without PSRAM)
static Box *box IN_SRAM2;                        // the black box, in PSRAM after the reports
static void put16(uint8_t *b, uint32_t v) { if (v > 65535) v = 65535; b[0] = (uint8_t)(v >> 8); b[1] = (uint8_t)v; }
static uint8_t cap8(long v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }
static uint32_t lockedMs(const peer_t &q, uint32_t now) { return q.lock_state == 2 ? now - q.lock_from_ms - q.lock_took_ms : 0; }
static uint32_t versionEnd() {              // 0.1.48: 48
  uint32_t n = 0;
  const char *v = strrchr(FW_VERSION, '.');
  for (v = v ? v + 1 : ""; *v >= '0' && *v <= '9'; v++) n = n * 10 + (uint32_t)(*v - '0');
  return n;
}
static void reportsJson(jw_t *w, uint32_t now);
static void reportDay(jw_t *w, int i, uint32_t now);
static int reportAct(int peer, const uint8_t *msg, int len, uint32_t now, uint8_t *ans) {
  if (!reports || len < 2 || msg[1] >= REPORT_PAGES) { ans[0] = ANS_REFUSED; return 1; }
  peer_t &q = P.peer[peer];
  Reports &r = *reports;
  if (len >= 4 && msg[3]) { q.dbm_tx = (int16_t)(msg[2] - 150); q.snr2_tx = msg[3]; }
  memset(ans, 0, REPORT_BYTES);
  ans[0] = ANS_DONE; ans[1] = msg[1];
  if (msg[1] == 0) {
    uint32_t drops = 0;
    for (int i = 0; i < P.npeer; i++) drops += P.peer[i].drops;
    const uint32_t up = now / 60000;
    ans[2] = cap8(lastTemp / 10 + 40); ans[3] = cap8(r.hot / 10 + 40); ans[4] = cap8(r.cold / 10 + 40);
    ans[5] = (uint8_t)(up >> 16); ans[6] = (uint8_t)(up >> 8); ans[7] = (uint8_t)up;
    ans[8] = cap8((long)drops);
    ans[9] = (uint8_t)((P.has_clock ? 1 : 0) | (cfg.slow ? 2 : 0) | (cfg.sw ? 4 : 0) | (tooHot ? 8 : 0) | AU.mode << 4);
    ans[10] = cap8(lorat_tx_dbm()); ans[11] = cap8(gainNow());
    ans[12] = cap8(q.dbm_rx + 150); ans[13] = cap8(q.snr2_rx);
    ans[14] = r.seen[peer] ? r.low[peer] : ans[13]; ans[15] = r.seen[peer] ? r.high[peer] : ans[13];
    const int off = q.has_xtal ? (int)(q.xtal_hz / 10) : 0;
    ans[16] = (uint8_t)((unsigned)off >> 8); ans[17] = (uint8_t)off;
    put16(ans + 18, lockedMs(q, now) / 60000);
    put16(ans + 20, (q.lock_took_ms + 500) / 1000);
    put16(ans + 22, versionEnd());
    r.seen[peer] = 0;                                      // the next report's worst and best start here
    return REPORT_BYTES;
  }
  if (msg[1] == 2) { noiseReport(r.noise, ans + 2); return REPORT_BYTES; }
  put16(ans + 2, q.first_try); put16(ans + 4, q.after5); put16(ans + 6, q.no_answer);
  put16(ans + 8, P.acted); put16(ans + 10, P.repeats);
  ans[12] = cap8(r.hw.core0_busy_pct); ans[13] = cap8(r.hw.core1_busy_pct); ans[14] = cap8(r.hw.heard_pct);
  put16(ans + 15, r.hw.run_fails); put16(ans + 17, r.hw.late_sends);
  ans[19] = cap8(r.hw.clock_jumps);
  for (int i = 0; i < cfg.nIn && i < 8; i++) ans[20] |= (uint8_t)(inState[i] << i);
  for (int i = 0; i < cfg.nOut && i < 8; i++) ans[21] |= (uint8_t)(outDriven[i] << i);
  put16(ans + 22, wouldCount);
  return REPORT_BYTES;
}

// ---- inputs, outputs, the router ------------------------------------------------------------------------------------
static void queueInput(int num, bool on) {
  if (inQn < 32) { inQ[inQn][0] = B_INPUT; inQ[inQn][1] = (uint8_t)(num * 2 + (on ? 1 : 0)); inQn++; }
}
static void scanInputs(uint32_t now) {
  for (int i = 0; i < cfg.nIn; i++) {
    bool raw = hw_pin_read(cfg.in[i].pin) != (cfg.in[i].low ? 1 : 0);
    if (raw != inRaw[i]) { inRaw[i] = raw; inChanged[i] = now; }
    if (raw != inState[i] && now - inChanged[i] >= cfg.in[i].deb) {
      inState[i] = raw;
      if (!strcmp(cfg.role, "TX")) queueInput(cfg.in[i].ch - 1, raw);
    }
  }
}
static void driveOutputs(uint32_t now) {
  router.tick(now);
  if (timeKeep.known()) router.setClock(timeKeep.minuteOfDay(now), timeKeep.weekday(now));
  for (int i = 0; i < cfg.nOut; i++) {
    bool want = router.output(cfg.out[i].ch);
    outOn[i] = want;
    bool drive = cfg.sw && want;
    if (drive != outDriven[i]) {
      hw_pin_output(cfg.out[i].pin, drive != cfg.out[i].low ? 1 : 0);
      outDriven[i] = drive;
    }
  }
}

// ---- the tools ------------------------------------------------------------------------------------------------------
static const char *resultWord(int r) {
  return r == R_ANSWERED ? "answered" : r == R_NO_ANSWER ? "No answer. It may have worked" : r == R_NOT_SENT ? "not sent" : "";
}
static int peerArg(const jdoc_t *d) {
  char s[16] = "";
  json_str(d, json_get(d, 0, "node"), s, sizeof s);
  if (!s[0]) return P.npeer > 0 ? 0 : -1;
  return peerOfNode(idOf(s));
}
static bool otaBusy();
static const char *startTool(const char *what, int peer, const uint8_t *m, int len) {
  if (otaBusy()) return "An update is going. Wait for it, or stop it first";
  if (!linkUp) return "This board isn't set up with a peer yet";
  if (!radioUp && *hw_start_note()) return hw_start_note();
  if (!radioUp) return hw_psram_ok() ? "The radio didn't start" : "This board has no PSRAM: LoRat needs an ESP32-S3 N16R8";
  if (tooHot) return "The chip is too hot to send. Let it cool down";
  if (peer < 0) return "That board isn't one of this board's peers";
  if (!proto_free(&P)) return "A message is still going out. Try again in a moment";
  if (len > P.maxlen) return "Too long for slow mode: up to 23 letters";
  if (!proto_send(&P, peer, m, len, hw_ms())) return "A message is still going out. Try again in a moment";
  A.meter_end = 0;      // the loudness test's listening keeps the board quiet: this ends it
  tool.what = what; tool.peer = peer; tool.startedMs = hw_ms(); tool.waiting = true; tool.have = false;
  return nullptr;
}
static void doneJson(jw_t *w, const proto_done_t &d) {
  char h[MAXLEN * 2 + 1];
  jw_str(w, "result", resultWord(d.result));
  jw_bool(w, "answered", d.result == R_ANSWERED);
  jw_int(w, "tries", d.tries);
  jw_uint(w, "rtt_ms", d.rtt_ms);
  if (d.result == R_ANSWERED && d.ans_len > 0) {
    static const char *A4[] = {"done", "refused", "busy", "unknown"};
    jw_str(w, "answer", d.ans[0] < 4 ? A4[d.ans[0]] : "?");
    hex_of(d.ans, d.ans_len, h); jw_str(w, "answer_hex", h);
    const uint8_t *a = d.ans;
    switch (d.msg[0]) {
    case B_SIGNAL: if (d.ans_len >= 3) { jw_int(w, "their_dbm", (int)a[1] - 150); jw_int(w, "their_snr_x2", a[2]); } break;
    case B_STATUS: if (d.ans_len >= 2) { jw_int(w, "battery", a[1] & 3); jw_int(w, "health", a[1] >> 2 & 3); jw_bool(w, "output_on", a[1] >> 4 & 1); jw_bool(w, "restarted", a[1] >> 5 & 1); } break;
    case B_HEALTH: if (d.ans_len >= 6) {
      jw_int(w, "their_temp_c", (int)a[1] - 40); jw_int(w, "their_up_min", a[2] << 8 | a[3]);
      jw_int(w, "their_drops", a[4]); jw_int(w, "their_clock_jumps", a[5]);
    } break;
    case B_LEVELS: if (d.ans_len >= 5) {
      jw_int(w, "their_power_dbm", a[1]); jw_int(w, "their_boost", a[2]); jw_int(w, "their_gain", a[3]);
      jw_str(w, "their_levels", a[4] == LV_TRIAL ? "trial" : a[4] == LV_WENT_BACK ? "went back" : a[4] == LV_AUTO ? "automatic" : "kept");
    } break;
    case B_RESTART: if (d.ans_len >= 2) jw_int(w, "restarts_in_s", a[1]); break;
    case B_TIME: if (d.ans_len >= 3) jw_int(w, "ms_into_slot", a[1] << 8 | a[2]); break;
    default: break;
    }
  }
}
static void runPoll(RunStat &r, uint32_t now, const char *what) {
  if (!r.on) return;
  if ((int32_t)(now - r.until) >= 0) { r.on = false; return; }
  if (!proto_free(&P) || tool.waiting || (int32_t)(now - r.nextAt) < 0) return;
  r.nextAt = now + r.every;
  uint8_t b = B_PING;
  if (!startTool(what, r.peer, &b, 1)) r.sent++;
}
static void runDone(RunStat &r, const proto_done_t &d) {
  if (d.result == R_ANSWERED) { r.first += d.tries == 1; r.after5++; r.rttSum += d.rtt_ms; } else r.none++;
  r.lastSnr = P.peer[d.peer].snr2_rx;
}
static void runJson(jw_t *w, const RunStat &r) {
  jw_bool(w, "running", r.on);
  jw_uint(w, "sent", r.sent); jw_uint(w, "first_try", r.first); jw_uint(w, "after_5", r.after5); jw_uint(w, "no_answer", r.none);
  jw_uint(w, "rtt_ms_avg", r.after5 ? r.rttSum / r.after5 : 0);
  jw_int(w, "snr_x2", r.lastSnr);
}

// ---- the live input test ("peek"), as Ratcomms has it ------------------------------------------------------------------
// {"cmd":"peek","pin":4,"pull":"up","nc":false}: one pin. {"cmd":"peek","pins":[4,5],"nc":[false,true],...}: several at once.
// {"cmd":"peek","pin":-1} ends it. The pins needn't be set up yet. It keeps watching for 3 s after each question, so a quick
// tap between two still counts. "show" says how the light acts an input out: mom/lat on while it's on, tog flips with each
// press, pul on for ms after one.
#define PEEK_MAX 16
#define PEEK_MS 3000u
#define PEEK_SETTLE_MS 10u           // the pull has just been turned on: a change this early isn't a press
enum { PT_MOM, PT_LAT, PT_TOG, PT_PUL };
struct Peek { int8_t pin; bool nc, down, high, toggled; uint8_t type, col; uint16_t deb, rate; uint32_t edge, count, ms, pulseEnd; };
static Peek peek[PEEK_MAX] IN_SRAM2;
static int peekN;
static uint32_t peekFrom, peekUntil, peekFlash;   // peekFlash: a quick tap still shows on the light for a moment

static void peekStop() {
  int n = peekN;
  peekN = 0;
  for (int k = 0; k < n; k++) {
    int pull = 0;
    for (int i = 0; i < cfg.nIn; i++) if (cfg.in[i].pin == peek[k].pin) pull = cfg.in[i].pull;   // one of this board's inputs: put it back
    hw_pin_input(peek[k].pin, pull);
  }
}
// Pulled up (a switch to ground): on when it's low. Pulled down (it sends 3.3 V): on when it's high. NC turns it round.
static bool peekActive(const Peek &x) { return x.high == (x.down ? !x.nc : x.nc); }
static bool peekLit(const Peek &x, uint32_t now) {
  return x.type == PT_TOG ? x.toggled : x.type == PT_PUL ? x.pulseEnd && (int32_t)(now - x.pulseEnd) < 0 : peekActive(x);
}
static void peekPoll(uint32_t now) {
  if (!peekN) return;
  if ((int32_t)(now - peekUntil) > 0) return peekStop();
  for (int k = 0; k < peekN; k++) {
    Peek &x = peek[k];
    bool h = hw_pin_read(x.pin) != 0;
    if (h == x.high) continue;
    if (now - peekFrom < PEEK_SETTLE_MS) { x.high = h; continue; }
    if (x.count && now - x.edge < x.deb) continue;
    x.high = h; x.edge = now; x.count++;
    if (!peekActive(x)) continue;
    if (x.type == PT_TOG) x.toggled = !x.toggled;
    else if (x.type == PT_PUL) x.pulseEnd = (now + x.ms) | 1;
    else peekFlash = (now + 350) | 1;
  }
}
static void peekLight(uint32_t now) {   // the first input that's on, in its own colour
  static const uint8_t C[6][3] = {{0, 45, 0}, {0, 0, 50}, {50, 16, 0}, {40, 36, 0}, {50, 0, 0}, {32, 32, 32}};
  for (int k = 0; k < peekN; k++) {
    const Peek &x = peek[k];
    if (!peekLit(x, now)) continue;
    uint32_t period = x.rate ? 60000u / x.rate : 0;
    if (period && now % period >= period / 2) return hw_led(0, 0, 0);
    const uint8_t *c = C[x.col < 6 ? x.col : 0];
    return hw_led(c[0], c[1], c[2]);
  }
  hw_led(0, peekFlash && (int32_t)(now - peekFlash) < 0 ? 45 : 0, 0);
}
static void cmdPeek(const jdoc_t *d, uint32_t now) {
  int pins = json_get(d, 0, "pins"), one = json_get(d, 0, "pin");
  bool many = pins >= 0 && d->t[pins].type == J_ARR;
  int n = many ? d->t[pins].size : json_int(d, one, -1) >= 0 ? 1 : 0;
  if (n > PEEK_MAX) return replyError("at most 16 inputs");
  if (!n) { peekStop(); return replyOk(); }
  // each setting is one value for every pin, or a list with one for each
  auto part = [&](const char *name, int k) { int t = json_get(d, 0, name); return t >= 0 && d->t[t].type == J_ARR ? (k < d->t[t].size ? json_at(d, t, k) : -1) : t; };
  auto pinOf = [&](int k) { return (int)json_int(d, many ? json_at(d, pins, k) : one, -1); };
  auto pullOf = [&](int k) { int t = part("pull", k); return t < 0 || json_eq(d, t, "up") ? 1 : json_eq(d, t, "down") ? 2 : 0; };
  bool same = n == peekN;
  for (int k = 0; k < n; k++) {
    int pin = pinOf(k);
    if (!hw_pin_ok(pin)) return replyError("that pin can't be used on this board");
    if (pin == cfg.ledPin) return replyError("that pin is the board's light");
    for (int i = 0; i < cfg.nOut; i++) if (cfg.out[i].pin == pin) return replyError("that pin is an output");
    same = same && peek[k].pin == pin && peek[k].down == (pullOf(k) == 2);
  }
  if (!same) {
    peekStop();
    for (int k = 0; k < n; k++) {
      peek[k] = Peek();
      peek[k].pin = (int8_t)pinOf(k);
      hw_pin_input(peek[k].pin, pullOf(k));
    }
    for (int k = 0; k < n; k++) peek[k].high = hw_pin_read(peek[k].pin) != 0;
    peekN = n; peekFrom = now; peekFlash = 0;
  }
  for (int k = 0; k < n; k++) {
    Peek &x = peek[k];
    x.nc = json_bool(d, part("nc", k), 0);
    x.down = pullOf(k) == 2;
    long v = json_int(d, part("deb", k), DEBOUNCE_MS);
    x.deb = (uint16_t)(v < 5 ? 5 : v > 2000 ? 2000 : v);
    int sh = part("show", k);
    int t = sh < 0 ? -1 : json_get(d, sh, "type");
    x.type = t < 0 ? PT_MOM : json_eq(d, t, "lat") ? PT_LAT : json_eq(d, t, "tog") ? PT_TOG : json_eq(d, t, "pul") ? PT_PUL : PT_MOM;
    x.ms = sh < 0 ? 1000 : (uint32_t)json_int(d, json_get(d, sh, "ms"), 1000);
    v = sh < 0 ? 0 : json_int(d, json_get(d, sh, "rate"), 0);
    x.rate = (uint16_t)(v < 0 ? 0 : v > 600 ? 600 : v);
    x.col = (uint8_t)(sh < 0 ? 0 : json_int(d, json_get(d, sh, "col"), 0));
  }
  peekUntil = now + PEEK_MS;
  jw_t w; startOk(&w);
  if (many) jw_arr(&w, "pins");
  for (int k = 0; k < n; k++) {
    const Peek &x = peek[k];
    if (many) jw_obj(&w);
    jw_int(&w, "pin", x.pin);
    if (many) jw_bool(&w, "on", peekActive(x)); else jw_bool(&w, "high", x.high);
    jw_uint(&w, "changes", x.count); jw_bool(&w, "lit", peekLit(x, now));
    if (many) jw_end_obj(&w);
  }
  if (many) jw_end_arr(&w);
  jw_end_obj(&w); send(&w);
}

// ---- the console ----------------------------------------------------------------------------------------------------
static const char *notOverLoRat(const char *cmd) {
  static const struct { const char *cmd, *why; } N[] = {
    {"ble_keep", "Bluetooth is off on a LoRat board: LoRat takes the whole radio. Use the USB cable"},
    {"ble_off", "Bluetooth is off on a LoRat board: LoRat takes the whole radio. Use the USB cable"},
    {"ble_power", "Bluetooth is off on a LoRat board: LoRat takes the whole radio"},
    {"bt_resume", "There's no Bluetooth link on a LoRat board"},
    {"lora", "A LoRat board has no LoRa chip: LoRat is its only link"},
    {"lr", "ESP-NOW isn't used on a LoRat board"},
    {"radio", "There's no radio menu on a LoRat board: LoRat is its only link"},
    {"radio_off", "There's no radio menu on a LoRat board"},
    {"radiostat", "There's no radio menu on a LoRat board. See the LoRat page"},
    {"chanscan", "A LoRat board doesn't use Wi-Fi channels"},
    {"chanstat", "A LoRat board doesn't use Wi-Fi channels"},
    {"gw", "A LoRat board can't be a gateway"},
    {"ota_begin", "Update a LoRat board over the USB cable"},
    {"ota_data", "Update a LoRat board over the USB cable"},
    {"ota_end", "Update a LoRat board over the USB cable"},
    {"ota_abort", "Update a LoRat board over the USB cable"},
    {"ota_state", "Update a LoRat board over the USB cable"},
    {"rx_ota_begin", "An RX can't be updated through its TX over LoRat. Plug the RX in"},
    {"rx_ota_data", "An RX can't be updated through its TX over LoRat. Plug the RX in"},
    {"rx_ota_end", "An RX can't be updated through its TX over LoRat. Plug the RX in"},
    {"rx_ota_abort", "An RX can't be updated through its TX over LoRat. Plug the RX in"},
    {"rx_ota_state", "An RX can't be updated through its TX over LoRat. Plug the RX in"},
    {"via", "A phone can't go through one LoRat board to another. Plug the other board in"},
    {"via_state", "A phone can't go through one LoRat board to another"},
    {"wiegand", "Card readers aren't carried over LoRat"},
    {"wgtest", "Card readers aren't carried over LoRat"},
    {"wiretest", "There's no cable link on a LoRat board"},
    {"wirestat", "There's no cable link on a LoRat board"},
    {"swap_info", "Replacing a dead board isn't done over LoRat yet: set the new board up from the app"},
    {"swap_check", "Replacing a dead board isn't done over LoRat yet: set the new board up from the app"},
    {"swap_in", "Replacing a dead board isn't done over LoRat yet: set the new board up from the app"},
    {"survey", "A LoRat board only hears its own peers"},
    {"reboot_node", "Restart the other board from its own cable"},
    {"blinkstat", "A LoRat board only blinks itself"},
    {"board", "A LoRat board is always an ESP32-S3 N16R8"},
    {nullptr, nullptr}};
  for (int i = 0; N[i].cmd; i++) if (!strcmp(cmd, N[i].cmd)) return N[i].why;
  if (!strncmp(cmd, "ride_", 5)) return "LoRat isn't for vehicles";
  return nullptr;
}

// The pilot carrier, for the app's page: what the board is doing about it now, and the exact frequencies.
static uint32_t spotHz(int spots) { return fcHz + (uint32_t)(int32_t)((int64_t)spots * HALF_SPOT_MHZ / 500); }
static void pilotJson(jw_t *w, uint32_t now) {
  bool heard = false, all = P.npeer > 0;
  int at = 0;
  for (int i = 0; i < P.npeer; i++) { heard |= P.peer[i].has_xtal; all &= P.peer[i].has_sess && P.peer[i].reached; if (P.peer[i].has_xtal) at = A.home[i]; }
  const char *doing = !A.pilot_end ? "off" : all ? "found" : heard ? "handshake" : A.hint_until ? "following" : "looking";
  jw_key_obj(w, "pilot");
  jw_bool(w, "on", A.pilot_end != 0); jw_str(w, "doing", doing);
  jw_uint(w, "s", (now - A.pilot_from) / 1000); jw_uint(w, "took_ms", A.pilot_took);
  jw_uint(w, "send_hz", fcHz); jw_uint(w, "listen_hz", spotHz(A.tuned)); jw_bool(w, "wide", A.pilot_end && !A.tuned);
  jw_uint(w, "sent", A.pilots_sent); if (A.pilots_sent) jw_uint(w, "sent_ms_ago", now - A.pilot_ms);
  jw_uint(w, "tones", A.hints);
  if (A.hints) { jw_uint(w, "tone_hz", spotHz(A.hint_spot)); jw_int(w, "tone_x10", A.hint_db10); jw_uint(w, "tone_ms_ago", now - A.hint_ms); }
  if (heard) jw_uint(w, "partner_hz", spotHz(at));
  jw_end_obj(w);
}
static void linkJson(jw_t *w, uint32_t now) {
  char h[9];
  jw_key_obj(w, "lorat");
  jw_bool(w, "radio", radioUp); jw_bool(w, "psram", hw_psram_ok()); jw_bool(w, "set_up", linkUp);
  if (AU.mode) { jw_int(w, "auto", AU.mode); jw_int(w, "now_dbm", lorat_tx_dbm()); jw_int(w, "now_gain", gainNow()); }
  if (trial.on == 2) jw_int(w, "trial_s", (int32_t)(trial.at - now) > 0 ? (int)((trial.at - now) / 1000) : 0);   // a peer's setting, and how long it has left to prove itself
  if (bye.on) jw_int(w, "restart_s", bye.on == 2 && (int32_t)(bye.at - now) > 0 ? (int)((bye.at - now + 999) / 1000) : 0);
  jw_uint(w, "khz", fcHz / 1000); jw_int(w, "dbm", cfg.dbm); jw_int(w, "boost", cfg.boost); jw_int(w, "gain", cfg.gain ? cfg.gain : GAIN_USUAL); jw_bool(w, "slow", cfg.slow); jw_bool(w, "switch", cfg.sw);
  jw_uint(w, "dummy_s", cfg.dummyS); jw_bool(w, "clock", P.has_clock); jw_uint(w, "slot", proto_slot(&P, now));
  jw_bool(w, "too_hot", tooHot); jw_int(w, "temp_x10", lastTemp);
  jw_uint(w, "would_have_switched", wouldCount);
  if (radioUp && linkUp) pilotJson(w, now);
  jw_arr(w, "partners");
  for (int i = 0; i < P.npeer; i++) {
    const peer_t &q = P.peer[i];
    jw_obj(w);
    jw_str(w, "node", q.name); jw_bool(w, "session", q.has_sess);
    jw_int(w, "heard_s_ago", q.heard_ms ? (long)((now - q.heard_ms) / 1000) : -1);
    jw_int(w, "snr_x2", q.snr2_rx); jw_int(w, "their_snr_x2", q.snr2_tx);
    jw_int(w, "dbm", q.dbm_rx); jw_int(w, "their_dbm", q.dbm_tx);
    if (q.has_xtal) jw_int(w, "xtal_hz", q.xtal_hz);
    jw_bool(w, "reached", q.reached);             // it has shown that it can hear this board
    if (q.lock_state == 2) jw_uint(w, "lock_took_s", (q.lock_took_ms + 500) / 1000);
    jw_uint(w, "drops", q.drops);                  // locks lost since power-up
    if (q.away_ms) jw_int(w, "away_s", (long)(int32_t)(now - q.away_ms) / 1000);   // it said it was restarting: under 0, it hasn't gone yet
    if (q.drop_ms) jw_uint(w, "dropped_s", (now - q.drop_ms) / 1000);   // and it's still trying to get this one back
    int at, of;
    if (radioUp && linkUp && !A.pilot_end && air_searching(&A, i, &at, &of)) { jw_int(w, "search_at", at); jw_int(w, "search_of", of); }
    jw_uint(w, "first_try", q.first_try); jw_uint(w, "after_5", q.after5); jw_uint(w, "no_answer", q.no_answer);
    jw_end_obj(w);
  }
  jw_end_arr(w);
  (void)h;
  jw_end_obj(w);
}

static void autoJson(jw_t *w, uint32_t now);
static const char *lightNow(uint32_t now);
static void otaCmd(const jdoc_t *d, uint32_t now);
static void shaOf(const uint8_t *p, uint32_t n, uint8_t out[32]);
static void handleLine(const char *line, int n) {
  jdoc_t d;
  if (json_parse(&d, line, n, toks, 300) <= 0 || d.t[0].type != J_OBJ) return replyError("bad json");
  char cmd[24] = "";
  json_str(&d, json_get(&d, 0, "cmd"), cmd, sizeof cmd);
  uint32_t now = hw_ms();
  jw_t w;
  char h[9];
  if (!strcmp(cmd, "hello") || !strcmp(cmd, "whoami")) {
    startOk(&w);
    jw_str(&w, "node", me); jw_str(&w, "name", cfg.name); jw_str(&w, "role", cfg.role);
    jw_str(&w, "fw", "lorat " FW_VERSION); jw_str(&w, "board", "esp32s3-n16r8"); jw_str(&w, "link", "lorat");
    jw_end_obj(&w); return send(&w);
  }
  if (!strcmp(cmd, "info")) {
    uint8_t mac[6]; hw_mac(mac); char m[13]; hex_of(mac, 6, m);
    startOk(&w);
    jw_str(&w, "fw", "lorat " FW_VERSION); jw_str(&w, "board", "esp32s3-n16r8"); jw_str(&w, "chip", "ESP32-S3");
    jw_str(&w, "link", "lorat"); jw_str(&w, "mac", m); jw_str(&w, "node", me); jw_str(&w, "mac_node", me);
    jw_bool(&w, "has_key", cfg.hasGroup); jw_bool(&w, "ble", 0); jw_bool(&w, "ota", 0); jw_bool(&w, "via", 0); jw_bool(&w, "rx_ota", 0);
    jw_str(&w, "forbidden_pins", "19,20,26,27,28,29,30,31,32,33,34,35,36,37");
    jw_int(&w, "missing_min", cfg.missingMin < 0 ? 15 : cfg.missingMin);
    jw_key_obj(&w, "config"); configTo(&w, cfg, false); jw_end_obj(&w);
    jw_arr(&w, "links");
    jw_obj(&w); jw_str(&w, "name", "lorat"); jw_bool(&w, "up", radioUp && linkUp); jw_end_obj(&w);
    jw_end_arr(&w);
    jw_key_obj(&w, "terminals");
    jw_arr(&w, "gpio");
    for (int p = 0; p <= 48; p++) if (hw_pin_ok(p)) jw_int(&w, 0, p);
    jw_end_arr(&w);
    jw_arr(&w, "analog"); jw_end_arr(&w); jw_arr(&w, "expander"); jw_end_arr(&w);
    jw_end_obj(&w);
    jw_arr(&w, "analog_in"); jw_end_arr(&w);
    jw_key_obj(&w, "time"); jw_bool(&w, "known", timeKeep.known()); if (timeKeep.known()) jw_uint(&w, "local", timeKeep.local(now)); jw_end_obj(&w);
    jw_bool(&w, "rules_wait_clock", router.waitingForClock());
    if (*hw_start_note()) jw_str(&w, "start", hw_start_note());
    if (*hw_listen_note()) jw_str(&w, "listening", hw_listen_note());
    linkJson(&w, now);
    jw_end_obj(&w); return send(&w);
  }
  if (!strcmp(cmd, "status")) {
    startOk(&w);
    jw_uint(&w, "uptime_s", now / 1000);
    jw_arr(&w, "inputs");
    for (int i = 0; i < cfg.nIn; i++) { jw_obj(&w); jw_int(&w, "ch", cfg.in[i].ch); jw_bool(&w, "on", inState[i]); jw_end_obj(&w); }
    jw_end_arr(&w);
    jw_arr(&w, "outputs");
    for (int i = 0; i < cfg.nOut; i++) {
      jw_obj(&w); jw_int(&w, "ch", cfg.out[i].ch); jw_bool(&w, "on", outDriven[i]); jw_bool(&w, "would", outOn[i]); jw_end_obj(&w);
    }
    jw_end_arr(&w);
    linkJson(&w, now);
    jw_end_obj(&w); return send(&w);
  }
  if (!strcmp(cmd, "config") || !strcmp(cmd, "map") || !strcmp(cmd, "set")) levelsBack();   // someone's at the board: that ends a trial
  if (!strcmp(cmd, "config")) {
    uint8_t oldGroup[4]; memcpy(oldGroup, cfg.group, 4); bool hadGroup = cfg.hasGroup;
    const char *err = configFrom(&d, json_get(&d, 0, "config"), cfg, true);
    if (err) { loadSaved(); return replyError(err); }
    if (memcmp(oldGroup, cfg.group, 4) || hadGroup != cfg.hasGroup) cfg.sw = false;   // a new group starts not switching
    if (!saveConfig()) return replyError("couldn't save the settings");
    applyConfig(); settle();
    startOk(&w); jw_str(&w, "node", me); jw_end_obj(&w); return send(&w);
  }
  if (!strcmp(cmd, "rules")) {
    int o = 0;   // the command itself carries map (and maybe sched, analog...)
    if (json_get(&d, 0, "analog") >= 0 || json_get(&d, 0, "arm") >= 0 || json_get(&d, 0, "seq_in") >= 0)
      return replyError("Readings, alarms and input sequences aren't carried over LoRat yet");
    const char *err = configFrom(&d, o, cfg, false);
    if (err) { loadSaved(); return replyError(err); }
    if (!saveConfig()) return replyError("couldn't save the settings");
    applyConfig(); settle();
    startOk(&w); jw_int(&w, "rules", cfg.nMap); jw_end_obj(&w); return send(&w);
  }
  if (!strcmp(cmd, "set")) {
    int t = json_get(&d, 0, "lorat");
    if (t < 0) return replyError("LoRat boards change their settings with {\"cmd\":\"set\",\"lorat\":{...}}");
    int sw = json_get(&d, t, "switch");
    if (sw >= 0 && json_bool(&d, sw, 0) && !json_bool(&d, json_get(&d, t, "untested_ok"), 0))
      return replyError("Turning on Let LoRat switch outputs needs the app's hold-to-accept page");
    int db = json_get(&d, t, "dbm");
    if (db >= 0 && json_int(&d, db, 0) > cfg.dbm + 2 && json_int(&d, db, 0) > triedDbm) return replyError("Go up one step (2 dB) at a time");
    int bo = json_get(&d, t, "boost");
    if (bo >= 0 && json_int(&d, bo, 0) > cfg.boost + 1 && json_int(&d, bo, 0) > triedBoost) return replyError("Go up one boost step at a time");
    if (json_get(&d, t, "peers") >= 0) return replyError("Peers are set with the group's setup");
    uint32_t oldKhz = cfg.khz; int oldGain = cfg.gain; bool oldSlow = cfg.slow;
    const char *err = configFrom(&d, 0, cfg, false);
    if (err) { loadSaved(); return replyError(err); }
    bool channel = oldKhz != cfg.khz || oldSlow != cfg.slow;
    if (!saveConfig()) return replyError("couldn't save the settings");
    if (channel) { applyConfig(); settle(); }
    else if (oldGain != cfg.gain && radioUp && AU.mode != AUTO_ON) hw_set_gain(gainNow());
    P.dummy_on = cfg.dummyS > 0; P.dummy_avg_ms = cfg.dummyS * 1000;
    if (!cfg.sw) allOutputsOff();
    startOk(&w); linkJson(&w, now); jw_end_obj(&w); return send(&w);
  }
  if (!strcmp(cmd, "out")) {
    if (!cfg.sw) return replyError("Turn on Let LoRat switch outputs for this board first");
    int ch = (int)json_int(&d, json_get(&d, 0, "ch"), 0);
    for (int i = 0; i < cfg.nOut; i++)
      if (cfg.out[i].ch == ch) {
        bool on = json_bool(&d, json_get(&d, 0, "on"), 1);
        hw_pin_output(cfg.out[i].pin, on != cfg.out[i].low ? 1 : 0);
        outDriven[i] = on;   // the router puts it back on the next pass
        return replyOk();
      }
    return replyError("no such output");
  }
  if (!strcmp(cmd, "peek")) return cmdPeek(&d, now);
  if (!strcmp(cmd, "pulse") || !strcmp(cmd, "pulse_stop"))
    return replyError(cfg.sw ? "The relay finder isn't in LoRat yet" : "Turn on Let LoRat switch outputs for this board first");
  if (!strcmp(cmd, "time")) {
    int t = json_get(&d, 0, "local");
    if (t >= 0) {
      long local = json_int(&d, t, 0);
      if (local < 100000000L) return replyError("local must be seconds since 1 Jan 2020");
      timeKeep.set((uint32_t)local, now, TimeKeep::PHONE);
      // The time slots follow it too, but not while a peer is locked: moving them would lose the lock
      bool locked = false;
      for (int i = 0; i < P.npeer; i++) locked |= P.peer[i].has_sess && P.peer[i].reached;
      if (!locked) proto_set_time(&P, now, ((uint64_t)local + 1577836800ull) * 1000ull);
    }
    startOk(&w);
    jw_key_obj(&w, "time"); jw_bool(&w, "known", timeKeep.known()); if (timeKeep.known()) jw_uint(&w, "local", timeKeep.local(now)); jw_end_obj(&w);
    jw_bool(&w, "rules_wait_clock", router.waitingForClock());
    jw_end_obj(&w); return send(&w);
  }
  if (!strcmp(cmd, "stats")) {
    hw_stats_t s; hw_stats(&s);
    startOk(&w);
    jw_key_obj(&w, "chip");
    jw_uint(&w, "core0_busy_pct", s.core0_busy_pct); jw_uint(&w, "core1_busy_pct", s.core1_busy_pct);
    jw_uint(&w, "core0_rest_pct", s.core0_rest_pct); jw_uint(&w, "core1_rest_pct", s.core1_rest_pct);
    jw_uint(&w, "quarter_us_max", s.quarter_us_max); jw_uint(&w, "quarter_us_avg", s.quarter_us_avg);
    jw_uint(&w, "lost_samples", s.lost_samples); jw_uint(&w, "heard_pct", s.heard_pct); jw_uint(&w, "slips", s.slips); jw_uint(&w, "runs", s.runs); jw_uint(&w, "run_fails", s.run_fails);
    jw_arr(&w, "run_fails_by"); for (int i = 0; i < HW_FAILS; i++) jw_uint(&w, 0, s.fail_by[i]); jw_end_arr(&w);
    jw_uint(&w, "fail_lane", s.fail_lane); jw_uint(&w, "fail_detail", s.fail_detail); jw_uint(&w, "fail_units", s.fail_units);
    jw_uint(&w, "turn_prep_us", s.prep_us); jw_uint(&w, "turn_back_us", s.restore_us);
    jw_uint(&w, "turn_prep_us_max", s.prep_max_us); jw_uint(&w, "turn_back_us_max", s.restore_max_us);
    jw_uint(&w, "late_sends", s.late_sends); jw_bool(&w, "sha_unit", s.sha_hw); jw_uint(&w, "psram_kb", s.psram_kb);
    jw_uint(&w, "stack0_left", s.stack0_left); jw_uint(&w, "stack1_left", s.stack1_left);
    jw_uint(&w, "clock_jumps", s.clock_jumps); jw_uint(&w, "clock_jump_s", s.clock_jump_s); jw_int(&w, "clock_jump_ms", s.clock_jump_ms);
    jw_end_obj(&w);
    jw_key_obj(&w, "air");
    jw_uint(&w, "listen_ups_heard", A.ch.rx.heard_listen); jw_uint(&w, "lost_heard", A.ch.rx.heard_lost);
    jw_uint(&w, "too_weak", A.ch.rx.weak); jw_uint(&w, "no_table", A.ch.rx.notable);
    if (reports) { jw_int(&w, "noise_x2", reports->noise.floor); jw_int(&w, "bursts_pct", reports->noise.burst); }
    jw_uint(&w, "answers_read", A.answers_read); jw_uint(&w, "answers_missed", A.answers_missed);
    jw_uint(&w, "sent", A.sent_msgs); jw_uint(&w, "answered", A.sent_answers);
    jw_uint(&w, "acted", P.acted); jw_uint(&w, "repeats", P.repeats); jw_uint(&w, "old_ignored", P.ignored_old);
    jw_uint(&w, "refused", P.refused); jw_uint(&w, "unknown", P.unknown_bytes);
    jw_end_obj(&w);
    linkJson(&w, now);
    jw_end_obj(&w); return send(&w);
  }
  if (!strcmp(cmd, "box")) {                                       // the black box: up to 4 pages as they are, and where it's up to
    if (!box) return replyError("No black box: it needs the PSRAM");
    const long from = json_int(&d, json_get(&d, 0, "page"), -1);
    if (from >= BOX_PAGES) return replyError("page is 0 to 4095");
    startOk(&w); jw_bool(&w, "on", box->on); jw_int(&w, "pages", BOX_PAGES); jw_int(&w, "next", box->at); jw_uint(&w, "seq", box->p.seq); jw_int(&w, "boot", box->p.boot);
    jw_uint(&w, "up_ms", now); jw_uint(&w, "local", timeKeep.known() ? timeKeep.local(now) : 0); jw_uint(&w, "written", box->pages); jw_uint(&w, "failed", box->fails);
    if (from >= 0) {
      jw_arr(&w, "data");
      for (int k = 0; k < 4 && from + k < BOX_PAGES; k++) if (boxRead(*box, (int)from + k))
        for (int j = 0; j < 256; j += 64) jw_hex(&w, nullptr, (const uint8_t *)&box->t + j, 64);      // each page is 4 strings
      jw_end_arr(&w);
    }
    jw_end_obj(&w); return send(&w);
  }
  if (!strcmp(cmd, "light") && json_get(&d, 0, "night_from") >= 0) {      // when the light is dim, in minutes since midnight. The same twice: never
    const long a = json_int(&d, json_get(&d, 0, "night_from"), -1), b = json_int(&d, json_get(&d, 0, "night_to"), -1);
    if (a < 0 || a > 1439 || b < 0 || b > 1439) return replyError("night_from and night_to are minutes since midnight, 0 to 1439");
    if (a != cfg.nightFrom || b != cfg.nightTo) { cfg.nightFrom = (int)a; cfg.nightTo = (int)b; if (!saveConfig()) return replyError("Couldn't save that"); }
    return replyOk();
  }
  if (!strcmp(cmd, "light")) { long q = json_int(&d, json_get(&d, 0, "quiet"), 0); if (q > 60) q = 60; lightQuietUntil = q ? (now + q * 1000) | 1 : 0; return replyOk(); }
  if (!strcmp(cmd, "blink")) {
    char nd[16] = "";
    json_str(&d, json_get(&d, 0, "node"), nd, sizeof nd);
    if (nd[0] && strcmp(nd, me)) return replyError("A LoRat board only blinks itself. Plug the other board in");
    long ms = json_int(&d, json_get(&d, 0, "ms"), 3000); if (ms > 60000) ms = 60000; if (ms < 1) ms = 1;
    blinkUntil = (now + (uint32_t)ms) | 1;
    return replyOk();
  }
  if (!strcmp(cmd, "selftest")) {
    char why[160] = "";
    int ok = hw_selftest(why, sizeof why, scratch, sizeof scratch);
    startOk(&w); jw_bool(&w, "pass", ok); jw_str(&w, "detail", why); jw_end_obj(&w); return send(&w);
  }
  if (!strcmp(cmd, "keys")) {
    startOk(&w); jw_bool(&w, "separate", 1); jw_str(&w, "how", "each pair's key is made from the group key");
    jw_arr(&w, "partners");
    for (int i = 0; i < P.npeer; i++) { jw_obj(&w); jw_str(&w, "node", P.peer[i].name); jw_bool(&w, "heard", P.peer[i].heard_ms != 0); jw_end_obj(&w); }
    jw_end_arr(&w); jw_end_obj(&w); return send(&w);
  }
  if (!strcmp(cmd, "peers") || !strcmp(cmd, "partners") || !strcmp(cmd, "drops")) {
    startOk(&w); linkJson(&w, now);
    jw_key_obj(&w, "me"); jw_str(&w, "light", lightNow(now)); jw_end_obj(&w);
    jw_end_obj(&w); return send(&w);
  }
  if (!strcmp(cmd, "reboot")) { replyOk(); boxKeep(); hw_restart(); return; }
  if (!strcmp(cmd, "update")) return otaCmd(&d, now);
  if (!strcmp(cmd, "slot")) {              // which of the two firmwares is running
    char what[8] = ""; json_str(&d, json_get(&d, 0, "do"), what, sizeof what);
#ifdef LORAT_NO_RADIO                      // the emulator's tests only: copy this one to the other slot, and try, keep or undo it
    uint8_t kb[256];
    if (!strcmp(what, "copy")) {
      const uint32_t n = (uint32_t)json_int(&d, json_get(&d, 0, "n"), 0); int good = 1;
      for (uint32_t at = 0; at < n && good; at += 256) good = slot_read(slot_now(), at, kb, 256) && slot_write(at, kb, 256);
      if (!good) return replyError("couldn't copy");
    }
    if (!strcmp(what, "unpack")) {        // the chip's own unpacker, on what the test put in the other slot. The radio's memory is free here
      uint8_t *mem = (uint8_t *)0x3FCB0000u + 0x10000; const uint32_t n = (uint32_t)json_int(&d, json_get(&d, 0, "n"), 0); uint8_t hh[32]; int good = n > 0 && n <= 0xC000;
      for (uint32_t at = 0; at < n && good; at += 256) good = slot_read(!slot_now(), at, mem + 0x4000 + at, 256);
      const uint32_t t = hw_ms(); const int32_t got = good ? hw_unpack(mem + 0x10000, (uint32_t)json_int(&d, json_get(&d, 0, "room"), 0xF000), mem + 0x4000, n, mem, 0x3000) : -9;
      if (got > 0) shaOf(mem + 0x10000, (uint32_t)got, hh);
      startOk(&w); jw_int(&w, "got", got); jw_uint(&w, "ms", hw_ms() - t); jw_uint(&w, "len", slot_len(slot_now())); if (got > 0) jw_hex(&w, "sha256", hh, 32); jw_end_obj(&w); return send(&w);
    }
    if (!strcmp(what, "try") && !slot_try()) return replyError("couldn't");
    if (!strcmp(what, "keep") && !slot_judge(1)) return replyError("not on trial");
    if (!strcmp(what, "undo") && !slot_judge(0)) return replyError("not on trial");
#endif
    startOk(&w); jw_int(&w, "slot", slot_now()); jw_bool(&w, "trial", slot_trial());
    const long n = json_int(&d, json_get(&d, 0, "sha"), 0); uint8_t h[32];
    if (n > 0 && slot_sha((int)json_int(&d, json_get(&d, 0, "of"), 0), (uint32_t)n, h)) { char x[65]; for (int i = 0; i < 64; i++) x[i] = "0123456789abcdef"[h[i / 2] >> (i & 1 ? 0 : 4) & 15]; x[64] = 0; jw_str(&w, "sha256", x); }
    jw_end_obj(&w); return send(&w);
  }
  if (!strcmp(cmd, "reset")) {
    blankCfg(cfg);
    allOutputsOff();
    hw_settings_save("{}", 2);
    replyOk(); hw_restart(); return;
  }
  // ---- LoRat ----
  if (!strcmp(cmd, "lorat")) {
    char what[16] = "";
    json_str(&d, json_get(&d, 0, "do"), what, sizeof what);
    int peer = peerArg(&d);
    uint8_t m[MAXLEN]; int len = 1;
    if (!strcmp(what, "result")) {
      startOk(&w);
      jw_bool(&w, "waiting", tool.waiting);
      if (tool.have) { jw_str(&w, "what", tool.what ? tool.what : ""); doneJson(&w, tool.got); }
      jw_end_obj(&w); return send(&w);
    }
    if (!strcmp(what, "ping") || !strcmp(what, "signal") || !strcmp(what, "status") || !strcmp(what, "time") || !strcmp(what, "health")) {
      m[0] = what[0] == 'p' ? B_PING : what[0] == 'h' ? B_HEALTH : what[1] == 'i' ? B_SIGNAL : what[1] == 't' && what[2] == 'a' ? B_STATUS : B_TIME;
      const char *err = startTool(what[0] == 'p' ? "ping" : m[0] == B_HEALTH ? "health" : m[0] == B_SIGNAL ? "signal" : m[0] == B_STATUS ? "status" : "time", peer, m, 1);
      if (err) return replyError(err);
      return replyOk();
    }
    if (!strcmp(what, "auto")) { startOk(&w); autoJson(&w, now); jw_end_obj(&w); return send(&w); }   // set with {"cmd":"set","lorat":{"auto":1}}
    // Restart, or start from scratch, with "scratch":1. "who" is the peer, "me" or "both". The other board is told first, if they're locked
    if (!strcmp(what, "restart")) {
      char who[8] = "peer";
      json_str(&d, json_get(&d, 0, "who"), who, sizeof who);
      const bool mine = !strcmp(who, "me"), both = !strcmp(who, "both");
      const int kind = json_int(&d, json_get(&d, 0, "scratch"), 0) ? BYE_SCRATCH : BYE_RESTART;
      if (!mine && !both && strcmp(who, "peer")) return replyError("who is peer, me or both");
      if (bye.on) return replyError("It's restarting already");
      m[0] = B_RESTART; m[1] = (uint8_t)(mine ? BYE_TELL : kind);
      const bool locked = linkUp && peer >= 0 && P.peer[peer].has_sess && P.peer[peer].reached;
      const char *err = mine && !locked ? "" : startTool("restart", peer, m, 2);
      if (err && !mine) return replyError(err);
      if (mine || both) {
        bye.both = both; bye.kind = kind;
        if (err) byeGo(kind, now); else bye.on = 1;            // nobody to tell: it just goes
      }
      startOk(&w); linkJson(&w, now); jw_end_obj(&w); return send(&w);
    }
    if (!strcmp(what, "levels")) {        // the peer's TX power and RX gain. With dbm or gain (or both) in it, it sets them. With auto, it sets that
      const int db = json_get(&d, 0, "dbm"), g = json_get(&d, 0, "gain"), au = json_get(&d, 0, "auto");
      m[0] = B_LEVELS;
      if (au >= 0) {
        const long v = json_int(&d, au, -1);
        if (v < AUTO_OFF || v > AUTO_ON) return replyError("auto is 0 off, 1 watch or 2 on");
        if (db >= 0 || g >= 0) return replyError("Set automatic on its own, without power or gain");
        m[1] = 255; m[2] = 0; m[3] = (uint8_t)(v + 1); len = 4;
      }
      if (db >= 0 || g >= 0) {
        const long dv = db >= 0 ? json_int(&d, db, -1) : 255, gv = g >= 0 ? json_int(&d, g, -1) : 0;
        if (db >= 0 && (dv < 0 || dv > 20)) return replyError("power is 0 to 20 dBm by the maker's scale");
        if (g >= 0 && (gv < GAIN_LOW || gv > 76)) return replyError("RX gain is 20 to 76");
        m[1] = (uint8_t)dv; m[2] = (uint8_t)gv; len = 3;
      }
      const char *err = startTool("levels", peer, m, len);
      if (err) return replyError(err);
      return replyOk();
    }
    if (!strcmp(what, "send")) {
      int t = json_get(&d, 0, "hex");
      char hx[MAXLEN * 2 + 2] = "";
      if (t >= 0) {
        int l = json_str(&d, t, hx, sizeof hx);
        if (l < 2 || l % 2 || l / 2 > MAXLEN || !unhex(hx, m, l / 2)) return replyError("hex: 1 to 64 bytes as hex digits");
        len = l / 2;
      } else {
        char txt[MAXLEN] = "";
        int l = json_str(&d, json_get(&d, 0, "text"), txt, sizeof txt);
        if (l < 1 || l > MAXLEN - 1) return replyError("text: 1 to 63 characters");
        m[0] = B_TEXT; memcpy(m + 1, txt, l); len = l + 1;
      }
      const char *err = startTool("send", peer, m, len);
      if (err) return replyError(err);
      return replyOk();
    }
    // Full reports. Alone: the last one from each peer. "now":true asks for one from each of them. "day" with a node: what it said all day
    if (!strcmp(what, "reports")) {
      if (!reports) return replyError("This board has no PSRAM: LoRat needs an ESP32-S3 N16R8");
      if (!linkUp) return replyError("This board isn't set up with a peer yet");
      if (json_bool(&d, json_get(&d, 0, "now"), 0) && !reports->on) {
        if (!radioUp) return replyError("The radio didn't start");
        if (tooHot) return replyError("The chip is too hot to send. Let it cool down");
        reports->on = true; reports->peer = reports->page = 0;
        if (cfg.reportMin) reports->next = (now + cfg.reportMin * 60000u) | 1;
      }
      startOk(&w);
      if (json_bool(&d, json_get(&d, 0, "day"), 0)) {
        if (peer < 0) return replyError("That board isn't one of this board's peers");
        reportDay(&w, peer, now);
      } else reportsJson(&w, now);
      jw_end_obj(&w); return send(&w);
    }
    if (!strcmp(what, "chat")) {                       // with text: queues it. Without: what's been said since "after", as much as fits
      if (!chat) return replyError("This board has no PSRAM: LoRat needs an ESP32-S3 N16R8");
      if (json_bool(&d, json_get(&d, 0, "clear"), 0)) chat_clear(chat);
      const int t = json_get(&d, 0, "text");
      unsigned long wrote = 0;
      if (t >= 0) {
        if (!linkUp) return replyError("This board isn't set up with a peer yet");
        if (!radioUp) return replyError("The radio didn't start");
        if (peer < 0) return replyError("That board isn't one of this board's peers");
        const int l = json_str(&d, t, scratch, CHAT_BYTES + 2);
        if (l < 1 || l > CHAT_BYTES) return replyError("text: 1 to 140 letters");
        if (!(wrote = chat_write(chat, peer, scratch, l, now))) return replyError("Four messages are waiting already. Let one go first");
      }
      static const char *STATE[] = {"got", "waiting", "sending", "delivered", "not delivered", "old firmware"};
      startOk(&w);
      jw_uint(&w, "boot", chat->boot); jw_uint(&w, "last", chat->seq);
      if (wrote) jw_uint(&w, "wrote", wrote);
      jw_arr(&w, "said");
      uint32_t seq = (uint32_t)json_int(&d, json_get(&d, 0, "after"), 0);
      for (const chat_msg_t *m; w.n < w.cap - 2 * CHAT_BYTES - 200 && (m = chat_after(chat, seq)); seq = m->seq) {
        jw_obj(&w); jw_uint(&w, "seq", m->seq); jw_str(&w, "state", STATE[m->state]); jw_str(&w, "node", P.peer[m->peer].name);
        if (m->parts) { jw_int(&w, "part", m->part); jw_int(&w, "parts", m->parts); }
        jw_uint(&w, "s_ago", (now - m->ms) / 1000); jw_str(&w, "text", m->text); jw_end_obj(&w);
      }
      jw_end_arr(&w);
      jw_bool(&w, "more", chat_after(chat, seq) != 0);
      jw_end_obj(&w); return send(&w);
    }
    if (!strcmp(what, "rollcall")) {
      // asks each partner in turn: ping, then the next once it's done (see lorat_loop)
      if (!P.npeer) return replyError("This board isn't set up with a peer yet");
      m[0] = B_PING;
      const char *err = startTool("rollcall", 0, m, 1);
      if (err) return replyError(err);
      return replyOk();
    }
    if (!strcmp(what, "range") || !strcmp(what, "long")) {
      RunStat &r = what[0] == 'r' ? range : lt;
      if (json_bool(&d, json_get(&d, 0, "stop"), 0)) { r.on = false; startOk(&w); runJson(&w, r); jw_end_obj(&w); return send(&w); }
      if (json_bool(&d, json_get(&d, 0, "start"), 0)) {
        if (!linkUp || peer < 0) return replyError("This board isn't set up with a peer yet");
        memset(&r, 0, sizeof r);
        r.on = true; r.peer = peer;
        r.every = (uint32_t)json_int(&d, json_get(&d, 0, "every_ms"), what[0] == 'r' ? 1500 : 30000);
        uint32_t least = cfg.slow ? 4000 : 1000;  // a message and its answer take nearly half a second, or two in slow mode
        if (r.every < least) r.every = least;
        uint32_t forMs = (uint32_t)json_int(&d, json_get(&d, 0, "minutes"), 10) * 60000u;
        if (what[0] == 'r' && forMs > TEST_RUN_MS) forMs = TEST_RUN_MS;   // a test run stops by itself after 10 minutes
        r.until = now + forMs; r.nextAt = now;
      }
      startOk(&w); runJson(&w, r); jw_end_obj(&w); return send(&w);
    }
    if (!strcmp(what, "pilot") || !strcmp(what, "quick")) {     // the pilot carrier: forget where the partners are, and find them again with tones
      if (json_int(&d, json_get(&d, 0, "stop"), 0)) air_pilot(&A, now, 0);
      else {
        if (!linkUp) return replyError("This board isn't set up with a peer yet");
        if (!radioUp) return replyError("The radio didn't start");
        if (tooHot) return replyError("The chip is too hot to send. Let it cool down");
        if (tool.waiting) return replyError("A message is still going out. Try again in a moment");
        air_pilot(&A, now, 1);
      }
      startOk(&w); linkJson(&w, now); jw_end_obj(&w); return send(&w);
    }
    if (!strcmp(what, "tone")) {
      int spot = (int)json_int(&d, json_get(&d, 0, "spot"), 64);
      long ms = json_int(&d, json_get(&d, 0, "ms"), 1000);
      if (spot < 0 || spot > 127) return replyError("spot 0 to 127");
      if (ms > 2000) ms = 2000;
      if (!radioUp) return replyError("The radio didn't start");
      if (tooHot) return replyError("The chip is too hot to send. Let it cool down");
      // boost turns the amplifier up past the maker's setting for its tone, a step at a time
      int boost = (int)json_int(&d, json_get(&d, 0, "boost"), 0);
      if (boost < 0 || boost > 14) return replyError("boost is 0 to 14");
      if (boost > triedBoost + 1 && boost > cfg.boost + 1) return replyError("Go up one boost step at a time");
      int32_t sensor = -1;
      int r = hw_tone(spot, cfg.dbm, (uint32_t)ms, boost, &sensor);
      if (r == -3) return replyError("This build's radio library has a different gain table, so boost is off");
      if (r < 0) return replyError("The radio couldn't send");
      if (boost > triedBoost) triedBoost = boost;
      startOk(&w); jw_uint(&w, "ms", (unsigned long)ms); jw_int(&w, "dbm", cfg.dbm); jw_int(&w, "boost", boost); jw_int(&w, "sensor", sensor); jw_uint(&w, "khz", fcHz / 1000); jw_end_obj(&w); return send(&w);
    }
    if (!strcmp(what, "receiver")) {
      // For tests: the receive filter and the gain stages, until the next restart. With nothing in it, it says what they are
      const int f = (int)json_int(&d, json_get(&d, 0, "filter"), -1), a = (int)json_int(&d, json_get(&d, 0, "coarse"), -2),
                b = (int)json_int(&d, json_get(&d, 0, "fine"), -2);
      if (f < -1 || f > 60) return replyError("filter is 0 to 60");
      if (a < -2 || a > 127 || b < -2 || b > 511) return replyError("coarse is 0 to 127, fine 0 to 511, or -1 for the gain table");
      if (!radioUp) return replyError("The radio didn't start");
      int got[4];
      if (!hw_receiver(f, a, b, got)) return replyError("The radio didn't take that");
      startOk(&w); jw_int(&w, "filter", got[0]); jw_int(&w, "coarse", got[1]); jw_int(&w, "fine", got[2]); jw_int(&w, "filter_20mhz", got[3]);
      jw_end_obj(&w); return send(&w);
    }
    if (!strcmp(what, "strongest")) {
      // Every power step in turn, weakest first, 0.14 s each, with the chip's own power reading for each one
      if (!radioUp) return replyError("The radio didn't start");
      if (tooHot) return replyError("The chip is too hot to send. Let it cool down");
      int32_t got[25]; int n = 0, top = -1;
      for (; n < 25; n++) {
        int db = n <= 10 ? n * 2 : 20, bo = n <= 10 ? 0 : n - 10;
        int32_t v = -1;
        int r = hw_tone(64, db, 140, bo, &v);
        if (r == -3) { got[n] = -1; continue; }   // a different radio library: these steps aren't known for it
        if (r < 0) return replyError("The radio couldn't send");
        got[n] = v;
        if (db > triedDbm) triedDbm = db;
        if (bo > triedBoost) triedBoost = bo;
        if (v > 0 && (top < 0 || v > got[top])) top = n;
      }
      // the gentlest step within a tenth of the strongest reading: past that it only makes heat
      int best = -1;
      for (int i = 0; i < n && top >= 0 && best < 0; i++) if (got[i] > 0 && got[i] >= got[top] - got[top] / 10) best = i;
      startOk(&w);
      jw_arr(&w, "sensor"); for (int i = 0; i < n; i++) jw_int(&w, 0, got[i]); jw_end_arr(&w);
      if (best >= 0) { jw_int(&w, "best_dbm", best <= 10 ? best * 2 : 20); jw_int(&w, "best_boost", best <= 10 ? 0 : best - 10); }
      jw_int(&w, "now_dbm", cfg.dbm); jw_int(&w, "now_boost", cfg.boost);
      jw_end_obj(&w); return send(&w);
    }
    if (!strcmp(what, "temp")) { lastTemp = hw_temp_x10(); startOk(&w); jw_int(&w, "temp_x10", lastTemp); jw_bool(&w, "too_hot", tooHot); jw_end_obj(&w); return send(&w); }
    if (!strcmp(what, "measure")) {
      // the loudness test's listening side: how loud each spot is, and the noise between
      if (!radioUp) return replyError("The radio didn't start");
      // the loudest steady sound since the last time this was asked, so it can be read after the tone has stopped
      startOk(&w);
      jw_int(&w, "gain", cfg.gain ? cfg.gain : GAIN_USUAL); jw_int(&w, "loudest", A.loudest); jw_uint(&w, "over_ms", (unsigned long)((uint64_t)A.loud_quarters * 8192u / 15000u));
      // the clearest single tone in that time, whatever its frequency: how far above the noise, and how far off the channel. The noise
      // is what's in one spot, 458 Hz wide. Both are against full scale, so they only compare on one board at one gain
      if (A.tone.noise10) {
        jw_int(&w, "tone_x10", A.tone.db10 - 181); jw_int(&w, "noise_x10", A.tone.noise10 - 181);   // the feed's three extra bits taken off
        jw_int(&w, "above_noise_x10", A.tone.db10 - A.tone.noise10); jw_int(&w, "off_hz", (long)A.tone.halves * 22888 / 100);
      }
      jw_bool(&w, "listening", A.meter_end != 0);  // false the first time: ask again after the tone
      air_meter(&A, now);
      A.loudest = 0; A.loud_quarters = 0; A.tone = tone_t{};
      jw_end_obj(&w); return send(&w);
    }
    return replyError("lorat: do is one of ping, signal, status, time, rollcall, send, range, long, pilot, tone, strongest, temp, measure, result");
  }
  const char *why = notOverLoRat(cmd);
  if (why) return replyError(why);
  (void)h;
  replyError("unknown command");
}

// ---- the loop -------------------------------------------------------------------------------------------------------
static char line[4096] __attribute__((section(".dram1_bss"))); static int lineN; static bool lineLong;
void lorat_serial_byte(int c) {
  if (c == '\n' || c == '\r') {
    A.line_until = 0;
    if (A.settle_until && hw_ms() - settleFrom < SETTLE_MOST_MS) A.settle_until = (hw_ms() + SETTLE_MS) | 1;
    if (lineN && !lineLong) { line[lineN] = 0; handleLine(line, lineN); }
    else if (lineLong) replyError("line too long");
    lineN = 0; lineLong = false;
    return;
  }
  A.line_until = (hw_ms() + LINE_MS) | 1;
  if (lineN < (int)sizeof line - 1) line[lineN++] = (char)c; else lineLong = true;
}
int lorat_line_waiting(void) { return lineN > 0; }

#define JSON_WORK 6000
#define CHAT_WORK ((JSON_WORK + sizeof(chat_t) + 7) & ~(size_t)7)
#define BOX_WORK ((CHAT_WORK + sizeof(Reports) + 7) & ~(size_t)7)
static_assert(BOX_WORK + sizeof(Box) <= LORAT_WORK, "room for the reports and the black box");
#define OTA_WORK LORAT_WORK
static bool otaBusy();
// What a report is made from, kept up to date between them
static void reportKeep(uint32_t now) {
  if (!reports) return;
  Reports &r = *reports;
  if (linkUp && radioUp) noiseKeep(r.noise, A.ch.rx, A.sent_msgs + A.sent_answers + A.answers_read + A.answers_missed + P.heard + (uint32_t)A.ch.rx.heard_listen, A.tx_due || A.expecting || A.ch.rx.reading, now);
  static uint32_t hwAt;
  if (!hwAt || now - hwAt > 10000) {
    hwAt = now | 1; hw_stats(&r.hw);
    if (lastTemp > -1000) { if (lastTemp > r.hot) r.hot = lastTemp; if (lastTemp < r.cold) r.cold = lastTemp; }
  }
  for (int i = 0; i < P.npeer; i++) {
    const peer_t &q = P.peer[i];
    if (!q.heard_ms || q.heard_ms == r.seen[i] || !q.snr2_rx) continue;
    const uint8_t s = cap8(q.snr2_rx);
    if (!r.seen[i]) r.low[i] = r.high[i] = s;
    if (s < r.low[i]) r.low[i] = s;
    if (s > r.high[i]) r.high[i] = s;
    r.seen[i] = q.heard_ms;
  }
}
// Asks for the next page when nothing else wants the radio. A peer that isn't locked is passed over: its last report just gets older.
static void reportPoll(uint32_t now) {
  if (!reports || otaBusy()) return;
  Reports &r = *reports;
  for (int i = 0; i < P.npeer; i++) if (strcmp(r.forNode[i], P.peer[i].name)) {     // a different board now
    memcpy(r.forNode[i], P.peer[i].name, 9); r.n[i] = r.at[i] = 0; r.asked[i] = r.answered[i] = 0; r.old[i] = false; r.seen[i] = 0;
  }
  if (!r.on) {
    if (!cfg.reportMin) { r.next = 0; return; }
    if (!r.next) r.next = (now + 60000) | 1;               // the first one a minute after power-up
    if ((int32_t)(now - r.next) < 0) return;
    r.next = (now + cfg.reportMin * 60000u) | 1; r.on = true; r.peer = r.page = 0;
  }
  if (!linkUp || r.peer >= P.npeer) { r.on = false; return; }
  if (!radioUp || tooHot || !proto_free(&P) || P.have_done || inQn || tool.waiting || range.on || lt.on || trial.on || bye.on) return;
  const peer_t &q = P.peer[r.peer];
  if (!q.has_sess || !q.reached) { r.peer++; r.page = 0; return; }
  const uint8_t m[4] = {B_REPORT, (uint8_t)r.page, cap8(q.dbm_rx + 150), cap8(q.snr2_rx)};
  if (proto_send(&P, r.peer, m, 4, now)) r.asked[r.peer]++;
}
static void reportDone(const proto_done_t &dn, uint32_t now) {
  if (!reports || !reports->on || dn.peer != reports->peer) return;
  Reports &r = *reports;
  const int i = dn.peer, page = dn.msg[1];
  const bool good = dn.result == R_ANSWERED && dn.ans_len == REPORT_BYTES && dn.ans[0] == ANS_DONE && dn.ans[1] == page;
  if (dn.result == R_ANSWERED) r.old[i] = !good && dn.ans[0] == ANS_UNKNOWN;
  if (good) {
    r.answered[i]++;
    if (page == 0 || !r.n[i]) {
      r.at[i] = r.n[i] ? (r.at[i] + 1) % REPORT_KEEP : 0;
      if (r.n[i] < REPORT_KEEP) r.n[i]++;
      memset(&r.row[i][r.at[i]], 0, sizeof(ReportRow));
      r.row[i][r.at[i]].ms = now;
    }
    ReportRow &w = r.row[i][r.at[i]];
    memcpy(w.page[page], dn.ans, REPORT_BYTES); w.got |= (uint8_t)(1 << page);
    w.snr = cap8(P.peer[i].snr2_rx); w.dbm = cap8(P.peer[i].dbm_rx + 150);
  }
  if (good && page + 1 < REPORT_PAGES) r.page++;
  else { r.peer++; r.page = 0; }                           // no answer: leave the rest for next time
}
static int get16(const uint8_t *b) { return b[0] << 8 | b[1]; }
static void reportsJson(jw_t *w, uint32_t now) {
  Reports &r = *reports;
  jw_int(w, "every_min", cfg.reportMin); jw_bool(w, "asking", r.on);
  if (cfg.reportMin && r.next && !r.on) jw_int(w, "next_s", (int32_t)(r.next - now) > 0 ? (long)((r.next - now) / 1000) : 0);
  jw_arr(w, "boards");
  for (int i = 0; i < P.npeer; i++) {
    jw_obj(w); jw_str(w, "node", P.peer[i].name); jw_bool(w, "locked", P.peer[i].has_sess && P.peer[i].reached);
    jw_uint(w, "asked", r.asked[i]); jw_uint(w, "answered", r.answered[i]); jw_int(w, "kept", r.n[i]);
    if (r.old[i]) jw_bool(w, "old", 1);
    if (r.n[i]) {
      const ReportRow &x = r.row[i][r.at[i]];
      const uint8_t *a = x.page[0], *b = x.page[1];
      jw_uint(w, "age_s", (now - x.ms) / 1000);
      if (x.got & 1) {
        jw_int(w, "temp_c", a[2] - 40); jw_int(w, "temp_max", a[3] - 40); jw_int(w, "temp_min", a[4] - 40);
        jw_int(w, "up_min", a[5] << 16 | a[6] << 8 | a[7]); jw_int(w, "drops", a[8]);
        jw_bool(w, "clock", a[9] & 1); jw_bool(w, "slow", a[9] >> 1 & 1); jw_bool(w, "switch", a[9] >> 2 & 1); jw_bool(w, "too_hot", a[9] >> 3 & 1); jw_int(w, "auto", a[9] >> 4 & 3);
        jw_int(w, "power_dbm", a[10]); jw_int(w, "gain", a[11]);
        jw_int(w, "rssi", a[12] - 150); jw_int(w, "snr_x2", a[13]); jw_int(w, "snr_min_x2", a[14]); jw_int(w, "snr_max_x2", a[15]);
        jw_int(w, "offset_hz", (int16_t)get16(a + 16) * 10); jw_int(w, "locked_min", get16(a + 18)); jw_int(w, "lock_took_s", get16(a + 20)); jw_int(w, "build", get16(a + 22));
        jw_int(w, "our_rssi", x.dbm - 150); jw_int(w, "our_snr_x2", x.snr);
      }
      if (x.got & 2) {
        jw_int(w, "first_try", get16(b + 2)); jw_int(w, "after_5", get16(b + 4)); jw_int(w, "no_answer", get16(b + 6));
        jw_int(w, "heard", get16(b + 8)); jw_int(w, "repeats", get16(b + 10));
        jw_int(w, "core0_pct", b[12]); jw_int(w, "core1_pct", b[13]); jw_int(w, "duty_pct", b[14]);
        jw_int(w, "run_fails", get16(b + 15)); jw_int(w, "late_sends", get16(b + 17)); jw_int(w, "clock_jumps", b[19]);
        jw_int(w, "inputs", b[20]); jw_int(w, "outputs", b[21]); jw_int(w, "would", get16(b + 22));
      }
      if (x.got & 4) {
        const uint8_t *c = x.page[2];
        jw_int(w, "noise_x2", c[2]); jw_int(w, "noise_low_x2", c[3]); jw_int(w, "noise_high_x2", c[4]); jw_int(w, "bursts_pct", c[5]);
        jw_arr(w, "noise_mins");                         // each minute, the newest first: [dB over the lowest, worst 5 s of bursts in percent]
        for (int k = 0; k < c[6] && k < 17; k++) { jw_arr(w, 0); jw_int(w, 0, c[7 + k] >> 4); jw_int(w, 0, (c[7 + k] & 15) * 4); jw_end_arr(w); }
        jw_end_arr(w);
      }
    }
    jw_end_obj(w);
  }
  jw_end_arr(w);
}
// One peer's day, oldest first: [minutes ago, temperature, its clarity, our clarity, drops, offset in Hz]
static void reportDay(jw_t *w, int i, uint32_t now) {
  Reports &r = *reports;
  jw_str(w, "node", P.peer[i].name);
  jw_arr(w, "day");
  for (int k = r.n[i] - 1; k >= 0; k--) {
    const ReportRow &x = r.row[i][(r.at[i] - k + REPORT_KEEP) % REPORT_KEEP];
    if (!(x.got & 1)) continue;
    jw_arr(w, 0);
    jw_uint(w, 0, (now - x.ms) / 60000); jw_int(w, 0, x.page[0][2] - 40); jw_int(w, 0, x.page[0][13]); jw_int(w, 0, x.snr); jw_int(w, 0, x.page[0][8]);
    jw_int(w, 0, (int16_t)get16(x.page[0] + 16) * 10);
    jw_end_arr(w);
  }
  jw_end_arr(w);
}
#include "ota.h"
static_assert(sizeof(Ota) <= LORAT_OTA, "room for updates");
static_assert(sizeof(jtok_t) * 300 <= JSON_WORK && JSON_WORK + sizeof(chat_t) <= LORAT_WORK, "room for the JSON and the chat");
void lorat_init(const rx_mem_t *mem, void *work) {
  toks = (jtok_t *)work;
  chat = mem && work ? (chat_t *)((char *)work + JSON_WORK) : nullptr;
  if (chat) chat_init(chat, hw_random());
  reports = chat ? (Reports *)((char *)work + CHAT_WORK) : nullptr;
  if (reports) { memset(reports, 0, sizeof *reports); reports->hot = -1000; reports->cold = 10000; }
  if (mem) MEM = *mem;
  uint8_t mac[6]; hw_mac(mac);
  nodeId = (uint32_t)mac[2] << 24 | mac[3] << 16 | mac[4] << 8 | mac[5];
  idHex(nodeId, me);
  timeKeep.forget();
  box = reports ? (Box *)((char *)work + BOX_WORK) : nullptr;
  if (box) boxStart(*box, hw_ms());
  ota = box ? (Ota *)((char *)work + OTA_WORK) : nullptr;
  if (ota) memset(ota, 0, offsetof(Ota, pack));
  loadSaved();
  applyConfig();     // outputs off first, before anything can switch them
}

static uint32_t crystalsAt;                          // the last save, so nobody can wear the flash out by playing old calls back at other frequencies
static void savePeerCrystals(uint32_t now) {
  // Writing to flash stops the board for tens of ms, and a peer that has just been found is waiting for its answer. That can't be late: it's
  // only listened for at one moment. So the save waits until nothing is being sent or read
  if (A.tx_due || A.expecting || A.ch.rx.reading || air_news(&A)) return;
  bool changed = false;
  for (int i = 0; i < P.npeer && i < cfg.nPeers; i++)
    if (P.peer[i].has_xtal && P.peer[i].has_sess && P.peer[i].reached && !P.peer[i].trial_ms) {      // only from one that's in touch
      const int32_t diff = cfg.xtal[i] - P.peer[i].xtal_hz;
      if (cfg.hasXtal[i] && ((diff <= 500 && diff >= -500) || (crystalsAt && (int32_t)(now - crystalsAt) < 600000))) continue;   // when it moves, not every pip
      changed = true; cfg.xtal[i] = P.peer[i].xtal_hz; cfg.hasXtal[i] = true;
    }
  if (changed) { crystalsAt = now | 1; saveConfig(); }
}

// The black box: a row every 5 s once there's a peer to talk to, and a page to flash when nothing is being sent or read.
static uint8_t since(uint32_t v, uint32_t &was) { const uint32_t d = v - was; was = v; return (uint8_t)(d > 255 ? 255 : d); }
static void boxPoll(uint32_t now) {
  if (!box || !box->on || !linkUp || !P.npeer) return;
  static uint32_t sent IN_SRAM2, read IN_SRAM2, missed IN_SRAM2, heard IN_SRAM2, turn IN_SRAM2;
  if (boxFull(*box)) {
    if (A.tx_due || A.expecting || A.ch.rx.reading || air_news(&A)) return;
    boxWrite(*box, now, timeKeep.known() ? timeKeep.local(now) : 0, (uint16_t)versionEnd(), reports ? noiseBox(reports->noise) : 0);
  }
  if ((int32_t)(now - box->next) < 0) return;
  box->next = now + BOX_ROW_MS;
  const int i = (int)(turn++ % (uint32_t)P.npeer);
  const peer_t &q = P.peer[i];
  BoxRow r;
  r.up_s = now / 1000;
  const int c = lastTemp / 10; r.temp_c = (int8_t)(c < -127 ? -127 : c > 127 ? 127 : c);
  r.snr2 = cap8(q.snr2_rx);
  const int32_t g = q.has_xtal ? q.xtal_hz / 2 : 0; r.gap_2hz = (int16_t)(g > 32767 ? 32767 : g < -32767 ? -32767 : g);
  r.tuned = (int8_t)(A.tuned > 127 ? 127 : A.tuned < -127 ? -127 : A.tuned);
  r.flags = (uint8_t)((q.has_sess ? 1 : 0) | (q.has_sess && q.reached ? 2 : 0) | (q.has_xtal ? 4 : 0) | (timeKeep.known() ? 8 : 0) | (tooHot ? 16 : 0) | (cfg.slow ? 32 : 0) | (i & 3) << 6);
  r.sent = since(A.sent_msgs + A.sent_answers, sent); r.read = since(A.answers_read, read); r.missed = since(A.answers_missed, missed);
  r.heard = since(P.heard, heard); r.drops = cap8((long)q.drops); r.gain = cap8(gainNow());
  boxAdd(*box, r);
}

static void boxKeep() { if (box && box->on) boxWrite(*box, hw_ms(), timeKeep.known() ? timeKeep.local(hw_ms()) : 0, (uint16_t)versionEnd(), reports ? noiseBox(reports->noise) : 0); }

// Chat goes when nothing else wants to: after inputs, tools and tests, and only to a board that's locked. Until then it waits.
static bool otaBusy();
static uint32_t chatAt;                              // a short break between parts, so other messages, and the other board, get a turn
static void chatPoll(uint32_t now) {
  if (!chat || !proto_free(&P) || P.have_done) return;
  if (chat->on_air) { chat->on_air = 0; chatAt = now + CHAT_PAUSE_MS(cfg.slow) + rnd32() % 300; }   // nothing is out now, so nothing is coming back
  if ((int32_t)(now - chatAt) < 0) return;
  if (!linkUp || !radioUp || tooHot || inQn || tool.waiting || range.on || lt.on || trial.on || bye.on || otaBusy()) return;
  unsigned up = 0;
  for (int i = 0; i < P.npeer; i++) up |= (unsigned)(P.peer[i].has_sess && P.peer[i].reached) << i;
  uint8_t m[MAXLEN]; int peer = 0;
  const int len = chat_next(chat, up, P.maxlen, now, &peer, m);
  if (len && proto_send(&P, peer, m, len, now)) chat_sent(chat);
}

static void levelsPoll(uint32_t now) {
  if (!trial.on || (int32_t)(now - trial.at) < 0) return;
  if (trial.on == 1) {
    if (A.ch.rx.reading || A.expecting || A.tx_due) {      // not in the middle of a message. If it never gets a gap, it's off
      if (now - trial.at > 60000) levelsBack();
      return;
    }
    trial.oldDbm = cfg.dbm; trial.oldBoost = cfg.boost; trial.oldGain = cfg.gain; trial.oldAuto = cfg.autoMode;
    if (trial.dbm != cfg.dbm) { cfg.dbm = trial.dbm; cfg.boost = 0; }     // boost only goes with the power it was set at
    cfg.gain = trial.gain; cfg.autoMode = trial.autoTo;
    if (radioUp) hw_set_gain(cfg.gain);
    trial.on = 2; trial.at = now + TRIAL_MS; trial.pingAt = now;
    return;
  }
  levelsBack();                                      // TRIAL_MS is up
}
static void levelsPing(uint32_t now) {
  if (trial.on != 2 || (int32_t)(now - trial.pingAt) < 0 || !proto_free(&P) || tool.waiting) return;
  const uint8_t b = B_PING;
  if (proto_send(&P, trial.peer, &b, 1, now)) { trial.pinged = true; trial.pingAt = now + TRIAL_PING_MS; }
}

// Automatic power and gain (auto.c). The user's own settings are where it starts, and the most power it uses. What it picks isn't saved.
static uint32_t autoRead;
static void autoPoll(uint32_t now) {
  if (otaBusy()) return;                             // what it learns in fast mode says nothing about slow mode
  const int mode = linkUp && cfg.nPeers == 1 && !trial.on ? cfg.autoMode : AUTO_OFF, user = cfg.gain ? cfg.gain : GAIN_USUAL;
  auto_set_t set;
  if (cfg.hasAutoSet) memcpy(&set, cfg.autoSet, sizeof set); else auto_defaults(&set, cfg.slow);
  if (memcmp(&set, &AU.set, sizeof set)) AU.set = set;
  if (mode != AU.mode || (mode && (AU.max_dbm != cfg.dbm || AU.user_gain != user))) {
    autoGain = mode == AUTO_ON || AU.mode == AUTO_ON;
    auto_start(&AU, mode, cfg.dbm, user, now);
    autoRead = P.npeer ? P.peer[0].readings : 0;
  }
  P.measure = mode != AUTO_OFF;
  if (mode) {
    peer_t &q = P.peer[0];
    if (q.readings != autoRead) { autoRead = q.readings; auto_reading(&AU, now, q.snr2_rx, q.dbm_rx, q.snr2_tx, q.read_tries); }
    if (auto_poll(&AU, now, q.has_sess && q.reached) && mode == AUTO_ON) autoGain = true;
  }
  if (autoGain && radioUp && !A.ch.rx.reading && !A.expecting && !A.tx_due) { autoGain = false; hw_set_gain(gainNow()); }
}
static void autoJson(jw_t *w, uint32_t now) {
  static const char *const WHY[] = {"start", "swamped", "gain try", "gain back", "gain kept", "power up", "power down", "lost", "search", "found"};
  jw_int(w, "auto", AU.mode); jw_int(w, "now_dbm", lorat_tx_dbm()); jw_int(w, "now_gain", gainNow());
  jw_arr(w, "auto_set"); for (int i = 0; i < AUTO_NUMBERS; i++) jw_int(w, 0, ((const int16_t *)&AU.set)[i]); jw_end_arr(w);
  jw_arr(w, "log");                                  // oldest first
  for (uint32_t i = AU.logged > AUTO_LOG ? AU.logged - AUTO_LOG : 0; i < AU.logged; i++) {
    const auto_log_t &l = AU.log[i % AUTO_LOG];
    jw_obj(w); jw_uint(w, "s_ago", (now - l.ms) / 1000); jw_str(w, "why", WHY[l.why]); jw_int(w, "dbm", l.dbm); jw_int(w, "gain", l.gain);
    jw_int(w, "here", l.rx); jw_int(w, "there", l.tx); jw_end_obj(w);
  }
  jw_end_arr(w);
}

// The light, for LoRat: steady green is locked, and anything that moves isn't. The app's "What the light means" page (Lights.java) shows the
// same patterns under the same names, so change both.
static const char *lightNow(uint32_t now) {
  if (blinkUntil && (int32_t)(now - blinkUntil) < 0) return "find";
  if (bye.on == 2) return "restarting";
  if (peekN) return "input";
  if (lightQuietUntil && (int32_t)(now - lightQuietUntil) < 0) return "off";
  if (!radioUp) return "radio";
  if (!linkUp) return "unset";
  if (tooHot) return "hot";
  bool dropped = false, looking = false, half = false;
  for (int i = 0; i < P.npeer; i++) {
    const peer_t &q = P.peer[i];
    if (q.has_sess && q.reached) continue;
    dropped |= q.drop_ms != 0 && !q.away_ms; half |= q.has_sess != 0; looking |= !q.has_sess;
  }
  return dropped ? "dropped" : looking ? "looking" : half ? "half" : "locked";
}
// Dim at night, if this board knows the time: about an eighth, and never quite off, so a fault still shows
static bool night(uint32_t now) {
  const int m = timeKeep.minuteOfDay(now), a = cfg.nightFrom, b = cfg.nightTo;
  return m >= 0 && a != b && (a < b ? m >= a && m < b : m >= a || m < b);
}
static void lamp(uint32_t now, int r, int g, int b) {
  if (night(now)) { r = (r + 7) / 8; g = (g + 7) / 8; b = (b + 7) / 8; }
  hw_led((uint8_t)r, (uint8_t)g, (uint8_t)b);
}
static void lightShow(uint32_t now) {
  static uint32_t heard, flash;
  if (P.heard != heard) { heard = P.heard; flash = (now + 150) | 1; }
  const char *s = lightNow(now);
  const bool slow = now % 2000 < 1000;
  if (!strcmp(s, "find")) { const int v = now % 200 < 100 ? 40 : 0; hw_led(v, v, v); }
  else if (!strcmp(s, "input")) peekLight(now);
  else if (!strcmp(s, "off")) hw_led(0, 0, 0);
  else if (!strcmp(s, "radio")) lamp(now, slow ? 30 : 0, 0, 0);
  else if (!strcmp(s, "unset")) lamp(now, slow ? 22 : 0, 0, slow ? 30 : 0);
  else if (!strcmp(s, "hot")) { const uint32_t x = now % 2000; lamp(now, x < 150 || (x >= 300 && x < 450) ? 40 : 0, 0, 0); }
  else if (!strcmp(s, "restarting")) { const bool on = (bye.at - now) % 1000 > 700; lamp(now, on ? 30 : 0, on ? 30 : 0, on ? 30 : 0); }   // once a second
  else if (flash && (int32_t)(now - flash) < 0) lamp(now, 30, 30, 30);       // a message came in, over the ones below
  else if (!strcmp(s, "dropped")) { const bool on = now % 300 < 150; lamp(now, on ? 45 : 0, on ? 15 : 0, 0); }
  else if (!strcmp(s, "looking")) lamp(now, 0, 0, slow ? 35 : 0);
  else if (!strcmp(s, "half")) { const bool g = now % 1000 < 500; lamp(now, 0, g ? 20 : 0, g ? 0 : 35); }
  else lamp(now, 0, 14, 0);
}

// A board that was given the time by a phone or a PC tells its peers: a little after each lock, as they may have restarted, and twice a day.
#define CLOCK_WAIT_MS 30000u
#define CLOCK_AGAIN_MS 600000u
#define CLOCK_KEEP_MS 43200000u
static void clockPoll(uint32_t now) {
  static uint32_t told[PROTO_PEERS] IN_SRAM2, lock[PROTO_PEERS] IN_SRAM2;      // when each was last told, and which lock that was in
  if (timeKeep.from() != TimeKeep::PHONE || !linkUp || !radioUp || tooHot || !proto_free(&P) || tool.waiting || trial.on || otaBusy()) return;
  for (int i = 0; i < P.npeer; i++) {
    const peer_t &q = P.peer[i];
    if (!q.has_sess || !q.reached || q.lock_state != 2 || (int32_t)(now - q.lock_from_ms - q.lock_took_ms) < (int32_t)CLOCK_WAIT_MS) continue;
    const uint32_t ago = now - told[i];
    if (told[i] && ago < (lock[i] == q.lock_from_ms ? CLOCK_KEEP_MS : CLOCK_AGAIN_MS)) continue;
    const uint32_t t = timeKeep.local(now);
    const uint8_t m[5] = {B_CLOCK, (uint8_t)(t >> 24), (uint8_t)(t >> 16), (uint8_t)(t >> 8), (uint8_t)t};
    if (proto_send(&P, i, m, sizeof m, now)) { told[i] = now | 1; lock[i] = q.lock_from_ms; }
    return;
  }
}
static void otaCmd(const jdoc_t *d, uint32_t now) {
  if (!ota) return replyError("This board has no PSRAM: LoRat needs an ESP32-S3 N16R8");
  char what[8] = ""; json_str(d, json_get(d, 0, "do"), what, sizeof what);
  const char *err = !strcmp(what, "put") ? otaPut(d) : !strcmp(what, "start") ? otaStart(d, now) : nullptr;
  if (err) return replyError(err);
  if (!strcmp(what, "stop")) up_stop(&ota->u);
  jw_t w; startOk(&w); otaJson(&w, now); jw_end_obj(&w); send(&w);
}
// Called between the radio's runs: inputs, outputs, tools, the clock. The radio itself is air_poll (main.c).
void lorat_loop(void) {
  uint32_t now = hw_ms();
  scanInputs(now);
  peekPoll(now);
  driveOutputs(now);
  timeKeep.keep(now);
  if (now - lastTempCheck > 10000 || lastTemp == -1000) {
    lastTempCheck = now;
    lastTemp = hw_temp_x10();
    tooHot = lastTemp > HOT_X10;
    // for a peer that asks how this board is ("health")
    const int c = lastTemp / 10 + 40;
    const uint32_t up = now / 60000;
    uint32_t drops = 0, jumps = hw_clock_jumps();
    for (int i = 0; i < P.npeer; i++) drops += P.peer[i].drops;
    P.health[0] = c < 0 ? 0 : c > 255 ? 255 : c;
    P.health[1] = up > 65535 ? 255 : up >> 8; P.health[2] = up > 65535 ? 255 : up;
    P.health[3] = drops > 255 ? 255 : drops; P.health[4] = jumps > 255 ? 255 : jumps;
  }
  // inputs go out one at a time, to every RX
  if (linkUp && radioUp && !tooHot && inQn && proto_free(&P) && !tool.waiting) {
    static int next = 0;
    if (proto_send(&P, next % P.npeer, inQ[0], 2, now)) {
      if (++next >= P.npeer) { next = 0; memmove(inQ, inQ + 1, (size_t)(--inQn) * 2); }
    }
  }
  reportKeep(now);
  otaPoll(now);
  chatPoll(now);
  P.check_on = !tooHot;
  clockPoll(now);
  levelsPoll(now);
  autoPoll(now);
  if (!tooHot) levelsPing(now);
  reportPoll(now);
  if (P.check_ok) { missingWatch.heard(idOf(P.peer[P.check_ok - 1].name), now); P.check_ok = 0; }
  // a message finished
  if (P.have_done) {
    P.have_done = 0;
    const proto_done_t &dn = P.done;
    if (trial.on == 2 && trial.pinged && dn.peer == trial.peer && dn.result == R_ANSWERED) {   // both directions work: keep it
      trial.on = 0; trial.state = LV_KEPT;
      saveConfig();
    }
    if (chat && dn.msg[0] == B_CHAT) chat_done(chat, &dn, now);
    else if (ota && dn.msg[0] == B_UPDATE) otaDone(dn, now);
    else if (dn.msg[0] == B_REPORT) reportDone(dn, now);
    else if (tool.waiting && dn.peer == tool.peer) {
      tool.waiting = false; tool.got = dn; tool.have = true;
      if (dn.msg[0] == B_RESTART) {
        const bool yes = dn.result == R_ANSWERED && dn.ans_len >= 2 && dn.ans[0] == ANS_DONE;
        if (yes && dn.msg[1] != BYE_TELL) proto_away(&P, dn.peer, now + dn.ans[1] * 1000u);
        if (bye.on == 1) { if (bye.both && !yes) bye.on = 0; else byeGo(bye.kind, now); }   // both or neither
      }
      if (range.on) runDone(range, dn);
      if (lt.on) runDone(lt, dn);
      if (tool.what && !strcmp(tool.what, "rollcall") && dn.peer + 1 < P.npeer) {
        uint8_t b = B_PING;
        startTool("rollcall", dn.peer + 1, &b, 1);
      }
    }
    if (dn.result == R_ANSWERED) missingWatch.heard(idOf(P.peer[dn.peer].name), now);
  }
  runPoll(range, now, "range");
  runPoll(lt, now, "long");
  savePeerCrystals(now);
  boxPoll(now);
  byePoll(now);
  P.status_byte = 0 | (missingWatch.any(now) ? 1 : 0) << 2 | (cfg.nOut && outOn[0]) << 4;
  lightShow(now);
}
