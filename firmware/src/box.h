// The black box: what this board saw, kept in flash through restarts and flat batteries, for a walk nobody could watch.
// A row every 5 s, 14 rows to a page, a page every 70 s, in a ring of 1 MB: about 90 hours. It holds no messages, names or keys.
// Read it over USB with {"cmd":"box","page":0}, or tools/blackbox.py, which turns it into a table.
#pragma once
#include <stdint.h>
#include <string.h>
#include "hw.h"

#define BOX_ROW_MS 5000u
#define BOX_ROWS 14
#define BOX_MAGIC 0x31584F42u      // "BOX1"
struct BoxRow {                    // 16 bytes. Counts are since the row before, 255 at most
  uint32_t up_s;                   // seconds since power-up
  int8_t temp_c; uint8_t snr2;     // chip temperature, and how clearly the peer was last heard: SNR in half dB
  int16_t gap_2hz;                 // the peer's frequency against ours, in 2 Hz steps
  int8_t tuned;                    // where the receiver is tuned, in spots
  uint8_t flags;                   // 1 has a session, 2 reached both ways, 4 gap known, 8 has a clock, 16 too hot, 32 slow mode, 64 and 128 which peer
  uint8_t sent, read, missed;      // everything sent, answers read, answers that didn't come
  uint8_t heard, drops, gain;      // messages heard, locks lost since power-up, RX gain
};
struct BoxPage {                   // 256 bytes: one page of flash
  uint32_t magic, seq, crc;        // crc: of the whole page with this at 0
  uint32_t local, up_ms;           // when it was written: seconds since 1 Jan 2020 local time (0 = not known), and since power-up
  uint16_t boot, fw; uint8_t n, format; uint16_t spare; uint32_t noise;    // noise: noise.h. 0 = not known
  BoxRow row[BOX_ROWS];
};
static_assert(sizeof(BoxRow) == 16 && sizeof(BoxPage) == 256, "the black box's layout");

struct Box {
  BoxPage p, t;                    // the page being filled, and one for reading
  int at;                          // where the next page goes
  bool on; uint32_t next, pages, fails;
};
static uint32_t boxCrc(BoxPage &p) {
  const uint32_t was = p.crc; p.crc = 0;
  uint32_t c = 0xFFFFFFFFu;
  const uint8_t *b = (const uint8_t *)&p;
  for (unsigned i = 0; i < sizeof p; i++) { c ^= b[i]; for (int k = 0; k < 8; k++) c = c & 1 ? (c >> 1) ^ 0xEDB88320u : c >> 1; }
  p.crc = was;
  return ~c;
}
static bool boxRead(Box &b, int page) {
  if (!hw_box_read((uint32_t)page * 256, &b.t, 256)) { b.t.magic = 0; return false; }
  return b.t.magic == BOX_MAGIC && b.t.n <= BOX_ROWS && b.t.crc == boxCrc(b.t);
}
static bool boxBlank(const Box &b) { const uint8_t *p = (const uint8_t *)&b.t; for (int i = 0; i < 256; i++) if (p[i] != 0xFF) return false; return true; }
// At power-up: find the newest page and carry on after it. A page cut short by the power going is skipped.
static void boxStart(Box &b, uint32_t now) {
  memset(&b, 0, sizeof b);
  int best = -1; uint32_t seq = 0; uint16_t boot = 0;
  for (int s = 0; s < BOX_PAGES; s += 16)
    if (boxRead(b, s) && (best < 0 || (int32_t)(b.t.seq - seq) > 0)) { best = s; seq = b.t.seq; boot = b.t.boot; }
  if (best >= 0) {
    int i = best + 1;
    for (; i % 16; i++) {
      if (boxRead(b, i)) { if ((int32_t)(b.t.seq - seq) > 0) { seq = b.t.seq; boot = b.t.boot; } }
      else if (boxBlank(b)) break;
    }
    b.at = i % BOX_PAGES; b.p.seq = seq + 1;
  }
  b.p.magic = BOX_MAGIC; b.p.format = 1; b.p.boot = (uint16_t)(boot + 1);
  b.next = now + BOX_ROW_MS; b.on = true;
}
static bool boxFull(const Box &b) { return b.p.n >= BOX_ROWS; }
static void boxAdd(Box &b, const BoxRow &r) { if (!boxFull(b)) b.p.row[b.p.n++] = r; }
// Only when nothing is being sent or read: every 16th page stops the board for tens of ms, to clear 4 KB.
static void boxWrite(Box &b, uint32_t now, uint32_t local, uint16_t fw, uint32_t noise) {
  if (!b.p.n) return;
  b.p.noise = noise;
  b.p.up_ms = now; b.p.local = local; b.p.fw = fw;
  b.p.crc = boxCrc(b.p);
  if (hw_box_write((uint32_t)b.at * 256, &b.p, 256, b.at % 16 == 0)) b.pages++;
  else if (++b.fails >= 10) b.on = false;      // flash that won't take it: stop trying
  b.at = (b.at + 1) % BOX_PAGES; b.p.seq++; b.p.n = 0;
  memset(b.p.row, 0xFF, sizeof b.p.row);
}
