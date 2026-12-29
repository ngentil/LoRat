// SPDX-License-Identifier: AGPL-3.0-or-later
// LoRat: the two inner parts of dsp_fast.c on the ESP32-S3's vector unit. Built twice, once for each core (dsp_fast.c says how).
#ifndef DSP_NAME
#define DSP_NAME(x) x
#define DSP_SECTION .text
#endif
  .section DSP_SECTION, "ax"

  // void fast_cic(const uint32_t *p, int blocks, int16_t *hi, int16_t *hq, const int16_t *consts, int32_t *state)
  //
  // Each block of 16 capture words gives one sample of I and one of Q. dsp.c does it as a 64-tap filter that looks back over four
  // blocks. This does the same sums the other way round: each block is multiplied once by each quarter of the taps, and what it
  // owes the next three blocks waits in `state`. So a block is loaded once and never stored.
  // I and Q are kept 64 times too big (at the top of 16 bits), which saves sign-extending them. The last shift takes it off again.
  .align 4
  .global DSP_NAME(fast_cic)
  .type DSP_NAME(fast_cic), @function
DSP_NAME(fast_cic):
  entry a1, 32
  l32i a8, a7, 0
  l32i a9, a7, 4
  l32i a10, a7, 8
  l32i a11, a7, 12
  l32i a12, a7, 16
  l32i a13, a7, 20
.Lblock:
  ee.ld.128.usar.ip q0, a2, 16        // 16 words from any word address
  ee.vld.128.ip q1, a2, 16
  ee.src.q.ld.ip q2, a2, 16, q0, q1
  ee.src.q.ld.ip q3, a2, 16, q1, q2
  ee.src.q.ld.ip q4, a2, 0, q2, q3
  ee.src.q q3, q3, q4
  ssai 12                             // Q is bits 10..19: to the top of the word, then keep the top halves
  ee.vsl.32 q4, q0
  ee.vsl.32 q5, q1
  ee.vsl.32 q6, q2
  ee.vsl.32 q7, q3
  ee.vunzip.16 q4, q5
  ee.vunzip.16 q6, q7
  ee.vld.128.ip q4, a6, 16            // 0xFFC0: the bits below Q belong to I
  ee.vunzip.16 q0, q1                 // I is bits 0..9: the low halves, times 64
  ee.vunzip.16 q2, q3
  ee.vld.128.ip q6, a6, 16            // 64
  ee.andq q5, q5, q4
  ee.andq q7, q7, q4
  ssai 0
  ee.vmul.s16.ld.incp q1, a6, q0, q0, q6
  ee.vmul.s16.ld.incp q3, a6, q2, q2, q6
  // I: q0, q2. The taps come from the newest quarter to the oldest
  ee.zero.accx
  ee.vmulas.s16.accx.ld.ip q1, a6, 16, q0, q1
  ee.vmulas.s16.accx.ld.ip q3, a6, 16, q2, q3
  rur.accx_0 a14
  ee.zero.accx
  add a8, a8, a14
  ee.vmulas.s16.accx.ld.ip q1, a6, 16, q0, q1
  srai a8, a8, 17
  ee.vmulas.s16.accx.ld.ip q3, a6, 16, q2, q3
  s16i a8, a4, 0
  s16i a8, a4, 256                    // twice, so any 73 in a row can be read in one go
  rur.accx_0 a14
  ee.zero.accx
  add a8, a9, a14
  ee.vmulas.s16.accx.ld.ip q1, a6, 16, q0, q1
  ee.vmulas.s16.accx.ld.ip q3, a6, 16, q2, q3
  rur.accx_0 a14
  ee.zero.accx
  add a9, a10, a14
  ee.vmulas.s16.accx.ld.ip q1, a6, 16, q0, q1
  ee.vmulas.s16.accx.ld.ip q3, a6, -112, q2, q3
  rur.accx_0 a10
  // Q: q5, q7
  ee.zero.accx
  addi a4, a4, 2
  ee.vmulas.s16.accx.ld.ip q1, a6, 16, q5, q1
  ee.vmulas.s16.accx.ld.ip q3, a6, 16, q7, q3
  rur.accx_0 a14
  ee.zero.accx
  add a11, a11, a14
  ee.vmulas.s16.accx.ld.ip q1, a6, 16, q5, q1
  srai a11, a11, 17
  ee.vmulas.s16.accx.ld.ip q3, a6, 16, q7, q3
  s16i a11, a5, 0
  s16i a11, a5, 256
  rur.accx_0 a14
  ee.zero.accx
  add a11, a12, a14
  ee.vmulas.s16.accx.ld.ip q1, a6, 16, q5, q1
  ee.vmulas.s16.accx.ld.ip q3, a6, 0, q7, q3
  rur.accx_0 a14
  ee.zero.accx
  add a12, a13, a14
  ee.vmulas.s16.accx q5, q1
  addi a5, a5, 2
  ee.vmulas.s16.accx q7, q3
  addmi a6, a6, -256
  addi a3, a3, -1
  rur.accx_0 a13
  addi a6, a6, 112                    // back to the first constant
  bnez a3, .Lblock
  s32i a8, a7, 0
  s32i a9, a7, 4
  s32i a10, a7, 8
  s32i a11, a7, 12
  s32i a12, a7, 16
  s32i a13, a7, 20
  retw

  // void fast_fir(const int16_t *i, const int16_t *q, const int16_t *taps, int16_t (*out)[2])
  // One output: ten vectors of eight for I, then for Q, all on 16-byte lines. Rounded twice, like dsp.c. The result can't pass 16
  // bits, so there's nothing to clamp.
  .align 4
  .global DSP_NAME(fast_fir)
  .type DSP_NAME(fast_fir), @function
DSP_NAME(fast_fir):
  entry a1, 32
  mov a6, a4
  .irp w, a2, a3
  ee.vld.128.ip q0, \w, 16
  ee.vld.128.ip q1, a4, 16
  ee.vld.128.ip q2, \w, 16
  ee.vld.128.ip q3, a4, 16
  ee.zero.accx
  .rept 4
  ee.vmulas.s16.accx.ld.ip q0, \w, 16, q0, q1
  ee.vld.128.ip q1, a4, 16
  ee.vmulas.s16.accx.ld.ip q2, \w, 16, q2, q3
  ee.vld.128.ip q3, a4, 16
  .endr
  ee.vmulas.s16.accx q0, q1
  ee.vmulas.s16.accx q2, q3
  mov a4, a6
  rur.accx_0 a7
  addmi a7, a7, 16384
  srai a7, a7, 15
  addi a7, a7, 1                      // the same shift as stream_cfg in feed.c: change both
  srai a7, a7, 1
  s16i a7, a5, 0
  addi a5, a5, 2
  .endr
  retw
