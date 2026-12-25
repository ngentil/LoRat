// SPDX-License-Identifier: AGPL-3.0-or-later
// The board's console on a simulated board: settings, pins, safety rules, and the Ratcomms commands it can't do.
#include <stdio.h>
#include <string.h>
#include "lorat_board.h"
#include "hw.h"

extern uint32_t fake_ms; extern int fake_restarts; extern char fake_out[]; extern int fake_out_n;
extern int fake_pin_mode[], fake_pin_level[], fake_pin_in[];
extern int fake_radio; extern char fake_settings[]; extern int fake_settings_n;
static uint32_t json_work[LORAT_WORK / 4];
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
  // slow mode, kept through a power cut
  cmd("{\"cmd\":\"set\",\"lorat\":{\"slow\":true}}");
  CHECK(has("\"ok\":true") && has("\"slow\":true"));
  lorat_init(0, json_work);
  cmd("{\"cmd\":\"set\",\"lorat\":{\"slow\":false}}");
  CHECK(has("\"slow\":false"));
  // how hard it listens
  cmd("{\"cmd\":\"set\",\"lorat\":{\"gain\":20}}");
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
  if (!fails) printf("console tests passed\n");
  return fails != 0;
}
