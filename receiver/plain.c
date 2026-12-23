// SPDX-License-Identifier: AGPL-3.0-or-later
// Plain C versions of the parts in s3.S, for a PC. They round the same way as the S3's vector unit.
#include "rx.h"
static int16_t sat(int v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }
void v_fft512(int16_t (*x)[2], const int16_t (*w)[2]) {
  for (int half = 256, groups = 1; half; half >>= 1, groups <<= 1) {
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
  for (int i = 0; i < 256; i++) { to[i][0] = from[i][0] * times; to[i][1] = from[i][1] * times; to[i + 256][0] = to[i + 256][1] = 0; }
}
int v_dot16(const int16_t *x, const int16_t *taps) { int64_t v = 0; for (int i = 0; i < 16; i++) v += x[i] * taps[i]; return v >> 15; }
void v_add_rows(uint16_t *acc, const uint8_t *spots, const uint16_t *worth, int n) {
  for (; n; n--, acc -= 2 * LANES, spots++)
    for (int h = 0; h < 2; h++) for (int i = 0; i < LANES; i++) acc[h * LANES + i] += worth[h * (BINS + 16) + *spots + i];
}
