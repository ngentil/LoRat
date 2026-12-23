// SPDX-License-Identifier: AGPL-3.0-or-later
// The heavy parts of the receiver on the ESP32-S3's vector unit. plain.c says what each one does, and must give the same answers.
  .text

  // void v_fft512(int16_t (*x)[2], const int16_t (*w)[2])
  .align 4
  .global v_fft512
  .type v_fft512, @function
v_fft512:
  entry a1, 48
  movi a4, 32767
  s16i a4, a1, 0
  mov a9, a1
  ee.vldbc.16.ip q6, a9, 0
  movi a4, 16
  wsr.sar a4
  movi a5, 2                  // groups. Stage 1 is done by v_window
  movi a6, 32                 // vectors in half a group
.Lstage:
  mov a7, a3
  mov a8, a2
  mov a12, a5
.Lgroup:
  ee.vldbc.32.ip q5, a7, 4
  slli a10, a6, 4
  add a9, a8, a10
  loopnez a6, .Lpairs
  ee.vld.128.ip q0, a9, 0
  ee.vld.128.ip q2, a8, 0
  ee.cmul.s16 q1, q5, q0, 2
  ee.vmul.s16 q2, q2, q6
  ee.cmul.s16 q1, q5, q0, 3
  ee.vsubs.s16 q3, q2, q1
  ee.vadds.s16 q4, q2, q1
  ee.vst.128.ip q3, a9, 16
  ee.vst.128.ip q4, a8, 16
.Lpairs:
  mov a8, a9
  addi a12, a12, -1
  bnez a12, .Lgroup
  slli a5, a5, 1
  srli a6, a6, 1
  bnez a6, .Lstage
  // two apart: a group is one vector
  mov a7, a3
  mov a8, a2
  movi a6, 64
  loopnez a6, .Ltwos
  ee.vld.l.64.ip q0, a8, 8
  ee.vldbc.32.ip q2, a7, 4
  ee.vld.l.64.ip q1, a8, 8
  ee.vldbc.32.ip q3, a7, 4
  ee.vld.h.64.ip q0, a8, 8
  ee.vunzip.32 q2, q3
  ee.vld.h.64.ip q1, a8, -24
  ee.vmul.s16 q0, q0, q6
  ee.cmul.s16 q4, q2, q1, 2
  ee.cmul.s16 q4, q2, q1, 3
  ee.vadds.s16 q2, q0, q4
  ee.vsubs.s16 q3, q0, q4
  ee.vst.l.64.ip q2, a8, 8
  ee.vst.l.64.ip q3, a8, 8
  ee.vst.h.64.ip q2, a8, 8
  ee.vst.h.64.ip q3, a8, 8
.Ltwos:
  // next to each other
  mov a7, a3
  mov a8, a2
  loopnez a6, .Lones
  ee.vld.128.ip q0, a8, 16
  ee.vld.128.ip q1, a8, -16
  ee.vld.128.ip q2, a7, 16
  ee.vunzip.32 q0, q1
  ee.cmul.s16 q3, q2, q1, 2
  ee.vmul.s16 q0, q0, q6
  ee.cmul.s16 q3, q2, q1, 3
  ee.vsubs.s16 q1, q0, q3
  ee.vadds.s16 q0, q0, q3
  ee.vzip.32 q0, q1
  ee.vst.128.ip q0, a8, 16
  ee.vst.128.ip q1, a8, 16
.Lones:
  retw

  // void v_window(int16_t (*to)[2], const int16_t (*from)[2], int times)
  .align 4
  .global v_window
  .type v_window, @function
v_window:
  entry a1, 48
  s16i a4, a1, 0
  mov a5, a1
  ee.vldbc.16.ip q1, a5, 0
  movi a5, 1
  wsr.sar a5
  movi a5, 64
  addmi a6, a2, 1024          // the second copy
  loopnez a5, .Lcopy
  ee.vld.128.ip q0, a3, 16
  ee.vmul.s16 q2, q0, q1
  ee.vst.128.ip q2, a2, 16
  ee.vst.128.ip q2, a6, 16
.Lcopy:
  retw

  // void v_resample(int16_t (*out)[2], int16_t *x, const int16_t (*in)[2], const int16_t *taps, const uint8_t *at)
  .macro DOT p, out             // 16 multiply-adds: samples at p, taps in q3 and q4
  ee.zero.accx
  ee.ld.128.usar.ip q0, \p, 16
  ee.vld.128.ip q1, \p, 16
  ee.src.q.qup q2, q0, q1
  ee.vld.128.ip q1, \p, 16
  ee.vmulas.s16.accx q2, q3
  ee.src.q.qup q2, q0, q1
  ee.vmulas.s16.accx q2, q4
  ee.srs.accx \p, a11, 0
  s16i \p, a2, \out
  .endm
  .align 4
  .global v_resample
  .type v_resample, @function
v_resample:
  entry a1, 32
  addi a8, a3, 32               // new I
  addmi a9, a3, 256
  addi a9, a9, -112             // new Q: x + 72, so 144 bytes on
  ee.ld.128.usar.ip q0, a4, 16
  movi a10, 4
  loopnez a10, .Lsplit
  ee.vld.128.ip q1, a4, 16
  ee.src.q.qup q2, q0, q1
  ee.vld.128.ip q1, a4, 16
  ee.src.q.qup q3, q0, q1
  ee.vunzip.16 q2, q3
  ee.vst.128.ip q2, a8, 16
  ee.vst.128.ip q3, a9, 16
.Lsplit:
  movi a11, 15
  movi a12, 112
  mov a10, a11
  loopnez a10, .Louts
  l8ui a8, a6, 0
  addi a6, a6, 1
  add a8, a8, a3
  add a9, a8, a12
  ee.vld.128.ip q3, a5, 16
  ee.vld.128.ip q4, a5, 16
  DOT a8, 0
  DOT a9, 2
  addi a2, a2, 4
.Louts:
  retw

  // int v_take(int16_t (*to)[2], const int16_t (*from)[2])
  .align 4
  .global v_take
  .type v_take, @function
v_take:
  entry a1, 64
  addmi a4, a2, 1024
  ee.zero.q q3                  // biggest
  ee.zero.q q4                  // smallest
  ee.ld.128.usar.ip q0, a3, 16
  movi a5, 16
  loopnez a5, .Ltake
  ee.vld.128.ip q1, a3, 16
  ee.src.q.qup q2, q0, q1
  ee.vst.128.ip q2, a2, 16
  ee.vst.128.ip q2, a4, 16
  ee.vmax.s16 q3, q3, q2
  ee.vmin.s16 q4, q4, q2
.Ltake:
  mov a5, a1
  ee.vst.128.ip q3, a5, 16
  ee.vst.128.ip q4, a5, -16
  movi a2, 1
  movi a6, 8
  loopnez a6, .Ltop
  l16si a7, a5, 0
  l16si a8, a5, 16
  max a2, a2, a7
  neg a8, a8
  max a2, a2, a8
  addi a5, a5, 2
.Ltop:
  retw

  // int v_sum_rows(int16_t *total, const uint8_t *row, const uint8_t *spots, int n, const uint8_t *base, const uint8_t *end, int mark)
  // Up to 4 rows are added in bytes (4 x 30 fits), then those go into the 16-bit totals.
  .macro ROW
  l8ui a10, a4, 0
  addi a4, a4, 1
  add a10, a3, a10            // the spot, at the lowest shift
  add a11, a10, a14           // and half way
  ee.ld.128.usar.ip q2, a10, 16
  ee.vld.128.ip q3, a10, 0
  ee.src.q q2, q2, q3
  ee.vadds.s8 q0, q0, q2
  ee.ld.128.usar.ip q2, a11, 16
  ee.vld.128.ip q3, a11, 0
  ee.src.q q2, q2, q3
  ee.vadds.s8 q1, q1, q2
  add a3, a3, a15
  sub a10, a3, a7
  moveqz a3, a6, a10          // off the end: back to the start
  .endm
  .macro WIDEN
  ee.zero.q q2
  ee.zero.q q3
  ee.vzip.8 q0, q2
  ee.vzip.8 q1, q3
  ee.vadds.s16 q4, q4, q0
  ee.vadds.s16 q5, q5, q2
  ee.vadds.s16 q6, q6, q1
  ee.vadds.s16 q7, q7, q3
  ee.zero.q q0
  ee.zero.q q1
  .endm
  .align 4
  .global v_sum_rows
  .type v_sum_rows, @function
v_sum_rows:
  entry a1, 48
  mov a12, a2
  ee.vld.128.ip q4, a12, 16
  ee.vld.128.ip q5, a12, 16
  ee.vld.128.ip q6, a12, 16
  ee.vld.128.ip q7, a12, 16
  ee.zero.q q0
  ee.zero.q q1
  movi a14, 144               // BINS
  movi a15, 288
  srli a13, a5, 2
  loopnez a13, .Lfours
  ROW
  ROW
  ROW
  ROW
  WIDEN
.Lfours:
  extui a13, a5, 0, 2
  loopnez a13, .Lrest
  ROW
.Lrest:
  WIDEN
  ee.vst.128.ip q4, a2, 16
  ee.vst.128.ip q5, a2, 16
  ee.vst.128.ip q6, a2, 16
  ee.vst.128.ip q7, a2, 16
  addi a13, a1, 48            // the 7th argument is on the stack
  ee.vldbc.16.ip q0, a13, 0
  ee.vcmp.gt.s16 q4, q4, q0
  ee.vcmp.gt.s16 q5, q5, q0
  ee.vcmp.gt.s16 q6, q6, q0
  ee.vcmp.gt.s16 q7, q7, q0
  ee.orq q4, q4, q5
  ee.orq q6, q6, q7
  ee.orq q4, q4, q6
  ee.movi.32.a q4, a2, 0
  ee.movi.32.a q4, a3, 1
  or a2, a2, a3
  ee.movi.32.a q4, a3, 2
  or a2, a2, a3
  ee.movi.32.a q4, a3, 3
  or a2, a2, a3
  retw

  // void v_levels(int16_t *db, const uint16_t *at, const int16_t (*x)[2], int n)
  .align 4
  .global v_levels
  .type v_levels, @function
v_levels:
  entry a1, 32
  srli a5, a5, 1
  loopnez a5, .Llevels
  l16ui a8, a3, 0
  l16ui a9, a3, 2
  add a8, a8, a4
  add a9, a9, a4
  l32i a8, a8, 0
  l32i a9, a9, 0
  mul.aa.ll a8, a8
  mula.aa.hh a8, a8
  rsr a8, acclo
  mul.aa.ll a9, a9
  mula.aa.hh a9, a9
  rsr a9, acclo
  float.s f0, a8, 0
  float.s f1, a9, 0
  rfr a8, f0
  rfr a9, f1
  srli a8, a8, 15
  srli a9, a9, 15
  srli a8, a8, 4
  srli a9, a9, 4
  s16i a8, a2, 0
  s16i a9, a2, 2
  addi a3, a3, 4
  addi a2, a2, 4
.Llevels:
  retw

  // void v_against(uint8_t *l, int16_t *usual, const int16_t *db, int n, int less)
  .macro AGAINST d
  ee.vld.128.ip \d, a4, 16
  ee.vld.128.ip q1, a3, 0
  ee.vsubs.s16 \d, \d, q6
  ee.vmul.s16 q2, q1, q7      // >> 4
  ee.vsubs.s16 \d, \d, q2
  ee.vcmp.gt.s16 q2, \d, q4   // -1 where true
  ee.vsubs.s16 q1, q1, q2
  ee.vcmp.lt.s16 q2, \d, q4
  ee.vadds.s16 q1, q1, q2
  ee.vst.128.ip q1, a3, 16
  ee.vadds.s16 \d, \d, q5     // stops at the top, then at the bottom. The low byte is then the answer + 128
  ee.vsubs.s16 \d, \d, q5
  ee.vsubs.s16 \d, \d, q5
  .endm
  .align 4
  .global v_against
  .type v_against, @function
v_against:
  entry a1, 48
  s16i a6, a1, 0
  movi a8, 1
  s16i a8, a1, 2
  movi a8, 32640
  s16i a8, a1, 4
  mov a9, a1
  ee.vldbc.16.ip q6, a9, 2
  ee.vldbc.16.ip q7, a9, 2
  ee.vldbc.16.ip q5, a9, 0
  ee.zero.q q4
  movi a8, 4
  wsr.sar a8
  srli a5, a5, 4
  loopnez a5, .Lagainst
  AGAINST q0
  AGAINST q3
  ee.vunzip.8 q0, q3
  ee.vst.128.ip q0, a2, 16
.Lagainst:
  retw

  // void v_rank(uint8_t *worth, const uint8_t *l, int n, const uint8_t *score)
  .section .bss
  .align 16
many:
  .space 256                  // always left at zero
  .text
  .literal_position
  .align 4
  .global v_rank
  .type v_rank, @function
v_rank:
  entry a1, 32
  movi a6, many
  movi a13, 0                 // loudest
  movi a14, 255               // quietest
  srli a7, a4, 1
  mov a15, a3
  loopnez a7, .Lcount
  l8ui a8, a15, 0
  l8ui a9, a15, 1
  add a10, a6, a8
  l8ui a11, a10, 0
  max a13, a13, a8
  min a14, a14, a8
  addi a11, a11, 1
  s8i a11, a10, 0
  add a10, a6, a9
  l8ui a11, a10, 0
  max a13, a13, a9
  min a14, a14, a9
  addi a11, a11, 1
  s8i a11, a10, 0
  addi a15, a15, 2
.Lcount:
  sub a8, a13, a14
  addi a8, a8, 1              // levels
  add a10, a6, a13
  loopnez a8, .Lplace
  l8ui a11, a10, 0
  add a5, a5, a11
  l8ui a11, a5, 0
  s8i a11, a10, 0
  addi a10, a10, -1
.Lplace:
  loopnez a7, .Lworth
  l8ui a8, a3, 0
  l8ui a9, a3, 1
  add a8, a8, a6
  add a9, a9, a6
  l8ui a8, a8, 0
  l8ui a9, a9, 0
  addi a3, a3, 2
  s8i a8, a2, 0
  s8i a9, a2, 1
  addi a2, a2, 2
.Lworth:
  ee.zero.q q0
  add a10, a6, a14            // back to zero, 16 at a time
  srli a10, a10, 4
  slli a10, a10, 4
  add a11, a6, a13
  sub a11, a11, a10
  srli a11, a11, 4
  addi a11, a11, 1
  loopnez a11, .Lclear
  ee.vst.128.ip q0, a10, 16
.Lclear:
  retw

  // void v_early(uint16_t *score, const uint8_t *spots, const uint8_t (*points)[SPOTS], int n)
  .align 4
  .global v_early
  .type v_early, @function
v_early:
  entry a1, 32
  loopnez a5, .Learly
  mov a7, a4
  movi a6, 0
  l8ui a8, a3, 0
  l8ui a9, a3, 1
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a3, 2
  l8ui a9, a3, 3
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a3, 4
  l8ui a9, a3, 5
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a3, 6
  l8ui a9, a3, 7
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a3, 8
  l8ui a9, a3, 9
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a3, 10
  l8ui a9, a3, 11
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a3, 12
  l8ui a9, a3, 13
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a3, 14
  l8ui a9, a3, 15
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a3, 16
  l8ui a9, a3, 17
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a3, 18
  l8ui a9, a3, 19
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  s16i a6, a2, 0
  addi a2, a2, 2
  addi a3, a3, 64
.Learly:
  retw

  // int v_late(const uint8_t *spots, const uint8_t (*points)[SPOTS])
  .align 4
  .global v_late
  .type v_late, @function
v_late:
  entry a1, 32
  movi a6, 2560               // EARLY rows on
  add a7, a3, a6
  movi a6, 0
  l8ui a8, a2, 20
  l8ui a9, a2, 21
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a2, 22
  l8ui a9, a2, 23
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a2, 24
  l8ui a9, a2, 25
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a2, 26
  l8ui a9, a2, 27
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a2, 28
  l8ui a9, a2, 29
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a2, 30
  l8ui a9, a2, 31
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a2, 32
  l8ui a9, a2, 33
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a2, 34
  l8ui a9, a2, 35
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a2, 36
  l8ui a9, a2, 37
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a2, 38
  l8ui a9, a2, 39
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a2, 40
  l8ui a9, a2, 41
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a2, 42
  l8ui a9, a2, 43
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a2, 44
  l8ui a9, a2, 45
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a2, 46
  l8ui a9, a2, 47
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a2, 48
  l8ui a9, a2, 49
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a2, 50
  l8ui a9, a2, 51
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a2, 52
  l8ui a9, a2, 53
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a2, 54
  l8ui a9, a2, 55
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a2, 56
  l8ui a9, a2, 57
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a2, 58
  l8ui a9, a2, 59
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a2, 60
  l8ui a9, a2, 61
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  l8ui a8, a2, 62
  l8ui a9, a2, 63
  add a8, a8, a7
  add a9, a9, a7
  l8ui a8, a8, 0
  l8ui a9, a9, 128
  addmi a7, a7, 256
  add a6, a6, a8
  add a6, a6, a9
  mov a2, a6
  retw
