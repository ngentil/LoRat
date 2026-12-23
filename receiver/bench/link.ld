ENTRY(_start)
MEMORY { iram (rx) : ORIGIN = 0x40378000, LENGTH = 0x18000   dram (rw) : ORIGIN = 0x3FCA0000, LENGTH = 0x50000 }
SECTIONS {
  .text : { *(.start.literal .start) *(.literal .literal.* .text .text.*) } > iram
  .data : { *(.rodata .rodata.* .data .data.*) } > dram
  .bss (NOLOAD) : { _bss = .; *(.bss .bss.* COMMON) . = ALIGN(4); _ebss = .; } > dram
  _stack = 0x3FCEFFF0;
}
