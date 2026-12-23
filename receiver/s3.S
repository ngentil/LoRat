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
  movi a5, 1                  // groups
  movi a6, 64                 // vectors in half a group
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
  movi a5, 0
  wsr.sar a5
  movi a5, 64
  loopnez a5, .Lcopy
  ee.vld.128.ip q0, a3, 16
  ee.vmul.s16 q2, q0, q1
  ee.vst.128.ip q2, a2, 16
.Lcopy:
  ee.zero.q q0
  loopnez a5, .Lzero
  ee.vst.128.ip q0, a2, 16
.Lzero:
  retw

  // int v_dot16(const int16_t *x, const int16_t *taps)
  .align 4
  .global v_dot16
  .type v_dot16, @function
v_dot16:
  entry a1, 32
  ee.zero.accx
  ee.ld.128.usar.ip q0, a2, 16
  ee.vld.128.ip q1, a2, 16
  ee.vld.128.ip q3, a3, 16
  ee.src.q.qup q2, q0, q1
  ee.vld.128.ip q1, a2, 16
  ee.vmulas.s16.accx q2, q3
  ee.vld.128.ip q3, a3, 16
  ee.src.q.qup q2, q0, q1
  ee.vmulas.s16.accx q2, q3
  movi a4, 15
  ee.srs.accx a2, a4, 0
  retw

  // void v_add_rows(uint16_t *acc, const uint8_t *spots, const uint16_t *worth, int n)
  .align 4
  .global v_add_rows
  .type v_add_rows, @function
v_add_rows:
  entry a1, 32
  movi a9, 320                // from the on-the-spot row to the half-way row: (BINS + 16) * 2 bytes
  add a9, a4, a9
  loopnez a5, .Lrows
  l8ui a6, a3, 0
  addi a3, a3, 1
  addx2 a7, a6, a4
  addx2 a8, a6, a9
  ee.ld.128.usar.ip q0, a7, 16
  ee.vld.128.ip q1, a7, 16
  ee.vld.128.ip q4, a2, 16
  ee.src.q.qup q2, q0, q1
  ee.vld.128.ip q1, a7, 16
  ee.vld.128.ip q5, a2, -16
  ee.src.q.qup q3, q0, q1
  ee.vadds.s16 q4, q4, q2
  ee.vadds.s16 q5, q5, q3
  ee.vst.128.ip q4, a2, 16
  ee.vst.128.ip q5, a2, 16
  ee.ld.128.usar.ip q0, a8, 16
  ee.vld.128.ip q1, a8, 16
  ee.vld.128.ip q4, a2, 16
  ee.src.q.qup q2, q0, q1
  ee.vld.128.ip q1, a8, 16
  ee.vld.128.ip q5, a2, -16
  ee.src.q.qup q3, q0, q1
  ee.vadds.s16 q4, q4, q2
  ee.vadds.s16 q5, q5, q3
  ee.vst.128.ip q4, a2, 16
  ee.vst.128.ip q5, a2, -112
.Lrows:
  retw
