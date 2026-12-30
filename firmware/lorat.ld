/*
 * LoRat's memory map (from esp32-sdr-trx's memory.ld, changed for LoRat). Loaded from flash by ESP-IDF's bootloader.
 *
 *   flash, through the caches       0x42000020 code that isn't time-critical, 0x3C100020 its constants
 *   PSRAM, through the data cache   0x3C800000 first-byte patterns (mapped by chip.c, not loaded)
 *   exception vectors, core 1 code  0x40378000  core 1's own instruction bank (8 KB of it)
 *   stacks, console, sample feed    0x3FC8A000  the rest of that bank (24 KB)
 *   core 0 code                     0x40380000  core 0's own instruction bank (28 KB of it)
 *   data and the receiver           0x3FC97000  (100 KB: the rest of that bank, and the next)
 *   settings, rules, scratch        0x3FCF0000  (32 KB, below the data cache)
 *   capture banks 0..3              0x3FCB0000..0x3FCEFFFF (the ADC writer; bank 3 holds the ROM's own data, see libc.c)
 */
ENTRY(core0_start)

MEMORY {
    irom    (RX)  : ORIGIN = 0x42000020, LENGTH = 0xFFFE0
    drom    (R)   : ORIGIN = 0x3C100020, LENGTH = 0xFFFE0
    vectors (RX)  : ORIGIN = 0x40378000, LENGTH = 0x800
    core1   (RX)  : ORIGIN = 0x40378800, LENGTH = 0x1800
    dram1   (RW)  : ORIGIN = 0x3FC8A000, LENGTH = 0x6000
    core0   (RX)  : ORIGIN = 0x40380000, LENGTH = 0x7000
    data    (RW)  : ORIGIN = 0x3FC97000, LENGTH = 0x19000
    sram2   (RW)  : ORIGIN = 0x3FCF0000, LENGTH = 0x8000
    capture (RW)  : ORIGIN = 0x3FCB0000, LENGTH = 0x40000
}


LORAT_HOT = 0x3FC9A800;

SECTIONS {
    .flash.rodata : ALIGN(16) {
        KEEP(*(.rodata.app_desc))
        *lorat.o(.rodata .rodata.*) *router.o(.rodata .rodata.*) *missing.o(.rodata .rodata.*) *json.o(.rodata .rodata.*)
        *auto.o(.rodata .rodata.*) *chat.o(.rodata .rodata.*) *update.o(.rodata .rodata.*) *delta.o(.rodata .rodata.*) *selftest.o(.rodata .rodata.*) *main.o(.rodata .rodata.*) *proto.o(.rodata .rodata.*) *radio.o(.rodata .rodata.*) *libphy.a:*(.rodata .rodata.*)
        *phy_init_data.o(.rodata .rodata.*) *libm.a:*(.rodata .rodata.*)
    } > drom

    .flash.text : ALIGN(16) {
        *lorat.o(.literal .literal.* .text .text.*) *router.o(.literal .literal.* .text .text.*)
        *missing.o(.literal .literal.* .text .text.*) *json.o(.literal .literal.* .text .text.*)
        *auto.o(.literal .literal.* .text .text.*) *chat.o(.literal .literal.* .text .text.*) *update.o(.literal .literal.* .text .text.*) *delta.o(.literal .literal.* .text .text.*) *selftest.o(.literal .literal.* .text .text.*) *main.o(.literal .literal.* .text .text.*)
        *start.o(.literal .literal.* .text .text.*) *(.slow_code .slow_code.*)
        *proto.o(.literal .literal.* .text .text.*) *radio.o(.literal .literal.* .text .text.*) *libphy.a:*(.literal .literal.* .text .text.*)
        *air.o(.literal.heard .text.heard)
        *rx.o(.text.rx_skip .text.setup .text.rx_init .text.rx_first .text.rx_lost .text.rx_lost_key .text.rx_rekey .text.hmac_key .text.rx_expect .text.rx_set_slow .text.calls .text.rx_set_slot)
        *air.o(.text.names .text.air_init .text.air_set_slow .text.air_rekey .text.air_sent)
        *phy_init_data.o(.literal .literal.* .text .text.*) *rtc_*.o(.literal .literal.* .text .text.*)
        *log_timestamp.o(.literal .literal.* .text .text.*)
        *libm.a:*(.literal .literal.* .text .text.*)          /* only used once, to work out the receiver's tables */
    } > irom

    .vectors : ALIGN(1024) { KEEP(*(.vectors)) *(.early_text .early_text.*) } > vectors

    /* The PSRAM's start-up code (core 0 runs it once) sits in the spare room here. It must not run from flash: it works the bus the
     * flash is on. ESP-IDF marks it "noflash" for the same reason. */
    .core1_text : ALIGN(16) {
        *(.core1_text .core1_text.*)
        *esp_psram_impl_octal.o(.literal .literal.* .text .text.*)
    } > core1

    .text : ALIGN(16) {
        *(.literal .text .literal.* .text.*)
        *(.fast_code .fast_code.*)
        *(.iram1 .iram1.*)
    } > core0

    /* 0x3FC97000 to 0x3FC9FFFF is in the same 64 KB block of memory as core 0's code, and 0x3FCA0000 on is a block of its own. A
     * block does one thing at a time, so data in the first makes core 0 wait for its own instructions: that's why it took 17% longer
     * than core 1 over the same samples. So the order here matters: what's seldom used goes first, then a gap with the spare room in
     * it, then the receiver's biggest array (it starts _ZL1A, and laps over into the second block), then everything used for every
     * sample. LORAT_HOT is where the array starts: as late as it can, so as little as possible shares core 0's block. */
    .data : ALIGN(16) {
        __init_array_start = .;
        KEEP(*(SORT(.init_array.*))) KEEP(*(.init_array))
        __init_array_end = .;
        *(EXCLUDE_FILE(*rx.o *s3.o *dsp_fast.o *dsp_fast_core1.o) .rodata EXCLUDE_FILE(*rx.o *s3.o *dsp_fast.o *dsp_fast_core1.o) .rodata.*)
        *(EXCLUDE_FILE(*rx.o) .data EXCLUDE_FILE(*rx.o) .data.* .sdata .sdata.*)
        *(.dram1 .dram1.*)
    } > data

    .bss (NOLOAD) : ALIGN(16) {
        _bss_start = .;
        *lorat.o(.bss._ZL12missingWatch)      /* seldom used, and the receiver's part below is full */
        *(EXCLUDE_FILE(*rx.o *dsp_fast.o *dsp_fast_core1.o *lorat.o *capture.o *feed.o) .bss EXCLUDE_FILE(*rx.o *dsp_fast.o *dsp_fast_core1.o *lorat.o *capture.o *feed.o) .bss.* COMMON .sbss .sbss.*)
    } > data
    .hot_bss LORAT_HOT (NOLOAD) : ALIGN(16) {
        *lorat.o(.bss._ZL1A)
        *lorat.o(.bss .bss.*) *capture.o(.bss .bss.*) *feed.o(.bss .bss.*)
        *rx.o(.bss .bss.*) *dsp_fast.o(.bss .bss.*) *dsp_fast_core1.o(.bss .bss.*)
        . = ALIGN(16);
        _bss_end = .;
    } > data
    .hot : ALIGN(16) { *rx.o(.rodata .rodata.* .data .data.*) *s3.o(.rodata .rodata.*) *dsp_fast.o(.rodata .rodata.*) *dsp_fast_core1.o(.rodata .rodata.*) } > data

    .bss2 (NOLOAD) : ALIGN(16) {
        _bss2_start = .;
        *(.bss2 .bss2.*)
        . = ALIGN(16);
        _bss2_end = .;
    } > sram2

    .dram1_bss (NOLOAD) : ALIGN(16) { *(.dram1_bss .dram1_bss.*) } > dram1

    .stacks (NOLOAD) : ALIGN(16) {
        _stack0_start = .;
        . += 0x1800;
        core0_stack_top = .;
        _stack1_start = .;
        . += 0x600;
        core1_stack_top = .;
    } > dram1

    .capture (NOLOAD) : { . += 0x40000; } > capture

    .debug_info 0 : { *(.debug_info) }
    .debug_abbrev 0 : { *(.debug_abbrev) }
    .debug_aranges 0 : { *(.debug_aranges) }
    .debug_frame 0 : { *(.debug_frame) }
    .debug_line 0 : { *(.debug_line) }
    .debug_line_str 0 : { *(.debug_line_str) }
    .debug_str 0 : { *(.debug_str) }
    .debug_loc 0 : { *(.debug_loc) }
    .debug_loclists 0 : { *(.debug_loclists) }
    .debug_ranges 0 : { *(.debug_ranges) }
    .debug_rnglists 0 : { *(.debug_rnglists) }

    /DISCARD/ : { *(.comment .note.GNU-stack .eh_frame .eh_frame_hdr .gcc_except_table .xtensa.info .xt.lit .xt.prop .xt.prop.* .xt.lit.* .fini_array .fini_array.*) }
}
