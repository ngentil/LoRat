// SPDX-License-Identifier: AGPL-3.0-or-later
// The board's console on a simulated board: settings, pins, safety rules, and the Ratcomms commands it can't do.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lorat_board.h"
#include "hw.h"

extern uint32_t fake_ms; extern int fake_restarts; extern char fake_out[]; extern int fake_out_n;
extern int fake_pin_mode[], fake_pin_level[], fake_pin_in[];
extern int fake_radio, fake_gain, fake_led[]; extern char fake_settings[]; extern int fake_settings_n;
static uint32_t json_work[(LORAT_WORK + LORAT_OTA) / 4];
static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n   last answer: %s\n", __LINE__, #c, fake_out); fails++; } } while (0)

static const char *cmd(const char *s) {
  fake_out_n = 0; fake_out[0] = 0;
  for (const char *p = s; *p; p++) lorat_serial_byte(*p);
  lorat_serial_byte('\n');
  return fake_out;
}
static int has(const char *s) { return strstr(fake_out, s) != 0; }

// Saving a setup with a peer in it: the board must not start sending while the app still has things to ask, or be held up for ever.
static uint8_t t_tab[SLOTS][PIPS * FIRST], t_next[PIPS * NEXT], t_lost[PIPS * LOSTN], t_tone[0x1000];
static uint16_t t_sum[FIRST], t_looks[LOOKSIZE];
static int sends_within(uint32_t ms) {          // ms until it wants to send, or -1
  air_t *a = lorat_air();
  for (uint32_t t = 0; t < ms; t += 10) { fake_ms += 10; if (air_poll(a, hw_raw(), 0)) return (int)t + 10; }
  return -1;
}
static void settle_test(void) {
  rx_mem_t m = {{0}, 0, 0, 0, 0, 0, 0};
  for (int t = 0; t < SLOTS; t++) m.tab[t] = t_tab[t];
  m.next = t_next; m.lost = t_lost; m.sum = t_sum; m.looks = t_looks; m.tone = t_tone;
  fake_radio = 1;
  lorat_init(&m, json_work);
  const char *rx = "{\"cmd\":\"config\",\"config\":{\"name\":\"rx\",\"role\":\"RX\",\"group\":\"0a0b0c0d\","
    "\"key\":\"00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\",\"lorat\":{\"peers\":[\"11111111\"],\"slow\":true}}}";
  cmd(rx);
  CHECK(has("\"ok\":true") && lorat_air());
  if (!lorat_air()) return;
  // the app's next line, in pieces, then two more questions: quiet all the way through
  const char *k = "{\"cmd\":\"keys\"}\n";
  CHECK(sends_within(70) < 0);
  for (const char *p = k; *p; p++) { lorat_serial_byte(*p); CHECK(sends_within(10) < 0); }
  CHECK(has("\"separate\":true"));
  CHECK(sends_within(1500) < 0);
  cmd("{\"cmd\":\"selftest\"}");
  CHECK(sends_within(1500) < 0);
  cmd("{\"cmd\":\"info\"}");
  int at = sends_within(20000);
  CHECK(at > 1900 && at < 17000);               // then it goes looking for its peer, after up to 14 s of its own (it has a clock, and it's in slow mode)
  // an app that never stops asking can't keep it quiet for ever
  cmd(rx);
  int sent = -1;
  for (int i = 0; i < 40 && sent < 0; i++) { cmd("{\"cmd\":\"info\"}"); sent = sends_within(1000); if (sent > 0) sent += i * 1000; }
  CHECK(sent > 14000 && sent < 32000);
  // nor can half a line
  cmd(rx);
  fake_ms += 1; lorat_serial_byte('{');
  CHECK(sends_within(20000) > 0);
  lorat_serial_byte('\n');
  fake_radio = 0;
}

// TX power and RX gain set by a peer: on trial until a ping is answered, and back again if none is within 300 seconds. Follows settle_test,
// so there's a radio and one peer.
static int saved(const char *s) { fake_settings[fake_settings_n] = 0; return strstr(fake_settings, s) != 0; }
static void loops(uint32_t ms) { for (uint32_t t = 0; t < ms; t += 100) { fake_ms += 100; lorat_loop(); } }
// What the light shows over two seconds: how many of the 200 looks had red, green and blue in them.
static int lit[3], dark;
static const char *light(void) {
  lit[0] = lit[1] = lit[2] = dark = 0;
  for (int i = 0; i < 200; i++) { fake_ms += 10; lorat_loop(); int on = 0; for (int c = 0; c < 3; c++) { lit[c] += fake_led[c] > 0; on |= fake_led[c]; } dark += !on; }
  return cmd("{\"cmd\":\"partners\"}");
}
static void light_test(void) {
  peer_t *q = &lorat_air()->p->peer[0];
  cmd("{\"cmd\":\"light\",\"quiet\":0}"); fake_ms += 5000;
  q->has_sess = q->reached = 1; q->drop_ms = 0; light();
  light(); CHECK(has("\"light\":\"locked\"") && lit[1] == 200 && !lit[0] && !lit[2]);     // steady green, nothing else
  lorat_air()->p->heard++; light(); CHECK(lit[0] > 5 && lit[0] < 25 && !dark);              // a white flash for a message
  q->reached = 0; q->drop_ms = 0; q->has_sess = 0; light(); CHECK(has("\"looking\"") && lit[2] == 100 && dark == 100);
  q->has_sess = 1; light(); CHECK(has("\"half\"") && lit[1] == 100 && lit[2] == 100);
  q->drop_ms = 5; light(); CHECK(has("\"dropped\"") && lit[0] > 80 && lit[0] < 120 && !lit[2]);
}
static void restart_test(void) {
  proto_t *p = lorat_air()->p; peer_t *q = &p->peer[0];
  uint8_t go[2] = {B_RESTART, 0}, scratch[2] = {B_RESTART, 1}, tell[2] = {B_RESTART, 2}, bad[2] = {B_RESTART, 9}, a[MAXLEN];
  loops(61000);
  p->busy = 0;
  int was = fake_restarts;
  // a peer asks: it answers with the countdown, shows it, and goes
  CHECK(p->act(p, 0, bad, 2, a) == 1 && a[0] == ANS_REFUSED);
  CHECK(p->act(p, 0, go, 1, a) == 1 && a[0] == ANS_REFUSED);
  CHECK(p->act(p, 0, go, 2, a) == 2 && a[0] == ANS_DONE && a[1] >= 4);
  loops(1000); CHECK(fake_restarts == was);
  cmd("{\"cmd\":\"partners\"}"); CHECK(has("\"restart_s\":") && has("\"light\":\"restarting\""));
  cmd("{\"cmd\":\"lorat\",\"do\":\"restart\",\"who\":\"me\"}"); CHECK(has("already"));
  loops(8000); CHECK(fake_restarts == was + 1);
  // from scratch: the frequency and the gain go, the power, key and peer stay
  cmd("{\"cmd\":\"set\",\"lorat\":{\"gain\":60}}");
  q->xtal_hz = 12345; q->has_xtal = q->has_sess = q->reached = 1; lorat_loop();
  CHECK(saved("12345") && saved("\"gain\":60"));
  // Writing to flash stops the board, so a new frequency isn't saved while an answer is waiting to go: it would go out late
  fake_ms += 601000; q->has_sess = q->reached = 1; q->trial_ms = 0;
  lorat_air()->tx_due = 1; q->xtal_hz = 23456; lorat_loop(); CHECK(!saved("23456"));
  lorat_air()->tx_due = 0; q->has_sess = q->reached = 1; lorat_loop(); CHECK(saved("23456"));
  q->xtal_hz = 12345; lorat_loop(); CHECK(!saved("12345"));                  // not again within 10 minutes, or it could be made to wear the flash out
  fake_ms += 601000; q->has_sess = q->reached = 0; lorat_loop(); CHECK(!saved("12345"));      // or from a peer that isn't in touch
  q->has_sess = q->reached = 1; q->trial_ms = 1; lorat_loop(); CHECK(!saved("12345"));         // or is only on trial
  q->xtal_hz = 12345; q->trial_ms = 0; q->has_sess = q->reached = 1; lorat_loop(); CHECK(saved("12345"));
  CHECK(p->act(p, 0, scratch, 2, a) == 2 && a[0] == ANS_DONE);
  for (int k = 0; k < 100 && fake_restarts == was + 1; k++) loops(100);      // a real board stops here, so look at once
  CHECK(fake_restarts == was + 2 && !saved("12345") && !saved("\"gain\":60") && saved("\"peers\"") && saved("\"key\""));
  // the peer says it's going: not a dropped lock, and it's called again at once
  q->has_xtal = 0; q->has_sess = q->reached = 1; q->away_ms = 0; p->busy = 0; loops(100);
  const uint32_t drops = q->drops;
  CHECK(p->act(p, 0, tell, 2, a) == 2 && a[0] == ANS_DONE);
  cmd("{\"cmd\":\"partners\"}"); CHECK(has("\"away_s\":-"));
  p->busy = 0; loops(30000);
  CHECK(q->away_ms);
  // on our own, with nobody to tell. Then both, which needs the other board
  q->has_sess = q->reached = 0; was = fake_restarts;
  cmd("{\"cmd\":\"lorat\",\"do\":\"restart\",\"who\":\"them\"}"); CHECK(has("who is"));
  cmd("{\"cmd\":\"lorat\",\"do\":\"restart\",\"who\":\"me\",\"scratch\":1}"); CHECK(has("\"restart_s\":"));
  loops(9000); CHECK(fake_restarts == was + 1);
  CHECK(q->drops == drops);
  q->away_ms = 0; p->busy = 0;
}
// Chat: written here and sent in parts; heard, joined up and read back. Then what's wrong with it.
static void chat_test(void) {
  proto_t *p = lorat_air()->p; peer_t *q = &p->peer[0];
  uint8_t a[MAXLEN];
  p->busy = 0; q->has_sess = q->reached = 0;
  CHECK(p->maxlen == 24);                                  // slow mode: 20 letters a part
  cmd("{\"cmd\":\"lorat\",\"do\":\"chat\",\"text\":\"twenty letters here, then \\\"more\\\" \u263a\"}");
  CHECK(has("\"wrote\":1") && has("\"state\":\"waiting\"") && has("then \\\"more\\\" \u263a\""));
  loops(3000);
  CHECK(!(p->busy && p->msg[0] == B_CHAT));                // not locked: it waits
  q->has_sess = q->reached = 1; q->heard_ms = fake_ms - 5000; p->busy = 0; loops(300);
  CHECK(p->busy && p->msg[0] == B_CHAT && p->len == 24 && p->msg[3] == 1 && !memcmp(p->msg + 4, "twenty letters here,", 20));
  p->done.result = R_ANSWERED; p->done.peer = 0; memcpy(p->done.msg, p->msg, 24); p->done.len = 24; p->done.ans[0] = ANS_DONE; p->done.ans_len = 1;
  p->have_done = 1; p->busy = 0; loops(100);
  cmd("{\"cmd\":\"lorat\",\"do\":\"chat\"}");
  CHECK(has("\"state\":\"sending\"") && has("\"part\":1,\"parts\":2"));
  loops(7200);
  CHECK(p->busy && p->msg[0] == B_CHAT && p->msg[3] == 0x11);
  memcpy(p->done.msg, p->msg, p->len); p->done.len = p->len; p->have_done = 1; p->busy = 0; loops(100);
  cmd("{\"cmd\":\"lorat\",\"do\":\"chat\"}");
  CHECK(has("\"state\":\"delivered\""));
  // two parts come in, each twice: kept once
  uint8_t one[8] = {B_CHAT, 9, 9, 0x01, 'h', 'e', 'l', 'l'}, two[6] = {B_CHAT, 9, 9, 0x11, 'o', '!'}, lone[5] = {B_CHAT, 9, 8, 0x12, 'x'};
  CHECK(p->act(p, 0, lone, 5, a) == 1 && a[0] == ANS_REFUSED);      // the middle of something we never had
  CHECK(p->act(p, 0, one, 4, a) == 1 && a[0] == ANS_REFUSED);       // nothing in it
  for (int i = 0; i < 2; i++) CHECK(p->act(p, 0, one, 8, a) == 1 && a[0] == ANS_DONE);
  for (int i = 0; i < 2; i++) CHECK(p->act(p, 0, two, 6, a) == 1 && a[0] == ANS_DONE);
  cmd("{\"cmd\":\"lorat\",\"do\":\"chat\",\"after\":1}");
  CHECK(has("\"last\":2") && has("\"seq\":2,\"state\":\"got\"") && has("\"hello!\"") && !has("twenty") && has("\"more\":false"));
  // a full board: the answer is cut to what fits, and says there's more. Too long, and too many at once, are refused
  char big[400]; int n = sprintf(big, "{\"cmd\":\"lorat\",\"do\":\"chat\",\"after\":99,\"text\":\"");
  memset(big + n, 'w', 281); strcpy(big + n + 281, "\"}");
  cmd(big); CHECK(has("1 to 140 letters"));
  q->has_sess = q->reached = 0;
  strcpy(big + n + 280, "\"}");
  for (int i = 0; i < 4; i++) { cmd(big); CHECK(has("\"wrote\":")); }
  cmd(big); CHECK(has("waiting already"));
  for (uint8_t i = 0; i < 30; i++) { uint8_t m[24] = {B_CHAT, 1, i, 0}; memset(m + 4, i % 2 ? 0 : 0x22, 20); CHECK(p->act(p, 0, m, 24, a) == 1 && a[0] == ANS_DONE); }
  cmd("{\"cmd\":\"lorat\",\"do\":\"chat\"}");
  CHECK(has("\"ok\":true") && has("\"more\":false") && has("\"seq\":3") && has("\"seq\":6"));   // the four still waiting were kept
  // whole messages, all of them long: cut to what fits, and it says there's more
  for (int k = 0; k < 14; k++) for (int i = 0; i < 14; i++) { uint8_t m[24] = {B_CHAT, 2, (uint8_t)k, (uint8_t)(i << 4 | 13)}; memset(m + 4, '"', 20); CHECK(p->act(p, 0, m, 24, a) == 1 && a[0] == ANS_DONE); }
  cmd("{\"cmd\":\"lorat\",\"do\":\"chat\"}");
  CHECK(has("\"ok\":true") && has("\"more\":true"));
  loops(601000);
  cmd("{\"cmd\":\"lorat\",\"do\":\"chat\"}"); CHECK(has("\"not delivered\"") && !has("\"waiting\""));
  cmd("{\"cmd\":\"lorat\",\"do\":\"chat\",\"clear\":true}"); CHECK(has("\"said\":[]"));
  p->busy = 0;
}
static void levels_test(void) {
  proto_t *p = lorat_air()->p;
  lorat_air()->tx_due = 0; p->busy = 0;                                       // settle_test left it about to call
  uint8_t ask[1] = {B_LEVELS}, up[3] = {B_LEVELS, 6, 0}, both[3] = {B_LEVELS, 2, 40}, far[3] = {B_LEVELS, 20, 0}, wild[3] = {B_LEVELS, 255, 90}, a[MAXLEN];
  cmd("{\"cmd\":\"set\",\"lorat\":{\"dbm\":2}}"); cmd("{\"cmd\":\"set\",\"lorat\":{\"dbm\":4,\"gain\":70}}");
  CHECK(has("\"dbm\":4") && has("\"gain\":70") && fake_gain == 70);
  CHECK(p->act(p, 0, ask, 1, a) == 5 && a[0] == ANS_DONE && a[1] == 4 && a[3] == 70 && a[4] == 0);
  CHECK(p->act(p, 0, far, 3, a) == 5 && a[0] == ANS_REFUSED && a[1] == 4);     // one step at a time
  CHECK(p->act(p, 0, wild, 3, a) == 5 && a[0] == ANS_REFUSED && a[3] == 70);
  // never proven: it's in use, not saved, and the old one comes back
  CHECK(p->act(p, 0, both, 3, a) == 5 && a[0] == ANS_DONE && a[1] == 2 && a[3] == 40 && a[4] == 1);
  CHECK(fake_gain == 70);                                                     // the answer goes out first
  CHECK(p->act(p, 0, up, 3, a) == 5 && a[0] == ANS_BUSY);
  loops(9000);
  CHECK(fake_gain == 40 && lorat_tx_dbm() == 2 && saved("\"gain\":70") && saved("\"dbm\":4"));
  cmd("{\"cmd\":\"partners\"}"); CHECK(has("\"trial_s\":"));
  loops(280000);
  CHECK(fake_gain == 40);
  loops(20000);
  CHECK(fake_gain == 70 && lorat_tx_dbm() == 4 && saved("\"gain\":70"));
  CHECK(p->act(p, 0, ask, 1, a) == 5 && a[4] == 2);
  // proven: kept and saved
  p->busy = 0;                                                                // the last trial's ping never went anywhere: there's no radio
  p->act(p, 0, both, 3, a); loops(9000);
  CHECK(fake_gain == 40);
  p->done.result = R_NO_ANSWER; p->done.peer = 0; p->have_done = 1; loops(100);
  CHECK(fake_gain == 40 && saved("\"gain\":70"));                             // one with no answer proves nothing, and doesn't end it
  p->done.result = R_ANSWERED; p->have_done = 1; loops(100);
  CHECK(saved("\"gain\":40") && saved("\"dbm\":2"));
  loops(310000);
  CHECK(fake_gain == 40 && lorat_tx_dbm() == 2);
  // automatic, set by a peer: on trial like the rest, and back to what it was if nothing gets through
  uint8_t aOn[4] = {B_LEVELS, 255, 0, 3}, aOff[4] = {B_LEVELS, 255, 0, 1}, aBad[4] = {B_LEVELS, 255, 0, 4};
  peer_t *z = &p->peer[0]; const int had = z->has_sess, hadr = z->reached; z->has_sess = z->reached = 1;
  CHECK(p->act(p, 0, aBad, 4, a) == 5 && a[0] == ANS_REFUSED);
  p->busy = 0; CHECK(p->act(p, 0, aOn, 4, a) == 5 && a[0] == ANS_DONE && a[4] == 1);
  CHECK(p->act(p, 0, aOff, 4, a) == 5 && a[0] == ANS_BUSY);
  loops(9000); CHECK(!saved("\"auto\":2"));
  p->done.result = R_ANSWERED; p->done.peer = 0; p->have_done = 1; p->busy = 0; loops(200);
  CHECK(saved("\"auto\":2") && p->act(p, 0, ask, 1, a) == 5 && a[4] == 3);
  p->busy = 0; CHECK(p->act(p, 0, aOff, 4, a) == 5 && a[0] == ANS_DONE && a[4] == 1);
  loops(9000); CHECK(p->act(p, 0, ask, 1, a) == 5 && a[4] == 1 && saved("\"auto\":2"));      // off, but not saved yet
  p->busy = 0; loops(310000);
  CHECK(p->act(p, 0, ask, 1, a) == 5 && a[4] == 3);                           // never proven: automatic again
  p->busy = 0; p->act(p, 0, aOff, 4, a); loops(9000);
  p->done.result = R_ANSWERED; p->have_done = 1; p->busy = 0; loops(200);
  CHECK(!saved("\"auto\":2") && fake_gain == 40 && lorat_tx_dbm() == 2 && p->act(p, 0, ask, 1, a) == 5 && a[4] == 0);
  z->has_sess = had; z->reached = hadr; p->busy = 0;
  cmd("{\"cmd\":\"lorat\",\"do\":\"levels\",\"auto\":3}"); CHECK(has("auto is 0 off"));
  cmd("{\"cmd\":\"lorat\",\"do\":\"levels\",\"auto\":0,\"gain\":40}"); CHECK(has("on its own"));
  // someone at the board ends a trial
  p->act(p, 0, up, 3, a);
  CHECK(a[0] == ANS_REFUSED);                                                 // 2 to 6 is two steps
  up[1] = 4; p->act(p, 0, up, 3, a); loops(9000);
  CHECK(lorat_tx_dbm() == 4 && fake_gain == 40);
  cmd("{\"cmd\":\"set\",\"lorat\":{\"gain\":60}}");
  CHECK(lorat_tx_dbm() == 2 && fake_gain == 60 && saved("\"dbm\":2"));
  // automatic: from readings to the radio, never over the user's power, and nothing saved but the setting itself
  cmd("{\"cmd\":\"set\",\"lorat\":{\"auto\":3}}"); CHECK(has("auto is 0 off"));
  cmd("{\"cmd\":\"set\",\"lorat\":{\"auto\":2,\"auto_set\":[1,2,3]}}"); CHECK(has("10 numbers"));
  cmd("{\"cmd\":\"set\",\"lorat\":{\"auto\":2}}"); CHECK(has("\"ok\":true") && saved("\"auto\":2"));
  peer_t *q = &p->peer[0];
  q->has_sess = q->reached = 1; loops(200);
  CHECK(p->measure && fake_gain == 60);
  for (int i = 0; i < 4; i++) { q->snr2_rx = 20; q->snr2_tx = 60; q->dbm_rx = -80; q->read_tries = 1; q->readings++; loops(200); }
  CHECK(fake_gain == 66 && saved("\"gain\":60"));                             // weak here: it tries more gain
  for (int i = 0; i < 4; i++) { q->readings++; loops(200); }
  CHECK(fake_gain == 60);                                                     // no better: back
  for (int i = 0; i < 20; i++) { q->snr2_rx = q->snr2_tx = 120; q->readings++; loops(200); }
  CHECK(lorat_tx_dbm() == 0 && saved("\"dbm\":2"));                           // plenty to spare: power down
  CHECK(p->act(p, 0, both, 3, a) == 5 && a[0] == ANS_REFUSED && a[1] == 0 && a[4] == 3);   // it sets its own
  q->reached = 0; loops(200);
  CHECK(lorat_tx_dbm() == 2);                                                 // lost: back to the user's power
  cmd("{\"cmd\":\"lorat\",\"do\":\"auto\"}"); CHECK(has("\"why\":\"gain back\"") && has("\"why\":\"lost\"") && has("\"why\":\"power down\""));
  cmd("{\"cmd\":\"set\",\"lorat\":{\"auto\":1,\"auto_set\":[30,90,8,-32,2,4,6,900,300,90]}}"); loops(200);
  CHECK(has("\"ok\":true") && fake_gain == 60 && saved("\"auto_set\":[30,90"));
  q->reached = 1; loops(200);
  for (int i = 0; i < 8; i++) { q->snr2_rx = 10; q->readings++; loops(200); }
  CHECK(fake_gain == 60 && lorat_tx_dbm() == 2);                              // watching: nothing changes
  cmd("{\"cmd\":\"lorat\",\"do\":\"auto\"}"); CHECK(has("\"why\":\"gain try\",\"dbm\":2,\"gain\":66"));
  cmd("{\"cmd\":\"set\",\"lorat\":{\"auto\":0,\"auto_set\":[]}}"); loops(200); CHECK(!p->measure && !saved("auto"));
  // asking for it from the console
  cmd("{\"cmd\":\"lorat\",\"do\":\"levels\",\"gain\":90}"); CHECK(has("RX gain is 20 to 76"));
  cmd("{\"cmd\":\"lorat\",\"do\":\"levels\",\"dbm\":21}"); CHECK(has("0 to 20"));
}

// Full reports: a board's own answer, asking for one from each peer in turn, what's kept, and firmware too old to know the question.
// The time of day: given over USB, passed on to a peer, taken from one, and the light dim at night
static int sum(void) { light(); int most = 0; for (int i = 0; i < 200; i++) { fake_ms += 10; lorat_loop(); const int v = fake_led[0] + fake_led[1] + fake_led[2]; if (v > most) most = v; } return most; }
static void clock_test(void) {
  proto_t *p = lorat_air()->p; peer_t *q = &p->peer[0]; uint8_t a[MAXLEN + 2];
  const uint32_t noon = 2546u * 86400u + 12 * 3600, late = noon + 9 * 3600, early = noon + 18 * 3600;    // noon, 9 pm, 6 am
  #define PUT(t) {B_CLOCK, (uint8_t)((t) >> 24), (uint8_t)((t) >> 16), (uint8_t)((t) >> 8), (uint8_t)(t)}
  const uint8_t n[5] = PUT(noon), l[5] = PUT(late), e[5] = PUT(early), bad[5] = {B_CLOCK, 0, 0, 0, 1};
  CHECK(p->act(p, 0, bad, 5, a) == 1 && a[0] == ANS_REFUSED);
  CHECK(p->act(p, 0, n, 4, a) == 0);
  const int unknown = sum();                                                // no time yet: never dim
  CHECK(p->act(p, 0, n, 5, a) == 1 && a[0] == ANS_DONE); const int day = sum();
  CHECK(p->act(p, 0, l, 5, a) == 1); const int dim = sum();
  CHECK(p->act(p, 0, e, 5, a) == 1); const int dawn = sum();
  CHECK(unknown == day && dim > 0 && dim * 4 < day && dawn == dim);         // dim, but never off
  cmd("{\"cmd\":\"light\",\"night_from\":0,\"night_to\":0}"); CHECK(has("\"ok\":true")); CHECK(sum() == day);      // the same: never dim
  cmd("{\"cmd\":\"light\",\"night_from\":1440}"); CHECK(has("\"ok\":false"));
  cmd("{\"cmd\":\"light\",\"night_from\":1200,\"night_to\":420}"); CHECK(has("\"ok\":true")); CHECK(sum() == dim);
  // passed on by a peer: this board doesn't pass it on again
  q->has_sess = q->reached = 1; q->lock_state = 2; q->lock_from_ms = fake_ms; q->lock_took_ms = 0; q->heard_ms = fake_ms; p->busy = 0;
  // given over USB while locked: the slots stay put, and the peer is told once, 30 s in
  const uint32_t at = p->clock_at; char c[60]; snprintf(c, sizeof c, "{\"cmd\":\"time\",\"local\":%u}", (unsigned)noon);
  cmd(c); CHECK(has("\"known\":true") && p->clock_at == at);
  int told = 0; for (int i = 0; i < 1200; i++) { fake_ms += 100; q->heard_ms = fake_ms; q->has_sess = q->reached = 1; lorat_loop(); if (p->busy && p->msg[0] == B_CLOCK) { told++; if (i < 290) told = 99; } p->busy = 0; }
  CHECK(told == 1);
  CHECK(p->act(p, 0, l, 5, a) == 1); CHECK(sum() >= 14);                    // a peer never moves a time given over USB
}
// The black box: rows go to flash, and a restart, or the power going half way through a page, loses only the newest
extern uint8_t fake_box[]; extern int fake_box_cut;
static int num_of(const char *key) { char k[24]; snprintf(k, sizeof k, "\"%s\":", key); const char *p = strstr(fake_out, k); return p ? atoi(p + strlen(k)) : -1; }
static int magics(int pages) { int n = 0; for (int i = 0; i < pages; i++) n += !memcmp(fake_box + i * 256, "BOX1", 4); return n; }
static void box_test(void) {
  uint32_t *work = json_work; rx_mem_t mem = {{0}, 0, 0, 0, 0, 0, 0};
  for (int t = 0; t < SLOTS; t++) mem.tab[t] = t_tab[t];
  mem.next = t_next; mem.lost = t_lost; mem.sum = t_sum; mem.looks = t_looks; mem.tone = t_tone;
  fake_radio = 1; lorat_init(&mem, work);
  cmd("{\"cmd\":\"config\",\"config\":{\"name\":\"rx\",\"role\":\"RX\",\"group\":\"0a0b0c0d\",\"key\":\"00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\",\"lorat\":{\"peers\":[\"11111111\"],\"slow\":true}}}");
  memset(fake_box, 0xFF, 4096 * 256);
  lorat_init(&mem, work); lorat_air()->tx_due = 0;
  cmd("{\"cmd\":\"box\"}"); CHECK(has("\"ok\":true") && num_of("next") == 0 && num_of("boot") == 1);
  lorat_air()->tx_due = 1; loops(80000); CHECK(magics(16) == 0);            // never while something is being sent
  lorat_air()->tx_due = 0; loops(200000);
  const int n = magics(64); CHECK(n >= 3 && n <= 4);
  cmd("{\"cmd\":\"box\",\"page\":0}"); CHECK(num_of("next") == n && has("\"data\":[\"424f5831"));
  // the power goes while a page is being written: it's skipped, and the next one goes after it
  fake_box_cut = 100; loops(75000); fake_box_cut = -1;
  lorat_init(&mem, work); cmd("{\"cmd\":\"box\"}"); CHECK(num_of("next") == n + 1 && num_of("boot") == 2 && num_of("seq") == n);
  // round the ring and past its end, restarting now and then: it always carries on from the newest
  int at = n + 1, seq = n;
  for (int i = 0; i < 4200; i++) {
    for (int k = 0; k < 14; k++) { fake_ms += 5000; lorat_loop(); }
    if (i % 700 == 699) { loops(200); cmd("{\"cmd\":\"box\"}"); at = num_of("next"); seq = num_of("seq"); lorat_init(&mem, work); cmd("{\"cmd\":\"box\"}"); CHECK(num_of("next") == at && num_of("seq") == seq); }
  }
  CHECK(seq > 4096 && magics(4096) >= 4080);
  loops(20000); const uint32_t was = num_of("seq"); cmd("{\"cmd\":\"reboot\"}"); lorat_init(&mem, work); cmd("{\"cmd\":\"box\"}"); CHECK((uint32_t)num_of("seq") > was);   // asked to restart: the last rows are kept
}
static void report_test(void) {
  proto_t *p = lorat_air()->p;
  uint8_t a[MAXLEN], q0[4] = {B_REPORT, 0, 60, 90}, q1[4] = {B_REPORT, 1, 60, 90}, q2[2] = {B_REPORT, 2}, q3[2] = {B_REPORT, 3};
  peer_t *z = &p->peer[0]; const int had = z->has_sess, hadr = z->reached;
  loops(200); p->act(p, 0, q0, 4, a);                                          // start afresh
  p->busy = 0; z->snr2_rx = 80; z->heard_ms = fake_ms; loops(200); z->snr2_rx = 50; z->heard_ms = fake_ms; loops(200); z->snr2_rx = 70; z->heard_ms = fake_ms; loops(200);
  CHECK(p->act(p, 0, q0, 4, a) == 24 && a[0] == ANS_DONE && a[1] == 0 && a[13] == 70 && a[14] == 50 && a[15] == 80 && z->snr2_tx == 90 && z->dbm_tx == -90);
  uint8_t pg0[24]; memcpy(pg0, a, 24);
  CHECK(p->act(p, 0, q0, 4, a) == 24 && a[14] == 70 && a[15] == 70);           // worst and best start again
  CHECK(p->act(p, 0, q1, 4, a) == 24 && a[1] == 1);
  uint8_t pg1[24]; memcpy(pg1, a, 24);
  CHECK(p->act(p, 0, q2, 2, a) == 24 && a[0] == ANS_DONE && a[1] == 2);
  uint8_t pg2[24]; memcpy(pg2, a, 24); pg2[2] = 61; pg2[3] = 60; pg2[4] = 70; pg2[5] = 9; pg2[6] = 2; pg2[7] = 0x5F; pg2[8] = 0x01;
  CHECK(p->act(p, 0, q3, 2, a) == 1 && a[0] == ANS_REFUSED && p->act(p, 0, q0, 1, a) == 1 && a[0] == ANS_REFUSED);
  cmd("{\"cmd\":\"set\",\"lorat\":{\"report_min\":3}}"); CHECK(has("5 to 1440"));
  cmd("{\"cmd\":\"lorat\",\"do\":\"reports\"}"); CHECK(has("\"every_min\":0") && has("\"kept\":0"));
  loops(1000000); CHECK(!(p->busy && p->msg[0] == B_REPORT));                   // off: it never asks
  cmd("{\"cmd\":\"set\",\"lorat\":{\"report_min\":15}}"); CHECK(has("\"ok\":true") && saved("\"report_min\":15"));
  p = lorat_air()->p; z = &p->peer[0];
  int rounds = 0;
  for (int k = 0; k < 100; k++) {                                             // more than it keeps
    int pages = 0;
    for (int t = 0; t < 10000 && pages < 3; t++) {
      z->has_sess = z->reached = 1; loops(100);
      if (!p->busy || p->msg[0] != B_REPORT) { p->busy = 0; continue; }
      CHECK(p->len == 4 && p->msg[1] == pages);
      p->done.result = R_ANSWERED; p->done.peer = 0; memcpy(p->done.msg, p->msg, 4); p->done.len = 4;
      memcpy(p->done.ans, pages == 2 ? pg2 : pages ? pg1 : pg0, 24); p->done.ans_len = 24; p->have_done = 1; p->busy = 0; pages++; loops(100);
    }
    rounds += pages == 3;
  }
  CHECK(rounds == 100);
  loops(300); p->busy = 0;
  cmd("{\"cmd\":\"lorat\",\"do\":\"reports\"}");
  CHECK(has("\"kept\":96") && has("\"asked\":300") && has("\"answered\":300") && has("\"noise_x2\":61") && has("\"noise_mins\":[[5,60],[0,4]]") && has("\"snr_min_x2\":50") && has("\"first_try\"") && has("\"next_s\""));
  cmd("{\"cmd\":\"lorat\",\"do\":\"reports\",\"day\":true}"); CHECK(has("\"day\":[[14") && has("]]}"));
  // old firmware says it doesn't know, and one that isn't locked isn't asked
  cmd("{\"cmd\":\"lorat\",\"do\":\"reports\",\"now\":true}"); CHECK(has("\"asking\":true"));
  p->busy = 0; z->has_sess = z->reached = 1; loops(100); CHECK(p->busy && p->msg[0] == B_REPORT);
  p->done.result = R_ANSWERED; p->done.peer = 0; memcpy(p->done.msg, p->msg, 4); p->done.ans[0] = ANS_UNKNOWN; p->done.ans_len = 1; p->have_done = 1; p->busy = 0; loops(100);
  cmd("{\"cmd\":\"lorat\",\"do\":\"reports\"}"); CHECK(has("\"old\":true") && has("\"kept\":96"));
  loops(200); z->has_sess = z->reached = 0; p->busy = 0;
  cmd("{\"cmd\":\"lorat\",\"do\":\"reports\",\"now\":true}"); loops(300);
  CHECK(!(p->busy && p->msg[0] == B_REPORT)); cmd("{\"cmd\":\"lorat\",\"do\":\"reports\"}"); CHECK(has("\"asking\":false"));
  cmd("{\"cmd\":\"set\",\"lorat\":{\"report_min\":0}}"); CHECK(!saved("report_min"));
  fake_radio = 1;
  // four RXs, every number as long as it gets: it still fits one line to the app
  cmd("{\"cmd\":\"config\",\"config\":{\"name\":\"tx\",\"role\":\"TX\",\"group\":\"0a0b0c0d\",\"key\":\"00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\","
      "\"lorat\":{\"peers\":[\"11111111\",\"22222222\",\"33333333\",\"44444444\"],\"slow\":true}}}"); CHECK(has("\"ok\":true"));
  p = lorat_air()->p; loops(100); cmd("{\"cmd\":\"lorat\",\"do\":\"reports\",\"now\":true}");
  int got = 0;
  for (int t = 0; t < 400 && got < 12; t++) {
    for (int i = 0; i < 4; i++) p->peer[i].has_sess = p->peer[i].reached = 1;
    loops(100); if (!p->busy || p->msg[0] != B_REPORT) { p->busy = 0; continue; }
    p->done.result = R_ANSWERED; p->done.peer = p->cur; memcpy(p->done.msg, p->msg, 4); memset(p->done.ans, 255, 24);
    p->done.ans[0] = ANS_DONE; p->done.ans[1] = p->msg[1]; p->done.ans[2] = 1; p->done.ans_len = 24; p->have_done = 1; p->busy = 0; got++;
  }
  loops(100); CHECK(got == 12);
  cmd("{\"cmd\":\"lorat\",\"do\":\"reports\"}"); printf("four boards' reports: %d bytes\n", (int)strlen(fake_out));
  CHECK(has("\"node\":\"44444444\"") && fake_out[strlen(fake_out) - 2] == '}' && strstr(strstr(fake_out, "44444444"), "\"would\":65535"));
  cmd("{\"cmd\":\"lorat\",\"do\":\"receiver\",\"filter\":32}");
  CHECK(has("\"ok\":true") && has("\"filter\":32") && has("\"filter_20mhz\":28"));
  cmd("{\"cmd\":\"lorat\",\"do\":\"receiver\"}");
  CHECK(has("\"filter\":32"));      // asking changes nothing
  fake_radio = 0;
  (void)had; (void)hadr;
}
// A firmware update over LoRat. The other board is update.c's own TX half, talking straight to this board's act(). OTA_OLD, OTA_NEW and OTA_CHANGES:
// two real firmwares and the changes between them (tools/delta.py); without them a small pair made up here is used.
#include "update.h"
extern uint8_t fake_slot[2][SLOT_BYTES]; extern uint32_t fake_len[2]; extern int fake_slots, fake_at, fake_trial, fake_next, fake_bad_flash;
static uint32_t rd_file(const char *f, uint8_t *to, uint32_t cap) { FILE *h = f ? fopen(f, "rb") : 0; if (!h) return 0; uint32_t n = (uint32_t)fread(to, 1, cap, h); fclose(h); return n; }
static uint8_t o_new[1 << 19], o_file[1 << 18]; static uint32_t o_newn, o_filen;
static void p4(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> 8 * i); }
static void made_up(void) {                              // 3000 bytes copied, 100 new: stored, not packed
  fake_len[0] = 5000; fake_slot[0][0] = 0xE9; for (int i = 1; i < 5000; i++) fake_slot[0][i] = (uint8_t)(i * 7 ^ i >> 5);
  uint8_t *f = o_file; memset(f, 0, 200); memcpy(f, "LRD1", 4);
  memcpy(o_new, fake_slot[0], 3000); for (int i = 0; i < 100; i++) o_new[3000 + i] = (uint8_t)(200 - i); o_newn = 3100;
  const uint8_t ctl[] = {0, 0xF0, 0x2E, 0, 0xC8, 1, 0, 0};           // 0 new, 3000 copied (2 x 3000 = 0x1770), hop 0; 100 new, 0 copied, hop 0
  const uint8_t *part[4] = {ctl, o_new + 3000, ctl, ctl}; const uint32_t len[4] = {sizeof ctl, 100, 0, 0};
  p4(f + 4, 5000); p4(f + 8, 3100); uint32_t at = 108;
  for (int k = 0; k < 4; k++) { p4(f + 12 + 4 * k, len[k]); p4(f + 28 + 4 * k, len[k] + 5); f[at++] = 1; f[at++] = (uint8_t)len[k]; f[at++] = (uint8_t)(len[k] >> 8); f[at++] = (uint8_t)~len[k]; f[at++] = (uint8_t)(~len[k] >> 8); memcpy(f + at, part[k], len[k]); at += len[k]; }
  o_filen = at;
  slot_sha(0, 5000, f + 44); memcpy(fake_slot[1], o_new, 3100); slot_sha(1, 3100, f + 76); memset(fake_slot[1], 0xFF, 5000);
}
static void rx_board(void) {
  rx_mem_t mem = {{0}, 0, 0, 0, 0, 0, 0};
  for (int t = 0; t < SLOTS; t++) mem.tab[t] = t_tab[t];
  mem.next = t_next; mem.lost = t_lost; mem.sum = t_sum; mem.looks = t_looks; mem.tone = t_tone;
  fake_ms = 1000; fake_radio = 1; lorat_init(&mem, json_work);
  peer_t *q = &lorat_air()->p->peer[0]; q->has_sess = q->reached = 1; q->lock_state = 2;
  for (int i = 0; i < 90; i++) { fake_ms += 100; q->has_sess = q->reached = 1; q->heard_ms = fake_ms; lorat_loop(); }
}
// Runs the TX's half against this board until it's over. spoil: this byte of the changes arrives wrong. Returns the TX's last state
static up_t T; static int went_fast;
static int run_update(int spoil, int most) {
  proto_t *p = lorat_air()->p; peer_t *q = &p->peer[0];
  const int was = fake_restarts;
  const uint8_t run[4] = {0}; uint8_t id[32], seen[256];
  { uint8_t *keep = fake_slot[1] + (1 << 20); memcpy(keep, o_file, o_filen); uint32_t h[8]; (void)h; memcpy(seen, fake_slot[1], 256); }
  // the SHA-256 of the changes, by the fake flash's own sum
  { static uint8_t save[1 << 18]; memcpy(save, fake_slot[1], o_filen); memcpy(fake_slot[1], o_file, o_filen); slot_sha(1, o_filen, id); memcpy(fake_slot[1], save, o_filen); }
  up_init(&T, 1, run, 0, 0); went_fast = 0;
  CHECK(!up_begin(&T, 0, o_file, o_filen, id, o_file + 44, o_file + 76, 60, fake_ms));
  up_view_t v = {fake_ms, 1, 1, 1, 24, fake_ms, 200};
  for (int i = 0; i < most && up_active(&T); i++) {
    v.now = fake_ms; v.heard_ms = fake_ms; v.slow = up_slow(&T, &v); v.maxlen = v.slow ? 24 : 64;
    proto_done_t d = {0};
    const int n = up_next(&T, &v, d.msg);
    if (n) {
      up_sent(&T); d.len = n;
      if (T.state == UP_SEND) went_fast |= !lorat_air()->slow;
      if (v.slow == lorat_air()->slow) {
        uint8_t m[MAXLEN]; memcpy(m, d.msg, MAXLEN);
        if ((m[1] & 128) && spoil >= 0) { const int at = (m[1] & 127) << 16 | m[2] << 8 | m[3]; if (spoil >= at && spoil < at + n - 5) m[5 + spoil - at] ^= 4; }
        q->heard_ms = fake_ms; q->snr2_rx = 200;
        d.result = R_ANSWERED; d.tries = 1; d.ans_len = p->act(p, 0, m, n, d.ans);
      } else { d.result = R_NO_ANSWER; d.tries = 5; }
      up_done(&T, &d, &v);
    }
    for (int k = 0; k < 5; k++) { fake_ms += 100; p->busy = 0; q->has_sess = q->reached = 1; if (v.slow != lorat_air()->slow) {} lorat_loop(); }
    if (fake_restarts != was && T.state == UP_BACK) break;
  }
  return T.state;
}
static void update_test(void) {
  const uint8_t ask[21] = {B_UPDATE, UPO_ASK, 0, 1, 0};
  uint8_t a[MAXLEN];
  // a board set up with one slot, as every board is now, says so
  fake_slots = 0; rx_board(); proto_t *p = lorat_air()->p;
  CHECK(p->act(p, 0, ask, 21, a) == 2 && a[0] == ANS_REFUSED && a[1] == UPW_NO_ROOM);
  cmd("{\"cmd\":\"update\",\"do\":\"start\",\"size\":500}"); CHECK(has("Only a TX"));
  fake_slots = 1; fake_at = fake_trial = fake_next = 0;
  uint32_t on = rd_file(getenv("OTA_OLD"), fake_slot[0], SLOT_BYTES);
  if (on) { fake_len[0] = on; o_newn = rd_file(getenv("OTA_NEW"), o_new, sizeof o_new); o_filen = rd_file(getenv("OTA_CHANGES"), o_file, sizeof o_file); } else made_up();
  rx_board(); p = lorat_air()->p;
  cmd("{\"cmd\":\"update\"}"); CHECK(has("\"slot\":0") && has("\"running\":\"") && has("\"state\":\"none\""));
  int was = fake_restarts;
  CHECK(run_update(-1, 40000) == UP_BACK && went_fast);
  loops(6000); CHECK(fake_restarts == was + 1 && fake_next == 1);
  CHECK(!memcmp(fake_slot[1], o_new, o_newn));               // what's in the other slot is the new firmware, byte for byte
  // the new one starts, on trial: it says it's the new one, and is kept once it's locked
  fake_at = 1; fake_len[1] = o_newn; fake_trial = 1; fake_next = 0; rx_board(); p = lorat_air()->p;
  uint8_t again[21] = {B_UPDATE, UPO_ASK, 0, 1, 0}; memcpy(again + 13, o_file + 44, 4); memcpy(again + 17, o_file + 76, 4);
  CHECK(p->act(p, 0, again, 21, a) == 2 && a[0] == ANS_REFUSED && a[1] == UPW_HAS_IT);
  for (int i = 0; i < 200; i++) { fake_ms += 100; p->peer[0].has_sess = p->peer[0].reached = 1; lorat_loop(); }
  CHECK(!fake_trial && !fake_next);
  // never locks: it goes back by itself after 10 minutes, and not before
  fake_trial = 1; rx_board(); p = lorat_air()->p; was = fake_restarts;
  for (int i = 0; i < 5700; i++) { fake_ms += 100; p->peer[0].has_sess = p->peer[0].reached = 0; lorat_loop(); }
  if (getenv("DBG")) printf("ms %u restarts %d was %d trial %d\n", fake_ms, fake_restarts, was, fake_trial);
  CHECK(fake_restarts == was && fake_trial);
  for (int i = 0; i < 400; i++) { fake_ms += 100; p->peer[0].has_sess = p->peer[0].reached = 0; lorat_loop(); }
  CHECK(fake_restarts > was && !fake_trial && fake_next == 1);
  // one wrong byte anywhere on the way, or in the flash: it isn't started
  for (int k = 0; k < 4; k++) {
    fake_at = fake_trial = fake_next = 0; rx_board(); was = fake_restarts; fake_bad_flash = k == 3 && o_newn > 8192;
    if (k == 3 && !fake_bad_flash) break;
    CHECK(run_update(k == 0 ? 50 : k == 1 ? (int)o_filen - 1 : k == 2 ? 130 : -1, 40000) == UP_FAILED && (T.why == UPW_BROKEN || T.why == UPW_OTHER_VERSION));
    loops(8000); CHECK(fake_restarts == was && !fake_next);
  }
  fake_bad_flash = 0;
  // it goes back to slow mode by itself if the TX disappears part way
  fake_at = fake_trial = fake_next = 0; rx_board(); p = lorat_air()->p; run_update(-1, 60); CHECK(!lorat_air()->slow || o_filen < 300);
  for (int i = 0; i < 1000; i++) { fake_ms += 100; lorat_loop(); } CHECK(lorat_air()->slow);
  // a TX: takes the changes over USB, and never over LoRat
  fake_at = 0; rx_board();
  cmd("{\"cmd\":\"config\",\"config\":{\"name\":\"tx\",\"role\":\"TX\",\"group\":\"0a0b0c0d\",\"key\":\"00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\",\"lorat\":{\"peers\":[\"11111111\"],\"slow\":true}}}");
  p = lorat_air()->p; loops(9000); p->busy = 0;
  memcpy(again + 13, o_file + 44, 4); again[17] = 1;
  CHECK(p->act(p, 0, again, 21, a) == 2 && a[0] == ANS_REFUSED && a[1] == UPW_NOT_RX);
  cmd("{\"cmd\":\"update\",\"do\":\"start\",\"size\":500}"); CHECK(has("isn't a LoRat update"));
  for (uint32_t at = 0; at < o_filen; at += 500) {
    static char l[1200]; int n = snprintf(l, sizeof l, "{\"cmd\":\"update\",\"do\":\"put\",\"at\":%u,\"data\":\"", at);
    for (uint32_t k = at; k < at + 500 && k < o_filen; k++) n += snprintf(l + n, sizeof l - n, "%02x", o_file[k]);
    snprintf(l + n, sizeof l - n, "\"}"); cmd(l); CHECK(has("\"ok\":true"));
  }
  char l[100]; snprintf(l, sizeof l, "{\"cmd\":\"update\",\"do\":\"start\",\"size\":%u}", o_filen);
  cmd(l); CHECK(has("signal test"));
  cmd(l); CHECK(has("going already"));
  cmd("{\"cmd\":\"lorat\",\"do\":\"ping\"}"); CHECK(has("An update is going"));
  p->busy = 0; p->peer[0].has_sess = p->peer[0].reached = 1; loops(200); CHECK(p->busy && p->msg[0] == B_UPDATE && p->len == 21);
  cmd("{\"cmd\":\"update\",\"do\":\"stop\"}"); CHECK(has("Stopped") && has("\"failed\""));
  fake_radio = 0; fake_slots = 0;
}

int main(void) {
  lorat_init(0, json_work);
  cmd("{\"cmd\":\"info\"}");
  CHECK(has("\"link\":\"lorat\"") && has("\"ok\":true"));
  CHECK(has("\"forbidden_pins\":\"19,20,26,27,28,29,30,31,32,33,34,35,36,37\""));
  CHECK(!has("\"key\""));
  // terminals never list a forbidden pin
  { const char *g = strstr(fake_out, "\"gpio\":["); const char *e = g ? strchr(g, ']') : 0;
    char arr[400] = ""; if (g && e) memcpy(arr, g, e - g);
    CHECK(g && !strstr(arr, ",19,") && !strstr(arr, ",20,") && !strstr(arr, ",26,") && !strstr(arr, ",37,") && strstr(arr, ",18,")); }
  cmd("not json");
  CHECK(has("\"ok\":false") && has("bad json"));
  // Ratcomms commands that can't work answer with a reason
  cmd("{\"cmd\":\"ble_keep\"}");
  CHECK(has("\"ok\":false") && has("Bluetooth"));
  cmd("{\"cmd\":\"rx_ota_begin\"}");
  CHECK(has("Plug the RX in"));
  cmd("{\"cmd\":\"ride_pair\"}");
  CHECK(has("vehicles"));
  cmd("{\"cmd\":\"nonsense\"}");
  CHECK(has("unknown command"));
  // forbidden pins refused
  cmd("{\"cmd\":\"config\",\"config\":{\"name\":\"rx one\",\"role\":\"RX\",\"outputs\":[{\"ch\":1,\"pin\":26}]}}");
  CHECK(has("\"ok\":false") && has("pin"));
  cmd("{\"cmd\":\"config\",\"config\":{\"name\":\"rx one\",\"role\":\"RX\",\"outputs\":[{\"ch\":1,\"pin\":19}]}}");
  CHECK(has("\"ok\":false"));
  // band refused
  cmd("{\"cmd\":\"config\",\"config\":{\"name\":\"rx one\",\"role\":\"RX\",\"lorat\":{\"khz\":2450000}}}");
  CHECK(has("2402 to 2449"));
  cmd("{\"cmd\":\"config\",\"config\":{\"name\":\"rx one\",\"role\":\"RX\",\"lorat\":{\"khz\":2440500}}}");
  CHECK(has("2440"));
  // vehicles and hold-to-run refused
  cmd("{\"cmd\":\"config\",\"config\":{\"name\":\"tx\",\"role\":\"TX\",\"inputs\":[{\"ch\":1,\"pin\":4,\"fast\":true}]}}");
  CHECK(has("hold-to-run"));
  // an RX listens to one TX
  cmd("{\"cmd\":\"config\",\"config\":{\"name\":\"rx\",\"role\":\"RX\",\"lorat\":{\"peers\":[\"11111111\",\"22222222\"]}}}");
  CHECK(has("one TX"));
  // a good RX setup
  const char *good = "{\"cmd\":\"config\",\"config\":{\"name\":\"Back pump\",\"role\":\"RX\",\"group\":\"0a0b0c0d\","
    "\"key\":\"00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\","
    "\"outputs\":[{\"ch\":1,\"pin\":5,\"active_low\":true,\"name\":\"Relay 1\"},{\"ch\":2,\"pin\":6}],"
    "\"map\":[{\"src\":\"11111111\",\"in\":1,\"out\":1,\"mode\":\"pulse\",\"ms\":1000,\"invert\":false}],"
    "\"lorat\":{\"peers\":[\"11111111\"],\"switch\":true}}}";
  cmd(good);
  CHECK(has("\"ok\":true"));
  // a new group never starts switching outputs
  cmd("{\"cmd\":\"info\"}");
  CHECK(has("\"switch\":false"));
  CHECK(!has("00112233"));          // the key never comes back
  CHECK(has("\"name\":\"Back pump\""));
  // outputs are at their off level: active low = high
  CHECK(fake_pin_mode[5] == 2 && fake_pin_level[5] == 1);
  CHECK(fake_pin_mode[6] == 2 && fake_pin_level[6] == 0);
  // a test output needs the switch on
  cmd("{\"cmd\":\"out\",\"ch\":1,\"on\":true}");
  CHECK(has("Let LoRat switch outputs"));
  CHECK(fake_pin_level[5] == 1);
  // turning switching on needs the hold page's flag
  cmd("{\"cmd\":\"set\",\"lorat\":{\"switch\":true}}");
  CHECK(has("hold-to-accept"));
  cmd("{\"cmd\":\"set\",\"lorat\":{\"switch\":true,\"untested_ok\":true}}");
  CHECK(has("\"ok\":true") && has("\"switch\":true"));
  // power goes up one step at a time, and never above 20
  cmd("{\"cmd\":\"set\",\"lorat\":{\"dbm\":10}}");
  CHECK(has("one step"));
  cmd("{\"cmd\":\"set\",\"lorat\":{\"dbm\":2}}");
  CHECK(has("\"dbm\":2"));
  // the settings come back after a power cut, with the key, and outputs start off
  fake_pin_level[5] = 0;
  lorat_init(0, json_work);
  CHECK(fake_pin_level[5] == 1);
  cmd("{\"cmd\":\"info\"}");
  CHECK(has("\"name\":\"Back pump\"") && has("\"switch\":true") && has("\"dbm\":2"));
  CHECK(strstr(fake_settings, "00112233") != 0);
  // the link tools say why they can't run on a board with no PSRAM
  cmd("{\"cmd\":\"lorat\",\"do\":\"ping\"}");
  CHECK(has("\"ok\":false") && has("PSRAM"));
  cmd("{\"cmd\":\"lorat\",\"do\":\"tone\"}");
  CHECK(has("\"ok\":false"));
  // boost: a step at a time, kept through a power cut, and never past 10
  cmd("{\"cmd\":\"set\",\"lorat\":{\"boost\":2}}");
  CHECK(has("\"ok\":false") && has("one boost step"));
  cmd("{\"cmd\":\"set\",\"lorat\":{\"boost\":1}}");
  CHECK(has("\"ok\":true") && has("\"boost\":1"));
  lorat_init(0, json_work);
  CHECK(lorat_tx_boost() == 1);
  cmd("{\"cmd\":\"set\",\"lorat\":{\"boost\":15}}");
  CHECK(has("\"ok\":false"));
  cmd("{\"cmd\":\"set\",\"lorat\":{\"boost\":0}}");
  CHECK(has("\"ok\":true") && lorat_tx_boost() == 0);
  cmd("{\"cmd\":\"lorat\",\"do\":\"strongest\"}");
  CHECK(has("\"ok\":false"));      // no radio on a simulated board
  // the receive filter and the gain stages, for tests
  cmd("{\"cmd\":\"lorat\",\"do\":\"receiver\",\"filter\":61}");
  CHECK(has("\"ok\":false"));
  cmd("{\"cmd\":\"lorat\",\"do\":\"receiver\",\"fine\":512}");
  CHECK(has("\"ok\":false"));
  cmd("{\"cmd\":\"lorat\",\"do\":\"receiver\",\"filter\":32}");
  CHECK(has("\"ok\":false"));      // no radio here
  // slow mode, kept through a power cut
  cmd("{\"cmd\":\"set\",\"lorat\":{\"slow\":true}}");
  CHECK(has("\"ok\":true") && has("\"slow\":true"));
  lorat_init(0, json_work);
  cmd("{\"cmd\":\"set\",\"lorat\":{\"slow\":false}}");
  CHECK(has("\"slow\":false"));
  // how hard it listens
  cmd("{\"cmd\":\"set\",\"lorat\":{\"gain\":19}}");
  CHECK(has("\"ok\":false"));
  cmd("{\"cmd\":\"set\",\"lorat\":{\"gain\":70}}");
  CHECK(has("\"ok\":true") && has("\"gain\":70"));
  // the clock
  cmd("{\"cmd\":\"time\",\"local\":220000000}");
  CHECK(has("\"known\":true"));
  // wipe
  cmd("{\"cmd\":\"reset\"}");
  CHECK(fake_restarts == 1);
  lorat_init(0, json_work);
  cmd("{\"cmd\":\"info\"}");
  CHECK(!has("Back pump"));
  // a TX is set up before its RXs, so the app tells it about them later (LinkCheck.tellPeers). Nothing else may change
  cmd("{\"cmd\":\"config\",\"config\":{\"name\":\"Pump TX\",\"role\":\"TX\",\"group\":\"0a0b0c0d\","
    "\"key\":\"00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\","
    "\"inputs\":[{\"ch\":1,\"pin\":4,\"active_low\":true,\"pull\":\"up\",\"name\":\"Button\"}],\"lorat\":{\"peers\":[]}}}");
  CHECK(has("\"ok\":true"));
  cmd("{\"cmd\":\"set\",\"lorat\":{\"dbm\":2}}");
  cmd("{\"cmd\":\"partners\"}");
  CHECK(has("\"set_up\":false"));
  cmd("{\"cmd\":\"rules\",\"lorat\":{\"peers\":[\"11111111\",\"22222222\"]}}");
  CHECK(has("\"ok\":true"));
  lorat_init(0, json_work);                 // and it's kept through a power cut
  cmd("{\"cmd\":\"info\"}");
  CHECK(has("\"peers\":[\"11111111\",\"22222222\"]") && has("\"name\":\"Button\"") && has("\"name\":\"Pump TX\"") && has("\"has_key\":true") && has("\"dbm\":2"));
  CHECK(strstr(fake_settings, "00112233445566778899aabbccddeeff") != 0);
  cmd("{\"cmd\":\"rules\",\"lorat\":{\"peers\":[\"1\"]}}");
  CHECK(has("\"ok\":false"));
  cmd("{\"cmd\":\"info\"}");
  CHECK(has("\"peers\":[\"11111111\",\"22222222\"]"));
  // saving the setup again keeps what's known about a peer's crystal; a new peer has none
  cmd("{\"cmd\":\"rules\",\"lorat\":{\"peers\":[\"11111111\",\"22222222\"],\"xtal\":[null,-16479]}}");
  cmd("{\"cmd\":\"config\",\"config\":{\"name\":\"Pump TX\",\"role\":\"TX\",\"lorat\":{\"peers\":[\"22222222\",\"33333333\"]}}}");
  CHECK(has("\"ok\":true") && strstr(fake_settings, "\"xtal\":[-16479,null]"));
  // the live input test: a pin that isn't set up yet
  #define PEEK4 "{\"cmd\":\"peek\",\"pin\":7,\"pull\":\"up\",\"deb\":30,\"nc\":false,\"show\":{\"type\":\"pul\",\"ms\":1000,\"rate\":0,\"col\":0}}"
  fake_pin_in[7] = 1; fake_ms += 1000;
  cmd(PEEK4);
  CHECK(has("\"ok\":true") && has("\"high\":true") && has("\"changes\":0") && has("\"lit\":false") && fake_pin_mode[7] == 1);
  fake_ms += 20; lorat_loop();
  fake_pin_in[7] = 0; fake_ms += 5; lorat_loop();
  fake_pin_in[7] = 1; fake_ms += 60; lorat_loop();      // a tap that's over before the next question
  cmd(PEEK4);
  CHECK(has("\"high\":true") && has("\"changes\":2") && has("\"lit\":true"));
  fake_ms += 1100; lorat_loop();
  cmd(PEEK4);
  CHECK(has("\"lit\":false"));                          // its second is up
  // several at once, one of them this board's own input, and it's put back afterwards
  fake_pin_in[4] = 0;
  cmd("{\"cmd\":\"peek\",\"pins\":[4,7],\"pull\":[\"up\",\"down\"],\"deb\":[30,30],\"nc\":[false,true],\"show\":[{\"type\":\"lat\"},{\"type\":\"mom\"}]}");
  CHECK(has("\"pin\":4,\"on\":true") && has("\"pin\":7,\"on\":false"));
  cmd("{\"cmd\":\"peek\",\"pin\":-1}");
  CHECK(has("\"ok\":true"));
  cmd("{\"cmd\":\"peek\",\"pin\":26}");
  CHECK(has("\"ok\":false") && has("can't be used"));
  cmd("{\"cmd\":\"peek\",\"pin\":48}");
  CHECK(has("\"ok\":false") && has("light"));
  // never on an output: that would let go of the relay
  cmd(good);
  cmd("{\"cmd\":\"peek\",\"pin\":5}");
  CHECK(has("\"ok\":false") && has("an output") && fake_pin_mode[5] == 2);
  // a pin being watched, then saved as an output: it stays an output
  cmd(PEEK4);
  cmd("{\"cmd\":\"config\",\"config\":{\"name\":\"rx\",\"role\":\"RX\",\"outputs\":[{\"ch\":1,\"pin\":7}]}}");
  CHECK(has("\"ok\":true"));
  fake_ms += 4000; lorat_loop();
  CHECK(fake_pin_mode[7] == 2);
  settle_test();
  levels_test();
  light_test();
  clock_test();
  restart_test();
  chat_test();
  report_test();
  box_test(); update_test();
  if (!fails) printf("console tests passed\n");
  return fails != 0;
}
