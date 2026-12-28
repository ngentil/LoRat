// SPDX-License-Identifier: AGPL-3.0-or-later
// Plain C versions of the parts in s3.S, for a PC. They round the same way as the S3's vector unit.
#include "rx.h"
static int16_t sat(int v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }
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
  for (int i = 0; i < 256; i++) for (int c = 0; c < 2; c++) to[i][c] = to[i + 256][c] = (int16_t)(from[i][c] * times) * 32767 >> 16;
}
static int dot16(const int16_t *x, const int16_t *taps) { int64_t v = 0; for (int i = 0; i < 16; i++) v += x[i] * taps[i]; return v >> 15; }
void v_fir15(const int16_t (*x)[56], const int16_t (*taps)[16], int16_t (*out)[2]) {
  for (int f = 0; f < 15; f++) { int k = f * 32 / 15 + 1; out[f][0] = dot16(x[0] + k, taps[f]); out[f][1] = dot16(x[1] + k, taps[f]); }
}
void v_turn32(const int16_t (*in)[2], int turn, int16_t (*x)[56]) {
  for (int n = 0; n < 32; n++) {
    int I = in[n][0], Q = in[n][1], a, b;
    switch ((turn + n) & 3) {
    case 0: a = I; b = -Q; break;
    case 1: a = -Q; b = -I; break;
    case 2: a = -I; b = Q; break;
    default: a = Q; b = I; break;
    }
    x[0][16 + n] = sat(a); x[1][16 + n] = sat(b);
  }
}
int v_take(int16_t (*a)[2], int16_t (*b)[2], const int16_t (*x)[2]) {
  int top = 1;
  for (int i = 0; i < 64; i++) for (int c = 0; c < 2; c++) { int v = x[i][c]; a[i][c] = b[i][c] = v; v = sat(v < 0 ? -v : v); if (v > top) top = v; }
  return top;
}
void v_levels(const int16_t *db, int16_t *usual, uint8_t *loud) {
  for (int i = 0; i < BINS; i++) {
    int d = db[i] - (usual[i] >> 4);
    usual[i] += d > 0 ? 1 : d < 0 ? -1 : 0;            // creeps towards the middle value
    d += 128;
    if (d > LOUD_KNEE) d = LOUD_KNEE + ((d - LOUD_KNEE) >> 2);       // coarser when loud, so a strong tone never ties with the spots beside it
    loud[i] = d < 1 ? 1 : d > 255 ? 255 : d;
  }
}
void v_add_rows(uint16_t *acc, const uint8_t *spots, const uint16_t *worth, int n) {
  for (; n; n--, acc -= 2 * LANES, spots++)
    for (int h = 0; h < 2; h++) for (int i = 0; i < LANES; i++) acc[h * LANES + i] += worth[h * (BINS + 16) + *spots + i];
}
