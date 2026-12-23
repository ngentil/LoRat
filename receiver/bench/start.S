  .section .start, "ax"
  .global _start
  .align 4
_start:
  movi a0, 0
  movi a2, 0x40000000      /* the ROM's window handlers */
  wsr a2, vecbase
  movi a2, 1
  wsr a2, windowstart
  movi a2, 0
  wsr a2, windowbase
  rsync
  movi a2, 0xff            /* floating point on */
  wsr a2, cpenable
  movi a2, 0x40020         /* windowed calls, user mode, interrupts allowed by level 0 but none enabled */
  wsr a2, ps
  rsync
  movi a2, 0
  wsr a2, intenable
  movi a1, _stack
  movi a2, _bss
  movi a3, _ebss
  movi a4, 0
1: s32i a4, a2, 0
  addi a2, a2, 4
  bltu a2, a3, 1b
  call4 main
2: j 2b
