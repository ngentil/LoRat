#include "delta.h"
#include <string.h>
static uint32_t u32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
typedef struct { const uint8_t *p, *end; int bad; } in_t;
static uint32_t num(in_t *s) {                    // 7 bits a byte, the smallest first
  uint32_t x = 0;
  for (int k = 0; k < 35; k += 7) {
    if (s->p >= s->end) break;
    const uint8_t c = *s->p++;
    if (k == 28 && c > 15) break;
    x |= (uint32_t)(c & 127) << k;
    if (c < 128) return x;
  }
  s->bad = 1; return 0;
}
static int32_t sgn(uint32_t x) { return x & 1 ? -(int32_t)(x >> 1) - 1 : (int32_t)(x >> 1); }
uint32_t delta_room(const uint8_t *p, uint32_t n) {
  if (n < DELTA_HEAD || memcmp(p, "LRD1", 4)) return 0;
  uint64_t all = 0, packed = DELTA_HEAD;
  for (int k = 0; k < 4; k++) { all += u32(p + 12 + 4 * k); packed += u32(p + 28 + 4 * k); }
  return packed != n || all > 0x400000 ? 0 : (uint32_t)all + 1;
}
int delta_apply(const uint8_t *old, uint32_t oldn, const uint8_t *p, uint32_t n, uint8_t *out, uint32_t outroom, uint32_t *outn,
                uint8_t *work, uint32_t workroom, delta_unpack_t unpack) {
  const uint32_t need = delta_room(p, n), want = need ? u32(p + 8) : 0;
  if (!need) return DELTA_NOT_ONE;
  if (u32(p + 4) != oldn) return DELTA_OTHER_VERSION;
  if (need > workroom || want > outroom) return DELTA_TOO_BIG;
  in_t s[4]; const uint8_t *from = p + DELTA_HEAD;
  for (int k = 0; k < 4; k++) {
    const uint32_t len = u32(p + 12 + 4 * k), packed = u32(p + 28 + 4 * k);
    if (unpack(work, len, from, packed) != (int32_t)len) return DELTA_BROKEN;
    s[k] = (in_t){ work, work + len, 0 }; work += len; from += packed;
  }
  uint32_t at = 0; int64_t exp = 0;
  uint32_t gap = s[2].p < s[2].end ? num(&s[2]) : UINT32_MAX;       // how many bytes until the next changed one
  while (at < want) {
    const int32_t lit = sgn(num(&s[0])), len = sgn(num(&s[0])), hop = sgn(num(&s[0]));
    if (s[0].bad || lit < 0 || len < 0 || !(lit | len) || (uint32_t)lit > want - at || lit > s[1].end - s[1].p) return DELTA_BROKEN;
    memcpy(out + at, s[1].p, (size_t)lit); at += (uint32_t)lit; s[1].p += lit;
    if (!len) continue;
    const int64_t j = exp + hop;
    if ((uint32_t)len > want - at || j < 0 || j + len > oldn) return DELTA_BROKEN;
    memcpy(out + at, old + j, (size_t)len);
    uint32_t done = 0;
    while (gap != UINT32_MAX && gap < (uint32_t)len - done) {
      done += gap;
      if (s[3].p >= s[3].end) return DELTA_BROKEN;
      out[at + done++] += *s[3].p++;
      gap = s[2].p < s[2].end ? num(&s[2]) : UINT32_MAX;
      if (s[2].bad) return DELTA_BROKEN;
    }
    if (gap != UINT32_MAX) gap -= (uint32_t)len - done;
    at += (uint32_t)len; exp = j + len;
  }
  for (int k = 0; k < 4; k++) if (s[k].p != s[k].end) return DELTA_BROKEN;      // nothing may be left over
  *outn = at; return DELTA_OK;
}
