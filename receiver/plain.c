// SPDX-License-Identifier: AGPL-3.0-or-later
// Plain C versions of the parts in s3.S, for a PC. They round the same way as the S3's vector unit.
#include "rx.h"
static int16_t sat(int v) { return v > 32767 ? 32767 : v < -32767 ? -32767 : v; }   // as the vector unit does
void v_fft512(int16_t (*x)[2], const int16_t (*w)[2]) {
  for (int half = 128, groups = 2; half; half >>= 1, groups <<= 1) {
    int16_t (*a)[2] = x;
    for (int j = 0; j < groups; j++, a += half) for (int i = 0; i < half; i++, a++) {
      int16_t *m = a[half];
      int c = w[j][0], s = w[j][1], p = a[0][0] * 32767 >> 16, q = a[0][1] * 32767 >> 16;
      int64_t re = (int64_t)c * m[0] + s * m[1], im = (int64_t)c * m[1] - s * m[0];
      int u = re >> 16, v = im >> 16;
      m[0] = sat(p - u); m[1] = sat(q - v); a[0][0] = sat(p + u); a[0][1] = sat(q + v);
    }
  }
}
void v_window(int16_t (*to)[2], const int16_t (*from)[2], int times) {
  for (int i = 0; i < 256; i++) for (int k = 0; k < 2; k++) to[i][k] = to[i + 256][k] = from[i][k] * times >> 1;
}
static int dot16(const int16_t *x, const int16_t *taps) { int64_t v = 0; for (int i = 0; i < 16; i++) v += x[i] * taps[i]; return v >> 15; }
void v_resample(int16_t (*out)[2], int16_t *x, const int16_t (*in)[2], const int16_t *taps, const uint8_t *at) {
  for (int i = 0; i < 32; i++) { x[16 + i] = in[i][0]; x[72 + i] = in[i][1]; }
  for (int f = 0; f < 15; f++) for (int k = 0; k < 2; k++) out[f][k] = dot16(x + 56 * k + at[f] / 2, taps + 16 * f);
}
int v_take(int16_t (*to)[2], const int16_t (*from)[2]) {
  int top = 1;
  for (int i = 0; i < 64; i++) for (int k = 0; k < 2; k++) {
    int v = to[i][k] = to[i + SAMP][k] = from[i][k];
    if (v > top) top = v;
    if (-v > top) top = -v;
  }
  return top;
}
int v_sum_rows(int16_t *total, const uint8_t *row, const uint8_t *spots, int n, const uint8_t *base, const uint8_t *end, int mark) {
  int over = 0;
  for (; n; n--, spots++) {
    for (int h = 0; h < 2; h++) for (int i = 0; i < LANES; i++) total[h * LANES + i] += row[h * BINS + *spots + i];
    row += 2 * BINS;
    if (row == end) row = base;
  }
  for (int i = 0; i < SHIFTS; i++) over |= total[i] > mark;
  return over;
}
void v_levels(int16_t *db, const uint16_t *at, const int16_t (*x)[2], int n) {
  for (int i = 0; i < n; i++) {
    const int16_t *o = x[at[i] / 4];
    union { float f; uint32_t u; } p = {.f = (float)(o[0] * o[0] + o[1] * o[1])};
    db[i] = p.u >> 19;                                 // a float's top bits are its power of two, then 1/16ths of the way to the next
  }
}
void v_against(uint8_t *l, int16_t *usual, const int16_t *db, int n, int less) {
  for (int i = 0; i < n; i++) {
    int d = sat(sat(db[i] - less) - (usual[i] >> 4));
    usual[i] = sat(usual[i] + (d > 0) - (d < 0));      // creeps towards the middle value
    l[i] = d < -127 ? 1 : d > 127 ? 255 : d + 128;
  }
}
void v_rank(uint8_t *worth, const uint8_t *l, int n, const uint8_t *score) {
  uint8_t many[256] = {0};
  for (int i = 0; i < n; i++) many[l[i]]++;
  for (int k = 255; k >= 0; k--) { score += many[k]; many[k] = *score; }
  for (int i = 0; i < n; i++) worth[i] = many[l[i]];
}
void v_early(uint16_t *score, const uint8_t *s, const uint8_t (*points)[SPOTS], int n) {
  for (; n; n--, s += PIPS) { int v = 0; for (int i = 0; i < EARLY; i++) v += points[i][s[i]]; *score++ = v; }
}
int v_late(const uint8_t *s, const uint8_t (*points)[SPOTS]) { int v = 0; for (int i = EARLY; i < PIPS; i++) v += points[i][s[i]]; return v; }
