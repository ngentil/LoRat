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
  movi a5, 2                  // groups. v_window has done the first stage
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
  // The FFT's first stage joins the sound to 256 zeros, so it only halves it and puts it in both places.
  .align 4
  .global v_window
  .type v_window, @function
v_window:
  entry a1, 48
  s16i a4, a1, 0
  movi a5, 32767
  s16i a5, a1, 2
  mov a5, a1
  ee.vldbc.16.ip q6, a5, 2
  ee.vldbc.16.ip q7, a5, 0
  addmi a6, a2, 1024
  movi a5, 16
  loopnez a5, .Lcopy
  ee.vld.128.ip q0, a3, 16
  ee.vld.128.ip q1, a3, 16
  ssai 0
  ee.vmul.s16.ld.incp q2, a3, q0, q0, q6
  ee.vmul.s16.ld.incp q3, a3, q1, q1, q6
  ee.vmul.s16 q2, q2, q6
  ee.vmul.s16 q3, q3, q6
  ssai 16
  ee.vmul.s16 q0, q0, q7
  ee.vmul.s16 q1, q1, q7
  ee.vmul.s16 q2, q2, q7
  ee.vmul.s16 q3, q3, q7
  ee.vst.128.ip q0, a2, 16
  ee.vst.128.ip q0, a6, 16
  ee.vst.128.ip q1, a2, 16
  ee.vst.128.ip q1, a6, 16
  ee.vst.128.ip q2, a2, 16
  ee.vst.128.ip q2, a6, 16
  ee.vst.128.ip q3, a2, 16
  ee.vst.128.ip q3, a6, 16
.Lcopy:
  retw

  // void v_fir15(const int16_t (*x)[56], const int16_t (*taps)[16], int16_t (*out)[2])
  // The start moves on two samples an output, and three between the eighth and the ninth.
  .align 4
  .global v_fir15
  .type v_fir15, @function
v_fir15:
  entry a1, 32
  addi a5, a2, 2
  addi a6, a2, 114
  movi a8, 15
  movi a9, 8
.Lhalf15:
  mov a10, a9
.Lone15:
  ee.vld.128.ip q5, a3, 16
  ee.vld.128.ip q6, a3, 16
  ee.ld.128.usar.ip q0, a5, 16
  ee.vld.128.ip q1, a5, 16
  ee.src.q.ld.ip q2, a5, 0, q0, q1
  ee.zero.accx
  ee.src.q q1, q1, q2
  ee.vmulas.s16.accx q0, q5
  addi a5, a5, -28                    // two samples on from where it started
  ee.vmulas.s16.accx q1, q6
  ee.srs.accx a7, a8, 0
  s16i a7, a4, 0
  ee.ld.128.usar.ip q0, a6, 16
  ee.vld.128.ip q1, a6, 16
  ee.src.q.ld.ip q2, a6, 0, q0, q1
  ee.zero.accx
  ee.src.q q1, q1, q2
  ee.vmulas.s16.accx q0, q5
  addi a6, a6, -28
  ee.vmulas.s16.accx q1, q6
  ee.srs.accx a7, a8, 0
  s16i a7, a4, 2
  addi a4, a4, 4
  addi a10, a10, -1
  bnez a10, .Lone15
  addi a5, a5, 2
  addi a6, a6, 2
  addi a9, a9, -1
  beqi a9, 7, .Lhalf15
  retw

  // void v_turn32(const int16_t (*in)[2], int turn, int16_t (*x)[56])
  // A sample becomes (I, -Q), (-Q, -I), (-I, Q) or (Q, I), by which quarter turn it's on. TURNS says which lanes swap I and Q, then
  // which to negate in each: x ^ -1, less -1, which can't go past 16 bits.
  .section .rodata.turns, "a"
  .align 16
TURNS:
  .irp t, 0, 1, 2, 3
  .irp n, 0, 1, 2, 3, 4, 5, 6, 7
  .short -((\t + \n) & 1)
  .endr
  .irp n, 0, 1, 2, 3, 4, 5, 6, 7
  .short -(((\t + \n + 1) >> 1) & 1)
  .endr
  .irp n, 0, 1, 2, 3, 4, 5, 6, 7
  .short -((((\t + \n) >> 1) & 1) ^ 1)
  .endr
  .endr
  .text
  .align 4
  .global v_turn32
  .type v_turn32, @function
v_turn32:
  entry a1, 32
  movi a5, TURNS
  slli a3, a3, 4
  addx2 a5, a3, a5
  add a5, a5, a3                      // 48 bytes for each turn
  ee.vld.128.ip q5, a5, 16
  ee.vld.128.ip q6, a5, 16
  ee.vld.128.ip q7, a5, 0
  addi a6, a4, 112 + 32
  addi a4, a4, 32
  ee.ld.128.usar.ip q0, a2, 16
  ee.vld.128.ip q1, a2, 16
  movi a5, 4
  loopnez a5, .Lturn
  ee.src.q.qup q2, q0, q1
  ee.vld.128.ip q1, a2, 16
  ee.src.q.qup q3, q0, q1
  ee.vld.128.ip q1, a2, 16
  ee.vunzip.16 q2, q3
  ee.xorq q4, q2, q3
  ee.andq q4, q4, q5
  ee.xorq q2, q2, q4
  ee.xorq q3, q3, q4
  ee.xorq q2, q2, q6
  ee.xorq q3, q3, q7
  ee.vsubs.s16 q2, q2, q6
  ee.vsubs.s16 q3, q3, q7
  ee.vst.128.ip q2, a4, 16
  ee.vst.128.ip q3, a6, 16
.Lturn:
  retw

  // int v_take(int16_t (*a)[2], int16_t (*b)[2], const int16_t (*x)[2])
  .align 4
  .global v_take
  .type v_take, @function
v_take:
  entry a1, 48
  ee.zero.q q6
  ee.zero.q q7
  ee.ld.128.usar.ip q0, a4, 16
  ee.vld.128.ip q1, a4, 16
  movi a5, 16
  loopnez a5, .Ltake
  ee.src.q.qup q2, q0, q1
  ee.vld.128.ip q1, a4, 16
  ee.vst.128.ip q2, a2, 16
  ee.vmax.s16 q6, q6, q2
  ee.vst.128.ip q2, a3, 16
  ee.vmin.s16 q7, q7, q2
.Ltake:
  ee.zero.q q0
  ee.vsubs.s16 q7, q0, q7
  mov a5, a1
  ee.vmax.s16 q6, q6, q7
  ee.vst.128.ip q6, a5, 0
  movi a2, 1
  .irp n, 0, 2, 4, 6, 8, 10, 12, 14
  l16si a3, a1, \n
  max a2, a2, a3
  .endr
  retw

  // void v_levels(const int16_t *db, int16_t *usual, uint8_t *loud)       144 bins
  .align 4
  .global v_levels
  .type v_levels, @function
v_levels:
  entry a1, 48
  movi a5, 128
  s16i a5, a1, 0
  movi a5, 255
  s16i a5, a1, 2
  movi a5, 1
  s16i a5, a1, 4
  movi a5, 4                          // over 192 (LOUD_KNEE) a quarter of the steps: the lower of n and n / 4 + 144
  s16i a5, a1, 6
  movi a5, 144
  s16i a5, a1, 8
  addi a6, a1, 6
  addi a7, a1, 8
  mov a5, a1
  ee.vldbc.16.ip q5, a5, 2
  ee.vldbc.16.ip q6, a5, 2
  ee.vldbc.16.ip q7, a5, 0
  ssai 4
  movi a5, 9
  loopnez a5, .Llevels
  .irp keep, q4, q0
  ee.vld.128.ip q1, a3, 0
  ee.vld.128.ip q0, a2, 16
  ee.vmul.s16 q2, q1, q7              // usual / 16
  ee.vadds.s16 q0, q0, q5
  ee.vsubs.s16 q0, q0, q2             // the difference, + 128
  ee.vcmp.gt.s16 q2, q0, q5
  ee.vcmp.lt.s16 q3, q0, q5
  ee.vsubs.s16 q1, q1, q2
  ee.vadds.s16 q1, q1, q3
  ee.vst.128.ip q1, a3, 16
  ee.vldbc.16 q2, a6
  ee.vldbc.16 q3, a7
  ee.vmul.s16 q2, q0, q2              // times 4, / 16
  ee.vadds.s16 q2, q2, q3
  ee.vmin.s16 q0, q0, q2
  ee.vmin.s16 q0, q0, q6
  ee.vmax.s16 \keep, q0, q7
  .endr
  ee.vunzip.8 q4, q0
  ee.vst.128.ip q4, a4, 16
.Llevels:
  retw

  // void v_add_rows(uint16_t *acc, const uint8_t *spots, const uint16_t *worth, int n)
  .align 4
  .global v_add_rows
  .type v_add_rows, @function
v_add_rows:
  entry a1, 32
  movi a9, 320                // from the on-the-spot row to the half-way row: (BINS + 16) * 2 bytes
  add a9, a4, a9
  mov a10, a2
  loopnez a5, .Lrows
  l8ui a6, a3, 0
  addi a3, a3, 1
  addx2 a7, a6, a4
  addx2 a8, a6, a9
  ee.ld.128.usar.ip q0, a7, 16
  ee.vld.128.ip q1, a7, 16
  ee.vld.128.ip q4, a2, 16
  ee.src.q.ld.ip q2, a7, 0, q0, q1
  ee.vadds.s16.ld.incp q5, a2, q4, q4, q0
  ee.src.q q1, q1, q2
  ee.ld.128.usar.ip q0, a8, 16
  ee.vadds.s16.ld.incp q6, a2, q5, q5, q1
  ee.vld.128.ip q1, a8, 16
  ee.src.q.ld.ip q2, a8, 0, q0, q1
  ee.vadds.s16.ld.incp q7, a2, q6, q6, q0
  ee.src.q q1, q1, q2
  addi a2, a2, -128
  ee.vadds.s16.st.incp q4, a10, q7, q7, q1
  ee.vst.128.ip q5, a10, 16
  ee.vst.128.ip q6, a10, 16
  ee.vst.128.ip q7, a10, -112
.Lrows:
  retw
