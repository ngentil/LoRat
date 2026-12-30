// SPDX-License-Identifier: AGPL-3.0-or-later
// Firmware updates over LoRat, the board's part: update.c says what to send and when, this keeps the files, puts the new firmware together,
// writes it to the other slot and starts it on trial. Part of lorat.cpp. All of it is in PSRAM.
#pragma once
extern "C" {
#include "delta.h"
#include "update.h"
}
#define OTA_FILE 0x40000u               // the changes: 256 KB at most
#define OTA_FW 0x80000u                 // a firmware: 512 KB at most
#define OTA_PACK 12288u                 // the unpacker's own memory
#define OTA_TRIAL_MS 600000u            // a new firmware has this long to lock with a peer, or the old one comes back
#define OTA_PROOF_MS 10000u             // and it's kept once it has been locked for this long
struct Ota {
  up_t u;
  bool known, trial; uint32_t locked;   // known: which firmware this is has been worked out. locked: since when, on trial
  uint32_t runLen, newLen, at, put; int stage;
  uint8_t run[32];
  uint32_t pack[OTA_PACK / 4];
  uint8_t file[OTA_FILE], old[OTA_FW], fresh[OTA_FW], work[2 * OTA_FW];
};
static Ota *ota IN_SRAM2;
static bool radioIdle() { return !(A.tx_due || A.expecting || A.ch.rx.reading || air_news(&A)); }
static bool otaBusy() { return ota && (up_active(&ota->u) || ota->u.fast || ota->u.agreed_ms); }

static void shaOf(const uint8_t *p, uint32_t n, uint8_t out[32]) {
  uint32_t h[8] = {0x6A09E667, 0xBB67AE85, 0x3C6EF372, 0xA54FF53A, 0x510E527F, 0x9B05688C, 0x1F83D9AB, 0x5BE0CD19};
  for (uint32_t off = 0, end = (n + 9 + 63) & ~63u; off < end; off += 64) {
    uint32_t w[16] = {0}; uint8_t *b = (uint8_t *)w;
    if (off < n) memcpy(b, p + off, n - off < 64 ? n - off : 64);
    if (off <= n && n < off + 64) b[n - off] = 0x80;
    if (off + 64 == end) { b[59] = (uint8_t)(n >> 29); b[60] = (uint8_t)(n >> 21); b[61] = (uint8_t)(n >> 13); b[62] = (uint8_t)(n >> 5); b[63] = (uint8_t)(n << 3); }
    rx_sha_block(h, b);
  }
  for (int i = 0; i < 32; i++) out[i] = (uint8_t)(h[i / 4] >> (24 - 8 * (i & 3)));
}
static int32_t otaUnpack(uint8_t *to, uint32_t room, const uint8_t *from, uint32_t n) { return hw_unpack(to, room, from, n, ota->pack, sizeof ota->pack); }

static void otaRole() {
  const bool two = slot_now() >= 0;
  up_init(&ota->u, P.tx, ota->run, P.tx || !two ? nullptr : ota->file, OTA_FILE);
  ota->stage = 0;
}
static void otaBad(int why) { ota->u.build = UPB_BAD; ota->u.build_why = why; ota->stage = 0; }
// One small step at a time, so the radio is never off for long. Everything is checked before the new one can be started, and the old one isn't touched.
static void otaBuild() {
  Ota &o = *ota; const int me = slot_now();
  switch (o.stage) {
  case 0:
    if (me < 0 || !o.runLen || o.runLen > OTA_FW || o.u.size < DELTA_HEAD || memcmp(o.file + 44, o.run, 32)) { otaBad(UPW_OTHER_VERSION); return; }
    o.at = 0; o.stage = 1; return;
  case 1:
    for (int k = 0; k < 16 && o.at < o.runLen; k++, o.at += 1024) if (!slot_read(me, o.at, o.old + o.at, 1024)) { otaBad(UPW_BROKEN); return; }
    if (o.at >= o.runLen) o.stage = 2;
    return;
  case 2: {
    uint8_t h[32];
    shaOf(o.file, o.u.size, h);
    if (memcmp(h, o.u.id, sizeof o.u.id)) { otaBad(UPW_BROKEN); return; }
    if (delta_apply(o.old, o.runLen, o.file, o.u.size, o.fresh, OTA_FW, &o.newLen, o.work, sizeof o.work, otaUnpack) != DELTA_OK) { otaBad(UPW_BROKEN); return; }
    shaOf(o.fresh, o.newLen, h);
    if (memcmp(h, o.file + 76, 32) || memcmp(h, o.u.to, 4) || o.fresh[0] != 0xE9) { otaBad(UPW_BROKEN); return; }
    o.put = 0; o.stage = 3; return;
  }
  case 3:
    for (int k = 0; k < 4 && o.put < o.newLen; k++) {
      const uint32_t n = o.newLen - o.put < 1024 ? o.newLen - o.put : 1024;
      if (!slot_write(o.put, o.fresh + o.put, (int)n)) { otaBad(UPW_BROKEN); return; }
      o.put += n;
    }
    if (o.put >= o.newLen) o.stage = 4;
    return;
  case 4: {
    uint8_t h[32];                      // read back from the flash itself
    if (!slot_sha(!me, o.newLen, h) || memcmp(h, o.file + 76, 32)) { otaBad(UPW_BROKEN); return; }
    o.stage = 0; o.u.build = UPB_READY; return;
  }
  }
}
static up_view_t otaView(uint32_t now) {
  const int i = ota->u.peer < P.npeer ? ota->u.peer : 0;
  const peer_t &q = P.peer[i];
  return up_view_t{now, linkUp && radioUp && q.has_sess && q.reached, A.slow, cfg.slow, P.maxlen, q.heard_ms, q.snr2_rx};
}
static int otaAct(int peer, const uint8_t *msg, int len, uint32_t now, uint8_t *ans) {
  ans[0] = ANS_REFUSED; ans[1] = UPW_NO_ROOM;
  if (!ota) return 2;
  ans[1] = UPW_BUSY;
  if (!ota->known) return 2;
  if (len > 1 && msg[1] == UPO_START && cfg.sw) for (int i = 0; i < cfg.nOut; i++) if (outDriven[i]) return 2;     // not while it's holding something on
  up_view_t v = otaView(now);
  v.clear = P.peer[peer].snr2_rx; v.heard_ms = P.peer[peer].heard_ms;
  return up_heard(&ota->u, peer, msg, len, &v, ans);
}
static void otaPoll(uint32_t now) {
  if (!ota) return;
  Ota &o = *ota; up_t &u = o.u;
  if (!o.known) {                       // once it has started properly, and the radio has nothing on: reading the whole firmware takes a moment
    if (now < 8000 || !radioIdle()) return;
    o.runLen = slot_len(slot_now());
    if (o.runLen && !slot_sha(slot_now(), o.runLen, o.run)) o.runLen = 0;
    o.trial = slot_trial(); o.known = true; otaRole();
    return;
  }
  if (u.tx != P.tx) otaRole();
  if (o.trial) {
    bool up = false;
    for (int i = 0; i < P.npeer; i++) up |= P.peer[i].has_sess && P.peer[i].reached;
    if (!up) o.locked = 0; else if (!o.locked) o.locked = now | 1;
    if (o.locked && (int32_t)(now - o.locked) > (int32_t)OTA_PROOF_MS) { if (radioIdle()) o.trial = !slot_judge(1); }
    else if (now > OTA_TRIAL_MS && (radioIdle() || now > OTA_TRIAL_MS + 60000)) { slot_judge(0); allOutputsOff(); boxKeep(); hw_restart(); o.trial = false; return; }
  }
  if (u.on_air && proto_free(&P) && !P.have_done) u.on_air = 0;           // the settings were changed while it was out
  up_view_t v = otaView(now);
  const int slow = up_slow(&u, &v);
  if (radioUp && slow != A.slow && radioIdle() && !u.on_air && (!P.busy || P.checking)) {
    P.busy = P.checking = 0;                                               // a check-in that was part way belongs to the other mode
    air_set_slow(&A, slow); v = otaView(now);
  }
  if (u.build == UPB_WANTED && radioIdle()) { otaBuild(); return; }
  if (u.go_ms && (int32_t)(now - u.go_ms) >= 0 && radioIdle()) {
    u.go_ms = 0;
    if (!slot_try()) { otaBad(UPW_BROKEN); return; }
    allOutputsOff(); boxKeep(); hw_restart(); return;
  }
  if (!u.tx || !proto_free(&P) || P.have_done || !linkUp || !radioUp || tooHot || inQn || tool.waiting || range.on || lt.on || trial.on || bye.on) return;
  uint8_t m[MAXLEN];
  const int n = up_next(&u, &v, m);
  if (n && proto_send(&P, u.peer, m, n, now)) up_sent(&u);
}
static void otaDone(const proto_done_t &dn, uint32_t now) {
  const int was = ota->u.state;
  const up_view_t v = otaView(now);
  up_done(&ota->u, &dn, &v);
  if (was == UP_START && ota->u.state == UP_BACK) proto_away(&P, ota->u.peer, now + 4000);       // that isn't a dropped lock
}
// {"cmd":"update"} says how it's going. do: "put" (at, data in hex) hands over the changes a piece at a time, "start" (size, node) sends them, "stop"
static void otaJson(jw_t *w, uint32_t now) {
  static const char *const ST[] = {"none", "signal test", "agreeing", "changing mode", "sending", "putting it together", "restarting", "waiting for it", "done", "failed"};
  static const char *const WHY[] = {"", "The signal is too weak for an update", "Fast mode doesn't get through well enough from here", "Only an RX can be updated over LoRat. Update a TX by USB",
    "This update is for another version", "It has this version already", "The update is too big", "That RX needs one full install by USB first", "The update didn't arrive whole, so it wasn't used", "It stopped answering",
    "That RX's firmware is too old for this", "The new version didn't work out, so the RX went back to the old one", "Stopped", "It's busy. Try again in a minute"};
  const up_t &u = ota->u;
  jw_str(w, "state", ST[u.state]); jw_str(w, "why", u.why >= 0 && u.why <= UPW_BUSY ? WHY[u.why] : "");
  jw_bool(w, "sending", P.tx); jw_uint(w, "size", u.size); jw_uint(w, "have", u.have); jw_bool(w, "fast", !A.slow);
  if (u.tx && u.state) {
    const int32_t eta = up_eta_s(&u, now);
    jw_int(w, "clear_x2", u.weakest); jw_int(w, "least_x2", u.min_clear); jw_int(w, "pieces", u.pieces); jw_int(w, "tries", u.tries); jw_int(w, "resumed", u.resumed);
    if (eta >= 0) jw_int(w, "eta_s", eta);
  }
  jw_int(w, "slot", slot_now()); jw_bool(w, "trial", ota->trial); jw_int(w, "building", u.build);
  if (ota->runLen) jw_hex(w, "running", ota->run, 32);
}
static const char *otaPut(const jdoc_t *d) {
  if (up_active(&ota->u)) return "An update is going already";
  const long at = json_int(d, json_get(d, 0, "at"), -1);
  const int t = json_get(d, 0, "data"), n = t >= 0 && d->t[t].type == J_STR ? d->t[t].end - d->t[t].start : 0;
  if (at < 0 || n < 2 || (n & 1) || at + n / 2 > (long)OTA_FILE ) return "put needs at, and data in hex";
  const char *h = d->s + d->t[t].start;
  for (int i = 0; i < n; i++) {                         // json_hex stops at 64 bytes
    const char c = h[i]; const int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
    if (v < 0) return "put needs at, and data in hex";
    uint8_t &b = ota->file[at + i / 2]; b = (uint8_t)(i & 1 ? b | v : v << 4);
  }
  return nullptr;
}
static const char *otaStart(const jdoc_t *d, uint32_t now) {
  if (!ota->known) return "The board is still starting. Try again in a moment";
  if (!P.tx) return "Only a TX can send an update";
  if (!linkUp || !radioUp) return "The radio isn't ready";
  const int peer = peerArg(d);
  if (peer < 0) return "That board isn't one of this board's peers";
  const long n = json_int(d, json_get(d, 0, "size"), 0);
  if (n < DELTA_HEAD || n > (long)OTA_FILE || !delta_room(ota->file, (uint32_t)n)) return "That isn't a LoRat update, or it isn't all here";
  uint8_t id[32]; shaOf(ota->file, (uint32_t)n, id);
  const int r = up_begin(&ota->u, peer, ota->file, (uint32_t)n, id, ota->file + 44, ota->file + 76, UP_CLEAR, now);
  return r == UPW_BUSY ? "An update is going already" : r ? "It couldn't start" : nullptr;
}
